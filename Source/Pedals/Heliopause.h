#pragma once

#include "OriginalParts.h"

#include <algorithm>
#include <utility>
#include <vector>

namespace pe
{
/** Heliopause: a bit crusher that's a space probe. The further out it flies, the fewer bits a second it can send home: Voyager had 115,200 at
    Jupiter and 44,800 at Saturn (JPL, Voyager Telecommunication). The heliopause is the edge of the bubble that the sun blows around itself.

        guitar -> + -> measured in dots, each in so many shades -> sent, line by line; some bits arrive the wrong way round, some lines never -> Dish -> Mix, Volume
                  '------------------------ Reply: Earth sends it all back, and it makes the trip again <------------------------'

    It was designed on a listening page, and the user kept every sound of it: the tests hold this class to that page's engine
    (Tools/Originals2/engine.js), sample by sample at 44.1 kHz. Don't retune it. That engine heard one guitar. Here the left and the right are
    each measured and sent by themselves, so that a stereo signal stays one: with two transmitters the second one sends the right side, and
    with one it sends both, with the same clock, the same lost lines and the same mistakes. The ears, and how loud full scale is, go by both
    sides, and the reply is one for both. With the same guitar on both sides it's exactly the page's sound. */
class Heliopause final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { distance, shades, lock, noise, lines, line, reply, dish, mix, volume, send, link, stuck, numKnobs };

    // What the knobs mean
    /** How many bits a second there are for the guitar: as a compact disc has them, down to 1200. (Voyager has 160 now, too few for any sound.) */
    static double budgetOf (double v) { return 705600.0 * std::pow (1200.0 / 705600.0, v); }
    static float distanceKnob (double bits) { return (float) (std::log (bits / 705600.0) / std::log (1200.0 / 705600.0)); }
    /** How many of them each dot gets. */
    static double bitsOf (double v) { return 1.0 + 11.0 * std::pow (v, 1.25); }
    static float shadesKnob (double bits) { return (float) std::pow ((bits - 1.0) / 11.0, 0.8); }
    static double lineSeconds (double v) { return 0.011 * std::pow (62.0, v); }
    /** Where the probe has got to, with so many bits a second. */
    static constexpr int numPlaces = 10;
    static int placeAt (double budget)
    {
        static constexpr std::array<double, (size_t) numPlaces - 1> from { 5.0e5, 3.0e5, 1.5e5, 7.0e4, 3.6e4, 2.5e4, 1.4e4, 5000.0, 2200.0 };
        int place = 0;
        while (place < numPlaces - 1 && budget <= from[(size_t) place])
            ++place;
        return place;
    }
    static const char* placeName (int place)
    {
        static constexpr std::array<const char*, (size_t) numPlaces> names { "launch pad", "Moon", "Mars", "Jupiter", "Saturn", "Uranus", "Neptune", "Pluto", "heliopause", "beyond it" };
        return names[(size_t) place];
    }

