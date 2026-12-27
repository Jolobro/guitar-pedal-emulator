// Boss CE-1 tests. Included by EngineTests.cpp (uses its helpers and ehxtest's).

/** Three independent parts, to run side by side: levels and distortion, LFO and clock, the sounds. */
static void ce1Tests (int part)
{
    std::cout << "Boss CE-1, part " << part << "\n";
    using namespace pe::ce1;
    const juce::String id = "bossce1", name = "CE-1: ";
    const auto base = defaultsFor (id);
    auto str = [] (double v, int places = 1) { return places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places); };
    auto controls = [] (const pe::KnobValues& k) { std::array<double, numKnobs> c {}; for (size_t i = 0; i < c.size(); ++i) c[i] = k[i]; return c; };
    constexpr double fs = 192000.0, tau = juce::MathConstants<double>::twoPi;

    // the factory waveforms: 440 Hz square, 8 mVpp into HIGH with Level full: 80 mV, 4 V, 240 mV and 350 mV at the jacks
    if (part == 0)
    {
        auto k = base; k[level] = 1.0f; k[input] = 1.0f; k[intensity] = 0.0f; k[output] = 1.0f;
        Model m; m.prepare (fs); m.setControls (controls (k)); m.reset();
        double pMax = 0, dMax = 0, wMax = 0;
        std::vector<double> c, d, w;
        for (int i = 0; i < 192000; ++i)
        {
            double a = 0, b = 0;
            m.process (std::sin (tau * 440.0 * i / fs) > 0 ? 0.004 : -0.004, a, b);
            if (i > 96000) { c.push_back (std::abs (m.preampVolts())); d.push_back (std::abs (a)); w.push_back (std::abs (b)); }
        }
        auto median = [] (std::vector<double>& v) { std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end()); return 2.0 * v[v.size() / 2]; };
        pMax = median (c); dMax = median (d); wMax = median (w);
        check (std::abs (pMax - 4.0) < 1.2, name + "preamp makes " + str (pMax, 2) + " Vpp of 8 mVpp in HIGH (factory: 4)");
        check (std::abs (dMax - 0.24) < 0.08 && std::abs (wMax - 0.35) < 0.12, name + "jacks give " + str (1000 * dMax, 0) + " mV dry and " + str (1000 * wMax, 0) + " mV wet (factory: 240 and 350)");
        std::cout << "        Q1 collector " << str (m.micCollectorVolts(), 2) << " V\n";
    }
    // the LFO and clock against the factory figures
    struct Sweep { double lo = 1e9, hi = 0, mean = 0, tMin = 1e9, tMax = 0, vMin = 1e9, vMax = -1e9, hz = 0; };
    auto sweep = [&] (bool vib, float inten, float dep, float rt)
    {
        Lfo l; Clock c; l.reset(); c.reset();
        const auto r1 = Lfo::ratePot (rt);
        constexpr double dt = Model::controlInterval / fs; // exactly as Model::control() steps them
        Sweep s; double last = 0; int n = 0, first = -1, lastCross = 0, crossings = 0;
        for (int i = 0; i < (int) (8 / dt); ++i)
        {
            l.step (dt, vib, inten, r1);
            c.step (dt, l.y, vib, dep);
            if (i < 2 / dt) { last = l.y; continue; }
            const auto ms = 1000.0 * c.delaySeconds(), v = l.y, t = 1e6 * c.period;
            s.lo = std::min (s.lo, ms); s.hi = std::max (s.hi, ms); s.mean += ms; ++n;
            s.tMin = std::min (s.tMin, t); s.tMax = std::max (s.tMax, t); s.vMin = std::min (s.vMin, v); s.vMax = std::max (s.vMax, v);
            if (last < 0 && v >= 0) { if (first < 0) first = i; else ++crossings; lastCross = i; }
            last = v;
        }
        s.mean /= n; s.hz = crossings / ((lastCross - first) * dt);
        std::cout << "        " << (vib ? "vibrato" : "chorus") << " int " << inten << " depth " << dep << " rate " << rt << ": " << str (s.hz, 2) << " Hz, LFO " << str (s.vMax - s.vMin)
                  << " Vpp, clock " << str (s.tMin) << ".." << str (s.tMax) << " us, delay " << str (s.lo, 2) << ".." << str (s.hi, 2) << " ms (mean " << str (s.mean, 2) << ")\n";
        return s;
    };
    if (part == 1)
    {
    const auto c0 = sweep (false, 0.0f, 0.5f, 0.5f), c1 = sweep (false, 1.0f, 0.5f, 0.5f);
    check (std::abs (c0.vMax - c0.vMin - 23.0) < 2.5, name + "chorus triangle is " + str (c0.vMax - c0.vMin) + " Vpp (factory: 23)");
    check (std::abs (c0.tMin - 5.0) < 1.5 && std::abs (c0.tMax - 16.0) < 1.5, name + "clock runs " + str (c0.tMin) + " to " + str (c0.tMax) + " us (factory: 5 to 16)");
    check (std::abs (c0.mean - 3.0) < 0.5, name + "chorus delay averages " + str (c0.mean, 2) + " ms (factory: 3)");
    check (c0.hz > 0.3 && c0.hz < 1.1 && c1.hz > 2.5 && c1.hz < 3.5, name + "Intensity is speed: " + str (c0.hz, 2) + " to " + str (c1.hz, 2) + " Hz (a player measured 1 to 3)");
    const auto v0 = sweep (true, 0.5f, 1.0f, 0.0f), v1 = sweep (true, 0.5f, 1.0f, 1.0f), vMid = sweep (true, 0.5f, 0.5f, 0.5f), vOff = sweep (true, 0.5f, 0.0f, 0.5f);
    check (std::abs (v0.hz - 3.2) < 0.8 && std::abs (v1.hz - 11.6) < 2.5, name + "vibrato runs " + str (v0.hz) + " to " + str (v1.hz) + " Hz (measured 3.2 to 11.6)");
    check (std::abs (v1.vMax - v1.vMin - 6.5) < 2.5, name + "vibrato sine is " + str (v1.vMax - v1.vMin) + " Vpp at full rate (factory: 6.5)");
    check (vOff.hi - vOff.lo < 0.35 * (vMid.hi - vMid.lo) && v1.hi - v1.lo > vMid.hi - vMid.lo, name + "Depth widens the vibrato");
    check (std::abs (vibratoHz (0.5) - vMid.hz) < 0.3, name + "the Rate read-out tells the truth");
    }

    // preamp: clean when low, dirty when up (Preamp switch on: the preamp alone)
    auto thd = [&] (float lvl, float high, float fx, float amp)
    {
        auto k = base; k[level] = lvl; k[input] = high; k[effect] = fx; k[preamp] = 1.0f;
        const auto o = runPedal (id, k, 1.0, [amp] (int i) { return amp * (float) std::sin (tau * 200.0 * i / 48000.0); });
        double h = 0; for (int n = 2; n < 12; ++n) h += juce::square ((double) toneMagnitude (o, 0, 200.0 * n, 24000, 48000));
        return std::sqrt (h) / toneMagnitude (o, 0, 200.0, 24000, 48000);
    };
    if (part == 0)
    {
    const auto clean = thd (0.5f, 0, 0, 0.2f), pushed = thd (1.0f, 0, 0, 0.5f), high = thd (0.75f, 1, 0, 0.2f);
    check (clean < 0.01 && pushed > 0.08 && high > 0.15, name + "distortion of the preamp alone: Level 5 " + str (100 * clean, 2) + "%, Level 10 dug in " + str (100 * pushed) + "%, High " + str (100 * high) + "%");
    }
    if (part != 2)
        return;

    // the three sounds
    using ehxtest::sweepSpreadDb;
    auto k = base; const auto chorusMoves = sweepSpreadDb (id, k, 1500.0);
    k[effect] = 0.0f; const auto normalMoves = sweepSpreadDb (id, k, 1500.0);
    check (chorusMoves > 6.0f && normalMoves < 0.5f, name + "Effect moves the comb (" + str (chorusMoves) + " dB), Normal doesn't (" + str (normalMoves) + " dB)");
    {   // the Preamp switch: no chorus whatever Effect says, the preamp's grit, and clean with both off
        auto alone = base; alone[preamp] = 1.0f; const auto moves = sweepSpreadDb (id, alone, 1500.0);
        auto two = alone; two[effect] = 0.0f;
        const auto one = sineGainDb (id, alone, 440.0, 0.05f), other = sineGainDb (id, two, 440.0, 0.05f);
        check (moves < 0.5f && std::abs (one - other) < 0.05f, name + "Preamp stops the chorus (" + str (moves) + " dB) and sounds the same whatever Effect says");
        const auto in = [] (int i) { return 0.8f * (float) std::sin (tau * 200.0 * i / 48000.0); };
        const auto grit = runPedal (id, alone, 0.6, in), clean = runPedal (id, k, 0.6, in);
        const auto third = [&] (const auto& o) { return toneMagnitude (o, 0, 600.0, 14400, 28800) / toneMagnitude (o, 0, 200.0, 14400, 28800); };
        check (third (grit) > 0.02f && third (clean) < 1e-3f && std::abs (sineGainDb (id, k, 440.0, 0.05f)) < 0.1f,
               name + "dug in, the preamp breaks up (3rd harmonic " + str (100.0 * third (grit), 1) + "%); with Preamp off, Normal is the clean signal");
        printResponse ("Preamp alone", id, alone);
    }
    k = base; k[output] = 1.0f;
    const auto st = runPedal (id, k, 3.0, [] (int i) { return 0.1f * (float) std::sin (tau * 1500.0 * i / 48000.0); });
    auto spread = [&] (int ch) { float lo = 1e9f, hi = 0; for (int s = 24000; s + 2400 <= st.getNumSamples(); s += 1200) { const auto r = rmsOf (st, ch, s, s + 2400); lo = std::min (lo, r); hi = std::max (hi, r); } return juce::Decibels::gainToDecibels (hi / lo); };
    check (spread (0) < 0.5f && spread (1) < 1.5f && rmsOf (st, 1, 24000, 48000) > 0.01f, name + "stereo is dry left, wet alone right (level moves " + str (spread (0)) + " / " + str (spread (1)) + " dB)");
    {   // the gate: silent wet side when nobody plays
        const auto quiet = runPedal (id, k, 2.0, [] (int) { return 0.0f; });
        check (rmsOf (quiet, 1, 48000, 96000) < 2e-6f, name + "the noise gate mutes the hiss (" + str (juce::Decibels::gainToDecibels (rmsOf (quiet, 1, 48000, 96000), -200.0f), 0) + " dB)");
    }
    auto all = base; all.fill (1.0f);
    const auto hot = runPedal (id, all, 2.0, [] (int i) { return 3.0f * pluck (i); });
    check (allFiniteIn (hot) && hot.getMagnitude (0, 0, hot.getNumSamples()) < 3.0f, name + "everything up with a hot signal stays bounded (peak " + str (hot.getMagnitude (0, 0, hot.getNumSamples()), 2) + " V)");
}
