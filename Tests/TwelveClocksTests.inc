// Twelve Clocks tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --twelveclocks, or one part of it with --twelveclocks=2).

#include <complex>

namespace twelveclockstests
{
namespace
{
using namespace originals;
using P = pe::TwelveClocks;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js -- clocks   (see Tools/Originals/reference.js)
const std::vector<originals::Setting> settings {
    { "Music box", { 0.480731428f, 0.32909745f, 1.0f, 0.875f, 0.0f, 1.0f, 0.850000024f, 1.0f, 0.694444418f } },
    { "Pendulum wave", { 0.54840523f, 0.470690399f, 1.0f, 0.5f, 0.0f, 0.0f, 0.699999988f, 1.0f, 0.647222221f } },
    { "Winding back", { 0.365042329f, 0.395117074f, 1.0f, 0.150000006f, 0.0f, 0.800000012f, 0.800000012f, 1.0f, 0.766666651f } },
    { "Odd sympathy", { 0.596420527f, 0.240707114f, 1.0f, 0.675000012f, 0.5f, 0.0f, 0.600000024f, 1.0f, 0.697222233f } },
    { "Brass insects", { 0.889783621f, 0.0250377283f, 1.0f, 0.649999976f, 0.0f, 0.0f, 1.0f, 0.800000012f, 0.608333349f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.116841f, 0.130936f, { -0.019332f, -0.297043f, 0.015427f, 0.005593f, -0.001935f, -0.065965f, 0.018886f, -0.029196f } },
      { 0.130907f, 0.142811f, { -0.019332f, -0.297043f, 0.015427f, 0.005593f, -0.068554f, -0.038041f, 0.018848f, -0.029257f } } }, // Music box
    { { 0.117226f, 0.119509f, { -0.131177f, -0.238148f, 0.245757f, 0.044446f, -0.010879f, -0.156564f, 0.177971f, -0.025732f } },
      { 0.131142f, 0.133334f, { -0.131177f, -0.238148f, 0.245757f, 0.044446f, 0.167991f, -0.084132f, 0.177249f, -0.025683f } } }, // Pendulum wave
    { { 0.118190f, 0.111335f, { -0.004711f, -0.378946f, 0.010721f, 0.060048f, 0.002644f, -0.016548f, 0.002534f, -0.021924f } },
      { 0.135968f, 0.130085f, { -0.004711f, -0.378946f, 0.010721f, 0.060048f, -0.087927f, 0.052546f, 0.002437f, -0.022424f } } }, // Winding back
    { { 0.114227f, 0.124972f, { -0.030100f, -0.350582f, 0.056502f, 0.067896f, 0.007259f, -0.099546f, 0.086966f, -0.060617f } },
      { 0.135669f, 0.145293f, { -0.030100f, -0.350582f, 0.056502f, 0.067896f, 0.081066f, -0.034479f, 0.085322f, -0.060857f } } }, // Odd sympathy
    { { 0.106374f, 0.112509f, { -0.115472f, -0.193278f, 0.114553f, 0.034416f, -0.003309f, -0.092952f, 0.170878f, -0.027602f } },
      { 0.118095f, 0.123998f, { -0.115472f, -0.193278f, 0.114553f, 0.034416f, 0.009345f, -0.012719f, 0.170134f, -0.027834f } } }, // Brass insects
};
const Suspect pedal { "twelveclocks", &settings, P::stopTime };

/** Every gate open, nothing hung to the sides, only the effect, and as loud as it went in. */
pe::KnobValues openGates()
{
    auto k = defaultsFor ("twelveclocks");
    k[P::depth] = k[P::pull] = k[P::knock] = k[P::spread] = 0.0f;
    k[P::strike] = 0.5f;
    k[P::mix] = 1.0f;
    k[P::volume] = 24.0f / 36.0f;
    return k;
}
pe::KnobValues with (pe::KnobValues k, std::initializer_list<std::pair<P::Knob, double>> changes)
{
    for (const auto& [knob, value] : changes)
        k[(size_t) knob] = (float) value;
    return k;
}

using Wave = std::function<float (double seconds)>;
Sound sound (double seconds, const Wave& left, const Wave& right, double rate = 44100.0)
{
    Sound b (2, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        b.setSample (0, i, left ((double) i / rate));
        b.setSample (1, i, right ((double) i / rate));
    }
    return b;
}
Wave tone (double hz, double size = 0.2) { return [=] (double t) { return (float) (size * std::sin (juce::MathConstants<double>::twoPi * hz * t)); }; }
const Wave nothing = [] (double) { return 0.0f; };

/** How much of one frequency there is, as the size of its wave. */
double partOf (const Sound& b, int ch, double hz, double from, double to, double rate = 44100.0)
{
    auto re = 0.0, im = 0.0;
    const int first = (int) (from * rate), last = juce::jmin (b.getNumSamples(), (int) (to * rate));
    for (int i = first; i < last; ++i)
    {
        const auto angle = juce::MathConstants<double>::twoPi * hz * i / rate;
        re += b.getSample (ch, i) * std::cos (angle);
        im += b.getSample (ch, i) * std::sin (angle);
    }
    return 2.0 * std::hypot (re, im) / juce::jmax (1, last - first);
}

/** Where the twelve pendulums are (0 to 1, 0 at the tick), as the panel sees them. */
std::array<double, P::numClocks> swingsOf (const P& p)
{
    std::array<double, P::numClocks> all {};
    for (int i = 0; i < P::numClocks; ++i)
        all[(size_t) i] = p.light (P::swing + i);
    return all;
}
/** 1 when they all swing as one, near 0 when they're scattered. */
double togetherness (const P& p)
{
    auto re = 0.0, im = 0.0;
    for (const auto swing : swingsOf (p))
    {
        re += std::cos (juce::MathConstants<double>::twoPi * swing) / P::numClocks;
        im += std::sin (juce::MathConstants<double>::twoPi * swing) / P::numClocks;
    }
    return std::hypot (re, im);
}

//==============================================================================
void slices()
{
    // with every gate open they're a flat response again: a click has every frequency in it
    for (const double rate : { 44100.0, 96000.0 })
    {
        Sound click (2, (int) rate);
        click.clear();
        click.setSample (0, 0, 0.5f), click.setSample (1, 0, 0.5f);
        auto worst = 0.0;
        std::array<double, 3> late {}; // the later one of wet and dry
        for (const float mix : { 1.0f, 0.0f })
        {
            const auto y = through (pedal, click, with (openGates(), { { P::mix, mix } }), rate);
            const auto passage = [&] (double hz) // how loud a frequency is, and how late (ms)
            {
                std::complex<double> sum, moment;
                for (int i = 0; i < y.getNumSamples(); ++i)
                {
                    const auto v = (double) y.getSample (0, i) * std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / rate);
                    sum += v;
                    moment += v * (1000.0 * i / rate);
                }
                return std::pair { dB (std::abs (sum), 0.5), (moment / sum).real() };
            };
            for (int i = 0; i <= 40; ++i)
                worst = juce::jmax (worst, std::abs (passage (30.0 * std::pow (600.0, i / 40.0)).first));
            for (size_t i = 0; i < late.size(); ++i)
                late[i] = juce::jmax (late[i], passage (std::array { 82.4, 330.0, 1000.0 }[i]).second);
        }
        const auto at = " at " + String (rate / 1000.0, 1) + " kHz";
        check (worst < 0.01, "Depth at 0 is flat from 30 Hz to 18 kHz" + at + ", wet and dry alike (within " + String (worst, 4) + " dB)");
        check (late[0] < 15.5 && late[1] < 10.5 && late[2] < 5.2, "and holds a low E up by " + String (late[0], 1) + " ms, 330 Hz by " + String (late[1], 1) + " and 1 kHz by " + String (late[2], 1) + ", no more");
    }
    check (P().latencySamples() == 0, "the host is told of no delay");

