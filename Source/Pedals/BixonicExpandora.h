#pragma once

// Bixonic Expandora, from R.G. Keen's trace (geofex) checked against Harald Sabro's
// verified vero layout. Two uncompensated-ish LM308s in series: an inverting Gain stage
// (100k in, 1M Gain pot) and a non-inverting stage whose feedback is a photocell plus the
// two internal mode-switch resistors. A 4558 follows IC1's positive peaks and *dims* the
// opto's LED as you play harder, so the photocell's resistance and the gain rise: an
// expander (hence the name), which makes notes bloom and decays fall away. Then 1.1k into
// back-to-back 1N914s, a passive low-pass Tone, and a 4558 Level stage.
//
// The LM308's narrow bandwidth (about 1 MHz, 0.3 V/us with its 33 pF) is simulated: at
// these gains it rolls off the top end and is a large part of the sound.

#include "CircuitPedal.h"
#include "CircuitSolver.h"
#include "LovetoneParts.h"

namespace pe
{
namespace bx
{
using cs::Circuit;

class ExpandoraModel
{
public:
    static constexpr int controlInterval = 64;
    static constexpr bool alwaysUpdate = true; // the photocell moves with the playing
    /** D1 and D2: the V3's two Lo/Hi slide switches. Lo (switch value 1) puts its resistor
        across IC2's feedback, lowering the gain: both Lo = crunch, both Hi = the most gain. */
    enum Knob { gain, tone, level, d1, d2 };

    void prepare (double newFs)
    {
        fs = newFs;
        c = {};
        const auto in = c.node(), i1 = c.node(), m1 = c.node();
        o1 = c.node();
        const auto na = c.node(), nb = c.node(), p2 = c.node(), m2 = c.node(), g1 = c.node();
        const auto g2 = c.node(), o2 = c.node(), c1 = c.node(), clip = c.node(), tw = c.node();
        const auto lp = c.node(), e1 = c.node(), m3 = c.node(), o3 = c.node();
        out = c.node();
        constexpr double lm308Swing = 3.5, jrcSwing = 3.3, gbw = 1.0e6, slew = 0.3e6;
        input = c.voltageSource (in);
        c.capacitor (in, i1, 1e-6);
        c.resistor (i1, m1, 100e3);
        c.slowOpAmp (Circuit::gnd, m1, o1, -lm308Swing, lm308Swing, gbw, slew);
        gainPot = c.resistor (m1, o1, 500e3);
        c.capacitor (o1, na, 1e-6);
        c.resistor (na, Circuit::gnd, 2.2e6);
        c.capacitor (na, nb, 22e-9);
        c.resistor (nb, Circuit::gnd, 2.2e6);
        c.resistor (nb, p2, 43e3);
        c.capacitor (p2, Circuit::gnd, 1e-9);
        c.slowOpAmp (p2, m2, o2, -lm308Swing, lm308Swing, gbw, slew);
        c.resistor (m2, g1, 560.0);
        c.capacitor (g1, Circuit::gnd, 4.7e-6);
        c.resistor (m2, g2, 47.0);
        c.capacitor (g2, Circuit::gnd, 2.2e-6);
        c.capacitor (m2, o2, 100e-12);
        photocell = c.resistor (m2, o2, 4e3);
        sw1 = c.resistor (m2, o2, 1.1e3);
        sw2 = c.resistor (m2, o2, 560.0);
        // clipper
        c.resistor (o2, c1, 1.1e3);
        c.capacitor (c1, clip, 4.7e-6);
        c.diodePair (clip, Circuit::gnd, 2.52e-9, 1.752);
        // tone (100k reverse-audio as a variable resistor) and level
        tonePot = c.resistor (clip, tw, 10e3);
        c.resistor (tw, lp, 1.5e3);
        c.capacitor (lp, Circuit::gnd, 3.3e-9);
        c.capacitor (lp, e1, 0.1e-6);
        c.resistor (e1, m3, 1e6);
        c.opAmp (Circuit::gnd, m3, o3, -jrcSwing, jrcSwing);
        levelPot = c.resistor (m3, o3, 500e3);
        c.capacitor (o3, out, 1e-6);
        c.resistor (out, Circuit::gnd, 1.1e3);
        c.resistor (out, Circuit::gnd, 1e6);

        cell.rDark = 2.0e6;
        cell.rAt1mA = 2.5e3;
        cell.gamma = 0.85;
        cell.tauOn = 0.005;
        cell.tauOff = 0.04;
        cell.prepare (fs / controlInterval);
        attack = lt::onePole (50e-6, fs);
        release = lt::onePole (100e3 * 0.1e-6, fs);
        outProbe = c.addProbe (out);
        o1Probe = c.addProbe (o1);
        c.prepare (fs);
        reset();
    }

    void reset()
    {
        envelope = 0.0;
        cell.reset (ledMa (0.0));
        c.setResistance (photocell, cell.resistance());
        c.reset();
    }

    void setControls (const KnobValues& k)
    {
        c.setResistance (gainPot, std::max (100.0, 1e6 * std::clamp ((double) k[gain], 0.0, 1.0)));
        c.setResistance (tonePot, std::max (10.0, 100e3 * cs::audioTaper (1.0 - (double) k[tone])));
        c.setResistance (levelPot, std::max (100.0, 1e6 * std::clamp ((double) k[level], 0.0, 1.0)));
        constexpr double open = 1e12;
        c.setResistance (sw2, k[d1] >= 0.5f ? 560.0 : open);
        c.setResistance (sw1, k[d2] >= 0.5f ? 1.1e3 : open);
        // photocell at the control rate
        c.setResistance (photocell, cell.process (ledMa (envelope)));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        // 1N914 peak detector on IC1's output into 0.1u || 100k
        const auto peak = c.probe (o1Probe) - 0.55;
        envelope += (peak > envelope ? attack : release) * ((peak > envelope ? peak : 0.0) - envelope);
        return c.probe (outProbe);
    }

private:
    /** LED current: 4558 (x17.1) and a PNP follower raise the LED's cathode with the envelope. */
    static double ledMa (double env) noexcept
    {
        const auto emitter = 4.5 + std::clamp (17.1 * std::max (0.0, env), 0.0, 3.9);
        const auto headroom = 9.0 - 1.2 - emitter;
        constexpr double knee = 0.05;
        const auto soft = headroom / knee > 30.0 ? headroom / knee : std::log1p (std::exp (headroom / knee));
        return 1000.0 * knee * soft / 4747.0;
    }

    Circuit c;
    lt::Ldr cell;
    double fs = 192000.0, envelope = 0.0, attack = 0.1, release = 0.001;
    int input = 0, out = 0, outProbe = 0, o1 = 0, gainPot = 0, tonePot = 0, levelPot = 0, photocell = 0, sw1 = 0, sw2 = 0, o1Probe = 0;
};
} // namespace bx

class BixonicExpandora final : public CircuitPedal<bx::ExpandoraModel>
{
public:
    BixonicExpandora() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto loHi = [] (float v) { return juce::String (v >= 0.5f ? "Lo" : "Hi"); };
        return { "bixonicexpandora", "Expandora", "Bixonic",
                 juce::Colour (0xffd3d6da), juce::Colour (0xffc8102e),
                 {
                     { "Gain", 0.5f, dial },
                     { "Tone", 0.5f, dial },
                     { "Level", 0.33f, dial },
                     { "D1", 0.0f, loHi, true },
                     { "D2", 1.0f, loHi, true },
                 } };
    }
};
} // namespace pe
