// EAE Longsword tests: the model against the plots in EAE's technical manual (v1.2).
// Included by EngineTests.cpp (uses its helpers).

static void longswordTests()
{
    std::cout << "EAE Longsword\n";
    using M = pe::longsword::Model;
    using K = M::Knob;
    const juce::String id = "eaelongsword";
    const auto base = defaultsFor (id);
    auto neutral = base;
    neutral[K::volume] = neutral[K::mid] = neutral[K::low] = neutral[K::high] = neutral[K::diode] = 0.5f;
    neutral[K::drive] = 0.0f;
    neutral[K::shift] = 1.0f;

    // Figures 2 and 3, read off the plots: dBV out at each frequency, Drive at minimum, Volume halfway
    {
        const double f[] = { 100, 200, 400, 1000, 1600, 2500, 4000, 6300, 10000 };
        struct Curve { const char* name; float low, high, mid, shift; double db[9]; };
        const Curve curves[] = {
            { "neutral",          0.5f, 0.5f, 0.5f, 1.0f, { -35.31, -30.17, -26.73, -26.60, -27.52, -28.69, -30.95, -34.45, -39.48 } },
            { "Low and High up",  1.0f, 1.0f, 0.5f, 1.0f, { -23.13, -21.85, -22.55, -25.92, -25.67, -24.05, -23.21, -24.06, -26.56 } },
            { "Low and High down",0.0f, 0.0f, 0.5f, 1.0f, { -47.02, -38.58, -30.80, -26.80, -28.07, -31.22, -36.54, -43.65, -52.52 } },
            { "Mid up at 1 kHz",  0.5f, 0.5f, 1.0f, 1.0f, { -35.52, -29.63, -23.65, -14.67, -17.92, -23.87, -28.89, -33.81, -39.38 } },
            { "Mid down at 1 kHz",0.5f, 0.5f, 0.0f, 1.0f, { -36.04, -31.62, -30.38, -39.12, -37.70, -34.21, -33.76, -36.05, -40.35 } },
            { "Mid up at 300 Hz", 0.5f, 0.5f, 1.0f, 0.0f, { -27.43, -18.68, -14.11, -17.51, -21.28, -25.00, -29.20, -34.06, -39.42 } },
            { "Mid down at 300 Hz",0.5f,0.5f, 0.0f, 0.0f, { -43.70, -42.07, -39.54, -35.97, -34.00, -32.69, -33.00, -35.48, -39.70 } },
        };
        double sum = 0.0;
        for (const auto& c : curves)
        {
            auto k = neutral;
            k[K::low] = c.low; k[K::high] = c.high; k[K::mid] = c.mid; k[K::shift] = c.shift;
            double worst = 0.0;
            for (int i = 0; i < 9; ++i)
            {
                const auto e = (double) sineGainDb (id, k, f[i], 0.0002f) - 20.0 - c.db[i]; // a -20 dBV test tone
                worst = std::max (worst, std::abs (e));
                sum += e * e;
            }
            check (worst < 1.6, "Longsword: " + juce::String (c.name) + " matches the manual's curve (worst " + juce::String (worst, 2) + " dB)");
        }
        const auto rms = std::sqrt (sum / 63.0);
        check (rms < 0.7, "Longsword: all seven curves together, " + juce::String (rms, 2) + " dB rms");
    }

    // Figure 1: harmonics of the photographed waveforms (dB re the fundamental), 949 Hz, 0.5 Vpp
    struct Wave { std::array<double, 10> db {}; double lo = 0.0, hi = 0.0; };
    auto wave = [&] (float diode, double potOhms, double volts = 0.25) // potOhms: what the Drive pot itself is at
    {
        M m;
        const double fs = 949.0 * 200.0;
        m.prepare (fs);
        auto k = neutral;
        k[K::volume] = 1.0f; k[K::diode] = diode;
        // the Drive rotation that gives this resistance (the helper's audio taper, backwards)
        k[K::drive] = (float) (0.5 * std::log10 (1.0 + 99.0 * potOhms / pe::longsword::drivePotOhms));
        m.setControls (k); m.reset();
        std::vector<double> out (200);
        Wave w;
        for (int i = 0; i < 200 * 60; ++i)
        {
            out[(size_t) (i % 200)] = m.process (volts * std::sin (juce::MathConstants<double>::twoPi * (i % 200) / 200.0));
            if (i >= 200 * 59) { w.lo = std::min (w.lo, m.clipNode()); w.hi = std::max (w.hi, m.clipNode()); }
        }
        std::array<double, 10> mag {};
        for (int h = 1; h < 10; ++h)
        {
            std::complex<double> s = 0.0;
            for (int i = 0; i < 200; ++i) s += out[(size_t) i] * std::polar (1.0, -juce::MathConstants<double>::twoPi * h * i / 200.0);
            mag[(size_t) h] = std::abs (s);
        }
        for (int h = 1; h < 10; ++h) w.db[(size_t) h] = 20.0 * std::log10 (mag[(size_t) h] / mag[1]);
        return w;
    };
    const auto none = wave (0.5f, 466e3), mos = wave (1.0f, 78e3), si = wave (0.0f, 14e3);
    auto near = [] (const Wave& w, std::initializer_list<std::pair<int, double>> want, double tolerance)
    {
        for (const auto& [h, db] : want)
            if (std::abs (w.db[(size_t) h] - db) > tolerance) return false;
        return true;
    };
    auto shown = [] (const Wave& w) { return "harmonics 2, 3, 5: " + juce::String (w.db[2], 1) + ", " + juce::String (w.db[3], 1) + ", " + juce::String (w.db[5], 1)
                                             + " dB; clips " + juce::String (w.lo, 2) + " to +" + juce::String (w.hi, 2) + " V"; };
    check (near (none, { { 2, -20.8 }, { 3, -14.2 }, { 5, -24.5 }, { 7, -35.4 } }, 2.0), "Longsword: no diodes, " + shown (none));
    check (near (mos, { { 3, -16.5 }, { 5, -33.3 } }, 3.0) && mos.db[2] < -30.0, "Longsword: MOSFETs, " + shown (mos));
    check (near (si, { { 2, -22.5 }, { 3, -16.1 }, { 5, -27.5 } }, 3.0) && -si.lo > 1.5 * si.hi, "Longsword: silicon, lopsided, " + shown (si));
    check (none.hi > mos.hi && mos.hi > 2.0 * si.hi, "Longsword: none has the most headroom, then MOSFETs, then silicon");

    // Drive: more gain and, with the 47p, fewer highs; the boost: up to 20 dB, without the lows
    {
        auto k = neutral;
        const auto lo = sineGainDb (id, k, 1000.0, 0.0001f), loHigh = sineGainDb (id, k, 8000.0, 0.0001f);
        k[K::drive] = 1.0f;
        const auto hi = sineGainDb (id, k, 1000.0, 0.0001f), hiHigh = sineGainDb (id, k, 8000.0, 0.0001f);
        check (hi - lo > 24.0f && hi - lo < 30.0f, "Longsword: Drive adds " + juce::String (hi - lo, 1) + " dB at 1 kHz");
        check ((hiHigh - hi) < (loHigh - lo) - 3.0f, "Longsword: Drive up rolls off highs (8 kHz re 1 kHz: " + juce::String (loHigh - lo, 1) + " -> " + juce::String (hiHigh - hi, 1) + " dB)");
    }
    {
        auto k = neutral;
        auto gain = [&] (double f) { return sineGainDb (id, k, f, 0.0001f); };
        const auto off1k5 = gain (3000.0), off100 = gain (100.0), off300 = gain (300.0);
        k[K::boostOn] = 1.0f; k[K::boost] = 1.0f;
        const auto on1k5 = gain (3000.0) - off1k5, on100 = gain (100.0) - off100, on300 = gain (300.0) - off300;
        k[K::boost] = 0.0f;
        const auto least = gain (3000.0) - off1k5;
        check (std::abs (on1k5 - 20.0f) < 1.0f && std::abs (least) < 0.5f, "Longsword: Boost gives " + juce::String (least, 1) + " to " + juce::String (on1k5, 1) + " dB");
        check (std::abs ((on1k5 - on300) - 3.0f) < 0.7f && on1k5 - on100 > 8.5f, "Longsword: its low cut is at 300 Hz (-" + juce::String (on1k5 - on300, 1) + " dB there, -" + juce::String (on1k5 - on100, 1) + " dB at 100 Hz)");
    }
    {
        auto k = base; k[K::volume] = 0.0f;
        const auto off = sineGainDb (id, k, 440.0, 0.05f);
        check (off < -60.0f, "Longsword: Volume 0 is silent (" + juce::String (off, 1) + " dB)");
    }
    // stepping on Boost mid-note doesn't click: no jump beyond what the boosted note itself does
    {
        M m;
        m.prepare (192000.0);
        auto k = neutral; k[K::boost] = 1.0f; k[K::volume] = 1.0f;
        m.setControls (k); m.reset();
        double previous = 0.0, steady = 0.0, atSwitch = 0.0;
        for (int i = 0; i < 192000; ++i)
        {
            if (i == 48000 || i == 144000) { k[K::boostOn] = i == 48000 ? 1.0f : 0.0f; m.setControls (k); }
            const auto y = m.process (0.02 * std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / 192000.0));
            const auto step = std::abs (y - previous);
            previous = y;
            if ((i > 48000 && i < 52000) || (i > 144000 && i < 148000)) atSwitch = std::max (atSwitch, step);
            if (i > 96000 && i < 140000) steady = std::max (steady, step);
        }
        check (atSwitch < 1.3 * steady, "Longsword: Boost switches in and out without a click (" + juce::String (atSwitch / steady, 2) + " of the boosted note's own steepest step)");
    }
    // loudness of a plucked note against bypass, at the defaults and in every clipping mode
    {
        const auto dry = [&] { double s = 0.0; for (int i = 0; i < 24000; ++i) s += pluck (i) * pluck (i); return std::sqrt (s / 24000.0); }();
        for (float diode : { 1.0f, 0.5f, 0.0f })
        {
            auto k = base; k[K::diode] = diode;
            const auto wet = runPedal (id, k, 0.5, [] (int i) { return pluck (i); });
            std::cout << "        a pluck at the defaults, Diode " << (diode > 0.75f ? "MOSFET" : diode < 0.25f ? "silicon" : "none") << ": "
                      << juce::String (juce::Decibels::gainToDecibels (rmsOf (wet, 0, 0, wet.getNumSamples()) / (float) dry), 1) << " dB re bypass\n";
        }
    }
    auto all = base; for (int i = 0; i <= K::boostOn; ++i) all[(size_t) i] = 1.0f;
    hotPluck<pe::EAELongsword> (id, "Longsword, MOSFET", all);
    all[K::diode] = 0.5f;
    hotPluck<pe::EAELongsword> (id, "Longsword, no diodes", all);
    all[K::diode] = 0.0f; all[K::shift] = 0.0f;
    hotPluck<pe::EAELongsword> (id, "Longsword, silicon, 300 Hz", all);
}
