#pragma once

// Boss HM-2 Heavy Metal (1983-1991) and HM-2W Waza Craft (2020), simulated at component level.
//
// Circuit: Aion FX's Graviton build document (v1.1.1, 2024), a part-for-part HM-2 replica with
// only the JFET switching left out (its parts notes name the original transistors: 2SK30A-Y,
// 2SC2240-GR, 2SA970-GR, 2SC732TM-GR, and 1N34A-class germanium diodes for D5/D6). VA is 9 V
// less a Schottky (~8.8 V), VB = VA / 2.
//
//   - Q1 (2SK30A): a source follower. IN, R1 10k, C1 47n, R2 1M to VB. Simulated as an ideal
//     unity buffer.
//   - Q2 (2SC2240): common emitter, collector-to-base biased (R6 470k || C3 100p, R5 100k to
//     ground), R7 10k load from VF (VA through R14 1k, decoupled by C4 47u), R8 22R emitter.
//     Fed through C2 47n + R4 22k.
//   - DISTORTION (250k, D taper): lug 1 gets Q2's collector through R9 150R + C5 10u, the wiper
//     is grounded, lug 3 goes through R18 47k + C9 47n to IC1A's - input. So turning it up both
//     stops lug 1 from shorting Q2's collector signal to ground and shortens IC1A's gain leg.
//   - Q3 (2SA970): PNP common emitter from VF, R13 120R emitter, R11 100k / R12 470k (|| C7 100p)
//     base bias, collector load R15 10k to ground with R16 68k to VA. Fed through C6 47n + R10 22k.
//   - IC1A (JRC4558), non-inverting from Q3's collector: R17 220k || C8 100p || D2 one way ||
//     D3+D4 the other (asymmetric silicon clipping). Gain 1.7x to 5.7x before the diodes.
//   - C10 1u, R19 10k, D5/D6 (germanium, anti-parallel, in series: a small dead zone), R20 10k,
//     D8/D9 (1N914, anti-parallel to ground) || C11 1n, C12 1u, R21 68k to VB, IC1B (follower).
//   - COLOR MIX, IC3B: R22 3k3 into +, R23 3k3 || C13 470p feedback. LOW (10k) and HIGH (10k)
//     sit between + (lug 1) and - (lug 3), their wipers into gyrators (series C, then C + op-amp
//     follower + 330R simulating an inductor):
//       LOW  C15 1u5, C16 68n, R25 100k, R26 330R: 87 Hz.
//       HIGH C19 100n, C20 4n7, R29 100k, R30 330R: 1.28 kHz, and C17 150n, C18 6n8, R27 82k,
//            R28 330R: 958 Hz, both on the HIGH wiper (the "hidden mid" is not split out).
//     Wiper at lug 1 cuts that band about 20 dB, at lug 3 boosts it about 20 dB.
//   - C14 10u, R24 10k into VOLUME (10k-A) lug 3, lug 1 to ground, wiper via C21 47n to Q4
//     (2SC732, emitter follower, R33 470k to VB), R35 1k, C22 1u, R36 100k. Q4 is an ideal buffer.
//
// MODE switch (the HM-2W's S/C): S is the original circuit above (Boss: Standard mode is the
// HM-2 "with 100-percent authenticity", plus lower noise and 3 dB more headroom). C (Custom) is
// not published; Boss says its drive stage has "a bit more gain" and passes "more of the
// fundamental", and its low and high-mid bands were retuned for "fullness and definition".
// Modelled as guessed part changes: C2 and C6 47n -> 100n (the two ~150 Hz coupling high-passes
// into Q2 and Q3 drop an octave), R17 220k -> 330k (IC1A up to 8x), LOW C15 1u5 -> 1u (87 ->
// 106 Hz), HIGH C17 150n -> 100n and C19 100n -> 68n (958 Hz / 1.28 kHz -> 1.17 / 1.55 kHz).
//
// Judgment calls: the four transistors' Is/beta (typical GR-grade values); germanium diodes as
// Is 2e-7 A, n 1.35 (as the Klon); the D- and G-taper pots as audio taper with lug 1 at the
// start of the travel (Aion: "similar to A"); JRC4558 swing 1.2 V inside each rail.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace hm2
{
using cs::Circuit;
constexpr double siIs = 2.52e-9, siN = 1.752; // 1N914
constexpr double geIs = 2.0e-7, geN = 1.35;   // 1N34A

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, low, high, distortion, mode };

    static constexpr double va = 8.8, vb = va * 0.5;

    void prepare (double fs)
    {
        // Four solvers, split where an ideal buffer isolates one part from the next (Q1's
        // source, IC1A's output, IC1B's output): smaller systems are cheaper per sample.
        a = {}; c = {}; d = {}; b = {};

        // A: input network to Q1's gate (linear)
        {
            a.setDcLeak (1e-12); // a 1M-biased gate: the default gmin left a few mV to settle (a thump)
            const auto rB = a.node(), in = a.node(), x = a.node(), g1 = a.node();
            a.voltageSource (rB, Circuit::gnd, vb);
            input = a.voltageSource (in);
            a.resistor (in, x, 10e3);              // R1
            a.capacitor (x, g1, 47e-9);            // C1
            a.resistor (g1, rB, 1e6);              // R2
            aOut = a.addProbe (g1);
            g1Node = g1;
            a.prepare (fs);
        }

        // C (the core): Q2, DISTORTION, Q3 and IC1A with its clipping diodes
        {
            const auto rA = c.node(), rB = c.node(), vf = c.node(), s1 = c.node();
            c.voltageSource (rA, Circuit::gnd, va);
            c.voltageSource (rB, Circuit::gnd, vb);
            coreIn = c.voltageSource (s1);         // Q1's source
            c.resistor (rA, vf, 1e3);              // R14
            c.capacitor (vf, Circuit::gnd, 47e-6); // C4
            // Q2
            const auto x = c.node(), e2 = c.node();
            b2 = c.node(); c2 = c.node();
            c2Cap = c.capacitor (s1, x, 47e-9);    // C2
            c.resistor (x, b2, 22e3);              // R4
            c.resistor (b2, Circuit::gnd, 100e3);  // R5
            c.resistor (c2, b2, 470e3);            // R6
            c.capacitor (c2, b2, 100e-12);         // C3
            c.bjt (c2, b2, e2, false, cs::models::n2sc2240gr()); // Q2
            c.resistor (e2, Circuit::gnd, 22.0);   // R8
            c.resistor (vf, c2, 10e3);             // R7
            // DISTORTION: both halves to the grounded wiper
            const auto d1 = c.node(), l1 = c.node(), l3 = c.node(), r18 = c.node(), minus = c.node();
            c.resistor (c2, d1, 150.0);            // R9
            c.capacitor (d1, l1, 10e-6);           // C5
            distLug1 = c.resistor (l1, Circuit::gnd, 125e3);
            distLug3 = c.resistor (l3, Circuit::gnd, 125e3);
            c.resistor (l3, r18, 47e3);            // R18
            c.capacitor (r18, minus, 47e-9);       // C9
            // Q3
            const auto y = c.node(), e3 = c.node();
            b3 = c.node(); c3 = c.node();
            c6Cap = c.capacitor (c2, y, 47e-9);    // C6
            c.resistor (y, b3, 22e3);              // R10
            c.resistor (vf, b3, 100e3);            // R11
            c.resistor (b3, c3, 470e3);            // R12
            c.capacitor (b3, c3, 100e-12);         // C7
            c.bjt (c3, b3, e3, true, cs::models::p2sa970gr()); // Q3
            c.resistor (vf, e3, 120.0);            // R13
            c.resistor (rA, c3, 68e3);             // R16
            c.resistor (c3, Circuit::gnd, 10e3);   // R15
            // IC1A with its clipping diodes
            const auto mid = c.node();
            o1 = c.node();
            c.opAmp (c3, minus, o1, opLo, opHi);   // IC1A
            r17 = c.resistor (minus, o1, 220e3);   // R17
            c.capacitor (minus, o1, 100e-12);      // C8
            c.diode (minus, o1, siIs, siN);        // D2
            c.diode (o1, mid, siIs, siN);          // D3
            c.diode (mid, minus, siIs, siN);       // D4
            coreOut = c.addProbe (o1);
            c.prepare (fs);
        }

        // D: germanium gate and silicon clippers, to IC1B's + input
        {
            const auto rB = d.node(), o = d.node(), g = d.node(), h = d.node(), k = d.node(), m = d.node(), p = d.node();
            d.voltageSource (rB, Circuit::gnd, vb);
            diodesIn = d.voltageSource (o);        // IC1A's output
            d.capacitor (o, g, 1e-6);              // C10
            d.resistor (g, h, 10e3);               // R19
            d.diodePair (h, k, geIs, geN);         // D5, D6
            d.resistor (k, m, 10e3);               // R20
            d.diodePair (m, Circuit::gnd, siIs, siN); // D8, D9
            d.capacitor (m, Circuit::gnd, 1e-9);   // C11
            d.capacitor (m, p, 1e-6);              // C12
            d.resistor (p, rB, 68e3);              // R21
            diodesOut = d.addProbe (p);
            pNode = p;
            d.prepare (fs);
        }

        // B: IC1B (ideal follower), COLOR MIX (IC3B with three gyrators), VOLUME, Q4
        {
            const auto rB = b.node(), p = b.node(), plus = b.node(), minus = b.node(), o3 = b.node();
            b.voltageSource (rB, Circuit::gnd, vb);
            backIn = b.voltageSource (p);          // IC1B's output
            b.resistor (p, plus, 3.3e3);           // R22
            b.opAmp (plus, minus, o3, opLo, opHi); // IC3B
            b.resistor (minus, o3, 3.3e3);         // R23
            b.capacitor (minus, o3, 470e-12);      // C13
            const auto wl = b.node(), wh = b.node();
            lowLug1 = b.resistor (plus, wl, 5e3);
            lowLug3 = b.resistor (wl, minus, 5e3);
            highLug1 = b.resistor (plus, wh, 5e3);
            highLug3 = b.resistor (wh, minus, 5e3);
            // gyrator: wiper -> cs -> node n; n -> cg -> follower in (rg to VB); follower out -> 330R -> n
            auto gyrator = [&] (int wiper, double cs, double cg, double rg)
            {
                const auto n = b.node(), fin = b.node(), fout = b.node();
                const auto id = b.capacitor (wiper, n, cs);
                b.capacitor (n, fin, cg);
                b.resistor (fin, rB, rg);
                b.vcvs (fout, Circuit::gnd, fin, Circuit::gnd, 1.0);
                b.resistor (fout, n, 330.0);
                return id;
            };
            c15 = gyrator (wl, 1.5e-6, 68e-9, 100e3);  // C15, C16, R25, IC3A, R26: LOW, 87 Hz
            c17 = gyrator (wh, 150e-9, 6.8e-9, 82e3);  // C17, C18, R27, IC2B, R28: 958 Hz
            c19 = gyrator (wh, 100e-9, 4.7e-9, 100e3); // C19, C20, R29, IC2A, R30: 1.28 kHz
            const auto q = b.node(), v3 = b.node(), vw = b.node(), bq = b.node(), e4 = b.node(), r = b.node(), out = b.node();
            b.capacitor (o3, q, 10e-6);            // C14
            b.resistor (q, v3, 10e3);              // R24
            volTop = b.resistor (v3, vw, 5e3);
            volBottom = b.resistor (vw, Circuit::gnd, 5e3);
            b.capacitor (vw, bq, 47e-9);           // C21
            b.resistor (bq, rB, 470e3);            // R33
            b.vcvs (e4, Circuit::gnd, bq, Circuit::gnd, 1.0); // Q4
            b.resistor (e4, r, 1e3);               // R35
            b.capacitor (r, out, 1e-6);            // C22
            b.resistor (out, Circuit::gnd, 100e3); // R36
            outProbe = b.addProbe (out);
            eqProbe = b.addProbe (o3);
            b.prepare (fs);
        }
        custom = false;
        reset();
    }

    void reset()
    {
        a.reset();
        c.setSource (coreIn, a.v (g1Node)); // DC levels between the solvers
        c.reset();
        d.setSource (diodesIn, c.v (o1));
        d.reset();
        b.setSource (backIn, d.v (pNode));
        b.reset();
    }

    void setControls (const KnobValues& k)
    {
        if (const bool wantCustom = k[mode] >= 0.5f; wantCustom != custom)
        {
            custom = wantCustom;
            c.setCapacitance (c2Cap, custom ? 100e-9 : 47e-9);
            c.setCapacitance (c6Cap, custom ? 100e-9 : 47e-9);
            c.setResistance (r17, custom ? 330e3 : 220e3);
            b.setCapacitance (c15, custom ? 1.0e-6 : 1.5e-6);
            b.setCapacitance (c17, custom ? 100e-9 : 150e-9);
            b.setCapacitance (c19, custom ? 68e-9 : 100e-9);
        }
        auto split = [] (Circuit& ckt, int lug1, int lug3, double total, double fromLug1)
        {
            fromLug1 = std::clamp (fromLug1, 0.0, 1.0);
            ckt.setResistance (lug1, std::max (5.0, total * fromLug1));
            ckt.setResistance (lug3, std::max (5.0, total * (1.0 - fromLug1)));
        };
        split (c, distLug1, distLug3, 250e3, cs::audioTaper (k[distortion]));
        split (b, lowLug1, lowLug3, 10e3, cs::audioTaper (k[low]));    // up = wiper toward IC3B - (boost)
        split (b, highLug1, highLug3, 10e3, cs::audioTaper (k[high]));
        const auto v = cs::audioTaper (k[level]);
        b.setResistance (volTop, std::max (5.0, 10e3 * (1.0 - v)));
        b.setResistance (volBottom, std::max (5.0, 10e3 * v));
    }

    double process (double vin) noexcept
    {
        a.setSource (input, vin);
        a.process();
        c.setSource (coreIn, a.probe (aOut));
        c.process();
        d.setSource (diodesIn, c.probe (coreOut));
        d.process();
        b.setSource (backIn, d.probe (diodesOut));
        b.process();
        return b.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "Q2 base", c.v (b2) }, { "Q2 collector", c.v (c2) }, { "Q3 base", c.v (b3) },
                 { "Q3 collector", c.v (c3) }, { "IC1A out", c.v (o1) } };
    }

    /** For tests: IC1A's and IC3B's outputs on the last sample (absolute volts). */
    double ic1aOut() const noexcept { return c.probe (coreOut); }
    double ic3bOut() const noexcept { return b.probe (eqProbe); }

    /** For tests: the nonlinear core's convergence counters. */
    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double opLo = 1.2, opHi = va - 1.2; // JRC4558 output swing on a single 8.8 V supply
    Circuit a, c, d, b;
    bool custom = false;
    int input = 0, aOut = 0, g1Node = 0, coreIn = 0, coreOut = 0, diodesIn = 0, diodesOut = 0, backIn = 0, pNode = 0;
    int outProbe = 0, eqProbe = 0;
    int b2 = 0, c2 = 0, b3 = 0, c3 = 0, o1 = 0;
    int c2Cap = 0, c6Cap = 0, r17 = 0, c15 = 0, c17 = 0, c19 = 0;
    int distLug1 = 0, distLug3 = 0, lowLug1 = 0, lowLug3 = 0, highLug1 = 0, highLug3 = 0, volTop = 0, volBottom = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace hm2

class BossHM2 final : public CircuitPedal<hm2::Model>
{
public:
    BossHM2() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        PedalInfo info { "bosshm2", "HM-2W Heavy Metal", "Boss",
                         juce::Colour (0xff1b1b1c), juce::Colour (0xfff07a2a),
                         {
                             { "Level", 0.85f, hm2::dial },
                             { "Low", 0.85f, hm2::dial },
                             { "High", 0.85f, hm2::dial },
                             { "Distortion", 0.8f, hm2::dial },
                             { "Mode", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Custom" : "Standard"); } },
                         } };
        info.knobs[hm2::Model::mode].isSwitch = true;
        info.knobs[hm2::Model::mode].positionNames = { "S", "", "C" };
        return info;
    }
};
} // namespace pe
