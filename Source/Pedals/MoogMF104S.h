#pragma once

// Moogerfooger MF-104S Analog Delay.
//
//   in - DRIVE -+--------------------------------------------- MIX - OUTPUT - out
//               +-(+)- low-pass - bucket brigade - low-pass -+-^
//                  ^------------- FEEDBACK ------------------+     LFO -> clock
//
// From the manuals: TIME 40-400 ms (SHORT) and 80-800 ms (LONG), the same buckets clocked at half
// the speed, so flipping RANGE shifts what's inside by an octave and LONG is darker (the old-style
// tone filters at about 3 kHz and 1.7 kHz); FEEDBACK repeats forever at about 8 and swells into
// oscillation above it; LFO 0.05-50 Hz with six shapes; AMOUNT narrows TIME's travel as it widens the
// sweep, about two octaves at 9. TIME SYNC picks note lengths (RANGE doubles them, and anything
// past the line's limit is halved until it fits).
// Guesses: filter slopes (four poles in all), the buckets' clipping level.

#include "MoogerParts.h"

namespace pe
{
namespace moog104
{
class Model
{
public:
    static constexpr int controlInterval = 16;
    static constexpr bool alwaysUpdate = false;
    enum Knob { time, range, feedback, drive, output, mix, wave, lfoRate, amount, timeSync, lfoSync };

    static double delaySeconds (double v, bool isLong) noexcept { return mf::expRange (v, 0.04, 0.4) * (isLong ? 2.0 : 1.0); }
    static double lfoHz (double v) noexcept { return mf::expRange (v, 0.05, 50.0); }
    static double syncedSeconds (double v, bool isLong, double bpm) noexcept
    {
        auto t = mf::divisionSeconds (mf::pickDivision (mf::timeDivisions, v).clocks, bpm) * (isLong ? 2.0 : 1.0);
        while (t > (isLong ? 0.8001 : 0.4001))
            t *= 0.5;
        return t;
    }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        lfo.prepare (fs);
        line.prepare (fs, 0.85);
        coupling.setHz (25.0, fs);
        setFilters();
        reset();
    }
    void reset()
    {
        input.reset();
        lfo.reset();
        line.reset();
        before.reset();
        after.reset();
        coupling.reset();
        returned = beat = 0.0;
        noise.state = 333u;
    }
    void setTempo (double newBpm) noexcept { bpm = newBpm; updateTimes(); }
    void setControls (const KnobValues& k)
    {
        gain = mf::levelGain (k[drive]);
        out = mf::levelGain (k[output]);
        wet = k[mix];
        loop = 1.03 * std::pow (k[feedback] / 0.8, 1.3);
        timeKnob = k[time];
        rateKnob = k[lfoRate];
        depth = k[amount];
        shape = rotaryIndex (k[wave], 6);
        timeSynced = k[timeSync] >= 0.5f;
        lfoSynced = k[lfoSync] >= 0.5f;
        if (const bool l = k[range] >= 0.5f; l != isLong)
        {
            isLong = l;
            setFilters();
        }
        updateTimes();
    }
    double process (double x) noexcept
    {
        const auto in = input.process (x, gain);
        const auto seconds = shortest * std::exp2 (octaves * mf::sweptPosition (position, depth, lfo.next (rate, shape)));
        const auto delayed = after.process (line.read (seconds));

        beat += 1.0 / (seconds * fs);
        beat -= std::floor (beat);

        constexpr double full = 1.5; // where the buckets overflow (V)
        const auto v = before.process (in + loop * returned);
        line.write (full * std::tanh (v / full) + 3.0e-5 * noise.next());
        returned = coupling.highpass (delayed);
        return out * (in + wet * (returned - in));
    }
    /** LEVEL; a flash at every delay time; the LFO. */
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? (beat < 0.25 ? 1.0 : 0.0) : i == 2 ? 0.5 + 0.5 * lfo.last() : 0.0; }

private:
    void setFilters() noexcept
    {
        const auto hz = isLong ? 1700.0 : 3000.0;
        before.set (hz * 1.15, 0.707, fs);
        after.set (hz * 1.15, 0.707, fs);
    }
    void updateTimes() noexcept
    {
        rate = lfoSynced ? mf::divisionHz (rateKnob, bpm) : lfoHz (rateKnob);
        // note lengths shorter than the knob's 40 ms are fine: the clock can run faster than TIME goes
        shortest = isLong ? 0.08 : 0.04;
        if (timeSynced)
        {
            const auto t = std::max (syncedSeconds (timeKnob, isLong, bpm), 0.2 * shortest);
            const auto p = std::log2 (t / shortest) / octaves;
            if (p < 0.0)
                shortest = t;
            position = std::max (0.0, p);
        }
        else
            position = timeKnob;
    }

    static constexpr double octaves = 3.321928094887362; // 10:1

    double fs = 96000.0, gain = 1.0, out = 1.0, wet = 0.5, loop = 0.5, timeKnob = 0.5, rateKnob = 0.5, depth = 0.0, bpm = 120.0;
    double position = 0.5, shortest = 0.04, rate = 1.0, returned = 0.0, beat = 0.0;
    int shape = 0;
    bool isLong = false, timeSynced = false, lfoSynced = false;
    mf::DriveStage input;
    mf::Lfo lfo;
    mf::ClockedDelay line;
    ehx::TwoPoleLp before, after;
    mf::OnePole coupling;
    ff::Noise noise;
};
} // namespace moog104

class MoogMF104S final : public CircuitPedal<moog104::Model>
{
public:
    MoogMF104S() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        using M = moog104::Model;
        return mf::makeInfo ("moogmf104s", "MF-104S Analog Delay",
                             { { "Time", 0.8f, [] (float v)
                                 {
                                     const auto ms = juce::roundToInt (1000.0 * M::delaySeconds (v, false));
                                     return juce::String (ms) + " / " + juce::String (2 * ms) + " ms (sync " + mf::pickDivision (mf::timeDivisions, v).name + ")";
                                 } },
                               mf::rocker ("Range", false, "Short (40 - 400 ms)", "Long (80 - 800 ms)"), mf::knob ("Feedback", 0.4f),
                               mf::level ("Drive"), mf::level ("Output"), mf::knob ("Mix", 0.4f), mf::selector ("LFO Wave", 0, mf::lfoNames()),
                               mf::rate ("LFO Rate", 0.4f, [] (float v) { return mf::hz (M::lfoHz (v)); }), mf::knob ("LFO Amount", 0.0f),
                               mf::stomp ("Time Sync"), mf::stomp ("LFO Sync") });
    }
};
} // namespace pe
