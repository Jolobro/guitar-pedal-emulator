// Tests for the Chase Bliss MOOD MKII (behavioural model from the MKII manual).
// Included by EngineTests.cpp after its helpers (check, rmsOf, allFiniteIn).
// Run with `PedalTests --mood`.

#include "../Source/Pedals/ChaseBlissMood.h"

namespace moodtest
{
using Knobs = pe::KnobValues;
using M = pe::ChaseBlissMood;
constexpr double fs = 48000.0;
constexpr double twoPi = 2.0 * juce::MathConstants<double>::pi;

/** Keeps one pedal running across several stretches with different knobs (the looper is stateful). */
struct Runner
{
    M pedal;
    long long t = 0; // samples since the start

    Runner() { pedal.prepare (fs, 512, 2); }

    std::vector<float> run (const Knobs& k, double seconds, const std::function<float (long long)>& input)
    {
        const int n = (int) (seconds * fs);
        juce::AudioBuffer<float> buf (2, n);
        for (int i = 0; i < n; ++i)
            buf.setSample (0, i, input (t + i)), buf.setSample (1, i, input (t + i));
        for (int pos = 0; pos < n; pos += 512)
        {
            juce::dsp::AudioBlock<float> blk (buf);
            pedal.process (blk.getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
        }
        t += n;
        return std::vector<float> (buf.getReadPointer (0), buf.getReadPointer (0) + n);
    }
};

inline std::function<float (long long)> sine (double hz, float amp = 0.25f)
{
    return [hz, amp] (long long i) { return amp * (float) std::sin (twoPi * hz * (double) i / fs); };
}
inline float silence (long long) { return 0.0f; }

inline double rms (const std::vector<float>& v, size_t from = 0, size_t to = 0)
{
    to = to == 0 ? v.size() : to;
    double s = 0.0;
    for (size_t i = from; i < to; ++i)
        s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, to - from));
}

inline bool finite (const std::vector<float>& v)
{
    for (auto x : v)
        if (! std::isfinite (x) || std::abs (x) > 8.0f)
            return false;
    return true;
}

/** Hann-windowed DFT magnitude at hz. */
inline double level (const std::vector<float>& v, double hz, size_t from = 0, size_t to = 0)
{
    to = to == 0 ? v.size() : to;
    const double n = (double) (to - from);
    double re = 0.0, im = 0.0;
    for (size_t i = from; i < to; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (twoPi * (double) (i - from) / n);
        re += w * v[i] * std::cos (twoPi * hz * (double) i / fs);
        im += w * v[i] * std::sin (twoPi * hz * (double) i / fs);
    }
    return 4.0 * std::sqrt (re * re + im * im) / n;
}

inline double peakHz (const std::vector<float>& v, double lo, double hi, size_t from = 0, size_t to = 0)
{
    double best = 0.0, bestHz = 0.0;
    for (double f = lo; f <= hi; f += 2.0)
        if (const auto m = level (v, f, from, to); m > best)
            best = m, bestHz = f;
    return bestHz;
}

/** Three-way switch values: top = 1 (Reverb / In / Env), middle = 0.5, bottom = 0. */
inline float pos (int index) { return index == 0 ? 1.0f : index == 1 ? 0.5f : 0.0f; }

inline Knobs knobs (int wetMode, int loopMode, float wet, float loop, int routing = 0)
{
    Knobs k {};
    for (size_t i = 0; i < M::makeInfo().knobs.size(); ++i)
        k[i] = M::makeInfo().knobs[i].defaultValue;
    k[M::wetModeK] = pos (wetMode);
    k[M::loopModeK] = pos (loopMode);
    k[M::routingK] = pos (routing);
    k[M::wetSw] = wet;
    k[M::loopSw] = loop;
    k[M::mixK] = 1.0f; // wet only, so the tests hear MOOD itself
    k[M::clockK] = 1.0f;
    return k;
}

/** Clock knob value `positionsDown` printed steps below 64k (2 positions = an octave). */
inline float clockFor (int positionsDown) { return 1.0f - (float) positionsDown / 10.0f; }
} // namespace moodtest

