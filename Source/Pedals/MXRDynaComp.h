#pragma once

// MXR Dyna Comp (M102): component-level simulation of the two-knob compressor.
//
// Circuit: General Guitar Gadgets' "Dynacomp Vintage" schematic (2011), the same as R.G. Keen's drawing (GEO, 1999):
//   C1 10n, R2 10k, 1M bias -> Q1 follower -> C6 1u -> CA3080, inverting input. The signal reaches the other input
//   through the 2k trimmer, which has R11 15k || C10 10n, then C8 1u, to ground: only a ninth of it is left across
//   the inputs below 1 kHz, and more and more above. The 3080's load, R14 150k || C11 1n, takes that treble off again.
//   -> Q5 phase splitter (10k / 10k). Emitter -> C15 47n, R20 10k, OUTPUT 50k log.
//   Detector: both phases through 10n into Q2 / Q3 (1M and a clamping diode at each base), which pull C16 10u down on
//   the peaks. R18 150k charges it back up. Q4 follows C16 and feeds the 3080's gain pin through SENSITIVITY and R12 27k.
//
// The 3080: current out = (gain pin current) * tanh (input / 2 VT). Into its 150k load that is a voltage source behind
// 150k, so the solver takes it as it is; the clamp is how far its output can swing on 9 V.
//
// SENSITIVITY is 470k reverse log, from Dunlop's own M102 spare parts list (the drawings say 500k; GGG has it linear).
//
// To test against: the manual of MXR's '76 reissue (CSP-028) gives 36 dB maximum compression, 5 ms attack, 1 s release.
//
// Judgment calls: the trimmer is set for perfect balance, so no thump as the gain moves; the pedal's hiss is left out;
// 2N5089 transistors as GGG has them, but 2N3904 in the detector (Keen allows either): the solver's transistors keep
// their gain at any current, and a gain of 1000 there mutes the pedal for 10 ms after a hard note, while with 290 it
// is within 1 dB after 2 ms and settled by about 5; the 3080's swing (0.2 to 8.4 V); 5k source; 47n into 1M as the next input.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace mxrdyna
{
using cs::Circuit;

enum Knob { output, sensitivity, numKnobs };

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    static constexpr double supply = 9.0, bias = supply * 27.0 / 83.0, load = 150e3;

    void prepare (double fs)
    {
        const auto npn = cs::models::n2n5089();
        {
            auto& c = front;
            c = {};
            c.setDcLeak (1e-12);
            const auto vcc = c.node(), vb = c.node(), src = c.node(), in = c.node(), a = c.node(), b = c.node(), e = c.node(),
                       minus = c.node(), wiper = c.node(), plus = c.node(), low = c.node();
            c.voltageSource (vcc, Circuit::gnd, supply);
            c.voltageSource (vb, Circuit::gnd, bias);
            input = c.voltageSource (src);
            c.resistor (src, in, 5e3);
            c.resistor (in, Circuit::gnd, 1.5e6);    // R1
            c.capacitor (in, a, 10e-9);              // C1
            c.resistor (a, b, 10e3);                 // R2
            c.resistor (b, vb, 1e6);                 // R3
            c.bjtActive (vcc, b, e, false, npn);     // Q1
            c.resistor (e, Circuit::gnd, 10e3);      // R5
            c.capacitor (e, minus, 1e-6);            // C6
            c.resistor (minus, Circuit::gnd, 1e6);   // R8
            c.resistor (minus, wiper, 1e3);          // Tr1, centred
            c.resistor (wiper, plus, 1e3);
            c.resistor (wiper, vcc, 470e3);          // R10
            c.resistor (plus, Circuit::gnd, 1e6);    // R7
            c.resistor (plus, low, 15e3);            // R11
            c.capacitor (plus, low, 10e-9);          // C10
            c.capacitor (low, Circuit::gnd, 1e-6);   // C8
            minusProbe = c.addProbe (minus);
            plusProbe = c.addProbe (plus);
            c.prepare (fs);
        }
        {
            auto& c = back;
            c = {};
            c.setDcLeak (1e-12);
            const auto vcc = c.node(), ota = c.node(), drive = c.node(), col = c.node(), em = c.node(),
                       b2 = c.node(), b3 = c.node(), env = c.node(), follow = c.node(), pinIn = c.node(), pin = c.node();
            c.voltageSource (vcc, Circuit::gnd, supply);
            otaSource = c.voltageSource (drive, Circuit::gnd, bias);
            c.resistor (drive, ota, load);           // R14
            c.capacitor (ota, Circuit::gnd, 1e-9);   // C11
            c.clamp (ota, 0.2, 8.4, 100.0, 0.05);
            c.bjt (col, ota, em, false, npn);        // Q5
            c.resistor (vcc, col, 10e3);             // R19
            c.resistor (em, Circuit::gnd, 10e3);     // R21

            c.capacitor (col, b2, 10e-9);            // C13
            c.capacitor (em, b3, 10e-9);             // C14
            for (const auto base : { b2, b3 })       // D2, R16, Q2 and D3, R17, Q3
            {
                c.diode (Circuit::gnd, base, 2.52e-9, 1.752);
                c.resistor (base, Circuit::gnd, 1e6);
                c.bjt (env, base, Circuit::gnd, false, cs::models::n2n3904());
            }
            c.resistor (vcc, env, 150e3);            // R18
            c.capacitor (env, Circuit::gnd, 10e-6);  // C16
            c.bjtActive (vcc, env, follow, false, npn); // Q4
            sensPot = c.resistor (follow, pinIn, 470e3);
            c.resistor (pinIn, pin, 27e3);           // R12
            c.diode (pin, Circuit::gnd, 1e-15, 1.0); // the gain pin: a current mirror's junction

            const auto o = c.node(), top = c.node(), out = c.node(), next = c.node();
            c.capacitor (em, o, 47e-9);              // C15
            c.resistor (o, top, 10e3);               // R20
            volTop = c.resistor (top, out, 25e3);
            volBottom = c.resistor (out, Circuit::gnd, 25e3);
            c.capacitor (out, next, 47e-9);
            c.resistor (next, Circuit::gnd, 1e6);

            outProbe = c.addProbe (next);
            pinInProbe = c.addProbe (pinIn);
            pinProbe = c.addProbe (pin);
            envProbe = c.addProbe (env);
            splitProbe = c.addProbe (em);
            c.prepare (fs);
        }
        reset();
    }

    void reset()
    {
        front.reset();
        back.setSource (otaSource, bias);
        back.reset();
        front.setSource (input, 0.0);
        front.process();
        back.process();
        gainCurrent = pinCurrent();
    }

    void setControls (const KnobValues& k)
    {
        back.setResistance (sensPot, std::max (1.0, 470e3 * cs::audioTaper (1.0 - (double) k[sensitivity])));
        const auto v = cs::audioTaper (k[output]);
        back.setResistance (volTop, std::max (1.0, 50e3 * (1.0 - v)));
        back.setResistance (volBottom, std::max (1.0, 50e3 * v));
    }

    double process (double vin) noexcept
    {
        front.setSource (input, vin);
        front.process();
        const auto across = front.probe (plusProbe) - front.probe (minusProbe);
        // the gain current comes from the 10 uF capacitor, so a sample's delay in it changes nothing
        back.setSource (otaSource, bias + load * gainCurrent * std::tanh (across / (2.0 * cs::thermalVoltage)));
        back.process();
        gainCurrent = pinCurrent();
        return back.probe (outProbe);
    }

    /** For tests: the 3080's gain current (A), the envelope capacitor and the splitter's emitter (V). */
    double gainPinCurrent() const noexcept { return gainCurrent; }
    double envelope() const noexcept { return back.probe (envProbe); }
    double splitter() const noexcept { return back.probe (splitProbe); }
    long failures() const noexcept { return (long) front.statFailures + (long) back.statFailures; }

private:
    double pinCurrent() const noexcept { return std::max (0.0, (back.probe (pinInProbe) - back.probe (pinProbe)) / 27e3); }

    Circuit front, back;
    int input = 0, minusProbe = 0, plusProbe = 0;
    int otaSource = 0, sensPot = 0, volTop = 0, volBottom = 0, outProbe = 0, pinInProbe = 0, pinProbe = 0, envProbe = 0, splitProbe = 0;
    double gainCurrent = 0.0;
};
} // namespace mxrdyna

class MXRDynaComp final : public CircuitPedal<mxrdyna::Model>
{
public:
    MXRDynaComp() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        return withHelp ({ "mxrdynacomp", "Dyna Comp", "MXR", juce::Colour (0xffe0202a), juce::Colour (0xff1c1214),
                           { { "Output", 0.8f, dial }, { "Sensitivity", 0.5f, dial } } },
                         { "How loud the pedal is",
                           "How much it squeezes: higher brings quiet notes further up, for more sustain and more squash" });
    }
};
} // namespace pe
