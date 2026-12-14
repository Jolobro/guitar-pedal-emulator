// TKOG EQ-201 Preamp tests. Included by EngineTests.cpp (uses its helpers).

static void eq201Tests()
{
    std::cout << "TKOG EQ-201 Preamp\n";
    using K = pe::eq201::Model::Knob;
    const juce::String id = "tkogeq201";

    // DC operating point against the service notes' labels (Q1 base 5 V, Q2 out 7 V, Q8 collector 9.5 V)
    {
        pe::eq201::Model m;
        m.prepare (192000.0);
        m.setControls (defaultsFor (id));
        m.reset();
        for (int i = 0; i < 2000; ++i)
            m.process (0.0);
        juce::String line = "        operating point (18 V):";
        double q1b = 0, q2 = 0, q8 = 0;
        for (auto& [name, v] : m.operatingPoint())
        {
            line << "  " << name << " " << juce::String (v, 2);
            if (name == "Q1 base") q1b = v;
            if (name == "Q2 out") q2 = v;
            if (name == "Q8 collector") q8 = v;
        }
        std::cout << line << "\n";
        check (q1b > 4.3 && q1b < 6.0 && q2 > 5.5 && q2 < 8.5 && q8 > 8.0 && q8 < 11.0,
               "EQ-201: bias points near the RE-201 service notes' labels");
        auto k = defaultsFor (id);
        k[K::supply] = 0.0f;
        m.setControls (k);
        for (int i = 0; i < 20000; ++i)
            m.process (0.0);
        std::cout << "        Q2 out at 9 V: " << juce::String (m.preampOut(), 2) << " V\n";
        check (m.preampOut() > 0.8 && m.preampOut() < 6.0, "EQ-201: the 9 V preamp biases low but out of saturation (it clips early: the manual's dirtier 9 V)");
    }

    // Gain: attenuates at the bottom, about unity near 9 o'clock with Volume full, lots at the top
    {
        auto k = defaultsFor (id);
        juce::String line = "        small-signal gain at 1 kHz by Gain (dB):";
        float lo = 0, nine = 0, hi = 0;
        for (float g : { 0.05f, 0.25f, 0.5f, 0.75f, 1.0f })
        {
            k[K::gain] = g;
            const auto db = sineGainDb (id, k, 1000.0, 0.005f);
            line << "  " << juce::String (g * 10.0f, 1) << ": " << juce::String (db, 1);
            if (g < 0.1f) lo = db;
            if (std::abs (g - 0.25f) < 0.01f) nine = db;
            if (g > 0.99f) hi = db;
        }
        std::cout << line << "\n";
        check (lo < -6.0f, "EQ-201: low Gain attenuates (" + juce::String (lo, 1) + " dB)");
        check (std::abs (nine) < 3.0f, "EQ-201: about unity at 9 o'clock (" + juce::String (nine, 1) + " dB)");
        check (hi > 10.0f, "EQ-201: plenty of gain at full (" + juce::String (hi, 1) + " dB)");
    }

    // Clipping: clean-ish at noon on a 0.1 V note, clips at full; 9 V clips sooner
    {
        auto thd = [&] (float gain, float supply, float amp)
        {
            auto k = defaultsFor (id);
            k[K::gain] = gain;
            k[K::volume] = 0.5f;
            k[K::supply] = supply;
            return highShareDb (id, k, amp, 600.0);
        };
        const auto noon18 = thd (0.5f, 1.0f, 0.1f), full18 = thd (1.0f, 1.0f, 1.2f);
        const auto noon9 = thd (0.5f, 0.0f, 0.1f), full9 = thd (1.0f, 0.0f, 1.2f);
        std::cout << "        harmonics above 600 Hz on a 220 Hz note (dB re total): 18 V noon/0.1 V " << juce::String (noon18, 1)
                  << ", full/1.2 V " << juce::String (full18, 1) << "; 9 V noon " << juce::String (noon9, 1) << ", full "
                  << juce::String (full9, 1) << "\n";
        check (full18 > noon18 + 10.0f, "EQ-201: full Gain clips a hot note");
        check (full9 > full18 + 2.0f || noon9 > noon18 + 6.0f, "EQ-201: 9 V clips sooner than 18 V");
    }

    // EQ: about +/-20 dB at the ends, flat in the middle (Gain low to stay clean)
    {
        auto band = [&] (int knob, float value, double hz)
        {
            auto k = defaultsFor (id);
            k[K::gain] = 0.2f;
            const auto flat = sineGainDb (id, k, hz, 0.002f);
            k[(size_t) knob] = value;
            return sineGainDb (id, k, hz, 0.002f) - flat;
        };
        const auto bassUp = band (K::bass, 1.0f, 40.0), bassDown = band (K::bass, 0.0f, 40.0);
        const auto trebleUp = band (K::treble, 1.0f, 10000.0), trebleDown = band (K::treble, 0.0f, 10000.0);
        std::cout << "        EQ ends (dB): bass@40 " << juce::String (bassDown, 1) << " / +" << juce::String (bassUp, 1)
                  << ", treble@10k " << juce::String (trebleDown, 1) << " / +" << juce::String (trebleUp, 1) << "\n";
        check (bassUp > 14.0f && bassDown < -14.0f, "EQ-201: Bass boosts and cuts about 20 dB");
        check (trebleUp > 14.0f && trebleDown < -14.0f, "EQ-201: Treble boosts and cuts about 20 dB");
        const auto bassAt3k = band (K::bass, 1.0f, 3000.0), trebleAt100 = band (K::treble, 1.0f, 100.0);
        check (std::abs (bassAt3k) < 3.0f && std::abs (trebleAt100) < 3.0f, "EQ-201: Bass and Treble are shelves (bass+ at 3k "
               + juce::String (bassAt3k, 1) + " dB, treble+ at 100 " + juce::String (trebleAt100, 1) + " dB)");
    }

    // Response with the EQ flat: the gentle low and high rolloff of the RE-201 preamp
    {
        auto k = defaultsFor (id);
        juce::String line = "        response, defaults (dB):";
        float r1k = 0, r20 = 0, r12k = 0;
        for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0, 12000.0, 16000.0 })
        {
            const auto db = sineGainDb (id, k, f, 0.005f);
            line << "  " << juce::String (f, 0) << " " << juce::String (db, 1);
            if (f > 999.0 && f < 1001.0) r1k = db;
            if (f < 21.0) r20 = db;
            if (f > 11999.0 && f < 12001.0) r12k = db;
        }
        std::cout << line << "\n";
        check (r20 < r1k - 1.0f && r12k < r1k - 1.0f, "EQ-201: rolls off at both ends with the EQ flat");
    }

    // Buffer off: the pickup sees ~17k and loses treble
    {
        auto k = defaultsFor (id);
        const auto on = sineGainDb (id, k, 5000.0, 0.005f) - sineGainDb (id, k, 300.0, 0.005f);
        k[K::buffer] = 0.0f;
        const auto off = sineGainDb (id, k, 5000.0, 0.005f) - sineGainDb (id, k, 300.0, 0.005f);
        std::cout << "        5 kHz re 300 Hz: buffer on " << juce::String (on, 1) << " dB, off " << juce::String (off, 1) << " dB\n";
        check (off < on - 6.0f, "EQ-201: with the buffer off the guitar loses its top end");
    }

    // the solvers keep up: no failed samples on a hot pluck at full gain, every EQ knob up, both supplies
    for (float supply : { 1.0f, 0.0f })
    {
        pe::TKOGEQ201 p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id);
        k[K::gain] = k[K::bass] = k[K::treble] = k[K::volume] = 1.0f;
        k[K::supply] = supply;
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 2.0f * pluck (i));
        juce::dsp::AudioBlock<float> blk (b);
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        const auto& a = p.model (0).circuit();
        const auto& e = p.model (0).eqCircuit();
        check (a.statFailures == 0 && e.statFailures == 0 && allFiniteIn (b),
               "EQ-201: solvers converge on a hot pluck, everything full, " + juce::String (supply > 0.5f ? "18" : "9") + " V ("
               + juce::String (a.statFallbacks + e.statFallbacks) + " fallbacks, " + juce::String (a.statFailures + e.statFailures) + " failures, "
               + juce::String ((double) a.statIterations / (double) std::max (1LL, a.statSolves), 2) + " iterations/sample)");
    }
    // flipping the supply mid-stream stays finite and quiet-ish
    {
        pe::TKOGEQ201 p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id);
        juce::AudioBuffer<float> b (1, 48000);
        b.clear();
        juce::dsp::AudioBlock<float> blk (b);
        float peak = 0.0f;
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
        {
            k[K::supply] = (s / 512) % 20 < 10 ? 1.0f : 0.0f;
            auto sub = blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s));
            p.process (sub, k);
        }
        for (int i = 4800; i < b.getNumSamples(); ++i) peak = std::max (peak, std::abs (b.getSample (0, i)));
        check (allFiniteIn (b) && peak < 0.3f, "EQ-201: switching the supply doesn't thump (" + juce::String (peak, 3) + " peak)");
    }
    // CPU: one second of guitar-ish audio
    {
        pe::TKOGEQ201 p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id);
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 0.3f * pluck (i % 24000));
        juce::dsp::AudioBlock<float> blk (b);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        for (size_t s = 0; s < (size_t) b.getNumSamples(); s += 512)
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) b.getNumSamples() - s)), k);
        const auto pct = (juce::Time::getMillisecondCounterHiRes() - t0) / 10.0;
        std::cout << "        CPU: " << juce::String (pct, 1) << "% of a core (mono)\n";
        check (pct < 30.0, "EQ-201: CPU under 30% of a core");
    }
}
