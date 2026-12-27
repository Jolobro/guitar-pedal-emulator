#pragma once

// Boss BD-2 Blues Driver, DS-1 Distortion, MT-2 Metal Zone (each with its Waza Craft switch) and FZ-5 Fuzz.
//
// Standard modes are simulated at component level:
//   BD-2  madbean's Blue Steel build document (2024), a BD-2 with only the bypass replaced: two discrete
//         op-amps (JFET pair + PNP), a notch network, stacked diodes, Tone, a gyrator bass boost.
//   DS-1  ElectroSmash's analysis of the 1994 DS-1A schematic: a clipping x56 transistor booster, op-amp,
//         diodes to ground, the scooping tone control.
//   MT-2  Electric Druid's analysis with Boss's own drawing: a mid-hump gyrator, up to x252 into diodes, a
//         double-peaked filter (105 Hz and 4.9 kHz), then High / Low / sweepable Middle.
// Boss publishes no circuit for the Custom modes. They are a few parts changed to follow Boss's description:
//   BD-2W "fuller tone with more sustain", DS-1W "thicker, more midrange", MT-2W tighter with less peaky filters.
// FZ-5: the pedal is itself a digital model of three fuzzes. F = the germanium Fuzz Face circuit, O = the
// Octavia already on this board, M = a three-transistor 1.5 V Maestro FZ-1A rebuilt from memory (values guessed).
// Per the manual, noon on FUZZ is the original's maximum; past it is BOOST, extra gain in front (guess: +18 dB).
//
// Simplified everywhere: emitter/source follower buffers are ideal; transistors use the board's usual models.

#include "BossParts.h"
#include "CircuitPedal.h"
#include "CircuitSolver.h"
#include "RogerMayer.h" // the Octavia

namespace pe
{
namespace boss
{
using cs::Circuit;
constexpr double siIs = 2.52e-9, siN = 1.752; // 1N4148

/** A series pair of resistors as a pot: `fraction` of `ohms` is below the wiper. */
struct Pot
{
    int top = 0, bottom = 0;
    double ohms = 100e3;
    void add (Circuit& c, int hi, int wiper, int lo, double total)
    {
        ohms = total;
        top = c.resistor (hi, wiper, 0.5 * total);
        bottom = c.resistor (wiper, lo, 0.5 * total);
    }
    void set (Circuit& c, double fraction) const noexcept
    {
        fraction = std::clamp (fraction, 0.0, 1.0);
        c.setResistance (top, std::max (5.0, ohms * (1.0 - fraction)));
        c.setResistance (bottom, std::max (5.0, ohms * fraction));
    }
};

/** Boss's transistor "inductor": hangs from node a, tuned with its capacitor. */
struct Gyrator
{
    int c1 = 0, c2 = 0, r1 = 0;
    void add (Circuit& c, int a, int bias, double series, double r, double shunt, double rb)
    {
        const auto x = c.node(), b = c.node(), e = c.node();
        c1 = c.capacitor (a, x, series);
        r1 = c.resistor (x, e, r);
        c2 = c.capacitor (x, b, shunt);
        c.resistor (b, bias, rb);
        c.vcvs (e, Circuit::gnd, b, Circuit::gnd, 0.99);
    }
};

//==============================================================================
class BluesDriver
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, tone, gain, wazaSwitch };
    static constexpr double vc = 8.7, vb = 4.35;

