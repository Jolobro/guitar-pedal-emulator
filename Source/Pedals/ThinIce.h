#pragma once

#include "OriginalParts.h"

#include <utility>
#include <vector>

namespace pe
{
/** Thin Ice: a reverb like a frozen lake. Skim a stone over one and it answers "pew": ice is a stiff plate, and in a stiff plate
    short waves outrun long ones, so the high part of the click arrives first and the low part last.

    On floating ice, how long a frequency takes to cross goes with f^-0.6 (The Cryosphere 15, 2939, equation 12, leaving out
    gravity). A long row of allpass filters takes just as long, when their corners are spread the right way.

        guitar + stones + cracks -> 420 filters for each side -> Snow -> out
                                                                  |
                    .---------------------------------------------'
                    v
        four paths, each about as long as the lake is wide -> Melt -> 96 filters each -> Snow -> out
                    ^                                                                     |
                    '--------------------- Decay, and all four mixed ---------------------'

    The upper row is the first crossing, straight from the pick. Every round of the lower one is another crossing, and bends the sound
    a little more. Melt reads the paths at another speed, so the pitch moves on every round too.

    It was designed on a listening page, and the user asked to keep every sound it made: the tests hold this class to that page's
    engine (Tools/Originals/engine.js), sample by sample. So don't retune any of it. */
class ThinIce final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { chirp, stone, lake, decay, melt, crack, snow, mix, volume, freeze, numKnobs };

    // What the knobs mean
    static double lakeSeconds (double v) { return 0.045 * std::pow (18.0, v); } // how long the sound takes to cross
    static double decaySeconds (double v) { return 0.4 * std::pow (75.0, v); }  // until it's 60 dB down
    /** The pitch moves by this many semitones on every crossing: in tenths near the middle, then in whole ones. */
    static double meltSemitones (float v)
    {
        const auto st = 24.0 * (double) v - 12.0, size = std::abs (st);
        return size < 0.35 ? 0.0 : size < 1.5 ? original::nearest (10.0 * st) / 10.0 : (double) original::nearest (st);
    }
    static float meltKnob (double semitones) { return (float) ((semitones / 12.0 + 1.0) / 2.0); }

    static PedalInfo makeInfo()
    {
        using namespace original;
        std::vector<KnobSpec> knobs {
            { "Chirp", 0.9f, outOfTen },
            { "Stone", 0.45f, [] (float v) { return v < 0.01f ? juce::String ("none") : outOfTen (v); } },
            { "Lake",  0.42f, [] (float v) { return timeText (lakeSeconds (v)); } },
            { "Decay", 0.42f, [] (float v) { return timeText (decaySeconds (v)); } },
            { "Melt",  0.5f, [] (float v) { const auto st = meltSemitones (v); return juce::exactlyEqual (st, 0.0) ? juce::String ("off") : signedText (st, " st", juce::exactlyEqual (st, std::floor (st)) ? 0 : 1); } },
            { "Crack", 0.0f, outOfTen },
            { "Snow",  0.22f, outOfTen },
            mixSpec (0.46f),
            volumeSpec (-4.7f),
            holdSpec ("Freeze"),
        };
        return withHelp ({ "thinice", "Thin Ice", "Jonah Audio", juce::Colour (0xffd9e8ee), juce::Colour (0xff12303f), std::move (knobs) },
                         { "how far the ice pulls a note apart. High notes cross it faster than low ones, so a pick turns into a falling \"pew\". At zero it's open water: just echoes and reverb.",
                           "every pick also throws a real stone. It skips over the ice with a \"pew\" for each bounce, faster and faster. Hard picks skip further.",
                           "how long the sound takes to cross. A pond is a metallic ring. A big lake gives separate echoes, each one more stretched out than the last.",
                           "how long it takes to die away.",
                           "the pitch moves by this much on every crossing. Left sinks, right rises. A full octave right is a shimmer, a full octave left drops through the floor.",
                           "playing puts strain on the ice until it gives. Harder picking brings the next crack closer. It only cracks when you play.",
                           "snow on the ice swallows the high notes. None is glassy, a thick layer is dark and far away.",
                           mixHelp, volumeHelp,
                           "while you hold it, the sound on the lake stays there for good, and what you play next stays dry on top of it. With Melt turned, an octave (or whatever Melt says) piles up on it; let go and it climbs or sinks away." });
    }

