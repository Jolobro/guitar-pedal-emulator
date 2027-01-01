#pragma once

#include "OriginalParts.h"

#include <algorithm>
#include <array>
#include <utility>
#include <vector>

namespace pe
{
/** Fault Line: a distortion like an earthquake. Your guitar shakes the rock, and the ground on top of it distorts the way soil does: along
    strain / (1 + strain), the curve that engineers have used for it since Kondner (1963) and Hardin and Drnevich (1972).

        guitar -> Stick (the fault) -> first layer -> a note that the ground rings at -> second layer -> Depth -> Liquefy
               -> the waves (Distance) -> Aftershocks -> Mix, Volume

    It was designed on a listening page, and the user kept every sound of it: the tests hold this class to that page's engine
    (Tools/Originals2/engine.js), sample by sample at 44.1 kHz. Don't retune it. That engine was mono. Here the left and the right each have
    their own fault, ground and past, so that a stereo signal stays one. What listens to the guitar (how hard it's picked, how long it's been
    shaking) hears half the sum of both, and every chance is the same for both. With the same guitar on both sides it's exactly the page's sound. */
class FaultLine final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { magnitude, ground, depth, stick, distance, after, liquefy, mix, volume, strain, numKnobs };

    // What the knobs mean
    /** Richter's scale: one more is ten times the shaking. */
    static double magnitudeOf (double v) { return 4.0 + 3.5 * v; }
    static float magnitudeKnob (double m) { return (float) ((m - 4.0) / 3.5); }
    static double depthKm (double v) { return 2.0 * std::pow (330.0, v); }
    /** How long after the fast wave the strong one comes, and how far off that is: eight kilometres for every second. */
    static double waitSeconds (double v) { return 0.5 * v * v; }
    static double distanceKm (double v) { return 8.0 * waitSeconds (v); }

    static PedalInfo makeInfo()
    {
        using namespace original;
        std::vector<KnobSpec> knobs {
            { "Magnitude",   magnitudeKnob (5.6), [] (float v) { return juce::String (magnitudeOf (v), 1); } },
            { "Ground",      0.32f, [] (float v) { return v < 0.1f ? juce::String ("rock") : (v < 0.38f ? "gravel " : v < 0.68f ? "clay " : "lake bed ") + outOfTen (v); } },
            { "Depth",       0.2f, [] (float v) { return v < 0.01f ? juce::String ("surface") : juce::String (nearest (depthKm (v))) + " km"; } },
            { "Stick",       0.12f, outOfTen },
            { "Distance",    0.17f, [] (float v) { return v < 0.03f ? juce::String ("here") : juce::String (distanceKm (v), 1) + " km"; } },
            { "Aftershocks", 0.0f, orNone },
            { "Liquefy",     0.0f, outOfTen },
            mixSpec (1.0f),
            volumeSpec (-4.4f),
            holdSpec ("Strain"),
        };
        return withHelp ({ "faultline", "Fault Line", "Jonah Audio", juce::Colour (0xffd0803c), juce::Colour (0xff2a140c), std::move (knobs) },
                         { "how hard it shakes, on Richter's scale: one more is ten times as much. At 4 the windows rattle. At 7 there's nothing left of the shape of the note.",
                           "what it has to come through. Rock is stiff, tight and sharp until it breaks. An old lake bed gives way early, booms on one long note and sags the harder you hit it.",
                           "how deep under you it happens. Up here it's sharp and bright. From far down only the dark part of it reaches you.",
                           "how tight the fault is stuck. The sound only moves when it slips. A little keeps the hum out between notes. A lot makes it creak, sputter and stop dead.",
                           "an earthquake arrives twice: first a thin, fast wave, then the strong, slow one. Close by it only makes the sound wide. Further off you hear the pick, wait, and get hit.",
                           "after every strum come smaller ones, less and less often, out of the pieces of what you played.",
                           "keep shaking wet ground and it turns to liquid. The longer you dig in, the more everything sinks and sways. Stop, and it sets again.",
                           mixHelp, volumeHelp,
                           "while you hold it, the fault is locked. It creaks, and nothing you play gets out. Let go and all of it comes out at once." });
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int) override
    {
        rate = newSampleRate;
        stepLength = juce::jmax (1, original::nearest (64.0 * rate / 44100.0));
        stepSeconds = stepLength / rate;
        traceLength = juce::jmax (1, original::nearest (traceSeconds * rate));

        const auto fine = 4.0 * rate;
        shares.rise = original::shareLike44k (0.02, rate);
        shares.fall = 5.0 / rate;
        shares.quick = original::shareIn (0.004, rate);
        shares.heavy = original::shareIn (0.03, rate);
        shares.light = original::shareIn (0.26, rate);
        shares.slip = original::shareLike44k (0.24, rate);
        shares.bite = original::shareAtHz (850.0, fine);
        shares.still = original::shareAtHz (18.0, rate);
        shares.pivot = original::shareAtHz (1250.0, rate);
        shares.split = original::shareAtHz (950.0, rate);
        shares.roll = original::shareAtHz (300.0, rate);

        const auto lengthFor = [this] (double seconds) { return (int) std::ceil (seconds * rate); };
        for (size_t side = 0; side < 2; ++side)
        {
            past[side].assign ((size_t) juce::nextPowerOfTwo (lengthFor (9.0)), 0.0f);
            mud[side].assign ((size_t) juce::nextPowerOfTwo (lengthFor (0.6)), 0.0f);
            store[side].assign ((size_t) lengthFor (8.0), 0.0f);
        }
        ear.prepare (rate);
        mixer.prepare (rate);
        reset();
    }

