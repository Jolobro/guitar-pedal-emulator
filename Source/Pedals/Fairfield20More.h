#pragma once

// Fairfield Circuitry 20% More (slew limiting distortion). From the manual's text and detailed
// block diagram (no schematic has been published; the board photo shows an NJM13700 dual OTA):
//
//   INPUT - mu-amp -+-[U 0]------------+- (+) - slew limiter core -+- triangle - JFET clip - BLEND -+
//                   +- full-wave rect -+ [U 1]   ^                 +- square  - FEED ->(+)          |
//                        +- envelope - E: LPG or FEED              +- comparator -+- diode -+- BLEND |
//                                                                  +- /2, /2 (D) -+- diode -+        v
//                                                                        out - VOLUME - low-pass gate
//
// The core is the data sheet's OTA triangle/square oscillator with its loop opened up: an OTA
// follower (its output current saturates, so the output can only move at a fixed V/s) and a
// Schmitt trigger. FEED returns the square to the input: too little and it only leans on the
// signal, enough and the core swings between its thresholds as a triangle oscillator at a
// frequency set by SLEW, which the input then pushes around and folds.
//   - D: 0 off, 1 = one octave down, 2 = two: clock dividers off the squared triangle, summed
//     through diodes (so the higher of the two wins: a 75% pulse). Heard through BLEND.
//   - U: octave up, the envelope follower's rectifier switched into the signal.
//   - E: L adds the envelope to the LPG; F lowers the feedback a little and loud playing restores it.
//   - LPG: "slightly resonant, 2 pole, 12 dB/oct" low-pass at the output.
// Guesses: every gain and range (SLEW 30 Hz - 9 kHz, LPG 70 Hz - 16 kHz, oscillation from about
// 5.5 on FEED), and the internal SENS and DRIVE trims at middling settings.

#include "FairfieldParts.h"

namespace pe
{
namespace twentymore
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, blend, input, lpg, feed, slew, envelopeTo, octaveUp, octaveDown };

    static constexpr double threshold = 1.0; // the Schmitt trigger's levels (V), so the triangle's peaks

    static double slewHz (double v) noexcept { return ff::expRange (v, 30.0, 9000.0); }

    void prepare (double newFs)
    {
        fs = newFs;
        inDc.setHz (12.0, fs);
        coreDc.setHz (12.0, fs);
        pathDc.setHz (14.0, fs);
        squareDc.setHz (14.0, fs);
        env.set (0.004, 0.14, fs);
        gate.prepare (fs);
        reset();
    }
    void reset()
    {
        inDc.reset();
        coreDc.reset();
        pathDc.reset();
        squareDc.reset();
        env.reset();
        gate.reset();
        v = 0.0;
        schmitt = 1.0;
        squareHigh = half = quarter = false;
    }
    void setControls (const KnobValues& k)
    {
        gain = 90.0 * ff::audioTaper (k[input]);
        slope = 4.0 * threshold * slewHz (k[slew]) / fs; // V per sample: a triangle of +/-threshold at slewHz
        feedback = 1.8 * threshold * (double) k[feed];
        mix = k[blend];
        gateOctaves = 7.84 * (double) k[lpg];
        toFeed = k[envelopeTo] < 0.5f;
        up = k[octaveUp] >= 0.5f;
        const auto d = juce::roundToInt (k[octaveDown] * 2.0f);
        divider = d == 2 ? 1 : (d == 1 ? 0 : 2); // top "1", middle "0", bottom "2"
        level = 2.0 * ff::audioTaper (k[volume]);
    }
    double process (double x) noexcept
    {
        const auto pre = ff::jfetCurve (gain * inDc.highpass (x), 2.0, 2.8); // the mu-amp
        const auto rect = std::abs (pre);
        const auto e = env.process (rect) * 0.6; // 0 .. ~1.5 V
        // the rectifier in the audio path: "squishes very hard"
        const auto signal = up ? 2.2 * coreDc.highpass (1.4 * std::tanh (rect / 1.0)) : pre;

        // slew limiter core: an OTA follower chasing the signal minus the fed-back square
        const auto f = std::max (0.0, toFeed ? feedback - 0.45 + std::min (0.6, e) : feedback);
        const auto before = v;
        const auto error = signal - f * schmitt - v;
        const auto step = slope * std::tanh (error / linear);
        // when SLEW is fast the follower simply arrives: don't step past its target
        v += std::abs (step) > std::abs (error) ? error : step;
        if (schmitt < 0.0 && v > threshold)
            schmitt = 1.0;
        else if (schmitt > 0.0 && v < -threshold)
            schmitt = -1.0;

        // the comparator and dividers, with the edge placed inside the sample
        const auto old = digital();
        double t = 1.0;
        const bool high = v > (squareHigh ? -0.01 : 0.01);
        if (high != squareHigh)
        {
            t = std::clamp (std::abs (before) / std::max (1e-9, std::abs (before) + std::abs (v)), 0.0, 1.0);
            squareHigh = high;
            if (high)
            {
                half = ! half;
                if (half)
                    quarter = ! quarter;
            }
        }
        const auto square = squareDc.highpass (old * t + digital() * (1.0 - t));

        const auto triangle = ff::jfetCurve (1.5 * pathDc.highpass (v), 1.0, 1.4);
        const auto sum = (1.0 - mix) * triangle + mix * square;
        const auto octaves = gateOctaves + (toFeed ? 0.0 : 5.0 * std::min (1.0, e));
        return level * gate.process (sum, std::min (70.0 * std::exp2 (octaves), 16000.0), 1.15);
    }

private:
    /** Square and divided square through their diodes: the higher wins. */
    double digital() const noexcept
    {
        const bool sub = divider == 1 ? half : (divider == 2 ? quarter : false);
        return squareHigh || sub ? 0.8 : -0.8;
    }

    static constexpr double linear = 0.06; // the OTA's linear input range (V, after its divider)

    double fs = 192000.0, gain = 1.0, slope = 0.1, feedback = 0.0, mix = 0.0, gateOctaves = 6.0, level = 0.1;
    bool toFeed = false, up = false;
    int divider = 0;
    double v = 0.0, schmitt = 1.0;
    bool squareHigh = false, half = false, quarter = false;
    ff::OnePole inDc, coreDc, pathDc, squareDc;
    ff::Envelope env;
    ff::MovingLowPass gate;
};
} // namespace twentymore

class Fairfield20More final : public CircuitPedal<twentymore::Model>
{
public:
    Fairfield20More() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return ff::makeInfo ("fairfield20more", "20% More",
                             { ff::knob ("Volume", 0.45f), ff::knob ("Blend", 0.2f), ff::knob ("Input", 0.5f),
                               ff::knob ("LPG", 0.8f), ff::knob ("Feed", 0.3f), ff::knob ("Slew", 0.65f),
                               ff::twoWay ("Envelope", 1.0f, "F (Feed)", "L (LPG)"),
                               ff::twoWay ("Octave Up", 0.0f, "0", "1"),
                               ff::threeWay ("Octave Down", 0.5f, { "2 (-2 oct)", "0 (off)", "1 (-1 oct)" }) });
    }
};
} // namespace pe
