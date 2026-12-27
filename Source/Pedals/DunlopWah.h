#pragma once

// Dunlop Cry Baby, plus six other classic wahs behind one treadle: each circuit is a separate
// component-level simulation. An original multi-wah (in the spirit of JHS's nine-way pedals), not a real product.
//
// Six share the Vox topology (Plunkett / Kushner, 1966). Q1 amplifies; the pot sends part of its
// output through follower Q2 into Cf, which feeds back to the inductor. The more is sent, the bigger
// Cf looks to the inductor (Miller effect), so the resonance falls: heel = wiper at the top.
//
//   Cry Baby     Dunlop GCB-95 with the input buffer (ElectroSmash's schematic and bias voltages)
//   Clyde McCoy  1967 Vox: BC109s, 100k across the inductor (Fuzz Central; some units had 33k)
//   V846         the Clyde's circuit (Vox says they share it) with the standard 33k
//   V847         General Guitar Gadgets' Vox 847 drawing: MPSA18s, 510R emitter
//   Boomerang    Maestro BG-2, the factory schematic printed inside the pedal (diyguitarist.net): 25k pot,
//                120R emitter, 47n input. The "Shaft" wah. Its volume-pedal mode isn't modelled
//   Colorsound   the inductorless one: a twin-T in the feedback of one transistor (traced from the corrected
//                effectslayouts.blogspot.com board). The 33k in series with the pot is 470R here, the
//                usual builders' fix (madbean forum): sources disagree about the original. The board says
//                a linear pot, which crams the sweep into the toe; an audio taper here spreads it out
//   Bass         the GCB-95 with 68n for Cf, the commonly quoted 105Q value; the rest of the 105Q is unknown
//
// Judgment calls: pot tapers and how far each treadle turns its pot (set so the GCB-95 sweeps the 450 Hz
// to 1.6 kHz ElectroSmash gives); winding resistances (30R vintage, 50R modern); transistor gains.
// Not modelled: inductor saturation, the volume the wahs steal when bypassed.
// The Q and Volume knobs are additions (Dunlop's 535Q has both). Q scales the resistor across the inductor;
// noon = stock. On the Colorsound it's the 33k under the 15n cap, which sets the resonance there.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace wah
{
using cs::Circuit;

enum Type { cryBaby, clyde, v846, v847, boomerang, colorsound, bass, numTypes };

inline const std::array<juce::String, numTypes>& typeNames()
{
    static const std::array<juce::String, numTypes> names { "Cry Baby", "Clyde McCoy", "V846", "V847", "Boomerang", "Colorsound", "Bass" };
    return names;
}

struct Values
{
    bool buffer;
    double cIn, rBase, rC, rE;       // input cap, the resistor from the inductor to Q1's base, collector, emitter
    double rBias, rBiasGnd;          // Q1's bias from its collector, and to ground (0 = none)
    double rq, dcr, cBypass, cf;     // across the inductor, winding, bypass, the sweep cap
    double cOut, pot, cWiper;        // coupling to the pot, the pot, wiper to Q2
    double rBias2; bool bias2FromSupply;
    double rE2, hfe;
};

constexpr double k = 1e3, u = 1e-6, n = 1e-9;

inline const Values& valuesFor (int type)
{
    // clang-format off
    static const std::array<Values, numTypes> all { {
        // buf   Cin   Rbase  Rc    Re   Rbias   Rgnd   Rq     DCR Cbyp   Cf    Cout    pot    Cwiper  Rb2    B+     Re2    hFE
        { true,  10*n, 1.5*k, 22*k, 390, 470*k,  82*k,  33*k,  50, 4.7*u, 10*n, 0.22*u, 100*k, 0.22*u, 470*k, false, 10*k,  1000 },
        { false, 10*n, 1.5*k, 22*k, 470, 470*k,  100*k, 100*k, 30, 4*u,   10*n, 0.22*u, 100*k, 0.22*u, 470*k, false, 10*k,  290 },
        { false, 10*n, 1.5*k, 22*k, 470, 470*k,  100*k, 33*k,  30, 4.7*u, 10*n, 0.22*u, 100*k, 0.22*u, 470*k, false, 10*k,  290 },
        { false, 10*n, 1.5*k, 22*k, 510, 470*k,  100*k, 33*k,  50, 4.7*u, 10*n, 0.22*u, 100*k, 0.22*u, 470*k, false, 10*k,  1000 },
        { false, 47*n, 1*k,   10*k, 120, 1.5e6,  0,     47*k,  30, 6*u,   10*n, 1*u,    25*k,  1*u,    820*k, true,  8.2*k, 375 },
        {},      // the Colorsound is built by buildTwinT()
        { true,  10*n, 1.5*k, 22*k, 390, 470*k,  82*k,  33*k,  50, 4.7*u, 68*n, 0.22*u, 100*k, 0.22*u, 470*k, false, 10*k,  1000 },
    } };
    // clang-format on
    return all[(size_t) type];
}

/** Treadle (0 = heel, 1 = toe) to the share of the pot below the wiper: a semi-log taper, and the
    treadle stops short of the pot's end at the toe. The Clyde's ICAR pot is slower at both ends. */
inline double wiperFor (int type, double treadle) noexcept
{
    auto t = std::clamp (treadle, 0.0, 1.0);
    if (type == clyde)
        t = 0.5 * t + 0.5 * t * t * (3.0 - 2.0 * t);
    return (std::pow (10.0, 1.0 - 0.9 * t) - 1.0) / 9.0;
}

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { treadle, type, q, volume };

    void prepare (double fs)
    {
        for (int t = 0; t < numTypes; ++t)
            t == colorsound ? buildTwinT (wahs[(size_t) t], fs) : buildVox (wahs[(size_t) t], t, fs);
    }

    void reset() { wahs[(size_t) active].c.reset(); }

    void setControls (const KnobValues& kv)
    {
        const auto t = rotaryIndex (kv[type], numTypes);
        const bool switched = t != active;
        active = t;
        auto& w = wahs[(size_t) active];
        const auto qScale = std::pow (3.0, 2.0 * std::clamp ((double) kv[q], 0.0, 1.0) - 1.0);
        if (active == colorsound)
        {
            // the pot to ground: less resistance = higher, so the toe is at the short end
            const auto up = 1.0 - std::clamp ((double) kv[treadle], 0.0, 1.0);
            w.c.setResistance (w.potBottom, 470.0 + 100e3 * (std::pow (100.0, up) - 1.0) / 99.0);
            w.c.setResistance (w.rq, 33e3 / (qScale > 1.0 ? std::pow (qScale, 0.08) : qScale)); // much lower and it howls
        }
        else
        {
            const auto& x = valuesFor (active);
            const auto share = wiperFor (active, kv[treadle]);
            w.c.setResistance (w.potTop, std::max (1.0, x.pot * (1.0 - share)));
            w.c.setResistance (w.potBottom, std::max (1.0, x.pot * share));
            w.c.setResistance (w.rq, x.rq * qScale);
        }
        gain = 4.0 * kv[volume] * kv[volume]; // noon = as the circuit comes, full up = +12 dB
        if (switched)
            w.c.reset(); // the new circuit starts from its operating point
    }

    double process (double vin) noexcept
    {
        auto& w = wahs[(size_t) active];
        w.c.setSource (w.input, vin);
        w.c.process();
        return gain * w.c.probe (w.outProbe);
    }

    /** For tests. */
    const Circuit& circuit() const noexcept { return wahs[(size_t) active].c; }
    /** For tests: DC volts at Q1's collector and Q2's base. */
    double collectorVolts (int t) const { return wahs[(size_t) t].c.v (wahs[(size_t) t].collector); }
    double followerBaseVolts (int t) const { return wahs[(size_t) t].c.v (wahs[(size_t) t].base2); }
    long long solverFailures (int t) const { return wahs[(size_t) t].c.statFailures; }

private:
    struct Wah
    {
        Circuit c;
        int input = 0, potTop = 0, potBottom = 0, rq = 0, outProbe = 0, collector = 0, base2 = 0;
    };

    static void buildVox (Wah& w, int type, double fs)
    {
        w = {};
        auto& c = w.c;
        const auto& x = valuesFor (type);
        const cs::BjtModel bjt { 2.0e-14, x.hfe, 4.0, 1.0 };
        const auto supply = c.node(), src = c.node();
        c.voltageSource (supply, Circuit::gnd, 9.0);
        w.input = c.voltageSource (src);
        auto in = c.node();
        c.resistor (src, in, 5e3); // the pickup's source resistance
        if (x.buffer)
        {
            const auto b = c.node(), col = c.node(), e = c.node();
            c.capacitor (in, b, 10e-9);
            c.resistor (b, Circuit::gnd, 2.2e6);
            c.resistor (b, col, 1.8e6);
            c.capacitor (b, Circuit::gnd, 22e-12);
            c.resistor (supply, col, 1e3);
            c.bjtActive (col, b, e, false, cs::models::mpsa13());
            c.resistor (e, Circuit::gnd, 10e3);
            in = e;
        }
        const auto a = c.node(), b1 = c.node(), c1 = c.node(), e1 = c.node();
        const auto tank = c.node(), top = c.node(), winding = c.node();
        c.resistor (in, a, 68e3);
        c.capacitor (a, b1, x.cIn);
        c.resistor (b1, tank, x.rBase);
        c.bjt (c1, b1, e1, false, bjt);
        c.resistor (supply, c1, x.rC);
        c.resistor (e1, Circuit::gnd, x.rE);
        c.resistor (c1, top, x.rBias);
        if (x.rBiasGnd > 0.0)
            c.resistor (top, Circuit::gnd, x.rBiasGnd);
        c.capacitor (top, Circuit::gnd, x.cBypass);
        c.resistor (top, winding, x.dcr);
        c.inductor (winding, tank, 0.5);
        w.rq = c.resistor (top, tank, x.rq);

        const auto out = c.node(), wiper = c.node(), b2 = c.node(), e2 = c.node();
        c.capacitor (c1, out, x.cOut);
        w.potTop = c.resistor (out, wiper, 0.5 * x.pot);
        w.potBottom = c.resistor (wiper, Circuit::gnd, 0.5 * x.pot);
        c.capacitor (wiper, b2, x.cWiper);
        c.resistor (x.bias2FromSupply ? supply : c1, b2, x.rBias2);
        c.bjtActive (supply, b2, e2, false, bjt);
        c.resistor (e2, Circuit::gnd, x.rE2);
        c.capacitor (e2, tank, x.cf);
        c.resistor (out, Circuit::gnd, 1e6); // the amp
        w.collector = c1;
        w.base2 = b2;
        w.outProbe = c.addProbe (out);
        c.setDcLeak (1e-12); // no thump when a circuit is switched in
        c.prepare (fs);
    }

    static void buildTwinT (Wah& w, double fs)
    {
        w = {};
        auto& c = w.c;
        const auto supply = c.node(), src = c.node(), in = c.node(), a = c.node(), b = c.node(), col = c.node();
        c.voltageSource (supply, Circuit::gnd, 9.0);
        w.input = c.voltageSource (src);
        c.resistor (src, in, 5e3);
        c.resistor (in, Circuit::gnd, 1e6);
        c.capacitor (in, a, 100e-9);
        c.resistor (a, b, 330e3);
        c.bjt (col, b, Circuit::gnd, false, { 5.9e-15, 500.0, 2.0, 1.0 }); // 2N5088
        c.resistor (supply, col, 10e3);
        c.resistor (col, b, 5.7e6);
        const auto fb = c.node(), rMid = c.node(), rFoot = c.node(), cMid = c.node();
        c.capacitor (col, fb, 100e-9);
        c.resistor (fb, rMid, 180e3); // one T: 180k, 180k, 15n
        c.resistor (rMid, b, 180e3);
        c.capacitor (rMid, rFoot, 15e-9);
        w.rq = c.resistor (rFoot, Circuit::gnd, 33e3);
        c.capacitor (fb, cMid, 6.8e-9); // the other: 6n8, 2n2 and the pot
        c.capacitor (cMid, b, 2.2e-9);
        w.potBottom = c.resistor (cMid, Circuit::gnd, 50e3);
        const auto o = c.node(), out = c.node();
        c.capacitor (col, o, 100e-9);
        c.capacitor (o, Circuit::gnd, 2.2e-9);
        c.resistor (o, out, 100e3);
        c.resistor (out, Circuit::gnd, 47e3);
        c.resistor (out, Circuit::gnd, 1e6); // the amp
        w.collector = col;
        w.base2 = b;
        w.outProbe = c.addProbe (out);
        c.setDcLeak (1e-12); // no thump when a circuit is switched in
        c.prepare (fs);
    }

    std::array<Wah, numTypes> wahs;
    int active = cryBaby;
    double gain = 1.0;
};
} // namespace wah

