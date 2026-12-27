// Tests for the Chase Bliss BAD MOOD (behavioural model from the BAD1.1 manual).
// Included by EngineTests.cpp after MoodTests.inc (shares its signal helpers).
// Run with `PedalTests --badmood`.

#include "../Source/Pedals/ChaseBlissBadMood.h"

namespace badmoodtest
{
using namespace moodtest;
using B = pe::ChaseBlissBadMood;

struct Rig
{
    B pedal;
    long long t = 0;
    std::vector<float> right;

    Rig() { pedal.prepare (fs, 512, 2); }

    std::vector<float> run (const Knobs& k, double seconds, const std::function<float (long long)>& input)
    {
        const int n = (int) (seconds * fs);
        juce::AudioBuffer<float> buf (2, n);
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 2; ++c)
                buf.setSample (c, i, input (t + i));
        for (int pos = 0; pos < n; pos += 512)
        {
            juce::dsp::AudioBlock<float> blk (buf);
            pedal.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
        }
        t += n;
        right.assign (buf.getReadPointer (1), buf.getReadPointer (1) + n);
        return std::vector<float> (buf.getReadPointer (0), buf.getReadPointer (0) + n);
    }
};

/** Wet only, glue off, so the tests hear the modes themselves. */
inline Knobs settings (int wetMode, int loopMode, float wet, float loop, int routing = 0)
{
    Knobs k {};
    const auto info = B::makeInfo();
    for (size_t i = 0; i < info.knobs.size(); ++i)
        k[i] = info.knobs[i].defaultValue;
    k[B::wetModeK] = 0.5f * (float) wetMode;
    k[B::loopModeK] = 0.5f * (float) loopMode;
    k[B::routingK] = 0.5f * (float) routing;
    k[B::wetSw] = wet;
    k[B::loopSw] = loop;
    k[B::mixK] = 1.0f;
    k[B::clockK] = 1.0f; // 64k: a 1 s loop
    k[B::glueK] = 0.0f;
    return k;
}

/** Short decaying tone bursts at the given times (s) within a repeating period. */
inline std::function<float (long long)> plucks (std::vector<double> times, double period, double hz = 600.0)
{
    return [times, period, hz] (long long i)
    {
        const double t = std::fmod ((double) i / fs, period);
        double y = 0.0;
        for (size_t n = 0; n < times.size(); ++n) // each a little higher than the last
            if (const double since = t - times[n]; since >= 0.0)
                y += 0.5 * std::exp (-since / 0.02) * std::sin (twoPi * hz * (1.0 + 0.3 * (double) n) * since);
        return (float) y;
    };
}

inline double peakIn (const std::vector<float>& v, double from, double to)
{
    double m = 0.0;
    for (size_t i = (size_t) (from * fs); i < juce::jmin (v.size(), (size_t) (to * fs)); ++i)
        m = juce::jmax (m, (double) std::abs (v[i]));
    return m;
}

/** The strongest frequency within a semitone and a bit of `near`, to 0.1 Hz. */
inline double peakHzFine (const std::vector<float>& v, double near)
{
    double best = 0.0, at = near;
    for (double f = near * 0.92; f <= near * 1.08; f += 0.1 + near * 0.0005)
        if (const auto m = level (v, f, (size_t) (0.5 * fs)); m > best)
            best = m, at = f;
    return at;
}
} // namespace badmoodtest

