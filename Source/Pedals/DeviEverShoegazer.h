#pragma once

// Devi Ever Shoe Gazer: a Soda Meiser fuzz into a Torn's Peaker, each on its own footswitch.
// Traced from the Dirtbox Layouts stripboard (2024), run at component level with the circuit
// solver from 9 V through the 1N5817 polarity Schottky (~8.7 V).
//
// Soda Meiser: the guitar goes to Pregain's wiper (100kA); one side feeds the fuzz, the
// other goes to ground through 1k, so less Pregain both loads the guitar down and adds series
// resistance. Q1 (MPSA18) has 2M2 bias feedback *and* 100n from collector to base: on the
// standalone Soda Meiser that 100n is on the Chaos switch (the Dirtbox layout wires it in; the
// Cymru Shoegazer has it on its SM Chaos toggle). It makes Q1 a heavy integrator and keeps the
// Soda Meiser stable; Chaos lifts it, and the fuzz then oscillates on its own. Q2 (MPSA18, 3M3 feedback)
// amplifies it, then Q4 (MPSA18) whose only bias path is Q3, a 2N2907A PNP sharing all three
// pins with Q4 (emitter grounded): its base-collector junction acts as the feedback diode,
// and when the collector swings high it runs backwards (reverse-active), clamping and gating.
//
// Torn's Peaker: Texture (500kA) feeds the input to Q5's base through 22n at one end and 1n at
// the other, sweeping from full-range to thin and trebly. Q5 (MPSA18) has a 2N2222A's
// base-emitter junction as a clipping diode from collector to base (its collector unconnected),
// then Q7 (MPSA18) and a 2N2222A stage (Q8) with split 100k+100k bias feedback.
//
// The Devi Ever : Cymru version adds three toggles: TP Oscillation, Order Reverse (Torn's
// Peaker first) and SM Chaos. How the oscillation toggle joins its two points (here, 100n) is
// a guess; the schematic only marks the points.
//
// Sources: the Dirtbox Layouts Shoe Gazer stripboard (traced by hand), checked against the
// freestompboxes Aenima / Torn's Peaker schematic (amended by Devi Ever, 2009) and IvIark's two
// Effector 13 Soda Meiser layouts (tagboardeffects). The Dirtbox wiring notes connect the input
// to Pregain's lug 3; the Effector 13 traces put it on the wiper, which is used here.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace dv
{
using cs::Circuit;

class ShoegazerModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { smPregain, smVolume, tpTexture, tpVolume, smOn, tpOn, tpOsc, orderReverse, smChaos };
    static constexpr double vcc = 8.7;

    void prepare (double fs)
    {
        buildSodaMeiser (fs);
        buildPeaker (fs);
    }

    void reset()
    {
        sm.reset();
        tp.reset();
    }

    void setControls (const KnobValues& k)
    {
        const auto g = cs::audioTaper (k[smPregain]);
        sm.setResistance (pregainSeries, std::max (10.0, 100e3 * (1.0 - g)));
        sm.setResistance (pregainShunt, std::max (10.0, 100e3 * g));
        const auto a = cs::audioTaper (k[smVolume]);
        sm.setResistance (smVolTop, std::max (10.0, 100e3 * (1.0 - a)));
        sm.setResistance (smVolBottom, std::max (10.0, 100e3 * a));
        const auto t = cs::audioTaper (k[tpTexture]);
        tp.setResistance (texTo22n, std::max (10.0, 500e3 * (1.0 - t)));
        tp.setResistance (texTo1n, std::max (10.0, 500e3 * t));
        const auto b = cs::audioTaper (k[tpVolume]);
        tp.setResistance (tpVolTop, std::max (10.0, 100e3 * (1.0 - b)));
        tp.setResistance (tpVolBottom, std::max (10.0, 100e3 * b));

        sm.setResistance (chaosSwitch, k[smChaos] >= 0.5f ? 1e12 : 1.0); // Chaos lifts the cap: Q1 runs free
        tp.setResistance (oscSwitch, k[tpOsc] >= 0.5f ? 1.0 : 1e12);
        reversed = k[orderReverse] >= 0.5f;

        // A half that's switched off isn't run; switching it on settles it from rest.
        const bool wantSm = k[smOn] >= 0.5f, wantTp = k[tpOn] >= 0.5f;
        if (wantSm && ! smActive)
            sm.reset();
        if (wantTp && ! tpActive)
            tp.reset();
        smActive = wantSm;
        tpActive = wantTp;
    }

    double process (double vin) noexcept
    {
        auto x = vin;
        if (reversed)
        {
            x = runPeaker (x);
            return runSodaMeiser (x);
        }
        x = runSodaMeiser (x);
        return runPeaker (x);
    }

    /** Bias voltages at rest, for tests. */
    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "Q1 C", sm.v (c1) }, { "Q2 C", sm.v (c2) }, { "Q4 B", sm.v (b4) }, { "Q4 C", sm.v (c4) },
                 { "Q5 C", tp.v (c5) }, { "Q5 B", tp.v (b5) }, { "Q7 C", tp.v (c7) }, { "Q8 C", tp.v (c8) } };
    }

