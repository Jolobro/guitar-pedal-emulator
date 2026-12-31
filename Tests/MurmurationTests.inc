// Murmuration tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --murmuration, or one part of it with --murmuration=2).

namespace murmurationtests
{
namespace
{
using namespace originals;
using P = pe::Murmuration;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js -- flock   (see Tools/Originals/reference.js)
const std::vector<originals::Setting> settings {
    { "Dusk", { 0.899999976f, 0.0f, 0.469999999f, 0.5f, 0.300000012f, 0.0f, 0.0f, 0.0f, 0.620000005f, 0.625f } },
    { "Startled", { 0.850000024f, 0.0f, 0.400000006f, 0.620000005f, 0.280000001f, 0.899999976f, 0.0f, 0.0f, 0.680000007f, 0.661111116f } },
    { "Sun-faded tape", { 0.239999995f, 0.0f, 0.360000014f, 0.360000014f, 0.600000024f, 0.0f, 0.0f, 0.0f, 0.899999976f, 0.694444418f } },
    { "Rolling cloud", { 0.720000029f, 0.25f, 0.930000007f, 0.449999988f, 0.159999996f, 0.0f, 0.0f, 0.349999994f, 0.439999998f, 0.602777779f } },
    { "One lost bird", { 0.0f, 0.560000002f, 0.720000029f, 0.600000024f, 0.519999981f, 0.0f, 0.0f, 0.620000005f, 0.419999987f, 0.586111128f } },
    { "Dawn chorus", { 0.800000012f, 0.100000001f, 0.800000012f, 0.5f, 0.300000012f, 0.0f, 0.75f, 0.449999988f, 0.479999989f, 0.580555558f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.102158f, 0.105765f, { -0.032611f, -0.171846f, -0.102009f, 0.034313f, -0.082464f, -0.110829f, 0.062525f, -0.002152f } },
      { 0.102768f, 0.104161f, { -0.032611f, -0.171846f, -0.102009f, 0.034313f, -0.049329f, -0.066374f, -0.161865f, 0.048672f } } }, // Dusk
    { { 0.138157f, 0.127669f, { -0.064677f, -0.141378f, 0.043892f, -0.094713f, 0.026331f, -0.096811f, 0.191438f, -0.084548f } },
      { 0.138157f, 0.127669f, { -0.064677f, -0.141378f, 0.043892f, -0.094713f, 0.026331f, -0.096811f, 0.191438f, -0.084548f } } }, // Startled
    { { 0.109956f, 0.082856f, { -0.076219f, -0.055419f, -0.051437f, -0.019226f, -0.092589f, -0.063326f, -0.066674f, -0.055471f } },
      { 0.111471f, 0.085190f, { -0.076219f, -0.055419f, -0.051437f, -0.019226f, -0.090135f, 0.027428f, 0.058096f, 0.011602f } } }, // Sun-faded tape
    { { 0.106941f, 0.103728f, { -0.019761f, -0.235539f, -0.095799f, -0.019780f, -0.060541f, 0.046985f, -0.006273f, -0.060982f } },
      { 0.107726f, 0.103794f, { -0.019761f, -0.235539f, -0.095799f, -0.019780f, -0.076388f, 0.033352f, 0.007948f, -0.042330f } } }, // Rolling cloud
    { { 0.105886f, 0.101162f, { -0.023271f, -0.057685f, -0.090719f, 0.018834f, 0.060619f, 0.230739f, 0.059935f, -0.056040f } },
      { 0.105322f, 0.100433f, { -0.023271f, -0.057685f, -0.090719f, 0.018834f, 0.060619f, 0.230735f, 0.036399f, 0.075103f } } }, // One lost bird
    { { 0.104515f, 0.104890f, { -0.066683f, -0.251309f, 0.009873f, -0.017365f, -0.129733f, -0.022361f, 0.119617f, -0.003728f } },
      { 0.104311f, 0.105587f, { -0.066683f, -0.251309f, 0.009873f, -0.017365f, -0.203739f, 0.030534f, 0.043039f, -0.087640f } } }, // Dawn chorus
};
const Suspect pedal { "murmuration", &settings, P::hawk };

using Vec = P::Flock::Vec;
constexpr int numBirds = P::flockSize;
constexpr double rate = 44100.0;

/** How the birds are spread. */
struct Spread
{
    double apart = 0.0;   // from the middle of the flock, on average
    double astray = 0.0;  // from the roost, whoever is furthest
    double closest = 0.0; // from the nearest other bird, on average
};
Spread spreadOf (const std::function<Vec (int)>& placeOf)
{
    const auto between = [] (const Vec& a, const Vec& b) { return std::sqrt (juce::square ((double) a[0] - b[0]) + juce::square ((double) a[1] - b[1]) + juce::square ((double) a[2] - b[2])); };
    Vec middle {};
    for (int i = 0; i < numBirds; ++i)
        for (size_t axis = 0; axis < 3; ++axis)
            middle[axis] += placeOf (i)[axis] / (float) numBirds;
    Spread s;
    for (int i = 0; i < numBirds; ++i)
    {
        s.apart += between (placeOf (i), middle) / numBirds;
        s.astray = juce::jmax (s.astray, between (placeOf (i), {}));
        auto nearest = 1.0e9;
        for (int j = 0; j < numBirds; ++j)
            if (i != j)
                nearest = juce::jmin (nearest, between (placeOf (i), placeOf (j)));
        s.closest += nearest / numBirds;
    }
    return s;
}
Spread spreadOf (const P& p) { return spreadOf ([&] (int i) { const auto l = P::lookFrom ([&] (int k) { return p.light (k); }, i); return Vec { l.x, l.y, l.z }; }); }

/** One of the kept sounds with some knobs somewhere else. */
pe::KnobValues with (pe::KnobValues k, std::initializer_list<std::pair<int, float>> changes)
{
    for (const auto& [knob, to] : changes)
        k[(size_t) knob] = to;
    return k;
}
const float noChange = 24.0f / 36.0f; // Volume at 0 dB

//==============================================================================
/** The flock without any sound: where the birds are, and that they're there to stay. */
void flight()
{
    // Made by jsc in Tools/Originals: load('engine.js'); const e = new PedalKinds.flock(44100);
    // for (let n = 0; n < 41344; ++n) { e.want.hold = n > 13781 && n < 20672; e.fly(64 / 44100, 0.12 * 32 ** 0.5, 0); } print(e.p[0], e.p[1], ...)
    P::Flock same;
    for (int n = 0; n < 41344; ++n)
        same.fly (64.0 / rate, P::windSpeed (0.5), n > 13781 && n < 20672);
    struct Bird { size_t which; Vec there; };
    static constexpr std::array<Bird, 3> onThePage { Bird { 0, { -0.606361985f, 0.186373606f, -1.03101277f } }, Bird { 20, { -0.362766683f, 0.302336961f, -0.826692402f } }, Bird { 47, { -0.273570418f, 0.459647119f, -1.07572579f } } };
    auto off = 0.0f;
    for (const auto& b : onThePage)
        for (size_t axis = 0; axis < 3; ++axis)
            off = juce::jmax (off, std::abs (same.place[b.which][axis] - b.there[axis]));
    check (off <= 1.0e-6f, "after a minute, ten seconds of it with the hawk behind them, every bird is where it is on the page (" + String (off, 7) + " apart)");

    for (const float knob : { 0.0f, 0.5f, 1.0f })
    {
        P::Flock flock;
        Spread least { 1.0e9, 1.0e9, 1.0e9 }, most;
        for (int n = 0; n < (int) (600.0 * rate / 64.0); ++n)
        {
            flock.fly (64.0 / rate, P::windSpeed (knob), false);
            if (n % 97 != 0)
                continue;
            const auto now = spreadOf ([&] (int i) { return flock.place[(size_t) i]; });
            least = { juce::jmin (least.apart, now.apart), juce::jmin (least.astray, now.astray), juce::jmin (least.closest, now.closest) };
            most = { juce::jmax (most.apart, now.apart), juce::jmax (most.astray, now.astray), juce::jmax (most.closest, now.closest) };
        }
        check (least.apart > 0.15 && least.closest > 0.04 && most.apart < 0.6 && most.astray < 2.5,
               "ten minutes at Wind " + String (10.0f * knob, 0) + ": never closer together than " + String (least.apart, 2) + " from the middle on average (" + String (least.closest, 2) + " from each other), never further than " + String (most.apart, 2)
                   + ", and nobody strays more than " + String (most.astray, 1) + " from the roost");
    }

    // the hawk
    P p;
    const auto k = pedal.knobsOf ("Dusk");
    Spread before, during { 1.0e9, 0.0, 0.0 }, after;
    auto wildest = 0.0, calm = 0.0;
    through (p, silence (26.0), [&] (int s) { return with (k, { { P::hawk, s >= 6.0 * rate && s < 14.0 * rate ? 1.0f : 0.0f } }); }, rate, 512, [&] (int s)
    {
        const auto t = s / rate;
        auto bend = 0.0;
        for (int i = 0; i < numBirds; ++i)
            bend = juce::jmax (bend, std::abs (p.bend (i)));
        if (t > 5.0 && t < 6.0)
            before.apart = juce::jmax (before.apart, spreadOf (p).apart);
        if (t > 8.0 && t < 14.0)
            during.apart = juce::jmin (during.apart, spreadOf (p).apart), wildest = juce::jmax (wildest, bend);
        if (t > 25.0)
            after.apart = juce::jmax (after.apart, spreadOf (p).apart), calm = juce::jmax (calm, bend);
    });
    check (during.apart > 2.5 * before.apart && after.apart < 1.6 * before.apart,
           "the hawk keeps them scattered (at least " + String (during.apart, 2) + " from the middle on average, " + String (before.apart, 2) + " without it), and they've settled ten seconds after it (" + String (after.apart, 2) + ")");
    check (wildest > 5.0 && calm < 1.0, "their echoes bend by up to " + String (wildest, 1) + " semitones while it hunts, and by " + String (calm, 2) + " at most once they've settled");
}

//==============================================================================
/** Startle: a hard pick sends them diving, and they swoop back into tune. */
void fright()
{
    /** The lowest and the highest that any bird bends its echo, at every step of the flight. */
    struct Bends { std::vector<double> low, high; };
    const auto bendsAfter = [] (float startle, float pick, float hold) // the pick comes after three seconds
    {
        auto x = silence (7.0);
        for (int i = (int) (3.0 * rate); i < x.getNumSamples(); ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto t = i / rate - 3.0;
                x.setSample (ch, i, (float) (pick * juce::jmin (1.0, 500.0 * t) * std::exp (-3.0 * t) * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t)));
            }
        const auto k = with (pedal.knobsOf ("Dusk"), { { P::startle, startle }, { P::flutter, 0.0f }, { P::birds, 1.0f }, { P::hawk, hold } });
        P p;
        Bends b;
        through (p, x, [&] (int) { return k; }, rate, 64, [&] (int)
        {
            b.low.push_back (0.0), b.high.push_back (0.0);
            for (int i = 0; i < numBirds; ++i)
                b.low.back() = juce::jmin (b.low.back(), p.bend (i)), b.high.back() = juce::jmax (b.high.back(), p.bend (i));
        });
        return b;
    };
    const auto lowest = [] (const Bends& b, double from, double to) { return *std::min_element (b.low.begin() + (int) (from * rate / 64.0), b.low.begin() + (int) (to * rate / 64.0)); };
    const auto highest = [] (const Bends& b, double from, double to) { return *std::max_element (b.high.begin() + (int) (from * rate / 64.0), b.high.begin() + (int) (to * rate / 64.0)); };

