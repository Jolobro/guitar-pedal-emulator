#pragma once

#include "OriginalParts.h"

#include <utility>

namespace pe
{
/** Wax & Wane: a phaser that takes a lava lamp literally. A phaser turns parts of a sound round until they cancel against the sound itself,
    which leaves gaps in it, and then it moves the gaps. Here every piece of wax carries a gap of its own: bass at the foot of the lamp,
    treble at the top. There's a lamp for each ear.

        guitar -> the wax, one piece after another -> the shine under each piece -> Mix, Volume
          |         ^        '- Glow: round again -'
          '--> how hard do you play? -> the bulb (Bulb) -> how fast the wax goes, and how high

    With all the wax in one lump it's exactly the classic circuit: so many equal stages on one sweep. In that circuit gaps can't pass each
    other, they turn back. So when the lump breaks up (Apart), each piece becomes a little phaser of its own, one after the other, and then
    they rise and sink right through each other.

    It was designed on a listening page, and the user kept every sound of it: the tests hold this class to that page's engine
    (Tools/Originals3/engine.js), sample by sample at 44.1 kHz. Don't retune it. That engine heard one guitar. Here the two sides of a stereo
    signal stay apart, each with its own lamp. With the same guitar on both sides it's exactly the page's sound. It holds nothing up: not by
    a single sample. */
class WaxAndWane final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { wax, heat, rise, height, apart, glow, bulb, lamps, mix, volume, hear, shake, numKnobs };
    enum Hear { around, throughIt, inside };

    // What the knobs mean
    static constexpr int numPieces = 8, numDrops = 16, numParts = numPieces + numDrops; // drops: what shaking makes of the wax
    static constexpr double footHz = 65.0, octavesTall = 6.9;
    static double hzAt (double place) { return footHz * std::pow (2.0, octavesTall * place); }
    static double pieceCount (double v) { return 1.0 + (numPieces - 1) * v; }
    static float waxKnob (int pieces) { return (float) ((pieces - 1) / 7.0); }
    /** How long the wax takes to go up and down once: half a minute to a tenth of a second. */
    static double roundSeconds (double v) { return 30.0 * std::pow (1.0 / 300.0, v); }
    static float heatKnob (double seconds) { return (float) (std::log (30.0 / seconds) / std::log (300.0)); }

