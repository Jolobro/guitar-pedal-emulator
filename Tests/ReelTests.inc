// Twin Deck, Drum Runner and Afterglow tests. Included by EngineTests.cpp (uses its helpers).
// Run with `PedalTests --reel`.

#include "../Source/Pedals/Afterglow.h"
#include "../Source/Pedals/DrumRunner.h"
#include "../Source/Pedals/TwinDeck.h"
#include "../Source/UI/PedalComponent.h"
#include "../Source/UI/PedalPanels.h"

namespace reeltest
{
using Knobs = pe::KnobValues;
using Signal = std::function<float (int)>;
constexpr double fs = 48000.0;

inline Signal impulse (int at = 2400) { return [at] (int i) { return i == at ? 0.5f : 0.0f; }; }
inline Signal tone (double hz, float amp = 0.2f) { return [=] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / fs); }; }
inline Signal silence() { return [] (int) { return 0.0f; }; }
inline juce::String num (double v, int d = 1) { return juce::String (v, d); }
inline float db (double x) { return juce::Decibels::gainToDecibels ((float) x, -160.0f); }

/** One pedal kept running over several calls. */
template <typename P>
struct Rig
{
    P pedal;
    int t = 0;
    explicit Rig (double tempo = 120.0) { pedal.prepare (fs, 512, 2); pedal.setTempo (tempo); }
    juce::AudioBuffer<float> run (const Knobs& k, double seconds, const Signal& input)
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
        return buf;
    }
};