    const auto hard = bendsAfter (1.0f, 0.6f, 0.0f), soft = bendsAfter (0.0f, 0.03f, 0.0f), quiet = bendsAfter (0.0f, 0.0f, 0.0f);
    check (lowest (hard, 1.0, 2.99) > -0.25 && highest (hard, 1.0, 2.99) < 0.25, "nobody bends before the pick (" + String (lowest (hard, 1.0, 2.99), 2) + " to " + String (highest (hard, 1.0, 2.99), 2) + " semitones)");
    check (lowest (hard, 3.0, 4.0) < -7.0, "one hard pick with Startle up sends them down by as much as " + String (-lowest (hard, 3.0, 4.0), 1) + " semitones");
    const auto off = [&] (double from, double to) { return juce::jmax (-lowest (hard, from, to), highest (hard, from, to)); };
    check (off (5.0, 6.9) < 0.3 && off (5.5, 6.9) < 0.1, "and they swoop back into tune: they're all within " + String (off (5.0, 6.9), 2) + " semitones two seconds later, and within " + String (off (5.5, 6.9), 2) + " after another half (on the page 0.29 and 0.09)");
    check (soft.low == quiet.low && soft.high == quiet.high, "a soft one with Startle down does nothing at all");

    // and in the sound: a note that never stops, picked hard once
    auto tone = silence (5.0);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto t = i / rate;
            tone.setSample (ch, i, (float) ((t < 2.5 ? 0.03 : 0.25) * juce::jmin (1.0, 3.0 * t) * std::sin (juce::MathConstants<double>::twoPi * 440.0 * t)));
        }
    const auto lower = [&] (float startle) // how much of it is more than seven semitones too low, while they dive
    {
        const auto y = through (pedal, tone, with (pedal.knobsOf ("Startled"), { { P::startle, startle }, { P::mix, 1.0f } }));
        auto below = 0.0, all = 0.0;
        for (double hz = 100.0; hz < 700.0; hz += 4.0)
        {
            const auto power = juce::square (toneMagnitude (y, 0, hz, (int) (2.55 * rate), (int) (3.15 * rate), rate));
            all += power;
            below += hz < 440.0 * std::pow (2.0, -7.0 / 12.0) ? power : 0.0;
        }
        return 100.0 * below / all;
    };
    const auto dives = lower (0.9f), stays = lower (0.0f);
    check (dives > 5.0 && stays < 0.5, "one hears it, too: " + String (juce::roundToInt (dives)) + "% of a steady note comes out more than seven semitones lower during the dive (" + String (stays, 2) + "% with Startle down)");
}

