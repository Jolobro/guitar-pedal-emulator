#pragma once

// Electro-Harmonix Double Muff (Nano, 2010-2020): two 1969 Muff Fuzz circuits in one box.
//
// Controls, from the EHX manual: MUFF 1 sets the overall output level in either mode; MUFF 2
// sets the output level of the first Muff in Double mode and does nothing in Single mode;
// SINGLE/DOUBLE picks one Muff or two in series. So MUFF 2 is the volume pot between the two
// circuits (it sets how hard the second Muff is driven) and MUFF 1 is the second Muff's volume.
// In Single mode the guitar goes straight into the Muff that MUFF 1 sits on.
//
// Each Muff is the transistor Muff Fuzz as General Guitar Gadgets (JD Sleep) drew it:
//   C1 0.1u -> Q1 base; R3 100k base-ground; R4 100k from Q2's emitter back to Q1's base (DC
//   feedback that sets both stages' bias); Q1 emitter grounded, R1 100k collector-rail; Q1's
//   collector straight into Q2's base; Q2 R2 10k collector-rail, R5 2k7 emitter-ground;
//   C2 0.1u off Q2's collector into a 1N914 pair to ground; Volume 100k log across the diodes.
// Both Muffs run together in one solver so the second one loads MUFF 2's wiper as the real
// pedal does (that is why the manual says the knobs interact).
//
// Runs at 2x oversampling (see the constructor).
//
// Judgment calls: the Nano is assumed to use the original values (no trace of the Nano board
// was found), 2N5088-class transistors (GGG: the originals were 2N5088), a 9 V rail.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace dmuff
{
using cs::Circuit;

constexpr double siIs = 2.52e-9, siN = 1.752; // 1N914
constexpr double vcc = 9.0;

inline cs::BjtModel n2n5088() { return { 5.9e-15, 500.0, 6.0, 1.0 }; }

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { muff1, muff2, doubleMode };

    void prepare (double fs)
    {
        build (circuits[0], pots[0], false, fs);
        build (circuits[1], pots[1], true, fs); // last: operatingPoint() reads its probes
    }

    void reset() { circuits[(size_t) active].reset(); }

    void setControls (const KnobValues& kv)
    {
        const int m = kv[doubleMode] >= 0.5f ? 1 : 0;
        const bool switched = m != active;
        active = m;
        auto& c = circuits[(size_t) active];
        const auto& pt = pots[(size_t) active];
        auto setPot = [&c] (int top, int bottom, double turn)
        {
            const auto t = cs::audioTaper (turn);
            c.setResistance (top, std::max (1.0, potOhms * (1.0 - t)));
            c.setResistance (bottom, std::max (1.0, potOhms * t));
        };
        setPot (pt.outTop, pt.outBottom, kv[muff1]);
        if (active == 1)
            setPot (pt.midTop, pt.midBottom, kv[muff2]);
        if (switched) // the other circuit starts from its operating point
            c.reset();
    }

    double process (double vin) noexcept
    {
        auto& c = circuits[(size_t) active];
        const auto& pt = pots[(size_t) active];
        c.setSource (pt.input, vin);
        c.process();
        return c.probe (pt.probe);
    }

    bool isDouble() const noexcept { return active == 1; }

    /** Bias voltages at rest (Double circuit), for tests. */
    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        std::vector<std::pair<juce::String, double>> out;
        for (auto& [name, node] : probes)
            out.push_back ({ name, circuits[1].v (node) });
        return out;
    }

private:
    static constexpr double potOhms = 100e3;

    struct Pots
    {
        int outTop = 0, outBottom = 0, midTop = 0, midBottom = 0, input = 0, probe = 0;
    };

    /** One Muff Fuzz from `drive`; returns the node across its clipping diodes (the top of its Volume pot). */
    int muff (Circuit& c, int rail, int drive, const juce::String& tag)
    {
        const auto b1 = c.node(), c1 = c.node(), c2 = c.node(), e2 = c.node(), clip = c.node();
        c.capacitor (drive, b1, 0.1e-6);      // C1
        c.resistor (b1, Circuit::gnd, 100e3); // R3
        c.resistor (e2, b1, 100e3);           // R4
        c.resistor (rail, c1, 100e3);         // R1
        c.bjt (c1, b1, Circuit::gnd, false, n2n5088());
        c.resistor (rail, c2, 10e3);          // R2
        c.resistor (e2, Circuit::gnd, 2.7e3); // R5
        c.bjt (c2, c1, e2, false, n2n5088());
        c.capacitor (c2, clip, 0.1e-6);       // C2
        c.diodePair (clip, Circuit::gnd, siIs, siN); // D1, D2
        probes.push_back ({ tag + " Q1 B", b1 });
        probes.push_back ({ tag + " Q1 C", c1 });
        probes.push_back ({ tag + " Q2 E", e2 });
        probes.push_back ({ tag + " Q2 C", c2 });
        return clip;
    }

    void build (Circuit& c, Pots& pt, bool dbl, double fs)
    {
        c = {};
        probes.clear(); // only the last-built (Double) circuit's probes are kept
        const auto rail = c.node(), src = c.node(), in = c.node();
        c.voltageSource (rail, Circuit::gnd, vcc);
        pt.input = c.voltageSource (src);
        c.resistor (src, in, 5e3); // guitar pickup's source resistance

        auto drive = in;
        if (dbl)
        {
            // first Muff, then MUFF 2 (its volume) into the second
            const auto top = muff (c, rail, in, "Muff A");
            const auto wiper = c.node();
            pt.midTop = c.resistor (top, wiper, 50e3);
            pt.midBottom = c.resistor (wiper, Circuit::gnd, 50e3);
            drive = wiper;
        }
        const auto top = muff (c, rail, drive, dbl ? "Muff B" : "Muff");

        // MUFF 1: the output volume, into the amp's 1M input
        const auto out = c.node();
        pt.outTop = c.resistor (top, out, 50e3);
        pt.outBottom = c.resistor (out, Circuit::gnd, 50e3);
        c.resistor (out, Circuit::gnd, 1e6);

        pt.probe = c.addProbe (out);
        c.prepare (fs);
    }

    std::array<Circuit, 2> circuits;
    std::array<Pots, 2> pots;
    std::vector<std::pair<juce::String, int>> probes;
    int active = 1;
};
} // namespace dmuff

class EHXDoubleMuff final : public CircuitPedal<dmuff::Model>
{
public:
    // Two full circuits in one solver: 2x oversampling (~23% of a core) instead of 4x (~39%).
    // On a loud high E at full drive 2x and 4x measure the same non-harmonic energy (-13 dB, the
    // downsampler's band-edge ringing on a near-square wave); 1x is ~1 dB worse.
    EHXDoubleMuff() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        // Defaults: Double with MUFF 2 at ~2 o'clock as in the user's photo. MUFF 1 is there at ~10
        // o'clock, but that is ~16 dB below the dry signal, so it starts at ~2 o'clock (about unity).
        PedalInfo info { "ehxdoublemuff", "Double Muff", "Electro-Harmonix",
                         juce::Colour (0xffc3c5c7), juce::Colour (0xffe23a2a),
                         {
                             { "Muff 1", 0.7f, formatPercent },
                             { "Muff 2", 0.68f, formatPercent },
                             { "Mode", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Double" : "Single"); } },
                         } };
        info.knobs[dmuff::Model::doubleMode].isSwitch = true;
        info.knobs[dmuff::Model::doubleMode].positionNames = { "Single", "", "Double" };
        return info;
    }
};
} // namespace pe