    void reset() override
    {
        now = {};
        soil = {};
        fresh = true;
        untilControl = 0;
        ear.reset();
        chance = original::Chance (53);
        env = shake = sag = 0.0;
        sides[0] = {};
        sides[1] = {};
        alike = true;
        waves = {};
        columnAt = 0;
        span = spanStep = 0.0;
        for (size_t side = 0; side < 2; ++side)
        {
            std::fill (past[side].begin(), past[side].end(), 0.0f);
            std::fill (mud[side].begin(), mud[side].end(), 0.0f);
        }
        write = mudAt = 0;
        pressure = sway = sinkAt = wet = 0.0;
        lag = lagStep = wave = 0.0;
        shocks.fill ({});
        kept = 0;
        held = wasHeld = false;
        strained = locked = creak = 0.0;
        creakAt = 0;
        slam = {};
        slamAge = dropSize = drop = 0.0;
        peak = 0.0;
        peakOf = 0;
        mixer.reset();
        trace.clear();
        news.clear();
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (past[0].empty() || block.getNumChannels() == 0)
            return;
        const juce::ScopedNoDenormals calm; // (what dies away gets so small that it would slow the processor down)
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
            if (right == nullptr)
                left[i] = (float) mixer.of (guitar[0], 0.5 * (heard[0] + heard[1]));
            else
            {
                left[i] = (float) mixer.of (guitar[0], heard[0]);
                right[i] = (float) mixer.of (guitar[1], heard[1]);
            }
        }
    }

    /** What the filters round the two distortions hold up: 3.2 samples below 2 kHz, and the averaging in them another quarter. */
    int latencySamples() const override { return 3; }

    //==============================================================================
    using Trace = original::Stream<256>;
    using Happened = original::Happenings<24>;
    /** What the panel draws: how hard it shakes (0 to about 0.5), how liquid the ground is (0 to 1) and the strain on the fault (0 to 1, and 0
        when it isn't held). Then what has happened (News), and what the seismograph writes down: the loudest sample of every traceSeconds. */
    enum Light { shaking = 0, liquid, tension, newsAt, traceAt = newsAt + Happened::numLights, numLights = traceAt + Trace::numLights };
    /** A strum (and how hard it was), an aftershock that starts (how strong, and on which side, -1 to 1), and the big one when Strain is let go
        (how much of it there was). */
    enum News { strum = 0, aftershock, bigOne };
    static constexpr double traceSeconds = 128.0 / 44100.0;
    float light (int index) const override
    {
        if (index >= traceAt)
            return index < numLights ? trace.light (index - traceAt) : 0.0f;
        if (index >= newsAt)
            return news.light (index - newsAt);
        return index >= 0 ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f;
    }