    static PedalInfo makeInfo()
    {
        using namespace original;
        std::vector<KnobSpec> knobs {
            { "Wax", waxKnob (4), [] (float v)
              {
                  static const std::array<const char*, (size_t) numPieces> words { "one", "two", "three", "four", "five", "six", "seven", "eight" };
                  const auto n = pieceCount (v);
                  const auto whole = nearest (n);
                  return std::abs (n - whole) < 0.06 ? juce::String (words[(size_t) (whole - 1)]) : juce::String (n, 1);
              } },
            { "Heat", heatKnob (5.0), [] (float v)
              {
                  const auto s = roundSeconds (v);
                  return s < 0.995 ? juce::String (nearest (1000.0 * s)) + " ms" : (s < 9.95 ? juce::String (s, 1) : juce::String (nearest (s))) + " s";
              } },
            { "Rise",   0.5f,  [] (float v) { return v < 0.01f ? juce::String ("still") : outOfTen (v); } },
            { "Height", 0.48f, [] (float v)
              {
                  const auto hz = hzAt (v);
                  return hz < 995.0 ? juce::String (5 * nearest (hz / 5.0)) + " Hz" : juce::String (hz / 1000.0, 1) + " kHz";
              } },
            { "Apart",  0.0f,  [] (float v) { return v < 0.01f ? juce::String ("one lump") : outOfTen (v) + (v < 0.56f ? "" : " loose"); } },
            { "Glow",   0.4f,  orNone },
            { "Bulb",   0.0f,  [] (float v) { return v < 0.01f ? juce::String ("always on") : outOfTen (v); } },
            { "Lamps",  0.35f, [] (float v) { return v < 0.01f ? juce::String ("in step") : v > 0.99f ? juce::String ("opposite") : outOfTen (v); } },
            mixSpec (1.0f),
            volumeSpec (0.5f),
            { "You hear", 0.0f, {} },
            holdSpec ("Shake"),
        };
        knobs[hear].rotaryNames = { "Around it", "Through it", "Inside it" };
        knobs[hear].format = [names = knobs[hear].rotaryNames] (float v) { return names[(size_t) rotaryIndex (v, (int) names.size())]; };
        return withHelp ({ "waxandwane", "Wax & Wane", "Jonah Audio", juce::Colour (0xffe6c88c), juce::Colour (0xff3b1710), std::move (knobs) },
                         { "how many pieces there are, one to eight. Each one carries its own gap through your sound, so more wax means a richer swirl.",
                           "how fast the wax goes up and down. Cold, it takes half a minute for one trip. At the top it boils.",
                           "how far it travels. At ten it goes from the lowest bass at the foot of the lamp to the treble at the top.",
                           "where in the lamp it hangs. Low is dark and thick, high is thin and glassy. With Rise at zero you can move it by hand.",
                           "in one lump it's the classic seventies phaser, exactly. Turn it up and the lump breaks. By five the pieces take turns, and past that each one goes its own way.",
                           "how much the wax shines. What sits just below each gap gets louder, from a soft shimmer to a whistle. All the way up, one lump sings along by itself.",
                           "lets your hand light the bulb. Dig in and the wax shoots up and races. Play softly and it hardly stirs.",
                           "how far the left lamp and the right one are out of step. At ten, one rises while the other sinks.",
                           "all the way up is the deepest. Turn it down to let your plain guitar back in.", volumeHelp,
                           "around the wax you get the gaps, which is what a phaser does. Through it, the pitch bends like a warped record. Inside it you hear only what the wax took away.",
                           "every lava lamp comes with a warning never to do this. The wax bursts into drops, and after you let go they find each other again." });
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int) override
    {
        rate = newSampleRate;
        stepLength = juce::jmax (1, original::nearest (32.0 * rate / 44100.0));
        stepSeconds = stepLength / rate;
        catches = original::shareIn (0.000215, rate);
        fades = 1.0 - original::shareIn (0.09, rate);
        roundTop = original::shareAtHz (6500.0, rate);
        roundLow = original::shareAtHz (70.0, rate);
        ceiling = std::pow (44100.0 / rate, 0.3); // (the more often it's worked out, the louder the whistle would get)
        mixer.prepare (rate);
        ready = true;
        reset();
    }

    void reset() override
    {
        now = {};
        fresh = true;
        untilControl = 0;
        level = usual = lit = quiet = shaken = turn = 0.0;
        sinceStrum = 1.0e9;
        again = againStep = 0.0;
        insideBy = throughBy = 0.0;
        dryPart = lift = 0.0;
        keep = room = 1.0;
        keptFor = -1.0;
        isHeld = isResting = false;
        dice = original::Chance (1968);
        for (auto& lamp : pair)
            lamp = {};
        mixer.reset();
        strums.clear();
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (! ready || block.getNumChannels() == 0)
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
            const double first = left[i], second = right != nullptr ? right[i] : left[i];
            listen (0.5 * (first + second));
            again += againStep;
            if (! juce::exactlyEqual (std::exchange (keptFor, again), again))
                keep = std::pow (1.0 - juce::jmin (0.95, again * again), 0.3);

            const auto heardLeft = through (pair[0], first), heardRight = through (pair[1], second);
            mixer.step();
            left[i] = (float) mixer.of (first, right != nullptr ? heardLeft : 0.5 * (heardLeft + heardRight));
            if (right != nullptr)
                right[i] = (float) mixer.of (second, heardRight);
        }
    }

    //==============================================================================
    /** What the panel draws. First of both lamps, one after the other: where each piece and each drop is (0 at the foot, 1 at the top), how far
        each piece is on its way round (0 to 1: up, and down again), how big it is, and how loose each drop is (0 to 1). Then how many pieces
        there are, how bright the bulb is (0 to 1), how shaken it all is (0 to 1), how far the common round is, and how long one takes
        (seconds). Then the strums. */
    using Strums = original::Happenings<8>;
    enum Light { placeAt = 0, roundAt = placeAt + 2 * numParts, sizeAt = roundAt + 2 * numPieces, looseAt = sizeAt + 2 * numPieces, many = looseAt + 2 * numDrops, brightness, shakenBy, commonRound, roundTime,
                 strumsAt, numLights = strumsAt + Strums::numLights };
    float light (int index) const override
    {
        if (index >= strumsAt)
            return index < numLights ? strums.light (index - strumsAt) : 0.0f;
        return index >= 0 ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f;
    }

