#pragma once

// MXR Distortion: the Distortion +, Distortion II and Distortion III behind one set of knobs and a
// mode selector (the pedal itself is made up, in the manner of the JHS PackRat and Bonsai). Each mode
// is a separate component-level simulation, with its own schematic's designators.
//
//   Distortion + (M-104). The common schematic (e.g. rdehaggart1.github.io), stock parts only:
//     C3 1n across the input, C2 10n, R5 10k, R4 1M bias -> 741, non-inverting: R8 1M over C4 47n + R6 4k7 +
//     DISTORTION -> C6 1u, R9 10k -> D1/D2 (1N270 germanium) || C7 1n || OUTPUT.
//     Pots: 500k reverse log and 50k log, "the original Dist+" values in Tonepad's notes (other drawings
//     show 1M and 10k). Turning Distortion up raises the bass corner as well as the gain. No tone control.
//
//   Distortion II (M-142). MXR's factory schematic of 7-31-80 (rev 104, 6/81); values that are hard to read
//     there are taken from PedalPCB's Sequel Distortion. 15 V supply.
//     Buffer -> DRIVE 50k + R4 4k7 into an inverting stage, R5 240k || 20p (x4.4 to x51), which feeds two paths:
//       - the clipper: R7 36k + C5 10u, bridged by R6 2k + C6 22n, into a TL072 with two silicon diodes, 50p,
//         R11 300k and R10 75k + C8 22n in its feedback; then C9 1u, R13 36k, a notch-like network
//         (C10 22n + R14 3k to ground, R15 300k || C11 22n): the "speaker" voicing
//       - RESONANCE 50k into a band-pass near 45 Hz (R9 10k, 2 x 35n, R12 1M) held by two more diodes, mixed
//         in through R16 75k: the thump of a 4x12
//     then FILTER 500k + R19 10k against C14 1n (a low-pass from ~310 Hz to 16 kHz), a gain of 2, OUTPUT 50k.
//     Left out: the analogue bypass switches and the unity output buffer behind them.
//
//   Distortion III (M-115). Gottfried Divos's trace (v0.9, 2007):
//     C10 47n -> Q1 (MPSA14 follower) -> C6 18n, R7 100k -> IC1b (MC33178), non-inverting: R6 33k + DISTORTION
//     1M || C12 120p over R4 2k2 + C2 100n -> R3 4k7 -> D1/D2 (1N4148) -> R18 4k7 into C5 47n || R17 4k7 ->
//     IC1a with TONE 20k between its inputs (C3 27n + R2 470 from the wiper), R5 10k || C4 22n -> C1 3u3,
//     R1 100R, OUTPUT 10k. Its gain and tone range agree with the figures in Dunlop's manual (22 to 50 dB at
//     1 kHz, +/-6.5 dB at 3 kHz).
//
// Judgment calls: 1N270 as Is 2e-7 A, n 1.35 (as in the Klon model); the 741's swing on 9 V (+/-3.2 V); the
// Distortion II's pot tapers and Filter's direction (clockwise = brighter, as PedalPCB
// wires it and owners describe it, but reverse log
// so the corner moves evenly; their A500K would leave it below 400 Hz until past noon); a 5k source, a 1M load.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace mxrdist
{
using cs::Circuit;

enum Mode { distPlus, distII, distIII, numModes };
enum Knob { output, tone, distortion, resonance, mode, numKnobs };

inline const std::array<juce::String, numModes>& modeNames()
{
    static const std::array<juce::String, numModes> names { "Distortion +", "Distortion II", "Distortion III" };
    return names;
}

constexpr double geIs = 2.0e-7, geN = 1.35;   // 1N270
constexpr double siIs = 2.52e-9, siN = 1.752; // 1N914 / 1N4148

inline double atLeast1 (double ohms) noexcept { return std::max (1.0, ohms); }

/** A pot wired as a volume control: `top` and `bottom` are resistor ids. */
inline void setVolume (Circuit& c, int top, int bottom, double pot, double v)
{
    c.setResistance (top, atLeast1 (pot * (1.0 - v)));
    c.setResistance (bottom, atLeast1 (pot * v));
}

// In every circuit node 0 is the bias reference (half the supply).

struct DistortionPlus
{
    Circuit c;
    int input = 0, gainPot = 0, volTop = 0, volBottom = 0, outProbe = 0, clipProbe = 0;

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12); // a 1M bias resistor
        const auto src = c.node(), in = c.node(), a = c.node(), plus = c.node(), minus = c.node(), leg = c.node(), o = c.node();
        input = c.voltageSource (src);
        c.resistor (src, in, 5e3);
        c.capacitor (in, Circuit::gnd, 1e-9);     // C3
        c.capacitor (in, a, 10e-9);               // C2
        c.resistor (a, plus, 10e3);               // R5
        c.resistor (plus, Circuit::gnd, 1e6);     // R4
        c.slowOpAmp (plus, minus, o, -3.2, 3.2, 1.0e6, 0.5e6); // 741
        c.resistor (minus, o, 1e6);               // R8
        c.capacitor (minus, leg, 47e-9);          // C4
        gainPot = c.resistor (leg, Circuit::gnd, 50e3); // R6 + DISTORTION

        const auto cc = c.node(), clip = c.node(), out = c.node();
        c.capacitor (o, cc, 1e-6);                // C6
        c.resistor (cc, clip, 10e3);              // R9
        c.diodePair (clip, Circuit::gnd, geIs, geN);
        c.capacitor (clip, Circuit::gnd, 1e-9);   // C7
        volTop = c.resistor (clip, out, 25e3);
        volBottom = c.resistor (out, Circuit::gnd, 25e3);
        c.resistor (out, Circuit::gnd, 1e6);
        outProbe = c.addProbe (out);
        clipProbe = c.addProbe (clip);
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        c.setResistance (gainPot, 4.7e3 + 500e3 * cs::audioTaper (1.0 - k[distortion]));
        setVolume (c, volTop, volBottom, 50e3, cs::audioTaper (k[output]));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    double clipNode() const noexcept { return c.probe (clipProbe); }
};

