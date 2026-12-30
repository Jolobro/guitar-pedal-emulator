// Tech 21 Double Drive, SansAmp Bass Driver DI and SansAmp Classic, Hughes & Kettner Tubeman II and Rotosphere, against what their
// manuals and schematics say. Included by EngineTests.cpp (uses its helpers). Five independent parts.

namespace hkt21
{
/** The harmonics of a sine through a pedal, as fractions of its fundamental ([0] = second), and its level. */
struct Harmonics { std::array<double, 6> h {}; double fundamental = 0.0; double even() const { return std::hypot (h[0], h[2], h[4]); } double odd() const { return std::hypot (h[1], h[3], h[5]); } };
static Harmonics harmonics (const juce::String& id, const pe::KnobValues& k, double hz, float amp)
{
    const auto o = runPedal (id, k, 0.7, [hz, amp] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0); });
    Harmonics r;
    r.fundamental = toneMagnitude (o, 0, hz, 14400, 33600);
    for (int n = 0; n < 6; ++n)
        r.h[(size_t) n] = toneMagnitude (o, 0, hz * (n + 2), 14400, 33600) / juce::jmax (1e-12, r.fundamental);
    return r;
}
static juce::String pct (double v) { return juce::String (100.0 * v, 1) + "%"; }
static float defaultLevel (const juce::String& id, const pe::KnobValues& k)
{
    const auto dry = runPedal ("cleanboost", [] { pe::KnobValues z {}; z.fill (0.0f); return z; }(), 2.0, [] (int i) { return pluck (i); });
    const auto out = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
    return juce::Decibels::gainToDecibels (rmsOf (out, 0, 4800, out.getNumSamples()) / rmsOf (dry, 0, 0, dry.getNumSamples()));
}

static void doubleDrive()
{
    std::cout << "Tech 21 Double Drive\n";
    using K = pe::doubledrive::Model::Knob;
    const juce::String id = "tech21doubledrive";
    const auto base = defaultsFor (id);
    auto clean = base;
    clean[K::driveA] = clean[K::driveAB] = 0.0f; clean[K::tone] = 1.0f; clean[K::level] = 1.0f;
    const auto boost = sineGainDb (id, clean, 440.0, 0.05f);
    check (std::abs (boost - 10.0f) < 0.5f, "Double Drive: LEVEL has 10 dB in hand when clean (" + juce::String (boost, 1) + " dB)");
    const auto tilt = std::abs (sineGainDb (id, clean, 100.0, 0.05f) - sineGainDb (id, clean, 2000.0, 0.05f));
    check (tilt < 0.7f, "Double Drive: no tonal effect with both drives at minimum (" + juce::String (tilt, 2) + " dB)");
    const auto cleanly = harmonics (id, clean, 220.0, 0.25f);
    check (cleanly.even() + cleanly.odd() < 0.01, "Double Drive: clean at minimum (" + pct (cleanly.even() + cleanly.odd()) + ")");
    const auto hot = harmonics (id, clean, 220.0, 1.45f);
    check (hot.even() + hot.odd() > 0.005, "Double Drive: but a hot pickup gets a hint of distortion (" + pct (hot.even() + hot.odd()) + ")");

    auto a = clean, ab = clean;
    a[K::level] = ab[K::level] = 0.4f;
    a[K::driveA] = 0.75f; ab[K::driveAB] = 0.75f;
    const auto ha = harmonics (id, a, 220.0, 0.15f), hab = harmonics (id, ab, 220.0, 0.15f);
    std::cout << "        A: even " << pct (ha.even()) << " odd " << pct (ha.odd()) << ";  A/B: even " << pct (hab.even()) << " odd " << pct (hab.odd()) << "\n";
    check (ha.even() > 1.2 * ha.odd() && ha.even() > 0.1, "Double Drive: DRIVE A is rich in even harmonics");
    check (hab.odd() > 2.0 * hab.even() && hab.odd() > 0.1, "Double Drive: DRIVE A/B is rich in odd ones");
    const auto soft = harmonics (id, a, 220.0, 0.06f);
    check (ha.even() > 1.5 * soft.even(), "Double Drive: picking harder makes more of them (" + pct (soft.even()) + " -> " + pct (ha.even()) + ")");
    auto both = a; both[K::driveAB] = 0.75f;
    const auto g0 = sineGainDb (id, [&] { auto k = clean; k[K::level] = 0.4f; return k; }(), 1500.0, 0.0002f), g1 = sineGainDb (id, a, 1500.0, 0.0002f) - g0,
               g2 = sineGainDb (id, ab, 1500.0, 0.0002f) - g0, g12 = sineGainDb (id, both, 1500.0, 0.0002f) - g0;
    check (g1 > 6.0f && g2 > 6.0f && std::abs (g12 - g1 - g2) < 1.0f, "Double Drive: the two multiply (" + juce::String (g1, 1) + " and " + juce::String (g2, 1) + " dB make " + juce::String (g12, 1) + ")");
    for (auto [t, hz] : { std::pair { 0.0f, 1000.0 }, std::pair { 1.0f, 10000.0 } })
    {
        auto k = clean; k[K::tone] = t;
        const auto drop = sineGainDb (id, k, hz, 0.02f) - sineGainDb (id, k, 100.0, 0.02f);
        check (drop < 0.0f && drop > -4.0f, "Double Drive: TONE at " + juce::String (t, 0) + " cuts from " + juce::String (hz / 1000.0, 0) + " kHz (" + juce::String (drop, 1) + " dB there)");
    }
    std::cout << "        default level " << juce::String (defaultLevel (id, base), 1) << " dB\n";
    printResponse ("Default", id, base);
    auto all = base; all.fill (1.0f);
    hotPluck<pe::Tech21DoubleDrive> (id, "Double Drive, everything up", all);
}

