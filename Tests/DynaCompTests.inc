// MXR Dyna Comp tests. Included by EngineTests.cpp (uses its helpers, and DODTests.inc's level check).

static void dynaCompTests()
{
    std::cout << "MXR Dyna Comp\n";
    using namespace pe::mxrdyna;
    const juce::String id = "mxrdynacomp", nm = "Dyna Comp: ";
    const auto base = defaultsFor (id);
    auto str = [] (double v, int places = 1) { return juce::String (v, places); };
    auto with = [&] (float out, float sens) { auto k = base; k[output] = out; k[sensitivity] = sens; return k; };

    dodDefaultLevel (id, base, "Dyna Comp");
    check (sineGainDb (id, with (0.0f, 0.5f), 440.0, 0.05f) < -45.0f, nm + "Output 0 is silent");

    { // resting state: the splitter near 2.3 V, C16 charged up, and the gain current Sensitivity allows
        for (const float s : { 0.0f, 0.5f, 1.0f })
        {
            Model m; m.prepare (192000.0);
            m.setControls (with (1.0f, s)); m.reset();
            for (int i = 0; i < 1000; ++i) m.process (0.0);
            const auto expected = 7.7 / (27e3 + 470e3 * pe::cs::audioTaper (1.0 - s)) * 1e6;
            check (std::abs (m.gainPinCurrent() * 1e6 / expected - 1.0) < 0.1 && std::abs (m.splitter() - 2.35) < 0.15 && m.envelope() > 8.0,
                   nm + "at rest, Sensitivity " + str (10.0 * s) + ": " + str (m.gainPinCurrent() * 1e6) + " uA (" + str (expected) + " on paper), splitter "
                       + str (m.splitter(), 2) + " V, C16 " + str (m.envelope(), 2) + " V");
        }
    }
    float quietest = 0.0f;
    { // small-signal gain on paper: 150k * I / 2VT * 2/17 * the output divider
        auto gain = [&] (float s) { return sineGainDb (id, with (1.0f, s), 440.0, 0.0002f); };
        const auto lo = gain (0.0f), mid = gain (0.5f), hi = gain (1.0f);
        quietest = hi;
        check (std::abs (hi - 37.5f) < 2.5f && std::abs (lo - 12.0f) < 2.5f && mid > lo + 6.0f && mid < hi - 3.0f,
               nm + "quiet notes come up " + str (lo) + " / " + str (mid) + " / " + str (hi) + " dB as Sensitivity turns");
    }
    { // the manual: 36 dB maximum compression, up to -5 dBV in, about -12 dBV out
        juce::String line = "        in dBV -> out dBV, Sensitivity 10:";
        std::vector<float> outs;
        const auto k = with (1.0f, 1.0f);
        for (float in = -65.0f; in <= -4.9f; in += 10.0f)
        {
            const auto amp = juce::Decibels::decibelsToGain (in) * std::sqrt (2.0f);
            const auto o = runPedal (id, k, 3.0, [amp] (int i) { return amp * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * i / 48000.0); });
            outs.push_back (juce::Decibels::gainToDecibels (rmsOf (o, 0, 96000, 144000)));
            line << "  " << str (in, 0) << " -> " << str (outs.back());
        }
        std::cout << line << "\n";
        const auto held = quietest - (outs.back() + 5.0f);
        check (held > 30.0f && held < 48.0f, nm + "holds a -5 dBV note down by " + str (held) + " dB (manual: 36 dB maximum compression)");
        check (std::abs (outs.back() - outs[2]) < 5.0f, nm + "nearly level over 40 dB of input (" + str (outs.back() - outs[2]) + " dB)");
        check (outs.back() > -16.0f && outs.back() < -5.0f, nm + "comes out at " + str (outs.back()) + " dBV (manual: -12 dBV maximum)");
        const auto soft = with (1.0f, 0.0f);
        const auto off = sineGainDb (id, soft, 440.0, 0.01f) - sineGainDb (id, soft, 440.0, 0.05f);
        check (off < 1.5f, nm + "Sensitivity 0 leaves soft notes alone (" + str (off) + " dB)");
    }
    { // attack and release, on a 1 kHz note jumping up 20 dB for a second and back
        Model m; m.prepare (96000.0);
        m.setControls (with (1.0f, 1.0f)); m.reset();
        std::vector<double> gainDb;
        for (int i = 0; i < 480000; ++i)
        {
            const auto amp = i >= 192000 && i < 288000 ? 0.2 : 0.02;
            m.process (amp * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * i / 96000.0));
            gainDb.push_back (juce::Decibels::gainToDecibels (m.gainPinCurrent() * 1e6, -200.0));
        }
        const auto before = gainDb[191000], during = gainDb[287000];
        int caught = -1, back = -1;
        for (int i = 192000; i < 288000 && caught < 0; ++i) if (std::abs (gainDb[(size_t) i] - during) < 1.0) caught = i - 192000;
        for (int i = 288000; i < 480000 && back < 0; ++i) if (gainDb[(size_t) i] > before - 1.0) back = i - 288000;
        double deepest = 200.0;
        for (int i = 192000; i < 288000; ++i) deepest = std::min (deepest, gainDb[(size_t) i]);
        check (deepest > during - 3.0, nm + "a hard note doesn't mute it on the way (" + str (during - deepest) + " dB too far at most)");
        check (before - during > 12.0, nm + "a 20 dB jump turns it down " + str (before - during) + " dB");
        check (caught > 96 && caught < 96 * 10 && back > 96 * 300 && back < 96 * 1500,
               nm + "attack " + str (caught / 96.0) + " ms, release " + str (back / 96.0, 0) + " ms, both to within 1 dB (manual: 5 ms, 1 s)");
        check (m.failures() == 0, nm + "solver converges");
    }
    { // tone: C10's treble lift and C11's cut cancel, C1 and C15 trim the lowest bass
        auto k = with (1.0f, 0.5f);
        auto at = [&] (double hz) { return sineGainDb (id, k, hz, 0.0005f); };
        const auto mid = at (440.0), low = at (82.0) - mid, high = at (5000.0) - mid;
        check (low < 0.0f && low > -4.0f && std::abs (high) < 3.0f, nm + "even tone: " + str (low) + " dB at 82 Hz, " + str (high) + " dB at 5 kHz");
        printResponse ("Dyna Comp, defaults", id, base);
    }
    { // sustain: a plucked note dies away far less
        auto note = [] (int i) { return 0.2f * std::exp (-(float) i / 24000.0f) * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / 48000.0); };
        auto fall = [&] (float s) { const auto o = runPedal (id, with (0.6f, s), 2.0, note); return juce::Decibels::gainToDecibels (rmsOf (o, 0, 14400, 19200) / rmsOf (o, 0, 72000, 76800)); };
        const auto a = fall (0.0f), b = fall (1.0f);
        check (b < 3.0f && a > b + 4.0f, nm + "sustain: over 1.2 s a note falls " + str (a) + " dB with Sensitivity down, " + str (b) + " dB with it up (20.8 dry)");
    }
    {
        Model m; m.prepare (192000.0);
        m.setControls (with (1.0f, 1.0f)); m.reset();
        double top = 0.0;
        for (int i = 0; i < 192000; ++i)
            top = std::max (top, std::abs (m.process (4.0 * pluck (i / 4))));
        const auto silent = runPedal (id, with (1.0f, 1.0f), 1.0, [] (int) { return 0.0f; });
        check (std::isfinite (top) && top < 6.0 && m.failures() == 0, nm + "a very hot pluck stays within 9 V (" + str (top, 2) + " V), solver converges");
        check (silent.getMagnitude (0, silent.getNumSamples()) < 1e-3f, nm + "quiet with no input");
    }
}