/** Split at the op-amps' outputs, which are voltage sources as far as the next stage can tell. */
struct DistortionII
{
    Circuit pre, clipper, thump, post;
    int input = 0, drivePot = 0, preProbe = 0;
    int clipIn = 0, clipProbe = 0;
    int thumpIn = 0, resTop = 0, resBottom = 0, thumpProbe = 0;
    int mixClip = 0, mixThump = 0, filterPot = 0, volTop = 0, volBottom = 0, outProbe = 0;
    static constexpr double rail = 6.0; // 15 V supply

    void prepare (double fs)
    {
        {
            auto& c = pre;
            c = {};
            c.setDcLeak (1e-12);
            const auto src = c.node(), in = c.node(), a = c.node(), plus = c.node(), buf = c.node(), b = c.node(), minus = c.node(), o = c.node();
            input = c.voltageSource (src);
            c.resistor (src, in, 5e3);
            c.capacitor (in, a, 100e-9);          // C1
            c.resistor (a, plus, 1e3);            // R1
            c.resistor (plus, Circuit::gnd, 1e6); // R2
            c.vcvs (buf, Circuit::gnd, plus, Circuit::gnd, 1.0);
            c.capacitor (buf, b, 1e-6);           // C2
            drivePot = c.resistor (b, minus, 30e3); // DRIVE + R4
            c.resistor (minus, o, 240e3);         // R5
            c.capacitor (minus, o, 20e-12);       // C4
            c.slowOpAmp (Circuit::gnd, minus, o, -rail, rail, 3.0e6, 1.7e6); // 4558
            preProbe = c.addProbe (o);
            c.prepare (fs);
        }
        {
            auto& c = clipper;
            c = {};
            const auto in = c.node(), a = c.node(), b = c.node(), minus = c.node(), f = c.node(), o = c.node();
            clipIn = c.voltageSource (in);
            c.capacitor (in, a, 10e-6);           // C5
            c.resistor (a, minus, 36e3);          // R7
            c.resistor (in, b, 2e3);              // R6
            c.capacitor (b, minus, 22e-9);        // C6
            c.capacitor (minus, o, 50e-12);       // C7
            c.diodePair (minus, o, siIs, siN);    // CR3, CR4
            c.resistor (minus, f, 75e3);          // R10
            c.capacitor (f, o, 22e-9);            // C8
            c.resistor (minus, o, 300e3);         // R11
            c.opAmp (Circuit::gnd, minus, o, -rail, rail);
            clipProbe = c.addProbe (o);
            c.prepare (fs);
        }
        {
            auto& c = thump;
            c = {};
            const auto in = c.node(), w = c.node(), m = c.node(), minus = c.node(), o = c.node();
            thumpIn = c.voltageSource (in);
            resTop = c.resistor (in, w, 25e3);
            resBottom = c.resistor (w, Circuit::gnd, 25e3);
            c.resistor (w, m, 10e3);              // R9
            c.capacitor (m, o, 35e-9);            // C12
            c.capacitor (m, minus, 35e-9);        // C13
            c.resistor (minus, o, 1e6);           // R12
            c.diodePair (minus, o, siIs, siN);    // CR5, CR6
            c.opAmp (Circuit::gnd, minus, o, -rail, rail);
            thumpProbe = c.addProbe (o);
            c.prepare (fs);
        }
        {
            auto& c = post;
            c = {};
            const auto in = c.node(), a = c.node(), x = c.node(), n = c.node(), y = c.node(), t = c.node(), buf = c.node();
            mixClip = c.voltageSource (in);
            mixThump = c.voltageSource (t);
            c.capacitor (in, a, 1e-6);            // C9
            c.resistor (a, x, 36e3);              // R13
            c.capacitor (x, n, 22e-9);            // C10
            c.resistor (n, Circuit::gnd, 3e3);    // R14
            c.resistor (x, y, 300e3);             // R15
            c.capacitor (x, y, 22e-9);            // C11
            c.resistor (y, t, 75e3);              // R16
            c.vcvs (buf, Circuit::gnd, y, Circuit::gnd, 1.0);

            const auto plus = c.node(), minus = c.node(), o = c.node(), top = c.node(), w = c.node(), out = c.node();
            filterPot = c.resistor (buf, plus, 60e3); // FILTER + R19
            c.capacitor (plus, Circuit::gnd, 1e-9);   // C14
            c.resistor (minus, Circuit::gnd, 10e3);   // R20
            c.resistor (minus, o, 10e3);              // R21
            c.opAmp (plus, minus, o, -rail, rail);
            c.capacitor (o, top, 1e-6);               // C16
            volTop = c.resistor (top, w, 25e3);
            volBottom = c.resistor (w, Circuit::gnd, 25e3);
            c.capacitor (w, out, 330e-9);             // C17
            c.resistor (out, Circuit::gnd, 100e3);    // R23
            c.capacitor (out, Circuit::gnd, 470e-12); // C15
            outProbe = c.addProbe (out);
            c.prepare (fs);
        }
    }

