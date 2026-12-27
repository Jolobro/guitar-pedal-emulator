// Fender Shields Blender tests. Included by EngineTests.cpp (uses its helpers).

static void shieldsBlenderTests()
{
    std::cout << "Fender Shields Blender\n";
    using K = pe::shields::Model::Knob;
    const juce::String id = "fendershieldsblender";
    static constexpr double twoPi = juce::MathConstants<double>::twoPi;
    auto dB = [] (double r) { return juce::Decibels::gainToDecibels ((float) r, -200.0f); };
    auto note = [] (double hz, float amp) { return [=] (int i) { return amp * (float) std::sin (twoPi * hz * i / 48000.0); }; };

    {
        pe::FenderShieldsBlender p; p.prepare (48000.0, 512, 1);
        juce::AudioBuffer<float> b (1, 64); b.clear();
        p.process (juce::dsp::AudioBlock<float> (b), defaultsFor (id));
        const auto op = p.model (0).operatingPoint();
        juce::String line = "        bias:";
        for (auto& [n, v] : op) line << "  " << n << " " << juce::String (v, 2) << " V";
        std::cout << line << "\n";
        check (op[1].second > 1.5 && op[1].second < 7.5 && op[2].second > op[3].second + 1.0 && op[6].second > 1.5 && op[6].second < 8.0,
               "Shields Blender: the transistors are biased to pass signal");
    }
    // Blend and Volume
    {
        auto k = defaultsFor (id);
        k[K::blend] = 0.0f;
        const auto dry = runPedal (id, k, 1.0, note (220.0, 0.05f));
        const auto f1 = toneMagnitude (dry, 0, 220.0, 24000, 48000), f2 = toneMagnitude (dry, 0, 440.0, 24000, 48000), f3 = toneMagnitude (dry, 0, 660.0, 24000, 48000);
        const auto dryGain = dB (f1 / 0.05);
        check (dryGain > -3.0f && dryGain < 9.0f && dB (std::hypot (f2, f3) / f1) < -25.0f,
               "Shields Blender: Blend at 1 is the clean guitar (" + juce::String (dryGain, 1) + " dB, harmonics " + juce::String (dB (std::hypot (f2, f3) / f1), 1) + " dB)");
        k = defaultsFor (id); k[K::blend] = 1.0f; k[K::volume] = 0.0f;
        const auto off = runPedal (id, k, 1.0, note (220.0, 0.05f));
        // what is left is dry guitar bleeding through the 100k Blend pot, as in the real circuit
        check (rmsOf (off, 0, 24000, 48000) < 0.01f && toneMagnitude (off, 0, 440.0, 24000, 48000) < 2e-4, "Shields Blender: Volume at 1 mutes the fuzz (" + juce::String (dB (rmsOf (off, 0, 24000, 48000)), 1) + " dBFS of dry left)");
        juce::String line = "        output on plucks by Volume (dB re input):";
        for (float v : { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
        {
            k = defaultsFor (id); k[K::volume] = v;
            const auto o = runPedal (id, k, 1.0, [] (int i) { return pluck (i); });
            juce::AudioBuffer<float> in (1, 48000);
            for (int i = 0; i < 48000; ++i) in.setSample (0, i, pluck (i));
            line << "  " << juce::String (dB (rmsOf (o, 0, 4800, 48000) / rmsOf (in, 0, 4800, 48000)), 1);
        }
        std::cout << line << "\n";
    }
    // Octave Up: the second harmonic takes over from the fundamental
    {
        auto ratio = [&] (float up, double hz, float sustain)
        {
            auto k = defaultsFor (id); k[K::octaveUp] = up; k[K::blend] = 1.0f; k[K::sustain] = sustain;
            const auto o = runPedal (id, k, 1.0, note (hz, 0.05f));
            return dB (toneMagnitude (o, 0, 2.0 * hz, 24000, 48000) / toneMagnitude (o, 0, hz, 24000, 48000));
        };
        for (float s : { 0.0f, 0.3f, 0.6f, 1.0f })
            std::cout << "        octave / note at Sustain " << s << ": up on " << juce::String (ratio (1.0f, 440.0, s), 1) << " dB, off " << juce::String (ratio (0.0f, 440.0, s), 1) << " dB\n";
        const auto on = ratio (1.0f, 440.0, 0.6f), off = ratio (0.0f, 440.0, 0.6f);
        check (on > 6.0f && off < on - 15.0f && off < 0.0f, "Shields Blender: Octave Up doubles the note (" + juce::String (on, 1) + " dB on, " + juce::String (off, 1) + " dB off)");
    }
    // Sustain, Tone, Expand
    {
        auto k = defaultsFor (id); k[K::blend] = 1.0f;
        auto level = [&] (float s, float amp) { k[K::sustain] = s; return rmsOf (runPedal (id, k, 0.6, note (220.0, amp)), 0, 14400, 28800); };
        const auto lo = dB (level (0.0f, 0.003f)), hi = dB (level (1.0f, 0.003f));
        check (hi - lo > 6.0f, "Shields Blender: Sustain brings up quiet notes (+" + juce::String (hi - lo, 1) + " dB)");
        auto bright = [&] (float t, float e) { auto q = defaultsFor (id); q[K::blend] = 1.0f; q[K::tone] = t; q[K::expand] = e; return highShareDb (id, q, 0.1f, 2000.0); };
        const auto dark = bright (0.0f, 0.0f), light = bright (1.0f, 0.0f);
        check (light > dark + 6.0f, "Shields Blender: Tone goes from dark to bright (" + juce::String (dark, 1) + " to " + juce::String (light, 1) + " dB above 2 kHz)");
        // the tone network itself, measured quietly between the clippers and Q5
        auto q = defaultsFor (id); q[K::blend] = 1.0f; q[K::octaveUp] = 0.0f;
        auto band = [&] (float t, float e, double from, double to) // level of a 110 Hz note's harmonics between two frequencies
        {
            auto s = defaultsFor (id); s[K::blend] = 1.0f; s[K::tone] = t; s[K::expand] = e; s[K::octaveUp] = 0.0f;
            const auto o = runPedal (id, s, 0.6, note (110.0, 0.1f));
            double sum = 0;
            for (double f = 110.0; f < to; f += 110.0)
                if (f >= from) { const auto m = toneMagnitude (o, 0, f, 14400, 28800); sum += m * m; }
            return dB (std::sqrt (sum));
        };
        const auto normal = rmsOf (runPedal (id, q, 1.0, [] (int i) { return pluck (i); }), 0, 4800, 48000);
        juce::String line = "        Expand, change in lows (<250) / mids (250-2k) / highs (2-8k), dB:";
        float mids = 100.0f, highs = 0.0f;
        for (float t : { 0.0f, 0.3f, 0.5f, 1.0f })
        {
            const auto l = band (t, 1.0f, 50, 250) - band (t, 0.0f, 50, 250), m = band (t, 1.0f, 250, 2000) - band (t, 0.0f, 250, 2000), h = band (t, 1.0f, 2000, 8000) - band (t, 0.0f, 2000, 8000);
            line << "  Tone " << juce::String (1.0f + 9.0f * t, 1) << ": " << juce::String (l, 1) << " / " << juce::String (m, 1) << " / " << juce::String (h, 1);
            mids = std::min (mids, m);
            if (t < 0.4f) highs = std::max (highs, h);
        }
        std::cout << line << "\n";
        q[K::expand] = 1.0f;
        const auto expanded = rmsOf (runPedal (id, q, 1.0, [] (int i) { return pluck (i); }), 0, 4800, 48000);
        check (dB (expanded / normal) > 1.5f && mids > 3.0f && highs > 3.0f, "Shields Blender: Expand is louder (+" + juce::String (dB (expanded / normal), 1) + " dB), with at least +" + juce::String (mids, 1) + " dB of mids and up to +" + juce::String (highs, 1) + " dB of highs");
    }
    // Octave stage: an octave down, no dry signal, both levels mute
    {
        auto k = defaultsFor (id); k[K::octaveStage] = 1.0f; k[K::fuzzLevel] = 0.0f;
        for (double hz : { 82.4, 196.0, 440.0, 880.0 })
        {
            const auto o = runPedal (id, k, 1.0, note (hz, 0.1f));
            const auto half = toneMagnitude (o, 0, 0.5 * hz, 24000, 48000), full = toneMagnitude (o, 0, hz, 24000, 48000);
            check (half > 4.0 * full && half > 0.02, "Shields Blender: sub-octave of " + juce::String (hz, 0) + " Hz (" + juce::String (dB (half / full), 1) + " dB over the note itself, " + juce::String (dB (half), 1) + " dBFS)");
        }
        k[K::octaveLevel] = 0.0f; k[K::volume] = 1.0f; k[K::blend] = 0.0f;
        check (rmsOf (runPedal (id, k, 1.0, note (220.0, 0.1f)), 0, 24000, 48000) < 1e-3f, "Shields Blender: with both octave-stage levels at 1 nothing is left (Volume and Blend don't act)");
        k = defaultsFor (id); k[K::octaveStage] = 1.0f;
        const auto both = runPedal (id, k, 1.0, [] (int i) { return pluck (i); });
        std::cout << "        octave stage, default levels, plucks: " << juce::String (dB (rmsOf (both, 0, 4800, 48000) / rmsOf (runPedal ("cleanboost", pe::KnobValues {}, 1.0, [] (int i) { return pluck (i); }), 0, 4800, 48000)), 1) << " dB re input\n";
        const auto tail = runPedal (id, k, 2.5, [] (int i) { return i < 24000 ? pluck (i) : 0.0f; });
        check (rmsOf (tail, 0, 96000, 120000) < 2e-3f, "Shields Blender: the octave stage falls silent after the note (" + juce::String (dB (rmsOf (tail, 0, 96000, 120000)), 1) + " dBFS)");
    }
    // Sag: read off the fuzz supply. Counts its turns downward (by 0.4 V or more) over a held note.
    {
        struct Dips { bool lamp = false; int count = 0, after = 0; double lowest = 9.0; juce::String when; };
        auto sag = [&] (float trigger, float amount, float amp, double decay)
        {
            pe::shields::Model m; m.prepare (192000.0);
            auto k = defaultsFor (id); k[K::sagStage] = 1.0f; k[K::sagTrigger] = trigger; k[K::sagLevel] = amount;
            m.setControls (k); m.reset();
            Dips d; bool low = false; double turn = 9.0;
            for (int i = 0; i < 4 * 192000; ++i)
            {
                const auto t = i / 192000.0;
                m.process (t < 0.1 ? 0.0 : amp * std::exp (-(t - 0.1) * decay) * std::sin (twoPi * 147.0 * t));
                const auto v = m.supplyVolts();
                d.lamp |= m.light (0) > 0.9;
                d.lowest = std::min (d.lowest, v);
                turn = low ? std::min (turn, v) : std::max (turn, v);
                if (! low && v < turn - 0.4) { turn = v; low = true; ++d.count; if (t > 0.6) ++d.after; if (d.count < 40) d.when << juce::String (t - 0.1, 2) << " "; }
                else if (low && v > turn + 0.4) { turn = v; low = false; }
            }
            return d;
        };
        const auto wild = sag (1.0f, 1.0f, 0.25f, 1.5), attack = sag (1.0f, 0.0f, 0.25f, 1.5), soft = sag (0.4f, 1.0f, 0.03f, 1.5), hard = sag (0.4f, 1.0f, 0.4f, 1.5);
        std::cout << "        Trigger 10 Sag 10, dips at: " << wild.when << "s\n        Trigger 10 Sag 1, dips at: " << attack.when << "s\n        Trigger 4.6 Sag 10, hard, dips at: " << hard.when << "s\n";
        check (wild.after > 6 && wild.lowest < 3.0, "Shields Blender: Sag and Trigger at 10 flutter through the note (" + juce::String (wild.count) + " dips, down to " + juce::String (wild.lowest, 1) + " V)");
        check (attack.count >= 1 && attack.after == 0 && attack.lowest > 6.0, "Shields Blender: Sag at 1 only touches the attack (" + juce::String (attack.count) + " dips, down to " + juce::String (attack.lowest, 1) + " V)");
        check (! soft.lamp && hard.lamp, "Shields Blender: the sag LED lights only when the sag is triggered");
        check (soft.count == 0 && hard.count > 0, "Shields Blender: with Trigger lower, only hard playing sags (" + juce::String (soft.count) + " soft, " + juce::String (hard.count) + " hard)");
        // and it is heard: the held note's loudness dips
        auto k = defaultsFor (id); k[K::blend] = 1.0f; k[K::sagStage] = 1.0f; k[K::sagTrigger] = k[K::sagLevel] = 1.0f;
        const auto o = runPedal (id, k, 2.0, note (147.0, 0.2f));
        float mn = 100.0f, mx = 0.0f, peak = 0.0f, thump = 0.0f; double lp = 0.0;
        for (int s = 24000; s + 960 < 96000; s += 480) { const auto r = rmsOf (o, 0, s, s + 960); mn = std::min (mn, r); mx = std::max (mx, r); }
        for (int i = 24000; i < 96000; ++i) { peak = std::max (peak, std::abs (o.getSample (0, i))); lp += 0.004 * (o.getSample (0, i) - lp); thump = std::max (thump, (float) std::abs (lp)); }
        check (dB (mx / mn) > 10.0f, "Shields Blender: sag ducks the sound by " + juce::String (dB (mx / mn), 1) + " dB");
        k[K::sagStage] = 0.0f;
        const auto plain = runPedal (id, k, 2.0, note (147.0, 0.2f));
        std::cout << "        sag on: peak " << juce::String (peak, 2) << ", below 30 Hz " << juce::String (thump, 2) << "; off: peak " << juce::String (plain.getMagnitude (0, 24000, 72000), 2) << "\n";
        check (peak < 3.0f * plain.getMagnitude (0, 24000, 72000), "Shields Blender: the sag doesn't thump louder than the fuzz (x" + juce::String (peak / plain.getMagnitude (0, 24000, 72000), 2) + ")");
    }
    // solver health, everything up, and flipping every switch while playing
    {
        pe::FenderShieldsBlender p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id);
        k[K::sustain] = k[K::tone] = k[K::sagTrigger] = k[K::sagLevel] = k[K::sagStage] = k[K::expand] = 1.0f;
        juce::AudioBuffer<float> b (1, 96000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
        juce::dsp::AudioBlock<float> blk (b);
        for (size_t s = 0; s < 96000; s += 512)
        {
            const auto n = (int) (s / 512);
            k[K::octaveUp] = n % 7 < 4 ? 1.0f : 0.0f;
            k[K::expand] = n % 11 < 5 ? 1.0f : 0.0f;
            k[K::octaveStage] = n % 13 < 6 ? 1.0f : 0.0f;
            p.process (blk.getSubBlock (s, std::min ((size_t) 512, (size_t) 96000 - s)), k);
        }
        const auto& c = p.model (0).circuit();
        check (c.statFailures == 0 && allFiniteIn (b), "Shields Blender: solver converges with everything up and the switches flipping (" + juce::String (c.statFallbacks) + " fallbacks, "
               + juce::String (c.statFailures) + " failures, " + juce::String ((double) c.statIterations / (double) std::max (1LL, c.statSolves), 2) + " iterations/sample)");
    }
}
