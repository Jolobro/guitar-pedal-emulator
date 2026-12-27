// DOD tests: Overdrive Preamp 250, Envelope Filter 440, Gonkulator. Included by EngineTests.cpp (uses its helpers).

static float dodDefaultLevel (const juce::String& id, const pe::KnobValues& k, const juce::String& name)
{
    static const auto dryRms = [] { juce::AudioBuffer<float> d (1, 96000); for (int i = 0; i < 96000; ++i) d.setSample (0, i, pluck (i)); return rmsOf (d, 0, 4800, 96000); }();
    const auto start = juce::Time::getMillisecondCounterHiRes();
    const auto o = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    const auto level = juce::Decibels::gainToDecibels (rmsOf (o, 0, 4800, o.getNumSamples()) / dryRms);
    check (allFiniteIn (o) && level > -8.0f && level < 12.0f, name + ": default level " + juce::String (level, 1) + " dB re dry");
    check (ms < 800.0, name + ": CPU, 2 s stereo took " + juce::String (ms, 0) + " ms");
    return level;
}

static void dod250Tests()
{
    std::cout << "DOD Overdrive Preamp 250\n";
    using namespace pe::dod250;
    const juce::String id = "dod250";
    auto text = [] (double v) { return juce::String (v, 1); };
    auto in = [&] (int which) { auto k = defaultsFor (id); k[version] = which == yellow ? 1.0f : 0.0f; return k; };
    std::vector<juce::AudioBuffer<float>> plucks;
    for (const int v : { yellow, gray })
    {
        const auto nm = juce::String ("DOD 250 ") + (v == yellow ? "yellow" : "gray");
        dodDefaultLevel (id, in (v), nm);
        plucks.push_back (runPedal (id, in (v), 1.0, [] (int i) { return pluck (i); }));
        auto k = in (v);
        k[level] = 0.0f;
        check (sineGainDb (id, k, 440.0, 0.05f) < -45.0f, nm + ": Level 0 is silent");

        // 1 kHz small-signal gain: 1 + 1M / (R6 + pot), less R9 into the 100k Level (-0.8 dB), the 1M load and,
        // on the gray one, C3 and C7; at the top the 741's bandwidth takes a little more
        k = in (v);
        k[level] = 1.0f;
        auto gainAt = [&] (float g) { k[gain] = g; return sineGainDb (id, k, 1000.0, 0.0001f); };
        const auto lo = gainAt (0.0f), mid = gainAt (0.5f), hi = gainAt (1.0f);
        const auto r6 = v == yellow ? 4.7e3 : 47e3;
        const auto expectLo = juce::Decibels::gainToDecibels (1.0 + 1e6 / (r6 + 500e3)) - 1.0;
        const auto expectHi = juce::Decibels::gainToDecibels (1.0 + 1e6 / std::hypot (r6, 1.0 / (2.0 * juce::MathConstants<double>::pi * 1000.0 * 47e-9))) - 1.0;
        check (std::abs (lo - expectLo) < 1.5 && std::abs (hi - expectHi) < 2.0 && mid > lo + 3.0f && mid < hi - 3.0f,
               nm + ": Gain gives " + text (lo) + ", " + text (mid) + ", " + text (hi) + " dB at 1 kHz (" + text (expectLo) + " to " + text (expectHi) + " on paper)");
        printResponse (nm + ", defaults", id, in (v));

        // silicon diodes, and everything up converges and stays quiet with no input
        Model m; m.prepare (192000.0);
        k = in (v); k[gain] = k[level] = 1.0f;
        m.setControls (k); m.reset();
        double top = 0.0;
        for (int i = 0; i < 96000; ++i)
        {
            m.process (4.0 * pluck (i / 4));
            top = std::max (top, std::abs (m.clipNode()));
        }
        check (top > 0.5 && top < 0.75 && m.circuit (v).statFailures == 0, nm + ": diodes clip at " + juce::String (top, 2) + " V, solver converges");
        const auto silent = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
        check (rmsOf (silent, 0, 0, silent.getNumSamples()) < 1e-3f, nm + ": quiet with no input, everything up");
    }
    check (relativeDifference (plucks[0], plucks[1]) > 0.01, "DOD 250: yellow and gray sound different");
    auto bright = [&] (int v) { auto k = in (v); k[gain] = 1.0f; return highShareDb (id, k, 0.1f, 2500.0); };
    const auto y = bright (yellow), g = bright (gray);
    check (y > g + 2.0f, "DOD 250: the yellow one is brighter (" + text (y) + " vs " + text (g) + " dB above 2.5 kHz)");
}

