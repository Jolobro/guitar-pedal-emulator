#pragma once

// ZVEX Fuzz Factory and Fuzz Factory 7.
//
// Circuit from two traces that agree: IvIark's tagboardeffects layout ("ZVex Fuzz Factory",
// 2010/2012) and the DIY Guitar Pedals Berserker kit schematic (shown in guitargearfinder's
// build guide). Negative ground:
//
//   - Stab: 5k rheostat in series with the +9 V supply. Everything runs from the starved rail
//     after it, which has no bypass cap, so low Stab both sags the bias and lets the stages
//     feed back through the rail (the squishy / oscillating sounds).
//   - Q1, 2N3904: common emitter, 10k collector load, 220k collector-to-base bias, fed
//     through 10u. Its collector feeds Q2 through C2 (100n).
//   - Q2/Q3: PNP germanium, direct coupled like a Fuzz Face turned around. Q2's emitter is on
//     the rail, its collector load is 470R + Gate (10k rheostat) to ground and drives Q3's base.
//     Q3's emitter goes to the rail through Comp (10k rheostat) in parallel with Drive (10k pot,
//     wiper to the rail through 10u, so Drive sets how much of the emitter resistor is
//     bypassed). 47k from Q3's emitter back to Q2's base biases Q2.
//   - Q3's collector load is 5k1 + Volume (5k pot to ground); the output is Volume's wiper via
//     10u with 220k to ground.
//
// Pot directions follow ZVEX's manual (the DIY layouts disagree): Stab fully right = full
// 9 V; Gate right squelches (less resistance); Comp fully right shorts Q3's emitter to the
// rail, which is why Drive "becomes meaningless" there.
//
// Fuzz Factory 7 additions (manual only, no schematic found):
//   - Subs: 9-position rotary that changes the coupling cap between the first and second
//     stages; the middle is the original Fuzz Factory (100n). The other values are guesses:
//     2.2u, 1u, 470n, 220n (fatter, left) and 47n, 22n, 10n, 4.7n (thinner, right).
//   - Tone: passive guitar-style tone control on its own stomp switch. Modelled as a 25k linear
//     rheostat + 100n to ground at the top of the Volume pot, after the 5k1 (placement and values
//     guessed; at Q3's collector it hardly worked, since a saturated Q3 drives the cap directly).

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace zv
{
using cs::Circuit;

/** Germanium PNP for the Fuzz Factory's matched pair (NKT275 in the FF, GT308 in the FF7). */
inline cs::BjtModel germanium (double hfe) { return { 2.0e-7, hfe, 2.0, 1.15 }; }

inline constexpr double junctionBE = 1e-9, junctionBC = 20e-12;

/** Capacitor values of the FF7's Subs switch, left (fat) to right (thin). Position 4 is stock. */
inline constexpr std::array<double, 9> subsCaps { 2.2e-6, 1e-6, 470e-9, 220e-9, 100e-9, 47e-9, 22e-9, 10e-9, 4.7e-9 };

template <bool isSeven>
class FuzzFactoryModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, gate, comp, drive, stab, tone, subs, toneOn };

    void prepare (double fs) { build (fs); }
    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        auto pot = [] (double r) { return std::max (1.0, r); };
        c.setResistance (stabR, pot (5e3 * (1.0 - (double) k[stab])));
        c.setResistance (gateR, pot (10e3 * (1.0 - (double) k[gate])));
        c.setResistance (compR, pot (10e3 * (1.0 - (double) k[comp])));
        const auto d = std::clamp ((double) k[drive], 0.0, 1.0);
        c.setResistance (driveTop, pot (10e3 * (1.0 - d)));
        c.setResistance (driveBottom, pot (10e3 * d));
        const auto a = cs::audioTaper (k[volume]);
        c.setResistance (volTop, pot (5e3 * (1.0 - a)));
        c.setResistance (volBottom, pot (5e3 * a));

        bool rebias = false;
        if constexpr (isSeven)
        {
            const auto on = k[toneOn] >= 0.5f;
            c.setResistance (toneR, on ? pot (25e3 * (double) k[tone]) : 1e12); // footswitch off: disconnected
            const auto pos = rotaryIndex (k[subs], (int) subsCaps.size());
            if (pos != subsPos)
            {
                subsPos = pos;
                c.setCapacitance (couplingCap, subsCaps[(size_t) pos]);
                rebias = true;
            }
        }
        if (rebias) // a new coupling cap: settle to the operating point, like a switch flicked with the power on
            c.reset();
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    /** Bias voltages at rest. */
    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "rail", c.v (rail) }, { "Q1 collector", c.v (c1) }, { "Q2 base", c.v (b2) },
                 { "Q2 collector", c.v (c2) }, { "Q3 emitter", c.v (e3) }, { "Q3 collector", c.v (c3) } };
    }

    /** For tests: the solver, with its Newton statistics. */
    const cs::Circuit& circuit() const noexcept { return c; }

