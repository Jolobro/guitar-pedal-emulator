// Line 6 DL4 tests. Included by EngineTests.cpp after ReelTests.inc (uses its helpers).
// Run with `PedalTests --dl4`.

#include "../Source/Pedals/Line6DL4.h"

namespace dl4test
{
using namespace reeltest;
using P = pe::Line6DL4;
inline const juce::String id = "line6dl4";

/** Knob settings for a model, wherever it sits on the dials. */
inline Knobs knobsFor (int m)
{
    auto k = defaultsFor (id);
    for (int b = 0; b < pe::dl4::numBanks; ++b)
        for (int i = 0; i < pe::dl4::numPositions; ++i)
            if (pe::dl4::modelAt (b, i) == m)
            {
                k[P::bank] = (float) b;
                k[P::model] = pe::rotaryValue (i, pe::dl4::numPositions);
                return k;
            }
    jassertfalse;
    return k;
}
inline float timeFor (int m, double seconds)
{
    const double lo = pe::dl4::minSeconds (m), hi = pe::dl4::maxSeconds (m);
    return (float) (m == pe::dl4::adt ? seconds / hi : std::log (seconds / lo) / std::log (hi / lo));
}
template <typename R>
void press (R& rig, Knobs k, int which, const Signal& s)
{
    k[(size_t) which] = 1.0f;
    rig.run (k, 0.0107, s);
}
} // namespace dl4test