static void bassDriver()
{
    std::cout << "Tech 21 SansAmp Bass Driver DI\n";
    using K = pe::bassdriver::Model::Knob;
    const juce::String id = "tech21bassdriver";
    const auto base = defaultsFor (id);
    auto dry = base; dry[K::blend] = 0.0f; dry[K::level] = 1.0f;
    // the manual: BASS and TREBLE cut or boost 12 dB from flat at noon, also with BLEND at minimum
    const auto flat = sineGainDb (id, dry, 750.0, 0.01f);
    printResponse ("Blend 0, Level full", id, dry);
    check (std::abs (sineGainDb (id, dry, 80.0, 0.01f) - flat) < 2.0f && std::abs (sineGainDb (id, dry, 6000.0, 0.01f) - flat) < 2.0f, "Bass Driver: flat to 2 dB with BLEND at minimum and the EQ at noon");
    check (flat > 0.0f && flat < 9.0f, "Bass Driver: around or slightly above unity there, LEVEL full up, as madbean found (" + juce::String (flat, 1) + " dB)");
    for (auto [knob, hz, name] : { std::tuple { (int) K::bass, 45.0, "BASS" }, std::tuple { (int) K::treble, 3000.0, "TREBLE" } })
    {
        auto k = dry;
        const auto mid = sineGainDb (id, k, hz, 0.005f);
        k[(size_t) knob] = 1.0f; const auto up = sineGainDb (id, k, hz, 0.005f) - mid;
        k[(size_t) knob] = 0.0f; const auto down = sineGainDb (id, k, hz, 0.005f) - mid;
        check (up > 9.0f && up < 16.0f && down < -9.0f && down > -16.0f, juce::String ("Bass Driver: ") + name + " cuts and boosts about 12 dB (" + juce::String (up, 1) + " / " + juce::String (down, 1) + " dB at " + juce::String (hz, 0) + " Hz)");
    }
    printResponse ("Default", id, base);
    const auto scoop = sineGainDb (id, base, 750.0, 0.0005f), low = sineGainDb (id, base, 80.0, 0.0005f), high = sineGainDb (id, base, 2500.0, 0.0005f), top = sineGainDb (id, base, 9000.0, 0.0005f);
    check (scoop < low - 15.0f && scoop < high - 12.0f && top < high - 15.0f, "Bass Driver: the SansAmp scoops the mids at 750 Hz and has a speaker's roll-off");
    auto k = base;
    k[K::drive] = 0.0f; const auto d0 = sineGainDb (id, k, 1000.0, 0.0002f);
    k[K::drive] = 1.0f; const auto d1 = sineGainDb (id, k, 1000.0, 0.0002f) - d0;
    check (d1 > 24.0f && d1 < 30.0f, "Bass Driver: DRIVE spans " + juce::String (d1, 1) + " dB (the schematic: 27.6)");
    k = base; k[K::output] = 1.0f;
    check (std::abs (sineGainDb (id, k, 440.0, 0.01f) - sineGainDb (id, base, 440.0, 0.01f) - 10.0f) < 0.1f, "Bass Driver: LINE is 10 dB louder");
    k = base; k[K::level] = 0.0f;
    check (sineGainDb (id, k, 440.0, 0.05f) < -80.0f, "Bass Driver: Level 0 is silent");
    std::cout << "        default level " << juce::String (defaultLevel (id, base), 1) << " dB\n";
    auto all = base; all.fill (1.0f);
    hotPluck<pe::Tech21BassDriver> (id, "Bass Driver, everything up", all);
}

