#pragma once

#include "OriginalParts.h"

#include <algorithm>
#include <vector>

namespace pe
{
/** Murmuration: a delay where every echo is a bird. The flock really flies, by the rule that field studies found in starlings: each
    bird keeps track of its seven nearest neighbours. A bird's distance is its echo time, its place in the sky is its place in the
    stereo picture, and it bends in pitch as it flies toward you or away. A hard pick startles them. */
class Murmuration final : public Pedal
{
public:
    /** The order is part of every saved board: a new control goes to the end. */
    enum Knob { birds, distance, scatter, wind, flutter, startle, song, back, mix, volume, hawk, numKnobs };

    // What the knobs mean
    static constexpr int flockSize = 48;
    static double birdCount (double v) { return 1.0 + 47.0 * std::pow (v, 1.7); }
    static double distanceSeconds (double v) { return 0.9 * std::pow (v, 1.6); }
    static double scatterSeconds (double v) { return 0.0025 * std::pow (480.0, v); }
    static double windSpeed (double v) { return 0.12 * std::pow (32.0, v); }

    static PedalInfo makeInfo()
    {
        using namespace original;
        std::vector<KnobSpec> knobs {
            { "Birds",    0.9f, [] (float v) { const auto n = nearest (birdCount (v)); return n == 1 ? juce::String ("one") : juce::String (n); } },
            { "Distance", 0.0f, [] (float v) { return v < 0.02f ? juce::String ("overhead") : timeText (distanceSeconds (v)); } },
            { "Scatter",  0.47f, [] (float v) { return timeText (scatterSeconds (v)); } },
            { "Wind",     0.5f, [] (float v) { return juce::String (windSpeed (v), 1) + "x"; } },
            { "Flutter",  0.3f, outOfTen },
            { "Startle",  0.0f, outOfTen },
            { "Song",     0.0f, [] (float v) { return v < 0.03f ? juce::String ("none") : juce::String (nearest (100.0 * juce::jlimit (0.0, 1.0, (1.02 * v - 0.04) / 0.84 + 0.04))) + "%"; } },
            { "Return",   0.0f, outOfTen },
            mixSpec (0.62f),
            volumeSpec (-1.5f),
            holdSpec ("Hawk"),
        };
        return withHelp ({ "murmuration", "Murmuration", "Jonah Audio", juce::Colour (0xfff0ba90), juce::Colour (0xff371533), std::move (knobs) },
                         { "how many echoes there are, from a single bird to forty-eight.",
                           "how far away the flock is: the wait before the first echo.",
                           "how far apart they fly. Close together they're a thick chorus. Spread out they're a cloud of echoes.",
                           "how fast they fly.",
                           "how much the pitch bends with every wingbeat and every turn.",
                           "a hard pick frightens the flock. The birds burst apart with their pitches diving, then find each other again.",
                           "how many of the birds sing an octave higher.",
                           "the flock echoes its own echoes. High settings never quite die away.",
                           mixHelp, volumeHelp,
                           "while you hold it, a hawk chases the flock through your sound. Let go and they settle down." });
    }

    //==============================================================================
    /** Forty-eight starlings in the air. Each stays with its seven nearest neighbours, however far away those are, flies the way they
        fly and keeps from touching them (Ballerini and others, "Interaction ruling animal collective behavior depends on
        topological rather than metric distance", PNAS 105, 2008), and none of them leaves the roost.

        A flight like this is chaotic: a difference in the last digit grows until two flocks have nothing in common any more. This is
        the listening page's own flock, bird for bird, because places, speeds and ways out are kept as float and everything else as
        double, as they were there, and the sums are done in the same order. (The tests let it fly without any sound.) */
    class Flock
    {
    public:
        using Vec = std::array<float, 3>; // across, up, and away from you
        template <typename T> using PerBird = std::array<T, (size_t) flockSize>;

        Flock() noexcept
        {
            for (size_t i = 0; i < (size_t) flockSize; ++i)
                for (size_t axis = 0; axis < 3; ++axis)
                {
                    place[i][axis] = (float) ((chance.next() - 0.5) * 1.1);
                    speed[i][axis] = (float) ((chance.next() - 0.5) * 0.8);
                }
            for (auto& w : wing)
                w = chance.next() * original::twoPi;
            for (auto& b : beat)
                b = 4.0 + 5.0 * chance.next();
            for (auto& k : kick)
                k = chance.next() * 2.0 - 1.0;
        }

