// Yamaha SPX90 Early Reflections 2 (TYPE = REVERSE) tests. Included by EngineTests.cpp (uses its helpers).
// Run with `PedalTests --spx90`; `PedalTests --spx90-dump dir` writes the impulse responses at the
// recorded settings (44.1 kHz, all wet) for comparing with the recordings.

namespace spx90test
{
using Y = pe::YamahaSPX90;
inline const juce::String id = "yamahaspx90er2";

inline pe::KnobValues settings (double rs, double L, double balance = 1.0)
{
    auto k = defaultsFor (id);
    k[Y::size] = pe::spx90::roomSizeValue (rs);
    k[Y::live] = (float) (L / 10.0);
    k[Y::balance] = (float) balance;
    return k;
}
/** Impulse response (both channels), the impulse at sample `at`. */
inline juce::AudioBuffer<float> impulseResponse (const pe::KnobValues& k, double seconds = 1.0, double fs = 48000.0, int at = 4800)
{
    auto o = runPedal (id, k, seconds + (double) at / fs, [at] (int i) { return i == at ? 1.0f : 0.0f; }, fs);
    juce::AudioBuffer<float> r (2, o.getNumSamples() - at);
    for (int c = 0; c < 2; ++c)
        r.copyFrom (c, 0, o, c, at, r.getNumSamples());
    return r;
}
inline double energy (const juce::AudioBuffer<float>& b, double fromS, double toS, double fs = 48000.0)
{
    double e = 0.0;
    for (int c = 0; c < 2; ++c)
        for (int i = (int) (fromS * fs); i < juce::jmin (b.getNumSamples(), (int) (toS * fs)); ++i)
            e += (double) b.getSample (c, i) * b.getSample (c, i);
    return e;
}
inline float db (double powerRatio) { return (float) (10.0 * std::log10 (juce::jmax (1.0e-30, powerRatio))); }
} // namespace spx90test

