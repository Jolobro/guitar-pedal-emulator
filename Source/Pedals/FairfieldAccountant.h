#pragma once

// Fairfield Circuitry The Accountant (compressor). No schematic has been published; this model is
// built to the manual's numbers: an all-analogue JFET feedback compressor, fixed threshold of
// 50 mV RMS, 5 ms attack, 500 ms release, and
//   PAD   (marked 2 / 1 / 0 from the top): 0 dB / -8 dB / -16 dB in front of the compressor
//   RATIO (marked 1 / 2 / 0 from the top): 6:1 / 12:1 / 3:1
//   VOL: output level, after everything.
// The manual and reviews agree it gets dirty: "a noticeable amount of richness and distortion"
// with PAD and RATIO at 2, a biting boost at PAD 2, and peaks that distort because they're
// through before the 5 ms attack catches them. Here that comes from three places: the JFET
// divider's own curvature, the gain stage after it, and that stage's clipping on a 9 V supply.
// Guesses: how much gain follows the compressor (x14) and how those stages round off.

#include "FairfieldParts.h"

namespace pe
{
namespace accountant
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, ratio, pad };
    static constexpr double makeup = 14.0;

    void prepare (double fs)
    {
        comp.prepare (fs);
        comp.setThreshold (0.050 * std::sqrt (2.0)); // 50 mV RMS
        inDc.setHz (8.0, fs);
        outDc.setHz (12.0, fs);
        reset();
    }
    void reset()
    {
        comp.reset();
        inDc.reset();
        outDc.reset();
    }
    void setControls (const KnobValues& k)
    {
        const auto r = juce::roundToInt (k[ratio] * 2.0f), p = juce::roundToInt (k[pad] * 2.0f);
        comp.setRatio (r == 0 ? 3.0 : (r == 1 ? 12.0 : 6.0)); // bottom, middle, top
        padGain = p == 0 ? ff::dbToGain (-16.0) : (p == 1 ? ff::dbToGain (-8.0) : 1.0);
        level = ff::audioTaper (k[volume]);
    }
    double process (double x) noexcept
    {
        const auto in = padGain * inDc.highpass (x);
        // the input stage only runs out of room on very hot signals
        const auto y = comp.process (ff::jfetCurve (in, 1.6, 1.1));
        const auto amp = ff::jfetCurve (makeup * y, 2.6, 3.6);
        return level * outDc.highpass (amp);
    }
    double reductionDb() const noexcept { return comp.reductionDb(); }

private:
    ff::JfetCompressor comp;
    ff::OnePole inDc, outDc;
    double padGain = 1.0, level = 0.1;
};
} // namespace accountant

class FairfieldAccountant final : public CircuitPedal<accountant::Model>
{
public:
    FairfieldAccountant() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        return ff::makeInfo ("fairfieldaccountant", "The Accountant",
                             { ff::knob ("Vol", 0.75f),
                               ff::threeWay ("Ratio", 1.0f, { "0 (3:1)", "2 (12:1)", "1 (6:1)" }),
                               ff::threeWay ("Pad", 0.5f, { "0 (-16 dB)", "1 (-8 dB)", "2 (0 dB)" }) });
    }
};
} // namespace pe
