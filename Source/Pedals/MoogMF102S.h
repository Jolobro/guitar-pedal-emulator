#pragma once

// Moogerfooger MF-102S Ring Modulator.
//
//   in - DRIVE -+------------------ MIX - OUTPUT - out
//               +- x carrier --------^
//                    sine-like VCO (FREQUENCY, LO/HI) <- AMOUNT - LFO (square / sine, RATE)
//
// From the manuals: carrier 0.6-80 Hz (LO) and 30 Hz-4 kHz (HI); LFO 0.1-25 Hz, square or a
// sine-like wave; AMOUNT up to three octaves of sweep (bipolar: half up, half down); LFO SYNC steps
// RATE through Moog's divisions of the song's tempo.
// Guesses: how far from a pure sine the two "sine-like" waves are, the bleed past the multiplier,
// and x1.25 on the modulated side so that it sits near the dry level.

#include "MoogerParts.h"

namespace pe
{
namespace moog102
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { amount, lfoWave, lfoRate, drive, output, mix, range, frequency, sync };

    static double carrierHz (double v, bool high) noexcept { return high ? mf::expRange (v, 30.0, 4000.0) : mf::expRange (v, 0.6, 80.0); }
    static double lfoHz (double v) noexcept { return mf::expRange (v, 0.1, 25.0); }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        lfo.prepare (fs);
        reset();
    }
    void reset()
    {
        input.reset();
        lfo.reset();
        phase = 0.0;
        wobble = 0.0;
    }
    void setTempo (double newBpm) noexcept { bpm = newBpm; updateRate(); }
    void setControls (const KnobValues& k)
    {
        gain = mf::levelGain (k[drive]);
        out = mf::levelGain (k[output]);
        wet = k[mix];
        depth = 1.5 * k[amount];
        base = std::log2 (carrierHz (k[frequency], k[range] >= 0.5f));
        wave = k[lfoWave] >= 0.5f ? mf::Lfo::triangle : mf::Lfo::square;
        rateKnob = k[lfoRate];
        synced = k[sync] >= 0.5f;
        updateRate();
    }
    double process (double x) noexcept
    {
        const auto in = input.process (x, gain);
        auto w = lfo.next (rate, wave);
        if (wave == mf::Lfo::triangle)
            w = rounded (w);
        wobble = w;
        phase += std::exp2 (base + depth * w) / fs;
        phase -= std::floor (phase);
        const auto triangle = phase < 0.5 ? 4.0 * phase - 1.0 : 3.0 - 4.0 * phase;
        const auto carrier = rounded (triangle);
        const auto product = 1.25 * in * (carrier + 0.004) + 0.0004 * carrier;
        return out * (in + wet * (product - in));
    }
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? 0.5 + 0.5 * wobble : 0.0; }

private:
    void updateRate() noexcept { rate = synced ? mf::divisionHz (rateKnob, bpm) : lfoHz (rateKnob); }
    /** A triangle bent into a near-sine by a diode-style shaper (third harmonic about 1%). */
    static double rounded (double t) noexcept { return t * (1.5 - 0.5 * t * t) * (1.0 + 0.045 * (1.0 - t * t)); }

    double fs = 192000.0, gain = 1.0, out = 1.0, wet = 1.0, depth = 0.0, base = 8.0, rate = 1.0, rateKnob = 0.5, bpm = 120.0;
    double phase = 0.0, wobble = 0.0;
    int wave = mf::Lfo::triangle;
    bool synced = false;
    mf::DriveStage input;
    mf::Lfo lfo;
};
} // namespace moog102

class MoogMF102S final : public CircuitPedal<moog102::Model>
{
public:
    MoogMF102S() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        using M = moog102::Model;
        return mf::makeInfo ("moogmf102s", "MF-102S Ring Modulator",
                             { mf::knob ("LFO Amount", 0.2f), mf::rocker ("LFO Wave", true, "Square", "Sine"),
                               mf::rate ("LFO Rate", 0.6f, [] (float v) { return mf::hz (M::lfoHz (v)); }),
                               mf::level ("Drive"), mf::level ("Output"), mf::knob ("Mix", 0.7f), mf::rocker ("Range", true, "Lo", "Hi"),
                               { "Frequency", 0.435f, [] (float v) { return mf::hz (M::carrierHz (v, false)) + " / " + mf::hz (M::carrierHz (v, true)); } },
                               mf::stomp ("LFO Sync") });
    }
};
} // namespace pe