private:
    using Two = std::array<double, 2>; // left and right
    static double blend (double a, double b, double t) noexcept { return a + (b - a) * t; }

    //==============================================================================
    /** One layer of ground giving way. Soil does it along strain / (1 + strain), and rock stays stiff until it breaks; `rock` says how
        much of it is rock. What comes out is averaged from one sample to the next (the area under the curve between them, divided by the
        way from one to the other), which keeps the hard corners from folding back into wrong notes. */
    class Layer
    {
    public:
        static double give (double x, double rock) noexcept { return (1.0 - rock) * x / (1.0 + std::abs (x)) + rock * juce::jlimit (-1.0, 1.0, x); }

        /** Where it is before the first sample. */
        void lean (double x) noexcept { last = x; }
        /** Before the first sample with another kind of ground. */
        void turn (double rock) noexcept { area = areaTo (last, rock); }

        double run (double x, double rock) noexcept
        {
            const auto reached = areaTo (x, rock), way = x - last;
            const auto y = std::abs (way) < 1.0e-5 ? give (0.5 * (x + last), rock) : (reached - area) / way;
            last = x;
            area = reached;
            return y;
        }

    private:
        static double areaTo (double x, double rock) noexcept
        {
            const auto size = std::abs (x);
            return (1.0 - rock) * (size - std::log (1.0 + size)) + rock * (size < 1.0 ? 0.5 * size * size : size - 0.5);
        }
        double last = 0.0, area = 0.0;
    };

    /** A resonance whose pitch can be moved: what's left of a sound round one frequency, as strong as it went in. */
    class Ring
    {
    public:
        void tune (double hz, double q, double sampleRate) noexcept
        {
            const auto g = std::tan (juce::MathConstants<double>::pi * juce::jmin (0.45, hz / sampleRate));
            k = 1.0 / q;
            a1 = 1.0 / (1.0 + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        double run (Two& state, double in) const noexcept
        {
            const auto v3 = in - state[1], v1 = a1 * state[0] + a2 * v3, v2 = state[1] + a2 * state[0] + a3 * v3;
            state[0] = 2.0 * v1 - state[0];
            state[1] = 2.0 * v2 - state[1];
            return v1 * k;
        }

    private:
        double k = 1.0, a1 = 0.0, a2 = 0.0, a3 = 0.0;
    };

    //==============================================================================
    static constexpr int columnLength = 8192;

    /** What the left and the right each have of their own. */
    struct Side
    {
        original::Twice<6> twice { original::twiceFilters };
        original::Twice<4> again { original::twiceAgainFilters }; // both layers run at four times the rate
        double at = 0.0;                                          // where the fault is
        bool slipping = false;
        Layer first, second;
        double low = 0.0, edge = 0.0, back = 0.0, low2 = 0.0, top = 0.0, still = 0.0;
        std::array<double, (size_t) columnLength> column {};      // the sound on its way through the ground and back
        Two boom {}, dip {};
        double tilt = 0.0, deep1 = 0.0, deep2 = 0.0, murk = 0.0;
    };
    /** What each side hears of the waves. (These differ even when the same is played on both.) */
    struct Waves { double thin = 0.0, strong = 0.0, roll = 0.0; };

    /** Where one of the four samples in a sample is written in the column, and the two that it finds coming back. */
    struct Echo
    {
        size_t write, before, next;
        double between;
    };

    /** A piece of what was played, breaking loose again. */
    struct Shock
    {
        int wait = 0, left = 0, length = 1; // in samples: until it starts, until it's over, and altogether
        double at = 0.0, step = 1.0;        // where in the past it is, and how fast it goes
        Two gains {}, dull {};
        double tone = 1.0;
        float size = 0.0f, side = 0.0f;
    };

    /** Everything about the ground that's worked out once a step. */
    struct Ground
    {
        double rock = 1.0, lean = 0.1, atRest = 0.0, first = 1.0, second = 1.0, level = 1.0;
        double tight = 0.0, sharp = 0.0, under = 0.0, over = 0.0;
        double holds = 0.0, dull = 0.0, even = 1.0, booms = 0.0, hollow = 0.0, shine = 0.0, sags = 0.0;
        Ring boom, dip;
        double sticks = 0.0, grip = 0.0, rests = 0.0;
        double depth = 1.0, steep = 0.0;
        double wetTo = 0.0, sinkStep = 0.0, murky = 1.0;
    };

    //==============================================================================
    /** Once a step: what the knobs, the shaking and the strain make of the ground. */
    void control (const KnobValues& k) noexcept
    {
        const auto isMoving = [this] (int knob) { return (moving >> knob & 1u) != 0; }; // by an LFO: then it comes in small steps already
        const auto shareOfStep = [this] (double seconds) { return 1.0 - std::exp (-stepSeconds / seconds); };
        const auto follow = [&] (double& value, double wanted, int knob) { value += (wanted - value) * (fresh ? 1.0 : shareOfStep (isMoving (knob) ? 0.003 : 0.03)); };
        follow (now.magnitude, magnitudeOf (k[magnitude]), magnitude);
        follow (now.soft, k[ground], ground);
        follow (now.depth, k[depth], depth);
        follow (now.stick, k[stick], stick);
        follow (now.distance, k[distance], distance);
        follow (now.after, k[after], after);
        follow (now.liquefy, k[liquefy], liquefy);
        mixer.set (k[mix], k[volume], isMoving (mix), isMoving (volume));
        held = k[strain] >= 0.5f;

        // Magnitude is Richter's: one more is ten times the shaking
        const auto fine = 4.0 * rate, soft = now.soft, power = std::pow (10.0, now.magnitude - 4.0);
        auto& g = soil;
        g.rock = std::pow (1.0 - soft, 1.6);
        g.lean = 0.1 + 0.14 * soft;
        g.atRest = Layer::give (g.lean, g.rock);
        g.first = 1.7 * std::pow (power, 0.56);
        g.second = (0.95 + 0.5 * soft) * std::pow (power, 0.44 - 0.1 * soft);
        g.level = std::pow (10.0, juce::jlimit (0.0, 1.0, 5.0 - now.magnitude) * 0.22 + 0.3 * std::pow (soft, 1.5));
        for (auto& s : sides)
        {
            if (fresh)
                s.first.lean (g.lean); // (or it would begin with a thump)
            s.first.turn (g.rock);
            s.second.turn (g.rock);
        }
        g.tight = original::shareAtHz (blend (120.0, 40.0, soft), fine);
        g.sharp = blend (0.75, 0.05, soft);
        g.under = original::shareAtHz (blend (110.0, 28.0, soft), fine);
        g.over = original::shareAtHz (blend (9500.0, 5200.0, soft), fine);

        // A layer of ground on top of the rock rings at one long note and its odd overtones, and the softer the longer. Shaken
        // harder, it gets softer still, and sags.
        g.holds = 0.1 + 0.42 * std::pow (soft, 1.3);
        const auto hum = 400.0 * std::pow (76.0 / 400.0, soft), longer = 1.0 + 0.5 * soft * soft * shake;
        const auto spanTo = juce::jmin (columnLength - 192.0, fine / (2.0 * hum) * longer);
        spanStep = fresh ? 0.0 : (spanTo - span) / stepLength;
        if (fresh)
            span = spanTo;
        g.dull = original::shareAtHz (blend (5200.0, 1500.0, soft), fine);
        g.even = 1.0 - 0.4 * g.holds;
        g.booms = 1.7 * std::pow (soft, 1.8);
        g.boom.tune (hum / longer, 5.0, rate);
        g.dip.tune (480.0 * std::pow (2.1, soft), 0.75, rate);
        g.hollow = 0.26 + 0.2 * std::sin (juce::MathConstants<double>::pi * soft);
        g.shine = 0.95 * std::pow (0.4, soft);
        g.sags = 0.55 * soft;

        // The fault: how much strain it takes before it slips
        g.sticks = juce::jmax (juce::jmin (1.0, now.stick * 24.0), locked);
        g.grip = std::pow (10.0, (-60.0 + 45.0 * now.stick) / 20.0) + 0.1 * locked;
        g.rests = g.grip * 0.18;
        g.depth = original::shareAtHz (juce::jmin (rate * 0.45, 12500.0 * std::pow (0.075, now.depth)), rate);
        g.steep = juce::jmin (1.0, now.depth * 1.6);

        lagStep = (waitSeconds (now.distance) * rate - lag) * shareOfStep (0.09) / stepLength;

        // Long shaking turns soaked ground to liquid
        const auto stirred = juce::jmin (1.0, env * 2.6);
        pressure += (stirred * (1.0 - pressure) / 1.5 - (1.0 - stirred) * pressure / 1.1) * stepSeconds;
        const auto flows = juce::jlimit (0.0, 1.0, pressure * 1.35 - 0.18) * now.liquefy;
        sway += stepSeconds;
        const auto sinks = -flows * (2.6 + 1.9 * std::sin (sway * 4.1) + 1.2 * std::sin (sway * 7.7 + 1.0)); // semitones
        g.sinkStep = 1.0 - std::pow (2.0, sinks / 12.0);
        g.wetTo = juce::jmin (1.0, flows * 2.4);
        g.murky = original::shareAtHz (12000.0 * std::pow (0.1, flows), rate);

        pull (shareOfStep (1.5));
        fresh = false;

        const auto show = [this] (Light which, double v) { lights[(size_t) which].store ((float) v, std::memory_order_relaxed); };
        show (shaking, env);
        show (liquid, wet);
        show (tension, held ? strained : 0.0);
    }

    /** Strain, once a step: it builds up while it's held, and then all of it goes at once. */
    void pull (double grows) noexcept
    {
        if (held)
        {
            if (! wasHeld)
            {
                kept = 0;
                strained = 0.0;
            }
            strained += (1.0 - strained) * grows;
        }
        else if (wasHeld && kept > 0)
        {
            // what was stored comes out in slabs, one on top of the other: the longer it was held, the more of them
            const auto seconds = kept / rate;
            slam.voices = juce::jlimit (1, maxSlabs, original::nearest (seconds / 0.24));
            slam.at = 0;
            slam.length = original::nearest (juce::jmin (2.8, 0.7 + 0.55 * seconds) * rate);
            slam.size = 1.5 / std::sqrt ((double) slam.voices) * (0.5 + 0.5 * strained);
            slamAge = 0.0;
            dropSize = 0.3 * strained;
            drop = 0.0;
            news.add ((float) bigOne, (float) strained, 0.0f);
            breakAgain (1.0, 0.45 + 0.5 * strained);
        }
        else
            strained *= std::exp (-stepSeconds / 0.5);
        wasHeld = held;
    }

    /** After every shock come smaller ones, less and less often: Omori's law, 1 / (c + t). Each is a piece of what was played. */
    void breakAgain (double force, double amount) noexcept
    {
        const auto count = original::nearest (2.0 + 8.0 * amount), start = write - original::nearest (0.006 * rate);
        for (int i = 1; i <= count; ++i)
        {
            // one that's free, or else the one that would have been the last to start
            auto k = std::find_if (shocks.begin(), shocks.end(), [] (const Shock& s) { return s.left <= 0; });
            if (k == shocks.end())
            {
                k = std::max_element (shocks.begin(), shocks.end(), [] (const Shock& a, const Shock& b) { return a.wait < b.wait; });
                if (k->wait <= 0)
                    return;
            }
            // (every chance in the page's order)
            const auto when = 0.09 + 0.17 * (std::exp ((i - 0.5 * chance.next()) / 3.1) - 1.0);
            const auto size = -2.5 - 1.25 * i + 5.0 * std::log (1.0 - chance.next() * 0.98) * 0.6; // dB
            const bool deep = chance.next() < 0.36;
            const auto side = juce::jlimit (-1.0, 1.0, (chance.next() * 2.0 - 1.0) * 1.2), angle = (side + 1.0) * juce::MathConstants<double>::pi / 4.0;
            const auto gain = juce::jmin (1.0, amount * 1.4) * std::pow (10.0, size / 20.0) * (0.6 + 0.4 * force);
            const auto one = chance.next(), two = chance.next();
            k->wait = juce::jmax (1, original::nearest (when * rate));
            k->step = deep ? 0.5 : 1.0;
            k->length = k->left = original::nearest ((0.07 + 0.24 * one * two + (deep ? 0.1 : 0.0)) * rate);
            k->at = start + original::nearest (juce::jmin (when * 0.5, 0.3) * chance.next() * rate);
            k->gains = { gain * std::cos (angle) * 1.414, gain * std::sin (angle) * 1.414 };
            k->dull = {};
            k->tone = original::shareAtHz (deep ? 1500.0 : 1400.0 + 3800.0 * chance.next(), rate);
            k->size = (float) gain;
            k->side = (float) side;
        }
    }

    /** A fault under strain creaks, faster and faster. */
    double groan() noexcept
    {
        creak *= 1.0 - 900.0 / rate;
        if (held && --creakAt <= 0)
        {
            creakAt = original::nearest (rate / (4.0 + 74.0 * strained * strained) * (0.6 + 0.8 * chance.next()));
            const auto way = chance.next() < 0.5 ? -1.0 : 1.0;
            creak = way * (0.05 + 0.16 * strained * chance.next());
        }
        if (std::abs (creak) < 1.0e-5)
            creak = 0.0;
        return creak * locked;
    }

    /** Everything that was played while it was held, all at once. */
    void rupture (Two& in) noexcept
    {
        const auto size = slam.size * std::pow (1.0 - (double) slam.at / slam.length, 0.8);
        for (size_t side = 0; side < 2; ++side)
        {
            auto sum = 0.0;
            for (int i = 0; i < slam.voices; ++i)
                if (const auto at = (int) ((double) i * kept / slam.voices) + slam.at; at < kept)
                    sum += (double) store[side][(size_t) at];
            in[side] += sum * size;
        }
        if (++slam.at >= slam.length)
            slam.voices = 0;
    }

    //==============================================================================
    /** One sample, left and right. */
    Two sound (const Two& guitar) noexcept
    {
        const auto& g = soil;
        if (alike && ! juce::exactlyEqual (guitar[0], guitar[1]))
        {
            alike = false; // from here on each side goes its own way
            sides[1] = sides[0];
        }
        const auto both = 0.5 * (guitar[0] + guitar[1]), size = std::abs (both);
        ear.hear (both);
        if (ear.force > 0.0)
        {
            news.add ((float) strum, (float) ear.force, 0.0f);
            if (now.after > 0.01 && ! held)
                breakAgain (ear.force, now.after);
        }
        env += (size - env) * (size > env ? shares.rise : shares.fall);
        shake += (juce::jmin (1.0, env * 2.4) - shake) * shares.quick;

        // Held, the fault is locked: nothing gets out but creaking, and everything that's played is stored
        locked += ((held ? 1.0 : 0.0) - locked) * shares.quick;
        if (held && kept < (int) store[0].size())
        {
            for (size_t side = 0; side < 2; ++side)
                store[side][(size_t) kept] = (float) guitar[side];
            ++kept;
        }
        auto in = guitar;
        if (locked > 0.0005 || std::abs (creak) > 0.0)
        {
            const auto creaks = groan();
            for (auto& v : in)
                v = v * (1.0 - 0.55 * locked) + creaks;
        }
        if (slam.voices > 0)
            rupture (in);

        sag += (shake - sag) * (shake > sag ? shares.heavy : shares.light);
        const auto drive = g.first * (1.0 - g.sags * sag), level = g.level * (1.0 - 0.4 * g.sags * sag);
        std::array<Echo, 4> echoes;
        for (auto& e : echoes)
        {
            span += spanStep * 0.25;
            const auto at = columnAt - span, whole = std::floor (at);
            const auto i = (int) whole;
            e = { (size_t) columnAt, (size_t) (i & (columnLength - 1)), (size_t) ((i + 1) & (columnLength - 1)), at - whole };
            columnAt = (columnAt + 1) & (columnLength - 1);
        }
        Two y {};
        for (size_t side = 0; side < 2; ++side)
            y[side] = side > 0 && alike ? y[0] : breakUp (sides[side], in[side], drive, level, echoes);

        // Liquid ground: two voices take turns to read the last moment, a little too slowly, so the pitch sinks
        wet += (g.wetTo - wet) * shares.quick;
        const auto grain = 0.09 * rate;
        const bool isWet = wet > 0.001;
        auto turn = 0.0, other = 0.0, share = 0.0;
        if (isWet)
        {
            turn = sinkAt + g.sinkStep / grain;
            turn -= std::floor (turn);
            sinkAt = turn;
            other = turn < 0.5 ? turn + 0.5 : turn - 0.5;
            share = juce::square (std::sin (juce::MathConstants<double>::pi * turn));
        }
        const auto mudMask = (int) mud[0].size() - 1;
        for (size_t side = 0; side < 2; ++side)
        {
            auto* line = mud[side].data();
            line[mudAt] = (float) y[side];
            if (! isWet)
                continue;
            auto& s = sides[side];
            const auto sunk = original::readRing (line, mudMask, mudAt, 3.0 + turn * grain) * share + original::readRing (line, mudMask, mudAt, 3.0 + other * grain) * (1.0 - share);
            s.murk += (sunk - s.murk) * g.murky;
            y[side] = blend (y[side], s.murk * 1.15, wet);
        }
        mudAt = (mudAt + 1) & mudMask;

        // the drop when the big one goes
        if (dropSize > 0.0004)
        {
            dropSize *= 1.0 - 2.1 / rate;
            drop += (29.0 + 58.0 * std::exp (-slamAge * 3.4)) / rate;
            if (drop >= 1.0)
                drop -= 1.0;
            const auto thud = std::sin (original::twoPi * drop) * dropSize;
            for (auto& v : y)
                v += thud;
        }
        slamAge += 1.0 / rate;

        const auto mask = (int) past[0].size() - 1;
        for (size_t side = 0; side < 2; ++side)
        {
            auto* line = past[side].data();
            line[write] = (float) y[side];
            line[(write + 1) & mask] = line[(write + 2) & mask] = (float) y[side]; // (see arrive())
        }
        arrive (y, mask);

        for (auto& k : shocks)
        {
            if (k.left <= 0)
                continue;
            if (k.wait > 0)
            {
                if (--k.wait == 0)
                    news.add ((float) aftershock, k.size, k.side);
                continue;
            }
            const auto gone = 1.0 - (double) k.left / k.length, whole = std::floor (k.at), f = k.at - whole;
            const auto shape = juce::jmin (1.0, gone * k.length / (0.002 * rate)) * std::pow (1.0 - gone, 1.4);
            const auto i = (int) whole;
            for (size_t side = 0; side < 2; ++side)
            {
                const auto& line = past[side];
                const auto piece = ((double) line[(size_t) (i & mask)] * (1.0 - f) + (double) line[(size_t) ((i + 1) & mask)] * f) * shape;
                k.dull[side] += (piece - k.dull[side]) * k.tone;
                y[side] += k.dull[side] * k.gains[side];
            }
            k.at += k.step;
            --k.left;
        }
        write = (write + 1) & mask;

        const auto out = blend (1.0, 0.3 + 0.35 * strained, locked) * (slam.voices > 0 ? 1.0 + 0.75 * (1.0 - (double) slam.at / slam.length) : 1.0);
        for (auto& v : y)
            v *= out;

        if (const auto middle = 0.5 * (y[0] + y[1]); std::abs (middle) > std::abs (peak))
            peak = middle;
        if (++peakOf >= traceLength)
        {
            trace.add ((float) peak);
            peak = 0.0;
            peakOf = 0;
        }
        return y;
    }

    /** One sample of one side: through the fault, both layers, and the way that each kind of ground sounds up here. */
    double breakUp (Side& s, double in, double drive, double level, const std::array<Echo, 4>& echoes) const noexcept
    {
        const auto& g = soil;
        const auto halves = s.twice.up (in);
        const auto one = s.again.up (halves[0]), two = s.again.up (halves[1]); // (one filter for both: they're one after the other in the same stream)
        std::array<double, 4> four { one[0], one[1], two[0], two[1] };
        for (size_t i = 0; i < 4; ++i)
        {
            auto u = four[i];
            if (g.sticks > 0.0005)
            {
                const auto apart = u - s.at;
                if (std::abs (apart) > g.grip)
                    s.slipping = true;
                if (s.slipping)
                {
                    s.at += (u - (apart > 0.0 ? g.rests : apart < 0.0 ? -g.rests : 0.0) - s.at) * shares.slip;
                    if (std::abs (u - s.at) <= g.rests * 1.25)
                        s.slipping = false;
                }
                u = blend (u, s.at, g.sticks);
            }
            else
                s.at = u;
            s.low += (u - s.low) * g.tight;
            u -= s.low;
            s.edge += (u - s.edge) * shares.bite;
            u += g.sharp * (u - s.edge);
            const auto broken = s.first.run (u * drive + g.lean, g.rock) - g.atRest;

            const auto& e = echoes[i];
            s.back += (s.column[e.before] * (1.0 - e.between) + s.column[e.next] * e.between - s.back) * g.dull;
            const auto rings = broken - g.holds * s.back;
            s.column[e.write] = rings;

            auto z = rings * g.even;
            s.low2 += (z - s.low2) * g.under;
            z -= s.low2;
            s.top += (z - s.top) * g.over;
            four[i] = s.second.run (s.top * g.second, g.rock);
        }
        const auto early = s.again.down (four[0], four[1]), late = s.again.down (four[2], four[3]);
        auto y = s.twice.down (early, late);
        s.still += (y - s.still) * shares.still;
        y -= s.still;

        // soft ground booms, all of it is a little hollow, and hard ground shines
        y += g.booms * g.boom.run (s.boom, y);
        y -= g.hollow * g.dip.run (s.dip, y);
        s.tilt += (y - s.tilt) * shares.pivot;
        y = (s.tilt + g.shine * (y - s.tilt)) * level;
        s.deep1 += (y - s.deep1) * g.depth;
        s.deep2 += (s.deep1 - s.deep2) * g.depth;
        return blend (s.deep1, s.deep2, g.steep) * 0.22;
    }

    /** It arrives twice: first the thin, fast wave, then the slow, strong one, an eighth of a second later for every kilometre, and after
        that one that rolls along the ground. The strong one comes a little early on the left and a little late on the right.
        (One that comes at once is read on a curve that looks two samples ahead. Those hold the newest sample until then. On the page they held what
        was played about twelve seconds ago, which could be heard faintly with Distance hardly open.) */
    void arrive (Two& y, int mask) noexcept
    {
        lag += lagStep;
        const auto apart = juce::jmin (1.0, lag / (0.004 * rate));
        if (apart <= 0.0005)
            return;
        wave += 0.7 / rate;
        if (wave >= 1.0)
            wave -= 1.0;
        static constexpr Two strongAt { 0.84, 1.16 }, rollAt { 2.05, 2.35 }, rollWay { 1.0, -1.0 };
        const auto drift = std::sin (original::twoPi * wave) * 0.0016 * rate, rolls = juce::jmin (1.0, lag / (0.05 * rate)) * 0.62, keeps = 1.0 - 0.55 * apart;
        for (size_t side = 0; side < 2; ++side)
        {
            auto& w = waves[side];
            const auto* line = past[side].data();
            w.thin += (y[side] - w.thin) * shares.split;
            const auto early = (y[side] - w.thin) * 0.55 * apart, strong = original::readRing (line, mask, write, strongAt[side] * lag);
            w.strong += (strong - w.strong) * shares.split;
            w.roll += (original::readRing (line, mask, write, rollAt[side] * lag + 0.0016 * rate + rollWay[side] * drift) - w.roll) * shares.roll;
            y[side] = early + w.strong + (strong - w.strong) * keeps + w.roll * rolls;
        }
    }

    //==============================================================================
    double rate = 44100.0, stepSeconds = 0.0;
    int stepLength = 64, traceLength = 128; // everything but the sound itself is worked out once in 64 samples at 44.1 kHz, and as often at any other rate
    std::uint64_t moving = 0;
    int untilControl = 0;
    bool fresh = true;
    struct { double rise, fall, quick, heavy, light, slip, bite, still, pivot, split, roll; } shares {}; // of the way, in one sample (slip and bite: in a quarter of one)
    struct { double magnitude = 0.0, soft = 0.0, depth = 0.0, stick = 0.0, distance = 0.0, after = 0.0, liquefy = 0.0; } now; // the knobs, smoothed
    Ground soil;

    original::PickEar ear;
    original::Chance chance { 53 };
    double env = 0.0, shake = 0.0, sag = 0.0; // how loud the guitar is, how hard that shakes the ground (0 to 1), and how far it has sagged

    std::array<Side, 2> sides;
    bool alike = true; // the left and the right have been the same so far: then one works for both
    std::array<Waves, 2> waves;
    int columnAt = 0;
    double span = 0.0, spanStep = 0.0; // how long the way through the ground and back is, in quarters of a sample

    std::array<std::vector<float>, 2> past, mud, store; // all that came up here, the same before it turned to liquid, and what Strain keeps
    int write = 0, mudAt = 0, kept = 0;
    double pressure = 0.0, sway = 0.0, sinkAt = 0.0, wet = 0.0;
    double lag = 0.0, lagStep = 0.0, wave = 0.0; // how late the strong wave is, in samples

    static constexpr int numShocks = 12, maxSlabs = 10;
    std::array<Shock, (size_t) numShocks> shocks;

    bool held = false, wasHeld = false;
    double strained = 0.0, locked = 0.0, creak = 0.0;
    int creakAt = 0;
    struct { int voices = 0, at = 0, length = 1; double size = 0.0; } slam; // what was stored, coming out (voices: 0 when nothing is)
    double slamAge = 0.0, dropSize = 0.0, drop = 0.0;

    original::MixAndVolume mixer;
    double peak = 0.0;
    int peakOf = 0;
    Trace trace;
    Happened news;
    std::array<std::atomic<float>, (size_t) newsAt> lights {};
};
} // namespace pe
