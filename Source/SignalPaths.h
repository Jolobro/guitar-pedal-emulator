#pragma once

#include "Pedals/Ramp.h"

#include <juce_dsp/juce_dsp.h>

#include <algorithm>
#include <array>
#include <utility>

namespace pe
{
/** The Splitter and the Mixer. The Splitter makes two paths of one signal: all of it on both, or the lows
    on A and the highs on B. The Mixer blends them back into one, lined up in time. */
class SignalPaths
{
public:
    struct Controls
    {
        bool crossover = false;          // lows to A and highs to B, instead of everything to both
        float frequency = 250.0f;        // where the crossover divides them (Hz)
        float blend = 0.5f;              // 0 = only A, 1 = only B
        float panA = 0.0f, panB = 0.0f;  // -1 = left, 1 = right
        bool flipB = false;              // B upside down, for when a pedal on one path inverts the signal
        bool moving = false;             // an LFO moves some of these: follow more closely
    };

    void prepare (double newSampleRate, int maxBlockSize)
    {
        sampleRate = newSampleRate;
        divider.prepare ({ sampleRate, (juce::uint32) juce::jmax (1, maxBlockSize), 2 });
        divided.reset (sampleRate, 0.02);
        glide = 0.02f;
        for (auto* gains : { &gainA, &gainB })
            for (auto& g : *gains)
                g.reset (sampleRate, glide);
        reset();
    }

    /** The next block starts from its controls' positions instead of gliding there. */
    void reset()
    {
        divider.reset();
        waitA = {};
        waitB = {};
        cutoff = 0.0f;
        fresh = true;
    }

    /** a holds the signal; afterwards a is path A and b is path B. */
    void split (float* const* a, float* const* b, int channels, int numSamples, const Controls& c) noexcept
    {
        divided.setTargetValue (c.crossover ? 1.0f : 0.0f);
        if (fresh)
        {
            divided.setCurrentAndTargetValue (divided.getTargetValue());
            frequency = c.frequency;
        }
        for (int ch = 0; ch < channels; ++ch)
            std::copy (a[ch], a[ch] + numSamples, b[ch]);

        if (! divided.isSmoothing() && ! c.crossover)
        {
            dividing = false;
            return;
        }
        if (! dividing)
            divider.reset();
        dividing = true;

        constexpr int step = 16; // samples between moves of the crossover (fewer when it's in a feedback loop)
        for (int start = 0; start < numSamples; start += step)
        {
            const auto end = juce::jmin (numSamples, start + step);
            if (std::abs (c.frequency - frequency) > 1.0e-3f * frequency || ! juce::exactlyEqual (cutoff, frequency))
            {
                frequency += (1.0f - std::exp (-(float) (end - start) / ((c.moving ? 0.003f : 0.02f) * (float) sampleRate))) * (c.frequency - frequency);
                divider.setCutoffFrequency (juce::jlimit (20.0f, (float) sampleRate * 0.45f, frequency));
                cutoff = frequency;
            }
            for (int i = start; i < end; ++i)
            {
                const auto amount = divided.getNextValue();
                for (int ch = 0; ch < channels; ++ch)
                {
                    const auto whole = a[ch][i];
                    float low = 0.0f, high = 0.0f;
                    divider.processSample (ch, whole, low, high);
                    a[ch][i] = whole + amount * (low - whole);
                    b[ch][i] = whole + amount * (high - whole);
                }
            }
        }
    }

    /** Blends both paths into a. lateA and lateB: how many samples late each arrives. */
    void mix (float* const* a, float* const* b, int channels, int numSamples, const Controls& c, int lateA, int lateB) noexcept
    {
        // the path that's ahead waits for the other: a few samples apart, they'd cancel some of the treble
        waitA.process (a, channels, numSamples, juce::jmax (0, lateB - lateA));
        waitB.process (b, channels, numSamples, juce::jmax (0, lateA - lateB));
        setGlide (c.moving ? 0.003f : 0.02f);

        // Whatever the blend, two paths with nothing on them add up to the signal that was split. Whole signals
        // share the volume; the two halves of a crossover are both at full volume in the middle.
        const auto levelA = c.crossover ? juce::jmin (1.0f, 2.0f - 2.0f * c.blend) : 1.0f - c.blend;
        const auto levelB = (c.crossover ? juce::jmin (1.0f, 2.0f * c.blend) : c.blend) * (c.flipB ? -1.0f : 1.0f);
        for (int ch = 0; ch < channels; ++ch)
        {
            const auto side = channels < 2 ? 0.0f : (ch == 0 ? -1.0f : 1.0f);
            auto& gA = gainA[(size_t) ch];
            auto& gB = gainB[(size_t) ch];
            gA.setTargetValue (levelA * juce::jmin (1.0f, 1.0f + side * c.panA));
            gB.setTargetValue (levelB * juce::jmin (1.0f, 1.0f + side * c.panB));
            if (fresh)
            {
                gA.setCurrentAndTargetValue (gA.getTargetValue());
                gB.setCurrentAndTargetValue (gB.getTargetValue());
            }
            for (int i = 0; i < numSamples; ++i)
                a[ch][i] = gA.getNextValue() * a[ch][i] + gB.getNextValue() * b[ch][i];
        }
        fresh = false;
    }

private:
    /** How long the levels take to get where they're going. */
    void setGlide (float seconds) noexcept
    {
        if (juce::exactlyEqual (std::exchange (glide, seconds), seconds))
            return;
        for (auto* gains : { &gainA, &gainB })
            for (auto& g : *gains)
                setRampLength (g, sampleRate, glide);
    }

    /** A delay of a few samples that glides to a new length instead of jumping. */
    struct Wait
    {
        static constexpr int size = 256;
        std::array<std::array<float, (size_t) size>, 2> line {};
        int now = 0;
        float length = 0.0f;

        void process (float* const* x, int channels, int numSamples, int target) noexcept
        {
            const auto goal = (float) juce::jmin (size - 2, target);
            if (goal <= 0.0f && length <= 0.0f)
                return; // (growing again it only reads samples written since)
            for (int i = 0; i < numSamples; ++i)
            {
                length += juce::jlimit (-0.02f, 0.02f, goal - length);
                const auto whole = (int) length;
                const auto part = length - (float) whole;
                for (int ch = 0; ch < channels; ++ch)
                {
                    auto& l = line[(size_t) ch];
                    l[(size_t) now] = x[ch][i];
                    const auto near = l[(size_t) ((now - whole) & (size - 1))], far = l[(size_t) ((now - whole - 1) & (size - 1))];
                    x[ch][i] = near + part * (far - near);
                }
                now = (now + 1) & (size - 1);
            }
        }
    };

    double sampleRate = 44100.0;
    float frequency = 250.0f, cutoff = 0.0f; // where the crossover is gliding, and what the filter is set to
    float glide = 0.02f;
    bool dividing = false, fresh = true;
    juce::dsp::LinkwitzRileyFilter<float> divider;
    juce::SmoothedValue<float> divided;
    std::array<juce::SmoothedValue<float>, 2> gainA, gainB; // left, right
    Wait waitA, waitB;
};
} // namespace pe
