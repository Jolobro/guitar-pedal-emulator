#pragma once

// Boss OD-3 OverDrive (1997), simulated at component level.
//
// Circuit: Aion FX's Heliodor build document (v1.0.2, 2024), which is the OD-3 with only the
// electronic switching replaced by true bypass; it matches Chuck D. Bones' walkthrough of the
// Kanengomibako trace on the PedalPCB forum. Everything runs from VA (9 V less a Schottky,
// ~8.8 V) with VB = VA / 2.
//
//   - Q1, Q2 (2SK184/2SK209 JFETs): two source followers. 18n + 100k between them is an 88 Hz
//     high-pass. Simulated as ideal unity buffers (they're clean at any guitar level).
//   - Bridged-T mid notch (1u, 10k, 10n, 10k, 3k3, 56n) into the "discrete op-amp": JFET
//     differential pair Q3/Q4 (6k8 tail, 2k7 drain load on Q3) driving a 2N3906 (Q5, 2k7 load).
//     Its + input is biased at VB/2 by 220k/220k, with 1N914s (and 1u to ground) guarding it.
//     Feedback: 47p || two 1N914s || (3k3 + Drive, a 100k-A rheostat); to ground 470n + 470R.
//     So Drive sets the gain from about 8x to 220x, and the diodes clip.
//   - 56n + 100k into Q6, a common-source JFET (10k drain, 2k2 + 1k||10u source) with 33k and
//     1n2 on its gate and two 1N914s from gate to drain through 470n: a soft "BMP-style" stage.
//   - 4k7 + 12n low-pass, then IC1A (JRC4558) non-inverting x7.8 (6k8 / 1k) after 47k/150k.
//   - IC1B: the fixed treble section of a James-style stack, inverting: in 12k || (6n8 + 4k7),
//     feedback 12k || (4k7 + 18n).
//   - Tone: 33n into a 10k-B pot whose far end goes to ground through 22n; the wiper feeds the
//     Level pot (100k-B), then Q7, an emitter follower (simulated as an ideal buffer).

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace od3
{
using cs::Circuit;
constexpr double siIs = 2.52e-9, siN = 1.752; // 1N914 / 1N4148

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, tone, drive };

    static constexpr double va = 8.8, vb = va * 0.5;

    void prepare (double fs)
    {
        // Three solvers, split where an ideal buffer isolates one part from the next (Q2's source,
        // IC1A's + input): smaller systems are much cheaper per sample than one big one.
        a = {}; c = {}; b = {};
        const auto jf = cs::models::k2sk209gr();

        // A: input buffers (linear)
        {
            const auto rB = a.node(), in = a.node(), x = a.node(), g1 = a.node(), s1 = a.node(), g2 = a.node();
            a.voltageSource (rB, Circuit::gnd, vb);
            input = a.voltageSource (in);
            a.resistor (in, x, 10e3);              // R1
            a.capacitor (x, g1, 47e-9);            // C1
            a.resistor (g1, rB, 1e6);              // R2
            a.vcvs (s1, Circuit::gnd, g1, Circuit::gnd, 1.0); // Q1
            a.capacitor (s1, g2, 18e-9);           // C2 (88 Hz high-pass with R4)
            a.resistor (g2, rB, 100e3);            // R4
            aOut = a.addProbe (g2);                // Q2 follows this
            g2Node = g2;
            a.prepare (fs);
        }

        // C (the core): notch, discrete op-amp, JFET booster, into IC1A's + input
        {
            const auto rA = c.node(), rB = c.node(), s2 = c.node();
            c.voltageSource (rA, Circuit::gnd, va);
            c.voltageSource (rB, Circuit::gnd, vb);
            coreIn = c.voltageSource (s2);         // Q2's source
            const auto n3 = c.node(), m = c.node(), pn = c.node(), plus = c.node(), guard = c.node();
            c.capacitor (s2, n3, 1e-6);            // C3
            c.resistor (n3, m, 10e3);              // R6
            c.capacitor (n3, plus, 10e-9);         // C4
            c.resistor (plus, m, 10e3);            // R8
            c.resistor (m, pn, 3.3e3);             // R7
            c.capacitor (pn, Circuit::gnd, 56e-9); // C5
            c.diodePair (plus, guard, siIs, siN);  // D2, D3
            c.capacitor (guard, Circuit::gnd, 1e-6); // C6
            c.resistor (plus, rB, 220e3);          // R9
            c.resistor (plus, Circuit::gnd, 220e3); // R10
            // discrete op-amp (all three transistors stay in their active regions)
            const auto dq = c.node(), tail = c.node(), minus = c.node(), r13 = c.node(), dr = c.node();
            o1 = c.node();
            c.jfetActive (dq, plus, tail, false, jf); // Q3
            c.jfetActive (rA, minus, tail, false, jf); // Q4
            c.capacitor (plus, dq, 3e-12);         // Crss
            c.capacitor (minus, tail, 10e-12);     // Ciss
            c.capacitor (plus, tail, 10e-12);
            c.resistor (rA, dq, 2.7e3);            // R11
            c.resistor (tail, Circuit::gnd, 6.8e3); // R12
            c.bjtActive (o1, dq, rA, true, cs::models::p2n3906()); // Q5
            c.resistor (o1, Circuit::gnd, 2.7e3);  // R15
            c.capacitor (o1, minus, 47e-12);       // C8
            c.diodePair (o1, minus, siIs, siN);    // D4, D5
            c.resistor (minus, dr, 3.3e3);         // R14
            drivePot = c.resistor (dr, o1, 50e3);  // Drive (100k A, as a rheostat)
            c.capacitor (minus, r13, 470e-9);      // C7
            c.resistor (r13, Circuit::gnd, 470.0); // R13
            // JFET booster
            const auto x = c.node(), fb = c.node(), d6 = c.node(), s6 = c.node(), e19 = c.node();
            g6 = c.node();
            c.capacitor (o1, x, 56e-9);            // C9
            c.resistor (x, g6, 100e3);             // R16
            c.resistor (g6, Circuit::gnd, 33e3);   // R17
            c.capacitor (g6, Circuit::gnd, 1.2e-9); // C10
            c.diodePair (g6, fb, siIs, siN);       // D6, D7
            c.capacitor (fb, d6, 470e-9);          // C11
            c.resistor (rA, d6, 10e3);             // R18
            c.jfetActive (d6, g6, s6, false, jf);  // Q6
            c.diode (g6, s6, 1e-14, 1.0);          // Q6's gate junction
            c.capacitor (g6, d6, 3e-12);
            c.resistor (s6, e19, 1e3);             // R19
            c.capacitor (e19, Circuit::gnd, 10e-6); // C12
            c.resistor (s6, Circuit::gnd, 2.2e3);  // R20
            drain6 = d6; source6 = s6;
            const auto e = c.node(), f = c.node(), p1 = c.node();
            c.resistor (d6, e, 4.7e3);             // R21
            c.capacitor (e, Circuit::gnd, 12e-9);  // C13
            c.capacitor (e, f, 1e-6);              // C14
            c.resistor (f, p1, 47e3);              // R22
            c.resistor (p1, rB, 150e3);            // R23
            coreOut = c.addProbe (p1);
            p1Node = p1;
            c.prepare (fs);
        }

        // B: IC1A, IC1B, Tone, Level, output buffer (linear apart from the op-amps' swing)
        {
            const auto rB = b.node(), p1 = b.node();
            b.voltageSource (rB, Circuit::gnd, vb);
            backIn = b.voltageSource (p1);
            const auto n1 = b.node(), r24 = b.node(), o2 = b.node();
            b.opAmp (p1, n1, o2, opLo, opHi);      // IC1A
            b.resistor (n1, o2, 6.8e3);            // R25
            b.resistor (n1, r24, 1e3);             // R24
            b.capacitor (r24, Circuit::gnd, 10e-6); // C15
            ic1aProbe = b.addProbe (o2);
            const auto gg = b.node(), n2 = b.node(), h = b.node(), o3 = b.node();
            b.capacitor (o2, gg, 6.8e-9);          // C16
            b.resistor (gg, n2, 4.7e3);            // R27
            b.resistor (o2, n2, 12e3);             // R26
            b.resistor (n2, o3, 12e3);             // R28
            b.resistor (n2, h, 4.7e3);             // R29
            b.capacitor (h, o3, 18e-9);            // C17
            b.opAmp (rB, n2, o3, opLo, opHi);      // IC1B
            const auto t = b.node(), w = b.node(), c19 = b.node(), lw = b.node(), b7 = b.node(), e7 = b.node(), out = b.node();
            b.capacitor (o3, t, 33e-9);            // C18
            toneTop = b.resistor (t, w, 5e3);
            toneBottom = b.resistor (w, c19, 5e3);
            b.capacitor (c19, Circuit::gnd, 22e-9); // C19
            levelTop = b.resistor (w, lw, 50e3);
            levelBottom = b.resistor (lw, Circuit::gnd, 50e3);
            b.capacitor (lw, b7, 1e-6);            // C20
            b.resistor (b7, rB, 100e3);            // R30
            b.vcvs (e7, Circuit::gnd, b7, Circuit::gnd, 1.0); // Q7
            b.capacitor (e7, out, 1e-6);           // C21
            b.resistor (out, Circuit::gnd, 100e3); // R32
            outProbe = b.addProbe (out);
            b.prepare (fs);
        }
        reset();
    }

    void reset()
    {
        a.reset();
        c.setSource (coreIn, a.v (g2Node)); // DC levels between the solvers
        c.reset();
        b.setSource (backIn, c.v (p1Node));
        b.reset();
    }

    void setControls (const KnobValues& k)
    {
        // Drive: lugs 1 and wiper, wiper strapped to lug 3; turning it up adds resistance
        c.setResistance (drivePot, std::max (10.0, 100e3 * cs::audioTaper (k[drive])));
        auto split = [this] (int top, int bottom, double total, double fractionBottom)
        {
            fractionBottom = std::clamp (fractionBottom, 0.0, 1.0);
            b.setResistance (top, std::max (5.0, total * (1.0 - fractionBottom)));
            b.setResistance (bottom, std::max (5.0, total * fractionBottom));
        };
        split (toneTop, toneBottom, 10e3, k[tone]);     // up = wiper toward C18 (bright)
        split (levelTop, levelBottom, 100e3, k[level]); // linear (B) taper, as on the schematic
    }

    double process (double vin) noexcept
    {
        a.setSource (input, vin);
        a.process();
        c.setSource (coreIn, a.probe (aOut));
        c.process();
        b.setSource (backIn, c.probe (coreOut));
        b.process();
        return b.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "Q5 out", c.v (o1) }, { "Q6 gate", c.v (g6) }, { "Q6 source", c.v (source6) }, { "Q6 drain", c.v (drain6) } };
    }

    /** For tests: IC1A's output on the last sample (absolute volts). */
    double ic1aOut() const noexcept { return b.probe (ic1aProbe); }

    /** For tests: the nonlinear core's convergence counters. */
    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double opLo = 1.2, opHi = va - 1.2; // JRC4558 output swing on a single 8.8 V supply
    Circuit a, c, b;
    int ic1aProbe = 0, aOut = 0, coreIn = 0, coreOut = 0, backIn = 0, g2Node = 0, p1Node = 0;
    int input = 0, outProbe = 0, o1 = 0, g6 = 0, drain6 = 0, source6 = 0;
    int drivePot = 0, toneTop = 0, toneBottom = 0, levelTop = 0, levelBottom = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace od3

class BossOD3 final : public CircuitPedal<od3::Model>
{
public:
    BossOD3() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "bossod3", "OD-3 OverDrive", "Boss",
                 juce::Colour (0xfffcb440), juce::Colour (0xff141414),
                 {
                     { "Level", 0.4f, od3::dial },
                     { "Tone", 0.5f, od3::dial },
                     { "Drive", 0.5f, od3::dial },
                 } };
    }
};
} // namespace pe
