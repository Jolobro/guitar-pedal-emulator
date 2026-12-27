// Tests for the Chase Bliss Lost + Found (behavioural model from its manual).
// Included by EngineTests.cpp after its helpers (check). Run with `PedalTests --lostfound`.

#include "../Source/Pedals/ChaseBlissLostFound.h"

namespace lftest
{
using Knobs = pe::KnobValues;
using LF = pe::ChaseBlissLostFound;
constexpr double fs = 48000.0;
constexpr double twoPi = 2.0 * juce::MathConstants<double>::pi;
using Signal = std::function<double (long long)>;

struct Runner
{
    LF pedal;
    long long t = 0;
    std::vector<float> right; // the second channel of the last run
    double tempo = 120.0;
    explicit Runner (double rate = fs) : sampleRate (rate) { pedal.prepare (rate, 512, 2); }
    double sampleRate;

    std::vector<float> run (const Knobs& k, double seconds, const Signal& input)
    {
        const int n = (int) (seconds * sampleRate);
        juce::AudioBuffer<float> buf (2, n);
        for (int i = 0; i < n; ++i)
            buf.setSample (0, i, (float) input (t + i)), buf.setSample (1, i, (float) input (t + i));
        for (int pos = 0; pos < n; pos += 512)
        {
            juce::dsp::AudioBlock<float> blk (buf);
            pedal.setTempo (tempo);
            pedal.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
        }
        t += n;
        right.assign (buf.getReadPointer (1), buf.getReadPointer (1) + n);
        return std::vector<float> (buf.getReadPointer (0), buf.getReadPointer (0) + n);
    }
};

inline Signal sine (double hz, double amp = 0.25) { return [=] (long long i) { return amp * std::sin (twoPi * hz * (double) i / fs); }; }
inline Signal silence() { return [] (long long) { return 0.0; }; }
/** A tone burst starting at `at` seconds. */
inline Signal burst (double hz, double at, double length, double amp = 0.3)
{
    return [=] (long long i)
    {
        const double s = (double) i / fs - at;
        return s < 0.0 || s > length ? 0.0 : amp * std::sin (twoPi * hz * s) * std::sin (juce::MathConstants<double>::pi * s / length);
    };
}
/** Plucked strings: every `every` seconds the whole chord is struck again. */
inline Signal strum (std::vector<double> notes, double every = 1.5, double amp = 0.16)
{
    return [=] (long long i)
    {
        const double s = std::fmod ((double) i / fs, every);
        double y = 0.0;
        for (auto f : notes)
            for (int h = 1; h <= 8; ++h)
                y += amp / h * std::exp (-s * (0.8 + 0.7 * h)) * std::sin (twoPi * f * h * s + 0.7 * h);
        return y * juce::jmin (1.0, s / 0.002);
    };
}

inline double rms (const std::vector<float>& v, double from = 0.0, double to = -1.0)
{
    const auto a = (size_t) (from * fs), b = to < 0.0 ? v.size() : juce::jmin (v.size(), (size_t) (to * fs));
    double s = 0.0;
    for (size_t i = a; i < b; ++i)
        s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, b - a));
}
inline double dB (double x) { return 20.0 * std::log10 (x + 1.0e-12); }

