// Tests for the EHX Micro Synthesizer (Rob Strand's circuit analysis + the EHX manual).
// Included by EngineTests.cpp after its helpers (check, ...). Run with `PedalTests --microsynth`.

#include "../Source/Pedals/EHXMicroSynth.h"

namespace mstest
{
using Knobs = pe::KnobValues;
using M = pe::EHXMicroSynth;
constexpr double tau = 2.0 * juce::MathConstants<double>::pi;
constexpr double fs = 48000.0;

inline Knobs knobs (float trig, float gtr, float sub, float oct, float sq, float att, float res, float start, float stop, float rate)
{
    Knobs k {};
    k[M::trigger] = trig;
    k[M::guitar] = gtr;
    k[M::subOctave] = sub;
    k[M::octave] = oct;
    k[M::squareWave] = sq;
    k[M::attackDelay] = att;
    k[M::resonance] = res;
    k[M::startFreq] = start;
    k[M::stopFreq] = stop;
    k[M::rate] = rate;
    k[M::gainTrim] = 0.8f;
    return k;
}

inline std::vector<float> run (const Knobs& k, double seconds, const std::function<double (int)>& input)
{
    M p;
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

inline double level (const std::vector<float>& b, int from, int to, double hz)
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

inline double rms (const std::vector<float>& b, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i)
        s += (double) b[(size_t) i] * b[(size_t) i];
    return std::sqrt (s / juce::jmax (1, to - from));
}

/** A plucked note: amplitude a, decaying with time constant decay, starting at `at` seconds. */
inline std::function<double (int)> pluck (double hz, double a, double at = 0.05, double decay = 1.5, double harmonics = 1.0)
{
    return [=] (int i)
    {
        const auto t = i / fs - at;
        if (t < 0.0)
            return 0.0;
        const auto env = std::exp (-t / decay) * std::min (1.0, t / 0.001);
        return a * env * (std::sin (tau * hz * t) + harmonics * 0.3 * std::sin (2.0 * tau * hz * t) + harmonics * 0.12 * std::sin (3.0 * tau * hz * t));
    };
}
} // namespace mstest