    // each clock opens and closes a slice of its own: the one round 119 Hz swings at Speed, the next a hair faster, and so on
    const auto k = with (openGates(), { { P::depth, 1.0 }, { P::speed, P::speedKnob (4.0) }, { P::meet, P::meetKnob (2.0) } });
    String heard;
    int right = 0;
    for (int i = 0; i < P::numClocks; ++i)
    {
        const auto hz = std::round (8.0 * 119.0 * std::pow (4120.0 / 119.0, i / 11.0)) / 8.0; // (whole waves in the eight seconds below)
        const auto y = through (pedal, sound (10.0, tone (hz), tone (hz)), k);
        int strongest = 0;
        auto most = 0.0;
        for (int j = 0; j < P::numClocks; ++j)
            if (const auto part = partOf (y, 0, hz + 4.0 + 0.5 * j, 2.0, 10.0); part > most) // a tone that swings has one more beside it, so many hertz away
            {
                most = part;
                strongest = j;
            }
        right += strongest == i ? 1 : 0;
        heard << (i > 0 ? ", " : "") << String (4.0 + 0.5 * strongest, 1);
    }
    check (right == P::numClocks, "twelve tones, 119 Hz to 4.1 kHz, swing at " + heard + " Hz: each has a clock of its own");
}

//==============================================================================
void pendulums()
{
    // apart and together again
    for (const double meet : { 3.0, 7.0 })
    {
        P p;
        const auto k = with (openGates(), { { P::meet, P::meetKnob (meet) }, { P::speed, P::speedKnob (1.7) } });
        auto scattered = 1.0, again = 0.0, how = 0.0;
        through (p, silence (1.2 * meet), [&] (int) { return k; }, 44100.0, 64, [&] (int done)
        {
            const auto t = done / 44100.0, now = togetherness (p);
            if (t < 0.9 * meet)
                scattered = juce::jmin (scattered, now);
            else if (now > how)
            {
                how = now;
                again = t;
            }
            if (t > 0.1 * meet && t < 0.9 * meet && now > 0.9)
                scattered = 1.0; // too early
        });
        check (scattered < 0.05 && how > 0.9999 && std::abs (again - meet) < 0.01, "Meet at " + String (meet, 1) + " s: they scatter, and swing as one again after " + String (again, 2) + " s");
    }

    // the beam they hang from
    struct TenSeconds
    {
        std::array<double, P::numClocks> turns {};
        double off = 0.0;      // how far one of them ever was from where its own speed would have taken it
        double together = 1.0; // the least they were, after the first five
    };
    const auto tenSeconds = [] (float pull, double rate)
    {
        P p;
        TenSeconds r;
        const auto k = with (openGates(), { { P::pull, pull }, { P::meet, P::meetKnob (5.0) }, { P::speed, P::speedKnob (2.0) } });
        std::array<double, P::numClocks> last {};
        through (p, silence (10.0, rate), [&] (int) { return k; }, rate, 32, [&] (int done)
        {
            const auto now = swingsOf (p);
            for (size_t i = 0; i < now.size(); ++i)
            {
                const auto step = now[i] - last[i];
                r.turns[i] += step - std::round (step);
                r.off = juce::jmax (r.off, std::abs (r.turns[i] - done / rate * (2.0 + (double) i / 5.0)));
            }
            last = now;
            if (done > (int) (5.0 * rate))
                r.together = juce::jmin (r.together, togetherness (p));
        });
        return r;
    };
    for (const double rate : { 44100.0, 96000.0 })
    {
        const auto alone = tenSeconds (0.0f, rate);
        check (alone.off < 0.002, "Pull at 0 leaves them alone at " + String (rate / 1000.0, 1) + " kHz: " + String (alone.turns.front(), 2) + " to " + String (alone.turns.back(), 2) + " swings in ten seconds, each just as fast as its own length says");
    }
    const auto locked = tenSeconds (1.0f, 44100.0), between = tenSeconds (0.5f, 44100.0);
    const auto [fewest, most] = std::minmax_element (locked.turns.begin(), locked.turns.end());
    check (*most - *fewest < 0.25 && locked.together > 0.95, "Pull at 10 locks them: " + String (*fewest, 2) + " to " + String (*most, 2) + " swings, never less than " + String (juce::roundToInt (100.0 * locked.together)) + "% together");
    check (between.together < 0.9, "and half way up they still slip apart now and then (down to " + String (juce::roundToInt (100.0 * between.together)) + "%)");

    // a strum
    const auto afterStrum = [] (float knock) // how far the furthest one is, 15 ms later, from where it would be if it had been at the top then
    {
        P p;
        const auto k = with (pedal.knobs (0), { { P::knock, knock } });
        static constexpr int strum = 44100 * 33 / 10;
        auto x = silence (4.0);
        const auto played = chords (0.7);
        for (int ch = 0; ch < 2; ++ch)
            x.copyFrom (ch, strum, played, ch, 0, played.getNumSamples());
        auto before = 0.0, after = 0.0;
        through (p, x, [&] (int) { return k; }, 44100.0, 1, [&] (int done)
        {
            const auto since = (done - strum) / 44100.0;
            auto furthest = 0.0;
            for (int i = 0; i < P::numClocks; ++i)
            {
                const auto away = swingsOf (p)[(size_t) i] - since * (P::speedHz (k[P::speed]) + i / P::meetSeconds (k[P::meet]));
                furthest = juce::jmax (furthest, std::abs (away - std::round (away)));
            }
            if (done == strum)
                before = furthest;
            if (done == strum + 661)
                after = furthest;
        });
        return std::pair { before, after };
    };
    const auto [before, after] = afterStrum (1.0f);
    check (before > 0.3 && after < 0.03, "Knock at 10: 15 ms after a strum all twelve are back at the top (the furthest was " + String (juce::roundToInt (100.0 * before)) + "% of a swing away, and now " + String (100.0 * after, 1) + "%)");
    const auto left = afterStrum (0.0f).second;
    check (left > 0.3, "at 0 they don't mind it (still " + String (juce::roundToInt (100.0 * left)) + "%)");

    // what a swing does to its gate
    const auto gates = [] (float strike) // over one slow swing of the first clock, in 200 steps
    {
        P p;
        const auto k = with (openGates(), { { P::depth, 1.0 }, { P::strike, strike }, { P::speed, P::speedKnob (0.5) } });
        std::array<double, 200> open {};
        through (p, silence (4.0), [&] (int) { return k; }, 44100.0, 16, [&] (int done)
        {
            if (done > 2 * 44100)
                open[(size_t) juce::jmin (199, (int) (200.0f * p.light (P::swing)))] = p.light (P::open);
        });
        return open;
    };
    const auto strikes = gates (0.95f), swells = gates (0.05f), swings = gates (0.5f);
    auto apart = 0.0, lopsided = 0.0;
    for (size_t i = 3; i < 197; ++i) // (not right at the tick, where the gate takes a few milliseconds)
    {
        apart = juce::jmax (apart, std::abs (strikes[i] - swells[199 - i]));
        lopsided = juce::jmax (lopsided, std::abs (swings[i] - swings[199 - i]));
    }
    check (apart < 0.06 && strikes[3] > 10.0 * strikes[150] && lopsided < 0.06,
           "Strike to the right hits (gate at " + String (strikes[3], 2) + ") and dies away (" + String (strikes[150], 2) + "); to the left it's the same backwards (within " + String (apart, 3) + "); in the middle it's the same both ways");
}

//==============================================================================
/** A chord on the left and another one on the right, that sound on for a while; and what Stop time makes of them. */
void stopTime()
{
    const auto chord = [] (std::initializer_list<double> notes)
    {
        return [all = std::vector<double> (notes)] (double t)
        {
            auto v = 0.0;
            for (const auto note : all)
                for (int h = 1; h <= 4; ++h)
                    v += std::sin (juce::MathConstants<double>::twoPi * h * note * t) / h;
            return (float) (0.06 * v * std::exp (-0.4 * t));
        };
    };
    const auto onLeft = chord ({ 110.0, 164.8, 220.0, 277.2 }), onRight = chord ({ 146.8, 185.0, 293.7, 440.0 });
    static constexpr double press = 2.0, length = 10.5;
    const auto held = [] (pe::KnobValues k, const Sound& x, double from = press, double to = 1.0e9)
    {
        return through (*pedal.make(), x, [=] (int s) { auto now = k; now[P::stopTime] = s >= from * 44100.0 && s < to * 44100.0 ? 1.0f : 0.0f; return now; }, 44100.0, 64);
    };
    const auto until = [] (double end, const Wave& w) { return [=] (double t) { return t < end ? w (t) : 0.0f; }; };
    const auto x = sound (length, until (press, onLeft), until (press, onRight));

    for (const bool isTremolo : { false, true })
    {
        const auto y = held (isTremolo ? with (openGates(), { { P::depth, 1.0 }, { P::speed, P::speedKnob (6.0) } }) : openGates(), x);
        String levels;
        auto worst = 0.0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const auto played = rmsFrom (x, ch, press - 0.85, press - 0.03);
            auto low = 1.0e9, high = -1.0e9;
            for (int second = 0; second < 8; ++second)
            {
                const auto d = dB (rmsFrom (y, ch, press + 0.3 + second, press + 1.3 + second), played);
                low = juce::jmin (low, d);
                high = juce::jmax (high, d);
            }
            worst = juce::jmax (worst, std::abs (low), std::abs (high));
            levels << (ch == 0 ? "left " : ", right ") << String (low, 1) << " to " << String (high, 1);
        }
        check (worst < 2.0, String (isTremolo ? "and with the clocks playing it: " : "Stop time holds a chord for eight seconds as loud as it was played: ") + levels + " dB");
    }

