// Death By Audio tests: Fuzz War, Absolute Destruction, Space Bender, Rooms (the Total Sonic Annihilation 2 has its own).
// Included by EngineTests.cpp (uses its helpers and dodDefaultLevel).
#include "Pedals/DBAAbsoluteDestruction.h"
#include "Pedals/DBAFuzzWar.h"
#include "Pedals/DBARooms.h"
#include "Pedals/DBASpaceBender.h"

namespace dbatests
{
namespace // (only for this file)
{
using String = juce::String;
using Sound = juce::AudioBuffer<float>;
constexpr double fs = 48000.0;

double db (double x) { return 20.0 * std::log10 (std::max (1e-9, x)); }
/** Level between two moments, without DC, in dB. */
double levelDb (const Sound& s, double from, double to, int ch = 0, double rate = fs)
{
    const int a = (int) (from * rate), b = std::min (s.getNumSamples(), (int) (to * rate));
    double mean = 0.0, sum = 0.0;
    for (int i = a; i < b; ++i) mean += s.getSample (ch, i);
    mean /= std::max (1, b - a);
    for (int i = a; i < b; ++i) sum += juce::square (s.getSample (ch, i) - mean);
    return 10.0 * std::log10 (sum / std::max (1, b - a) + 1e-18);
}
double toneDb (const Sound& s, double f, double from, double to, int ch = 0) { return db (toneMagnitude (s, ch, f, (int) (from * fs), (int) (to * fs))); }
/** The level of everything within `width` Hz of f: for tones that a reverb has blurred. */
double nearDb (const Sound& s, double f, double width, double from, double to, int ch = 0)
{
    double sum = 0.0;
    const auto bin = 1.0 / (to - from);
    for (auto hz = f - width; hz <= f + width; hz += bin)
        sum += 0.5 * juce::square (toneMagnitude (s, ch, hz, (int) (from * fs), (int) (to * fs)));
    return 10.0 * std::log10 (sum + 1e-18);
}
/** Everything further than `width` Hz from f, against what's nearer to it, in dB. */
double dirtDb (const Sound& s, double f, double width, double from, double to)
{
    const int a = (int) (from * fs), n = (int) (to * fs) - a;
    Sound part (1, n);
    double all = 0.0, near = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const auto v = s.getSample (0, a + i) * (0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * i / n)); // so that nothing leaks
        part.setSample (0, i, (float) v);
        all += v * v / n;
    }
    for (auto k = std::ceil ((f - width) * n / fs); k <= (f + width) * n / fs; k += 1.0)
        near += 0.5 * juce::square (toneMagnitude (part, 0, k * fs / n, 0, n));
    return 10.0 * std::log10 (std::max (1e-9, all - near) / near);
}
std::function<float (int)> sine (double f, double amp) { return [=] (int i) { return (float) (amp * std::sin (2.0 * juce::MathConstants<double>::pi * f * i / fs)); }; }
/** One long note: decaying harmonics. */
std::function<float (int)> note (double f, double amp, double at = 0.0)
{
    return [=] (int i)
    {
        const auto t = i / fs - at;
        if (t < 0.0) return 0.0f;
        double v = 0.0;
        for (int h = 1; h <= 14; ++h)
            if (h * f < 6000.0)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * h * f * t + 0.7 * h * h) / h * std::exp (-t * (1.0 + 0.35 * h) / 1.2) * std::sin (juce::MathConstants<double>::pi * h * 0.18);
        return (float) (amp * 0.9 * v * std::min (1.0, t / 0.002));
    };
}
String num (double v, int digits = 1) { return digits > 0 ? String (v, digits) : String (juce::roundToInt (v)); }

/** Blocks of one sample and blocks of 512 must sound the same (a feedback loop runs a pedal sample by sample). */
void sameInShortBlocks (const String& id, const pe::KnobValues& k, const String& name)
{
    const int n = 9600;
    Sound out[2];
    for (int which = 0; which < 2; ++which)
    {
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        pedal->prepare (fs, 512, 2);
        out[which].setSize (2, n);
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
                out[which].setSample (ch, i, pluck (i) * (ch == 0 ? 1.0f : 0.7f));
        const int size = which == 0 ? 512 : 1;
        for (int at = 0; at < n; at += size)
            pedal->process (juce::dsp::AudioBlock<float> (out[which]).getSubBlock ((size_t) at, (size_t) std::min (size, n - at)), k);
    }
    double worst = 0.0;
    for (int i = 0; i < n; ++i)
        for (int ch = 0; ch < 2; ++ch)
            worst = std::max (worst, (double) std::abs (out[0].getSample (ch, i) - out[1].getSample (ch, i)));
    check (worst < 1e-4, name + ": the same one sample at a time (worst difference " + String (worst, 7) + ")");
}

