#pragma once

// Marshall Guv'nor (1988) and Bluesbreaker (1991), simulated at component level.
//  - Guv'nor: ElectroSmash's schematic of the original. TL072 non-inverting stage (Gain),
//    x68 inverting stage, two red LEDs to ground, Marshall-style passive Bass/Middle/Treble
//    stack, Level, and the 22k + 470p output filter.
//  - Bluesbreaker: General Guitar Gadgets' schematic of the original black-box pedal.
//    The Gain pot is both the first stage's feedback resistor and the second stage's input
//    resistor; the second stage has 2+2 1N4148s in its feedback, then Tone and Volume.
// Op-amps run from 9 V around a 4.5 V reference; simulated as AC around that reference.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace ms
{
using cs::Circuit;
constexpr double tl072Swing = 3.0; // volts either side of the reference on a 9 V supply
constexpr double redLedIs = 5e-19, redLedN = 2.0;   // ~1.8 V at 1 mA
constexpr double siIs = 2.52e-9, siN = 1.752;       // 1N4148 / 1N914

class GuvnorModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { gain, bass, middle, treble, level };

    void prepare (double fs)
    {
        c = {};
        const auto in = c.node(), p1 = c.node(), m1 = c.node(), g1 = c.node(), o1 = c.node();
        const auto a1 = c.node(), a2 = c.node(), m2 = c.node(), o2 = c.node(), a3 = c.node();
        const auto x = c.node(), y = c.node(), y1 = c.node(), y2 = c.node(), y3 = c.node();
        const auto z = c.node(), w = c.node(), vb = c.node(), t = c.node(), l = c.node();
        out = c.node();
        input = c.voltageSource (in);
        c.resistor (in, Circuit::gnd, 2.2e6);
        c.capacitor (in, p1, 9.6e-9);
        c.resistor (p1, Circuit::gnd, 1e6);
        c.opAmp (p1, m1, o1, -tl072Swing, tl072Swing);
        gainPot = c.resistor (m1, o1, 50e3);
        c.capacitor (m1, o1, 120e-12);
        c.resistor (m1, g1, 2.2e3);
        c.capacitor (g1, Circuit::gnd, 100e-9);
        // clipping stage
        c.capacitor (o1, a1, 220e-9);
        c.resistor (a1, a2, 10e3);
        c.capacitor (a2, m2, 100e-9);
        c.opAmp (Circuit::gnd, m2, o2, -tl072Swing, tl072Swing);
        c.resistor (m2, o2, 680e3);
        c.capacitor (m2, o2, 220e-12);
        c.capacitor (o2, a3, 220e-9);
        c.resistor (a3, x, 1e3);
        c.diodePair (x, Circuit::gnd, redLedIs, redLedN);
        // tone stack
        c.capacitor (x, y, 4.7e-9);    // C9
        c.capacitor (y, y1, 10e-9);    // C11
        c.resistor (y1, y2, 100.0);    // R10
        midTop = c.resistor (y2, y3, 5e3);
        midBottom = c.resistor (y3, Circuit::gnd, 5e3);
        c.resistor (x, z, 1.5e3);      // R7
        c.capacitor (z, y3, 220e-9);   // C10 to Middle's wiper
        c.resistor (z, w, 680.0);      // R9
        c.capacitor (z, vb, 100e-9);   // C8 to Bass's wiper
        c.resistor (vb, Circuit::gnd, 680.0); // R8
        bassTop = c.resistor (w, vb, 5e3);
        bassBottom = c.resistor (vb, Circuit::gnd, 5e3);
        trebleTop = c.resistor (y, t, 5e3);
        trebleBottom = c.resistor (t, w, 5e3);
        c.capacitor (w, Circuit::gnd, 68e-9); // C12
        // output
        levelTop = c.resistor (t, l, 50e3);
        levelBottom = c.resistor (l, Circuit::gnd, 50e3);
        c.resistor (l, out, 22e3);
        c.capacitor (out, Circuit::gnd, 470e-12);
        c.resistor (out, Circuit::gnd, 1e6);
        outProbe = c.addProbe (out);
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        c.setResistance (gainPot, std::max (10.0, 100e3 * cs::audioTaper (k[gain])));
        auto split = [this] (int top, int bottom, double total, double fractionBottom)
        {
            fractionBottom = std::clamp (fractionBottom, 0.0, 1.0);
            c.setResistance (top, std::max (5.0, total * (1.0 - fractionBottom)));
            c.setResistance (bottom, std::max (5.0, total * fractionBottom));
        };
        split (midTop, midBottom, 10e3, cs::audioTaper (k[middle]));
        split (bassTop, bassBottom, 10e3, 1.0 - cs::audioTaper (k[bass]));
        split (trebleTop, trebleBottom, 10e3, cs::audioTaper (k[treble]));
        split (levelTop, levelBottom, 100e3, cs::audioTaper (k[level]));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

private:
    Circuit c;
    int input = 0, out = 0, outProbe = 0, gainPot = 0, midTop = 0, midBottom = 0, bassTop = 0, bassBottom = 0;
    int trebleTop = 0, trebleBottom = 0, levelTop = 0, levelBottom = 0;
};

class BluesbreakerModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, tone, gain };

    void prepare (double fs)
    {
        c = {};
        const auto in = c.node(), p1 = c.node(), m1 = c.node(), g = c.node(), h = c.node();
        const auto o1 = c.node(), a = c.node(), a2 = c.node(), a3 = c.node(), a4 = c.node();
        const auto m2 = c.node(), d = c.node(), o2 = c.node(), tt = c.node(), tw = c.node();
        const auto tb = c.node(), vt = c.node(), vw = c.node();
        out = c.node();
        input = c.voltageSource (in);
        c.resistor (in, Circuit::gnd, 1.5e6);
        c.capacitor (in, p1, 10e-9);
        c.resistor (p1, Circuit::gnd, 1e6);
        c.opAmp (p1, m1, o1, -tl072Swing, tl072Swing);
        gainFeedback = c.resistor (m1, o1, 50e3);
        c.capacitor (m1, o1, 47e-12);
        c.resistor (m1, g, 4.7e3);
        c.resistor (m1, h, 3.3e3);
        c.capacitor (h, g, 10e-9);
        c.capacitor (g, Circuit::gnd, 10e-9);
        // the rest of the Gain pot feeds stage two
        gainSeries = c.resistor (o1, a, 50e3);
        c.capacitor (a, a2, 220e-9);
        c.resistor (a2, a3, 4.7e3);
        c.capacitor (a3, a4, 220e-9);
        c.resistor (a4, m2, 4.7e3);
        c.opAmp (Circuit::gnd, m2, o2, -tl072Swing, tl072Swing);
        c.resistor (m2, o2, 220e3);
        c.resistor (m2, d, 6.8e3);
        c.diodePair (d, o2, siIs, 2.0 * siN); // two in series each way
        // tone and volume
        c.resistor (o2, tt, 1e3);
        toneTop = c.resistor (tt, tw, 12.5e3);
        toneBottom = c.resistor (tw, tb, 12.5e3);
        c.capacitor (tb, Circuit::gnd, 10e-9);
        c.resistor (tw, vt, 6.8e3);
        c.capacitor (vt, Circuit::gnd, 10e-9);
        volTop = c.resistor (vt, vw, 50e3);
        volBottom = c.resistor (vw, Circuit::gnd, 50e3);
        c.capacitor (vw, out, 0.1e-6);
        c.resistor (out, Circuit::gnd, 1.5e6);
        c.resistor (out, Circuit::gnd, 1e6);
        outProbe = c.addProbe (out);
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        const auto g = std::clamp ((double) k[gain], 0.0, 1.0);
        c.setResistance (gainFeedback, std::max (10.0, 100e3 * g));
        c.setResistance (gainSeries, std::max (10.0, 100e3 * (1.0 - g)));
        const auto t = std::clamp ((double) k[tone], 0.0, 1.0);
        c.setResistance (toneTop, std::max (5.0, 25e3 * (1.0 - t)));
        c.setResistance (toneBottom, std::max (5.0, 25e3 * t));
        const auto a = cs::audioTaper (k[volume]);
        c.setResistance (volTop, std::max (5.0, 100e3 * (1.0 - a)));
        c.setResistance (volBottom, std::max (5.0, 100e3 * a));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

private:
    Circuit c;
    int input = 0, out = 0, outProbe = 0, gainFeedback = 0, gainSeries = 0, toneTop = 0, toneBottom = 0, volTop = 0, volBottom = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace ms

class MarshallGuvnor final : public CircuitPedal<ms::GuvnorModel>
{
public:
    MarshallGuvnor() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "marshallguvnor", "The Guv'nor", "Marshall",
                 juce::Colour (0xff1d1d1f), juce::Colour (0xffd8bd72),
                 {
                     { "Gain", 0.6f, ms::dial },
                     { "Bass", 0.5f, ms::dial },
                     { "Middle", 0.5f, ms::dial },
                     { "Treble", 0.5f, ms::dial },
                     { "Level", 0.72f, ms::dial },
                 } };
    }
};

class MarshallBluesbreaker final : public CircuitPedal<ms::BluesbreakerModel>
{
public:
    MarshallBluesbreaker() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "marshallbluesbreaker", "Bluesbreaker", "Marshall",
                 juce::Colour (0xff1d1d1f), juce::Colour (0xffd8bd72),
                 {
                     { "Volume", 0.8f, ms::dial },
                     { "Tone", 0.5f, ms::dial },
                     { "Gain", 0.5f, ms::dial },
                 } };
    }
};
} // namespace pe
