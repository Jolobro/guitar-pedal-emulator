// Tests for the EarthQuaker Devices Rainbow Machine (behavioural FV-1 model, from the V2 manual
// and the madbean Rainbow Puker clone schematic).
// Included by EngineTests.cpp after its helpers (check, rmsOf, allFiniteIn, defaultsFor).
// Run with `PedalTests --rainbow`.

#include "../Source/Pedals/EQDRainbowMachine.h"

namespace rmtest
{
using Knobs = pe::KnobValues;
using K = pe::EQDRainbowMachine;

/** Runs the pedal at fs in 512-sample blocks; returns the WET part (output minus input) in channel 0
    and the full output in channel 1. */
inline juce::AudioBuffer<float> run (const Knobs& k, double seconds, const std::function<float (int)>& input, double fs = 48000.0)
{
    K p;
    p.prepare (fs, 512, 2);
    const int n = (int) (seconds * fs);
    juce::AudioBuffer<float> buf (2, n), out (2, n);
    for (int i = 0; i < n; ++i)
        buf.setSample (0, i, input (i)), buf.setSample (1, i, input (i));
    for (int pos = 0; pos < n; pos += 512)
    {
        juce::dsp::AudioBlock<float> blk (buf);
        p.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
    }
    for (int i = 0; i < n; ++i)
        out.setSample (0, i, buf.getSample (0, i) - input (i)), out.setSample (1, i, buf.getSample (0, i));
    return out;
}

inline float sine (int i, double hz = 220.0, float amp = 0.25f, double fs = 48000.0)
{
    return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / fs);
}

/** Magnitude of one frequency (DFT bin) in channel ch over [from, to), Hann windowed. */
inline double level (const juce::AudioBuffer<float>& b, int ch, int from, int to, double hz, double fs = 48000.0)
{
    double re = 0.0, im = 0.0;
    const int n = to - from;
    for (int i = from; i < to; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * (i - from) / n);
        const double ph = 2.0 * juce::MathConstants<double>::pi * hz * i / fs;
        re += w * b.getSample (ch, i) * std::cos (ph);
        im += w * b.getSample (ch, i) * std::sin (ph);
    }
    return 4.0 * std::sqrt (re * re + im * im) / n;
}

/** The strongest frequency between lo and hi (1 Hz steps). */
inline double peakHz (const juce::AudioBuffer<float>& b, int from, int to, double lo, double hi)
{
    double best = 0.0, bestHz = 0.0;
    for (double f = lo; f <= hi; f += 1.0)
        if (const auto m = level (b, 0, from, to, f); m > best)
            best = m, bestHz = f;
    return bestHz;
}

inline Knobs knobs (float primary, float pitch, float secondary, float magic, float tone, float tracking, bool magicOn)
{
    Knobs k {};
    k[K::primaryK] = primary;
    k[K::pitchK] = pitch;
    k[K::secondaryK] = secondary;
    k[K::magicK] = magic;
    k[K::toneK] = tone;
    k[K::trackingK] = tracking;
    k[K::magicSw] = magicOn ? 1.0f : 0.0f;
    return k;
}
} // namespace rmtest

