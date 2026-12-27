// The 22 Boss compact pedals of BossDrives.h, BossBuckets.h, BossMotion.h and BossDigital.h
// (included by EngineTests.cpp; run alone with --boss, or a part of it with --boss=0/8).

namespace bosstests
{
using K = pe::KnobValues;

static juce::AudioBuffer<float> play (const juce::String& id, const K& k, double seconds, const std::function<float (int)>& in) { return runPedal (id, k, seconds, in); }
static float sine (int i, double hz, double amp) { return (float) (amp * std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0)); }

/** Level (dBFS peak-ish amplitude) of one frequency in a stretch of a channel. */
static double toneDb (const juce::AudioBuffer<float>& b, int ch, int from, int to, double hz)
{
    double re = 0.0, im = 0.0, w = 0.0;
    for (int i = from; i < to; ++i)
    {
        const auto win = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * (i - from) / (to - from));
        const auto a = 2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0;
        re += win * b.getSample (ch, i) * std::cos (a);
        im += win * b.getSample (ch, i) * std::sin (a);
        w += win;
    }
    return juce::Decibels::gainToDecibels (2.0 * std::sqrt (re * re + im * im) / w, -200.0);
}
static float dbRms (const juce::AudioBuffer<float>& b, int ch, double from, double to) { return juce::Decibels::gainToDecibels (rmsOf (b, ch, (int) (from * 48000), (int) (to * 48000)), -200.0f); }
static float side (const juce::AudioBuffer<float>& b, int from, int to)
{
    double s = 0.0;
    for (int i = from; i < to; ++i) s += juce::square ((double) b.getSample (0, i) - b.getSample (1, i));
    return (float) std::sqrt (s / (to - from));
}
/** Rows of 5 ms levels: how often the level swings through its middle, per second. */
static double pulseHz (const juce::AudioBuffer<float>& b, int ch, double from, double to)
{
    std::vector<float> e;
    for (int i = (int) (from * 48000); i + 240 <= (int) (to * 48000); i += 240) e.push_back (rmsOf (b, ch, i, i + 240));
    const auto mid = 0.5f * (*std::min_element (e.begin(), e.end()) + *std::max_element (e.begin(), e.end()));
    int up = 0, first = -1, last = 0;
    for (size_t i = 1; i < e.size(); ++i)
        if (e[i - 1] < mid && e[i] >= mid) { if (first < 0) first = (int) i; else ++up; last = (int) i; }
    return up > 0 ? up / ((last - first) * 0.005) : 0.0;
}
/** When the first echo of a click arrives (ms), looking after `after` ms. */
static double echoMs (const juce::AudioBuffer<float>& b, int ch, double after, double until)
{
    int best = 0; float most = 0.0f;
    for (int i = (int) (after * 48); i < juce::jmin (b.getNumSamples(), (int) (until * 48)); ++i)
        if (std::abs (b.getSample (ch, i)) > most) most = std::abs (b.getSample (ch, i)), best = i;
    return best / 48.0;
}
static float click (int i) { return i < 48 ? 0.5f * (float) std::sin (juce::MathConstants<double>::pi * i / 48.0) : 0.0f; }

/** The loudest thing above 5 kHz (dB) once `from` seconds have gone by. With a 25 Hz tone going in, even its octaves and
    fast pitch sweeps stay far below that, so whatever is left is a click. */
static double clickDb (const juce::AudioBuffer<float>& b, double from)
{
    double worst = 0.0;
    const auto w = std::tan (juce::MathConstants<double>::pi * 5000.0 / 48000.0), a = w / (1.0 + w);
    for (int c = 0; c < b.getNumChannels(); ++c)
    {
        double state[4] {};
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            double x = b.getSample (c, i);
            for (auto& s : state) { const auto v = (x - s) * a, y = v + s; s = y + v; x -= y; }
            if (i >= (int) (from * 48000)) worst = juce::jmax (worst, std::abs (x));
        }
    }
    return juce::Decibels::gainToDecibels (worst, -200.0);
}
/** A pedal with a 25 Hz tone going in while something moves its controls. */
static double clicksWhile (const juce::String& id, K k, double seconds, const std::function<void (double, K&)>& move)
{
    auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
    pedal->prepare (48000.0, 512, 2);
    juce::AudioBuffer<float> b (2, (int) (seconds * 48000));
    for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, sine (i, 25.0, 0.25 * juce::jmin (1.0, i / 2400.0)));
    for (int s = 0; s < b.getNumSamples(); s += 128)
    {
        move (s / 48000.0, k);
        juce::dsp::AudioBlock<float> blk (b);
        pedal->process (blk.getSubBlock ((size_t) s, (size_t) juce::jmin (128, b.getNumSamples() - s)), k);
    }
    return clickDb (b, 0.4);
}