private:
    double runSodaMeiser (double x) noexcept
    {
        if (! smActive)
            return x;
        sm.setSource (smIn, x);
        sm.process();
        return sm.probe (smOut);
    }

    double runPeaker (double x) noexcept
    {
        if (! tpActive)
            return x;
        tp.setSource (tpIn, x);
        tp.process();
        return tp.probe (tpOut);
    }

    void buildSodaMeiser (double fs)
    {
        auto& c = sm;
        c = {};
        const auto v = c.node(), src = c.node(), in = c.node(), shunt = c.node(), b1 = c.node(), b2 = c.node(), vt = c.node();
        c1 = c.node(); c2 = c.node(); b4 = c.node(); c4 = c.node();
        const auto out = c.node();
        c.voltageSource (v, Circuit::gnd, vcc);
        smIn = c.voltageSource (src);
        const auto lug3 = c.node();
        c.resistor (src, in, 5e3);                 // guitar pickup's source resistance
        // Pregain, 100kA: the guitar goes to the wiper; lug 3 feeds Q1, lug 1 goes to ground via 1k
        pregainSeries = c.resistor (in, lug3, 50e3);
        pregainShunt = c.resistor (in, shunt, 50e3);
        c.resistor (shunt, Circuit::gnd, 1e3);
        c.capacitor (lug3, b1, 100e-9);
        const auto hi = cs::models::mpsa18();
        c.bjtActive (c1, b1, Circuit::gnd, false, hi); // Q1: the integrator never saturates
        c.resistor (v, c1, 10e3);
        c.resistor (c1, b1, 2.2e6);
        const auto chaosNode = c.node();
        chaosSwitch = c.resistor (c1, chaosNode, 1.0); // 100n from Q1's collector to its base; SM Chaos lifts it
        c.capacitor (chaosNode, b1, 100e-9);
        c.capacitor (c1, b2, 100e-9);
        c.bjt (c2, b2, Circuit::gnd, false, hi);   // Q2
        c.resistor (v, c2, 10e3);
        c.resistor (c2, b2, 3.3e6);
        c.capacitor (c2, b4, 100e-9);
        c.bjt (c4, b4, Circuit::gnd, false, hi);   // Q4
        c.bjt (c4, b4, Circuit::gnd, true, cs::models::p2n2907a()); // Q3, emitter grounded
        c.resistor (v, c4, 10e3);
        c.capacitor (c4, vt, 100e-9);
        smVolTop = c.resistor (vt, out, 50e3);
        smVolBottom = c.resistor (out, Circuit::gnd, 50e3);
        c.resistor (out, Circuit::gnd, 1e6);       // the Peaker's input / the amp
        smOut = c.addProbe (out);
        c.prepare (fs);
    }

    void buildPeaker (double fs)
    {
        auto& c = tp;
        c = {};
        const auto v = c.node(), src = c.node(), in = c.node(), w = c.node(), l3 = c.node(), l1 = c.node();
        const auto b7 = c.node(), b8 = c.node(), fb = c.node(), vt = c.node();
        b5 = c.node(); c5 = c.node(); c7 = c.node(); c8 = c.node();
        const auto out = c.node();
        c.voltageSource (v, Circuit::gnd, vcc);
        tpIn = c.voltageSource (src);
        c.resistor (src, in, 5e3);
        c.resistor (in, Circuit::gnd, 1e6);
        c.capacitor (in, w, 100e-9);
        texTo22n = c.resistor (w, l3, 250e3);      // Texture, 500kA: wiper to each end
        texTo1n = c.resistor (w, l1, 250e3);
        c.capacitor (l3, b5, 22e-9);
        c.capacitor (l1, b5, 1e-9);
        const auto hi = cs::models::mpsa18();
        c.bjt (c5, b5, Circuit::gnd, false, hi);   // Q5
        c.resistor (v, c5, 10e3);
        c.resistor (c5, b5, 2.2e6);
        c.diode (c5, b5, cs::models::n2n2222a().is, 1.0); // Q6: base-emitter junction only
        c.capacitor (c5, b7, 100e-9);
        c.bjt (c7, b7, Circuit::gnd, false, hi);   // Q7
        c.resistor (v, c7, 10e3);
        c.resistor (c7, b7, 2.2e6);
        c.capacitor (c7, b8, 100e-9);
        c.bjt (c8, b8, Circuit::gnd, false, cs::models::n2n2222a()); // Q8
        c.resistor (v, c8, 100e3);
        c.resistor (c8, fb, 100e3);
        c.resistor (b8, fb, 100e3);
        c.capacitor (fb, v, 1e-9);
        // TP Oscillation: joins the schematic's two "Torn's Peaker oscillation points" (Q5's
        // collector and Q8's feedback tap), closing a loop through two inverting stages
        const auto oscNode = c.node();
        oscSwitch = c.resistor (c5, oscNode, 1e12);
        c.capacitor (oscNode, fb, 100e-9);
        c.capacitor (c8, vt, 22e-9);
        tpVolTop = c.resistor (vt, out, 50e3);
        tpVolBottom = c.resistor (out, Circuit::gnd, 50e3);
        c.resistor (out, Circuit::gnd, 1e6);       // amp input
        tpOut = c.addProbe (out);
        c.prepare (fs);
    }

    Circuit sm, tp;
    bool smActive = true, tpActive = true, reversed = false;
    int chaosSwitch = 0, oscSwitch = 0;
    int smIn = 0, smOut = 0, pregainSeries = 0, pregainShunt = 0, smVolTop = 0, smVolBottom = 0, c1 = 0, c2 = 0, b4 = 0, c4 = 0;
    int tpIn = 0, tpOut = 0, texTo22n = 0, texTo1n = 0, tpVolTop = 0, tpVolBottom = 0, b5 = 0, c5 = 0, c7 = 0, c8 = 0;
};
} // namespace dv