static void microSynthTests()
{
    using namespace mstest;
    std::cout << "\n-- EHX Micro Synthesizer --\n";
    const int a = (int) (0.3 * fs), b = (int) (0.7 * fs);

    // Guitar voice alone, filter parked wide open: roughly unity
    {
        const auto in = pluck (220.0, 0.1);
        const auto y = run (knobs (0.5f, 1.0f, 0, 0, 0, 0, 0.0f, 1.0f, 1.0f, 0.5f), 1.0, in);
        std::vector<float> x ((size_t) fs);
        for (int i = 0; i < (int) fs; ++i)
            x[(size_t) i] = (float) in (i);
        const auto gain = rms (y, a, b) / rms (x, a, b);
        check (gain > 0.5 && gain < 2.0, "MicroSynth: Guitar at 10, filter open is near unity (x" + juce::String (gain, 2) + ")");
    }

    // Sub octave alone: 110 Hz from a 220 Hz note
    {
        const auto y = run (knobs (0.5f, 0, 1.0f, 0, 0, 0, 0.0f, 0.8f, 0.8f, 0.5f), 1.0, pluck (220.0, 0.1));
        const auto l110 = level (y, a, b, 110.0), l220 = level (y, a, b, 220.0);
        check (l110 > 3.0 * l220 && l110 > 0.01, "MicroSynth: Sub Octave plays an octave down (110 Hz " + juce::String (l110, 4) + " vs 220 Hz " + juce::String (l220, 4) + ")");
    }

    // Octave alone: 440 Hz from a pure 220 Hz sine
    {
        const auto y = run (knobs (0.5f, 0, 0, 1.0f, 0, 0, 0.0f, 0.9f, 0.9f, 0.5f), 1.0,
                            [] (int i) { return i < 2400 ? 0.0 : 0.1 * std::sin (tau * 220.0 * i / fs); });
        const auto l440 = level (y, a, b, 440.0), l220 = level (y, a, b, 220.0);
        check (l440 > 4.0 * l220 && l440 > 0.005, "MicroSynth: Octave plays an octave up (440 Hz " + juce::String (l440, 4) + " vs 220 Hz " + juce::String (l220, 4) + ")");
    }

    // Square wave: strong odd harmonics (from a pure sine), level set by the pick
    {
        const auto ySine = run (knobs (0.5f, 0, 0, 0, 1.0f, 0, 0.0f, 1.0f, 1.0f, 0.5f), 1.0, pluck (220.0, 0.15, 0.05, 1.5, 0.0));
        const auto h1 = level (ySine, a, b, 220.0), h3 = level (ySine, a, b, 660.0);
        // a x10 stage clipping on its rails: a steep trapezoid (an ideal square would be 0.33)
        check (h3 > 0.12 * h1 && h1 > 0.01, "MicroSynth: Square Wave is a clipped square (3rd harmonic " + juce::String (h3 / h1, 2) + " of the fundamental)");
        const auto yHard = run (knobs (0.5f, 0, 0, 0, 1.0f, 0, 0.0f, 1.0f, 1.0f, 0.5f), 1.0, pluck (220.0, 0.15));
        const auto ySoft = run (knobs (0.5f, 0, 0, 0, 1.0f, 0, 0.0f, 1.0f, 1.0f, 0.5f), 1.0, pluck (220.0, 0.04));
        const auto ratio = rms (yHard, a, b) / rms (ySoft, a, b);
        check (ratio > 2.0, "MicroSynth: a harder pick gives a louder square (x" + juce::String (ratio, 2) + " for a 3.75x pick)");
    }

    // The square's envelope holds through the note, then dies after it ends
    {
        auto in = [] (int i)
        {
            const auto t = i / fs;
            return t > 0.05 && t < 0.6 ? 0.1 * std::sin (tau * 196.0 * t) : 0.0;
        };
        const auto y = run (knobs (0.5f, 0, 0.8f, 0, 0.8f, 0, 0.3f, 0.8f, 0.8f, 0.5f), 1.6, in);
        const auto during = rms (y, (int) (0.3 * fs), (int) (0.55 * fs));
        const auto after = rms (y, (int) (1.2 * fs), (int) (1.6 * fs));
        check (during > 0.01 && after < 0.01 * during, "MicroSynth: voices fall silent after the note (" + juce::String (juce::Decibels::gainToDecibels (after / during), 1) + " dB)");
    }

    // Trigger, sweep and attack, probed on the circuit itself
    {
        auto probe = [] (double trig, double inAmp, double rateKnob, double& maxPulse, std::vector<double>& fc)
        {
            pe::ehx::MicroSynthCircuit c;
            c.prepare (96000.0);
            pe::ehx::MicroSynthCircuit::Controls ctl;
            ctl.trigger = trig;
            ctl.start = 0.1;
            ctl.stop = 0.9;
            ctl.rate = rateKnob;
            ctl.gainTrim = 0.8;
            c.setControls (ctl);
            maxPulse = 0.0;
            fc.clear();
            for (int i = 0; i < 96000; ++i)
            {
                const auto t = i / 96000.0 - 0.1;
                const auto x = t < 0.0 ? 0.0 : inAmp * std::exp (-t / 1.5) * std::sin (tau * 220.0 * t);
                c.process (x);
                maxPulse = std::max (maxPulse, c.attackPulse() ? 1.0 : 0.0);
                fc.push_back (c.cutoffHz());
            }
        };
        double pulse = 0.0;
        std::vector<double> fc;
        probe (0.5, 0.1, 0.5, pulse, fc);
        const auto lo = pe::ehx::MicroSynthCircuit::startStopHz (0.1), hi = pe::ehx::MicroSynthCircuit::startStopHz (0.9);
        double minFc = 1e9;
        for (size_t i = 9600; i < 14400; ++i)
            minFc = std::min (minFc, fc[i]);
        check (pulse > 0.0 && minFc < lo * 1.3, "MicroSynth: a picked note triggers and resets the sweep to START (" + juce::String (minFc, 0) + " Hz, start " + juce::String (lo, 0) + ")");
        check (std::abs (fc.back() - hi) < 0.05 * hi, "MicroSynth: the sweep then reaches STOP (" + juce::String (fc.back(), 0) + " Hz, stop " + juce::String (hi, 0) + ")");
        // slow rate: still low 150 ms after the pick
        probe (0.5, 0.1, 0.0, pulse, fc);
        check (fc[(size_t) (0.25 * 96000)] < lo + 0.3 * (hi - lo), "MicroSynth: Rate at 0 sweeps slowly (" + juce::String (fc[(size_t) (0.25 * 96000)], 0) + " Hz after 150 ms)");
        // trigger at 0: never fires; a very soft note at 10 still fires
        probe (0.0, 0.1, 0.5, pulse, fc);
        check (pulse == 0.0, "MicroSynth: Trigger at 0 never fires");
        probe (1.0, 0.02, 0.5, pulse, fc);
        check (pulse > 0.0, "MicroSynth: Trigger at 10 fires on a soft (20 mV) note");
        probe (0.2, 0.02, 0.5, pulse, fc);
        check (pulse == 0.0, "MicroSynth: Trigger at 2 ignores that soft note");
    }

    // Attack delay fades the voices in
    {
        const auto y = run (knobs (0.6f, 1.0f, 0, 0, 0, 0.75f, 0.0f, 1.0f, 1.0f, 0.5f), 1.0, pluck (220.0, 0.1, 0.05, 3.0));
        const auto early = rms (y, (int) (0.06 * fs), (int) (0.08 * fs));
        const auto late = rms (y, (int) (0.7 * fs), (int) (0.9 * fs));
        check (early < 0.3 * late, "MicroSynth: Attack Delay removes the pick (" + juce::String (juce::Decibels::gainToDecibels (early / late), 1) + " dB at 20 ms)");
        const auto y0 = run (knobs (0.6f, 1.0f, 0, 0, 0, 0.0f, 0.0f, 1.0f, 1.0f, 0.5f), 1.0, pluck (220.0, 0.1, 0.05, 3.0));
        const auto early0 = rms (y0, (int) (0.06 * fs), (int) (0.08 * fs));
        check (early0 > 0.7 * rms (y0, (int) (0.7 * fs), (int) (0.9 * fs)), "MicroSynth: Attack Delay at 0 keeps the pick");
    }

    // Resonance peaks the filter at a parked cutoff
    {
        auto at1k = [] (float res)
        {
            // the start=stop setting that lands on ~1 kHz
            const auto v = (float) (std::log (1000.0 / 70.0) / std::log (5500.0 / 70.0));
            auto y = run (knobs (0.5f, 1.0f, 0, 0, 0, 0, res, v, v, 0.5f), 0.6,
                          [] (int i) { return 0.02 * std::sin (tau * 1000.0 * i / fs); });
            return level (y, (int) (0.3 * fs), (int) (0.6 * fs), 1000.0);
        };
        const auto lo = at1k (0.0f), hi = at1k (1.0f);
        check (hi > 2.5 * lo, "MicroSynth: Resonance emphasises the cutoff (x" + juce::String (hi / lo, 2) + " at 1 kHz)");
    }

    // Stays finite and bounded on a hot input with everything up
    {
        const auto y = run (knobs (1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.3f, 1.0f, 0.0f, 1.0f, 1.0f), 2.0, pluck (82.4, 1.0, 0.05, 0.5));
        float peak = 0.0f;
        bool finite = true;
        for (auto v : y)
            finite = finite && std::isfinite (v), peak = std::max (peak, std::abs (v));
        check (finite && peak < 4.0f, "MicroSynth: hot input, all up: finite and bounded (peak " + juce::String (peak, 2) + ")");
    }
}
