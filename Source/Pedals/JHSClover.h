#pragma once

// JHS Clover: a Boss FA-1 FET Amplifier (1984) with a mid band added, simulated at component level.
//
// Circuit: the FA-1 as drawn in madbeanpedals' Fireaxe build document (2021), whose designators are used
// here, without the Fireaxe's own additions (clipping diodes, master volume).
//
//   - VC 9 V through R13 47R; VB from R15 22k over R16 6k8 + R17 15k, VR (the gate bias) between those two.
//   - Q1 (2SK246 in the FA-1), a source follower: R1 10k, R2 1M, C1 10n, R3 3M3 to VR, R4 10k.
//   - IC1A, inverting: C2 47n + (C3 470n through R5 470k, which the switch shorts), R6 15k; feedback
//     C4 33p || R7 470k || (C5 10u + VOLUME 1M-A). So Volume sets the gain, from nothing to x21, and the
//     stage clips at its rails when it's pushed. Low Cut leaves only C2: 226 Hz on paper.
//   - IC1B, an active Baxandall: Bass 50k-B, R8 / R11 8k2, C8 / C9 33n, R9 33k; Treble 50k-B, C10 / C11 5n6,
//     R10 10k. R12 470R and C12 10u out.
//
// The Clover's own numbers, from bonedo.de's test (2019): up to 24 dB of boost, Low Cut -3 dB at 212 Hz,
// Bass +-15 dB at 270 Hz, Middle +-15 dB at 1.3 kHz, Treble +-15 dB at 10 kHz. "No Mids" is the FA-1 as it was.
//
// Judgment calls: JHS's schematic isn't published. The mid band is a bell filter to the numbers above
// (Q 0.7 guessed) after the FA-1's stages, clipping at the same rails; No EQ leaves IC1B as a flat
// inverter; 2SK246 Idss 4 mA, Vp -2 V; op-amp swing 1.4 V to VC - 0.8 V; a 1M amp input load.
// The XLR output and its ground lift are left out: they don't change the sound.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace clover
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, eq, bass, middle, treble, lowCut };
    enum Eq { fullEq, noMids, noEq };

    static constexpr double vc = 8.8;
    static constexpr double loRail = 1.4, hiRail = vc - 0.8;
    static constexpr double midHz = 1300.0, midQ = 0.7, midDb = 15.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        c = {};
        c.setDcLeak (1e-12); // 3M3 of gate bias: see setDcLeak
        const auto supply = c.node(), vb = c.node(), vr = c.node();
        c.voltageSource (supply, Circuit::gnd, vc);
        c.resistor (supply, vb, 22e3);                // R15
        c.resistor (vb, vr, 6.8e3);                   // R16
        c.resistor (vr, Circuit::gnd, 15e3);          // R17
        c.capacitor (vb, Circuit::gnd, 10e-6);        // C15

        const auto in = c.node(), a = c.node(), gate = c.node(), source = c.node();
        input = c.voltageSource (in);
        c.resistor (in, a, 10e3);                     // R1
        c.resistor (a, Circuit::gnd, 1e6);            // R2
        c.capacitor (a, gate, 10e-9);                 // C1
        c.resistor (vr, gate, 3.3e6);                 // R3
        c.jfetActive (supply, gate, source, false, { 1.0e-3, -2.0 }); // Q1
        c.resistor (source, Circuit::gnd, 10e3);      // R4

        const auto c3 = c.node(), sum = c.node(), minus = c.node(), o1 = c.node(), mid = c.node();
        c.capacitor (source, sum, 47e-9);             // C2
        c.capacitor (source, c3, 470e-9);             // C3
        lowCutR = c.resistor (c3, sum, 10.0);         // R5, or the switch across it
        c.resistor (sum, minus, 15e3);                // R6
        c.opAmp (vb, minus, o1, loRail, hiRail);      // IC1A
        c.capacitor (minus, o1, 33e-12);              // C4
        c.resistor (minus, o1, 470e3);                // R7
        c.capacitor (o1, mid, 10e-6);                 // C5
        volumePot = c.resistor (minus, mid, 25e3);    // VOLUME

        const auto e = c.node(), b1 = c.node(), bw = c.node(), b2 = c.node(), t1 = c.node(), tw = c.node(), t2 = c.node(),
                   minus2 = c.node(), o2 = c.node();
        c.capacitor (mid, e, 10e-6);                  // C7
        c.resistor (e, b1, 8.2e3);                    // R8
        bassIn = c.resistor (b1, bw, 25e3);           // BASS
        bassOut = c.resistor (bw, b2, 25e3);
        c.capacitor (b1, bw, 33e-9);                  // C8
        c.capacitor (bw, b2, 33e-9);                  // C9
        c.resistor (b2, o2, 8.2e3);                   // R11
        c.resistor (bw, minus2, 33e3);                // R9
        c.capacitor (e, t1, 5.6e-9);                  // C10
        trebleIn = c.resistor (t1, tw, 25e3);         // TREBLE
        trebleOut = c.resistor (tw, t2, 25e3);
        c.capacitor (t2, o2, 5.6e-9);                 // C11
        c.resistor (tw, minus2, 10e3);                // R10
        c.opAmp (vb, minus2, o2, loRail, hiRail);     // IC1B

        const auto r = c.node(), out = c.node();
        c.resistor (o2, r, 470.0);                    // R12
        c.capacitor (r, out, 10e-6);                  // C12
        c.resistor (out, Circuit::gnd, 1e6);          // amp input

        outProbe = c.addProbe (out);
        sourceProbe = c.addProbe (source);
        ic1aProbe = c.addProbe (o1);
        vbProbe = c.addProbe (vb);
        c.prepare (fs);
    }

    void reset()
    {
        c.reset();
        z1 = z2 = 0.0;
    }

    void setControls (const KnobValues& k)
    {
        const auto mode = rotaryIndex (k[eq], 3);
        auto pot = [this] (int inSide, int outSide, double v) // clockwise = boost: less towards the input
        {
            c.setResistance (inSide, std::max (1.0, 50e3 * (1.0 - v)));
            c.setResistance (outSide, std::max (1.0, 50e3 * v));
        };
        c.setResistance (volumePot, std::max (1.0, 1e6 * cs::audioTaper (k[volume])));
        pot (bassIn, bassOut, mode == noEq ? 0.5 : (double) k[bass]);
        pot (trebleIn, trebleOut, mode == noEq ? 0.5 : (double) k[treble]);
        c.setResistance (lowCutR, k[lowCut] >= 0.5f ? 470e3 : 10.0);

        // the mid bell (boost and cut mirror each other); off = flat
        const auto g = std::pow (10.0, (mode == fullEq ? midDb * (2.0 * (double) k[middle] - 1.0) : 0.0) / 40.0);
        const auto w = 2.0 * juce::MathConstants<double>::pi * midHz / fs, alpha = std::sin (w) / (2.0 * midQ);
        const auto a0 = 1.0 + alpha / g;
        b0 = (1.0 + alpha * g) / a0;
        a1 = -2.0 * std::cos (w) / a0; // = b1
        bb2 = (1.0 - alpha * g) / a0;
        a2 = (1.0 - alpha / g) / a0;
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        const auto x = c.probe (outProbe);
        const auto y = b0 * x + z1;
        z1 = a1 * (x - y) + z2;
        z2 = bb2 * x - a2 * y;
        const auto vb = vc * 21.8 / 43.8;
        return juce::jlimit (loRail - vb, hiRail - vb, y);
    }

    /** For tests: bias points and IC1A's output on the last sample (volts above ground), the solver. */
    double sourceVolts() const noexcept { return c.probe (sourceProbe); }
    double biasVolts() const noexcept { return c.probe (vbProbe); }
    double ic1aOut() const noexcept { return c.probe (ic1aProbe); }
    const Circuit& circuit() const noexcept { return c; }

