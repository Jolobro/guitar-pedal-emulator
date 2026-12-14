#pragma once

// Fender Godzilla Distortion (2026, limited edition), simulated at component level.
//
// No schematic or trace of this pedal (or of the Hammertone Distortion it shares its EQ stage,
// internal trimmer and control set with) is published, so this is a *designed* circuit, built
// to what Fender documents:
//   - "op amp-based distortion circuit", 9 V, 500k input impedance, 470R output impedance;
//   - Gain, Level, and active Bass and Treble, each with "up to 15 dB of boost or cut";
//   - an internal mid-range trimmer that "can boost or cut mid frequencies" (scooped to mid-forward).
// Every part value below is a judgment call; see the memory note. A reviewer called it "basically a
// RAT with a couple of tweaks", so the gain stage follows the RAT's.
//
// Everything is written relative to the 4.5 V reference (VR = 0 V here), with op-amps swinging
// +/-3.3 V (a 4558-class dual on 9 V). Two solvers, split at an ideal buffer after the clipper:
//
//   A (nonlinear): input 1M pulldown, 22n, 1M to VR (500k at audio), 1k into IC1A +.
//      IC1A (4558: GBW 3 MHz, 1.7 V/us) non-inverting: feedback GAIN (100k-A rheostat) || 100p;
//      to VR 560R + 4.7u and 47R + 2.2u (RAT). Out: 4.7u, 1k, two 1N4148s to VR, 3n3 to VR.
//   B (EQ, op-amps clamp at the rails):
//      100n + 100k high-pass, 4k7 + 4n7 low-pass (7.2 kHz), then IC1B: the mid band, a graphic-EQ
//      cell. 10k from the low-pass into IC1B +, 10k from IC1B out to IC1B -, MID trim (10k-B)
//      between + and -, its wiper through 3k3 and 150n into a gyrator (10n, 68k, buffer, 470R:
//      0.32 H), a series resonance at ~730 Hz. Centred: flat; +/-11 dB at the ends.
//      IC2A: Baxandall bass/treble, inverting. Bass: 15k, BASS (100k-B) with 22n across each
//      half, 15k; wiper through 10k to IC2A -. Treble: 3n3, TREBLE (100k-B), 3n3; wiper through
//      3k3 to IC2A -. Flat when centred, +/-15 dB at the ends.
//      10u into LEVEL (100k-A), wiper into IC2B: non-inverting x4 (30k / 10k) and the 470R out.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace godzilla
{
using cs::Circuit;
constexpr double siIs = 2.52e-9, siN = 1.752; // 1N4148

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, gain, treble, bass, mid };

    static constexpr double rail = 3.3; // op-amp swing either side of VR

    void prepare (double fs)
    {
        a = {};
        b = {};
        // A: input, gain stage, clipper
        {
            const auto in = a.node(), cin = a.node(), plus = a.node(), minus = a.node(), out = a.node();
            input = a.voltageSource (in);
            a.resistor (in, Circuit::gnd, 1e6);        // input pulldown
            a.capacitor (in, cin, 22e-9);              // input cap
            a.resistor (cin, Circuit::gnd, 1e6);       // bias to VR
            a.resistor (cin, plus, 1e3);
            gainPot = a.resistor (minus, out, 100e3);  // GAIN rheostat
            a.capacitor (minus, out, 100e-12);
            const auto l1 = a.node(), l2 = a.node();
            a.resistor (minus, l1, 560.0);
            a.capacitor (l1, Circuit::gnd, 4.7e-6);
            a.resistor (minus, l2, 47.0);
            a.capacitor (l2, Circuit::gnd, 2.2e-6);
            a.slowOpAmp (plus, minus, out, -rail, rail, 3.0e6, 1.7e6); // IC1A
            const auto cc = a.node();
            clip = a.node();
            a.capacitor (out, cc, 4.7e-6);
            a.resistor (cc, clip, 1e3);
            a.diodePair (clip, Circuit::gnd, siIs, siN);
            a.capacitor (clip, Circuit::gnd, 3.3e-9);
            a.resistor (clip, Circuit::gnd, 100e3);     // the EQ's input (B's 100k)
            ic1aProbe = a.addProbe (out);
            clipProbe = a.addProbe (clip);
            a.prepare (fs);
        }
        // B: mid band, Baxandall, level, output stage
        {
            const auto in = b.node(), hp = b.node(), lp = b.node();
            eqInput = b.voltageSource (in);
            b.capacitor (in, hp, 100e-9);
            b.resistor (hp, Circuit::gnd, 100e3);
            b.resistor (hp, lp, 4.7e3);
            b.capacitor (lp, Circuit::gnd, 4.7e-9);

            // IC1B: graphic-EQ mid cell
            const auto p = b.node(), m = b.node(), o1 = b.node(), w = b.node();
            b.resistor (lp, p, 10e3);
            b.resistor (o1, m, 10e3);
            midP = b.resistor (p, w, 5e3);   // MID trim, + side
            midM = b.resistor (w, m, 5e3);   // MID trim, - side
            const auto s = b.node(), x = b.node(), y = b.node(), z = b.node();
            b.resistor (w, s, 3.3e3);
            b.capacitor (s, x, 150e-9);
            b.capacitor (x, y, 10e-9);        // gyrator: L = 470 * 68k * 10n = 0.32 H
            b.resistor (y, Circuit::gnd, 68e3);
            b.vcvs (z, Circuit::gnd, y, Circuit::gnd, 1.0);
            b.resistor (z, x, 470.0);
            b.opAmp (p, m, o1, -rail, rail);

            // IC2A: Baxandall
            const auto neg = b.node(), o2 = b.node();
            const auto ba = b.node(), bw = b.node(), bb = b.node();
            b.resistor (o1, ba, 15e3);
            bassIn = b.resistor (ba, bw, 50e3);
            bassOut = b.resistor (bw, bb, 50e3);
            b.capacitor (ba, bw, 22e-9);
            b.capacitor (bw, bb, 22e-9);
            b.resistor (bb, o2, 15e3);
            b.resistor (bw, neg, 10e3);
            const auto ta = b.node(), tw = b.node(), tb = b.node();
            b.capacitor (o1, ta, 3.3e-9);
            trebleIn = b.resistor (ta, tw, 50e3);
            trebleOut = b.resistor (tw, tb, 50e3);
            b.capacitor (tb, o2, 3.3e-9);
            b.resistor (tw, neg, 3.3e3);
            b.opAmp (Circuit::gnd, neg, o2, -rail, rail);
            ic2aProbe = b.addProbe (o2);

            // Level and IC2B (x4)
            const auto c10 = b.node(), lw = b.node(), m2 = b.node(), o3 = b.node();
            b.capacitor (o2, c10, 10e-6);
            levelTop = b.resistor (c10, lw, 50e3);
            levelBottom = b.resistor (lw, Circuit::gnd, 50e3);
            b.resistor (o3, m2, 30e3);
            b.resistor (m2, Circuit::gnd, 10e3);
            b.opAmp (lw, m2, o3, -rail, rail);
            outProbe = b.addProbe (o3);
            b.prepare (fs);
        }
        reset();
    }

    void reset()
    {
        a.reset();
        b.reset();
    }

    void setControls (const KnobValues& k)
    {
        auto split = [] (Circuit& c, int toLug1, int toLug3, double total, double share)
        {
            share = std::clamp (share, 0.0, 1.0);
            c.setResistance (toLug1, std::max (5.0, total * share));
            c.setResistance (toLug3, std::max (5.0, total * (1.0 - share)));
        };
        a.setResistance (gainPot, 100.0 + 100e3 * cs::audioTaper (k[gain]));
        // clockwise boosts: the Baxandall wipers move toward the input end, the mid wiper toward IC1B -
        split (b, midP, midM, 10e3, k[mid]);
        split (b, bassOut, bassIn, 100e3, k[bass]);
        split (b, trebleOut, trebleIn, 100e3, k[treble]);
        split (b, levelBottom, levelTop, 100e3, cs::audioTaper (k[level]));
    }

    double process (double vin) noexcept
    {
        a.setSource (input, vin);
        a.process();
        b.setSource (eqInput, a.probe (clipProbe));
        b.process();
        return b.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "clipper", a.v (clip) } };
    }

    /** For tests: IC1A's, the clipper's and IC2A's outputs on the last sample (volts re VR). */
    double ic1aOut() const noexcept { return a.probe (ic1aProbe); }
    double clipOut() const noexcept { return a.probe (clipProbe); }
    double ic2aOut() const noexcept { return b.probe (ic2aProbe); }

    /** For tests: the nonlinear solver's convergence counters. */
    const Circuit& circuit() const noexcept { return a; }

private:
    Circuit a, b;
    int input = 0, eqInput = 0, clip = 0, ic1aProbe = 0, clipProbe = 0, ic2aProbe = 0, outProbe = 0;
    int gainPot = 0, midP = 0, midM = 0, bassIn = 0, bassOut = 0, trebleIn = 0, trebleOut = 0, levelTop = 0, levelBottom = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
inline juce::String trim (float v)
{
    const auto t = juce::roundToInt ((v - 0.5f) * 20.0f);
    return t == 0 ? juce::String ("Flat") : (t > 0 ? "+" : "") + juce::String (t);
}
} // namespace godzilla

class FenderGodzilla final : public CircuitPedal<godzilla::Model>
{
public:
    FenderGodzilla() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "fendergodzilla", "Godzilla Distortion", "Fender",
                 juce::Colour (0xff101410), juce::Colour (0xff6fd04a),
                 {
                     { "Level", 0.4f, godzilla::dial },
                     { "Gain", 0.5f, godzilla::dial },
                     { "Treble", 0.5f, godzilla::dial },
                     { "Bass", 0.5f, godzilla::dial },
                     { "Mid Trim", 0.5f, godzilla::trim }, // internal trimmer, under the baseplate
                 } };
    }
};
} // namespace pe
