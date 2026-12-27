#pragma once

// Moogerfooger MF-109S Saturator: the family's input stage as an effect, with an envelope on its
// gain, plus the Minimoog Model D's noise. It only ever existed as a plug-in.
//
//   in -+- DRIVE - (+) --------------- OUTPUT - out
//       |    ^      ^
//       |  AMOUNT   +- TONE <- noise (WHITE / RED) x envelope x ENV AMOUNT
//       +- SENSITIVITY - envelope follower (FOLLOW RATE)
//
// From its manual: DRIVE and OUTPUT -21 to +21 dB; the envelope moves DRIVE up (AMOUNT right:
// expansion, harder drive the harder you play) or down (left: compression); SENSITIVITY only scales
// what the follower hears; noise is added after DRIVE, silent until its ENV. AMOUNT goes above noon;
// below noon it can only pull down noise brought in by a CV, so without one that half is silent;
// TONE is a 2-pole passive low-pass; RED falls 6 dB per octave; FOLLOW RATE reaches twice as far
// both ways as the MF-101S's.
// Guesses: AMOUNT's span (42 dB, the DRIVE knob's whole travel), SENSITIVITY +/-20 dB, TONE 60 Hz
// to 18 kHz, the noise's level.

#include "MoogerParts.h"

namespace pe
{
namespace moog109
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { amount, followRate, sensitivity, drive, output, tone, colour, noiseAmount };

    static double toneHz (double v) noexcept { return mf::expRange (v, 60.0, 18000.0); }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        follower.prepare (fs);
        red.setHz (30.0, fs);
        fade = mf::onePole (0.003, fs);
        spread = std::sqrt (fs / 48000.0); // keeps the noise per Hz the same at any rate
        reset();
    }
    void reset()
    {
        input.reset();
        follower.reset();
        red.reset();
        tone1.reset();
        tone2.reset();
        noise.state = 90210u;
        redness = redTarget;
    }
    void setControls (const KnobValues& k)
    {
        driveDb = mf::levelDb (k[drive]);
        out = mf::levelGain (k[output]);
        span = 42.0 * (2.0 * k[amount] - 1.0);
        hearing = mf::dbToGain (40.0 * (k[sensitivity] - 0.5));
        follower.setRate (k[followRate], 2.0);
        redTarget = k[colour] >= 0.5f ? 1.0 : 0.0;
        hiss = std::pow (std::max (0.0, 2.0 * k[noiseAmount] - 1.0), 2.0);
        tone1.setHz (toneHz (k[tone]), fs);
        tone2.setHz (toneHz (k[tone]), fs);
    }
    double process (double x) noexcept
    {
        follower.process (hearing * x);
        const auto e = follower.control();
        const auto driven = input.process (x, mf::dbToGain (std::clamp (driveDb + span * e, -42.0, 42.0)));

        const auto white = spread * noise.next();
        redness += fade * (redTarget - redness);
        const auto redNoise = 9.0 * red.lowpass (white);
        const auto hush = tone2.lowpass (tone1.lowpass (white + redness * (redNoise - white)));
        return out * (driven + 0.5 * hiss * e * hush);
    }
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? follower.control() : 0.0; }

private:
    double fs = 192000.0, driveDb = 0.0, out = 1.0, span = 0.0, hearing = 1.0, hiss = 0.0, spread = 1.0;
    double redness = 0.0, redTarget = 0.0, fade = 0.01;
    mf::DriveStage input;
    mf::EnvelopeFollower follower;
    mf::OnePole red, tone1, tone2;
    ff::Noise noise;
};
} // namespace moog109

class MoogMF109S final : public CircuitPedal<moog109::Model>
{
public:
    MoogMF109S() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return mf::makeInfo ("moogmf109s", "MF-109S Saturator",
                             { mf::bipolar ("Env Amount", 0.6f), mf::knob ("Follow Rate", 0.6f), mf::bipolar ("Sensitivity", 0.5f), mf::level ("Drive"), mf::level ("Output"),
                               { "Tone", 0.8f, [] (float v) { return mf::hz (moog109::Model::toneHz (v)); } }, mf::rocker ("Noise Colour", false, "White", "Red"),
                               mf::bipolar ("Noise Env Amount", 0.5f) });
    }
};
} // namespace pe
