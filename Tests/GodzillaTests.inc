// Fender Godzilla Distortion tests. Included by EngineTests.cpp (uses its helpers).

static void godzillaTests()
{
    std::cout << "Fender Godzilla Distortion\n";
    using K = pe::godzilla::Model::Knob;
    const juce::String id = "fendergodzilla";

    // Gain: more gain as it turns up (small signal, 1 kHz)
    {
        auto k = defaultsFor (id);
        juce::String line = "        small-signal gain at 1 kHz by Gain (dB):";
        float lo = 0, hi = 0;
        for (float g : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            k[K::gain] = g;
            const auto db = sineGainDb (id, k, 1000.0, 0.0002f);
            line << "  " << juce::String (g * 10.0f, 1) << ": " << juce::String (db, 1);
            if (g == 0.0f) lo = db;
            if (g == 1.0f) hi = db;
        }
        std::cout << line << "\n";
        check (hi - lo > 35.0f, "Godzilla: Gain adds gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");
    }
    // Saturates: a guitar-level note at noon is well into the diodes
    {
        auto k = defaultsFor (id);
        const auto quiet = sineGainDb (id, k, 220.0, 0.0005f), loud = sineGainDb (id, k, 220.0, 0.2f);
        check (quiet - loud > 15.0f, "Godzilla: clips hard at Gain 5 (" + juce::String (quiet, 1) + " dB quiet, " + juce::String (loud, 1) + " dB loud)");
    }
    // Level: silent at zero; default level near unity on a 0.1 V note
    {
        auto k = defaultsFor (id);
        const auto unity = sineGainDb (id, k, 220.0, 0.1f);
        std::cout << "        default settings, 0.1 V 220 Hz note: " << juce::String (unity, 1) << " dB\n";
        k[K::level] = 0.0f;
        const auto off = sineGainDb (id, k, 220.0, 0.1f);
        check (off < -50.0f, "Godzilla: Level 0 is silent (" + juce::String (off, 1) + " dB)");
        check (std::abs (unity) < 8.0f, "Godzilla: default Level is near unity on a 0.1 V note (" + juce::String (unity, 1) + " dB)");
    }
    // The EQ, measured on the EQ solver alone (the gain stage at minimum and a tiny signal keep the diodes out)
    {
        auto band = [&] (int knob, float value, double hz)
        {
            auto k = defaultsFor (id);
            k[K::gain] = 0.0f;
            const auto flat = sineGainDb (id, k, hz, 0.0005f);
            k[(size_t) knob] = value;
            return sineGainDb (id, k, hz, 0.0005f) - flat;
        };
        const auto bassUp = band (K::bass, 1.0f, 60.0), bassDown = band (K::bass, 0.0f, 60.0);
        const auto trebleUp = band (K::treble, 1.0f, 10000.0), trebleDown = band (K::treble, 0.0f, 10000.0);
        const auto midUp = band (K::mid, 1.0f, 730.0), midDown = band (K::mid, 0.0f, 730.0);
        std::cout << "        EQ ends (dB): bass@60 " << juce::String (bassDown, 1) << " / +" << juce::String (bassUp, 1)
                  << ", treble@10k " << juce::String (trebleDown, 1) << " / +" << juce::String (trebleUp, 1)
                  << ", mid@730 " << juce::String (midDown, 1) << " / +" << juce::String (midUp, 1) << "\n";
        check (bassUp > 11.0f && bassUp < 17.0f && bassDown < -11.0f && bassDown > -17.0f, "Godzilla: Bass is about +/-15 dB");
        check (trebleUp > 10.0f && trebleUp < 17.0f && trebleDown < -10.0f && trebleDown > -17.0f, "Godzilla: Treble is about +/-15 dB");
        check (midUp > 7.0f && midDown < -7.0f, "Godzilla: the mid trim boosts and cuts");
        // bass and treble leave the mids mostly alone
        const auto bassAt3k = band (K::bass, 1.0f, 3000.0), trebleAt200 = band (K::treble, 1.0f, 200.0);
        check (std::abs (bassAt3k) < 2.0f && std::abs (trebleAt200) < 3.0f, "Godzilla: Bass and Treble are shelves (bass+ at 3k "
               + juce::String (bassAt3k, 1) + " dB, treble+ at 200 " + juce::String (trebleAt200, 1) + " dB)");
    }
    // Frequency response, small signal, Gain 0, all flat
    {
        auto k = defaultsFor (id);
        k[K::gain] = 0.0f;
        juce::String line = "        response, Gain 0, EQ flat (dB):";
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0 })
            line << "  " << juce::String (f, 0) << " " << juce::String (sineGainDb (id, k, f, 0.0005f), 1);
        std::cout << line << "\n";
    }
    // the solver keeps up: no failed samples on a hot pluck at full gain, every EQ knob up
    {
        pe::FenderGodzilla p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id);
        k[K::gain] = k[K::bass] = k[K::treble] = k[K::mid] = k[K::level] = 1.0f;
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
        juce::dsp::AudioBlock<float> blk (b);
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        const auto& c = p.model (0).circuit();
        check (c.statFailures == 0 && allFiniteIn (b), "Godzilla: solver converges on a hot pluck, everything on full (" + juce::String (c.statFallbacks) + " fallbacks, "
               + juce::String (c.statFailures) + " failures, " + juce::String ((double) c.statIterations / (double) std::max (1LL, c.statSolves), 2) + " iterations/sample)");
    }
    // CPU: one second of guitar-ish audio
    {
        pe::FenderGodzilla p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id);
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.3f * pluck (i % 24000));
        juce::dsp::AudioBlock<float> blk (b);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        std::cout << "        CPU: " << juce::String ((juce::Time::getMillisecondCounterHiRes() - t0) / 10.0, 1) << "% of a core (mono)\n";
    }
}