        /** One moment of flying. */
        void fly (double seconds, double windNow, bool isHunted) noexcept
        {
            if (steps++ % 10 == 0)
                meetNeighbours();
            clock += seconds * windNow;
            const std::array<double, 3> home { 0.42 * std::sin (clock * 0.31), 0.24 * std::sin (clock * 0.47 + 1.0), 0.45 * std::sin (clock * 0.23 + 2.0) };

            std::array<double, 3> middle {};
            for (const auto& p : place)
                for (size_t axis = 0; axis < 3; ++axis)
                    middle[axis] += p[axis];
            for (auto& m : middle)
                m /= flockSize;
            middleAcross = middle[0];
            moveHawk (seconds, middle, isHunted);

            const auto nervesLast = std::exp (-seconds / 1.1), fearLasts = std::exp (-seconds / 0.38);
            for (size_t i = 0; i < (size_t) flockSize; ++i)
            {
                auto& p = place[i];
                auto& v = speed[i];
                std::array<double, 3> together {}, along {}, apart {};
                for (const auto n : neighbours[i])
                {
                    std::array<double, 3> to;
                    for (size_t axis = 0; axis < 3; ++axis)
                    {
                        to[axis] = (double) place[n][axis] - p[axis];
                        together[axis] += to[axis];
                        along[axis] += speed[n][axis];
                    }
                    const auto q = to[0] * to[0] + to[1] * to[1] + to[2] * to[2] + 1.0e-4;
                    const auto tooClose = q < 0.05 ? (0.05 - q) / q * 0.05 : 0.0;
                    for (size_t axis = 0; axis < 3; ++axis)
                        apart[axis] -= to[axis] * tooClose;
                }

                const auto f = fear[i], calm = 1.0 - 0.8 * f;
                static constexpr std::array<double, 3> homesick { 0.7, 1.7, 0.7 }, panicky { 9.0, 7.0, 9.0 };
                std::array<double, 3> push;
                for (size_t axis = 0; axis < 3; ++axis)
                {
                    push[axis] = together[axis] * 0.42 * calm + (along[axis] / numNear - v[axis]) * 2.6 * calm + apart[axis] * 16.0 + (home[axis] - p[axis]) * homesick[axis];
                    push[axis] += wayOut[i][axis] * f * panicky[axis];
                }
                if (isHunted)
                {
                    const auto [away, q] = from (p, { hawk[0], hawk[1], hawk[2] }, 0.05);
                    if (q < 0.75)
                    {
                        fear[i] = juce::jmax (f, 1.0 - q * 0.55);
                        wayOut[i] = away;
                        if (chance.next() < seconds * 5.0)
                            kick[i] = chance.next() * 2.0 - 1.0;
                    }
                }

                const auto h = seconds * windNow * (1.0 + 1.6 * f);
                for (size_t axis = 0; axis < 3; ++axis)
                    v[axis] = (float) (v[axis] + push[axis] * h);
                const auto s = std::sqrt ((double) v[0] * v[0] + (double) v[1] * v[1] + (double) v[2] * v[2]) + 1.0e-6;
                const auto go = 0.62 * (1.0 + 1.7 * f), k = 1.0 + (go / s - 1.0) * juce::jmin (1.0, h * 3.0);
                for (size_t axis = 0; axis < 3; ++axis)
                {
                    v[axis] = (float) (v[axis] * k);
                    p[axis] = (float) (p[axis] + v[axis] * h);
                }
                nerves[i] = juce::jmax (nerves[i] * nervesLast, fear[i]);
                fear[i] *= fearLasts;
            }
            spreadAlarms (seconds);
        }

        /** A pick: force is how hard, nervous how easily they're frightened. */
        void hearPick (double force, double nervous) noexcept
        {
            const auto side = chance.next() * original::twoPi;
            if (nervous <= 0.01)
                return;
            if (numAlarms == (int) alarms.size()) // (never: one is over in 0.56 s, and picks are at least 0.11 s apart)
                forgetOldestAlarm();
            alarms[(size_t) numAlarms++] = { { 1.3 * std::cos (side), -0.5, 1.3 * std::sin (side) }, 0.0, juce::jlimit (0.0, 1.0, 0.25 + force * 1.1) * juce::jmin (1.0, nervous * 2.0), {} };
        }

        PerBird<Vec> place, speed;
        PerBird<double> fear {}, nerves {}; // fear is over in half a second, nerves take a few
        PerBird<double> kick;               // which way fright sends the pitch, -1 to 1
        PerBird<double> wing, beat;         // where in its beat a wing is, and how many of them a second
        Vec hawk { 2.2f, 1.4f, 0.0f };
        double middleAcross = 0.0;