    static PedalInfo makeInfo()
    {
        using namespace original;
        std::vector<KnobSpec> knobs {
            { "Distance", distanceKnob (44800.0), [] (float v) { return juce::String (placeName (placeAt (budgetOf (v)))); } },
            { "Shades",   shadesKnob (7.6), [] (float v) { return juce::String (bitsOf (v), 1) + " bits"; } },
            { "Lock",     0.0f, orNone },
            { "Static",   0.0f, orNone },
            { "Dropouts", 0.0f, orNone },
            { "Line",     0.5f, [] (float v) { return timeText (lineSeconds (v)); } },
            { "Reply",    0.0f, orNone },
            { "Dish",     0.75f, outOfTen },
            mixSpec (1.0f),
            volumeSpec (0.6f),
            { "It sends", 0.0f, {} },
            { "Transmitters", 1.0f, {} },
            holdSpec ("Stuck"),
        };
        knobs[send].rotaryNames = { "Every dot", "Differences" };
        knobs[link].rotaryNames = { "One", "Two" };
        for (const int k : { (int) send, (int) link })
            knobs[(size_t) k].format = [names = knobs[(size_t) k].rotaryNames] (float v) { return names[(size_t) rotaryIndex (v, 2)]; };
        return withHelp ({ "heliopause", "Heliopause", "Jonah Audio", juce::Colour (0xff232845), juce::Colour (0xfff6f3e6), std::move (knobs) },
                         { "how far out the probe is. The further, the fewer bits a second it can send: 115,200 from Jupiter, 44,800 from Saturn.",
                           "what the bits are spent on. Left is one bit for each dot, so there can be a lot of dots: a bright buzz. Right is many shades but few dots: smooth, with strange notes that move the wrong way.",
                           "Voyager locks its transmitter to the signal it hears from home. This locks the dots to the note you play, so the strange notes fall in tune and it turns into an old game console.",
                           "bits that arrive the wrong way round. A small one crackles, a big one bangs. They come in showers.",
                           "lines of the picture that never arrive. Earth fills the hole with the last good one, so the sound stutters. The start of a strum always gets through.",
                           "how long one line is. Short ones buzz when they repeat, long ones stutter. It's also what goes round when you hold Stuck.",
                           "Earth sends it all back, and the probe has to send it home again. Every trip costs some more of it. The further out, the longer the wait.",
                           "the antenna. A big one hears every edge, a small one only the soft middle.",
                           mixHelp, volumeHelp,
                           "past Saturn, Voyager only sent how much each dot differed from the one before. That's softer and rounder, and a wrong bit is soon put right.",
                           "Voyager has two. With both on, the left and the right get one each, half a dot apart: the strange notes open up wide and the guitar stays in the middle.",
                           "while you hold it, the probe sends the same line over and over, and each time a few more bits of it are gone." });
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int) override
    {
        rate = newSampleRate;
        stepLength = juce::jmax (1, original::nearest (32.0 * rate / 44100.0));
        stepSeconds = stepLength / rate;
        note.prepare (rate);
        ear.prepare (rate);
        rise = original::shareIn (0.0015, rate);
        fall = original::shareIn (1.5, rate);
        steady = original::shareLike44k (0.0012, rate);

        // room for the longest line, with a dot for every sample
        const auto room = (size_t) juce::nextPowerOfTwo ((int) std::ceil (lineSeconds (1.0) * rate) + 1);
        longestLine = (int) room;
        for (auto& side : recent)
            side.assign (room, 0.0f);
        for (auto* signal : { &first.guitars[0], &first.guitars[1], &second.guitars[1] })
            for (auto* row : { &signal->line, &signal->good, &signal->loop })
                row->assign (room, 0.0f);
        echo.assign ((size_t) juce::nextPowerOfTwo ((int) std::ceil (1.5 * rate)), 0.0f);
        mixer.prepare (rate);
        reset();
    }