/** Every switch both ways, every knob at its ends and in the middle, with a hot signal: finite and bounded. */
void survives (const String& id, const String& name, int rounds, double most)
{
    const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
    juce::Random random (99);
    double top = 0.0;
    bool fine = true;
    for (int r = 0; r < rounds; ++r)
    {
        pe::KnobValues k {};
        for (size_t i = 0; i < info.knobs.size(); ++i)
        {
            const auto& spec = info.knobs[i];
            k[i] = ! spec.rotaryNames.empty() ? pe::rotaryValue (random.nextInt ((int) spec.rotaryNames.size()), (int) spec.rotaryNames.size())
                 : spec.isSwitch || spec.isFootswitch ? (float) random.nextInt (2) : 0.5f * (float) random.nextInt (3);
        }
        const auto o = runPedal (id, k, 1.5, [] (int i) { return i < 48000 ? 4.0f * pluck (i) : 0.0f; });
        fine = fine && allFiniteIn (o);
        top = std::max (top, (double) o.getMagnitude (0, o.getNumSamples()));
    }
    check (fine && top < most, name + ": " + String (rounds) + " extreme settings with a hot signal stay finite, peak " + num (top, 2) + " V");
}

//==============================================================================
void fuzzWar()
{
    std::cout << "Death By Audio Fuzz War\n";
    using namespace pe::fuzzwar;
    const String id = "dbafuzzwar";
    auto with = [&] (float f, float t, float v, bool first) { auto k = defaultsFor (id); k[fuzz] = f; k[tone] = t; k[volume] = v; k[version] = first ? 1.0f : 0.0f; return k; };

    for (const bool first : { false, true })
        dodDefaultLevel (id, with (0.7f, 0.5f, defaultsFor (id)[volume], first), first ? "Fuzz War, first version" : "Fuzz War");

    Model m;
    m.prepare (192000.0);
    const auto& c = m.newCircuit().rest;
    // on paper: Vbe + what 470k (or 430k) and 100k make of the collector's voltage, 15k (10k) from 8.8 V
    check (c[0] > 4.0 && c[0] < 5.0 && c[1] > 3.7 && c[1] < 4.6 && std::abs (c[2] - c[0]) < 0.05 && c[3] > 4.0 && c[3] < 5.0,
           "Fuzz War: collectors rest at " + num (c[0], 2) + ", " + num (c[1], 2) + ", " + num (c[2], 2) + ", " + num (c[3], 2) + " V, near half the supply");

    // "At its lowest setting a tone shifter", then booster, overdrive, fuzz
    auto distortion = [&] (float f)
    {
        const auto o = runPedal (id, with (f, 0.5f, 1.0f, false), 0.6, sine (220.0, 0.05));
        double sum = 0.0;
        for (int h = 2; h < 20; ++h) sum += juce::square (toneMagnitude (o, 0, 220.0 * h, 14400, 28800));
        return 100.0 * std::sqrt (sum) / toneMagnitude (o, 0, 220.0, 14400, 28800);
    };
    const double thd[] { distortion (0.0f), distortion (0.25f), distortion (0.7f), distortion (1.0f) };
    check (thd[0] < 12.0 && thd[1] > thd[0] && thd[2] > 2.0 * thd[0] && thd[3] > 60.0,
           "Fuzz War: FUZZ goes from clean to blown out (50 mV: distortion " + num (thd[0], 0) + ", " + num (thd[1], 0) + ", " + num (thd[2], 0) + ", " + num (thd[3], 0) + "% at 0, 25, 70, 100%)");
    auto gain = [&] (float f, float t, double hz) { return (double) sineGainDb (id, with (f, t, 1.0f, false), hz, 0.0002f); };
    check (gain (1.0f, 0.5f, 220.0) - gain (0.0f, 0.5f, 220.0) > 25.0, "Fuzz War: FUZZ adds " + num (gain (1.0f, 0.5f, 220.0) - gain (0.0f, 0.5f, 220.0)) + " dB of gain");
    const double dark = gain (0.3f, 0.0f, 110.0) - gain (0.3f, 0.0f, 3200.0), light = gain (0.3f, 1.0f, 110.0) - gain (0.3f, 1.0f, 3200.0);
    check (dark > 25.0 && light < -1.0, "Fuzz War: TONE from sludge (110 Hz " + num (dark) + " dB over 3.2 kHz) to screaming (" + num (light) + " dB)");

    // the first version: chokes when FUZZ is low, sustains for ever when it's high
    const auto choked = runPedal (id, with (0.0f, 0.5f, 0.5f, true), 3.0, note (110.0, 0.25)), sustained = runPedal (id, with (1.0f, 0.5f, 0.5f, true), 3.0, note (110.0, 0.25));
    check (levelDb (choked, 0.1, 0.4) > -14.0 && levelDb (choked, 2.6, 3.0) < -50.0 && levelDb (sustained, 2.6, 3.0) > -12.0,
           "Fuzz War, first: after 2.8 s a note is at " + num (levelDb (choked, 2.6, 3.0), 0) + " dB with FUZZ down, " + num (levelDb (sustained, 2.6, 3.0), 0) + " dB with it up");
    const auto now = levelDb (runPedal (id, with (0.7f, 0.5f, 0.3f, false), 1.0, note (110.0, 0.25)), 0.1, 1.0), then = levelDb (runPedal (id, with (0.7f, 0.5f, 0.3f, true), 1.0, note (110.0, 0.25)), 0.1, 1.0);
    check (std::abs (now - then) < 3.0, "Fuzz War: both versions about as loud (" + num (now) + " and " + num (then) + " dB)");

    for (const bool first : { false, true })
    {
        const auto quiet = runPedal (id, with (1.0f, 1.0f, 1.0f, first), 1.0, [] (int) { return 0.0f; });
        check (quiet.getMagnitude (0, quiet.getNumSamples()) < 1e-3f, String ("Fuzz War") + (first ? ", first" : "") + ": silent without a signal, everything up");
        sameInShortBlocks (id, with (0.7f, 0.5f, 0.2f, first), String ("Fuzz War") + (first ? ", first" : ""));
    }
    survives (id, "Fuzz War", 8, 9.0);
}