    private:
        static constexpr int numNear = 7;

        /** An alarm runs through the flock from one side to the other. */
        struct Alarm
        {
            std::array<double, 3> start;
            double reach = 0.0, force = 0.0;
            PerBird<bool> told {};
        };

        /** The way from a point to a bird, and how far that is (and a little more, for the hawk). */
        static std::pair<Vec, double> from (const Vec& p, const std::array<double, 3>& point, double more = 0.0) noexcept
        {
            const auto x = p[0] - point[0], y = p[1] - point[1], z = p[2] - point[2], q = std::sqrt (x * x + y * y + z * z) + more;
            return { { (float) (x / q), (float) (y / q), (float) (z / q) }, q };
        }

        void meetNeighbours() noexcept
        {
            for (size_t i = 0; i < (size_t) flockSize; ++i)
            {
                std::array<float, (size_t) numNear> distances;
                distances.fill (1.0e9f);
                for (size_t j = 0; j < (size_t) flockSize; ++j)
                {
                    if (i == j)
                        continue;
                    const auto x = (double) place[i][0] - place[j][0], y = (double) place[i][1] - place[j][1], z = (double) place[i][2] - place[j][2], q = x * x + y * y + z * z;
                    if (q >= distances.back())
                        continue;
                    auto k = (size_t) numNear - 1;
                    for (; k > 0 && distances[k - 1] > q; --k)
                    {
                        distances[k] = distances[k - 1];
                        neighbours[i][k] = neighbours[i][k - 1];
                    }
                    distances[k] = (float) q;
                    neighbours[i][k] = (std::uint8_t) j;
                }
            }
        }

        void moveHawk (double seconds, const std::array<double, 3>& middle, bool isHunting) noexcept
        {
            const auto go = [&] (size_t axis, double to, double share) { hawk[axis] = (float) (hawk[axis] + (to - hawk[axis]) * share); };
            if (isHunting) // round and round through the middle of them
            {
                const auto s = (double) steps * seconds * 5.0, share = 1.0 - std::exp (-seconds * 5.0);
                go (0, middle[0] + 0.75 * std::sin (s), share);
                go (1, middle[1] + 0.45 * std::sin (s * 1.3 + 1.0), share);
                go (2, middle[2] + 0.7 * std::cos (s), share);
            }
            else // it waits out of sight
            {
                const auto share = 1.0 - std::exp (-seconds * 1.3);
                go (0, 2.4, share);
                go (1, 1.5, share);
            }
        }

        void spreadAlarms (double seconds) noexcept
        {
            for (int n = 0; n < numAlarms; ++n)
            {
                auto& a = alarms[(size_t) n];
                a.reach += seconds * 9.0;
                for (size_t i = 0; i < (size_t) flockSize; ++i)
                {
                    if (a.told[i])
                        continue;
                    const auto [away, q] = from (place[i], a.start);
                    if (q < a.reach)
                    {
                        a.told[i] = true;
                        fear[i] = juce::jmax (fear[i], a.force);
                        wayOut[i] = away;
                        kick[i] = chance.next() * 2.0 - 1.0;
                    }
                }
            }
            if (numAlarms > 0 && alarms.front().reach > 5.0)
                forgetOldestAlarm();
        }
        void forgetOldestAlarm() noexcept { std::move (alarms.begin() + 1, alarms.begin() + numAlarms--, alarms.begin()); }

        original::Chance chance { 23 };
        PerBird<Vec> wayOut {}; // of whatever frightened it last
        PerBird<std::array<std::uint8_t, (size_t) numNear>> neighbours {};
        std::array<Alarm, 8> alarms;
        int numAlarms = 0;
        double clock = 0.0;
        std::int64_t steps = 0;
    };

    //==============================================================================
    void prepare (double newSampleRate, int, int) override
    {
        rate = newSampleRate;
        ringSize = juce::nextPowerOfTwo ((int) std::ceil (rate * 4.0));
        for (auto* ring : { &low, &high })
            ring->assign ((size_t) ringSize, 0.0f);
        ear.prepare (rate);
        mixer.prepare (rate);
        reset();
    }