    void reset()
    {
        clipper.setSource (clipIn, 0.0);
        thump.setSource (thumpIn, 0.0);
        post.setSource (mixClip, 0.0);
        post.setSource (mixThump, 0.0);
        for (auto* c : { &pre, &clipper, &thump, &post })
            c->reset();
    }

    void setControls (const KnobValues& k)
    {
        pre.setResistance (drivePot, 4.7e3 + 50e3 * (1.0 - (double) k[distortion]));
        thump.setResistance (resTop, atLeast1 (50e3 * (1.0 - (double) k[resonance])));
        thump.setResistance (resBottom, atLeast1 (50e3 * (double) k[resonance]));
        post.setResistance (filterPot, 10e3 + 500e3 * cs::audioTaper (1.0 - k[tone]));
        setVolume (post, volTop, volBottom, 50e3, cs::audioTaper (k[output]));
    }

    double process (double vin) noexcept
    {
        pre.setSource (input, vin);
        pre.process();
        const auto driven = pre.probe (preProbe);
        clipper.setSource (clipIn, driven);
        clipper.process();
        thump.setSource (thumpIn, driven);
        thump.process();
        post.setSource (mixClip, clipper.probe (clipProbe));
        post.setSource (mixThump, thump.probe (thumpProbe));
        post.process();
        return post.probe (outProbe);
    }

    double clipNode() const noexcept { return clipper.probe (clipProbe); }
    double thumpNode() const noexcept { return thump.probe (thumpProbe); }
};

struct DistortionIII
{
    Circuit c;
    int input = 0, gainPot = 0, tonePlus = 0, toneMinus = 0, volTop = 0, volBottom = 0, outProbe = 0, clipProbe = 0;