//==============================================================================
void absoluteDestruction()
{
    std::cout << "Death By Audio Absolute Destruction\n";
    using namespace pe::absolutedestruction;
    const String id = "dbaabsolutedestruction";
    auto with = [&] (float v, float o, float g) { auto k = defaultsFor (id); k[volume] = v; k[overload] = o; k[gain] = g; return k; };
    dodDefaultLevel (id, defaultsFor (id), "Absolute Destruction");

    // rest: Q1 can't get off the floor (that's what gates), GAIN decides where Q2 sits
    auto rest = [&] (float g) { Model m; m.prepare (192000.0); m.setControls (with (1.0f, 0.0f, g)); m.reset(); for (int i = 0; i < 2000; ++i) m.process (0.0); return m; };
    const auto low = rest (0.0f);
    check (low.transistors().rest[0] > 0.005 && low.transistors().rest[0] < 0.1, "Absolute Destruction: Q1's output rests at " + num (low.transistors().rest[0], 3) + " V");
    check (std::abs (low.chipOutput() - 5.15) < 0.1, "Absolute Destruction: the chip's output rests at " + num (low.chipOutput(), 2) + " V, about half the supply");

    // OVERLOAD: an octave above
    auto octave = [&] (float o) { const auto s = runPedal (id, with (1.0f, o, 0.7f), 1.0, sine (220.0, 0.06)); return toneDb (s, 440.0, 0.4, 1.0) - toneDb (s, 220.0, 0.4, 1.0); };
    const double oct[] { octave (0.0f), octave (0.5f) };
    check (oct[1] > 3.0 && oct[0] < -3.0, "Absolute Destruction: the octave above is " + num (oct[0]) + " dB re the note with OVERLOAD off, " + num (oct[1]) + " dB halfway");

    // "At maximum, your sound will duck completely into the void before it returns, coming back to life with a relentless vengeance"
    const auto plain = runPedal (id, with (0.6f, 0.0f, 0.8f), 3.0, note (110.0, 0.25)), ducked = runPedal (id, with (0.6f, 1.0f, 0.8f), 3.0, note (110.0, 0.25));
    const auto swallowed = levelDb (ducked, 0.35, 0.65), back = std::max (levelDb (ducked, 1.0, 1.3), levelDb (ducked, 1.2, 1.5));
    check (swallowed < -45.0 && back > -25.0, "Absolute Destruction: at full OVERLOAD a note sinks to " + num (swallowed, 0) + " dB and comes back at " + num (back, 0) + " dB");
    check (levelDb (plain, 0.35, 0.65) > -23.0, "Absolute Destruction: without OVERLOAD it stays at " + num (levelDb (plain, 0.35, 0.65), 0) + " dB");
    const auto fades = runPedal (id, with (0.6f, 0.0f, 0.0f), 3.0, note (110.0, 0.25)), holds = runPedal (id, with (0.6f, 0.0f, 1.0f), 3.0, note (110.0, 0.25));
    check (levelDb (holds, 2.4, 3.0) - levelDb (fades, 2.4, 3.0) > 15.0, "Absolute Destruction: GAIN makes notes last (" + num (levelDb (fades, 2.4, 3.0), 0) + " and " + num (levelDb (holds, 2.4, 3.0), 0) + " dB after 2.7 s)");

    {
        Model m; // the circuit by itself: the filters on the way back to 48 kHz overshoot on edges this steep
        m.prepare (192000.0);
        m.setControls (with (1.0f, 0.0f, 1.0f));
        m.reset();
        const auto in = note (110.0, 0.5);
        double swing = 0.0;
        for (int window = 0; window < 60; ++window)
        {
            double top = -9.0, bottom = 9.0; // within one cycle
            for (int i = 0; i < 1800; ++i)
            {
                const auto y = m.process (in ((window * 1800 + i) / 4));
                top = std::max (top, y);
                bottom = std::min (bottom, y);
            }
            swing = std::max (swing, top - bottom);
        }
        check (swing > 1.3 && swing < 1.6, "Absolute Destruction: the last two diodes hold it to " + num (swing, 2) + " V from top to bottom");
    }
    const auto quiet = runPedal (id, with (1.0f, 1.0f, 1.0f), 1.0, [] (int) { return 0.0f; });
    check (quiet.getMagnitude (0, quiet.getNumSamples()) < 1e-3f, "Absolute Destruction: silent without a signal, everything up");
    sameInShortBlocks (id, with (0.6f, 0.5f, 0.5f), "Absolute Destruction");
    survives (id, "Absolute Destruction", 8, 3.0);
}

