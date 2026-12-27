#pragma once

// EBS ValveDrive DI: a two-stage 12AX7 bass preamp, simulated at component level where the facts allow.
//
// From EBS's own manual (block diagram, specifications and filter graphs):
//   - input -> tube stage (with the -10 dB pad) -> GAIN -> tube stage (VINTAGE) -> passive filters -> VOLUME
//     -> output amplifier. Input 1M, output 100 ohms.
//   - GAIN: minus infinity / +6 dB at the centre / +26 dB. 20 dB for half a turn is an audio-taper pot.
//   - The filters are a Fender-style stack: BASS and TREBLE at 0 with MIDDLE full up is flat. The part
//     values below were fitted to all ten curves in the manual (0.38 dB rms), with the source at 38k, which
//     is just what a 12AX7 plate with a 100k load gives. They are equivalents, not the printed parts.
//
// From a repairer's notes on the original 12 V AC version: ~300 V on the plates, VINTAGE is close to a
// Fender Bassman preamp, and MODERN adds diode clipping. From reviews: VINTAGE breaks up earlier, fills in
// the mids, loses the deepest bass and compresses; MODERN stays cleaner and keeps its attack.
//
// The gain figures are taken with VOLUME (linear here) at noon, where all the manual's sample settings have it.
// That puts a clipping second tube at full VOLUME right at the output amplifier's own limits.
//
// Judgment calls (no readable schematic was found): every part of the tube stages, and how VINTAGE does it:
//   MODERN   a divider (0.41) and three silicon diodes in series each way ahead of the second grid, cathode fully bypassed
//   VINTAGE  the grid is driven directly (it draws current on peaks, which shifts its bias: the compression),
//            a small cathode bypass (less deep bass), 12k under the MIDDLE control (less scoop),
//            and 4 dB less output so the modes stay comparable in level

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace valvedrive
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, treble, middle, bass, gain, vintage, pad };

    static constexpr double supply = 300.0;
    static constexpr double outputGain = 0.159; // the attenuation into the 9 V output amplifier: sets +26 dB at full Gain
    static constexpr double vintageTrim = 0.6;  // so that Vintage drives the tube harder without a huge jump in level
    static constexpr double outputSwing = 4.0;  // volts either way

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12);
        const auto b = c.node();
        c.voltageSource (b, Circuit::gnd, supply);

        // first stage
        const auto in = c.node(), g1 = c.node(), k1 = c.node(), p1 = c.node();
        input = c.voltageSource (in);
        c.resistor (in, g1, 68e3);
        c.triode (p1, g1, k1, {});
        c.capacitor (g1, p1, 1.7e-12);
        c.resistor (b, p1, 100e3);
        c.resistor (k1, Circuit::gnd, 1.5e3);
        c.capacitor (k1, Circuit::gnd, 22e-6);

        // GAIN, 250k audio
        const auto top = c.node(), wiper = c.node(), cg = c.node(), g2 = c.node();
        c.capacitor (p1, top, 47e-9);
        gainTop = c.resistor (top, wiper, 125e3);
        gainBottom = c.resistor (wiper, Circuit::gnd, 125e3);
        c.capacitor (wiper, cg, 47e-9);
        c.resistor (cg, g2, 47e3);
        divider = c.resistor (g2, Circuit::gnd, 33e3);
        const auto d = c.node();
        diodes = c.resistor (g2, d, 1.0);
        c.diodePair (d, Circuit::gnd, 2.5e-9, 3.0 * 1.75); // three 1N4148s in series each way

        // second stage
        const auto k2 = c.node(), p2 = c.node(), kc = c.node();
        c.triode (p2, g2, k2, {});
        c.capacitor (g2, p2, 1.7e-12);
        c.resistor (b, p2, 100e3);
        c.resistor (k2, Circuit::gnd, 1.5e3);
        c.capacitor (k2, Circuit::gnd, 1e-6);
        cathodeSwitch = c.resistor (k2, kc, 1.0);
        c.capacitor (kc, Circuit::gnd, 22e-6);

        // the filters (fitted, see above)
        const auto t = c.node(), out = c.node(), n1 = c.node(), n2 = c.node(), slope = c.node();
        c.capacitor (p2, t, 223e-12);
        trebleTop = c.resistor (t, out, treblePot / 2.0);
        trebleBottom = c.resistor (out, n1, treblePot / 2.0);
        c.resistor (p2, slope, 24.9e3);
        c.capacitor (slope, n1, 2.8e-9);
        c.capacitor (slope, n2, 39.5e-9);
        bassPot = c.resistor (n1, n2, 1e6);
        middlePot = c.resistor (n2, Circuit::gnd, 10e3);
        c.resistor (out, Circuit::gnd, 1.9e6);

        outProbe = c.addProbe (out);
        grid2Probe = c.addProbe (g2);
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
        const bool old = k[vintage] >= 0.5f;
        c.setResistance (divider, old ? 1e6 : 33e3);
        c.setResistance (diodes, old ? 1e9 : 1.0);
        c.setResistance (cathodeSwitch, old ? 1e7 : 1.0);
        const auto g = cs::audioTaper (k[gain]);
        c.setResistance (gainTop, std::max (10.0, 250e3 * (1.0 - g)));
        c.setResistance (gainBottom, std::max (0.1, 250e3 * g));
        c.setResistance (trebleTop, 10.0 + treblePot * (1.0 - k[treble]));
        c.setResistance (trebleBottom, 10.0 + treblePot * (double) k[treble]);
        c.setResistance (bassPot, 10.0 + 7.16e6 * cs::audioTaper (k[bass]));
        c.setResistance (middlePot, 10.0 + 19.6e3 * (double) k[middle] + (old ? 12e3 : 0.0));
        level = outputGain * (old ? vintageTrim : 1.0) * (double) k[volume];
        inputGain = k[pad] >= 0.5f ? 0.3162 : 1.0;
    }

    double process (double vin) noexcept
    {
        c.setSource (input, inputGain * vin);
        c.process();
        // the output amplifier: clean until close to its rails
        const auto y = level * c.probe (outProbe), a = std::abs (y);
        constexpr double knee = 0.8 * outputSwing, room = outputSwing - knee;
        return a <= knee ? y : std::copysign (knee + room * std::tanh ((a - knee) / room), y);
    }

    /** For tests: resting voltages, the second grid on the last sample, the solver. */
    double plate1Volts() const noexcept { return c.v (plate1); }
    double plate2Volts() const noexcept { return c.v (plate2); }
    double cathodeVolts() const noexcept { return c.v (cathode1); }
    double grid2() const noexcept { return c.probe (grid2Probe); }
    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double treblePot = 827e3;
    Circuit c;
    int input = 0, gainTop = 0, gainBottom = 0, divider = 0, diodes = 0, cathodeSwitch = 0, trebleTop = 0, trebleBottom = 0,
        bassPot = 0, middlePot = 0, outProbe = 0, grid2Probe = 0, plate1 = 0, plate2 = 0, cathode1 = 0;
    double level = 0.0, inputGain = 1.0;
};
} // namespace valvedrive