class DeviEverShoegazer final : public CircuitPedal<dv::ShoegazerModel>
{
public:
    DeviEverShoegazer() : CircuitPedal (makeInfo())
    {
        // no oversampling: the circuit itself rolls off almost everything above 5 kHz, and
        // 4x vs 1x sounded the same on real playing (2026-12-13) at a third of the cost
        setOversamplingStages (0);
    }

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto onOff = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        PedalInfo info { "devievershoegazer", "Shoegazer", "Devi Ever : Cymru",
                         juce::Colour (0xffff3f6c), juce::Colour (0xff2a1430),
                         {
                             { "SM Texture", 0.7f, dial },   // the Soda Meiser's pregain
                             { "SM Volume", 0.6f, dial },
                             { "TP Texture", 0.5f, dial },
                             { "TP Volume", 0.45f, dial },
                             { "Soda Meiser", 1.0f, onOff },
                             { "Torn's Peaker", 1.0f, onOff },
                             { "TP Osc", 0.0f, onOff, true },
                             { "Order Reverse", 0.0f, onOff, true },
                             { "SM Chaos", 0.0f, onOff, true },
                         } };
        info.knobs[4].isFootswitch = true;
        info.knobs[5].isFootswitch = true;
        return info;
    }
};
} // namespace pe