static void drives()
{
    std::cout << "Boss BD-2, DS-1, MT-2, FZ-5\n";
    for (auto [id, gainKnob, name] : { std::tuple { "bossbd2", 2, "BD-2" }, { "bossds1", 2, "DS-1" }, { "bossmt2", 5, "MT-2" }, { "bossfz5", 2, "FZ-5" } })
    {
        auto k = defaultsFor (id);
        k[(size_t) gainKnob] = 0.1f; const auto lo = sineGainDb (id, k, 440.0, 0.0002f);
        k[(size_t) gainKnob] = 1.0f; const auto hi = sineGainDb (id, k, 440.0, 0.0002f), loud = sineGainDb (id, k, 440.0, 0.3f);
        check (hi - lo > 6.0f, juce::String (name) + ": more gain turned up (" + juce::String (lo, 1) + " -> " + juce::String (hi, 1) + " dB, quiet note)");
        check (hi - loud > 12.0f, juce::String (name) + ": clips (" + juce::String (hi, 1) + " dB quiet, " + juce::String (loud, 1) + " dB loud)");
    }
    auto response = [] (const juce::String& id, K k, std::initializer_list<double> hz, const juce::String& what)
    {
        juce::String line = "        " + what + ":";
        for (auto f : hz) line << "  " << juce::String (f, 0) << " " << juce::String (sineGainDb (id, k, f, 0.0005f), 1);
        std::cout << line << "\n";
    };
    for (float w : { 0.0f, 1.0f })
    {
        auto k = defaultsFor ("bossbd2"); k[3] = w; k[2] = 0.3f;
        response ("bossbd2", k, { 60, 120, 250, 500, 1000, 2000, 4000, 8000 }, w > 0.5f ? "BD-2 C" : "BD-2 S");
        k = defaultsFor ("bossds1"); k[3] = w; k[2] = 0.0f; k[0] = 0.5f;
        response ("bossds1", k, { 60, 120, 250, 500, 1000, 2000, 4000, 8000 }, w > 0.5f ? "DS-1 C" : "DS-1 S");
        k = defaultsFor ("bossmt2"); k[6] = w; k[5] = 0.0f;
        response ("bossmt2", k, { 60, 105, 250, 500, 1000, 2000, 4900, 8000 }, w > 0.5f ? "MT-2 C" : "MT-2 S");
    }
    {
        auto k = defaultsFor ("bossds1"); k[2] = 0.0f;
        k[0] = 0.0f; const auto dark = sineGainDb ("bossds1", k, 3000.0, 0.0005f) - sineGainDb ("bossds1", k, 150.0, 0.0005f);
        k[0] = 1.0f; const auto bright = sineGainDb ("bossds1", k, 3000.0, 0.0005f) - sineGainDb ("bossds1", k, 150.0, 0.0005f);
        check (bright - dark > 20.0f, "DS-1: Tone goes from dark to bright (" + juce::String (dark, 1) + " -> " + juce::String (bright, 1) + " dB, 3 kHz re 150 Hz)");
        k[0] = 0.5f;
        const auto mid = sineGainDb ("bossds1", k, 500.0, 0.0005f) - 0.5f * (sineGainDb ("bossds1", k, 100.0, 0.0005f) + sineGainDb ("bossds1", k, 2500.0, 0.0005f));
        k[3] = 1.0f;
        const auto midC = sineGainDb ("bossds1", k, 500.0, 0.0005f) - 0.5f * (sineGainDb ("bossds1", k, 100.0, 0.0005f) + sineGainDb ("bossds1", k, 2500.0, 0.0005f));
        check (midC > mid + 1.0f, "DS-1: Custom has more midrange (500 Hz re its neighbours " + juce::String (mid, 1) + " -> " + juce::String (midC, 1) + " dB)");
    }
    {
        // MT-2: High / Low / Middle cut and boost, about +-15..20 dB; Mid Freq moves the band
        auto band = [] (int knob, double hz, float freq)
        {
            auto k = defaultsFor ("bossmt2"); k[5] = 0.0f; k[4] = freq;
            k[(size_t) knob] = 0.0f; const auto cut = sineGainDb ("bossmt2", k, hz, 0.0005f);
            k[(size_t) knob] = 1.0f; return sineGainDb ("bossmt2", k, hz, 0.0005f) - cut;
        };
        const auto hi = band (1, 8000.0, 0.5f), lo = band (2, 105.0, 0.5f), midLow = band (3, 250.0, 0.0f), midHigh = band (3, 5000.0, 1.0f);
        check (hi > 15.0f && lo > 20.0f, "MT-2: High swings 8 kHz " + juce::String (hi, 1) + " dB, Low swings 105 Hz " + juce::String (lo, 1) + " dB");
        check (midLow > 18.0f && midHigh > 18.0f, "MT-2: Middle swings 250 Hz (Mid Freq down) " + juce::String (midLow, 1) + " dB, 5 kHz (up) " + juce::String (midHigh, 1) + " dB");
        check (band (3, 250.0, 1.0f) < 8.0f, "MT-2: Mid Freq up leaves 250 Hz alone");
    }
    {
        auto k = defaultsFor ("bossfz5"); k[1] = 1.0f; k[2] = 0.2f;
        const auto o = play ("bossfz5", k, 1.0, [] (int i) { return sine (i, 880.0, 0.05); });
        const auto f1 = toneDb (o, 0, 24000, 48000, 880.0), f2 = toneDb (o, 0, 24000, 48000, 1760.0);
        check (f2 > f1 - 3.0, "FZ-5: OCTAVE adds the octave (" + juce::String (f2 - f1, 1) + " dB re the note)");
        std::vector<juce::AudioBuffer<float>> m;
        for (float v : { 0.0f, 0.5f, 1.0f })
        {
            k = defaultsFor ("bossfz5"); k[1] = v;
            m.push_back (play ("bossfz5", k, 1.0, [] (int i) { return pluck (i); }));
            std::cout << "        FZ-5 mode " << v << ": " << dbRms (m.back(), 0, 0.1, 1.0) << " dBFS\n";
        }
    }
}