static void spx90Tests()
{
    using namespace spx90test;
    std::cout << "Yamaha SPX90 Early Reflections 2, Type Reverse\n";
    const juce::String name = "SPX90: ";
    { // the first reflection, and nothing before it
        const auto h = impulseResponse (settings (10, 5));
        int first = -1;
        float peak = 0.0f;
        for (int i = 0; i < h.getNumSamples(); ++i)
            peak = juce::jmax (peak, std::abs (h.getSample (0, i)));
        for (int i = 0; i < h.getNumSamples() && first < 0; ++i)
            if (std::abs (h.getSample (0, i)) > 0.02f * peak)
                first = i;
        const auto ms = first / 48.0;
        check (ms > 26.0 && ms < 27.6, name + "first reflection at " + juce::String (ms, 2) + " ms (recorded 26.6)");
    }
    { // Liveness: 5 swells towards the end, 10 nearly level
        auto late = [] (double L) { const auto h = impulseResponse (settings (10, L)); return db (energy (h, 0.30, 0.45) / energy (h, 0.0, 0.15)); };
        const auto five = late (5), ten = late (10);
        check (five > ten + 12.0f && ten > 0.0f && ten < 8.0f, name + "late against early reflections: " + juce::String (five, 1) + " dB at Liveness 5, " + juce::String (ten, 1) + " dB at 10");
    }
    { // Liveness 0 stops dead at 300 ms, diffuser tails and all (measured above the bass: the unit's low
      // cut rings on past the stop, as it does in the recording)
        auto h = impulseResponse (settings (10, 0));
        for (int c = 0; c < 2; ++c)
            for (int pass = 0; pass < 4; ++pass)
            {
                const auto a = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 400.0 / 48000.0);
                float px = 0.0f, py = 0.0f;
                for (int i = 0; i < h.getNumSamples(); ++i)
                {
                    const auto x = h.getSample (c, i), y = a * (py + x - px);
                    px = x;
                    h.setSample (c, i, py = y);
                }
            }
        const auto total = energy (h, 0.0, 1.0), after = energy (h, 0.302, 1.0), before = energy (h, 0.28, 0.2995);
        check (db (after / total) < -60.0f && db (before / total) > -20.0f,
               name + "Liveness 0 cut at 300 ms (" + juce::String (db (after / total), 1) + " dB after it, " + juce::String (db (before / total), 1) + " dB just before)");
    }
    { // Room Size spreads the taps; past half a second they're left out
        auto end = [] (double rs)
        {
            const auto h = impulseResponse (settings (rs, 10));
            const auto total = energy (h, 0.0, 1.0);
            double t = 0.0;
            for (double s = 0.0; s < 1.0; s += 0.005)
                if (energy (h, s, 1.0) > 1.0e-3 * total)
                    t = s;
            return t;
        };
        const auto small = end (0.1), mid = end (10), big = end (20);
        check (small < 0.12 && mid > 0.43 && mid < 0.52 && big > 0.53 && big < 0.62,
               name + "responses end (-30 dB) at " + juce::String (small, 3) + " / " + juce::String (mid, 3) + " / " + juce::String (big, 3) + " s for Room Size 0.1 / 10 / 20");
    }
    { // stereo: two different sets of reflections
        const auto h = impulseResponse (settings (10, 5));
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (int i = 0; i < h.getNumSamples(); ++i)
        {
            lr += (double) h.getSample (0, i) * h.getSample (1, i);
            ll += (double) h.getSample (0, i) * h.getSample (0, i);
            rr += (double) h.getSample (1, i) * h.getSample (1, i);
        }
        const auto corr = lr / std::sqrt (ll * rr);
        check (std::abs (corr) < 0.3, name + "left and right reflections differ (correlation " + juce::String (corr, 2) + ")");
    }
    { // the unit's band, heard through the dry path
        auto k = settings (10, 5, 0.0);
        auto at = [&] (double hz) { return sineGainDb (id, k, hz, 0.2f); };
        const auto f40 = at (40), f100 = at (100), f1k = at (1000), f11 = at (11500), f13 = at (13500);
        check (std::abs (f1k) < 0.3f && std::abs (f100) < 1.0f && f40 < -7.0f && f40 > -12.0f && f11 < -1.5f && f11 > -5.5f && f13 < -30.0f,
               name + "band: " + juce::String (f40, 1) + " dB at 40 Hz, " + juce::String (f100, 1) + " at 100, " + juce::String (f1k, 1) + " at 1k, "
                   + juce::String (f11, 1) + " at 11.5k, " + juce::String (f13, 1) + " at 13.5k");
    }
    { // level: the reflections about as loud as the dry signal
        auto k = settings (10, 5, 1.0);
        const auto wet = runPedal (id, k, 3.0, [] (int i) { return pluck (i); });
        k[Y::balance] = 0.0f;
        const auto dry = runPedal (id, k, 3.0, [] (int i) { return pluck (i); });
        const auto d = juce::Decibels::gainToDecibels (rmsOf (wet, 0, 48000, 144000) / rmsOf (dry, 0, 48000, 144000));
        check (std::abs (d) < 4.0f, name + "reflections " + juce::String (d, 1) + " dB re dry on a plucked note");
    }
    for (const double L : { 5.0, 0.0 }) // Liveness 0 also cuts the diffuser tails off: the costliest setting
    {
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        runPedal (id, settings (10, L, 0.5), 10.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        check (ms < 1000.0, name + "CPU at Liveness " + juce::String (L, 0) + ", 10 s stereo took " + juce::String (juce::roundToInt (ms)) + " ms (" + juce::String (ms / 100.0, 1) + "% of one core)");
    }
    { // sweeping every control fast, at Liveness near 0 too: no blow-ups, silent without input
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        pedal->prepare (48000.0, 256, 2);
        juce::AudioBuffer<float> buf (2, 256);
        bool ok = true;
        for (int b = 0; b < 1500; ++b)
        {
            auto k = defaultsFor (id);
            const auto t = (float) b / 1500.0f;
            k[Y::size] = 0.5f + 0.5f * std::sin (9.0f * t);
            k[Y::live] = juce::jlimit (0.0f, 1.0f, 0.15f * std::sin (23.0f * t) + 0.08f);
            k[Y::delay] = 0.5f + 0.5f * std::sin (5.0f * t);
            for (int i = 0; i < 256; ++i)
                buf.setSample (0, i, b < 1200 ? 0.5f * pluck (b * 256 + i) : 0.0f), buf.setSample (1, i, buf.getSample (0, i));
            juce::dsp::AudioBlock<float> blk (buf);
            pedal->process (blk, k);
            ok = ok && allFiniteIn (buf);
        }
        check (ok && rmsOf (buf, 0, 0, 256) < 1.0e-5f, name + "survives every control swept at once, then falls silent");
    }
}

/** PedalTests --spx90-dump dir: IRs at the recorded settings, as 44.1 kHz float WAVs. */
static void spx90Dump (const juce::File& dir)
{
    using namespace spx90test;
    dir.createDirectory();
    const std::pair<double, double> set[] = { { 0.1, 5 }, { 10, 0 }, { 10, 5 }, { 10, 10 }, { 20, 5 } };
    for (const auto& [rs, L] : set)
    {
        const auto h = impulseResponse (settings (rs, L), 1.5, 44100.0, 4410);
        const auto f = dir.getChildFile ("RS-" + juce::String (juce::roundToInt (rs < 1.0 ? 0.0 : rs)) + " L-" + juce::String (juce::roundToInt (L)) + ".wav");
        f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (f);
        auto w = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}.withSampleRate (44100.0).withNumChannels (2).withBitsPerSample (32)
                                                  .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
        if (w != nullptr)
            w->writeFromAudioSampleBuffer (h, 0, h.getNumSamples());
        std::cout << "wrote " << f.getFullPathName() << "\n";
    }
}