    void reset() override
    {
        now = {};
        fresh = true;
        untilControl = 0;
        note.reset();
        ear.reset();
        chance = original::Chance (71);
        level = 0.05;
        hasPlayed = false;
        rateLog = late = lateStep = 0.0;
        fade = fadeTo = fadeLeft = 0.0;
        first.clear();
        second.clear();
        hasTwo = isStuck = false;
        loopLength = 6;
        for (auto& side : recent)
            std::fill (side.begin(), side.end(), 0.0f);
        recentAt = 0;
        std::fill (echo.begin(), echo.end(), 0.0f);
        write = 0;
        offset = 0.0;
        before = dull1 = dull2 = {};
        mixer.reset();
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
        shown.clear();
        showsNext = 1.0;
        wasWrong = false;
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (echo.empty() || block.getNumChannels() == 0)
            return;
        auto* const left = block.getChannelPointer (0);
        auto* const right = block.getNumChannels() > 1 ? block.getChannelPointer (1) : nullptr;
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

    /** The steps between the dots are rounded off on the sample before and the one after. */
    int latencySamples() const override { return 1; }

    //==============================================================================
    // What the panel draws

    /** How many dots a second there are now, how many bits each has, and how many bits there are altogether; how loud full scale is; and whether
        it's stuck. Then the dots themselves as they're sent, both sides together: see Dot. */
    enum Light { dotRate = 0, dotBits, bitBudget, fullScale, goesRound, dots, numLights = dots + original::Stream<1024>::numLights };
    /** One dot of the stream. The panel needn't have all of them: when there are more than mostShown in a second, some are left out. */
    struct Dot
    {
        static constexpr double mostShown = 6000.0;
        float size = 0.0f;                     // -1 to 1, of full scale
        bool isWrong = false, isLost = false;  // a bit of it (or of one that was left out) arrived the wrong way round; it's from an older line

        float packed() const noexcept { return size + (isWrong ? 4.0f : 0.0f) + (isLost ? 8.0f : 0.0f); }
        static Dot unpacked (float v) noexcept
        {
            const auto flags = juce::jlimit (0, 3, (int) std::floor ((v + 2.0f) / 4.0f));
            return { v - 4.0f * (float) flags, (flags & 1) != 0, (flags & 2) != 0 };
        }
    };
    float light (int index) const override
    {
        if (index >= dots)
            return index < numLights ? shown.light (index - dots) : 0.0f;
        return index >= 0 ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f;
    }

private:
    using Two = std::array<double, 2>;      // left and right
    static constexpr double silent = 0.0012; // anything softer is sent as nothing at all

    //==============================================================================
    /** What a transmitter makes of one guitar. */
    struct Signal
    {
        double held = 0.0;  // the last dot: it sounds until the next one
        double next = 0.0;  // what comes out on the next sample
        double guess = 0.0; // with Differences, where Earth thinks the wave has got to
        std::vector<float> line, good, loop; // the line that's being sent, the last one that arrived, and what goes round with Stuck
    };
    /** One of the probe's two transmitters: its clock, how far along a line it is, and its luck. The first one always measures both guitars, also
        while the second one sends the right one's: then that one's dots are still wanted for Stuck. */
    struct Transmitter
    {
        double clock = 0.0; // at 1 it's time for a dot
        int at = 0, length = 1, goodLength = 0, loopAt = 0; // all in dots
        bool isFresh = false, isLost = false; // a string was struck, so the next dot begins a new line; this line never arrives
        std::array<Signal, 2> guitars;

        void clear() noexcept
        {
            clock = 0.0;
            at = goodLength = loopAt = 0;
            length = 1;
            isFresh = isLost = false;
            for (auto& s : guitars)
                s.held = s.next = s.guess = 0.0;
        }
    };

    /** The knobs, smoothed. */
    struct Settings { double distance = 0.0, shades = 0.0, lock = 0.0, noise = 0.0, lines = 0.0, line = 0.0, reply = 0.0, dish = 0.0; };

    /** How much of the way to go in one step, to be most of the way there after a time. */
    double shareOfStep (double seconds) const noexcept { return 1.0 - std::exp (-stepSeconds / seconds); }
    static double upTo1 (double v) noexcept { return juce::jlimit (0.0, 1.0, v); }

    //==============================================================================
    /** Everything that's worked out once a step, from what was heard up to now. */
    void control (const KnobValues& k) noexcept
    {
        const auto isMoving = [this] (int knob) { return (moving >> knob & 1u) != 0; }; // by an LFO: then it comes in small steps already
        const auto follow = [&] (double& value, int knob) { value += ((double) k[(size_t) knob] - value) * (fresh ? 1.0 : shareOfStep (isMoving (knob) ? 0.003 : 0.03)); };
        follow (now.distance, distance);
        follow (now.shades, shades);
        follow (now.lock, lock);
        follow (now.noise, noise);
        follow (now.lines, lines);
        follow (now.line, line);
        follow (now.reply, reply);
        follow (now.dish, dish);
        mixer.set (k[mix], k[volume], isMoving (mix), isMoving (volume));

        // So many bits a second, spent on shades (how finely each dot is measured) or on dots. Lock takes the number of dots that's nearest to
        // that and a multiple of the note.
        const auto budget = budgetOf (now.distance);
        bits = bitsOf (now.shades);
        const auto free = juce::jlimit (180.0, 1.02 * rate, budget / bits);
        auto goal = std::log2 (free);
        if (note.hz > 0.0 && now.lock > 0.004)
            goal += (std::log2 (juce::jmax (3.0, std::floor (free / note.hz + 0.5)) * note.hz) - goal) * juce::jmin (1.0, 1.15 * now.lock);
        rateLog += (goal - rateLog) * (fresh ? 1.0 : shareOfStep (isMoving (distance) || isMoving (shades) ? 0.003 : 0.02));
        const auto perSecond = juce::jmin (rate, std::pow (2.0, rateLog));
        perSample = perSecond / rate;
        isWhole = perSample >= 0.999;

        // The fewer shades there are, the more of them go to quiet sounds, and the softer it comes out
        steps = std::pow (2.0, bits - 1.0);
        bend = 3.0 + 70.0 * juce::square (upTo1 ((9.0 - bits) / 8.0));
        scale = std::log (1.0 + bend);
        tame = 1.0 - 0.5 * upTo1 ((2.6 - bits) / 1.6);
        sendsDifferences = rotaryIndex (k[send], 2) == 1;

        // The signal fades and comes back, so mistakes come in showers
        fadeLeft -= stepSeconds;
        if (fadeLeft <= 0.0)
        {
            fadeLeft = 0.05 + 0.5 * chance.next();
            fadeTo = chance.next();
        }
        fade += (fadeTo - fade) * shareOfStep (0.07);
        wrong = now.noise < 0.004 ? 0.0
                                  : juce::jlimit (0.0, 0.4, 0.16 * std::pow (now.noise, 2.4) * (0.12 + 1.9 * fade * fade * fade)) * juce::jmin (1.0, 9000.0 / perSecond) * upTo1 ((level - 0.012) / 0.02);
        drops = now.lines < 0.004 ? 0.0 : juce::jlimit (0.0, 0.94, std::pow (now.lines, 1.15) * (0.55 + 0.75 * fade));
        lineLength = juce::jlimit (6, longestLine, original::nearest (lineSeconds (now.line) * perSecond));

        // what's left of a sound after a long silence would only slow the processor down
        for (auto* v : { &level, &offset, &dull1[0], &dull1[1], &dull2[0], &dull2[1] })
            if (std::abs (*v) < 1.0e-20)
                *v = 0.0;

        const auto lateTo = (0.055 + 0.86 * std::pow (now.distance, 1.25)) * rate;
        if (fresh)
            late = lateTo;
        lateStep = (lateTo - late) * shareOfStep (0.12) / stepLength;
        comesBack = 0.93 * now.reply;
        opens = original::shareAtHz (juce::jmin (0.45 * rate, 17000.0 * std::pow (0.05, 1.0 - now.dish)), rate);
        fresh = false;

        // Two transmitters: the second one sends its dots halfway between the first one's, and has its own luck from there on
        if (const bool two = rotaryIndex (k[link], 2) == 1; std::exchange (hasTwo, two) != two && two)
            startSecond();

        // The memory gives out: the last line, round and round
        if (const bool holds = k[stuck] >= 0.5f; std::exchange (isStuck, holds) != holds && holds)
        {
            loopLength = lineLength;
            first.loopAt = second.loopAt = 0;
            const auto take = [this] (Signal& s, const std::vector<float>& from)
            {
                for (int i = 0; i < loopLength; ++i)
                    s.loop[(size_t) i] = from[(size_t) ((recentAt - loopLength + i) & (longestLine - 1))];
            };
            take (first.guitars[0], recent[0]);
            take (first.guitars[1], recent[1]);
            take (second.guitars[1], recent[1]);
        }

        const auto show = [this] (Light which, double v) { lights[(size_t) which].store ((float) v, std::memory_order_relaxed); };
        show (dotRate, perSecond);
        show (dotBits, bits);
        show (bitBudget, budget);
        show (fullScale, level);
        show (goesRound, isStuck ? 1.0 : 0.0);
        showsEach = juce::jmin (1.0, Dot::mostShown / perSecond);
    }

    /** The second transmitter takes over from the first, half a dot later. */
    void startSecond() noexcept
    {
        second.clock = std::fmod (first.clock + 0.5, 1.0);
        second.at = first.at;
        second.length = first.length;
        second.goodLength = first.goodLength;
        second.loopAt = first.loopAt;
        second.isFresh = first.isFresh;
        second.isLost = first.isLost;
        const auto& from = first.guitars[1];
        auto& to = second.guitars[1];
        to.held = from.held;
        to.next = from.next;
        to.guess = from.guess;
        std::copy_n (from.line.begin(), juce::jmin (first.at, longestLine), to.line.begin());
        std::copy_n (from.good.begin(), first.goodLength, to.good.begin());
        if (isStuck)
            std::copy_n (from.loop.begin(), loopLength, to.loop.begin());
    }

    //==============================================================================
    /** One sample of what arrives on Earth, left and right. */
    Two sound (const Two& guitar) noexcept
    {
        const auto both = 0.5 * (guitar[0] + guitar[1]);
        note.hear (both);
        ear.hear (both);
        if (ear.struck)
            first.isFresh = second.isFresh = true;

        const auto mask = (int) echo.size() - 1;
        const auto back = comesBack > 0.001 ? original::readRing (echo.data(), mask, write, late) * comesBack : 0.0, answer = back / (1.0 + 0.35 * std::abs (back));
        late += lateStep;
        const Two in { guitar[0] + answer, guitar[1] + answer };
        const auto size = juce::jmax (std::abs (in[0]), std::abs (in[1]));
        level += (size - level) * (size > level ? rise : fall);
        hasPlayed = hasPlayed || size >= silent;
        const auto full = juce::jmax (0.012, level * 1.12);
        const Two v { in[0] / full, in[1] / full };

        Two heard {};
        run (first, 0, v, full, heard);
        if (hasTwo)
            run (second, 1, v, full, heard);
        before = v;

        const auto sent = 0.5 * (heard[0] + heard[1]);
        offset += (sent - offset) * steady;
        echo[(size_t) write] = (float) (sent - offset);
        write = (write + 1) & mask;
        for (size_t side = 0; side < 2; ++side)
        {
            dull1[side] += (heard[side] - dull1[side]) * opens;
            dull2[side] += (dull1[side] - dull2[side]) * opens;
        }
        return dull2;
    }

    /** One transmitter, one sample on: measures and sends the next dot when it's time for it, and holds it until the one after. It does that for
        both guitars, or from = 1 for the right one only. */
    void run (Transmitter& t, size_t from, const Two& v, double full, Two& out) noexcept
    {
        t.clock += perSample;
        auto ago = -1.0; // how long before this sample the dot was due, in samples
        if (isWhole)
            t.clock = ago = 0.0;
        else if (t.clock >= 1.0)
        {
            t.clock -= 1.0;
            ago = juce::jmin (1.0, t.clock / perSample);
        }
        if (ago < 0.0)
        {
            for (size_t g = from; g < 2; ++g)
                out[g] = std::exchange (t.guitars[g].next, t.guitars[g].held);
            return;
        }

        if (t.at >= t.length || t.isFresh)
            nextLine (t);
        const auto at = t.at++;
        auto wrongBit = wrong > 0.0 && chance.next() < wrong ? (int) std::floor (chance.next() * (bits + 0.999)) : -1;
        if (! hasPlayed)
            wrongBit = -1; // (the page crackled for two seconds before anyone had played)
        Two dot {};
        for (size_t g = from; g < 2; ++g)
        {
            auto& s = t.guitars[g];
            dot[g] = measure (s, v[g] + (before[g] - v[g]) * ago, full, at > 0, wrongBit);
            s.line[(size_t) juce::jmin (at, longestLine - 1)] = (float) dot[g];
            if (t.isLost)
                dot[g] = (double) s.good[(size_t) (at % t.goodLength)]; // Earth fills the hole with the last line that arrived
            if (isStuck)
                dot[g] = (double) s.loop[(size_t) t.loopAt];
        }
        if (isStuck && ++t.loopAt >= loopLength)
        {
            t.loopAt = 0;
            spoil (t, from, full);
        }
        wasWrong = wasWrong || (wrongBit >= 0 && ! isStuck);
        if (from == 0)
        {
            if (! isStuck)
            {
                for (size_t g = 0; g < 2; ++g)
                    recent[g][(size_t) recentAt] = (float) dot[g];
                recentAt = (recentAt + 1) & (longestLine - 1);
            }
            show (0.5 * (dot[0] + dot[1]) / full / tame, t.isLost && ! isStuck);
        }

        // Each step from dot to dot is rounded off, on the sample before it and the one after, so that only the probe's own dots make false notes
        for (size_t g = from; g < 2; ++g)
        {
            auto& s = t.guitars[g];
            const auto jump = isWhole ? 0.0 : dot[g] - s.held;
            out[g] = s.next + jump * ago * ago * 0.5;
            s.held = dot[g];
            s.next = dot[g] - jump * (1.0 - ago) * (1.0 - ago) * 0.5;
        }
    }

    /** What's left of one dot when it has been measured and sent. exact: where the wave is, of full scale. */
    double measure (Signal& s, double exact, double full, bool isInLine, int wrongBit) noexcept
    {
        constexpr auto reach = 0.34; // the biggest difference there can be between two dots
        const auto size = std::abs (exact);
        const auto fine = size * full < silent ? 0.0 : std::copysign (std::log (1.0 + bend * juce::jmin (1.0, size)) / scale, exact); // quiet sounds get the finest steps
        if (sendsDifferences && isInLine)
        {
            auto difference = juce::jlimit (-1.0, 1.0, original::nearest ((fine - s.guess) / reach * steps) / steps);
            if (wrongBit >= 0)
                difference = flipped (difference, wrongBit);
            s.guess = juce::jlimit (-1.1, 1.1, s.guess * 0.9985 + difference * reach);
        }
        else
        {
            s.guess = original::nearest (fine * steps) / steps;
            if (wrongBit >= 0)
                s.guess = flipped (s.guess, wrongBit);
        }
        return std::copysign (std::pow (1.0 + bend, std::abs (s.guess)) - 1.0, s.guess) / bend * full * tame;
    }

    /** One bit of a number arrives the wrong way round. The first is the sign, the next is worth a half, then a quarter... */
    static double flipped (double v, int bit) noexcept
    {
        const auto size = std::abs (v);
        if (bit == 0)
            return size > 0.0 ? -v : 1.0;
        const auto worth = std::ldexp (1.0, -bit);
        const bool isSet = ((int) std::floor (size / worth + 1.0e-6) & 1) != 0;
        return (v < 0.0 ? -1.0 : 1.0) * juce::jmin (1.0, isSet ? size - worth : size + worth);
    }

    void nextLine (Transmitter& t) noexcept
    {
        if (! t.isLost && t.at > 5)
        {
            for (auto& s : t.guitars)
                std::swap (s.line, s.good);
            t.goodLength = juce::jmin (t.at, longestLine);
        }
        t.isLost = ! t.isFresh && drops > 0.0 && t.goodLength > 0 && chance.next() < drops;
        t.isFresh = false;
        t.at = 0;
        t.length = lineLength;
    }

    /** Every time the line that's stuck has gone round, another few bits of it are gone. */
    void spoil (Transmitter& t, size_t from, double full) noexcept
    {
        const auto most = juce::jmax (0.03, full);
        for (int i = 0; i < 1.0 + loopLength * 0.0045; ++i)
        {
            const auto at = (size_t) std::floor (chance.next() * loopLength);
            const auto worth = std::ldexp (most, -(int) std::floor (chance.next() * 4.0));
            const bool turns = chance.next() < 0.3;
            const auto change = turns ? 0.0 : chance.next() < 0.5 ? -worth : worth;
            for (size_t g = from; g < 2; ++g)
            {
                auto& v = t.guitars[g].loop[at];
                v = turns ? -v : (float) juce::jlimit (-1.0, 1.0, (double) v + change);
            }
        }
    }

    /** Hands a dot to the panel, or leaves it out if there are too many. */
    void show (double size, bool isLost) noexcept
    {
        showsNext += showsEach;
        if (showsNext < 1.0)
            return;
        showsNext -= 1.0;
        shown.add (Dot { (float) juce::jlimit (-1.0, 1.0, size), std::exchange (wasWrong, false), isLost }.packed());
    }

    //==============================================================================
    double rate = 44100.0, stepSeconds = 0.0;
    int stepLength = 32; // everything but the sound itself is worked out once in 32 samples at 44.1 kHz, and as often at any other rate
    std::uint64_t moving = 0;
    int untilControl = 0;
    bool fresh = true;
    Settings now;

    original::NoteEar note;
    original::PickEar ear;
    original::Chance chance { 71 };
    double rise = 0.0, fall = 0.0, steady = 0.0; // shares of the way
    double level = 0.05;                         // how loud it has been lately: full scale goes by that
    bool hasPlayed = false;                      // anything at all, since it was switched on

    double rateLog = 0.0, perSample = 0.0;       // the dots in a second, as a power of two, and in a sample
    bool isWhole = false;                        // a dot for every sample: there's nothing to round off
    double bits = 8.0, steps = 128.0, bend = 3.0, scale = 1.0, tame = 1.0;
    bool sendsDifferences = false;
    double fade = 0.0, fadeTo = 0.0, fadeLeft = 0.0; // how bad the reception is, where that's going, and for how long
    double wrong = 0.0, drops = 0.0;                 // how likely a dot has a wrong bit, and a line gets lost
    int lineLength = 6, longestLine = 0;             // in dots

    Transmitter first, second;
    bool hasTwo = false, isStuck = false;
    std::array<std::vector<float>, 2> recent; // the last dots that the first transmitter sent, for Stuck
    int recentAt = 0, loopLength = 6;

    std::vector<float> echo; // what Earth is sending back
    int write = 0;
    double late = 0.0, lateStep = 0.0, comesBack = 0.0, offset = 0.0;
    Two before {}, dull1 {}, dull2 {}; // the guitars one sample ago; and what the antenna makes of what's sent
    double opens = 1.0;
    original::MixAndVolume mixer;

    std::array<std::atomic<float>, (size_t) dots> lights {};
    original::Stream<1024> shown;
    double showsEach = 1.0, showsNext = 1.0; // how many dots the panel gets for every one there is
    bool wasWrong = false;
};
} // namespace pe