//==============================================================================
void spaceBender()
{
    std::cout << "Death By Audio Space Bender\n";
    using namespace pe::spacebender;
    const String id = "dbaspacebender";
    auto with = [&] (bool longer, bool env, bool high, float s, float d, float g = 0.0f)
    { auto k = defaultsFor (id); k[delayTime] = longer ? 1.0f : 0.0f; k[modulator] = env ? 1.0f : 0.0f; k[intensity] = high ? 1.0f : 0.0f; k[speed] = s; k[depth] = d; k[gain] = g; return k; };
    dodDefaultLevel (id, defaultsFor (id), "Space Bender");

    // the program by itself, at the chip's clock: only the delays, no clean signal
    auto wetOnly = [] (const Settings& s, double seconds, const std::function<double (double)>& in)
    {
        Program p;
        p.prepare();
        std::vector<double> y;
        for (int i = 0; i < (int) (seconds * chipRate); ++i)
            y.push_back (p.tick (in (i / chipRate), s));
        return y;
    };
    // DEPTH at 1: four still delays
    for (const bool longer : { false, true })
    {
        const auto y = wetOnly ({ 0.5, 0.0, longer, false, false }, 0.1, [] (double t) { return t == 0.0 ? 0.5 : 0.0; });
        juce::StringArray at;
        bool right = true;
        for (const auto share : apart)
        {
            const auto want = samples (delayMs (0.5, longer)) * share;
            const auto from = (int) want - 2;
            double around = 0.0;
            for (int i = from; i < from + 5; ++i) around += y[(size_t) i];
            right = right && std::abs (around) > 0.1;
            at.add (num (want / chipRate * 1000.0));
        }
        check (right, String ("Space Bender: ") + (longer ? "x10" : "x1") + " gives delays of " + at.joinIntoString (", ") + " ms");
    }

    // SPEED runs backwards. The LFO's rate shows in how a steady tone swells as the four delays drift against each other
    auto rate = [&] (double turned)
    {
        const double f = 1000.0;
        const auto y = wetOnly ({ turned, 0.3, true, false, true }, 6.0, [f] (double t) { return 0.05 * std::sin (twoPi * f * t); });
        std::vector<double> env;
        double e = 0.0;
        for (size_t i = 0; i < y.size(); ++i) { e += 0.004 * (std::abs (y[i]) - e); if (i % 256 == 0 && i > 8192) env.push_back (e); }
        double mean = 0.0; for (auto v : env) mean += v; mean /= (double) env.size();
        // autocorrelation: the first lag at which it repeats
        const double step = 256.0 / chipRate;
        double best = -1.0, lagFound = 0.0;
        for (size_t lag = (size_t) (0.6 / lfoHz (turned) / step); lag < (size_t) (1.4 / lfoHz (turned) / step) && lag < env.size() / 2; ++lag)
        {
            double sum = 0.0, a = 0.0, b = 0.0;
            for (size_t i = 0; i + lag < env.size(); ++i) { sum += (env[i] - mean) * (env[i + lag] - mean); a += juce::square (env[i] - mean); b += juce::square (env[i + lag] - mean); }
            const auto r = sum / std::sqrt (a * b);
            if (r > best) { best = r; lagFound = (double) lag * step; }
        }
        return 1.0 / lagFound;
    };
    const double quick = rate (0.1), slow = rate (0.45);
    check (std::abs (quick / lfoHz (0.1) - 1.0) < 0.06 && std::abs (slow / lfoHz (0.45) - 1.0) < 0.06 && quick > 3.0 * slow,
           "Space Bender: SPEED is fastest on the left (" + num (quick, 2) + " Hz at 10%, " + num (slow, 2) + " Hz at 45%)");

    // INTENSITY: only HI howls by itself, and only with DEPTH near 12
    auto after = [&] (bool longer, bool high, float d) { return levelDb (runPedal (id, with (longer, false, high, 0.45f, d), 4.0, [] (int i) { return i < 4800 ? pluck (i) : 0.0f; }), 3.0, 4.0); };
    check (after (true, false, 1.0f) < -90.0 && after (false, false, 1.0f) < -90.0, "Space Bender: on LO it always dies away");
    check (after (true, true, 1.0f) > -25.0 && after (false, true, 1.0f) > -25.0 && after (true, true, 0.7f) < -60.0,
           "Space Bender: on HI it howls by itself at DEPTH 12 (" + num (after (true, true, 1.0f), 0) + " dB), not at 8.7");

    // ENV: a sudden loud note. x10 makes the delays shorter (the pitch jumps up), x1 longer (down)
    auto bend = [&] (bool longer)
    {
        Program p;
        p.prepare();
        const Settings s { 0.3, 0.8, longer, true, true };
        const double f = 500.0;
        double phase = 0.0, last = 0.0, top = 0.0, bottom = 0.0, re = 0.0, im = 0.0;
        for (int i = 0; i < (int) (0.5 * chipRate); ++i)
        {
            const auto t = i / chipRate, amp = t < 0.35 ? 0.004 : 0.3;
            const auto y = p.tick (amp * std::sin (twoPi * f * t), s) / amp;
            re += 0.01 * (y * std::cos (twoPi * f * t) - re);
            im += 0.01 * (y * std::sin (twoPi * f * t) - im);
            const auto now = std::atan2 (re, im);
            auto move = now - last;
            move -= twoPi * std::round (move / twoPi);
            last = now;
            phase += move;
            if (i == (int) (0.35 * chipRate)) phase = 0.0;
            if (t > 0.36 && t < 0.42) { top = std::max (top, phase); bottom = std::min (bottom, phase); }
        }
        return phase; // radians it ran ahead by
    };
    const double shorter = bend (true), longerNow = bend (false);
    check (shorter > 1.0 && longerNow < -0.3, "Space Bender: ENV on a loud note, x10 pulls the delays shorter (" + num (shorter) + " rad ahead), x1 longer (" + num (longerNow) + " rad)");

    // the trimmer: 40 dB, then the rails
    const auto up = sineGainDb (id, with (false, false, false, 0.5f, 0.0f, 1.0f), 300.0, 0.0005f) - sineGainDb (id, with (false, false, false, 0.5f, 0.0f, 0.0f), 300.0, 0.0005f);
    check (std::abs (up - 40.0f) < 0.3f, "Space Bender: GAIN adds " + num (up) + " dB");
    const auto clipped = runPedal (id, with (true, false, false, 0.5f, 0.3f, 1.0f), 0.5, [] (int i) { return pluck (i); });
    check (clipped.getMagnitude (0, 24000) <= 2.31f && clipped.getMagnitude (0, 24000) > 2.2f, "Space Bender: and clips at " + num (clipped.getMagnitude (0, 24000), 2) + " V");

    // changing the program mid-note doesn't click
    {
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        pedal->prepare (fs, 512, 2);
        Sound s (2, 96000);
        for (int i = 0; i < 96000; ++i) for (int ch = 0; ch < 2; ++ch) s.setSample (ch, i, sine (200.0, 0.2) (i));
        double during = 0.0, settled = 0.0;
        for (int at = 0; at < 96000; at += 480)
        {
            const bool b = at >= 48000;
            pedal->process (juce::dsp::AudioBlock<float> (s).getSubBlock ((size_t) at, 480), with (b, false, b, 0.5f, 0.4f));
        }
        for (int i = 47000; i < 96000; ++i) { auto& w = i < 52800 ? during : settled; w = std::max (w, (double) std::abs (s.getSample (0, i) - s.getSample (0, i - 1))); }
        check (during < 1.5 * settled, "Space Bender: switching programs doesn't click (largest step " + num (during, 4) + " while it does, " + num (settled, 4) + " afterwards)");
    }
    sameInShortBlocks (id, with (true, false, true, 0.4f, 0.8f), "Space Bender");
    survives (id, "Space Bender", 12, 2.4);
}