    void prepare (double fs)
    {
        a = {}; b = {}; c = {};
        const auto jf = cs::models::k2sk209gr();
        {
            const auto rC = a.node(), rB = a.node(), in = a.node(), g = a.node(), d = a.node(), t = a.node(), m = a.node(), o = a.node();
            const auto dr = a.node(), leg = a.node(), s1 = a.node(), s2 = a.node(), k = a.node(), s = a.node(), n = a.node();
            a.voltageSource (rC, Circuit::gnd, vc);
            a.voltageSource (rB, Circuit::gnd, vb);
            input = a.voltageSource (in);
            a.capacitor (in, g, 47e-9 * 1e6 / 180e3); // C1/R3 and C2/R5 as one 3.4 Hz high-pass
            a.resistor (g, rB, 180e3);
            stage (a, rC, g, d, t, m, o, 47e-12, 47e-12, jf);
            a.resistor (m, dr, 22e3);                 // R8
            driveA = a.resistor (dr, o, 100e3);
            legA = a.resistor (m, leg, 1.5e3);        // R9
            legCap = a.capacitor (leg, Circuit::gnd, 150e-9); // C5
            // the notch network and the stacked diodes
            a.capacitor (o, s1, 220e-12);             // C6
            a.resistor (s1, k, 330e3);                // R12
            a.resistor (o, s2, 100e3);                // R11
            a.capacitor (s2, k, 100e-9);              // C7
            a.capacitor (s2, s, 47e-9);               // C8
            a.resistor (k, s, 1e6);                   // R13
            a.resistor (s, Circuit::gnd, 15e3);       // R14
            a.diodePair (k, Circuit::gnd, siIs, 2.0 * siN); // D1-D4: two in series each way
            couple = a.capacitor (k, n, 2.2e-9);      // C9
            a.resistor (n, rB, 1e6);                  // R15
            aOut = a.addProbe (n);
            aNode = n;
            a.prepare (fs);
        }
        {
            const auto rC = b.node(), rB = b.node(), g = b.node(), d = b.node(), t = b.node(), m = b.node(), o = b.node();
            const auto dr = b.node(), leg = b.node(), x = b.node(), tt = b.node(), tw = b.node(), tb = b.node(), lw = b.node(), n = b.node();
            b.voltageSource (rC, Circuit::gnd, vc);
            b.voltageSource (rB, Circuit::gnd, vb);
            bIn = b.voltageSource (g);
            stage (b, rC, g, d, t, m, o, 100e-12, 100e-12, jf);
            b.resistor (m, dr, 33e3);                 // R19
            driveB = b.resistor (dr, o, 100e3);
            b.resistor (m, leg, 2.2e3);               // R18
            b.capacitor (leg, Circuit::gnd, 1e-6);    // C12
            b.capacitor (o, x, 5.6e-9);               // C13
            b.resistor (o, x, 5.6e3);                 // R21
            shelf = b.capacitor (x, Circuit::gnd, 5.6e-9); // C17
            body = b.capacitor (x, tt, 28e-9);        // C15 + C16: the stock position
            tonePot.add (b, tt, tw, tb, 10e3);
            b.capacitor (tb, Circuit::gnd, 18e-9);    // C18
            volume.add (b, tw, lw, Circuit::gnd, 100e3);
            b.capacitor (lw, n, 47e-9);               // C19
            b.resistor (n, rB, 470e3);                // R22
            bOut = b.addProbe (n);
            bNode = n;
            b.prepare (fs);
        }
        {
            const auto rB = c.node(), p = c.node(), m = c.node(), o = c.node();
            c.voltageSource (rB, Circuit::gnd, vb);
            cIn = c.voltageSource (p);
            c.opAmp (p, m, o, 0.8, vc - 0.8);
            c.resistor (m, o, 6.8e3);                 // R23
            c.capacitor (m, o, 2.2e-9);               // C20
            Gyrator().add (c, m, rB, 56e-9, 1.2e3, 56e-9, 470e3);
            cOut = c.addProbe (o);
            c.prepare (fs);
        }
        block = 1.0 - std::exp (-twoPi * 3.0 / fs);
        reset();
    }
    void reset()
    {
        a.reset();
        b.setSource (bIn, a.v (aNode));
        b.reset();
        c.setSource (cIn, b.v (bNode));
        c.reset();
        dc = vb;
    }
    void setControls (const KnobValues& k)
    {
        const auto r = std::max (10.0, 250e3 * cs::audioTaper (k[gain]));
        a.setResistance (driveA, r);
        b.setResistance (driveB, r);
        tonePot.set (b, k[tone]);
        volume.set (b, cs::audioTaper (k[level]));
        const bool custom = k[wazaSwitch] >= 0.5f;
        make = custom ? 0.62 : 1.0; // about as loud in both positions
        a.setResistance (legA, custom ? 1.1e3 : 1.5e3);
        a.setCapacitance (legCap, custom ? 330e-9 : 150e-9);
        a.setCapacitance (couple, custom ? 4.7e-9 : 2.2e-9);
        b.setCapacitance (body, custom ? 47e-9 : 28e-9);
        b.setCapacitance (shelf, custom ? 6.8e-9 : 5.6e-9);
    }
    double process (double v) noexcept
    {
        a.setSource (input, v);
        a.process();
        b.setSource (bIn, a.probe (aOut));
        b.process();
        c.setSource (cIn, b.probe (bOut));
        c.process();
        const auto y = c.probe (cOut);
        dc += block * (y - dc);
        return make * (y - dc);
    }

private:
    /** JFET pair into a PNP: + input g, - input m, output o. */
    static void stage (Circuit& c, int rC, int g, int d, int t, int m, int o, double miller, double feedback, const cs::JfetModel& jf)
    {
        c.jfetActive (d, g, t, false, jf);
        c.jfetActive (rC, m, t, false, jf);
        c.resistor (rC, d, 2.2e3);
        c.resistor (t, Circuit::gnd, 4.7e3);
        c.bjtActive (o, d, rC, true, cs::models::p2n3906());
        c.resistor (o, Circuit::gnd, 2.2e3);
        c.capacitor (d, o, miller);
        c.capacitor (m, o, feedback);
        c.capacitor (m, t, 10e-12);
        c.clamp (o, 0.05, vc - 0.1, 1.0e2, 0.05); // where the PNP bottoms out
    }
    Circuit a, b, c;
    Pot tonePot, volume;
    int input = 0, bIn = 0, cIn = 0, aOut = 0, bOut = 0, cOut = 0, aNode = 0, bNode = 0;
    int driveA = 0, driveB = 0, legA = 0, legCap = 0, couple = 0, body = 0, shelf = 0;
    double dc = vb, block = 1e-4, make = 1.0;
};

