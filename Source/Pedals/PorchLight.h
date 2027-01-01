#pragma once

#include "OriginalParts.h"

#include <utility>

namespace pe
{
/** Porch Light: a ring modulator made of beating wings. Whatever beats in front of a sound chops it up, and once it's fast enough you hear
    two new notes instead, one above yours and one below. So the big knob goes by the insects round a lamp: a white butterfly beats its
    wings 6 times a second, a bumblebee 180 times, and a midge, the fastest ever measured, 1046 times.

        guitar -> octave fuzz -> two copies, a quarter turn apart -> up to nine pairs of wings -> Dusk -> Mix, Volume
          |         '- - - - - - - - - - or here, with Sting on Last - - - - - - - - - - - ^       ^
          '--> which note is it, and how loud? -> how fast the wings beat (Courtship, Lamp) -------'

    It was designed on a listening page, and the user kept every sound of it: the tests hold this class to that page's engine
    (Tools/Originals2/engine.js), sample by sample at 44.1 kHz. Don't retune it. That engine heard one guitar. Here the two sides of a stereo
    signal stay apart: each has its own fuzz and its own two copies, and the insects are the same for both. With the same guitar on both
    sides it's exactly the page's sound. */
class PorchLight final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { wings, court, swarm, flit, lamp, sting, spread, dusk, mix, volume, notes, beat, order, lightsOut, numKnobs };

    // What the knobs mean
    static constexpr int numInsects = 9;
    static double wingHz (double v) { return 3.0 * std::pow (5000.0 / 3.0, v); }
    static float wingKnob (double hz) { return (float) (std::log (hz / 3.0) / std::log (5000.0 / 3.0)); }
    static double insectCount (double v) { return 1.0 + 8.0 * v; }
    static juce::String hzText (double hz) { return (hz < 9.95 ? juce::String (hz, 1) : juce::String (original::nearest (hz))) + " Hz"; }
    /** How much higher or lower than the knob says each insect flies, in octaves. */
    static double octavesApart (int insect, double swarmKnob) { return natures[(size_t) insect].higher * (0.08 + 0.62 * swarmKnob); }
    /** Who beats their wings that fast: 0 a butterfly, 1 a dragonfly, 2 a moth, 3 a bumblebee, 4 a housefly, 5 a mosquito, 6 a midge, 7 a cricket. */
    static constexpr int numKinds = 8;
    static int kindAt (double hz) { return hz < 14.0 ? 0 : hz < 45.0 ? 1 : hz < 100.0 ? 2 : hz < 190.0 ? 3 : hz < 330.0 ? 4 : hz < 750.0 ? 5 : hz < 1700.0 ? 6 : 7; }

    static PedalInfo makeInfo()
    {
        using namespace original;
        std::vector<KnobSpec> knobs {
            { "Wings",     wingKnob (466.0), [] (float v) { return hzText (wingHz (v)); } },
            { "Courtship", 0.0f, orNone },
            { "Swarm",     0.0f, [] (float v) { const auto n = insectCount (v); return n < 1.05 ? juce::String ("one") : std::abs (n - std::round (n)) < 0.05 ? juce::String (nearest (n)) : juce::String (n, 1); } },
            { "Flit",      0.08f, orNone },
            { "Lamp",      0.0f, orNone },
            { "Sting",     0.78f, orNone },
            { "Spread",    0.12f, outOfTen },
            { "Dusk",      0.34f, outOfTen },
            mixSpec (1.0f),
            volumeSpec (-0.9f),
            { "New notes", rotaryValue (1, 3), {} },
            { "Wingbeat",  0.0f, {} },
            { "Sting goes", 0.0f, {} },
            holdSpec ("Lights out"),
        };
        knobs[notes].rotaryNames = { "Below", "Both", "Above" };
        knobs[beat].rotaryNames = { "Smooth", "Snap" };
        knobs[order].rotaryNames = { "First", "Last" };
        for (const int k : { (int) notes, (int) beat, (int) order })
            knobs[(size_t) k].format = [names = knobs[(size_t) k].rotaryNames] (float v) { return names[(size_t) rotaryIndex (v, (int) names.size())]; };
        return withHelp ({ "porchlight", "Porch Light", "Jonah Audio", juce::Colour (0xffc9daae), juce::Colour (0xff14332a), std::move (knobs) },
                         { "how fast they beat. A butterfly makes a slow tremolo. From a bumblebee up you hear two new notes instead, one above yours and one below, usually out of tune with everything.",
                           "courting mosquitoes tune their wings to each other. This tunes the wings to the note you play, so the new notes fall in key. Halfway they only try.",
                           "how many insects there are, up to nine. Each beats its wings at its own speed.",
                           "how restless they are. They dart about, and the notes dart with them.",
                           "play louder and the lamp burns brighter, and that makes them fly faster. The notes sweep up as you dig in and fall as you fade.",
                           "an octave fuzz, after the one Adrian Belew ran into his ring modulator on The Downward Spiral.",
                           "opens the wings. The note above goes to one side and the note below to the other, and a swarm flies all around you.",
                           "how dark the garden is. It takes the sharp top off.",
                           mixHelp, volumeHelp,
                           "a ring modulator makes a note below yours and a note above it. Here you can also have just one of the two.",
                           "Snap opens and shuts at once. Slow, it chops. Fast, it's harsher and much richer.",
                           "First stings your guitar on its way to the wings. Last lets the wings go first and stings what comes out, which is rougher.",
                           "while you hold it, they land, and the ring sinks to a slow flutter. Let go and they swarm back up." });
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int) override
    {
        rate = newSampleRate;
        stepLength = juce::jmax (1, original::nearest (32.0 * rate / 44100.0));
        stepSeconds = stepLength / rate;
        quick = original::shareIn (0.006, rate);
        rumble = original::shareAtHz (22.0, rate);
        ear.prepare (rate);
        for (auto& side : sides)
            side.prepare (rate);
        mixer.prepare (rate);
        ready = true;
        reset();
    }