inline double level (const std::vector<float>& v, double hz, double from = 0.0, double to = -1.0)
{
    const auto a = (size_t) (from * fs), b = to < 0.0 ? v.size() : juce::jmin (v.size(), (size_t) (to * fs));
    const double n = (double) (b - a);
    double re = 0.0, im = 0.0;
    for (size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (twoPi * (double) (i - a) / n);
        re += w * v[i] * std::cos (twoPi * hz * (double) i / fs);
        im += w * v[i] * std::sin (twoPi * hz * (double) i / fs);
    }
    return 4.0 * std::sqrt (re * re + im * im) / n;
}
inline double peakHz (const std::vector<float>& v, double lo, double hi, double from = 0.0, double to = -1.0)
{
    double best = 0.0, bestHz = 0.0;
    for (double f = lo; f <= hi; f += 1.0)
        if (const auto m = level (v, f, from, to); m > best)
            best = m, bestHz = f;
    return bestHz;
}
inline double peak (const std::vector<float>& v)
{
    double p = 0.0;
    for (auto x : v)
        p = std::isfinite (x) ? juce::jmax (p, (double) std::abs (x)) : 1.0e9;
    return p;
}
/** Times (seconds) where the level jumps up: the start of each repeat. */
inline std::vector<double> onsets (const std::vector<float>& v, double threshold)
{
    std::vector<double> out;
    const int hop = 240;
    double last = -1.0;
    bool above = false;
    for (size_t i = 0; i + hop < v.size(); i += hop)
    {
        double m = 0.0;
        for (int j = 0; j < hop; ++j)
            m = juce::jmax (m, (double) std::abs (v[i + (size_t) j]));
        const double at = (double) i / fs;
        if (m > threshold && ! above && at - last > 0.02)
            out.push_back (at), last = at;
        above = m > threshold * (above ? 0.5 : 1.0);
    }
    return out;
}

/** Only the left channel on, set to one of the twelve effects, wet only. The right half's effects
    come in through L SWAP, which is how the pedal does it. */
inline Knobs solo (int fx, double time, double amount, double alt = 0.5, bool hold = false)
{
    Knobs k {};
    const auto info = LF::makeInfo();
    for (size_t i = 0; i < info.knobs.size(); ++i)
        k[i] = info.knobs[i].defaultValue;
    const bool b = fx % 2 == 1;
    k[LF::timeL] = (float) time;
    k[LF::modifyL] = (float) (b ? 0.52 + 0.48 * amount : 0.48 - 0.48 * amount);
    k[LF::altL] = (float) alt;
    k[LF::modeL] = 0.5f * (float) ((fx % 6) / 2);
    k[LF::swapK] = fx >= 6 ? 0.5f : 0.0f;
    k[LF::switchL] = hold ? 1.0f : 0.5f;
    k[LF::switchR] = 0.0f;
    k[LF::mixK] = 1.0f;
    return k;
}

static const char* names[] = { "1A Slow-verb", "1B Useful Ambience", "2A Orchestral Swell", "2B Pitch Repeater", "3A Pinging Phaser", "3B Spectral Modulator",
                               "4A Tape Echo", "4B Grain Tumbler", "5A Impulse Synthesizer", "5B Sympathetic Resonator", "6A Ensemble Expander", "6B Gen Lite" };
} // namespace lftest