static void dod440Tests()
{
    std::cout << "DOD Envelope Filter 440\n";
    using namespace pe::dod440;
    const juce::String id = "dod440";
    auto text = [] (double v) { return juce::String (juce::roundToInt (v)); };
    dodDefaultLevel (id, defaultsFor (id), "DOD 440");
    printResponse ("DOD 440, at rest", id, defaultsFor (id));

    constexpr double fs = 96000.0;
    struct Sweep { double rest = 0, top = 0, later = 0; long long failed = 0; };
    auto sweep = [&] (const pe::KnobValues& k, double amount)
    {
        Model m; m.prepare (fs); m.setControls (k); m.reset();
        Sweep s;
        for (int i = 0; i < (int) (0.2 * fs); ++i) m.process (0.0);
        s.rest = m.peakHz();
        for (int i = 0; i < (int) (2.5 * fs); ++i)
        {
            const auto t = i / fs; // one note that dies away
            m.process (amount * std::exp (-3.0 * t) * std::sin (2.0 * juce::MathConstants<double>::pi * 147.0 * t));
            s.top = std::max (s.top, m.peakHz());
        }
        s.later = m.peakHz();
        s.failed = m.filterCircuit().statFailures + m.envelopeCircuit().statFailures;
        return s;
    };
    const auto def = sweep (defaultsFor (id), 0.2);
    check (def.top > 8.0 * def.rest && def.top > 800.0 && def.top < 5000.0 && def.later < 1.5 * def.rest && def.failed == 0,
           "DOD 440: a note sweeps the peak from " + text (def.rest) + " up to " + text (def.top) + " Hz, back to " + text (def.later) + " Hz after 2.5 s");
    const auto soft = sweep (defaultsFor (id), 0.05);
    check (soft.top < 0.6 * def.top, "DOD 440: a soft note only reaches " + text (soft.top) + " Hz");

    auto with = [&] (int knob, float v) { auto k = defaultsFor (id); k[(size_t) knob] = v; return sweep (k, 0.2); };
    const auto dull = with (level, 0.0f), keen = with (level, 1.0f);
    check (keen.top > def.top && def.top > dull.top, "DOD 440: Level is the sensitivity (" + text (dull.top) + ", " + text (def.top) + ", " + text (keen.top) + " Hz)");
    const auto low = with (range, 0.0f), high = with (range, 1.0f);
    check (high.rest > 4.0 * low.rest && high.top > low.top, "DOD 440: Range moves the start from " + text (low.rest) + " to " + text (high.rest) + " Hz");
    const auto down = with (voice, 0.0f);
    check (std::abs (std::log2 (def.rest / down.rest) - 1.63) < 0.1 && down.top < 0.5 * def.top, "DOD 440: Voice down sweeps lower (" + text (down.rest) + " to " + text (down.top) + " Hz)");

    // the filter itself, held still: about 1 + R12 / (R11 + ~52k) at its peak against the flat part around it
    {
        auto k = defaultsFor (id);
        k[range] = 1.0f;
        const auto f0 = with (range, 1.0f).rest;
        const auto peak = sineGainDb (id, k, f0, 0.0005f), above = sineGainDb (id, k, 20.0 * f0, 0.0005f);
        check (peak - above > 12.0f && peak - above < 21.0f && std::abs (above + 2.7f) < 1.0f,
               "DOD 440: a " + juce::String (peak - above, 1) + " dB peak at " + text (f0) + " Hz over " + juce::String (above, 1) + " dB");
    }
    {
        auto k = defaultsFor (id);
        k[level] = k[range] = 1.0f;
        const auto hot = runPedal (id, k, 1.0, [] (int i) { return 4.0f * pluck (i); });
        const auto silent = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
        check (allFiniteIn (hot) && rmsOf (silent, 0, 0, silent.getNumSamples()) < 1e-3f, "DOD 440: finite when hit hard, quiet with no input");
    }
}