static void buckets()
{
    std::cout << "Boss CE-2, VB-2, DC-2, DM-2\n";
    check (std::abs (pe::boss::ce2Hz (0.0) - 0.324) < 0.01 && std::abs (pe::boss::ce2Hz (1.0) - 3.56) < 0.05, "CE-2: RATE runs 0.32 to 3.6 Hz");
    check (pe::boss::ce2Delay (4.5 - 2.6) > 0.0055 && pe::boss::ce2Delay (4.5 + 2.6) < 0.0040, "CE-2: delay sweeps " + juce::String (1000.0 * pe::boss::ce2Delay (7.1), 2) + " to " + juce::String (1000.0 * pe::boss::ce2Delay (1.9), 2) + " ms");
    {
        // chorus: a steady note's level wanders as dry and wet beat; vibrato: it doesn't, but its pitch moves
        auto k = defaultsFor ("bossce2"); k[1] = 0.6f; k[0] = 0.6f;
        auto spread = [] (const juce::AudioBuffer<float>& b) { float lo = 1e9f, hi = 0.0f; for (int i = 24000; i + 2400 < b.getNumSamples(); i += 1200) { const auto r = rmsOf (b, 0, i, i + 2400); lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); } return juce::Decibels::gainToDecibels (hi / lo); };
        const auto cho = play ("bossce2", k, 3.0, [] (int i) { return sine (i, 880.0, 0.1); });
        k[2] = 1.0f; const auto vib = play ("bossce2", k, 3.0, [] (int i) { return sine (i, 880.0, 0.1); });
        check (spread (cho) > 6.0f && spread (vib) < 3.0f, "CE-2: chorus beats (" + juce::String (spread (cho), 1) + " dB), CE-1 vibrato stays level (" + juce::String (spread (vib), 1) + " dB)");
        check (toneDb (vib, 0, 48000, 144000, 880.0) < toneDb (vib, 0, 48000, 144000, 880.0 * 1.0) + 0.1 && dbRms (vib, 0, 1.0, 3.0) - (float) toneDb (vib, 0, 48000, 144000, 880.0) > 0.0f, "CE-2: vibrato bends the pitch");
    }
    {
        auto wobble = [] (float mode, float hold)
        {
            auto k = defaultsFor ("bossvb2"); k[3] = mode; k[5] = hold; k[1] = 1.0f; k[2] = 0.0f;
            const auto o = play ("bossvb2", k, 2.0, [] (int i) { return sine (i, 1000.0, 0.1); });
            return dbRms (o, 0, 0.8, 1.8) + 3.01f - (float) toneDb (o, 0, 38400, 86400, 1000.0); // energy that has left the note
        };
        const auto latch = wobble (1.0f, 0.0f), idle = wobble (0.0f, 0.0f), held = wobble (0.0f, 1.0f);
        check (latch > 3.0f && idle < 0.5f && held > 3.0f, "VB-2: LATCH wobbles, UNLATCH only while held (" + juce::String (latch, 1) + ", " + juce::String (idle, 1) + ", " + juce::String (held, 1) + " dB off pitch)");
    }
    {
        auto k = defaultsFor ("bossdc2");
        std::cout << "        DC-2 side level per button (dB):";
        for (int b = 0; b < 4; ++b)
        {
            k[0] = pe::rotaryValue (b, 4); k[2] = 1.0f;
            const auto o = play ("bossdc2", k, 3.0, [] (int i) { return pluck (i); });
            std::cout << "  " << juce::Decibels::gainToDecibels (side (o, 4800, 144000) / rmsOf (o, 0, 4800, 144000));
        }
        std::cout << "\n";
        k[2] = 0.0f;
        const auto mono = play ("bossdc2", k, 0.5, [] (int i) { return pluck (i); });
        check (side (mono, 0, 24000) < 1e-6f, "DC-2: MONO is mono");
    }
    {
        auto k = defaultsFor ("bossdm2"); k[1] = 1.0f; k[2] = 0.0f;
        for (auto [rate, w, ms] : { std::tuple { 0.0f, 0.0f, 300.0 }, { 0.5f, 0.0f, 160.0 }, { 0.0f, 1.0f, 800.0 } })
        {
            k[0] = rate; k[3] = w;
            const auto o = play ("bossdm2", k, 1.2, click);
            const auto t = echoMs (o, 0, 0.6 * ms, 1100.0);
            check (std::abs (t - ms) < 4.0, "DM-2: echo at " + juce::String (t, 1) + " ms (expected " + juce::String (ms, 0) + ")");
        }
        k = defaultsFor ("bossdm2"); k[2] = 1.0f; k[1] = 1.0f;
        const auto run = play ("bossdm2", k, 8.0, [] (int i) { return i < 9600 ? pluck (i) : 0.0f; });
        k[2] = 0.35f;
        const auto calm = play ("bossdm2", k, 8.0, [] (int i) { return i < 9600 ? pluck (i) : 0.0f; });
        check (dbRms (run, 0, 7.0, 8.0) > -35.0f && allFiniteIn (run), "DM-2: INTENSITY full up keeps howling (" + juce::String (dbRms (run, 0, 7.0, 8.0), 1) + " dBFS after 7 s)");
        check (dbRms (calm, 0, 7.0, 8.0) < -55.0f, "DM-2: a third of the way up it dies away (" + juce::String (dbRms (calm, 0, 7.0, 8.0), 1) + " dBFS)");
    }
}

