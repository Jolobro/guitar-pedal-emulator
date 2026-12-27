// Tests for the vintage EHX modulation pedals (Small Stone, Bad Stone, Small Clone, Echoflanger).
// Included by EngineTests.cpp after its helpers (runPedal, rmsOf, pluck, ...).

#include "../Source/Pedals/EHXBadStone.h"
#include "../Source/Pedals/EHXEchoflanger.h"
#include "../Source/Pedals/EHXSmallClone.h"
#include "../Source/Pedals/EHXSmallStone.h"

namespace ehxtest
{
/** Level (dB) of a sine at hz through the pedal, measured over the second half of the run. */
inline float sineDb (const juce::String& id, const pe::KnobValues& k, double hz, float amp, double seconds = 2.0)
{
    const auto o = runPedal (id, k, seconds, [=] (int i) { return amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0); });
    const int n = o.getNumSamples();
    return juce::Decibels::gainToDecibels (rmsOf (o, 0, n / 2, n) / (amp / std::sqrt (2.0f)));
}

/** Spread (max - min, dB) of a sine's short-term level over the run: how much the sweep moves it. */
inline float sweepSpreadDb (const juce::String& id, const pe::KnobValues& k, double hz, double seconds = 3.0)
{
    const auto o = runPedal (id, k, seconds, [=] (int i) { return 0.1f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * hz * i / 48000.0); });
    float lo = 1e9f, hi = -1e9f;
    for (int s = 24000; s + 2400 <= o.getNumSamples(); s += 1200)
    {
        const auto db = juce::Decibels::gainToDecibels (rmsOf (o, 0, s, s + 2400) + 1e-9f);
        lo = std::min (lo, db);
        hi = std::max (hi, db);
    }
    return hi - lo;
}

/** Delay (ms) of the strongest echo of a click, searched between fromMs and toMs. */
inline double echoMs (const juce::String& id, const pe::KnobValues& k, double fromMs, double toMs)
{
    const auto o = runPedal (id, k, 0.6, [] (int i) { return i == 4800 ? 1.0f : 0.0f; });
    int best = 0;
    float bestV = 0.0f;
    for (int i = 4800 + (int) (fromMs * 48.0); i < 4800 + (int) (toMs * 48.0) && i < o.getNumSamples(); ++i)
        if (std::abs (o.getSample (0, i)) > bestV)
            bestV = std::abs (o.getSample (0, i)), best = i;
    return (best - 4800) / 48.0;
}
} // namespace ehxtest

