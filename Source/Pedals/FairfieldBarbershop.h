#pragma once

// Fairfield Circuitry The Barbershop (Millenium Overdrive), simulated at component level.
//
// Circuit: the traced schematic posted on revolutiondeux.blogspot.com (2012, drawn by WKH):
//   - Input: 2M to ground, 10n, 33k into Q1's gate, 2M gate to ground, 100p gate to ground.
//   - Q1 (J201): source 1k || 10u, drain 8k2. 47n and 33k into DRIVE (A100K) lug 3; lug 1 to
//     ground through 4k7; wiper straight to Q2's gate.
//   - Q2 (J201): source 1k || 10u, drain 9k1, straight into Q3 (2N2222), an emitter follower
//     whose emitter resistor is the VOLUME pot itself (A10K). Wiper, 100n, 1k, out.
//   - SAG (B10K) is a rheostat between the 9 V supply (47R, 220u) and the rail that feeds all
//     three transistors. There is no capacitor after it, so as it's turned down the rail both
//     drops and moves with the signal.
//   - Fairfield selects the JFETs so both drains sit at about 2/3 of the supply.
// The Millenium edition's TONE switch isn't on that schematic. A later stripboard layout
// (dirtboxlayouts.blogspot.com) puts a capacitor from Q2's drain to ground on either side of an
// on/off/on switch, with values its author calls unconfirmed. Mine follow the manual's words:
// middle no cut, right "a subtle high cut", left "a more extreme cut".

#include "CircuitSolver.h"
#include "FairfieldParts.h"

namespace pe
{
namespace barbershop
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, sag, drive, tone };

    static constexpr double subtleCap = 3.3e-9, extremeCap = 22e-9; // guesses: ~5 kHz and ~800 Hz

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12); // the gates sit on 2M
        // a J201 that biases these stages at 2/3 of the supply: Idss ~1 mA, pinch-off -0.9 V
        const cs::JfetModel j201 { 1.28e-3, -0.9 };

        const auto supply = c.node(), post = c.node();
        rail = c.node();
        c.voltageSource (supply, Circuit::gnd, 9.0);
        c.resistor (supply, post, 47.0);            // R10
        c.capacitor (post, Circuit::gnd, 220e-6);   // C7
        sagPot = c.resistor (post, rail, 1e3);      // POT2

        const auto jack = c.node(), r2 = c.node(), g1 = c.node(), s1 = c.node();
        d1 = c.node();
        input = c.voltageSource (jack);
        c.capacitor (jack, r2, 10e-9);              // C1
        c.resistor (r2, g1, 33e3);                  // R2
        c.resistor (g1, Circuit::gnd, 2e6);         // R3
        c.capacitor (g1, Circuit::gnd, 100e-12);    // C3
        c.jfet (d1, g1, s1, false, j201);
        c.diode (g1, s1, 1e-14, 1.0);
        c.resistor (s1, Circuit::gnd, 1e3);         // R4
        c.capacitor (s1, Circuit::gnd, 10e-6);      // C2
        c.resistor (d1, rail, 8.2e3);               // R5
        c.capacitor (g1, d1, 3e-12);

        const auto c4 = c.node(), p3 = c.node(), g2 = c.node(), p1 = c.node(), s2 = c.node();
        d2 = c.node();
        c.capacitor (d1, c4, 47e-9);                // C4
        c.resistor (c4, p3, 33e3);                  // R6
        driveTop = c.resistor (p3, g2, 50e3);       // POT1
        driveBottom = c.resistor (g2, p1, 50e3);
        c.resistor (p1, Circuit::gnd, 4.7e3);       // R9
        c.jfet (d2, g2, s2, false, j201);
        c.diode (g2, s2, 1e-14, 1.0);               // both junctions conduct when it's hit hard
        c.diode (g2, d2, 1e-14, 1.0);
        c.resistor (s2, Circuit::gnd, 1e3);         // R8
        c.capacitor (s2, Circuit::gnd, 10e-6);      // C5
        c.resistor (d2, rail, 9.1e3);               // R7
        c.capacitor (g2, d2, 3e-12);
        toneCap = c.capacitor (d2, Circuit::gnd, 10e-12);

        e3 = c.node();
        const auto w = c.node(), c6 = c.node(), out = c.node();
        c.bjt (rail, d2, e3, false, cs::models::n2n2222a()); // full model: it saturates when Sag starves it
        volumeTop = c.resistor (e3, w, 5e3);        // POT3
        volumeBottom = c.resistor (w, Circuit::gnd, 5e3);
        c.capacitor (w, c6, 100e-9);                // C6
        c.resistor (c6, out, 1e3);                  // R12
        c.resistor (out, Circuit::gnd, 1e6);        // the next input
        outProbe = c.addProbe (out);
        c.prepare (fs);
        reset();
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        auto split = [this] (int top, int bottom, double total, double f)
        {
            f = std::clamp (f, 0.0, 1.0);
            c.setResistance (top, std::max (2.0, total * (1.0 - f)));
            c.setResistance (bottom, std::max (2.0, total * f));
        };
        split (driveTop, driveBottom, 100e3, cs::audioTaper (k[drive]));
        split (volumeTop, volumeBottom, 10e3, cs::audioTaper (k[volume]));
        c.setResistance (sagPot, std::max (2.0, 10e3 * (1.0 - (double) k[sag]))); // clockwise = full voltage
        const auto pos = juce::roundToInt (k[tone] * 2.0f);
        if (pos != tonePosition)
        {
            tonePosition = pos;
            c.setCapacitance (toneCap, pos == 0 ? extremeCap : (pos == 2 ? subtleCap : 10e-12));
        }
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "rail", c.v (rail) }, { "Q1 drain", c.v (d1) }, { "Q2 drain", c.v (d2) }, { "Q3 emitter", c.v (e3) } };
    }

private:
    Circuit c;
    int input = 0, outProbe = 0, rail = 0, d1 = 0, d2 = 0, e3 = 0, tonePosition = 1;
    int sagPot = 0, driveTop = 0, driveBottom = 0, volumeTop = 0, volumeBottom = 0, toneCap = 0;
};
} // namespace barbershop

class FairfieldBarbershop final : public CircuitPedal<barbershop::Model>
{
public:
    FairfieldBarbershop() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        return ff::makeInfo ("fairfieldbarbershop", "The Barbershop",
                             { ff::knob ("Vol", 0.5f), ff::knob ("Sag", 0.8f), ff::knob ("Drive", 0.5f),
                               ff::threeWay ("Tone", 0.5f, { "Dark", "No cut", "Subtle cut" }) });
    }
};
} // namespace pe