/** The tests come in four independent parts, so they can run side by side. */
static void dl4Tests (int part)
{
    using namespace dl4test;
    namespace d = pe::dl4;
    std::cout << "Line 6 DL4, part " << part << "\n";
    if (part == 0)
    {
    check (P::makeInfo().knobs.size() == (size_t) P::numControls, "DL4: a knob for every control");
    {
        bool seen[d::numModels] {};
        for (int b = 0; b < d::numBanks; ++b)
            for (int i = 0; i < d::numPositions; ++i)
                seen[d::modelAt (b, i)] = true;
        check (std::all_of (std::begin (seen), std::end (seen), [] (bool s) { return s; }), "DL4: the dials reach all " + juce::String ((int) d::numModels) + " models");
        check (d::modelAt (d::originalBank, 2) == d::echoPlatter, "DL4: Echo Platter sits where Rhythmic Delay was");
    }

    // ---- every model: an echo comes back, no runaway level, silence stays silent
    juce::StringArray levels, silentOnes, wild, noisy;
    for (int m = 0; m < d::numModels; ++m)
    {
        auto k = knobsFor (m);
        k[P::time] = timeFor (m, m == d::adt ? 0.1 : 0.3);
        k[P::mix] = 1.0f;
        if (m == d::multiHead) k[P::tweak] = k[P::tweez] = 0.6f;
        if (m == d::looper) k[P::mix] = 0.5f, k[P::tweez] = 1.0f;
        const auto o = runPedal (id, k, 4.0, [] (int i) { return pluck (i); });
        const auto dry = runPedal ("cleanboost", Knobs {}, 4.0, [] (int i) { return pluck (i); });
        const float level = db (rmsOf (o, 0, 96000, 192000) / rmsOf (dry, 0, 96000, 192000));
        levels.add (juce::String (d::modelName (m)) + " " + num (level));
        if (! allFiniteIn (o) || level < -16.0f || level > 9.0f)
            wild.add (d::modelName (m));
        const auto quiet = runPedal (id, k, 0.5, silence());
        if (rmsOf (quiet, 0, 0, 24000) > 1.0e-6f)
            noisy.add (d::modelName (m));
    }
    std::cout << "        all-wet level re dry, dB: " << levels.joinIntoString (", ") << "\n";
    check (wild.isEmpty(), "DL4: every model's delay is about as loud as the playing" + (wild.isEmpty() ? juce::String() : " - not " + wild.joinIntoString (", ")));
    check (noisy.isEmpty(), "DL4: silent with no input" + (noisy.isEmpty() ? juce::String() : " - not " + noisy.joinIntoString (", ")));

    }
    if (part == 1)
    {
    // ---- delay times
    {
        juce::StringArray off;
        for (int m : { (int) d::digital, (int) d::echoPlatter, (int) d::tubeEcho, (int) d::tapeEcho, (int) d::analogEcho, (int) d::loRes, (int) d::sweepEcho, (int) d::ducked, (int) d::heliosphere,
                       (int) d::transistor, (int) d::adriatic, (int) d::pitchEcho, (int) d::harmony, (int) d::vintageDigital, (int) d::elephantMan })
        {
            auto k = knobsFor (m);
            k[P::time] = timeFor (m, 0.4);
            k[P::repeats] = 0.0f;
            k[P::tweak] = m == d::heliosphere ? 0.0f : 0.5f;
            k[P::mix] = 1.0f;
            if (m == d::tubeEcho || m == d::echoPlatter || m == d::elephantMan) k[P::tweak] = 0.0f;
            if (m == d::transistor || m == d::adriatic || m == d::vintageDigital) k[P::tweez] = 0.0f;
            const double t = peakAt (runPedal (id, k, 1.0, impulse (4800)), 0, 0.12, 1.0) - 0.1;
            if (std::abs (t - 0.4) > 0.006)
                off.add (juce::String (d::modelName (m)) + " " + num (1000 * t) + " ms");
        }
        check (off.isEmpty(), "DL4: Delay Time is right" + (off.isEmpty() ? juce::String() : " - not " + off.joinIntoString (", ")));
    }
    {
        auto k = knobsFor (d::digital);
        k[P::sync] = 1.0f;
        k[P::time] = 4.0f / 11.0f;
        k[P::mix] = 1.0f;
        const double t = peakAt (runPedal (id, k, 1.0, impulse (4800)), 0, 0.12, 1.0) - 0.1;
        check (std::abs (t - 0.375) < 0.001, "DL4: Sync, dotted eighth at 120 bpm = " + num (1000 * t) + " ms");
    }
    {
        Rig<P> r;
        auto k = knobsFor (d::digital);
        k[P::mix] = 1.0f;
        for (int i = 0; i < 4; ++i)
        {
            press (r, k, P::switchTap, silence());
            r.run (k, 0.6 - 0.0107, silence());
        }
        const auto o = r.run (k, 1.0, impulse (r.t + 4800));
        const double t = peakAt (o, 0, 0.12, 1.0) - 0.1;
        check (std::abs (t - 0.6) < 0.012, "DL4: tapping every 600 ms = " + num (1000 * t) + " ms");
        k[P::time] = timeFor (d::digital, 0.25);
        r.run (k, 1.0, silence());
        const double after = peakAt (r.run (k, 1.0, impulse (r.t + 4800)), 0, 0.12, 1.0) - 0.1;
        check (std::abs (after - 0.25) < 0.001, "DL4: moving Delay Time takes over from the taps");
    }

    // ---- what single models are for
    {
        auto k = knobsFor (d::multiHead);
        k[P::time] = timeFor (d::multiHead, 0.8);
        k[P::repeats] = 0.0f;
        k[P::mix] = 1.0f;
        k[P::tweak] = 0.6f; // 1+2
        k[P::tweez] = 1.0f; // 4
        const auto o = runPedal (id, k, 1.2, impulse (4800));
        auto hit = [&] (double t) { return o.getMagnitude (0, (int) ((0.1 + t - 0.006) * fs), 576); };
        check (hit (0.2) > 0.02f && hit (0.4) > 0.02f && hit (0.6) < 0.002f && hit (0.8) > 0.02f, "DL4: Multi-Head plays heads 1, 2 and 4 at quarters of the time");
        k[P::tweak] = k[P::tweez] = 0.0f;
        check (rmsOf (runPedal (id, k, 1.0, impulse (4800)), 0, 0, 48000) < 1.0e-6f, "DL4: Multi-Head with every head off is silent");
    }
    {
        auto k = knobsFor (d::pingPong);
        k[P::time] = timeFor (d::pingPong, 0.3);
        k[P::mix] = k[P::tweez] = 1.0f;
        const auto o = runPedal (id, k, 1.0, impulse (4800));
        const int a = (int) (0.4 * fs), b = (int) (0.7 * fs);
        check (o.getMagnitude (0, a - 48, 96) > 0.1f && o.getMagnitude (1, a - 48, 96) < 0.001f && o.getMagnitude (1, b - 48, 96) > 0.1f && o.getMagnitude (0, b - 48, 96) < 0.001f,
               "DL4: Ping Pong goes left then right, evenly at noon");
        k[P::tweez] = 0.0f;
        const auto mono = runPedal (id, k, 1.0, impulse (4800));
        check (std::abs (mono.getSample (0, a) - mono.getSample (1, a)) < 1.0e-6f, "DL4: Ping Pong with Spread down is mono");
    }
    {
        // Reverse: a rising sweep comes back falling
        auto k = knobsFor (d::reverse);
        k[P::time] = timeFor (d::reverse, 0.5);
        k[P::repeats] = k[P::tweez] = 0.0f;
        k[P::mix] = 1.0f;
        auto chirp = [] (int i) { const double t = std::fmod (i / fs, 0.5); return 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * (300.0 * t + 700.0 * t * t)); };
        const auto o = runPedal (id, k, 1.5, chirp);
        auto crossings = [&] (double from, double to) { int c = 0; for (int i = (int) (from * fs); i < (int) (to * fs); ++i) c += (o.getSample (0, i) > 0) != (o.getSample (0, i + 1) > 0); return c / (to - from) / 2.0; };
        const double early = crossings (0.55, 0.65), late = crossings (0.85, 0.95);
        check (early > late * 1.5, "DL4: Reverse plays a rising sweep falling (" + num (early, 0) + " -> " + num (late, 0) + " Hz)");
    }
    for (int m : { (int) d::dynamic, (int) d::ducked })
    {
        auto k = knobsFor (m);
        k[P::time] = timeFor (m, 0.25);
        k[P::repeats] = 0.8f;
        k[P::mix] = 1.0f;
        k[P::tweak] = 0.4f;
        k[P::tweez] = m == d::dynamic ? 1.0f : 0.3f;
        const auto o = runPedal (id, k, 4.0, [] (int i) { return i < 96000 ? 0.3f * (float) std::sin (0.05 * i) : 0.0f; });
        const float during = db (rmsOf (o, 0, 72000, 96000)), after = db (rmsOf (o, 0, 124800, 144000));
        check (after > during + 9.0f, "DL4: " + juce::String (d::modelName (m)) + " ducks while you play (" + num (during) + " dB, then " + num (after) + ")");
    }
    {
        auto k = knobsFor (d::autoVolume);
        k[P::mix] = 0.0f;
        k[P::tweez] = 0.8f; // about 1 s
        const auto o = runPedal (id, k, 3.0, [] (int i) { return i < 24000 ? 0.0f : 0.3f * (float) std::sin (0.05 * i); });
        const float early = db (rmsOf (o, 0, 26400, 31200)), late = db (rmsOf (o, 0, 120000, 134400));
        check (late > early + 15.0f && late > -15.0f, "DL4: Auto-Volume swells in (" + num (early) + " -> " + num (late) + " dB)");
    }
    {
        // Pitch Echo: +5 semitones, then +10
        auto k = knobsFor (d::pitchEcho);
        k[P::time] = timeFor (d::pitchEcho, 0.5);
        k[P::repeats] = 0.9f;
        k[P::mix] = 1.0f;
        k[P::tweak] = 18.0f / 26.0f;
        const auto o = runPedal (id, k, 2.0, [] (int i) { return i < 21600 ? 0.3f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 330.0 * i / fs) : 0.0f; });
        auto top = [&] (double from, double to) { double best = 0, at = 0; for (double f = 300; f < 800; f += 1.0) if (const double q = toneMagnitude (o, 0, f, (int) (from * fs), (int) (to * fs)); q > best) best = q, at = f; return at; };
        const double one = top (0.6, 0.9), two = top (1.1, 1.4);
        check (std::abs (one / 440.5 - 1.0) < 0.012 && std::abs (two / 588.0 - 1.0) < 0.015, "DL4: Pitch Echo climbs a fourth each time (330 -> " + num (one, 0) + " -> " + num (two, 0) + " Hz)");
        // Harmony: A over A major = C#, B = D
        bool ok = true;
        juce::StringArray heard;
        for (auto [in, want] : { std::pair { 220.0, 277.2 }, std::pair { 246.94, 293.7 } })
        {
            auto h = knobsFor (d::harmony);
            h[P::time] = timeFor (d::harmony, 0.3);
            h[P::repeats] = h[P::tweak] = h[P::tweez] = 0.0f;
            h[P::mix] = 1.0f;
            const auto b = runPedal (id, h, 1.5, tone (in));
            double best = 0, at = 0;
            for (double f = 200; f < 400; f += 0.5) if (const double q = toneMagnitude (b, 0, f, 48000, 72000); q > best) best = q, at = f;
            ok = ok && std::abs (at / want - 1.0) < 0.01;
            heard.add (num (at));
        }
        check (ok, "DL4: Harmony adds diatonic thirds in A major (A -> C#, B -> D: " + heard.joinIntoString (", ") + " Hz)");
        check (d::harmonySemis (60, 0, false, -2) == -3 && d::harmonySemis (71, 0, false, 2) == 3 && d::harmonySemis (69, 9, true, 2) == 3, "DL4: harmony steps across the octave");
    }
    {
        juce::String three, five;
        for (int i = 0; i < 8; ++i) three << (d::euclid (i, 3, 0) ? "x" : "."), five << (d::euclid (i, 5, 0) ? "x" : ".");
        check (three == "x..x..x." && five.retainCharacters ("x").length() == 5, "DL4: Euclidean fills " + three + " and " + five);
        auto k = knobsFor (d::euclidean);
        k[P::time] = timeFor (d::euclidean, 0.1);
        k[P::repeats] = 0.0f;
        k[P::mix] = 1.0f;
        k[P::tweak] = 2.5f / 8.0f;
        k[P::tweez] = 0.0f;
        const auto o = runPedal (id, k, 1.5, impulse (4800));
        juce::String got;
        for (int i = 0; i < 8; ++i)
            got << (o.getMagnitude (0, (int) ((0.1 + 0.1 * (i + 1) - 0.004) * fs), 384) > 0.05f ? "x" : ".");
        check (got == three, "DL4: ... and that's what you hear (" + got + ")");
    }
    {
        auto k = knobsFor (d::loRes);
        k[P::mix] = 1.0f;
        k[P::tweak] = 1.0f;
        auto dirt = [&] (float v) { k[P::tweez] = v; const auto o = runPedal (id, k, 1.0, tone (440.0)); const double f = toneMagnitude (o, 0, 440.0, 24000, 48000) / std::sqrt (2.0), r = rmsOf (o, 0, 24000, 48000); return db (std::sqrt (juce::jmax (1e-12, r * r - f * f)) / r); };
        k[P::repeats] = 0.0f;
        const float six = dirt (0.0f), full = dirt (1.0f);
        check (six > full + 12.0f, "DL4: Lo Res at 6 bits is gritty (" + num (six) + " dB of dirt, " + num (full) + " at 24)");
    }

    }
    if (part == 2)
    {
    // ---- the looper
    {
        Rig<P> r;
        auto k = knobsFor (d::looper);
        k[P::tweez] = 0.0f; // pre-echo off
        k[P::mix] = 0.5f;
        const auto note = tone (400.0);
        // (the loop isn't a whole number of cycles, so look between its joins)
        const auto hz = [] (const juce::AudioBuffer<float>& b, double f)
        {
            double best = 0.0;
            for (int at = 0; at + 9600 <= b.getNumSamples(); at += 4800)
                best = juce::jmax (best, toneMagnitude (b, 0, f, at, at + 9600));
            return best;
        };
        press (r, k, P::switchA, note);
        r.run (k, 1.0, note);
        press (r, k, P::switchB, note); // still playing as the loop closes
        r.run (k, 0.05, note);
        r.run (k, 0.05, silence());
        auto o = r.run (k, 1.5, silence());
        check (std::abs (r.pedal.getLoop().seconds() - 1.011) < 0.012 && std::abs (db (hz (o, 400.0) / 0.2)) < 0.7f, "DL4: records " + num (r.pedal.getLoop().seconds(), 2) + " s and loops it at unity with MIX at noon");
        float jump = 0.0f;
        for (int i = 1; i < o.getNumSamples(); ++i)
            jump = juce::jmax (jump, std::abs (o.getSample (0, i) - o.getSample (0, i - 1)));
        check (jump < 0.05f, "DL4: the loop's join doesn't click (largest step " + num (jump, 3) + ")");
        press (r, k, P::switchTap, silence());
        r.run (k, 0.6, silence());
        o = r.run (k, 1.0, silence());
        check (hz (o, 200.0) > 20.0 * hz (o, 400.0), "DL4: half speed is an octave down");
        press (r, k, P::switchTap, silence()); // back
        r.run (k, 0.6, silence());
        press (r, k, P::switchTap, silence());
        r.run (k, 0.1, silence());
        press (r, k, P::switchTap, silence());
        r.run (k, 0.1, silence());
        check (r.pedal.getLoop().isReverse() && ! r.pedal.getLoop().isHalf(), "DL4: two quick taps = reverse at normal speed");
        r.run (k, 0.6, silence());
        press (r, k, P::switchB, silence());
        r.run (k, 0.05, silence());
        check (rmsOf (r.run (k, 0.5, silence()), 0, 0, 24000) < 1.0e-6f, "DL4: Play / Stop stops it");
        press (r, k, P::switchC, silence());
        o = r.run (k, 1.8, silence());
        check (rmsOf (o, 0, 4800, 38400) > 0.1f && rmsOf (o, 0, 57600, 86400) < 1.0e-5f, "DL4: Play Once plays it once");
        // overdub: the new layer goes in, the old one drops a little
        press (r, k, P::switchB, silence());
        r.run (k, 0.1, silence());
        press (r, k, P::switchA, silence());
        r.run (k, 1.0, tone (1000.0, 0.1f));
        press (r, k, P::switchA, silence());
        r.run (k, 0.3, silence());
        o = r.run (k, 1.0, silence());
        const float old = db (hz (o, 400.0) / 0.2);
        check (hz (o, 1000.0) > 0.07 && old < -0.4f && old > -2.5f, "DL4: overdubs, and the old layer drops " + num (old) + " dB a pass");
        auto other = knobsFor (d::tapeEcho);
        r.run (other, 0.3, silence());
        check (hz (r.run (other, 0.5, silence()), 400.0) > 0.1, "DL4: the loop plays on when you turn to another model");
    }
    {
        Rig<P> r;
        auto k = knobsFor (d::looper);
        press (r, k, P::switchA, tone (300.0));
        r.run (k, 15.0, tone (300.0));
        check (std::abs (r.pedal.getLoop().seconds() - 14.0) < 0.01 && r.pedal.getLoop().state == d::Looper::playing, "DL4: the original's loop closes itself at 14 s");
        press (r, k, P::switchB, silence());
        r.run (k, 0.1, silence());
        press (r, k, P::switchTap, silence());
        press (r, k, P::switchA, tone (300.0));
        r.run (k, 29.0, tone (300.0));
        press (r, k, P::switchA, silence());
        check (std::abs (r.pedal.getLoop().seconds() - 14.0) < 0.01, "DL4: ... and holds 28 s recorded at half speed");
        Rig<P> tiny;
        press (tiny, k, P::switchA, silence());
        tiny.run (k, 0.0107, silence());
        press (tiny, k, P::switchA, silence());
        check (allFiniteIn (tiny.run (k, 0.5, tone (300.0))) && tiny.pedal.getLoop().state == d::Looper::empty, "DL4: a double press by accident leaves no loop");
    }

    }
    if (part == 3)
    {
    // ---- extremes: every model at random corners, then the dial spun while playing
    {
        juce::Random rnd (9);
        juce::StringArray bad;
        float peak = 0.0f, slowest = 0.0f;
        juce::String slowName;
        for (int m = 0; m < d::numModels; ++m)
        {
            for (int trial = 0; trial < 8; ++trial)
            {
                auto k = knobsFor (m);
                for (int p : { (int) P::time, (int) P::repeats, (int) P::tweak, (int) P::tweez, (int) P::mix })
                    k[(size_t) p] = trial == 0 ? 1.0f : trial == 1 ? 0.0f : (float) rnd.nextInt (3) * 0.5f;
                if (trial >= 2) k[P::repeats] = 1.0f;
                const auto o = runPedal (id, k, 3.0, [] (int i) { return 0.9f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
                peak = juce::jmax (peak, o.getMagnitude (0, o.getNumSamples()));
                if (! allFiniteIn (o) || o.getMagnitude (0, o.getNumSamples()) > 6.0f)
                    bad.addIfNotAlreadyThere (d::modelName (m));
            }
            const auto start = juce::Time::getMillisecondCounterHiRes();
            runPedal (id, knobsFor (m), 3.0, [] (int i) { return pluck (i); });
            const auto cpu = (float) ((juce::Time::getMillisecondCounterHiRes() - start) / 30.0);
            if (cpu > slowest) slowest = cpu, slowName = d::modelName (m);
        }
        check (bad.isEmpty(), "DL4: stable with Repeats at full (peak " + num (peak) + ")" + (bad.isEmpty() ? juce::String() : " - not " + bad.joinIntoString (", ")));
        check (slowest < 12.0f, "DL4: CPU at most " + num (slowest) + "% of one core (" + slowName + ")");
        Rig<P> r;
        bool ok = true;
        for (int i = 0; i < 400; ++i)
        {
            auto k = defaultsFor (id);
            for (int p = 0; p < P::numControls; ++p)
                k[(size_t) p] = rnd.nextFloat();
            ok = ok && allFiniteIn (r.run (k, 0.03, [] (int s) { return pluck (s); }));
        }
        check (ok, "DL4: survives every control thrown around");
        for (double rate : { 44100.0, 96000.0, 192000.0 })
            ok = ok && allFiniteIn (runPedal (id, defaultsFor (id), 0.5, [] (int i) { return pluck (i); }, rate));
        check (ok, "DL4: works at 44.1, 96 and 192 kHz");
    }
    }
}
