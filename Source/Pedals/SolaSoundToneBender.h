#pragma once

// Sola Sound Tone Bender MK IV, D*A*M build values (220n/4n7 tone caps, 470k Volume, no
// series resistor before it), from the vero-p2p MKIII/MKIV values table and the
// tagboardeffects MKIV layout.
//
// The Hybrid switch picks between two builds. Standard: the original, all germanium.
// Hybrid: like Sola Sound's other hybrids, the Darlington input pair (Q1, Q2) is silicon
// and the fuzz transistor (Q3) germanium. Silicon needs more base bias, so the lower
// bias resistor is 220k instead of 100k, putting Q1/Q2's collectors at the same ~4.9 V a
// germanium MKIV measures. Q3 has no bias network: it runs on its own collector-base
// leakage, with the 1N270 across its base-emitter, the classic germanium bias trick.
//
// The original is PNP and positive-ground. A circuit with every polarity flipped behaves
// identically, so it is simulated as NPN from +9 V with the signal inverted in and out.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace ss
{
using cs::Circuit;

class ToneBenderModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, tone, fuzz, hybrid };

    void prepare (double fs)
    {
        for (int i = 0; i < 2; ++i)
            build (circuits[(size_t) i], parts[(size_t) i], i == 1, fs);
    }

    void reset()
    {
        for (auto& c : circuits)
            c.reset();
    }

    void setControls (const KnobValues& k)
    {
        const auto want = k[hybrid] >= 0.5f ? 1 : 0;
        for (size_t i = 0; i < 2; ++i)
        {
            auto& c = circuits[i];
            const auto& p = parts[i];
            c.setResistance (p.fuzzPot, std::max (10.0, 100e3 * (1.0 - (double) k[fuzz])));
            const auto t = std::clamp ((double) k[tone], 0.0, 1.0);
            c.setResistance (p.toneTop, std::max (10.0, 100e3 * t));
            c.setResistance (p.toneBottom, std::max (10.0, 100e3 * (1.0 - t)));
            const auto a = cs::audioTaper (k[volume]);
            c.setResistance (p.volTop, std::max (10.0, 470e3 * (1.0 - a)));
            c.setResistance (p.volBottom, std::max (10.0, 470e3 * a));
        }
        if (want != active)
        {
            active = want;
            circuits[(size_t) active].reset(); // settles to its operating point, like flipping a switch with the power on
        }
    }

    double process (double vin) noexcept
    {
        auto& c = circuits[(size_t) active];
        c.setSource (parts[(size_t) active].input, -vin);
        c.process();
        return -c.probe (parts[(size_t) active].outProbe);
    }

    /** Bias voltages at rest of the selected circuit (mirrored form: magnitudes as on the pedal). */
    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        const auto& c = circuits[(size_t) active];
        const auto& p = parts[(size_t) active];
        return { { "Q1 base", c.v (p.b1) }, { "Q2 emitter", c.v (p.e2) }, { "Q1/Q2 collector", c.v (p.c12) },
                 { "Q3 base", c.v (p.b3) }, { "Q3 collector", c.v (p.c3) }, { "Q3 supply", c.v (p.v3) } };
    }

private:
    struct Parts
    {
        int b1 = 0, e2 = 0, c12 = 0, b3 = 0, c3 = 0, v3 = 0;
        int input = 0, out = 0, outProbe = 0, fuzzPot = 0, toneTop = 0, toneBottom = 0, volTop = 0, volBottom = 0;
    };

    /** Hybrid: silicon Q1/Q2 with 220k lower bias. Standard: all germanium. The original's
        100k is 130k here, which puts Q1/Q2's collectors at the measured ~5 V with this model's
        germanium transistors. */
    static void build (Circuit& c, Parts& p, bool isHybrid, double fs)
    {
        c = {};
        const auto vcc = c.node(), src = c.node(), in = c.node(), e1 = c.node(), f1 = c.node();
        p.b1 = c.node(); p.e2 = c.node(); p.c12 = c.node(); p.b3 = c.node(); p.c3 = c.node(); p.v3 = c.node();
        const auto tb = c.node(), tt = c.node(), tw = c.node();
        p.out = c.node();
        c.voltageSource (vcc, Circuit::gnd, 9.0);
        p.input = c.voltageSource (src);
        c.resistor (src, in, 5e3);
        c.resistor (in, Circuit::gnd, 1e6);
        c.capacitor (in, p.b1, 100e-9);
        c.resistor (vcc, p.b1, 680e3);
        c.resistor (p.b1, Circuit::gnd, isHybrid ? 220e3 : 130e3);
        c.capacitor (p.b1, p.c12, 220e-12);
        const auto q12 = isHybrid ? cs::models::bc557() : cs::models::oc75();
        c.bjt (p.c12, p.b1, e1, false, q12);
        c.resistor (e1, Circuit::gnd, 10e3);
        c.bjt (p.c12, e1, p.e2, false, q12);
        c.resistor (p.e2, Circuit::gnd, 3.3e3);
        c.capacitor (p.e2, Circuit::gnd, 6.8e-6);
        c.resistor (vcc, p.c12, 10e3);
        c.capacitor (p.c12, f1, 220e-9);
        p.fuzzPot = c.resistor (f1, p.b3, 50e3);
        // Q3, germanium, self-biased by leakage
        c.bjt (p.c3, p.b3, Circuit::gnd, false, cs::models::oc75());
        c.resistor (p.c3, p.b3, 1.6e6);                 // collector-base leakage
        c.diode (Circuit::gnd, p.b3, 2e-7, 1.3);        // 1N270, reverse-biased at rest
        c.resistor (vcc, p.v3, 10e3);
        c.resistor (p.v3, Circuit::gnd, 10e3);
        c.resistor (p.v3, p.c3, 18e3);
        // tone: bass from the supply tap, treble from Q3's collector
        c.capacitor (p.v3, tt, 220e-9);
        c.capacitor (p.c3, tb, 4.7e-9);
        c.resistor (tb, Circuit::gnd, 10e3);
        p.toneTop = c.resistor (tt, tw, 50e3);
        p.toneBottom = c.resistor (tw, tb, 50e3);
        p.volTop = c.resistor (tw, p.out, 235e3);
        p.volBottom = c.resistor (p.out, Circuit::gnd, 235e3);
        c.resistor (p.out, Circuit::gnd, 1e6);
        p.outProbe = c.addProbe (p.out);
        c.prepare (fs);
    }

    std::array<Circuit, 2> circuits; // [0] standard, [1] hybrid
    std::array<Parts, 2> parts;
    int active = 1;
};
} // namespace ss

class SolaSoundToneBender final : public CircuitPedal<ss::ToneBenderModel>
{
public:
    SolaSoundToneBender() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        return { "solasoundmk4hybrid", "Tone Bender MK IV", "Sola Sound",
                 juce::Colour (0xfff0dc3a), juce::Colour (0xffd9252b),
                 {
                     { "Volume", 0.78f, dial },
                     { "Tone", 0.5f, dial },
                     { "Fuzz", 0.75f, dial },
                     { "Hybrid", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Hybrid" : "Standard"); }, true },
                 } };
    }
};
} // namespace pe
