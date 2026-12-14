#pragma once

// Circuit-level model of The King Of Gear Oxford Drive V2, fitted to recordings of the user's
// own pedal. Plain C++ with no JUCE, so Tools/oxford compiles this exact file for fitting.
//
// There is no public schematic. TKOG's manual says the '91 voice is a Marshall Shredmaster and
// that VOICE only changes filters before and after the clipper, so Si '91 starts from the
// original Shredmaster: Aion FX's Solstice schematic, which follows a trace of an original unit
// (madbean's Ripjaw clone, used at first, adds a 3k3 in series with the Gain pot and uses 10k
// for the 9k4 into the second stage). The other voices and CLIP modes are derived from it: only
// the voice capacitors and the diodes change. Values the recordings disagree with are fitted
// (see OxfordDriveFit.h). Part names below follow the Ripjaw's numbering.
//
//   input   2M2 to ground, C1 10n, 1M bias into IC1A (+)
//   IC1A    non-inverting; feedback C2 100p || the Gain pot (lug 1 to wiper, wiper = output;
//           R3 is an optional series resistor, none in the original); gain leg C3 47n + R4 3k3.
//           The rest of the Gain pot (wiper to lug 3) is in series with C4 68n (the original's
//           220n + 100n in series) + R5 9k4 (2 x 4k7) into...
//   IC1B    inverting, R6 680k || C5 (47p stock) feedback
//   clipper C6 100n, R7 10k, then the CLIP diodes to the reference: 1N914 pair (Si), red LED
//           pair (LED) or one of each (asym)
//   tone    R8 6k8 to Y; Y-C8 220n-Z; Y-C9 22n-W; BASS 100kA rheostat Z-W; W-R9 1k-ref;
//           C7 22n from the clipper to TREBLE (25kB) lug 3, lug 1 at Z, wiper out
//   IC2A    non-inverting, R10 220k || C10 2n2 feedback, C11 220n + R11 47k to the reference
//   contour R12 100R, bridged T: R13/R14 33k in series with C14 1n across them, C12 100n and
//           C13 47n from either end of R13 to CONTOUR (100kB) lugs 1 and 3, wiper to reference
//   IC2B    inverting, C15 220n + R15 100k in, R16 100k || C16 (1n stock) feedback
//   VOLUME  applied by the plugin wrapper (a 100kA divider into a high impedance).
// The op-amps run from 9 V around a 4.5 V reference; simulated as AC around that reference.

#include "CircuitSolver.h"

namespace pe::oxd
{
struct Params
{
    double inputVolts = 1.0;   // volts at the pedal's input per unit of the plugin's signal
    double C1 = 10e-9, C2 = 100e-12, C3 = 47e-9, R3 = 0.0, R4 = 3.3e3, C4 = 68e-9, R5 = 9.4e3;
    double R6 = 680e3;
    double gainPot = 100e3, gainTaper = 1.0;  // taper: 1 = linear (B), larger = more audio-like
    double C5v91 = 47e-12, C5v01 = 47e-12, C5v88 = 220e-12;  // IC1B feedback cap per voice
    double C1v88 = 10e-9;                                    // input cap in the '88 voice
    double R7 = 10e3;
    double siIs = 2.52e-9, siN = 1.752, ledIs = 5e-19, ledN = 2.0;
    double R8 = 6.8e3, C7 = 22e-9, C8 = 220e-9, C9 = 22e-9, R9 = 1e3, bassPot = 100e3, treblePot = 25e3;
    double R10 = 220e3, C10 = 2.2e-9, C11 = 220e-9, R11 = 47e3;
    double R13 = 33e3, R14 = 33e3, C12 = 100e-9, C13 = 47e-9, C14 = 1e-9, contourPot = 100e3, contourTaper = 1.0;
    double R16 = 100e3, C16v91 = 1e-9, C16v01 = 150e-12, C16v88 = 470e-12;
    double swing = 3.5;        // TL072 output swing either side of the reference
    double outputScale = 1.0;  // recording level per volt at IC2B's output (fit only)
};

/** Pot rotation 0..1 to a fraction of the track: taper 1 = linear, > 1 = log ("A") style. */
inline double taper (double v, double t) noexcept
{
    v = std::clamp (v, 0.0, 1.0);
    return t <= 1.0001 ? v : (std::pow (t, v) - 1.0) / (t - 1.0);
}

class Circuit
{
public:
    using C = cs::Circuit;
    enum Clip { si, led, asym };
    enum Voice { v91, v01, v88 };

