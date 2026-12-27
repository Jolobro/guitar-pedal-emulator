// MXR Distortion tests. Included by EngineTests.cpp (uses its helpers).

static void mxrDistortionTests()
{
    std::cout << "MXR Distortion\n";
    using namespace pe::mxrdist;
    const juce::String id = "mxrdistortion";
    auto text = [] (double v) { return juce::String (v, 1); };
    auto in = [&] (int m) { auto k = defaultsFor (id); k[mode] = pe::rotaryValue (m, numModes); return k; };
    auto db = [&] (const pe::KnobValues& k, double f) { return sineGainDb (id, k, f, 0.0002f); };
    const auto dry = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    const auto dryRms = rmsOf (dry, 0, 4800, dry.getNumSamples());

    std::vector<juce::AudioBuffer<float>> plucks;
    for (int m = 0; m < numModes; ++m)
    {
        const auto nm = "MXR " + modeNames()[(size_t) m];
        const auto start = juce::Time::getMillisecondCounterHiRes();
        plucks.push_back (runPedal (id, in (m), 2.0, [] (int i) { return pluck (i); }));
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        const auto level = juce::Decibels::gainToDecibels (rmsOf (plucks.back(), 0, 4800, plucks.back().getNumSamples()) / dryRms);
        check (allFiniteIn (plucks.back()) && level > -10.0f && level < 14.0f, nm + ": default level " + text (level) + " dB re dry");
        check (ms < 800.0, nm + ": CPU, 2 s stereo took " + juce::String (ms, 0) + " ms");

        auto k = in (m);
        k[output] = 0.0f;
        check (sineGainDb (id, k, 440.0, 0.05f) < -45.0f, nm + ": Output 0 is silent");

        // tone: nothing on the Distortion +, brighter clockwise on the others
        k = in (m);
        auto tilt = [&] (float t) { k[tone] = t; return db (k, 3000.0) - db (k, 200.0); };
        const auto a = tilt (0.0f), b = tilt (0.5f), c = tilt (1.0f);
        check (m == distPlus ? std::abs (c - a) < 0.01f : b > a + 1.0f && c > b + 1.0f,
               nm + ": tone, 3 kHz re 200 Hz: " + text (a) + ", " + text (b) + ", " + text (c) + " dB");

        k = in (m);
        k[resonance] = 0.0f; const auto off = db (k, 50.0);
        k[resonance] = 1.0f; const auto on = db (k, 50.0);
        check (m == distII ? on - off > 10.0f : std::abs (on - off) < 0.01f, nm + ": Resonance adds " + text (on - off) + " dB at 50 Hz");

        printResponse (nm + ", defaults", id, in (m));

        // everything up: converges, stays quiet with no input
        k = in (m);
        k[output] = k[distortion] = k[tone] = k[resonance] = 1.0f;
        pe::MXRDistortion p; p.prepare (48000.0, 512, 1);
        juce::AudioBuffer<float> hot (1, 48000);
        for (int i = 0; i < hot.getNumSamples(); ++i) hot.setSample (0, i, 4.0f * pluck (i));
        for (int s = 0; s < hot.getNumSamples(); s += 512)
            p.process (juce::dsp::AudioBlock<float> (hot).getSubBlock ((size_t) s, (size_t) juce::jmin (512, hot.getNumSamples() - s)), k);
        long long failed = 0;
        for (auto* circuit : p.model (0).circuits (m)) failed += (long long) circuit->statFailures;
        check (failed == 0 && allFiniteIn (hot), nm + ": solver converges on a hot pluck, everything up");
        const auto silent = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
        check (rmsOf (silent, 0, 0, silent.getNumSamples()) < 1e-3f, nm + ": quiet with no input, everything up");
    }

    // small-signal gain against the parts (and Dunlop's own figures for the III)
    auto gain = [&] (int m, float dist) { auto k = in (m); k[output] = 1.0f; k[distortion] = dist; k[tone] = 1.0f; k[resonance] = 0.0f; return db (k, 1000.0); };
    {
        // on paper at 1 kHz: x2.9 to x174, less the 10k into the 50k pot (-1.6 dB)
        const auto lo = gain (distPlus, 0.0f), hi = gain (distPlus, 1.0f);
        check (lo > 6.0f && lo < 10.0f && hi > 40.0f && hi < 44.0f, "MXR Distortion +: Distortion gives " + text (lo) + " to " + text (hi) + " dB at 1 kHz");
        const auto l2 = gain (distII, 0.0f), h2 = gain (distII, 1.0f);
        check (h2 - l2 > 18.0f && h2 - l2 < 22.0f, "MXR Distortion II: Drive adds " + text (h2 - l2) + " dB (21 on paper)");
    }
    {
        // the manual's "Distortion Gain 22 dB to 50 dB, 1 kHz"
        auto atDiodes = [&] (float dist)
        {
            Model m; m.prepare (192000.0);
            auto k = in (distIII); k[distortion] = dist; k[tone] = 0.5f;
            m.setControls (k); m.reset();
            double re = 0.0, im = 0.0;
            constexpr double w = 2.0 * juce::MathConstants<double>::pi * 1000.0 / 192000.0;
            for (int i = 0; i < 192000; ++i)
            {
                m.process (1e-5 * std::sin (w * i));
                if (i >= 96000) { re += m.clipNode() * std::sin (w * i); im += m.clipNode() * std::cos (w * i); }
            }
            return juce::Decibels::gainToDecibels (std::hypot (re, im) / 48000.0 / 1e-5);
        };
        const auto lo = atDiodes (0.0f), hi = atDiodes (1.0f);
        check (std::abs ((hi - lo) - 28.0) < 2.0, "MXR Distortion III: gain at the diodes " + text (lo) + " to " + text (hi) + " dB, a range of " + text (hi - lo) + " (manual: 28)");
        auto k = in (distIII);
        auto at = [&] (float t) { k[tone] = t; return db (k, 3000.0); };
        const auto down = at (0.0f) - at (0.5f), up = at (1.0f) - at (0.5f);
        check (std::abs (up - 6.5f) < 2.5f && std::abs (down + 6.5f) < 2.5f, "MXR Distortion III: Tone at 3 kHz " + text (down) + " / +" + text (up) + " dB (manual: 6.5 each way)");
    }

    // how high each clipper lets the signal get: germanium well under silicon
    double peak[numModes] {};
    for (int m = 0; m < numModes; ++m)
    {
        Model model; model.prepare (192000.0);
        auto k = in (m); k[distortion] = 0.8f;
        model.setControls (k); model.reset();
        for (int i = 0; i < 96000; ++i)
        {
            model.process (0.2 * std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 192000.0));
            if (i > 48000) peak[m] = std::max (peak[m], std::abs (model.clipNode()));
        }
    }
    check (peak[distPlus] > 0.18 && peak[distPlus] < 0.4 && peak[distII] > 0.45 && peak[distII] < 0.8 && peak[distIII] > 0.45 && peak[distIII] < 0.8,
           "MXR: diodes clip at " + juce::String (peak[0], 2) + " (germanium), " + juce::String (peak[1], 2) + " and " + juce::String (peak[2], 2) + " V (silicon)");

    for (int a = 0; a < numModes; ++a)
        for (int b = a + 1; b < numModes; ++b)
            check (relativeDifference (plucks[(size_t) a], plucks[(size_t) b]) > 0.01, "MXR: " + modeNames()[(size_t) a] + " and " + modeNames()[(size_t) b] + " sound different");

    {
        auto p = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        p->prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> buf (2, 512);
        bool ok = true;
        for (int blk = 0; blk < 300; ++blk)
        {
            for (int i = 0; i < 512; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    buf.setSample (ch, i, 0.4f * (float) std::sin (0.05 * (blk * 512 + i)));
            p->process (juce::dsp::AudioBlock<float> (buf), in ((blk / 25) % numModes));
            ok &= allFiniteIn (buf);
        }
        check (ok, "MXR: switching modes while playing stays finite");
    }
}
