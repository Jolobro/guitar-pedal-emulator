// Crowther Hot Cake and Fulltone OCD tests. Included by EngineTests.cpp (uses its helpers).

/** Small-signal response in dB, one printed line. */
static void printResponse (const juce::String& label, const juce::String& id, const pe::KnobValues& k)
{
    juce::String line = "        " + label + " (dB):";
    for (double f : { 50.0, 100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0, 10000.0 })
        line << "  " << juce::String (f, 0) << " " << juce::String (sineGainDb (id, k, f, 0.0002f), 1);
    std::cout << line << "\n";
}

/** Everything up, hot plucks: no failed samples. Also reports CPU and idle noise/oscillation. */
template <typename PedalClass>
static void hotPluck (const juce::String& id, const juce::String& name, pe::KnobValues k)
{
    PedalClass p; p.prepare (48000.0, 512, 1);
    juce::AudioBuffer<float> b (1, 96000);
    for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
    const auto start = juce::Time::getMillisecondCounterHiRes();
    for (int s = 0; s < b.getNumSamples(); s += 512)
        p.process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (512, b.getNumSamples() - s)), k);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    const auto& c = p.model (0).circuit();
    check (c.statFailures == 0 && allFiniteIn (b), name + ": solver converges on a hot pluck, everything up (" + juce::String (c.statFallbacks) + " fallbacks, "
           + juce::String ((double) c.statIterations / (double) std::max (1LL, c.statSolves), 2) + " iterations/sample)");
    check (ms < 600.0, name + ": CPU, 2 s took " + juce::String (ms, 0) + " ms");
    const auto silent = runPedal (id, k, 1.0, [] (int) { return 0.0f; });
    const auto idle = rmsOf (silent, 0, 0, silent.getNumSamples());
    check (idle < 1e-3f, name + ": quiet with no input, everything up (" + juce::String (juce::Decibels::gainToDecibels (idle, -200.0f), 1) + " dBFS)");
}

static void hotCakeTests()
{
    std::cout << "Crowther Hot Cake\n";
    using K = pe::hotcake::Model::Knob;
    const juce::String id = "crowtherhotcake";
    const auto base = defaultsFor (id);
    {
        pe::hotcake::Model m; m.prepare (192000.0);
        m.setControls (base); m.reset();
        const auto normal = m.biasVolts(), dc = m.opAmpDc();
        auto k = base; k[K::bluesberry] = 1.0f;
        m.setControls (k); m.reset();
        check (std::abs (normal - 4.64) < 0.05 && std::abs (dc - normal) < 0.05, "Hot Cake: bias " + juce::String (normal, 2) + " V, op-amp rests at " + juce::String (dc, 2) + " V");
        check (std::abs (m.biasVolts() - normal) < 0.2, "Hot Cake: Bluesberry keeps nearly the same bias (" + juce::String (m.biasVolts(), 2) + " V)");
    }
    // Drive: R3 / (R4 + pot) on paper, 1 + (100k + 10k) / 50.2k = 10 dB at least, 1 + 100k / 220 = 53 dB at most; at 60 Hz, below the shelf
    {
        auto k = base; k[K::level] = 1.0f; k[K::presence] = 0.0f; k[K::xlf] = 1.0f;
        k[K::drive] = 0.0f; const auto lo = sineGainDb (id, k, 200.0, 0.0002f);
        k[K::drive] = 1.0f; const auto hi = sineGainDb (id, k, 200.0, 0.0002f);
        check (lo > 6.0f && lo < 11.0f && hi > 47.0f && hi < 54.0f, "Hot Cake: Drive range matches the parts (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
    }
    // Presence: an upper-mid lift
    {
        auto k = base;
        auto tilt = [&] (float p) { k[K::presence] = p; return sineGainDb (id, k, 1000.0, 0.0002f) - sineGainDb (id, k, 100.0, 0.0002f); };
        const auto a = tilt (0.0f), b = tilt (0.5f), c = tilt (1.0f);
        check (c - a > 5.0f && b > a && b < c, "Hot Cake: Presence up lifts 1 kHz re 100 Hz (" + juce::String (a, 1) + ", " + juce::String (b, 1) + ", " + juce::String (c, 1) + " dB)");
    }
    {
        auto k = base;
        const auto off = sineGainDb (id, k, 60.0, 0.0002f); k[K::xlf] = 1.0f;
        const auto on = sineGainDb (id, k, 60.0, 0.0002f);
        check (on - off > 1.0f, "Hot Cake: XLF adds lows (+" + juce::String (on - off, 1) + " dB at 60 Hz)");
    }
    for (float p : { 0.0f, 0.5f, 1.0f })
    {
        auto k = base; k[K::presence] = p;
        printResponse ("response, Drive 5, Presence " + juce::String (p * 10.0f, 0), id, k);
    }
    // the op-amp clips at its rails; Bluesberry lowers and rounds only the top
    {
        auto swing = [&] (float blue)
        {
            pe::hotcake::Model m; m.prepare (192000.0);
            auto k = base; k[K::drive] = 0.8f; k[K::bluesberry] = blue;
            m.setControls (k); m.reset();
            double lo = 1e9, hi = -1e9;
            for (int i = 0; i < 192000; ++i)
            {
                m.process (0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 192000.0));
                if (i > 96000) { lo = std::min (lo, m.opAmpOut()); hi = std::max (hi, m.opAmpOut()); }
            }
            return std::pair { lo, hi };
        };
        const auto [l0, h0] = swing (0.0f);
        const auto [l1, h1] = swing (1.0f);
        check (l0 > 0.7 && h0 < pe::hotcake::Model::va && h0 - l0 > 6.0, "Hot Cake: clips at the op-amp's rails (" + juce::String (l0, 2) + " to " + juce::String (h0, 2) + " V)");
        check (h0 - h1 > 0.2 && std::abs (l0 - l1) < 0.05, "Hot Cake: Bluesberry holds the top down (" + juce::String (l1, 2) + " to " + juce::String (h1, 2) + " V)");
    }
    auto all = base; all[K::level] = all[K::presence] = all[K::drive] = all[K::xlf] = 1.0f;
    hotPluck<pe::CrowtherHotCake> (id, "Hot Cake", all);
    all[K::bluesberry] = 1.0f;
    hotPluck<pe::CrowtherHotCake> (id, "Hot Cake, Bluesberry", all);
}