//==============================================================================
/** The DS-1 and the pedals built on its layout: the parts that differ. */
struct DistParts
{
    double rGain = 4.7e3, cBoost = 250e-12, cIn = 47e-9, cDark = 10e-9, cHigh = 22e-9, rHigh = 2.2e3, cLow = 100e-9, rLow = 6.8e3, rFoot = 6.8e3;
};

class DistCircuit
{
public:
    void prepare (double fs, const DistParts& p)
    {
        a = {}; b = {};
        {
            const auto vcc = a.node(), vb = a.node(), in = a.node(), base = a.node(), col = a.node(), em = a.node(), x = a.node(), o = a.node();
            a.voltageSource (vcc, Circuit::gnd, 9.0);
            a.voltageSource (vb, Circuit::gnd, 4.5);
            input = a.voltageSource (in);
            cIn = a.capacitor (in, base, p.cIn);      // C3 (C2 / R4 is a 3 Hz high-pass: left out)
            a.resistor (base, Circuit::gnd, 100e3);   // R5
            a.resistor (base, col, 470e3);            // R7
            cBoost = a.capacitor (base, col, p.cBoost); // C4
            a.resistor (vcc, col, 10e3);              // R8
            a.resistor (em, Circuit::gnd, 22.0);      // R9
            a.bjt (col, base, em, false, cs::models::n2sc2240gr());
            a.capacitor (col, x, 68e-9);              // C5
            a.resistor (x, vb, 100e3);                // R10
            a.resistor (x, o, 47e3);                  // R39
            a.diode (Circuit::gnd, o, siIs, siN);     // D8
            aOut = a.addProbe (o);
            aNode = o;
            a.prepare (fs);
        }
        {
            const auto vb = b.node(), plus = b.node(), m = b.node(), o = b.node(), leg = b.node(), leg2 = b.node(), r = b.node(), d = b.node();
            const auto h = b.node(), t1 = b.node(), t2 = b.node(), w = b.node(), l = b.node();
            b.voltageSource (vb, Circuit::gnd, 4.5);
            bIn = b.voltageSource (plus);
            b.opAmp (plus, m, o, 0.1, 7.6);
            dist.add (b, leg, m, o, 100e3);           // VR1: the wiper is the - input
            b.capacitor (m, o, 100e-12);              // C7
            rGain = b.resistor (leg, leg2, p.rGain);  // R13
            b.capacitor (leg2, Circuit::gnd, 470e-9); // C8
            b.resistor (o, r, 2.2e3);                 // R14
            b.capacitor (r, d, 470e-9);               // C9
            b.diodePair (d, vb, siIs, siN);           // D4, D5
            cDark = b.capacitor (d, Circuit::gnd, p.cDark); // C10
            cHigh = b.capacitor (d, h, p.cHigh);      // C11
            b.resistor (h, t2, p.rHigh);              // R15
            rLow = b.resistor (d, t1, p.rLow);        // R16
            cLow = b.capacitor (t1, vb, p.cLow);      // C12
            tonePot.add (b, t2, w, t1, 20e3);
            b.resistor (t2, vb, p.rFoot);             // R17
            levelPot.add (b, w, l, vb, 100e3);
            bOut = b.addProbe (l);
            bClip = b.addProbe (d);
            b.prepare (fs);
        }
        reset();
    }
    void reset()
    {
        a.reset();
        b.setSource (bIn, a.v (aNode));
        b.reset();
    }
    void change (const DistParts& p) noexcept
    {
        a.setCapacitance (cIn, p.cIn);
        a.setCapacitance (cBoost, p.cBoost);
        b.setCapacitance (cDark, p.cDark);
        b.setCapacitance (cHigh, p.cHigh);
        b.setCapacitance (cLow, p.cLow);
        b.setResistance (rGain, p.rGain);
        b.setResistance (rLow, p.rLow);
    }
    void set (double tone, double level, double drive) noexcept
    {
        tonePot.set (b, tone);
        levelPot.set (b, level);
        dist.set (b, drive);
    }
    double process (double v) noexcept
    {
        a.setSource (input, v);
        a.process();
        b.setSource (bIn, a.probe (aOut));
        b.process();
        return b.probe (bOut) - 4.5;
    }

private:
    Circuit a, b;
    Pot dist, tonePot, levelPot;
    int input = 0, bIn = 0, aOut = 0, bOut = 0, bClip = 0, aNode = 0;
    int cIn = 0, cBoost = 0, cDark = 0, cHigh = 0, cLow = 0, rGain = 0, rLow = 0;
};

