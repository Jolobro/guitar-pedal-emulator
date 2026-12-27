#pragma once

#include <juce_dsp/juce_dsp.h>

#include <cmath>

namespace pe
{
/** Spares a pedal that models each side by itself from doing the same work twice.

    A guitar usually sounds the same on both sides. As long as that has been so from the start, both sides'
    models are in the same state, so the left one can work for both. Once the sides differ, the right one starts
    as a copy of the left one, and from there each goes its own way.

    The way back takes longer. The same signal (or silence) coming in again doesn't make the models equal: an echo
    or a charged capacitor still holds what only one side has heard, and handing the right side over then would cut
    off its sound. They share again once the same signal has been going in, and the same sound coming out, for ten
    seconds.

        const auto working = sides.begin (block, [this] { models[1] = models[0]; });
        ... run the first `working` models ...
        sides.share (block);
        sides.end (block);
*/
class SharedSides
{
public:
    void prepare (double sampleRate) noexcept
    {
        patience = 10.0 * sampleRate;
        reset();
    }

    /** Both models are in the same state: new, or just reset. */
    void reset() noexcept
    {
        sharing = true;
        alikeFor = 0.0;
    }

    /** Before a block, with what goes in: how many models have to work, 1 or 2. Calls copyLeftToRight (which mustn't
        allocate) when the right one has to start working by itself. needBoth: they both have to, whatever goes in. */
    template <typename Copy>
    int begin (const juce::dsp::AudioBlock<float>& in, Copy&& copyLeftToRight, bool needBoth = false)
    {
        const bool two = in.getNumChannels() > 1;
        alikeIn = ! two || alike (in, 0.0f);
        if (sharing && (needBoth || ! alikeIn))
        {
            copyLeftToRight();
            sharing = false;
            alikeFor = 0.0;
        }
        if (! two && ! needBoth)
            sharing = true; // there's no right side to keep up: it follows the left one until there is
        return sharing ? 1 : 2;
    }

    /** Once the models have run: gives the right side the left one's sound if only that one worked. A pedal that
        oversamples calls this before going back down, so that both sides' filters stay in step. */
    void share (juce::dsp::AudioBlock<float> out) const noexcept
    {
        if (sharing && out.getNumChannels() > 1)
            out.getSingleChannelBlock (1).copyFrom (out.getSingleChannelBlock (0));
    }

    /** After the block, with what came out. mayJoin: false while a model may hold on to something it isn't playing. */
    void end (const juce::dsp::AudioBlock<float>& out, bool mayJoin = true) noexcept
    {
        if (sharing || out.getNumChannels() < 2)
            return;
        alikeFor = mayJoin && alikeIn && alike (out, 1.0e-6f) ? alikeFor + (double) out.getNumSamples() : 0.0;
        sharing = alikeFor >= patience;
    }

private:
    static bool alike (const juce::dsp::AudioBlock<float>& block, float tolerance) noexcept
    {
        const auto* l = block.getChannelPointer (0);
        const auto* r = block.getChannelPointer (1);
        for (size_t i = 0; i < block.getNumSamples(); ++i)
            if (! (std::abs (l[i] - r[i]) <= tolerance))
                return false;
        return true;
    }

    double patience = 480000.0, alikeFor = 0.0; // samples
    bool sharing = true, alikeIn = true;
};
} // namespace pe