//==============================================================================
void echoes()
{
    /** Silence with a short sound in it (a fiftieth of a second long). */
    const auto clickAt = [] (double when, double seconds)
    {
        auto x = silence (seconds);
        for (int i = 0; i < 882; ++i)
            for (int ch = 0; ch < 2; ++ch)
                x.setSample (ch, (int) (when * rate) + i, (float) (0.5 * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / rate) * juce::square (std::sin (juce::MathConstants<double>::pi * i / 882.0))));
        return x;
    };
    /** When each echo begins, and when it's over. A new one is whatever comes after 15 ms with next to nothing. */
    const auto echoesIn = [] (const Sound& y)
    {
        std::vector<std::pair<double, double>> all;
        const auto least = y.getMagnitude (0, y.getNumSamples()) / 300.0f;
        for (int i = 0; i < y.getNumSamples(); ++i)
            if (std::abs (y.getSample (0, i)) + std::abs (y.getSample (1, i)) > least)
            {
                if (all.empty() || i / rate > all.back().second + 0.015)
                    all.emplace_back (i / rate, 0.0);
                all.back().second = i / rate;
            }
        return all;
    };

    // one bird, and nothing else going on
    const auto alone = with ({}, { { P::distance, 0.5f }, { P::mix, 1.0f }, { P::volume, noChange } });
    const auto click = clickAt (0.5, 3.0), one = through (pedal, click, alone);
    const auto wait = P::distanceSeconds (0.5);
    const auto all = echoesIn (one);
    const auto late = all.front().first - 0.5, length = all.front().second - all.front().first;
    const auto echo = loudness (one, 0.5 + wait, 0.5 + wait + 0.03), rest = std::sqrt (juce::jmax (0.0, juce::square (loudness (one, 0.0, 3.0)) * 3.0 - juce::square (echo) * 0.03) / 2.97);
    check (all.size() == 1 && late > wait && late < wait + 0.008 && length < 0.025 && dB (rest, echo) < -60.0,
           "one bird is one clean echo: it comes " + String (1000.0 * late, 1) + " ms after the pick with Distance at " + String (juce::roundToInt (1000.0 * wait)) + " ms, lasts as long as that did (" + String (juce::roundToInt (1000.0 * length)) + " ms), and there's nothing else (" + String (juce::roundToInt (dB (rest, echo))) + " dB)");
    check (std::abs (dB (echo, loudness (click, 0.5, 0.53))) < 3.0, "and it's about as loud (" + String (dB (echo, loudness (click, 0.5, 0.53)), 1) + " dB)");
    const auto birdsKnob = [] (double howMany) { return (float) std::pow ((howMany - 1.0) / 47.0, 1.0 / 1.7); };
    juce::StringArray counted;
    for (const int howMany : { 1, 2, 5 })
        counted.add (String (howMany) + ": " + String (echoesIn (through (pedal, clickAt (0.5, 4.0), with (alone, { { P::birds, birdsKnob (howMany) }, { P::scatter, 1.0f } }))).size()));
    check (counted.joinIntoString (", ") == "1: 1, 2: 2, 5: 5", "every bird is one echo, as the picture says (birds: echoes, spread out over a second: " + counted.joinIntoString (", ") + ")");

    // Song
    auto note = silence (4.0);
    for (int i = 0; i < note.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            note.setSample (ch, i, (float) (0.2 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / rate)));
    const auto octave = [&] (float song) // how much louder it is round 440 Hz than round 220
    {
        const auto y = through (pedal, note, with (pedal.knobsOf ("Dusk"), { { P::song, song }, { P::mix, 1.0f }, { P::birds, 1.0f } }));
        std::array<double, 2> power {};
        for (int which = 0; which < 2; ++which)
            for (int d = -30; d <= 30; ++d)
                power[(size_t) which] += juce::square (toneMagnitude (y, 0, 220.0 * (which + 1) + d, (int) (2.0 * rate), (int) (3.0 * rate), rate));
        return 10.0 * std::log10 (juce::jmax (1.0e-20, power[1]) / juce::jmax (1.0e-20, power[0]));
    };
    const auto none = octave (0.0f), everybody = octave (1.0f);
    check (everybody > 30.0 && none < -30.0, "Song at 10 has the note an octave up (by " + String (juce::roundToInt (everybody)) + " dB over the note itself), at 0 only the note (" + String (juce::roundToInt (none)) + ")");

    // an LFO's moves are followed ten times as closely as a hand's
    const auto halfWay = [&] (std::uint64_t moving)
    {
        P p;
        p.setMoving (moving);
        auto when = 0.0;
        through (p, silence (1.0), [&] (int s) { return with (pedal.knobsOf ("Dusk"), { { P::song, s < 0.5 * rate ? 0.0f : 1.0f } }); }, rate, 64, [&] (int s)
        {
            if (when <= 0.0 && P::lookFrom ([&] (int i) { return p.light (i); }, 0).sings > 0.5f)
                when = 1000.0 * (s / rate - 0.5);
        });
        return when;
    };
    const auto byHand = halfWay (0), byLfo = halfWay (1u << P::song);
    check (byHand > 25.0 && byHand < 60.0 && byLfo > 0.0 && byLfo < 8.0, "a bird starts to sing " + String (juce::roundToInt (byHand)) + " ms after a hand has turned Song up, and " + String (byLfo, 1) + " ms after an LFO has");

    // turning Distance under a note: they're quiet for a moment and turn up at the new place, without a slide on the way
    P moved;
    std::array<int, (size_t) numBirds> steps {};
    auto longest = 0;
    const auto jump = through (moved, note, [&] (int s) { return with (pedal.knobsOf ("Dusk"), { { P::distance, s < 2.0 * rate ? 0.0f : 0.7f }, { P::mix, 1.0f }, { P::flutter, 0.0f } }); }, rate, 64, [&] (int s)
    {
        for (int i = 0; i < 40 && s > rate; ++i)
            longest = juce::jmax (longest, steps[(size_t) i] = std::abs (moved.bend (i)) > 0.2 ? steps[(size_t) i] + 1 : 0);
    });
    const auto before = loudness (jump, 1.7, 1.9), after = loudness (jump, 2.2, 2.4);
    const auto turned = echoesIn (through (*pedal.make(), clickAt (2.2, 4.0), [&] (int s) { return with (pedal.knobsOf ("Dusk"), { { P::distance, s < 2.0 * rate ? 0.0f : 0.7f }, { P::mix, 1.0f }, { P::flutter, 0.0f } }); }));
    const auto comes = turned.front().first - 2.2;
    check (longest * 64 / rate < 0.005 && std::abs (dB (after, before)) < 3.0 && comes > P::distanceSeconds (0.7) && comes < P::distanceSeconds (0.7) + 0.02,
           "turning Distance up to " + String (juce::roundToInt (1000.0 * P::distanceSeconds (0.7))) + " ms doesn't slide the pitch (nobody is out of tune for longer than " + String (1000.0 * longest * 64 / rate, 1) + " ms), and 0.2 s later they're all there (" + String (dB (after, before), 1)
               + " dB; the first echo comes after " + String (juce::roundToInt (1000.0 * comes)) + " ms)");

    // Return: first the settings where the flock hears itself best, all of them close together, then any others
    std::vector<pe::KnobValues> loops;
    for (const float howMany : { 0.0f, 0.3f, 1.0f })
        for (const float farOff : { 0.0f, 0.15f, 0.5f })
            loops.push_back (with ({}, { { P::birds, howMany }, { P::distance, farOff } }));
    juce::Random random (5);
    for (int run = 0; run < 9; ++run)
    {
        pe::KnobValues k {};
        for (int i = 0; i < P::mix; ++i)
            k[(size_t) i] = random.nextInt (3) == 0 ? (float) random.nextInt (2) : random.nextFloat();
        loops.push_back (with (k, { { P::hawk, run % 4 == 3 ? 1.0f : 0.0f } }));
    }
    auto peak = 0.0f;
    auto grows = -200.0;
    for (const auto& k : loops)
    {
        const auto y = through (pedal, andThenNothing (chords (2.0), 28.0), with (k, { { P::back, 1.0f }, { P::mix, 1.0f }, { P::volume, noChange } }));
        peak = juce::jmax (peak, y.getMagnitude (0, y.getNumSamples()));
        if (const auto middle = loudness (y, 10.0, 20.0), last = loudness (y, 20.0, 30.0); last > 1.0e-4)
            grows = juce::jmax (grows, dB (last, middle));
    }
    check (peak < 2.0f && grows < 3.0, "Return at 10 with the other knobs anywhere: it can go on for ever, but half a minute after the last chord it's no louder than before (" + String (grows, 1) + " dB), and it never peaks above " + String (peak, 2));

    // the stereo picture
    const auto x = chords (20.0);
    juce::StringArray sides;
    auto tips = 0.0;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        const auto y = through (pedal, x, with (pedal.knobs (i), { { P::mix, 1.0f } }));
        const auto d = dB (rmsFrom (y, 1, 0.5, 20.0), rmsFrom (y, 0, 0.5, 20.0));
        tips = juce::jmax (tips, std::abs (d));
        sides.add (pedal.nameOf (i) + " " + String (d, 1));
    }
    check (tips < 3.0, "over twenty seconds left and right are in balance (right against left, in dB: " + sides.joinIntoString (", ") + ")");
}

