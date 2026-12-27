// EBS ValveDrive DI tests. Included by EngineTests.cpp (uses its helpers).

static void valveDriveTests()
{
    std::cout << "EBS Valve Drive DI\n";
    using K = pe::valvedrive::Model::Knob;
    const juce::String id = "ebsvalvedrive";
    const auto base = defaultsFor (id);
    {
        pe::valvedrive::Model m; m.prepare (192000.0); m.setControls (base); m.reset();
        check (m.plate1Volts() > 150.0 && m.plate1Volts() < 230.0 && m.cathodeVolts() > 0.9 && m.cathodeVolts() < 2.0,
               "Valve Drive: tubes rest at " + juce::String (m.plate1Volts(), 0) + " V plate, " + juce::String (m.cathodeVolts(), 2) + " V cathode");
    }
    // the manual's figures: +6 dB at Gain's centre, +26 dB at the top
    {
        auto k = base; k[K::volume] = 0.5f; k[K::treble] = k[K::bass] = 0.0f; k[K::middle] = 1.0f;
        k[K::gain] = 0.5f; const auto mid = sineGainDb (id, k, 1000.0, 0.0002f);
        k[K::gain] = 1.0f; const auto top = sineGainDb (id, k, 1000.0, 0.0002f);
        k[K::gain] = 0.0f; const auto off = sineGainDb (id, k, 1000.0, 0.01f);
        check (std::abs (top - 26.0f) < 1.5f && std::abs (mid - 6.0f) < 2.0f && off < -50.0f,
               "Valve Drive: Gain " + juce::String (off, 0) + " / " + juce::String (mid, 1) + " / " + juce::String (top, 1) + " dB (manual: -inf / +6 / +26)");
    }
    // the manual's filter graphs, relative to all three controls full up at 10 kHz (-5.7 dB there)
    {
        auto k = base; k[K::gain] = 0.3f; k[K::treble] = k[K::middle] = k[K::bass] = 1.0f;
        const auto ref = sineGainDb (id, k, 10000.0, 0.0002f);
        struct Point { float t, m, b; double f; float db; };
        float worst = 0.0f;
        for (auto p : { Point { 1, 1, 1, 100, -9.6f }, { 1, 1, 1, 270, -12.8f }, { 1, 1, .5f, 80, -9.8f }, { 1, 1, 0, 100, -14.2f },
                        { .5f, 1, 1, 350, -12.2f }, { .5f, 1, 1, 10000, -8.85f }, { 0, 1, 1, 10000, -12.35f },
                        { 1, .5f, 1, 330, -16.1f }, { 1, 0, 1, 383, -23.8f }, { 0, 1, 0, 100, -13.7f }, { 0, 1, 0, 1000, -12.6f } })
        {
            k[K::treble] = p.t; k[K::middle] = p.m; k[K::bass] = p.b;
            const auto got = sineGainDb (id, k, p.f, 0.0002f) - ref - 5.7f;
            worst = std::max (worst, std::abs (got - p.db));
            std::cout << "        T " << p.t << " M " << p.m << " B " << p.b << " @ " << p.f << " Hz: " << juce::String (got, 1) << " (manual " << juce::String (p.db, 1) << ")\n";
        }
        check (worst < 2.0f, "Valve Drive: filters follow the manual's graphs (worst " + juce::String (worst, 1) + " dB)");
    }
    for (float v : { 0.0f, 1.0f })
    {
        auto k = base; k[K::vintage] = v;
        printResponse (v > 0.5f ? "Vintage" : "Modern", id, k);
    }
    {
        auto k = base;
        auto at = [&] (float v, double f) { k[K::vintage] = v; return sineGainDb (id, k, f, 0.0002f); };
        const auto mids = at (1.0f, 400.0) - at (0.0f, 400.0), deep = at (1.0f, 40.0) - at (0.0f, 40.0);
        check (mids > 3.0f && mids - deep > 3.0f, "Valve Drive: Vintage lifts the mids (+" + juce::String (mids, 1) + " dB) over the deep bass (+" + juce::String (deep, 1) + " dB)");
        double thd[4][2] {};
        // compression: how much a 20 dB louder note comes out louder
        auto growth = [&] (float v) { k[K::vintage] = v; return 20.0f + sineGainDb (id, k, 220.0, 0.45f) - sineGainDb (id, k, 220.0, 0.045f); };
        k[K::gain] = 0.7f;
        const auto modern = growth (0.0f), vintage = growth (1.0f);
        for (float gn : { 0.3f, 0.5f, 0.7f, 1.0f })
            for (float v : { 0.0f, 1.0f })
            {
                pe::valvedrive::Model m; m.prepare (192000.0);
                auto kk = base; kk[K::gain] = gn; kk[K::vintage] = v;
                m.setControls (kk); m.reset();
                double s = 0, co = 0, sum = 0, dc = 0; int n = 0; // distortion of a 200 Hz, 0.45 V note after 0.5 s
                for (int i = 0; i < 144000; ++i)
                {
                    const auto a = juce::MathConstants<double>::twoPi * 200.0 * i / 192000.0, y = m.process (0.45 * std::sin (a));
                    if (i >= 96000) { s += y * std::sin (a); co += y * std::cos (a); sum += y * y; dc += y; ++n; }
                }
                const auto fund = 2.0 * (s * s + co * co) / ((double) n * n), total = sum / n - dc * dc / ((double) n * n);
                std::cout << "        gain " << gn << (v > 0.5f ? " Vintage" : " Modern") << ": distortion " << juce::String (100.0 * std::sqrt (std::max (0.0, total - fund) / fund), 1)
                          << "%, " << juce::String (std::sqrt (total), 2) << " V rms\n";
                thd[gn > 0.9f ? 3 : gn > 0.6f ? 2 : gn > 0.4f ? 1 : 0][v > 0.5f] = std::sqrt (std::max (0.0, total - fund) / fund);
            }
        check (thd[1][1] > 1.5 * thd[1][0], "Valve Drive: Vintage breaks up sooner than Modern");
        check (vintage < modern - 1.0f && modern < 20.0f, "Valve Drive: Vintage compresses more at Gain 7 (20 dB louder in: Modern +" + juce::String (modern, 1) + ", Vintage +" + juce::String (vintage, 1) + " dB)");
        k = base; const auto open = sineGainDb (id, k, 400.0, 0.0002f); k[K::pad] = 1.0f;
        check (std::abs (open - sineGainDb (id, k, 400.0, 0.0002f) - 10.0f) < 0.2f, "Valve Drive: Pad takes off 10 dB");
        k = base; k[K::volume] = 0.0f;
        check (sineGainDb (id, k, 440.0, 0.05f) < -60.0f, "Valve Drive: Volume 0 is silent");
    }
    auto all = base; all[K::volume] = all[K::treble] = all[K::middle] = all[K::bass] = all[K::gain] = 1.0f;
    hotPluck<pe::EBSValveDrive> (id, "Valve Drive, Modern", all);
    all[K::vintage] = 1.0f;
    hotPluck<pe::EBSValveDrive> (id, "Valve Drive, Vintage", all);
}