static void ocdTests()
{
    std::cout << "Fulltone OCD\n";
    using K = pe::ocd::Model::Knob;
    const juce::String id = "fulltoneocd";
    const auto base = defaultsFor (id);
    {
        auto k = base;
        k[K::drive] = 0.0f; const auto lo = sineGainDb (id, k, 1000.0, 0.0002f);
        k[K::drive] = 1.0f; const auto hi = sineGainDb (id, k, 1000.0, 0.0002f);
        check (hi - lo > 15.0f, "OCD: Drive adds gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB at 1 kHz)");
    }
    {
        auto k = base;
        auto tilt = [&] (float t) { k[K::tone] = t; return sineGainDb (id, k, 3000.0, 0.0002f) - sineGainDb (id, k, 150.0, 0.0002f); };
        const auto a = tilt (0.0f), b = tilt (0.5f), c = tilt (1.0f);
        check (c - a > 6.0f && b > a && b < c, "OCD: Tone up is brighter (3 kHz re 150 Hz: " + juce::String (a, 1) + ", " + juce::String (b, 1) + ", " + juce::String (c, 1) + " dB)");
    }
    {
        auto k = base;
        auto gains = [&] (float hp) { k[K::peak] = hp; return std::pair { sineGainDb (id, k, 150.0, 0.0002f), sineGainDb (id, k, 2000.0, 0.0002f) }; };
        const auto lp = gains (0.0f), hp = gains (1.0f);
        check (hp.first > lp.first && hp.second - lp.second > hp.first - lp.first + 1.0f,
               "OCD: HP is louder and brighter (+" + juce::String (hp.first - lp.first, 1) + " dB at 150 Hz, +" + juce::String (hp.second - lp.second, 1) + " dB at 2 kHz)");
    }
    {
        auto k = base;
        k[K::volume] = 0.0f; const auto off = sineGainDb (id, k, 440.0, 0.05f);
        check (off < -45.0f, "OCD: Volume 0 is silent (" + juce::String (off, 1) + " dB)");
    }
    for (float hp : { 1.0f, 0.0f })
        for (float t : { 0.0f, 0.5f, 1.0f })
        {
            auto k = base; k[K::peak] = hp; k[K::tone] = t;
            printResponse (juce::String (hp > 0.5f ? "HP" : "LP") + ", Drive 5, Tone " + juce::String (t * 10.0f, 0), id, k);
        }
    // the 2N7000s' body diodes clip symmetrically at ~0.6 V, and IC1B's x4.8 stays inside its rails
    {
        pe::ocd::Model m; m.prepare (192000.0);
        auto k = base; k[K::drive] = 0.8f;
        m.setControls (k); m.reset();
        double lo = 1e9, hi = -1e9, out = 0.0;
        for (int i = 0; i < 192000; ++i)
        {
            m.process (0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 192000.0));
            if (i > 96000) { lo = std::min (lo, m.clipNode()); hi = std::max (hi, m.clipNode()); out = std::max (out, std::abs (m.ic1bOut())); }
        }
        check (hi > 0.5 && hi < 0.75 && std::abs (hi + lo) < 0.05, "OCD: clips at " + juce::String (lo, 2) + " / +" + juce::String (hi, 2) + " V");
        std::cout << "        IC1B peaks at " << juce::String (out, 2) << " V about its bias\n";
    }
    auto all = base; all[K::volume] = all[K::drive] = all[K::tone] = 1.0f;
    hotPluck<pe::FulltoneOCD> (id, "OCD", all);
}