    void reset() override
    {
        flock = {};
        echo = {};
        for (auto* ring : { &low, &high })
            std::fill (ring->begin(), ring->end(), 0.0f);
        ear.reset();
        mixer.reset();
        write = untilControl = 0;
        up = 0.2;
        fedBack = backLow = backHigh = 0.0;
        fresh = true;
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        if (low.empty())
            return;
        auto* const left = block.getChannelPointer (0);
        auto* const right = block.getNumChannels() > 1 ? block.getChannelPointer (1) : nullptr;
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            if (--untilControl < 0)
            {
                control (k);
                untilControl = stepLength - 1;
            }
            const auto l = (double) left[i], r = right != nullptr ? (double) right[i] : l;
            const auto [fromLeft, fromRight] = passOver (0.5 * (l + r));
            mixer.step();
            if (right != nullptr)
            {
                left[i] = (float) mixer.of (l, fromLeft);
                right[i] = (float) mixer.of (r, fromRight);
            }
            else
                left[i] = (float) mixer.of (l, 0.5 * (fromLeft + fromRight));
        }
    }

    //==============================================================================
    // What the panel draws

    /** One bird at this moment. */
    struct Look
    {
        float x = 0.0f, y = 0.0f, z = 0.0f;    // across, up and away, each about -1.5 to 1.5
        float vx = 0.0f, vy = 0.0f, vz = 0.0f; // which way it's flying
        float isThere = 0.0f, sings = 0.0f, isAfraid = 0.0f; // each 0 to 1
        static constexpr int size = 9;
    };
    /** First the Looks of all the birds, then the hawk's place and whether it hunts. */
    enum Light { hawkPlace = flockSize * Look::size, hunting = hawkPlace + 3, numLights };
    float light (int index) const override { return juce::isPositiveAndBelow (index, (int) numLights) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f; }

    template <typename GetLight>
    static Look lookFrom (GetLight&& get, int bird)
    {
        const auto at = bird * Look::size;
        return { get (at), get (at + 1), get (at + 2), get (at + 3), get (at + 4), get (at + 5), get (at + 6), get (at + 7), get (at + 8) };
    }

    /** How far a bird bends its echo just now, in semitones. */
    double bend (int bird) const noexcept { return 12.0 * std::log2 (juce::jmax (0.01, 1.0 - echo.headStep[(size_t) bird])); }

private:
    static constexpr int stepLength = 64; // how often the birds move, in samples: on the way there everything glides
    using Row = Flock::PerBird<double>;

    /** What each bird does with the sound. */
    struct Echoes
    {
        Echoes() noexcept
        {
            for (size_t i = 0; i < (size_t) flockSize; ++i)
            {
                own[i] = std::fmod ((double) i * 0.618034 + 0.13, 1.0);
                sings[i] = std::fmod ((double) i * 0.381966 + 0.5, 1.0) * 0.84 + 0.04;
            }
            here.fill (1.0);
        }

        Row own, sings;                     // its own place in the row of echoes, and how far up Song has to be for it to sing
        Row delay {}, speed {};             // how late it is, in seconds, and how fast that changes: that's the bend
        Row shown {};                       // whether Birds lets it fly
        Row here;                           // 0 while it moves house
        Flock::PerBird<bool> leaving {};
        Row head {}, left {}, right {};     // where it reads, in samples, and how loud it is on both sides
        Row headStep {}, leftStep {}, rightStep {};
        Row dark {}, tone {};               // the far ones are darker
        Row voice {};                       // 1 when it sings
    };

    struct Knobs { double birds = 0.0, distance = 0.0, scatter = 0.0, wind = 0.0, flutter = 0.0, startle = 0.0, song = 0.0, back = 0.0; };

