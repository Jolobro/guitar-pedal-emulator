#pragma once

// Fairfield Circuitry Roger That (FM modulator / demodulator). No schematic has been published.
// What is known: the manual, and Fairfield's own board photo, which shows two CD4046 phase-locked
// loop chips. So this model runs the real process: the guitar (after a JFET preamp) frequency-
// modulates a square-wave carrier, and a phase-locked loop tries to follow it. The loop's control
// voltage is the demodulated audio. While the loop is locked it's a fair copy of the input; when
// TUNE, SHIFT or a hard note pushes it out of lock it slips, squeals at the difference between the
// two oscillators, or locks onto a harmonic - like finding another station on the dial.
//
//   in - DRIVE - JFET preamp -+------------------------------------------------ DRY -(+)- out
//                             +- VCO 1 - XOR - loop filter (SHIFT) -+- [F] - WET (inverted) -^
//                                         ^---- VCO 2 (TUNE, R) <---+
//
//   - TUNE: the receiver oscillator's centre frequency, over a very wide range. R 2 widens it and
//     lowers the carrier, which lets more of its fizz through.
//   - SHIFT: the loop filter's corner: up = slower, darker, less accurate tracking.
//   - F 1: 300 Hz - 3 kHz voice filter on the wet signal.
//   - Wet is out of phase with dry, so with a clean lock adding DRY leaves only the artifacts.
// Guesses: the carrier (24 kHz, 11 kHz in R 2), the deviation, the type-1 XOR detector, TUNE's
// span, where SHIFT sits in the loop, and a trace of oscillator jitter for hiss.

#include "FairfieldParts.h"

namespace pe
{
namespace rogerthat
{
class Model
{
public:
    static constexpr int controlInterval = 64;
    static constexpr bool alwaysUpdate = false;
    enum Knob { shift, drive, wet, dry, range, tune, filter };

    void prepare (double newFs)
    {
        fs = newFs;
        inDc.setHz (12.0, fs);
        preDc.setHz (12.0, fs);
        wetDc.setHz (25.0, fs);
        voiceLow.set (3000.0, 0.8, fs);
        voiceHighA.setHz (240.0, fs);
        voiceHighB.setHz (240.0, fs);
        reset();
    }
    void reset()
    {
        inDc.reset();
        preDc.reset();
        wetDc.reset();
        voiceLow.reset();
        voiceHighA.reset();
        voiceHighB.reset();
        outLp.reset();
        noise.state = 4046u;
        phase1 = 0.0;
        phase2 = 0.25; // locked at the XOR detector's mid point
        control = 0.5;
    }
    void setControls (const KnobValues& k)
    {
        gain = 1.0 + 70.0 * ff::audioTaper (k[drive]);
        wetGain = ff::audioTaper (k[wet]) * 2.5;
        dryGain = ff::audioTaper (k[dry]) * 2.5;
        voice = k[filter] >= 0.5f;

        const bool extended = k[range] >= 0.5f;
        carrier = extended ? 11.0e3 : 24.0e3;
        span = 0.9 * carrier;
        // TUNE: exponential, centred on the carrier; noon is on station
        const auto octaves = (extended ? 5.0 : 3.0) * ((double) k[tune] - 0.5);
        centre = std::min (carrier * std::exp2 (octaves), 0.45 * fs);
        loop = ff::onePole (1.0 / (2.0 * ff::pi * ff::expRange (k[shift], 9000.0, 220.0)), fs);
        outLp.set (extended ? 8500.0 : 6500.0, 0.7, fs);
    }
    double process (double x) noexcept
    {
        const auto pre = preDc.highpass (ff::jfetCurve (gain * inDc.highpass (x), 0.9, 1.3));

        // transmitter: a square wave whose frequency follows the preamp
        const auto f1 = std::max (200.0, carrier * (1.0 + deviation * pre));
        // receiver: the control voltage (0..1) pulls it across `span` around TUNE
        const auto f2 = std::clamp (centre + span * (control - 0.5) + 12.0 * noise.next(), 100.0, 0.48 * fs);
        const auto d1 = std::min (f1 / fs, 0.49), d2 = f2 / fs;

        // XOR phase detector, averaged exactly over the sample so its edges don't alias
        const auto detector = xorAverage (phase1, d1, phase2, d2);
        phase1 += d1;
        phase1 -= std::floor (phase1);
        phase2 += d2;
        phase2 -= std::floor (phase2);
        control += loop * (detector - control);

        // audio: back to the preamp's scale, inverted
        auto w = -wetDc.highpass (outLp.process (control)) * (span / (deviation * carrier));
        if (voice)
            w = voiceLow.process (voiceHighB.highpass (voiceHighA.highpass (w)));
        return dryGain * pre + wetGain * w;
    }

    /** For tests: the demodulator's control voltage, 0..1. */
    double controlVoltage() const noexcept { return control; }

private:
    static constexpr double deviation = 0.33; // of the carrier, per volt out of the preamp

    /** Mean of (square1 XOR square2) while the phases (in cycles) advance by d1 and d2, both < 0.5. */
    static double xorAverage (double p1, double d1, double p2, double d2) noexcept
    {
        const auto half1 = p1 < 0.5 ? 0.5 : 1.0, half2 = p2 < 0.5 ? 0.5 : 1.0;
        auto high = (p1 < 0.5) != (p2 < 0.5);
        auto t1 = (half1 - p1) / d1, t2 = (half2 - p2) / d2; // each crosses an edge at most once
        if (t1 > t2)
            std::swap (t1, t2);
        t1 = std::min (t1, 1.0);
        t2 = std::min (t2, 1.0);
        // high before the first edge, low between, high after (or the reverse)
        const auto middle = t2 - t1;
        return high ? 1.0 - middle : middle;
    }

    double fs = 192000.0, gain = 1.0, wetGain = 0.0, dryGain = 0.0, carrier = 24e3, span = 20e3, centre = 24e3, loop = 0.1;
    double phase1 = 0.0, phase2 = 0.25, control = 0.5;
    bool voice = false;
    ff::OnePole inDc, preDc, wetDc, voiceHighA, voiceHighB;
    ehx::TwoPoleLp outLp, voiceLow;
    ff::Noise noise;
};
} // namespace rogerthat

class FairfieldRogerThat final : public CircuitPedal<rogerthat::Model>
{
public:
    FairfieldRogerThat() : CircuitPedal (makeInfo()) {} // 4x: the carriers live up to ~85 kHz

    static PedalInfo makeInfo()
    {
        return ff::makeInfo ("fairfieldrogerthat", "Roger That",
                             { ff::knob ("Shift", 0.3f), ff::knob ("Drive", 0.4f), ff::knob ("Wet", 0.6f), ff::knob ("Dry", 0.0f),
                               ff::twoWay ("Range", 0.0f, "1 (normal)", "2 (extended)"), ff::knob ("Tune", 0.62f),
                               ff::twoWay ("Filter", 0.0f, "0 (off)", "1 (300 Hz - 3 kHz)") });
    }
};
} // namespace pe
