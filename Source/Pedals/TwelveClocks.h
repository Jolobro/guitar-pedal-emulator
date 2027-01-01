#pragma once

#include "OriginalParts.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace pe
{
/** Twelve Clocks: a tremolo made of twelve pendulums, each opening and closing its own slice of the sound, low to high. Each swings a
    hair faster than the one before, so they start together, ripple, scatter and meet again, as in the old physics demonstration.
    They hang from one beam and can pull at each other through it, as Christiaan Huygens found his clocks did in 1665.

        guitar -> Stop time -> eleven crossovers -> twelve gates -> Spread -> all slices together again -> Mix with the dry sound -> Volume

    It was designed on a listening page, and the user kept every sound of it: the tests hold this class to that page's engine
    (Tools/Originals), so don't retune any of it. That engine was mono. Here the left and the right each have their own slices, dry sound
    and frozen chord, so that a stereo signal stays one, while the pendulums and their gates are the same for both and listen to both
    alike. With the same guitar on both sides it's exactly the page's sound. */
class TwelveClocks final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { speed, meet, depth, strike, pull, knock, spread, mix, volume, stopTime, numKnobs };

    // What the knobs mean
    static constexpr int numClocks = 12;
    static double speedHz (float v) { return 0.15 * std::pow (400.0, (double) v); }         // of the slowest clock
    static float speedKnob (double hz) { return (float) (std::log (hz / 0.15) / std::log (400.0)); }
    static double meetSeconds (float v) { return 2.0 * std::pow (45.0, (double) v); }       // until they all come round together
    static float meetKnob (double seconds) { return (float) (std::log (seconds / 2.0) / std::log (45.0)); }
    /** -1 swells and is cut off, 0 swings, 1 strikes and dies away. */
    static double strikeOf (float v) { const auto s = 2.0 * (double) v - 1.0; return std::abs (s) < 0.025 ? 0.0 : s; }

    static PedalInfo makeInfo()
    {
        using namespace original;
        constexpr double beat = 4.0 / 2.993; // of the page's loops, at 80 beats a minute
        std::vector<KnobSpec> knobs {
            { "Speed",  speedKnob (2.0 * beat), [] (float v) { const auto hz = speedHz (v); return (hz < 9.995 ? juce::String (hz, 2) : juce::String (nearest (hz))) + " Hz"; } },
            { "Meet",   meetKnob (7.0), [] (float v) { return timeText (meetSeconds (v)); } },
            { "Depth",  1.0f, outOfTen },
            { "Strike", 0.875f, [] (float v) { const auto s = strikeOf (v); return juce::exactlyEqual (s, 0.0) ? juce::String ("swing") : (s > 0.0 ? "strike " : "swell ") + juce::String (std::abs (10.0 * s), 1); } },
            { "Pull",   0.0f, outOfTen },
            { "Knock",  1.0f, outOfTen },
            { "Spread", 0.85f, outOfTen },
            mixSpec (1.0f),
            volumeSpec (1.0f),
            holdSpec ("Stop time"),
        };
        return withHelp ({ "twelveclocks", "Twelve Clocks", "Jonah Audio", juce::Colour (0xffdeb870), juce::Colour (0xff34120f), std::move (knobs) },
                         { "how fast the slowest clock swings. The others are each a hair faster. Turned right up they blur into a buzz.",
                           "the clocks drift apart and make patterns. After this long they all swing together again for a moment.",
                           "how far each swing closes the gate.",
                           "what a clock does to its slice. The middle swings it gently. Right strikes it like a bell and turns chords into a music box. Left plays it backwards: it swells and is cut off.",
                           "all twelve hang from one beam and tug at each other through it. A little makes them bunch up and slip apart. A lot locks them into one hard tremolo.",
                           "a strum knocks the pendulums back to the top of their swing, so every chord starts together and then unravels.",
                           "hangs the clocks alternately left and right.",
                           mixHelp, volumeHelp,
                           "while you hold it, the chord you just played hangs there forever, and the clocks go on playing it. You can play over it." });
    }

    /** How far a clock's gate is open. swing: how far round it is, in radians, 0 at the tick. strike: 1 hits and dies away, -1 swells and
        is cut off, 0 swings. */
    static double gateAt (double swingNow, double strikeNow) noexcept
    {
        const auto p = swingNow / original::twoPi, s = std::abs (strikeNow), gentle = (0.5 + 0.5 * std::cos (swingNow)) * 1.633;
        if (s < 0.001)
            return gentle;
        const auto steep = 1.5 + 6.0 * s;
        const auto hard = std::exp (-steep * (strikeNow > 0.0 ? p : 1.0 - p)) * juce::jmin (2.2, std::sqrt (2.0 * steep / (1.0 - std::exp (-2.0 * steep))));
        const auto share = juce::jmin (1.0, 2.5 * s);
        return gentle * (1.0 - share) + hard * share;
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int) override
    {
        rate = newSampleRate;
        const auto apart = std::pow (highest / lowest, 1.0 / (numClocks - 1)); // from one slice to the next
        for (size_t i = 0; i < cuts.size(); ++i)
            cuts[i].design (lowest * std::pow (apart, (double) i) * std::sqrt (apart), (int) i < gentleCuts, rate);
        const auto length = juce::nextPowerOfTwo ((int) std::ceil (2.0 * rate));
        for (auto& side : past)
            side.assign ((size_t) length, 0.0f);
        mask = length - 1;

        step = (double) controlStep / rate;
        const auto eachStep = [this] (double seconds) { return 1.0 - std::exp (-step / seconds); };
        follow = eachStep (0.03);
        followClosely = eachStep (0.003);
        catchUp = eachStep (0.0035);
        stopping = eachStep (0.02);
        quick = original::shareAtHz (110.0, rate);
        rise = original::shareIn (0.006, rate);
        fall = original::shareIn (0.3, rate);
        breath = 0.42 * rate;
        hair = rate > 50000.0 ? 1.0e-6 : 0.0;
        ear.prepare (rate);
        mixer.prepare (rate);
        ready = true;
        reset();
    }

    void reset() override
    {
        for (auto& cut : cuts)
            cut.reset();
        for (auto& side : past)
            std::fill (side.begin(), side.end(), 0.0f);
        write = 0;
        clocks.fill ({});
        for (size_t i = 0; i < grains.size(); ++i)
            grains[i] = { 0.0, (double) i / (double) grains.size(), false };
        chance = original::Chance (31);
        level = frozen = 0.0;
        held = false;
        ear.reset();
        mixer.reset();
        untilControl = 0;
        fresh = true;
        show();
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        if (! ready)
            return;
        auto* const left = block.getChannelPointer (0);
        auto* const right = block.getNumChannels() > 1 ? block.getChannelPointer (1) : nullptr;
        mixer.set (k[mix], k[volume], isMoving (mix), isMoving (volume));
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            if (--untilControl < 0)
            {
                control (k);
                untilControl = controlStep - 1;
            }
            const Two guitar { left[i], right != nullptr ? right[i] : left[i] };
            Two dry {}, wet {};
            run (guitar, dry, wet);
            mixer.step();
            left[i] = (float) mixer.of (dry[0], right != nullptr ? wet[0] : 0.5 * (wet[0] + wet[1]));
            if (right != nullptr)
                right[i] = (float) mixer.of (dry[1], wet[1]);
        }
    }

    //==============================================================================
    // What the panel draws

    /** For each clock: how far round its swing is (0 to 1, 0 at the tick), how far its gate is open, how loud its slice is when it gets
        there and how many times it has ticked. Then how still time stands, 0 to 1. */
    enum Light { swing = 0, open = numClocks, loud = 2 * numClocks, ticks = 3 * numClocks, stillness = 4 * numClocks, numLights };
    float light (int index) const override { return juce::isPositiveAndBelow (index, (int) numLights) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f; }

