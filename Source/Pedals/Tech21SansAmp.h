#pragma once

// Tech 21 SansAmp (1989), sold as the SansAmp Classic since 1993: B. Andrew Barta's amplifier, speaker and microphone in a
// box, and the pedal Kurt Cobain used around In Utero. At component level.
//
// The circuit was read back, hole by hole, from the stripboard layout on tagboardeffects.blogspot.com (Alex, 2015; true
// bypass version, 53 cuts and 19 links accounted for), which a reader built and found working. The original's board is
// potted, so its schematic is partly other people's guesswork. But every switch in it does what Tech 21's manual says:
//   INPUT          Bass runs through a mid scoop, Normal straight on, Lead through a 340 Hz high pass
//   Presence Drive first stage: up to 60 dB, rising with frequency; 1 Mid-Boost I and 2 Mid-Boost II add capacitors
//                  (10n, 22n) that let lower notes in on it; 4 Clean Amp takes 21 dB off
//   3 Low Drive    off, only 2n2 lead on to Amplifier Drive: a high pass
//   Amplifier Drive, 5 Bright Switch (4n7 across the control, so nothing happens with it full up)
//   second stage   40 dB flat; 6 Vintage Tubes takes the edge off with 100p
//   the speaker    three second-order low passes: 9.7, 4.9 and 3.9 kHz; 7 Speaker Edge opens up the last
//   High           a shelf from 720 Hz; 8 Close Miking adds another, which leaves more bottom
// The distortion is the op-amps running into the battery's limits; there are no diodes in the signal's way.
//
// Judgment calls: rail-to-rail op-amps (TLC2262/2264, as in the layout) on 8.9 V with the bias at 4.9 V, which makes the
// top clip before the bottom; the input FET as a plain follower; audio tapers that rise to the right (the layout's reader
// found two pots back to front).

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace sansamp
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { presence, amp, output, high, input, midBoost1, midBoost2, lowDrive, cleanAmp, bright, vintage, edge, closeMiking };

    static constexpr double top = 3.9, bottom = -4.85;

    void prepare (double fs)
    {
        const auto gnd = Circuit::gnd; // the bias voltage, really
        c = {};
        c.setDcLeak (1e-12);
        auto follower = [this] (int from, double gain = 1.0) { const auto to = c.node(); c.vcvs (to, Circuit::gnd, from, Circuit::gnd, gain); return to; };

        const auto src = c.node(), a = c.node(), gate = c.node(), fed = c.node();
        source = c.voltageSource (src);
        c.capacitor (src, a, 47e-9);
        c.resistor (a, gate, 10e3);
        c.resistor (gate, gnd, 91e3); // 100k and 1M
        c.capacitor (follower (gate, 0.97), fed, 47e-9);

        // INPUT: a three-position switch round the scoop
        const auto x = c.node(), y = c.node(), n1 = c.node(), n2 = c.node(), thin = c.node(), out = c.node(), p1 = c.node();
        c.resistor (x, y, 1e6);
        c.capacitor (y, n1, 2.2e-9);
        c.resistor (n1, gnd, 22e3);
        c.capacitor (n1, n2, 2.2e-9);
        c.resistor (n2, gnd, 220e3);
        c.capacitor (n2, x, 2.2e-9);
        c.capacitor (x, thin, 470e-12);
        toStraight = c.resistor (fed, x, 1.0);
        toScoop = c.resistor (fed, y, off);
        fromStraight = c.resistor (x, out, 1.0);
        fromThin = c.resistor (thin, out, off);
        c.resistor (out, p1, 10e3);
        c.resistor (p1, gnd, 1e6);

        // first stage
        const auto m1 = c.node(), o1 = c.node(), leg = c.node(), foot = c.node(), s1 = c.node(), s2 = c.node(), s2b = c.node(), s4 = c.node();
        c.opAmp (p1, m1, o1, bottom, top);
        c.resistor (m1, o1, 1e6);
        c.capacitor (m1, o1, 39e-12);
        c.resistor (m1, s4, 100e3);
        cleanSwitch = c.resistor (s4, o1, off);
        c.resistor (m1, leg, 1e3);
        presencePot = c.resistor (leg, foot, 50e3);
        c.resistor (leg, foot, 330e3);
        c.capacitor (foot, gnd, 8.2e-9);
        c.capacitor (foot, s1, 10e-9);
        midSwitch1 = c.resistor (s1, gnd, off);
        c.capacitor (foot, s2, 22e-9);
        c.resistor (s2, s2b, 1e3);
        midSwitch2 = c.resistor (s2b, gnd, off);

        // between the stages
        const auto drive = c.node(), wiper = c.node(), s5 = c.node(), p2 = c.node();
        c.capacitor (o1, drive, 2.2e-9);
        c.resistor (o1, drive, 1e6);
        lowSwitch = c.resistor (o1, drive, off);
        ampTop = c.resistor (drive, wiper, 50e3);
        ampBottom = c.resistor (wiper, gnd, 51e3); // and 1k to ground
        c.capacitor (o1, s5, 4.7e-9);
        brightSwitch = c.resistor (s5, wiper, off);
        c.resistor (wiper, p2, 10e3);
        c.resistor (p2, gnd, 100e3);
        c.capacitor (p2, gnd, 68e-12);

        // second stage
        const auto m2 = c.node(), o2 = c.node(), s6 = c.node();
        c.opAmp (p2, m2, o2, bottom, top);
        c.resistor (m2, gnd, 10e3);
        c.resistor (m2, o2, 1e6);
        c.capacitor (m2, s6, 100e-12);
        vintageSwitch = c.resistor (s6, o2, off);

        // the speaker
        const auto e = c.node();
        c.resistor (o2, e, 10e3);
        c.resistor (e, gnd, 100e3);
        auto lowPass = [&] (int from, double r1, double r2, double back, double down)
        {
            const auto f = c.node(), g = c.node();
            const auto first = c.resistor (from, f, r1);
            c.resistor (f, g, r2);
            c.capacitor (g, gnd, down);
            const auto to = follower (g);
            c.capacitor (f, to, back);
            return std::pair { to, first };
        };
        const auto [cone1, r1] = lowPass (e, 22e3, 22e3, 1e-9, 560e-12);
        const auto [cone2, r2] = lowPass (cone1, 22e3, 22e3, 2.2e-9, 1e-9);
        const auto [cone3, r3] = lowPass (cone2, 33e3, 33e3, 1.5e-9, 1e-9);
        edgeSwitch = r3;

        // High and Close Miking
        const auto m3 = c.node(), o3 = c.node(), hw = c.node(), s8 = c.node(), s8b = c.node();
        c.resistor (cone3, m3, 100e3);
        c.opAmp (gnd, m3, o3, bottom, top);
        highNear = c.resistor (m3, hw, 50e3);
        highFar = c.resistor (hw, o3, 50e3);
        c.capacitor (m3, hw, 2.2e-9);
        c.capacitor (m3, s8, 2.2e-9);
        c.resistor (s8, s8b, 100e3);
        closeSwitch = c.resistor (s8b, o3, off);
        probe = c.addProbe (o3);
        c.prepare (fs);
    }

    void reset()
    {
        c.setSource (source, 0.0);
        c.reset();
    }

    void setControls (const KnobValues& k)
    {
        auto on = [&k] (int knob) { return k[(size_t) knob] >= 0.5f; };
        auto close = [this] (int id, bool shut) { c.setResistance (id, shut ? 1.0 : off); };
        const auto where = juce::roundToInt (2.0f * k[input]); // 0 Bass, 1 Normal, 2 Lead
        close (toStraight, where > 0);
        close (toScoop, where == 0);
        close (fromStraight, where < 2);
        close (fromThin, where == 2);
        c.setResistance (presencePot, 1.0 + 100e3 * (1.0 - (double) k[presence]));
        close (midSwitch1, on (midBoost1));
        close (midSwitch2, on (midBoost2));
        close (cleanSwitch, on (cleanAmp));
        c.setResistance (lowSwitch, on (lowDrive) ? 10e3 : off);
        const auto drive = cs::audioTaper (k[amp]);
        c.setResistance (ampTop, 1.0 + 100e3 * (1.0 - drive));
        c.setResistance (ampBottom, 1e3 + 100e3 * drive);
        close (brightSwitch, on (bright));
        close (vintageSwitch, on (vintage));
        c.setResistance (edgeSwitch, on (edge) ? 7674.0 : 33e3); // 10k across the 33k
        c.setResistance (highNear, 1.0 + 100e3 * (1.0 - (double) k[high]));
        c.setResistance (highFar, 1.0 + 100e3 * (double) k[high]);
        close (closeSwitch, on (closeMiking));
        volume = cs::audioTaper (k[output]);
    }

    double process (double vin) noexcept
    {
        c.setSource (source, vin);
        c.process();
        return volume * c.probe (probe);
    }

    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double off = 1e10; // an open switch
    Circuit c;
    int source = 0, toStraight = 0, toScoop = 0, fromStraight = 0, fromThin = 0, presencePot = 0, midSwitch1 = 0, midSwitch2 = 0, cleanSwitch = 0,
        lowSwitch = 0, ampTop = 0, ampBottom = 0, brightSwitch = 0, vintageSwitch = 0, edgeSwitch = 0, highNear = 0, highFar = 0, closeSwitch = 0, probe = 0;
    double volume = 0.0;
};
} // namespace sansamp

