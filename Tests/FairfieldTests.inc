// Fairfield Circuitry tests. Included by EngineTests.cpp (uses its helpers).

/** Settled level of a sine after the pedal, RMS volts. */
static float fairfieldRms (const juce::String& id, const pe::KnobValues& k, double hz, float amp, double seconds = 2.5)
{
    const auto o = runPedal (id, k, seconds, [hz, amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0); });
    return rmsOf (o, 0, o.getNumSamples() / 2, o.getNumSamples());
}

/** Harmonics 2 to 15 of a 220 Hz note, dB re the fundamental. */
static float fairfieldThd (const juce::String& id, const pe::KnobValues& k, float amp)
{
    const auto o = runPedal (id, k, 2.0, [amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
    double sum = 0.0;
    for (int h = 2; h <= 15; ++h)
        sum += std::pow (toneMagnitude (o, 0, 220.0 * h, 48000, 96000), 2.0);
    return (float) juce::Decibels::gainToDecibels (std::sqrt (sum) / toneMagnitude (o, 0, 220.0, 48000, 96000), -200.0);
}

static void fairfieldTests()
{
    const double twoPi = 2.0 * juce::MathConstants<double>::pi;
    auto db = [] (double a) { return juce::Decibels::gainToDecibels (a, -200.0); };
    auto num = [] (double v, int places = 1) { return places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places); };
    std::cout << "Fairfield Circuitry\n";

    const juce::StringArray ids { "fairfieldaccountant", "fairfieldrogerthat", "fairfieldshallowwater",
                                  "fairfieldmeetmaude", "fairfield20more", "fairfieldbarbershop", "fairfieldrandysrevenge" };

    // every pedal: finite and bounded at every corner of its controls, mono in = mono out, level, CPU
    for (const auto& id : ids)
    {
        const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
        auto k = defaultsFor (id);
        const auto o = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        double in = 0;
        for (int i = 48000; i < 96000; ++i)
            in += pluck (i) * pluck (i);
        const auto gain = db (rmsOf (o, 0, 48000, 96000) / std::sqrt (in / 48000.0));
        check (allFiniteIn (o) && std::abs (gain) < 9.0, id + ": default level near unity on plucked notes (" + num (gain) + " dB)");

        bool ok = true, mono = true;
        float peak = 0.0f;
        for (size_t which = 0; which < info.knobs.size(); ++which)
            for (float v : { 0.0f, 1.0f })
                for (float others : { -1.0f, 1.0f })
                {
                    auto kk = defaultsFor (id);
                    if (others > 0.0f)
                        for (size_t j = 0; j < info.knobs.size(); ++j)
                            if (! info.knobs[j].isSwitch)
                                kk[j] = 1.0f;
                    kk[which] = v;
                    const auto b = runPedal (id, kk, 0.5, [] (int i) { return 0.95f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
                    ok = ok && allFiniteIn (b);
                    peak = juce::jmax (peak, b.getMagnitude (0, b.getNumSamples()));
                    for (int i = 0; i < b.getNumSamples(); i += 97)
                        mono = mono && juce::exactlyEqual (b.getSample (0, i), b.getSample (1, i));
                }
        check (ok && peak < 12.0f, id + ": stable at the ends of every control (peak " + num (peak, 2) + ")");
        check (mono, id + ": mono stays mono");

        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        runPedal (id, k, 5.0, [] (int i) { return pluck (i); });
        const auto load = (juce::Time::getMillisecondCounterHiRes() - t0) / 50.0;
        check (load < 30.0, id + ": CPU " + num (load) + "% of a core");
    }

    // ---- The Barbershop ----
    {
        using K = pe::barbershop::Model::Knob;
        const juce::String id = "fairfieldbarbershop";
        pe::barbershop::Model m;
        m.prepare (96000.0);
        for (float sag : { 1.0f, 0.5f, 0.0f })
        {
            auto k = defaultsFor (id);
            k[K::sag] = sag;
            m.setControls (k);
            m.reset();
            juce::String line = "        Sag " + num (sag * 10.0f, 0) + ":";
            for (auto& [n, v] : m.operatingPoint())
                line << "  " << n << " " << num (v, 2);
            std::cout << line << "\n";
            if (sag == 1.0f)
                check (std::abs (m.operatingPoint()[1].second - 6.0) < 0.6 && std::abs (m.operatingPoint()[2].second - 6.0) < 0.8,
                       "Barbershop: both drains near 2/3 of the supply (Fairfield's bias point)");
        }
        auto k = defaultsFor (id);
        k[K::sag] = 1.0f;
        k[K::drive] = 0.0f;
        const auto clean = fairfieldThd (id, k, 0.05f);
        k[K::drive] = 1.0f;
        const auto dirty = fairfieldThd (id, k, 0.05f);
        check (dirty > clean + 10.0f, "Barbershop: Drive goes from almost clean to overdriven (harmonics " + num (clean) + " -> " + num (dirty) + " dB)");
        k = defaultsFor (id);
        k[K::sag] = 1.0f;
        const auto loud = fairfieldRms (id, k, 220.0, 0.2f, 1.0);
        k[K::sag] = 0.0f;
        const auto starved = fairfieldRms (id, k, 220.0, 0.2f, 1.0);
        for (float d : { 0.5f, 1.0f })
        {
            auto kk = defaultsFor (id);
            kk[K::drive] = d;
            juce::String line = "        level (dB re 0.2 V in) with Drive " + num (d * 10, 0) + " by Sag 0..10:";
            for (int i = 0; i <= 10; ++i)
            {
                kk[K::sag] = 0.1f * (float) i;
                line << "  " << num (db (fairfieldRms (id, kk, 220.0, 0.2f, 0.6) / 0.1414));
            }
            std::cout << line << "\n";
        }
        check (starved < loud * 0.7f, "Barbershop: full Sag voltage is loudest (" + num (db (starved / loud)) + " dB at 0)");
        juce::String line = "        Tone, 5 kHz re 200 Hz (dB):";
        float t[3] {};
        for (int i = 0; i < 3; ++i)
        {
            auto kk = defaultsFor (id);
            kk[K::drive] = 0.2f;
            kk[K::tone] = 0.5f * (float) i;
            t[i] = sineGainDb (id, kk, 5000.0, 0.002f) - sineGainDb (id, kk, 200.0, 0.002f);
            line << "  " << num (t[i]);
        }
        std::cout << line << "\n";
        check (t[1] > t[2] + 1.0f && t[2] > t[0] + 6.0f, "Barbershop: Tone middle none, right subtle, left dark");
    }

    // ---- The Accountant ----
    {
        using K = pe::accountant::Model::Knob;
        const juce::String id = "fairfieldaccountant";
        auto k = defaultsFor (id);
        k[K::volume] = 0.3f;
        k[K::pad] = 1.0f; // 0 dB
        const struct { float pos; double ratio; } ratios[] = { { 0.0f, 3.0 }, { 1.0f, 6.0 }, { 0.5f, 12.0 } };
        for (auto& r : ratios)
        {
            k[K::ratio] = r.pos;
            // 12 dB to 24 dB above the 50 mV threshold
            const auto a = fairfieldRms (id, k, 440.0, 0.2828f), b = fairfieldRms (id, k, 440.0, 0.2828f * 2.0f);
            const auto measured = 6.02 / db (b / a);
            check (measured > r.ratio * 0.75 && measured < r.ratio * 1.35, "Accountant: ratio " + num (r.ratio, 0) + ":1 measures " + num (measured) + ":1");
        }
        k[K::ratio] = 0.0f;
        const auto below = db (fairfieldRms (id, k, 440.0, 0.02f) / fairfieldRms (id, k, 440.0, 0.01f));
        check (std::abs (below - 6.02) < 0.4, "Accountant: no compression below threshold (+6 dB in, +" + num (below, 2) + " dB out)");
        float g[3] {};
        for (int i = 0; i < 3; ++i)
        {
            k[K::pad] = 0.5f * (float) i;
            g[i] = sineGainDb (id, k, 440.0, 0.002f);
        }
        check (std::abs (g[2] - g[1] - 8.0f) < 0.2f && std::abs (g[2] - g[0] - 16.0f) < 0.2f, "Accountant: Pad steps of 8 and 16 dB");

        // attack and release, read from the gain reduction itself
        for (float pos : { 0.0f, 1.0f, 0.5f })
        {
            pe::accountant::Model m;
            m.prepare (96000.0);
            auto kk = k;
            kk[K::pad] = 1.0f;
            kk[K::ratio] = pos;
            m.setControls (kk);
            std::vector<double> gr;
            for (int i = 0; i < 96000 * 3; ++i)
            {
                m.process ((i < 96000 ? 0.4 : 0.0) * std::sin (twoPi * 1000.0 * i / 96000.0));
                gr.push_back (m.reductionDb());
            }
            const auto full = gr[95000];
            int up = 0, down = 96000;
            while (gr[(size_t) up] < 0.632 * full) ++up;
            while (down < 96000 * 3 - 1 && gr[(size_t) down] > 0.368 * full) ++down;
            const auto attackMs = up / 96.0, releaseMs = (down - 96000) / 96.0;
            check (attackMs > 2.5 && attackMs < 8.0 && releaseMs > 400 && releaseMs < 650,
                   "Accountant: attack " + num (attackMs) + " ms, release " + num (releaseMs, 0) + " ms (manual: 5 / 500), " + num (full) + " dB reduction");
        }
        k = defaultsFor (id);
        k[K::pad] = 0.0f;
        k[K::ratio] = 0.0f;
        const auto light = fairfieldThd (id, k, 0.2f);
        k[K::pad] = 1.0f;
        k[K::ratio] = 0.5f;
        const auto heavy = fairfieldThd (id, k, 0.2f);
        check (heavy > light + 4.0f, "Accountant: Pad 2 / Ratio 2 adds dirt (harmonics " + num (light) + " -> " + num (heavy) + " dB)");
    }

    // ---- Shallow Water ----
    {
        using K = pe::shallowwater::Model::Knob;
        const juce::String id = "fairfieldshallowwater";
        auto k = defaultsFor (id);
        k[K::lpg] = 1.0f;
        // how far the pitch wanders: RMS deviation in cents, from the spacing of zero crossings
        auto wobble = [&] (float depth, float rate, float damp)
        {
            k[K::depth] = depth;
            k[K::rate] = rate;
            k[K::damp] = damp;
            const auto o = runPedal (id, k, 10.0, [&] (int i) { return 0.2f * (float) std::sin (twoPi * 440.0 * i / 48000.0); });
            double lastAt = -1.0, sum = 0.0;
            int n = 0;
            for (int i = 48001; i < o.getNumSamples(); ++i)
            {
                const auto p = o.getSample (0, i - 1), q = o.getSample (0, i);
                if (p < 0.0f && q >= 0.0f)
                {
                    const auto at = i - 1 + (double) p / (p - q);
                    if (lastAt > 0.0)
                    {
                        const auto cents = 1200.0 * std::log2 (48000.0 / (at - lastAt) / 440.0);
                        sum += cents * cents;
                        ++n;
                    }
                    lastAt = at;
                }
            }
            return std::sqrt (sum / juce::jmax (1, n));
        };
        const auto still = wobble (0.0f, 0.5f, 0.4f), some = wobble (0.5f, 0.5f, 0.4f), lots = wobble (1.0f, 0.5f, 0.4f);
        const auto swampy = wobble (1.0f, 1.0f, 1.0f), sudden = wobble (0.5f, 0.5f, 0.0f);
        std::cout << "        pitch movement (cents RMS): Depth 0 " << num (still) << ", 5 " << num (some) << ", 10 " << num (lots)
                  << "; Damp 0 " << num (sudden) << "; Rate and Damp both 10 at full Depth " << num (swampy) << "\n";
        check (still < 1.0 && some > 3.0 && some < 30.0 && lots > some * 2.0, "Shallow Water: Depth brings in the random pitch movement");
        check (sudden > some * 1.5, "Shallow Water: Damp down makes the steps sudden");
        check (swampy < lots * 0.5, "Shallow Water: high Rate and Damp together reduce the modulation");
        k = defaultsFor (id);
        k[K::depth] = 0.0f;
        auto bright = [&] (float lpg, float amp) { k[K::lpg] = lpg; return sineGainDb (id, k, 2000.0, amp); };
        const auto closed = bright (0.0f, 0.2f), open = bright (1.0f, 0.2f), quiet = bright (0.6f, 0.005f), hard = bright (0.6f, 0.2f);
        std::cout << "        2 kHz level (dB): LPG 0 " << num (closed) << ", LPG 10 " << num (open) << "; LPG 6 quiet " << num (quiet) << ", loud " << num (hard) << "\n";
        check (open > closed + 15.0f && hard > quiet + 8.0f, "Shallow Water: the gate opens with LPG and with playing level");
        check (std::abs (sineGainDb (id, [&] { auto kk = k; kk[K::mix] = 0.0f; return kk; }(), 440.0, 0.05f)) < 1.0f, "Shallow Water: Volume at noon is unity");
    }

    // ---- Meet Maude ----
    {
        using K = pe::meetmaude::Model::Knob;
        const juce::String id = "fairfieldmeetmaude";
        auto burst = [&] (int i) { return i < 1440 ? 0.25f * (float) std::sin (twoPi * 600.0 * i / 48000.0) : 0.0f; };
        for (auto [pos, ms] : { std::pair { 0.0f, 50.0 }, std::pair { 1.0f, 500.0 } })
        {
            auto k = defaultsFor (id);
            k[K::mix] = 1.0f;
            k[K::time] = pos;
            k[K::modulation] = 0.0f;
            k[K::feed] = 0.0f;
            const auto o = runPedal (id, k, 1.0, burst);
            int first = 0;
            const auto thresholdV = 0.1f * o.getMagnitude (0, o.getNumSamples());
            while (std::abs (o.getSample (0, first)) < thresholdV) ++first;
            check (std::abs (first / 48.0 - ms) < 4.0, "Meet Maude: Time " + num (pos * 10, 0) + " = " + num (first / 48.0) + " ms");
        }
        auto tail = [&] (float feed, float tone, float comp, double from)
        {
            auto k = defaultsFor (id);
            k[K::mix] = 1.0f;
            k[K::time] = 0.5f;
            k[K::modulation] = 0.0f;
            k[K::feed] = feed;
            k[K::tone] = tone;
            k[K::compression] = comp;
            const auto o = runPedal (id, k, 10.0, burst);
            const auto a = (int) (from * 48000.0);
            return db (rmsOf (o, 0, a, a + 48000));
        };
        juce::String line = "        level 8 s after a note (dB) by Feed, tone centred / dark / bright:";
        for (float f : { 0.4f, 0.6f, 0.7f, 0.8f, 1.0f })
            line << "  " << num (f * 10, 0) << ": " << num (tail (f, 0.5f, 0.0f, 8.0)) << " / " << num (tail (f, 0.0f, 0.0f, 8.0)) << " / " << num (tail (f, 1.0f, 0.0f, 8.0));
        std::cout << line << "\n";
        check (tail (0.4f, 0.5f, 0.0f, 8.0) < -60.0, "Meet Maude: moderate Feed dies away");
        check (tail (1.0f, 0.5f, 0.0f, 8.0) > -30.0, "Meet Maude: full Feed runs away");
        const auto centred = tail (0.6f, 0.5f, 0.0f, 1.5), dark = tail (0.6f, 0.0f, 0.0f, 1.5);
        check (dark > centred + 3.0, "Meet Maude: Tone off centre feeds back sooner (" + num (centred) + " -> " + num (dark) + " dB at 1.5 s)");
    }

    // ---- Roger That ----
    {
        using K = pe::rogerthat::Model::Knob;
        const juce::String id = "fairfieldrogerthat";
        auto k = defaultsFor (id);
        k[K::drive] = 0.1f;
        k[K::tune] = 0.5f;
        k[K::shift] = 0.0f;
        // on station with little drive: a fair copy of the input, inverted
        auto wetOnly = [&] (float tune, double hz, float amp, float shift)
        {
            auto kk = k;
            kk[K::tune] = tune;
            kk[K::shift] = shift;
            const auto o = runPedal (id, kk, 1.0, [&] (int i) { return amp * (float) std::sin (twoPi * hz * i / 48000.0); });
            const auto tone = toneMagnitude (o, 0, hz, 24000, 48000) / std::sqrt (2.0), total = (double) rmsOf (o, 0, 24000, 48000);
            return std::pair { db (total), db (std::sqrt (std::max (1e-12, 1.0 - tone * tone / (total * total)))) };
        };
        const auto onStation = wetOnly (0.5f, 220.0, 0.1f, 0.0f);
        check (onStation.second < -20.0, "Roger That: on station the wet signal is a fair copy (artifacts " + num (onStation.second) + " dB)");
        {
            auto kk = k;
            kk[K::dry] = kk[K::wet];
            const auto both = runPedal (id, kk, 1.0, [&] (int i) { return 0.1f * (float) std::sin (twoPi * 220.0 * i / 48000.0); });
            const auto cancelled = db (rmsOf (both, 0, 24000, 48000)) - onStation.first;
            check (cancelled < -10.0, "Roger That: adding Dry cancels the clean part (" + num (cancelled) + " dB)");
        }
        juce::String line = "        Tune sweep, level / artifacts (dB):", silent = "        Tune sweep with no input (dB):";
        double worst = -200.0, loudest = -200.0;
        for (int i = 0; i <= 10; ++i)
        {
            const auto [level, junk] = wetOnly (0.1f * (float) i, 220.0, 0.1f, 0.3f);
            const auto alone = wetOnly (0.1f * (float) i, 220.0, 0.0f, 0.3f).first;
            line << "  " << i << ": " << num (level, 0) << "/" << num (junk, 0);
            silent << "  " << i << ": " << num (alone, 0);
            worst = juce::jmax (worst, junk);
            loudest = juce::jmax (loudest, alone);
        }
        std::cout << line << "\n" << silent << "\n";
        check (worst > -6.0, "Roger That: off station the signal falls apart");
        check (loudest > -40.0, "Roger That: some Tune settings make sound with no input");
        auto kk = k;
        auto band = [&] (float f, double hz) { kk[K::filter] = f; return sineGainDb (id, kk, hz, 0.02f); };
        check (band (0.0f, 80.0) - band (1.0f, 80.0) > 12.0f && band (0.0f, 1000.0) - band (1.0f, 1000.0) < 3.0f, "Roger That: F is a 300 Hz - 3 kHz voice filter");
    }

    // ---- 20% More ----
    {
        using K = pe::twentymore::Model::Knob;
        const juce::String id = "fairfield20more";
        auto base = defaultsFor (id);
        base[K::blend] = 0.0f;
        base[K::lpg] = 1.0f;
        // a steep, distorted low-pass that depends on Slew
        auto k = base;
        k[K::feed] = 0.0f;
        auto at = [&] (float slew, double hz) { k[K::slew] = slew; return sineGainDb (id, k, hz, 0.05f); };
        const auto darkDrop = at (0.3f, 2000.0) - at (0.3f, 100.0), openDrop = at (1.0f, 2000.0) - at (1.0f, 100.0);
        check (darkDrop < openDrop - 15.0f, "20% More: Slew down takes the highs (" + num (darkDrop) + " vs " + num (openDrop) + " dB at 2 kHz)");
        // self-oscillation, and its frequency
        auto silentRms = [&] (float feed, float env, float& hz)
        {
            auto kk = base;
            kk[K::feed] = feed;
            kk[K::slew] = 0.5f;
            kk[K::envelopeTo] = env;
            const auto o = runPedal (id, kk, 1.5, [] (int) { return 0.0f; });
            int crossings = 0;
            for (int i = 24001; i < 72000; ++i)
                crossings += o.getSample (0, i - 1) < 0.0f && o.getSample (0, i) >= 0.0f;
            hz = (float) crossings;
            return db (rmsOf (o, 0, 24000, 72000));
        };
        float f0 = 0, f1 = 0, unused = 0;
        const auto quiet = silentRms (0.3f, 1.0f, unused), osc = silentRms (0.7f, 1.0f, f0), gated = silentRms (0.7f, 0.0f, f1);
        std::cout << "        no input (dB): Feed 3 " << num (quiet) << ", Feed 7 " << num (osc) << " at " << num (f0, 0) << " Hz (Slew set to "
                  << num (pe::twentymore::Model::slewHz (0.5), 0) << " Hz); Feed 7 with E on F " << num (gated) << "\n";
        check (quiet < -70.0 && osc > -40.0, "20% More: Feed takes the slew limiter into oscillation");
        check (std::abs (f0 / pe::twentymore::Model::slewHz (0.5) - 1.0) < 0.15, "20% More: it oscillates at the Slew frequency");
        check (gated < osc - 30.0, "20% More: E on F stops the oscillation while nothing is playing");
        // octaves
        auto share = [&] (pe::KnobValues kk, double hz)
        {
            kk[K::feed] = 0.0f;
            kk[K::slew] = 0.9f;
            const auto o = runPedal (id, kk, 1.0, [&] (int i) { return 0.05f * (float) std::sin (twoPi * 220.0 * i / 48000.0); });
            return db (toneMagnitude (o, 0, hz, 24000, 48000) / std::sqrt (2.0) / rmsOf (o, 0, 24000, 48000));
        };
        auto sub = base;
        sub[K::blend] = 1.0f;
        const auto none = share (sub, 110.0);
        sub[K::octaveDown] = 1.0f;
        const auto one = share (sub, 110.0);
        sub[K::octaveDown] = 0.0f;
        const auto two = share (sub, 55.0);
        check (none < -40.0 && one > -8.0 && two > -10.0, "20% More: D adds one (" + num (one) + " dB) or two (" + num (two) + " dB) octaves down");
        auto up = base;
        const auto before = share (up, 440.0) - share (up, 220.0);
        up[K::octaveUp] = 1.0f;
        const auto after = share (up, 440.0) - share (up, 220.0);
        check (after > 10.0 && before < -6.0, "20% More: U is an octave up (" + num (before) + " -> " + num (after) + " dB, 2nd harmonic re 1st)");
    }

    // ---- Randy's Revenge ----
    {
        using K = pe::randysrevenge::Model::Knob;
        const juce::String id = "fairfieldrandysrevenge";
        check (std::abs (pe::randysrevenge::Model::oscillatorHz (0.0, true) - 0.5) < 1e-6 && std::abs (pe::randysrevenge::Model::oscillatorHz (1.0, true) - 45.0) < 1e-6
                   && std::abs (pe::randysrevenge::Model::oscillatorHz (0.0, false) - 18.0) < 1e-6 && std::abs (pe::randysrevenge::Model::oscillatorHz (1.0, false) - 2400.0) < 1e-3,
               "Randy's Revenge: LO 0.5-45 Hz, HI 18-2400 Hz");
        auto k = defaultsFor (id);
        k[K::mix] = 1.0f;
        k[K::lpf] = 1.0f;
        const auto fc = pe::randysrevenge::Model::oscillatorHz (0.5, false);
        auto level = [&] (const pe::KnobValues& kk, double hz)
        {
            const auto o = runPedal (id, kk, 3.0, [&] (int i) { return 0.05f * (float) std::sin (twoPi * 1000.0 * i / 48000.0); });
            return db (toneMagnitude (o, 0, hz, 48000, 144000) / 0.05);
        };
        const auto sum = level (k, 1000.0 + fc), difference = level (k, 1000.0 - fc), original = level (k, 1000.0);
        check (std::abs (sum + 6.0) < 1.0 && std::abs (difference + 6.0) < 1.0 && original < -35.0 && original > -50.0,
               "Randy's Revenge: sum " + num (sum) + " and difference " + num (difference) + " dB, the input bleeds at " + num (original) + " dB");
        const auto sineThird = level (k, 1000.0 + 3.0 * fc);
        k[K::wave] = 0.0f;
        const auto squareThird = level (k, 1000.0 + 3.0 * fc);
        check (sineThird < -60.0 && std::abs (squareThird + 13.5) < 2.0, "Randy's Revenge: SQ adds the odd harmonics' sidebands (" + num (sineThird) + " -> " + num (squareThird) + " dB)");
        k[K::wave] = 1.0f;
        k[K::lpf] = 0.3f;
        auto dry = k;
        dry[K::mix] = 0.0f;
        check (level (k, 1000.0 + fc) < sum - 10.0 && std::abs (level (dry, 1000.0)) < 1.0, "Randy's Revenge: LPF darkens only the wet signal; Volume at noon is unity");
        // the filter's slope: 2 kHz and 4 kHz input against a slow carrier, with the corner far below
        auto slow = defaultsFor (id);
        slow[K::mix] = 1.0f;
        slow[K::lpf] = 0.2f;
        auto at = [&] (double hz)
        {
            const auto o = runPedal (id, slow, 1.0, [&] (int i) { return 0.2f * (float) std::sin (twoPi * hz * i / 48000.0); });
            return db (rmsOf (o, 0, 24000, 48000));
        };
        const auto slope = at (2000.0) - at (4000.0);
        check (slope > 10.0 && slope < 14.0, "Randy's Revenge: the filter is second order (" + num (slope) + " dB/oct)");
    }
}
