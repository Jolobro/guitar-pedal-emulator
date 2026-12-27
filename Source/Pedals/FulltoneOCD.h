#pragma once

// Fulltone OCD (Obsessive Compulsive Drive), version 1.7, simulated at component level.
//
// Circuit: Aion FX's Titan build document (v1.0.1). Its designators are used here, with the settings
// Aion gives for v1.7 (the longest-made version; electrically the same as v1.6).
//
//   - VA 8.5 V, VB = half of it (R12 / R13 10k, C13 47u).
//   - IC1A (TL082), non-inverting: C1 22n, R2 470k to VB, R1 10k. Gain leg R4 2k2 + C3 68n, feedback
//     R3 18k + DRIVE 1M-A, with C2 220p across both.
//   - R5 10k into the clipper, C4 1n, Q1 and Q2 (2N7000) to VB. Each has its gate tied to its drain, but in
//     either direction the other one's body diode conducts at ~0.6 V, long before a channel would
//     (~2 V): electrically a pair of silicon diodes.
//   - IC1B, non-inverting: R6 10k in, R8 39k + C6 100n, R7 150k || C5 220p: x4.8, which brings the clipped
//     signal close to the op-amp's own rails.
//   - C7 1u, R9 33k into the output node. HP/LP: HP puts R10 22k in parallel, for more level and
//     a higher corner on the tone control.
//   - Tone: C8 47n + TONE 10k-B (a rheostat) + R11 1k to ground. VOLUME 100k-B.
//
// Other versions, per Aion, should they be wanted: 1.1 Drive 500k-A, Tone 25k-A, C3 and C8 100n; 1.2 the
// same with Volume 500k-B; 1.3 C3 100n, C2 and C5 330p, Volume 500k; 1.4 Volume 500k and a germanium
// diode in series with one MOSFET; 1.5 Volume 100k-A, C4 11n.
//
// Judgment calls: 2N7000 body diode Is 1e-13 A, n 1.03; op-amp swing 1.4 V to VA - 0.75 V;
// a 1M amp input load.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace ocd
{
using cs::Circuit;
constexpr double bodyIs = 1e-13, bodyN = 1.03;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, drive, tone, peak };

    static constexpr double va = 8.5, vb = va / 2.0;

    void prepare (double fs)
    {
        // node 0 is VB
        c = {};
        c.setDcLeak (1e-12); // a 470k bias resistor ahead of a lot of gain: see setDcLeak
        constexpr double lo = 1.4 - vb, hi = va - 0.75 - vb;
        const auto in = c.node(), a = c.node(), plus = c.node(), minus = c.node(), leg = c.node(), o1 = c.node();
        input = c.voltageSource (in);
        c.capacitor (in, a, 22e-9);               // C1
        c.resistor (a, plus, 10e3);               // R1
        c.resistor (plus, Circuit::gnd, 470e3);   // R2
        c.slowOpAmp (plus, minus, o1, lo, hi, 3.0e6, 13.0e6); // IC1A
        c.resistor (minus, leg, 2.2e3);           // R4
        c.capacitor (leg, Circuit::gnd, 68e-9);   // C3
        drivePot = c.resistor (minus, o1, 100e3); // DRIVE + R3
        c.capacitor (minus, o1, 220e-12);         // C2

        const auto clip = c.node(), plus2 = c.node(), minus2 = c.node(), leg2 = c.node(), o2 = c.node();
        c.resistor (o1, clip, 10e3);              // R5
        c.capacitor (clip, Circuit::gnd, 1e-9);   // C4
        c.diodePair (clip, Circuit::gnd, bodyIs, bodyN); // Q1, Q2
        c.resistor (clip, plus2, 10e3);           // R6
        c.opAmp (plus2, minus2, o2, lo, hi);      // IC1B
        c.capacitor (minus2, leg2, 100e-9);       // C6
        c.resistor (leg2, Circuit::gnd, 39e3);    // R8
        c.resistor (minus2, o2, 150e3);           // R7
        c.capacitor (minus2, o2, 220e-12);        // C5

        const auto cc = c.node(), mix = c.node(), t = c.node(), out = c.node();
        c.capacitor (o2, cc, 1e-6);               // C7
        c.resistor (cc, mix, 33e3);               // R9
        r10 = c.resistor (cc, mix, 22e3);         // R10 (HP)
        c.capacitor (mix, t, 47e-9);              // C8
        tonePot = c.resistor (t, Circuit::gnd, 6e3); // TONE + R11
        volTop = c.resistor (mix, out, 50e3);
        volBottom = c.resistor (out, Circuit::gnd, 50e3);
        c.resistor (out, Circuit::gnd, 1e6);      // amp input

        outProbe = c.addProbe (out);
        clipProbe = c.addProbe (clip);
        ic1bProbe = c.addProbe (o2);
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        c.setResistance (drivePot, 18e3 + 1e6 * cs::audioTaper (k[drive]));
        c.setResistance (tonePot, 1e3 + 10e3 * (double) k[tone]);
        c.setResistance (volTop, std::max (1.0, 100e3 * (1.0 - k[volume])));
        c.setResistance (volBottom, std::max (1.0, 100e3 * (double) k[volume]));
        c.setResistance (r10, k[peak] >= 0.5f ? 22e3 : 1e9);
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    /** For tests: the clipping node and IC1B's output on the last sample (volts about VB), the solver. */
    double clipNode() const noexcept { return c.probe (clipProbe); }
    double ic1bOut() const noexcept { return c.probe (ic1bProbe); }
    const Circuit& circuit() const noexcept { return c; }

private:
    Circuit c;
    int input = 0, outProbe = 0, clipProbe = 0, ic1bProbe = 0, drivePot = 0, tonePot = 0, r10 = 0, volTop = 0, volBottom = 0;
};
} // namespace ocd

class FulltoneOCD final : public CircuitPedal<ocd::Model>
{
public:
    FulltoneOCD() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec hp { "HP/LP", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "HP" : "LP"); } };
        hp.isSwitch = true;
        hp.positionNames = { "LP", "", "HP" };
        return { "fulltoneocd", "OCD", "Fulltone",
                 juce::Colour (0xffe8e1cc), juce::Colour (0xff15151a),
                 // Volume: noon is ~11 dB over unity with Drive at noon
                 { { "Volume", 0.2f, dial }, { "Drive", 0.5f, dial }, { "Tone", 0.5f, dial }, hp } };
    }
};
} // namespace pe