    //==============================================================================
    ThinIce()
    {
        // where a row's corners go to give it the ice's travel times, in Hz
        const auto spread = [] (auto& corners)
        {
            const auto low = std::pow (140.0, 0.4), high = std::pow (3200.0, 0.4);
            for (size_t i = 0; i < corners.size(); ++i)
                corners[i] = std::pow (low + (high - low) * ((double) i + 0.5) / (double) corners.size(), 2.5);
        };
        spread (firstCorners);
        spread (laterCorners);
    }

    void prepare (double newSampleRate, int, int numChannels) override
    {
        rate = newSampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        ear.prepare (rate);
        mixer.prepare (rate);
        const auto length = (size_t) 1 << (size_t) std::ceil (std::log2 (1.6 * rate)); // the widest lake, and as far as Melt reaches
        for (auto& path : paths)
            path.assign (length, 0.0f);
        mask = (int) length - 1;
        ready = true;
        reset();
    }

    void reset() override
    {
        ear.reset();
        mixer.reset();
        chance = original::Chance (17);
        now = {};
        landing = {};
        water = {};
        first.reset();
        later.reset();
        for (auto& path : paths)
            std::fill (path.begin(), path.end(), 0.0f);
        write = untilControl = 0;
        fresh = true;
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
        happenings.clear();
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (! ready)
            return;
        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels()), samples = block.getNumSamples();
        std::array<float*, 2> io { block.getChannelPointer (0), channels > 1 ? block.getChannelPointer (1) : nullptr };

        for (size_t i = 0; i < samples; ++i)
        {
            if (--untilControl < 0)
            {
                control (knobs);
                untilControl = controlStep - 1;
            }
            const auto left = (double) io[0][i], right = io[1] != nullptr ? (double) io[1][i] : left;
            const auto wet = cross (land (0.5 * (left + right)));
            mixer.step();
            if (io[1] != nullptr)
            {
                io[0][i] = (float) mixer.of (left, wet[0]);
                io[1][i] = (float) mixer.of (right, wet[1]);
            }
            else
                io[0][i] = (float) mixer.of (left, 0.5 * (wet[0] + wet[1]));
        }
    }

    //==============================================================================
    // What the panel draws

    /** What happens on the ice, each with how hard (about 0 to 1) and how far to the side (-1 to 1). A stone's first touch is in
        the middle, at exactly 0, and the next ones never are. */
    enum Event { pick, touch, split };
    using Events = original::Happenings<32>;
    /** How loud the lake is (about its RMS level) and how far it's frozen (0 to 1). Then where the stone goes from its last touch: how many
        seconds until the next one (0: that was the last), and how far to the side. And then the events. */
    enum Light { loudness, ice, untilTouch, touchSide, firstEvent, numLights = firstEvent + Events::numLights };
    float light (int index) const override
    {
        return ! juce::isPositiveAndBelow (index, (int) numLights) ? 0.0f : index < firstEvent ? lights[(size_t) index].load (std::memory_order_relaxed) : happenings.light (index - firstEvent);
    }