class Distortion
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { tone, level, dist, wazaSwitch };

    void prepare (double fs) { circuit.prepare (fs, standard); }
    void reset() { circuit.reset(); }
    void setControls (const KnobValues& k)
    {
        const bool custom = k[wazaSwitch] >= 0.5f;
        circuit.change (custom ? thicker : standard);
        make = custom ? 0.8 : 1.0;
        circuit.set (k[tone], k[level], k[dist]);
    }
    double process (double v) noexcept { return make * circuit.process (v); }

private:
    static constexpr DistParts standard {};
    // Custom: more low end in, more gain, and a tone control that scoops far less around 500 Hz
    static constexpr DistParts thicker { 3.3e3, 330e-12, 68e-9, 12e-9, 33e-9, 2.2e3, 47e-9, 4.7e3 };
    DistCircuit circuit;
    double make = 1.0;
};

//==============================================================================
class MetalZone
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, high, low, middle, midFreq, dist, wazaSwitch };
    static constexpr double opLo = 1.0, opHi = 8.0, vb = 4.5; // M5218 on 9 V

    void prepare (double fs)
    {
        a = {}; b = {}; c = {};
        {
            const auto rB = a.node(), in = a.node(), p = a.node(), m = a.node(), o = a.node(), n = a.node(), g = a.node();
            a.voltageSource (rB, Circuit::gnd, vb);
            input = a.voltageSource (in);
            a.capacitor (in, p, 15e-9);               // C33
            a.resistor (p, rB, 100e3);                // R43
            a.opAmp (p, m, o, opLo, opHi);            // 3b
            a.resistor (m, o, 220e3);                 // R44
            a.capacitor (m, o, 100e-12);              // C32
            Gyrator().add (a, m, rB, 27e-9, 2.2e3, 10e-9, 47e3); // 1 kHz
            a.resistor (o, n, 10e3);                  // R45
            a.resistor (n, rB, 10e3);                 // R42
            smooth = a.capacitor (n, rB, 47e-9);      // C31
            a.capacitor (n, g, 33e-9);                // C29
            a.resistor (g, rB, 100e3);                // R40
            aOut = a.addProbe (g);
            aNode = g;
            a.prepare (fs);
        }
        {
            const auto rB = b.node(), p = b.node(), m = b.node(), o = b.node(), leg = b.node(), x = b.node(), d = b.node(), f = b.node(), f2 = b.node();
            const auto q = b.node(), m2 = b.node(), o2 = b.node();
            b.voltageSource (rB, Circuit::gnd, vb);
            bIn = b.voltageSource (p);
            b.opAmp (p, m, o, opLo, opHi);            // 3a
            b.capacitor (m, o, 47e-12);               // C28
            drive = b.resistor (m, o, 100e3);         // VR1 + R51
            b.resistor (m, leg, 1e3);                 // R41
            b.capacitor (leg, Circuit::gnd, 10e-6);   // C30
            b.capacitor (o, x, 10e-6);                // C27
            b.resistor (x, d, 2.2e3);                 // R33
            b.diodePair (d, Circuit::gnd, siIs, siN); // D3, D4
            b.resistor (d, f, 10e3);                  // R32
            b.resistor (f, f2, 4.7e3);                // R31
            b.capacitor (f2, Circuit::gnd, 15e-9);    // C23
            b.capacitor (f, q, 1e-6);                 // C21
            b.resistor (q, rB, 100e3);                // R29
            b.opAmp (q, m2, o2, opLo, opHi);          // 4b
            b.resistor (m2, o2, 3.3e3);               // R30
            b.capacitor (m2, o2, 47e-12);             // C22
            top.add (b, m2, rB, 15e-9, 1e3, 1.5e-9, 47e3);      // 4.9 kHz
            bottom.add (b, m2, rB, 220e-9, 470.0, 47e-9, 470e3); // 105 Hz
            bOut = b.addProbe (o2);
            bNode = o2;
            b.prepare (fs);
        }
        {
            // 4a only inverts; the tone controls see an op-amp output either way
            const auto rB = c.node(), in = c.node(), p = c.node(), m = c.node(), o = c.node(), hw = c.node(), hc = c.node(), lw = c.node();
            c.voltageSource (rB, Circuit::gnd, vb);
            cIn = c.voltageSource (in);
            c.resistor (in, p, 22e3);                 // R14
            c.opAmp (p, m, o, opLo, opHi);            // 1a
            c.resistor (m, o, 22e3);                  // R15
            c.capacitor (m, o, 10e-12);               // C10
            highPot.add (c, m, hw, p, 100e3);
            c.resistor (hw, hc, 2.2e3);               // R61
            c.capacitor (hc, Circuit::gnd, 10e-9);    // C44
            lowPot.add (c, m, lw, p, 100e3);
            Gyrator().add (c, lw, rB, 220e-9, 2.2e3, 47e-9, 100e3); // 105 Hz
            // the sweepable Middle: a Wien network round 2a
            const auto i = c.node(), n = c.node(), m2 = c.node(), o2 = c.node(), a1 = c.node(), a3 = c.node(), oc = c.node(), w = c.node();
            const auto f = c.node(), e = c.node(), e2 = c.node(), wn = c.node(), g = c.node();
            c.capacitor (o, i, 1e-6);                 // C11
            c.resistor (i, m2, 47e3);                 // R38
            c.resistor (m2, o2, 47e3);                // R35
            c.capacitor (m2, o2, 100e-12);            // C26
            c.opAmp (n, m2, o2, opLo, opHi);          // 2a
            c.resistor (n, rB, 1e6);                  // R39
            c.resistor (i, rB, 1e6);
            c.capacitor (n, wn, 100e-9);              // C38
            c.resistor (i, a1, 330.0);                // R50
            c.capacitor (o2, oc, 1e-6);               // C37
            c.resistor (oc, a3, 330.0);               // R49
            c.resistor (oc, rB, 1e6);
            middlePot.add (c, a3, w, a1, 100e3);
            c.vcvs (f, Circuit::gnd, w, Circuit::gnd, 1.0); // 2b
            c.capacitor (f, e, 22e-9);                // C36
            c.resistor (e, e2, 2.2e3);                // R48
            freqA = c.resistor (e2, wn, 25e3);
            c.capacitor (wn, Circuit::gnd, 8.2e-9);   // C43
            freqB = c.resistor (wn, g, 25e3);
            c.resistor (g, Circuit::gnd, 2.2e3);      // R62
            cOut = c.addProbe (o2);
            c.prepare (fs);
        }
        block = 1.0 - std::exp (-twoPi * 3.0 / fs);
        reset();
    }
    void reset()
    {
        a.reset();
        b.setSource (bIn, a.v (aNode));
        b.reset();
        c.setSource (cIn, b.v (bNode));
        c.reset();
        dc = vb;
    }
    void setControls (const KnobValues& k)
    {
        b.setResistance (drive, 1e3 + 250e3 * cs::audioTaper (k[dist]));
        // turned up, a band's network hangs on the - input: a boost. Boost and cut are mirror images
        highPot.set (c, k[high]);
        lowPot.set (c, k[low]);
        middlePot.set (c, k[middle]); // up: the Wien network listens to the output
        const auto f = std::max (10.0, 50e3 * cs::audioTaper (1.0 - k[midFreq])); // 50kC
        c.setResistance (freqA, f);
        c.setResistance (freqB, f);
        const auto v = cs::audioTaper (k[level]);
        gain = v;
        const bool custom = k[wazaSwitch] >= 0.5f;
        a.setCapacitance (smooth, custom ? 33e-9 : 47e-9);
        b.setResistance (top.r1, custom ? 1.8e3 : 1e3);
        b.setResistance (bottom.r1, custom ? 1e3 : 470.0);
    }
    double process (double v) noexcept
    {
        a.setSource (input, v);
        a.process();
        b.setSource (bIn, a.probe (aOut));
        b.process();
        c.setSource (cIn, b.probe (bOut));
        c.process();
        const auto y = c.probe (cOut);
        dc += block * (y - dc);
        return gain * (y - dc);
    }