static void tubeman()
{
    std::cout << "Hughes & Kettner Tubeman II\n";
    using K = pe::tubeman::Model::Knob;
    const juce::String id = "hktubeman";
    const auto base = defaultsFor (id);
    auto on = [&] (int ch) { auto k = base; k[K::channel] = pe::rotaryValue (ch, 3); return k; };
    float quiet[3] {}, thd[3] {};
    for (int ch = 0; ch < 3; ++ch)
    {
        pe::tubeman::Model m; m.prepare (192000.0); m.setControls (on (ch)); m.reset();
        std::cout << "        channel " << ch + 1 << ": plates " << juce::String (m.plate1Volts(), 0) << " / " << juce::String (m.plate2Volts(), 0) << " V, cathode " << juce::String (m.cathode1Volts(), 2)
                  << " V; default level " << juce::String (defaultLevel (id, on (ch)), 1) << " dB\n";
        if (ch == 0)
            check (m.plate1Volts() > 210.0 && m.plate1Volts() < 265.0 && m.cathode1Volts() > 2.0 && m.cathode1Volts() < 5.5 && m.plate2Volts() > 120.0 && m.plate2Volts() < 220.0,
                   "Tubeman: the first half of the tube is biased cold, the second normally");
        const auto h = harmonics (id, on (ch), 220.0, 0.15f);
        thd[ch] = (float) std::hypot (h.even(), h.odd());
        quiet[ch] = sineGainDb (id, on (ch), 1000.0, 0.0001f);
        printResponse ("Channel " + juce::String (ch + 1), id, on (ch));
    }
    check (thd[0] < 0.08f && thd[1] > 2.0f * thd[0] && thd[2] > 1.3f * thd[1], "Tubeman: clean, crunch, lead (" + pct (thd[0]) + ", " + pct (thd[1]) + ", " + pct (thd[2]) + " distortion)");
    check (quiet[1] > quiet[0] + 6.0f && quiet[2] > quiet[1] + 10.0f, "Tubeman: each channel has more gain than the one before (" + juce::String (quiet[0], 0) + ", " + juce::String (quiet[1], 0) + ", " + juce::String (quiet[2], 0) + " dB)");
    for (int ch = 0; ch < 3; ++ch) // a control only works in its own channel
    {
        const int own[3][3] { { K::volume1, -1, -1 }, { K::gain2, K::volume2, -1 }, { K::gain3, K::voicing, K::volume3 } };
        bool good = true;
        for (int c = 0; c < 6; ++c)
        {
            const bool mine = c == own[ch][0] || c == own[ch][1] || c == own[ch][2];
            auto k = on (ch); k[(size_t) c] = 0.2f; const auto lo = sineGainDb (id, k, 700.0, 0.0001f);
            k[(size_t) c] = 0.8f; const auto change = std::abs (sineGainDb (id, k, 700.0, 0.0001f) - lo);
            good = good && (mine ? change > 0.5f : change < 0.01f);
        }
        check (good, "Tubeman: channel " + juce::String (ch + 1) + " answers to its own knobs only");
    }
    {
        // bonedo's review: with the three tone controls at 0 the response is that of the plain signal
        auto k = on (0); k[K::bass] = k[K::mid] = k[K::treble] = 0.0f;
        printResponse ("Channel 1, tone at 0", id, k);
        const auto spread = std::abs (sineGainDb (id, k, 200.0, 0.001f) - sineGainDb (id, k, 2000.0, 0.001f));
        check (spread < 5.0f, "Tubeman: near flat with the tone controls at 0 (" + juce::String (spread, 1) + " dB from 200 Hz to 2 kHz)");
    }
    auto tone = [&] (int knob, double hz) { auto k = on (0); k[(size_t) knob] = 1.0f; const auto hi = sineGainDb (id, k, hz, 0.001f); k[(size_t) knob] = 0.0f; return hi - sineGainDb (id, k, hz, 0.001f); };
    const auto lows = tone (K::bass, 90.0), mids = tone (K::mid, 500.0), highs = tone (K::treble, 4000.0);
    check (lows > 5.0f && mids > 4.0f && highs > 6.0f, "Tubeman: tone ranges: Bass " + juce::String (lows, 1) + ", Mid " + juce::String (mids, 1) + ", Treble " + juce::String (highs, 1) + " dB");
    auto box = on (0); box[K::output] = 1.0f;
    printResponse ("Channel 1, Red Box", id, box);
    auto relative = [&] (double hz) { return sineGainDb (id, box, hz, 0.001f) - sineGainDb (id, on (0), hz, 0.001f); };
    check (relative (12000.0) < relative (1000.0) - 6.0f && relative (2800.0) > relative (1200.0), "Tubeman: the Red Box lifts 3 kHz and rolls off above it like a speaker ("
           + juce::String (relative (2800.0) - relative (1200.0), 1) + " dB at 3 kHz, " + juce::String (relative (12000.0) - relative (1000.0), 1) + " dB at 12 kHz)");
    std::cout << "        Red Box default level " << juce::String (defaultLevel (id, box), 1) << " dB\n";
    for (int ch = 0; ch < 3; ++ch)
    {
        auto all = base; all.fill (1.0f); all[K::channel] = pe::rotaryValue (ch, 3);
        hotPluck<pe::HKTubeman> (id, "Tubeman channel " + juce::String (ch + 1) + ", everything up", all);
    }
}

