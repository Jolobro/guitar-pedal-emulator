// MXR Phaser tests. Included by EngineTests.cpp (uses its helpers and ehxtest's).

#include "../Source/Pedals/MXRPhaser.h"

static void mxrPhaserTests()
{
    using namespace pe::mxrphase;
    std::cout << "MXR Phaser\n";
    const juce::String id = "mxrphaser", name = "MXR: ";
    const auto base = defaultsFor (id);
    auto str = [] (double v, int places = 1) { return juce::String (v, places); };
    constexpr double fs = 96000.0, tau = juce::MathConstants<double>::twoPi;

    struct Setup { const char* label; int mode; float four, script, intensity, feedback, modeII; };
    const Setup setups[] = {
        { "95: 45 block", phase95, 0, 0, 0, 0, 0 },     { "95: 45 script", phase95, 0, 1, 0, 0, 0 },
        { "95: 90 block", phase95, 1, 0, 0, 0, 0 },     { "95: 90 script", phase95, 1, 1, 0, 0, 0 },
        { "100: wide + fb", phase100, 1, 0, 0, 0, 0 },  { "100: wide", phase100, 1, 0, 1.0f / 3, 0, 0 },
        { "100: narrow + fb", phase100, 1, 0, 2.0f / 3, 0, 0 }, { "100: narrow", phase100, 1, 0, 1, 0, 0 },
        { "Deep 4, fb 0", deepPhase, 1, 0, 0, 0, 0 },   { "Deep 4, fb 5", deepPhase, 1, 0, 0, 0.5f, 0 },
        { "Deep 4, fb 10", deepPhase, 1, 0, 0, 1, 0 },  { "Deep 8, fb 0", deepPhase, 1, 0, 0, 0, 1 },
        { "Deep 8, fb 5", deepPhase, 1, 0, 0, 0.5f, 1 }, { "Deep 8, fb 10", deepPhase, 1, 0, 0, 1, 1 },
    };
    auto knobs = [&] (const Setup& s, float speedKnob)
    {
        auto k = base;
        k[speed] = speedKnob; k[mode] = pe::rotaryValue (s.mode, numModes); k[stages90] = s.four; k[script] = s.script;
        k[intensity] = s.intensity; k[feedback] = s.feedback; k[modeII] = s.modeII;
        return k;
    };

    const auto dry = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    std::vector<juce::AudioBuffer<float>> outs;
    std::map<juce::String, std::pair<double, double>> poles; // sweep range, Hz
    for (auto& s : setups)
    {
        const auto k = knobs (s, 0.5f);
        outs.push_back (runPedal (id, k, 2.0, [] (int i) { return pluck (i); }));
        const auto db = juce::Decibels::gainToDecibels (rmsOf (outs.back(), 0, 4800, 96000) / rmsOf (dry, 0, 4800, 96000));
        check (allFiniteIn (outs.back()) && db > -5.0f && db < 6.0f, name + s.label + ": level " + str (db) + " dB re dry");

        // the poles over a slow sweep, and the counted period of it
        Model m; m.prepare (fs); m.setControls (k); m.reset();
        double lo = 1e9, hi = 0;
        std::vector<double> trace;
        for (int i = 0; i < (int) (8 * fs); ++i)
        {
            m.process (0.0);
            const auto p = m.poleHz();
            if (i > (int) (2 * fs)) { lo = std::min (lo, p); hi = std::max (hi, p); trace.push_back (p); }
        }
        const auto mid = std::sqrt (lo * hi);
        int first = -1, last = -1, count = 0;
        for (int i = 1; i < (int) trace.size(); ++i)
            if (trace[(size_t) i - 1] < mid && trace[(size_t) i] >= mid) { if (first < 0) first = i; else ++count; last = i; }
        const auto measured = count > 0 ? count * fs / (last - first) : 0.0, expected = Model::rateHz (s.mode, s.four > 0.5f, 0.5);
        poles[s.label] = { lo, hi };
        check (std::abs (measured / expected - 1.0) < 0.05 && hi / lo > 1.2 && lo > 60.0 && hi < 8000.0,
               name + s.label + ": poles " + str (lo, 0) + " .. " + str (hi, 0) + " Hz at " + str (measured, 2) + " Hz");

        // hard playing and every speed stay bounded, and nothing rings on by itself
        bool ok = true;
        for (float sp : { 0.0f, 1.0f })
        {
            const auto o = runPedal (id, knobs (s, sp), 1.0, [] (int i) { return i < 24000 ? (float) std::sin (0.05 * i) : 0.0f; });
            ok = ok && allFiniteIn (o) && o.getMagnitude (0, 0, 48000) < 5.0f && o.getMagnitude (0, 43200, 4800) < 1.0e-3f;
        }
        check (ok, name + s.label + ": bounded, and silent after the note");
    }

    double least = 1e9; juce::String pair;
    for (size_t a = 0; a < outs.size(); ++a)
        for (size_t b = a + 1; b < outs.size(); ++b)
        {
            double sum = 0;
            for (int i = 4800; i < 96000; ++i) sum += juce::square ((double) outs[a].getSample (0, i) - outs[b].getSample (0, i));
            const auto rel = std::sqrt (sum / 91200) / rmsOf (outs[a], 0, 4800, 96000);
            if (rel < least) { least = rel; pair = juce::String (setups[a].label) + " / " + setups[b].label; }
        }
    check (least > 0.03, name + "every setting sounds different (closest: " + pair + ", " + str (100 * least) + "%)");
    const auto w = poles["100: wide"], n = poles["100: narrow"];
    check (w.second / w.first > 1.6 * n.second / n.first, name + "Phase 100 wide sweeps further than narrow");
    check (Model::rateHz (phase95, true, 0) < 0.2 && Model::rateHz (phase95, true, 1) > 8, name + "Phase 90 speed " + str (Model::rateHz (phase95, true, 0), 2) + " .. " + str (Model::rateHz (phase95, true, 1)) + " Hz");
    check (std::abs (deepHz (0) - 0.15) < 1e-6 && std::abs (deepHz (1) - 50) < 1e-6, name + "Deep Phase speed 0.15 .. 50 Hz (manual)");

    // notch count: frozen responses, by an impulse through a barely moving sweep
    for (auto [index, notches] : { std::pair { 1, 1 }, { 3, 2 }, { 5, 5 }, { 8, 2 }, { 11, 4 } })
    {
        const auto& s = setups[index];
        Model m; m.prepare (fs); m.setControls (knobs (s, 0.0f)); m.reset();
        const int len = 9600;
        // (the Deep Phase starts at the bottom, where its lowest notch is inaudible: wait for the top of its sweep)
        for (int i = 0; i < (int) ((s.mode == deepPhase ? 3.33 : 0.8) * fs); ++i) m.process (0.0);
        std::vector<double> ir;
        for (int i = 0; i < len; ++i) ir.push_back (m.process (i == 0 ? 0.01 : 0.0));
        std::vector<double> mags;
        for (double f = 40.0; f < 30000.0; f *= 1.01)
        {
            double re = 0, im = 0;
            for (int i = 0; i < len; ++i) { re += ir[(size_t) i] * std::cos (tau * f * i / fs); im += ir[(size_t) i] * std::sin (tau * f * i / fs); }
            mags.push_back (20.0 * std::log10 (100.0 * std::hypot (re, im) + 1e-9));
        }
        int found = 0;
        for (size_t i = 12; i + 12 < mags.size(); ++i)
            if (mags[i] < mags[i - 1] && mags[i] <= mags[i + 1] && mags[i] < std::max (mags[i - 12], mags[i + 12]) - 1.0 && mags[i] < -12.0)
                ++found;
        check (found == notches, name + s.label + ": " + juce::String (found) + " notches (expected " + juce::String (notches) + ")");
    }

    // the original's JFETs distort with playing level; the 45's gate network cancels that; Script is cleaner than block
    auto thd = [&] (const Setup& s)
    {
        const auto o = runPedal (id, knobs (s, 0.35f), 2.0, [=] (int i) { return 0.25f * (float) std::sin (tau * 220.0 * i / 48000.0); });
        double h = 0;
        for (int k = 2; k < 8; ++k) h += juce::square ((double) toneMagnitude (o, 0, 220.0 * k, 48000, 96000, 48000.0));
        return 100.0 * std::sqrt (h) / toneMagnitude (o, 0, 220.0, 48000, 96000, 48000.0);
    };
    const auto block = thd (setups[2]), scripted = thd (setups[3]), fortyFive = thd (setups[1]);
    check (block > scripted && scripted > fortyFive, name + "distortion at 220 Hz: 90 block " + str (block, 2) + "%, 90 script " + str (scripted, 2) + "%, 45 script " + str (fortyFive, 2) + "%");

    Model m; m.prepare (fs); m.setControls (base); m.reset();
    const auto start = juce::Time::getMillisecondCounterHiRes();
    double sink = 0;
    for (int i = 0; i < (int) fs; ++i) sink += m.process (0.1 * std::sin (0.01 * i));
    std::cout << "        CPU " << str ((juce::Time::getMillisecondCounterHiRes() - start) / 10.0, 2) << "% of one core per channel" << (sink > 1e9 ? "!" : "") << "\n";
}
