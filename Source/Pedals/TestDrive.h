#pragma once

#include "Pedal.h"
#include "Ramp.h"

#include <cmath>
#include <utility>

namespace pe
{
/** Placeholder soft-clip drive, only here to test the board (reordering it against
    the boost is audible). Remove it once the real pedals exist. */
class TestDrive final : public Pedal
{
public:
    static PedalInfo makeInfo()
    {
        return { "testdrive", "Test Drive", "Placeholder",
                 juce::Colour (0xff3f7f4f), juce::Colour (0xfff2efe6),
                 {
                     { "Drive", 0.4f, [] (float v) { return juce::String (v * 36.0f, 1) + " dB"; } },
                     { "Tone",  0.5f, [] (float v) { return juce::String (juce::roundToInt (toneHz (v))) + " Hz"; } },
                     { "Level", 0.6f, [] (float v) { return juce::String (levelDb (v), 1) + " dB"; } },
                 } };
    }

    void prepare (double newSampleRate, int, int) override
    {
        sampleRate = newSampleRate;
        moving = false;
        drive.reset (sampleRate, 0.02);
        level.reset (sampleRate, 0.02);
        reset();
    }

    void reset() override { lowpassState.fill (0.0f); }

    void setMoving (std::uint64_t knobs) override
    {
        if (const bool now = knobs != 0; std::exchange (moving, now) != now)
            for (auto* ramp : { &drive, &level })
                setRampLength (*ramp, sampleRate, moving ? 0.003 : 0.02);
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        drive.setTargetValue (juce::Decibels::decibelsToGain (knobs[0] * 36.0f));
        level.setTargetValue (juce::Decibels::decibelsToGain (levelDb (knobs[2])));
        const auto coeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * toneHz (knobs[1]) / (float) sampleRate);

        const auto numChannels = juce::jmin ((size_t) lowpassState.size(), block.getNumChannels());
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const auto d = drive.getNextValue();
            const auto l = level.getNextValue();
            for (size_t ch = 0; ch < numChannels; ++ch)
            {
                auto& s = block.getChannelPointer (ch)[i];
                auto& z = lowpassState[ch];
                z += coeff * (std::tanh (s * d) - z);
                s = z * l;
            }
        }
    }

private:
    static float toneHz (float v) { return 800.0f * std::pow (10.0f, v); } // 800 Hz .. 8 kHz
    static float levelDb (float v) { return -30.0f + v * 36.0f; }          // -30 .. +6 dB

    double sampleRate = 44100.0;
    bool moving = false;
    std::array<float, 2> lowpassState {};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> drive, level;
};
} // namespace pe
