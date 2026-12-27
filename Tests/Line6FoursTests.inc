// Line 6 MM4, FM4, DM4 and AM4 tests. Included by EngineTests.cpp after DL4Tests.inc.
// Run with `PedalTests --fours [part]`: 0 MM4, 1 FM4, 2 DM4, 3 AM4.

#include "../Source/Pedals/CircuitKit.h"
#include "../Source/Pedals/Line6AM4.h"
#include "../Source/Pedals/Line6FM4.h"
#include "../Source/Pedals/Line6MM4.h"

namespace fourstest
{
using namespace reeltest;
inline Knobs knobsFor (const juce::String& id, int m)
{
    auto k = defaultsFor (id);
    k[0] = pe::rotaryValue (pe::l6::positionOf (m), pe::l6::numModels);
    return k;
}
/** Loudness of every model at its defaults, bad values, silence, extremes and speed. */
inline void everyModel (const juce::String& id, const juce::String& name, const char* const* names, float lo, float hi, float peakLimit, float cpuLimit, bool noisyOk = false)
{
    juce::StringArray levels, off, noisy, bad;
    juce::Random rnd (5);
    const auto dry = runPedal ("cleanboost", Knobs {}, 2.0, [] (int i) { return pluck (i); });
    float slowest = 0.0f, top = 0.0f;
    juce::String slowName;
    const int numKnobs = (int) pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info.knobs.size();
    for (int m = 0; m < pe::l6::numModels; ++m)
    {
        const auto k = knobsFor (id, m);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto o = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        const auto cpu = (float) ((juce::Time::getMillisecondCounterHiRes() - start) / 20.0);
        if (cpu > slowest) slowest = cpu, slowName = names[m];
        const float level = db (std::hypot (rmsOf (o, 0, 9600, 96000), rmsOf (o, 1, 9600, 96000)) / std::sqrt (2.0f) / rmsOf (dry, 0, 9600, 96000)); // both sides: some models pan
        levels.add (juce::String (names[m]) + " " + num (level));
        if (! allFiniteIn (o) || level < lo || level > hi) off.add (names[m]);
        if (rmsOf (runPedal (id, k, 0.6, silence()), 0, 9600, 28800) > 1.0e-5f) noisy.add (names[m]);
        for (int trial = 0; trial < 8; ++trial)
        {
            auto x = k;
            for (int i = 1; i < numKnobs; ++i)
                x[(size_t) i] = trial == 0 ? 1.0f : trial == 1 ? 0.0f : (float) rnd.nextInt (3) * 0.5f;
            const auto e = runPedal (id, x, 0.6, [] (int i) { return 0.9f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
            top = juce::jmax (top, e.getMagnitude (0, e.getNumSamples()));
            if (! allFiniteIn (e) || e.getMagnitude (0, e.getNumSamples()) > peakLimit) bad.addIfNotAlreadyThere (names[m]);
        }
    }
    std::cout << "        level re dry, dB: " << levels.joinIntoString (", ") << "\n";
    check (off.isEmpty(), name + ": every model about as loud as the playing" + (off.isEmpty() ? juce::String() : " - not " + off.joinIntoString (", ")));
    check (noisy.isEmpty() || noisyOk, name + ": silent with no input" + (noisy.isEmpty() ? juce::String() : " - not " + noisy.joinIntoString (", ")));
    check (bad.isEmpty(), name + ": stable at the extremes (peak " + num (top) + ")" + (bad.isEmpty() ? juce::String() : " - not " + bad.joinIntoString (", ")));
    check (slowest < cpuLimit, name + ": CPU at most " + num (slowest) + "% of one core (" + slowName + ")");
    bool ok = true;
    for (double rate : { 44100.0, 96000.0 })
        for (int m : { 0, 5, 9, 13 })
            ok = ok && allFiniteIn (runPedal (id, knobsFor (id, m), 0.3, [] (int i) { return pluck (i); }, rate));
    check (ok, name + ": works at 44.1 and 96 kHz");
}
/** Spin the dial and knobs while playing. */
template <typename P>
void spin (const juce::String& id, const juce::String& name)
{
    Rig<P> r;
    juce::Random rnd (3);
    bool ok = true;
    const int numKnobs = (int) P::makeInfo().knobs.size();
    for (int i = 0; i < 200; ++i)
    {
        auto k = defaultsFor (id);
        for (int p = 0; p < numKnobs; ++p) k[(size_t) p] = rnd.nextFloat();
        ok = ok && allFiniteIn (r.run (k, 0.03, [] (int s) { return pluck (s); }));
    }
    check (ok, name + ": survives every control thrown around");
    // a model change must not click
    auto a = knobsFor (id, 0), b = knobsFor (id, 2);
    a[numKnobs > 5 ? 5 : 0] = b[5] = 0.5f;
    r.run (a, 0.3, tone (200.0, 0.1f));
    const auto steady = r.run (a, 0.2, tone (200.0, 0.1f)), moved = r.run (b, 0.05, tone (200.0, 0.1f)), after = r.run (b, 0.2, tone (200.0, 0.1f));
    const auto jump = [] (const juce::AudioBuffer<float>& s) { float j = 0; for (int i = 1; i < s.getNumSamples(); ++i) j = juce::jmax (j, std::abs (s.getSample (0, i) - s.getSample (0, i - 1))); return j; };
    check (jump (moved) < 2.5f * juce::jmax (jump (steady), jump (after)) + 0.01f, name + ": changing model doesn't click (" + num (jump (moved), 3) + ")");
}
/** RMS of short windows: the shape of a tremolo. */
inline std::vector<float> envelope (const juce::AudioBuffer<float>& b, int ch, int window = 480)
{
    std::vector<float> e;
    for (int i = 0; i + window <= b.getNumSamples(); i += window) e.push_back (rmsOf (b, ch, i, i + window));
    return e;
}
inline double dipsPerSecond (const std::vector<float>& e, double windowSeconds)
{
    float lo = 1e9f, hi = 0; for (auto x : e) lo = juce::jmin (lo, x), hi = juce::jmax (hi, x);
    int n = 0; bool up = true;
    for (auto x : e) { if (up && x < lo + 0.3f * (hi - lo)) ++n, up = false; else if (! up && x > lo + 0.7f * (hi - lo)) up = true; }
    return n / ((double) e.size() * windowSeconds);
}
inline double topTone (const juce::AudioBuffer<float>& b, double lo, double hi, int from, int to, double by = 1.0)
{
    double best = 0, at = 0;
    for (double f = lo; f < hi; f += by) if (const double q = toneMagnitude (b, 0, f, from, to); q > best) best = q, at = f;
    return at;
}
} // namespace fourstest

static void line6FoursTests (int part)
{
    using namespace fourstest;
    std::cout << "Line 6 Fours, part " << part << "\n";
    if (part == 0)
    {
        namespace m4 = pe::mm4;
        const juce::String id = "line6mm4";
        everyModel (id, "MM4", m4::names, -9.0f, 5.0f, 6.0f, 6.0f);
        spin<pe::Line6MM4> (id, "MM4");
        for (int m : { (int) m4::optoTrem, (int) m4::biasTrem })
        {
            auto k = knobsFor (id, m);
            k[1] = (float) (std::log (5.0 / 0.4) / std::log (14.0 / 0.4)); // 5 Hz
            k[2] = 1.0f; k[3] = 0.0f; k[4] = 0.0f;
            const auto e = envelope (runPedal (id, k, 3.0, tone (600.0)), 0);
            const auto [lo, hi] = std::minmax_element (e.begin() + 20, e.end());
            check (std::abs (dipsPerSecond (e, 0.01) - 5.0) < 0.5 && db (*lo / *hi) < -14.0f, "MM4: " + juce::String (m4::names[m]) + " pulses at 5 Hz (" + num (dipsPerSecond (e, 0.01)) + "), " + num (db (*lo / *hi)) + " dB deep");
            k[1] = 6.0f / 11.0f; k[6] = 1.0f; // quarter notes at 120
            check (std::abs (dipsPerSecond (envelope (runPedal (id, k, 4.0, tone (600.0)), 0), 0.01) - 2.0) < 0.3, "MM4: " + juce::String (m4::names[m]) + " in Sync: quarters at 120 bpm");
        }
        {
            auto k = knobsFor (id, m4::optoTrem);
            k[2] = k[4] = 1.0f; k[3] = 0.0f; k[1] = 0.6f;
            const double loud = dipsPerSecond (envelope (runPedal (id, k, 3.0, tone (600.0, 0.6f)), 0), 0.01), soft = dipsPerSecond (envelope (runPedal (id, k, 3.0, tone (600.0, 0.02f)), 0), 0.01);
            check (loud > 1.7 * soft, "MM4: volume sensitivity speeds up when you dig in (" + num (soft) + " -> " + num (loud) + " Hz)");
        }
        {
            // notches in the frequency response: 4 stages have 2, 16 have 8
            auto notches = [&] (float stages)
            {
                auto k = knobsFor (id, m4::phaser);
                k[1] = k[2] = k[3] = 0.0f; k[4] = stages;
                const auto o = runPedal (id, k, 1.0, impulse (4800));
                int n = 0; double last = 1e9; bool falling = false;
                for (double f = 30.0; f < 20000.0; f *= 1.015) { const double q = toneMagnitude (o, 0, f, 4700, 14400); if (falling && q > last * 1.02 && last < 2.2e-5) ++n, falling = false; else if (q < last) falling = true; last = q; }
                return n;
            };
            const int four = notches (0.0f), sixteen = notches (1.0f);
            check (four == 2 && sixteen >= 6, "MM4: Phaser has " + juce::String (four) + " notches with 4 stages, " + juce::String (sixteen) + " with 16");
        }
        for (int m : { (int) m4::analogFlanger, (int) m4::jetFlanger })
        {
            auto k = knobsFor (id, m);
            k[1] = 0.0f; k[2] = 0.0f; k[3] = 0.0f; k[4] = 1.0f; // still, manual at 9 ms
            const double t = peakAt (runPedal (id, k, 0.5, impulse (4800)), 0, 0.103, 0.2) - 0.1;
            check (std::abs (t - 0.009) < 0.0004, "MM4: " + juce::String (m4::names[m]) + " MANUAL sets the delay (" + num (1000 * t, 2) + " ms)");
        }
        {
            auto k = knobsFor (id, m4::pitchVibrato);
            k[1] = 0.6f; k[2] = 1.0f; k[3] = 0.0f; k[4] = 0.0f;
            auto wobble = [&] (const juce::AudioBuffer<float>& b, double from, double to)
            {
                std::vector<double> p; double last = -1;
                for (int i = (int) (from * fs); i < (int) (to * fs); ++i)
                    if (const float a = b.getSample (0, i), c = b.getSample (0, i + 1); a <= 0 && c > 0) { const double t = i + (double) (a / (a - c)); if (last > 0) p.push_back (t - last); last = t; }
                const auto [lo, hi] = std::minmax_element (p.begin(), p.end());
                return 1200.0 * std::log2 (*hi / *lo);
            };
            const auto o = runPedal (id, k, 5.0, [] (int i) { return i < 4800 ? 0.0f : tone (500.0) (i); });
            const double early = wobble (o, 0.2, 0.6), late = wobble (o, 4.0, 4.9);
            check (late > 25.0 && early < 0.5 * late, "MM4: Pitch Vibrato rises in (" + num (early, 0) + " -> " + num (late, 0) + " cents)");
        }
        {
            auto k = knobsFor (id, m4::panner);
            k[1] = 0.4f; k[2] = 1.0f; k[3] = 0.5f; k[4] = 0.0f;
            const auto o = runPedal (id, k, 3.0, tone (600.0));
            const auto l = envelope (o, 0), r = envelope (o, 1);
            float both = 0; int leftOnly = 0, rightOnly = 0;
            for (size_t i = 0; i < l.size(); ++i) { both = juce::jmax (both, std::abs (std::sqrt (l[i] * l[i] + r[i] * r[i]) / 0.2f - 1.0f)); leftOnly += l[i] > 10 * r[i]; rightOnly += r[i] > 10 * l[i]; }
            check (both < 0.05f && leftOnly > 5 && rightOnly > 5, "MM4: Panner goes fully left and right at constant power");
        }
        {
            Rig<pe::Line6MM4> r;
            auto k = knobsFor (id, m4::drumHorn);
            k[1] = 0.0f; k[2] = k[3] = 1.0f;
            r.run (k, 1.0, tone (3000.0));
            const double slow = dipsPerSecond (envelope (r.run (k, 6.0, tone (3000.0)), 0), 0.01);
            k[1] = 1.0f;
            const double start = dipsPerSecond (envelope (r.run (k, 0.4, tone (3000.0)), 0), 0.01);
            r.run (k, 3.0, tone (3000.0));
            const double fast = dipsPerSecond (envelope (r.run (k, 3.0, tone (3000.0)), 0), 0.01);
            check (slow > 0.5 && slow < 1.3 && fast > 6.0 && fast < 7.4 && start < fast, "MM4: the horn turns at " + num (slow) + " and " + num (fast) + " Hz, and takes time to get there");
        }
        {
            auto k = knobsFor (id, m4::ringMod);
            k[1] = (float) (std::log (200.0 / 4.0) / std::log (2500.0 / 4.0)); k[2] = 1.0f; k[3] = 0.0f; k[4] = 0.0f;
            const auto o = runPedal (id, k, 1.0, tone (700.0));
            check (toneMagnitude (o, 0, 500.0, 0, 48000) > 0.08 && toneMagnitude (o, 0, 900.0, 0, 48000) > 0.08 && toneMagnitude (o, 0, 700.0, 0, 48000) < 0.005, "MM4: Ring Modulator, 700 x 200 Hz = 500 + 900");
        }
        {
            auto k = knobsFor (id, m4::dimension);
            k[1] = k[2] = k[3] = k[4] = 0.0f;
            const auto o = runPedal (id, k, 0.5, tone (400.0));
            check (std::abs (db (rmsOf (o, 0, 0, 24000) / 0.14142)) < 0.05f, "MM4: Dimension with all four switches off is clean");
        }
    }
    if (part == 1)
    {
        namespace f4 = pe::fm4;
        const juce::String id = "line6fm4";
        everyModel (id, "FM4", f4::names, -14.0f, 6.0f, 14.0f, 6.0f);
        spin<pe::Line6FM4> (id, "FM4");
        {
            // brightness of a note's start against its tail (two tones, low and high)
            auto bright = [&] (int m, bool start)
            {
                auto k = knobsFor (id, m);
                k[1] = 0.8f; k[2] = 0.1f; k[3] = 0.0f; k[4] = 0.0f;
                const auto o = runPedal (id, k, 1.6, [] (int i) { const float e = std::exp (-3.0f * (float) i / 48000.0f); return 0.4f * e * (tone (150.0) (i) + tone (2000.0) (i)); });
                const int from = start ? 1500 : 60000;
                return db (toneMagnitude (o, 0, 2000.0, from, from + 4800) / toneMagnitude (o, 0, 150.0, from, from + 4800));
            };
            const float up = bright (f4::tronUp, true) - bright (f4::tronUp, false), down = bright (f4::tronDown, true) - bright (f4::tronDown, false);
            check (up > 10.0f && down < -10.0f, "FM4: Tron Up opens on the attack (" + num (up) + " dB), Tron Down closes (" + num (down) + ")");
        }
        {
            auto k = knobsFor (id, f4::seeker);
            k[6] = 1.0f; k[3] = 3.0f / 11.0f; // eighths at 120 = 4 steps a second
            k[1] = pe::rotaryValue (3, 16) * 0.99f; k[2] = 1.0f;
            k[4] = 0.0f;                      // two steps: low, high
            const auto e = envelope (runPedal (id, k, 4.0, tone (330.0)), 0);
            check (std::abs (dipsPerSecond (e, 0.01) - 2.0) < 0.35, "FM4: Seeker, two steps of eighths come round " + num (dipsPerSecond (e, 0.01)) + " times a second");
            check (f4::seekSteps (0.0) == 2 && f4::seekSteps (1.0) == 9, "FM4: Seeker has 2 to 9 steps");
        }
        {
            // Voice Box by pedal: an A has its first formant near 730 Hz, an E near 530, an I near 270
            auto k = knobsFor (id, f4::voiceBox);
            k[4] = 1.0f; k[1] = 0.0f; k[2] = 0.5f; // A to I
            auto peak = [&] (float pedal) { k[3] = pedal; const auto o = runPedal (id, k, 0.6, impulse (4800)); return topTone (o, 150.0, 1000.0, 4700, 14400, 5.0); };
            const double a = peak (0.0f), i = peak (1.0f);
            check (std::abs (a - 730.0) < 50.0 && std::abs (i - 270.0) < 40.0, "FM4: Voice Box says A (" + num (a, 0) + " Hz) then I (" + num (i, 0) + " Hz)");
        }
        {
            auto k = knobsFor (id, f4::spinCycle);
            k[4] = 0.0f; k[3] = 0.4f;
            const auto o = runPedal (id, k, 4.0, tone (650.0));
            const auto l = envelope (o, 0), r = envelope (o, 1);
            double c = 0, ll = 0, rr = 0, ml = 0, mr = 0;
            for (size_t i = 0; i < l.size(); ++i) ml += l[i], mr += r[i];
            ml /= (double) l.size(); mr /= (double) r.size();
            for (size_t i = 0; i < l.size(); ++i) c += (l[i] - ml) * (r[i] - mr), ll += (l[i] - ml) * (l[i] - ml), rr += (r[i] - mr) * (r[i] - mr);
            check (ll > 0 && rr > 0 && std::abs (rmsOf (o, 0, 0, 192000) / rmsOf (o, 1, 0, 192000) - 1.0f) < 0.4f && c / std::sqrt (ll * rr) < 0.9, "FM4: Spin Cycle's two sides move differently");
        }
        for (int m : { (int) f4::synthOMatic, (int) f4::attackSynth, (int) f4::synthString, (int) f4::growler })
        {
            auto k = knobsFor (id, m);
            k[1] = 0.9f; k[4] = 1.0f; // an octave up
            if (m == f4::synthOMatic) k[3] = 0.0f; else k[3] = 0.1f;
            if (m != f4::synthOMatic) k[2] = 0.0f;
            const auto o = runPedal (id, k, 2.0, tone (196.0, 0.3f));
            const double f = topTone (o, 150.0, 500.0, 48000, 96000);
            check (std::abs (f / 392.0 - 1.0) < 0.01, "FM4: " + juce::String (f4::names[m]) + " plays a G an octave up (" + num (f, 0) + " Hz)");
        }
        {
            auto k = knobsFor (id, f4::qFilter);
            k[1] = (float) (std::log (1000.0 / 110.0) / std::log (5000.0 / 110.0)); k[2] = 0.7f; k[3] = 0.0f; k[4] = 0.5f;
            const auto o = runPedal (id, k, 0.6, impulse (4800));
            const double f = topTone (o, 200.0, 4000.0, 4700, 24000, 5.0);
            check (std::abs (f - 1000.0) < 25.0, "FM4: Q Filter parks at 1 kHz (" + num (f, 0) + ")");
        }
    }
    if (part == 2)
    {
        namespace d4 = pe::dm4;
        const juce::String id = "line6dm4";
        everyModel (id, "DM4", d4::names, -3.0f, 9.0f, 20.0f, 14.0f);
        spin<pe::Line6DM4> (id, "DM4");
        auto dirt = [&] (int m, float drive, float level)
        {
            auto k = knobsFor (id, m);
            k[1] = drive;
            const auto o = runPedal (id, k, 1.0, tone (300.0, level));
            const double f = toneMagnitude (o, 0, 300.0, 24000, 48000) / std::sqrt (2.0), r = rmsOf (o, 0, 24000, 48000);
            return db (std::sqrt (juce::jmax (1e-12, r * r - f * f)) / f);
        };
        juce::StringArray flat, report;
        for (int m = 0; m < 16; ++m)
        {
            const float lo = dirt (m, 0.0f, 0.05f), hi = dirt (m, 1.0f, 0.2f);
            report.add (juce::String (d4::names[m]) + " " + num (lo, 0) + "/" + num (hi, 0));
            if (hi < lo + (m == d4::subOctave || m == d4::octaveFuzz || m == d4::jetFuzz || m == d4::buzzSaw || m == d4::line6Dist ? -8.0f : 4.0f)) flat.add (d4::names[m]);
        }
        std::cout << "        dirt with Drive down / up, dB: " << report.joinIntoString (", ") << "\n";
        check (flat.isEmpty(), "DM4: Drive adds distortion" + (flat.isEmpty() ? juce::String() : " - not on " + flat.joinIntoString (", ")));
        {
            auto k = knobsFor (id, d4::classicDist);
            auto top = [&] (int m, float mid) { k = knobsFor (id, m); k[3] = mid; const auto o = runPedal (id, k, 1.0, tone (300.0)); return db (toneMagnitude (o, 0, 2700.0, 24000, 48000)); };
            check (top (d4::classicDist, 0.0f) > top (d4::classicDist, 1.0f) + 15.0f, "DM4: Classic Distortion's Filter gets darker clockwise, like a Rat's");
            check (top (d4::screamer, 1.0f) > top (d4::screamer, 0.0f) + 10.0f, "DM4: Screamer's Tone gets brighter clockwise");
        }
        {
            auto k = knobsFor (id, d4::octaveFuzz);
            k[1] = 0.2f;
            const auto o = runPedal (id, k, 1.0, tone (300.0));
            const double one = toneMagnitude (o, 0, 300.0, 24000, 48000), two = toneMagnitude (o, 0, 600.0, 24000, 48000);
            check (two > 2.0 * one, "DM4: Octave Fuzz is mostly the octave up (" + num (db (two / one)) + " dB over the note)");
            k = knobsFor (id, d4::subOctave);
            k[3] = 1.0f;
            const auto s = runPedal (id, k, 1.0, tone (300.0));
            const double down1 = toneMagnitude (s, 0, 150.0, 24000, 48000), down2 = toneMagnitude (s, 0, 75.0, 24000, 48000);
            check (down1 > 0.05 && down2 > 0.05, "DM4: Sub Octave Fuzz adds one and two octaves down (" + num (down1, 2) + ", " + num (down2, 2) + ")");
        }
        {
            auto k = knobsFor (id, d4::boostComp);
            k[1] = 0.0f;
            auto spread = [&] (float comp) { k[3] = comp; return db (rmsOf (runPedal (id, k, 1.0, tone (300.0, 0.4f)), 0, 24000, 48000) / rmsOf (runPedal (id, k, 1.0, tone (300.0, 0.04f)), 0, 24000, 48000)); };
            const float open = spread (0.0f), tight = spread (1.0f);
            check (open > 17.0f && tight < 9.0f, "DM4: Boost Comp squeezes a 20 dB difference to " + num (tight) + " dB with Comp up (" + num (open) + " with it down)");
        }
        {
            auto k = knobsFor (id, d4::overdrive);
            k[1] = 0.0f;
            auto at = [&] (int knob, float v, double hz) { auto x = k; x[(size_t) knob] = v; return db (toneMagnitude (runPedal (id, x, 0.5, tone (hz, 0.001f)), 0, hz, 9600, 24000) / 0.001); };
            check (at (2, 1.0f, 60.0) - at (2, 0.5f, 60.0) > 8.0f && at (4, 0.0f, 8000.0) - at (4, 0.5f, 8000.0) < -8.0f && at (3, 1.0f, 750.0) - at (3, 0.5f, 750.0) > 10.0f, "DM4: Bass, Mid and Treble boost and cut");
        }
    }
    if (part == 3)
    {
        namespace a4 = pe::am4;
        const juce::String id = "line6am4";
        everyModel (id, "AM4", a4::names, -3.0f, 9.0f, 12.0f, 14.0f);
        spin<pe::Line6AM4> (id, "AM4");
        {
            // the dial as printed in the handbook, clockwise from the top
            const char* const printed[16] = { "Match Chief", "Zen Master", "Plexi 45", "Plexi 50", "Brit 800", "Solo 100", "Rectified", "Insane", "Tube Preamp", "Tiny Tweed", "Small Tweed", "Tweed 410", "Blackface 112", "Blackface 212", "Class A-15", "Class A-30" };
            bool ok = true;
            const auto info = pe::Line6AM4::makeInfo();
            for (int i = 0; i < 16; ++i) ok = ok && info.knobs[0].rotaryNames[(size_t) i] == printed[i];
            const char* const filter[16] = { "Spin Cycle", "Comet Trails", "Slow Filter", "Octisynth", "Synth-O-Matic", "Attack Synth", "Synth String", "Growler", "Q Filter", "Tron Down", "Tron Up", "Seeker", "Obi-Wah", "Voice Box", "V-Tron", "Throbber" };
            const auto fm = pe::Line6FM4::makeInfo();
            for (int i = 0; i < 16; ++i) ok = ok && fm.knobs[0].rotaryNames[(size_t) i] == filter[i];
            check (ok, "AM4, FM4: the dials match the panels in the manuals");
        }
        {
            // the stack's formula against the same network solved by nodal analysis at one frequency
            float worst = 0.0f;
            for (int s = a4::tweedStack; s <= a4::voxStack; ++s)
                for (double hz : { 50.0, 300.0, 700.0, 3000.0, 12000.0 })
                    for (double knob : { 0.1, 0.5, 0.95 })
                    {
                        const auto& p = a4::ToneStack::parts ((a4::Stack) s);
                        a4::ToneStack stack;
                        stack.set (p, knob, knob, 1.0 - knob, 192000.0);
                        using C = std::complex<double>;
                        const C w (0.0, 2.0 * juce::MathConstants<double>::pi * hz);
                        const double l = std::exp ((knob - 1.0) * 3.4), t = 1.0 - knob, m = knob;
                        // nodes: 0 after C1 (top of treble), 1 slope node, 2 foot of treble / top of bass, 3 top of mid, 4 mid wiper, 5 output
                        C y[6][7] {};
                        auto join = [&] (int a, int b, C g) { y[a][a] += g; if (b >= 0) { y[b][b] += g; y[a][b] -= g; y[b][a] -= g; } };
                        auto source = [&] (int a, C g) { y[a][a] += g; y[a][6] += g; };
                        source (0, w * p.c1);
                        source (1, 1.0 / p.r4);
                        join (0, 5, 1.0 / ((1.0 - t) * p.r1 + 1e-3));
                        join (5, 2, 1.0 / (t * p.r1 + 1e-3));
                        join (1, 2, w * p.c2);
                        join (2, 3, 1.0 / (l * p.r2 + 1e-3));
                        join (3, 4, 1.0 / ((1.0 - m) * p.r3 + 1e-3));
                        join (4, -1, 1.0 / (m * p.r3 + 1e-3));
                        join (1, 4, w * p.c3);
                        for (int i = 0; i < 6; ++i)
                            for (int r = 0; r < 6; ++r)
                                if (r != i) { const C f = y[r][i] / y[i][i]; for (int c = 0; c < 7; ++c) y[r][c] -= f * y[i][c]; }
                        worst = juce::jmax (worst, std::abs (db (std::abs (y[5][6] / y[5][5]) / stack.gainAt (hz))));
                    }
            check (worst < 0.1f, "AM4: the tone stacks match the circuit (worst " + num (worst, 3) + " dB)");
        }
        {
            auto change = [&] (int m, float drive)
            {
                auto at = [&] (float treble) { auto k = knobsFor (id, m); k[1] = drive; k[4] = treble; const auto o = runPedal (id, k, 0.6, [] (int i) { return pluck (i); }); double hi = 0; for (int h = 10; h < 40; ++h) hi += std::pow (toneMagnitude (o, 0, 110.0 * h, 2400, 24000), 2.0); return db (std::sqrt (hi)); };
                return at (1.0f) - at (0.0f);
            };
            const float plexi = change (a4::plexi45, 1.0f), brit = change (a4::brit800, 1.0f);
            check (brit > plexi + 3.0f, "AM4: at full Drive the JCM-800's Treble still works (" + num (brit) + " dB), the JTM-45's hardly (" + num (plexi) + ")");
        }
        {
            auto dirt = [&] (int m, float drive) { auto k = knobsFor (id, m); k[1] = drive; const auto o = runPedal (id, k, 1.0, tone (300.0)); const double f = toneMagnitude (o, 0, 300.0, 24000, 48000) / std::sqrt (2.0), r = rmsOf (o, 0, 24000, 48000); return db (std::sqrt (juce::jmax (1e-12, r * r - f * f)) / f); };
            const float twin = dirt (a4::blackface212, 0.5f), deluxe = dirt (a4::blackface112, 0.5f), brit = dirt (a4::brit800, 0.5f), insane = dirt (a4::insane, 0.5f);
            check (twin < deluxe && deluxe < brit && twin < -12.0f, "AM4: the Twin stays cleanest: dirt " + num (twin) + ", Deluxe " + num (deluxe) + ", JCM-800 " + num (brit) + ", Insane " + num (insane) + " dB");
        }
        {
            auto k = knobsFor (id, a4::rectified);
            const auto hum = tone (60.0, 0.0008f);
            const float open = rmsOf (runPedal (id, k, 1.0, hum), 0, 24000, 48000);
            k[6] = 1.0f;
            check (rmsOf (runPedal (id, k, 1.0, hum), 0, 24000, 48000) < 0.02f * open && rmsOf (runPedal (id, k, 1.0, tone (200.0)), 0, 24000, 48000) > 0.1f, "AM4: the gate shuts out hum and lets notes through");
            k[6] = 0.0f;
            const auto fizz = [&] (float cab) { k[7] = cab; const auto o = runPedal (id, k, 1.0, tone (1000.0)); return db (toneMagnitude (o, 0, 9000.0, 24000, 48000) / toneMagnitude (o, 0, 1000.0, 24000, 48000)); };
            check (fizz (1.0f) < fizz (0.0f) - 15.0f, "AM4: CAB takes the fizz off");
        }
    }
}