    void reset() override
    {
        now = {};
        fresh = true;
        untilControl = 0;
        ear.reset();
        loudest = level = dark = 0.0;
        chance = original::Chance (67);
        for (size_t i = 0; i < insects.size(); ++i)
        {
            auto& b = insects[i];
            b = {};
            b.phase = chance.next();
            b.orbit = chance.next() * original::twoPi;
        }
        for (auto& side : sides)
            side.reset();
        mixer.reset();
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (! ready || block.getNumChannels() == 0)
            return;
        auto* left = block.getChannelPointer (0);
        auto* right = block.getNumChannels() > 1 ? block.getChannelPointer (1) : nullptr;
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            if (--untilControl < 0)
            {
                control (knobs);
                untilControl = stepLength - 1;
            }
            const Two guitar { left[i], right != nullptr ? right[i] : left[i] };
            const auto heard = sound (guitar);
            mixer.step();
            left[i] = (float) mixer.of (guitar[0], right != nullptr ? heard[0] : 0.5 * (heard[0] + heard[1]));
            if (right != nullptr)
                right[i] = (float) mixer.of (guitar[1], heard[1]);
        }
    }

    //==============================================================================
    /** What the panel draws. For each insect: how fast its wings beat (Hz), how much of it is there (0 to 1), how far it's darting (-1.35 to
        1.35, up is higher), how far round the lamp it is (radians: a quarter turn from 0 it's on the right) and where it's heard (-1: left, to
        1: right). Then how fast the first one means to fly, darting and the lamp aside (Hz), the note that's played (Hz, 0 for none), how
        bright the lamp burns (0 to 1), and how dark it is while the switch is held (0 to 1). */
    enum Light { beating = 0, there = beating + numInsects, darting = there + numInsects, circling = darting + numInsects, aside = circling + numInsects, meant = aside + numInsects, played, brightness, darkness, numLights };
    float light (int index) const override { return juce::isPositiveAndBelow (index, (int) numLights) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f; }

