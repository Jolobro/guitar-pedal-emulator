#pragma once

// Tech 21 Double Drive: two overdrives in a row, DRIVE A into DRIVE A/B, then TONE and LEVEL.
//
// From Tech 21's manual (2003):
//   - DRIVE A is "Class A", rich in even harmonics, more of them the harder you pick; DRIVE A/B is "Class A/B", rich in
//     odd ones. A runs into A/B, so together they multiply. At minimum each is clean and leaves the tone alone, though
//     hot pickups may still get a hint of distortion.
//   - TONE is a low pass whose cut-off moves from 10 kHz down to 1 kHz. LEVEL has 10 dB in hand, also when clean.
//   - 1 Mohm in, 1 kohm out, 9 V.
// From forum posts about the traced schematic (axiomdrift.com, whose copy wasn't to be had): the first gain stage is
// biased off centre ("VB2") and clips the top of the wave; the negative half is clipped in the second stage by two
// 1N914s; the op-amps are a TL072 and a TLC2262, as in the XXL.
//
// Judgment calls: every part value and the bias. Both stages are the XXL's: a non-inverting op-amp with 3k3 and a
// capacitor to ground, here with DRIVE as the feedback resistor, which is what makes it perfectly clean at zero. A/B's
// top is clipped by its op-amp at about the voltage the diodes stop the bottom at: that evens it out and gives odd
// harmonics. The 10 dB sit after TONE.

#include "CircuitKit.h"
#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace doubledrive
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, tone, driveAB, driveA };

    static constexpr double topA = 1.4, bottomA = -4.7;   // where stage A's output stops, from its bias point (6.2 V of 9)
    static constexpr double topAB = 1.18, bottomAB = -6.0; // stage A/B; its diodes stop the bottom long before that
    static constexpr double outputSwing = 4.3;            // the XXL's fitted TLC2262
    static constexpr double makeUp = 3.1623;              // LEVEL's 10 dB

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        c = {};
        c.setDcLeak (1e-12);
        const auto in = c.node(), a = c.node(), p1 = c.node(), m1 = c.node(), o1 = c.node(), l1 = c.node();
        input = c.voltageSource (in);
        c.resistor (in, a, 10e3);
        c.capacitor (a, p1, 27e-9);
        c.resistor (p1, Circuit::gnd, 1e6);
        c.opAmp (p1, m1, o1, bottomA, topA);
        feedbackA = c.resistor (m1, o1, 1.0);
        c.capacitor (m1, o1, 47e-12);
        c.resistor (m1, l1, 3.3e3);
        c.capacitor (l1, Circuit::gnd, 100e-9);

        const auto p2 = c.node(), m2 = c.node(), o2 = c.node(), l2 = c.node();
        c.capacitor (o1, p2, 47e-9);
        c.resistor (p2, Circuit::gnd, 1e6);
        c.opAmp (p2, m2, o2, bottomAB, topAB);
        feedbackAB = c.resistor (m2, o2, 1.0);
        c.capacitor (m2, o2, 47e-12);
        c.diode (m2, o2, 2.52e-9, 2.0 * 1.752); // two 1N914s in series
        c.resistor (m2, l2, 3.3e3);
        c.capacitor (l2, Circuit::gnd, 47e-9);
        out = c.addProbe (o2);
        c.prepare (fs);
        block.setup (1e6, 100e-9, fs);
        reset();
    }

    void reset()
    {
        c.setSource (input, 0.0);
        c.reset();
        block.reset();
        s1 = s2 = 0.0;
    }

    void setControls (const KnobValues& k)
    {
        c.setResistance (feedbackA, 1.0 + 500e3 * cs::audioTaper (k[driveA]));
        c.setResistance (feedbackAB, 1.0 + 500e3 * cs::audioTaper (k[driveAB]));
        const auto cut = 1000.0 * std::pow (10.0, (double) k[tone]);
        const auto g = std::tan (3.14159265358979 * std::min (cut, 0.45 * fs) / fs);
        h = 1.0 / (1.0 + damping * g + g * g);
        gain = g;
        volume = cs::audioTaper (k[level]);
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        const auto x = block.process (c.probe (out));
        // the tone filter: second order, a touch of resonance to keep the mids forward
        const auto high = (x - (damping + gain) * s1 - s2) * h, band = gain * high + s1, low = gain * band + s2;
        s1 = gain * high + band;
        s2 = gain * band + low;
        return volume * ck::softClip (makeUp * low, -outputSwing, outputSwing, 0.1);
    }

    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double damping = 1.15; // 1 / Q
    Circuit c;
    ck::HighPass block;
    double fs = 192000.0, s1 = 0.0, s2 = 0.0, gain = 0.1, h = 1.0, volume = 0.0;
    int input = 0, feedbackA = 0, feedbackAB = 0, out = 0;
};
} // namespace doubledrive

class Tech21DoubleDrive final : public CircuitPedal<doubledrive::Model>
{
public:
    Tech21DoubleDrive() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto hertz = [] (float v) { return juce::String (std::pow (10.0f, v), 1) + " kHz"; };
        return withHelp ({ "tech21doubledrive", "Double Drive", "Tech 21",
                           juce::Colour (0xff17181a), juce::Colour (0xffd3c37e),
                           { { "Level", 0.42f, dial }, { "Tone", 0.65f, hertz }, { "Drive A/B", 0.55f, dial }, { "Drive A", 0.45f, dial } } },
                         { "Output level, up to 10 dB of boost even when clean",
                           "Where the highs are cut off: from 1 kHz up to 10 kHz",
                           "Class A/B distortion, like a Fender or Marshall power amp: even clipping, odd harmonics. At 0 it's clean",
                           "Class A distortion, like a Vox AC30: lopsided clipping, even harmonics. It feeds Drive A/B, so the two multiply" });
    }
};
} // namespace pe
