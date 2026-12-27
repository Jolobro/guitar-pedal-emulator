// Dunlop Cry Baby (seven wahs) tests. Included by EngineTests.cpp (uses its helpers).

static void wahTests()
{
    std::cout << "Dunlop Cry Baby (seven wahs)\n";
    namespace w = pe::wah;
    using K = w::Model::Knob;
    const juce::String id = "dunlopcrybaby";
    const auto base = defaultsFor (id);
    constexpr double tau = juce::MathConstants<double>::twoPi;
    { // the solver's inductor against theory: 0.5 H and 10n ring at 2251 Hz
        pe::cs::Circuit c;
        const auto in = c.node(), out = c.node();
        const auto s = c.voltageSource (in);
        c.resistor (in, out, 100e3);
        c.inductor (out, 0, 0.5);
        c.capacitor (out, 0, 10e-9);
        const auto pr = c.addProbe (out);
        double worst = 0.0;
        for (double f : { 500.0, 1500.0, 2250.8, 4000.0 })
        {
            c.setSource (s, 0.0);
            c.prepare (192000.0);
            double re = 0, im = 0;
            for (int i = 0; i < 192000; ++i)
            {
                const auto a = tau * f * i / 192000.0;
                c.setSource (s, std::sin (a));
                c.process();
                if (i >= 96000) { re += c.probe (pr) * std::sin (a); im += c.probe (pr) * std::cos (a); }
            }
            const auto b = tau * f * 10e-9 - 1.0 / (tau * f * 0.5);
            const auto want = 1.0 / std::sqrt (1.0 + b * b * 1e10), got = std::sqrt (re * re + im * im) / 48000.0;
            worst = std::max (worst, std::abs (20.0 * std::log10 (got / want)));
        }
        check (worst < 0.1, "Solver: inductor matches theory within " + juce::String (worst, 3) + " dB");
    }
    // peak frequency, height and width from a small impulse's spectrum
    struct Peak { double hz, db, q; };
    auto peakOf = [&] (const pe::KnobValues& kv)
    {
        w::Model m; m.prepare (96000.0); m.setControls (kv); m.reset();
        std::vector<double> h (24000);
        for (size_t i = 0; i < h.size(); ++i) h[i] = m.process (i == 0 ? 0.01 : 0.0) * 100.0;
        const auto rest = h.back();
        auto mag = [&] (double f)
        {
            double re = 0, im = 0;
            for (size_t i = 0; i < h.size(); ++i) { re += (h[i] - rest) * std::cos (tau * f * (double) i / 96000.0); im += (h[i] - rest) * std::sin (tau * f * (double) i / 96000.0); }
            return std::sqrt (re * re + im * im);
        };
        double best = 0, at = 0;
        const double step = std::pow (2.0, 1.0 / 48.0);
        for (double f = 60; f < 6000; f *= step) if (const auto a = mag (f); a > best) { best = a; at = f; }
        double lo = at, hi = at;
        while (lo > 20 && mag (lo) > best * 0.7071) lo /= 1.005;
        while (hi < 20000 && mag (hi) > best * 0.7071) hi *= 1.005;
        return Peak { at, 20.0 * std::log10 (best), at / (hi - lo) };
    };
    w::Model dc; dc.prepare (192000.0);
    Peak heel[w::numTypes], toe[w::numTypes];
    for (int t = 0; t < w::numTypes; ++t)
    {
        auto kv = base; kv[K::type] = pe::rotaryValue (t, w::numTypes);
        juce::String line = "        " + w::typeNames()[(size_t) t].paddedRight (' ', 12) + " Vc " + juce::String (dc.collectorVolts (t), 2) + " Vb2 " + juce::String (dc.followerBaseVolts (t), 2) + " | ";
        bool rises = true; double last = 0.0;
        for (float pos : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            kv[K::treadle] = pos;
            const auto p = peakOf (kv);
            if (pos == 0.0f) heel[t] = p;
            rises = rises && p.hz > last; last = p.hz;
            toe[t] = p;
            line << juce::String (p.hz, 0) << " Hz " << juce::String (p.db, 1) << " dB Q" << juce::String (p.q, 1) << "  ";
        }
        std::cout << line << "\n";
        check (rises && toe[t].hz > 2.5 * heel[t].hz, w::typeNames()[(size_t) t] + ": sweeps up from heel to toe");
    }
    check (std::abs (heel[w::cryBaby].hz - 450.0) < 60.0 && std::abs (toe[w::cryBaby].hz - 1600.0) < 120.0, "Cry Baby: sweeps the published 450 Hz to 1.6 kHz");
    check (std::abs (dc.collectorVolts (w::cryBaby) - 4.9) < 0.4 && std::abs (dc.followerBaseVolts (w::cryBaby) - 4.3) < 0.3, "Cry Baby: rests at the published bias voltages (4.9 / 4.3 V)");
    check (heel[w::clyde].q > 1.2 * heel[w::v846].q, "Clyde: a sharper peak than the V846");
    check (heel[w::bass].hz < 0.5 * heel[w::cryBaby].hz, "Bass: sweeps far lower");
    {
        const auto dry = runPedal ("cleanboost", [] { pe::KnobValues x {}; x.fill (0.0f); return x; }(), 1.0, [] (int i) { return pluck (i); });
        const auto dryRms = rmsOf (dry, 0, 0, dry.getNumSamples());
        for (int t = 0; t < w::numTypes; ++t)
        {
            auto kv = base; kv[K::type] = pe::rotaryValue (t, w::numTypes);
            const auto name = w::typeNames()[(size_t) t];
            const auto o = runPedal (id, kv, 1.0, [] (int i) { return pluck (i); });
            const auto db = juce::Decibels::gainToDecibels (rmsOf (o, 0, 0, o.getNumSamples()) / dryRms);
            check (allFiniteIn (o) && std::abs (db) < 9.0f, name + ": level " + juce::String (db, 1) + " dB re dry");
            // Q: sharper clockwise, and full up must still die away instead of oscillating, wherever the treadle is
            kv[K::q] = 0.0f; const auto dull = peakOf (kv).q;
            kv[K::q] = 1.0f; const auto sharp = peakOf (kv).q;
            bool settles = true;
            for (float pos : { 0.0f, 0.2f, 0.35f, 0.5f, 0.65f, 0.8f, 1.0f })
            {
                kv[K::treadle] = pos;
                const auto r = runPedal (id, kv, 1.5, [] (int i) { return i < 2400 ? pluck (i) : 0.0f; });
                settles = settles && allFiniteIn (r) && rmsOf (r, 0, 60000, 72000) < 0.001f;
            }
            check (sharp > 1.3 * dull && settles, name + ": Q " + juce::String (dull, 1) + " to " + juce::String (sharp, 1) + ", never howls");
        }
    }
    { // a fast treadle sweep under a loud note, on every circuit: finite, bounded, the solver always converges
        for (int t = 0; t < w::numTypes; ++t)
        {
            w::Model m; m.prepare (192000.0);
            auto kv = base; kv[K::type] = pe::rotaryValue (t, w::numTypes); kv[K::q] = 1.0f;
            double peak = 0.0;
            for (int i = 0; i < 192000; ++i)
            {
                if (i % 32 == 0) { kv[K::treadle] = 0.5f + 0.5f * (float) std::sin (tau * 4.0 * i / 192000.0); m.setControls (kv); }
                peak = std::max (peak, std::abs (m.process (1.0 * std::sin (tau * 196.0 * i / 192000.0))));
            }
            check (std::isfinite (peak) && peak < 9.0 && m.solverFailures (t) == 0, w::typeNames()[(size_t) t] + ": fast sweep stays within the 9 V supply (" + juce::String (peak, 1) + " V)");
        }
    }
    auto kv = base; kv[K::volume] = 0.0f;
    check (sineGainDb (id, kv, 440.0, 0.05f) < -80.0f, "Cry Baby: Volume 0 is silent");
    auto all = base; all[K::q] = all[K::volume] = 1.0f;
    hotPluck<pe::DunlopWah> (id, "Cry Baby, Q and Volume up", all);
}