/** Time in seconds of the largest sample in a range. */
inline double peakAt (const juce::AudioBuffer<float>& b, int ch, double from, double to)
{
    int best = (int) (from * fs);
    for (int i = best; i < juce::jmin (b.getNumSamples(), (int) (to * fs)); ++i)
        if (std::abs (b.getSample (ch, i)) > std::abs (b.getSample (ch, best)))
            best = i;
    return best / fs;
}
/** The centre of the energy between lo and hi (a reverb tail is a cluster of lines, not one). */
inline double centre (const juce::AudioBuffer<float>& b, double lo, double hi, int from, int to)
{
    double sum = 0.0, total = 0.0;
    for (double f = lo; f <= hi; f += 0.5)
    {
        const double m = toneMagnitude (b, 0, f, from, to);
        sum += m * m * f;
        total += m * m;
    }
    return sum / total;
}
inline void corners (const juce::String& id, const juce::String& name)
{
    const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
    juce::Random rnd (42);
    bool ok = true;
    float peak = 0.0f;
    for (int trial = 0; trial < 60; ++trial)
    {
        Knobs k {};
        for (size_t i = 0; i < info.knobs.size(); ++i)
            k[i] = trial == 0 ? 1.0f : trial == 1 ? 0.0f : (float) rnd.nextInt (3) * 0.5f;
        if (id == "twindeck")
            k[pe::TwinDeck::input] = k[pe::TwinDeck::output] = 0.5f; // +/-36 dB each would only measure the gain
        const auto b = runPedal (id, k, 1.5, [] (int i) { return 0.9f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
        ok = ok && allFiniteIn (b);
        peak = juce::jmax (peak, b.getMagnitude (0, b.getNumSamples()));
    }
    check (ok && peak < 20.0f, name + ": stable at 60 extreme settings (peak " + num (peak) + ")");
    for (double rate : { 44100.0, 96000.0, 192000.0 })
    {
        const auto b = runPedal (id, defaultsFor (id), 0.5, [] (int i) { return pluck (i); }, rate);
        ok = ok && allFiniteIn (b) && rmsOf (b, 0, 0, b.getNumSamples()) > 0.001f;
    }
    check (ok, name + ": works at 44.1, 96 and 192 kHz");
    const auto quiet = runPedal (id, defaultsFor (id), 1.0, silence());
    check (rmsOf (quiet, 0, 0, 48000) < 1e-5f, name + ": silent with no input");
    const auto start = juce::Time::getMillisecondCounterHiRes();
    runPedal (id, defaultsFor (id), 5.0, [] (int i) { return pluck (i); });
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    check (ms < 600.0, name + ": CPU " + num (ms / 50.0) + "% of one core in stereo");
}
} // namespace reeltest

static void twinDeckTests()
{
    using namespace reeltest;
    using T = pe::TwinDeck;
    std::cout << "Twin Deck\n";
    const auto base = defaultsFor ("twindeck");
    auto off = base;
    off[T::tapeOn] = off[T::doublerOn] = 0.0f;
    {
        const auto o = runPedal ("twindeck", off, 0.5, tone (440.0));
        check (std::abs (db (toneMagnitude (o, 0, 440.0, 12000, 24000) / 0.2)) < 0.1f, "Twin Deck: both halves off = unity");
    }
    auto only = off;
    only[T::tapeOn] = 1.0f;
    juce::StringArray levels;
    bool even = true;
    double thdLow = 0.0, thdHigh = 0.0;
    for (float s : { 0.0f, 0.35f, 0.7f, 1.0f })
    {
        only[T::saturation] = s;
        const auto o = runPedal ("twindeck", only, 0.6, tone (220.0));
        const auto level = db (rmsOf (o, 0, 14400, 28800) / (0.2 / std::sqrt (2.0)));
        levels.add (num (level));
        even = even && std::abs (level) < 7.0f;
        const double thd = toneMagnitude (o, 0, 660.0, 14400, 28800) / toneMagnitude (o, 0, 220.0, 14400, 28800);
        (s == 0.0f ? thdLow : thdHigh) = thd;
    }
    check (even, "Twin Deck: Saturation is volume compensated (" + levels.joinIntoString (" / ") + " dB)");
    check (thdHigh > 0.1 && thdLow < 0.01, "Twin Deck: 40 dB of it distorts (3rd harmonic " + num (100 * thdLow, 2) + "% -> " + num (100 * thdHigh) + "%)");
    {
        auto range = [&] (float voice)
        {
            auto k = only;
            k[T::saturation] = 0.3f;
            k[T::voice] = voice;
            const auto a = runPedal ("twindeck", k, 1.0, tone (220.0, 0.05f)), b = runPedal ("twindeck", k, 1.0, tone (220.0, 0.5f));
            return db (rmsOf (b, 0, 24000, 48000) / rmsOf (a, 0, 24000, 48000));
        };
        const float classic = range (0.0f), cassette = range (1.0f);
        check (cassette < classic - 3.0f, "Twin Deck: Cassette compresses more (20 dB in -> " + num (classic) + " / " + num (cassette) + " dB out)");
    }
    auto deck = off;
    deck[T::doublerOn] = 1.0f;
    deck[T::wobble] = 0.0f;
    for (auto [v, want] : { std::pair { 0.75f, 0.0387 }, std::pair { 1.0f, 0.5 } })
    {
        auto k = deck;
        k[T::lagTime] = v;
        k[T::blend] = 1.0f;
        const auto o = runPedal ("twindeck", k, 1.0, impulse (12000));
        const double t = peakAt (o, 0, 0.2, 1.0) - 0.25 - T::referenceSeconds;
        check (std::abs (t - want) < 0.0015, "Twin Deck: Lag Time " + num (v, 2) + " = " + num (1000 * t) + " ms");
    }
    {
        // through zero: with Invert and the decks level, the two cancel
        auto k = deck;
        k[T::lagTime] = (float) (0.5 * std::sqrt (0.3 / 3.3)); // lag = 0
        k[T::type] = 0.5f;
        const auto inv = runPedal ("twindeck", k, 0.6, tone (1000.0));
        k[T::type] = 0.0f;
        const auto sum = runPedal ("twindeck", k, 0.6, tone (1000.0));
        const float null = db (rmsOf (inv, 0, 14400, 28800) / rmsOf (sum, 0, 14400, 28800));
        check (null < -30.0f, "Twin Deck: the decks cancel in Invert at zero lag (" + num (null) + " dB)");
    }
    {
        auto k = deck;
        k[T::lagTime] = 0.9f;
        k[T::type] = 1.0f;
        const double lag = T::lagSeconds (0.9);
        const auto o = runPedal ("twindeck", k, 1.0, impulse (2400));
        const int at = (int) ((0.05 + T::referenceSeconds + 2.0 * lag) * fs);
        const float second = o.getMagnitude (0, at - 60, 120), other = o.getMagnitude (1, at - 60, 120);
        check (second > 0.1f && other < 0.02f, "Twin Deck: Bounce ping-pongs the second repeat to the left (" + num (second, 2) + " / " + num (other, 3) + ")");
        k[T::type] = 0.0f;
        k[T::wide] = 1.0f;
        const auto w = runPedal ("twindeck", k, 1.0, impulse (2400));
        check (std::abs (peakAt (w, 1, 0.0, 1.0) - peakAt (w, 0, 0.0, 1.0) - lag) < 0.001, "Twin Deck: Wide Stereo puts the reference left and the lag deck right");
        k[T::wide] = 0.0f;
        k[T::blend] = 1.0f;
        k[T::sync] = 1.0f;
        k[T::division] = pe::rotaryValue (1, 6);
        const auto s = runPedal ("twindeck", k, 1.0, impulse (12000));
        check (std::abs (peakAt (s, 0, 0.2, 1.0) - 0.253 - 0.25) < 0.001, "Twin Deck: Sync 1/8 at 120 bpm = 250 ms");
        // Auto Flange ignores Blend and Wobble
        k = deck;
        k[T::autoFlange] = 1.0f;
        const auto a = runPedal ("twindeck", k, 1.0, tone (700.0));
        k[T::blend] = 1.0f;
        k[T::wobble] = 1.0f;
        k[T::lagTime] = 1.0f;
        k[T::sync] = 1.0f;
        const auto b = runPedal ("twindeck", k, 1.0, tone (700.0));
        double diff = 0.0;
        for (int i = 0; i < 48000; ++i)
            diff = juce::jmax (diff, (double) std::abs (a.getSample (0, i) - b.getSample (0, i)));
        check (diff < 0.001, "Twin Deck: Auto Flange takes over Lag Time, Blend, Wobble and Sync");
    }
    corners ("twindeck", "Twin Deck");
}

static void drumRunnerTests()
{
    using namespace reeltest;
    using D = pe::DrumRunner;
    std::cout << "Drum Runner\n";
    auto base = defaultsFor ("drumrunner");
    base[D::mechanics] = base[D::repeats] = base[D::spring] = 0.0f;
    base[D::type] = 1.0f;
    base[D::wear] = 0.0f;
    base[D::lowCut] = 0.0f;
    for (auto [v, slow] : { std::pair { 0.0f, 0.4 }, std::pair { 1.0f, 4.0 } })
        for (int s = 0; s < 3; ++s)
        {
            auto k = base;
            k[D::time] = v;
            k[D::speed] = 0.5f * (float) s;
            const double want = slow / (1 << s);
            const auto o = runPedal ("drumrunner", k, want + 0.4, impulse (2400));
            const double t = peakAt (o, 0, 0.06, want + 0.4) - 0.05;
            check (std::abs (t - want) < 0.004, "Drum Runner: Time " + num (v, 0) + " at speed " + juce::String (s) + " = " + num (t, 3) + " s");
        }
    static constexpr double ratios[4][4] = { { 0.25, 0.5, 0.75, 1 }, { 1.0 / 6, 1.0 / 3, 2.0 / 3, 1 }, { 0.236, 0.382, 0.618, 1 }, { 0.3536, 0.5, 0.7071, 1 } };
    for (int s = 0; s < 4; ++s)
    {
        bool ok = true;
        juce::StringArray got;
        for (int h = 0; h < 4; ++h)
        {
            auto k = base;
            k[D::spacing] = (float) s / 3.0f;
            k[D::time] = 0.6990f; // 1 s
            for (int j = 0; j < 4; ++j)
                k[(size_t) (D::play1 + j)] = j == h ? 1.0f : 0.0f;
            const double t = peakAt (runPedal ("drumrunner", k, 1.3, impulse (2400)), 0, 0.06, 1.3) - 0.05;
            got.add (num (t, 3));
            ok = ok && std::abs (t - ratios[s][h]) < 0.004;
        }
        check (ok, "Drum Runner: spacing " + juce::String (s) + " heads at " + got.joinIntoString (" "));
    }
    {
        auto k = base;
        k[D::time] = 0.3f;
        const auto full = runPedal ("drumrunner", k, 1.0, impulse());
        k[D::play4] = 0.5f;
        const auto half = runPedal ("drumrunner", k, 1.0, impulse());
        const float d = db (half.getMagnitude (0, 4800, 43000) / full.getMagnitude (0, 4800, 43000));
        check (std::abs (d + 6.0f) < 0.3f, "Drum Runner: half playback is " + num (d) + " dB");
        k[D::play4] = 1.0f;
        k[D::pan4] = 0.0f;
        const auto left = runPedal ("drumrunner", k, 1.0, impulse());
        check (left.getMagnitude (0, 4800, 43000) > 0.1f && left.getMagnitude (1, 4800, 43000) < 0.001f, "Drum Runner: Pan moves a head to one side");
        // a head can feed back without being heard
        k = base;
        k[D::time] = 0.0f;
        k[D::repeats] = 0.6f;
        k[D::feed4] = 0.0f;
        const auto once = runPedal ("drumrunner", k, 1.5, impulse());
        k[D::feed1] = 1.0f;
        const auto more = runPedal ("drumrunner", k, 1.5, impulse());
        check (rmsOf (more, 0, 14400, 60000) > 5.0f * rmsOf (once, 0, 14400, 60000), "Drum Runner: a silent head can still feed back");
    }
    for (int t = 0; t < 3; ++t)
    {
        auto k = base;
        k[D::type] = 0.5f * (float) t;
        k[D::time] = 0.1f;
        k[D::repeats] = 0.45f;
        k[D::wear] = 0.3f;
        const auto calm = runPedal ("drumrunner", k, 12.0, [] (int i) { return i < 24000 ? pluck (i) : 0.0f; });
        k[D::repeats] = 1.0f;
        const auto wild = runPedal ("drumrunner", k, 12.0, [] (int i) { return i < 24000 ? pluck (i) : 0.0f; });
        const float a = rmsOf (calm, 0, 480000, 576000), b = rmsOf (wild, 0, 480000, 576000);
        check (a < 0.002f && b > 0.03f && b < 1.5f, "Drum Runner: type " + juce::String (t) + " fades at middling Repeats, oscillates at full (" + num (db (a)) + " / " + num (db (b)) + " dB)");
    }
    {
        // steadier with fresh mechanics
        auto pitchSpread = [&] (float mech)
        {
            auto k = base;
            k[D::mechanics] = mech;
            const auto o = runPedal ("drumrunner", k, 4.0, tone (1000.0));
            double on = toneMagnitude (o, 0, 1000.0, 96000, 192000), all = std::sqrt (2.0) * rmsOf (o, 0, 96000, 192000);
            return on / all;
        };
        const double fresh = pitchSpread (0.0f), old = pitchSpread (1.0f);
        check (fresh > 0.97 && old < fresh - 0.03, "Drum Runner: Mechanics makes the tape unsteady (" + num (fresh, 3) + " -> " + num (old, 3) + ")");
        auto k = base;
        k[D::spring] = 0.7f;
        k[D::echoLevel] = 0.0f;
        const auto o = runPedal ("drumrunner", k, 2.0, impulse());
        const float early = rmsOf (o, 0, 4800, 14400), late = rmsOf (o, 0, 72000, 96000);
        check (early > 0.0005f && late < 0.3f * early, "Drum Runner: the spring tank rings and dies away (" + num (db (early)) + " / " + num (db (late)) + " dB)");
    }
    {
        // looper: record 1 s with a click at 0.25 s, close, and hear it every second
        Rig<D> rig;
        auto k = base;
        k[D::echoLevel] = 0.0f;
        k[D::sos] = 1.0f;
        k[D::sosRepeats] = 1.0f;
        rig.run (k, 0.1, silence());
        auto press = k;
        press[D::splice] = 1.0f;
        const int start = rig.t;
        auto click = [start] (int i) { return i == start + 12000 ? 0.5f : 0.0f; };
        rig.run (press, 0.1, click);
        rig.run (k, 0.9, click);
        check (rig.pedal.getLoop().state == pe::runner::SpliceLoop::recording, "Drum Runner: Splice starts recording");
        rig.run (press, 0.1, silence());
        auto play = rig.run (k, 2.4, silence());
        check (std::abs (rig.pedal.getLoop().length / fs - 1.0) < 0.012, "Drum Runner: a second Splice closes the loop (" + num (rig.pedal.getLoop().length / fs, 3) + " s)");
        const double a = peakAt (play, 0, 0.0, 0.9), b = peakAt (play, 0, a + 0.5, a + 1.5);
        check (play.getMagnitude (0, 0, 43200) > 0.2f && std::abs (b - a - 1.0) < 0.012, "Drum Runner: the loop comes round every " + num (b - a, 3) + " s");
        const float one = play.getMagnitude (0, (int) (a * fs) - 50, 100), two = play.getMagnitude (0, (int) (b * fs) - 50, 100);
        k[D::infinite] = 1.0f;
        rig.run (k, 0.5, silence());
        const float x = rig.run (k, 1.0, silence()).getMagnitude (0, 0, 48000);
        rig.run (k, 5.0, silence());
        const float y = rig.run (k, 1.0, silence()).getMagnitude (0, 0, 48000);
        check (two < one && std::abs (x - y) < 0.01f * x, "Drum Runner: each pass wears the loop (" + num (one, 3) + " -> " + num (two, 3) + ") unless Infinite is on (" + num (x, 3) + " -> " + num (y, 3) + ")");
        k[D::pause] = 1.0f;
        rig.run (k, 4.0, silence());
        check (rig.run (k, 1.0, silence()).getMagnitude (0, 0, 48000) < 0.02f, "Drum Runner: Pause stops the loop");
        k[D::pause] = 0.0f;
        k[D::reverse] = 1.0f;
        rig.run (k, 4.0, silence());
        check (rig.run (k, 1.1, silence()).getMagnitude (0, 0, 52000) > 0.5f * y, "Drum Runner: it runs backwards too");
        press = k;
        press[D::splice] = 1.0f;
        rig.run (press, 0.2, silence());
        check (rig.pedal.getLoop().state == pe::runner::SpliceLoop::empty && rig.run (k, 1.1, silence()).getMagnitude (0, 0, 52000) < 0.001f, "Drum Runner: a third Splice clears it");
    }
    corners ("drumrunner", "Drum Runner");
}

static void afterglowTests()
{
    using namespace reeltest;
    using A = pe::Afterglow;
    std::cout << "Afterglow\n";
    auto base = defaultsFor ("afterglow");
    base[A::dryMix] = base[A::preDelay] = base[A::highCut] = base[A::lowCut] = 0.0f;
    base[A::glideTime] = 0.0f;
    auto noteThen = [] (double hz, int stop) { return [=] (int i) { return i < stop ? tone (hz) (i) : 0.0f; }; };
    {
        bool ok = true;
        for (int s = 0; s < 11; ++s)
            for (float v = 0.0f; v <= 1.0f; v += 0.01f)
            {
                const int p = juce::roundToInt (pe::glow::coreSemitones (v, pe::glow::scale, s));
                ok = ok && std::abs (p) <= 12 && ((pe::glow::scales[s] >> ((p + 12) % 12)) & 1);
            }
        check (ok && pe::glow::coreSemitones (0.0, 0, 0) == 15.0 && pe::glow::coreSemitones (1.0, 1, 0) == -12.0 && pe::glow::coreSemitones (0.5, 2, 3) == 0.0,
               "Afterglow: Size/Pitch ranges and all eleven scales");
    }
    for (int t = 0; t < 3; ++t)
    {
        juce::StringArray got;
        double previous = 0.0;
        bool rising = true;
        for (float len : { 0.0f, 0.45f, 0.7f })
        {
            auto k = base;
            k[A::texture] = 0.5f * (float) t;
            k[A::length] = len;
            const auto o = runPedal ("afterglow", k, 7.0, [] (int i) { return i < 4800 ? 0.4f * (float) (((i * 7919) % 1000) / 500.0 - 1.0) : 0.0f; });
            const double a = db (rmsOf (o, 0, 60000, 84000)), b = db (rmsOf (o, 0, 156000, 180000));
            const double rt = a < -100.0 ? 0.5 : 60.0 * 2.0 / juce::jmax (0.05, a - b);
            got.add (num (rt));
            rising = rising && rt > previous;
            previous = rt;
        }
        check (rising, "Afterglow: texture " + juce::String (t) + " decay grows with Length (RT60 " + got.joinIntoString (" / ") + " s)");
    }
    {
        // time for half the energy to arrive: Dense is quick, Diffuse blooms
        auto bloom = [&] (float texture)
        {
            auto k = base;
            k[A::texture] = texture;
            const auto o = runPedal ("afterglow", k, 3.0, impulse (0));
            double total = 0.0, sum = 0.0;
            for (int i = 0; i < o.getNumSamples(); ++i) total += o.getSample (0, i) * o.getSample (0, i);
            int i = 0;
            while (sum < 0.25 * total) { sum += o.getSample (0, i) * o.getSample (0, i); ++i; }
            return i / fs;
        };
        const double dense = bloom (0.5f), diffuse = bloom (1.0f);
        check (diffuse > 1.4 * dense, "Afterglow: Diffuse builds slower than Dense (" + num (1000 * dense, 0) + " / " + num (1000 * diffuse, 0) + " ms)");
    }
    {
        // audio already in the core changes pitch with Size/Pitch, in half steps
        Rig<A> rig;
        auto k = base;
        k[A::length] = 0.9f;
        k[A::quantize] = 0.5f;
        rig.run (k, 2.0, noteThen (440.0, 80000));
        k[A::hold] = 1.0f;
        k[A::holdMode] = 1.0f;
        const auto same = rig.run (k, 1.0, silence());
        k[A::size] = 0.0f;
        rig.run (k, 0.5, silence());
        const auto up = rig.run (k, 1.0, silence());
        const double f0 = centre (same, 410, 470, 0, 48000), f1 = centre (up, 820, 940, 0, 48000);
        check (std::abs (f1 / f0 - 2.0) < 0.02, "Afterglow: full left lifts a held 440 Hz tail an octave (" + num (f0) + " -> " + num (f1) + " Hz)");
        const float a = rmsOf (up, 0, 0, 48000);
        rig.run (k, 15.0, tone (300.0)); // Freeze ignores new notes
        const auto late = rig.run (k, 1.0, silence());
        const double leak = toneMagnitude (late, 0, 300.0, 0, 48000);
        check (std::abs (db (rmsOf (late, 0, 0, 48000) / a)) < 3.0f && leak < 0.002, "Afterglow: Freeze holds for 15 s and ignores new notes (" + num (db (rmsOf (late, 0, 0, 48000) / a)) + " dB)");
        k[A::holdMode] = 0.0f;
        rig.run (k, 2.0, tone (300.0));
        const auto added = rig.run (k, 1.0, silence());
        check (toneMagnitude (added, 0, 300.0, 0, 48000) + toneMagnitude (added, 0, 299.0, 0, 48000) > 0.01, "Afterglow: Infinite adds them");
    }
    for (float type : { 0.0f, 1.0f })
    {
        auto k = base;
        k[A::length] = 0.7f;
        k[A::shimmer] = 1.0f;
        k[A::shimmerType] = type;
        const auto o = runPedal ("afterglow", k, 6.0, noteThen (330.0, 48000));
        auto band = [&] (double f) { double m = 0.0; for (double d = -8.0; d <= 8.0; d += 1.0) m += toneMagnitude (o, 0, f + d, 96000, 192000); return m; };
        const double root = band (330), oct = band (660), two = band (1320);
        if (type < 0.5f)
            check (oct > 0.3 * root && two < 0.1 * oct, "Afterglow: Input shimmer adds one octave (" + num (oct / root, 2) + ", next " + num (two / oct, 3) + ")");
        else
            check (oct > 0.1 * root && two > 0.1 * root, "Afterglow: Regen shimmer keeps climbing (" + num (oct / root, 2) + ", next " + num (two / oct, 2) + ")");
    }
    {
        auto bright = [&] (Knobs k, double f) { const auto o = runPedal ("afterglow", k, 2.0, noteThen (f, 60000)); return rmsOf (o, 0, 24000, 60000); };
        auto k = base;
        const float open = bright (k, 4000.0);
        k[A::highCut] = 0.5f;
        const float regen = bright (k, 4000.0);
        k[A::filterType] = 1.0f;
        const float low = bright (k, 7600.0) / bright (base, 7600.0);
        check (regen < 0.6f * open && db (low) < -30.0f, "Afterglow: High Cut works in both places (Regen " + num (db (regen / open)) + " dB, 24 dB/oct at two octaves " + num (db (low)) + " dB)");
        const double cut = A::cutHz (0.5);
        const float flat = bright (k, cut);
        k[A::resonance] = 1.0f;
        check (bright (k, cut) > 2.0f * flat, "Afterglow: Resonance peaks at the cutoff");
        k = base;
        const float plain = bright (k, 80.0);
        k[A::lowCut] = 0.8f;
        check (bright (k, 80.0) < 0.1f * plain, "Afterglow: Low Cut");
    }
    {
        Rig<A> rig;
        auto k = base;
        k[A::quantize] = 0.5f;
        k[A::sequencer] = 1.0f;
        k[A::seqRate] = pe::rotaryValue (2, 6); // quarters at 120: 0.5 s
        for (int i = 0; i < 8; ++i)
            k[(size_t) (A::step1 + i)] = 0.0f;
        auto at = [] (double semis) { return (float) (0.06 + 0.94 * (0.5 + semis / 24.0)); };
        k[A::step1] = at (0.0);
        k[A::step1 + 2] = at (7.0);
        k[A::step1 + 5] = at (-5.0);
        juce::StringArray heard;
        rig.run (k, 0.25, silence());
        for (int i = 0; i < 4; ++i)
        {
            heard.add (juce::String (juce::roundToInt (rig.pedal.currentPitch())));
            rig.run (k, 0.5, silence());
        }
        check (heard.joinIntoString (" ") == "0 7 -5 0", "Afterglow: the sequencer skips steps that are off (" + heard.joinIntoString (" ") + ")");
        k[A::sequencer] = 0.0f;
        k[A::modDepth] = 1.0f;
        k[A::modTarget] = 0.5f;
        double lo = 99.0, hi = -99.0;
        for (int i = 0; i < 100; ++i)
        {
            rig.run (k, 0.05, silence());
            lo = juce::jmin (lo, rig.pedal.currentPitch());
            hi = juce::jmax (hi, rig.pedal.currentPitch());
        }
        check (lo < -10.0 && hi > 10.0, "Afterglow: MOD on Pitch sweeps the whole range (" + num (lo) + " .. " + num (hi) + " st)");
    }
    {
        auto level = [&] (Knobs k) { const auto o = runPedal ("afterglow", k, 3.0, [] (int i) { return pluck (i); }); return db (rmsOf (o, 0, 48000, 144000)); };
        const float dry = db (rmsOf (runPedal ("afterglow", [&] { auto k = base; k[A::reverbMix] = 0.0f; k[A::dryMix] = 0.5f; return k; }(), 3.0, [] (int i) { return pluck (i); }), 0, 48000, 144000));
        juce::StringArray got;
        bool ok = true;
        for (float t : { 0.0f, 0.5f, 1.0f })
        {
            auto k = base;
            k[A::texture] = t;
            const float l = level (k) - dry;
            ok = ok && l > -14.0f && l < 3.0f;
            got.add (num (l));
        }
        check (ok, "Afterglow: reverb level at noon re dry, by texture: " + got.joinIntoString (" / ") + " dB");
        for (auto [knob, sw] : { std::pair { A::glimmer, A::enhance }, std::pair { A::drive, A::drivePosition } })
            for (float s : { 0.0f, 1.0f })
            {
                auto k = base;
                k[(size_t) knob] = 0.8f;
                k[(size_t) sw] = s;
                const float d = level (k) - level (base);
                check (std::abs (d) < 9.0f, "Afterglow: " + A::makeInfo().knobs[(size_t) knob].name + " " + A::makeInfo().knobs[(size_t) sw].positionNames[s > 0.5f ? 2 : 0] + " keeps its level (" + num (d) + " dB)");
            }
    }
    corners ("afterglow", "Afterglow");
}

/** which: empty = everything, or one pedal's id (so they can run side by side). */
static void reelTests (const juce::String& which = {})
{
    std::cout << "40 controls per pedal\n";
    bool fits = true;
    for (const auto& t : pe::getPedalTypes())
        fits = fits && t.info.knobs.size() <= (size_t) pe::kKnobsPerPedal;
    check (fits && pe::TwinDeck::makeInfo().knobs.size() == (size_t) pe::TwinDeck::numControls
               && pe::DrumRunner::makeInfo().knobs.size() == (size_t) pe::DrumRunner::numControls
               && pe::Afterglow::makeInfo().knobs.size() == (size_t) pe::Afterglow::numControls, "every control has a parameter");
    check (pe::TwinDeck::makeInfo().menuNote == "Deco-style" && pe::DrumRunner::makeInfo().menuNote == "Volante-style"
               && pe::Afterglow::makeInfo().menuNote == "NightSky-style", "the Add Pedal menu says what each is modelled on");
    bool explained = true;
    for (const auto* id : { "twindeck", "drumrunner", "afterglow" })
    {
        for (const auto& k : pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info.knobs)
            explained = explained && k.help.isNotEmpty();
        for (const auto& l : pe::findPanelDesign (id)->lamps)
            explained = explained && l.tip.isNotEmpty();
    }
    check (explained, "every control and light on the three panels has hover help");
    {
        // the lit head buttons: a click = off / on, holding one = half / full
        PedalProcessor p;
        p.addPedal (pe::findPedalType ("drumrunner"));
        auto* param = p.apvts.getParameter ("s1_k12"); // Play 1
        pe::LitPushButton button (*param, true, juce::Colours::green, juce::Colours::orange);
        button.setSize (34, 34);
        button.setTooltip ("Playback 1");
        auto event = [&button]
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { 17.0f, 17.0f }, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                     &button, &button, now, { 17.0f, 17.0f }, now, 1, false);
        };
        juce::StringArray seen;
        auto note = [&] { seen.add (param->getCurrentValueAsText()); };
        note();
        button.mouseDown (event()); button.mouseUp (event()); note();
        button.mouseDown (event());
        const auto before = param->getValue();
        for (int i = 0; i < 60 && juce::exactlyEqual (param->getValue(), before); ++i) // until the hold registers (0.6 s; more on a busy machine)
        {
            juce::Timer::callPendingTimersSynchronously();
            juce::Thread::sleep (50);
        }
        button.mouseUp (event()); note();
        const auto tip = button.getTooltip();
        button.mouseDown (event()); button.mouseUp (event()); note();
        button.mouseDown (event()); button.mouseUp (event()); note();
        check (seen.joinIntoString (" ") == "Off Full Half Off Half", "head buttons: click, hold, click, click = " + seen.joinIntoString (" "));
        check (tip == "Playback 1: half", "their hover help ends with the current state (" + tip + ")");
    }
    PedalProcessor q;
    q.addPedal (pe::findPedalType ("afterglow"));
    check (q.apvts.getParameter ("s8_k40") != nullptr && q.apvts.getParameter ("s1_k36")->getName (100) == "1 Afterglow: 36 Step 8",
           "automation name: " + q.apvts.getParameter ("s1_k36")->getName (100));
    if (which.isEmpty() || which == "twindeck")
        twinDeckTests();
    if (which.isEmpty() || which == "drumrunner")
        drumRunnerTests();
    if (which.isEmpty() || which == "afterglow")
        afterglowTests();
}
