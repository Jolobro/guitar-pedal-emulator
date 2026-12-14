// Smallsound/Bigsound Mini tests. Included by EngineTests.cpp (uses its helpers).

static void ssbsMiniTests()
{
    std::cout << "Smallsound/Bigsound Mini\n";
    using K = pe::ssbsmini::Model::Knob;
    const juce::String id = "ssbsmini";

    auto settle = [&] (pe::ssbsmini::Model& m, const pe::KnobValues& k)
    {
        m.setControls (k);
        m.reset();
        for (int i = 0; i < 4000; ++i)
            m.process (0.0);
    };
    auto value = [] (const pe::ssbsmini::Model& m, const juce::String& name)
    {
        for (auto& [n, v] : m.operatingPoint())
            if (n == name)
                return v;
        return 0.0;
    };

    // DC operating point: Q2 and Q4 near half supply; Bias walks Q3's drain down into starvation
    {
        pe::ssbsmini::Model m;
        m.prepare (192000.0);
        auto k = defaultsFor (id);
        settle (m, k);
        juce::String line = "        operating point:";
        for (auto& [name, v] : m.operatingPoint())
            line << "  " << name << " " << juce::String (v, 2);
        std::cout << line << "\n";
        const auto q2 = value (m, "Q2 drain"), q4 = value (m, "Q4 drain");
        check (q2 > 3.0 && q2 < 6.0 && q4 > 3.0 && q4 < 6.0, "Mini: Q2 and Q4 biased near half supply");
        juce::String sweep = "        Q3 drain by Bias:";
        double lo = 0, hi = 0;
        for (float b : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            k[K::bias] = b;
            settle (m, k);
            const auto v = value (m, "Q3 drain");
            sweep << "  " << juce::String (b * 10.0f, 1) << ": " << juce::String (v, 2);
            if (b == 0.0f) lo = v;
            if (b == 1.0f) hi = v;
        }
        std::cout << sweep << "\n";
        check (lo > 5.5 && hi < 2.0, "Mini: Bias sweeps Q3 from a healthy bias to starved");
    }

    // Gain: a wide range (small signal, 1 kHz, Bass full so the EQ is out of the way)
    {
        auto k = defaultsFor (id);
        k[K::bass] = 1.0f;
        k[K::bias] = 0.0f;
        juce::String line = "        small-signal gain at 1 kHz by Gain (dB):";
        float lo = 0, hi = 0;
        for (float g : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            k[K::gain] = g;
            const auto db = sineGainDb (id, k, 1000.0, 0.0001f);
            line << "  " << juce::String (g * 10.0f, 1) << ": " << juce::String (db, 1);
            if (g == 0.0f) lo = db;
            if (g == 1.0f) hi = db;
        }
        std::cout << line << "\n";
        check (hi - lo > 40.0f, "Mini: Gain spans a wide range (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
    }

    // Bass: down is a treble booster, up lets the lows through
    {
        auto at = [&] (float bass, double hz)
        {
            auto k = defaultsFor (id);
            k[K::gain] = 0.2f;
            k[K::bias] = 0.0f;
            k[K::treble] = 1.0f;
            k[K::bass] = bass;
            return sineGainDb (id, k, hz, 0.0005f);
        };
        const auto tiltDown = at (0.0f, 2000.0) - at (0.0f, 100.0), tiltUp = at (1.0f, 2000.0) - at (1.0f, 100.0);
        std::cout << "        2 kHz minus 100 Hz (dB): Bass 0 " << juce::String (tiltDown, 1) << ", Bass 10 " << juce::String (tiltUp, 1) << "\n";
        check (tiltDown > 15.0f, "Mini: Bass down is a treble booster");
        check (std::abs (tiltUp) < 6.0f, "Mini: Bass up is full range");
    }

    // Treble: a passive low-pass when down
    {
        auto at = [&] (float treble)
        {
            auto k = defaultsFor (id);
            k[K::gain] = 0.2f;
            k[K::bias] = 0.0f;
            k[K::bass] = 1.0f;
            k[K::treble] = treble;
            return sineGainDb (id, k, 5000.0, 0.0005f) - sineGainDb (id, k, 200.0, 0.0005f);
        };
        const auto dark = at (0.0f), bright = at (1.0f);
        std::cout << "        5 kHz minus 200 Hz (dB): Treble 0 " << juce::String (dark, 1) << ", Treble 10 " << juce::String (bright, 1) << "\n";
        check (bright - dark > 10.0f, "Mini: Treble down rolls off the highs");
    }

    // Volume and default level
    {
        auto k = defaultsFor (id);
        const auto unity = sineGainDb (id, k, 220.0, 0.1f);
        std::cout << "        default settings, 0.1 V 220 Hz note: " << juce::String (unity, 1) << " dB\n";
        check (std::abs (unity) < 8.0f, "Mini: default Volume is near unity on a 0.1 V note (" + juce::String (unity, 1) + " dB)");
        k[K::volume] = 0.0f;
        check (sineGainDb (id, k, 220.0, 0.1f) < -50.0f, "Mini: Volume 0 is silent");
    }

    // Distortion rises with Gain; Bias cranked gates a quiet note harder than a loud one
    {
        auto k = defaultsFor (id);
        k[K::gain] = 0.15f;
        const auto low = highShareDb (id, k, 0.1f, 600.0);
        k[K::gain] = 1.0f;
        const auto high = highShareDb (id, k, 0.1f, 600.0);
        std::cout << "        harmonics above 600 Hz on a 0.1 V 220 Hz note (dB re total): Gain 1.5 " << juce::String (low, 1)
                  << ", Gain 10 " << juce::String (high, 1) << "\n";
        check (high > low + 6.0f, "Mini: more Gain, more distortion");

        auto drop = [&] (float bias)
        {
            auto kk = defaultsFor (id);
            kk[K::gain] = 0.8f;
            kk[K::bias] = bias;
            return sineGainDb (id, kk, 220.0, 0.2f) - sineGainDb (id, kk, 220.0, 0.002f);
        };
        const auto healthy = drop (0.0f), starved = drop (1.0f);
        std::cout << "        loud minus quiet output (dB, 0.2 V vs 2 mV): Bias 0 " << juce::String (healthy, 1) << ", Bias 10 "
                  << juce::String (starved, 1) << "\n";
        check (starved > healthy + 3.0f, "Mini: Bias cranked gates quiet signals (more gap between loud and quiet)");
    }
}
