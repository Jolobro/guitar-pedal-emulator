#pragma once

#include "OriginalParts.h"

#include <utility>
#include <vector>

namespace pe
{
/** All Clear: an air raid siren that chases the note you play. A wheel full of holes chops air into a note, and the wheel is heavy, so it
    can only get to a pitch by sliding there. (In wartime Britain one long steady note, with nobody chasing anything, was the all clear.)

        guitar -> which note is it? -> up to six heavy wheels with two rings of holes each -> horn -> off the walls of the town -> Mix, Volume
          '------------ Breath: blown through them, instead of air -------------^

    It was designed on a listening page, and the user kept every sound of it: the tests hold this class to that page's engine
    (Tools/Originals/engine.js), sample by sample at 44.1 kHz. Don't retune it. Two things differ on purpose. At any other sample rate the
    ear and the motors work just as they do at 44.1 kHz; on the page they'd hear other notes in a chord there. And a second row of
    holes that's switched on fades in, where the page clicked. */
class AllClear final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { weight, town, breath, grit, distance, turn, mix, volume, octave, row, crank, numKnobs };

    // What the knobs mean
    static constexpr int numSirens = 6;
    static double weightSeconds (double v) { return 0.012 * std::pow (300.0, v); } // how long the wheel takes to get up to speed
    static double sirenCount (double v) { return 1.0 + 5.0 * v; }
    static double turnHz (double v) { return 9.0 * v * v; }
    static int octaveOf (float v) { return rotaryIndex (v, 4) - 1; } // -1 to 2
    /** The second ring of holes: how many times the first one's pitch. 0: there's none. */
    static constexpr std::array<double, 6> rows { 0.0, 6.0 / 5.0, 5.0 / 4.0, 4.0 / 3.0, 3.0 / 2.0, 2.0 };

    static PedalInfo makeInfo()
    {
        using namespace original;
        std::vector<KnobSpec> knobs {
            { "Weight",   0.48f, [] (float v) { return timeText (weightSeconds (v)); } },
            { "Town",     0.0f, [] (float v) { const auto n = sirenCount (v); return n < 1.05 ? juce::String ("one siren") : juce::String (n, std::abs (n - std::round (n)) < 0.05 ? 0 : 1) + " sirens"; } },
            { "Breath",   0.25f, [] (float v) { return v < 0.005f ? juce::String ("air") : v > 0.995f ? juce::String ("guitar") : juce::String (juce::roundToInt (100.0f * v)) + "% guitar"; } },
            { "Grit",     0.1f, outOfTen },
            { "Distance", 0.2f, [] (float v) { return v < 0.005f ? juce::String ("on the roof") : outOfTen (v); } },
            { "Turn",     0.0f, [] (float v) { return v < 0.01f ? juce::String ("still") : juce::String (turnHz (v), v < 0.35f ? 2 : 1) + " Hz"; } },
            mixSpec (0.44f),
            volumeSpec (-1.6f),
            { "Octave",   rotaryValue (1, 4), [] (float v) { const auto o = octaveOf (v); return juce::String (o > 0 ? "+" : "") + juce::String (o); } },
            { "Second row", rotaryValue (1, 6), {} },
            holdSpec ("Crank"),
        };
        knobs[octave].rotaryNames = { "-1", "0", "+1", "+2" };
        knobs[row].rotaryNames = { "Off", "Minor 3rd", "Major 3rd", "4th", "5th", "Octave" };
        knobs[row].format = [names = knobs[row].rotaryNames] (float v) { return names[(size_t) rotaryIndex (v, 6)]; };
        return withHelp ({ "allclear", "All Clear", "Jonah Audio", juce::Colour (0xffbf3019), juce::Colour (0xfffff3d6), std::move (knobs) },
                         { "how heavy the spinning wheel is. A light one follows your playing like a synth. A heavy one winds up slowly, never quite gets there, and moans all the way down when you stop.",
                           "more sirens, each on its own roof, with its own weight, starting a little late and a little out of tune.",
                           "what is blown through the siren. Left is plain air. Right is your guitar, chopped up by the spinning holes: it turns to metal while the motor hunts and snaps into tune when it arrives.",
                           "a worn-out motor. The tones grind against each other.",
                           "how far across town it is. The wind takes some of it, and it comes back off the walls.",
                           "the horn turns on its pole and sweeps past you.",
                           mixHelp, volumeHelp,
                           "where the siren sings, compared with the note you play.",
                           "a siren has two rings of holes, and with a different number in each it sings two notes at once. Six against five gives the minor third that makes air raid sirens sound the way they do.",
                           "while you hold it, the motor runs away to full speed, whatever you play. Let go and it comes back down to your note." });
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int) override
    {
        rate = newSampleRate;
        stepLength = juce::jmax (1, original::nearest (32.0 * rate / 44100.0));
        stepSeconds = stepLength / rate;
        ear.prepare (rate);
        for (auto& horn : horns)
            horn.prepare (rate);
        for (size_t side = 0; side < 2; ++side)
        {
            street[side].assign ((size_t) juce::nextPowerOfTwo ((int) std::ceil (1.2 * rate)), 0.0f);
            for (size_t i = 0; i < wallGains.size(); ++i)
                wallSamples[side][i] = original::nearest (wallSeconds[side][i] * rate);
        }
        mixer.prepare (rate);
        reset();
    }