static void rotosphere()
{
    std::cout << "Hughes & Kettner Rotosphere\n";
    using P = pe::HKRotosphere;
    const juce::String id = "hkrotosphere";
    const auto base = defaultsFor (id);
    auto wait = [] (P& p, const pe::KnobValues& k, double seconds, std::function<void (double)> watch = {})
    {
        juce::AudioBuffer<float> b (2, 480);
        for (int i = 0; i < juce::roundToInt (seconds * 100.0); ++i)
        {
            b.clear();
            p.process (juce::dsp::AudioBlock<float> (b), k);
            if (watch) watch ((i + 1) * 0.01);
        }
    };
    P p; p.prepare (48000.0, 480, 2);
    auto slow = base, fast = base, stop = base;
    fast[P::slow] = 0.0f; stop[P::breaker] = 1.0f;
    wait (p, slow, 0.2);
    check (std::abs (60.0 * p.hornSpeed() - 48.0) < 1.0 && std::abs (60.0 * p.drumSpeed() - 40.0) < 1.0, "Rotosphere: Slow is 48 and 40 rpm");
    double hornAt = 0.0, drumAt = 0.0;
    wait (p, fast, 9.0, [&] (double t) { if (hornAt == 0.0 && p.hornSpeed() * 60.0 > 380.0) hornAt = t; if (drumAt == 0.0 && p.drumSpeed() * 60.0 > 325.0) drumAt = t; });
    check (std::abs (60.0 * p.hornSpeed() - 400.0) < 3.0 && std::abs (60.0 * p.drumSpeed() - 342.0) < 3.0, "Rotosphere: Fast is 400 and 342 rpm");
    check (hornAt > 0.6 && hornAt < 1.4 && drumAt > 3.5 && drumAt < 5.5, "Rotosphere: the horn takes " + juce::String (hornAt, 1) + " s to get there, the drum " + juce::String (drumAt, 1) + " s");
    wait (p, stop, 12.0);
    check (p.isParked(), "Rotosphere: the breaker stops both rotors facing the front");
    wait (p, slow, 3.0);
    check (std::abs (60.0 * p.hornSpeed() - 48.0) < 1.0, "Rotosphere: and they start again");

    // the swell of a steady note, from its level in 5 ms steps: how deep, and how fast
    auto swell = [&] (const pe::KnobValues& k, double hz, int ch)
    {
        const auto o = runPedal (id, k, 6.0, [hz] (int i) { return 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0); });
        std::vector<double> env;
        for (int i = 96000; i + 240 <= o.getNumSamples(); i += 240) env.push_back (rmsOf (o, ch, i, i + 240));
        const auto [lo, hi] = std::minmax_element (env.begin(), env.end());
        const auto mid = 0.5 * (*lo + *hi);
        int ups = 0; for (size_t i = 1; i < env.size(); ++i) ups += env[i - 1] < mid && env[i] >= mid ? 1 : 0;
        return std::pair { 20.0 * std::log10 (*hi / *lo), ups / (0.005 * (double) env.size()) };
    };
    const auto [hornL, hornRate] = swell (fast, 3000.0, 0);
    const auto [hornR, rateR] = swell (fast, 3000.0, 1);
    const auto [drumL, drumRate] = swell (fast, 200.0, 0);
    juce::ignoreUnused (rateR);
    std::cout << "        horn " << juce::String (hornL, 1) << " dB left, " << juce::String (hornR, 1) << " dB right at " << juce::String (hornRate, 2) << " Hz; drum " << juce::String (drumL, 1) << " dB at " << juce::String (drumRate, 2) << " Hz\n";
    check (std::abs (hornRate - 6.67) < 0.3 && std::abs (drumRate - 5.7) < 0.3, "Rotosphere: highs and lows swell at their own rotor's speed");
    check (hornL > hornR && hornL > drumL && drumL > 3.0, "Rotosphere: the left side has the stronger effect, the horn more than the drum");
    const auto [still, rate] = swell (stop, 3000.0, 0);
    juce::ignoreUnused (rate);
    check (still < 0.2, "Rotosphere: nothing moves with the breaker on");
    auto k = stop; k[P::balance] = 0.0f; const auto bassOnly = sineGainDb (id, k, 3000.0, 0.02f) - sineGainDb (id, k, 200.0, 0.02f);
    k[P::balance] = 1.0f; const auto hornOnly = sineGainDb (id, k, 3000.0, 0.02f) - sineGainDb (id, k, 200.0, 0.02f);
    check (bassOnly < -15.0f && hornOnly > 15.0f, "Rotosphere: Balance goes from the drum alone to the horn alone");
    k = stop; k[P::keyboard] = 1.0f;
    printResponse ("Stopped, guitar", id, stop);
    printResponse ("Stopped, keys", id, k);
    std::cout << "        distortion of a 220 Hz note against Drive:";
    for (float d : { 0.0f, 0.25f, 0.4f, 0.6f, 0.8f, 1.0f })
    {
        auto kk = stop; kk[P::drive] = d;
        const auto h = harmonics (id, kk, 220.0, 0.15f);
        std::cout << "  " << d << ": " << pct (std::hypot (h.even(), h.odd())) << " (" << juce::String (defaultLevel (id, kk), 1) << " dB)";
    }
    std::cout << "\n        default level " << juce::String (defaultLevel (id, base), 1) << " dB\n";
    auto all = base; all.fill (1.0f); all[P::breaker] = 0.0f;
    const auto loud = runPedal (id, all, 1.0, [] (int i) { return 4.0f * pluck (i); });
    check (allFiniteIn (loud), "Rotosphere: everything up, hot plucks: finite");
}

