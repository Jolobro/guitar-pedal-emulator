#pragma once

// Electronic Audio Experiments Longsword (V4.5), simulated at component level.
//
// No schematic is published. EAE's technical manual (v1.2, June 2026) describes the circuit block by block
// and prints measured plots, so the parts below were fitted to those and then rounded to standard values.
//
// From the manual: an op-amp drive with diode shunt ("hard") clipping between other amplifiers and
// filters, on 18 V from a charge pump; a James (Baxandall) passive stack for Low and High; an active mid
// band, boost or cut, at about 1 kHz or 300 Hz with the lower one much wider; the boost ahead of the
// drive stage, up to +20 dB with a 300 Hz low cut; Drive rolls off highs as it goes up. Diode switch: up =
// MOSFETs that clip through their gates (not their body diodes), middle = none, down = asymmetric silicon.
//
// Figures 2 and 3 (eight response curves, Drive at minimum) come out within 0.3 dB rms with:
//   - drive: 3k3 + 100n to ground, 22k + DRIVE and 47p in the feedback
//   - 10k into the clipping node, 1n8 across the diodes
//   - James: 30k, LOW 100k-A, 3k with 10n / 47n; 8k2; 1n2, HIGH 100k-A, 12n
//   - make-up op-amp x7 with a pole near 3 kHz (16k, 100k, 560p), then 10k + 820p
//   - mid: 10k / 10k op-amp stage with MID between its inputs, a gyrator (3k, 100k, 2n2: 0.66 H) behind
//     33n (1 kHz) or 330n (300 Hz)
// The two mid capacitors landing ten to one, nearly everything on standard values, and the plots' level
// coming out at a -20 dBV test tone all say the layout is right.
//
// Figure 1 (a 950 Hz, 0.5 Vpp sine through each Diode position) comes out within 1.4 % (none), 3.6 %
// (MOSFET) and 4.3 % (silicon) of the photographed waveforms. The first needs lopsided op-amp clipping, +8.0
// and -6.9 V, which is what an inverting charge pump's softer negative supply would give, and Drive near
// the top of a 500k pot; the others were taken with Drive lower.
//
// Judgment calls: Drive's 500k and its taper, the make-up gain, the exact diodes (the manual gives no part
// numbers), and the whole boost stage beyond "300 Hz low cut, up to +20 dB". The first volume control in
// the manual is called Level; the panel says Volume.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace longsword
{
using cs::Circuit;

constexpr double railHigh = 8.0, railLow = -6.9;     // op-amp swing on the charge pump's supplies
constexpr double drivePotOhms = 500e3, driveStop = 22e3;
constexpr double fetVth = 2.1, fetBeta = 0.08;       // 2N7002-like
constexpr double siliconIs = 2.52e-9, siliconN = 1.752; // 1N4148

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, mid, drive, low, high, boost, shift, diode, boostOn };

    void prepare (double fs)
    {
        // the boost: a 300 Hz low cut into a non-inverting stage, x1 to x10
        pre = {};
        {
            const auto in = pre.node(), plus = pre.node(), minus = pre.node(), out = pre.node();
            preIn = pre.voltageSource (in);
            pre.capacitor (in, plus, 5.3e-9);
            pre.resistor (plus, Circuit::gnd, 100e3);
            pre.opAmp (plus, minus, out, railLow, railHigh);
            pre.resistor (minus, Circuit::gnd, 5.6e3);
            boostPot = pre.resistor (minus, out, 1e3);
            pre.capacitor (minus, out, 47e-12);
            preOut = pre.addProbe (out);
            pre.prepare (fs);
        }
        // the drive stage, the clipper and the James stack that loads it
        gain = {};
        {
            auto& c = gain;
            const auto in = c.node(), plus = c.node(), minus = c.node(), leg = c.node(), o = c.node();
            gainIn = c.voltageSource (in);
            c.capacitor (in, plus, 15e-9);
            c.resistor (plus, Circuit::gnd, 500e3);
            c.opAmp (plus, minus, o, railLow, railHigh);
            c.resistor (minus, leg, 3.3e3);
            c.capacitor (leg, Circuit::gnd, 100e-9);
            drivePot = c.resistor (minus, o, 100e3); // DRIVE + 22k
            c.capacitor (minus, o, 47e-12);

            const auto clip = c.node();
            c.resistor (o, clip, 10e3);
            c.capacitor (clip, Circuit::gnd, 1.8e-9);
            const auto fets = c.node(), sources = c.node(), silicon = c.node();
            fetSwitch = c.resistor (clip, fets, 1.0);
            c.mosDiode (fets, sources, fetVth, fetBeta);
            c.mosDiode (Circuit::gnd, sources, fetVth, fetBeta);
            siliconSwitch = c.resistor (clip, silicon, 1e9);
            c.diode (silicon, Circuit::gnd, siliconIs, siliconN);
            c.diode (Circuit::gnd, silicon, siliconIs, 2.0 * siliconN); // two in series
            c.resistor (silicon, Circuit::gnd, 1e9);

            const auto lowTop = c.node(), lowWiper = c.node(), lowEnd = c.node();
            c.resistor (clip, lowTop, 30e3);
            lowUp = c.resistor (lowTop, lowWiper, 88e3);
            c.capacitor (lowTop, lowWiper, 10e-9);
            lowDown = c.resistor (lowWiper, lowEnd, 12e3);
            c.capacitor (lowWiper, lowEnd, 47e-9);
            c.resistor (lowEnd, Circuit::gnd, 3e3);
            const auto highTop = c.node(), wiper = c.node(), highEnd = c.node();
            c.resistor (lowWiper, wiper, 8.2e3);
            c.capacitor (clip, highTop, 1.2e-9);
            highUp = c.resistor (highTop, wiper, 88e3);
            highDown = c.resistor (wiper, highEnd, 12e3);
            c.capacitor (highEnd, Circuit::gnd, 12e-9);
            c.resistor (wiper, Circuit::gnd, 1e6);
            gainOut = c.addProbe (wiper);
            clipProbe = c.addProbe (clip);
            driveProbe = c.addProbe (o);
            c.prepare (fs);
        }
        // the make-up amp, the mid band and Volume
        post = {};
        {
            auto& c = post;
            const auto in = c.node(), minus = c.node(), o = c.node();
            postIn = c.voltageSource (in);
            c.opAmp (in, minus, o, railLow, railHigh);
            c.resistor (minus, Circuit::gnd, 16e3);
            c.resistor (minus, o, 100e3);
            c.capacitor (minus, o, 560e-12);

            const auto a = c.node(), b = c.node(), m = c.node(), wiper = c.node();
            c.resistor (o, a, 10e3);
            c.capacitor (a, Circuit::gnd, 820e-12);
            c.opAmp (a, b, m, railLow, railHigh);
            c.resistor (m, b, 10e3);
            midCut = c.resistor (a, wiper, 50e3);
            midBoost = c.resistor (wiper, b, 50e3);
            const auto g = c.node(), p = c.node(), e = c.node();
            c.capacitor (wiper, g, 31e-9); // a 33n, within its tolerance
            const auto wide = c.node();
            c.capacitor (wide, g, 299e-9); // 330n with the other
            shiftSwitch = c.resistor (wiper, wide, 1e9);
            c.capacitor (g, p, 2.2e-9);
            c.resistor (p, Circuit::gnd, 100e3);
            c.vcvs (e, Circuit::gnd, p, Circuit::gnd, 1.0);
            c.resistor (e, g, 3e3);

            const auto vol = c.node();
            volUp = c.resistor (m, vol, 50e3);
            volDown = c.resistor (vol, Circuit::gnd, 50e3);
            postOut = c.addProbe (vol); // an op-amp buffers it (under 1k out)
            c.prepare (fs);
        }
        fade = 1.0 / (0.004 * fs);
        settleSamples = (int) (0.004 * fs); // several time constants of the 300 Hz low cut
    }

    void reset()
    {
        pre.reset();
        gain.reset();
        post.reset();
        boostMix = boostTarget;
        settling = 0;
    }

    void setControls (const KnobValues& k)
    {
        boostTarget = k[boostOn] >= 0.5f ? 1.0 : 0.0;
        pre.setResistance (boostPot, 10.0 + 50e3 * cs::audioTaper (k[boost]));
        gain.setResistance (drivePot, driveStop + drivePotOhms * cs::audioTaper (k[drive]));
        const auto top = [] (double v) { return std::max (200.0, 100e3 * (1.0 - v)); };
        const auto bottom = [] (double v) { return std::max (200.0, 100e3 * v); };
        const auto lo = toneTaper (k[low]), hi = toneTaper (k[high]);
        gain.setResistance (lowUp, top (lo));
        gain.setResistance (lowDown, bottom (lo));
        gain.setResistance (highUp, top (hi));
        gain.setResistance (highDown, bottom (hi));
        gain.setResistance (fetSwitch, k[diode] > 0.75f ? 1.0 : 1e9);
        gain.setResistance (siliconSwitch, k[diode] < 0.25f ? 1.0 : 1e9);
        post.setResistance (midCut, std::max (1.0, 100e3 * (double) k[mid]));
        post.setResistance (midBoost, std::max (1.0, 100e3 * (1.0 - k[mid])));
        post.setResistance (shiftSwitch, k[shift] >= 0.5f ? 1e9 : 1.0);
        const auto v = toneTaper (k[volume]);
        post.setResistance (volUp, std::max (1.0, 100e3 * (1.0 - v)));
        post.setResistance (volDown, std::max (0.1, 100e3 * v));
    }

    double process (double vin) noexcept
    {
        // the boost stage rests while it's off, and gets a moment to settle before it fades in
        auto v = vin;
        if (boostTarget > 0.0 || boostMix > 0.0)
        {
            pre.setSource (preIn, vin);
            pre.process();
            if (boostTarget > 0.0 && settling > 0)
                --settling;
            else
                boostMix += std::clamp (boostTarget - boostMix, -fade, fade);
            v += boostMix * (pre.probe (preOut) - vin);
        }
        else
            settling = settleSamples;
        gain.setSource (gainIn, v);
        gain.process();
        post.setSource (postIn, gain.probe (gainOut));
        post.process();
        return post.probe (postOut);
    }

    /** An audio-taper 100k pot: 12 % at noon, as the manual's curves have it. */
    static double toneTaper (double v) noexcept
    {
        constexpr double a = 53.8; // (sqrt (a) - 1) / (a - 1) = 0.12
        return (std::pow (a, std::clamp (v, 0.0, 1.0)) - 1.0) / (a - 1.0);
    }

    /** For tests: the clipping node and the drive op-amp's output on the last sample, the solvers. */
    double clipNode() const noexcept { return gain.probe (clipProbe); }
    double driveOut() const noexcept { return gain.probe (driveProbe); }
    const Circuit& circuit() const noexcept { return gain; }
    const Circuit& preCircuit() const noexcept { return pre; }
    const Circuit& postCircuit() const noexcept { return post; }

