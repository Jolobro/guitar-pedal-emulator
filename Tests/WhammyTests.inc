// Tests for the DigiTech Whammy II / V + the DT's Drop Tune (behavioural model from the V and DT manuals and Whammy II reviews).
// Included by EngineTests.cpp after its helpers (check, ...). Run with `PedalTests --whammy`.

#include "../Source/Pedals/DigiTechWhammy.h"

namespace whtest
{
using Knobs = pe::KnobValues;
using W = pe::DigiTechWhammy;
constexpr double tau = 2.0 * juce::MathConstants<double>::pi;

/** Runs the pedal at fs in 512-sample blocks, both channels fed the same input; returns channel 0. */
inline std::vector<float> run (const Knobs& k, double seconds, const std::function<double (int)>& input, double fs = 48000.0)
{
    W p;
    p.prepare (fs, 512, 2);
    const int n = (int) (seconds * fs);
    juce::AudioBuffer<float> buf (2, n);
    for (int i = 0; i < n; ++i)
        buf.setSample (0, i, (float) input (i)), buf.setSample (1, i, (float) input (i));
    for (int pos = 0; pos < n; pos += 512)
    {
        juce::dsp::AudioBlock<float> blk (buf);
        p.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
    }
    return std::vector<float> (buf.getReadPointer (0), buf.getReadPointer (0) + n);
}

/** Magnitude (peak amplitude) of one frequency over [from, to), Hann windowed. */
inline double level (const std::vector<float>& b, int from, int to, double hz, double fs = 48000.0)
{
    double re = 0.0, im = 0.0;
    const int n = to - from;
    for (int i = from; i < to; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (tau * (i - from) / n);
        re += w * b[(size_t) i] * std::cos (tau * hz * i / fs);
        im += w * b[(size_t) i] * std::sin (tau * hz * i / fs);
    }
    return 4.0 * std::sqrt (re * re + im * im) / n;
}

/** The strongest frequency between lo and hi, in steps of `step` Hz. */
inline double peakHz (const std::vector<float>& b, int from, int to, double lo, double hi, double step = 1.0, double fs = 48000.0)
{
    double best = 0.0, bestHz = 0.0;
    for (double f = lo; f <= hi; f += step)
        if (const auto m = level (b, from, to, f, fs); m > best)
            best = m, bestHz = f;
    return bestHz;
}

inline double rms (const std::vector<float>& b, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i)
        s += (double) b[(size_t) i] * b[(size_t) i];
    return std::sqrt (s / juce::jmax (1, to - from));
}

inline bool finite (const std::vector<float>& b)
{
    for (auto v : b)
        if (! std::isfinite (v) || std::abs (v) > 8.0f)
            return false;
    return true;
}

/** A plucked-string-ish tone: harmonics 1..6 falling 1/h, so the tracker sees a real waveform. */
inline double tone (int i, double hz, double amp = 0.25, double fs = 48000.0)
{
    double s = 0.0;
    for (int h = 1; h <= 6; ++h)
        s += std::sin (tau * hz * h * i / fs) / h;
    return amp * s / 2.45;
}

inline Knobs knobs (float treadle, int settingIndex, bool classic = true, bool v = true, float mix = 1.0f)
{
    Knobs k {};
    k[W::treadleK] = treadle;
    k[W::selectorK] = pe::rotaryValue (settingIndex, pe::whammy::numSettings);
    k[W::classicK] = classic ? 1.0f : 0.0f;
    k[W::modelK] = v ? 1.0f : 0.0f;
    k[W::mixK] = mix;
    k[W::dropK] = pe::rotaryValue (8, pe::whammy::numDrops);
    k[W::whammyOnK] = 1.0f;
    return k;
}

/** The same with Drop Tune at one of its 18 settings and on. */
inline Knobs dropped (Knobs k, int setting, bool whammyOn = true)
{
    k[W::dropK] = pe::rotaryValue (setting, pe::whammy::numDrops);
    k[W::dropOnK] = 1.0f;
    k[W::whammyOnK] = whammyOn ? 1.0f : 0.0f;
    return k;
}