static void sansAmp()
{
    std::cout << "Tech 21 SansAmp Classic\n";
    using K = pe::sansamp::Model::Knob;
    const juce::String id = "tech21sansamp";
    const auto cobain = defaultsFor (id);
    auto plain = cobain; // everything off and halfway, straight in
    for (int s = K::midBoost1; s <= K::closeMiking; ++s) plain[(size_t) s] = 0.0f;
    plain[K::lowDrive] = 1.0f;
    plain[K::presence] = 0.3f; plain[K::amp] = 0.4f; plain[K::output] = 1.0f; plain[K::high] = 1.0f;
    auto gain = [&] (const pe::KnobValues& k, double hz) { return sineGainDb (id, k, hz, 0.00005f); };
    auto change = [&] (pe::KnobValues k, int knob, double hz) { k[(size_t) knob] = 0.0f; const auto was = gain (k, hz); k[(size_t) knob] = 1.0f; return gain (k, hz) - was; };
    auto text = [] (float v) { return juce::String (v, 1); };
    printResponse ("All switches off but Low Drive", id, plain);
    printResponse ("Kurt Cobain", id, cobain);

    // INPUT
    auto lead = plain, bass = plain; lead[K::input] = 1.0f; bass[K::input] = 0.0f;
    printResponse ("  Bass", id, bass);
    printResponse ("  Lead", id, lead);
    const auto low = gain (lead, 100.0) - gain (plain, 100.0), mid = gain (lead, 2000.0) - gain (plain, 2000.0);
    check (low < -8.0f && std::abs (mid) < 1.5f, "SansAmp: Lead brings mids and highs forward (" + text (low) + " dB at 100 Hz, " + text (mid) + " at 2 kHz)");
    const auto scoop = gain (bass, 700.0) - gain (plain, 700.0), sides = juce::jmin (gain (bass, 60.0) - gain (plain, 60.0), gain (bass, 6000.0) - gain (plain, 6000.0));
    check (scoop < sides - 9.0f, "SansAmp: Bass scoops the mids (" + text (scoop) + " dB at 700 Hz, " + text (sides) + " or more either side)");

    // the character switches, against the manual
    auto k = plain; k[K::presence] = 1.0f; const auto none = gain (k, 500.0);
    k[K::midBoost1] = 1.0f; const auto one = gain (k, 500.0) - none;
    k[K::midBoost2] = 1.0f; const auto both = gain (k, 500.0) - none;
    k[K::midBoost1] = 0.0f; const auto two = gain (k, 500.0) - none;
    check (one > 1.0f && two > one && both > two, "SansAmp: Mid-Boost I, II and both are fatter and fatter (" + text (one) + ", " + text (two) + ", " + text (both) + " dB at 500 Hz)");
    const auto lowDrive = change (plain, K::lowDrive, 100.0), lowDriveHigh = change (plain, K::lowDrive, 3000.0);
    check (lowDrive > 9.0f && lowDriveHigh < 3.0f, "SansAmp: Low Drive off is a high pass (on, " + text (lowDrive) + " dB more at 100 Hz, " + text (lowDriveHigh) + " at 3 kHz)");
    const auto clean = change (plain, K::cleanAmp, 700.0);
    check (clean < -6.0f, "SansAmp: Clean Amp takes gain off (" + text (clean) + " dB)");
    k = plain; const auto brightHalf = change (k, K::bright, 4000.0);
    k[K::amp] = 1.0f; k[K::presence] = 0.0f; const auto brightFull = change (k, K::bright, 4000.0);
    check (brightHalf > 4.0f && std::abs (brightFull) < 1.5f, "SansAmp: Bright Switch works with Amplifier Drive low, not full up (" + text (brightHalf) + " and " + text (brightFull) + " dB at 4 kHz)");
    const auto vintageHigh = change (plain, K::vintage, 4000.0), vintageLow = change (plain, K::vintage, 200.0);
    check (vintageHigh < -4.0f && std::abs (vintageLow) < 0.5f, "SansAmp: Vintage Tubes is mellower (" + text (vintageHigh) + " dB at 4 kHz)");
    const auto edgeHigh = change (plain, K::edge, 4000.0), edgeLow = change (plain, K::edge, 200.0);
    check (edgeHigh > 2.0f && std::abs (edgeLow) < 0.5f, "SansAmp: Speaker Edge adds presence (" + text (edgeHigh) + " dB at 4 kHz)");
    const auto closeLow = change (plain, K::closeMiking, 80.0), closeHigh = change (plain, K::closeMiking, 3000.0);
    check (closeLow - closeHigh > 3.0f, "SansAmp: Close Miking leaves more bottom (" + text (closeLow) + " dB at 80 Hz, " + text (closeHigh) + " at 3 kHz)");
    const auto highs = change (plain, K::high, 4000.0), highsLow = change (plain, K::high, 100.0);
    check (highs > 9.0f && std::abs (highsLow) < 1.0f, "SansAmp: High is a shelf (" + text (highs) + " dB at 4 kHz, " + text (highsLow) + " at 100 Hz)");
    const auto top = gain (plain, 9000.0) - gain (plain, 2500.0);
    check (top < -25.0f, "SansAmp: the top falls away like a speaker's (" + text (top) + " dB from 2.5 to 9 kHz)");

    const auto dirty = harmonics (id, cobain, 220.0, 0.1f);
    check (std::hypot (dirty.even(), dirty.odd()) > 0.25, "SansAmp: the Cobain setting is thoroughly distorted (" + pct (std::hypot (dirty.even(), dirty.odd())) + ")");
    auto soft = plain; soft[K::cleanAmp] = 1.0f; soft[K::presence] = 0.0f; soft[K::amp] = 0.1f;
    const auto cleanly = harmonics (id, soft, 220.0, 0.1f);
    check (std::hypot (cleanly.even(), cleanly.odd()) < 0.02, "SansAmp: and it can be clean (" + pct (std::hypot (cleanly.even(), cleanly.odd())) + ")");
    std::cout << "        default level " << text (defaultLevel (id, cobain)) << " dB\n";
    auto all = cobain; all.fill (1.0f);
    hotPluck<pe::Tech21SansAmp> (id, "SansAmp, everything up", all);
}
} // namespace hkt21

constexpr int hkTech21Parts = 5;
static void hkTech21Tests (int part)
{
    if (part == 0) hkt21::doubleDrive();
    if (part == 1) hkt21::bassDriver();
    if (part == 2) hkt21::tubeman();
    if (part == 3) hkt21::rotosphere();
    if (part == 4) hkt21::sansAmp();
}