    void reset() override
    {
        now = {};
        fresh = true;
        untilControl = 0;
        ear.reset();
        loudest = level = blow = 0.0;
        isPlaying = false;
        notes.fill (0.0f);
        notesAt = 0;
        wanted = sinceNote = 0.0;
        rowNow = 1;
        rowShare = 0.0;
        for (int i = 0; i < numSirens; ++i)
        {
            auto& s = sirens[(size_t) i];
            s = {};
            s.first = std::fmod (0.37 * i, 1.0);
            s.second = std::fmod (0.71 * i, 1.0);
            s.angle = 1.9 * i;
        }
        chance = original::Chance (41);
        for (auto& horn : horns)
            horn.reset();
        for (auto& side : street)
            std::fill (side.begin(), side.end(), 0.0f);
        streetAt = 0;
        echo = {};
        mixer.reset();
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (street[0].empty() || block.getNumChannels() == 0)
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
            const auto l = (double) left[i], r = right != nullptr ? (double) right[i] : l;
            const auto heard = sound (0.5 * (l + r));
            mixer.step();
            if (right == nullptr)
                left[i] = (float) mixer.of (l, 0.5 * (heard[0] + heard[1]));
            else
            {
                left[i] = (float) mixer.of (l, heard[0]);
                right[i] = (float) mixer.of (r, heard[1]);
            }
        }
    }

    //==============================================================================
    /** What the panel draws. For each siren: the note it sings (Hz), how loud it is, how far its horns have turned (radians: at 0 it's
        loudest, and a quarter turn later it's on the right) and how much of it is there. Then the note that's being chased (Hz, 0 for
        none), and whether Crank is down. */
    enum Light { sung = 0, loudness = sung + numSirens, facing = loudness + numSirens, there = facing + numSirens, chased = there + numSirens, cranked, numLights };
    float light (int index) const override { return juce::isPositiveAndBelow (index, (int) numLights) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f; }