    // and each side its own: just as if the other one had been silent
    const auto both = held (openGates(), x), left = held (openGates(), sound (length, until (press, onLeft), nothing)), right = held (openGates(), sound (length, nothing, until (press, onRight)));
    auto mixedUp = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i)
        mixedUp = juce::jmax (mixedUp, std::abs (both.getSample (0, i) - left.getSample (0, i)), std::abs (both.getSample (1, i) - right.getSample (1, i)));
    check (mixedUp < 1.0e-6f && rmsFrom (left, 0, 3.0, 10.0) > 0.03 && rmsFrom (left, 1, 3.0, 10.0) < 1.0e-6 && rmsFrom (right, 1, 3.0, 10.0) > 0.03, "the left chord hangs on the left and the right one on the right, neither with anything of the other");

    // at any rate, every sample of it comes once: one that's skipped or played twice would make a corner in a smooth wave
    String corners;
    auto sharpest = 0.0;
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto y = through (*pedal.make(), sound (11.0, until (2.0, tone (440.0)), nothing, rate), [=] (int s) { return with (openGates(), { { P::stopTime, s >= 2.0 * rate ? 1.0 : 0.0 } }); }, rate, 64);
        auto corner = 0.0;
        for (int i = (int) (2.3 * rate); i < y.getNumSamples(); ++i)
            corner = juce::jmax (corner, (double) std::abs (y.getSample (0, i) - 2.0f * y.getSample (0, i - 1) + y.getSample (0, i - 2)));
        corner /= 0.2 * juce::square (juce::MathConstants<double>::twoPi * 440.0 / rate); // as sharp as the wave itself bends
        sharpest = juce::jmax (sharpest, corner);
        corners << " " << String (corner, 1);
    }
    check (sharpest < 3.0, "a frozen note is as smooth as it was played, at 44.1, 48, 96 and 192 kHz (it bends" + corners + " times as sharply)");

    const auto none = held (pedal.knobs (0), silence (4.0), 0.0), longAgo = held (pedal.knobs (0), sound (8.0, until (1.0, onLeft), until (1.0, onRight)), 5.0);
    check (none.getMagnitude (0, none.getNumSamples()) <= 0.0f && dB (rmsFrom (longAgo, 0, 5.5, 8.0)) < -90.0, "it's silent if nothing was played, or a while ago");

    // playing over it: straight through, whatever the clocks do
    const auto solo = tone (880.0, 0.1);
    const auto over = held (with (pedal.knobs (0), { { P::volume, 24.0 / 36.0 } }), sound (6.0, [&] (double t) { return t < press ? onLeft (t) : t > 3.0 ? solo (t) : 0.0f; }, [&] (double t) { return t < press ? onRight (t) : t > 3.0 ? solo (t) : 0.0f; }));
    const auto soloLeft = dB (partOf (over, 0, 880.0, 3.2, 6.0), 0.1), soloRight = dB (partOf (over, 1, 880.0, 3.2, 6.0), 0.1);
    check (juce::jmax (std::abs (soloLeft), std::abs (soloRight)) < 1.0 && rmsFrom (over, 0, 2.3, 3.0) > 0.02, "what's played over it is heard as it is (left " + String (soloLeft, 1) + ", right " + String (soloRight, 1) + " dB)");

    // pressed again, it's the new chord that hangs there. (On the page some of the last one came back for a moment.)
    const auto again = sound (6.0, [] (double t) { return t < 1.0 ? tone (220.0) (t) : t > 1.7 && t < 3.0 ? tone (331.0) (t) : 0.0f; }, nothing);
    const auto twice = through (*pedal.make(), again, [] (int s) { auto now = openGates(); const auto t = s / 44100.0; now[P::stopTime] = (t >= 1.0 && t < 1.6) || t >= 3.0 ? 1.0f : 0.0f; return now; }, 44100.0, 64);
    const auto older = partOf (twice, 0, 220.0, 3.02, 3.4), newer = partOf (twice, 0, 331.0, 3.02, 3.4);
    check (newer > 0.05 && dB (older, newer) < -30.0, "pressed again, it holds the new note and nothing of the one before (" + String (juce::roundToInt (dB (older, newer))) + " dB)");
}

