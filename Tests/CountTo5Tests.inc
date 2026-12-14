// Tests for the Montreal Assembly Count to 5 (behavioural sampler, from the manual).
// Included by EngineTests.cpp after its helpers (check, rmsOf, allFiniteIn, pluck, defaultsFor).
// Run with `PedalTests --countto5`.

#include "../Source/Pedals/MontrealCountTo5.h"

namespace ct5test
{
using Knobs = pe::KnobValues;
using K = pe::MontrealCountTo5;

/** Runs the pedal at 48 kHz in 512-sample blocks; knobsAt(sample) gives the knobs for each block. */
inline juce::AudioBuffer<float> run (pe::MontrealCountTo5& p, double seconds, const std::function<float (int)>& input,
                                     const std::function<Knobs (int)>& knobsAt)
{
    const int n = (int) (seconds * 48000.0);
    juce::AudioBuffer<float> buf (2, n);
    for (int i = 0; i < n; ++i)
        buf.setSample (0, i, input (i)), buf.setSample (1, i, input (i));
    for (int pos = 0; pos < n; pos += 512)
    {
        juce::dsp::AudioBlock<float> blk (buf);
        p.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), knobsAt (pos));
    }
    return buf;
}

inline float sine (int i, double hz = 220.0, float amp = 0.25f)
{
    return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0);
}

/** Dominant frequency between lo and hi Hz (coarse DFT scan) in [from, to). */
inline double peakHz (const juce::AudioBuffer<float>& b, int from, int to, double lo, double hi)
{
    double best = 0.0, bestHz = 0.0;
    for (double f = lo; f <= hi; f += 1.0)
    {
        double re = 0.0, im = 0.0;
        for (int i = from; i < to; ++i)
        {
            const double w = 2.0 * juce::MathConstants<double>::pi * f * i / 48000.0;
            re += b.getSample (0, i) * std::cos (w);
            im += b.getSample (0, i) * std::sin (w);
        }
        if (re * re + im * im > best)
            best = re * re + im * im, bestHz = f;
    }
    return bestHz;
}
} // namespace ct5test

