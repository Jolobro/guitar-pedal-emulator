// SIB! Varidrive tests. Included by EngineTests.cpp (uses its helpers).

static void varidriveTests()
{
    std::cout << "SIB! Varidrive\n";
    using K = pe::varidrive::Model::Knob;
    const juce::String id = "sibvaridrive";
    const auto base = defaultsFor (id);
    {
        pe::varidrive::Model m; m.prepare (192000.0); m.setControls (base); m.reset();
        check (m.plate1Volts() > 120.0 && m.plate1Volts() < 200.0 && std::abs (m.plate1Volts() - m.plate2Volts()) < 3.0 && m.cathodeVolts() > 0.8 && m.cathodeVolts() < 2.0,
               "Varidrive: tube rests at " + juce::String (m.plate1Volts(), 0) + " / " + juce::String (m.plate2Volts(), 0) + " V plates, " + juce::String (m.cathodeVolts(), 2) + " V cathode");
    }
    // distortion and level of a 220 Hz note
    auto measure = [&] (const pe::KnobValues& k, double amp)
    {
        pe::varidrive::Model m; m.prepare (192000.0); m.setControls (k); m.reset();
        double s = 0, co = 0, sum = 0, dc = 0;
        constexpr int n = 96000;
        for (int i = 0; i < 2 * n; ++i)
        {
            const auto a = juce::MathConstants<double>::twoPi * 220.0 * i / 192000.0, y = m.process (amp * std::sin (a));
            if (i >= n) { s += y * std::sin (a); co += y * std::cos (a); sum += y * y; dc += y; }
        }
        const auto fund = 2.0 * (s * s + co * co) / ((double) n * n), total = sum / n - dc * dc / ((double) n * n);
        return std::pair { std::sqrt (std::max (0.0, total - fund) / fund), std::sqrt (total) };
    };
    double thd[2][5] {};
    const float drives[] { 0.1f, 0.3f, 0.5f, 0.7f, 1.0f };
    for (int full = 0; full < 2; ++full)
        for (int i = 0; i < 5; ++i)
        {
            auto k = base; k[K::gain] = (float) full; k[K::drive] = drives[i];
            const auto [t, rms] = measure (k, 0.15);
            thd[full][i] = t;
            std::cout << "        drive " << drives[i] << (full ? " Full" : " Half") << ": distortion " << juce::String (100.0 * t, 1) << "%, " << juce::String (rms, 3) << " V rms\n";
        }
    check (thd[1][0] < 0.05, "Varidrive: Drive at 1 is a clean boost (" + juce::String (100 * thd[1][0], 1) + "%)");
    check (thd[1][4] > 0.25, "Varidrive: Drive full up saturates (" + juce::String (100 * thd[1][4], 0) + "%)");
    check (thd[0][2] < 0.8 * thd[1][2], "Varidrive: Half gain is cleaner at the same Drive");
    {
        auto k = base; const auto full = sineGainDb (id, k, 400.0, 0.0002f);
        k[K::gain] = 0.0f; const auto diff = full - sineGainDb (id, k, 400.0, 0.0002f);
        check (diff > 4.5f && diff < 9.0f, "Varidrive: Half takes " + juce::String (diff, 1) + " dB off");
    }
    printResponse ("Default", id, base);
    auto span = [&] (int knob, double f)
    {
        auto k = base; k[(size_t) knob] = 1.0f; const auto hi = sineGainDb (id, k, f, 0.0002f);
        k[(size_t) knob] = 0.0f; return hi - sineGainDb (id, k, f, 0.0002f);
    };
    const auto lows = span (K::bass, 80.0), mids = span (K::middle, 500.0), highs = span (K::treble, 4000.0);
    check (lows > 8.0f && mids > 6.0f && highs > 8.0f, "Varidrive: tone ranges: Bass " + juce::String (lows, 1) + " dB at 80 Hz, Middle "
           + juce::String (mids, 1) + " dB at 500 Hz, Treble " + juce::String (highs, 1) + " dB at 4 kHz");
    auto k = base; k[K::volume] = 0.0f;
    check (sineGainDb (id, k, 440.0, 0.05f) < -80.0f, "Varidrive: Volume 0 is silent");
    auto all = base; all.fill (1.0f);
    hotPluck<pe::SIBVaridrive> (id, "Varidrive, everything up", all);
}