static void ehxModulationTests()
{
    using namespace ehxtest;
    std::cout << "EHX Small Stone / Bad Stone / Small Clone / Echoflanger\n";
    const juce::StringArray ids { "ehxsmallstone", "ehxbadstone", "ehxsmallclone", "ehxechoflanger" };
    const auto dryPluck = runPedal ("cleanboost", [] { pe::KnobValues k {}; k.fill (0.0f); return k; }(), 2.0, [] (int i) { return pluck (i); });
    const auto dryRms = rmsOf (dryPluck, 0, 4800, dryPluck.getNumSamples());

    for (auto& id : ids)
    {
        const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (id)].info;
        const auto k = defaultsFor (id);
        const auto out = runPedal (id, k, 2.0, [] (int i) { return pluck (i); });
        const auto db = juce::Decibels::gainToDecibels (rmsOf (out, 0, 4800, out.getNumSamples()) / dryRms);
        check (allFiniteIn (out) && db > -8.0f && db < 8.0f, info.name + ": default level " + juce::String (db, 1) + " dB re dry");

        bool ok = true;
        for (size_t c = 0; c < info.knobs.size(); ++c)
        {
            const auto positions = info.knobs[c].rotaryNames.empty() ? 2 : (int) info.knobs[c].rotaryNames.size();
            for (int pos = 0; pos < positions; ++pos)
            {
                // every control at both ends with everything else at its maximum, full-scale input
                auto kk = defaultsFor (id);
                for (size_t o = 0; o < info.knobs.size(); ++o)
                    if (info.knobs[o].rotaryNames.empty())
                        kk[o] = 1.0f;
                kk[c] = info.knobs[c].rotaryNames.empty() ? (float) pos : pe::rotaryValue (pos, positions);
                const auto o = runPedal (id, kk, 0.5, [] (int i) { return 0.95f * std::sin (0.07f * (float) i) * (i % 9000 < 4500 ? 1.0f : 0.05f); });
                if (! allFiniteIn (o) || o.getMagnitude (0, 0, o.getNumSamples()) > 8.0f)
                {
                    ok = false;
                    std::cout << "        non-finite/huge with control " << info.knobs[c].name << " at " << pos << "\n";
                }
            }
        }
        check (ok, info.name + ": finite and bounded at every control extreme with a full-scale input");

        const auto start = juce::Time::getMillisecondCounterHiRes();
        runPedal (id, k, 10.0, [] (int i) { return pluck (i); });
        const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
        check (ms < 1500.0, info.name + ": CPU, 10 s took " + juce::String (ms, 0) + " ms (" + juce::String (ms / 100.0, 1) + "% of one core)");
    }

    // ---- Small Stone
    {
        const juce::String id = "ehxsmallstone";
        auto k = defaultsFor (id);
        k[0] = 0.6f;
        const auto spread = sweepSpreadDb (id, k, 700.0);
        check (spread > 10.0f, "Small Stone: the sweep moves notches through 700 Hz (" + juce::String (spread, 1) + " dB spread)");
        const auto off = sineDb (id, k, 300.0, 0.1f, 1.0);
        auto kc = k; kc[1] = 1.0f;
        const auto spreadC = sweepSpreadDb (id, kc, 1500.0);
        check (spreadC > spread, "Small Stone: Color makes the sweep more pronounced (" + juce::String (spreadC, 1) + " dB spread at 1.5 kHz)");
        const auto on = sineDb (id, kc, 300.0, 0.1f, 1.0);
        std::cout << "        Small Stone level at 300 Hz: Color off " << juce::String (off, 1) << " dB, on " << juce::String (on, 1) << " dB\n";
        check (std::abs (pe::ehx::SmallStoneCircuit::rateHz (0.0f, false) - 0.15) < 0.01 && pe::ehx::SmallStoneCircuit::rateHz (1.0f, false) > 6.0,
               "Small Stone: Rate spans 0.15..7 Hz");
    }

    // ---- Bad Stone
    {
        const juce::String id = "ehxbadstone";
        // Manual mode: a fixed comb; Manual Shift moves the notches (a 1 kHz tone changes level)
        auto k = defaultsFor (id);
        k[3] = 0.0f; k[1] = 0.0f;
        k[2] = 0.0f; const auto a = sineDb (id, k, 1000.0, 0.1f, 0.5);
        k[2] = 0.5f; const auto b = sineDb (id, k, 1000.0, 0.1f, 0.5);
        k[2] = 1.0f; const auto c = sineDb (id, k, 1000.0, 0.1f, 0.5);
        check (std::max ({ a, b, c }) - std::min ({ a, b, c }) > 10.0f,
               "Bad Stone: Manual Shift moves the notches (1 kHz at " + juce::String (a, 1) + " / " + juce::String (b, 1) + " / " + juce::String (c, 1) + " dB)");
        // Auto mode sweeps
        auto ka = defaultsFor (id);
        ka[0] = 0.6f;
        const auto spread = sweepSpreadDb (id, ka, 1000.0);
        check (spread > 10.0f, "Bad Stone: Auto sweeps (" + juce::String (spread, 1) + " dB spread at 1 kHz)");
        // more Feedback = sharper peaks: the loudest point of a static comb rises
        auto kf = defaultsFor (id);
        kf[3] = 0.0f; kf[2] = 0.5f;
        float peak0 = -100.0f, peak1 = -100.0f;
        for (double f = 200.0; f < 6000.0; f *= 1.12)
        {
            kf[1] = 0.0f; peak0 = std::max (peak0, sineDb (id, kf, f, 0.05f, 0.4));
            kf[1] = 1.0f; peak1 = std::max (peak1, sineDb (id, kf, f, 0.05f, 0.4));
        }
        check (peak1 - peak0 > 2.0f, "Bad Stone: Feedback adds resonant peaks (" + juce::String (peak0, 1) + " -> " + juce::String (peak1, 1) + " dB)");
        check (std::abs (pe::ehx::BadStoneCircuit::rateHz (1.0f) - 15.4) < 0.5 && pe::ehx::BadStoneCircuit::rateHz (0.0f) < 0.2,
               "Bad Stone: Rate spans 0.18..15 Hz (" + juce::String (pe::ehx::BadStoneCircuit::rateHz (0.0f), 2) + ".." + juce::String (pe::ehx::BadStoneCircuit::rateHz (1.0f), 1) + ")");
    }

    // ---- Small Clone
    {
        const juce::String id = "ehxsmallclone";
        auto k = defaultsFor (id);
        k[0] = 0.0f; // slowest, so the click sees one delay
        const auto d = echoMs (id, k, 2.0, 20.0);
        check (d > 4.0 && d < 9.0, "Small Clone: delay ~6 ms (" + juce::String (d, 2) + " ms)");
        // (still at the slowest: any faster, Deep runs through several notches in one of the 50 ms this measures over)
        const auto shallow = sweepSpreadDb (id, k, 2000.0);
        k[1] = 1.0f;
        const auto deep = sweepSpreadDb (id, k, 2000.0);
        check (shallow > 6.0f && deep > 6.0f, "Small Clone: chorus moves the comb (Shallow " + juce::String (shallow, 1) + ", Deep " + juce::String (deep, 1) + " dB spread at 2 kHz)");

        // the LFO, against the MN3007 schematic: its speed, how far the delay goes, and how much that bends the pitch
        using SC = pe::ehx::SmallCloneCircuit;
        check (std::abs (SC::rateHz (0.0) - 0.42) < 0.03 && std::abs (SC::rateHz (1.0) - 9.4) < 0.3, "Small Clone: Rate spans 0.42..9.4 Hz (" + juce::String (SC::rateHz (0.0), 2) + ".." + juce::String (SC::rateHz (1.0), 1) + ")");
        for (bool up : { false, true })
        {
            SC c;
            c.prepare (48000.0);
            c.setControls (0.25, up);
            c.reset();
            double lo = 1.0, hi = 0.0, bend = 0.0, last = 0.0;
            int first = 0, latest = 0, rounds = 0;
            const auto middle = up ? 0.0098 : 0.0080;
            for (int i = 0; i < 48000 * 6; ++i)
            {
                c.process (0.0);
                const auto now = c.delayNow();
                if (i > 48000)
                {
                    lo = std::min (lo, now); hi = std::max (hi, now);
                    bend = std::max (bend, 1200.0 * std::log2 (1.0 + std::abs (now - last) * 48000.0));
                    if (last < middle && now >= middle) { if (first == 0) first = i; else ++rounds; latest = i; }
                }
                last = now;
            }
            const auto hz = rounds / ((latest - first) / 48000.0);
            check (std::abs (hz / SC::rateHz (0.25) - 1.0) < 0.03, "Small Clone " + juce::String (up ? "Deep" : "Shallow") + ": the LFO runs at the speed the knob shows (" + juce::String (hz, 2) + " Hz)");
            check (up ? lo > 0.0075 && lo < 0.0082 && hi > 0.0115 && hi < 0.0125 && bend < 40.0 : lo > 0.0073 && hi < 0.0088 && hi - lo > 0.0007 && bend < 10.0,
                   "Small Clone " + juce::String (up ? "Deep" : "Shallow") + ": " + juce::String (lo * 1000.0, 1) + ".." + juce::String (hi * 1000.0, 1) + " ms, " + juce::String (bend, 0) + " cents at most");
        }
    }

    // ---- Echoflanger
    {
        const juce::String id = "ehxechoflanger";
        using EF = pe::EHXEchoflanger;
        auto k = defaultsFor (id);
        k[EF::feedback] = 0.0f;
        k[EF::mode] = pe::rotaryValue (EF::slapBackPos, EF::numModes); // Slap Back
        k[EF::tune] = 0.0f; const auto s0 = echoMs (id, k, 10.0, 200.0);
        k[EF::tune] = 1.0f; const auto s1 = echoMs (id, k, 10.0, 200.0);
        check (s0 > 25.0 && s0 < 35.0 && s1 > 100.0 && s1 < 120.0, "Echoflanger: Slap Back Tune 30..110 ms (" + juce::String (s0, 1) + " / " + juce::String (s1, 1) + " ms)");
        k[EF::mode] = pe::rotaryValue (3, EF::numModes); k[EF::tune] = 0.5f; k[EF::width] = 0.0f;
        const auto ch = echoMs (id, k, 2.0, 60.0);
        check (ch > 11.0 && ch < 15.0, "Echoflanger: Chorus mid-Tune ~13 ms (" + juce::String (ch, 1) + " ms)");
        // Filter Matrix doesn't move; Flange does
        auto kf = defaultsFor (id);
        kf[EF::mode] = pe::rotaryValue (0, EF::numModes); kf[EF::rate] = 0.7f;
        const auto fm = sweepSpreadDb (id, kf, 1500.0);
        kf[EF::mode] = pe::rotaryValue (1, EF::numModes);
        const auto fl = sweepSpreadDb (id, kf, 1500.0);
        check (fm < 1.0f && fl > 10.0f, "Echoflanger: Filter Matrix is static (" + juce::String (fm, 1) + " dB), Flange sweeps (" + juce::String (fl, 1) + " dB)");
        // Chorus + Flange: between the two (mid-Tune ~6 ms), sweeps, bounded at full Feedback
        kf[EF::mode] = pe::rotaryValue (2, EF::numModes); kf[EF::rate] = 0.35f; kf[EF::tune] = 0.0f;
        const auto cf = sweepSpreadDb (id, kf, 1500.0);
        kf[EF::rate] = 0.7f; kf[EF::tune] = 0.5f;
        check (cf > 6.0f, "Echoflanger: Chorus + Flange sweeps (" + juce::String (cf, 1) + " dB)");
        {
            auto kc = defaultsFor (id);
            kc[EF::mode] = pe::rotaryValue (2, EF::numModes); kc[EF::feedback] = 0.0f; kc[EF::width] = 0.0f; kc[EF::tune] = 0.5f;
            const auto cfMs = echoMs (id, kc, 2.0, 40.0);
            check (cfMs > 5.0 && cfMs < 7.5, "Echoflanger: Chorus + Flange mid-Tune ~6 ms (" + juce::String (cfMs, 1) + " ms)");
            kc[EF::feedback] = 1.0f;
            const auto o = runPedal (id, kc, 2.0, [] (int i) { return i < 2400 ? 0.3f * std::sin (0.2f * (float) i) : 0.0f; });
            check (allFiniteIn (o) && o.getMagnitude (0, 0, o.getNumSamples()) < 3.0f, "Echoflanger: Chorus + Flange full Feedback bounded");
        }
        // Blend off = wet only: no comb when static (the delayed copy alone is flat)
        kf[EF::mode] = pe::rotaryValue (0, EF::numModes); kf[EF::feedback] = 0.0f;
        float lo = 100.0f, hi = -100.0f;
        kf[EF::blend] = 0.0f;
        for (double f = 300.0; f < 3000.0; f *= 1.07)
        {
            const auto v = sineDb (id, kf, f, 0.1f, 0.3);
            lo = std::min (lo, v); hi = std::max (hi, v);
        }
        check (hi - lo < 3.0f, "Echoflanger: Blend off has no comb (" + juce::String (hi - lo, 1) + " dB ripple 300 Hz..3 kHz)");
        // full Feedback in Flange can squeal, but stays bounded
        auto ko = defaultsFor (id);
        ko[EF::feedback] = 1.0f; ko[EF::mode] = pe::rotaryValue (0, EF::numModes);
        const auto o = runPedal (id, ko, 2.0, [] (int i) { return i < 2400 ? 0.3f * std::sin (0.2f * (float) i) : 0.0f; });
        check (allFiniteIn (o) && o.getMagnitude (0, 0, o.getNumSamples()) < 3.0f, "Echoflanger: full Feedback stays bounded (peak "
               + juce::String (o.getMagnitude (0, 0, o.getNumSamples()), 2) + " V)");
    }
}