    void prepare (double fs)
    {
        constexpr double lo = -3.8, hi = 3.7; // MC33178 on 9 V
        c = {};
        c.setDcLeak (1e-12);
        const auto src = c.node(), in = c.node(), base = c.node(), e = c.node(), plus = c.node(), minus = c.node(), leg = c.node(), o = c.node();
        input = c.voltageSource (src);
        c.resistor (src, in, 6e3);              // the source and R10
        c.capacitor (in, base, 47e-9);          // C10
        c.resistor (base, Circuit::gnd, 990e3); // R12 || R11
        c.vcvs (e, Circuit::gnd, base, Circuit::gnd, 1.0); // Q1
        c.capacitor (e, plus, 18e-9);           // C6
        c.resistor (plus, Circuit::gnd, 100e3); // R7
        c.slowOpAmp (plus, minus, o, lo, hi, 5.0e6, 2.0e6); // IC1b
        c.resistor (minus, leg, 2.2e3);         // R4
        c.capacitor (leg, Circuit::gnd, 100e-9); // C2
        gainPot = c.resistor (minus, o, 100e3); // DISTORTION + R6
        c.capacitor (minus, o, 120e-12);        // C12

        const auto clip = c.node(), y = c.node(), inv = c.node(), w = c.node(), foot = c.node(), o2 = c.node();
        c.resistor (o, clip, 4.7e3);            // R3
        c.diodePair (clip, Circuit::gnd, siIs, siN);
        c.resistor (clip, y, 4.7e3);            // R18
        c.capacitor (y, Circuit::gnd, 47e-9);   // C5
        c.resistor (y, Circuit::gnd, 4.7e3);    // R17
        tonePlus = c.resistor (y, w, 10e3);
        toneMinus = c.resistor (w, inv, 10e3);
        c.capacitor (w, foot, 27e-9);           // C3
        c.resistor (foot, Circuit::gnd, 470.0); // R2
        c.resistor (inv, o2, 10e3);             // R5
        c.capacitor (inv, o2, 22e-9);           // C4
        c.opAmp (y, inv, o2, lo, hi);           // IC1a

        const auto cc = c.node(), top = c.node(), out = c.node();
        c.capacitor (o2, cc, 3.3e-6);           // C1
        c.resistor (cc, top, 100.0);            // R1
        volTop = c.resistor (top, out, 5e3);
        volBottom = c.resistor (out, Circuit::gnd, 5e3);
        c.resistor (out, Circuit::gnd, 1e6);
        outProbe = c.addProbe (out);
        clipProbe = c.addProbe (clip);
        c.prepare (fs);
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        c.setResistance (gainPot, 33e3 + 1e6 * cs::audioTaper (k[distortion]));
        const auto v = std::clamp ((double) k[tone], 0.0, 1.0);
        const auto t = v * v * (3.0 - 2.0 * v); // the "W" taper: slow at both ends. Right = the wiper at the inverting input
        c.setResistance (tonePlus, atLeast1 (20e3 * t));
        c.setResistance (toneMinus, atLeast1 (20e3 * (1.0 - t)));
        setVolume (c, volTop, volBottom, 10e3, cs::audioTaper (k[output]));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    double clipNode() const noexcept { return c.probe (clipProbe); }
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double fs)
    {
        plus.prepare (fs);
        two.prepare (fs);
        three.prepare (fs);
    }

    void reset()
    {
        switch (active)
        {
            case distPlus: plus.reset(); break;
            case distII: two.reset(); break;
            default: three.reset(); break;
        }
    }

    void setControls (const KnobValues& k)
    {
        const auto m = rotaryIndex (k[mode], numModes);
        const bool switched = m != active;
        active = m;
        switch (active)
        {
            case distPlus: plus.setControls (k); break;
            case distII: two.setControls (k); break;
            default: three.setControls (k); break;
        }
        if (switched) // the new circuit starts from its operating point
            reset();
    }

    double process (double vin) noexcept
    {
        switch (active)
        {
            case distPlus: return plus.process (vin);
            case distII: return two.process (vin);
            default: return three.process (vin);
        }
    }

    /** For tests: the clipping diodes' voltage in the active mode, and every solver of a mode. */
    double clipNode() const noexcept { return active == distPlus ? plus.clipNode() : active == distII ? two.clipNode() : three.clipNode(); }
    double thumpNode() const noexcept { return two.thumpNode(); }
    std::vector<const Circuit*> circuits (int m) const
    {
        if (m == distPlus)
            return { &plus.c };
        if (m == distII)
            return { &two.pre, &two.clipper, &two.thump, &two.post };
        return { &three.c };
    }

private:
    DistortionPlus plus;
    DistortionII two;
    DistortionIII three;
    int active = distPlus;
};
} // namespace mxrdist

class MXRDistortion final : public CircuitPedal<mxrdist::Model>
{
public:
    MXRDistortion() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        PedalInfo info { "mxrdistortion", "Distortion", "MXR",
                         juce::Colour (0xffffc21e), juce::Colour (0xff1c1a16),
                         { { "Output", 0.8f, dial }, { "Tone", 0.6f, dial }, { "Distortion", 0.5f, dial }, { "Resonance", 0.3f, dial } } };
        KnobSpec m { "Mode", rotaryValue (mxrdist::distPlus, mxrdist::numModes),
                     [] (float v) { return mxrdist::modeNames()[(size_t) rotaryIndex (v, mxrdist::numModes)]; } };
        for (auto& name : mxrdist::modeNames())
            m.rotaryNames.push_back (name);
        info.knobs.push_back (m);
        return withHelp (info, { "How loud the pedal is, in every mode",
                                 "Darker to brighter. The Distortion II calls it Filter; the Distortion + has no tone control",
                                 "How much it distorts. The Distortion II calls it Drive",
                                 "Distortion II only: a low thump like a 4x12 cabinet's",
                                 "Which of the three MXR circuits you're playing through" });
    }
};
} // namespace pe
