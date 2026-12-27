#pragma once

// DOD Overdrive Preamp 250: component-level simulation of two versions, on a switch.
//
//   Yellow (from 1979 on). General Guitar Gadgets' "DOD 250 OverDrive" schematic (2012):
//     C2 10n, R5 10k, R4 470k bias -> 741, non-inverting: R8 1M || C5 25p over C4 47n + R6 4k7 + GAIN 500k ->
//     C6 4u7, R9 10k -> D1/D2 (1N4148) || C7 1n || LEVEL 100k.
//   Gray ('77). The same site's "Gray Version": R6 is 47k (so the gain starts higher but stops at x22 instead of
//     x214), C3 2n2 across the input, C6 22u, C7 2n2 and no C5. Darker, softer, less of it.
//
// It is the MXR Distortion +'s circuit with silicon diodes instead of germanium: louder and harder-edged. As there,
// turning Gain up also moves the bass corner up (720 Hz at full on the yellow one, 72 Hz on the gray one).
//
// Judgment calls: another drawing of the gray one (drdFX, 2016) has 4k7 and 120p where GGG has 47k and nothing;
// GGG says it checked a real one, so that's used. The 741's swing on 9 V (+/-3.2 V, as in the MXR). GAIN's reverse-log
// taper is on both schematics and in Analog Man's notes. 5k source; 47n into 1M as the next input.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace dod250
{
using cs::Circuit;

enum Knob { gain, level, version, numKnobs };
enum Version { yellow, gray, numVersions };

inline int versionOf (float value) noexcept { return value >= 0.5f ? yellow : gray; } // up = yellow

/** The whole pedal, one version. Node 0 is the bias reference (half the supply). */
struct Preamp
{
    Circuit c;
    double r6 = 4.7e3;
    int input = 0, gainPot = 0, volTop = 0, volBottom = 0, outProbe = 0, clipProbe = 0;

    void prepare (double fs, int which)
    {
        const bool isGray = which == gray;
        r6 = isGray ? 47e3 : 4.7e3;
        c = {};
        c.setDcLeak (1e-12);
        const auto src = c.node(), in = c.node(), a = c.node(), plus = c.node(), minus = c.node(), leg = c.node(), o = c.node();
        input = c.voltageSource (src);
        c.resistor (src, in, 5e3);
        c.resistor (in, Circuit::gnd, 1.5e6);     // R1
        if (isGray)
            c.capacitor (in, Circuit::gnd, 2.2e-9); // C3
        c.capacitor (in, a, 10e-9);               // C2
        c.resistor (a, plus, 10e3);               // R5
        c.resistor (plus, Circuit::gnd, 470e3);   // R4
        c.slowOpAmp (plus, minus, o, -3.2, 3.2, 1.0e6, 0.5e6); // 741
        c.resistor (minus, o, 1e6);               // R8
        if (! isGray)
            c.capacitor (minus, o, 25e-12);       // C5
        c.capacitor (minus, leg, 47e-9);          // C4
        gainPot = c.resistor (leg, Circuit::gnd, 100e3); // R6 + GAIN

        const auto cc = c.node(), clip = c.node(), out = c.node();
        c.capacitor (o, cc, isGray ? 22e-6 : 4.7e-6); // C6
        c.resistor (cc, clip, 10e3);              // R9
        c.diodePair (clip, Circuit::gnd, 2.52e-9, 1.752); // D1, D2
        c.capacitor (clip, Circuit::gnd, isGray ? 2.2e-9 : 1e-9); // C7
        volTop = c.resistor (clip, out, 50e3);
        volBottom = c.resistor (out, Circuit::gnd, 50e3);
        const auto next = c.node(); // the input of whatever comes after: it keeps C6's slow settling (DC) out of it
        c.capacitor (out, next, 47e-9);
        c.resistor (next, Circuit::gnd, 1e6);
        outProbe = c.addProbe (next);
        clipProbe = c.addProbe (clip);
        c.prepare (fs);
    }

    void setControls (const KnobValues& k)
    {
        c.setResistance (gainPot, r6 + 500e3 * cs::audioTaper (1.0 - (double) k[gain]));
        const auto v = cs::audioTaper (k[level]);
        c.setResistance (volTop, std::max (1.0, 100e3 * (1.0 - v)));
        c.setResistance (volBottom, std::max (1.0, 100e3 * v));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double fs)
    {
        for (int v = 0; v < numVersions; ++v)
            versions[(size_t) v].prepare (fs, v);
    }

    void reset() { current().c.reset(); }

    void setControls (const KnobValues& k)
    {
        const auto v = versionOf (k[version]);
        const bool switched = v != active;
        active = v;
        current().setControls (k);
        if (switched) // the other circuit starts from its operating point
            reset();
    }

    double process (double vin) noexcept { return current().process (vin); }

    /** For tests: the diodes' voltage, and a version's solver. */
    double clipNode() const noexcept { return versions[(size_t) active].c.probe (versions[(size_t) active].clipProbe); }
    const Circuit& circuit (int v) const noexcept { return versions[(size_t) v].c; }

private:
    Preamp& current() noexcept { return versions[(size_t) active]; }
    std::array<Preamp, numVersions> versions;
    int active = yellow;
};
} // namespace dod250

class DOD250 final : public CircuitPedal<dod250::Model>
{
public:
    DOD250() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec v { "Version", 1.0f, [] (float x) { return dod250::versionOf (x) == dod250::yellow ? juce::String ("Yellow") : juce::String ("Gray"); }, true };
        v.positionNames = { "GRAY", "", "YELLOW" };
        return withHelp ({ "dod250", "Overdrive Preamp 250", "DOD", juce::Colour (0xffe3c524), juce::Colour (0xff17160f),
                           { { "Gain", 0.6f, dial }, { "Level", 0.65f, dial }, v } },
                         { "How hard it drives the two clipping diodes. Turning it up also tightens the bass",
                           "How loud the pedal is",
                           "Up: the yellow pedal, brighter with far more gain. Down: the gray one from 1977, darker and softer" });
    }
};
} // namespace pe
