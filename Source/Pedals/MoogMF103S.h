#pragma once

// Moogerfooger MF-103S 12-Stage Phaser.
//
//   in - DRIVE -+-------------------------------- + - OUTPUT - out
//               +- 6 or 12 all-pass stages --------^
//                  ^- RESONANCE -|    SWEEP + LFO (triangle) move all of them together
//
// From the manuals: LFO 0.01-2.5 Hz (LO) and 1-250 Hz (HI), triangular; SWEEP covers six octaves with
// the mid-shift frequency "a little more than two octaves above middle C" at noon; six stages give
// three dips about two octaves apart, twelve give six dips twice as close with the same centre.
// Identical stages do exactly that: six of them reach 180, 540 and 900 degrees at 0.27, 1 and 3.7
// times their corner. AMOUNT goes up to the full sweep range; there is no self-oscillation.
// Guesses: how sharp RESONANCE gets (feedback 0.93), its loop losing the extreme lows and highs.

#include "MoogerParts.h"

namespace pe
{
namespace moog103
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { amount, range, lfoRate, drive, output, sweep, stages, resonance, sync };

    static constexpr double midShiftHz = 1100.0;
    static double lfoHz (double v, bool high) noexcept { return mf::expRange (v, high ? 1.0 : 0.01, high ? 250.0 : 2.5); }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        lfo.prepare (fs);
        gLow = mf::pi * 60.0 / fs;
        gLow /= 1.0 + gLow;
        fade = mf::onePole (0.003, fs);
        reset();
    }
    void reset()
    {
        input.reset();
        lfo.reset();
        state = {};
        lowState = wobble = 0.0;
        twelve = twelveTarget;
    }
    void setTempo (double newBpm) noexcept { bpm = newBpm; updateRate(); }
    void setControls (const KnobValues& k)
    {
        gain = mf::levelGain (k[drive]);
        out = mf::levelGain (k[output]);
        depth = 3.0 * k[amount];
        centre = std::log2 (midShiftHz) + 6.0 * (k[sweep] - 0.5);
        loop = 0.93 * std::pow ((double) k[resonance], 0.7);
        twelveTarget = k[stages] >= 0.5f ? 1.0 : 0.0;
        rateKnob = k[lfoRate];
        high = k[range] >= 0.5f;
        synced = k[sync] >= 0.5f;
        updateRate();
    }
    double process (double x) noexcept
    {
        const auto in = input.process (x, gain);
        wobble = lfo.next (rate, mf::Lfo::triangle);
        const auto hertz = std::clamp (std::exp2 (centre + depth * wobble), 30.0, std::min (18000.0, 0.4 * fs));
        const auto w = mf::pi * hertz / fs, w2 = w * w;
        const auto t = w * (15.0 - w2) / (15.0 - 6.0 * w2);
        const auto g = t / (1.0 + t);

        twelve += fade * (twelveTarget - twelve);
        // The chain is linear in this sample's input: out = direct * u + stored. Solve the feedback
        // round it exactly, so the resonance stays in tune with the dips.
        const auto a = 2.0 * g - 1.0, b = 2.0 * (1.0 - g);
        double d6 = 1.0, s6 = 0.0, d12 = 1.0, s12 = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            d12 *= a;
            s12 = a * s12 + b * state[(size_t) i];
            if (i == 5)
            {
                d6 = d12;
                s6 = s12;
            }
        }
        const auto direct = d6 + twelve * (d12 - d6), stored = s6 + twelve * (s12 - s6);
        const auto k = loop * (1.0 - gLow);
        const auto u = std::tanh ((in + k * (stored - lowState)) / (1.0 - k * direct) / 1.6) * 1.6;

        double v = u, six = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            auto& s = state[(size_t) i];
            const auto p = (v - s) * g;
            const auto lp = p + s;
            s = lp + p;
            v = 2.0 * lp - v;
            if (i == 5)
                six = v;
        }
        const auto shifted = six + twelve * (v - six);
        const auto p = (shifted - lowState) * gLow;
        lowState += 2.0 * p;
        return out * 0.62 * (in + shifted);
    }
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? 0.5 + 0.5 * wobble : 0.0; }

private:
    void updateRate() noexcept { rate = synced ? mf::divisionHz (rateKnob, bpm) : lfoHz (rateKnob, high); }

    double fs = 192000.0, gain = 1.0, out = 1.0, depth = 0.0, centre = 10.0, loop = 0.0, rate = 1.0, rateKnob = 0.5, bpm = 120.0;
    double gLow = 0.001, lowState = 0.0, wobble = 0.0, twelve = 0.0, twelveTarget = 0.0, fade = 0.01;
    bool high = false, synced = false;
    std::array<double, 12> state {};
    mf::DriveStage input;
    mf::Lfo lfo;
};
} // namespace moog103

class MoogMF103S final : public CircuitPedal<moog103::Model>
{
public:
    MoogMF103S() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        using M = moog103::Model;
        return mf::makeInfo ("moogmf103s", "MF-103S 12-Stage Phaser",
                             { mf::knob ("LFO Amount", 0.45f), mf::rocker ("LFO Range", false, "Lo (0.01 - 2.5 Hz)", "Hi (1 - 250 Hz)"),
                               mf::rate ("LFO Rate", 0.65f, [] (float v) { return mf::hz (M::lfoHz (v, false)) + " / " + mf::hz (M::lfoHz (v, true)); }),
                               mf::level ("Drive"), mf::level ("Output"), mf::knob ("Sweep", 0.45f), mf::rocker ("Stages", false, "6-Stage", "12-Stage"),
                               mf::knob ("Resonance", 0.4f), mf::stomp ("LFO Sync") });
    }
};
} // namespace pe