static void badMoodTests()
{
    using namespace badmoodtest;
    namespace bm = pe::badmood;
    using juce::String;
    std::cout << "Chase Bliss BAD MOOD\n";

    // mappings
    check (B::makeInfo().knobs.size() == (size_t) B::numControls && B::numControls <= pe::kKnobsPerPedal, "every control has a parameter");
    for (auto [clock, seconds] : { std::pair { 1.0f, 1.0 }, std::pair { 0.8f, 2.0 }, std::pair { 0.5f, 5.3 }, std::pair { 0.0f, 32.0 } })
        check (std::abs (bm::loopSamples / pe::mood::clockHz (clock) / seconds - 1.0) < 0.035, "loop length at that CLOCK is " + String (seconds, 1) + " s, as the manual's chart");
    check (bm::relayRepeats (0.0f) == 1 && bm::relayRepeats (0.5f) == 5 && bm::relayRepeats (1.0f) == 0, "Relay MODIFY: 1 .. 7 repeats, then endless");
    {
        bool rising = true;
        for (int i = 1; i < 100; ++i)
            rising = rising && bm::flipHarmony ((float) i / 100.0f).count >= bm::flipHarmony ((float) (i - 1) / 100.0f).count;
        check (rising && bm::flipHarmony (0.0f).count == 1 && bm::flipHarmony (1.0f).count == 4, "Flip MODIFY: more notes the higher it is, 1 to 4");
        bool tuned = true;
        for (int s = 0; s < 5; ++s)
            tuned = tuned && bm::tune (0.1f + 0.2f * (float) s).station == s && bm::tune (0.1f + 0.2f * (float) s).off == 0.0;
        check (tuned && bm::tune (0.2f).off > 0.95, "Radio: five clean stations, static half way between them");
    }

    // both off = dry, bit for bit
    {
        Rig r;
        const auto y = r.run (settings (0, 1, 0.0f, 0.0f), 0.5, sine (440.0));
        double err = 0.0;
        for (size_t i = 0; i < y.size(); ++i)
            err = juce::jmax (err, (double) std::abs (y[i] - sine (440.0) ((long long) i)));
        check (err < 1e-6, "both channels off passes the input untouched");
    }

    // Relay: an exact number of equally loud repeats
    for (int repeats : { 1, 3, 6 })
    {
        Rig r;
        auto k = settings (1, 1, 0.5f, 0.0f);
        k[B::timeK] = 0.5f;
        k[B::modifyWetK] = ((float) repeats - 0.5f) / 8.0f;
        r.run (k, 0.2, silence);
        const auto t0 = r.t;
        const auto y = r.run (k, 2.0, [t0] (long long i) { const double t = (double) (i - t0) / fs; return t < 0.02 ? 0.5f * (float) std::sin (twoPi * 1000.0 * t) : 0.0f; });
        const double d = bm::relayDelay (0.5f) / 64000.0;
        double lo = 1e9, hi = 0.0;
        for (int n = 1; n <= repeats; ++n)
        {
            const double p = peakIn (y, n * d, n * d + 0.03);
            lo = juce::jmin (lo, p);
            hi = juce::jmax (hi, p);
        }
        const double after = peakIn (y, (repeats + 1) * d - 0.02, (repeats + 1) * d + 0.05);
        check (lo > 0.4 && hi < 1.05 * lo && after < 0.003, "Relay plays exactly " + String (repeats) + " equal repeats (" + String (lo, 3) + " .. " + String (hi, 3)
                                                                + ", then " + String (after, 5) + ")");
    }
    {
        auto levelAfter = [] (float modify, bool freeze)
        {
            Rig r;
            auto k = settings (1, 1, 0.5f, 0.0f);
            k[B::timeK] = 0.4f;
            k[B::modifyWetK] = modify;
            r.run (k, 0.5, sine (330.0));
            if (freeze)
                k[B::wetSw] = 1.0f;
            const auto y = r.run (k, 6.0, silence);
            check (finite (y), "Relay output finite");
            return rms (y, (size_t) (5.0 * fs));
        };
        const double endless = levelAfter (1.0f, false), frozen = levelAfter (0.0f, true), one = levelAfter (0.0f, false);
        check (endless > 0.05 && frozen > 0.05 && one < 1e-4, "Relay: max and freeze loop forever (" + String (endless, 3) + ", " + String (frozen, 3) + "), 1 repeat doesn't");
    }

    // Soup: right pitch, decays with TIME, freeze holds; character makes it purer
    {
        auto soup = [] (float time, float character, bool freeze, double seconds = 4.0)
        {
            Rig r;
            auto k = settings (0, 1, 0.5f, 0.0f);
            k[B::clockK] = 0.8f;
            k[B::timeK] = time;
            k[B::modifyWetK] = character;
            r.run (k, 1.0, sine (440.0));
            if (freeze)
                k[B::wetSw] = 1.0f;
            return r.run (k, seconds, silence);
        };
        const auto shortT = soup (0.1f, 0.4f, false), longT = soup (0.9f, 0.4f, false), frozen = soup (0.1f, 0.4f, true);
        const double start = rms (longT, 0, (size_t) (0.3 * fs));
        check (start > 0.04 && start < 0.4, "Soup is about as loud as the input (" + String (start, 3) + " for 0.177 in)");
        check (rms (shortT, (size_t) (3.5 * fs)) < 0.002 && rms (longT, (size_t) (3.5 * fs)) > 0.2 * start, "Soup TIME = decay");
        check (rms (frozen, (size_t) (3.5 * fs)) > 0.7 * rms (frozen, (size_t) (0.2 * fs), (size_t) (0.7 * fs)), "Freeze holds the Soup");
        const auto pure = soup (0.9f, 1.0f, false), murky = soup (0.9f, 0.0f, false);
        auto purity = [] (const std::vector<float>& y) { return level (y, peakHz (y, 400.0, 480.0, (size_t) fs, (size_t) (2.0 * fs)), (size_t) fs, (size_t) (2.0 * fs)) / rms (y, (size_t) fs, (size_t) (2.0 * fs)); };
        check (std::abs (peakHz (pure, 300.0, 600.0, (size_t) fs, (size_t) (2.0 * fs)) - 440.0) < 5.0, "Soup resynthesises the note in tune");
        check (purity (pure) > 1.3 * purity (murky), "Soup MODIFY clockwise = more synthetic (purity " + String (purity (murky), 2) + " -> " + String (purity (pure), 2) + ")");
    }

    // Flip: the harmony's notes, then one after the other with TIME up
    {
        Rig r;
        auto k = settings (2, 1, 0.5f, 0.0f);
        k[B::timeK] = 0.0f;
        k[B::modifyWetK] = 7.5f / 16.0f; // +7 and +12
        const auto y = r.run (k, 1.5, sine (300.0));
        const double fifth = level (y, 300.0 * std::exp2 (7.0 / 12.0), (size_t) (0.5 * fs)), octave = level (y, 600.0, (size_t) (0.5 * fs)), root = level (y, 300.0, (size_t) (0.5 * fs));
        check (fifth > 0.05 && octave > 0.05 && root < 0.3 * fifth, "Flip plays the 5th and the octave (" + String (fifth, 3) + ", " + String (octave, 3) + ", root " + String (root, 3) + ")");
    }
    for (double hz : { 110.0, 147.0, 261.6, 523.3, 987.8 })
        for (int h : { 0, 1, 2, 3 })
        {
            Rig r;
            auto k = settings (2, 1, 0.5f, 0.0f);
            k[B::clockK] = 0.8f;
            k[B::timeK] = 0.0f;
            k[B::modifyWetK] = ((float) h + 0.5f) / 16.0f;
            const auto y = r.run (k, 2.5, sine (hz));
            const double want = hz * std::exp2 (bm::flipHarmony (k[B::modifyWetK]).semis[0] / 12.0), got = peakHzFine (y, want);
            check (std::abs (1200.0 * std::log2 (got / want)) < 12.0, "Flip " + String (bm::flipHarmony (k[B::modifyWetK]).semis[0]) + " semitones of " + String (hz, 1)
                                                                          + " Hz is in tune (" + String (1200.0 * std::log2 (got / want), 1) + " cents)");
        }
    {
        Rig r;
        auto k = settings (2, 1, 0.5f, 0.0f);
        k[B::timeK] = 1.0f; // 24576 samples = 0.384 s apart
        k[B::modifyWetK] = 11.5f / 16.0f; // three notes
        r.run (k, 1.0, silence); // the lag glides there
        const auto t0 = r.t;
        const auto y = r.run (k, 1.5, [t0] (long long i) { const double t = (double) (i - t0) / fs; return t < 0.1 ? 0.5f * (float) std::sin (twoPi * 500.0 * t) : 0.0f; });
        bool sequence = true;
        for (int v = 0; v < 3; ++v)
            sequence = sequence && peakIn (y, v * 0.384 + 0.03, v * 0.384 + 0.13) > 0.1 && peakIn (y, v * 0.384 + 0.2, v * 0.384 + 0.36) < 0.01;
        check (sequence, "Flip TIME spreads the notes out in time");
        k[B::wetSw] = 1.0f;
        r.run (k, 4.0, silence);
        check (rms (r.run (k, 3.0, silence)) > 0.02, "Freeze repeats Flip's pattern");
    }

    // Looper: records while off; the stations
    auto loopRig = [] (Rig& r, Knobs& k, const std::function<float (long long)>& in)
    {
        k[B::loopSw] = 0.0f;
        r.run (k, 1.2, in);
        k[B::loopSw] = 0.5f;
    };
    // (500 Hz fits the 1.024 s loop exactly, so layered voices show as clean lines)
    auto station = [&] (int s, float length, double seconds = 1.0, double hz = 440.0)
    {
        Rig r;
        auto k = settings (0, 1, 0.0f, 0.0f);
        k[B::modifyLoopK] = 0.1f + 0.2f * (float) s;
        k[B::lengthK] = length;
        loopRig (r, k, sine (hz));
        const auto y = r.run (k, seconds, silence);
        check (finite (y) && rms (y, (size_t) (0.2 * fs)) > 0.04, "Radio station " + String (s) + " plays (" + String (rms (y, (size_t) (0.2 * fs)), 3) + ")");
        return y;
    };
    for (auto [length, hz] : { std::pair { 0.69f, 440.0 }, std::pair { 0.8f, 880.0 }, std::pair { 0.3f, 440.0 }, std::pair { 0.45f, 220.0 } })
        check (std::abs (peakHz (station (bm::tape, length), 100.0, 1000.0, (size_t) (0.2 * fs)) - hz) < 8.0, "Tape LENGTH " + String (length, 2) + " plays at " + String (hz, 0) + " Hz");
    check (std::abs (peakHz (station (bm::ambient, 0.1f), 100.0, 1000.0, (size_t) (0.2 * fs)) - 440.0) < 15.0, "Ambient slows down but keeps the pitch");
    check (std::abs (peakHz (station (bm::shoegaze, 0.5f, 3.0), 100.0, 1000.0, (size_t) (2.0 * fs)) - 440.0) < 15.0, "Shoegaze holds its moments");
    {
        const auto y = station (bm::orchestral, 1.0f, 8.0, 500.0);
        int heard = 0;
        for (double hz : { 250.0, 375.0, 500.0, 750.0, 1000.0 })
            heard += level (y, hz) > 0.01 ? 1 : 0;
        check (heard >= 5, "Orchestral at max layers voices in several registers (" + String (heard) + " of 5)");
        const auto one = station (bm::orchestral, 0.0f, 4.0, 500.0);
        check (level (one, 1000.0) < 0.01 && level (one, 250.0) < 0.01, "Orchestral at min is a single voice");
        const auto d = station (bm::dance, 0.5f, 4.0, 500.0);
        check (level (d, 250.0) > 0.02 && level (d, 500.0) > 0.02 && level (d, 1000.0) > 0.02, "Dance rotates half, double and normal speed");
    }
    {
        auto silentLoop = [] (float modify)
        {
            Rig r;
            auto k = settings (0, 1, 0.0f, 0.5f);
            k[B::modifyLoopK] = modify;
            return rms (r.run (k, 1.0, silence), (size_t) (0.3 * fs));
        };
        check (silentLoop (0.2f) > 0.003 && silentLoop (0.3f) < 1e-5, "static between stations (" + String (silentLoop (0.2f), 4) + "), none on one");
    }

    // Burst: finds the plucks, plays them as even steps, scrambles when you play
    {
        auto pattern = [&] (float modify, const std::function<float (long long)>& play, int* steps = nullptr)
        {
            Rig r;
            auto k = settings (0, 0, 0.0f, 0.0f);
            k[B::lengthK] = 0.6f; // a 1/8 loop step, near enough
            k[B::modifyLoopK] = modify;
            loopRig (r, k, plucks ({ 0.05, 0.25, 0.6, 0.8 }, 1.0));
            auto y = r.run (k, 3.0, play);
            if (steps != nullptr)
                *steps = r.pedal.getEngine().numSteps();
            check (finite (y), "Burst output finite");
            return y;
        };
        int steps = 0;
        const auto calm = pattern (0.0f, silence, &steps); // at 1 the plucks' own tail would still scramble the first step
        check (steps == 4, "Burst finds the loop's 4 sounds (" + String (steps) + ")");
        check (rms (calm) > 0.02, "Burst plays the steps");
        const auto scrambled = pattern (1.0f, sine (60.0, 0.2f)), insensitive = pattern (0.0f, sine (60.0, 0.2f));
        double a = 0.0, b = 0.0;
        for (size_t i = 2400; i < calm.size(); ++i) // after the dry signal's 10 ms fade-out
        {
            a += std::abs ((double) calm[i] - scrambled[i]);
            b += std::abs ((double) calm[i] - insensitive[i]);
        }
        check (a > 0.001 * (double) calm.size() && b < 1e-6 * (double) calm.size(), "playing scrambles the pattern, unless MODIFY is at zero (differences " + String (a / (double) calm.size(), 5) + ", " + String (b / (double) calm.size(), 7) + ", level " + String (rms (calm), 3) + ")");
    }

    // Mask: zero = the plain loop, max = always disguised, in between = only the loud parts
    {
        auto masked = [&] (float modify, float length)
        {
            Rig r;
            auto k = settings (0, 2, 0.0f, 0.0f);
            k[B::modifyLoopK] = modify;
            k[B::lengthK] = length;
            loopRig (r, k, sine (440.0));
            auto y = r.run (k, 1.0, silence);
            check (finite (y), "Mask output finite");
            return y;
        };
        const auto from = (size_t) (0.2 * fs);
        check (std::abs (peakHz (masked (0.0f, 0.9f), 100.0, 1000.0, from) - 440.0) < 4.0, "Mask MODIFY 0 = the pure loop");
        check (std::abs (peakHz (masked (1.0f, 0.9f), 100.0, 1000.0, from) - 880.0) < 8.0, "Mask at max, LENGTH up: an octave up");
        check (std::abs (peakHz (masked (1.0f, 0.05f), 100.0, 1000.0, from) - 220.0) < 8.0, "Mask at max, LENGTH down: an octave down");
        for (float l : { 0.3f, 0.5f, 0.7f })
            check (rms (masked (1.0f, l), from) > 0.05, "Mask character " + String (l, 1) + " is audible");
    }

    // Overdub, with FADE
    {
        auto after = [] (float fade)
        {
            Rig r;
            auto k = settings (0, 2, 0.0f, 0.0f);
            k[B::modifyLoopK] = 0.0f;
            k[B::fadeK] = fade;
            r.run (k, 1.2, sine (440.0));
            k[B::loopSw] = 1.0f;
            r.run (k, 3.1, sine (700.0, 0.1f));
            k[B::loopSw] = 0.5f;
            const auto y = r.run (k, 1.0, silence);
            check (finite (y), "overdubbed loop finite");
            return std::pair { level (y, 440.0), level (y, 700.0) };
        };
        const auto keep = after (1.0f), fading = after (0.5f);
        check (keep.first > 0.1 && keep.second > 0.1, "overdub adds to the loop (" + String (keep.first, 3) + " + " + String (keep.second, 3) + ")");
        check (fading.first < 0.25 * keep.first && fading.second > 0.05, "FADE down: the old loop fades while overdubbing (" + String (fading.first, 3) + ")");
    }

    // Hidden options
    {
        auto out = [] (int knob, float value, float amp = 0.25f, double hz = 440.0)
        {
            Rig r;
            auto k = settings (1, 1, 0.5f, 0.0f);
            k[B::timeK] = 0.0f;
            k[B::modifyWetK] = 0.0f;
            k[(size_t) knob] = value;
            auto y = r.run (k, 1.0, sine (hz, amp));
            check (finite (y), "hidden option output finite");
            return y;
        };
        const auto from = (size_t) (0.4 * fs);
        auto thd = [] (const std::vector<float>& y) { const auto half = y.size() / 2; return level (y, 1320.0, half) / level (y, 440.0, half); };
        const double off = thd (out (B::glueK, 0.0f)), standard = thd (out (B::glueK, 0.17f)), full = thd (out (B::glueK, 1.0f));
        check (off < 0.002 && standard > 0.001 && standard < 0.05 && full > 0.15, "GLUE: clean at 0, warm at its default, destroyed at max (" + String (off, 4) + ", " + String (standard, 4) + ", " + String (full, 3) + ")");
        check (std::abs (rms (out (B::glueK, 0.17f), from) / rms (out (B::glueK, 0.0f), from) - 1.0) < 0.2, "GLUE's default keeps the level");
        check (rms (out (B::eqK, 0.0f, 0.25f, 4000.0), from) < 0.1 * rms (out (B::eqK, 0.5f, 0.25f, 4000.0), from), "EQ left removes highs");
        check (rms (out (B::eqK, 1.0f, 0.25f, 100.0), from) < 0.1 * rms (out (B::eqK, 0.5f, 0.25f, 100.0), from), "EQ right removes lows");
        check (rms (out (B::balanceK, 1.0f), from) < 1e-4, "BALANCE fully to the loop silences the wet channel");

        // CROSS from the input: a plucked input makes the Relay's level and pitch move
        Rig a, b;
        auto k = settings (1, 1, 1.0f, 0.0f);
        auto run = [] (Rig& r, Knobs q, float cross)
        {
            q[B::wetSw] = 0.5f;
            q[B::modifyWetK] = 0.0f;
            q[B::crossK] = cross;
            r.run (q, 0.5, sine (440.0));
            q[B::wetSw] = 1.0f;
            return r.run (q, 1.0, plucks ({ 0.1, 0.6 }, 1.0, 200.0));
        };
        const auto still = run (a, k, 0.0f), moving = run (b, k, 1.0f);
        double lowest = 1e9, steady = 1e9;
        for (double t = 0.05; t < 0.95; t += 0.02)
        {
            lowest = juce::jmin (lowest, rms (moving, (size_t) (t * fs), (size_t) ((t + 0.01) * fs)));
            steady = juce::jmin (steady, rms (still, (size_t) (t * fs), (size_t) ((t + 0.01) * fs)));
        }
        check (lowest < 0.6 * steady && finite (moving), "CROSS: the input ducks and bends the wet channel (" + String (steady, 3) + " -> " + String (lowest, 3) + ")");
    }

    // BLEND, SYNC, SPREAD
    {
        auto routed = [&] (float blend)
        {
            Rig r;
            auto k = settings (1, 1, 0.5f, 0.0f, 2); // LOOP only into a Relay longer than the test
            k[B::timeK] = 1.0f;
            k[B::blendK] = blend;
            loopRig (r, k, sine (440.0));
            return rms (r.run (k, 0.4, silence), (size_t) (0.1 * fs));
        };
        // the Relay still repeats what it heard before, so compare the two settings
        const double without = routed (0.0f), with = routed (1.0f);
        check (std::abs (with - without) > 0.03, "BLEND brings back the clean loop (" + String (without, 3) + " / " + String (with, 3) + ")");

        Rig r;
        auto k = settings (0, 2, 0.0f, 0.0f);
        k[B::modifyLoopK] = 0.0f;
        k[B::syncK] = 0.0f; // loop length follows TIME
        k[B::timeK] = 0.5f;
        loopRig (r, k, [] (long long i) { const double t = (double) i / fs; return 0.25f * (float) std::sin (twoPi * (200.0 * t + 300.0 * t * t)); });
        const auto y = r.run (k, 1.0, silence);
        const auto period = (size_t) std::lround (std::round (bm::relayDelay (0.5f)) / 64000.0 * fs);
        double diff = 0.0, ref = 0.0;
        for (size_t i = 4800; i + period < y.size(); ++i)
        {
            diff += juce::square ((double) y[i] - y[i + period]);
            ref += juce::square ((double) y[i]);
        }
        check (diff < 0.05 * ref, "SYNC left: the loop is as long as TIME (repeats every " + String ((double) period / fs, 3) + " s, error " + String (diff / ref, 4) + ")");

        for (int wm = 0; wm < 3; ++wm)
        {
            auto difference = [wm] (int spread)
            {
                Rig s;
                auto q = settings (wm, 1, 0.5f, 0.0f);
                q[B::spreadK] = pe::rotaryValue (spread, 4);
                q[B::modifyWetK] = 0.5f;
                const auto l = s.run (q, 1.0, sine (330.0));
                double d = 0.0;
                for (size_t i = 0; i < l.size(); ++i)
                    d += std::abs ((double) l[i] - s.right[i]);
                return d / (double) l.size();
            };
            check (difference (0) < 1e-7 && difference (1) > 0.005, "SPREAD widens wet mode " + String (wm) + ", and off it's dual mono");
        }
    }

    // CPU at the top clock, and torture
    for (int wm = 0; wm < 3; ++wm)
        for (int lm = 0; lm < 3; ++lm)
        {
            {
                Rig r;
                auto k = settings (wm, lm, 0.5f, 0.5f, 1);
                k[B::modifyLoopK] = 0.6f; // half way between two stations
                k[B::spreadK] = pe::rotaryValue (2, 4);
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                r.run (k, 4.0, sine (220.0));
                const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
                check (ms < 400.0, "CPU: wet " + String (wm) + " + loop " + String (lm) + ", 4 s stereo took " + String (ms, 1) + " ms");
            }
            Rig r;
            auto k = settings (wm, lm, 1.0f, 0.0f, 1);
            for (int i = 0; i < 40; ++i)
            {
                juce::Random rng (100 * wm + 10 * lm + i);
                for (int c = 0; c < B::numControls; ++c)
                    if (c != B::wetModeK && c != B::loopModeK)
                        k[(size_t) c] = rng.nextFloat() < 0.4f ? (float) rng.nextInt (3) * 0.5f : rng.nextFloat();
                if (! finite (r.run (k, 0.1, sine (97.0 + 40.0 * i, 0.9f))))
                {
                    check (false, "stable under random knobs: wet " + String (wm) + ", loop " + String (lm));
                    break;
                }
            }
        }
}