private:
    void build (double fs)
    {
        c = {};
        const auto vcc = c.node(), src = c.node(), in = c.node(), b1 = c.node();
        rail = c.node(); c1 = c.node(); b2 = c.node(); c2 = c.node(); e3 = c.node(); c3 = c.node();
        const auto gateNode = c.node(), driveWiper = c.node(), volIn = c.node(), wiper = c.node(), out = c.node();
        c.voltageSource (vcc, Circuit::gnd, 9.0);
        stabR = c.resistor (vcc, rail, 1.0);
        input = c.voltageSource (src);
        c.resistor (src, in, 5e3);           // guitar pickup's source resistance
        c.resistor (in, Circuit::gnd, 1e6);
        c.capacitor (in, b1, 10e-6);
        // Q1: silicon common-emitter stage
        c.bjt (c1, b1, Circuit::gnd, false, cs::models::n2n3904());
        c.capacitor (b1, Circuit::gnd, 20e-12); // junction capacitances
        c.capacitor (b1, c1, 4e-12);
        c.resistor (rail, c1, 10e3);
        c.resistor (c1, b1, 220e3);
        couplingCap = c.capacitor (c1, b2, subsCaps[4]);
        // Q2/Q3: germanium PNP pair
        c.bjt (c2, b2, rail, true, germanium (85.0));
        c.resistor (c2, gateNode, 470.0);
        gateR = c.resistor (gateNode, Circuit::gnd, 10e3);
        c.resistor (b2, e3, 47e3);
        c.bjt (c3, c2, e3, true, germanium (120.0));
        // Germanium transistors are slow (f_T around 1-2 MHz): their junction capacitances keep
        // the pair from snapping between states inside one sample.
        c.capacitor (b2, rail, junctionBE);
        c.capacitor (b2, c2, junctionBC);
        c.capacitor (c2, e3, junctionBE);
        c.capacitor (c2, c3, junctionBC);
        compR = c.resistor (e3, rail, 10e3);
        driveTop = c.resistor (e3, driveWiper, 5e3);
        driveBottom = c.resistor (driveWiper, rail, 5e3);
        c.capacitor (driveWiper, rail, 10e-6);
        // output: 5k1 + Volume as Q3's collector load
        c.resistor (c3, volIn, 5.1e3);
        volTop = c.resistor (volIn, wiper, 2.5e3);
        volBottom = c.resistor (wiper, Circuit::gnd, 2.5e3);
        c.capacitor (wiper, out, 10e-6);
        c.resistor (out, Circuit::gnd, 220e3);
        if constexpr (isSeven)
        {
            const auto t = c.node();
            toneR = c.resistor (volIn, t, 1e12);
            c.capacitor (t, Circuit::gnd, 100e-9);
        }
        outProbe = c.addProbe (out);
        c.prepare (fs);
    }

    Circuit c;
    int rail = 0, c1 = 0, b2 = 0, c2 = 0, e3 = 0, c3 = 0;
    int input = 0, outProbe = 0, stabR = 0, gateR = 0, compR = 0, driveTop = 0, driveBottom = 0;
    int volTop = 0, volBottom = 0, toneR = 0, couplingCap = 0, subsPos = 4;
};
} // namespace zv

namespace zvexdetail
{
inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }

inline std::vector<KnobSpec> fuzzFactoryKnobs()
{
    // Defaults: ZVEX's "smooth fuzz" example (Vol 10:00, Gate 7:00, Comp 3:00, Drive 5:00, Stab 5:00).
    return { { "Vol", 0.3f, dial }, { "Gate", 0.0f, dial }, { "Comp", 0.8f, dial },
             { "Drive", 1.0f, dial }, { "Stab", 1.0f, dial } };
}
} // namespace zvexdetail

class ZvexFuzzFactory final : public CircuitPedal<zv::FuzzFactoryModel<false>>
{
public:
    ZvexFuzzFactory() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return { "zvexfuzzfactory", "Fuzz Factory", "ZVEX",
                 juce::Colour (0xffc4c9d0), juce::Colour (0xff141414), zvexdetail::fuzzFactoryKnobs() };
    }
};

class ZvexFuzzFactory7 final : public CircuitPedal<zv::FuzzFactoryModel<true>>
{
public:
    ZvexFuzzFactory7() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        PedalInfo info { "zvexfuzzfactory7", "Fuzz Factory 7", "ZVEX",
                         juce::Colour (0xfff2741f), juce::Colour (0xfffbf3e6), zvexdetail::fuzzFactoryKnobs() };
        info.knobs.push_back ({ "Tone", 0.5f, zvexdetail::dial });
        KnobSpec subs { "Subs", rotaryValue (4, 9), [] (float v) { return juce::String (rotaryIndex (v, 9) + 1); } };
        subs.rotaryNames = { "1", "2", "3", "4", "5", "6", "7", "8", "9" };
        info.knobs.push_back (subs);
        KnobSpec on { "Tone On", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); }, true };
        on.isFootswitch = true;
        info.knobs.push_back (on);
        return info;
    }
};
} // namespace pe