static void moodTests()
{
    using namespace moodtest;
    std::cout << "Chase Bliss MOOD MKII\n";

    // mappings
    check (std::abs (pe::mood::clockHz (1.0f) - 64000.0) < 1.0 && std::abs (pe::mood::clockHz (0.0f) - 2000.0) < 1.0,
           "CLOCK spans 64 kHz .. 2 kHz");
    check (std::abs (pe::mood::clockHz (clockFor (2)) - 32000.0) < 1.0 && std::abs (pe::mood::clockHz (clockFor (1)) - 48000.0) < 1.0,
           "CLOCK moves in the printed octave / fifth steps");
    check (pe::mood::tapeSpeed (0.0f) == -4.0 && pe::mood::tapeSpeed (0.49f) == -0.5 && pe::mood::tapeSpeed (0.51f) == 0.5
               && pe::mood::tapeSpeed (1.0f) == 4.0,
           "Tape MODIFY: 4x reverse .. 0.5x | 0.5x .. 4x forward");
    check (pe::mood::slipSpeed (0.5f) == 1.0 && std::abs (pe::mood::slipSpeed (1.0f) - 2.0) < 1e-9
               && std::abs (pe::mood::slipSpeed (0.0f) + 2.0) < 1e-9,
           "Slip MODIFY: 2x reverse .. neutral .. 2x forward");
    check (pe::mood::stretchRate (0.5f) == 0.0 && pe::mood::stretchRate (1.0f) == 1.0 && pe::mood::stretchRate (0.0f) == -1.0,
           "Stretch MODIFY: frozen at noon, no stretch at the ends");

    // both channels off = the dry signal untouched
    {
        Runner r;
        auto k = knobs (0, 1, 0.0f, 0.0f);
        const auto y = r.run (k, 0.5, sine (440.0));
        double err = 0.0;
        for (size_t i = 0; i < y.size(); ++i)
            err = juce::jmax (err, (double) std::abs (y[i] - sine (440.0) ((long long) i)));
        check (err < 1e-6, "both channels off passes the input untouched (max err " + juce::String (err) + ")");
    }

    // Delay: echo time = TIME samples at the clock; halving CLOCK doubles it
    for (int steps : { 0, 2 })
    {
        Runner r;
        auto k = knobs (1, 1, 0.5f, 0.0f);
        k[M::timeK] = 0.5f;
        k[M::modifyWetK] = 0.0f; // one repeat
        k[M::clockK] = clockFor (steps);
        r.run (k, 0.3, silence);
        const auto y = r.run (k, 3.0, [] (long long i) { return i == (long long) (0.3 * fs) ? 1.0f : 0.0f; });
        size_t best = 0;
        for (size_t i = 0; i < y.size(); ++i)
            if (std::abs (y[i]) > std::abs (y[best]))
                best = i;
        const double expect = pe::mood::delaySamplesFor (0.5f) / pe::mood::clockHz (clockFor (steps));
        const double got = (double) best / fs;
        check (std::abs (got - expect) < 0.003, "Delay echo at " + juce::String (expect * 1000.0, 1) + " ms (got "
                                                     + juce::String (got * 1000.0, 1) + ") with CLOCK " + juce::String (steps) + " steps down");
        check (finite (y), "Delay output finite");
    }

    // Delay feedback at max keeps repeating (looper-like); 0 doesn't
    {
        auto tail = [] (float fb)
        {
            Runner r;
            auto k = knobs (1, 1, 0.5f, 0.0f);
            k[M::timeK] = 0.3f;
            k[M::modifyWetK] = fb;
            r.run (k, 0.5, sine (330.0));
            return rms (r.run (k, 3.0, silence), (size_t) (2.0 * fs));
        };
        const double full = tail (1.0f), none = tail (0.0f);
        check (full > 0.05 && none < 1e-4, "Delay MODIFY = feedback: max sustains (" + juce::String (full, 3) + "), min dies (" + juce::String (none, 6) + ")");
    }

    // Reverb: decays, longer with TIME; Freeze holds it
    {
        auto tailAt = [] (float time, bool freeze)
        {
            Runner r;
            auto k = knobs (0, 1, 0.5f, 0.0f);
            k[M::timeK] = time;
            k[M::modifyWetK] = 1.0f;
            juce::Random rng (7);
            r.run (k, 0.5, [&rng] (long long) { return 0.25f * (rng.nextFloat() * 2.0f - 1.0f); });
            if (freeze)
                k[M::wetSw] = 1.0f;
            const auto y = r.run (k, 4.0, silence);
            check (finite (y), "Reverb output finite");
            return std::tuple { rms (y, 0, (size_t) (0.3 * fs)), rms (y, (size_t) (3.5 * fs)) };
        };
        const auto shortT = tailAt (0.1f, false), longT = tailAt (0.9f, false), frozen = tailAt (0.3f, true);
        check (std::get<0> (shortT) > 0.02, "Reverb answers (" + juce::String (std::get<0> (shortT), 3) + ")");
        check (std::get<1> (shortT) < 0.01 * std::get<0> (shortT), "short TIME dies away");
        check (std::get<1> (longT) > 10.0 * std::get<1> (shortT) && std::get<1> (longT) > 0.001,
               "long TIME rings on (" + juce::String (std::get<1> (longT), 4) + ")");
        check (std::get<1> (frozen) > 0.8 * std::get<0> (frozen),
               "Freeze holds the reverb (level " + juce::String (std::get<1> (frozen) / std::get<0> (frozen), 2) + "x after 4 s)");
    }

    // Slip: MODIFY fully CW = 2x forward = an octave up
    {
        Runner r;
        auto k = knobs (2, 1, 0.5f, 0.0f);
        k[M::timeK] = 0.75f; // long sampling: fine restart sidebands
        k[M::modifyWetK] = 1.0f;
        const auto y = r.run (k, 1.5, sine (220.0));
        const double hz = peakHz (y, 150.0, 700.0, (size_t) (0.5 * fs));
        check (std::abs (hz - 440.0) < 6.0, "Slip at 2x forward plays an octave up (" + juce::String (hz) + " Hz)");
        check (finite (y), "Slip output finite");
    }

    // Micro-looper: always listening, Tape speeds and the CLOCK's pitch
    auto loopTest = [] (float modify, int clockStepsAfter, double expectHz, const juce::String& what)
    {
        Runner r;
        auto k = knobs (0, 1, 0.0f, 0.0f);
        r.run (k, 2.5, sine (440.0)); // listening (the loop is 2 s at 64k)
        k[M::loopSw] = 0.5f;
        k[M::modifyLoopK] = modify;
        k[M::clockK] = clockFor (clockStepsAfter);
        const auto y = r.run (k, 1.0, silence);
        const double hz = peakHz (y, 100.0, 1000.0, (size_t) (0.2 * fs));
        check (std::abs (hz - expectHz) < 8.0, what + " (" + juce::String (hz) + " Hz)");
        check (rms (y, (size_t) (0.2 * fs)) > 0.1, what + ": loop is loud enough");
        check (finite (y), what + ": finite");
    };
    loopTest (0.7f, 0, 440.0, "Tape 1x forward replays the last notes");
    loopTest (0.8f, 0, 880.0, "Tape 2x forward is an octave up");
    loopTest (0.3f, 0, 440.0, "Tape 1x reverse keeps the pitch");
    loopTest (0.45f, 0, 220.0, "Tape 0.5x reverse is an octave down");
    loopTest (0.7f, 2, 220.0, "halving CLOCK after recording halves the loop's speed");

    // Stretch at max = normal playback; at noon frozen (keeps the pitch)
    for (float modify : { 1.0f, 0.5f, 0.6f })
    {
        Runner r;
        auto k = knobs (0, 2, 0.0f, 0.0f);
        r.run (k, 2.5, sine (330.0));
        k[M::loopSw] = 0.5f;
        k[M::modifyLoopK] = modify;
        k[M::lengthK] = 0.8f; // long grains: fine grain-rate sidebands
        const auto y = r.run (k, 1.0, silence);
        const double hz = peakHz (y, 100.0, 1000.0, (size_t) (0.2 * fs));
        check (std::abs (hz - 330.0) < 8.0, "Stretch MODIFY " + juce::String (modify, 2) + " keeps the pitch (" + juce::String (hz) + " Hz)");
        check (rms (y, (size_t) (0.2 * fs)) > 0.1, "Stretch MODIFY " + juce::String (modify, 2) + " is audible");
    }

    // Overdub: engage on silence, hold the switch while playing, then the loop has the notes
    {
        Runner r;
        auto k = knobs (0, 1, 0.0f, 0.0f);
        r.run (k, 2.5, silence);
        k[M::loopSw] = 0.5f;
        k[M::modifyLoopK] = 0.7f;
        const auto before = r.run (k, 0.5, silence);
        k[M::loopSw] = 1.0f;
        r.run (k, 2.2, sine (523.0));
        k[M::loopSw] = 0.5f;
        const auto after = r.run (k, 1.0, silence);
        check (rms (before) < 1e-4, "a loop of silence is silent");
        check (std::abs (peakHz (after, 200.0, 1000.0) - 523.0) < 8.0 && rms (after) > 0.1, "Overdub records the input into the loop");
    }

    // Env: a loud input repeats the current slice: the output's pattern differs from plain playback
    {
        auto runEnv = [] (bool loudInput)
        {
            Runner r;
            auto k = knobs (0, 0, 0.0f, 0.0f);
            // a rising chirp, so position in the loop = frequency
            r.run (k, 2.5, [] (long long i) { const double t = (double) i / fs; return 0.25f * (float) std::sin (twoPi * (200.0 * t + 100.0 * t * t)); });
            k[M::loopSw] = 0.5f;
            k[M::modifyLoopK] = 1.0f;
            k[M::lengthK] = 0.5f;
            return r.run (k, 1.0, loudInput ? sine (60.0, 0.2f) : silence);
        };
        const auto plain = runEnv (false), gated = runEnv (true);
        double diff = 0.0;
        for (size_t i = 0; i < plain.size(); ++i)
            diff += std::abs ((double) plain[i] - gated[i]);
        check (diff / (double) plain.size() > 0.02, "Env: input above the threshold changes the loop's playback");
        check (finite (gated), "Env output finite");
    }

    // Routing: IN + LOOP sends the loop through the wet channel (Delay, one long repeat): the loop
    // stays in the output either way, but with LOOP routing the dry input is gone from MOOD's output
    {
        Runner r;
        auto k = knobs (1, 1, 0.5f, 0.0f, 2);
        k[M::modifyWetK] = 0.0f;
        k[M::timeK] = 1.0f;
        r.run (k, 2.5, silence);
        k[M::loopSw] = 0.5f;
        const auto y = r.run (k, 1.0, sine (700.0));
        check (rms (y) < 0.02, "LOOP routing: MOOD's output ignores the live input (" + juce::String (rms (y), 4) + ")");
    }

    // CPU: both channels on at the top clock (the most clock ticks per host sample)
    for (int wm = 0; wm < 3; ++wm)
    {
        Runner r;
        auto k = knobs (wm, 2, 0.5f, 0.5f, 1);
        k[M::modifyLoopK] = 0.6f;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        r.run (k, 4.0, sine (220.0));
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        check (ms < 400.0, "CPU: wet mode " + juce::String (wm) + " + Stretch, 4 s stereo took " + juce::String (ms, 1) + " ms");
    }

    // torture: every mode at the lowest clock with feedback and freeze, loud input
    for (int wm = 0; wm < 3; ++wm)
        for (int lm = 0; lm < 3; ++lm)
        {
            Runner r;
            auto k = knobs (wm, lm, 1.0f, 0.0f, 1);
            k[M::clockK] = 0.0f;
            k[M::modifyWetK] = 1.0f;
            k[M::timeK] = 0.0f;
            auto y = r.run (k, 0.5, sine (110.0, 0.9f));
            k[M::loopSw] = 1.0f;
            auto y2 = r.run (k, 1.0, sine (97.0, 0.9f));
            k[M::clockK] = 1.0f;
            k[M::timeK] = 1.0f;
            k[M::lengthK] = 0.0f;
            auto y3 = r.run (k, 0.5, sine (1300.0, 0.9f));
            check (finite (y) && finite (y2) && finite (y3), "stable: wet mode " + juce::String (wm) + ", loop mode " + juce::String (lm));
        }
}