static void multiDriveTests()
{
    std::cout << "EBS MultiDrive\n";
    using K = pe::multidrive::Model::Knob;
    const juce::String id = "ebsmultidrive";
    const auto base = defaultsFor (id);
    const char* names[] { "Flat", "Std", "Tubesim" };
    // distortion of a sine, and its fundamental's level, from the model itself
    auto measure = [&] (pe::KnobValues k, double hz, double amp)
    {
        pe::multidrive::Model m; m.prepare (192000.0); m.setControls (k); m.reset();
        double s = 0, co = 0, sum = 0, dc = 0;
        constexpr int n = 96000;
        for (int i = 0; i < 2 * n; ++i)
        {
            const auto a = juce::MathConstants<double>::twoPi * hz * i / 192000.0, y = m.process (amp * std::sin (a));
            if (i >= n) { s += y * std::sin (a); co += y * std::cos (a); sum += y * y; dc += y; }
        }
        const auto fund = 2.0 * (s * s + co * co) / ((double) n * n), total = sum / n - dc * dc / ((double) n * n);
        return std::pair { std::sqrt (std::max (0.0, total - fund) / fund), std::sqrt (total) };
    };
    // DRIVE: 0 to 60 dB
    {
        auto k = base; k[K::mode] = 0.0f;
        k[K::drive] = 0.0f; const auto lo = sineGainDb (id, k, 1000.0, 0.00001f);
        k[K::drive] = 1.0f; const auto hi = sineGainDb (id, k, 1000.0, 0.00001f);
        check (std::abs (hi - lo - 60.0f) < 1.0f && std::abs (lo) < 2.0f, "MultiDrive: Drive spans " + juce::String (lo, 1) + " to " + juce::String (hi, 1) + " dB (manual: 0 to 60)");
        k[K::drive] = 0.0f;
        const auto mid = sineGainDb (id, k, 1000.0, 0.001f), a = sineGainDb (id, k, 35.0, 0.001f) - mid, b = sineGainDb (id, k, 12000.0, 0.001f) - mid;
        check (a > -4.5f && a < -1.5f && b > -4.0f && b < -2.0f, "MultiDrive: effect bandwidth, " + juce::String (a, 1) + " dB at 35 Hz, " + juce::String (b, 1) + " dB at 12 kHz (manual: -3)");
    }
    {
        auto k = base; k[K::drive] = 0.0f;
        float worst = 0.0f;
        for (double f : { 40.0, 100.0, 250.0, 600.0, 1500.0 })
            worst = std::max (worst, std::abs (sineGainDb (id, k, f, 0.001f) - sineGainDb (id, k, 40.0, 0.001f)));
        check (worst < 1.0f, "MultiDrive: Std with Drive at 0 is clean and even (within " + juce::String (worst, 1) + " dB, 40 Hz - 1.5 kHz)");
    }
    for (float mode : { 0.5f, 1.0f })
    {
        auto k = base; k[K::mode] = mode;
        const auto deep = sineGainDb (id, k, 45.0, 0.0002f);
        float lowest = 100.0f;
        for (double f = 60.0; f < 1000.0; f *= 1.12)
            lowest = std::min (lowest, sineGainDb (id, k, f, 0.0002f));
        check (lowest > deep - 3.0f, juce::String ("MultiDrive: ") + names[juce::roundToInt (mode * 2.0f)] + " has no hole where the clean lows meet the drive (" + juce::String (lowest - deep, 1) + " dB)");
    }
    for (float mode : { 0.0f, 0.5f, 1.0f })
    {
        auto k = base; k[K::mode] = mode;
        printResponse (names[juce::roundToInt (mode * 2.0f)], id, k);
        for (float dr : { 0.3f, 0.5f, 0.8f })
        {
            k[K::drive] = dr;
            const auto [thd, rms] = measure (k, 400.0, 0.15);
            std::cout << "        drive " << dr << ": distortion " << juce::String (100.0 * thd, 1) << "%, " << juce::String (rms, 2) << " V rms at 400 Hz\n";
        }
    }
    {
        auto k = base; k[K::drive] = 0.8f;
        auto lowThd = [&] (float mode) { k[K::mode] = mode; return measure (k, 50.0, 0.2).first; };
        const auto flat = lowThd (0.0f), standard = lowThd (0.5f);
        check (standard < 0.8 * flat, "MultiDrive: Std keeps a 50 Hz note cleaner than Flat (" + juce::String (100 * standard, 0) + "% against " + juce::String (100 * flat, 0) + "%)");
        k = base;
        auto growth = [&] (float mode) { k[K::mode] = mode; return 20.0 * std::log10 (measure (k, 400.0, 0.2).second / measure (k, 400.0, 0.02).second); };
        const auto a = growth (0.5f), b = growth (1.0f);
        check (b < a - 1.0, "MultiDrive: Tubesim compresses more (20 dB louder in: Std +" + juce::String (a, 1) + ", Tubesim +" + juce::String (b, 1) + " dB)");
        auto thd = [&] (float mode) { k[K::mode] = mode; return measure (k, 400.0, 0.1).first; };
        const auto t1 = thd (0.5f), t2 = thd (1.0f);
        check (t2 > t1, "MultiDrive: Tubesim adds harmonics (" + juce::String (100 * t1, 1) + " -> " + juce::String (100 * t2, 1) + "%)");
        auto tilt = [&] (float mode) { k[K::mode] = mode; return sineGainDb (id, k, 6000.0, 0.0005f) - sineGainDb (id, k, 800.0, 0.0005f); };
        check (tilt (1.0f) < tilt (0.5f) - 2.0f, "MultiDrive: Tubesim softens the top");
    }
    {
        auto k = base; k[K::mode] = 0.0f;
        const auto p = sineGainDb (id, k, 800.0, 0.0001f); k[K::input] = 1.0f;
        check (std::abs (p - sineGainDb (id, k, 800.0, 0.0001f) - 12.0f) < 0.3f, "MultiDrive: Active takes 12 dB off the drive");
        k = base; k[K::volume] = 0.0f;
        check (sineGainDb (id, k, 440.0, 0.05f) < -80.0f, "MultiDrive: Volume 0 is silent");
    }
}