class Tech21SansAmp final : public CircuitPedal<sansamp::Model>
{
public:
    Tech21SansAmp() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec input { "Input", 0.5f, [] (float v) { return juce::String (v < 0.25f ? "Bass" : v < 0.75f ? "Normal" : "Lead"); } };
        input.isSwitch = input.isThreeWay = true;
        input.positionNames = { "BASS", "NORMAL", "LEAD" };
        auto character = [] (const char* name, bool on)
        {
            KnobSpec s { name, on ? 1.0f : 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
            s.isSwitch = true;
            return s;
        };
        // it starts out on the setting Tech 21's manual calls "Kurt Cobain", but not as loud (Output at 9 there)
        return withHelp ({ "tech21sansamp", "SansAmp Classic", "Tech 21",
                           juce::Colour (0xff17181a), juce::Colour (0xfff0df55),
                           { { "Presence Drive", 0.9f, dial }, { "Amplifier Drive", 0.9f, dial }, { "Output", 0.33f, dial }, { "High", 0.6f, dial }, input,
                             character ("Mid-Boost I", true), character ("Mid-Boost II", true), character ("Low Drive", true), character ("Clean Amp", false),
                             character ("Bright Switch", false), character ("Vintage Tubes", false), character ("Speaker Edge", true), character ("Close Miking", true) } },
                         { "Preamp gain, mostly in the upper mids. Full up for the most crunch", "Power amp distortion. Full up is the heaviest",
                           "Loudness", "Highs of the final sound. Half way or less into a guitar amp, full up straight into the speakers",
                           "Lead: Marshall-style, mids and highs up front. Normal: Mesa/Boogie-style, flat. Bass: Fender-style, scooped",
                           "Fattens the preamp's mids. Off with Mid-Boost II off too is the brightest", "Fattens them more. On with Mid-Boost I is the fattest",
                           "On: full lows. Off: they're cut before the power amp", "Cleans up the overdrive, for chunky rhythm sounds",
                           "Adds brightness while Amplifier Drive is low. Does nothing with it full up", "A touch softer and mellower",
                           "Extra presence from the speaker", "The microphone close to the speaker: a little more bottom" });
    }
};
} // namespace pe