static void motion()
{
    std::cout << "Boss TR-2, PN-2, BF-3, SL-2\n";
    {
        auto k = defaultsFor ("bosstr2"); k[2] = 1.0f; k[0] = 0.7f;
        const auto want = pe::boss::TremoloVoice::hzFor (0.7);
        auto o = play ("bosstr2", k, 4.0, [] (int i) { return sine (i, 1000.0, 0.2); });
        check (std::abs (pulseHz (o, 0, 0.5, 4.0) / want - 1.0) < 0.05, "TR-2: " + juce::String (pulseHz (o, 0, 0.5, 4.0), 2) + " Hz (knob says " + juce::String (want, 2) + ")");
        k[3] = 1.0f; // sync at 120 BPM
        o = play ("bosstr2", k, 4.0, [] (int i) { return sine (i, 1000.0, 0.2); });
        std::cout << "        synced at 120 BPM: " << pulseHz (o, 0, 0.5, 4.0) << " Hz\n";
        k[2] = 0.0f;
        o = play ("bosstr2", k, 0.5, [] (int i) { return sine (i, 1000.0, 0.2); });
        check (std::abs (dbRms (o, 0, 0.1, 0.5) - juce::Decibels::gainToDecibels (0.2f / std::sqrt (2.0f))) < 0.2f, "TR-2: DEPTH 0 leaves the sound alone");
    }
    {
        auto k = defaultsFor ("bosspn2"); k[1] = 1.0f;
        auto o = play ("bosspn2", k, 4.0, [] (int i) { return sine (i, 1000.0, 0.2); });
        check (side (o, 4800, 192000) > 0.05f, "PN-2: PAN moves between the sides");
        k[2] = 1.0f;
        o = play ("bosspn2", k, 4.0, [] (int i) { return sine (i, 1000.0, 0.2); });
        check (side (o, 4800, 192000) < 1e-5f && pulseHz (o, 0, 0.2, 4.0) > 0.5, "PN-2: TREMOLO moves both together, " + juce::String (pulseHz (o, 0, 0.2, 4.0), 2) + " Hz");
    }
    {
        // the comb moves: over a slow sweep, one frequency goes deep into the notch
        auto dip = [] (float mode, float hold)
        {
            auto k = defaultsFor ("bossbf3"); k[4] = mode; k[7] = hold; k[3] = 0.55f; k[2] = 1.0f; k[1] = 0.3f;
            const auto o = play ("bossbf3", k, 4.0, [] (int i) { return sine (i, 1500.0, 0.1); });
            float lo = 1e9f, hi = 0.0f;
            for (int i = 24000; i + 480 < o.getNumSamples(); i += 240) { const auto r = rmsOf (o, 0, i, i + 480); lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); }
            return juce::Decibels::gainToDecibels (hi / lo);
        };
        const auto std_ = dip (pe::rotaryValue (1, 4), 0.0f), ultra = dip (0.0f, 0.0f), idle = dip (1.0f, 0.0f), held = dip (1.0f, 1.0f);
        check (std_ > 12.0f && ultra > std_, "BF-3: sweeps " + juce::String (std_, 1) + " dB, ULTRA " + juce::String (ultra, 1) + " dB");
        check (idle < 0.5f && held > 12.0f, "BF-3: MOMENTARY only while held (" + juce::String (idle, 1) + ", " + juce::String (held, 1) + " dB)");
    }
    {
        bool allMove = true, allFinite = true;
        std::map<juce::String, juce::String> shapes;
        for (int t = 0; t < 8; ++t)
            for (int v = 0; v < 11; ++v)
            {
                auto k = defaultsFor ("bosssl2"); k[3] = pe::rotaryValue (t, 8); k[2] = pe::rotaryValue (v, 11);
                const auto o = play ("bosssl2", k, 2.0, [] (int i) { return sine (i, 300.0, 0.1) + sine (i, 1700.0, 0.08); });
                allFinite = allFinite && allFiniteIn (o);
                juce::String s; float lo = 1e9f, hi = 0.0f;
                for (int i = 0; i + 300 <= 96000; i += 300) { const auto r = rmsOf (o, 0, i, i + 300); lo = juce::jmin (lo, r); hi = juce::jmax (hi, r); s << juce::String (r, 3) << " "; }
                const auto name = juce::String (t + 1) + "/" + juce::String (v + 1);
                if (const auto [it, isNew] = shapes.emplace (s, name); ! isNew)
                    std::cout << "        pattern " << name << " sounds like " << it->second << "\n";
                if (! (hi > 2.0f * lo)) { allMove = false; std::cout << "        type " << t + 1 << " variation " << v + 1 << " hardly moves\n"; }
            }
        check (allMove && allFinite, "SL-2: all 88 patterns slice");
        check (shapes.size() == 88, "SL-2: all 88 patterns differ (" + juce::String ((int) shapes.size()) + ")");
        auto k = defaultsFor ("bosssl2"); k[0] = 0.0f;
        const auto dry = play ("bosssl2", k, 0.3, [] (int i) { return sine (i, 300.0, 0.1); });
        check (std::abs (dry.getSample (0, 9000) - sine (9000, 300.0, 0.1)) < 1e-4f, "SL-2: BALANCE left is dry");
    }
}