private:
    Circuit a, b, c;
    Gyrator top, bottom;
    Pot highPot, lowPot, middlePot;
    int input = 0, bIn = 0, cIn = 0, aOut = 0, bOut = 0, cOut = 0, aNode = 0, bNode = 0, smooth = 0, drive = 0, freqA = 0, freqB = 0;
    double gain = 0.1, dc = 4.5, block = 1e-4;
};

//==============================================================================
/** Dallas-Arbiter Fuzz Face with AC128s. PNP, positive ground: the supply is -9 V. */
class GermaniumFace
{
public:
    void prepare (double fs)
    {
        c = {};
        const auto v = c.node(), src = c.node(), in = c.node(), b1 = c.node(), c1 = c.node(), e2 = c.node(), c2 = c.node(), tap = c.node(), ew = c.node(), o = c.node();
        c.voltageSource (v, Circuit::gnd, -9.0);
        input = c.voltageSource (src);
        c.resistor (src, in, 8e3); // a pickup's own resistance: this circuit is nothing without it
        c.capacitor (in, b1, 2.2e-6);
        auto q = cs::models::oc75();
        q.bf = 75.0;
        c.bjt (c1, b1, Circuit::gnd, true, q);
        q.bf = 110.0;
        c.bjt (c2, c1, e2, true, q);
        c.resistor (v, c1, 33e3);
        c.resistor (e2, b1, 100e3);
        c.resistor (c2, tap, 8.2e3);
        c.resistor (tap, v, 470.0);
        fuzz.add (c, e2, ew, Circuit::gnd, 1e3);
        c.capacitor (ew, Circuit::gnd, 20e-6);
        c.capacitor (b1, c1, 100e-12); // the transistors' own capacitance
        c.capacitor (tap, o, 10e-9);
        c.resistor (o, Circuit::gnd, 500e3);
        out = c.addProbe (o);
        c.prepare (fs);
    }
    void reset() { c.reset(); }
    void set (double f) noexcept { fuzz.set (c, f); } // the capacitor bypasses what is below the wiper
    double process (double x) noexcept { c.setSource (input, x); c.process(); return c.probe (out); }

private:
    Circuit c;
    Pot fuzz;
    int input = 0, out = 0;
};