static void dodGonkulatorTests()
{
    std::cout << "DOD Gonkulator\n";
    using namespace pe::dodgonk;
    const juce::String id = "dodgonkulator";
    auto text = [] (double v) { return juce::String (v, 1); };
    dodDefaultLevel (id, defaultsFor (id), "Gonkulator");

    check (std::abs (carrierHz - 488.4) < 0.5 && std::abs (carrierAt (0.5) - carrierHz) < 0.01 && defaultsFor (id)[freq] == 0.5f,
           "Gonkulator: the carrier defaults to the FX13's " + text (carrierHz) + " Hz; Freq covers " + text (carrierAt (0.0)) + " to " + text (carrierAt (1.0)) + " Hz");

    // ring modulator only: a 1 kHz tone comes out as the sum and difference with the carrier, not as itself
    auto ringOnly = defaultsFor (id);
    ringOnly[dist] = 0.0f;
    ringOnly[ring] = ringOnly[output] = 1.0f;
    auto tones = [&] (const pe::KnobValues& k, float amp)
    {
        const auto o = runPedal (id, k, 1.0, [amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * i / 48000.0); });
        const auto c = carrierAt (k[freq]);
        auto db = [&] (double hz) { return juce::Decibels::gainToDecibels ((float) toneMagnitude (o, 0, hz, 9600, 48000) / amp, -200.0f); };
        return std::array<float, 4> { db (std::abs (1000.0 - c)), db (1000.0 + c), db (1000.0), db (c) };
    };
    const auto t = tones (ringOnly, 0.01f);
    check (t[0] > 8.0f && t[1] > 8.0f && t[2] < t[0] - 35.0f && t[3] < t[0] - 35.0f,
           "Gonkulator: 1 kHz in gives " + text (t[0]) + " dB (difference), " + text (t[1]) + " dB (sum), " + text (t[2]) + " dB (itself), " + text (t[3]) + " dB (carrier)");
    auto moved = ringOnly;
    moved[freq] = 0.75f;
    const auto u = tones (moved, 0.01f);
    check (u[0] > 8.0f && u[1] > 8.0f && u[2] < u[0] - 30.0f, "Gonkulator: Freq moves both tones with it (" + text (u[0]) + ", " + text (u[1]) + " dB)");

    // distortion only: 27 to 47 dB on paper at the op-amp, then less the pots' and the output stage's share
    auto distOnly = defaultsFor (id);
    distOnly[ring] = 0.0f;
    distOnly[dist] = distOnly[output] = 1.0f;
    auto at = [&] (float g) { distOnly[gain] = g; return sineGainDb (id, distOnly, 1000.0, 0.0001f); };
    const auto lo = at (0.0f), hi = at (1.0f);
    check (std::abs ((hi - lo) - 20.4f) < 1.5f, "Gonkulator: Gain adds " + text (hi - lo) + " dB (20.4 on paper: 110k / 10k over 470 ohm)");
    distOnly[gain] = 0.5f;
    const auto grit = runPedal (id, distOnly, 0.5, [] (int i) { return 0.2f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 220.0 * i / 48000.0); });
    const auto third = toneMagnitude (grit, 0, 660.0, 9600, 24000) / toneMagnitude (grit, 0, 220.0, 9600, 24000);
    check (third > 0.2 && third < 0.4, "Gonkulator: the distortion clips hard (third harmonic " + juce::String (third, 2) + ")");

    auto k = defaultsFor (id);
    k[dist] = k[ring] = 0.0f;
    check (sineGainDb (id, k, 440.0, 0.05f) < -45.0f, "Gonkulator: silent with both paths down");
    k = defaultsFor (id);
    k[gain] = k[dist] = k[ring] = k[output] = 1.0f;
    Model m; m.prepare (192000.0); m.setControls (k); m.reset();
    double clip = 0.0;
    for (int i = 0; i < 192000; ++i) { m.process (4.0 * pluck (i / 4)); clip = std::max (clip, std::abs (m.clipNode())); }
    long long failed = 0;
    for (const auto* c : m.circuits()) failed += (long long) c->statFailures;
    check (failed == 0 && clip > 0.5 && clip < 0.85, "Gonkulator: solver converges on a hot pluck, diodes clip at " + juce::String (clip, 2) + " V");
    const auto silent = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
    check (rmsOf (silent, 0, 0, silent.getNumSamples()) < 1e-3f, "Gonkulator: quiet with no input, everything up");
}