//==============================================================================
/** Reverb time from the level's fall between 0.15 s and wherever it's 25 dB down. */
double reverbTime (const Sound& s, double hzLow, double hzHigh, double from, double rate = fs)
{
    juce::dsp::IIR::Filter<float> a (juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, (float) hzLow)), b (juce::dsp::IIR::Coefficients<float>::makeLowPass (rate, (float) hzHigh)), c (juce::dsp::IIR::Coefficients<float>::makeHighPass (rate, (float) hzLow)), d (juce::dsp::IIR::Coefficients<float>::makeLowPass (rate, (float) hzHigh));
    std::vector<double> left ((size_t) s.getNumSamples());
    for (int i = 0; i < s.getNumSamples(); ++i)
        left[(size_t) i] = juce::square (d.processSample (c.processSample (b.processSample (a.processSample (s.getSample (0, i) + s.getSample (1, i))))));
    for (auto i = left.size() - 1; i-- > 0;)
        left[i] += left[i + 1];
    const auto start = (size_t) (from * rate);
    size_t at5 = 0, at25 = 0;
    for (auto i = start; i < left.size() && at25 == 0; ++i)
    {
        const auto down = 10.0 * std::log10 (left[i] / left[start]);
        if (at5 == 0 && down < -5.0) at5 = i;
        if (down < -25.0) at25 = i;
    }
    return 3.0 * (double) (at25 - at5) / rate;
}

