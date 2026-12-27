#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cmath>

namespace pe
{
/** Runs part of a pedal at a multiple of the sample rate, like juce::dsp::Oversampling (which it is, most of the time).

    In a feedback loop it takes a short cut. JUCE's filters are very good but hold the signal up for three or four samples,
    and in a loop that decides the pitch it howls at: an OCD that should sing at 2.5 kHz whistles at 6. So there the steps
    between two samples are read off a straight line, which takes no time at all, and a small elliptic filter brings the
    result back down (-35 dB of what would alias), 0.84 samples late. Going from one to the other is a crossfade. */
class Oversampler
{
public:
    /** Each stage doubles the rate. */
    Oversampler (size_t numChannels, size_t stages)
        : best (numChannels, stages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true), steps (1 << stages)
    {
        // the filter's analog prototype (fourth order, 0.5 dB of ripple, -35 dB), as pairs of zeros and poles
        constexpr double zeros[] { 2.399619867355688, 11.287390091901367 }, damping[] { 0.2486388547227795, 0.924791455843346 },
                         stiffness[] { 1.0600408400369374, 0.481297256256694 };
        const auto w = std::tan (juce::MathConstants<double>::pi * 0.396 / steps); // to 19 kHz at a sample rate of 48
        for (size_t i = 0; i < sections.size(); ++i)
        {
            const auto z = zeros[i] * w * w, d = damping[i] * w, k = stiffness[i] * w * w, a0 = 1.0 + d + k;
            const auto gain = k / z; // unity for a steady voltage
            sections[i] = { gain * (1.0 + z) / a0, 2.0 * gain * (z - 1.0) / a0, 2.0 * (k - 1.0) / a0, (1.0 - d + k) / a0 };
        }
    }

    void initProcessing (size_t maxSamples)
    {
        best.initProcessing (maxSamples);
        if (steps > 1)
            line.setSize (2, (int) maxSamples * steps);
        reset();
    }

    void reset() noexcept
    {
        best.reset();
        sides = {};
        amount = quick ? 1.0f : 0.0f;
    }

    /** Whether to take the short cut. */
    void setQuick (bool shouldBe) noexcept
    {
        shouldBe = shouldBe && steps > 1;
        if (shouldBe && ! quick && amount <= 0.0f)
            sides = {}; // what it remembers is from another time
        quick = shouldBe;
    }

    float getLatencyInSamples() const noexcept { return quick ? 1.0f : best.getLatencyInSamples(); }

    juce::dsp::AudioBlock<float> processSamplesUp (const juce::dsp::AudioBlock<const float>& in) noexcept
    {
        if (! quick && amount <= 0.0f)
            return best.processSamplesUp (in);

        const auto n = in.getNumSamples(), channels = juce::jmin (in.getNumChannels(), sides.size());
        const bool fading = ! quick || amount < 1.0f;
        fine = fading ? best.processSamplesUp (in) : juce::dsp::AudioBlock<float> (line).getSubsetChannelBlock (0, channels).getSubBlock (0, n * (size_t) steps);
        for (size_t ch = 0; ch < channels; ++ch)
        {
            auto& last = sides[ch].last;
            const auto* x = in.getChannelPointer (ch);
            auto* to = fine.getChannelPointer (ch);
            for (size_t i = 0; i < n; ++i, to += steps)
            {
                const auto step = (x[i] - last) / (float) steps;
                const auto share = fading ? amountAt (i) : 1.0f;
                for (int j = 0; j < steps; ++j)
                {
                    const auto here = last + step * (float) (j + 1);
                    to[j] = fading ? to[j] + share * (here - to[j]) : here;
                }
                last = x[i];
            }
        }
        return fine;
    }

    void processSamplesDown (juce::dsp::AudioBlock<float>& out) noexcept
    {
        if (! quick && amount <= 0.0f)
        {
            best.processSamplesDown (out);
            return;
        }

        const auto n = out.getNumSamples(), channels = juce::jmin (out.getNumChannels(), sides.size());
        const bool fading = ! quick || amount < 1.0f;
        if (fading)
            best.processSamplesDown (out); // (reads what it handed out on the way up, and only writes here)
        for (size_t ch = 0; ch < channels; ++ch)
        {
            auto& side = sides[ch];
            const auto* from = fine.getChannelPointer (ch);
            auto* y = out.getChannelPointer (ch);
            for (size_t i = 0; i < n; ++i, from += steps)
            {
                auto v = 0.0;
                for (int j = 0; j < steps; ++j)
                {
                    v = from[j];
                    for (size_t s = 0; s < sections.size(); ++s)
                        v = sections[s].process (v, side.memory[s]);
                }
                y[i] = fading ? y[i] + amountAt (i) * ((float) v - y[i]) : (float) v;
            }
        }
        amount = n > 0 ? amountAt (n - 1) : amount;
    }

private:
    /** How much of the short cut is in the sound, this many samples into the block. */
    float amountAt (size_t i) const noexcept
    {
        const auto moved = (float) (i + 1) / 256.0f;
        return juce::jlimit (0.0f, 1.0f, quick ? amount + moved : amount - moved);
    }

    struct Section
    {
        double b0 = 1.0, b1 = 0.0, a1 = 0.0, a2 = 0.0; // (b2 = b0)
        double process (double x, std::array<double, 2>& m) const noexcept
        {
            const auto y = b0 * x + m[0];
            m[0] = b1 * x - a1 * y + m[1];
            m[1] = b0 * x - a2 * y;
            return y;
        }
    };
    struct Side
    {
        float last = 0.0f;
        std::array<std::array<double, 2>, 2> memory {};
    };

    juce::dsp::Oversampling<float> best;
    const int steps;
    std::array<Section, 2> sections;
    std::array<Side, 2> sides;
    juce::AudioBuffer<float> line;
    juce::dsp::AudioBlock<float> fine; // from the way up to the way down
    bool quick = false;
    float amount = 0.0f;
};

/** For latencySamples(): the delay of a pedal's own oversampler (none before prepare()). */
inline int latencyOf (const std::unique_ptr<Oversampler>& oversampler)
{
    return oversampler != nullptr ? juce::roundToInt (oversampler->getLatencyInSamples()) : 0;
}
} // namespace pe
