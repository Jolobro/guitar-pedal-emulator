// Mantic Flex Pro tests. Included by EngineTests.cpp (uses its helpers).

static void flexProTests()
{
    std::cout << "Mantic Flex Pro\n";
    using M = pe::flexpro::Model;
    using K = M::Knob;
    const juce::String id = "manticflexpro";
    const double twoPi = 2.0 * juce::MathConstants<double>::pi;
    const auto base = defaultsFor (id);

    // the VCO's pitch, averaged over each 10 ms, for a held note (0.15 V and harmonics) that stops at `stop` seconds
    auto pitch = [&] (const pe::KnobValues& k, double f0, double seconds, double stop = 1e9)
    {
        M m;
        m.prepare (192000.0);
        m.setControls (k);
        m.reset();
        std::vector<double> track;
        double sum = 0.0;
        for (int i = 0; i < (int) (seconds * 192000.0); ++i)
        {
            const auto t = i / 192000.0;
            m.process (t < stop ? 0.15 * (std::sin (twoPi * f0 * t) + 0.5 * std::sin (twoPi * 2.0 * f0 * t + 0.4) + 0.3 * std::sin (twoPi * 3.0 * f0 * t + 1.0)) : 0.0);
            sum += m.vcoHz();
            if ((i + 1) % 1920 == 0)
            {
                track.push_back (sum / 1920.0);
                sum = 0.0;
            }
        }
        return track;
    };
    auto range = [] (const std::vector<double>& t, size_t from)
    {
        double lo = 1e9, hi = 0.0, sum = 0.0;
        for (size_t i = from; i < t.size(); ++i)
            lo = std::min (lo, t[i]), hi = std::max (hi, t[i]), sum += t[i];
        return std::array<double, 3> { lo, hi, sum / (double) (t.size() - from) };
    };
    auto hz = [] (double v) { return juce::String (v, 1); };

    // default settings: in tune over the neck
    for (double f : { 82.41, 110.0, 196.0, 293.66, 659.26, 1046.5 })
    {
        const auto r = range (pitch (base, f, 1.5), 70);
        check (std::abs (r[2] / f - 1.0) < 0.01 && r[1] / r[0] < 1.06, "Flex Pro: default tracks " + hz (f) + " Hz (" + hz (r[0]) + " - " + hz (r[1]) + ")");
    }
    for (double f : { 110.0, 440.0 }) // and with both toggles up
    {
        auto k = base;
        k[K::decay] = k[K::attack] = 1.0f;
        const auto r = range (pitch (k, f, 2.5), 150);
        check (std::abs (r[2] / f - 1.0) < 0.01 && r[1] / r[0] < 1.06, "Flex Pro: $ and & up still track " + hz (f) + " Hz (" + hz (r[0]) + " - " + hz (r[1]) + ")");
    }
    // the review's walk through a D at the 12th fret of the D string
    {
        auto k = base;
        k[K::focus] = k[K::pump] = 0.0f;
        const auto down = range (pitch (k, 293.66, 2.0), 70);
        check (std::abs (down[2] / 146.83 - 1.0) < 0.03, "Flex Pro: Focus and Pump down = an octave below (" + hz (down[2]) + " Hz)");
        auto siren = [&] (float pump)
        {
            k[K::pump] = pump;
            const auto t = pitch (k, 293.66, 5.0);
            const auto r = range (t, 100);
            int cycles = 0;
            bool above = false;
            for (size_t i = 100; i < t.size(); ++i)
            {
                const bool now = above ? t[i] > 285.0 : t[i] > 302.0;
                cycles += now && ! above;
                above = now;
            }
            return std::pair { r[1] / r[0], cycles / 4.0 };
        };
        const auto mid = siren (0.6f), full = siren (1.0f);
        check (mid.first > 1.4 && full.first > 1.2, "Flex Pro: Pump up = a siren (swing x" + juce::String (mid.first, 2) + " at 6, x" + juce::String (full.first, 2) + " at 10)");
        check (full.second < 0.6 * mid.second && full.second > 0.5, "Flex Pro: the siren is slower at full Pump (" + hz (mid.second) + " -> " + hz (full.second) + " Hz)");
        k[K::focus] = 0.65f;
        const auto steady = range (pitch (k, 293.66, 3.0), 150);
        check (steady[1] / steady[0] < 1.1, "Flex Pro: Focus up steadies it");
    }
    // the divebomb after the note stops; $ makes it longer, & slows the start
    {
        auto dive = [&] (float pump, float decay)
        {
            auto k = base;
            k[K::pump] = pump;
            k[K::decay] = decay;
            const auto t = pitch (k, 293.66, 9.0, 1.5);
            size_t i = 150;
            while (i < t.size() && t[i] > 20.0)
                ++i;
            return 0.01 * (double) (i - 150);
        };
        const auto a = dive (0.55f, 0.0f), b = dive (0.55f, 1.0f), c = dive (1.0f, 0.0f);
        check (b > 2.0 * a && c > 2.0 * a && b < 7.0, "Flex Pro: dives when the note stops (" + juce::String (a, 2) + " s; $ up " + juce::String (b, 2) + " s; Pump 10 " + juce::String (c, 2) + " s)");
        auto rise = [&] (float attack)
        {
            auto k = base;
            k[K::attack] = attack;
            const auto t = pitch (k, 293.66, 3.0);
            size_t i = 0;
            while (i < t.size() && t[i] < 280.0)
                ++i;
            return 0.01 * (double) i;
        };
        const auto fast = rise (0.0f), slow = rise (1.0f);
        check (slow > fast + 0.02 && slow < 1.0, "Flex Pro: & up is a slower attack (" + juce::String (fast, 2) + " -> " + juce::String (slow, 2) + " s)");
    }
    // FILTER: the low range can't reach a high note, the high one can
    {
        auto k = base;
        k[K::filter] = 0.0f;
        const auto low = range (pitch (k, 1046.5, 1.5), 70);
        k[K::filter] = 1.0f;
        const auto high = range (pitch (k, 1046.5, 1.5), 70);
        check (low[2] < 720.0 && std::abs (high[2] / 1046.5 - 1.0) < 0.02, "Flex Pro: Filter sets the VCO's range (" + hz (low[2]) + " / " + hz (high[2]) + " Hz for a 1046 Hz note)");
    }
    // LFO: octaves either side of the note
    {
        auto k = base;
        k[K::lfo] = 1.0f;
        k[K::rate] = 0.4f;
        k[K::pump] = 0.4f;
        const auto t = pitch (k, 293.66, 8.0);
        int up = 0, same = 0, down = 0;
        for (double v : t)
        {
            up += std::abs (v / 587.3 - 1.0) < 0.03;
            same += std::abs (v / 293.66 - 1.0) < 0.03;
            down += std::abs (v / 146.83 - 1.0) < 0.03;
        }
        check (up > 40 && same > 40 && down > 40, "Flex Pro: the LFO jumps octaves (10 ms steps up / at / below the note: " + juce::String (up) + " / " + juce::String (same) + " / " + juce::String (down) + ")");
    }
    // Mix and level
    {
        auto k = base;
        k[K::mix] = 0.0f;
        const auto thd = fairfieldThd (id, k, 0.2f);
        check (thd < -80.0f, "Flex Pro: Mix down is the clean signal (" + hz (thd) + " dB THD)");
        const auto o = runPedal (id, base, 2.0, [] (int i) { return pluck (i); });
        double in = 0.0;
        for (int i = 48000; i < 96000; ++i)
            in += pluck (i) * pluck (i);
        const auto gain = juce::Decibels::gainToDecibels (rmsOf (o, 0, 48000, 96000) / std::sqrt (in / 48000.0));
        check (std::abs (gain) < 9.0, "Flex Pro: default level near unity on plucked notes (" + hz (gain) + " dB)");
        const auto quiet = runPedal (id, base, 2.0, [] (int) { return 0.0f; });
        const auto tail = runPedal (id, base, 4.0, [] (int i) { return i < 24000 ? pluck (i) : 0.0f; });
        check (rmsOf (quiet, 0, 0, 96000) < 1e-3f || rmsOf (quiet, 0, 48000, 96000) < 1e-4f, "Flex Pro: silent with no input");
        check (rmsOf (tail, 0, 144000, 192000) < 1e-4f, "Flex Pro: silent again after the dive");
    }
    // every corner, and CPU
    {
        const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
        bool ok = true;
        float peak = 0.0f;
        for (int bits = 0; bits < (1 << (int) info.knobs.size()); ++bits)
        {
            pe::KnobValues k {};
            for (size_t i = 0; i < info.knobs.size(); ++i)
                k[i] = (bits >> i) & 1 ? 1.0f : 0.0f;
            const auto b = runPedal (id, k, 0.25, [] (int i) { return 0.95f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
            ok = ok && allFiniteIn (b);
            peak = juce::jmax (peak, b.getMagnitude (0, b.getNumSamples()));
        }
        check (ok && peak < 8.0f, "Flex Pro: stable at every corner of its controls (peak " + juce::String (peak, 2) + ")");
        const auto start = juce::Time::getMillisecondCounterHiRes();
        runPedal (id, base, 2.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        check (ms < 200.0, "Flex Pro: CPU, 2 s took " + juce::String (ms, 0) + " ms");
    }
}
