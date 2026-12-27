#pragma once

// Moogerfooger MF-101S Lowpass Filter: the transistor ladder with an envelope follower.
//
//   in - DRIVE -+------------------------------------ MIX - OUTPUT - out
//               +- ladder, 2 or 4 poles (CUTOFF, RESONANCE) -^
//               +- envelope follower (FOLLOW RATE) - AMOUNT - cutoff
//
// From the manuals: CUTOFF 15 Hz / 500 Hz at noon / 12 kHz; RESONANCE whistles around 7 and
// oscillates above 8; AMOUNT sweeps up to five octaves, either way on the S version; 2-POLE takes the
// signal halfway through the same filter; DRIVE also feeds the follower.
// Guesses: how much level it takes to overdrive the ladder, the follower's times, and how much of
// the ladder's bass loss at high resonance is made up (half).

#include "MoogerParts.h"

namespace pe
{
namespace moog101
{
/** Four transistor-pair stages with feedback from the last to the first, solved without a delay in
    the loop (each tanh linearised round its last value). Signals in units of the pairs' 2 Vt. */
class Ladder
{
public:
    void reset() noexcept { s = {}; last = 0.0; }
    /** f = tan (pi * cutoff / fs); k = feedback, oscillating from 4. twoPole out of [0], fourPole out of [1]. */
    std::array<double, 2> process (double in, double f, double k) noexcept
    {
        const auto mid = 0.5 * (in + last);
        last = in;
        const auto t0 = ratio (mid - k * s[3]), t1 = ratio (s[0]), t2 = ratio (s[1]), t3 = ratio (s[2]), t4 = ratio (s[3]);
        const auto g0 = 1.0 / (1.0 + f * t1), g1 = 1.0 / (1.0 + f * t2), g2 = 1.0 / (1.0 + f * t3), g3 = 1.0 / (1.0 + f * t4);
        const auto f3 = f * t3 * g3, f2 = f * t2 * g2 * f3, f1 = f * t1 * g1 * f2, f0 = f * t0 * g0 * f1;
        const auto y3 = (g3 * s[3] + f3 * g2 * s[2] + f2 * g1 * s[1] + f1 * g0 * s[0] + f0 * in) / (1.0 + k * f0);
        const auto xx = t0 * (in - k * y3);
        const auto v0 = g0 * (s[0] + f * xx), y0 = t1 * v0;
        const auto v1 = g1 * (s[1] + f * y0), y1 = t2 * v1;
        const auto v2 = g2 * (s[2] + f * y1), y2 = t3 * v2;
        s[0] += 2.0 * f * (xx - y0);
        s[1] += 2.0 * f * (y0 - y1);
        s[2] += 2.0 * f * (y1 - y2);
        s[3] += 2.0 * f * (y2 - t4 * y3);
        return { v1, y3 };
    }

private:
    /** tanh (x) / x */
    static double ratio (double x) noexcept
    {
        const auto a = x * x;
        return a > 60.0 ? 1.0 / std::abs (x) : ((a + 105.0) * a + 945.0) / ((15.0 * a + 420.0) * a + 945.0);
    }
    std::array<double, 4> s {};
    double last = 0.0;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { amount, followRate, mix, drive, output, cutoff, resonance, poles };

    static double cutoffHz (double v) noexcept { return v < 0.5 ? mf::expRange (2.0 * v, 15.0, 500.0) : mf::expRange (2.0 * v - 1.0, 500.0, 12000.0); }
    static double feedback (double v) noexcept { return v < 0.8 ? 5.0 * v : 4.0 + 4.0 * (v - 0.8); }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        follower.prepare (fs);
        fade = mf::onePole (0.003, fs);
        reset();
    }
    void reset()
    {
        input.reset();
        follower.reset();
        ladder.reset();
        noise.state = 22222u;
        four = fourTarget;
    }
    void setControls (const KnobValues& k)
    {
        gain = mf::levelGain (k[drive]);
        out = mf::levelGain (k[output]);
        wet = k[mix];
        octaves = 5.0 * (2.0 * k[amount] - 1.0);
        base = std::log2 (cutoffHz (k[cutoff]));
        loop = feedback (k[resonance]);
        makeUp = 1.0 + 0.5 * std::min (loop, 4.0);
        fourTarget = k[poles] >= 0.5f ? 1.0 : 0.0;
        follower.setRate (k[followRate]);
    }
    double process (double x) noexcept
    {
        const auto in = input.process (x, gain);
        follower.process (in);
        const auto hertz = std::clamp (std::exp2 (base + octaves * follower.control()), 8.0, std::min (20000.0, 0.4 * fs));
        const auto w = mf::pi * hertz / fs, w2 = w * w;
        const auto f = w * (15.0 - w2) / (15.0 - 6.0 * w2);
        // a trace of noise, as in any real ladder, is what its self-oscillation grows from
        const auto y = ladder.process (scale * makeUp * in + 2.0e-5 * noise.next(), f, loop);
        four += fade * (fourTarget - four);
        const auto filtered = (y[0] + four * (y[1] - y[0])) / scale;
        return out * (in + wet * (filtered - in));
    }
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? follower.control() : 0.0; }

private:
    static constexpr double scale = 0.9; // ladder units per volt

    double fs = 192000.0, gain = 1.0, out = 1.0, wet = 1.0, octaves = 0.0, base = 9.0, loop = 0.0, makeUp = 1.0;
    double four = 1.0, fourTarget = 1.0, fade = 0.01;
    mf::DriveStage input;
    mf::EnvelopeFollower follower;
    Ladder ladder;
    ff::Noise noise;
};
} // namespace moog101

class MoogMF101S final : public CircuitPedal<moog101::Model>
{
public:
    MoogMF101S() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return mf::makeInfo ("moogmf101s", "MF-101S Lowpass Filter",
                             { mf::bipolar ("Env Amount", 0.8f), mf::knob ("Follow Rate", 0.6f), mf::knob ("Mix", 1.0f), mf::level ("Drive"), mf::level ("Output"),
                               { "Cutoff", 0.42f, [] (float v) { return mf::hz (moog101::Model::cutoffHz (v)); } }, mf::knob ("Resonance", 0.5f),
                               mf::rocker ("Poles", true, "2-Pole", "4-Pole") });
    }
};
} // namespace pe