//==============================================================================
void bothSides()
{
    // Spread hangs them alternately left and right, the low ones near the middle
    const auto k = with (openGates(), { { P::spread, 1.0 }, { P::speed, P::speedKnob (4.0) } });
    String sides;
    int right = 0;
    for (int i = 0; i < P::numClocks; ++i)
    {
        const auto hz = 119.0 * std::pow (4120.0 / 119.0, i / 11.0);
        const auto y = through (pedal, sound (3.0, tone (hz), tone (hz)), k);
        const auto d = dB (rmsFrom (y, 1, 1.0, 3.0), rmsFrom (y, 0, 1.0, 3.0));
        right += i < 4 ? std::abs (d) < 1.0 : (d > 0.0) == (i % 2 != 0) && std::abs (d) > 1.0 ? 1 : 0;
        sides << (i > 0 ? " " : "") << (d > 0.0 ? "+" : "") << String (d, 1);
    }
    check (right == P::numClocks, "Spread at 10, right against left, from low to high: " + sides + " dB");

    // a guitar that's only on the left stays there, whatever Spread does
    const auto x = chords (4.0);
    auto leftOnly = x;
    leftOnly.clear (1, 0, x.getNumSamples());
    const auto balance = [&] (const Sound& in, float spread) { const auto y = through (pedal, in, with (pedal.knobs (0), { { P::spread, spread } })); return dB (rmsFrom (y, 1, 0.2, 4.0), rmsFrom (y, 0, 0.2, 4.0)); };
    const auto both = balance (x, 1.0f), one = balance (leftOnly, 1.0f);
    check (one < both - 40.0, "a guitar on the left only stays more to the left than Spread alone would put it (right against left " + String (juce::roundToInt (one)) + " dB, with both sides " + String (both, 1) + ")");
    const auto alone = through (pedal, leftOnly, pedal.knobs (0));
    check (std::abs (dB (std::hypot (rmsFrom (alone, 0, 0.2, 4.0), rmsFrom (alone, 1, 0.2, 4.0)), std::hypot (rmsFrom (leftOnly, 0, 0.2, 4.0), 0.0))) < 3.0, "and isn't lost: as loud as it went in, within 3 dB");

    // two sides that cancel each other aren't silence: nothing pumps up, and a strum still knocks
    auto against = x;
    against.applyGain (1, 0, x.getNumSamples(), -1.0f);
    const auto y = through (pedal, x, pedal.knobs (0)), z = through (pedal, against, pedal.knobs (0));
    auto apart = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i)
        apart = juce::jmax (apart, std::abs (y.getSample (0, i) - z.getSample (0, i)), std::abs (y.getSample (1, i) + z.getSample (1, i)));
    check (apart < 1.0e-6f, "a side turned upside down is played like any other");

    // two guitars, one on each side: each is played as if it were alone with the same clocks
    const auto low = tone (131.0), high = tone (1400.0);
    const auto pair = through (pedal, sound (3.0, low, high), k);
    check (dB (partOf (pair, 1, 131.0, 1.0, 3.0), partOf (pair, 0, 131.0, 1.0, 3.0)) < -80.0 && dB (partOf (pair, 0, 1400.0, 1.0, 3.0), partOf (pair, 1, 1400.0, 1.0, 3.0)) < -80.0, "a low note on the left and a high one on the right stay on their sides");

    // a knob that an LFO moves is followed at once, one that's turned by hand in 30 ms
    const auto follows = [] (bool byLfo)
    {
        P p;
        p.setMoving (byLfo ? 1u << P::depth : 0u);
        const auto from = with (openGates(), { { P::depth, 1.0 }, { P::speed, P::speedKnob (0.15) }, { P::strike, 1.0 } });
        auto when = 0.0;
        through (p, silence (4.0), [&] (int s) { return s < 3 * 44100 ? from : with (from, { { P::depth, 0.0 } }); }, 44100.0, 20, [&] (int done)
        {
            if (when <= 0.0 && done > 3 * 44100 && p.light (P::open) > 0.63f) // the gate was nearly shut, and Depth opens it
                when = done / 44.1 - 3000.0;
        });
        return when;
    };
    const auto lfo = follows (true), hand = follows (false);
    check (lfo > 0.0 && lfo < 6.0 && hand > 20.0 && hand < 40.0, "Depth follows an LFO in " + String (lfo, 1) + " ms, and a hand in " + String (juce::roundToInt (hand)));

    const auto guitars = sound (4.0, [&] (double t) { return x.getSample (0, juce::jmin (x.getNumSamples() - 1, (int) (t * 44100.0))); }, tone (196.0), 48000.0);
    auto best = 1.0e9;
    for (int go = 0; go < 3; ++go)
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        through (pedal, guitars, pedal.knobs (0), 48000.0);
        best = juce::jmin (best, juce::Time::getMillisecondCounterHiRes() - start);
    }
    check (best / 40.0 < 7.0, "CPU, two different sides: " + String (best / 40.0, 1) + "% of one core");
}