static void filters()
{
    std::cout << "Boss TW-1, AW-3, AC-3\n";
    auto brightness = [] (const juce::String& id, const K& k, double amp)
    {
        const auto o = play (id, k, 0.8, [amp] (int i) { return sine (i, 220.0, amp) + sine (i, 440.0, 0.5 * amp) + sine (i, 1760.0, 0.25 * amp); });
        return toneDb (o, 0, 19200, 38400, 1760.0) - toneDb (o, 0, 19200, 38400, 220.0);
    };
    {
        auto k = defaultsFor ("bosstw1");
        const auto soft = brightness ("bosstw1", k, 0.004), hard = brightness ("bosstw1", k, 0.4);
        k[2] = 0.0f; const auto down = brightness ("bosstw1", k, 0.4), downSoft = brightness ("bosstw1", k, 0.004);
        check (hard - soft > 10.0 && downSoft - down > 10.0, "TW-1: UP opens with picking (" + juce::String (hard - soft, 1) + " dB), DOWN closes (" + juce::String (downSoft - down, 1) + " dB)");
    }
    {
        auto k = defaultsFor ("bossaw3");
        const auto soft = brightness ("bossaw3", k, 0.004), hard = brightness ("bossaw3", k, 0.4);
        check (hard - soft > 8.0, "AW-3: UP follows the picking (" + juce::String (hard - soft, 1) + " dB)");
        k[3] = 0.75f; // humanizer: steady ah against steady ee
        k[1] = k[2] = 0.05f; const auto ah = brightness ("bossaw3", k, 0.1);
        k[1] = k[2] = 0.5f; const auto ee = brightness ("bossaw3", k, 0.1);
        check (std::abs (ah - ee) > 6.0, "AW-3: HUMANIZER's vowels differ (" + juce::String (ah, 1) + " / " + juce::String (ee, 1) + " dB)");
        k = defaultsFor ("bossaw3"); k[3] = 1.0f;
        const auto o = play ("bossaw3", k, 4.0, [] (int i) { return sine (i, 2600.0, 0.1); });
        check (std::abs (pulseHz (o, 0, 0.5, 4.0) - 2.0) < 0.1, "AW-3: TEMPO wahs on the beat (" + juce::String (pulseHz (o, 0, 0.5, 4.0), 2) + " Hz at 120 BPM)");
    }
    {
        auto at = [] (float mode, float body, float top, double hz) { auto k = defaultsFor ("bossac3"); k[0] = 0.0f; k[2] = body; k[3] = top; k[4] = mode; return sineGainDb ("bossac3", k, hz, 0.02f); };
        check (at (0.0f, 1.0f, 0.5f, 110.0) - at (0.0f, 0.0f, 0.5f, 110.0) > 8.0f && at (0.0f, 0.5f, 1.0f, 5000.0) - at (0.0f, 0.5f, 0.0f, 5000.0) > 8.0f, "AC-3: BODY works the lows, TOP the highs");
        check (at (1.0f / 3.0f, 0.5f, 0.5f, 90.0) > at (1.0f, 0.5f, 0.5f, 90.0) + 6.0f, "AC-3: JUMBO is deeper than PIEZO");
        check (at (0.0f, 0.5f, 0.5f, 800.0) < at (0.0f, 0.5f, 0.5f, 200.0) - 6.0f, "AC-3: the electric guitar's mids are scooped");
    }
}

