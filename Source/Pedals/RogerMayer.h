#pragma once

// Roger Mayer "rocket" Axis Fuzz and Octavia, from Phillip Bryant's traces (fuzzcentral).
// Both share Roger's complementary input pair: a 2N3906 PNP whose emitter is fed back
// from the second transistor's collector through 47k (series feedback, unlike the
// Fuzz Face's shunt feedback), with the Fuzz/Drive pot bypassing that emitter to ground.
// Simulated at component level with the circuit solver, from a 9 V battery.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace rm
{
using cs::Circuit;

/** Axis Fuzz: Q1 2N3906, Q2 2N3904. Drive 2k lin in Q1's emitter, Volume 50k log. */
class AxisFuzzModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, fuzz, stock };

    void prepare (double fs)
    {
        c = {};
        const auto vcc = c.node(), src = c.node(), in = c.node(), bias = c.node();
        b1 = c.node(); e1 = c.node();
        const auto m = c.node(), dr = c.node(), snub = c.node();
        b2 = c.node(); c2 = c.node(); e2 = c.node();
        const auto tap = c.node(), vt = c.node();
        out = c.node();
        c.voltageSource (vcc, Circuit::gnd, 9.0);
        input = c.voltageSource (src);
        c.resistor (src, in, 5e3);        // guitar pickup's source resistance
        c.resistor (in, Circuit::gnd, 2.2e6);
        c.capacitor (in, b1, 0.1e-6);
        c.capacitor (b1, Circuit::gnd, 470e-12);
        c.resistor (b1, Circuit::gnd, 680e3);
        c.resistor (bias, b1, 820e3);
        c.resistor (vcc, bias, 180e3);
        c.capacitor (bias, Circuit::gnd, 22e-6);
        c.bjt (b2, b1, e1, true, cs::models::p2n3906());
        c.resistor (e1, m, 220.0);
        c.resistor (m, c2, 47e3);          // the feedback that sets the gain
        c.capacitor (m, dr, 22e-6);
        c.capacitor (dr, Circuit::gnd, 0.1e-6);
        drivePot = c.resistor (dr, Circuit::gnd, 2e3);
        c.resistor (b2, Circuit::gnd, 100e3);
        snubber = c.resistor (b2, snub, 220.0); // 220R + 1n from Q2's base, marked optional in the trace: the Stock switch.
                                                // With the loop's feedback it doesn't cut treble: it adds a small peak near 13 kHz.
        c.capacitor (snub, Circuit::gnd, 1e-9);
        c.bjt (c2, b2, e2, false, cs::models::n2n3904());
        c.resistor (e2, Circuit::gnd, 39e3);
        c.capacitor (e2, Circuit::gnd, 22e-6);
        c.resistor (c2, tap, 22e3);
        c.resistor (tap, vcc, 10e3);
        c.capacitor (tap, vt, 2.2e-6);
        volTop = c.resistor (vt, out, 25e3);
        volBottom = c.resistor (out, Circuit::gnd, 25e3);
        c.resistor (out, Circuit::gnd, 1e6); // amp input
        outProbe = c.addProbe (out);
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        c.setResistance (drivePot, std::max (2.0, 2e3 * (1.0 - (double) k[fuzz])));
        const auto a = cs::audioTaper (k[volume]);
        c.setResistance (volTop, std::max (5.0, 50e3 * (1.0 - a)));
        c.setResistance (volBottom, std::max (5.0, 50e3 * a));
        c.setResistance (snubber, k[stock] >= 0.5f ? 220.0 : 1e12);
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    /** Bias voltages at rest, for tests. */
    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "Q1 base", c.v (b1) }, { "Q1 emitter", c.v (e1) }, { "Q2 base", c.v (b2) },
                 { "Q2 collector", c.v (c2) }, { "Q2 emitter", c.v (e2) } };
    }

private:
    Circuit c;
    int input = 0, out = 0, outProbe = 0, drivePot = 0, volTop = 0, volBottom = 0, snubber = 0;
    int b1 = 0, e1 = 0, b2 = 0, c2 = 0, e2 = 0;
};

/** Octavia (rocket): the same input pair (Q2 an MPSA13 Darlington), a Darlington phase
    splitter, and two pre-biased 1N4148s that pick the larger of the two opposite-phase copies:
    full-wave rectification, which doubles the pitch. Then Volume 1M log and an emitter follower. */
class OctaviaModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, fuzz };

    void prepare (double fs)
    {
        c = {};
        const auto vcc = c.node(), src = c.node(), in = c.node(), b1 = c.node(), bias = c.node();
        const auto e1 = c.node(), m = c.node(), dr = c.node();
        c1 = c.node(); c2 = c.node(); c3 = c.node(); e3 = c.node(); rect = c.node(); e4 = c.node();
        const auto b2 = c.node(), e2 = c.node(), b3 = c.node();
        const auto a1 = c.node(), a2 = c.node(), vt = c.node(), vw = c.node();
        const auto b4 = c.node();
        out = c.node();
        c.voltageSource (vcc, Circuit::gnd, 9.0);
        input = c.voltageSource (src);
        c.resistor (src, in, 5e3);
        c.resistor (in, Circuit::gnd, 2.2e6);
        c.capacitor (in, b1, 0.01e-6);
        c.capacitor (b1, Circuit::gnd, 470e-12);
        c.resistor (b1, Circuit::gnd, 680e3);
        c.resistor (bias, b1, 820e3);
        c.resistor (vcc, bias, 180e3);
        c.capacitor (bias, Circuit::gnd, 22e-6);
        c.bjt (c1, b1, e1, true, cs::models::p2n3906());
        c.resistor (e1, m, 220.0);
        c.resistor (m, c2, 47e3);
        c.capacitor (m, dr, 22e-6);
        drivePot = c.resistor (dr, Circuit::gnd, 1e3);
        c.resistor (c1, Circuit::gnd, 100e3);
        c.resistor (c1, b2, 220.0);
        c.capacitor (b2, Circuit::gnd, 1e-9);
        c.bjt (c2, b2, e2, false, cs::models::mpsa13());
        c.resistor (e2, Circuit::gnd, 39e3);
        c.capacitor (e2, Circuit::gnd, 0.1e-6);
        c.resistor (c2, vcc, 39e3);
        // phase splitter
        c.capacitor (c2, b3, 0.01e-6);
        c.resistor (vcc, b3, 470e3);
        c.resistor (b3, Circuit::gnd, 330e3);
        c.bjt (c3, b3, e3, false, cs::models::mpsa13());
        c.resistor (vcc, c3, 10e3);
        c.resistor (e3, Circuit::gnd, 10e3);
        // the octave rectifier
        c.capacitor (c3, a1, 22e-6);
        c.resistor (c3, a1, 2.2e6);
        c.capacitor (e3, a2, 22e-6);
        c.resistor (e3, a2, 820e3);
        c.diode (a1, rect, 2.52e-9, 1.752);
        c.diode (a2, rect, 2.52e-9, 1.752);
        c.resistor (rect, Circuit::gnd, 100e3);
        // volume and output follower
        c.capacitor (rect, vt, 0.01e-6);
        volTop = c.resistor (vt, vw, 500e3);
        volBottom = c.resistor (vw, Circuit::gnd, 500e3);
        c.capacitor (vw, b4, 0.01e-6);
        c.resistor (vcc, b4, 2.2e6);
        c.resistor (b4, Circuit::gnd, 2.2e6);
        c.bjtActive (vcc, b4, e4, false, cs::models::mpsa13());
        c.resistor (e4, Circuit::gnd, 10e3);
        c.capacitor (e4, out, 0.1e-6);
        c.resistor (out, Circuit::gnd, 150e3);
        c.resistor (out, Circuit::gnd, 1e6);
        outProbe = c.addProbe (out);
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        // 10k reverse-log: most of the range happens in the first half of the rotation
        c.setResistance (drivePot, std::max (2.0, 10e3 * cs::audioTaper (1.0 - (double) k[fuzz])));
        const auto a = cs::audioTaper (k[volume]);
        c.setResistance (volTop, std::max (10.0, 1e6 * (1.0 - a)));
        c.setResistance (volBottom, std::max (10.0, 1e6 * a));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "Q1 collector", c.v (c1) }, { "Q2 collector", c.v (c2) }, { "Q3 collector", c.v (c3) },
                 { "Q3 emitter", c.v (e3) }, { "rectifier", c.v (rect) }, { "Q4 emitter", c.v (e4) } };
    }

private:
    Circuit c;
    int input = 0, out = 0, outProbe = 0, drivePot = 0, volTop = 0, volBottom = 0;
    int c1 = 0, c2 = 0, c3 = 0, e3 = 0, rect = 0, e4 = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace rm

class RogerMayerAxisFuzz final : public CircuitPedal<rm::AxisFuzzModel>
{
public:
    RogerMayerAxisFuzz() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "rogermayeraxisfuzz", "Axis Fuzz", "Roger Mayer",
                 juce::Colour (0xffee6a22), juce::Colour (0xff1a1a1a),
                 {
                     { "Volume", 0.7f, rm::dial },
                     { "Fuzz", 0.7f, rm::dial },
                     { "Stock", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "220R/1n in" : "220R/1n out"); }, true },
                 } };
    }
};

class RogerMayerOctavia final : public CircuitPedal<rm::OctaviaModel>
{
public:
    RogerMayerOctavia() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "rogermayeroctavia", "Octavia", "Roger Mayer",
                 juce::Colour (0xffb7babe), juce::Colour (0xff1a1a1a),
                 {
                     { "Volume", 0.72f, rm::dial },
                     { "Fuzz", 0.7f, rm::dial },
                 } };
    }
};
} // namespace pe