class DunlopWah final : public CircuitPedal<wah::Model>
{
public:
    DunlopWah() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        PedalInfo info { "dunlopcrybaby", "Cry Baby", "Dunlop", juce::Colour (0xff1a1a1c), juce::Colour (0xfff2f2f2), {} };
        info.knobs.push_back ({ "Treadle", 0.5f, [] (float v) { return v < 0.005f ? juce::String ("Heel") : v > 0.995f ? juce::String ("Toe") : formatPercent (v); } });
        KnobSpec c { "Circuit", 0.0f, [] (float v) { return wah::typeNames()[(size_t) rotaryIndex (v, wah::numTypes)]; } };
        for (auto& name : wah::typeNames())
            c.rotaryNames.push_back (name);
        info.knobs.push_back (c);
        info.knobs.push_back ({ "Q", 0.5f, [] (float v) { return std::abs (v - 0.5f) < 0.005f ? juce::String ("Stock") : juce::String (v * 10.0f, 1); } });
        info.knobs.push_back ({ "Volume", 0.5f, [] (float v) { return v < 0.001f ? juce::String ("Off") : juce::String (40.0 * std::log10 (2.0 * v), 1) + " dB"; } });
        return withHelp (info, { "the wah itself. Drag up for toe down, or automate it in Logic",
                                 "which classic wah's circuit you hear",
                                 "how sharp and vocal the peak is. Noon is the stock circuit",
                                 "output level. Noon is the stock circuit" });
    }
};
} // namespace pe