/** Runs the pedal with the controls changing to `later` half a second in. */
inline std::vector<float> change (const Knobs& first, const Knobs& later, double seconds, const std::function<double (int)>& input)
{
    W p;
    p.prepare (48000.0, 480, 1);
    const int n = (int) (seconds * 100.0) * 480;
    juce::AudioBuffer<float> buf (1, n);
    for (int i = 0; i < n; ++i)
        buf.setSample (0, i, (float) input (i));
    for (int pos = 0; pos < n; pos += 480)
    {
        juce::dsp::AudioBlock<float> blk (buf);
        p.process (blk.getSubBlock ((size_t) pos, 480), pos < 24000 ? first : later);
    }
    return std::vector<float> (buf.getReadPointer (0), buf.getReadPointer (0) + n);
}

/** Cents between two frequencies. */
inline double cents (double a, double b) { return 1200.0 * std::log2 (a / b); }
} // namespace whtest

static void whammyTests()
{
    using namespace whtest;
    using pe::whammy::setting;
    std::cout << "DigiTech Whammy II / V\n";
    const int from = 24000, to = 48000; // 0.5 .. 1.0 s

    {
        // Toe up on a Whammy setting: the input's own pitch, about unity level, no dry added
        const auto out = run (knobs (0.0f, 1), 1.0, [] (int i) { return tone (i, 220.0); });
        const auto ref = level (std::vector<float> ([] { std::vector<float> v (48000); for (int i = 0; i < 48000; ++i) v[(size_t) i] = (float) tone (i, 220.0); return v; }()), from, to, 220.0);
        const auto l = level (out, from, to, 220.0);
        check (l > 0.8 * ref && l < 1.25 * ref, "Oct Up toe up passes the note at unity (" + juce::String (l / ref, 2) + "x)");
    }

    // Every Whammy setting, toe down, Classic and Chords: the note lands on the interval
    for (int alg = 0; alg < 2; ++alg)
        for (int sIdx = 0; sIdx < 10; ++sIdx)
        {
            const auto& s = setting (sIdx);
            const double in = s.toe < -13 ? 440.0 : 220.0;
            const double expect = in * std::pow (2.0, s.toe / 12.0);
            const auto out = run (knobs (1.0f, sIdx, alg == 0), 1.0, [in] (int i) { return 0.5 * std::sin (tau * in * i / 48000.0); });
            const double found = peakHz (out, from, to, expect * 0.85, expect * 1.15, expect > 200.0 ? 1.0 : 0.5);
            const double dry = level (out, from, to, in), wet = level (out, from, to, expect);
            check (std::abs (cents (found, expect)) < 25.0 && wet > 3.0 * dry,
                   juce::String (alg == 0 ? "Classic " : "Chords ") + s.name + ": " + juce::String (found, 1) + " Hz (want "
                       + juce::String (expect, 1) + "), wet/dry " + juce::String (wet / juce::jmax (1.0e-9, dry), 1));
        }

    {
        // Half way down Oct Up: a tritone up (linear in semitones)
        const auto out = run (knobs (0.5f, 1), 1.0, [] (int i) { return tone (i, 220.0); });
        const double expect = 220.0 * std::pow (2.0, pe::whammy::treadleSteps (0.5f)); // 12 st x 64/127
        const double found = peakHz (out, from, to, 280.0, 340.0);
        check (std::abs (cents (found, expect)) < 25.0, "Oct Up half treadle = " + juce::String (found, 1) + " Hz (want " + juce::String (expect, 1) + ")");
    }

    {
        // Classic with a real (harmonic-rich) single note an octave up: clean, the fundamental moves
        const auto out = run (knobs (1.0f, 1), 1.0, [] (int i) { return tone (i, 110.0); });
        const double up = level (out, from, to, 220.0), left = level (out, from, to, 110.0);
        check (up > 10.0 * left, "Classic Oct Up on a 110 Hz note: 220 Hz " + juce::String (up / juce::jmax (1.0e-9, left), 1) + "x the old 110");
    }

    {
        // Chords: a two-note chord (G + B) shifts as a whole, each note a 5th up (to D and F#)
        const double g = 196.0, b = 246.94, r = std::pow (2.0, 7.0 / 12.0);
        auto chord = [=] (int i) { return 0.3 * std::sin (tau * g * i / 48000.0) + 0.3 * std::sin (tau * b * i / 48000.0); };
        // the share of the output's power on the two target notes
        auto onTarget = [&] (const std::vector<float>& o)
        {
            const double x = level (o, from, to, g * r), y = level (o, from, to, b * r), e = rms (o, from, to);
            return 0.5 * (x * x + y * y) / juce::jmax (1.0e-12, e * e);
        };
        const auto poly = run (knobs (1.0f, 2, false), 1.0, chord);
        const double a = level (poly, from, to, g * r), c = level (poly, from, to, b * r);
        const double old = level (poly, from, to, g) + level (poly, from, to, b);
        check (a > 0.15 && c > 0.15 && a + c > 10.0 * old && onTarget (poly) > 0.8,
               "Chords shifts a G/B dyad up a 5th (" + juce::String (a, 3) + ", " + juce::String (c, 3) + "; " + juce::String (100.0 * onTarget (poly), 0) + "% on target)");

        // ...and Classic garbles it: less of its output is on the two target notes
        const auto mono = run (knobs (1.0f, 2, true), 1.0, chord);
        check (onTarget (mono) < onTarget (poly) - 0.1, "Classic garbles the dyad (" + juce::String (100.0 * onTarget (mono), 0) + "% on target vs "
                                                             + juce::String (100.0 * onTarget (poly), 0) + "%)");
    }

    {
        // Chords on low chords (an open E5 and a C major triad, notes 1.4-2 FFT bins apart): on pitch, unity level
        for (auto notes : { std::vector<double> { 82.41, 123.47, 164.81 }, std::vector<double> { 130.81, 164.81, 196.0 } })
            for (int sIdx : { 1, 2, 7 })
            {
                const double r = std::pow (2.0, setting (sIdx).toe / 12.0);
                auto chord = [=] (int i) { double x = 0; for (auto f : notes) x += 0.2 * std::sin (tau * f * i / 48000.0); return x; };
                const auto o = run (knobs (1.0f, sIdx, false), 1.0, chord);
                double on = 0;
                for (auto f : notes)
                {
                    const auto l = level (o, from, to, f * r);
                    on += 0.5 * l * l;
                }
                const double e = rms (o, from, to), share = on / (e * e), gain = e / (0.2 * std::sqrt (1.5));
                check (share > 0.7 && gain > 0.85 && gain < 1.15, "Chords " + juce::String (setting (sIdx).name) + " on a " + juce::String (notes[0], 0) + " Hz triad: "
                                                                       + juce::String (100.0 * share, 0) + "% on target, gain " + juce::String (gain, 2));
            }

        // single notes keep unity level at every ratio
        double worst = 1.0;
        for (int sIdx = 0; sIdx < 10; ++sIdx)
        {
            const double in = setting (sIdx).toe < -13 ? 440.0 : 220.0;
            const auto o = run (knobs (1.0f, sIdx, false), 0.8, [in] (int i) { return 0.5 * std::sin (tau * in * i / 48000.0); });
            const double g = rms (o, 19200, 38400) / (0.5 / std::sqrt (2.0));
            if (std::abs (g - 1.0) > std::abs (worst - 1.0))
                worst = g;
        }
        check (std::abs (worst - 1.0) < 0.05, "Chords keeps unity gain on all Whammy settings (worst " + juce::String (worst, 3) + ")");
    }

    {
        // Harmony 5th Up / 7th Up: dry + a 5th toe up, a minor 7th toe down
        for (auto [t, st] : { std::pair { 0.0f, 7.0 }, std::pair { 1.0f, 10.0 } })
        {
            const auto out = run (knobs (t, 13), 1.0, [] (int i) { return 0.4 * std::sin (tau * 220.0 * i / 48000.0); });
            const double h = 220.0 * std::pow (2.0, st / 12.0);
            const double d = level (out, from, to, 220.0), w = level (out, from, to, h);
            check (d > 0.3 && w > 0.2, "Harmony 5th/7th at " + juce::String (t, 0) + ": dry " + juce::String (d, 2) + ", harmony at "
                                           + juce::String (h, 1) + " Hz " + juce::String (w, 2));
        }
    }

    {
        // Detune: toe up = dry only; toe down Deep = a second voice 25 cents flat (beats with the dry)
        auto sine = [] (int i) { return 0.4 * std::sin (tau * 440.0 * i / 48000.0); };
        const auto up = run (knobs (0.0f, 20), 1.0, sine);
        double err = 0.0;
        for (int i = from; i < to; ++i)
            err = juce::jmax (err, std::abs ((double) up[(size_t) i] - sine (i)));
        check (err < 1.0e-3, "Detune toe up = the dry signal (max error " + juce::String (err, 5) + ")");

        const auto down = run (knobs (1.0f, 20), 2.0, sine);
        // 25 cents at 440 Hz = 6.3 Hz beating: the 20 ms envelope swings well
        double lo = 1.0e9, hi = 0.0;
        for (int blk = 50; blk < 95; ++blk)
        {
            const double r = rms (down, blk * 960, blk * 960 + 960);
            lo = juce::jmin (lo, r), hi = juce::jmax (hi, r);
        }
        check (hi > 3.0 * lo, "Detune Deep beats against the dry (" + juce::String (lo, 3) + " .. " + juce::String (hi, 3) + ")");
    }

    {
        // Whammy II: Oct Up works; Mix fully down = dry only
        const auto out = run (knobs (1.0f, 1, true, false), 1.0, [] (int i) { return 0.5 * std::sin (tau * 220.0 * i / 48000.0); });
        const double f = peakHz (out, from, to, 400.0, 480.0);
        check (std::abs (cents (f, 440.0)) < 25.0, "Whammy II Oct Up = " + juce::String (f, 1) + " Hz");

        auto sine = [] (int i) { return 0.5 * std::sin (tau * 220.0 * i / 48000.0); };
        const auto dry = run (knobs (1.0f, 1, true, false, 0.0f), 1.0, sine);
        double err = 0.0;
        for (int i = from; i < to; ++i)
            err = juce::jmax (err, std::abs ((double) dry[(size_t) i] - sine (i)));
        check (err < 1.0e-3, "Whammy II Mix 0 = dry (max error " + juce::String (err, 5) + ")");

        // the II's 11 kHz converters: 2 Oct Up of a 4 kHz tone (16 kHz) is far quieter on the II than the V
        auto hi = [] (int i) { return 0.4 * std::sin (tau * 4000.0 * i / 48000.0); };
        const double ii = rms (run (knobs (1.0f, 0, true, false), 1.0, hi), from, to);
        const double v = rms (run (knobs (1.0f, 0, true, true), 1.0, hi), from, to);
        check (ii < 0.3 * v, "II band limit: 16 kHz output " + juce::String (ii, 3) + " (II) vs " + juce::String (v, 3) + " (V) rms");
    }

    {
        // Classic latency is short; Chords lags by about a frame (2048 samples)
        auto click = [] (int i) { return i >= 24000 && i < 24000 + 2400 ? 0.5 * std::sin (tau * 220.0 * i / 48000.0) : 0.0; };
        auto onset = [] (const std::vector<float>& o)
        {
            for (int i = 24000; i < (int) o.size(); ++i)
                if (std::abs (o[(size_t) i]) > 0.1f)
                    return (i - 24000) / 48.0;
            return 1.0e9;
        };
        const double c = onset (run (knobs (1.0f, 1, true), 1.0, click)), p = onset (run (knobs (1.0f, 1, false), 1.0, click));
        check (c < 15.0, "Classic onset " + juce::String (c, 1) + " ms");
        check (p > c && p < 50.0, "Chords onset " + juce::String (p, 1) + " ms");
    }

    // Every setting, both models and algorithms, at 44.1 and 96 kHz, a sweep of the treadle over noise
    // and a note: finite and bounded
    bool ok = true;
    for (double fsx : { 44100.0, 96000.0 })
        for (int sIdx = 0; sIdx < pe::whammy::numSettings; ++sIdx)
            for (int m = 0; m < 3; ++m)
            {
                juce::Random rng (sIdx * 7 + m);
                W p;
                p.prepare (fsx, 512, 2);
                juce::AudioBuffer<float> b (2, 512);
                for (int blk = 0; blk < (int) (0.6 * fsx / 512); ++blk)
                {
                    for (int i = 0; i < 512; ++i)
                    {
                        const int j = blk * 512 + i;
                        const float x = (float) (tone (j, 98.0, 0.6, fsx) + 0.05 * (rng.nextFloat() - 0.5));
                        b.setSample (0, i, x), b.setSample (1, i, -x);
                    }
                    auto k = knobs ((float) (0.5 + 0.5 * std::sin (blk * 0.05)), sIdx, m != 1, m != 2);
                    juce::dsp::AudioBlock<float> ab (b);
                    p.process (ab, k);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < 512; ++i)
                            if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > 8.0f)
                                ok = false;
                }
            }
    check (ok, "all 21 settings x Classic / Chords / II stay finite and bounded at 44.1 and 96 kHz");
}