//==============================================================================
/** What the picture shows is what one hears. */
void picture()
{
    Panel panel (pedal);
    /** How many points of the sky have one of the birds' colours. */
    const auto count = [&] (const std::function<bool (juce::Colour)>& isIt)
    {
        const auto image = panel.scenePicture();
        int n = 0;
        for (int y = 30; y < 170; ++y)
            for (int x = 250; x < 620; ++x)
                n += isIt (image.getPixelAt (x, y)) ? 1 : 0;
        return n;
    };
    const auto dark = [] (juce::Colour c) { return c.getRed() < 52; };
    const auto white = [] (juce::Colour c) { return c.getBlue() > 190; };
    const auto red = [] (juce::Colour c) { return c.getRed() > 110 && c.getRed() < 170 && c.getGreen() < 32; };

    auto k = pedal.knobsOf ("Dusk");
    panel.set (k);
    panel.run (25, true);
    const auto many = count (dark), noneSing = count (white), noHawk = count (red);
    panel.set (with (k, { { P::song, 1.0f } }));
    panel.run (15, true);
    const auto sing = count (white);
    check (many > 150 && noneSing == 0 && sing > 100, "the birds are dark, and white when they sing (" + String (many) + " dark points in the sky; " + String (noneSing) + " white ones without Song, " + String (sing) + " with it)");

    panel.set (with (k, { { P::hawk, 1.0f } }));
    auto hunting = 0;
    panel.run (35, true, [&] { hunting = juce::jmax (hunting, count (red)); });
    panel.set (k);
    panel.run (45, true);
    check (noHawk == 0 && hunting > 60 && count (red) == 0, "the hawk is there while the switch is held (" + String (hunting) + " red points), and only then");

    panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    panel.run (18, true);
    const auto asleep = count (dark);
    const auto still = panel.scenePicture();
    panel.run (10, true);
    const auto moves = apart (still, panel.scenePicture());
    panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (0.0f);
    panel.run (40, true);
    const auto awake = count (dark);
    check (asleep == 0 && moves <= 0.0 && awake > 60, "with the pedal off they go to sleep in the reeds: 0.6 s later the sky is empty (" + String (asleep) + " dark points left) and nothing moves (" + String (moves, 3) + "), and switching it on wakes them (" + String (awake) + ")");
}
} // namespace
} // namespace murmurationtests

constexpr int murmurationTestParts = 7;
/** part: 0 to murmurationTestParts - 1, or -1 for all of them. */
static void murmurationTests (int part)
{
    using namespace murmurationtests;
    std::cout << "Murmuration\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page);
    if (part < 0 || part == 1) engineChecks (pedal, 0.5, 4.0);
    if (part < 0 || part == 2) panelChecks (pedal, 0.5);
    if (part < 0 || part == 3) flight();
    if (part < 0 || part == 4) fright();
    if (part < 0 || part == 5) echoes();
    if (part < 0 || part == 6) picture();
}