static void digital (int part)
{
    if (part == 0)
    {
        std::cout << "Boss DD-8\n";
        auto k = defaultsFor ("bossdd8"); k[0] = 0.833f; k[1] = 0.0f; k[5] = 0.0f;
        for (auto [mode, time, ms] : { std::tuple { 0, 1.0f, 800.0 }, { 0, 0.0f, 20.0 }, { 1, 0.5f, 126.5 }, { 3, 0.7f, 264.8 }, { 6, 0.0f, 200.0 } })
        {
            k[3] = pe::rotaryValue (mode, 11); k[2] = time;
            const auto o = play ("bossdd8", k, 1.2, click);
            const auto t = echoMs (o, 0, juce::jmax (3.0, 0.7 * ms), 1.5 * ms + 5.0);
            check (std::abs (t - ms) < 3.0, "DD-8 mode " + juce::String (mode) + ": echo at " + juce::String (t, 1) + " ms (expected " + juce::String (ms, 1) + ")");
        }
        {
            k = defaultsFor ("bossdd8"); k[0] = 0.833f; k[1] = 0.0f; k[2] = 1.0f; k[3] = 0.0f; k[5] = 0.0f;
            const auto o = play ("bossdd8", k, 1.2, click);
            check (std::abs (juce::Decibels::gainToDecibels (o.getMagnitude (0, 36000, 9600) / 0.5f)) < 2.5f, "DD-8: E.LEVEL at 3 o'clock makes the echo as loud as the dry sound ("
                   + juce::String (juce::Decibels::gainToDecibels (o.getMagnitude (0, 36000, 9600) / 0.5f), 1) + " dB)");
            k[5] = 1.0f; k[1] = 0.8f; k[2] = 0.7f;
            const auto p = play ("bossdd8", k, 1.2, click);
            const auto first = (int) (264.8 * 48), second = 2 * first;
            check (p.getMagnitude (0, first - 200, 600) > 4.0f * p.getMagnitude (1, first - 200, 600) && p.getMagnitude (1, second - 200, 600) > 4.0f * p.getMagnitude (0, second - 200, 600), "DD-8: PAN crosses from left to right");
        }
        {
            // shimmer grows octaves; reverse arrives late and backwards; GLT only while held
            k = defaultsFor ("bossdd8"); k[0] = 0.833f; k[1] = 0.9f; k[2] = 0.0f; k[3] = pe::rotaryValue (6, 11); k[5] = 0.0f;
            const auto o = play ("bossdd8", k, 3.0, [] (int i) { return i < 24000 ? sine (i, 440.0, 0.2) : 0.0f; });
            double up = -200.0; // (its splices move the pitch a little)
            for (double f = 820.0; f < 940.0; f += 2.0) up = juce::jmax (up, toneDb (o, 0, 52800, 76800, f));
            up -= toneDb (o, 0, 52800, 76800, 440.0);
            check (up > -14.0, "DD-8: SHIM adds an octave (" + juce::String (up, 1) + " dB re the note)");
            // GLT: the note stops, the held stutter goes on
            auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType ("bossdd8")].create();
            pedal->prepare (48000.0, 512, 2);
            k = defaultsFor ("bossdd8"); k[0] = 0.833f; k[3] = pe::rotaryValue (9, 11);
            auto run = [&] (double seconds, bool held, float amp)
            {
                k[6] = held ? 1.0f : 0.0f;
                juce::AudioBuffer<float> b (2, (int) (seconds * 48000));
                for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, sine (i, 500.0, amp));
                for (int s = 0; s < b.getNumSamples(); s += 512)
                { juce::dsp::AudioBlock<float> blk (b); pedal->process (blk.getSubBlock ((size_t) s, (size_t) juce::jmin (512, b.getNumSamples() - s)), k); }
                return b;
            };
            run (1.0, false, 0.2f);
            const auto held = run (1.0, true, 0.0f), after = run (0.5, false, 0.0f);
            check (dbRms (held, 0, 0.2, 1.0) > -30.0f && dbRms (after, 0, 0.2, 0.5) < -90.0f, "DD-8: GLT stutters while held (" + juce::String (dbRms (held, 0, 0.2, 1.0), 1) + " dBFS), stops after");
            // LOOP: record half a second, play it, overdub, stop, erase
            pedal->reset();
            k = defaultsFor ("bossdd8"); k[0] = 0.833f; k[3] = 1.0f;
            auto press = [&] { run (0.02, true, 0.0f); run (0.02, false, 0.0f); };
            run (0.1, false, 0.0f);
            run (0.05, true, 0.2f); run (0.45, false, 0.2f); // recording
            press(); // play
            const auto once = run (1.2, false, 0.0f);
            check (dbRms (once, 0, 0.1, 1.2) > -20.0f && dbRms (once, 0, 0.6, 1.1) > -20.0f, "DD-8: LOOP plays round and round (" + juce::String (dbRms (once, 0, 0.6, 1.1), 1) + " dBFS)");
            press(); run (0.02, false, 0.0f); press(); // twice within a second
            const auto stopped = run (0.5, false, 0.0f);
            check (dbRms (stopped, 0, 0.0, 0.5) < -100.0f, "DD-8: two quick presses stop it");
            run (1.2, false, 0.0f); press();
            const auto again = run (0.5, false, 0.0f);
            check (dbRms (again, 0, 0.0, 0.5) > -20.0f, "DD-8: another press starts it again");
            run (1.2, false, 0.0f); run (2.3, true, 0.0f); run (0.1, false, 0.0f);
            check (dbRms (run (0.5, false, 0.0f), 0, 0.0, 0.5) < -100.0f, "DD-8: holding two seconds erases it");
        }
    }
    if (part == 0)
    {
        // Clicks. (TAPE once made one every 1.3 s all by itself: its wow was a wrapped phase times 0.9.)
        const juce::StringArray modes { "Standard", "Analog", "Tape", "Warm", "Reverse", "+RV", "Shim", "Mod", "Warp", "GLT", "Loop" };
        auto with = [] (int mode) { auto k = defaultsFor ("bossdd8"); k[0] = 0.833f; k[1] = 0.5f; k[2] = 0.5f; k[3] = pe::rotaryValue (mode, 11); return k; };
        auto between = [] (double t, double from, double to) { return t >= from && t < to ? 1.0f : 0.0f; };
        for (int m = 0; m < 11; ++m)
        {
            const auto alone = clicksWhile ("bossdd8", with (m), 3.0, [] (double, K&) {});
            auto next = -200.0;
            for (int to : { (m + 1) % 11, (m + 10) % 11 })
                next = juce::jmax (next, clicksWhile ("bossdd8", with (m), 2.0, [=] (double t, K& k) { k[3] = pe::rotaryValue (t < 1.0 ? m : to, 11); k[6] = m == 10 ? between (t, 0.4, 0.45) + between (t, 0.7, 0.75) : 0.0f; }));
            check (alone < -66.0 && next < -66.0, "DD-8 " + modes[m] + ": no clicks (" + juce::String (alone, 0) + " dB left alone, " + juce::String (next, 0) + " dB switching to its neighbours)");
        }
        const auto outputs = clicksWhile ("bossdd8", with (0), 3.0, [] (double t, K& k) { k[5] = t < 1.0 ? 0.0f : t < 1.7 ? 0.5f : t < 2.3 ? 1.0f : 0.0f; });
        check (outputs < -66.0, "DD-8: Output switches without a click (" + juce::String (outputs, 0) + " dB)");
        const auto glt = clicksWhile ("bossdd8", with (9), 2.5, [&] (double t, K& k) { k[6] = between (t, 0.8, 1.2) + between (t, 1.25, 2.0); k[2] = t < 1.5 ? 0.5f : 0.7f; });
        check (glt < -66.0, "DD-8: GLT held, let go, held again and its Time turned, without a click (" + juce::String (glt, 0) + " dB)");
        // record 0.5 s, overdub in and out over the seam, then two presses to stop
        const auto loops = clicksWhile ("bossdd8", with (10), 4.5, [&] (double t, K& k) { k[6] = between (t, 0.3, 0.35) + between (t, 0.81, 0.86) + between (t, 1.93, 1.98) + between (t, 3.0, 3.05) + between (t, 4.1, 4.15) + between (t, 4.2, 4.25); });
        check (loops < -60.0, "DD-8: LOOP plays, overdubs and stops without a click (" + juce::String (loops, 0) + " dB)");
    }
    if (part == 1)
    {
        std::cout << "Boss RV-6, TE-2\n";
        const auto drift = clicksWhile ("bosste2", defaultsFor ("bosste2"), 10.0, [] (double, K&) {});
        check (drift < -66.0, "TE-2: its echoes drift without clicks (" + juce::String (drift, 0) + " dB over ten seconds)");
        for (int m = 0; m < 8; ++m)
        {
            auto tail = [m] (float time)
            {
                auto k = defaultsFor ("bossrv6"); k[3] = pe::rotaryValue (m, 8); k[2] = time; k[0] = 0.833f;
                const auto o = play ("bossrv6", k, 5.0, [] (int i) { return i < 4800 ? pluck (i) : 0.0f; });
                return std::pair { dbRms (o, 0, 0.3, 0.6), m == 0 ? dbRms (o, 0, 0.8, 1.2) : dbRms (o, 0, 3.0, 4.0) };
            };
            const auto a = tail (0.1f), b = tail (0.9f);
            check (b.second > a.second + 10.0f && b.first > -60.0f && b.second < b.first, "RV-6 " + pe::getPedalTypes()[(size_t) pe::findPedalType ("bossrv6")].info.knobs[3].rotaryNames[(size_t) m]
                   + ": TIME lengthens it (" + juce::String (a.second, 0) + " -> " + juce::String (b.second, 0) + " dBFS later on, " + juce::String (b.first, 0) + " at first)");
        }
        auto k = defaultsFor ("bossrv6"); k[0] = 0.833f; k[2] = 1.0f;
        for (int m : { 4, 6, 7 })
        {
            k[3] = pe::rotaryValue (m, 8); k[2] = 1.0f;
            const auto o = play ("bossrv6", k, 20.0, [] (int i) { return pluck (i); });
            check (allFiniteIn (o) && o.getMagnitude (0, o.getNumSamples()) < 4.0f, "RV-6 mode " + juce::String (m) + ": stays put over 20 s of playing at full TIME (peak " + juce::String (o.getMagnitude (0, o.getNumSamples()), 2) + ")");
        }
        k = defaultsFor ("bosste2"); k[0] = 0.8f;
        const auto free_ = play ("bosste2", k, 6.0, [] (int i) { return i < 9600 ? pluck (i) : 0.0f; });
        check (dbRms (free_, 0, 0.4, 0.8) > -50.0f && dbRms (free_, 0, 5.0, 6.0) < dbRms (free_, 0, 0.4, 0.8) - 15.0f, "TE-2: blooms and fades (" + juce::String (dbRms (free_, 0, 0.4, 0.8), 1) + " -> " + juce::String (dbRms (free_, 0, 5.0, 6.0), 1) + " dBFS)");
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType ("bosste2")].create();
        pedal->prepare (48000.0, 512, 2);
        juce::AudioBuffer<float> b (2, 48000 * 8);
        for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, i < 38400 ? pluck (i) : 0.0f);
        for (int s = 0; s < b.getNumSamples(); s += 512)
        { k[5] = s > 36000 ? 1.0f : 0.0f; juce::dsp::AudioBlock<float> blk (b); pedal->process (blk.getSubBlock ((size_t) s, (size_t) juce::jmin (512, b.getNumSamples() - s)), k); }
        check (std::abs (dbRms (b, 0, 7.0, 8.0) - dbRms (b, 0, 2.0, 3.0)) < 3.0f && dbRms (b, 0, 7.0, 8.0) > -50.0f, "TE-2: HOLD freezes it (" + juce::String (dbRms (b, 0, 2.0, 3.0), 1) + " -> " + juce::String (dbRms (b, 0, 7.0, 8.0), 1) + " dBFS)");
    }
    if (part == 2)
    {
        std::cout << "Boss PS-2, MO-2, DF-2, MZ-2\n";
        auto k = defaultsFor ("bossps2"); k[0] = 1.0f; k[1] = 0.0f;
        for (auto [mode, fine, hz] : { std::tuple { 4, 0.5f, 880.0 }, { 5, 0.5f, 220.0 }, { 3, 0.5f + 7.0f / 24.0f, 659.3 } })
        {
            k[3] = pe::rotaryValue (mode, 6); k[2] = fine;
            const auto o = play ("bossps2", k, 2.0, [] (int i) { return sine (i, 440.0, 0.2); });
            double best = -200.0; for (double f = hz * 0.94; f < hz * 1.06; f *= 1.002) best = juce::jmax (best, toneDb (o, 0, 24000, 96000, f));
            check (best > toneDb (o, 0, 24000, 96000, 440.0) + 12.0, "PS-2 mode " + juce::String (mode + 1) + ": 440 becomes " + juce::String (hz, 0) + " Hz");
        }
        k[3] = pe::rotaryValue (2, 6); k[2] = 1.0f;
        check (std::abs (echoMs (play ("bossps2", k, 2.3, click), 0, 500.0, 2300.0) - 2000.0) < 3.0, "PS-2: two seconds of delay in mode 3");
        for (int m = 0; m < 3; ++m)
        {
            k = defaultsFor ("bossmo2"); k[0] = 1.0f; k[2] = 0.0f; k[3] = 0.5f * (float) m; k[1] = 1.0f;
            const auto o = play ("bossmo2", k, 1.5, [] (int i) { return sine (i, 220.0, 0.1) + sine (i, 277.2, 0.1); }); // a third
            const auto note = juce::jmax (toneDb (o, 0, 24000, 72000, 440.0), toneDb (o, 0, 24000, 72000, 554.4)), wrong = toneDb (o, 0, 24000, 72000, 497.2);
            check (note > wrong + 15.0, "MO-2 mode " + juce::String (m + 1) + ": both notes go up an octave cleanly (" + juce::String (note, 1) + " dB, their sum tone " + juce::String (wrong, 1) + ")");
            std::cout << "        level at BALANCE full: " << dbRms (o, 0, 0.5, 1.5) << " dBFS for " << juce::Decibels::gainToDecibels (0.1) << " in; 660 Hz " << toneDb (o, 0, 24000, 72000, 660.0) << ", 880 Hz " << toneDb (o, 0, 24000, 72000, 880.0) << "\n";
        }
        {
            auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType ("bossdf2")].create();
            pedal->prepare (48000.0, 512, 2);
            k = defaultsFor ("bossdf2"); k[3] = 0.0f;
            juce::AudioBuffer<float> b (2, 48000 * 5);
            for (int i = 0; i < b.getNumSamples(); ++i) for (int c = 0; c < 2; ++c) b.setSample (c, i, sine (i, 196.0, 0.2 * std::exp (-i / 24000.0)));
            for (int s = 0; s < b.getNumSamples(); s += 512)
            { k[4] = s > 24000 && s < 192000 ? 1.0f : 0.0f; juce::dsp::AudioBlock<float> blk (b); pedal->process (blk.getSubBlock ((size_t) s, (size_t) juce::jmin (512, b.getNumSamples() - s)), k); }
            check (toneDb (b, 0, 144000, 182400, 196.0) > -30.0, "DF-2: FEEDBACK holds the note (" + juce::String (toneDb (b, 0, 144000, 182400, 196.0), 1) + " dB at 196 Hz, 3 s on)");
            check (dbRms (b, 0, 4.4, 5.0) < dbRms (b, 0, 3.0, 3.8) - 12.0f, "DF-2: let go and it stops");
        }
        {
            k = defaultsFor ("bossmz2"); k[4] = 1.0f; k[3] = 0.0f;
            check (side (play ("bossmz2", k, 0.5, [] (int i) { return pluck (i); }), 2400, 24000) < 1e-5f, "MZ-2: SINGLE is the same on both sides");
            k[3] = pe::rotaryValue (3, 6);
            check (side (play ("bossmz2", k, 0.5, [] (int i) { return pluck (i); }), 2400, 24000) > 0.01f, "MZ-2: DOUBLING spreads in stereo");
        }
    }
}

