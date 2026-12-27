#pragma once

#include "Pedal.h"
#include "SharedSides.h"
#include "XXLCircuit.h"
#include "XXLFit.h"

namespace pe
{
/** Tech 21 XXL distortion. The circuit model is in XXLCircuit.h. Its component values
    and clipping behaviour were fitted to recordings of the user's own pedal (see
    Tools/xxl), and the fitted numbers live in XXLFit.h. Runs at 4x oversampling. */
class XXLDistortion final : public Pedal
{
public:
    // Input is last so projects and presets saved before it existed keep their knob mapping.
    enum Knob { level, tone, warp, drive, input };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); }; // printed 0..10 like the pedal
        return { "tech21xxl", "XXL", "Tech 21",
                 juce::Colour (0xffb9bcc2), juce::Colour (0xff141414),
                 {
                     { "Level", 0.5f, [] (float v) { return v <= 0.0f ? juce::String ("-inf dB") : juce::String (juce::Decibels::gainToDecibels (levelGain (v)), 1) + " dB"; } },
                     { "Tone",  0.5f, dial },
                     { "Warp",  0.5f, dial },
                     { "Drive", 0.5f, dial },
                     { "Input", 0.5f, [] (float v) { return juce::String (inputDb (v), 1) + " dB"; } },
                 } };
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
            c.setParams (xxl::fittedParams());
            c.setKnobs (0.5, 0.5, 0.5);
            c.prepare (osRate);
        }
        sides.prepare (sampleRate);

        for (auto* s : { &toneSmoothed, &warpSmoothed, &driveSmoothed })
            s->reset (osRate, 0.03);
        levelSmoothed.reset (sampleRate, 0.03);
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

        toneSmoothed.setTargetValue (knobs[tone]);
        warpSmoothed.setTargetValue (knobs[warp]);
        driveSmoothed.setTargetValue (knobs[drive]);
        levelSmoothed.setTargetValue (levelGain (knobs[level]));
        inputSmoothed.setTargetValue (juce::Decibels::decibelsToGain (inputDb (knobs[input])));

        if (firstBlock)
        {
            // Jump straight to the knob settings and settle the circuit there (no fade-in thump).
            for (auto* s : { &toneSmoothed, &warpSmoothed, &driveSmoothed, &levelSmoothed })
                s->setCurrentAndTargetValue (s->getTargetValue());
            inputSmoothed.setCurrentAndTargetValue (inputSmoothed.getTargetValue());
            for (auto& c : circuits)
            {
                c.setKnobs (knobs[tone], knobs[warp], knobs[drive]);
                c.settle();
            }
            firstBlock = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);

        // Input trim before the circuit: sets how hard the guitar hits the first stage.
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
            const auto t = (double) toneSmoothed.getNextValue();
            const auto w = (double) warpSmoothed.getNextValue();
            const auto d = (double) driveSmoothed.getNextValue();
            const bool updateCoefficients = (i % 16) == 0;

            for (size_t ch = 0; ch < working; ++ch)
            {
                auto& c = circuits[ch];
                if (updateCoefficients)
                    c.setKnobs (t, w, d);
                auto* data = up.getChannelPointer (ch);
                data[i] = (float) c.process ((double) data[i], c.warpBias());
            }
        }

        sides.share (up);
        oversampling->processSamplesDown (sub);
        sides.end (sub);

        for (size_t i = 0; i < sub.getNumSamples(); ++i)
        {
            const auto g = levelSmoothed.getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
                sub.getChannelPointer (ch)[i] *= g;
        }
    }

private:
    /** Level pot, audio taper: noon = 0 dB, full = +12 dB, zero = silent. */
    static float levelGain (float v) { return 4.0f * v * v; }

    /** Input trim: -18..+18 dB, noon = 0 dB (the level the pedal was fitted at). */
    static float inputDb (float v) { return (v - 0.5f) * 36.0f; }

    static constexpr int maxChannels = 2;
    static constexpr size_t oversamplingStages = 2; // 4x

    int numCh = 2;
    bool firstBlock = true;
    std::unique_ptr<Oversampler> oversampling;
    std::array<xxl::Circuit, maxChannels> circuits;
    SharedSides sides;
    juce::SmoothedValue<float> toneSmoothed, warpSmoothed, driveSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> levelSmoothed;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> inputSmoothed;
};
} // namespace pe