/** PedalTests --badmood-render di.wav outDir : real guitar through every mode (records 4 s, then loops). */
static int badMoodRender (const juce::String& diPath, const juce::String& outPath)
{
    using namespace badmoodtest;
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (juce::File (diPath)));
    if (reader == nullptr)
        return 2;
    const double rate = reader->sampleRate;
    const int n = (int) (16.0 * rate);
    juce::AudioBuffer<float> di (2, n);
    reader->read (&di, 0, n, (juce::int64) (35.0 * rate), true, true);
    const juce::File dir (outPath);
    dir.createDirectory();
    struct Take { const char* name; int wet, loop; float time, modWet, length, modLoop, wetOn, loopOn; };
    const Take takes[] = {
        { "dry", 0, 1, 0.5f, 0.4f, 0.69f, 0.1f, 0, 0 },
        { "soup default", 0, 1, 0.5f, 0.4f, 0.69f, 0.1f, 1, 0 },   { "soup natural", 0, 1, 0.5f, 0.0f, 0.69f, 0.1f, 1, 0 },
        { "soup synthetic", 0, 1, 0.8f, 1.0f, 0.69f, 0.1f, 1, 0 }, { "relay 4", 1, 1, 0.5f, 0.4f, 0.69f, 0.1f, 1, 0 },
        { "relay endless", 1, 1, 0.8f, 1.0f, 0.69f, 0.1f, 1, 0 },  { "flip octave", 2, 1, 0.1f, 0.22f, 0.69f, 0.1f, 1, 0 },
        { "flip 4 notes", 2, 1, 0.6f, 0.8f, 0.69f, 0.1f, 1, 0 },   { "burst", 0, 0, 0.5f, 0.4f, 0.5f, 0.0f, 0, 1 },
        { "tape", 0, 1, 0.5f, 0.4f, 0.69f, 0.1f, 0, 1 },           { "ambient", 0, 1, 0.5f, 0.4f, 0.4f, 0.3f, 0, 1 },
        { "orchestral", 0, 1, 0.5f, 0.4f, 0.7f, 0.5f, 0, 1 },      { "shoegaze", 0, 1, 0.5f, 0.4f, 0.5f, 0.7f, 0, 1 },
        { "dance", 0, 1, 0.5f, 0.4f, 0.5f, 0.9f, 0, 1 },           { "between stations", 0, 1, 0.5f, 0.4f, 0.5f, 0.4f, 0, 1 },
        { "mask octave down", 0, 2, 0.5f, 0.4f, 0.1f, 0.5f, 0, 1 }, { "mask reverse", 0, 2, 0.5f, 0.4f, 0.3f, 1.0f, 0, 1 },
        { "mask ring", 0, 2, 0.5f, 0.4f, 0.5f, 1.0f, 0, 1 },       { "mask crush", 0, 2, 0.5f, 0.4f, 0.7f, 1.0f, 0, 1 },
        { "mask octave up", 0, 2, 0.5f, 0.4f, 0.9f, 1.0f, 0, 1 },
    };
    for (const auto& t : takes)
    {
        B pedal;
        pedal.prepare (rate, 512, 2);
        auto k = settings (t.wet, t.loop, 0.5f * t.wetOn, 0.0f);
        k[B::clockK] = 0.8f;
        k[B::glueK] = 0.17f;
        k[B::timeK] = t.time; k[B::modifyWetK] = t.modWet; k[B::lengthK] = t.length; k[B::modifyLoopK] = t.modLoop;
        juce::AudioBuffer<float> b (di);
        for (int pos = 0; pos < n; pos += 512)
        {
            if (pos > (int) (4.0 * rate))
                k[B::loopSw] = 0.5f * t.loopOn;
            juce::dsp::AudioBlock<float> blk (b);
            pedal.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
        }
        const int from = (int) (5.0 * rate);
        float jump = 0.0f;
        for (int i = from + 1; i < n; ++i)
            jump = juce::jmax (jump, std::abs (b.getSample (0, i) - b.getSample (0, i - 1)));
        std::cout << juce::String (t.name).paddedRight (' ', 20) << " rms " << juce::String (juce::Decibels::gainToDecibels (b.getRMSLevel (0, from, n - from)), 1)
                  << " dB, peak " << juce::String (juce::Decibels::gainToDecibels (b.getMagnitude (0, from, n - from)), 1) << " dB, biggest step " << juce::String (jump, 3) << "\n";
        const auto file = dir.getChildFile (juce::String (t.name) + ".wav");
        file.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (file);
        if (auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (rate).withNumChannels (2).withBitsPerSample (24)))
            w->writeFromAudioSampleBuffer (b, 0, n);
    }
    return 0;
}
