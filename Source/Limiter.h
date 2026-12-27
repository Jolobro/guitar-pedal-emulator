#pragma once

#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <cmath>

namespace pe
{
/** The limiter at the very end of the plugin, after the Master Volume: whatever happens on the board, nothing leaves it
    louder than the threshold (plus the make-up gain that comes after it).

    It doesn't look ahead, so it adds no delay to the guitar. It turns the sound down the moment a peak arrives, keeps it
    there for as long as a low string takes to reach its next peak, so that a held note isn't bent out of shape, and then
    lets go. Just under the threshold it starts gently, which rounds off the first peak of a hard note instead of cutting
    it flat. Both sides are turned down together, so the stereo picture stays where it is. */
class Limiter
{
public:
    struct Controls
    {
        bool on = false;
        float thresholdDb = -6.0f; // where it kicks in
        float makeUpDb = 0.0f;
    };

    void prepare (double newSampleRate, const Controls& c)
    {
        sampleRate = newSampleRate;
        amount.reset (sampleRate, 0.02);
        threshold.reset (sampleRate, 0.02);
        makeUp.reset (sampleRate, 0.02);
        holdLength = juce::roundToInt (0.0165 * sampleRate); // half a cycle of a bass's low B
        release = (float) (1.0 - std::exp (-1.0 / (0.12 * sampleRate)));
        amount.setCurrentAndTargetValue (c.on ? 1.0f : 0.0f);
        threshold.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (c.thresholdDb));
        makeUp.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (c.makeUpDb));
        letGo();
    }

    void process (float* const* x, int channels, int numSamples, const Controls& c) noexcept
    {
        amount.setTargetValue (c.on ? 1.0f : 0.0f);
        threshold.setTargetValue (juce::Decibels::decibelsToGain (c.thresholdDb));
        makeUp.setTargetValue (juce::Decibels::decibelsToGain (c.makeUpDb));
        if (! c.on && ! amount.isSmoothing())
        {
            // off: the sound isn't touched at all
            threshold.setCurrentAndTargetValue (threshold.getTargetValue());
            makeUp.setCurrentAndTargetValue (makeUp.getTargetValue());
            letGo();
            return;
        }

        auto lowest = 1.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            const auto limit = threshold.getNextValue();
            auto peak = 0.0f;
            for (int ch = 0; ch < channels; ++ch)
                peak = juce::jmax (peak, std::abs (x[ch][i]));

            const auto wanted = gainFor (peak / limit);
            if (wanted < gain * 1.02f) // (a held note's peaks aren't all exactly as high)
            {
                gain = juce::jmin (gain, wanted);
                hold = holdLength;
            }
            else if (hold > 0)
                --hold;
            else
                gain = juce::jmin (wanted, gain + release * (1.0f - gain));
            lowest = juce::jmin (lowest, gain);

            const auto turned = 1.0f + amount.getNextValue() * (gain * makeUp.getNextValue() - 1.0f); // (switching it is a short fade)
            for (int ch = 0; ch < channels; ++ch)
                x[ch][i] *= turned;
        }
        const auto down = -juce::Decibels::gainToDecibels (lowest, -100.0f);
        if (down > reduction.load (std::memory_order_relaxed))
            reduction.store (down, std::memory_order_relaxed);
    }

    /** For a meter: how far it has turned the sound down (dB) at most since the last call. */
    float takeReduction() noexcept { return reduction.exchange (0.0f, std::memory_order_relaxed); }

    /** The gain for a peak this many times as loud as the threshold: untouched up to 2.5 dB below it, and never more
        than brings it to the threshold. */
    static float gainFor (float peak) noexcept
    {
        constexpr auto knee = 0.75f;
        if (! (peak > knee))
            return 1.0f;
        return (knee + (1.0f - knee) * std::tanh ((peak - knee) / (1.0f - knee))) / peak;
    }

private:
    void letGo() noexcept
    {
        gain = 1.0f;
        hold = 0;
    }

    double sampleRate = 44100.0;
    float gain = 1.0f, release = 0.001f;
    int hold = 0, holdLength = 700;
    juce::SmoothedValue<float> amount, threshold { 0.5f }, makeUp { 1.0f };
    std::atomic<float> reduction { 0.0f };
};
} // namespace pe
