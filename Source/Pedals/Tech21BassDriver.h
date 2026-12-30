#pragma once

// Tech 21 SansAmp Bass Driver DI, the original of 1994 with six knobs, at component level.
//
// Every part from madbean's schematic of it (SludgeHammer24, 2024; designators below are madbean's):
//   buffer -> a three-section network that scoops the mids -> PRESENCE stage -> DRIVE stage (both non-inverting, up to
//   40 dB each: they clip at the op-amps' limits, there are no diodes) -> a resonant 3 kHz low pass -> another low pass at
//   3 kHz -> a bridged T that dips at 420 Hz: together the "tube amplifier emulation" with its speaker
//   -> BLEND with the buffered input -> +7 dB -> LEVEL -> active BASS and TREBLE -> output
// Op-amps are TL074/TL072 on 9 V.
//
// Judgment calls: the op-amps swing 3.3 V either way. madbean's circuit has no OUTPUT switch; the real one's LINE
// position is taken as 10 dB more, which is what the later version prints beside its switch.
// The XLR and PARALLEL outputs, the phantom power and their switches have nothing to do in a plugin.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace bassdriver
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { level, blend, treble, bass, drive, presence, output };

    static constexpr double swing = 3.3;

    void prepare (double fs)
    {
        const auto gnd = Circuit::gnd;
        c = {};
        c.setDcLeak (1e-12);
        auto follower = [this] (int from) { const auto to = c.node(); c.vcvs (to, Circuit::gnd, from, Circuit::gnd, 1.0); return to; };

        const auto src = c.node(), a0 = c.node(), p0 = c.node();
        input = c.voltageSource (src);
        c.capacitor (src, a0, 22e-9);   // C1
        c.resistor (a0, p0, 10e3);      // R1
        c.resistor (p0, gnd, 1e6);      // R2
        const auto x = follower (p0);   // IC1_D

        // the scoop
        const auto a = c.node(), b = c.node(), d = c.node(), p1 = c.node();
        c.resistor (x, b, 100e3);       // R3
        c.capacitor (x, a, 22e-9);      // C2
        c.resistor (a, gnd, 2.2e3);     // R4
        c.capacitor (a, d, 22e-9);      // C4
        c.resistor (d, gnd, 22e3);      // R5
        c.capacitor (b, d, 22e-9);      // C3
        c.capacitor (b, p1, 22e-9);     // C5
        c.resistor (p1, gnd, 100e3);    // R6

        // PRESENCE and DRIVE
        const auto m1 = c.node(), o1 = c.node(), l1 = c.node(), l1b = c.node();
        c.opAmp (p1, m1, o1, -swing, swing); // IC2_C
        c.resistor (m1, o1, 330e3);     // R7
        c.capacitor (m1, o1, 220e-12);  // C6
        c.capacitor (m1, l1, 10e-9);    // C7
        c.resistor (l1, l1b, 3.3e3);    // R8
        presencePot = c.resistor (l1b, gnd, pot / 2.0);
        const auto m2 = c.node(), o2 = c.node(), l2 = c.node();
        c.opAmp (o1, m2, o2, -swing, swing); // IC2_D
        c.resistor (m2, o2, 330e3);     // R9
        c.capacitor (m2, o2, 220e-12);  // C8
        c.resistor (m2, l2, 3.3e3);     // R10
        drivePot = c.resistor (l2, gnd, pot / 2.0);

        // the speaker: two low passes and the dip
        const auto q = c.node(), e = c.node(), ec = c.node(), s = c.node();
        c.resistor (o2, q, 10e3);       // R11
        c.resistor (q, gnd, 22e3);      // R12
        c.resistor (q, e, 22e3);        // R13
        c.resistor (e, ec, 10e3);       // R14
        c.capacitor (ec, gnd, 47e-9);   // C10
        c.resistor (e, s, 22e3);        // R15
        c.capacitor (s, gnd, 470e-12);  // C11
        const auto y1 = follower (s);   // IC2_A
        c.capacitor (e, y1, 10e-9);     // C9
        const auto f = c.node(), t = c.node();
        c.resistor (y1, f, 33e3);       // R16
        c.resistor (f, t, 33e3);        // R17
        c.capacitor (t, gnd, 1.2e-9);   // C13
        const auto y2 = follower (t);   // IC2_B
        c.capacitor (f, y2, 2.2e-9);    // C12
        const auto k = c.node(), h = c.node();
        c.capacitor (y2, k, 22e-9);     // C14
        c.capacitor (k, h, 47e-9);      // C15
        c.resistor (k, gnd, 6.2e3);     // R19
        c.resistor (y2, h, 22e3);       // R18
        const auto y3 = follower (h);   // IC1_A

        // BLEND, the gain stage, LEVEL
        const auto wet = c.node(), wiper = c.node(), m3 = c.node(), o3 = c.node(), lw = c.node();
        c.capacitor (y3, wet, 47e-9);   // C16
        blendDry = c.resistor (x, wiper, pot / 2.0);
        blendWet = c.resistor (wiper, wet, pot / 2.0);
        const auto mixed = follower (wiper); // IC1_C
        c.resistor (mixed, m3, 10e3);   // R20
        c.opAmp (gnd, m3, o3, -swing, swing); // IC1_B
        c.resistor (m3, o3, 22e3);      // R21
        c.capacitor (m3, o3, 33e-12);   // C17
        levelTop = c.resistor (o3, lw, pot / 2.0);
        levelBottom = c.resistor (lw, gnd, pot / 2.0);

        // BASS and TREBLE
        const auto n1 = c.node(), m4 = c.node(), o4 = c.node();
        c.capacitor (lw, n1, 100e-9);   // C18
        c.opAmp (gnd, m4, o4, -swing, swing); // IC3_A
        c.resistor (m4, o4, 1e6);       // R22
        c.capacitor (m4, o4, 33e-12);   // C21
        const auto ta = c.node(), tw = c.node(), tb = c.node();
        c.capacitor (n1, ta, 10e-9);    // C19
        trebleIn = c.resistor (ta, tw, pot / 2.0);
        trebleOut = c.resistor (tw, tb, pot / 2.0);
        c.capacitor (tb, o4, 10e-9);    // C20
        c.resistor (tw, m4, 3.3e3);     // R23
        const auto ba = c.node(), bw = c.node(), bb = c.node();
        c.resistor (n1, ba, 10e3);      // R25
        bassIn = c.resistor (ba, bw, pot / 2.0);
        bassOut = c.resistor (bw, bb, pot / 2.0);
        c.capacitor (ba, bw, 22e-9);    // C22
        c.capacitor (bw, bb, 22e-9);    // C23
        c.resistor (bb, o4, 10e3);      // R26
        c.resistor (bw, m4, 10e3);      // R24
        out = c.addProbe (o4);
        c.prepare (fs);
    }

    void reset()
    {
        c.setSource (input, 0.0);
        c.reset();
    }

    void setControls (const KnobValues& kv)
    {
        auto split = [this] (int first, int second, double turn) // 100k linear, the wiper leaving `first` as it turns up
        {
            c.setResistance (first, 10.0 + pot * turn);
            c.setResistance (second, 10.0 + pot * (1.0 - turn));
        };
        c.setResistance (presencePot, 1.0 + pot * (1.0 - (double) kv[presence]));
        c.setResistance (drivePot, 1.0 + pot * (1.0 - (double) kv[drive]));
        split (blendDry, blendWet, kv[blend]);
        c.setResistance (levelTop, 1.0 + pot * (1.0 - (double) kv[level]));
        c.setResistance (levelBottom, 0.05 + pot * (double) kv[level]);
        split (trebleOut, trebleIn, kv[treble]);
        split (bassOut, bassIn, kv[bass]);
        trim = kv[output] >= 0.5f ? 3.1623 : 1.0;
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return trim * c.probe (out);
    }

    const Circuit& circuit() const noexcept { return c; }