class EBSValveDrive final : public CircuitPedal<valvedrive::Model>
{
public:
    EBSValveDrive() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec vintage { "Vintage", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Vintage" : "Modern"); } };
        vintage.isFootswitch = true;
        KnobSpec pad { "Pad", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "-10 dB" : "0 dB"); } };
        pad.isSwitch = true;
        pad.positionNames = { "0 dB", "", "-10 dB" };
        return withHelp ({ "ebsvalvedrive", "Valve Drive DI", "EBS",
                           juce::Colour (0xff1b1c20), juce::Colour (0xfff2f2f2),
                           { { "Volume", 0.5f, dial }, { "Treble", 0.6f, dial }, { "Middle", 0.5f, dial },
                             { "Bass", 0.5f, dial }, { "Gain", 0.5f, dial }, vintage, pad } },
                         { "Overall output level",
                           "Treble. Bass and Treble at 0 with Middle full up is the flat setting",
                           "Fills in the scoop around 400 Hz: full up is flattest",
                           "Low end below about 80 Hz",
                           "How hard the second tube stage is driven",
                           "Red: modern, tighter and cleaner. Yellow: vintage, breaks up sooner with more mids and compression",
                           "Lowers the input by 10 dB, for hot signals (on the back of the real pedal)" });
    }
};
} // namespace pe
