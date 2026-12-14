// Tests for the DigiTech Whammy II / V (behavioural model from the V manual and Whammy II reviews).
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
    return k;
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