private:
    static constexpr double pot = 100e3;
    Circuit c;
    int input = 0, presencePot = 0, drivePot = 0, blendDry = 0, blendWet = 0, levelTop = 0, levelBottom = 0, trebleIn = 0,
        trebleOut = 0, bassIn = 0, bassOut = 0, out = 0;
    double trim = 1.0;
};
} // namespace bassdriver

class Tech21BassDriver final : public CircuitPedal<bassdriver::Model>
{
public:
    Tech21BassDriver() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec output { "Output", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Line" : "Inst"); } };
        output.isSwitch = true;
        output.positionNames = { "INST", "", "LINE" };
        return withHelp ({ "tech21bassdriver", "SansAmp Bass Driver DI", "Tech 21",
                           juce::Colour (0xff1a1b1c), juce::Colour (0xffe9d94f),
                           { { "Level", 0.5f, dial }, { "Blend", 1.0f, [] (float v) { return formatPercent (v); } }, { "Treble", 0.5f, dial },
                             { "Bass", 0.5f, dial }, { "Drive", 0.5f, dial }, { "Presence", 0.5f, dial }, output } },
                         { "Output level",
                           "How much of the SansAmp's amplifier sound there is against the direct signal. Bass, Treble and Level work on both",
                           "Cuts or boosts the highs by about 12 dB. Flat in the middle",
                           "Cuts or boosts the lows by about 12 dB. Flat in the middle",
                           "How hard the amplifier is pushed: clean to gnarly",
                           "Upper harmonics and attack. Turn down for a smoother top",
                           "Line is 10 dB louder, for a mixer or a power amp. Inst suits a pedalboard" });
    }
};
} // namespace pe
