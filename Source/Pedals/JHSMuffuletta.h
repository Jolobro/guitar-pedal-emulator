#pragma once

// JHS Muffuletta: Big Muff Pi versions behind one Volume / Tone / Sustain and a mode rotary.
//
// The real pedal's modes are JHS "2015" (JHS's own Muff), '73 Rams Head (V2), Triangle (V1),
// Pi (1977-78 V3), Russian (1999-2009 V8) and Civil War (1991-93 V7). No schematic exists for
// the JHS mode, so that slot holds the 1978 op-amp Big Muff (V4) instead: the one Billy Corgan
// used on Siamese Dream. JHS credits Corgan to its Pi mode; Kit Rae's Big Muff history and
// Corgan's own 2009 photo of his pedal show it was the op-amp V4, which the Muffuletta
// doesn't have.
//
// A seventh mode, not on the real Muffuletta, is the EarthQuaker Devices Hizumitas (Wata of
// Boris's signature fuzz, after the 1970s Elk BM Sustainar, itself a Triangle Big Muff copy).
//
// Every mode is a separate circuit run at component level with the circuit solver.
//
// Transistor modes: General Guitar Gadgets (JD Sleep) replica schematics and parts lists, one
// topology with per-version values (GGG designators below):
//   input R1, C1 -> Q1 (R2 base-ground, R3 + C2 collector-base, R4 emitter, R5 collector),
//   C3 -> Sustain (100k log; R7 at its foot) -> C4, R8 -> Q2 clipper (R9, R10 + C5, D1/D2 in
//   series with C6 collector-base, R11 collector, R12 emitter) -> C7, R13 -> Q3 clipper (R14,
//   R15 + C8, D3/D4 + C9, R17, R16) -> tone (C10 + R18 high-pass, R19 + C11 low-pass, Tone 100k
//   linear between them) -> C12 -> Q4 recovery (R22 rail-base, R21 base-ground, R24 collector,
//   R23 emitter) -> C13 -> Volume 100k log. GGG's added noise parts (R26, C15, C14) are left out.
//   Rams Head = GGG "Ram's Head" (1973); Triangle = GGG "Triangle"; Pi = GGG "Late 70's (3rd)";
//   Russian = GGG "Black Russian" (2000s: the bulk of JHS's 1999-2009 range); Civil War = GGG
//   "Civil War Russian".
//
// Hizumitas mode: the same topology; the vero-p2p schematic (Jan 2022, checked against a teardown)
//   and the PCBWay/GuitarPCB one agree on every value: 2N3904s, 50k linear pots, a 3n3 tone
//   high-pass cap and a hotter recovery stage (12k / 1k). Its supply reaches the circuit through a
//   1N5817 and 100R, about 8.5 V. Departures: the 100p across the input is left out (no effect
//   below 100 kHz here), and Volume keeps the Muffuletta's log taper so that changing mode
//   doesn't jump in level (same range; the real linear pot reaches unity near 9 o'clock).
//
// Op-amp mode: GGG "Big Muff (OPAMP Version)" schematic, i.e. the 1978 EH-1322/3003 board:
//   IC1a (4558) inverting, 56k in / 330k feedback; a 10k/47k, 4n7/10n Sallen-Key low-pass into
//   IC1b (4558) non-inverting, x10 (560k / 62k to a 10u-bypassed node); Sustain (10k lin) divides
//   IC1b's output down to that node through 47R; then IC2 (741) inverting, 8k2 in, 470k ||
//   15p || three 1N914s each way in its feedback; tone 100n/1k2 high-pass and 1u + 5k6/100n
//   low-pass across Tone (10k lin); Volume 100k log with 100k to ground. The 741's slow slew
//   (0.5 V/us) is modelled.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace muff
{
using cs::Circuit;

constexpr double siIs = 2.52e-9, siN = 1.752; // 1N914 / 1N4148
constexpr double vcc = 9.0;

/** 2N5088-class high-gain NPN (the Russian KT3102s are close enough to share it). */
inline cs::BjtModel n2n5088() { return { 5.9e-15, 500.0, 6.0, 1.0 }; }

// Saved boards store the mode's position: add new modes at the end (see PedalProcessor::applyStateXml).
enum Mode { opAmp, ramsHead, triangle, pi, russian, civilWar, hizumitas, numModes };

inline const std::array<juce::String, numModes>& modeNames()
{
    static const std::array<juce::String, numModes> names { "Op-Amp", "Rams Head", "Triangle", "Pi", "Russian", "Civil War", "Hizumitas" };
    return names;
}

/** Component values of one transistor Big Muff (GGG designators). */
struct Values
{
    double r1, r2, r3, r4, r5, r7, r8, r9, r10, r11, r12, r13, r14, r15, r16, r17, r18, r19, r21, r22, r23, r24;
    double c1, c2, c3, c4, c5, c6, c7, c8, c9, c10, c11, c12, c13;
    double pots = 100e3, supply = vcc; // all three pots; the rail after any protection parts
    bool use2n3904 = false, linearSustain = false;
};

constexpr double k = 1e3, u = 1e-6, n = 1e-9, p = 1e-12;

// clang-format off
inline constexpr Values ramsHeadValues {
    39*k, 47*k, 470*k, 120, 10*k, 1*k, 10*k, 100*k, 470*k, 10*k, 150, 10*k, 100*k, 470*k, 150, 15*k, 22*k, 39*k, 100*k, 430*k, 3.3*k, 15*k,
    10*u, 560*p, 100*n, 100*n, 560*p, 100*n, 100*n, 560*p, 1*u, 3.9*n, 10*n, 100*n, 1*u };
inline constexpr Values triangleValues {
    33*k, 82*k, 390*k, 82, 22*k, 820, 8.2*k, 82*k, 390*k, 12*k, 150, 8.2*k, 82*k, 390*k, 82, 22*k, 39*k, 39*k, 100*k, 390*k, 2.7*k, 12*k,
    100*n, 560*p, 100*n, 100*n, 560*p, 47*n, 100*n, 560*p, 47*n, 3.9*n, 10*n, 100*n, 100*n };
inline constexpr Values piValues {
    39*k, 100*k, 470*k, 100, 15*k, 1*k, 8.2*k, 100*k, 470*k, 15*k, 100, 8.2*k, 100*k, 470*k, 100, 15*k, 100*k, 39*k, 100*k, 390*k, 2.2*k, 10*k,
    100*n, 500*p, 1*u, 1*u, 500*p, 100*n, 1*u, 500*p, 100*n, 3.9*n, 10*n, 100*n, 100*n };
inline constexpr Values russianValues {
    39*k, 100*k, 470*k, 390, 12*k, 1*k, 10*k, 100*k, 470*k, 12*k, 390, 10*k, 100*k, 470*k, 390, 12*k, 22*k, 22*k, 100*k, 470*k, 2.7*k, 10*k,
    100*n, 470*p, 100*n, 100*n, 470*p, 47*n, 100*n, 470*p, 47*n, 3.9*n, 10*n, 100*n, 100*n };
inline constexpr Values civilWarValues {
    39*k, 100*k, 470*k, 390, 12*k, 1*k, 10*k, 100*k, 470*k, 12*k, 390, 10*k, 100*k, 470*k, 390, 12*k, 22*k, 20*k, 100*k, 470*k, 2.7*k, 10*k,
    100*n, 560*p, 100*n, 100*n, 560*p, 47*n, 100*n, 560*p, 47*n, 3.9*n, 10*n, 100*n, 100*n };
inline constexpr Values hizumitasValues {
    33*k, 82*k, 390*k, 100, 18*k, 820, 8.2*k, 82*k, 390*k, 12*k, 150, 8.2*k, 82*k, 390*k, 100, 18*k, 39*k, 39*k, 47*k, 390*k, 1*k, 12*k,
    100*n, 560*p, 100*n, 100*n, 560*p, 47*n, 100*n, 560*p, 47*n, 3.3*n, 10*n, 100*n, 100*n,
    50*k, 8.5, true, true };
// clang-format on

/** Pot ids of one built circuit. */
struct Pots
{
    int susTop = 0, susBottom = 0, toneA = 0, toneB = 0, volTop = 0, volBottom = 0;
    double susOhms = 100e3, toneOhms = 100e3, volOhms = 100e3;
    double offset = 0.0; // pedal ground's voltage below the solver's ground
    int input = 0, probe = 0;
    bool linearSustain = false;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, tone, sustain, mode };

    void prepare (double fs)
    {
        buildOpAmp (circuits[opAmp], pots[opAmp], fs);
        buildTransistor (circuits[ramsHead], pots[ramsHead], ramsHeadValues, fs);
        buildTransistor (circuits[triangle], pots[triangle], triangleValues, fs);
        buildTransistor (circuits[pi], pots[pi], piValues, fs);
        buildTransistor (circuits[russian], pots[russian], russianValues, fs);
        buildTransistor (circuits[civilWar], pots[civilWar], civilWarValues, fs);
        buildTransistor (circuits[hizumitas], pots[hizumitas], hizumitasValues, fs);
    }

    void reset() { circuits[(size_t) active].reset(); }

    void setControls (const KnobValues& kv)
    {
        const auto m = rotaryIndex (kv[mode], numModes);
        const bool switched = m != active;
        active = m;
        auto& c = circuits[(size_t) active];
        const auto& pt = pots[(size_t) active];
        auto r = [] (double ohms) { return std::max (1.0, ohms); };

        const auto s = pt.linearSustain ? cs::linearTaper (kv[sustain]) : cs::audioTaper (kv[sustain]);
        c.setResistance (pt.susTop, r (pt.susOhms * (1.0 - s)));
        c.setResistance (pt.susBottom, r (pt.susOhms * s));
        const auto t = cs::linearTaper (kv[tone]); // right = treble: the wiper moves to the high-pass end
        c.setResistance (pt.toneA, r (pt.toneOhms * (1.0 - t)));
        c.setResistance (pt.toneB, r (pt.toneOhms * t));
        const auto v = cs::audioTaper (kv[volume]);
        c.setResistance (pt.volTop, r (pt.volOhms * (1.0 - v)));
        c.setResistance (pt.volBottom, r (pt.volOhms * v));

        if (switched) // the new circuit starts from its operating point, like a rotary turned with the power on
            c.reset();
    }

    double process (double vin) noexcept
    {
        auto& c = circuits[(size_t) active];
        const auto& pt = pots[(size_t) active];
        c.setSource (pt.input, vin);
        c.process();
        return c.probe (pt.probe) + pt.offset;
    }

    int activeMode() const noexcept { return active; }

    /** Bias voltages at rest of one mode's circuit, for tests. */
    std::vector<std::pair<juce::String, double>> operatingPoint (int m) const
    {
        const auto& c = circuits[(size_t) m];
        std::vector<std::pair<juce::String, double>> out;
        for (auto& [name, node] : probes[(size_t) m])
            out.push_back ({ name, c.v (node) + pots[(size_t) m].offset });
        return out;
    }

    const Circuit& circuit (int m) const noexcept { return circuits[(size_t) m]; }

private:
    void buildTransistor (Circuit& c, Pots& pt, const Values& x, double fs)
    {
        c = {};
        const auto rail = c.node(), src = c.node(), in = c.node();
        c.voltageSource (rail, Circuit::gnd, x.supply);
        const auto npn = x.use2n3904 ? cs::models::n2n3904() : n2n5088();
        pt.susOhms = pt.toneOhms = pt.volOhms = x.pots;
        pt.linearSustain = x.linearSustain;
        pt.input = c.voltageSource (src);
        c.resistor (src, in, 5e3); // guitar pickup's source resistance

        // Q1: input gain stage
        const auto a1 = c.node(), b1 = c.node(), c1 = c.node(), e1 = c.node();
        c.resistor (in, a1, x.r1);
        c.capacitor (a1, b1, x.c1);
        c.resistor (b1, Circuit::gnd, x.r2);
        c.resistor (c1, b1, x.r3);
        c.capacitor (c1, b1, x.c2);
        c.resistor (rail, c1, x.r5);
        c.resistor (e1, Circuit::gnd, x.r4);
        c.bjt (c1, b1, e1, false, npn);

        // Sustain: C3 into the top of the pot, R7 at its foot, wiper to Q2 through C4 + R8
        const auto susIn = c.node(), susWiper = c.node(), susFoot = c.node();
        c.capacitor (c1, susIn, x.c3);
        pt.susTop = c.resistor (susIn, susWiper, 50e3);
        pt.susBottom = c.resistor (susWiper, susFoot, 50e3);
        c.resistor (susFoot, Circuit::gnd, x.r7);

        auto clipper = [&] (int drive, double rIn, double cIn, double rB, double rF, double cF, double cD, double rC, double rE, int& coll)
        {
            const auto a = c.node(), b = c.node(), col = c.node(), e = c.node(), d = c.node();
            c.capacitor (drive, a, cIn);
            c.resistor (a, b, rIn);
            c.resistor (b, Circuit::gnd, rB);
            c.resistor (col, b, rF);
            c.capacitor (col, b, cF);
            c.diodePair (b, d, siIs, siN);
            c.capacitor (d, col, cD);
            c.resistor (rail, col, rC);
            c.resistor (e, Circuit::gnd, rE);
            c.bjt (col, b, e, false, npn);
            coll = col;
            return b;
        };
        int c2 = 0, c3 = 0;
        const auto b2 = clipper (susWiper, x.r8, x.c4, x.r9, x.r10, x.c5, x.c6, x.r11, x.r12, c2);
        // Q3: driven from Q2's collector through C7 + R13
        const auto b3 = clipper (c2, x.r13, x.c7, x.r14, x.r15, x.c8, x.c9, x.r17, x.r16, c3);

        // Tone stack: high-pass (C10, R18) at one end of Tone, low-pass (R19, C11) at the other
        const auto hp = c.node(), lp = c.node(), toneWiper = c.node();
        c.capacitor (c3, hp, x.c10);
        c.resistor (hp, Circuit::gnd, x.r18);
        c.resistor (c3, lp, x.r19);
        c.capacitor (lp, Circuit::gnd, x.c11);
        pt.toneA = c.resistor (hp, toneWiper, 50e3);
        pt.toneB = c.resistor (toneWiper, lp, 50e3);

        // Q4: recovery stage
        const auto b4 = c.node(), c4 = c.node(), e4 = c.node();
        c.capacitor (toneWiper, b4, x.c12);
        c.resistor (rail, b4, x.r22);
        c.resistor (b4, Circuit::gnd, x.r21);
        c.resistor (rail, c4, x.r24);
        c.resistor (e4, Circuit::gnd, x.r23);
        c.bjt (c4, b4, e4, false, npn);

        // Volume, into the amp's 1M input
        const auto volIn = c.node(), out = c.node();
        c.capacitor (c4, volIn, x.c13);
        pt.volTop = c.resistor (volIn, out, 50e3);
        pt.volBottom = c.resistor (out, Circuit::gnd, 50e3);
        c.resistor (out, Circuit::gnd, 1e6);

        pt.probe = c.addProbe (out);
        c.prepare (fs);
        probes[(size_t) (&c - circuits.data())] = { { "Q1 C", c1 }, { "Q2 B", b2 }, { "Q2 C", c2 }, { "Q3 B", b3 },
                                                    { "Q3 C", c3 }, { "Q4 B", b4 }, { "Q4 C", c4 } };
    }

    void buildOpAmp (Circuit& c, Pots& pt, double fs)
    {
        c = {};
        // Built around a virtual ground at half supply: the battery's minus terminal (g, the
        // pedal's ground) sits at -4.5 V. The solver's DC solve leaks 1 nS from every node to
        // its own ground, which would pull the nodes held only by the op-amps (between C1 and
        // R2, C5 and R9) off their 4.5 V bias and leave a settling thump at start-up.
        const auto g = c.node(), supply = c.node(), rail = c.node(), src = c.node(), in = c.node();
        c.voltageSource (Circuit::gnd, g, 0.5 * vcc);
        c.voltageSource (supply, g, vcc);
        c.resistor (supply, rail, 47.0);          // R14
        c.capacitor (rail, g, 220e-6); // C10
        pt.input = c.voltageSource (src, g);
        c.resistor (src, in, 5e3);
        c.resistor (in, g, 1.5e6);     // R1

        // bias references: R15/R16 + C11 (half supply), R17/R18 + C12 for the 741
        const auto ref1 = c.node(), ref2 = c.node();
        c.resistor (rail, ref1, 220e3);
        c.resistor (ref1, g, 220e3);
        c.capacitor (ref1, g, 1e-6);
        c.resistor (rail, ref2, 820e3);
        c.resistor (ref2, g, 1e6);
        c.capacitor (ref2, g, 0.22e-6);

        // IC1a: inverting, 330k / 56k
        const auto a = c.node(), m1 = c.node(), o1 = c.node();
        c.capacitor (in, a, 0.15e-6);             // C1
        c.resistor (a, m1, 56e3);                 // R2
        c.resistor (m1, o1, 330e3);               // R3
        c.opAmp (ref1, m1, o1, jrcLo - half, jrcHi - half);

        // Sallen-Key low-pass into IC1b, which gains x10 above the 10u at its foot
        const auto x = c.node(), p2 = c.node(), m2 = c.node(), o2 = c.node(), foot = c.node();
        c.resistor (o1, x, 10e3);                 // R4
        c.resistor (x, p2, 47e3);                 // R5
        c.capacitor (p2, g, 10e-9);    // C2
        c.capacitor (x, o2, 4.7e-9);              // C3
        c.resistor (o2, m2, 560e3);               // R6
        c.resistor (m2, foot, 62e3);              // R7
        c.capacitor (foot, g, 10e-6);  // C4
        c.opAmp (p2, m2, o2, jrcLo - half, jrcHi - half);

        // Sustain (10k linear) from IC1b's output down to the foot through R8
        const auto wiper = c.node(), susLow = c.node();
        pt.susOhms = 10e3;
        pt.linearSustain = true;
        pt.susTop = c.resistor (o2, wiper, 5e3);
        pt.susBottom = c.resistor (wiper, susLow, 5e3);
        c.resistor (susLow, foot, 47.0);          // R8

        // IC2 (741): inverting clipper, three 1N914s each way
        const auto d = c.node(), m3 = c.node(), o3 = c.node();
        c.capacitor (wiper, d, 4.7e-6);           // C5
        c.resistor (d, m3, 8.2e3);                // R9
        c.resistor (m3, o3, 470e3);               // R10
        c.capacitor (m3, o3, 15e-12);             // C6
        c.diodePair (m3, o3, siIs, 3.0 * siN);    // D1-D6: three in series act as one diode with 3x the voltage
        c.slowOpAmp (ref2, m3, o3, lm741Lo - half, lm741Hi - half, 1.0e6, 0.5e6);

        // Tone
        const auto hp = c.node(), blk = c.node(), lp = c.node(), toneWiper = c.node();
        c.capacitor (o3, hp, 0.1e-6);             // C8
        c.resistor (hp, g, 1.2e3);     // R12
        c.capacitor (o3, blk, 1e-6);              // C7
        c.resistor (blk, lp, 5.6e3);              // R11
        c.capacitor (lp, g, 0.1e-6);   // C9
        pt.toneOhms = 10e3;
        pt.toneA = c.resistor (hp, toneWiper, 5e3);
        pt.toneB = c.resistor (toneWiper, lp, 5e3);

        // Volume (100k log) straight off the tone wiper, R13 to ground, into the amp
        const auto out = c.node();
        pt.volOhms = 100e3;
        pt.volTop = c.resistor (toneWiper, out, 50e3);
        pt.volBottom = c.resistor (out, g, 50e3);
        c.resistor (out, g, 100e3);    // R13
        c.resistor (out, g, 1e6);      // amp input

        pt.probe = c.addProbe (out);
        pt.offset = half; // probes read against the solver's ground, half a supply above the pedal's
        c.prepare (fs);
        probes[opAmp] = { { "ref1", ref1 }, { "ref2", ref2 }, { "IC1a", o1 }, { "IC1b", o2 }, { "IC2", o3 } };
    }

    static constexpr double half = 0.5 * vcc;
    static constexpr double jrcLo = 1.2, jrcHi = vcc - 1.2;   // 4558 output swing on 9 V
    static constexpr double lm741Lo = 1.6, lm741Hi = vcc - 1.6; // 741 swing

    std::array<Circuit, numModes> circuits;
    std::array<Pots, numModes> pots;
    std::array<std::vector<std::pair<juce::String, int>>, numModes> probes;
    int active = opAmp;
};
} // namespace muff

class JHSMuffuletta final : public CircuitPedal<muff::Model>
{
public:
    JHSMuffuletta() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        // Defaults: Corgan's Siamese Dream setting as reported (sustain and volume up, tone ~11 o'clock),
        // with Volume backed off to unity.
        PedalInfo info { "jhsmuffuletta", "Muffuletta", "JHS",
                         juce::Colour (0xff232325), juce::Colour (0xfff2c400),
                         { { "Volume", 0.5f, dial }, { "Tone", 0.4f, dial }, { "Sustain", 0.85f, dial } } };
        KnobSpec m { "Mode", 0.0f, [] (float v) { return muff::modeNames()[(size_t) rotaryIndex (v, muff::numModes)]; } };
        for (auto& name : muff::modeNames())
            m.rotaryNames.push_back (name);
        info.knobs.push_back (m);
        return info;
    }
};
} // namespace pe
