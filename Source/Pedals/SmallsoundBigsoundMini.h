#pragma once

// Smallsound/Bigsound Mini (overdrive / fuzz), simulated at component level.
//
// Circuit: Mark Sescon's Mini clone (github.com/marksescon/themini, Eagle schematic, 2023). He
// drew it from Brian Hamilton's original FSB schematic and corrected it against Gray Bench
// Electronics' teardown (Bass C1M, Gain A100K dual gang, all trimmers 50k except the bias trim).
// Mark calls the topology closer to a Fairfield Barbershop than a Big Muff: three common-source
// JFET stages with a passive EQ in front of the second, and an emitter follower.
//
//   - Supply: 9 V through a 1N5817 and 10R to VD (~8.7 V), 220u + 100n.
//   - Input: 1u, 1M to ground at the jack, 47k into Q2's gate, 1M gate to ground.
//   - Q2 (2N5457): source 1k || 10u, drain 1k + TRIM1 (50k rheostat) to VD.
//   - EQ: from Q2's drain, two paths into one node: 1n + 33k (treble, always on) and
//     220n + BASS (1M reverse-log rheostat: turning it up takes resistance out). With Bass down
//     only the 1n path passes, so the stage is a treble booster; up, the full range drives Q3.
//   - GAIN (A100K, dual gang), section A: the EQ node into lug 3, lug 1 to ground through 4k7,
//     wiper to Q3's gate. So Gain is a divider in front of each of the two later stages.
//   - Q3 (2N5457): source 1k || 10u, drain to VD through BIAS (B10k rheostat) + TRIM2 (10k).
//     There is no fixed drain resistor: Bias moves Q3 from a healthy bias (high drain voltage)
//     to a starved one where it falls into its triode region. That's the gated, sputtery end.
//   - 1u into GAIN section B (lug 1 to ground through 4k7), wiper to Q4's gate.
//   - Q4 (2N5457): source 1k || 10u, drain 1k + TRIM3 (50k) to VD, direct into Q6.
//   - Q6 (2N5089): emitter follower, 4k7 emitter. Output: 1u, 1k, then TREBLE (B10k): lug 3 at
//     the 1k, lug 1 to ground through 15n, wiper to VOLUME (A100K to ground), wiper out.
//     So Treble down is a ~1 kHz passive low-pass, up is straight through.
//
// The trimmers are set by ear on the real pedal; here TRIM1 and TRIM3 put Q2 and Q4's drains
// near half supply, and TRIM2 makes Bias sweep from ~7 V on Q3's drain down into starvation.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace ssbsmini
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { gain, volume, bias, bass, treble };

    static constexpr double vd = 8.7;
    static constexpr double trim1 = 5.7e3, trim2 = 3.0e3, trim3 = 5.7e3; // guesses (set by ear on the real pedal)

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12); // Q2's gate sits on 1M: settle exactly where audio runs, no thump
        const auto jf = cs::models::n2n5457();
        const auto rail = c.node();
        c.voltageSource (rail, Circuit::gnd, vd);

        // input
        // (R1, 1M from the jack to ground, does nothing when the input is driven: left out)
        const auto jack = c.node(), r2 = c.node();
        g2 = c.node();
        input = c.voltageSource (jack);
        c.capacitor (jack, r2, 1e-6);            // C14
        c.resistor (r2, g2, 47e3);               // R2
        c.resistor (g2, Circuit::gnd, 1e6);      // R3

        auto stage = [&] (int gate, int& drainOut, int& sourceOut, bool gateDrainDiode)
        {
            const auto dr = c.node(), s = c.node();
            c.jfet (dr, gate, s, false, jf);
            c.diode (gate, s, 1e-14, 1.0);       // gate junctions: they conduct when a stage is hit hard
            if (gateDrainDiode)
                c.diode (gate, dr, 1e-14, 1.0);
            c.capacitor (gate, dr, 3e-12);       // Crss
            c.capacitor (gate, s, 4e-12);        // Ciss - Crss
            c.resistor (s, Circuit::gnd, 1e3);   // R4 / R8 / R10
            c.capacitor (s, Circuit::gnd, 10e-6); // C1 / C5 / C7
            drainOut = dr;
            sourceOut = s;
        };

        // Q2
        stage (g2, d2, s2, false); // Q2's gate never gets near its drain
        {
            const auto t = c.node();
            c.resistor (d2, t, 1e3);             // R5
            c.resistor (t, rail, trim1);         // TRIM1
        }

        // EQ into Gain A
        const auto eq = c.node(), c2r6 = c.node(), c3b = c.node(), gA = c.node();
        g3 = c.node();
        c.capacitor (d2, c2r6, 1e-9);            // C2
        c.resistor (c2r6, eq, 33e3);             // R6
        c.capacitor (d2, c3b, 220e-9);           // C3
        bassPot = c.resistor (c3b, eq, 1e6);     // BASS, lug 3 to the wiper (lugs 1 and 2 tied at eq)
        gainATop = c.resistor (eq, g3, 50e3);    // GAIN A, lug 3 to wiper
        gainABottom = c.resistor (g3, gA, 50e3); // wiper to lug 1
        c.resistor (gA, Circuit::gnd, 4.7e3);    // R9

        // Q3, the bias stage
        stage (g3, d3, s3, true);
        {
            const auto t = c.node();
            biasPot = c.resistor (d3, t, 5e3);   // BIAS, lug 1 to the wiper (wiper and lug 3 tied)
            c.resistor (t, rail, trim2);         // TRIM2 (10k)
        }

        // into Gain B
        const auto cb = c.node(), gB = c.node();
        g4 = c.node();
        c.capacitor (d3, cb, 1e-6);              // C4
        gainBTop = c.resistor (cb, g4, 50e3);
        gainBBottom = c.resistor (g4, gB, 50e3);
        c.resistor (gB, Circuit::gnd, 4.7e3);    // R7

        // Q4
        stage (g4, d4, s4, true);
        {
            const auto t = c.node();
            c.resistor (d4, t, 1e3);             // R11
            c.resistor (t, rail, trim3);         // TRIM3
        }

        // Q6 follower and the output network
        e6 = c.node();
        c.bjtActive (rail, d4, e6, false, cs::models::n2n5089());
        c.capacitor (d4, e6, 2e-12);             // keeps the follower's base from being an ideal node
        c.resistor (e6, Circuit::gnd, 4.7e3);    // R25
        const auto x = c.node(), t3 = c.node(), w = c.node(), t1 = c.node(), out = c.node();
        c.capacitor (e6, x, 1e-6);               // C6
        c.resistor (x, t3, 1e3);                 // R15
        trebleTop = c.resistor (t3, w, 5e3);     // TREBLE, lug 3 to wiper
        trebleBottom = c.resistor (w, t1, 5e3);  // wiper to lug 1
        c.capacitor (t1, Circuit::gnd, 15e-9);   // C9
        volumeTop = c.resistor (w, out, 50e3);   // VOLUME
        volumeBottom = c.resistor (out, Circuit::gnd, 50e3);
        outProbe = c.addProbe (out);
        c.prepare (fs);
        reset();
    }

    void reset() { c.reset(); }

    void setControls (const KnobValues& k)
    {
        auto split = [this] (int top, int bottom, double total, double fractionBottom)
        {
            fractionBottom = std::clamp (fractionBottom, 0.0, 1.0);
            c.setResistance (top, std::max (5.0, total * (1.0 - fractionBottom)));
            c.setResistance (bottom, std::max (5.0, total * fractionBottom));
        };
        // Gain: both gangs, audio taper, wiper toward the signal end as it turns up
        const auto g = cs::audioTaper (k[gain]);
        split (gainATop, gainABottom, 100e3, g);
        split (gainBTop, gainBBottom, 100e3, g);
        // Bass: C (reverse-log) taper wired so turning up shorts the series resistance out
        c.setResistance (bassPot, std::max (10.0, 1e6 * cs::audioTaper (1.0 - k[bass])));
        // Bias: linear, turning up adds drain resistance (starves Q3)
        c.setResistance (biasPot, std::max (5.0, 10e3 * (double) k[bias]));
        split (trebleTop, trebleBottom, 10e3, k[treble]);     // up = wiper toward the 1k (bright)
        split (volumeTop, volumeBottom, 100e3, cs::audioTaper (k[volume]));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "Q2 drain", c.v (d2) }, { "Q2 source", c.v (s2) }, { "Q3 drain", c.v (d3) }, { "Q3 source", c.v (s3) },
                 { "Q4 drain", c.v (d4) }, { "Q4 source", c.v (s4) }, { "Q6 emitter", c.v (e6) } };
    }

    /** For tests: the solver's convergence counters. */
    const Circuit& circuit() const noexcept { return c; }

