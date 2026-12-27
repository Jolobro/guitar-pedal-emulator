#pragma once

// Crowther Audio Hot Cake, simulated at component level.
//
// Circuit: Aion FX's Anomaly build document (v1.0.3), which Aion traced from a 2008 Hot Cake, the
// revision with the "Bluesberry" and "XLF" switches inside the box. Designators are Aion's.
// There are no clipping diodes: the distortion is one TL071 hitting its own supply rails.
//
//   - Supply: 9 V through D1 and R12 220R = VA. VC feeds the bias divider R9 82k / R10 100k + C10 47u
//     (VB, ~4.6 V) and the base of Q1. Normally VC = VA. Bluesberry puts Z2 (2V7) between VA and VC
//     and adds R11 220k from VA to VB, which brings the bias back to almost the same voltage.
//   - IC1, non-inverting: C1 10n, R1 1M to VB, R2 10k. Gain leg C2 10u, R4 220R, DRIVE 50k-C to ground.
//     Feedback is a T: out, R5 10k, node n, R3 100k, inverting input, with C7 82n + R7 1k from n to ground.
//     So the highs are fed back less and the op-amp's output gets up to 20 dB of treble boost.
//   - PRESENCE 50k-B between n (the flat signal) and the output smoothed by R6 10k / C6 22n. Clockwise
//     picks the second: a broad upper-mid peak, and all of the op-amp's hard clipping.
//   - C8 47n (XLF adds C9 100n across it), LEVEL 50k-A, R8 1k.
//   - Q1 (PNP): emitter on the output, base on VC, collector into the TL071's offset-null pin 5. When the
//     output climbs a diode drop past VC, its current unbalances the input stage and holds the output
//     there. With VC = VA that never happens; in Bluesberry it rounds off the top of the waveform before
//     the chip hits its rail. Modelled as Q1's junction drawing that current from the integrating node.
//
// Judgment calls: VA 8.45 V under load; the TL071 swings from 1.4 V to VA - 0.75 V; Z2 drops only 1.7 V
// at the ~30 uA it gets here (low-voltage zeners have a very soft knee); a 1M amp input load.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace hotcake
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, presence, drive, xlf, bluesberry };

    static constexpr double va = 8.45, zenerDrop = 1.7;

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12); // a 1M bias resistor ahead of a lot of gain: see setDcLeak
        // supply and bias
        const auto rVa = c.node(), rVc = c.node(), rVb = c.node();
        c.voltageSource (rVa, Circuit::gnd, va);
        vcSource = c.voltageSource (rVc, Circuit::gnd, va);
        c.resistor (rVc, rVb, 82e3);              // R9
        c.resistor (rVb, Circuit::gnd, 100e3);    // R10
        r11 = c.resistor (rVa, rVb, open);        // R11, only in Bluesberry
        c.capacitor (rVb, Circuit::gnd, 47e-6);   // C10

        // IC1
        const auto in = c.node(), a = c.node(), plus = c.node(), minus = c.node(), out = c.node();
        const auto leg = c.node(), dr = c.node(), n = c.node(), shelf = c.node();
        input = c.voltageSource (in);
        c.capacitor (in, a, 10e-9);               // C1
        c.resistor (a, rVb, 1e6);                 // R1
        c.resistor (a, plus, 10e3);               // R2
        const auto inner = c.slowOpAmp (plus, minus, out, 1.4, va - 0.75, 3.0e6, 13.0e6);
        c.diode (inner, rVc, 1.4e-15, 1.0);       // Q1
        c.capacitor (minus, leg, 10e-6);          // C2
        c.resistor (leg, dr, 220.0);              // R4
        drivePot = c.resistor (dr, Circuit::gnd, 25e3);
        c.resistor (minus, n, 100e3);             // R3
        c.resistor (n, out, 10e3);                // R5
        c.capacitor (n, shelf, 82e-9);            // C7
        c.resistor (shelf, Circuit::gnd, 1e3);    // R7

        // Presence, XLF, Level
        const auto smooth = c.node(), pw = c.node(), x = c.node(), top = c.node(), wiper = c.node(), o = c.node();
        c.resistor (out, smooth, 10e3);           // R6
        c.capacitor (smooth, Circuit::gnd, 22e-9); // C6
        presTop = c.resistor (smooth, pw, 25e3);  // PRESENCE lug 3 - wiper
        presBottom = c.resistor (pw, n, 25e3);    // PRESENCE wiper - lug 1
        c.capacitor (pw, top, 47e-9);             // C8
        xlfSwitch = c.resistor (pw, x, open);
        c.capacitor (x, top, 100e-9);             // C9
        levelTop = c.resistor (top, wiper, 25e3);
        levelBottom = c.resistor (wiper, Circuit::gnd, 25e3);
        c.resistor (wiper, o, 1e3);               // R8
        c.resistor (o, Circuit::gnd, 1e6);        // amp input

        outProbe = c.addProbe (o);
        icProbe = c.addProbe (out);
        bias = rVb;
        ic = out;
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        auto r = [] (double ohms) { return std::max (1.0, ohms); };
        c.setResistance (drivePot, r (50e3 * cs::audioTaper (1.0 - k[drive]))); // reverse log
        c.setResistance (presTop, r (50e3 * (1.0 - k[presence])));
        c.setResistance (presBottom, r (50e3 * k[presence]));
        const auto v = cs::audioTaper (k[level]);
        c.setResistance (levelTop, r (50e3 * (1.0 - v)));
        c.setResistance (levelBottom, r (50e3 * v));
        c.setResistance (xlfSwitch, k[xlf] >= 0.5f ? 1.0 : open);
        const bool blue = k[bluesberry] >= 0.5f;
        c.setResistance (r11, blue ? 220e3 : open);
        c.setSource (vcSource, blue ? va - zenerDrop : va);
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    /** For tests: the op-amp's output on the last sample, its DC level, the bias voltage, the solver. */
    double opAmpOut() const noexcept { return c.probe (icProbe); }
    double opAmpDc() const noexcept { return c.v (ic); }
    double biasVolts() const noexcept { return c.v (bias); }
    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double open = 1e9;
    Circuit c;
    int input = 0, vcSource = 0, outProbe = 0, icProbe = 0, bias = 0, ic = 0, r11 = 0, drivePot = 0;
    int presTop = 0, presBottom = 0, xlfSwitch = 0, levelTop = 0, levelBottom = 0;
};
} // namespace hotcake

class CrowtherHotCake final : public CircuitPedal<hotcake::Model>
{
public:
    CrowtherHotCake() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec xlf { "XLF", 0.0f, {} }, blue { "Bluesberry", 0.0f, {} };
        for (auto* s : { &xlf, &blue })
        {
            s->isSwitch = true;
            s->format = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        }
        return { "crowtherhotcake", "Hot Cake", "Crowther Audio",
                 juce::Colour (0xffe9e3d3), juce::Colour (0xff17181c),
                 { { "Level", 0.5f, dial }, { "Presence", 0.5f, dial }, { "Drive", 0.5f, dial }, xlf, blue } };
    }
};
} // namespace pe