/** After the Maestro FZ-1A: three germanium PNPs on a 1.5 V cell, the last one unbiased, so it
    sputters shut as notes die. */
class MaestroFuzz
{
public:
    void prepare (double fs)
    {
        c = {};
        const auto v = c.node(), src = c.node(), in = c.node(), b1 = c.node(), c1 = c.node(), x = c.node(), b2 = c.node(), c2 = c.node(), b3 = c.node(), c3 = c.node(), o = c.node();
        c.voltageSource (v, Circuit::gnd, -1.5);
        input = c.voltageSource (src);
        c.resistor (src, in, 10e3);
        c.capacitor (in, b1, 10e-9);
        auto q = cs::models::oc75();
        q.bf = 60.0;
        q.is = 8e-8;
        c.bjt (c1, b1, Circuit::gnd, true, q);
        c.resistor (c1, b1, 330e3);
        c.resistor (v, c1, 10e3);
        attack = c.resistor (c1, x, 25e3);
        c.capacitor (x, b2, 22e-9);
        c.bjt (c2, b2, Circuit::gnd, true, q);
        c.resistor (c2, b2, 330e3);
        c.resistor (v, c2, 10e3);
        c.capacitor (c2, b3, 10e-9);
        c.resistor (b3, Circuit::gnd, 68e3);
        c.bjt (c3, b3, Circuit::gnd, true, q);
        c.resistor (v, c3, 10e3);
        c.capacitor (c3, o, 4.7e-9);
        c.resistor (o, Circuit::gnd, 50e3);
        for (auto [b, k] : { std::pair { b1, c1 }, { b2, c2 }, { b3, c3 } })
            c.capacitor (b, k, 30e-12);
        out = c.addProbe (o);
        c.prepare (fs);
    }
    void reset() { c.reset(); }
    void set (double f) noexcept { c.setResistance (attack, 200.0 + 150e3 * cs::audioTaper (1.0 - f)); }
    double process (double x) noexcept { c.setSource (input, x); c.process(); return c.probe (out); }

private:
    Circuit c;
    int input = 0, out = 0, attack = 0;
};