/** Four independent parts, to run side by side: tube, echo times, repeats, tone and solver. */
static void echodriveTests (int part)
{
    std::cout << "SIB! Echodrive, part " << part << "\n";
    namespace ed = pe::echodrive;
    const juce::String id = "sibechodrive", name = "Echodrive: ";
    const auto base = defaultsFor (id);
    auto str = [] (double v, int places = 1) { return juce::String (v, places); };
    static constexpr double tau = juce::MathConstants<double>::twoPi;
    if (part == 0)
    {
        ed::Model m; m.prepare (192000.0); m.setControls (base); m.reset();
        std::cout << "        plates " << str (m.plate1Volts(), 0) << " / " << str (m.plate2Volts(), 0) << " V, cathode " << str (m.cathodeVolts(), 2)
                  << " V, JFET source " << str (m.jfetSourceVolts(), 3) << " V (schematic 0.385), drain " << str (m.jfetDrainVolts(), 2) << " V (schematic 11.30)\n";
        check (m.plate1Volts() > 70.0 && m.plate1Volts() < 130.0 && std::abs (m.jfetSourceVolts() - 0.385) < 0.05 && std::abs (m.jfetDrainVolts() - 11.3) < 0.2,
               name + "rests where the schematic says");
    }
    // Noel's setting: Mix at zero is the tube alone
    if (part == 0)
    {
        printResponse ("tube alone", id, base);
        auto k = base; k[ed::repeat] = k[ed::recordLevel] = k[ed::delay] = 0.0f;
        const auto down = sineGainDb (id, k, 440.0, 0.1f);
        k[ed::recordLevel] = 1.0f; k[ed::repeat] = 0.4f;
        check (std::abs (down - sineGainDb (id, k, 440.0, 0.1f)) < 0.3f, name + "with Mix at zero the echo knobs don't matter");
        const auto o = runPedal (id, base, 1.5, [] (int i) { return i < 2400 ? 0.3f * (float) std::sin (tau * 500.0 * i / 48000.0) : 0.0f; });
        const auto left = juce::Decibels::gainToDecibels (rmsOf (o, 0, 12000, 48000) / rmsOf (o, 0, 480, 2400));
        check (left < -50.0f, name + "with Mix at zero there is no echo (" + str (left) + " dB)");
        double thd[4] {};
        const double amps[] { 0.1, 0.3, 1.0, 2.0 };
        for (int j = 0; j < 4; ++j)
        {
            const auto amp = (float) amps[j];
            const auto s = runPedal (id, base, 1.0, [amp] (int i) { return amp * (float) std::sin (tau * 200.0 * i / 48000.0); });
            double h = 0.0;
            for (int n = 2; n < 12; ++n) h += juce::square ((double) toneMagnitude (s, 0, 200.0 * n, 24000, 48000));
            thd[j] = std::sqrt (h) / toneMagnitude (s, 0, 200.0, 24000, 48000);
            std::cout << "        " << amps[j] << " V in: distortion " << str (100.0 * thd[j]) << "%\n";
        }
        check (thd[0] < 0.01 && thd[2] > 2.0 * thd[1] && thd[3] > 0.06, name + "clean when played softly, breaks up when dug in");
        k = base; k[ed::volume] = 0.0f;
        check (sineGainDb (id, k, 440.0, 0.05f) < -80.0f, name + "Volume 0 is silent");
    }
    // echo times, and how many repeats: a 20 ms burst, Mix full up
    auto burst = [] (int i) { return i < 960 ? 0.2f * (float) std::sin (tau * 500.0 * i / 48000.0) : 0.0f; };
    if (part == 1)
    for (auto [type, knob, want] : { std::tuple { 0.0f, 0.0f, 41.0 }, { 0.0f, 1.0f, 410.0 }, { 0.5f, 1.0f, 400.0 }, { 1.0f, 0.0f, 200.0 }, { 1.0f, 1.0f, 1300.0 } })
    {
        auto k = base; k[ed::mix] = 1.0f; k[ed::repeat] = 0.0f; k[ed::echoType] = type; k[ed::delay] = knob;
        const auto o = runPedal (id, k, want / 1000.0 + 0.3, burst);
        int at = 0; float best = 0.0f;
        for (int w = 960; w + 960 < o.getNumSamples(); w += 48)
            if (const auto r = rmsOf (o, 0, w, w + 960); r > best) { best = r; at = w; }
        check (best > 0.01f && std::abs (at / 48.0 - want) < 4.0, name + "echo at " + str (at / 48.0, 0) + " ms (want " + str (want, 0) + ")");
    }
    // the build document's calibration: Short, Mix, Delay, Drive and Repeat at half give 15 to 20 audible repeats
    if (part == 2)
    for (float type : { 0.0f, 0.5f })
    {
        auto k = base; k[ed::mix] = k[ed::delay] = k[ed::recordLevel] = k[ed::repeat] = 0.5f; k[ed::echoType] = type;
        const auto period = (int) std::lround (48000.0 * ed::delayFor (0.5, ed::echoOf (type)));
        const auto o = runPedal (id, k, 7.0, burst);
        auto level = [&] (int n) { return rmsOf (o, 0, n * period, n * period + 1440); };
        int audible = 0;
        juce::String line = "        repeats:";
        for (int n = 1; n < 28; ++n)
        {
            const auto db = juce::Decibels::gainToDecibels (level (n) / level (1));
            line << " " << juce::String (juce::roundToInt (db));
            if (audible == n - 1 && db > -40.0f) audible = n;
        }
        std::cout << line << "\n";
        check (audible >= 10 && audible <= 24, name + (type > 0.0f ? "Short" : "Analog") + " has " + juce::String (audible) + " audible repeats at half (build notes: 15 to 20)");
        k[ed::repeat] = 0.0f;
        const auto one = runPedal (id, k, 1.5, burst);
        const auto second = juce::Decibels::gainToDecibels (rmsOf (one, 0, 2 * period, 2 * period + 1440) / rmsOf (one, 0, period, period + 1440));
        check (second < -20.0f, name + "Repeat 0 is a single echo (the next is " + str (second) + " dB, bleeding back through the Mix network)");
        k[ed::repeat] = k[ed::recordLevel] = 1.0f; k[ed::delay] = 0.2f;
        const auto run = runPedal (id, k, 6.0, burst);
        check (rmsOf (run, 0, 48000 * 5, 48000 * 6) > 0.05f && allFiniteIn (run), name + "everything up runs away (" + str (rmsOf (run, 0, 48000 * 5, 48000 * 6), 2) + " V rms)");
    }
    if (part != 3)
        return;
    { // each repeat is darker
        auto k = base; k[ed::mix] = 1.0f; k[ed::repeat] = 0.0f; k[ed::echoType] = 0.5f;
        auto dry = base;
        auto at = [&] (double f) { return sineGainDb (id, k, f, 0.02f) - sineGainDb (id, dry, f, 0.02f); }; // against the tube's own tone
        for (float type : { 0.0f, 0.5f, 1.0f })
        {
            k[ed::echoType] = type;
            const auto dark = at (4000.0) - at (500.0);
            check (dark < -2.5f, name + "echo is dark: 4 kHz is " + str (dark) + " dB re 500 Hz (" + pe::SIBEchodrive::makeInfo().knobs[ed::echoType].format (type) + ")");
        }
    }
    auto all = base; all[ed::volume] = all[ed::recordLevel] = 1.0f;
    hotPluck<pe::SIBEchodrive> (id, "Echodrive, tube and record level up", all);
    all[ed::mix] = 0.5f; all[ed::echoType] = 0.5f; all[ed::delay] = 0.0f;
    hotPluck<pe::SIBEchodrive> (id, "Echodrive, digital at 20 ms", all);
}