private:
    using Two = std::array<double, 2>; // left and right

    //==============================================================================
    /** Makes two copies of a sound that are a quarter turn apart at every pitch (two rows of allpass filters, with Olli Niemitalo's
        numbers). With them, the note above and the note below that a ring modulator makes can be told apart. */
    class Quarter
    {
    public:
        /** The numbers are made for 44.1 kHz. At twice that, all its delays are twice as long, so that it goes on turning the same notes. */
        void prepare (double sampleRate) noexcept
        {
            apart = juce::jlimit (1, mostApart, original::nearest (sampleRate / 44100.0));
            reset();
        }
        void reset() noexcept
        {
            first = second = {};
            late.fill (0.0);
            at = 0;
            straight = turned = 0.0;
        }
        void run (double x) noexcept
        {
            auto& waiting = late[(size_t) (at % apart)];
            straight = std::exchange (waiting, through (first, firstNumbers, x));
            turned = through (second, secondNumbers, x);
            at = at + 1 < 2 * apart ? at + 1 : 0;
        }

        double straight = 0.0, turned = 0.0; // the two copies

    private:
        static constexpr int mostApart = 9; // for 384 kHz
        using Numbers = std::array<double, 4>;
        static constexpr Numbers firstNumbers { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 },
                                 secondNumbers { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
        /** What went into each of the four filters lately, and what came out of the last. */
        using Row = std::array<std::array<double, 2 * (size_t) mostApart>, 5>;

        double through (Row& row, const Numbers& numbers, double x) const noexcept
        {
            for (size_t i = 0; i < numbers.size(); ++i)
            {
                const auto y = numbers[i] * numbers[i] * (x + row[i + 1][(size_t) at]) - row[i][(size_t) at];
                row[i][(size_t) at] = x;
                x = y;
            }
            return row.back()[(size_t) at] = x;
        }

        Row first {}, second {};
        std::array<double, (size_t) mostApart> late {};
        int apart = 1, at = 0;
    };

    //==============================================================================
    /** An octave fuzz the way of the Foxx Tone Machine: the wave is folded over in the middle, which doubles its pitch, and squashed. What
        it adds on top mustn't fold back into wrong notes, so it runs at twice the rate, and each curve is averaged between one sample and
        the next. */
    class Sting
    {
    public:
        void prepare (double sampleRate) noexcept
        {
            wakes = original::shareLike44k (0.05, sampleRate);
            dozes = 12.0 / sampleRate;
            calm = original::shareAtHz (70.0, sampleRate);
            deep = original::shareAtHz (95.0, 2.0 * sampleRate);
            slow = original::shareAtHz (35.0, 2.0 * sampleRate);
            bright = original::shareAtHz (6200.0, 2.0 * sampleRate);
            reset();
        }
        void reset() noexcept
        {
            twice.reset();
            early = {};
            folding = {};
            late = {};
            late.start (bias);
            loud = low = middle = top = still = 0.0;
        }

        /** amount: 0 leaves the sound alone, 1 is all fuzz. fold: how much of it is the octave. */
        double run (double x, double amount, double drive, double fold) noexcept
        {
            const auto size = std::abs (x); // it sleeps while nobody plays, or it would make a buzz out of the hum
            loud += (size - loud) * (size > loud ? wakes : dozes);
            auto two = twice.up (x * juce::jlimit (0.0, 1.0, (loud - 0.0016) / 0.005));
            for (auto& v : two)
            {
                low += (v - low) * deep;
                const auto squashed = early.run ((v - low) * 2.2), folded = folding.run (squashed);
                middle += (folded - middle) * slow;
                const auto octave = 2.1 * (folded - middle);
                // (the page took 0.119 away again after the bias. With all of it, a fuzz that has just been switched on makes no click.)
                top += (late.run ((squashed + (octave - squashed) * fold) * drive + bias) - Squash::at (bias) - top) * bright;
                v = top;
            }
            const auto y = twice.down (two[0], two[1]);
            still += (y - still) * calm; // an offset would make the wings sing by themselves
            return x + ((y - still) * 0.22 - x) * amount;
        }

    private:
        struct Squash
        {
            static double at (double x) noexcept { return x / std::sqrt (1.0 + x * x); }
            static double area (double x) noexcept { return std::sqrt (1.0 + x * x); }
        };
        struct Fold
        {
            static double at (double x) noexcept { return std::abs (x); }
            static double area (double x) noexcept { return 0.5 * x * std::abs (x); }
        };
        /** A curve between one sample and the next: the area under that piece of it, divided by how long the piece is. */
        template <typename Curve>
        struct Averaged
        {
            void start (double x) noexcept
            {
                last = x;
                lastArea = Curve::area (x);
            }
            double run (double x) noexcept
            {
                const auto area = Curve::area (x), step = x - last;
                const auto y = std::abs (step) < 1.0e-5 ? Curve::at (0.5 * (x + last)) : (area - lastArea) / step;
                last = x;
                lastArea = area;
                return y;
            }
            double last = 0.0, lastArea = Curve::area (0.0);
        };

        static constexpr double bias = 0.12; // pushes it a little to one side, as a real one is
        original::Twice<6> twice { original::twiceFilters };
        Averaged<Squash> early, late;
        Averaged<Fold> folding;
        double wakes = 0.05, dozes = 0.0, calm = 0.0, deep = 0.0, slow = 0.0, bright = 0.0; // shares of the way in one sample
        double loud = 0.0, low = 0.0, middle = 0.0, top = 0.0, still = 0.0;
    };

    //==============================================================================
    /** What the left and the right each have for themselves. */
    struct Side
    {
        void prepare (double sampleRate) noexcept
        {
            before.prepare (sampleRate);
            after.prepare (sampleRate);
            copies.prepare (sampleRate);
            reset();
        }
        void reset() noexcept
        {
            before.reset();
            after.reset();
            copies.reset();
            offset = dull1 = dull2 = 0.0;
        }
        Sting before, after; // the fuzz on its way to the wings, and the one behind them
        Quarter copies;
        double offset = 0.0, dull1 = 0.0, dull2 = 0.0;
    };

    /** What sets each insect apart: how much higher or lower it flies than the knob says (-1 to 1, as far as Swarm lets them), and how slowly
        it beats its wings once it has landed (Hz). */
    struct Nature { double higher, landed; };
    static constexpr std::array<Nature, (size_t) numInsects> natures { Nature { 0.0, 2.6 }, { -0.62, 3.4 }, { 0.55, 4.3 }, { -0.28, 2.1 }, { 0.87, 5.2 }, { -1.0, 3.8 }, { 0.31, 6.1 }, { 0.71, 2.9 }, { -0.83, 4.8 } };

    struct Insect
    {
        double phase = 0.0;                        // of its wings, 0 to 1
        double tuned = 0.0;                        // where your note would have them, in octaves above 1 Hz. 0: there was no note yet
        double dart = 0.0, dartTo = 0.0;
        int wait = 0;                              // steps until it darts off again
        double here = 0.0;                         // how much of it is there (Swarm)
        double orbit = 0.0;                        // how far round the lamp it is, in radians
        double pan = 0.0, hz = 0.0;
        double speed = 0.0, left = 0.0, right = 0.0, speedStep = 0.0, leftStep = 0.0, rightStep = 0.0; // these go in a straight line from step to step
    };

    /** Everything that's worked out once a step. */
    struct Controls
    {
        double wings = 0.0, court = 0.0, swarm = 0.0, flit = 0.0, lamp = 0.0, sting = 0.0, spread = 0.0, dusk = 0.0; // the smoothed knobs
        double stung = 0.0, drive = 1.0, fold = 0.0, dull = 1.0;
        double lastTo = 0.0, snapTo = 0.0, belowTo = 1.0, aboveTo = 1.0;
    };

    /** How much of the way to go in one step, to be most of the way there after a time. */
    double shareOfStep (double seconds) const noexcept { return 1.0 - std::exp (-stepSeconds / seconds); }

    //==============================================================================
    /** Once a step: where the knobs are, what the ear has heard, and what every insect does about it. A step is only listened to when it's
        over, so the size of a host's blocks can't matter. */
    void control (const KnobValues& k) noexcept
    {
        const auto isMoving = [this] (int knob) { return (moving >> knob & 1u) != 0; }; // by an LFO: then it comes in small steps already
        const auto shareFor = [&] (int knob) { return fresh ? 1.0 : shareOfStep (isMoving (knob) ? 0.003 : 0.03); };
        const auto follow = [&] (double& value, int knob) { value += ((double) k[(size_t) knob] - value) * shareFor (knob); };
        follow (now.wings, wings);
        follow (now.court, court);
        follow (now.swarm, swarm);
        follow (now.flit, flit);
        follow (now.lamp, lamp);
        follow (now.sting, sting);
        follow (now.spread, spread);
        follow (now.dusk, dusk);
        mixer.set (k[mix], k[volume], isMoving (mix), isMoving (volume));

        const auto top = std::exchange (loudest, 0.0);
        level += (top - level) * shareOfStep (top > level ? 0.004 : 0.17);
        const bool isOut = k[lightsOut] >= 0.5f; // then they settle
        dark += ((isOut ? 1.0 : 0.0) - dark) * (fresh ? 1.0 : shareOfStep (isOut ? 0.2 : 0.14));

        const auto octaves = std::log2 (3.0) + now.wings * std::log2 (5000.0 / 3.0);
        const auto many = insectCount (now.swarm), appears = shareFor (swarm);
        const auto bright = juce::jmin (1.0, 1.9 * level), lured = now.lamp * 3.2 * bright, restless = now.flit * now.flit * 2.1;
        const auto wide = now.spread * juce::jlimit (0.0, 1.0, (many - 1.0) * 0.8); // one alone stays in the middle
        const auto tunes = shareOfStep (0.055), darts = shareOfStep (0.05);
        auto together = 0.0;
        for (size_t i = 0; i < insects.size(); ++i)
        {
            auto& b = insects[i];
            b.here += (juce::jlimit (0.0, 1.0, many - (double) i) - b.here) * appears;
            together += b.here * b.here;

            // A courting pair of mosquitoes tune their wings to each other, his three beats against her two. Here they go to the nearest
            // half step of your note's own frequency.
            const auto own = octaves + octavesApart ((int) i, now.swarm);
            if (ear.hz > 0.0)
            {
                const auto step = 0.5 * ear.hz, goal = std::log2 (juce::jmax (1, original::nearest (std::pow (2.0, own) / step)) * step);
                b.tuned = b.tuned > 0.0 ? b.tuned + (goal - b.tuned) * tunes : goal;
            }

            if (--b.wait <= 0) // and off it darts, or back to where it was
            {
                const auto seconds = 0.09 + 0.75 * std::pow (chance.next(), 1.7);
                b.wait = original::nearest (seconds / stepSeconds * (1.25 - 0.75 * now.flit));
                b.dartTo = 0.0;
                if (chance.next() >= 0.3)
                {
                    b.dartTo = chance.next();
                    b.dartTo = (b.dartTo + chance.next() - 1.0) * 1.35;
                }
            }
            b.dart += (b.dartTo - b.dart) * darts;

            const auto meansTo = b.tuned > 0.0 ? own + (b.tuned - own) * now.court : own;
            auto pitch = meansTo + lured + b.dart * restless;
            pitch += (std::log2 (natures[i].landed) - pitch) * dark;
            b.hz = std::pow (2.0, pitch);
            const auto speed = juce::jmin (0.45, b.hz / rate);
            if (fresh)
                b.speed = speed;
            b.speedStep = (speed - b.speed) / stepLength;

            b.orbit += stepSeconds * (0.5 + 0.16 * (double) i) * (1.0 + 3.0 * now.flit) * (i % 2 == 0 ? 1.0 : -1.0);
            b.orbit -= original::twoPi * std::floor (b.orbit / original::twoPi);
            b.pan = juce::jlimit (-1.0, 1.0, std::sin (b.orbit) * wide);

            const auto show = [&] (Light first, double v) { lights[(size_t) first + i].store ((float) v, std::memory_order_relaxed); };
            show (beating, b.hz);
            show (there, b.here);
            show (darting, b.dart);
            show (circling, b.orbit);
            show (aside, b.pan);
            if (i == 0)
                show (meant, std::pow (2.0, meansTo));
        }
        const auto each = 1.0 / std::sqrt (together); // as loud as one, however many there are
        for (auto& b : insects)
        {
            const auto angle = (b.pan + 1.0) * juce::MathConstants<double>::pi / 4.0;
            const auto left = b.here * each * (std::cos (angle) * 1.414), right = b.here * each * (std::sin (angle) * 1.414);
            if (fresh)
            {
                b.left = left;
                b.right = right;
            }
            b.leftStep = (left - b.left) / stepLength;
            b.rightStep = (right - b.right) / stepLength;
        }

        now.stung = juce::jmin (1.0, 9.0 * now.sting);
        now.drive = std::pow (10.0, (6.0 + 34.0 * now.sting) / 20.0);
        now.fold = juce::jmin (0.96, 0.4 + 0.85 * now.sting);
        now.dull = original::shareAtHz (juce::jmin (0.45 * rate, 17000.0 * std::pow (0.042, now.dusk)), rate);

        // the keys, which fade over in 6 ms
        const auto which = rotaryIndex (k[notes], 3);
        now.belowTo = which == 2 ? 0.0 : 1.0;
        now.aboveTo = which == 0 ? 0.0 : 1.0;
        now.snapTo = rotaryIndex (k[beat], 2) == 1 ? 1.0 : 0.0;
        now.lastTo = rotaryIndex (k[order], 2) == 1 ? 1.0 : 0.0;
        if (std::exchange (fresh, false)) // a new pedal starts right at its settings
        {
            below = now.belowTo;
            above = now.aboveTo;
            snap = now.snapTo;
            last = now.lastTo;
        }

        lights[played].store (level > 0.012 ? (float) ear.hz : 0.0f, std::memory_order_relaxed);
        lights[brightness].store ((float) bright, std::memory_order_relaxed);
        lights[darkness].store ((float) dark, std::memory_order_relaxed);
    }

    /** One sample: what each side hears through the wings. */
    Two sound (const Two& guitar) noexcept
    {
        const auto half = 0.5 * (guitar[0] + guitar[1]);
        ear.hear (half);
        loudest = juce::jmax (loudest, std::abs (half));
        last += (now.lastTo - last) * quick;
        snap += (now.snapTo - snap) * quick;
        below += (now.belowTo - below) * quick;
        above += (now.aboveTo - above) * quick;

        const bool isStung = now.stung > 0.0005;
        for (size_t s = 0; s < sides.size(); ++s)
        {
            auto& side = sides[s];
            side.copies.run (isStung && last < 0.999 ? side.before.run (guitar[s], now.stung * (1.0 - last), now.drive, now.fold) : guitar[s]);
        }

        // Each insect sends one of its two notes more to the left and the other more to the right. `other` is how much of the second one is
        // still on the same side: with Spread at 10 nothing.
        const auto both = below * above, other = 1.0 - now.spread * both, even = 1.0 / std::sqrt (1.0 + other * other * both);
        Two out {};
        bool isLower = false;
        for (auto& b : insects)
        {
            isLower = ! isLower; // (every other one has its lower note on the left)
            b.speed += b.speedStep;
            b.phase += b.speed;
            if (b.phase >= 1.0)
                b.phase -= 1.0;
            b.left += b.leftStep;
            b.right += b.rightStep;
            if (b.here < 0.001)
                continue;
            auto c = std::cos (original::twoPi * b.phase), s = std::sin (original::twoPi * b.phase);
            if (snap > 0.001) // wings that open and shut at once
                for (auto* wave : { &c, &s })
                {
                    const auto steep = 4.5 * *wave;
                    *wave += (steep / std::sqrt (1.0 + steep * steep) - *wave) * snap;
                }
            const auto lower = [&] (const Side& side) { return (side.copies.straight * c - side.copies.turned * s) * below; };
            const auto upper = [&] (const Side& side) { return (side.copies.straight * c + side.copies.turned * s) * above; };
            const auto& [onLeft, onRight] = sides;
            out[0] += (isLower ? lower (onLeft) + other * upper (onLeft) : upper (onLeft) + other * lower (onLeft)) * even * b.left;
            out[1] += (isLower ? upper (onRight) + other * lower (onRight) : lower (onRight) + other * upper (onRight)) * even * b.right;
        }

        for (size_t s = 0; s < sides.size(); ++s)
        {
            auto& side = sides[s];
            side.offset += (out[s] - side.offset) * rumble;
            out[s] -= side.offset;
            if (isStung && last > 0.001)
                out[s] = side.after.run (out[s], now.stung * last, now.drive, now.fold);
            side.dull1 += (out[s] - side.dull1) * now.dull;
            side.dull2 += (side.dull1 - side.dull2) * now.dull;
            out[s] = side.dull2;
        }
        return out;
    }

    //==============================================================================
    double rate = 44100.0, stepSeconds = 0.0;
    int stepLength = 32; // everything but the sound itself is worked out once in 32 samples at 44.1 kHz, and as often at any other rate
    double quick = 0.0, rumble = 0.0; // shares of the way in one sample
    std::uint64_t moving = 0;
    int untilControl = 0;
    bool ready = false, fresh = true;
    Controls now;

    original::NoteEar ear;
    double loudest = 0.0, level = 0.0; // the loudest sample of this step, and how hard the guitar is played
    double dark = 0.0;                 // 0 to 1, while the lights are out
    std::array<Insect, (size_t) numInsects> insects;
    original::Chance chance { 67 };
    double below = 1.0, above = 1.0, snap = 0.0, last = 0.0; // how far each key is in, 0 to 1
    std::array<Side, 2> sides;
    original::MixAndVolume mixer;
    std::array<std::atomic<float>, (size_t) numLights> lights {};
};
} // namespace pe
