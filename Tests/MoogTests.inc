// Moogerfooger tests. Included by EngineTests.cpp (uses its helpers).

static juce::AudioBuffer<float> moogRun (const juce::String& id, const pe::KnobValues& k, double seconds, const std::function<float (int)>& in, double bpm = 120.0)
{
    auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
    p->prepare (48000.0, 512, 2);
    const auto n = (int) (seconds * 48000.0);
    juce::AudioBuffer<float> b (2, n);
    for (int i = 0; i < n; ++i)
        b.setSample (0, i, in (i)), b.setSample (1, i, in (i));
    for (int pos = 0; pos < n; pos += 512)
    {
        p->setTempo (bpm);
        p->process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) pos, (size_t) juce::jmin (512, n - pos)), k);
    }
    return b;
}

static void moogTests()
{
    std::cout << "Moogerfoogers\n";
    const double twoPi = 2.0 * juce::MathConstants<double>::pi;
    auto db = [] (double a) { return juce::Decibels::gainToDecibels (a, -200.0); };
    auto num = [] (double v, int places = 1) { return places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places); };
    auto tone = [twoPi] (double hz, float amp) { return [=] (int i) { return amp * (float) std::sin (twoPi * hz * i / 48000.0); }; };
    auto silence = [] (int) { return 0.0f; };
    auto impulse = [] (int i) { return i < 24 ? 0.3f : 0.0f; };
    /** The strongest frequency between two, by a coarse then a fine scan. */
    auto pitch = [] (const juce::AudioBuffer<float>& b, int from, int to, double lo, double hi)
    {
        double best = 0.0, at = lo;
        for (double f = lo; f <= hi; f *= 1.003)
            if (const auto m = toneMagnitude (b, 0, f, from, to); m > best)
                best = m, at = f;
        return at;
    };
    /** Where the output's envelope first peaks after `after` seconds. */
    auto echoAt = [] (const juce::AudioBuffer<float>& b, double after, double until)
    {
        float best = 0.0f;
        int at = 0;
        for (int i = (int) (after * 48000.0); i < juce::jmin (b.getNumSamples(), (int) (until * 48000.0)); ++i)
            if (std::abs (b.getSample (0, i)) > best)
                best = std::abs (b.getSample (0, i)), at = i;
        return (double) at / 48000.0;
    };

    const juce::StringArray ids { "moogmf101s", "moogmf102s", "moogmf103s", "moogmf104s", "moogmf105s", "moogmf107s", "moogmf108s", "moogmf109s" };
    for (const auto& id : ids)
    {
        const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
        auto k = defaultsFor (id);
        const auto o = moogRun (id, k, 2.0, [] (int i) { return pluck (i); });
        double in = 0.0;
        for (int i = 48000; i < 96000; ++i)
            in += pluck (i) * pluck (i);
        const auto gain = db (rmsOf (o, 0, 48000, 96000) / std::sqrt (in / 48000.0));
        check (allFiniteIn (o) && std::abs (gain) < 9.0, id + ": default level near unity on plucked notes (" + num (gain) + " dB)");

        bool ok = true, mono = true;
        float peak = 0.0f;
        juce::String loudest;
        for (size_t which = 0; which < info.knobs.size(); ++which)
            for (float v : { 0.0f, 1.0f })
                for (bool allUp : { false, true })
                {
                    auto kk = defaultsFor (id);
                    if (allUp)
                        for (size_t j = 0; j < info.knobs.size(); ++j)
                            if (! info.knobs[j].isSwitch && info.knobs[j].name != "Output")
                                kk[j] = 1.0f;
                    for (size_t j = 0; j < info.knobs.size(); ++j)
                        if (info.knobs[j].name == "Output")
                            kk[j] = 0.5f;
                    kk[which] = v;
                    if (info.knobs[which].name == "Output" && v > 0.5f)
                        continue; // +21 dB of plain gain
                    const auto b = moogRun (id, kk, 0.5, [] (int i) { return 0.95f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
                    ok = ok && allFiniteIn (b);
                    if (const auto m = b.getMagnitude (0, b.getNumSamples()); m > peak)
                        peak = m, loudest = info.knobs[which].name;
                    for (int i = 0; i < b.getNumSamples(); i += 97)
                        mono = mono && juce::exactlyEqual (b.getSample (0, i), b.getSample (1, i));
                }
        check (ok && peak < 8.0f, id + ": stable at the ends of every control (peak " + num (peak, 2) + " V, " + loudest + ")");
        check (mono, id + ": mono stays mono");
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        moogRun (id, k, 5.0, [] (int i) { return pluck (i); });
        const auto load = (juce::Time::getMillisecondCounterHiRes() - t0) / 50.0;
        check (load < 15.0, id + ": CPU " + num (load) + "% of a core");
        // left and right different, then the same again, then different
        auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        p->prepare (44100.0, 512, 2);
        juce::AudioBuffer<float> st (2, 512);
        bool fine = true;
        for (int blk = 0; blk < 60; ++blk)
        {
            for (int i = 0; i < 512; ++i)
                st.setSample (0, i, pluck (blk * 512 + i)), st.setSample (1, i, (blk / 20) % 2 == 0 ? -0.5f * pluck (blk * 512 + i) : pluck (blk * 512 + i));
            p->process (juce::dsp::AudioBlock<float> (st), k);
            fine = fine && allFiniteIn (st);
        }
        check (fine, id + ": stereo input");
    }

    // ---- MF-101S ----
    {
        using K = pe::moog101::Model::Knob;
        const juce::String id = "moogmf101s";
        auto k = defaultsFor (id);
        k[K::amount] = 0.5f; k[K::resonance] = 0.0f; k[K::cutoff] = 0.5f; k[K::mix] = 1.0f;
        auto slope = [&] (float poles) { k[K::poles] = poles; return sineGainDb (id, k, 4000.0, 0.05f) - sineGainDb (id, k, 8000.0, 0.05f); };
        const auto two = slope (0.0f), four = slope (1.0f);
        check (std::abs (two - 12.0f) < 2.0f && std::abs (four - 24.0f) < 2.5f, "MF-101S: 2-pole falls " + num (two) + " dB, 4-pole " + num (four) + " dB per octave");
        k[K::poles] = 1.0f;
        for (auto [v, want] : { std::pair { 0.5f, 500.0 }, std::pair { 0.75f, 2449.0 } })
        {
            k[K::cutoff] = v; k[K::resonance] = 0.95f;
            const auto o = moogRun (id, k, 2.0, silence);
            const auto f = pitch (o, 48000, 96000, want * 0.7, want * 1.4);
            check (rmsOf (o, 0, 48000, 96000) > 0.05f && std::abs (f / want - 1.0) < 0.06, "MF-101S: oscillates at the cutoff, resonance 9.5 (" + num (f, 0) + " Hz for " + num (want, 0) + ", " + num (db (rmsOf (o, 0, 48000, 96000))) + " dBV)");
        }
        k[K::resonance] = 0.72f;
        check (rmsOf (moogRun (id, k, 2.0, silence), 0, 48000, 96000) < 0.002f, "MF-101S: doesn't oscillate at resonance 7.2");
        // louder notes open it (right) or close it (left)
        auto bright = [&] (float amount, float amp) { auto kk = defaultsFor (id); kk[K::amount] = amount; kk[K::cutoff] = 0.5f; return sineGainDb (id, kk, 1500.0, amp); };
        const auto openUp = bright (0.9f, 0.4f) - bright (0.9f, 0.01f), closeDown = bright (0.1f, 0.4f) - bright (0.1f, 0.01f);
        check (openUp > 8.0f && closeDown < -8.0f, "MF-101S: playing harder opens the filter (" + num (openUp) + " dB), with AMOUNT left it closes it (" + num (closeDown) + " dB)");
    }
    // ---- MF-102S ----
    {
        using M = pe::moog102::Model;
        const juce::String id = "moogmf102s";
        auto k = defaultsFor (id);
        k[M::amount] = 0.0f; k[M::mix] = 1.0f; k[M::frequency] = 0.5f;
        const auto c = M::carrierHz (0.5, true);
        const auto o = moogRun (id, k, 1.5, tone (1000.0, 0.1f));
        const auto up = toneMagnitude (o, 0, 1000.0 + c, 24000, 72000), down = toneMagnitude (o, 0, 1000.0 - c, 24000, 72000), direct = toneMagnitude (o, 0, 1000.0, 24000, 72000);
        check (up > 0.04 && down > 0.04 && direct < 0.02 * up, "MF-102S: sum and difference tones, no direct signal (" + num (db (direct / up)) + " dB)");
        const auto third = toneMagnitude (o, 0, 1000.0 + 3.0 * c, 24000, 72000);
        check (third < 0.05 * up, "MF-102S: the carrier is close to a sine (3rd harmonic " + num (db (third / up)) + " dB)");
        check (std::abs (M::carrierHz (0, false) - 0.6) < 0.01 && std::abs (M::carrierHz (1, true) - 4000.0) < 1.0, "MF-102S: carrier 0.6 Hz to 4 kHz");
    }
    // ---- MF-103S ----
    {
        using K = pe::moog103::Model::Knob;
        const juce::String id = "moogmf103s";
        auto k = defaultsFor (id);
        k[K::amount] = 0.0f; k[K::sweep] = 0.5f; k[K::resonance] = 0.0f;
        auto dips = [&] (float stages)
        {
            k[K::stages] = stages;
            std::vector<double> f, g;
            for (double hz = 60.0; hz < 18000.0; hz *= 1.05)
                f.push_back (hz), g.push_back (sineGainDb (id, k, hz, 0.05f));
            juce::StringArray at;
            for (size_t i = 1; i + 1 < g.size(); ++i)
                if (g[i] < g[i - 1] && g[i] < g[i + 1] && g[i] < -6.0)
                    at.add (juce::String (juce::roundToInt (f[i])));
            return at;
        };
        const auto six = dips (0.0f), twelve = dips (1.0f);
        check (six.size() == 3, "MF-103S: 6 stages, dips at " + six.joinIntoString (", ") + " Hz");
        check (twelve.size() == 6, "MF-103S: 12 stages, dips at " + twelve.joinIntoString (", ") + " Hz");
        k[K::stages] = 0.0f;
        auto top = [&] { double m = -200.0; for (double hz = 300.0; hz < 4000.0; hz *= 1.03) m = std::max (m, (double) sineGainDb (id, k, hz, 0.01f)); return m; };
        const auto flat = top(); k[K::resonance] = 1.0f; const auto sharp = top();
        check (sharp > flat + 8.0, "MF-103S: RESONANCE lifts the peaks (" + num (flat) + " -> " + num (sharp) + " dB)");
        check (rmsOf (moogRun (id, k, 2.0, impulse), 0, 72000, 96000) < 1e-3f, "MF-103S: RESONANCE at 10 doesn't oscillate");
    }
    // ---- MF-104S ----
    {
        using M = pe::moog104::Model;
        const juce::String id = "moogmf104s";
        auto k = defaultsFor (id);
        k[M::mix] = 1.0f; k[M::feedback] = 0.0f;
        for (auto [v, isLong] : { std::pair { 0.0f, false }, std::pair { 1.0f, false }, std::pair { 1.0f, true } })
        {
            k[M::time] = v; k[M::range] = isLong ? 1.0f : 0.0f;
            const auto want = M::delaySeconds (v, isLong), got = echoAt (moogRun (id, k, 1.2, impulse), 0.01, 1.2);
            check (std::abs (got - want) < 0.002, "MF-104S: echo at " + num (got * 1000.0) + " ms for " + num (want * 1000.0, 0));
        }
        k[M::timeSync] = 1.0f; k[M::range] = 0.0f;
        k[M::time] = 5.0f / 8.0f; // 1/8
        check (std::abs (echoAt (moogRun (id, k, 1.0, impulse, 100.0), 0.01, 1.0) - 0.3) < 0.002, "MF-104S: TIME SYNC on 1/8 at 100 bpm is 300 ms");
        k[M::time] = 1.0f; // 1/4 = 600 ms doesn't fit SHORT
        check (std::abs (echoAt (moogRun (id, k, 1.0, impulse, 100.0), 0.01, 0.5) - 0.3) < 0.002, "MF-104S: TIME SYNC halves a note that's too long");
        k[M::range] = 1.0f;
        check (std::abs (echoAt (moogRun (id, k, 1.0, impulse, 100.0), 0.01, 0.9) - 0.6) < 0.002, "MF-104S: LONG doubles it");

        k = defaultsFor (id); k[M::mix] = 1.0f; k[M::time] = 0.3f;
        juce::String line = "        ringing 4 s after one click, by FEEDBACK:";
        std::array<double, 11> tail {};
        for (int i = 0; i <= 10; ++i)
        {
            k[M::feedback] = 0.1f * (float) i;
            tail[(size_t) i] = db (rmsOf (moogRun (id, k, 8.0, impulse), 0, 336000, 384000));
            line << " " << num (tail[(size_t) i], 0);
        }
        std::cout << line << " dB\n";
        check (tail[7] < -50.0 && tail[10] > -12.0 && tail[10] < 6.0, "MF-104S: dies away below 8, takes off above it, and stays bounded");
        // what's in the line shifts an octave when the clock halves: a tone recorded in SHORT, played back in LONG
        {
            auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
            p->prepare (48000.0, 512, 1);
            k = defaultsFor (id); k[M::mix] = 1.0f; k[M::feedback] = 0.0f; k[M::time] = 1.0f;
            juce::AudioBuffer<float> b (1, 512 * 60), all (1, 512 * 60);
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (0, i, 0.1f * (float) std::sin (twoPi * 800.0 * i / 48000.0));
            for (int blk = 0; blk < 60; ++blk)
            {
                k[M::range] = blk >= 40 ? 1.0f : 0.0f;
                p->process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) blk * 512, 512), k);
            }
            const auto f = pitch (b, 41 * 512, 58 * 512, 300.0, 1000.0);
            check (std::abs (f - 400.0) < 12.0, "MF-104S: SHORT to LONG drops what's in the line an octave (800 -> " + num (f, 0) + " Hz)");
        }
    }
    // ---- MF-105S ----
    {
        using M = pe::moog105::Model;
        const juce::String id = "moogmf105s";
        int steps = 0;
        bool good = true;
        for (const auto& p : pe::moog105::patterns)
            for (const auto& r : p.rows)
            {
                steps += (int) r.size();
                good = good && (r.empty() || (r.find_first_not_of ("#.") == std::string_view::npos && r.find ('#') != std::string_view::npos));
            }
        check (good && steps > 2000, "MF-105S: 24 patterns, every filter plays in each (" + juce::String (steps) + " cells)");
        auto k = defaultsFor (id);
        k[M::pattern] = 0.0f; k[M::output] = 0.5f;
        for (float mids : { 0.0f, 1.0f })
        {
            k[M::freq] = mids;
            juce::String line = juce::String ("        ") + (mids > 0.5f ? "MIDS" : "BASS") + ", gain at each filter's frequency / halfway to the next (dB):";
            const auto& f = mids > 0.5f ? M::midsHz : M::bassHz;
            bool peaks = true;
            for (size_t i = 0; i < 8; ++i)
            {
                const auto at = sineGainDb (id, k, f[i], 0.02f), next = i < 7 ? sineGainDb (id, k, std::sqrt (f[i] * f[i + 1]), 0.02f) : 0.0f;
                line << "  " << num (at) << "/" << num (next);
                if (i > 0 || mids > 0.5f)
                    peaks = peaks && at > 3.5f && at < 8.0f && (i == 7 || (i <= 2 && mids < 0.5f) || next < at - 5.0f); // 160 and 240 Hz sit on the low-pass's slope (manual, figure 6)
            }
            std::cout << line << "\n";
            check (peaks, juce::String ("MF-105S: ") + (mids > 0.5f ? "MIDS" : "BASS") + " filters peak near +6 dB and don't overlap");
        }
        // the upward staircase, one step per 1/8: band n is loudest in step n
        k = defaultsFor (id); k[M::sync] = 1.0f; k[M::rate] = 13.0f / 19.0f;
        auto mix = [twoPi] (int i) { double s = 0.0; for (auto f : M::midsHz) s += std::sin (twoPi * f * i / 48000.0 + f); return (float) (0.04 * s); };
        auto order = [&] (const juce::AudioBuffer<float>& b)
        {
            juce::String s;
            for (int st = 0; st < 8; ++st)
            {
                int best = 0; double m = 0.0;
                for (int band = 0; band < 8; ++band)
                    if (const auto v = toneMagnitude (b, 0, M::midsHz[(size_t) band], st * 12000 + 1200, st * 12000 + 6000); v > m)
                        m = v, best = band;
                s << juce::String (best + 1);
            }
            return s;
        };
        const auto stair = order (moogRun (id, k, 2.0, mix));
        check (stair == "12345678", "MF-105S: pattern 2 climbs the filters in time with the song (" + stair + ")");
        k[M::pattern] = pe::rotaryValue (7, 12);
        check (order (moogRun (id, k, 2.0, mix)) == "87654321", "MF-105S: pattern 8 starts downwards");
        // envelope shapes
        juce::String line = "        ENVELOPE attack/decay in steps:";
        for (int i = 0; i <= 10; ++i)
        {
            const auto [a, d] = M::envelopeSteps (0.1 * i);
            line << "  " << i << ": " << juce::String (a, 2) << "/" << juce::String (d, 2);
        }
        std::cout << line << "\n";
        // RESET puts it back on step 1
        {
            auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
            p->prepare (48000.0, 500, 1);
            k = defaultsFor (id); k[M::sync] = 1.0f; k[M::rate] = 13.0f / 19.0f;
            juce::AudioBuffer<float> b (1, 60000);
            for (int i = 0; i < 60000; ++i) b.setSample (0, i, mix (i));
            for (int pos = 0; pos < 60000; pos += 500)
            {
                k[M::reset_] = pos >= 42000 && pos < 46000 ? 1.0f : 0.0f;
                p->setTempo (120.0);
                p->process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) pos, 500), k);
            }
            const auto first = toneMagnitude (b, 0, 200.0, 43200, 48000), fourth = toneMagnitude (b, 0, 675.0, 43200, 48000);
            check (first > 3.0 * fourth, "MF-105S: RESET goes back to step 1");
        }
    }
    // ---- MF-107S ----
    {
        using M = pe::moog107::Model;
        const juce::String id = "moogmf107s";
        auto k = defaultsFor (id);
        k[M::mix] = 1.0f; k[M::envAmount] = 0.5f; k[M::fmAmount] = 0.0f; k[M::sync] = 0.0f; k[M::waveform] = 1.0f / 3.0f; k[M::freq] = 0.5f;
        const auto free = moogRun (id, k, 1.5, tone (2000.0, 0.3f));
        const auto f = pitch (free, 24000, 72000, 150.0, 260.0);
        check (std::abs (f - 200.0) < 2.0, "MF-107S: FREQ at noon is " + num (f) + " Hz");
        check (rmsOf (moogRun (id, k, 0.5, silence), 0, 0, 24000) < 1e-4f, "MF-107S: the oscillator is silent until you play");
        k[M::sync] = 1.0f; k[M::freq] = 0.55f;
        const auto locked = moogRun (id, k, 1.5, tone (110.0, 0.3f));
        double on = 0.0, all = rmsOf (locked, 0, 24000, 72000);
        for (int h = 1; h <= 100; ++h)
            on += std::pow (toneMagnitude (locked, 0, 110.0 * h, 24000, 72000), 2.0) * 0.5;
        check (on > 0.97 * all * all, "MF-107S: SYNC locks the oscillator to the note (" + num (100.0 * on / (all * all)) + "% of it on the note's harmonics)");
        k[M::sync] = 0.0f; k[M::freq] = 0.3f; k[M::envAmount] = 0.75f;
        const auto loud = pitch (moogRun (id, k, 1.0, tone (2000.0, 0.3f)), 24000, 48000, 60.0, 1900.0);
        check (loud > 2.5 * M::oscillatorHz (0.3), "MF-107S: the envelope raises the pitch (" + num (M::oscillatorHz (0.3), 0) + " -> " + num (loud, 0) + " Hz)");
        // aliasing: a synced 1.6 kHz pulse over a 997 Hz note. Everything real is a multiple of 997; what
        // folded over at the 192 kHz the circuit runs at would land on 192000 - 997 n
        k = defaultsFor (id); k[M::mix] = 1.0f; k[M::envAmount] = 0.5f; k[M::fmAmount] = 0.0f; k[M::freq] = 1.0f; k[M::waveform] = 1.0f;
        const auto al = moogRun (id, k, 1.5, tone (997.0, 0.3f));
        double worst = 0.0, note = toneMagnitude (al, 0, 997.0, 24000, 72000);
        for (double q = 192000.0 - 997.0 * 192.0; q < 16000.0; q += 997.0)
            worst = std::max (worst, toneMagnitude (al, 0, q, 24000, 72000));
        check (db (worst / note) < -50.0, "MF-107S: clean edges (worst stray tone " + num (db (worst / note)) + " dB)");
    }
    // ---- MF-108S ----
    {
        using M = pe::moog108::Model;
        const juce::String id = "moogmf108s";
        auto k = defaultsFor (id);
        k[M::amount] = 0.0f; k[M::feedback] = 0.5f; k[M::mix] = 1.0f;
        for (auto [v, chorus] : { std::pair { 0.0f, false }, std::pair { 1.0f, false }, std::pair { 0.0f, true }, std::pair { 1.0f, true } })
        {
            k[M::time] = v; k[M::range] = chorus ? 1.0f : 0.0f;
            const auto want = M::delaySeconds (v, chorus);
            const auto got = echoAt (moogRun (id, k, 0.3, [] (int i) { return i == 480 ? 0.5f : 0.0f; }), 0.0, 0.3) - 0.01;
            check (std::abs (got - want) < 0.00012, "MF-108S: delay " + num (got * 1000.0, 2) + " ms for " + num (want * 1000.0, 1));
        }
        // feedback combs: 5 ms -> 200 Hz series positive, 100/300/500 negative
        k[M::range] = 1.0f; k[M::time] = 0.0f;
        for (float fb : { 0.8f, 0.2f })
        {
            k[M::feedback] = fb;
            const auto even = sineGainDb (id, k, 400.0, 0.02f), odd = sineGainDb (id, k, 500.0, 0.02f);
            check (fb > 0.5f ? even > odd + 10.0f : odd > even + 10.0f, juce::String ("MF-108S: ") + (fb > 0.5f ? "positive" : "negative") + " feedback, 400 Hz " + num (even) + " dB, 500 Hz " + num (odd) + " dB");
        }
        k[M::feedback] = 1.0f;
        const auto osc = rmsOf (moogRun (id, k, 3.0, impulse), 0, 96000, 144000);
        k[M::feedback] = 0.85f;
        const auto quiet = rmsOf (moogRun (id, k, 3.0, impulse), 0, 96000, 144000);
        check (osc > 0.2f && osc < 2.0f && quiet < 0.01f, "MF-108S: oscillates with FEEDBACK at the end (" + num (db (osc)) + " dBV), not at +7");
    }
    // ---- MF-109S ----
    {
        using M = pe::moog109::Model;
        const juce::String id = "moogmf109s";
        auto k = defaultsFor (id);
        auto change = [&] (float amount) { k[M::amount] = amount; return (sineGainDb (id, k, 300.0, 0.2f) - sineGainDb (id, k, 300.0, 0.02f)); };
        const auto expand = change (0.7f), compress = change (0.3f), still = change (0.5f);
        check (expand > 3.0f && compress < -3.0f && std::abs (still) < 1.0f, "MF-109S: AMOUNT expands (" + num (expand) + " dB for 20 dB more input), compresses (" + num (compress) + "), or neither (" + num (still) + ")");
        k = defaultsFor (id);
        check (rmsOf (moogRun (id, k, 0.5, silence), 0, 0, 24000) < 1e-5f, "MF-109S: no noise when nothing is played");
        k[M::amount] = 0.5f; k[M::tone] = 1.0f;
        auto noiseAt = [&] (float amount, float colour)
        {
            k[M::noiseAmount] = amount; k[M::colour] = colour;
            auto o = moogRun (id, k, 1.0, tone (100.0, 0.3f));
            juce::AudioBuffer<float> d (1, o.getNumSamples());
            for (int i = 1; i < o.getNumSamples(); ++i) d.setSample (0, i, o.getSample (0, i) - o.getSample (0, i - 1)); // tilt towards the highs
            return std::pair { rmsOf (o, 0, 24000, 48000), rmsOf (d, 0, 24000, 48000) };
        };
        const auto off = noiseAt (0.5f, 0.0f), white = noiseAt (1.0f, 0.0f), red = noiseAt (1.0f, 1.0f);
        check (white.second > 5.0f * off.second && white.second > 2.0f * red.second && red.first > 1.02f * off.first,
               "MF-109S: noise follows the playing, red darker than white (" + num (db (white.first)) + " / " + num (db (red.first)) + " dBV with the note, " + num (db (off.first)) + " without)");
    }
    // ---- the panel lights ----
    {
        PedalProcessor proc;
        proc.setPlayConfigDetails (2, 2, 48000.0, 512);
        proc.prepareToPlay (48000.0, 512);
        proc.addPedal (pe::findPedalType ("moogmf101s"));
        renderRms (proc, 0.3f);
        const auto level = proc.getPedalLight (0, 0), env = proc.getPedalLight (0, 1);
        check (level > 0.2f && level < 0.4f && env > 0.2f, "lights: LEVEL " + num (level, 2) + " V, ENV " + num (env, 2));
        proc.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
        check (proc.getPedalLight (0, 0) <= 0.0f, "lights: dark when bypassed");
    }
}