static void lostFoundTests()
{
    using namespace lftest;
    using namespace pe::lostfound;
    auto num = [] (double v, int places = 1) { return juce::String (v, places); };
    std::cout << "Chase Bliss Lost + Found\n";

    // --- the panel's maths
    check (pitchIndex (modifyAmount (0.278f)) == 1, "MODIFY at 10:00 is unison on Orchestral Swell");
    check (pitchIndex (1.0) == 4 && pitchIndex (0.05) == 0 && pitchSemis[4] > 11.9 && pitchSemis[0] < -11.9, "pitch runs from -oct at noon to +oct at the end");
    check (poleCount (0.0) == 2 && poleCount (1.0) == 64 && repeatCount (0.0) == 2 && repeatCount (1.0) == 16 && voiceCount (0.0) == 2 && voiceCount (1.0) == 6,
           "2..64 poles, 2..16 repeats, 2..6 voices");
    check (std::abs (syncSeconds (0.47, 0.5, 4.0) - 0.5) < 1e-9 && syncSeconds (9.0, 0.5, 4.0) <= 4.0, "SYNC picks the nearest subdivision that fits");
    bool mapped = true;
    for (int f = 0; f < numFx; ++f)
        mapped = mapped && LF::effectFor (false, solo (f, 0.5, 0.5)) == f;
    check (mapped, "all twelve effects reachable from one channel (toggle, MODIFY side, L SWAP)");
    {
        auto k = solo (slowVerb, 0.5, 0.5);
        k[LF::modeR] = 1.0f; k[LF::modifyR] = 0.9f; k[LF::swapK] = 1.0f;
        check (LF::effectFor (true, k) == spectral && LF::effectFor (false, k) == slowVerb, "R SWAP gives the right channel the left bank");
    }

    const Signal guitar = strum ({ 110.0, 164.81, 220.0, 277.18 });
    std::vector<float> dry;
    for (long long i = 0; i < (long long) (4.5 * fs); ++i)
        dry.push_back ((float) guitar (i));

    // --- off and noon leave the signal alone
    {
        auto k = solo (slowVerb, 0.5, 0.5);
        k[LF::switchL] = 0.0f;
        Runner r;
        const auto y = r.run (k, 1.0, guitar);
        double diff = 0.0;
        for (size_t i = 0; i < y.size(); ++i)
            diff = juce::jmax (diff, (double) std::abs (y[i] - dry[i]));
        check (diff < 1e-6, "both channels off: the dry signal exactly");
        k = solo (slowVerb, 0.5, 0.5);
        k[LF::modifyL] = 0.5f;
        Runner r2;
        const auto z = r2.run (k, 1.0, guitar);
        diff = 0.0;
        for (size_t i = 0; i < z.size(); ++i)
            diff = juce::jmax (diff, (double) std::abs (z[i] - dry[i]));
        check (diff < 1e-6, "MODIFY at noon: no effect");
    }

    // --- levels
    for (int f = 0; f < numFx; ++f)
    {
        Runner r;
        const auto y = r.run (solo (f, 0.4, 0.5), 4.5, guitar);
        const double d = dB (rms (y, 1.5) / rms (dry, 1.5));
        check (d > -7.0 && d < 5.0, juce::String (names[f]) + ": about unity (" + num (d) + " dB, peak " + num (peak (y), 2) + ")");
    }

    // --- every extreme stays finite and bounded, loud input, with the switch held and let go
    for (int f = 0; f < numFx; ++f)
    {
        double worst = 0.0;
        Runner r;
        const Signal loud = strum ({ 82.41, 123.47, 164.81, 329.63 }, 0.4, 0.6);
        for (double t : { 0.0, 1.0 })
            for (double a : { 0.0, 1.0 })
                for (double alt : { 0.0, 1.0 })
                    for (bool hold : { false, true })
                        worst = juce::jmax (worst, peak (r.run (solo (f, t, a, alt, hold), 0.8, loud)));
        check (worst < 8.0, juce::String (names[f]) + ": bounded at every extreme (peak " + num (worst, 2) + ")");
    }

    // --- 1 Reverb
    {
        Runner r;
        const auto k = solo (ambience, 0.5, 0.95), quick = solo (ambience, 0.5, 0.1);
        const auto y = r.run (k, 4.0, burst (330.0, 0.0, 0.1));
        Runner r2;
        const auto z = r2.run (quick, 4.0, burst (330.0, 0.0, 0.1));
        check (rms (y, 2.5, 3.5) > 20.0 * rms (z, 2.5, 3.5), "DECAY lengthens the reverb (" + num (dB (rms (y, 2.5, 3.5))) + " vs " + num (dB (rms (z, 2.5, 3.5))) + " dB)");
        r2.run (quick, 0.5, sine (330.0));
        auto h = quick;
        h[LF::switchL] = 1.0f;
        const auto pad = r2.run (h, 12.0, silence());
        const double drop = dB (rms (pad, 10.0, 12.0) / rms (pad, 0.5, 2.5));
        check (std::abs (drop) < 1.5, "FREEZE holds the trails (" + num (drop, 2) + " dB over 10 s)");
        Runner r3;
        const auto s = r3.run (solo (slowVerb, 0.7, 0.2), 4.0, burst (330.0, 0.0, 0.08));
        check (rms (s, 0.5, 1.0) > 1.5 * rms (s, 0.0, 0.2), "Slow-verb swells in (" + num (dB (rms (s, 0.0, 0.2))) + " then " + num (dB (rms (s, 0.5, 1.0))) + " dB)");
    }

    // --- 2 Pitch
    for (auto [amount, hz] : { std::pair { 0.2, 110.0 }, std::pair { 0.4, 220.0 }, std::pair { 0.6, 293.7 }, std::pair { 0.8, 329.6 }, std::pair { 1.0, 440.0 } })
    {
        Runner r;
        const auto y = r.run (solo (swell, 0.3, amount, 0.0), 4.0, sine (220.0));
        Runner r2;
        const auto z = r2.run (solo (repeater, 0.1, amount, 0.0), 4.0, sine (220.0));
        const double a = peakHz (y, 80.0, 500.0, 2.0), b = peakHz (z, 80.0, 500.0, 2.0);
        check (std::abs (a - hz) < 3.0 && std::abs (b - hz) < 3.0, "pitch step at " + num (amount) + ": swell " + num (a) + " Hz, repeater " + num (b) + " Hz (wanted " + num (hz) + ")");
    }
    {
        Runner r;
        const auto y = r.run (solo (swell, 0.8, 0.4, 0.0), 4.0, burst (330.0, 0.0, 0.1));
        const double len = swellSeconds (0.8);
        check (rms (y, 0.7 * len, len) > 2.0 * rms (y, 0.0, 0.3 * len), "Orchestral Swell fades in over the swell time (" + num (len, 2) + " s)");
        for (int n : { 2, 5, 16 })
        {
            const double alt = (n - 2) / 14.0, gap = repeatSeconds (0.9, n);
            Runner q;
            const auto z = q.run (solo (repeater, 0.9, 0.4, alt), 4.0, burst (660.0, 0.0, 0.03));
            const auto hits = onsets (z, 0.25 * peak (z));
            check ((int) hits.size() == n && std::abs (hits[1] - hits[0] - gap) < 0.012, "Pitch Repeater: " + juce::String (n) + " repeats, " + num (1000.0 * gap, 0) + " ms apart (got " + juce::String ((int) hits.size()) + ")");
        }
        auto k = solo (repeater, 0.5, 0.4, 0.2);
        Runner q;
        q.run (k, 1.0, sine (330.0));
        k[LF::switchL] = 1.0f;
        const auto held = q.run (k, 4.0, silence());
        check (rms (held, 3.0) > 0.5 * rms (held, 0.2, 1.0), "Pitch Repeater FREEZE keeps looping");
    }

    // --- 3 Warp
    {
        auto spectrumSwing = [] (int poles, double alt)
        {
            // paused straight away: the spread between the loudest and quietest frequencies
            Runner r;
            Rng rng;
            rng.seed (5);
            const auto y = r.run (solo (phaser, 0.0, std::log (poles / 2.0) / std::log (32.0), alt, true), 3.0, [&] (long long) { return 0.2 * rng.bipolar(); });
            int crossings = 0;
            double last = 0.0;
            std::vector<double> mags;
            for (double f = 60.0; f < 9000.0; f *= 1.03)
            {
                double p = 0.0;
                for (double o = -6.0; o <= 6.0; o += 2.0)
                    p += level (y, f * (1.0 + o * 0.0008), 1.0, 3.0);
                mags.push_back (p);
            }
            double mean = 0.0;
            for (auto m : mags) mean += m / (double) mags.size();
            for (auto m : mags)
            {
                const double s = m > 1.1 * mean ? 1.0 : (m < 0.6 * mean ? -1.0 : last);
                if (s * last < -0.5) ++crossings;
                last = s;
            }
            return crossings;
        };
        const int few = spectrumSwing (4, 0.2), many = spectrumSwing (32, 0.2);
        check (many > few + 2, "more POLES, more notches (" + juce::String (few) + " vs " + juce::String (many) + " swings)");

        auto wander = [] (int fx, bool hold)
        {
            Runner r;
            auto k = solo (fx, 0.7, 0.6, 0.3);
            r.run (k, 1.0, sine (500.0));
            k[LF::switchL] = hold ? 1.0f : 0.5f;
            const auto y = r.run (k, 3.0, sine (500.0));
            double lo = 1.0e9, hi = 0.0;
            for (double t = 0.5; t < 2.9; t += 0.05)
            {
                const double v = rms (y, t, t + 0.05);
                lo = juce::jmin (lo, v);
                hi = juce::jmax (hi, v);
            }
            return dB (hi / lo);
        };
        for (int f : { (int) phaser, (int) spectral })
            check (wander (f, false) > 3.0 && wander (f, true) < 0.5, juce::String (names[f]) + ": moves, and PAUSE stops it (" + num (wander (f, false)) + " / " + num (wander (f, true), 2) + " dB)");

        Runner a, b;
        const auto clean = a.run (solo (spectral, 0.0, 0.05, 0.0, true), 2.0, sine (400.0)), dirty = b.run (solo (spectral, 0.0, 0.05, 1.0, true), 2.0, sine (400.0));
        check (level (dirty, 1200.0, 1.0) / level (dirty, 400.0, 1.0) > 2.0 * level (clean, 1200.0, 1.0) / level (clean, 400.0, 1.0), "Spectral Modulator RESONANCE adds band distortion");
    }

    // --- 4 Delay
    {
        check (std::abs (echoSeconds (1.0) - 4.0) < 1e-9, "Tape Echo reaches 4 seconds");
        Runner r;
        const double t = echoSeconds (0.5);
        const auto y = r.run (solo (tapeEcho, 0.5, 0.6, 0.0), 3.0, burst (500.0, 0.0, 0.05));
        const auto hits = onsets (y, 0.02);
        check (hits.size() >= 4 && std::abs (hits[0] - t) < 0.012 && std::abs (hits[1] - 2.0 * t) < 0.02, "Tape Echo repeats every " + num (1000.0 * t, 0) + " ms (first at " + num (hits.empty() ? 0.0 : 1000.0 * hits[0], 0) + ")");
        auto k = solo (tapeEcho, 0.5, 0.3, 0.5);
        Runner q;
        q.run (k, 2.0, guitar);
        k[LF::switchL] = 1.0f;
        const auto held = q.run (k, 20.0, silence());
        check (std::abs (dB (rms (held, 18.0, 20.0) / rms (held, 1.0, 3.0))) < 1.5, "Tape Echo INFINITE loops without wearing out (" + num (dB (rms (held, 18.0, 20.0) / rms (held, 1.0, 3.0)), 2) + " dB)");

        auto s = solo (tapeEcho, 0.5, 0.0, 0.0);
        s[LF::syncK] = 1.0f;
        Runner u;
        u.tempo = 90.0;
        const auto z = u.run (s, 2.0, burst (500.0, 0.0, 0.05));
        const auto first = onsets (z, 0.05);
        const double want = syncSeconds (t, 60.0 / 90.0, 4.0);
        check (! first.empty() && std::abs (first[0] - want) < 0.012, "SYNC locks the echo to the tempo (" + num (1000.0 * want, 0) + " ms at 90 BPM, not " + num (1000.0 * t, 0) + ")");

        auto g = solo (grainTumbler, 0.4, 0.3, 0.5);
        Runner v;
        v.run (g, 3.0, guitar);
        g[LF::switchL] = 1.0f;
        const auto cloud = v.run (g, 10.0, silence());
        check (rms (cloud, 8.0) > 0.01 && std::abs (dB (rms (cloud, 7.0, 10.0) / rms (cloud, 0.5, 3.5))) < 2.0, "Grain Tumbler INFINITE keeps the pattern (" + num (dB (rms (cloud, 7.0, 10.0) / rms (cloud, 0.5, 3.5)), 2) + " dB)");
        // the pattern is eight half-grains long
        const int period = (int) std::round (8 * 0.5 * grainSeconds (0.4) * fs);
        double same = 0.0, all = 0.0;
        for (int i = (int) (2.0 * fs); i < (int) (4.0 * fs); ++i)
        {
            same += std::pow ((double) cloud[(size_t) i] - cloud[(size_t) (i + period)], 2.0);
            all += std::pow ((double) cloud[(size_t) i], 2.0);
        }
        check (same < 0.6 * all, "...and it's a repeating rhythm (residual " + num (same / all, 2) + ")");
    }

    // --- 5 Synth
    {
        Runner r;
        const auto y = r.run (solo (synth, 0.2, 0.4, 0.2), 3.0, strum ({ 220.0 }, 3.0));
        const double f = peakHz (y, 50.0, 260.0, 1.0, 2.5);
        check (std::abs (f - 110.0) < 1.5, "Impulse Synthesizer plays an octave down (" + num (f) + " Hz from 220)");
        for (auto chord : { std::vector<double> { 110.0, 164.81, 277.18 }, std::vector<double> { 146.83, 220.0, 293.66, 369.99 }, std::vector<double> { 82.41, 196.0, 329.63 } })
        {
            Runner q;
            auto k = solo (synth, 0.0, 0.3, 0.0);
            q.run (k, 1.0, strum (chord, 3.0));
            juce::String got;
            int gates = 0, right = 0;
            for (const auto& v : q.pedal.getFx (0, 0).getVoices().v)
                if (v.gate)
                {
                    ++gates;
                    got << v.midi << " ";
                    for (auto h : chord)
                        right += juce::roundToInt (69.0 + 12.0 * std::log2 (h / 440.0)) == v.midi ? 1 : 0;
                }
            check (right == gates && right >= (int) chord.size() - 1, "chord tracked: " + juce::String (right) + " of " + juce::String ((int) chord.size()) + " notes, " + juce::String (gates - right) + " wrong (" + got.trim() + ")");
        }
        auto k = solo (synth, 0.2, 0.4, 0.2, true);
        const auto held = r.run (k, 10.0, silence());
        check (std::abs (dB (rms (held, 8.0) / rms (held, 0.5, 2.5))) < 1.0 && rms (held, 8.0) > 0.01, "Synth INFINITE holds the pad");
        k[LF::switchL] = 0.5f;
        check (rms (r.run (k, 6.0, silence()), 5.0) < 1e-3, "...and lets go into silence");

        for (auto [alt, want] : { std::pair { 0.0, 110.0 }, std::pair { 0.5, 220.0 }, std::pair { 1.0, 440.0 } })
        {
            Runner q;
            const auto z = q.run (solo (resonator, 0.1, 0.8, alt), 3.0, strum ({ 220.0 }, 3.0));
            double out = 0.0;
            for (const auto& v : q.pedal.getFx (0, 0).getVoices().v)
                if (v.gate)
                    out = v.midi;
            // the pipe's own ring: gone quiet at the input, what's left is its fundamental and harmonics
            const auto tail = q.run (solo (resonator, 0.1, 0.8, alt), 2.0, silence());
            const double a = level (tail, want, 0.5), b = level (tail, want * 1.06, 0.5);
            check (out == 57.0 && a > 10.0 * b, "Resonator octave " + num (want / 220.0, 2) + "x rings at " + num (want) + " Hz (" + num (dB (a / b)) + " dB over a semitone off)");
            juce::ignoreUnused (z);
        }
        auto p = solo (resonator, 0.1, 0.8, 0.5);
        Runner q;
        q.run (p, 1.5, strum ({ 220.0 }, 3.0));
        p[LF::switchL] = 1.0f;
        const auto z = q.run (p, 2.0, sine (311.13, 0.2));
        bool locked = true;
        for (const auto& v : q.pedal.getFx (0, 0).getVoices().v)
            locked = locked && (! v.gate || v.midi == 57);
        check (locked && peak (z) < 2.0, "PITCH FREEZE keeps the pipes where they were");
    }

    // --- 6 Bend
    {
        auto deviation = [] (int fx, double amount, bool hold)
        {
            Runner r;
            auto k = solo (fx, 0.6, amount, 0.0);
            r.run (k, 0.5, sine (1000.0));
            k[LF::switchL] = hold ? 1.0f : 0.5f;
            const auto y = r.run (k, 3.0, sine (1000.0));
            return 1.0 - level (y, 1000.0, 0.5) / (std::sqrt (2.0) * rms (y, 0.5));
        };
        check (deviation (ensemble, 0.8, false) > 0.05 && deviation (ensemble, 0.0, false) < 0.02, "Ensemble DEPTH modulates");
        check (deviation (ensemble, 0.8, true) > 0.02, "Ensemble RANDOM still moves");
        check (deviation (genLite, 0.9, false) > 0.02, "Gen Lite DEPTH warbles");

        auto k = solo (genLite, 0.8, 0.1, 0.0);
        Runner r;
        r.run (k, 1.0, sine (440.0));
        k[LF::switchL] = 1.0f;
        const auto stop = r.run (k, 2.0, sine (440.0));
        k[LF::switchL] = 0.5f;
        const auto back = r.run (k, 2.0, sine (440.0));
        check (rms (stop, 1.5) < 0.003 && std::abs (peakHz (back, 300.0, 500.0, 1.0) - 440.0) < 3.0 && rms (back, 1.0) > 0.08, "TAPE STOP runs down to silence and comes back up to pitch");
        Runner q;
        const auto wrinkled = q.run (solo (genLite, 0.3, 0.1, 1.0), 6.0, sine (440.0));
        double lo = 1.0, hi = 0.0;
        for (double t = 0.5; t < 5.9; t += 0.01)
            lo = juce::jmin (lo, rms (wrinkled, t, t + 0.01)), hi = juce::jmax (hi, rms (wrinkled, t, t + 0.01));
        check (hi > 1.6 * lo, "CRINKLES put dips in the level (" + num (dB (hi / lo)) + " dB)");
    }

    // --- routing, BLEND, SPILL, GLUE, EQ, SPREAD
    {
        // an echo and a sub-octave repeater: series order changes which one the other hears
        auto k = solo (repeater, 0.0, 0.2, 0.0);
        k[LF::modeR] = 0.0f; k[LF::modifyR] = 0.48f; k[LF::timeR] = 0.6f; k[LF::switchR] = 0.5f; k[LF::altR] = 0.0f; // Tape Echo, one repeat
        k[LF::blendK] = 1.0f;
        const double echo = echoSeconds (0.6);
        auto run = [&] (float routing, float blend, float spill, float mix)
        {
            auto q = k;
            q[LF::routingK] = routing; q[LF::blendK] = blend; q[LF::spillK] = spill; q[LF::mixK] = mix;
            Runner r;
            return r.run (q, 2.0, burst (600.0, 0.0, 0.15));
        };
        const auto lr = run (0.0f, 1.0f, 0.0f, 1.0f), par = run (0.5f, 0.5f, 0.0f, 1.0f), rl = run (1.0f, 1.0f, 0.0f, 1.0f);
        check (rms (lr, 0.0, echo - 0.05) < 0.02 * rms (lr, echo, echo + 0.25) && level (lr, 300.0, echo, echo + 0.25) > 5.0 * level (lr, 600.0, echo, echo + 0.25),
               "L > R: the echo repeats the pitch-shifted note");
        check (level (par, 300.0, 0.0, 0.25) > 4.0 * level (par, 600.0, 0.0, 0.25) && level (par, 600.0, echo, echo + 0.2) > 0.02, "L + R: shifter and echo side by side (" + num (level (par, 300.0, 0.0, 0.25), 3) + ", " + num (level (par, 600.0, echo, echo + 0.2), 3) + ")");
        check (rms (rl, 0.0, echo - 0.05) < 0.02 * rms (rl, echo, echo + 0.25), "L < R: the shifter hears only the echo");
        const auto noSpill = run (1.0f, 1.0f, 0.0f, 0.5f), spill = run (1.0f, 1.0f, 1.0f, 0.5f);
        check (level (noSpill, 600.0, 0.0, 0.2) > 5.0 * level (noSpill, 300.0, 0.0, 0.2) && level (spill, 300.0, 0.0, 0.2) > 3.0 * level (spill, 600.0, 0.0, 0.2),
               "SPILL puts the dry signal through the second effect");

        auto g = solo (slowVerb, 0.5, 0.5);
        g[LF::modifyL] = 0.5f; // no effect: GLUE on its own
        auto range = [&] (float glue)
        {
            auto q = g;
            q[LF::glueK] = glue;
            Runner r;
            r.run (q, 0.5, sine (300.0, 0.03));
            const double quiet = rms (r.run (q, 1.0, sine (300.0, 0.03)), 0.5), loud = rms (r.run (q, 1.0, sine (300.0, 0.5)), 0.5);
            return dB (loud / quiet);
        };
        check (range (0.0f) > 24.0 && range (0.5f) < 14.0, "GLUE compresses (24.4 dB of range becomes " + num (range (0.5f)) + ")");
        auto thd = [&] (float glue)
        {
            auto q = g;
            q[LF::glueK] = glue;
            Runner r;
            const auto y = r.run (q, 1.5, sine (300.0, 0.3));
            return level (y, 900.0, 0.5) / level (y, 300.0, 0.5);
        };
        check (thd (1.0f) > 0.08 && thd (0.35f) < 0.02, "...and overloads past halfway (3rd harmonic " + num (100.0 * thd (1.0f)) + "% at full)");

        auto tone = [&] (float eq, double hz)
        {
            auto q = g;
            q[LF::eqL] = eq;
            Runner r;
            return dB (rms (r.run (q, 1.0, sine (hz)), 0.5) / (0.25 / std::sqrt (2.0)));
        };
        check (tone (0.1f, 5000.0) < -12.0 && tone (0.1f, 100.0) > -3.0 && tone (0.9f, 100.0) < -12.0 && tone (0.9f, 8000.0) > -3.0 && std::abs (tone (0.5f, 5000.0)) < 0.01,
               "EQ: left darker, right thinner, noon flat");

        bool sameWhenOff = true, differs = true;
        for (int f = 0; f < numFx; ++f)
        {
            auto q = solo (f, 0.5, 0.6);
            Runner a;
            const auto l = a.run (q, 2.5, guitar);
            for (size_t i = 0; i < l.size(); ++i)
                sameWhenOff = sameWhenOff && std::abs (l[i] - a.right[i]) < 1e-6f;
            q[LF::spreadK] = 1.0f / 3.0f;
            Runner b;
            const auto m = b.run (q, 2.5, guitar);
            double d = 0.0, all = 0.0;
            for (size_t i = (size_t) fs; i < m.size(); ++i)
                d += std::pow ((double) m[i] - b.right[i], 2.0), all += std::pow ((double) m[i], 2.0);
            if (d < 0.01 * all)
            {
                differs = false;
                std::cout << "    no spread on " << names[f] << "\n";
            }
        }
        check (sameWhenOff, "SPREAD off: left and right are identical on a mono signal");
        check (differs, "SPREAD on: every effect has its own stereo image");
    }

    // --- switching effects and routing on the fly doesn't click
    {
        Runner r;
        auto k = solo (slowVerb, 0.5, 0.5);
        double worst = 0.0;
        float last = 0.0f;
        for (int step = 0; step < 24; ++step)
        {
            auto q = solo (step % numFx, 0.3, 0.6, 0.2);
            q[LF::switchR] = step % 3 == 0 ? 0.5f : 0.0f;
            q[LF::routingK] = 0.5f * (float) (step % 3);
            const auto y = r.run (q, 0.3, sine (150.0, 0.2));
            for (auto v : y)
                worst = juce::jmax (worst, (double) std::abs (v - last)), last = v;
        }
        juce::ignoreUnused (k);
        check (worst < 0.5, "changing effects never jumps (largest step " + num (worst, 3) + ")");
    }

    // --- other sample rates, and CPU
    for (double rate : { 44100.0, 96000.0 })
    {
        bool fine = true;
        for (int f = 0; f < numFx; ++f)
        {
            Runner r (rate);
            const auto p = peak (r.run (solo (f, 0.3, 1.0, 1.0), 1.0, strum ({ 110.0, 220.0 }, 0.5)));
            fine = fine && p < 8.0 && p > 1e-5;
        }
        check (fine, "all effects run at " + num (rate / 1000.0) + " kHz");
    }
    double slowest = 0.0;
    int slowestFx = 0;
    for (int f = 0; f < numFx; ++f)
    {
        auto k = solo (f, 0.5, 0.6);
        Runner r;
        const auto start = juce::Time::getMillisecondCounterHiRes();
        r.run (k, 5.0, guitar);
        const double ms = juce::Time::getMillisecondCounterHiRes() - start;
        if (ms > slowest)
            slowest = ms, slowestFx = f;
    }
    check (slowest < 750.0, "CPU: slowest effect is " + juce::String (names[slowestFx]) + ", " + num (slowest / 50.0) + "% of one core in stereo (with the test signal)");
}
