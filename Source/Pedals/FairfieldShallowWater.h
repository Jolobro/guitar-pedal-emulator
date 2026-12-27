#pragma once

// Fairfield Circuitry Shallow Water (K-Field Modulator). From the manual's text and block diagram
// (no schematic has been published):
//
//   in -+---------------------------------------------- MIX - VOLUME - out
//       +- anti-alias filter - BBD delay - low-pass gate ^
//       +- envelope follower - LPG amount -^
//   random voltage steps (RATE) - noise filter + integrator (DAMP) - DEPTH - BBD clock
//
//   - The delay is "a few dozen milliseconds"; the modulation is steps of random voltage at random
//     intervals, whose slope DAMP sets from almost instant to too slow to hear as pitch.
//   - The recovery filter is a low-pass opened by the input's envelope. LPG sets how much: low is
//     dark, chokes quiet notes and shortens sustain; high is bright, with more sustain and hiss.
//   - VOLUME: unity around noon. BOOST jumper on, PAD off (the factory settings), so hard playing
//     rounds off in the input stage and the BBD.
// Guesses: 26 ms centre delay, +/-4 ms of swing at full DEPTH (audio-ish taper, "focused towards
// subtle"), RATE 4 s to 50 ms between steps, DAMP 4 ms to 2.5 s, filter resting at 300 Hz, and the
// envelope's 4 ms / 160 ms times.

#include "FairfieldParts.h"

namespace pe
{
namespace shallowwater
{
class Model
{
public:
    static constexpr int controlInterval = 16;
    static constexpr bool alwaysUpdate = false;
    enum Knob { rate, lpg, damp, mix, depth, volume };

    static constexpr double centreMs = 26.0, swingMs = 4.0, restHz = 300.0;

    void prepare (double newFs)
    {
        fs = newFs;
        random.prepare (fs);
        bbd.prepare (fs, 0.05);
        bbd.setBandwidth (6500.0, 1024.0 / (2.0 * centreMs * 0.001)); // 1024 stages: ~20 kHz clock
        gate.prepare (fs);
        env.set (0.004, 0.16, fs);
        dc.setHz (15.0, fs);
        reset();
    }
    void reset()
    {
        random.reset();
        bbd.reset();
        gate.reset();
        env.reset();
        dc.reset();
        hz = restHz;
    }
    void setControls (const KnobValues& k)
    {
        random.setMeanInterval (ff::expRange (k[rate], 4.0, 0.05));
        random.setSlope (ff::expRange (k[damp], 0.004, 2.5));
        depthSamples = 0.001 * swingMs * fs * k[depth] * k[depth];
        lpgAmount = std::pow ((double) k[lpg], 0.7);
        wet = k[mix];
        level = 5.0 * std::pow ((double) k[volume], 2.32); // x1 at noon
    }
    double process (double x) noexcept
    {
        const auto in = ff::jfetCurve (dc.highpass (x), 1.4, 1.0);
        const auto delay = 0.001 * centreMs * fs + depthSamples * random.next();
        const auto delayed = bbd.process (in, delay, 0.6);
        const auto e = env.process (in);
        // the envelope opens the filter, up to 7 octaves for a loud note with LPG up
        const auto target = restHz * std::exp2 (7.0 * lpgAmount * e / (e + 0.05));
        hz += 0.02 * (target - hz);
        const auto w = gate.process (delayed, std::min (hz, 9000.0), 0.72);
        return level * ((1.0 - wet) * in + wet * w);
    }

private:
    double fs = 48000.0, depthSamples = 0.0, lpgAmount = 0.5, wet = 0.5, level = 1.0, hz = restHz;
    ff::RandomSteps random;
    ehx::BbdLine bbd;
    ff::MovingLowPass gate;
    ff::Envelope env;
    ff::OnePole dc;
};
} // namespace shallowwater

class FairfieldShallowWater final : public CircuitPedal<shallowwater::Model>
{
public:
    FairfieldShallowWater() : CircuitPedal (makeInfo()) { setOversamplingStages (0); }

    static PedalInfo makeInfo()
    {
        return ff::makeInfo ("fairfieldshallowwater", "Shallow Water",
                             { ff::knob ("Rate", 0.5f), ff::knob ("LPG", 0.7f), ff::knob ("Damp", 0.4f),
                               ff::knob ("Mix", 1.0f), ff::knob ("Depth", 0.5f), ff::knob ("Volume", 0.5f) });
    }
};
} // namespace pe