private:
    //==============================================================================
    /** Listens for the note, the YIN way (de Cheveigne and Kawahara, 2002): how far does the sound have to be moved to land on itself?
        It always listens at 11025 Hz, which is every fourth sample at 44.1 kHz: which note it picks out of a chord depends on that. */
    class NoteEar
    {
    public:
        void prepare (double sampleRate) noexcept
        {
            perSample = juce::jmin (1.0, rate / sampleRate);
            dull = original::shareAtHz (950.0, sampleRate);
            reset();
        }

        void reset() noexcept
        {
            ring.fill (0.0f);
            at = waited = 0;
            due = low1 = low2 = hz = 0.0;
            last = {};
        }

        void hear (double x) noexcept
        {
            const auto before = low2;
            low1 += (x - low1) * dull;
            low2 += (low1 - low2) * dull;
            due += perSample;
            if (due < 1.0)
                return;
            due -= 1.0;
            ring[(size_t) at] = (float) (low2 - (low2 - before) * due / perSample); // (it was due between the last two samples)
            at = (at + 1) % ringLength;
            if (++waited >= 48) // about every 4 ms
            {
                waited = 0;
                find();
            }
        }

        double hz = 0.0; // the note, or 0 before there was any

    private:
        void find() noexcept
        {
            constexpr int length = window + longest + 2;
            auto power = 0.0;
            for (int i = 0; i < length; ++i)
            {
                const auto v = ring[(size_t) ((at - length + i + ringLength) % ringLength)];
                line[(size_t) i] = v;
                power += (double) v * v;
            }
            if (power / length < 1.0e-6)
                return;

            // how badly it fits when it's moved by so many samples, compared with all the shorter moves
            auto sum = 0.0;
            for (int t = 1; t <= longest + 1; ++t)
            {
                const auto d = difference (line.data(), line.data() + t);
                sum += d;
                apart[(size_t) t] = sum > 0.0 ? (float) (d * t / sum) : 1.0f;
            }
            // the first move that fits well, or else the one that fits best
            int best = 0;
            auto least = 9.0;
            for (int t = shortest; t <= longest; ++t)
            {
                const auto d = (double) apart[(size_t) t];
                const bool fits = d < 0.16 && d <= apart[(size_t) (t - 1)] && d < apart[(size_t) (t + 1)];
                if (fits || (d < least && t > shortest))
                {
                    least = d;
                    best = t;
                }
                if (fits)
                    break;
            }
            if (best == 0 || least > 0.42)
                return;

            const auto a = (double) apart[(size_t) (best - 1)], b = (double) apart[(size_t) best], c = (double) apart[(size_t) (best + 1)], bend = a - 2.0 * b + c;
            const auto found = rate / (best + (bend > 1.0e-9 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / bend) : 0.0));
            if (least > 0.2 && hz > 0.0 && std::abs (std::log2 (found / hz)) > 0.2)
                return; // not sure, and far from where we were

            // of the last three, the one in the middle: a single slip doesn't count
            last = { last[1], last[2], found };
            if (const auto middle = juce::jmax (juce::jmin (last[0], last[1]), juce::jmin (juce::jmax (last[0], last[1]), last[2])); middle > 0.0)
                hz = middle;
        }

        /** All squared differences, added up: in sixteen sums side by side, so that the compiler can work out several at once. */
        static double difference (const float* a, const float* b) noexcept
        {
            constexpr int lanes = 16, whole = window / lanes * lanes;
            std::array<double, (size_t) lanes> sums {};
            for (int i = 0; i < whole; i += lanes)
                for (int k = 0; k < lanes; ++k)
                {
                    const auto e = (double) a[i + k] - (double) b[i + k];
                    sums[(size_t) k] += e * e;
                }
            for (int i = whole; i < window; ++i)
            {
                const auto e = (double) a[i] - (double) b[i];
                sums[(size_t) (i - whole)] += e * e;
            }
            auto sum = 0.0;
            for (const auto v : sums)
                sum += v;
            return sum;
        }

        static constexpr double rate = 11025.0;
        static constexpr int ringLength = 1024, window = 170, longest = (int) (rate / 72.0), shortest = (int) (rate / 1050.0); // 72 Hz to 1050
        std::array<float, (size_t) ringLength> ring {};
        std::array<float, (size_t) (window + longest + 2)> line {};
        std::array<float, (size_t) (longest + 2)> apart {};
        double perSample = 0.25, due = 0.0, dull = 0.0, low1 = 0.0, low2 = 0.0;
        int at = 0, waited = 0;
        std::array<double, 3> last {};
    };

    //==============================================================================
    /** What the sirens blow into, one for each side. We hear how the flow of air changes, through a horn's resonances. */
    class Horn
    {
    public:
        void prepare (double sampleRate) noexcept
        {
            low.tune (470.0, 1.5, sampleRate);
            middle.tune (1230.0, 2.0, sampleRate);
            high.tune (2700.0, 1.8, sampleRate);
            change = original::shareAtHz (650.0, sampleRate);
            deep = original::shareAtHz (70.0, sampleRate);
        }

        void reset() noexcept
        {
            for (auto* band : { &low, &middle, &high })
                band->x = band->y = 0.0;
            flow = rumble = 0.0;
        }

        double run (double air) noexcept
        {
            flow += (air - flow) * change;
            const auto v = 0.45 * air + 1.5 * (air - flow);
            const auto out = 0.5 * v + 0.8 * low.run (v) + 0.95 * middle.run (v) + 0.6 * high.run (v);
            rumble += (out - rumble) * deep;
            return out - rumble;
        }

    private:
        struct Band
        {
            void tune (double hz, double q, double sampleRate) noexcept
            {
                const auto g = std::tan (juce::MathConstants<double>::pi * hz / sampleRate);
                k = 1.0 / q;
                a1 = 1.0 / (1.0 + g * (g + k));
                a2 = g * a1;
                a3 = g * a2;
            }
            double run (double in) noexcept
            {
                const auto v3 = in - y, v1 = a1 * x + a2 * v3, v2 = y + a2 * x + a3 * v3;
                x = 2.0 * v1 - x;
                y = 2.0 * v2 - y;
                return v1 * k;
            }
            double k = 1.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, x = 0.0, y = 0.0;
        };

        Band low, middle, high;
        double change = 0.0, deep = 0.0, flow = 0.0, rumble = 0.0;
    };

    //==============================================================================
    /** What sets each siren of the town apart: how many times heavier its wheel is, how long after the first one it's switched on
        (seconds), how far out of tune it is, which side it's on (-1 to 1) and how far away (0 to 1). */
    struct Post { double heavier, late, cents, side, away; };
    static constexpr std::array<Post, (size_t) numSirens> posts { Post { 1.0, 0.0, 0.0, 0.0, 0.0 },   Post { 1.7, 0.22, 8.0, -0.75, 0.45 },  Post { 0.75, 0.41, -11.0, 0.8, 0.6 },
                                                                  Post { 2.4, 0.13, 15.0, 0.4, 0.8 }, Post { 1.3, 0.63, -18.0, -0.4, 0.95 }, Post { 3.2, 0.35, 5.0, 0.95, 1.0 } };
    static constexpr double fullSpeed = 1150.0; // Hz: where Crank takes it

    struct Siren
    {
        double hz = 0.0, goal = 0.0;               // the note its wheel makes at this speed, and the one it's after
        double on = 0.0, shown = 0.0;              // whether its motor has power, and how much of it is there (Town)
        double angle = 0.0, wind = 1.0, windTo = 1.0;
        double first = 0.0, second = 0.0;          // how far round each ring of holes is, 0 to 1
        double dull1 = 0.0, dull2 = 0.0, tone = 0.0; // the treble that the distance takes
        double speed = 0.0, left = 0.0, right = 0.0, speedStep = 0.0, leftStep = 0.0, rightStep = 0.0; // these go in a straight line from step to step
    };

    /** The walls of the town: how long each takes to throw the sound back to the left and to the right, and how much of it comes.
        Every other one throws it across the street. */
    static constexpr std::array<std::array<double, 4>, 2> wallSeconds { { { 0.137, 0.241, 0.419, 0.663 }, { 0.163, 0.283, 0.367, 0.727 } } };
    static constexpr std::array<double, 4> wallGains { 0.7, 0.55, 0.5, 0.36 };

    /** Everything that's worked out once a step. */
    struct Controls
    {
        double weight = 0.0, town = 0.0, breath = 0.0, grit = 0.0, distance = 0.0, turn = 0.0; // the smoothed knobs
        double secondSpeed = 1.0, sharp = 1.0, drive = 1.0, calm = 1.0, even = 1.0, send = 0.0, back = 0.0, dull = 0.0;
    };

    /** How much of the way to go in one step, to be most of the way there after a time. */
    double shareOfStep (double seconds) const noexcept { return 1.0 - std::exp (-stepSeconds / seconds); }

    //==============================================================================
    /** Once a step: what the ear has heard, and what every motor does about it. A step is only listened to when it's over, so the
        size of a host's blocks can't matter. */
    void control (const KnobValues& k) noexcept
    {
        const auto isMoving = [this] (int knob) { return (moving >> knob & 1u) != 0; }; // by an LFO: then it comes in small steps already
        const auto shareFor = [&] (int knob) { return shareOfStep (isMoving (knob) ? 0.003 : 0.03); };
        const auto follow = [&] (double& value, int knob) { value += ((double) k[(size_t) knob] - value) * (fresh ? 1.0 : shareFor (knob)); };
        follow (now.weight, weight);
        follow (now.town, town);
        follow (now.breath, breath);
        follow (now.grit, grit);
        follow (now.distance, distance);
        follow (now.turn, turn);
        fresh = false;
        mixer.set (k[mix], k[volume], isMoving (mix), isMoving (volume));

        const auto top = std::exchange (loudest, 0.0);
        level += (top - level) * shareOfStep (top > level ? 0.004 : 0.16);
        if (level > 0.022)
            isPlaying = true;
        else if (level < 0.009)
            isPlaying = false;

        // The switch: is the power on, and which note does the motor want? It's written down for 0.7 seconds, for the sirens that
        // react late. The newest one is always there at once.
        const bool isCranked = k[crank] >= 0.5f, hasPower = isCranked || (isPlaying && ear.hz > 0.0);
        constexpr auto noteSeconds = 0.7 / notesKept;
        for (sinceNote += stepSeconds; sinceNote >= noteSeconds; sinceNote -= noteSeconds)
        {
            notesAt = (notesAt + 1) % notesKept;
            notes[(size_t) notesAt] = (float) wanted;
        }
        wanted = isCranked ? -1.0 : hasPower ? ear.hz : 0.0; // (-1: full speed)
        notes[(size_t) notesAt] = (float) wanted;

        const auto blowTo = ! hasPower ? 0.0 : isCranked ? 0.8 : 0.3 + 0.7 * juce::jmin (1.0, 2.6 * level);
        blow += (blowTo - blow) * shareOfStep (blowTo > blow ? 0.012 + 0.05 * now.weight : 0.09 + 1.3 * now.weight);

        // another second row: the old one goes first
        if (const auto rowTo = rotaryIndex (k[row], (int) rows.size()); rowTo != rowNow)
        {
            rowShare -= stepSeconds / 0.02;
            if (rowShare <= 0.0)
            {
                rowShare = 0.0;
                rowNow = rowTo;
            }
        }
        else if (rowNow > 0)
            rowShare = juce::jmin (1.0, rowShare + stepSeconds / 0.02);
        now.secondSpeed = rowNow > 0 ? rows[(size_t) rowNow] : 1.0;

        // the wind turns now and then
        for (auto& s : sirens)
            if (chance.next() < 0.9 * stepSeconds)
                s.windTo = chance.next();

        const auto heaviness = weightSeconds (now.weight), spread = juce::jmin (1.0, 3.0 * now.town);
        const auto turnsNow = turnHz (now.turn), turning = juce::jmin (1.0, 7.0 * now.turn), appears = shareFor (town);
        const auto between = [] (double a, double b, double t) { return a + (b - a) * t; };
        auto together = 0.0;
        for (int i = 0; i < numSirens; ++i)
        {
            auto& s = sirens[(size_t) i];
            const auto& post = posts[(size_t) i];
            s.shown += (juce::jlimit (0.0, 1.0, sirenCount (now.town) - i) - s.shown) * appears;
            together += s.shown * s.shown;

            // the motor
            const auto late = original::nearest (post.late * spread * (0.25 + 0.75 * now.weight) / 0.7 * (notesKept - 1));
            const auto note = (double) notes[(size_t) ((notesAt - late + notesKept) % notesKept)];
            const auto heavy = heaviness * between (1.0, post.heavier, spread);
            if (note < 0.0 || note > 0.0)
            {
                s.goal = note < 0.0 ? fullSpeed * (1.0 + 0.09 * std::sin (2.4 * i)) : note * std::pow (2.0, octaveOf (k[octave]) + post.cents * spread / 1200.0);
                s.hz += (s.goal - s.hz) * shareOfStep (note < 0.0 ? juce::jmax (0.7, 0.6 * heavy) : heavy);
                s.on += (1.0 - s.on) * shareOfStep (0.03);
            }
            else // without power it coasts down
            {
                s.hz *= std::exp (-stepSeconds / (0.25 + 1.6 * heavy));
                s.on *= std::exp (-stepSeconds / (0.1 + 1.1 * heavy));
            }
            if (s.hz < 0.01)
                s.hz = 0.0;

            // how much of it gets here, and from where
            s.wind += (s.windTo - s.wind) * shareOfStep (0.6);
            s.angle += original::twoPi * turnsNow * (1.0 + 0.13 * std::sin (3.1 * i)) * stepSeconds;
            if (s.angle > original::twoPi)
                s.angle -= original::twoPi;
            const auto beam = between (1.0, 0.12 + 1.5 * std::pow (0.5 + 0.5 * std::cos (s.angle), 1.6), turning);
            const auto away = now.distance * (0.45 + 0.55 * post.away * spread);
            const auto spun = s.goal > 0.0 ? juce::jmin (1.0, s.hz / s.goal) : 0.0;
            const auto loud = s.shown * s.on * spun * spun * blow * beam * std::sqrt (420.0 / juce::jmax (420.0, s.hz)) * (1.0 - 0.55 * away * (1.0 - s.wind)) * between (1.0, 1.0 - 0.5 * post.away, spread);
            const auto pan = juce::jlimit (-1.0, 1.0, post.side * spread + 0.75 * std::sin (s.angle) * turning), a = (pan + 1.0) * juce::MathConstants<double>::pi / 4.0;
            s.leftStep = (loud * std::cos (a) * 1.414 - s.left) / stepLength;
            s.rightStep = (loud * std::sin (a) * 1.414 - s.right) / stepLength;
            s.speedStep = (s.hz / rate - s.speed) / stepLength;
            s.tone = original::shareAtHz (8500.0 * std::pow (0.075, away), rate);

            const auto show = [&] (Light first, double v) { lights[(size_t) (first + i)].store ((float) v, std::memory_order_relaxed); };
            show (sung, s.hz);
            show (loudness, loud);
            show (facing, s.angle);
            show (there, s.shown);
        }
        lights[chased].store (isPlaying ? (float) ear.hz : 0.0f, std::memory_order_relaxed);
        lights[cranked].store (isCranked ? 1.0f : 0.0f, std::memory_order_relaxed);

        now.even = 1.0 / std::sqrt (juce::jmax (1.0, together));
        now.sharp = 1.25 + 5.0 * now.grit;
        now.drive = 1.0 + 9.0 * now.grit * now.grit;
        now.calm = 1.0 / std::tanh (0.62 * now.drive) * 0.62;
        now.send = 0.62 * now.distance;
        now.back = 0.42 * now.distance;
        now.dull = original::shareAtHz (2300.0 - 1100.0 * now.distance, rate);
    }

    /** One sample of the whole town, left and right. */
    std::array<double, 2> sound (double x) noexcept
    {
        ear.hear (x);
        loudest = juce::jmax (loudest, std::abs (x));

        // how far the holes line up: a rounded trapezoid, not a perfect wave
        const auto openness = [this] (double round)
        {
            const auto v = juce::jlimit (-1.0, 1.0, now.sharp * (4.0 * std::abs (round - 0.5) - 1.3));
            return v * (1.5 - 0.5 * v * v);
        };
        auto left = 0.0, right = 0.0;
        for (auto& s : sirens)
        {
            s.speed += s.speedStep;
            s.left += s.leftStep;
            s.right += s.rightStep;
            if (s.shown < 0.001)
                continue;
            s.first += s.speed;
            if (s.first >= 1.0)
                s.first -= 1.0;
            s.second += s.speed * now.secondSpeed;
            if (s.second >= 1.0)
                s.second -= 1.0;
            const auto p = openness (s.first), q = openness (s.second) * rowShare;
            const auto air = 0.2 * (p + 0.85 * q + 0.3 * now.grit * p * q), blown = x * (0.2 + 1.15 * (p + 0.7 * q));
            auto v = air * (1.0 - now.breath) + blown * now.breath * 0.95;
            if (now.grit > 0.004)
                v = std::tanh (v * now.drive * 3.1) * now.calm * 0.33;
            s.dull1 += (v - s.dull1) * s.tone;
            s.dull2 += (s.dull1 - s.dull2) * s.tone;
            left += s.dull2 * s.left;
            right += s.dull2 * s.right;
        }
        const std::array<double, 2> played { horns[0].run (left * now.even), horns[1].run (right * now.even) };

        // and off the walls of the town
        const auto length = (int) street[0].size();
        for (size_t side = 0; side < 2; ++side)
        {
            auto back = 0.0;
            for (size_t i = 0; i < wallGains.size(); ++i)
                back += (double) street[(side + i) % 2][(size_t) ((streetAt - wallSamples[side][i]) & (length - 1))] * wallGains[i];
            echo[side] += (back - echo[side]) * now.dull;
        }
        for (size_t side = 0; side < 2; ++side)
            street[side][(size_t) streetAt] = (float) (played[side] * now.send + echo[1 - side] * now.back);
        streetAt = (streetAt + 1) & (length - 1);
        const auto direct = 1.0 - 0.35 * now.distance;
        return { played[0] * direct + echo[0], played[1] * direct + echo[1] };
    }

    //==============================================================================
    double rate = 44100.0, stepSeconds = 0.0;
    int stepLength = 32; // everything but the sound itself is worked out once in 32 samples at 44.1 kHz, and as often at any other rate
    std::uint64_t moving = 0;
    int untilControl = 0;
    bool fresh = true;
    Controls now;

    NoteEar ear;
    double loudest = 0.0, level = 0.0, blow = 0.0; // the loudest sample of this step, how hard the guitar is played, and how hard the sirens blow
    bool isPlaying = false;
    static constexpr int notesKept = 512;
    std::array<float, (size_t) notesKept> notes {}; // that the motor was told: Hz, 0 for no power, -1 for full speed
    int notesAt = 0;
    double wanted = 0.0, sinceNote = 0.0;

    int rowNow = 1;
    double rowShare = 0.0; // how much of the second row is there
    std::array<Siren, (size_t) numSirens> sirens;
    original::Chance chance { 41 };
    std::array<Horn, 2> horns;
    std::array<std::vector<float>, 2> street; // the sound that's on its way between the walls
    std::array<std::array<int, 4>, 2> wallSamples {};
    int streetAt = 0;
    std::array<double, 2> echo {};
    original::MixAndVolume mixer;
    std::array<std::atomic<float>, (size_t) numLights> lights {};
};
} // namespace pe