private:
    using Two = std::array<double, 2>; // left and right
    using Four = std::array<double, 4>; // the four paths
    static constexpr int controlStep = 64;
    static constexpr size_t firstLength = 420, laterLength = 96;
    static constexpr Four widths { 0.74, 0.91, 1.09, 1.31 };     // of the lake, one for each path
    static constexpr Four reaches { 0.171, 0.203, 0.235, 0.269 }; // seconds that Melt's readers travel before they start over

    /** A row of first-order allpass filters, for a few signals side by side, so that the compiler can do those at once.

        Each filter needs what the one before it puts out, and waiting for that would take most of the time. So they go in fours:
        what each of the four puts out is what it would with nothing coming in, plus a share of what does come in. Then
        the next four only have to wait for one multiplication. */
    template <size_t signals, size_t length>
    struct Row
    {
        using Lane = std::array<double, signals>;
        struct Group { std::array<Lane, 4> c {}, share {}, memory {}; };

        void reset() noexcept
        {
            for (auto& g : groups)
                g.memory = {};
        }

        /** One filter's coefficients, a signal each. Go through all of them in order. */
        void set (size_t filter, const Lane& c) noexcept
        {
            auto& g = groups[filter / 4];
            const auto k = filter % 4;
            g.c[k] = c;
            for (size_t s = 0; s < signals; ++s)
                g.share[k][s] = k == 0 ? c[s] : c[s] * g.share[k - 1][s];
        }

        void run (Lane& signal) noexcept
        {
            auto x = signal;
            for (auto& g : groups)
                for (size_t s = 0; s < signals; ++s)
                {
                    const auto c0 = g.c[0][s], c1 = g.c[1][s], c2 = g.c[2][s], c3 = g.c[3][s];
                    const auto rest0 = g.memory[0][s], rest1 = c1 * rest0 + g.memory[1][s], rest2 = c2 * rest1 + g.memory[2][s], rest3 = c3 * rest2 + g.memory[3][s];
                    const auto in = x[s], y0 = c0 * in + rest0, y1 = g.share[1][s] * in + rest1, y2 = g.share[2][s] * in + rest2, y3 = g.share[3][s] * in + rest3;
                    g.memory[0][s] = in - c0 * y0;
                    g.memory[1][s] = y0 - c1 * y1;
                    g.memory[2][s] = y1 - c2 * y2;
                    g.memory[3][s] = y2 - c3 * y3;
                    x[s] = y3;
                }
            signal = x;
        }

        std::array<Group, length / 4> groups;
    };

    /** Everything that's worked out every 64 samples. */
    struct Controls
    {
        double chirp = 0.0, stone = 0.0, lake = 0.0, decay = 0.0, melt = 0.0, crack = 0.0, snow = 0.0; // the smoothed knobs
        double tuned = -1.0;              // what Chirp was when the filters were last set
        Four late {}, back {}, reach {};  // for each path: samples it takes, how much of it goes round again, and Melt's reach in samples
        double into = 0.0;                // how much of what's played gets onto the lake
        double clear = 0.0, cut = 1.0;    // frozen, neither snow nor the bottom takes anything away
        double still = 1.0, moved = 0.0, bend = 0.0; // Melt: how much is read as it is and how much at another speed, and that speed
        double snowFirst = 0.0, snowLater = 0.0, bottom = 0.0;
        double loud = 0.0, noise = 1.0, splinter = 0.0, thud = 0.0, clickStep = 0.0;
    };

    /** A stone on its way: it touches the ice faster and faster, more and more lightly, and further and further to one side. */
    struct Stone
    {
        int touches = 0, wait = 0;
        double gap = 0.0, size = 0.0, side = 0.0, drift = 0.0;
    };
    struct Crack
    {
        int wait = 0;
        double size = 0.0, side = 0.0;
    };

    /** What's about to land on the ice, or just did. */
    struct Landing
    {
        Stone stone;
        double click = 1.0, clickSize = 0.0, clickSide = 0.0, clickLow = 0.0; // the stone's last touch: 0 when it begins, over at 1
        double strain = 0.0;
        std::array<Crack, 96> cracks {}; // more than it can ever have waiting
        size_t numCracks = 0;
        double burst = 0.0, burstSide = 0.0, burstLow = 0.0; // the last crack
    };

    /** What's on the lake. */
    struct Water
    {
        Two snow {};
        Four snowLater {}, bottom {}, place { 0.0, 0.3, 0.55, 0.8 }; // (place: of Melt's first reader, in its reach)
        double frozen = 0.0, melting = 0.0, energy = 0.0, square = 0.0;
        double held = 0.0, lift = 1.0; // the energy when it froze, and what keeps it there
    };

    //==============================================================================
    void control (const KnobValues& k) noexcept
    {
        using namespace original;
        const auto in = [this] (double seconds) { return 1.0 - std::exp (-controlStep / (seconds * rate)); }; // most of the way there after a time, in steps
        auto& w = water;

        // the 64 samples that are over
        w.energy += (w.square / controlStep - w.energy) * in (0.25);
        w.square = 0.0;

        const auto towards = [&] (double& value, double wanted, int knob)
        {
            // one that an LFO moves comes in small steps already
            value += (wanted - value) * (fresh ? 1.0 : in ((moving >> knob & 1u) != 0 ? 0.003 : 0.03));
        };
        auto& p = now;
        towards (p.chirp, k[chirp], chirp);
        towards (p.stone, k[stone], stone);
        towards (p.lake, k[lake], lake);
        towards (p.decay, k[decay], decay);
        towards (p.melt, meltSemitones (k[melt]), melt);
        towards (p.crack, k[crack], crack);
        towards (p.snow, k[snow], snow);
        mixer.set (k[mix], k[volume], (moving >> mix & 1u) != 0, (moving >> volume & 1u) != 0);
        if (fresh || std::abs (p.chirp - p.tuned) > 0.0008)
            tune (p.chirp);

        const bool hold = k[freeze] >= 0.5f;
        w.frozen += ((hold ? 1.0 : 0.0) - w.frozen) * in (0.05);
        if (w.frozen < 0.0005)
            w.frozen = 0.0;
        const auto open = 1.0 - w.frozen;

        // Frozen solid: whatever a crossing costs or adds is evened out, so that it holds for as long as the switch does
        if (! hold)
        {
            w.held = w.energy;
            w.lift = 1.0;
        }
        else if (w.energy > 1.0e-9)
            w.lift = juce::jlimit (0.35, 1.5, std::pow (w.held / w.energy, 0.35));

        const auto crossing = lakeSeconds (p.lake), seconds = decaySeconds (p.decay);
        auto kept = 0.0;
        for (size_t i = 0; i < 4; ++i)
        {
            const auto wanted = (double) nearest (crossing * widths[i] * rate);
            p.late[i] += (wanted - p.late[i]) * (fresh ? 1.0 : in (0.18));
            if (std::abs (p.late[i] - wanted) < 0.02)
                p.late[i] = wanted;
            const auto share = std::pow (10.0, -3.0 * crossing * widths[i] / seconds);
            kept += share * share;
            p.back[i] = share * open + w.frozen * w.lift;
            p.reach[i] = reaches[i] * rate;
        }
        p.into = std::sqrt (juce::jmax (0.02, 1.0 - kept / 4.0)) * open;
        p.clear = w.frozen * (1.0 - w.melting);
        p.cut = 1.0 - p.clear;

        const auto semitones = std::abs (p.melt) < 0.04 ? 0.0 : p.melt;
        p.bend = 1.0 - std::pow (2.0, semitones / 12.0);
        w.melting += ((juce::exactlyEqual (semitones, 0.0) ? 0.0 : 1.0) - w.melting) * in (0.06);
        const auto melting = w.melting < 0.001 ? 0.0 : w.melting;
        // while it's frozen the chord itself stays, and only a shifted copy is laid over it on every round
        p.still = (1.0 - melting) + melting * w.frozen;
        p.moved = melting * (1.0 - 0.66 * w.frozen);

        const auto highest = 0.45 * rate;
        p.snowFirst = shareAtHz (juce::jmin (highest, 19000.0 * std::pow (0.09, p.snow)), rate);
        p.snowLater = shareAtHz (juce::jmin (highest, 15000.0 * std::pow (0.045, p.snow)), rate);
        p.bottom = shareAtHz (55.0 + 110.0 * juce::jlimit (0.0, 1.0, -p.melt / 12.0), rate);
        p.loud = (0.35 + 2.1 * p.chirp) * 1.9;
        p.noise = std::sqrt (rate / 44100.0); // spread over more treble that nobody hears
        p.splinter = shareAtHz (2600.0, rate);
        p.thud = shareAtHz (170.0, rate);
        p.clickStep = 1.0 / (0.00045 * rate);
        fresh = false;

        lights[loudness].store ((float) std::sqrt (w.energy), std::memory_order_relaxed);
        lights[ice].store ((float) w.frozen, std::memory_order_relaxed);
    }

    void tune (double to) noexcept
    {
        now.tuned = to;
        const auto up = std::pow (2.0, 6.0 * (1.0 - to));
        const auto coefficient = [this] (double hz) { const auto t = std::tan (juce::jmin (1.5, juce::MathConstants<double>::pi * hz / rate)); return (t - 1.0) / (t + 1.0); };
        for (size_t i = 0; i < firstLength; ++i)
            first.set (i, { coefficient (firstCorners[i] * up), coefficient (firstCorners[i] * up * 1.045) }); // (the two sides aren't quite alike)
        for (size_t i = 0; i < laterLength; ++i)
        {
            const auto c = coefficient (laterCorners[i] * up);
            later.set (i, { c, c, c, c });
        }
    }

    //==============================================================================
    /** What lands on the ice now, left and right: the guitar, the stones it throws and the cracks it makes. */
    Two land (double x) noexcept
    {
        auto& l = landing;
        ear.hear (x);
        if (ear.force > 0.0)
            pickAt (ear.force);

        Two push { 0.9 * x, 0.9 * x };
        for (size_t i = 0; i < l.numCracks; ++i)
            if (auto& c = l.cracks[i]; --c.wait == 0)
            {
                l.burst = c.size;
                l.burstSide = c.side;
                happenings.add (split, (float) c.size, (float) c.side);
            }
        if (l.numCracks > 0 && l.cracks[0].wait <= 0)
        {
            std::copy (l.cracks.begin() + 1, l.cracks.begin() + (std::ptrdiff_t) l.numCracks, l.cracks.begin());
            --l.numCracks;
        }
        if (l.burst > 0.0005) // a crack is a few milliseconds of splintering
        {
            l.burstLow += ((chance.next() * 2.0 - 1.0) * l.burst * now.loud * now.noise - l.burstLow) * now.splinter;
            l.burst *= 1.0 - 260.0 / rate;
            push[0] += l.burstLow * (0.5 - 0.5 * l.burstSide);
            push[1] += l.burstLow * (0.5 + 0.5 * l.burstSide);
        }

        // a stone is one clean tick for every time it touches the ice, closer and closer together
        if (auto& s = l.stone; s.touches > 0 && --s.wait <= 0)
        {
            l.click = 0.0;
            l.clickSize = s.size;
            l.clickSide = s.side;
            s.wait = original::nearest (s.gap);
            s.gap *= 0.76;
            s.size *= 0.8;
            s.side = juce::jlimit (-1.0, 1.0, s.side + s.drift);
            --s.touches;
            lights[untilTouch].store (s.touches > 0 ? (float) (s.wait / rate) : 0.0f, std::memory_order_relaxed);
            lights[touchSide].store ((float) s.side, std::memory_order_relaxed);
            happenings.add (touch, (float) l.clickSize, (float) l.clickSide);
        }
        auto tick = 0.0;
        if (l.click < 1.0)
        {
            tick = std::sin (juce::MathConstants<double>::pi * l.click) * l.clickSize * now.stone * now.loud * 1.05;
            l.click += now.clickStep;
        }
        l.clickLow += (tick - l.clickLow) * now.thud;
        tick -= l.clickLow;
        push[0] += tick * (0.7 - 0.5 * l.clickSide);
        push[1] += tick * (0.7 + 0.5 * l.clickSide);
        return push;
    }

    /** A string was struck. (The chances come in the page's order.) */
    void pickAt (double force) noexcept
    {
        happenings.add (pick, (float) force, 0.0f);
        if (now.stone > 0.01)
        {
            const auto way = chance.next() < 0.5 ? -1.0 : 1.0;
            landing.stone = { 1 + original::nearest (force * (1.0 + 6.0 * now.stone)), 1, (0.07 + 0.17 * force) * rate, 0.35 + 0.65 * force, 0.0, way * (0.2 + 0.25 * chance.next()) };
        }
        landing.strain += now.crack * (0.18 + 0.95 * force);
        if (now.crack > 0.01 && landing.strain > 0.3 + 0.75 * chance.next())
            give (force);
    }

    /** The ice gives: a crack, and perhaps a few more that run off from it. */
    void give (double force) noexcept
    {
        landing.strain = 0.0;
        const auto side = chance.next() * 2.0 - 1.0;
        const auto more = (int) std::floor (chance.next() * (1.0 + 6.0 * now.crack));
        auto wait = 1.0, size = 0.55 + 0.6 * force;
        for (int i = 0; i <= more; ++i)
        {
            const auto away = (chance.next() - 0.5) * i * 0.6;
            if (landing.numCracks < landing.cracks.size())
                landing.cracks[landing.numCracks++] = { original::nearest (wait), size, juce::jlimit (-1.0, 1.0, side + away) };
            wait += rate * (0.018 + 0.17 * std::pow (chance.next(), 1.6));
            size *= 0.45 + 0.5 * chance.next();
        }
    }

    /** Over the ice, and back from the far shore, again and again. */
    Two cross (Two sound) noexcept
    {
        auto& w = water;
        first.run (sound);
        for (size_t side = 0; side < 2; ++side)
        {
            w.snow[side] += (sound[side] - w.snow[side]) * now.snowFirst;
            sound[side] = w.snow[side];
        }

        Four y;
        for (size_t i = 0; i < 4; ++i)
        {
            const auto read = [&, path = paths[i].data()] (double late) { return original::readRing (path, mask, write, late); };
            y[i] = now.still > 0.0 ? read (now.late[i]) * now.still : 0.0;
            if (now.moved > 0.0)
            {
                // two readers that move along the path, half its reach apart: each fades out before it starts over
                auto a = w.place[i] + now.bend / now.reach[i];
                a -= std::floor (a);
                w.place[i] = a;
                const auto b = a < 0.5 ? a + 0.5 : a - 0.5, u = std::sin (juce::MathConstants<double>::pi * a), fade = u * u;
                y[i] += (read (now.late[i] + a * now.reach[i]) * fade + read (now.late[i] + b * now.reach[i]) * (1.0 - fade)) * now.moved;
            }
        }
        later.run (y);

        auto square = 0.0;
        for (size_t i = 0; i < 4; ++i)
        {
            w.snowLater[i] += (y[i] - w.snowLater[i]) * now.snowLater;
            y[i] = w.snowLater[i] + (y[i] - w.snowLater[i]) * now.clear;
            w.bottom[i] += (y[i] - w.bottom[i]) * now.bottom;
            y[i] -= w.bottom[i] * now.cut;
            square += y[i] * y[i];
        }
        w.square += square;

        const auto p = 0.5 * (y[0] + y[1]), q = 0.5 * (y[0] - y[1]), r = 0.5 * (y[2] + y[3]), t = 0.5 * (y[2] - y[3]);
        paths[0][(size_t) write] = (float) (sound[0] * now.into + (p + r) * now.back[0]);
        paths[1][(size_t) write] = (float) (sound[1] * now.into + (q + t) * now.back[1]);
        paths[2][(size_t) write] = (float) (sound[1] * now.into + (p - r) * now.back[2]);
        paths[3][(size_t) write] = (float) (sound[0] * now.into + (q - t) * now.back[3]);
        write = (write + 1) & mask;
        return { 0.95 * sound[0] + 0.85 * (y[0] + y[2]), 0.95 * sound[1] + 0.85 * (y[1] + y[3]) };
    }

    //==============================================================================
    double rate = 44100.0;
    int numCh = 2;
    bool ready = false, fresh = true;
    std::uint64_t moving = 0;
    int untilControl = 0;
    std::array<double, firstLength> firstCorners {};
    std::array<double, laterLength> laterCorners {};

    original::PickEar ear;
    original::MixAndVolume mixer;
    original::Chance chance { 17 };
    Controls now;
    Landing landing;
    Water water;
    Row<2, firstLength> first;
    Row<4, laterLength> later;
    std::array<std::vector<float>, 4> paths; // what's crossing, for as long as it takes
    int write = 0, mask = 0;

    std::array<std::atomic<float>, (size_t) firstEvent> lights {};
    Events happenings;
};
} // namespace pe