    /** Everything that's worked out once a step: where every bird has to be at the end of it. */
    void control (const KnobValues& k) noexcept
    {
        using original::shareAtHz;
        const auto dt = stepLength / rate;
        const auto sharePer = [dt] (double seconds) { return 1.0 - std::exp (-dt / seconds); };
        const auto ease = 1.0 - std::exp (-stepLength / (0.03 * rate)), quick = 1.0 - std::exp (-stepLength / (0.003 * rate));
        const auto isMoving = [this] (int knob) { return (moving >> knob & 1u) != 0; };
        const auto follow = [&] (double& value, int knob) // (one that an LFO moves comes in small steps already)
        {
            const auto wanted = (double) k[(size_t) knob];
            value = fresh ? wanted : value + (wanted - value) * (isMoving (knob) ? quick : ease);
        };
        follow (now.birds, birds);
        follow (now.distance, distance);
        follow (now.scatter, scatter);
        follow (now.wind, wind);
        follow (now.flutter, flutter);
        follow (now.startle, startle);
        follow (now.song, song);
        follow (now.back, back);
        mixer.set (k[mix], k[volume], isMoving (mix), isMoving (volume));
        const bool isHunted = k[hawk] >= 0.5f;

        flock.fly (dt, windSpeed (now.wind), isHunted);

        const auto howMany = birdCount (now.birds), away = distanceSeconds (now.distance), room = scatterSeconds (now.scatter), bend = now.flutter;
        const auto vibrato = (std::pow (2.0, 1.3 * bend * bend / 12.0) - 1.0) / original::twoPi, roam = 0.2 + 0.5 * bend;
        const auto same = std::exp (-room / 0.006), even = 1.0 / std::sqrt (howMany + howMany * (howMany - 1.0) * same);
        const auto calls = juce::jlimit (0.0, 1.0, now.song * 1.02), panic = isHunted ? juce::jmax (now.startle, 0.75) : now.startle;
        auto& e = echo;
        flying = 0;
        for (size_t i = 0; i < (size_t) flockSize; ++i)
        {
            const auto x = (double) flock.place[i][0], z = (double) flock.place[i][2], u = juce::jlimit (0.0, 1.0, 0.5 + 0.42 * z), spot = e.own[i] * (1.0 - roam) + u * roam;
            const auto f = flock.fear[i] * panic;
            flock.nerves[i] = juce::jmax (flock.nerves[i], flock.fear[i]);
            const auto target = away + room * spot + 0.0015 + f * 0.33 * juce::jmax (0.0, flock.kick[i] + 0.25);
            const auto n = flock.nerves[i] * panic, cap = juce::jmin (24.0, 0.12 + 5.0 * bend * bend + 14.0 * f + 9.0 * n); // as far as it may bend, in semitones
            const auto down = 1.0 - std::pow (2.0, -cap / 12.0), upwards = std::pow (2.0, cap / 12.0) - 1.0;
            if (fresh)
                e.delay[i] = target;
            // a bird that's far from where it should be goes silent, and turns up there: a turned knob doesn't sweep for half a minute
            const auto gap = target - e.delay[i];
            if (! e.leaving[i] && f < 0.02 && n < 0.12 && std::abs (gap) > 0.03 + 0.3 * room)
                e.leaving[i] = true;
            if (e.leaving[i])
            {
                e.here[i] -= dt / 0.03;
                if (e.here[i] <= 0.0)
                {
                    e.here[i] = 0.0;
                    e.leaving[i] = false;
                    e.delay[i] = target;
                    e.speed[i] = 0.0;
                }
            }
            else
                e.here[i] = juce::jmin (1.0, e.here[i] + dt / 0.03);
            e.speed[i] += (juce::jlimit (-upwards, down, gap * (3.0 + 9.0 * f + 5.0 * n)) - e.speed[i]) * sharePer (0.028);
            e.delay[i] = juce::jmax (0.0012, e.delay[i] + e.speed[i] * dt);
            auto& wing = flock.wing[i];
            wing += original::twoPi * flock.beat[i] * (1.0 + 1.2 * f) * dt;
            if (wing > original::twoPi)
                wing -= original::twoPi;
            const auto headTo = juce::jmax (2.5, (e.delay[i] + vibrato / flock.beat[i] * (1.0 + std::sin (wing))) * rate);

            e.shown[i] += (juce::jlimit (0.0, 1.0, howMany - (double) i) - e.shown[i]) * sharePer (0.05);
            const auto gain = e.shown[i] * e.here[i] * even * (1.12 - 0.5 * u);
            const auto pan = howMany < 1.5 ? 0.35 * x : juce::jlimit (-1.0, 1.0, (x - 0.92 * flock.middleAcross) * 1.25), angle = (pan + 1.0) * juce::MathConstants<double>::pi / 4.0;
            const auto leftTo = gain * std::cos (angle) * 1.414, rightTo = gain * std::sin (angle) * 1.414;
            if (fresh)
            {
                e.head[i] = headTo;
                e.left[i] = leftTo;
                e.right[i] = rightTo;
            }
            if (e.shown[i] > 0.001) // (the ones that fly are always the first so many)
            {
                flying = i + 1;
                e.headStep[i] = (headTo - e.head[i]) / stepLength;
                e.leftStep[i] = (leftTo - e.left[i]) / stepLength;
                e.rightStep[i] = (rightTo - e.right[i]) / stepLength;
            }
            else
            {
                e.head[i] = headTo;
                e.left[i] = e.right[i] = 0.0;
            }
            if (e.here[i] <= 0.0)
            {
                e.head[i] = e.delay[i] * rate + 2.5;
                e.headStep[i] = 0.0;
            }
            e.voice[i] += (juce::jlimit (0.0, 1.0, (calls - e.sings[i]) * 8.0) - e.voice[i]) * (isMoving (song) ? quick : ease);
            e.tone[i] = shareAtHz (9500.0 * std::pow (0.27, u), rate);
        }
        fresh = false;

        anySing = calls > 0.0;
        leaders = juce::jlimit (1.0, 4.0, howMany);
        returns = std::pow (now.back, 0.8) * 1.02;
        bright = shareAtHz (4200.0, rate);
        deep = shareAtHz (95.0, rate);
        show (isHunted);
    }

