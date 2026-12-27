#pragma once

// SIB! Varidrive: Rick Hamel's all-tube overdrive (one mains-powered 12AX7), the box Dean DeLeo of Stone
// Temple Pilots used in front of an amp: "it's like having an extra amp" (Guitar Player).
//
// Known, from product listings, owners' reviews and photos (no schematic was found):
//   - one 12AX7 at a proper high plate voltage, class A, and nothing solid-state in the signal path
//   - DRIVE, passive BASS / MIDDLE / TREBLE, VOLUME; the EQ comes after the distortion
//   - the black version's GAIN toggle has a full and a half range (the blue original has no toggle)
//   - plenty of gain: from clean boost to saturated; can get bright and metallic, lows a bit loose
//
// Judgment calls: every part value. The circuit is the textbook one that those facts leave room for: two
// common-cathode stages with DRIVE between them, then a Fender-style stack straight off the second plate and
// VOLUME last. 250 V supply. "Half" is a series resistor that halves what reaches DRIVE.
// A real one can put out tens of volts; outputTrim brings that down to pedalboard level.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace varidrive
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { drive, gain, volume, bass, middle, treble };

    static constexpr double supply = 250.0;
    static constexpr double outputTrim = 0.29;

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12);
        const auto b = c.node();
        c.voltageSource (b, Circuit::gnd, supply);

        // first half of the tube
        const auto in = c.node(), g1 = c.node(), k1 = c.node(), p1 = c.node();
        input = c.voltageSource (in);
        c.resistor (in, g1, 68e3);
        c.triode (p1, g1, k1, {});
        c.capacitor (g1, p1, 1.7e-12);
        c.resistor (b, p1, 100e3);
        c.resistor (k1, Circuit::gnd, 1.5e3);
        c.capacitor (k1, Circuit::gnd, 22e-6);

        // GAIN toggle and DRIVE, 250k audio
        const auto cp = c.node(), top = c.node(), wiper = c.node(), g2 = c.node();
        c.capacitor (p1, cp, 22e-9);
        half = c.resistor (cp, top, 1.0);
        driveTop = c.resistor (top, wiper, drivePot / 2.0);
        driveBottom = c.resistor (wiper, Circuit::gnd, drivePot / 2.0);
        c.resistor (wiper, g2, 47e3);

        // second half
        const auto k2 = c.node(), p2 = c.node();
        c.triode (p2, g2, k2, {});
        c.capacitor (g2, p2, 1.7e-12);
        c.resistor (b, p2, 100e3);
        c.resistor (k2, Circuit::gnd, 1.5e3);
        c.capacitor (k2, Circuit::gnd, 22e-6);

        // the stack: 250k treble, 250k audio bass, 25k middle, 100k slope
        const auto t = c.node(), out = c.node(), n1 = c.node(), n2 = c.node(), slope = c.node();
        c.capacitor (p2, t, 250e-12);
        trebleTop = c.resistor (t, out, treblePot / 2.0);
        trebleBottom = c.resistor (out, n1, treblePot / 2.0);
        c.resistor (p2, slope, 100e3);
        c.capacitor (slope, n1, 100e-9);
        c.capacitor (slope, n2, 22e-9);
        bassPot = c.resistor (n1, n2, 125e3);
        middlePot = c.resistor (n2, Circuit::gnd, 12.5e3);
        c.resistor (out, Circuit::gnd, 1e6); // VOLUME, 1M audio

        outProbe = c.addProbe (out);
        plate1 = p1; plate2 = p2; cathode1 = k1;
        c.prepare (fs);
    }

    void reset()
    {
        c.setSource (input, 0.0);
        c.reset();
    }

    void setControls (const KnobValues& k)
    {
        c.setResistance (half, k[gain] >= 0.5f ? 1.0 : drivePot);
        const auto d = cs::audioTaper (k[drive]);
        c.setResistance (driveTop, std::max (10.0, drivePot * (1.0 - d)));
        c.setResistance (driveBottom, std::max (0.1, drivePot * d));
        c.setResistance (trebleTop, 10.0 + treblePot * (1.0 - k[treble]));
        c.setResistance (trebleBottom, 10.0 + treblePot * (double) k[treble]);
        c.setResistance (bassPot, 10.0 + 250e3 * cs::audioTaper (k[bass]));
        c.setResistance (middlePot, 10.0 + 25e3 * (double) k[middle]);
        level = outputTrim * cs::audioTaper (k[volume]);
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return level * c.probe (outProbe);
    }

    /** For tests: resting voltages and the solver. */
    double plate1Volts() const noexcept { return c.v (plate1); }
    double plate2Volts() const noexcept { return c.v (plate2); }
    double cathodeVolts() const noexcept { return c.v (cathode1); }
    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double drivePot = 250e3, treblePot = 250e3;
    Circuit c;
    int input = 0, half = 0, driveTop = 0, driveBottom = 0, trebleTop = 0, trebleBottom = 0, bassPot = 0, middlePot = 0,
        outProbe = 0, plate1 = 0, plate2 = 0, cathode1 = 0;
    double level = 0.0;
};
} // namespace varidrive

class SIBVaridrive final : public CircuitPedal<varidrive::Model>
{
public:
    SIBVaridrive() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec gain { "Gain", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Full" : "Half"); } };
        gain.isSwitch = true;
        gain.positionNames = { "HALF", "", "FULL" };
        return withHelp ({ "sibvaridrive", "Varidrive", "SIB!",
                           juce::Colour (0xff111216), juce::Colour (0xfff4f4f4),
                           { { "Drive", 0.5f, dial }, gain, { "Volume", 0.5f, dial },
                             { "Bass", 0.5f, dial }, { "Middle", 0.6f, dial }, { "Treble", 0.5f, dial } } },
                         { "How hard the first half of the tube drives the second: clean boost to saturated",
                           "Full: the whole gain range. Half: half the signal into Drive, for cleaner and edgier sounds",
                           "Output level. It has a lot in hand, to push the next pedal or amp",
                           "Low end, after the distortion",
                           "Mids, after the distortion: turn up to fill in the scoop",
                           "Top end, after the distortion: turn down if it gets too bright" });
    }
};
} // namespace pe