static void countTo5Tests()
{
    using namespace ct5test;
    std::cout << "Montreal Assembly Count to 5\n";
    const auto defaults = defaultsFor ("mtlasmcountto5");

    // the knob mapping
    check (pe::ct5::dirSpeed (0.5f) == 0.0, "Dir: noon stops the head");
    check (pe::ct5::dirSpeed (1.0f) > 1.99 && pe::ct5::dirSpeed (0.0f) < -1.99, "Dir: ends are 2x forward / reverse");
    check (std::abs (pe::ct5::dirSpeed (0.9f, pe::ct5::Quant::octaves) - 1.0) < 1e-9, "Dir: octave quantising snaps 0.9 to 1x");

    // Mode 1, defaults: a continuous delay-like buffer; level near dry, finite, no runaway
    {
        K p;
        p.prepare (48000.0, 512, 2);
        const auto o = run (p, 6.0, [] (int i) { return pluck (i % 96000); }, [&] (int) { return defaults; });
        const auto db = juce::Decibels::gainToDecibels (rmsOf (o, 0, 48000, o.getNumSamples()) / 0.05f);
        check (allFiniteIn (o), "Mode 1: output finite");
        std::cout << "    Mode 1 default level " << juce::String (db, 1) << " dB re 0.05 rms\n";
        check (p.currentMode() == 1, "Mode 1 selected by M up");
    }

    // Mode 1, full wet at 1x forward: the wet copy is a delayed, pitch-true copy of the input
    {
        K p;
        p.prepare (48000.0, 512, 2);
        auto k = defaults;
        k[K::mix] = 1.0f;
        k[K::knob3] = 0.0f;                                     // no feedback
        k[K::dir1] = 0.904f;                                    // ~1x
        k[K::qSw] = 1.0f;                                       // octaves: exactly 1x
        const auto o = run (p, 3.0, [] (int i) { return sine (i, 440.0); }, [&] (int) { return k; });
        const auto f = peakHz (o, 96000, 96000 + 9600, 300.0, 600.0);
        check (std::abs (f - 440.0) < 3.0, "Mode 1: 1x read keeps pitch (" + juce::String (f, 0) + " Hz)");

        K p2;
        p2.prepare (48000.0, 512, 2);
        k[K::dir1] = 1.0f; // 2x forward
        const auto o2 = run (p2, 3.0, [] (int i) { return sine (i, 220.0); }, [&] (int) { return k; });
        const auto f2 = peakHz (o2, 96000, 96000 + 9600, 300.0, 600.0);
        check (std::abs (f2 - 440.0) < 6.0, "Mode 1: Dir 1 full CW reads at 2x, an octave up (" + juce::String (f2, 0) + " Hz)");

        K p3;
        p3.prepare (48000.0, 512, 2);
        k[K::dir1] = 0.5f; // stopped
        const auto o3 = run (p3, 2.0, [] (int i) { return sine (i, 220.0); }, [&] (int) { return k; });
        check (rmsOf (o3, 0, 48000, 96000) < 0.01f, "Mode 1: stopped head is silent (rms " + juce::String (rmsOf (o3, 0, 48000, 96000), 4) + ")");
    }

    // Mode 1, soft held: the write head is muted, so the buffer keeps looping after the input stops
    {
        K p;
        p.prepare (48000.0, 512, 2);
        auto k = defaults;
        k[K::mix] = 1.0f;
        k[K::knob3] = 0.0f;
        k[K::knob2] = 0.6f; // ~380 ms buffer
        const auto o = run (p, 3.0, [] (int i) { return i < 72000 ? sine (i) : 0.0f; },
                            [&] (int pos) { auto kk = k; kk[K::soft] = pos >= 60000 ? 1.0f : 0.0f; return kk; });
        check (rmsOf (o, 0, 120000, 144000) > 0.05f, "Mode 1: holding soft loops the buffer after the input stops");
        K q;
        q.prepare (48000.0, 512, 2);
        const auto o2 = run (q, 3.0, [] (int i) { return i < 72000 ? sine (i) : 0.0f; }, [&] (int) { return k; });
        check (rmsOf (o2, 0, 120000, 144000) < 0.005f, "Mode 1: without soft, the buffer fills with the silence");
    }

    // Mode 1, max feedback: bounded
    {
        K p;
        p.prepare (48000.0, 512, 2);
        auto k = defaults;
        k[K::knob3] = 1.0f;
        k[K::mix] = 1.0f;
        const auto o = run (p, 10.0, [] (int i) { return i < 48000 ? pluck (i) : 0.0f; }, [&] (int) { return k; });
        float peak = 0.0f;
        for (int i = 0; i < o.getNumSamples(); ++i)
            peak = std::max (peak, std::abs (o.getSample (0, i)));
        check (allFiniteIn (o) && peak < 1.5f, "Mode 1: full feedback stays bounded (peak " + juce::String (peak, 2) + ")");
    }

    // Mode 2: hold 1 s to sample, release: slices play; double tap cancels
    {
        K p;
        p.prepare (48000.0, 512, 2);
        auto k = defaults;
        k[K::modeSw] = 0.5f;
        k[K::mix] = 1.0f;
        k[K::dir1] = 0.904f;
        k[K::knob2] = 0.3f;  // slices
        k[K::knob3] = 0.5f;  // some randomness
        auto softAt = [] (int pos)
        {
            if (pos >= 24000 && pos < 72000) return true;          // hold 1 s
            if (pos >= 192000 && pos < 196608) return true;        // tap
            if (pos >= 210000 && pos < 214528) return true;        // tap (double tap)
            return false;
        };
        const auto o = run (p, 6.0, [] (int i) { return i < 96000 ? sine (i) : 0.0f; },
                            [&] (int pos) { auto kk = k; kk[K::soft] = softAt (pos) ? 1.0f : 0.0f; return kk; });
        check (rmsOf (o, 0, 24000, 70000) < 0.005f, "Mode 2: silent while recording the first sample (full wet)");
        check (rmsOf (o, 0, 100000, 180000) > 0.05f, "Mode 2: the sample plays after release, input gone");
        check (rmsOf (o, 0, 240000, 288000) < 0.005f, "Mode 2: double tap stops and clears the sample");
        check (allFiniteIn (o), "Mode 2: output finite");
    }

    // Mode 3: record, then overdub brings in head 2; E up limits to head 1
    {
        K p;
        p.prepare (48000.0, 512, 2);
        auto k = defaults;
        k[K::modeSw] = 0.0f;
        k[K::mix] = 1.0f;
        k[K::dir1] = 0.904f;
        k[K::knob2] = 0.904f; // Dir 2
        k[K::knob3] = 0.904f;
        k[K::eSw] = 0.0f;     // all heads
        auto softAt = [] (int pos) { return (pos >= 0 && pos < 48128) || (pos >= 96256 && pos < 120320); };
        const auto o = run (p, 4.0, [] (int i) { return sine (i); },
                            [&] (int pos) { auto kk = k; kk[K::soft] = softAt (pos) ? 1.0f : 0.0f; return kk; });
        check (std::abs (p.sampleSeconds() - 1.0) < 0.02, "Mode 3: first hold records about 1 s (" + juce::String (p.sampleSeconds(), 3) + " s)");
        check (p.recordedHeads() == 2, "Mode 3: an overdub brings in head 2 (" + juce::String (p.recordedHeads()) + ")");
        check (allFiniteIn (o) && rmsOf (o, 0, 150000, 190000) > 0.05f, "Mode 3: loop plays");
    }

    // every mode handles blocks of silence and mode changes mid-run without misbehaving
    {
        K p;
        p.prepare (44100.0, 512, 1);
        auto k = defaults;
        juce::AudioBuffer<float> b (1, 512);
        bool ok = true;
        for (int blk = 0; blk < 600; ++blk)
        {
            for (int i = 0; i < 512; ++i)
                b.setSample (0, i, pluck ((blk * 512 + i) % 30000));
            k[K::modeSw] = (float) ((blk / 100) % 3) * 0.5f;
            k[K::soft] = (blk % 70) < 30 ? 1.0f : 0.0f;
            k[K::dir1] = (float) ((blk * 37) % 100) / 100.0f;
            k[K::knob2] = (float) ((blk * 53) % 100) / 100.0f;
            juce::dsp::AudioBlock<float> ab (b);
            p.process (ab, k);
            for (int i = 0; i < 512; ++i)
                ok = ok && std::isfinite (b.getSample (0, i)) && std::abs (b.getSample (0, i)) < 3.0f;
        }
        check (ok, "Mode switching / random knobs (mono, 44.1k): finite and bounded");
    }
}
