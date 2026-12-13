#pragma once

#include "Pedal.h"

namespace pe
{
/** Placeholder utility pedal so the board can be tested before the real pedals exist. */
class CleanBoost final : public Pedal
{
public:
    static PedalInfo makeInfo()
    {
        return { "cleanboost", "Clean Boost", "Utility",
                 juce::Colour (0xffd9d4c7), juce::Colour (0xff1d1d1d),
                 { { "Boost", 0.25f, [] (float v) { return juce::String (v * 20.0f, 1) + " dB"; } } } };
    }

    void prepare (double sampleRate, int, int) override
    {
        gain.reset (sampleRate, 0.02);
        gain.setCurrentAndTargetValue (1.0f);
    }

    void reset() override { gain.setCurrentAndTargetValue (gain.getTargetValue()); }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        gain.setTargetValue (juce::Decibels::decibelsToGain (knobs[0] * 20.0f));

        const auto numChannels = block.getNumChannels();
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const auto g = gain.getNextValue();
            for (size_t ch = 0; ch < numChannels; ++ch)
                block.getChannelPointer (ch)[i] *= g;
        }
    }

private:
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> gain;
};
} // namespace pe