void rooms (int part)
{
    using namespace pe::rooms;
    const String id = "dbarooms";
    auto with = [&] (int m, float f, float d, float t, float dryUp = 0.0f, float fxUp = 0.3f)
    { auto k = defaultsFor (id); k[mode] = pe::rotaryValue (m, numModes); k[freq] = f; k[depth] = d; k[pe::rooms::time] = t; k[dry] = dryUp; k[fx] = fxUp; return k; };
    juce::Random random (3);
    std::vector<float> hiss (4800);
    for (auto& v : hiss) v = 0.6f * (random.nextFloat() - 0.5f);
    const auto burst = [&hiss] (int i) { return i < 2400 ? hiss[(size_t) i] : 0.0f; };

    if (part == 0)
    {
        std::cout << "Death By Audio Rooms: levels, ROOM, stereo\n";
        dodDefaultLevel (id, defaultsFor (id), "Rooms");
        // DRY: from nothing to 20 times, unity at about 10 o'clock
        auto dryGain = [&] (float v) { return (double) sineGainDb (id, with (room, 0.5f, 0.0f, 0.4f, v, 0.0f), 1000.0, 0.002f); };
        check (std::abs (dryGain (0.3f)) < 0.5 && std::abs (dryGain (1.0f) - 26.0) < 0.2 && dryGain (0.0f) < -70.0,
               "Rooms: DRY is " + num (dryGain (0.3f)) + " dB at 30%, +" + num (dryGain (1.0f)) + " dB at the end, silent at 0");
        const auto loud = runPedal (id, with (room, 0.5f, 0.0f, 0.4f, 1.0f, 1.0f), 0.5, sine (200.0, 0.8));
        check (loud.getMagnitude (0, 24000) <= 4.01f && loud.getMagnitude (0, 24000) > 3.9f, "Rooms: \"searing volume\" stops at " + num (loud.getMagnitude (0, 24000), 2) + " V");

        // TIME is the reverb time
        for (const float t : { 0.3f, 0.5f, 0.75f })
        {
            const auto want = roomSeconds (t), got = reverbTime (runPedal (id, with (room, 0.75f, 0.0f, t), std::min (9.0, 0.8 + 1.2 * want), burst), 400.0, 2000.0, 0.15);
            check (std::abs (got / want - 1.0) < 0.2, "Rooms, ROOM: TIME at " + num (100.0 * t, 0) + "% lasts " + num (got, 2) + " s (" + num (want, 2) + " s asked for)");
        }
        auto tilt = [&] (float f) { const auto s = runPedal (id, with (room, f, 0.0f, 0.55f), 5.0, burst); return reverbTime (s, 4000.0, 9000.0, 0.15) / reverbTime (s, 100.0, 300.0, 0.15); };
        const double darker = tilt (0.1f), thinner = tilt (0.95f);
        check (darker < 0.35 && thinner > 1.8, "Rooms, ROOM: highs last " + num (darker, 2) + " times as long as lows with FREQ down, " + num (thinner, 2) + " times with it up");
        auto firstSound = [&] (float d) { const auto s = runPedal (id, with (room, 0.5f, d, 0.3f), 0.6, [] (int i) { return i == 480 ? 0.8f : 0.0f; }); for (int i = 0; i < 28800; ++i) if (std::abs (s.getSample (0, i)) > 1e-4f) return (i - 480) / 48.0; return -1.0; };
        const auto later = firstSound (0.6f) - firstSound (0.0f);
        check (std::abs (later - preDelayMs (0.6)) < 2.0, "Rooms, ROOM: DEPTH at 60% puts it " + num (later) + " ms later");

        // the left answers first, both sides are different, and the clean signal keeps to its side
        const auto s = runPedal (id, with (room, 0.5f, 0.0f, 0.5f), 2.0, burst);
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (int i = 7200; i < 48000; ++i) { const double l = s.getSample (0, i), r = s.getSample (1, i); lr += l * r; ll += l * l; rr += r * r; }
        check (std::abs (lr / std::sqrt (ll * rr)) < 0.2 && std::abs (10.0 * std::log10 (ll / rr)) < 1.5, "Rooms: a wide reverb (correlation " + num (lr / std::sqrt (ll * rr), 2) + ", left " + num (10.0 * std::log10 (ll / rr)) + " dB re right)");
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        pedal->prepare (fs, 512, 2);
        Sound one (2, 9600);
        one.clear();
        for (int i = 0; i < 9600; ++i) one.setSample (0, i, sine (500.0, 0.2) (i));
        for (int at = 0; at < 9600; at += 480) pedal->process (juce::dsp::AudioBlock<float> (one).getSubBlock ((size_t) at, 480), with (room, 0.5f, 0.0f, 0.4f, 0.3f, 0.0f));
        check (one.getMagnitude (1, 0, 9600) < 1e-6f && one.getMagnitude (0, 0, 9600) > 0.19f, "Rooms: what comes in on the left stays there on DRY");
    }
    else if (part == 1)
    {
        std::cout << "Death By Audio Rooms: DIGIT, PEAK, GATE\n";
        // DIGIT: the delay, and how often it repeats
        const auto ms = digitMs (0.9f);
        auto repeat = [&] (float d, int which) { const auto s = runPedal (id, with (digit, 0.9f, d, 0.0f), 2.5, [] (int i) { return i < 48 ? 0.5f : 0.0f; }); const auto at = 0.001 * ms * which + 0.001; return std::max (levelDb (s, at - 0.001, at + 0.004, 0), levelDb (s, at - 0.001, at + 0.004, 1)); };
        check (repeat (0.8f, 1) > -45.0 && repeat (0.8f, 3) > -60.0 && repeat (0.8f, 5) > repeat (0.0f, 5) + 20.0,
               "Rooms, DIGIT: repeats every " + num (ms, 0) + " ms, " + num (repeat (0.8f, 5), 0) + " dB on the fifth with DEPTH up, " + num (repeat (0.0f, 5), 0) + " dB without");

        // PEAK: a noisy input comes out as a band round FREQ, narrower with DEPTH
        auto band = [&] (float f, float d)
        {
            const auto s = runPedal (id, with (peak, f, d, 0.4f), 1.5, [&hiss] (int i) { return hiss[(size_t) (i * 7 % 4800)] * ((i / 4800) % 2 == 0 ? 1.0f : -1.0f); });
            double best = 0.0, at = 0.0;
            for (double hz = 60.0; hz < 9000.0; hz *= 1.03)
            {
                double sum = 0.0;
                for (double x : { 0.985, 0.995, 1.005, 1.015 }) sum += juce::square (toneMagnitude (s, 0, hz * x, 24000, 72000));
                if (sum > best) { best = sum; at = hz; }
            }
            return at;
        };
        for (const float f : { 0.3f, 0.7f })
        {
            const auto want = peakHz (f), got = band (f, 1.0f);
            check (std::abs (std::log2 (got / want)) < 0.12, "Rooms, PEAK: rings at " + num (got, 0) + " Hz (FREQ at " + num (want, 0) + " Hz)");
        }

        // GATE, TIME down: open for DEPTH, then shut
        const auto gated = runPedal (id, with (gate, 0.5f, 0.7f, 0.0f), 2.0, note (147.0, 0.3));
        const auto open = gateSeconds (0.7f);
        check (levelDb (gated, 0.05, open) > -40.0 && levelDb (gated, open + 0.25, 2.0) < -90.0, "Rooms, GATE: open for " + num (open, 2) + " s (" + num (levelDb (gated, 0.05, open), 0) + " dB), then shut (" + num (levelDb (gated, open + 0.25, 2.0), 0) + " dB) though the note goes on");
        // TIME up: held for ever, until the next note
        const auto held = runPedal (id, with (gate, 0.5f, 0.6f, 1.0f), 9.0, [] (int i) { static const auto a = note (196.0, 0.3), b = note (311.0, 0.3, 5.0); return i < 48000 ? a (i) : b (i); });
        const auto early = levelDb (held, 1.0, 1.5), late = levelDb (held, 4.4, 4.9);
        check (std::abs (early - late) < 1.5 && early > -45.0, "Rooms, GATE: with TIME up it holds (" + num (early) + " dB after 1 s, " + num (late) + " dB after 4.7 s of silence)");
        const auto old = nearDb (held, 196.0, 6.0, 3.5, 4.9) - nearDb (held, 196.0, 6.0, 7.0, 8.4), fresh = nearDb (held, 311.0, 6.0, 7.0, 8.4) - nearDb (held, 196.0, 6.0, 7.0, 8.4);
        check (old > 5.0 && fresh > 3.0, "Rooms, GATE: the next note takes its place (the old one falls by " + num (old) + " dB, the new one is " + num (fresh) + " dB over it)");
    }
    else
    {
        std::cout << "Death By Audio Rooms: WAVE, GONG, ALT\n";
        // WAVE, TIME down: vibrato and nothing else
        const auto only = runPedal (id, with (wave, 0.5f, 0.7f, 0.0f), 2.0, [] (int i) { return i < 48000 ? sine (440.0, 0.2) (i) : 0.0f; });
        check (levelDb (only, 1.1, 2.0) < -80.0 && levelDb (only, 0.3, 0.9) > -20.0, "Rooms, WAVE: with TIME down it stops with the note (" + num (levelDb (only, 1.1, 2.0), 0) + " dB after it)");
        check (levelDb (runPedal (id, with (wave, 0.5f, 0.7f, 0.7f), 2.0, [] (int i) { return i < 48000 ? sine (440.0, 0.2) (i) : 0.0f; }), 1.1, 2.0) > -40.0, "Rooms, WAVE: and rings on with TIME up");
        // how far the pitch swings, from the phase of a tone
        {
            const double f = 1000.0, hz = waveHz (0.5f), swing = 2.0 * juce::MathConstants<double>::pi * hz * waveMs (1.0, hz) * 0.001;
            const auto s = runPedal (id, with (wave, 0.5f, 1.0f, 0.0f), 3.0, sine (f, 0.2));
            double re = 0.0, im = 0.0, last = 0.0, most = 0.0;
            for (int i = 0; i < 144000; ++i)
            {
                const auto a = 2.0 * juce::MathConstants<double>::pi * f * i / fs;
                re += 0.004 * (s.getSample (0, i) * std::cos (a) - re);
                im += 0.004 * (s.getSample (0, i) * std::sin (a) - im);
                if (i % 96 == 0) // (often enough to follow it round the circle)
                {
                    auto move = std::atan2 (re, im) - last;
                    last += move;
                    move -= 2.0 * juce::MathConstants<double>::pi * std::round (move / (2.0 * juce::MathConstants<double>::pi));
                    if (i > 24000) most = std::max (most, std::abs (move) * 500.0 / (2.0 * juce::MathConstants<double>::pi * f));
                }
            }
            check (std::abs (most / swing - 1.0) < 0.15, "Rooms, WAVE: DEPTH up swings the pitch by " + num (12.0 * std::log2 (1.0 + most), 2) + " semitones");
        }
        // GONG: ring modulation on the right, aliasing on the left, mellow in between
        {
            const auto carrier = ringHz (0.6f);
            const auto ringing = runPedal (id, with (gong, 0.6f, 1.0f, 0.2f), 2.0, sine (1500.0, 0.2));
            const auto side = std::max (toneDb (ringing, 1500.0 + carrier, 1.0, 2.0), toneDb (ringing, 1500.0 - carrier, 1.0, 2.0)), self = toneDb (ringing, 1500.0, 1.0, 2.0);
            check (side > self + 10.0, "Rooms, GONG: on the right 1500 Hz comes out at 1500 +/- " + num (carrier, 0) + " Hz (" + num (side - self) + " dB over the note itself)");
            auto dirt = [&] (float d) { return dirtDb (runPedal (id, with (gong, 0.45f, d, 0.2f), 1.5, sine (700.0, 0.2)), 700.0, 12.0, 0.7, 1.4); };
            const double left = dirt (0.0f), middle = dirt (0.5f);
            check (left > -8.0 && middle < -35.0, "Rooms, GONG: crushed on the left (dirt " + num (left) + " dB re the note), mellow in the middle (" + num (middle) + " dB)");
        }
        // ALT hands over to F, D and T
        {
            auto k = with (room, 0.6f, 0.0f, 0.2f);
            k[altFreq] = 0.6f; k[altDepth] = 0.0f; k[altTime] = 0.7f; k[alt] = 1.0f;
            const auto a = runPedal (id, k, 3.0, burst), b = runPedal (id, with (room, 0.6f, 0.0f, 0.7f), 3.0, burst);
            double worst = 0.0;
            for (int i = 0; i < 144000; ++i) worst = std::max (worst, (double) std::abs (a.getSample (0, i) - b.getSample (0, i)));
            check (worst < 1e-6, "Rooms: ALT plays the small knobs' settings");
        }
        // neither ALT nor a change of mode clicks
        {
            auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
            pedal->prepare (fs, 512, 2);
            Sound s (2, 48000 * 9);
            for (int i = 0; i < s.getNumSamples(); ++i) for (int ch = 0; ch < 2; ++ch) s.setSample (ch, i, sine (150.0, 0.15) (i));
            for (int at = 0; at < s.getNumSamples(); at += 480)
            {
                const auto second = at / 48000.0;
                auto k = with (second < 3.0 ? room : std::min (5, (int) (second - 3.0)), 0.5f, 0.45f, 0.5f);
                k[alt] = second > 1.0 && second < 2.0 ? 1.0f : 0.0f;
                pedal->process (juce::dsp::AudioBlock<float> (s).getSubBlock ((size_t) at, 480), k);
            }
            double toggled = 0.0, changed = 0.0;
            for (int i = 24000; i < s.getNumSamples(); ++i)
            {
                const auto t = i / fs;
                const double step = std::abs (s.getSample (0, i) - s.getSample (0, i - 1));
                if (t > 0.95 && t < 2.6) toggled = std::max (toggled, step);
                if (t > 2.95 && t < 8.0) changed = std::max (changed, step);
            }
            check (toggled < 0.03 && changed < 0.05, "Rooms: neither ALT (largest step " + num (toggled, 3) + ") nor a new mode (" + num (changed, 3) + ") clicks");
        }
        // the same at any sample rate
        {
            const auto at48 = runPedal (id, with (room, 0.6f, 0.0f, 0.5f), 3.0, burst);
            const auto at96 = runPedal (id, with (room, 0.6f, 0.0f, 0.5f), 3.0, [&hiss] (int i) { return i < 4800 ? 0.5f * (hiss[(size_t) (i / 2)] + hiss[(size_t) ((i + 1) / 2)]) : 0.0f; }, 96000.0);
            const auto a = levelDb (at48, 0.2, 1.0), b = levelDb (at96, 0.2, 1.0, 0, 96000.0);
            check (std::abs (a - b) < 1.0, "Rooms: the same in a 96 kHz project (" + num (a) + " and " + num (b) + " dB)");
        }
        sameInShortBlocks (id, with (gong, 0.5f, 0.8f, 0.6f, 0.3f), "Rooms");
        survives (id, "Rooms", 14, 4.1);
    }
}