private:
    static constexpr int controlStep = 16;                   // samples
    static constexpr double lowest = 119.0, highest = 4120.0; // the middles of the first and the last slice, Hz
    static constexpr int gentleCuts = 4;
    using Two = std::array<double, 2>;                       // left and right
    /** How loud both sides are together. (Half their sum would take two sides that cancel each other for silence.) */
    static double sizeOf (const Two& x) noexcept { return 0.5 * (std::abs (x[0]) + std::abs (x[1])); }

    //==============================================================================
    /** A second-order filter, for the left and the right side at once. */
    struct Filter
    {
        enum Kind { lowPass, highPass, turn }; // the last lets everything through as loud as it was, and only turns its phase
        void design (Kind kind, double hz, double q, double fs) noexcept
        {
            const auto w = original::twoPi * hz / fs, c = std::cos (w), k = std::sin (w) / (2.0 * q), a0 = 1.0 + k;
            a1 = -2.0 * c / a0;
            a2 = (1.0 - k) / a0;
            switch (kind)
            {
                case lowPass:  b0 = b2 = (1.0 - c) / 2.0 / a0; b1 = (1.0 - c) / a0;  break;
                case highPass: b0 = b2 = (1.0 + c) / 2.0 / a0; b1 = -(1.0 + c) / a0; break;
                case turn:     b0 = a2; b1 = a1; b2 = 1.0; break;
            }
        }
        void run (Two& x) noexcept
        {
            for (size_t side = 0; side < 2; ++side)
            {
                const auto y = b0 * x[side] + m1[side];
                m1[side] = b1 * x[side] - a1 * y + m2[side];
                m2[side] = b2 * x[side] - a2 * y;
                x[side] = y;
            }
        }
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        Two m1 {}, m2 {};
    };

    /** Where one slice ends and the next begins (a Linkwitz-Riley crossover, 48 dB an octave). The slices below it are turned by as much
        as it turns the two at its sides, so with every gate open they all add up to a flat response again. The lowest cuts are gentle,
        24 dB an octave: steep ones there would hold low notes back. */
    struct Cut
    {
        void design (double hz, bool gentle, double fs) noexcept
        {
            filters = gentle ? 2 : 4;
            for (size_t i = 0; i < filters; ++i)
            {
                const auto q = gentle ? juce::MathConstants<double>::sqrt2 / 2.0 : i % 2 == 0 ? 0.541196 : 1.306563;
                low[i].design (Filter::lowPass, hz, q, fs);
                high[i].design (Filter::highPass, hz, q, fs);
                if (i < filters / 2)
                    for (auto* row : { &turnWet, &turnDry })
                        (*row)[i].design (Filter::turn, hz, q, fs);
            }
        }
        void reset() noexcept
        {
            const auto clear = [] (auto& row) { for (auto& f : row) f.m1 = f.m2 = {}; };
            clear (low);
            clear (high);
            clear (turnWet);
            clear (turnDry);
        }
        /** Leaves in `rest` what's above the cut, and gives back what's below it. */
        Two split (Two& rest) noexcept
        {
            auto below = rest;
            for (size_t i = 0; i < filters; ++i)
            {
                low[i].run (below);
                high[i].run (rest);
            }
            return below;
        }
        void turnBelow (Two& wet, Two& dry) noexcept
        {
            for (size_t i = 0; i < filters / 2; ++i)
            {
                turnWet[i].run (wet);
                turnDry[i].run (dry);
            }
        }

        size_t filters = 4;
        std::array<Filter, 4> low, high;
        std::array<Filter, 2> turnWet, turnDry;
    };

    //==============================================================================
    /** One pendulum, and the gate it opens and closes over its slice of the sound. */
    struct Clock
    {
        double swing = 0.0;              // how far round it is, in radians: 0 at the tick
        double owed = 0.0;               // how far a strum still has to knock it
        double wanted = 1.0, gate = 1.0; // how far the gate should be open, and how far it is
        double loud = 0.0;               // its slice, before the gate
        double even = 1.0;               // brings a quiet slice up, so that every clock can be heard
        Two sides { 1.0, 1.0 };          // how loud it is on the left and on the right
        int ticks = 0;
    };
    /** While time stands still: one of four overlapping breaths taken from the last chord. */
    struct Grain
    {
        double from = 0.0, age = 0.0; // where it began in the ring; 0 to 1
        bool on = false;
    };

    /** Everything that's worked out every 16 samples. */
    void control (const KnobValues& k) noexcept
    {
        const auto towards = [&] (double& value, double wanted, int knob)
        {
            // one that an LFO moves comes in small steps already
            value += (wanted - value) * (fresh ? 1.0 : isMoving (knob) ? followClosely : follow);
        };
        towards (now.speed, k[speed], speed);
        towards (now.meet, k[meet], meet);
        towards (now.depth, k[depth], depth);
        towards (now.strike, strikeOf (k[strike]), strike);
        towards (now.pull, k[pull], pull);
        towards (now.knock, k[knock], knock);
        towards (now.spread, k[spread], spread);
        fresh = false;
        held = k[stopTime] >= 0.5f;

        // Each clock is a little faster than the one before, so that after Meet seconds they've all come round together. They hang from
        // one beam: Pull is how much of each swing it passes on to the others (Kuramoto's equation).
        const auto hz = 0.15 * std::pow (400.0, now.speed), meetAfter = 2.0 * std::pow (45.0, now.meet), tug = now.pull * 80.0 / meetAfter;
        auto across = 0.0, along = 0.0; // which way the beam is going
        for (const auto& c : clocks)
        {
            along += std::cos (c.swing);
            across += std::sin (c.swing);
        }
        along /= numClocks;
        across /= numClocks;

        for (int i = 0; i < numClocks; ++i)
        {
            auto& c = clocks[(size_t) i];
            const auto knocked = c.owed * catchUp;
            c.owed -= knocked;
            auto p = c.swing + (original::twoPi * (hz + i / meetAfter) + tug * (across * std::cos (c.swing) - along * std::sin (c.swing))) * step + knocked;
            if (p >= original::twoPi)
            {
                p -= original::twoPi * std::floor (p / original::twoPi);
                c.ticks = (c.ticks + 1) & 0xfffff; // (a float can count that far)
            }
            else if (p < 0.0)
                p += original::twoPi;
            c.swing = p;
            c.wanted = 1.0 - now.depth + now.depth * gateAt (p, now.strike);

            const auto side = now.spread * juce::jmin (1.0, 0.2 + 0.2 * i) * ((i % 2 != 0 ? 0.72 : -0.72) + 0.28 * std::sin (p)); // the low ones stay near the middle
            const auto angle = (side + 1.0) * juce::MathConstants<double>::pi / 4.0;
            c.sides = { std::cos (angle) * 1.414, std::sin (angle) * 1.414 };
            const auto lift = juce::jlimit (0.45, 7.0, (0.34 * level + 1.0e-5) / (c.loud + 0.035 * level + 1.0e-5));
            c.even = 1.0 + (std::pow (lift, 0.62) - 1.0) * now.depth;
        }

        frozen += ((held ? 1.0 : 0.0) - frozen) * stopping;
        if (frozen < 0.0005 && ! held)
        {
            frozen = 0.0;
            for (auto& g : grains) // the next chord that hangs there is a new one (the page still had some of the last one in it)
                g.on = false;
        }
        show();
    }

    /** One sample: the guitar in, its dry sound (turned like the slices are) and the clocks' out. */
    void run (const Two& guitar, Two& dry, Two& wet) noexcept
    {
        ear.hear (sizeOf (guitar));
        if (ear.struck && now.knock > 0.01) // a strum knocks them all back to the top
            for (auto& c : clocks)
                c.owed = (c.swing > juce::MathConstants<double>::pi ? original::twoPi - c.swing : -c.swing) * now.knock;

        auto rest = guitar;
        if (! held)
        {
            for (size_t side = 0; side < 2; ++side)
                past[side][(size_t) write] = (float) guitar[side];
            write = (write + 1) & mask;
        }
        if (frozen > 0.0)
        {
            const auto chord = lastChord();
            for (size_t side = 0; side < 2; ++side)
                rest[side] = guitar[side] * (1.0 - frozen) + chord[side] * 0.82 * frozen;
        }

        const auto size = sizeOf (rest);
        level += (size - level) * (size > level ? rise : fall);
        for (size_t i = 0; i < clocks.size(); ++i)
        {
            const auto slice = i < cuts.size() ? cuts[i].split (rest) : rest;
            auto& c = clocks[i];
            const auto heard = sizeOf (slice);
            c.loud += (heard - c.loud) * (heard > c.loud ? rise : fall);
            c.gate += (c.wanted - c.gate) * quick;
            if (i > 0 && i < cuts.size())
                cuts[i].turnBelow (wet, dry);
            for (size_t side = 0; side < 2; ++side)
            {
                wet[side] += slice[side] * c.gate * c.even * c.sides[side];
                dry[side] += slice[side];
            }
        }
        for (size_t side = 0; side < 2; ++side)
        {
            wet[side] += guitar[side] * frozen; // what's played over a chord that hangs in the air
            dry[side] = dry[side] * (1.0 - frozen) + guitar[side] * frozen;
        }
    }

    /** The last chord, over and over: four breaths of it that overlap, each from a place of its own. */
    Two lastChord() noexcept
    {
        Two sum {};
        for (auto& g : grains)
        {
            g.age += 1.0 / breath;
            if (g.age >= 1.0)
            {
                g.age -= 1.0;
                g.on = false;
            }
            if (! g.on)
            {
                g.on = true;
                g.from = write - original::nearest (rate * (0.45 + 0.4 * chance.next())) + mask + 1;
            }
            // The place is a whole number, give or take a rounding. Up to 48 kHz it's rounded just as on the page (so in two steps);
            // above that, where nobody has heard the page, a sample would be skipped every few seconds, so there a hair is added.
            const auto into = g.age * breath;
            const auto at = (size_t) ((int) std::floor (g.from + into + hair) & mask);
            const auto swell = std::sin (juce::MathConstants<double>::pi * g.age);
            for (size_t side = 0; side < 2; ++side)
                sum[side] += (double) past[side][at] * swell * swell;
        }
        return sum;
    }

    void show() noexcept
    {
        const auto put = [this] (int i, double v) { lights[(size_t) i].store ((float) v, std::memory_order_relaxed); };
        for (int i = 0; i < numClocks; ++i)
        {
            const auto& c = clocks[(size_t) i];
            put (swing + i, c.swing / original::twoPi);
            put (open + i, c.gate);
            put (loud + i, c.loud * c.even);
            put (ticks + i, c.ticks);
        }
        put (stillness, frozen);
    }

    bool isMoving (int knob) const noexcept { return (moving >> knob & 1u) != 0; }

    //==============================================================================
    double rate = 44100.0, step = 0.0; // the last: how many seconds 16 samples take
    double follow = 0.0, followClosely = 0.0, catchUp = 0.0, stopping = 0.0, quick = 0.0, rise = 0.0, fall = 0.0; // shares of the way
    bool ready = false, fresh = true;
    int untilControl = 0;
    std::uint64_t moving = 0;
    struct { double speed = 0.0, meet = 0.0, depth = 0.0, strike = 0.0, pull = 0.0, knock = 0.0, spread = 0.0; } now; // the knobs, smoothed

    std::array<Clock, (size_t) numClocks> clocks {};
    std::array<Cut, (size_t) numClocks - 1> cuts {};
    double level = 0.0; // of all that comes in

    std::array<std::vector<float>, 2> past; // the last two seconds or so, left and right
    int write = 0, mask = 0;
    double breath = 0.0, hair = 0.0; // samples
    std::array<Grain, 4> grains {};
    double frozen = 0.0; // 0 to 1
    bool held = false;

    original::Chance chance { 31 };
    original::PickEar ear;
    original::MixAndVolume mixer;
    std::array<std::atomic<float>, (size_t) numLights> lights {};
};
} // namespace pe