private:
    Circuit pre, gain, post;
    double boostMix = 0.0, boostTarget = 0.0, fade = 0.001;
    int settling = 0, settleSamples = 0;
    int preIn = 0, preOut = 0, boostPot = 0;
    int gainIn = 0, gainOut = 0, clipProbe = 0, driveProbe = 0, drivePot = 0, fetSwitch = 0, siliconSwitch = 0,
        lowUp = 0, lowDown = 0, highUp = 0, highDown = 0;
    int postIn = 0, postOut = 0, midCut = 0, midBoost = 0, shiftSwitch = 0, volUp = 0, volDown = 0;
};
} // namespace longsword

class EAELongsword final : public CircuitPedal<longsword::Model>
{
public:
    EAELongsword() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto centred = [] (float v)
        {
            const auto n = (v - 0.5f) * 10.0f;
            return std::abs (n) < 0.05f ? juce::String ("0") : (n > 0.0f ? "+" : "") + juce::String (n, 1);
        };
        KnobSpec shift { "Shift", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "1 kHz" : "300 Hz"); } };
        shift.isSwitch = true;
        shift.positionNames = { "300", "", "1k" };
        KnobSpec diode { "Diode", 1.0f, [] (float v) { return juce::String (v > 0.75f ? "MOSFET" : (v < 0.25f ? "Silicon" : "None")); } };
        diode.isSwitch = true;
        diode.isThreeWay = true;
        diode.positionNames = { "SI", "OFF", "MOS" };
        KnobSpec boostSwitch { "Boost On", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
        boostSwitch.isFootswitch = true;
        return withHelp ({ "eaelongsword", "Longsword", "Electronic Audio Experiments",
                           juce::Colour (0xff141416), juce::Colour (0xffd9d4d2),
                           { { "Volume", 0.7f, dial }, { "Mid", 0.5f, centred }, { "Drive", 0.3f, dial },
                             { "Low", 0.5f, centred }, { "High", 0.5f, centred }, { "Boost", 0.5f, dial },
                             shift, diode, boostSwitch } },
                         { "output level.",
                           "boosts or cuts the mids at the frequency Shift picks. Flat at noon.",
                           "from light grit to heavy distortion. Highs soften as it goes up.",
                           "bass, before the mids. Down for a tighter sound.",
                           "treble.",
                           "up to 20 dB of extra gain, without the lows, while the Boost footswitch is on.",
                           "what the Mid knob works on: up = 1 kHz, down = 300 Hz (much wider).",
                           "how it clips: up = MOSFETs (open, smooth), middle = none (loudest, most dynamic), down = silicon (most compressed).",
                           "switches the Boost channel in ahead of the Drive." });
    }
};
} // namespace pe