//==============================================================================
/** Plays on for some pictures, 30 a second. */
void playOn (Panel& panel, int pictures, const Wave& w, const std::function<void()>& each = {})
{
    juce::MidiBuffer midi;
    for (int i = 0; i < pictures; ++i)
    {
        for (int blocks = 0; blocks < 3; ++blocks)
        {
            Sound b (2, 512);
            for (int s = 0; s < 512; ++s, ++panel.position)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, s, w (panel.position / 48000.0));
            panel.p.processBlock (b, midi);
        }
        juce::Thread::sleep (35);
        juce::Timer::callPendingTimersSynchronously();
        if (each)
            each();
    }
}
/** A piece of the picture, measured on the picture itself. */
juce::Image lookAt (Panel& panel, juce::Rectangle<int> area)
{
    return panel.pedal().createComponentSnapshot (area.translated (pe::livingSceneAt, pe::livingSceneAt), true, 1.0f).convertedToFormat (juce::Image::RGB);
}

/** The point of the picture: the bobs light up when their gate lets the sound through, the low notes' on the left. */
void bobs()
{
    Panel panel (pedal);
    const auto shining = [&] // the points that glow white: how many there are, and where
    {
        const juce::Rectangle<int> below (20, 92, 596, 165); // the beam
        const auto image = lookAt (panel, below);
        auto sum = 0.0, count = 0.0;
        for (int y = 0; y < image.getHeight(); ++y)
            for (int x = 0; x < image.getWidth(); ++x)
                if (const auto c = image.getPixelAt (x, y); c.getRed() > 250 && c.getGreen() > 235 && c.getBlue() > 190) // whiter than any brass
                {
                    sum += x + below.getX();
                    ++count;
                }
        return std::pair { count, count > 0.0 ? sum / count : 0.0 };
    };
    panel.set (with (openGates(), { { P::depth, 1.0 }, { P::strike, 0.85 }, { P::speed, P::speedKnob (2.0) } }));
    playOn (panel, 12, nothing);
    const auto dark = shining().first;
    const auto whereIs = [&] (double hz)
    {
        auto sum = 0.0, count = 0.0;
        playOn (panel, 24, tone (hz, 0.3), [&] { const auto [n, x] = shining(); sum += n * x; count += n; });
        playOn (panel, 12, nothing);
        return std::pair { count, sum / juce::jmax (1.0, count) };
    };
    const auto [lows, lowAt] = whereIs (119.0);
    const auto [middles, middleAt] = whereIs (700.0);
    const auto [highs, highAt] = whereIs (4000.0);
    check (dark < 40.0 /* the polish on the brass */ && juce::jmin (lows, middles, highs) > 800.0 && lowAt < 150.0 && middleAt > 230.0 && middleAt < 390.0 && highAt > 480.0,
           "119 Hz lights the bobs at " + String (juce::roundToInt (lowAt)) + " of 636 across, 700 Hz those at " + String (juce::roundToInt (middleAt)) + " and 4 kHz those at " + String (juce::roundToInt (highAt)) + ", "
               + String (juce::roundToInt (lows)) + ", " + String (juce::roundToInt (middles)) + " and " + String (juce::roundToInt (highs)) + " white points in eight tenths of a second; silence " + String (juce::roundToInt (dark)));
}

