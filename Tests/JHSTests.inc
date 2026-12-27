// JHS PackRat and Bonsai tests. Included by EngineTests.cpp (uses its helpers).

/** Checks shared by the two nine-mode pedals. Control order: volume, tone, gain, mode. */
static std::vector<juce::AudioBuffer<float>> jhsNineWayTests (const juce::String& id, const juce::String& pedal,
                                                              const std::array<juce::String, 9>& names, const std::array<int, 9>& toneDirection)
{
    auto inMode = [&] (int m) { auto k = defaultsFor (id); k[3] = pe::rotaryValue (m, 9); return k; };
    const auto dry = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    const auto dryRms = rmsOf (dry, 0, 4800, dry.getNumSamples());
    std::vector<juce::AudioBuffer<float>> plucks;
    for (int m = 0; m < 9; ++m)
    {
        const auto nm = pedal + " " + names[(size_t) m];
        auto k = inMode (m);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto o = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        plucks.push_back (o);
        const auto db = juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, o.getNumSamples()) / dryRms);
        check (allFiniteIn (o) && db > -10.0f && db < 14.0f, nm + ": default level " + juce::String (db, 1) + " dB re dry");
        check (ms < 800.0, nm + ": CPU, 2 s stereo took " + juce::String (ms, 0) + " ms");

        auto kk = k;
        kk[2] = 0.0f; const auto lo = sineGainDb (id, kk, 440.0, 0.0002f);
        kk[2] = 1.0f; const auto hi = sineGainDb (id, kk, 440.0, 0.0002f);
        check (hi - lo > 6.0f, nm + ": gain knob adds gain (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB)");

        kk = k;
        kk[1] = 0.0f; const auto left = highShareDb (id, kk, 0.1f, 2000.0);
        kk[1] = 1.0f; const auto right = highShareDb (id, kk, 0.1f, 2000.0);
        const auto d = right - left;
        const auto want = toneDirection[(size_t) m];
        check (want == 0 ? std::abs (d) < 0.1f : d * (float) want > 1.5f,
               nm + ": tone " + (want == 0 ? "does nothing" : want > 0 ? "brighter clockwise" : "darker clockwise") + " (" + juce::String (d, 1) + " dB)");

        juce::String line = "        " + nm + " response at noon (dB re 1 kHz):";
        const auto ref = sineGainDb (id, k, 1000.0, 0.0002f);
        for (double hz : { 80.0, 150.0, 300.0, 600.0, 2000.0, 4000.0, 8000.0 })
            line << "  " << juce::String ((int) hz) << ": " << juce::String (sineGainDb (id, k, hz, 0.0002f) - ref, 1);
        std::cout << line << "  (1 kHz " << juce::String (ref, 1) << " dB)\n";

        kk = k; kk[2] = 1.0f; kk[0] = 1.0f;
        const auto silent = runPedal (id, kk, 0.5, [] (int) { return 0.0f; });
        const auto idle = rmsOf (silent, 0, 0, silent.getNumSamples());
        check (idle < 1e-3f, nm + ": quiet with no input, everything up (" + juce::String (juce::Decibels::gainToDecibels (idle, -200.0f), 1) + " dBFS)");
    }
    // turning the selector while playing
    {
        auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        p->prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> buf (2, 512);
        bool ok = true;
        for (int blk = 0; blk < 450; ++blk)
        {
            for (int i = 0; i < 512; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    buf.setSample (ch, i, 0.4f * (float) std::sin (0.05 * (blk * 512 + i)));
            p->process (juce::dsp::AudioBlock<float> (buf), inMode ((blk / 25) % 9));
            ok &= allFiniteIn (buf);
        }
        check (ok, pedal + ": switching modes while playing stays finite");
    }
    return plucks;
}

/** Energy of a - b over the energy of a + that of b. */
static double relativeDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    double d = 0.0, e = 0.0;
    for (int i = 4800; i < a.getNumSamples(); ++i)
    {
        const double x = a.getSample (0, i), y = b.getSample (0, i);
        d += (x - y) * (x - y); e += x * x + y * y;
    }
    return d / std::max (1e-30, e);
}

/** Worst solver statistics of every mode on a hot, full-gain pluck. */
template <typename PedalClass, typename GetCircuits>
static void nineWayConvergence (const juce::String& id, const juce::String& pedal, const std::array<juce::String, 9>& names, GetCircuits&& get)
{
    for (int m = 0; m < 9; ++m)
    {
        PedalClass p; p.prepare (48000.0, 512, 1);
        auto k = defaultsFor (id);
        k[0] = k[2] = 1.0f;
        k[3] = pe::rotaryValue (m, 9);
        juce::AudioBuffer<float> b (1, 48000);
        for (int i = 0; i < b.getNumSamples(); ++i) b.setSample (0, i, 4.0f * pluck (i));
        for (int s = 0; s < b.getNumSamples(); s += 512)
            p.process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (512, b.getNumSamples() - s)), k);
        const auto [first, second] = get (p, m);
        check (first->statFailures == 0 && second->statFailures == 0 && allFiniteIn (b),
               pedal + " " + names[(size_t) m] + ": solver converges on a hot pluck, everything up (" + juce::String (first->statFallbacks + second->statFallbacks)
               + " fallbacks, " + juce::String ((double) first->statIterations / (double) std::max (1LL, first->statSolves), 2) + " iterations/sample)");
    }
}

