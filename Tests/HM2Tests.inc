// Boss HM-2 Heavy Metal tests (included by EngineTests.cpp; run alone with --hm2).

static void hm2Tests()
{
    std::cout << "Boss HM-2\n";
    using K = pe::hm2::Model::Knob;
    const juce::String id = "bosshm2";

    // Distortion: more gain (small signal, before the diodes)
    {
        auto k = defaultsFor (id);
        k[K::distortion] = 0.0f; const auto lo = sineGainDb (id, k, 1000.0, 0.0002f);
        k[K::distortion] = 1.0f; const auto hi = sineGainDb (id, k, 1000.0, 0.0002f);
        check (hi - lo > 15.0f, "HM-2: Distortion adds gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB at 1 kHz, small signal)");
    }
    {
        juce::String line = "        small-signal gain vs Distortion (dB at 1 kHz):";
        for (float d : { 0.0f, 0.2f, 0.4f, 0.5f, 0.6f, 0.8f, 1.0f })
        {
            auto k = defaultsFor (id); k[K::distortion] = d;
            line << "  " << juce::String (d * 10.0f, 0) << " " << juce::String (sineGainDb (id, k, 1000.0, 0.0002f), 1);
        }
        std::cout << line << "\n";
    }
    // It distorts: a loud note is compressed far more than a quiet one
    {
        auto k = defaultsFor (id);
        k[K::distortion] = 1.0f;
        const auto quiet = sineGainDb (id, k, 220.0, 0.0005f), loud = sineGainDb (id, k, 220.0, 0.3f);
        check (quiet - loud > 20.0f, "HM-2: clips (gain " + juce::String (quiet, 1) + " dB quiet, " + juce::String (loud, 1) + " dB loud)");
    }
    // COLOR MIX: each knob swings its band by tens of dB (small signal, Distortion 0)
    {
        auto band = [&] (int knob, double hz)
        {
            auto k = defaultsFor (id);
            k[K::distortion] = 0.0f;
            k[(size_t) knob] = 0.0f; const auto cut = sineGainDb (id, k, hz, 0.0003f);
            k[(size_t) knob] = 1.0f; const auto boost = sineGainDb (id, k, hz, 0.0003f);
            return boost - cut;
        };
        const auto low = band (K::low, 87.0), high = band (K::high, 1100.0);
        check (low > 25.0f, "HM-2: Low swings 87 Hz by " + juce::String (low, 1) + " dB");
        check (high > 25.0f, "HM-2: High swings 1.1 kHz by " + juce::String (high, 1) + " dB");
        // and leaves the other band alone
        const auto lowAt1k = band (K::low, 1100.0), highAt87 = band (K::high, 87.0);
        check (std::abs (lowAt1k) < 3.0f && std::abs (highAt87) < 3.0f,
               "HM-2: the bands are separate (Low moves 1.1 kHz " + juce::String (lowAt1k, 1) + " dB, High moves 87 Hz " + juce::String (highAt87, 1) + " dB)");

        for (float pos : { 0.0f, 0.5f, 0.85f, 1.0f })
        {
            auto k = defaultsFor (id);
            k[K::distortion] = 0.0f; k[K::low] = pos; k[K::high] = pos;
            juce::String line = "        response, Low = High = " + juce::String (pos * 10.0f, 1) + " (dB):";
            for (double f : { 50.0, 87.0, 200.0, 400.0, 700.0, 1000.0, 1300.0, 2500.0, 5000.0 })
                line << "  " << juce::String (f, 0) << " " << juce::String (sineGainDb (id, k, f, 0.0003f), 1);
            std::cout << line << "\n";
        }
    }
    // MODE: Custom has more drive gain, more low end into the clipper, and moved EQ bands
    {
        auto k = defaultsFor (id);
        k[K::distortion] = 1.0f;
        k[K::mode] = 0.0f; const auto s1k = sineGainDb (id, k, 1000.0, 0.0002f), s100 = sineGainDb (id, k, 100.0, 0.0002f);
        k[K::mode] = 1.0f; const auto c1k = sineGainDb (id, k, 1000.0, 0.0002f), c100 = sineGainDb (id, k, 100.0, 0.0002f);
        check (c1k > s1k + 2.0f, "HM-2: Custom has more gain (" + juce::String (s1k, 1) + " -> " + juce::String (c1k, 1) + " dB at 1 kHz)");
        check (c100 - c1k > s100 - s1k + 3.0f, "HM-2: Custom passes more of the fundamental (100 Hz re 1 kHz " + juce::String (s100 - s1k, 1)
                                                   + " -> " + juce::String (c100 - c1k, 1) + " dB)");
        for (float pos : { 0.85f, 1.0f })
        {
            auto kk = defaultsFor (id);
            kk[K::distortion] = 0.0f; kk[K::low] = pos; kk[K::high] = pos; kk[K::mode] = 1.0f;
            juce::String line = "        Custom response, Low = High = " + juce::String (pos * 10.0f, 1) + " (dB):";
            for (double f : { 50.0, 87.0, 106.0, 200.0, 400.0, 700.0, 1000.0, 1300.0, 1600.0, 2500.0, 5000.0 })
                line << "  " << juce::String (f, 0) << " " << juce::String (sineGainDb (id, kk, f, 0.0003f), 1);
            std::cout << line << "\n";
        }
        // switching modes mid-note stays finite
        auto kk = defaultsFor (id);
        const auto o = runPedal (id, kk, 0.2, [] (int i) { return pluck (i); });
        kk[K::mode] = 1.0f;
        const auto o2 = runPedal (id, kk, 0.2, [] (int i) { return pluck (i); });
        check (allFiniteIn (o) && allFiniteIn (o2), "HM-2: both modes finite");
    }
    // Level: silent at zero, louder turned up
    {
        auto k = defaultsFor (id);
        k[K::level] = 0.0f; const auto off = sineGainDb (id, k, 440.0, 0.05f);
        k[K::level] = 1.0f; const auto full = sineGainDb (id, k, 440.0, 0.05f);
        check (full - off > 55.0f, "HM-2: Level 0 = silent, Level 10 loud (" + juce::String (off, 1) + ", " + juce::String (full, 1) + " dB)");
    }
    // All on 10 (the Swedish setting): where the op-amps swing (information: the real IC3B can clip too)
    {
        pe::hm2::Model m; m.prepare (192000.0);
        pe::KnobValues k {}; k[K::level] = 1.0f; k[K::low] = 1.0f; k[K::high] = 1.0f; k[K::distortion] = 1.0f;
        m.setControls (k); m.reset();
        double lo1 = 1e9, hi1 = -1e9, lo3 = 1e9, hi3 = -1e9;
        for (int i = 0; i < 192000; ++i)
        {
            m.process (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 110.0 * i / 192000.0));
            if (i > 96000)
            {
                lo1 = std::min (lo1, m.ic1aOut()); hi1 = std::max (hi1, m.ic1aOut());
                lo3 = std::min (lo3, m.ic3bOut()); hi3 = std::max (hi3, m.ic3bOut());
            }
        }
        std::cout << "        all on 10, 110 Hz at 0.5 V: IC1A swings " << juce::String (lo1, 2) << " to " << juce::String (hi1, 2)
                  << " V, IC3B " << juce::String (lo3, 2) << " to " << juce::String (hi3, 2) << " V\n";
        check (std::isfinite (lo3) && std::isfinite (hi3), "HM-2: all on 10 stays finite");
    }
    // the solver keeps up: no failed samples on a hot pluck at full Distortion
    {
        pe::BossHM2 p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id); k[K::distortion] = 1.0f;
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
        juce::dsp::AudioBlock<float> blk (b);
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        const auto& c = p.model (0).circuit();
        check (c.statFailures == 0, "HM-2: solver converges on a hot pluck at full Distortion (" + juce::String (c.statFallbacks) + " fallbacks, "
               + juce::String (c.statFailures) + " failures, " + juce::String ((double) c.statIterations / (double) std::max (1LL, c.statSolves), 2) + " iterations/sample)");
    }
}