void standingStill()
{
    // the hands of the big clock stop when time does
    Panel panel (pedal);
    panel.set (openGates());
    const auto handsMove = [&] (int wait)
    {
        const juce::Rectangle<int> underTheClocks (250, 218, 136, 36); // the lower part of the big clock, where no pendulum comes
        playOn (panel, wait, nothing);
        const auto before = lookAt (panel, underTheClocks);
        playOn (panel, 10, nothing);
        return apart (lookAt (panel, underTheClocks), before);
    };
    const auto going = handsMove (45);
    panel.param (P::stopTime).setValueNotifyingHost (1.0f);
    const auto stopped = handsMove (15);
    panel.param (P::stopTime).setValueNotifyingHost (0.0f);
    const auto onAgain = handsMove (15);
    check (going > 0.2 && stopped < 0.02 && onAgain > 0.2, "the hands of the big clock go round (by " + String (going, 2) + "), stop while time does (" + String (stopped, 2) + ") and go on (" + String (onAgain, 2) + ")");

    // switched off, everything comes to rest: within half a second nothing moves any more, the big clock's hands neither
    const auto movement = [&]
    {
        const juce::Rectangle<int> all (4, 60, 628, 200);
        auto last = lookAt (panel, all);
        auto sum = 0.0;
        playOn (panel, 6, tone (119.0, 0.3), [&] { auto now = lookAt (panel, all); sum += apart (now, last) / 6.0; last = std::move (now); });
        return sum;
    };
    panel.set (pedal.knobs (0));
    playOn (panel, 12, tone (119.0, 0.3));
    const auto on = movement();
    panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    playOn (panel, 16, tone (119.0, 0.3));
    const auto off = movement();
    check (on > 3.0 && off <= 0.0, "half a second after it's switched off nothing moves (by " + String (on, 1) + " before and " + String (off, 2) + " after)");
}
} // namespace
} // namespace twelveclockstests

constexpr int twelveClocksTestParts = 9;
/** part: 0 to twelveClocksTestParts - 1, or -1 for all of them. */
static void twelveClocksTests (int part)
{
    using namespace twelveclockstests;
    std::cout << "Twelve Clocks\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page, 5.0e-6f, 0.001);
    if (part < 0 || part == 1) engineChecks (pedal, 0.1, 4.0);
    if (part < 0 || part == 2) panelChecks (pedal, 3.0);
    if (part < 0 || part == 3) slices();
    if (part < 0 || part == 4) pendulums();
    if (part < 0 || part == 5) stopTime();
    if (part < 0 || part == 6) bothSides();
    if (part < 0 || part == 7) bobs();
    if (part < 0 || part == 8) standingStill();
}
