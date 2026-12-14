#pragma once

// Klon Centaur (1994-2000), simulated at component level.
//
// Circuit: Aion FX's Refractor build document (current version, 2025), a part-for-part replica
// of the Centaur / KTR. Its only changes are R2 (2M instead of 1M, to keep the input impedance
// at 1M with the added 2M true-bypass pulldown) and BAT41 Schottkys standing in for the
// original germanium diodes; this model uses the 1M original and a germanium diode.
//
// Power: VA = 9 V; a charge pump (LT1054/TC1044) makes VB = +18 V and -VA = -9 V. VR = 4.5 V
// (R29/R30, 27k/27k). IC1 (TL072) runs from 9 V and ground; IC2 (TL072) from +18 V and -9 V,
// which is where the Centaur's famous clean headroom comes from.
//
//   - IC1A: unity buffer. Input R1 10k, C1 100n, R2 1M to VR.
//   - Buffer out splits three ways:
//     1. Drive path: C3 100n, then R6 10k || C5 68n into IC1B +. GAIN A (100k-B) lug 1 on IC1B +,
//        wiper on VR, lug 3 through R10 2k and R11 15k || C7 82n into IC1B -. Feedback R12 422k
//        || C8 390p. So turning Gain up both stops lug1-wiper from shunting the input to VR and
//        shortens the gain leg: at zero the drive path is muted, at full IC1B's gain is ~26x.
//        IC1B out: C9 1u, R13 1k, into D1/D2 (germanium, anti-parallel to ground), then C10 1u.
//     2. Clean path: R5 5k1 || C4 68n into node n4, which goes to VR through R8 1k5 and through
//        C6 390n + R9 1k. GAIN B (the other gang) lug 1 on n4, lug 3 on VR: its wiper is the
//        clean level, all of it at Gain 0, none at Gain 10.
//     3. Bass path: from after C3, R7 1k5 into C16 1u to ground (a ~100 Hz low-pass), then R19
//        15k into the summing node.
//   - Summing amp IC2A (inverting, + on VR): R16 47k from the clipped signal; R17 27k and
//     R18 12k + C12 27n from GAIN B's wiper; R15 22k + C11 2n2 from the clipped signal (after
//     C10) to GAIN B's wiper; R19 15k from the bass path. Feedback R20 392k || C13 820p.
//   - Treble (IC2B, inverting, + on VR): R22 100k in, R24 100k feedback; from IC2A out, R21 1k8
//     to TREBLE (10k-B) lug 3, lug 1 through R23 4k7 to IC2B out, wiper through C14 3n9 to IC2B -.
//   - Output: C15 4.7u, R25 560R into OUTPUT (10k-B) lug 3; lug 1 to ground; the wiper is out.
//
// Judgment calls: germanium diodes as Is 2e-7 A, n 1.35 (~0.35 V at 5 mA, the forward drop Aion
// measured on originals); TL072 outputs swing to 1.5 V of either rail; a 1M amp input load.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace klon
{
using cs::Circuit;
constexpr double geIs = 2.0e-7, geN = 1.35; // germanium (D9E / 1N34A class)

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { gain, treble, output };

    static constexpr double va = 9.0, vb = 18.0, vr = 4.5;

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12); // see setDcLeak: the default left a thump when the pedal came in
        const auto rR = c.node();
        c.voltageSource (rR, Circuit::gnd, vr);
        // IC1A buffer
        const auto in = c.node(), a = c.node(), p1 = c.node(), buf = c.node();
        input = c.voltageSource (in);
        c.resistor (in, a, 10e3);                 // R1
        c.capacitor (a, p1, 100e-9);              // C1
        c.resistor (p1, rR, 1e6);                 // R2 (1M in the original)
        c.vcvs (buf, Circuit::gnd, p1, Circuit::gnd, 1.0); // IC1A (follower, never near its rails)

        // drive path: IC1B
        const auto cc = c.node(), plus = c.node(), minus = c.node(), g3 = c.node(), r10 = c.node();
        o1 = c.node();
        c.capacitor (buf, cc, 100e-9);            // C3
        c.resistor (cc, plus, 10e3);              // R6
        c.capacitor (cc, plus, 68e-9);            // C5
        gainA1 = c.resistor (plus, rR, 50e3);     // GAIN A lug 1 - wiper (wiper on VR)
        gainA3 = c.resistor (rR, g3, 50e3);       // GAIN A wiper - lug 3
        c.resistor (g3, r10, 2e3);                // R10
        c.resistor (r10, minus, 15e3);            // R11
        c.capacitor (r10, minus, 82e-9);          // C7
        c.resistor (minus, o1, 422e3);            // R12
        c.capacitor (minus, o1, 390e-12);         // C8
        c.opAmp (plus, minus, o1, 1.5, va - 1.5); // IC1B
        ic1bProbe = c.addProbe (o1);
        const auto c9 = c.node(), x = c.node();
        d = c.node();
        c.capacitor (o1, c9, 1e-6);               // C9
        c.resistor (c9, d, 1e3);                  // R13
        c.diodePair (d, Circuit::gnd, geIs, geN); // D1, D2
        c.capacitor (d, x, 1e-6);                 // C10

        // clean path and GAIN B
        const auto n4 = c.node(), r9 = c.node(), gb = c.node();
        c.resistor (buf, n4, 5.1e3);              // R5
        c.capacitor (buf, n4, 68e-9);             // C4
        c.resistor (n4, rR, 1.5e3);               // R8
        c.capacitor (n4, r9, 390e-9);             // C6
        c.resistor (r9, rR, 1e3);                 // R9
        gainB1 = c.resistor (n4, gb, 50e3);       // GAIN B lug 1 - wiper
        gainB3 = c.resistor (gb, rR, 50e3);       // GAIN B wiper - lug 3 (VR)

        // bass path
        const auto lp = c.node();
        c.resistor (cc, lp, 1.5e3);               // R7
        c.capacitor (lp, Circuit::gnd, 1e-6);     // C16

        // summing amp IC2A
        const auto sum = c.node(), c11 = c.node(), c12 = c.node();
        o2 = c.node();
        c.resistor (x, sum, 47e3);                // R16
        c.capacitor (x, c11, 2.2e-9);             // C11
        c.resistor (c11, gb, 22e3);               // R15
        c.resistor (gb, sum, 27e3);               // R17
        c.resistor (gb, c12, 12e3);               // R18
        c.capacitor (c12, sum, 27e-9);            // C12
        c.resistor (lp, sum, 15e3);               // R19
        c.resistor (sum, o2, 392e3);              // R20
        c.capacitor (sum, o2, 820e-12);           // C13
        c.opAmp (rR, sum, o2, -va + 1.5, vb - 1.5); // IC2A
        ic2aProbe = c.addProbe (o2);

        // treble IC2B
        const auto n6 = c.node(), t3 = c.node(), tw = c.node(), t1 = c.node(), o3 = c.node();
        c.resistor (o2, n6, 100e3);               // R22
        c.resistor (o2, t3, 1.8e3);               // R21
        trebleTop = c.resistor (t3, tw, 5e3);     // TREBLE lug 3 - wiper
        trebleBottom = c.resistor (tw, t1, 5e3);  // TREBLE wiper - lug 1
        c.resistor (t1, o3, 4.7e3);               // R23
        c.capacitor (tw, n6, 3.9e-9);             // C14
        c.resistor (n6, o3, 100e3);               // R24
        c.opAmp (rR, n6, o3, -va + 1.5, vb - 1.5); // IC2B

        // output
        const auto c15 = c.node(), v3 = c.node(), out = c.node();
        c.capacitor (o3, c15, 4.7e-6);            // C15
        c.resistor (c15, v3, 560.0);              // R25
        volTop = c.resistor (v3, out, 5e3);       // OUTPUT lug 3 - wiper
        volBottom = c.resistor (out, Circuit::gnd, 5e3); // OUTPUT wiper - lug 1
        c.resistor (out, Circuit::gnd, 1e6);      // amp input
        outProbe = c.addProbe (out);
        c.prepare (fs);
        reset();
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        // Both gangs are linear (B); clockwise moves each wiper toward lug 3.
        auto split = [this] (int toLug1, int toLug3, double total, double turn)
        {
            turn = std::clamp (turn, 0.0, 1.0);
            c.setResistance (toLug1, std::max (5.0, total * turn));
            c.setResistance (toLug3, std::max (5.0, total * (1.0 - turn)));
        };
        split (gainA1, gainA3, 100e3, k[gain]);
        split (gainB1, gainB3, 100e3, k[gain]);
        split (trebleBottom, trebleTop, 10e3, k[treble]);
        split (volBottom, volTop, 10e3, k[output]);
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "IC1B out", c.v (o1) }, { "diodes", c.v (d) }, { "IC2A out", c.v (o2) } };
    }

    /** For tests: IC1B's and IC2A's outputs on the last sample (absolute volts). */
    double ic1bOut() const noexcept { return c.probe (ic1bProbe); }
    double ic2aOut() const noexcept { return c.probe (ic2aProbe); }

    /** For tests: the solver's convergence counters. */
    const Circuit& circuit() const noexcept { return c; }

private:
    Circuit c;
    int input = 0, outProbe = 0, ic1bProbe = 0, ic2aProbe = 0, o1 = 0, o2 = 0, d = 0;
    int gainA1 = 0, gainA3 = 0, gainB1 = 0, gainB3 = 0, trebleTop = 0, trebleBottom = 0, volTop = 0, volBottom = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace klon

class KlonCentaur final : public CircuitPedal<klon::Model>
{
public:
    KlonCentaur() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "kloncentaur", "Centaur", "Klon",
                 juce::Colour (0xffd6954a), juce::Colour (0xff7a2618),
                 {
                     { "Gain", 0.5f, klon::dial },
                     { "Treble", 0.5f, klon::dial },
                     { "Output", 0.2f, klon::dial }, // noon is ~11 dB over unity with Gain at noon
                 } };
    }
};
} // namespace pe
