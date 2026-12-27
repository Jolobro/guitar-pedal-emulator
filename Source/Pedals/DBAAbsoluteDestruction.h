#pragma once

// Death By Audio Absolute Destruction: two upside-down transistors and a small power amplifier chip whose two inputs are
// played off against each other.
//
// From the trace by Enrico, AlexS and fuzzhead on Dirtbox Layouts (Dec 2020, corrected May 2021; tested by several
// builders), and Death By Audio's manual for what it should do.
//   In: 100n -> Q1 (MPSA05, collector and emitter swapped: 910k up from the base, 180k up from the emitter, which is the
//     output). 100n -> Q2, the same, but with GAIN (1M log) + 4k64 from its output back to its base.
//   100n -> M, the heart of it: OVERLOAD (1M linear) runs from M to 6n8 and on to the chip's + input, with its wiper on
//     the - input. One 3.6 V zener (1N5227B) goes from M to +, another from - to M; 220p from + to ground.
//   LM386 (JRC386) with 1k between its gain pins: x41. 100u, 221R, two more zeners to ground which clip like plain
//     silicon diodes, VOLUME (100k log).
//
// What OVERLOAD does, all of it out of this circuit:
//   - none (on the right): - is tied to M, and the chip amplifies like any other: a square, gated fuzz.
//   - further left, - loses its hold on M and hears it mostly through its zener, on the way down only, as + does on the
//     way up. Either way the output goes up: an octave above.
//   - all the way, 6n8 also joins the two inputs, and holds whatever voltage the zeners have put between them. While the
//     signal is strong that pins the chip to its supply: silence ("your sound will duck completely into the void").
//     As the note fades it lets go, and what comes back is as loud as ever ("before it returns ... with a relentless
//     vengeance").
//
// Judgment calls:
//   - Reverse gain of the MPSA05s: 8 (builders found everything from "no gain" to "too much" by swapping them).
//   - The 3.6 V zeners are soft: 1 uA at 1 V, 20 mA at 3.6 V, a straight line on a log scale in between.
//   - Inside the chip: 50k from each input to ground, conducting below -0.6 V; an output that swings from 0.5 to 8.3 V;
//     and the bias on pin 7 (4u7) that follows the - input with 35 ms to spare.
//   - The guitar is a 5k source, as in the other fuzzes. What comes next has a coupling capacitor, or the output
//     capacitor's charge would sit in the sound as DC for seconds.
//   - The sliders' own scratching isn't modelled, but GAIN carries Q2's bias, so moving it does thump.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace absolutedestruction
{
using cs::Circuit;

enum Knob { volume, overload, gain, numKnobs };

constexpr double supply = 9.0;
constexpr double siIs = 1e-14;                                              // any silicon junction going forwards
constexpr double leakAt1V = 1e-6, zenerVolts = 3.6, zenerAmps = 20e-3;      // 1N5227B, going backwards
constexpr double overloadOhms = 1e6, gainLeast = 4.64e3, gainOhms = 1e6, volumeOhms = 100e3;
constexpr double chipGain = 1.0 + 30e3 / (150.0 + 1.0 / (1.0 / 1350.0 + 1.0 / 1e3)); // 15k round the inside, 1k across pins 1 and 8
constexpr double chipLow = 0.5, chipHigh = 8.3, chipInputOhms = 50e3, chipInputLift = 1.3;

/** Q1, Q2, the zeners and what the chip's inputs draw. */
class Stages
{
public:
    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12);
        const auto rail = c.node(), guitar = c.node(), in = c.node(), b1 = c.node(), e1 = c.node(), b2 = c.node(), e2 = c.node();
        c.voltageSource (rail, Circuit::gnd, supply);
        input = c.voltageSource (guitar);
        c.resistor (guitar, in, 5e3);
        const cs::BjtModel mpsa05 { 2e-14, 200.0, 8.0, 1.0 };
        c.capacitor (in, b1, 100e-9);
        c.resistor (rail, b1, 910e3);
        c.resistor (rail, e1, 180e3);
        c.bjt (Circuit::gnd, b1, e1, false, mpsa05); // the collector at the bottom
        c.capacitor (e1, b2, 100e-9);
        gainPot = c.resistor (b2, e2, 100e3);
        c.resistor (rail, e2, 180e3);
        c.bjt (Circuit::gnd, b2, e2, false, mpsa05);

        const auto m = c.node(), minus = c.node(), plus = c.node(), end = c.node();
        c.capacitor (e2, m, 100e-9);
        overTop = c.resistor (m, minus, 0.5 * overloadOhms);
        overBottom = c.resistor (minus, end, 0.5 * overloadOhms);
        c.capacitor (end, plus, 6.8e-9);
        c.capacitor (plus, Circuit::gnd, 220e-12);
        zener (minus, m);
        zener (m, plus);
        for (const auto pin : { minus, plus })
        {
            c.resistor (pin, Circuit::gnd, chipInputOhms);
            c.diode (Circuit::gnd, pin, siIs, 1.0);
        }
        minusProbe = c.addProbe (minus);
        plusProbe = c.addProbe (plus);
        c.prepare (fs);
        rest = { c.v (e1), c.v (e2) };
    }

    void reset() { c.reset(); }

    void set (double gainTurned, double overloadTurned)
    {
        c.setResistance (gainPot, gainLeast + gainOhms * cs::audioTaper (gainTurned));
        c.setResistance (overTop, 1.0 + overloadOhms * overloadTurned);
        c.setResistance (overBottom, 1.0 + overloadOhms * (1.0 - overloadTurned));
    }

    void process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
    }

    double minus() const noexcept { return c.probe (minusProbe); }
    double plus() const noexcept { return c.probe (plusProbe); }

    /** The two transistors' outputs with no signal, for tests. */
    std::array<double, 2> rest {};

