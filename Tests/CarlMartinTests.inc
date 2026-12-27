// Carl Martin Compressor / Limiter tests. Included by EngineTests.cpp (uses its helpers).

static void carlMartinTests()
{
    std::cout << "Carl Martin Compressor Limiter\n";
    using M = pe::carlmartin::Model;
    const juce::String id = "carlmartincomplimiter", name = "Carl Martin: ";
    const auto base = defaultsFor (id);
    auto unity = base; unity[M::gain] = 0.5f;
    auto str = [] (float v) { return juce::String (v, 1); };

    // the ratio: how much louder the output gets for 10 dB more input, well over the threshold
    auto growth = [&] (pe::KnobValues k) { return 10.0f + sineGainDb (id, k, 1000.0, 0.316228f) - sineGainDb (id, k, 1000.0, 0.1f); };
    {
        auto k = unity; k[M::thres] = 0.2f;
        k[M::comp] = 0.0f; const auto off = growth (k);
        k[M::comp] = 0.5f; const auto half = growth (k);
        k[M::comp] = 1.0f; const auto full = growth (k);
        check (std::abs (off - 10.0f) < 0.1f && std::abs (half - 5.0f) < 0.3f && std::abs (full) < 0.3f,
               name + "Comp goes 1:1, 2:1, infinity:1 (10 dB in gives " + str (off) + " / " + str (half) + " / " + str (full) + " dB)");
    }
    { // full up the threshold is out of a guitar's reach; each 10 % is 6 dB
        auto k = unity; k[M::comp] = 1.0f; k[M::resp] = 1.0f;
        k[M::thres] = 1.0f; const auto top = sineGainDb (id, k, 1000.0, 0.316228f);
        k[M::thres] = 0.5f; const auto a = sineGainDb (id, k, 1000.0, 0.316228f);
        k[M::thres] = 0.4f; const auto b = sineGainDb (id, k, 1000.0, 0.316228f);
        check (std::abs (top) < 0.5f && std::abs (a - b - 6.0f) < 0.4f, name + "Thres spans 60 dB, and full up leaves a guitar alone (" + str (top) + " dB)");
    }
    { // the manual: compression starts at a higher Thres with Resp counter-clockwise
        auto k = unity; k[M::comp] = 1.0f; k[M::thres] = 0.65f; // -15 dBV against a -18 dBV note
        auto cut = [&] (float r) { k[M::resp] = r; return sineGainDb (id, k, 1000.0, 0.126f); };
        const auto soft = cut (0.0f), hard = cut (1.0f);
        check (soft < hard - 0.3f, name + "starts sooner with Resp down (" + juce::String (soft, 2) + " against " + juce::String (hard, 2) + " dB)");
    }
    { // response times, on a 1 kHz note jumping up 20 dB for a second and back
        auto times = [&] (float r)
        {
            M m; m.prepare (96000.0);
            auto k = unity; k[M::comp] = 1.0f; k[M::thres] = 0.4f; k[M::resp] = r;
            m.setControls (k); m.reset();
            double held = 0.0, busyLow = 0.0, busyHigh = 0.0; int caught = -1, released = -1;
            std::vector<double> red;
            for (int i = 0; i < 288000; ++i)
            {
                const auto amp = i >= 96000 && i < 192000 ? 0.316 : 0.0316;
                m.process (amp * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / 96000.0));
                red.push_back (m.reductionDb());
                if (i == 95000) busyLow = m.light (0);
                if (i == 191000) { busyHigh = m.light (0); held = m.reductionDb(); }
            }
            for (int i = 96000; i < 192000 && caught < 0; ++i) if (red[(size_t) i] > held - 3.0) caught = i - 96000;
            for (int i = 192000; i < 288000 && released < 0; ++i) if (red[(size_t) i] < held - 10.0) released = i - 192000;
            check (busyHigh > 0.85 && busyLow < 0.35, name + "BUSY follows the compression (" + juce::String (busyLow, 2) + " to " + juce::String (busyHigh, 2) + ")");
            return std::pair<double, double> (caught / 96.0, released / 96.0);
        };
        const auto slow = times (0.0f), fast = times (1.0f);
        check (slow.first > 60.0 && slow.first < 110.0 && fast.first < 6.0 && slow.second > 7.0 * fast.second,
               name + "Resp: caught within 3 dB after " + juce::String (slow.first, 0) + " / " + juce::String (fast.first, 1) + " ms, lets go of 10 dB in "
                   + juce::String (slow.second, 0) + " / " + juce::String (fast.second, 0) + " ms");
    }
    { // make-up gain, tone and cleanliness with the compression off
        auto k = unity; k[M::comp] = 0.0f;
        auto at = [&] (float gn, double hz) { k[M::gain] = gn; return sineGainDb (id, k, hz, 0.1f); };
        check (std::abs (at (1.0f, 500.0) - 20.0f) < 0.2f && std::abs (at (0.0f, 500.0) + 20.0f) < 0.2f && std::abs (at (0.5f, 500.0)) < 0.2f, name + "Gain is -20 / 0 / +20 dB");
        check (at (0.5f, 41.0) > -0.3f && at (0.5f, 10000.0) < -2.0f && at (0.5f, 10000.0) > -6.0f,
               name + "keeps the bass, a little dark on top (" + str (at (0.5f, 41.0)) + " dB at 41 Hz, " + str (at (0.5f, 10000.0)) + " dB at 10 kHz)");
        k[M::gain] = 0.5f;
        const auto o = runPedal (id, k, 1.0, [] (int i) { return (float) std::sin (juce::MathConstants<double>::twoPi * 500.0 * i / 48000.0); });
        const auto thd = 100.0f * (float) (toneMagnitude (o, 0, 1000.0, 24000, 48000) / toneMagnitude (o, 0, 500.0, 24000, 48000));
        check (thd < 0.1f, name + "clean: " + juce::String (thd, 3) + "% distortion at 1 V (manual: 0.05%)");
    }
    { // sustain: a plucked note dies away less
        auto k = base; k[M::thres] = 0.15f; k[M::comp] = 0.85f; k[M::resp] = 0.2f;
        auto note = [] (int i) { return 0.4f * std::exp (-(float) i / 24000.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / 48000.0); };
        auto fall = [&] (const pe::KnobValues& kk) { const auto o = runPedal (id, kk, 2.0, note); return juce::Decibels::gainToDecibels (rmsOf (o, 0, 14400, 19200) / rmsOf (o, 0, 72000, 76800)); };
        auto dry = k; dry[M::comp] = 0.0f;
        const auto a = fall (dry), b = fall (k);
        check (a > 15.0f && b < 0.5f * a, name + "long sustain: a note falls " + str (b) + " dB instead of " + str (a));
    }
    {
        pe::KnobValues k {}; k[M::comp] = k[M::resp] = k[M::gain] = 1.0f; // lowest threshold, everything else up
        const auto hot = runPedal (id, k, 2.0, [] (int i) { return 4.0f * pluck (i); });
        const auto silent = runPedal (id, k, 1.0, [] (int) { return 0.0f; });
        check (allFiniteIn (hot) && hot.getMagnitude (0, hot.getNumSamples()) < 12.0f && silent.getMagnitude (0, silent.getNumSamples()) < 1e-6f,
               name + "stays within its supply on a hot pluck, silent with no input");
    }
}