class Fuzz
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, mode, fuzz };

    void prepare (double fs)
    {
        face.prepare (fs);
        maestro.prepare (fs);
        octave.prepare (fs);
    }
    void reset() { face.reset(); maestro.reset(); octave.reset(); }
    void setControls (const KnobValues& k)
    {
        const auto wanted = rotaryIndex (k[mode], 3);
        if (wanted != which)
        {
            which = wanted;
            reset();
        }
        const auto f = std::min (1.0, 2.0 * k[fuzz]);
        boost = db (18.0 * std::max (0.0, 2.0 * k[fuzz] - 1.0));
        face.set (f);
        maestro.set (f);
        KnobValues o {};
        o[0] = 1.0f;
        o[1] = (float) f;
        octave.setControls (o);
        volume = cs::audioTaper (k[level]);
    }
    double process (double v) noexcept
    {
        v *= boost;
        return volume * (which == 0 ? 5.0 * face.process (v) : which == 1 ? 3.2 * maestro.process (v) : 2.6 * octave.process (v));
    }

private:
    GermaniumFace face;
    MaestroFuzz maestro;
    rm::OctaviaModel octave;
    int which = 0;
    double boost = 1.0, volume = 0.1;
};
} // namespace boss

//==============================================================================
class BossBD2 final : public CircuitPedal<boss::BluesDriver>
{
public:
    BossBD2() : CircuitPedal (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossbd2", "BD-2 Blues Driver", 0xff14507f, 0xffd9a23a,
                                     { boss::knob ("Level", 0.4f), boss::knob ("Tone", 0.5f), boss::knob ("Gain", 0.5f), boss::waza() }),
                         { "Volume", "Treble: darker to the left, brighter to the right",
                           "From nearly clean to a ragged crunch. Cleans up with your guitar's volume",
                           "S: the original BD-2. C: the BD-2W's Custom mode, fuller with more sustain" });
    }
};

