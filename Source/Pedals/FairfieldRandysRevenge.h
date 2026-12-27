#pragma once

// Fairfield Circuitry Randy's Revenge (ring modulator). From the manual's text, numbers and block
// diagram (no schematic has been published):
//
//   in - JFET stage -+------------------------------ MIX - VOLUME - out
//                    +- x four-quadrant multiplier - 2-pole low-pass (LPF) -^
//                       VCO: sine or square (SQ/SI), FREQ, HI/LO
//
//   - FREQ: LO 0.5 to 45 Hz (tremolo, chopping), HI 18 Hz to 2.4 kHz (bells, intervals). These are
//     the current manual's ranges; an early one says 2-20 Hz and 50 Hz-1 kHz.
//   - LPF: second order, on the modulated signal only. VOLUME: unity around noon.
//   - "All multipliers exhibit some degree of bleedthrough": a little of the guitar and a trace of
//     the oscillator get past it.
// Guesses: LPF's range (90 Hz - 12 kHz) and Q, how much bleeds through, where the JFETs round off.

#include "FairfieldParts.h"

namespace pe
{
namespace randysrevenge
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, mix, lpf, freq, wave, range };

    static double oscillatorHz (double v, bool low) noexcept
    {
        return low ? ff::expRange (v, 0.5, 45.0) : ff::expRange (v, 18.0, 2400.0);
    }

    void prepare (double newFs)
    {
        fs = newFs;
        filter.prepare (fs);
        dc.setHz (10.0, fs);
        shape = ff::onePole (0.002, fs);
        reset();
    }
    void reset()
    {
        filter.reset();
        dc.reset();
        phase = 0.0;
        square = squareTarget;
    }
    void setControls (const KnobValues& k)
    {
        increment = oscillatorHz (k[freq], k[range] >= 0.5f) / fs;
        squareTarget = k[wave] < 0.5f ? 1.0 : 0.0;
        cutoff = ff::expRange (k[lpf], 90.0, 12000.0);
        wet = k[mix];
        level = 5.0 * std::pow ((double) k[volume], 2.32); // x1 at noon
    }
    double process (double x) noexcept
    {
        const auto in = ff::jfetCurve (dc.highpass (x), 1.5, 1.1);

        phase += increment;
        phase -= std::floor (phase);
        square += shape * (squareTarget - square); // no click when SQ/SI is flipped
        const auto sine = std::sin (2.0 * ff::pi * phase);
        const auto sq = (phase < 0.5 ? 1.0 : -1.0) + blep (phase) - blep (phase < 0.5 ? phase + 0.5 : phase - 0.5);
        const auto carrier = sine + square * (sq - sine);

        const auto product = in * (carrier + signalBleed) + carrierBleed * carrier;
        return level * ((1.0 - wet) * in + wet * filter.process (product, cutoff, 0.75));
    }

private:
    /** Rounds the square's edges over the sample on either side so they don't alias. */
    double blep (double p) const noexcept
    {
        if (p < increment)
        {
            const auto t = p / increment;
            return t + t - t * t - 1.0;
        }
        if (p > 1.0 - increment)
        {
            const auto t = (p - 1.0) / increment;
            return t * t + t + t + 1.0;
        }
        return 0.0;
    }

    static constexpr double signalBleed = 0.008, carrierBleed = 0.0003; // -42 dB; 0.3 mV

    double fs = 96000.0, phase = 0.0, increment = 0.001, square = 0.0, squareTarget = 0.0, shape = 0.01;
    double cutoff = 5000.0, wet = 0.5, level = 1.0;
    ff::MovingLowPass filter;
    ff::OnePole dc;
};
} // namespace randysrevenge

class FairfieldRandysRevenge final : public CircuitPedal<randysrevenge::Model>
{
public:
    FairfieldRandysRevenge() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        return ff::makeInfo ("fairfieldrandysrevenge", "Randy's Revenge",
                             { ff::knob ("Volume", 0.5f), ff::knob ("Mix", 0.7f), ff::knob ("LPF", 0.8f), ff::knob ("Freq", 0.5f),
                               ff::twoWay ("Wave", 1.0f, "SQ (square)", "SI (sine)"),
                               ff::twoWay ("Range", 0.0f, "HI (18 Hz - 2.4 kHz)", "LO (0.5 - 45 Hz)") });
    }
};
} // namespace pe