    /** One sample: what the birds make of it, left and right. */
    std::pair<double, double> passOver (double x) noexcept
    {
        ear.hear (x);
        if (ear.force > 0.0)
            flock.hearPick (ear.force, now.startle);

        const auto mask = ringSize - 1;
        low[(size_t) write] = (float) (x + fedBack);
        // the same an octave up, for the ones that sing: two heads take turns running at double speed
        const auto span = 0.05 * rate;
        up -= 1.0 / span;
        if (up < 0.0)
            up += 1.0;
        if (anySing)
        {
            const auto other = up < 0.5 ? up + 0.5 : up - 0.5, wave = std::sin (juce::MathConstants<double>::pi * up), share = wave * wave;
            high[(size_t) write] = (float) (original::readRing (low.data(), mask, write, up * span + 2.0) * share + original::readRing (low.data(), mask, write, other * span + 2.0) * (1.0 - share));
        }
        else
            high[(size_t) write] = 0.0f;

        auto& e = echo;
        auto left = 0.0, right = 0.0, lead = 0.0;
        for (size_t i = 0; i < flying; ++i)
        {
            e.head[i] += e.headStep[i];
            auto s = e.voice[i] < 1.0 ? original::readRing (low.data(), mask, write, e.head[i]) : 0.0;
            if (e.voice[i] > 0.0)
                s += (original::readRing (high.data(), mask, write, e.head[i]) * 1.15 - s) * e.voice[i];
            s = e.dark[i] += (s - e.dark[i]) * e.tone[i];
            if (i < 4)
                lead += s * e.shown[i] * e.here[i];
            left += s * (e.left[i] += e.leftStep[i]);
            right += s * (e.right[i] += e.rightStep[i]);
        }

        // Return: the first few birds are heard by the whole flock again
        lead = lead / leaders * (1.0 + 0.35 * (leaders - 1.0) / 3.0);
        backLow += (lead - backLow) * bright;
        backHigh += (backLow - backHigh) * deep;
        const auto f = (backLow - backHigh) * returns;
        fedBack = f / (1.0 + std::abs (f) * 0.9);
        write = (write + 1) & mask;
        return { left, right };
    }

    void show (bool isHunted) noexcept
    {
        const auto put = [this] (int at, double v) { lights[(size_t) at].store ((float) v, std::memory_order_relaxed); };
        for (int bird = 0; bird < flockSize; ++bird)
        {
            const auto i = (size_t) bird;
            auto at = bird * Look::size;
            for (const auto v : flock.place[i])
                put (at++, v);
            for (const auto v : flock.speed[i])
                put (at++, v);
            put (at++, echo.shown[i]);
            put (at++, echo.voice[i]);
            put (at++, flock.fear[i]);
        }
        for (int axis = 0; axis < 3; ++axis)
            put (hawkPlace + axis, flock.hawk[(size_t) axis]);
        put (hunting, isHunted ? 1.0 : 0.0);
    }

    //==============================================================================
    double rate = 44100.0;
    std::uint64_t moving = 0;
    original::PickEar ear;
    original::MixAndVolume mixer;
    Flock flock;
    Echoes echo;
    size_t flying = 0; // how many are heard now

    std::vector<float> low, high; // what was played (with what came back), and the same an octave up
    int ringSize = 0, write = 0, untilControl = 0;
    double up = 0.2;
    double fedBack = 0.0, backLow = 0.0, backHigh = 0.0;

    Knobs now; // the smoothed ones
    bool fresh = true, anySing = false;
    double leaders = 1.0, returns = 0.0, bright = 0.0, deep = 0.0;

    std::array<std::atomic<float>, (size_t) numLights> lights {};
};
} // namespace pe
