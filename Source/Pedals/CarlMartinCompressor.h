#pragma once

// Carl Martin Compressor / Limiter (the original four-knob, mains-powered one): a clean studio-style
// compressor. No schematic was found, so this is built from the maker's own manual and one long review.
//
// From the manual:
//   THRES  60 dB of range; clockwise = play harder before it starts
//   COMP   the ratio, 1:1 to infinity:1 (printed "1:00"), clockwise = more
//   RESP   125 ms to 12.5 ms; counter-clockwise an obvious, signal-dependent compressor, full clockwise a
//          brick-wall limiter at the threshold. Compression starts sooner (at a higher THRES) counter-clockwise.
//   GAIN   +/-20 dB of make-up. BUSY glows brighter the more it compresses. +/-12 V supply, 0.05 % distortion.
// From ovnilab.com's review: RESP changes attack, release and the knee together; the tone is clean but
// "rather dark"; it's silent at unity gain; and hard limiting is audible until it lets go.
//
// How that is modelled: a feed-forward gain cell steered in decibels by a detector that averages the
// signal's power. Such a detector is signal-dependent by itself: a big jump is caught quickly, a small
// one slowly, and it lets go at a constant number of dB per second (35 with RESP down, 350 with it up).
//
// Guesses: the detector type, where the 60 dB sit (-54 to +6 dBV peak), COMP's taper (the share of the
// overshoot removed is proportional to rotation, so noon is 2:1), the knee (12 dB wide down to 1 dB),
// the faster attack towards the limiter end, and the treble corner (9 kHz).

#include "FairfieldParts.h"

namespace pe
{
namespace carlmartin
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { thres, comp, resp, gain };

    static constexpr double lowestThresholdDb = -54.0, thresholdRangeDb = 60.0;
    static constexpr double slowest = 0.125; // seconds; a tenth of it with RESP full up
    static constexpr double swing = 10.5;    // volts, on the +/-12 V supply

    void prepare (double newFs)
    {
        fs = newFs;
        inDc.setHz (6.0, fs);
        outDc.setHz (6.0, fs);
        treble.setHz (9000.0, fs);
        reset();
    }
    void reset()
    {
        inDc.reset();
        outDc.reset();
        treble.reset();
        power = 0.0;
        reduction = 0.0;
    }
    void setControls (const KnobValues& k)
    {
        const double r = k[resp];
        thresholdDb = lowestThresholdDb + thresholdRangeDb * (double) k[thres];
        slope = k[comp];
        kneeDb = 12.0 * std::pow (1.0 / 12.0, r);
        const auto seconds = slowest * std::pow (0.1, r);
        down = ff::onePole (seconds, fs);
        up = ff::onePole (seconds / (1.0 + 3.0 * r), fs);
        makeup = ff::dbToGain (40.0 * (double) k[gain] - 20.0);
    }
    double process (double vin) noexcept
    {
        const auto x = inDc.highpass (vin);
        const auto p = 2.0 * x * x; // so that a sine reads its peak level
        power += (p > power ? up : down) * (p - power);

        const auto over = 0.5 * ff::gainToDb (power + 1e-12) - thresholdDb;
        const auto half = 0.5 * kneeDb;
        reduction = slope * (over <= -half ? 0.0 : over >= half ? over : (over + half) * (over + half) / (2.0 * kneeDb));

        auto y = x * ff::dbToGain (-reduction);
        y += 0.001 * y * y; // the gain cell's trace of second harmonic: 0.05 % at 1 V
        y = makeup * treble.lowpass (y);
        const auto a = std::abs (y);
        constexpr double bend = 0.85 * swing, room = swing - bend;
        return outDc.highpass (a <= bend ? y : std::copysign (bend + room * std::tanh ((a - bend) / room), y));
    }

    double reductionDb() const noexcept { return reduction; }
    /** BUSY: first glow at a dB or so, nearly full by 20 dB. */
    double light (int i) const noexcept { return i == 0 ? 1.0 - std::exp (-reduction / 7.0) : 0.0; }

private:
    ff::OnePole inDc, outDc, treble;
    double fs = 96000.0, thresholdDb = -30.0, slope = 0.4, kneeDb = 6.0, up = 0.01, down = 0.01, makeup = 1.0;
    double power = 0.0, reduction = 0.0;
};
} // namespace carlmartin

class CarlMartinCompressor final : public CircuitPedal<carlmartin::Model>
{
public:
    CarlMartinCompressor() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        using M = carlmartin::Model;
        auto threshold = [] (float v) { return juce::String (M::lowestThresholdDb + M::thresholdRangeDb * v, 1) + " dB"; };
        auto ratio = [] (float v) { return v > 0.99f ? juce::String::fromUTF8 ("\xe2\x88\x9e:1") : juce::String (1.0f / (1.0f - v), 1) + ":1"; };
        auto time = [] (float v) { return juce::String (125.0 * std::pow (0.1, (double) v), 1) + " ms"; };
        auto level = [] (float v) { return (v > 0.5f ? "+" : "") + juce::String (40.0f * v - 20.0f, 1) + " dB"; };
        return withHelp ({ "carlmartincomplimiter", "Compressor Limiter", "Carl Martin",
                           juce::Colour (0xff17171a), juce::Colour (0xfff4f4f4),
                           { { "Thres", 0.4f, threshold }, { "Comp", 0.35f, ratio }, { "Resp", 0.3f, time }, { "Gain", 0.6f, level } } },
                         { "How hard you play before it starts compressing: lower is sooner",
                           "The ratio: how firmly it holds down what's over the threshold",
                           "Low: slow and obvious, for squash and sustain. High: fast, a limiter that only catches peaks",
                           "Make-up level, 20 dB either way (5 is unity)" });
    }
};
} // namespace pe