    void setParams (const Params& np) { p = np; }
    const Params& params() const noexcept { return p; }

    /** Builds the circuit for one CLIP setting (the diodes are part of the structure).
        Three solvers, split where an op-amp isolates one part from the next: IC1A's output
        (an op-amp output drives the next stage regardless of its load) and IC2A's + input
        (which draws no current). Smaller systems converge more reliably and run faster. */
    void prepare (double fs, int clipMode)
    {
        clip = clipMode;
        a = {}; b = {}; c = {};
        const auto g = C::gnd;
        // A: input network and IC1A (Gain)
        {
            const auto in = a.node(), plus1 = a.node(), m1 = a.node(), r3 = a.node(), g1 = a.node();
            o1 = a.node();
            input = a.voltageSource (in);
            a.resistor (in, g, 2.2e6);                         // R1
            c1 = a.capacitor (in, plus1, p.C1);
            a.resistor (plus1, g, 1e6);                        // R2
            a.opAmp (plus1, m1, o1, -p.swing, p.swing);        // IC1A
            a.capacitor (m1, o1, p.C2);
            a.resistor (m1, r3, std::max (1.0, p.R3));
            gainLow = a.resistor (r3, o1, p.gainPot * 0.5);    // lug 1 to wiper (= output)
            a.capacitor (m1, g1, p.C3);
            a.resistor (g1, g, p.R4);
            aOut = a.addProbe (o1);
            a.prepare (fs);
        }
        // B: rest of the Gain pot, IC1B, the clipper and the passive tone stack
        {
            const auto o1b = b.node(), l3 = b.node(), c4 = b.node(), m2 = b.node(), o2 = b.node(), c6 = b.node();
            x = b.node();
            bIn = b.voltageSource (o1b);
            gainHigh = b.resistor (o1b, l3, p.gainPot * 0.5);  // wiper to lug 3
            b.capacitor (l3, c4, p.C4);
            b.resistor (c4, m2, p.R5);
            b.opAmp (g, m2, o2, -p.swing, p.swing);            // IC1B
            b.resistor (m2, o2, p.R6);
            c5 = b.capacitor (m2, o2, p.C5v91);
            b.capacitor (o2, c6, 100e-9);                      // C6
            b.resistor (c6, x, p.R7);
            if (clip == si)
                b.diodePair (x, g, p.siIs, p.siN);
            else if (clip == led)
                b.diodePair (x, g, p.ledIs, p.ledN);
            else
            {
                b.diode (x, g, p.siIs, p.siN);
                b.diode (g, x, p.ledIs, p.ledN);
            }
            const auto y = b.node(), z = b.node(), w = b.node(), t3 = b.node(), tw = b.node();
            b.resistor (x, y, p.R8);
            b.capacitor (y, z, p.C8);
            b.capacitor (y, w, p.C9);
            bass = b.resistor (z, w, p.bassPot * 0.5);
            b.resistor (w, g, p.R9);
            b.capacitor (x, t3, p.C7);
            trebleTop = b.resistor (t3, tw, p.treblePot * 0.5);
            trebleBottom = b.resistor (tw, z, p.treblePot * 0.5);
            bOut = b.addProbe (tw);
            clipProbe = b.addProbe (x);
            b.prepare (fs);
        }
        // C: IC2A, the contour network and IC2B
        {
            const auto tw = c.node(), m3 = c.node(), o3 = c.node(), g3 = c.node();
            cIn = c.voltageSource (tw);
            c.opAmp (tw, m3, o3, -p.swing, p.swing);           // IC2A
            c.resistor (m3, o3, p.R10);
            c.capacitor (m3, o3, p.C10);
            c.capacitor (m3, g3, p.C11);
            c.resistor (g3, g, p.R11);
            const auto pp = c.node(), q = c.node(), s = c.node(), k1 = c.node(), k3 = c.node();
            c.resistor (o3, pp, 100.0);                        // R12
            c.resistor (pp, q, p.R13);
            c.resistor (q, s, p.R14);
            c.capacitor (pp, s, p.C14);
            c.capacitor (pp, k1, p.C12);
            c.capacitor (q, k3, p.C13);
            contourA = c.resistor (k1, g, p.contourPot * 0.5); // lug 1 to wiper
            contourB = c.resistor (k3, g, p.contourPot * 0.5); // lug 3 to wiper
            const auto c15 = c.node(), m4 = c.node(), out = c.node();
            c.capacitor (s, c15, 220e-9);                      // C15
            c.resistor (c15, m4, 100e3);                       // R15
            c.opAmp (g, m4, out, -p.swing, p.swing);           // IC2B
            c.resistor (m4, out, p.R16);
            c16 = c.capacitor (m4, out, p.C16v91);
            outProbe = c.addProbe (out);
            c.prepare (fs);
        }
        prepared = true;
    }