static void rainbowMachineTests()
{
    using namespace rmtest;
    std::cout << "EarthQuaker Devices Rainbow Machine\n";

    // knob mappings
    check (std::abs (pe::eqd::pitchSemitones (0.0f) + 5.0) < 1e-9 && pe::eqd::pitchSemitones (0.5f) == 0.0
               && std::abs (pe::eqd::pitchSemitones (1.0f) - 4.0) < 1e-9,
           "Pitch: a 4th down .. unison .. a 3rd up");
    check (std::abs (pe::eqd::clockHz (1.0f) - 48000.0) < 100.0 && std::abs (pe::eqd::clockHz (0.0f) - 13200.0) < 200.0,
           "Tracking: FV-1 clock " + juce::String (pe::eqd::clockHz (0.0f), 0) + " .. " + juce::String (pe::eqd::clockHz (1.0f), 0) + " Hz");
    check (pe::eqd::toneHz (0.0f) > 600.0 && pe::eqd::toneHz (0.0f) < 750.0 && pe::eqd::toneHz (0.9f) > 3000.0,
           "Tone corner " + juce::String (pe::eqd::toneHz (0.0f), 0) + " Hz CCW");

    // both voices off, Magic off: the dry signal only
    {
        const auto o = run (knobs (0.0f, 0.8f, 0.0f, 1.0f, 1.0f, 1.0f, false), 0.5, [] (int i) { return sine (i); });
        check (rmsOf (o, 0, 0, o.getNumSamples()) < 1e-6f, "levels down: dry passes untouched");
    }

    // intervals of the wet signal (input 220 Hz)
    const int from = 24000, to = 72000;
    for (auto [pitch, prim, sec, expect, what] : { std::tuple { 1.0f, 0.7f, 0.0f, 220.0 * std::pow (2.0, 4.0 / 12.0), "Primary, Pitch CW: a major 3rd up" },
                                                  std::tuple { 0.0f, 0.7f, 0.0f, 220.0 * std::pow (2.0, -5.0 / 12.0), "Primary, Pitch CCW: a 4th down" },
                                                  std::tuple { 1.0f, 0.0f, 0.7f, 440.0 * std::pow (2.0, 4.0 / 12.0), "Secondary, Pitch CW: an octave over the harmony" },
                                                  std::tuple { 0.0f, 0.0f, 0.7f, 110.0 * std::pow (2.0, -5.0 / 12.0), "Secondary, Pitch CCW: an octave under the harmony" },
                                                  std::tuple { 0.5f, 0.0f, 0.7f, 220.0, "Secondary, Pitch noon: a chorus voice at unison" } })
    {
        const auto o = run (knobs (prim, pitch, sec, 0.0f, 1.0f, 1.0f, false), 1.6, [] (int i) { return sine (i); });
        // a two-tap delay-line shifter splits a sine into lines spaced by the window rate
        // (clock x |1 - ratio| / window), so the strongest one is within a spacing of the interval
        const auto spacing = 48000.0 * std::abs (1.0 - expect / 220.0) / pe::eqd::windowSamples;
        const auto f = peakHz (o, from, to, 50.0, 1200.0);
        check (std::abs (f - expect) < spacing + 2.0, juce::String (what) + " (" + juce::String (f, 0) + " Hz, want "
                                                          + juce::String (expect, 0) + " +/- " + juce::String (spacing, 1) + ")");
    }

    // Primary near 2 o'clock is about unity with the dry signal
    {
        const auto o = run (knobs (0.7f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, false), 1.6, [] (int i) { return sine (i); });
        const auto db = juce::Decibels::gainToDecibels (rmsOf (o, 0, from, to) / (0.25f / std::sqrt (2.0f)));
        check (std::abs (db) < 2.0f, "Primary at 2 o'clock: wet " + juce::String (db, 1) + " dB re dry");
    }

    // Tracking: the wet signal lags more CCW. Measure when a burst's wet part first arrives.
    {
        auto onsetMs = [] (float tracking)
        {
            const auto o = run (knobs (0.7f, 0.5f, 0.0f, 0.0f, 1.0f, tracking, false), 0.6,
                                [] (int i) { return i >= 4800 ? sine (i, 330.0) : 0.0f; });
            for (int i = 4800; i < o.getNumSamples(); ++i)
                if (std::abs (o.getSample (0, i)) > 0.05f)
                    return (i - 4800) / 48.0;
            return 1.0e9;
        };
        const auto cw = onsetMs (1.0f), ccw = onsetMs (0.0f);
        check (cw < 25.0 && ccw > cw + 20.0, "Tracking lag: " + juce::String (cw, 1) + " ms CW, " + juce::String (ccw, 1) + " ms CCW");
    }

    // Tone CCW darkens the wet signal: compare a 3 kHz component
    {
        auto at3k = [] (float tone)
        {
            const auto o = run (knobs (0.7f, 0.5f, 0.0f, 0.0f, tone, 1.0f, false), 1.0, [] (int i) { return sine (i, 3000.0, 0.1f); });
            return level (o, 0, 12000, 48000, 3000.0);
        };
        const auto bright = at3k (1.0f), dark = at3k (0.0f);
        check (dark < 0.25 * bright, "Tone CCW cuts 3 kHz by " + juce::String (juce::Decibels::gainToDecibels ((float) (dark / bright)), 1) + " dB");
    }

    // Magic: regeneration only with the switch on; trails rise above noon
    {
        auto tail = [] (float magic, bool on, float pitch)
        {
            const auto o = run (knobs (0.7f, pitch, 0.0f, magic, 1.0f, 0.3f, on), 1.5,
                                [] (int i) { return i < 9600 ? sine (i, 220.0) : 0.0f; });
            return rmsOf (o, 1, 24000, 48000);
        };
        const auto off = tail (0.7f, false, 0.75f), knobOnly = tail (0.0f, true, 0.75f), on = tail (0.6f, true, 0.75f);
        check (off < 1e-3f && knobOnly < 1e-3f, "no trails with Magic off or at zero (" + juce::String (off, 5) + ", " + juce::String (knobOnly, 5) + ")");
        check (on > 0.01f, "Magic on gives trails (rms " + juce::String (on, 4) + ")");

        const auto o = run (knobs (0.7f, 0.75f, 0.0f, 0.6f, 1.0f, 0.3f, true), 1.5,
                            [] (int i) { return i < 9600 ? sine (i, 220.0) : 0.0f; });
        const auto f = peakHz (o, 14400, 40000, 100.0, 2000.0);
        check (f > 260.0, "Pitch above noon: Magic trails climb (" + juce::String (f, 0) + " Hz after 220 Hz)");
    }

    // Worst case: everything up, Magic on, loud noise in, then silence: bounded, finite, self-oscillates
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        juce::Random rng (7);
        const auto o = run (knobs (1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, true), 4.0,
                            [&rng, fs] (int i) { return i < (int) fs ? rng.nextFloat() * 1.6f - 0.8f : 0.0f; }, fs);
        const auto peak = o.getMagnitude (1, 0, o.getNumSamples());
        const auto late = rmsOf (o, 1, (int) (3.0 * fs), o.getNumSamples());
        check (allFiniteIn (o) && peak < 4.0f, "full Magic at " + juce::String (fs / 1000.0, 1) + " kHz: finite, peak " + juce::String (peak, 2));
        check (late > 0.01f, "full Magic keeps oscillating after the input stops (rms " + juce::String (late, 3) + ")");
    }

    // CPU: 10 s of stereo at 48 kHz with every voice running
    {
        K p;
        p.prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> buf (2, 512);
        const auto k = knobs (0.7f, 0.7f, 0.7f, 0.5f, 0.5f, 1.0f, true);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (int b = 0; b < 48000 * 10 / 512; ++b)
        {
            for (int i = 0; i < 512; ++i)
                buf.setSample (0, i, sine (b * 512 + i)), buf.setSample (1, i, sine (b * 512 + i));
            juce::dsp::AudioBlock<float> blk (buf);
            p.process (blk, k);
        }
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::cout << "  (10 s of stereo took " << juce::String (ms, 0) << " ms = " << juce::String (ms / 100.0, 2) << "% of a core)\n";
        check (ms < 2000.0, "realtime cost");
    }
}