private:
    Circuit c;
    double fs = 192000.0, b0 = 1.0, a1 = 0.0, bb2 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;
    int input = 0, volumePot = 0, lowCutR = 0, bassIn = 0, bassOut = 0, trebleIn = 0, trebleOut = 0;
    int outProbe = 0, sourceProbe = 0, ic1aProbe = 0, vbProbe = 0;
};
} // namespace clover

class JHSClover final : public CircuitPedal<clover::Model>
{
public:
    JHSClover() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec eq { "EQ", 0.0f, {} };
        eq.rotaryNames = { "Full EQ", "No Mids", "No EQ" };
        eq.format = [names = eq.rotaryNames] (float v) { return names[(size_t) rotaryIndex (v, 3)]; };
        eq.help = "Full EQ: all three bands. No Mids: Bass and Treble only, the original Boss FA-1. No EQ: a flat boost.";
        KnobSpec cut { "Low Cut", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
        cut.isSwitch = true;
        cut.help = "Rolls off the lows below about 220 Hz (a small switch on the side of the real pedal)";
        return { "jhsclover", "Clover", "JHS",
                 juce::Colour (0xffaee03f), juce::Colour (0xff20241c),
                 // Volume: unity is at ~2.2 (9 o'clock); the default is a few dB above it
                 { { "Volume", 0.27f, dial }, eq, { "Bass", 0.5f, dial }, { "Middle", 0.5f, dial }, { "Treble", 0.5f, dial }, cut } };
    }
};
} // namespace pe