    void reset()
    {
        a.reset(); b.reset(); c.reset(); // everything is AC-coupled around the reference
    }

    /** Knobs 0..1; voice is Voice. Call prepare() again to change the CLIP mode. */
    void setControls (double gain, double bassKnob, double contour, double treble, int voice)
    {
        const auto gf = taper (gain, p.gainTaper);
        a.setResistance (gainLow, std::max (5.0, p.gainPot * gf));
        b.setResistance (gainHigh, std::max (5.0, p.gainPot * (1.0 - gf)));
        // BASS (100kA): lug 1 to wiper, wiper strapped to lug 3; up = more resistance, more bass
        b.setResistance (bass, std::max (5.0, p.bassPot * cs::audioTaper (bassKnob)));
        const auto t = std::clamp (treble, 0.0, 1.0);
        b.setResistance (trebleTop, std::max (5.0, p.treblePot * (1.0 - t)));
        b.setResistance (trebleBottom, std::max (5.0, p.treblePot * t));
        // CONTOUR (100kB): up = wiper toward lug 3 (C13 grounded, deepest scoop)
        const auto cf = taper (contour, p.contourTaper);
        c.setResistance (contourA, std::max (5.0, p.contourPot * cf));
        c.setResistance (contourB, std::max (5.0, p.contourPot * (1.0 - cf)));
        const auto vc = std::clamp (voice, 0, 2);
        b.setCapacitance (c5, vc == v91 ? p.C5v91 : vc == v01 ? p.C5v01 : p.C5v88);
        c.setCapacitance (c16, vc == v91 ? p.C16v91 : vc == v01 ? p.C16v01 : p.C16v88);
        a.setCapacitance (c1, vc == v88 ? p.C1v88 : p.C1);
    }

    /** One sample: input in plugin units, output in volts at IC2B's output. */
    double process (double vin) noexcept
    {
        a.setSource (input, vin * p.inputVolts);
        a.process();
        b.setSource (bIn, a.probe (aOut));
        b.process();
        c.setSource (cIn, b.probe (bOut));
        c.process();
        return c.probe (outProbe);
    }

    double clipNode() const noexcept { return b.probe (clipProbe); }
    int clipMode() const noexcept { return clip; }
    bool isPrepared() const noexcept { return prepared; }

    /** Solver statistics summed over the three solvers (for tests). */
    long long failures() const noexcept { return a.statFailures + b.statFailures + c.statFailures; }
    long long fallbacks() const noexcept { return a.statFallbacks + b.statFallbacks + c.statFallbacks; }
    const cs::Circuit& solver (int i) const noexcept { return i == 0 ? a : (i == 1 ? b : c); }

private:
    Params p;
    cs::Circuit a, b, c;
    int clip = si;
    bool prepared = false;
    int input = 0, aOut = 0, bIn = 0, bOut = 0, cIn = 0, o1 = 0, x = 0, outProbe = 0, clipProbe = 0;
    int c1 = 0, c5 = 0, c16 = 0;
    int gainLow = 0, gainHigh = 0, bass = 0, trebleTop = 0, trebleBottom = 0, contourA = 0, contourB = 0;
};
} // namespace pe::oxd
