#pragma once

#include "Pedal.h"
#include "SharedSides.h"
#include "TubeFactorCircuit.h"
#include "TubeFactorFit.h"

namespace pe
{
/** Hughes & Kettner Tube Factor: op-amp gain stages, zener clipping and two 12AX7 triode
    stages, then the Voicing network. The circuit is in TubeFactorCircuit.h, and the values
    fitted to the user's own unit are in TubeFactorFit.h (see Tools/tubefactor). Runs at 4x
    oversampling. */
class TubeFactor final : public Pedal
{
public:
    // Order is the automation order; append new controls at the end only.
    enum Knob { drive, voicing, output, factor, input, voice };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto db = [] (float dbValue) { return juce::String (dbValue, 1) + " dB"; };
        PedalInfo info { "hktubefactor", "Tube Factor", "Hughes & Kettner",
                         juce::Colour (0xff222327), juce::Colour (0xffe8c27c),
                         {
                             { "Drive",   0.5f, dial },
                             { "Voicing", 0.5f, dial },
                             { "Output",  0.5f, [db] (float v) { return v <= 0.0f ? juce::String ("-inf dB") : db (juce::Decibels::gainToDecibels (outputGain (v))); } },
                             { "Factor",  0.0f, [] (float v) { return v >= 0.5f ? juce::String ("On") : juce::String ("Off"); } },
                             { "Input",   0.5f, [db] (float v) { return db (inputDb (v)); } },
                             // Not on the real pedal: Post = stock, Pre = Voicing before the gain, Off = no Voicing network.
                             // Values: 0 = Post, 0.5 = Off, 1 = Pre (0/1 match the old on/off "Voice First" switch).
                             { "Voice", 0.0f, [] (float v) { return juce::String (v < 0.25f ? "Post" : (v < 0.75f ? "Off" : "Pre")); } },
                         } };
        info.knobs[factor].isSwitch = true;
        info.knobs[factor].isFootswitch = true; // a second stomp switch, like the real unit
        info.knobs[voice].isSwitch = true;
        info.knobs[voice].isThreeWay = true;
        info.knobs[voice].positionNames = { "Post", "Off", "Pre" };
        return info;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, maxChannels, numChannels);
        oversampling = std::make_unique<Oversampler> (
            (size_t) numCh, oversamplingStages);
        oversampling->initProcessing ((size_t) maxBlockSize);

        const auto osRate = sampleRate * (double) (1 << oversamplingStages);
        for (auto& c : circuits)
        {
            c.setParams (tf::fittedParams()); // builds the triode tables once
            c.setControls (0.5, 0.5, false);
            c.prepare (osRate);
        }
        sides.prepare (sampleRate);

        for (auto* s : { &driveSmoothed, &voicingSmoothed })
            s->reset (osRate, 0.03);
        outputSmoothed.reset (sampleRate, 0.03);
        inputSmoothed.reset (sampleRate, 0.03);
        firstBlock = true;
    }

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& c : circuits)
            c.reset();
        sides.reset();
        firstBlock = true;
    }

    int latencySamples() const override { return latencyOf (oversampling); }
    void setInLoop (bool inLoop) override { if (oversampling != nullptr) oversampling->setQuick (inLoop); }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (oversampling == nullptr)
            return;

        driveSmoothed.setTargetValue (knobs[drive]);
        voicingSmoothed.setTargetValue (knobs[voicing]);
        outputSmoothed.setTargetValue (outputGain (knobs[output]));
        inputSmoothed.setTargetValue (juce::Decibels::decibelsToGain (inputDb (knobs[input])));
        const bool factorOn = knobs[factor] >= 0.5f;
        using VP = tf::Circuit::VoicePosition;
        const auto vp = knobs[voice] < 0.25f ? VP::post : (knobs[voice] < 0.75f ? VP::off : VP::pre);
        for (auto& c : circuits)
            c.setVoicePosition (vp);

        if (firstBlock)
        {
            driveSmoothed.setCurrentAndTargetValue (driveSmoothed.getTargetValue());
            voicingSmoothed.setCurrentAndTargetValue (voicingSmoothed.getTargetValue());
            outputSmoothed.setCurrentAndTargetValue (outputSmoothed.getTargetValue());
            inputSmoothed.setCurrentAndTargetValue (inputSmoothed.getTargetValue());
            firstBlock = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);

        for (size_t i = 0; i < sub.getNumSamples(); ++i)
        {
            const auto g = inputSmoothed.getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
                sub.getChannelPointer (ch)[i] *= g;
        }

        const auto working = (size_t) sides.begin (sub, [this] { circuits[1] = circuits[0]; });
        auto up = oversampling->processSamplesUp (sub);
        const auto n = up.getNumSamples();
        for (size_t i = 0; i < n; ++i)
        {
            const auto d = (double) driveSmoothed.getNextValue();
            const auto v = (double) voicingSmoothed.getNextValue();
            const bool update = (i % 16) == 0;
            for (size_t ch = 0; ch < working; ++ch)
            {
                auto& c = circuits[ch];
                if (update)
                    c.setControls (d, v, factorOn);
                auto* data = up.getChannelPointer (ch);
                data[i] = (float) c.process ((double) data[i]);
            }
        }
        sides.share (up);
        oversampling->processSamplesDown (sub);
        sides.end (sub);

        for (size_t i = 0; i < sub.getNumSamples(); ++i)
        {
            const auto g = outputSmoothed.getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
                sub.getChannelPointer (ch)[i] *= g;
        }
    }

private:
    /** Output pot, audio taper: noon = 0 dB, full = +12 dB, zero = silent. */
    static float outputGain (float v) { return 4.0f * v * v; }
    /** Input trim: -18..+18 dB, noon = the level the pedal was fitted at. */
    static float inputDb (float v) { return (v - 0.5f) * 36.0f; }

    static constexpr int maxChannels = 2;
    static constexpr size_t oversamplingStages = 2; // 4x

    int numCh = 2;
    bool firstBlock = true;
    std::unique_ptr<Oversampler> oversampling;
    std::array<tf::Circuit, maxChannels> circuits;
    SharedSides sides;
    juce::SmoothedValue<float> driveSmoothed, voicingSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> outputSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputSmoothed;
};
} // namespace pe