private:
    /** Forwards a plain diode; backwards a soft knee, an exponential through the two points of the data sheet. */
    void zener (int anode, int cathode)
    {
        const auto volts = (zenerVolts - 1.0) / std::log (zenerAmps / leakAt1V);
        c.diode (anode, cathode, siIs, 1.0);
        c.diode (cathode, anode, leakAt1V * std::exp (-1.0 / volts), volts / cs::thermalVoltage);
    }

    Circuit c;
    int input = 0, gainPot = 0, overTop = 0, overBottom = 0, minusProbe = 0, plusProbe = 0;
};

/** What the chip drives. */
class Output
{
public:
    void prepare (double fs)
    {
        c = {};
        const auto chip = c.node(), a = c.node(), clip = c.node(), wiper = c.node(), out = c.node();
        input = c.voltageSource (chip);
        c.capacitor (chip, a, 100e-6);
        c.resistor (a, clip, 221.0);
        c.diodePair (clip, Circuit::gnd, siIs, 1.0);
        volTop = c.resistor (clip, wiper, 0.5 * volumeOhms);
        volBottom = c.resistor (wiper, Circuit::gnd, 0.5 * volumeOhms);
        c.capacitor (wiper, out, 100e-9);
        c.resistor (out, Circuit::gnd, 1e6);
        outProbe = c.addProbe (out);
        c.prepare (fs);
    }

    void reset (double chipVolts)
    {
        c.setSource (input, chipVolts);
        c.reset();
    }

    void set (double turned)
    {
        const auto v = cs::audioTaper (turned);
        c.setResistance (volTop, 1.0 + volumeOhms * (1.0 - v));
        c.setResistance (volBottom, 1.0 + volumeOhms * v);
    }

    double process (double chipVolts) noexcept
    {
        c.setSource (input, chipVolts);
        c.process();
        return c.probe (outProbe);
    }

private:
    Circuit c;
    int input = 0, volTop = 0, volBottom = 0, outProbe = 0;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double fs)
    {
        stages.prepare (fs);
        output.prepare (fs);
        biasRate = 1.0 - std::exp (-1.0 / (7.5e3 * 4.7e-6 * fs));
        reset();
    }

    void reset()
    {
        stages.reset();
        bias = biasFor (0.0);
        chip = bias;
        output.reset (chip);
    }

    void setControls (const KnobValues& k)
    {
        stages.set (k[gain], k[overload]);
        output.set (k[volume]);
    }

    double process (double vin) noexcept
    {
        stages.process (vin);
        const auto minus = stages.minus(), plus = stages.plus();
        bias += biasRate * (biasFor (minus) - bias);
        chip = limited (bias + chipGain * (plus - minus));
        return output.process (chip);
    }

    /** The chip's output voltage, for tests. */
    double chipOutput() const noexcept { return chip; }
    const Stages& transistors() const noexcept { return stages; }

private:
    /** Pin 7: halfway between the supply and the - input's inside end. */
    static double biasFor (double minus) noexcept { return 0.5 * (supply + minus + chipInputLift); }

    static double limited (double v) noexcept
    {
        constexpr double knee = 0.1;
        auto over = [] (double x) { return x > 30.0 ? x : std::log1p (std::exp (x)); };
        return v - knee * over ((v - chipHigh) / knee) + knee * over ((chipLow - v) / knee);
    }

    Stages stages;
    Output output;
    double bias = 5.15, biasRate = 1e-4, chip = 5.15;
};
} // namespace absolutedestruction

class DBAAbsoluteDestruction final : public CircuitPedal<absolutedestruction::Model>
{
public:
    DBAAbsoluteDestruction() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        PedalInfo info { "dbaabsolutedestruction", "Absolute Destruction", "Death By Audio", juce::Colour (0xffa9a7a6), juce::Colour (0xff101010),
                         {
                             { "Volume", 0.6f, formatPercent },
                             { "Overload", 0.3f, formatPercent },
                             { "Gain", 0.5f, formatPercent },
                         } };
        return withHelp (info, { "master volume, the last thing in the pedal.",
                                 "to the left for more destruction: first a blooming octave above, then the signal starts to eat itself. All the way over, "
                                 "loud notes vanish completely and come roaring back as they fade.",
                                 "to the right for more. Together with OVERLOAD it also decides how long a note stays swallowed." });
    }
};
} // namespace pe