private:
    Circuit c;
    int input = 0, outProbe = 0, g2 = 0, g3 = 0, g4 = 0, d2 = 0, s2 = 0, d3 = 0, s3 = 0, d4 = 0, s4 = 0, e6 = 0;
    int bassPot = 0, gainATop = 0, gainABottom = 0, gainBTop = 0, gainBBottom = 0, biasPot = 0;
    int trebleTop = 0, trebleBottom = 0, volumeTop = 0, volumeBottom = 0;
};

inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }
} // namespace ssbsmini

class SmallsoundBigsoundMini final : public CircuitPedal<ssbsmini::Model>
{
public:
    SmallsoundBigsoundMini() : CircuitPedal (makeInfo())
    {
        setOversamplingStages (1); // 2x: the JFETs clip softly, and 4x costs ~40% of a core
    }

    static PedalInfo makeInfo()
    {
        return { "ssbsmini", "Mini", "Smallsound/Bigsound",
                 juce::Colour (0xff2a2a2c), juce::Colour (0xffeeeeea),
                 {
                     { "Gain", 0.5f, ssbsmini::dial },
                     { "Volume", 0.5f, ssbsmini::dial },
                     { "Bias", 0.3f, ssbsmini::dial },
                     { "Bass", 0.5f, ssbsmini::dial },
                     { "Treble", 0.5f, ssbsmini::dial },
                 } };
    }
};
} // namespace pe