/** The Whammy DT's Drop Tune side. */
static void dropTuneTests()
{
    using namespace whtest;
    using namespace pe::whammy;
    std::cout << "DigiTech Whammy DT: Drop Tune\n";
    const int from = 24000, to = 48000;
    auto sine = [] (int i) { return 0.3 * std::sin (tau * 220.0 * i / 48000.0); };
    auto up = [] (double st) { return std::pow (2.0, st / 12.0); };

    // the manual's 18 settings: 1-7 and an octave each way, and an octave + dry each way
    juce::StringArray names;
    for (const auto& name : dropNames())
        names.add (name);
    check (names.joinIntoString (", ") == "Down Oct + Dry, Down Oct, Down 7, Down 6, Down 5, Down 4, Down 3, Down 2, Down 1, "
                                          "Up 1, Up 2, Up 3, Up 4, Up 5, Up 6, Up 7, Up Oct, Up Oct + Dry", "settings: " + names.joinIntoString (", "));

    // each one, with the Whammy side off: the right note at unity level, dry only on the two + DRY ones
    double worstCents = 0.0, worstGain = 1.0, mostDry = 0.0, leastDry = 1.0;
    for (int i = 0; i < numDrops; ++i)
    {
        const auto o = run (dropped (knobs (0.7f, 1), i, false), 1.0, sine);
        const double expect = 220.0 * up (dropSemitones (i)), found = peakHz (o, from, to, expect * 0.97, expect * 1.03, 0.1);
        const double gain = level (o, from, to, expect) / 0.3, dry = level (o, from, to, 220.0) / 0.3;
        worstCents = juce::jmax (worstCents, std::abs (cents (found, expect)));
        if (std::abs (gain - 1.0) > std::abs (worstGain - 1.0))
            worstGain = gain;
        (dropAddsDry (i) ? leastDry : mostDry) = dropAddsDry (i) ? juce::jmin (leastDry, dry) : juce::jmax (mostDry, dry);
    }
    check (worstCents < 5.0, "all 18 are in tune (worst " + juce::String (worstCents, 1) + " cents)");
    check (std::abs (worstGain - 1.0) < 0.06, "at unity level (worst " + juce::String (worstGain, 3) + "x)");
    check (mostDry < 0.02 && leastDry > 0.95, "dry only with + DRY (" + juce::String (leastDry, 2) + "x there, " + juce::String (mostDry, 4) + "x elsewhere)");

    // chords: a low E5 and a C triad dropped a tone and a fourth, and the octave down
    for (auto notes : { std::vector<double> { 82.41, 123.47, 164.81 }, std::vector<double> { 130.81, 164.81, 196.0 } })
        for (int i : { 7, 4, 1 })
        {
            const double r = up (dropSemitones (i));
            const auto o = run (dropped (knobs (0.0f, 1), i, false), 1.0, [=] (int j) { double x = 0; for (auto f : notes) x += 0.2 * std::sin (tau * f * j / 48000.0); return x; });
            double on = 0.0;
            for (auto f : notes)
                on += 0.5 * std::pow (level (o, from, to, f * r), 2.0);
            const double e = rms (o, from, to), gain = e / (0.2 * std::sqrt (1.5));
            check (on / (e * e) > 0.7 && gain > 0.85 && gain < 1.15, dropName (i) + " on a " + juce::String (notes[0], 0) + " Hz triad: " + juce::String (100.0 * on / (e * e), 0)
                                                                         + "% on target, gain " + juce::String (gain, 2));
        }

    // together with the Whammy side: the intervals add up, whichever algorithm bends
    struct Both { int setting; float treadle; int drop; };
    for (int alg = 0; alg < 3; ++alg)
        for (auto [sIdx, t, d] : { Both { 1, 1.0f, 7 }, Both { 7, 1.0f, 12 }, Both { 0, 1.0f, 16 }, Both { 1, 0.0f, 4 } })
        {
            const double expect = 220.0 * up (bendSemitones (setting (sIdx), t) + dropSemitones (d));
            const auto o = run (dropped (knobs (t, sIdx, alg == 0, alg != 2), d), 1.0, sine);
            const double found = peakHz (o, from, to, expect * 0.95, expect * 1.05, 0.25), wet = level (o, from, to, expect) / 0.3, e = rms (o, from, to) / (0.3 / std::sqrt (2.0));
            check (std::abs (cents (found, expect)) < 15.0 && wet > 0.8 * e && e > 0.8 && e < 1.15,
                   juce::String (alg == 0 ? "Classic " : alg == 1 ? "Chords " : "II ") + setting (sIdx).name + " at " + juce::String (t, 0) + " + " + dropName (d) + ": "
                       + juce::String (found, 1) + " Hz (want " + juce::String (expect, 1) + "), level " + juce::String (e, 2));
        }
    for (int alg = 0; alg < 2; ++alg)
    {
        // Harmony 5th / 7th up, toe up, a tone down: the guitar and its harmony both move
        const auto o = run (dropped (knobs (0.0f, 13, alg == 0), 7), 1.0, sine);
        const double root = level (o, from, to, 220.0 * up (-2)), fifth = level (o, from, to, 220.0 * up (5)), old = level (o, from, to, 220.0) + level (o, from, to, 220.0 * up (7));
        check (root > 0.24 && fifth > 0.2 && old < 0.02, juce::String (alg == 0 ? "Classic" : "Chords") + " Harmony + Down 2: guitar " + juce::String (root, 2) + ", harmony "
                                                             + juce::String (fifth, 2) + ", left at the old pitch " + juce::String (old, 3));
    }

    {
        // both halves off = the input, bit for bit; Drop Tune's selector does nothing while it's off
        auto off = knobs (0.8f, 1);
        off[W::whammyOnK] = 0.0f;
        const auto a = run (off, 0.5, sine);
        bool same = true;
        for (int i = 0; i < (int) a.size(); ++i)
            same = same && juce::exactlyEqual (a[(size_t) i], (float) sine (i));
        check (same, "both sides off passes the guitar untouched");

        // MOMENTARY turns it over: on while off, off while on
        auto held = knobs (0.0f, 1), on = dropped (held, 7), both = on;
        held[W::dropK] = on[W::dropK];
        held[W::momentaryK] = both[W::momentaryK] = 1.0f;
        const double low = 220.0 * up (-2);
        const auto a1 = run (held, 1.0, sine), a2 = run (both, 1.0, sine);
        check (level (a1, from, to, low) > 0.27 && level (a1, from, to, 220.0) < 0.01, "MOMENTARY held with Drop Tune off: re-tuned");
        check (level (a2, from, to, low) < 0.01 && level (a2, from, to, 220.0) > 0.27, "MOMENTARY held with Drop Tune on: normal tuning");
    }

    {
        // hammering on and pulling off with MOMENTARY: the new pitch is there within 60 ms and nothing clicks
        auto rest = knobs (0.0f, 1);
        rest[W::whammyOnK] = 0.0f;
        rest[W::dropK] = pe::rotaryValue (10, numDrops); // Up 2
        auto held = rest;
        held[W::momentaryK] = 1.0f;
        for (bool press : { true, false })
        {
            const auto o = press ? change (rest, held, 1.0, sine) : change (held, rest, 1.0, sine);
            const double want = press ? 220.0 * up (2) : 220.0, old = press ? 220.0 : 220.0 * up (2);
            const double early = level (o, 24000 + 2880, 24000 + 2880 + 9600, want), left = level (o, 24000 + 2880, 24000 + 2880 + 9600, old);
            // the steepest a 0.3 V sine at the higher pitch gets from one sample to the next, both voices at once
            const double steepest = 0.3 * tau * 220.0 * up (2) / 48000.0;
            double jump = 0.0;
            for (int i = 23900; i < 30000; ++i)
                jump = juce::jmax (jump, std::abs ((double) o[(size_t) i] - o[(size_t) i - 1]));
            check (early > 0.27 && left < 0.02 && jump < 1.5 * steepest, juce::String (press ? "press" : "release") + ": new pitch " + juce::String (early, 2) + ", old " + juce::String (left, 3)
                                                                            + ", biggest step " + juce::String (jump / steepest, 2) + "x a sine's own");
        }
    }

    {
        // no added delay when Chords and Drop Tune run together
        auto click = [] (int i) { return i >= 24000 && i < 26400 ? 0.5 * std::sin (tau * 220.0 * i / 48000.0) : 0.0; };
        auto onset = [] (const std::vector<float>& o)
        {
            for (int i = 24000; i < (int) o.size(); ++i)
                if (std::abs (o[(size_t) i]) > 0.1f)
                    return (i - 24000) / 48.0;
            return 1.0e9;
        };
        const double alone = onset (run (dropped (knobs (0.0f, 1), 7, false), 1.0, click)), chords = onset (run (dropped (knobs (1.0f, 1, false), 7), 1.0, click)),
                     classic = onset (run (dropped (knobs (1.0f, 1), 7), 1.0, click));
        check (alone < 50.0 && chords < 50.0 && classic < 65.0, "delay: Drop Tune alone " + juce::String (alone, 1) + " ms, with Chords " + juce::String (chords, 1) + " ms, with Classic " + juce::String (classic, 1) + " ms");
    }

    {
        // everything moving at once at 44.1 and 96 kHz: finite and bounded
        bool ok = true;
        for (double fsx : { 44100.0, 96000.0 })
            for (int m = 0; m < 3; ++m)
            {
                juce::Random rng (m + 40);
                W p;
                p.prepare (fsx, 512, 2);
                juce::AudioBuffer<float> b (2, 512);
                auto k = knobs (0.0f, 0, m != 1, m != 2);
                for (int blk = 0; blk < (int) (3.0 * fsx / 512); ++blk)
                {
                    for (int i = 0; i < 512; ++i)
                    {
                        const float x = (float) (tone (blk * 512 + i, 98.0, 0.4, fsx) + 0.05 * (rng.nextFloat() - 0.5));
                        b.setSample (0, i, x), b.setSample (1, i, -x);
                    }
                    if (blk % 9 == 0)
                    {
                        k[W::selectorK] = pe::rotaryValue (rng.nextInt (numSettings), numSettings);
                        k[W::dropK] = pe::rotaryValue (rng.nextInt (numDrops), numDrops);
                        for (int s : { W::dropOnK, W::momentaryK, W::whammyOnK })
                            k[(size_t) s] = rng.nextInt (3) > 0 ? 1.0f : 0.0f;
                        if (m != 2)
                            k[W::classicK] = rng.nextBool() ? 1.0f : 0.0f;
                    }
                    k[W::treadleK] = (float) (0.5 + 0.5 * std::sin (blk * 0.05));
                    juce::dsp::AudioBlock<float> ab (b);
                    p.process (ab, k);
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < 512; ++i)
                            if (! std::isfinite (b.getSample (c, i)) || std::abs (b.getSample (c, i)) > 8.0f)
                                ok = false;
                }
            }
        check (ok, "random settings and switching stay finite and bounded");
    }

    {
        // processor time, all halves of it: a second of stereo at 48 kHz
        auto cost = [] (const Knobs& k)
        {
            double best = 1.0e9;
            for (int go = 0; go < 3; ++go)
            {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                run (k, 1.0, [] (int i) { return tone (i, 110.0); });
                best = juce::jmin (best, juce::Time::getMillisecondCounterHiRes() - start);
            }
            return best / 10.0;
        };
        const double off = cost (knobs (1.0f, 1, false)), on = cost (dropped (knobs (1.0f, 1), 7)), most = cost (dropped (knobs (1.0f, 1, false), 7));
        std::cout << "    processor: Drop Tune off " << juce::String (off, 1) << "%, on " << juce::String (on, 1) << "%, on with Chords " << juce::String (most, 1) << "%\n";
        check (most < 15.0, "Drop Tune stays light (CPU " + juce::String (most, 1) + "% with Chords)");
    }

    {
        // a board saved with the Whammy as it was before (five controls, the slot's spare ones half way up)
        const int type = pe::findPedalType ("digitechwhammy");
        PedalProcessor p, q;
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        p.addPedal (type);
        const int slot = p.getChain()[0];
        auto param = [slot] (PedalProcessor& proc, int k) { return proc.apvts.getRawParameterValue (PedalProcessor::knobParamId (slot, k))->load(); };
        auto put = [slot] (PedalProcessor& proc, int k, float v) { auto* a = proc.apvts.getParameter (PedalProcessor::knobParamId (slot, k)); a->setValueNotifyingHost (a->convertTo0to1 (v)); };
        put (p, W::treadleK, 0.25f);
        put (p, W::selectorK, pe::rotaryValue (13, numSettings));
        put (p, W::classicK, 0.0f);
        for (int k = W::dropK; k <= W::whammyOnK; ++k)
            put (p, k, 0.5f);
        auto xml = p.createStateXml();
        auto* saved = xml->getChildByName ("Chain")->getFirstChildElement();
        saved->removeAttribute ("controls");
        saved->removeAttribute ("k6_positions");
        q.applyStateXml (*xml);
        check (param (q, W::dropOnK) < 0.5f && param (q, W::momentaryK) < 0.5f && param (q, W::whammyOnK) > 0.5f && pe::rotaryIndex (param (q, W::dropK), numDrops) == 8,
               "an older board's Whammy loads with Drop Tune off and the Whammy side on");
        check (std::abs (param (q, W::treadleK) - 0.25f) < 0.001f && pe::rotaryIndex (param (q, W::selectorK), numSettings) == 13 && param (q, W::classicK) < 0.5f, "and its own controls as they were");

        // and a new one comes back as saved
        put (p, W::dropK, pe::rotaryValue (17, numDrops));
        put (p, W::dropOnK, 1.0f);
        put (p, W::momentaryK, 0.0f);
        put (p, W::whammyOnK, 0.0f);
        q.applyStateXml (*p.createStateXml());
        check (param (q, W::dropOnK) > 0.5f && param (q, W::whammyOnK) < 0.5f && pe::rotaryIndex (param (q, W::dropK), numDrops) == 17, "a board with Drop Tune comes back as saved");
    }
}