//==============================================================================
/** The slide pots lie on their sides, and OVERLOAD goes up to the left. */
void sliders()
{
    std::cout << "Death By Audio panels\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, fs, 512);
    p.prepareToPlay (fs, 512);
    p.addPedal (pe::findPedalType ("dbaabsolutedestruction"));
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());
    editor->setSize (1000, 600);
    std::vector<juce::Slider*> across;
    const std::function<void (juce::Component&)> look = [&] (juce::Component& c)
    {
        if (auto* s = dynamic_cast<juce::Slider*> (&c); s != nullptr && s->getSliderStyle() == juce::Slider::LinearHorizontal)
            across.push_back (s);
        for (auto* child : c.getChildren())
            look (*child);
    };
    look (*editor);
    check (across.size() == 2, "Absolute Destruction: two horizontal sliders (" + String ((int) across.size()) + ")");
    if (across.size() != 2)
        return;
    check (across[0]->getPositionOfValue (0.0) > across[0]->getPositionOfValue (1.0) + 100.0f, "Absolute Destruction: OVERLOAD starts on the right and goes up to the left");
    check (across[1]->getPositionOfValue (1.0) > across[1]->getPositionOfValue (0.0) + 100.0f, "Absolute Destruction: GAIN goes up to the right");
    across[0]->setValue (0.9, juce::sendNotificationSync);
    const auto slot = p.getChain()[0];
    check (std::abs (p.apvts.getRawParameterValue (PedalProcessor::knobParamId (slot, 1))->load() - 0.9f) < 0.01f, "Absolute Destruction: and moves the parameter Logic sees");
    for (const auto* id : { "dbafuzzwar", "dbaabsolutedestruction", "dbaspacebender", "dbarooms" })
        check (pe::findPanelDesign (id) != nullptr && pe::findPanelDesign (id)->at.size() == pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info.knobs.size(), String (id) + ": every control has its place on the panel");
}
} // namespace
} // namespace dbatests

/** Parts 0 to 6. */
static void dbaTests (int part)
{
    using namespace dbatests;
    if (part == 0) fuzzWar();
    if (part == 1) absoluteDestruction();
    if (part == 2) spaceBender();
    if (part >= 3 && part <= 5) rooms (part - 3);
    if (part == 6) sliders();
}