static void packRatTests()
{
    std::cout << "JHS PackRat\n";
    namespace pr = pe::packrat;
    const juce::String id = "jhspackrat";
    // bonedo's test of the real pedal: modes 1, 4, 7 and 8 are brightest clockwise
    const auto plucks = jhsNineWayTests (id, "PackRat", pr::modeNames(), { 1, -1, -1, 1, -1, -1, 1, 1, -1 });
    nineWayConvergence<pe::JHSPackRat> (id, "PackRat", pr::modeNames(), [] (const pe::JHSPackRat& p, int m)
                                        { return std::pair { &p.model (0).gainCircuit (m), &p.model (0).outCircuit (m) }; });
    double least = 1e9;
    juce::String pair;
    for (int a = 0; a < pr::numModes; ++a)
        for (int b = a + 1; b < pr::numModes; ++b)
            if (const auto d = relativeDifference (plucks[(size_t) a], plucks[(size_t) b]); d < least)
            {
                least = d;
                pair = pr::modeNames()[(size_t) a] + " / " + pr::modeNames()[(size_t) b];
            }
    check (least > 0.0005, "PackRat: no two modes are the same (closest: " + pair + ", relative difference " + juce::String (least, 4) + ")");

    // how loud each clipper lets a hard-driven note get: germanium < silicon < LED < bare op-amp
    auto level = [&] (int m)
    {
        auto k = defaultsFor (id);
        k[0] = 1.0f; k[2] = 0.8f; k[3] = pe::rotaryValue (m, 9);
        const auto o = runPedal (id, k, 0.6, [] (int i) { return 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
        return rmsOf (o, 0, 14400, 28800);
    };
    const auto ge = level (pr::dirty), si = level (pr::whiteFace), led = level (pr::turbo), rails = level (pr::la);
    check (ge < si && si < led && led < rails, "PackRat: clipping levels order Dirty " + juce::String (ge, 2) + " < White Face " + juce::String (si, 2)
                                                   + " < Turbo " + juce::String (led, 2) + " < LA " + juce::String (rails, 2) + " V rms");
}

static void bonsaiTests()
{
    std::cout << "JHS Bonsai\n";
    namespace bs = pe::bonsai;
    const juce::String id = "jhsbonsai";
    const auto plucks = jhsNineWayTests (id, "Bonsai", bs::modeNames(), { 0, 1, 1, 1, 1, 1, 1, 1, 1 });
    nineWayConvergence<pe::JHSBonsai> (id, "Bonsai", bs::modeNames(), [] (const pe::JHSBonsai& p, int m)
                                       { return std::pair { &p.model (0).clipCircuit (m), &p.model (0).outCircuit (m) }; });
    // 808, TS9 and TS10 differ only in two output resistors and a 220R on paper, so they're left out
    double least = 1e9;
    juce::String pair;
    auto family = [] (int m) { return m == bs::ts9 || m == bs::ts10 ? (int) bs::ts808 : m; };
    for (int a = 0; a < bs::numModes; ++a)
        for (int b = a + 1; b < bs::numModes; ++b)
        {
            const auto d = relativeDifference (plucks[(size_t) a], plucks[(size_t) b]);
            if (family (a) == family (b))
                std::cout << "        " << bs::modeNames()[(size_t) a] << " vs " << bs::modeNames()[(size_t) b] << ": relative difference " << juce::String (d, 6) << "\n";
            else if (d < least)
            {
                least = d;
                pair = bs::modeNames()[(size_t) a] + " / " + bs::modeNames()[(size_t) b];
            }
        }
    check (least > 0.0005, "Bonsai: modes sound different, 808 / TS9 / TS10 aside (closest: " + pair + ", " + juce::String (least, 4) + ")");

    // the OD-1 inverts, the 808 doesn't (mid-band, small signal, low drive: compare the sign against the input)
    auto polarity = [&] (int m)
    {
        auto k = defaultsFor (id);
        k[2] = 0.0f; k[3] = pe::rotaryValue (m, 9);
        const auto o = runPedal (id, k, 0.4, [] (int i) { return 0.005f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 600.0 * i / 48000.0); });
        double s = 0.0;
        for (int i = 9600; i < 19200; ++i)
            s += o.getSample (0, i) * std::sin (2.0 * juce::MathConstants<double>::pi * 600.0 * i / 48000.0);
        return s;
    };
    check (polarity (bs::od1) < 0.0 && polarity (bs::ts808) > 0.0, "Bonsai: OD-1 inverts the signal, 808 doesn't");

    pe::JHSBonsai p; p.prepare (48000.0, 512, 1);
    const auto e = p.model (0).followerEmitter (bs::ts808);
    check (e > 2.5 && e < 4.2, "Bonsai: output follower sits at " + juce::String (e, 2) + " V");
}

static void cloverTests()
{
    std::cout << "JHS Clover\n";
    using M = pe::clover::Model;
    const juce::String id = "jhsclover";
    const auto base = defaultsFor (id);
    auto with = [&] (std::initializer_list<std::pair<int, float>> changes)
    {
        auto k = base;
        for (auto [i, v] : changes) k[(size_t) i] = v;
        return k;
    };
    auto db = [&] (const pe::KnobValues& k, double f) { return sineGainDb (id, k, f, 0.0005f); };
    auto text = [] (float v) { return juce::String (v, 1); };
    const float noMids = 0.5f, noEq = 1.0f;
    {
        M m; m.prepare (192000.0); m.setControls (base); m.reset(); m.process (0.0);
        check (std::abs (m.biasVolts() - 4.38) < 0.05 && std::abs (m.ic1aOut() - m.biasVolts()) < 0.05 && m.sourceVolts() > 3.0 && m.sourceVolts() < 6.0,
               "Clover: rests at VB " + juce::String (m.biasVolts(), 2) + ", IC1A " + juce::String (m.ic1aOut(), 2) + ", FET source " + juce::String (m.sourceVolts(), 2) + " V");
    }
    {
        const auto lo = db (with ({ { M::volume, 0.0f } }), 1000.0), hi = db (with ({ { M::volume, 1.0f } }), 1000.0);
        check (lo < -60.0f && hi > 23.0f && hi < 27.0f, "Clover: Volume goes from silence (" + text (lo) + " dB) to the FA-1's x20 (" + text (hi) + " dB)");
        std::cout << "        unity near Volume";
        for (float v : { 0.15f, 0.2f, 0.25f, 0.3f, 0.5f }) std::cout << "  " << v * 10.0f << ": " << text (db (with ({ { M::volume, v } }), 1000.0)) << " dB";
        std::cout << "\n";
    }
    const auto flat = with ({ { M::eq, noEq } });
    {
        float worst = 0.0f;
        const auto wild = with ({ { M::eq, noEq }, { M::bass, 1.0f }, { M::middle, 0.0f }, { M::treble, 1.0f } });
        for (double f : { 100.0, 1000.0, 5000.0 })
            worst = std::max ({ worst, std::abs (db (wild, f) - db (flat, f)), std::abs (db (base, f) - db (flat, f)) });
        check (worst < 0.1f && std::abs (db (flat, 100.0) - db (flat, 5000.0)) < 1.0f, "Clover: No EQ ignores the EQ knobs and is flat; so is Full EQ with them at noon (" + juce::String (worst, 2) + " dB)");
        const auto a = with ({ { M::eq, noMids }, { M::middle, 0.0f } }), b = with ({ { M::eq, noMids }, { M::middle, 1.0f } });
        check (std::abs (db (a, 1300.0) - db (b, 1300.0)) < 0.05f, "Clover: No Mids turns Middle off");
    }
    auto range = [&] (int knob, double f, float lo, float hi, const juce::String& name)
    {
        const auto ref = db (flat, f), up = db (with ({ { knob, 1.0f } }), f) - ref, down = db (with ({ { knob, 0.0f } }), f) - ref;
        check (up > lo && up < hi && down < -lo && down > -hi, "Clover: " + name + " at " + juce::String (f, 0) + " Hz: " + text (down) + " to +" + text (up) + " dB");
    };
    range (M::bass, 50.0, 12.0f, 16.0f, "Bass");
    range (M::middle, 1300.0, 14.5f, 15.5f, "Middle");
    range (M::treble, 10000.0, 14.0f, 18.0f, "Treble");
    {
        const auto cut = with ({ { M::eq, noEq }, { M::lowCut, 1.0f } });
        const auto at212 = db (cut, 212.0) - db (flat, 212.0), at1k = db (cut, 2000.0) - db (flat, 2000.0);
        check (at212 < -2.4f && at212 > -4.0f && at1k > -0.3f, "Clover: Low Cut takes " + text (-at212) + " dB off at 212 Hz (measured on a real one: 3)");
    }
    printResponse ("noon", id, base);
    printResponse ("Bass, Middle, Treble full", id, with ({ { M::bass, 1.0f }, { M::middle, 1.0f }, { M::treble, 1.0f } }));
    printResponse ("Low Cut", id, with ({ { M::lowCut, 1.0f } }));
    {
        M m; m.prepare (192000.0); m.setControls (with ({ { M::volume, 1.0f } })); m.reset();
        double lo = 1e9, hi = -1e9;
        for (int i = 0; i < 96000; ++i)
        {
            m.process (0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 192000.0));
            if (i > 48000) { lo = std::min (lo, m.ic1aOut()); hi = std::max (hi, m.ic1aOut()); }
        }
        check (std::abs (lo - M::loRail) < 0.15 && std::abs (hi - M::hiRail) < 0.15, "Clover: Volume up clips at the op-amp's rails (" + juce::String (lo, 2) + " to " + juce::String (hi, 2) + " V)");
    }
    hotPluck<pe::JHSClover> (id, "Clover", with ({ { M::volume, 1.0f }, { M::bass, 1.0f }, { M::middle, 1.0f }, { M::treble, 1.0f } }));
}