private:
    template <typename T, int N>
    using Each = std::array<T, (size_t) N>;
    static double blend (double a, double b, double t) noexcept { return a + (b - a) * t; }
    static double upTo1 (double v) noexcept { return juce::jlimit (0.0, 1.0, v); }
    static double smooth (double v) noexcept { return v * v * (3.0 - 2.0 * v); }
    /** To the nearest whole turn, and what's left. */
    static double withinATurn (double a) noexcept { return a - original::twoPi * std::floor (a / original::twoPi + 0.5); }
    /** Rounds off what gets loud, much like a valve. */
    static double rounded (double x) noexcept { return x * (27.0 + x * x) / (27.0 + 9.0 * x * x); }

    /** A number that a step leads to, and how it gets there from sample to sample. */
    struct Ramp
    {
        double now = 0.0, step = 0.0;
        void go (double to, int samples, bool atOnce) noexcept
        {
            if (atOnce)
                now = to;
            step = (to - now) / samples;
        }
        double next() noexcept { return now += step; }
        bool isNothing() const noexcept { return now <= 0.0 && step <= 0.0 && step >= 0.0; }
    };

    /** The filter that a piece or a drop stands for, and the one that makes its underside shine. */
    struct Part
    {
        Ramp pitch { 0.01, 0.0 }, width { 1.0, 0.0 }, there, band;                 // there: how much of it is in the way of the sound
        Ramp shinePitch { 0.01, 0.0 }, shineWidth { 0.5, 0.0 }, shine;
        double first = 0.0, second = 0.0, share = 0.0, shineFirst = 0.0, shineSecond = 0.0;
    };

    struct Die final : original::Chance
    {
        Die (std::uint32_t s = 1) : original::Chance (s) {}
    };

    /** One lamp: its wax, and the filters the wax stands for. */
    struct Lamp
    {
        // each piece of wax
        Each<double, numPieces> ahead {}, size {}, shorter {}, later {}, round {}; // ahead: of the common round, in radians
        Each<double, numPieces> turns {};
        Each<Die, numPieces> dice {};
        // each drop, while it's shaken
        Each<double, numDrops> at {}, to {}, wait {}, loose {};
        Each<double, numParts> place = [] { Each<double, numParts> p; p.fill (0.1); return p; }();

        Each<Part, numParts> parts {};
        Each<int, numParts> busy {}; // the parts that have a say in the sound just now
        int numBusy = 0;
        double top = 0.0, low = 0.0; // of what goes round again
    };

    //==============================================================================
    void listen (double x) noexcept
    {
        const auto size = std::abs (x);
        level = size > level ? level + (size - level) * catches : level * fades;
        usual += (level - usual) * 9.0 / rate;
        sinceStrum += 1.0;
        if (sinceStrum > 0.11 * rate && level > 1.55 * usual + 0.012)
        {
            sinceStrum = 0.0;
            strums.add (0.0f, (float) juce::jlimit (0.1, 1.0, 2.2 * level), 0.0f);
        }
    }

    /** A piece of wax comes back to the foot of the lamp and leaves as another: bigger or smaller, for a longer or shorter way. */
    static void leave (Lamp& lamp, size_t i) noexcept
    {
        lamp.size[i] = 0.62 + 0.8 * lamp.dice[i].next();
        lamp.shorter[i] = lamp.dice[i].next();
        lamp.later[i] = lamp.dice[i].next();
    }
    /** How far into the round a piece is when the wax is broken up evenly. */
    double evenly (size_t i) const noexcept { return original::twoPi * upTo1 (2.0 * now.apart) * (double) i / pieceCount (now.wax); }
    /** All of it where it always is when you begin. */
    void settle() noexcept
    {
        turn = 0.0;
        for (size_t side = 0; side < pair.size(); ++side)
            for (size_t i = 0; i < (size_t) numPieces; ++i)
            {
                auto& lamp = pair[side];
                lamp.dice[i] = Die ((std::uint32_t) (1963 + 97 * i + 1009 * side));
                leave (lamp, i);
                lamp.turns[i] = 0.0;
                lamp.ahead[i] = evenly (i);
            }
    }

    //==============================================================================
    /** Once a step: where the wax goes, and what that makes of the filters. */
    void control (const KnobValues& k) noexcept
    {
        const auto shareOfStep = [this] (double seconds) { return 1.0 - std::exp (-stepSeconds / seconds); };
        const auto isMoving = [this] (int knob) { return (moving >> knob & 1u) != 0; }; // by an LFO: then it comes in small steps already
        const auto follow = [&] (double& value, double to, int knob) { value += (to - value) * (fresh ? 1.0 : shareOfStep (isMoving (knob) ? 0.003 : 0.03)); };
        follow (now.wax, k[wax], wax);
        follow (now.heat, k[heat], heat);
        follow (now.rise, k[rise], rise);
        follow (now.height, k[height], height);
        follow (now.apart, k[apart], apart);
        follow (now.glow, k[glow], glow);
        follow (now.bulb, k[bulb], bulb);
        follow (now.lamps, k[lamps], lamps);
        const auto hears = rotaryIndex (k[hear], 3);
        follow (insideBy, hears == inside ? 1.0 : 0.0, hear);
        follow (throughBy, hears == throughIt ? 1.0 : 0.0, hear);
        mixer.set (k[mix], k[volume], isMoving (mix), isMoving (volume));
        if (fresh)
            settle();

        // the bulb follows how hard you play
        const auto loud = upTo1 ((20.0 * std::log10 (level + 1.0e-7) + 44.0) / 38.0);
        lit += (loud - lit) * shareOfStep (loud > lit ? 0.018 : 0.28);
        quiet = level < 0.0009 ? quiet + stepSeconds : 0.0;
        const auto warm = blend (1.0, 0.3 + 2.6 * lit * lit, now.bulb), raised = now.bulb * 0.62 * (lit - 0.42);

        // The common round. In silence the wax sinks to the foot and waits there, so that the next note always starts it from the same place,
        // and a take can be repeated.
        auto step = original::twoPi * stepSeconds / roundSeconds (now.heat) * warm;
        if (quiet <= 1.2)
            isResting = false;
        else if (isResting)
            step = 0.0;
        else
        {
            step = juce::jmax (step, original::twoPi * stepSeconds / 2.5);
            if (turn + step >= original::twoPi)
            {
                step = 0.0;
                isResting = true;
                settle();
            }
        }
        turn += step;
        if (turn >= original::twoPi)
        {
            turn -= original::twoPi;
            for (auto& lamp : pair)
                for (auto& t : lamp.turns)
                    t -= 1.0;
        }

        // Never shake a lava lamp. (Each shake scatters the drops the same way, for the same reason.)
        const bool held = k[shake] >= 0.5f;
        const auto count = pieceCount (now.wax);
        const auto whole = (size_t) juce::jmax (1, original::nearest (count));
        if (held && ! isHeld)
        {
            dice = original::Chance (1968);
            for (auto& lamp : pair)
            {
                lamp.wait.fill (0.0);
                if (shaken <= 0.0)
                    for (size_t i = 0; i < (size_t) numDrops; ++i)
                        lamp.at[i] = lamp.place[i % whole];
            }
        }
        isHeld = held;
        shaken = held ? shaken + (1.0 - shaken) * shareOfStep (0.03) : juce::jmax (0.0, shaken - stepSeconds / 5.0);

        // what all of it has in common
        Common c;
        c.count = count;
        c.step = step;
        c.wander = upTo1 (2.0 * now.apart - 1.0);
        const auto centre = now.height + raised, broken = smooth (upTo1 (2.0 * now.apart));
        c.linger = broken;
        c.low = juce::jlimit (0.0, 0.94, centre - now.rise / 2.0);
        c.high = juce::jlimit (0.06, 1.0, centre + now.rise / 2.0);
        c.own = smooth (upTo1 (now.apart / 0.3)); // how much each piece is a phaser of its own
        c.broad = blend (2.0, 0.95, broken);
        c.narrow = 0.42 * std::pow (1.0 / 30.0, now.glow);
        c.whole = 1.0 - 0.85 * upTo1 (1.5 * shaken - 0.5);
        c.shine = 17.0 * std::pow (now.glow, 0.8) * c.own;
        c.shineWidth = blend (0.75, 0.13, now.glow);
        dryPart = 0.5 * (1.0 - c.own) * (1.0 - throughBy);
        lift = blend (blend (1.41, 1.18, c.own), 1.0, throughBy) * (1.0 + upTo1 (1.6 * shaken) * (0.28 * juce::jmax (c.own, throughBy) - 0.34 * (1.0 - c.own) * (1.0 - throughBy)));

        for (size_t side = 0; side < pair.size(); ++side)
        {
            movePieces (side, c);
            moveDrops (pair[side], whole);
            tune (pair[side], c);
        }

        // The glow of the lump: how much goes round again. At the very top it sings by itself for as long as you play, and never louder than that.
        const auto singing = upTo1 (10.0 * now.glow - 9.0);
        const auto round = (juce::jmin (0.95, 0.95 * std::pow (now.glow, 0.75)) + 0.09 * singing * upTo1 (4.0 * lit)) * (1.0 - c.own) * (1.0 - insideBy);
        if (fresh)
            again = round;
        againStep = (round - again) / stepLength;
        room = blend (1.0, juce::jlimit (0.05, 1.0, 1.1 * level) * ceiling, singing);
        fresh = false;
        show();
    }

    struct Common { double count, step, wander, linger, low, high, own, broad, narrow, whole, shine, shineWidth; };

    void movePieces (size_t side, const Common& c) noexcept
    {
        auto& lamp = pair[side];
        for (size_t i = 0; i < (size_t) numPieces; ++i)
        {
            const auto drift = c.wander * (std::pow (lamp.size[i], 1.3) - 1.0) * c.step; // the bigger the piece, the faster it goes
            auto& ahead = lamp.ahead[i];
            ahead += drift + withinATurn (evenly (i) - ahead) * (1.0 - c.wander) * juce::jmin (1.0, 1.6 * stepSeconds);
            if (side > 0)
                ahead += withinATurn (pair[0].ahead[i] - ahead) * (1.0 - now.lamps) * juce::jmin (1.0, 2.0 * stepSeconds);
            const auto a = turn + ahead + (double) side * now.lamps * juce::MathConstants<double>::pi, down = std::cos (a);
            const auto way = blend (0.5 - 0.5 * down, 0.5 - 0.5 * std::sin (0.5 * juce::MathConstants<double>::pi * down), c.linger), turns = std::floor (a / original::twoPi);
            if (turns > lamp.turns[i])
                leave (lamp, i);
            lamp.turns[i] = turns;
            lamp.round[i] = a / original::twoPi - turns;
            const auto foot = c.low + (c.high - c.low) * 0.22 * c.wander * lamp.later[i], top = c.high - (c.high - c.low) * 0.45 * c.wander * lamp.shorter[i];
            lamp.place[i] = foot + (top - foot) * way;
        }
    }

    void moveDrops (Lamp& lamp, size_t whole) noexcept
    {
        const auto goes = 1.0 - std::exp (-stepSeconds / 0.035);
        for (size_t i = 0; i < (size_t) numDrops; ++i)
        {
            if ((lamp.wait[i] -= stepSeconds) <= 0.0)
            {
                lamp.wait[i] = (0.05 + 0.15 * dice.next()) * (1.0 + 3.0 * (1.0 - shaken));
                lamp.to[i] = 0.06 + 0.9 * dice.next();
            }
            lamp.at[i] += (lamp.to[i] - lamp.at[i]) * goes;
            const auto loose = upTo1 ((shaken - 0.62 * (double) i / numDrops) / 0.34); // one after the other they go back to where they came from
            lamp.place[(size_t) numPieces + i] = blend (lamp.place[i % whole], lamp.at[i], smooth (loose));
            lamp.loose[i] = loose;
        }
    }

    /** What the wax in a lamp makes of its filters. */
    void tune (Lamp& lamp, const Common& c) noexcept
    {
        Each<double, numParts> there {};
        for (size_t j = 0; j < (size_t) numParts; ++j)
            there[j] = j >= (size_t) numPieces ? juce::jmin (1.0, 3.0 * lamp.loose[j - (size_t) numPieces]) : upTo1 (c.count - (double) j) * c.whole;

        // how close together they are: those that share a place share what they do there
        Each<double, numParts> crowd {};
        for (size_t j = 0; j < (size_t) numParts; ++j)
            if (there[j] > 0.0 && (insideBy > 0.0 || c.own > 0.0 || j >= (size_t) numPieces))
                for (size_t n = 0; n < (size_t) numParts; ++n)
                    if (there[n] > 0.0)
                    {
                        const auto d = (lamp.place[n] - lamp.place[j]) * octavesTall / 0.35;
                        crowd[j] += there[n] * std::exp (-d * d);
                    }

        const auto tuned = [this] (double hz) { return std::tan (juce::MathConstants<double>::pi * juce::jmin (0.45, hz / rate)); };
        for (size_t j = 0; j < (size_t) numParts; ++j)
        {
            // Drops are gaps and bright spots in turn. A piece shines on its underside, where the bulb is: the sound just below its gap gets louder.
            const bool isDrop = j >= (size_t) numPieces, isBright = isDrop && (j & 1u) != 0;
            const auto here = there[j], shared = here / juce::jmax (1.0, crowd[j]), hz = hzAt (lamp.place[j]), size = isDrop ? 1.0 : blend (1.0, lamp.size[j], c.wander);
            const auto shineDb = isBright ? 11.0 * shared : isDrop ? 0.0 : c.shine * shared;
            auto& p = lamp.parts[j];
            const auto lead = [&] (Ramp& ramp, double to) { ramp.go (to, stepLength, fresh); };
            lead (p.pitch, tuned (hz));
            lead (p.width, isDrop ? blend (0.3, 0.6 * c.narrow, insideBy) : blend (c.broad * size, c.narrow * std::sqrt (size), insideBy));
            lead (p.there, isBright ? 0.0 : here * blend (isDrop ? 0.5 : 1.0 - 0.5 * c.own, 1.0, throughBy));
            lead (p.band, shared);
            lead (p.shinePitch, tuned (isBright ? hz : hz * shineBelow));
            lead (p.shineWidth, isBright ? 0.14 : c.shineWidth);
            lead (p.shine, (std::pow (10.0, shineDb / 20.0) - 1.0) * (1.0 - insideBy));
        }

        // the drops all run while there are any, and a piece runs while it has a say
        const bool dripping = shaken > 0.0 || lamp.parts[(size_t) numPieces].there.now > 0.0 || lamp.parts[(size_t) numPieces + 1].shine.now > 0.0;
        lamp.numBusy = 0;
        for (size_t j = 0; j < (size_t) numParts; ++j)
            if (const auto& p = lamp.parts[j]; j >= (size_t) numPieces ? dripping : ! (p.there.isNothing() && p.band.isNothing() && p.shine.isNothing()))
                lamp.busy[(size_t) lamp.numBusy++] = (int) j;
    }

    //==============================================================================
    /** One sample through one lamp. */
    double through (Lamp& lamp, double x) const noexcept
    {
        // What goes round again is worked out together with what comes in, so that it stays in tune.
        auto straight = 1.0, stored = 0.0;
        for (int n = 0; n < lamp.numBusy; ++n)
        {
            auto& p = lamp.parts[(size_t) lamp.busy[(size_t) n]];
            const auto g = p.pitch.next(), k = p.width.next(), e = p.there.next();
            p.share = 1.0 / (1.0 + g * (g + k));
            const auto c = 2.0 * e * k * p.share, f = 1.0 - c * g;
            stored = stored * f - c * (p.first - g * p.second);
            straight *= f;
        }
        const auto known = (1.0 - roundTop) * lamp.top - roundTop * lamp.low, out = (straight * (x + again * known) + stored) / (1.0 - again * roundTop * straight);
        lamp.top = known + roundTop * out;
        auto v = x * keep + again * room * rounded (lamp.top / room), bands = 0.0;
        for (int n = 0; n < lamp.numBusy; ++n)
        {
            auto& p = lamp.parts[(size_t) lamp.busy[(size_t) n]];
            const auto g = p.pitch.now, k = p.width.now, into = v + (x - v) * insideBy, band = p.share * (p.first + g * (into - p.second)), low = p.second + g * band;
            p.first = 2.0 * band - p.first;
            p.second = 2.0 * low - p.second;
            v -= 2.0 * p.there.now * k * band;
            bands += p.band.next() * k * band;
        }
        lamp.low += (v - lamp.low) * roundLow;
        v = (v + (x - v) * dryPart) * lift;

        for (int n = 0; n < lamp.numBusy; ++n) // the lit undersides
        {
            auto& p = lamp.parts[(size_t) lamp.busy[(size_t) n]];
            const auto g = p.shinePitch.next(), k = p.shineWidth.next(), up = p.shine.next();
            if (up < 1.0e-6)
            {
                p.shineFirst = p.shineSecond = 0.0;
                continue;
            }
            const auto band = (p.shineFirst + g * (v - p.shineSecond)) / (1.0 + g * (g + k)), low = p.shineSecond + g * band;
            p.shineFirst = 2.0 * band - p.shineFirst;
            p.shineSecond = 2.0 * low - p.shineSecond;
            v += up * k * band;
        }
        v = v * (1.0 - insideBy) + bands * insideBy * 3.2;
        return 1.7 * rounded (v / 1.7);
    }

    //==============================================================================
    void show() noexcept
    {
        const auto put = [this] (size_t at, double v) { lights[at].store ((float) v, std::memory_order_relaxed); };
        for (size_t side = 0; side < pair.size(); ++side)
        {
            const auto& lamp = pair[side];
            for (size_t j = 0; j < (size_t) numParts; ++j)
                put (placeAt + side * numParts + j, lamp.place[j]);
            for (size_t i = 0; i < (size_t) numPieces; ++i)
            {
                put (roundAt + side * numPieces + i, lamp.round[i]);
                put (sizeAt + side * numPieces + i, lamp.size[i]);
            }
            for (size_t i = 0; i < (size_t) numDrops; ++i)
                put (looseAt + side * numDrops + i, lamp.loose[i]);
        }
        put (many, pieceCount (now.wax));
        put (brightness, lit);
        put (shakenBy, shaken);
        put (commonRound, turn / original::twoPi);
        put (roundTime, roundSeconds (now.heat));
    }

    //==============================================================================
    static inline const double shineBelow = std::pow (2.0, -0.45); // how far under a gap it shines
    double rate = 44100.0, stepSeconds = 32.0 / 44100.0;
    int stepLength = 32, untilControl = 0;
    bool ready = false, fresh = true;
    std::uint64_t moving = 0;
    struct Settings { double wax = 0.0, heat = 0.0, rise = 0.0, height = 0.0, apart = 0.0, glow = 0.0, bulb = 0.0, lamps = 0.0; } now; // the knobs, eased
    double insideBy = 0.0, throughBy = 0.0;

    double catches = 0.1, fades = 1.0, level = 0.0, usual = 0.0, sinceStrum = 1.0e9; // how loud the guitar is, and how loud it usually is
    double lit = 0.0, quiet = 0.0;       // the bulb, and how long nobody has played
    double turn = 0.0;                   // the common round, in radians
    double shaken = 0.0;
    bool isHeld = false, isResting = false;
    original::Chance dice { 1968 };      // of the drops
    std::array<Lamp, 2> pair;            // left and right

    double roundTop = 0.0, roundLow = 0.0, ceiling = 1.0, again = 0.0, againStep = 0.0, room = 1.0, keep = 1.0, keptFor = -1.0;
    double dryPart = 0.0, lift = 1.0;
    original::MixAndVolume mixer;

    Strums strums;
    std::array<std::atomic<float>, (size_t) strumsAt> lights {};
};
} // namespace pe
