#pragma once

// DOD Envelope Filter 440: component-level simulation from General Guitar Gadgets' "EF440" schematic (2012).
//
//   Input: C1 10n, R1 10k -> P -> R2 100k -> M (R3 100k to the 4.5 V bias) -> R11 220k into the filter.
//   Filter (half a TL022): a Wien bridge around IC1b. C6 22n || R9 220k || photocell from its + input to the bias,
//     C7 22n in series with (R10 220k || photocell) from there to the output, and R12 430k / R11 as the negative
//     feedback. Too little gain to oscillate: a resonant peak of about 14 dB (Q about 2.4) that slides up and down over an
//     otherwise flat signal, not a low-pass. Then C8 47n.
//   Envelope: IC1a, non-inverting from P: R5 470k over R4 10k + C2 100n + LEVEL 100k -> C3 4u7, D1, D2 (a voltage
//     doubler) -> C4 1u -> R6 2k2 -> the LED of a VTL5C4/2, which lights both photocells.
//   RANGE 100k between R13 100k (to 9 V) and R14 22k (to ground) puts a small steady current through that LED, which
//     sets where the sweep starts.
//
// The knob names are DOD's own: "Level adjusts the sensitivity of the envelope", "Range controls the frequencies
// affected" (GGG's drawing prints them the other way round).
//
// Judgment calls:
//   - R5: GGG fits 2M2 as an improvement and says other schematics show 470k. The 470k is used: with 2M2 almost any
//     guitar would push the filter all the way up.
//   - The Voice switch is only on DOD's 2014 reissue and no schematic of that was found. DOD and MusicRadar say Down
//     moves the emphasis to the low frequencies (Premier Guitar says it reverses the sweep). Down here makes C6 and
//     C7 68n, a sweep 1.6 octaves lower; Up is the original circuit.
//   - The VTL5C4/2's figures are datasheet typicals (1.5k at 1 mA, 150 ohm at 10 mA, 6 ms on); how its slow
//     release speeds up in bright light, and the LED's voltage (1.5 V at 1 mA), are estimates.
//   - Pot directions: clockwise = more sensitive, and higher.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace dod440
{
using cs::Circuit;

enum Knob { level, voice, range, numKnobs };

constexpr double ledIs = 2.5e-16, ledN = 2.0;
constexpr double capUp = 22e-9, capDown = 68e-9;

/** One of the VTL5C4/2's two photocells: conductance follows the light, quickly up and slowly down, and more
    slowly the dimmer it is. */
struct Photocell
{
    double light = 0.0; // as the LED current (mA) that would hold it here

    void settle (double ledMa) noexcept { light = ledMa; }
    void advance (double ledMa, double seconds) noexcept
    {
        const auto tau = ledMa > light ? 0.004 + 0.02 / (1.0 + ledMa / 0.3)
                                       : 0.03 + 0.2 / (1.0 + light / 0.05);
        light += (1.0 - std::exp (-seconds / tau)) * (ledMa - light);
    }
    double ohms() const noexcept { return 1.0 / (std::pow (std::max (0.0, light), 1.1) / 1.5e3 + 1.0 / 400e6); }
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        {
            auto& c = filter; // node 0 is the 4.5 V bias
            c = {};
            c.setDcLeak (1e-12);
            const auto src = c.node(), in = c.node(), p = c.node(), m = c.node(), minus = c.node(), plus = c.node(), x = c.node(), o = c.node(), out = c.node();
            input = c.voltageSource (src);
            c.resistor (src, in, 5e3 + 10e3);       // the guitar and R1
            c.capacitor (in, p, 10e-9);             // C1 (either side of R1 is the same)
            c.resistor (p, m, 100e3);               // R2
            c.resistor (m, Circuit::gnd, 100e3);    // R3
            c.resistor (m, minus, 220e3);           // R11
            c.resistor (minus, o, 430e3);           // R12
            c6 = c.capacitor (plus, Circuit::gnd, capUp);
            cell1 = c.resistor (plus, Circuit::gnd, 220e3); // R9 || photocell
            cell2 = c.resistor (plus, x, 220e3);    // R10 || photocell
            c7 = c.capacitor (x, o, capUp);
            c.slowOpAmp (plus, minus, o, -3.6, 3.4, 0.5e6, 0.5e6); // TL022
            c.capacitor (o, out, 47e-9);            // C8
            c.resistor (out, Circuit::gnd, 1e6);
            pProbe = c.addProbe (p);
            outProbe = c.addProbe (out);
            c.prepare (fs);
        }
        {
            auto& c = envelope; // node 0 is the real ground
            c = {};
            c.setDcLeak (1e-12);
            const auto supply = c.node(), plus = c.node(), minus = c.node(), a = c.node(), leg = c.node(), o = c.node(),
                       d = c.node(), hold = c.node(), led = c.node();
            c.voltageSource (supply, Circuit::gnd, 9.0);
            envIn = c.voltageSource (plus, Circuit::gnd, 4.5);
            c.slowOpAmp (plus, minus, o, 0.9, 7.9, 0.5e6, 0.5e6); // TL022
            c.resistor (minus, o, 470e3);           // R5
            c.resistor (minus, a, 10e3);            // R4
            c.capacitor (a, leg, 100e-9);           // C2
            sensePot = c.resistor (leg, Circuit::gnd, 10e3); // LEVEL
            c.capacitor (o, d, 4.7e-6);             // C3
            c.diode (Circuit::gnd, d, 2.52e-9, 1.752); // D1
            c.diode (d, hold, 2.52e-9, 1.752);      // D2
            c.capacitor (hold, Circuit::gnd, 1e-6); // C4
            c.resistor (hold, led, 2.2e3);          // R6
            c.diode (led, Circuit::gnd, ledIs, ledN);
            biasTop = c.resistor (supply, led, 150e3); // R13 and RANGE above its wiper
            biasBottom = c.resistor (led, Circuit::gnd, 72e3); // R14 and RANGE below it
            ledProbe = c.addProbe (led);
            c.prepare (fs);
        }
        reset();
    }

    void reset()
    {
        envelope.setSource (envIn, 4.5);
        envelope.reset();
        cell.settle (ledMilliamps());
        applyCells();
        filter.reset();
        counter = 0;
        averageMa = 0.0;
    }

    void setControls (const KnobValues& k)
    {
        envelope.setResistance (sensePot, std::max (1.0, 100e3 * cs::audioTaper (1.0 - (double) k[level])));
        const auto r = 100e3 * cs::audioTaper (k[range]);
        envelope.setResistance (biasTop, 100e3 + 100e3 - r);
        envelope.setResistance (biasBottom, 22e3 + r);
        farads = k[voice] >= 0.5f ? capUp : capDown;
        filter.setCapacitance (c6, farads);
        filter.setCapacitance (c7, farads);
    }

    double process (double vin) noexcept
    {
        filter.setSource (input, vin);
        filter.process();
        envelope.setSource (envIn, 4.5 + filter.probe (pProbe));
        envelope.process();
        averageMa += ledMilliamps(); // the photocells only see the light's average over a few samples
        if (++counter >= cellInterval)
        {
            cell.advance (averageMa / cellInterval, cellInterval / fs);
            applyCells();
            counter = 0;
            averageMa = 0.0;
        }
        return filter.probe (outProbe);
    }

    /** For tests: where the peak is now (Hz), and the solvers. */
    double peakHz() const noexcept { return 1.0 / (2.0 * 3.14159265358979 * cellOhms * farads); }
    const Circuit& filterCircuit() const noexcept { return filter; }
    const Circuit& envelopeCircuit() const noexcept { return envelope; }

private:
    static constexpr int cellInterval = 8;

    double ledMilliamps() const noexcept { return 1000.0 * ledIs * std::exp (envelope.probe (ledProbe) / (ledN * cs::thermalVoltage)); }

    void applyCells() noexcept
    {
        cellOhms = 1.0 / (1.0 / 220e3 + 1.0 / cell.ohms());
        filter.setResistance (cell1, cellOhms);
        filter.setResistance (cell2, cellOhms);
    }

    double fs = 96000.0, cellOhms = 220e3, averageMa = 0.0, farads = capUp;
    int counter = 0;
    Circuit filter, envelope;
    Photocell cell;
    int input = 0, c6 = 0, c7 = 0, cell1 = 0, cell2 = 0, pProbe = 0, outProbe = 0;
    int envIn = 0, sensePot = 0, biasTop = 0, biasBottom = 0, ledProbe = 0;
};
} // namespace dod440

class DOD440 final : public CircuitPedal<dod440::Model>
{
public:
    DOD440() : CircuitPedal (makeInfo()) { setOversamplingStages (1); } // nothing here distorts much

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec v { "Voice", 1.0f, [] (float x) { return x >= 0.5f ? juce::String ("Up") : juce::String ("Down"); }, true };
        v.positionNames = { "DOWN", "", "UP" };
        return withHelp ({ "dod440", "Envelope Filter 440", "DOD", juce::Colour (0xff2f9e63), juce::Colours::white,
                           { { "Level", 0.5f, dial }, v, { "Range", 0.6f, dial } } },
                         { "How sensitive it is: higher opens the filter with lighter picking",
                           "Up: the classic quack. Down: the sweep sits lower, for bass or a darker sound",
                           "Where the sweep starts and how high it goes" });
    }
};
} // namespace pe