class BossDS1 final : public CircuitPedal<boss::Distortion>
{
public:
    BossDS1() : CircuitPedal (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossds1", "DS-1 Distortion", 0xfff07d22, 0xff1b1512,
                                     { boss::knob ("Tone", 0.4f), boss::knob ("Level", 0.5f), boss::knob ("Dist", 0.6f), boss::waza() }),
                         { "Left: thick and dark. Middle: scooped. Right: thin and bright", "Volume", "How much distortion",
                           "S: the original DS-1. C: the DS-1W's Custom mode, thicker with more midrange" });
    }
};

class BossMT2 final : public CircuitPedal<boss::MetalZone>
{
public:
    BossMT2() : CircuitPedal (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        auto cutBoost = [] (const char* n, float range) { return KnobSpec { n, 0.5f, [range] (float v) { const auto d = (v - 0.5f) * 2.0f * range; return (d > 0.05f ? "+" : "") + juce::String (d, 0) + " dB"; } }; };
        return withHelp (boss::info ("bossmt2", "MT-2 Metal Zone", 0xff3b3e42, 0xffe8862e,
                                     { boss::knob ("Level", 0.6f), cutBoost ("High", 15.0f), cutBoost ("Low", 15.0f), cutBoost ("Middle", 15.0f),
                                       boss::mapped ("Mid Freq", 0.5f, [] (float v) { return juce::String (juce::roundToInt (boss::expRange (v, 240.0, 5000.0))) + " Hz"; }),
                                       boss::knob ("Dist", 0.6f), boss::waza() }),
                         { "Volume", "Treble cut or boost", "Bass cut or boost, around 100 Hz", "Cuts or boosts the band MID FREQ points at",
                           "Which mids MIDDLE works on, 200 Hz to 5 kHz", "How much distortion, from a crunch to endless sustain",
                           "S: the original MT-2. C: the MT-2W's Custom mode, clearer and tighter" });
    }
};

class BossFZ5 final : public CircuitPedal<boss::Fuzz>
{
public:
    BossFZ5() : CircuitPedal (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossfz5", "FZ-5 Fuzz", 0xff93a0a9, 0xff17191b,
                                     { boss::knob ("Level", 0.5f), mf::selector ("Mode", 0, { "F: Face", "M: Maestro", "O: Octave" }),
                                       boss::mapped ("Fuzz", 0.45f, [] (float v) { return v <= 0.5f ? boss::dial (v * 2.0f) : "Boost " + boss::dial (2.0f * v - 1.0f); }) }),
                         { "Volume", "F: round germanium Fuzz Face. M: buzzy sixties Maestro. O: fuzz with an octave above, clearest high up the neck",
                           "The original fuzz's whole range is in the left half; past the middle is BOOST, more than the old pedals could do" });
    }
};
} // namespace pe
