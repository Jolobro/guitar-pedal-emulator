#pragma once

// The King of Gear EQ-201 Preamp: the Roland RE-201 Space Echo's input preamp, plus the echo
// section's Baxandall EQ moved after it, simulated at component level.
//
// Source: Roland RE-201/101 Service Notes, 2nd edition (July 1978), circuit diagram p4 (the
// archive.org scan "roland_RE-101_RE-201_SERVICE_NOTES"), late units with the FL-7 filter board;
// and TKOG's EQ-201 manual (rev. March 2024), which gives the controls and what was changed.
// TKOG's own schematic is not published.
//
// Preamp (echo board, Tr1-10 2SC1000GR, Tr12/13 2SA493GR):
//   - INSTRUMENT jack J3: R93 8k2 || C91 1n into the INSTRUMENT volume VR3 (10k-B, lug 1 to
//     ground) - this is the EQ-201's Gain knob. Its wiper, through SW3 (position E), goes via
//     R3 47k onto the mic mixing node, which also has R1/R2 4k7 from the two MIC level pots
//     (with nothing plugged in and the pots down those go to ground: 2k35 to ground). This is
//     why the "input level" can attenuate: the pot, R3 and R1||R2 make a 1/25 pad.
//   - The mixing node feeds the discrete op-amp through C22 1u + R21 1k:
//       Q1 (NPN) input: base bias R22 82k / R23 56k from the decoupled rail VD (rail through
//       R25 15k, C23 100u), R24 47k to the base, C24 100p base-collector, R27 15k collector
//       load from the rail, R26 39k emitter to ground, and C25 100u from the emitter to the
//       feedback node G (R28 270R to ground, R33 120k from the output).
//       Q12 (PNP) second stage: base on Q1's collector, emitter via R30 180R and R29 1k5
//       (|| C27 100u) to the rail, collector load R31 10k with C28 470p to ground, C26 47p
//       collector to base (late units; 100p before).
//       Q2 (NPN) emitter follower: collector on the rail, R32 5k6 emitter load. Output via C30 10u.
//     The AC gain is 1 + R33 / R28 = 445 (53 dB); with the 1/25 input pad the most the knob
//     gives is about +25 dB. The rail is 17 V through R34 820R (C29 100u), about 15 V at the
//     board. DC points match the service notes' labels (Q1 base 5 V, Q2 out 7 V).
//   - Output level: the RE-201 had a 3-way H/M/L switch; the EQ-201 has a Volume knob between
//     the preamp and the EQ. Modelled as a 50k audio pot (value guessed).
//
// EQ (echo board, Q7-Q9, the RE-201's BASS/TREBLE): Q7 emitter follower (R75 47k / R76 100k bias,
// R77 39k, fed through R74 1k + C62 470n), C64 1u with R79 1M, then a classic Baxandall round the
// single-transistor inverting amp Q8: BASS VR7 100k-B with R78 10k from the input to lug 3, R82
// 10k from lug 1 to the output, C65/C66 39n across each half, R80 10k from the wiper to the
// inverting node; TREBLE VR8 100k-B lug 3 on the input, lug 1 on the output, the wiper through
// C67 3n9 + R81 4k7. Q8: R84 68k / R83 27k base bias (the inverting node couples in via C68
// 4u7), R85 3k9 collector, R87 2k2 || C70 47u emitter; C69 4u7 from the collector to the
// feedback side. Then R86 22k into Q9 (follower, R88 4k7), C72 10u.
// FL-7 filter board: a twin-T notch at ~72 kHz to keep the tape bias out of the output (R300
// 1k, R302 1k, C302 || C303 4n4 / C300, C301 2n2, R301 470R), loaded by the H/M/L divider
// (R92 3k3 + R91 1k5 + R90 560R). Output from the H tap. In the audio band it is a gentle
// top-end rolloff: the "additional filters for noise" the manual mentions.
//
// Pedal extras (manual): 9 V or 18 V (converted to 17 V inside) - the preamp runs from the
// chosen supply, so 9 V clips much sooner with the same frequency response; and the internal
// input buffer switch. With it off, the guitar sees the RE-201's ~17k input impedance, which
// is modelled as the change from a 1M-loaded pickup (the recording) to a 17k-loaded one.
//
// Judgment calls: the transistors' Ebers-Moll values (GR grade, hFE ~300); SW3 in position E
// (the OP-13 mini board, with its single-transistor stage, is on the other position); the mic
// pots at zero; the EQ stage always on a 17 V rail ("we adjusted its headroom to avoid
// clipping" - but it can still clip, as the manual warns); 9 V = 8.8 V after a protection
// diode; Gain linear like VR3, Volume a 50k audio pot; the guitar pickup (7k, 3 H, 470 pF of
// cable, ~250k of eddy-current loss).
//
// Levels: taken from the H tap with no pad, Gain at 9 o'clock and Volume full is about unity, as
// the manual says, and full Gain is ~+13 dB. The preamp itself is 7.4x at most (the service
// notes' 54 mV instrument level reads 390 mV at Q2), so at 18 V it only clips hard on hot notes;
// at 9 V Q2 sits at ~1.3 V and clips early and lopsided (the manual's "much dirtier sound").

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace eq201
{
using cs::Circuit;

inline cs::BjtModel n2sc1000gr() { return { 1.0e-14, 300.0, 4.0, 1.0 }; } // Toshiba low-noise NPN, GR grade
inline cs::BjtModel p2sa493gr() { return { 1.0e-14, 300.0, 4.0, 1.0 }; }  // its PNP partner

/** The change in a passive guitar pickup's output when the load drops from 1M (an audio
    interface's instrument input) to the RE-201's ~17k: second order over second order. */
class PickupLoad
{
public:
    void prepare (double fs)
    {
        // Each load includes ~250k for the pickup's own eddy-current losses, which tame its
        // resonance (an ideal coil into 1M would peak ~15 dB; real ones peak a few dB).
        constexpr double r = 7.0e3, l = 3.0, c = 470e-12, hiZ = 200.0e3, loZ = 16.0e3;
        // H = loZ * (hiZ + (r + sL)(1 + s hiZ c)) / (hiZ * (loZ + (r + sL)(1 + s loZ c)))
        const double b0 = loZ * (hiZ + r), b1 = loZ * (l + r * hiZ * c), b2 = loZ * l * hiZ * c;
        const double a0 = hiZ * (loZ + r), a1 = hiZ * (l + r * loZ * c), a2 = hiZ * l * loZ * c;
        const double k = 2.0 * fs, k2 = k * k;
        const double d = a0 + a1 * k + a2 * k2;
        n0 = (b0 + b1 * k + b2 * k2) / d;
        n1 = (2.0 * b0 - 2.0 * b2 * k2) / d;
        n2 = (b0 - b1 * k + b2 * k2) / d;
        d1 = (2.0 * a0 - 2.0 * a2 * k2) / d;
        d2 = (a0 - a1 * k + a2 * k2) / d;
        reset();
    }
    void reset() noexcept { s1 = s2 = 0.0; }
    double process (double x) noexcept
    {
        const auto y = n0 * x + s1;
        s1 = n1 * x - d1 * y + s2;
        s2 = n2 * x - d2 * y;
        return y;
    }

private:
    double n0 = 1, n1 = 0, n2 = 0, d1 = 0, d2 = 0, s1 = 0, s2 = 0;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { gain, volume, treble, bass, buffer, supply };

    static constexpr double eqRail = 17.0;

    void prepare (double fs)
    {
        pickup.prepare (fs);
        build (pre[0], 8.8);   // 9 V adapter, less a protection diode
        build (pre[1], 17.0);  // 18 V adapter, regulated to 17 V like the RE-201's rail
        for (auto& c : pre)
            c.prepare (fs);
        buildEq();
        b.prepare (fs);
        reset();
    }

    void reset()
    {
        for (auto& c : pre)
            c.reset();
        b.reset();
        pickup.reset();
    }

    void setControls (const KnobValues& k)
    {
        // Both supplies are built: switching picks the other preamp, settled at its own DC point.
        const auto want = k[supply] >= 0.5f ? 1 : 0;
        if (want != active)
        {
            active = want;
            pre[(size_t) active].reset();
        }
        buffered = k[buffer] >= 0.5f;
        for (auto& c : pre)
        {
            split (c, gainLow, gainHigh, 10e3, k[gain]);
            split (c, volLow, volHigh, 50e3, cs::audioTaper (k[volume]));
        }
        // clockwise boosts: the wipers move toward lug 3, the input end
        split (b, bassOut, bassIn, 100e3, k[bass]);
        split (b, trebleOut, trebleIn, 100e3, k[treble]);
    }

    double process (double vin) noexcept
    {
        const auto x = buffered ? vin : pickup.process (vin);
        if (buffered)
            pickup.process (vin); // keep its state current, so switching makes no click
        auto& a = pre[(size_t) active];
        a.setSource (input, x);
        a.process();
        b.setSource (eqInput, a.probe (wiperProbe));
        b.process();
        return b.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        const auto& a = pre[(size_t) active];
        return { { "Q1 base", a.v (q1b) }, { "Q1 collector", a.v (q1c) }, { "Q2 out", a.v (q2e) },
                 { "Q8 collector", b.v (q8c) }, { "Q9 out", b.v (q9e) } };
    }

    /** For tests: the preamp's output (Q2 emitter) and Q8's collector, absolute volts. */
    double preampOut() const noexcept { return pre[(size_t) active].probe (q2Probe); }
    double eqStageOut() const noexcept { return b.probe (q8Probe); }
    bool highSupply() const noexcept { return active == 1; }

    /** For tests: the solvers' convergence counters. */
    const Circuit& circuit() const noexcept { return pre[(size_t) active]; }
    const Circuit& eqCircuit() const noexcept { return b; }

private:
    static void split (Circuit& c, int toLug1, int toLug3, double total, double turn)
    {
        turn = std::clamp (turn, 0.0, 1.0);
        c.setResistance (toLug1, std::max (5.0, total * turn));
        c.setResistance (toLug3, std::max (5.0, total * (1.0 - turn)));
    }

    // Preamp: input network, Q1/Q12/Q2, C30, Volume pot. Runs from the chosen supply.
    void build (Circuit& a, double supplyVolts)
    {
        a = {};
        a.setDcLeak (1e-12);
        const auto vs = a.node(), rail = a.node();
        a.voltageSource (vs, Circuit::gnd, supplyVolts);
        a.resistor (vs, rail, 820.0);               // R34
        a.capacitor (rail, Circuit::gnd, 100e-6);   // C29

        // instrument input, Gain (VR3) and the mixing node
        const auto in = a.node(), lug3 = a.node(), w = a.node(), mix = a.node();
        input = a.voltageSource (in);
        a.resistor (in, lug3, 8.2e3);               // R93
        a.capacitor (in, lug3, 1e-9);               // C91
        gainHigh = a.resistor (lug3, w, 5e3);       // VR3 lug 3 - wiper
        gainLow = a.resistor (w, Circuit::gnd, 5e3); // VR3 wiper - lug 1
        a.resistor (w, mix, 47e3);                  // R3 (SW3 at E)
        a.resistor (mix, Circuit::gnd, 2.35e3);     // R1 || R2 to the mic pots, turned down

        // Q1
        const auto vd = a.node(), bias = a.node(), c22 = a.node();
        q1b = a.node(); q1c = a.node();
        const auto q1e = a.node(), g = a.node();
        a.resistor (rail, vd, 15e3);                // R25
        a.capacitor (vd, Circuit::gnd, 100e-6);     // C23
        a.resistor (vd, bias, 82e3);                // R22
        a.resistor (bias, Circuit::gnd, 56e3);      // R23
        a.resistor (bias, q1b, 47e3);               // R24
        a.capacitor (mix, c22, 1e-6);               // C22
        a.resistor (c22, q1b, 1e3);                 // R21
        a.capacitor (q1b, q1c, 100e-12);            // C24
        a.resistor (rail, q1c, 15e3);               // R27
        a.resistor (q1e, Circuit::gnd, 39e3);       // R26
        a.capacitor (q1e, g, 100e-6);               // C25
        a.resistor (g, Circuit::gnd, 270.0);        // R28
        a.bjt (q1c, q1b, q1e, false, n2sc1000gr()); // Q1

        // Q12
        const auto j = a.node(), q12e = a.node(), q12c = a.node();
        a.resistor (rail, j, 1.5e3);                // R29
        a.capacitor (rail, j, 100e-6);              // C27
        a.resistor (j, q12e, 180.0);                // R30
        a.resistor (q12c, Circuit::gnd, 10e3);      // R31
        a.capacitor (q12c, Circuit::gnd, 470e-12);  // C28
        a.capacitor (q1c, q12c, 47e-12);            // C26
        a.bjt (q12c, q1c, q12e, true, p2sa493gr()); // Q12

        // Q2 and the feedback
        q2e = a.node();
        a.resistor (q2e, Circuit::gnd, 5.6e3);      // R32
        a.resistor (q2e, g, 120e3);                 // R33
        a.bjt (rail, q12c, q2e, false, n2sc1000gr()); // Q2
        q2Probe = a.addProbe (q2e);

        // C30 and the Volume pot (the RE-201's direct output line, pin 11)
        const auto out = a.node(), vw = a.node();
        a.capacitor (q2e, out, 10e-6);              // C30
        volHigh = a.resistor (out, vw, 25e3);       // Volume lug 3 - wiper
        volLow = a.resistor (vw, Circuit::gnd, 25e3); // Volume wiper - lug 1
        wiperProbe = a.addProbe (vw);
    }

    // EQ: Q7 follower, the Baxandall round Q8, Q9 follower, FL-7 and the output divider. 17 V.
    void buildEq()
    {
        b = {};
        b.setDcLeak (1e-12);
        const auto rail = b.node();
        b.voltageSource (rail, Circuit::gnd, eqRail);

        const auto in = b.node(), r74 = b.node(), q7b = b.node(), q7e = b.node(), x = b.node();
        eqInput = b.voltageSource (in);
        b.resistor (in, r74, 1e3);                  // R74
        b.capacitor (r74, q7b, 470e-9);             // C62
        b.resistor (rail, q7b, 47e3);               // R75
        b.resistor (q7b, Circuit::gnd, 100e3);      // R76
        b.resistor (q7e, Circuit::gnd, 39e3);       // R77
        b.bjtActive (rail, q7b, q7e, false, n2sc1000gr()); // Q7
        b.capacitor (q7e, x, 1e-6);                 // C64
        b.resistor (x, Circuit::gnd, 1e6);          // R79

        // Baxandall
        const auto b3 = b.node(), bw = b.node(), b1 = b.node(), inv = b.node(), f = b.node();
        const auto tw = b.node(), t81 = b.node();
        b.resistor (x, b3, 10e3);                   // R78
        bassIn = b.resistor (b3, bw, 50e3);         // VR7 lug 3 - wiper
        bassOut = b.resistor (bw, b1, 50e3);        // VR7 wiper - lug 1
        b.capacitor (b3, bw, 39e-9);                // C65
        b.capacitor (bw, b1, 39e-9);                // C66
        b.resistor (b1, f, 10e3);                   // R82
        b.resistor (bw, inv, 10e3);                 // R80
        trebleIn = b.resistor (x, tw, 50e3);        // VR8 lug 3 - wiper
        trebleOut = b.resistor (tw, f, 50e3);       // VR8 wiper - lug 1
        b.capacitor (tw, t81, 3.9e-9);              // C67
        b.resistor (t81, inv, 4.7e3);               // R81

        // Q8
        const auto q8b = b.node(), q8e = b.node();
        q8c = b.node();
        b.capacitor (inv, q8b, 4.7e-6);             // C68
        b.resistor (rail, q8b, 68e3);               // R84
        b.resistor (q8b, Circuit::gnd, 27e3);       // R83
        b.resistor (rail, q8c, 3.9e3);              // R85
        b.resistor (q8e, Circuit::gnd, 2.2e3);      // R87
        b.capacitor (q8e, Circuit::gnd, 47e-6);     // C70
        b.capacitor (q8c, f, 4.7e-6);               // C69
        b.bjt (q8c, q8b, q8e, false, n2sc1000gr()); // Q8
        q8Probe = b.addProbe (q8c);

        // Q9 and the output
        const auto q9b = b.node(), o = b.node(), m = b.node(), n = b.node(), out = b.node();
        q9e = b.node();
        b.resistor (q8c, q9b, 22e3);                // R86
        b.resistor (q9e, Circuit::gnd, 4.7e3);      // R88
        b.bjtActive (rail, q9b, q9e, false, n2sc1000gr()); // Q9
        b.capacitor (q9e, o, 10e-6);                // C72 (R89 is left out on FL-7 units)
        // FL-7 twin-T
        b.capacitor (o, m, 2.2e-9);                 // C300
        b.capacitor (m, out, 2.2e-9);               // C301
        b.resistor (m, Circuit::gnd, 470.0);        // R301
        b.resistor (o, n, 1e3);                     // R300
        b.resistor (n, out, 1e3);                   // R302
        b.capacitor (n, Circuit::gnd, 4.4e-9);      // C302 || C303
        b.resistor (out, Circuit::gnd, 3.3e3 + 1.5e3 + 560.0); // the H/M/L divider (R92, R91, R90)
        b.resistor (out, Circuit::gnd, 1e6);        // amp input
        outProbe = b.addProbe (out);
    }

    std::array<Circuit, 2> pre; // [0] 9 V, [1] 18 V
    Circuit b;
    PickupLoad pickup;
    int active = 1;
    bool buffered = true;
    int input = 0, eqInput = 0, wiperProbe = 0, outProbe = 0, q2Probe = 0, q8Probe = 0;
    int q1b = 0, q1c = 0, q2e = 0, q8c = 0, q9e = 0;
    int gainLow = 0, gainHigh = 0, volLow = 0, volHigh = 0, bassIn = 0, bassOut = 0, trebleIn = 0, trebleOut = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace eq201

class TKOGEQ201 final : public CircuitPedal<eq201::Model>
{
public:
    TKOGEQ201() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        PedalInfo info { "tkogeq201", "EQ-201 Preamp", "The King Of Gear",
                         juce::Colour (0xffe9e4d0), juce::Colour (0xff3f7a32),
                         {
                             { "Gain", 0.25f, eq201::dial },  // the manual: about unity at 9 o'clock
                             { "Volume", 1.0f, eq201::dial },
                             { "Treble", 0.5f, eq201::dial },
                             { "Bass", 0.5f, eq201::dial },
                         } };
        KnobSpec buffer { "Buffer", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
        buffer.isSwitch = true;
        info.knobs.push_back (buffer);
        KnobSpec supply { "Supply", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "18V" : "9V"); } };
        supply.isSwitch = true;
        supply.positionNames = { "9V", "", "18V" };
        info.knobs.push_back (supply);
        return info;
    }
};
} // namespace pe