/** Every pedal: level at its defaults, silence, extremes of every control, CPU. */
static void everyPedal (const juce::String& id)
{
    const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
    const auto dry = runPedal ("cleanboost", [] { K z {}; z.fill (0.0f); return z; }(), 2.0, [] (int i) { return pluck (i); });
    auto k = defaultsFor (id);
    const auto out = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
    const auto db = juce::Decibels::gainToDecibels (rmsOf (out, 0, 4800, 96000) / rmsOf (dry, 0, 4800, 96000));
    check (allFiniteIn (out) && db > -6.0f && db < 6.0f, info.name + ": default level " + juce::String (db, 1) + " dB re dry");
    for (size_t c = 0; c < info.knobs.size(); ++c)
        if (info.knobs[c].name == "Waza")
        {
            auto kk = k; kk[c] = 1.0f;
            const auto w = runPedal (id, kk, 2.0, [] (int i) { return pluck (i); });
            double diff = 0.0, ref = 0.0;
            for (int i = 4800; i < 96000; ++i) diff += juce::square ((double) w.getSample (0, i) - out.getSample (0, i)), ref += juce::square ((double) out.getSample (0, i));
            const auto wdb = juce::Decibels::gainToDecibels (rmsOf (w, 0, 4800, 96000) / rmsOf (out, 0, 4800, 96000));
            check (allFiniteIn (w) && diff / ref > 0.01 && std::abs (wdb) < 5.0f, info.name + ": the Waza switch changes the sound (" + juce::String (10.0 * std::log10 (diff / ref), 1) + " dB difference), not the volume (" + juce::String (wdb, 1) + " dB)");
        }
    const auto idle = runPedal (id, k, 0.5, [] (int) { return 0.0f; });
    check (rmsOf (idle, 0, 0, 24000) < 1.0e-3f, info.name + ": quiet with no input (" + juce::String (juce::Decibels::gainToDecibels (rmsOf (idle, 0, 0, 24000), -200.0f), 1) + " dBFS)");
    bool ok = true;
    for (size_t c = 0; c < info.knobs.size(); ++c)
    {
        const auto n = info.knobs[c].rotaryNames.empty() ? 2 : (int) info.knobs[c].rotaryNames.size();
        for (int p = 0; p < n; ++p)
        {
            auto kk = k; kk[c] = pe::rotaryValue (p, n);
            const auto o = runPedal (id, kk, 0.3, [] (int i) { return 0.95f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
            if (! allFiniteIn (o)) { ok = false; std::cout << "        too big or not finite: " << info.knobs[c].name << " at " << p << "\n"; }
        }
    }
    {
        // everything at full, then everything changing at once while playing, at another rate and block size
        K full {}; full.fill (1.0f);
        ok = ok && allFiniteIn (runPedal (id, full, 1.0, [] (int i) { return pluck (i); }));
        auto pedal = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create();
        pedal->prepare (96000.0, 64, 1);
        juce::AudioBuffer<float> b (1, 64);
        juce::Random r (3);
        for (int n = 0; n < 900 && ok; ++n)
        {
            K kk {};
            for (auto& v : kk) v = r.nextFloat();
            for (int i = 0; i < 64; ++i) b.setSample (0, i, pluck (n * 32 + i / 2));
            juce::dsp::AudioBlock<float> blk (b);
            pedal->process (blk, n % 30 < 15 ? k : kk);
            ok = allFiniteIn (b);
        }
    }
    check (ok, info.name + ": finite at every extreme, everything full, and with every control jumping (96 kHz, mono)");
    const auto start = juce::Time::getMillisecondCounterHiRes();
    runPedal (id, k, 5.0, [] (int i) { return pluck (i); });
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    check (ms < 1500.0, info.name + ": CPU " + juce::String (ms / 50.0, 1) + "% of one core");
}
} // namespace bosstests

static void bossCompactTests (int chunk, int chunks)
{
    std::vector<std::function<void()>> jobs { bosstests::drives, bosstests::buckets, bosstests::motion, bosstests::filters,
                                              [] { bosstests::digital (0); }, [] { bosstests::digital (1); }, [] { bosstests::digital (2); } };
    for (auto* id : { "bossbd2", "bossds1", "bossmt2", "bossfz5", "bossdf2", "bossmz2", "bossce2", "bossdc2", "bossvb2", "bossbf3", "bosstr2",
                      "bosspn2", "bosssl2", "bossdm2", "bossdd8", "bosste2", "bossrv6", "bossps2", "bossmo2", "bosstw1", "bossaw3", "bossac3" })
        jobs.push_back ([id] { bosstests::everyPedal (id); });
    for (size_t i = (size_t) chunk; i < jobs.size(); i += (size_t) chunks)
        jobs[i]();
}
