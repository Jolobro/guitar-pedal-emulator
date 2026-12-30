#pragma once

// Hughes & Kettner Tubeman II: a three-channel guitar preamp round one 12AX7, at component level.
//
// Every part from H&K's own service documentation (schematic "TUBE MAN 2", 10.11.97; designators are H&K's):
//   input stage (+6 dB) -> a 150 Hz high pass -> booster (+10 dB, +37 dB in channel 3) -> the channel's own gain stage
//     CH 1  VOLUME, +20 dB of highs over +8 dB of lows: clean
//     CH 2  GAIN, +30 dB
//     CH 3  GAIN with a shelving network round it, +27 dB into two zeners (3.9 and 4.7 V)
//   -> first half of the tube (10k cathode resistor: biased cold) -> a coupling network -> second half
//   -> BASS / MID / TREBLE -> CH 1: a limiter of two 6.8 V zeners; CH 2: VOLUME; CH 3: the VOICING filter and VOLUME
//   -> MASTER -> a 120 Hz high pass with a bump -> TO GUITAR POWER AMP, and through the Red Box filter -> TO MIXER.
// What the relays and the 4053 switches do in each channel was worked out from both pages of the schematic:
//   channel 2 also bypasses part of the first cathode (4k7 + 470n) and shunts the coupling network (4n7 + 82k),
//   channel 3 feeds the tube through 47k instead of 470k and puts 1n from the first plate to ground.
//
// Judgment calls: the op-amps (NE5532 on +/-12 V) swing 10.5 V; the zeners' knees. The levels are the real ones, in
// volts. The real one can't be bypassed and has both outputs at once: here OUTPUT picks one.

#include "CircuitKit.h"
#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace tubeman
{
using cs::Circuit;

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume1, gain2, volume2, gain3, voicing, volume3, bass, mid, treble, master, channel, output };

    static constexpr double supply = 280.0, swing = 10.5;

    void prepare (double fs)
    {
        for (int ch = 0; ch < 3; ++ch)
        {
            buildFront (channels[(size_t) ch], ch, fs);
            buildTube (channels[(size_t) ch], ch, fs);
            buildOutput (channels[(size_t) ch], ch, fs);
        }
    }

    void reset()
    {
        auto& c = channels[(size_t) active];
        c.front.setSource (c.frontIn, 0.0);
        c.tube.setSource (c.tubeIn, 0.0);
        c.post.setSource (c.postIn, 0.0);
        c.front.reset();
        c.tube.reset();
        c.post.reset();
    }

    void setControls (const KnobValues& k)
    {
        const auto picked = rotaryIndex (k[channel], 3);
        const bool switched = picked != active;
        active = picked;
        auto& c = channels[(size_t) active];
        auto pot = [] (Circuit& in, int top, int bottom, double ohms, double turn)
        {
            in.setResistance (top, std::max (1.0, ohms * (1.0 - turn)));
            in.setResistance (bottom, std::max (0.1, ohms * turn));
        };
        pot (c.front, c.gainTop, c.gainBottom, 250e3, cs::audioTaper (k[active == 0 ? volume1 : active == 1 ? gain2 : gain3]));
        pot (c.tube, c.trebleTop, c.trebleBottom, 250e3, cs::audioTaper (k[treble]));
        c.tube.setResistance (c.bassPot, 10.0 + 1e6 * cs::audioTaper (k[bass]));
        pot (c.tube, c.midTop, c.midBottom, 25e3, cs::audioTaper (k[mid]));
        if (active == 1)
            pot (c.post, c.volumeTop, c.volumeBottom, 10e3, k[volume2]);
        if (active == 2)
        {
            pot (c.post, c.volumeTop, c.volumeBottom, 10e3, k[volume3]);
            c.post.setResistance (c.voicingLeft, 10.0 + 50e3 * (double) k[voicing]);
            c.post.setResistance (c.voicingRight, 10.0 + 50e3 * (1.0 - (double) k[voicing]));
        }
        pot (c.post, c.masterTop, c.masterBottom, 50e3, cs::audioTaper (k[master]));
        toMixer = k[output] >= 0.5f;
        if (switched)
            reset(); // the relays click on the real one too
    }

    double process (double vin) noexcept
    {
        auto& c = channels[(size_t) active];
        c.front.setSource (c.frontIn, vin);
        c.front.process();
        c.tube.setSource (c.tubeIn, c.front.probe (c.frontOut));
        c.tube.process();
        c.post.setSource (c.postIn, ck::softClip (c.tube.probe (c.tubeOut), -swing, swing, 0.05)); // IC3's follower
        c.post.process();
        return c.post.probe (toMixer ? c.mixerOut : c.ampOut);
    }

    /** For tests: the tube at rest. */
    double plate1Volts() const noexcept { return channels[(size_t) active].tube.v (channels[(size_t) active].plate1); }
    double plate2Volts() const noexcept { return channels[(size_t) active].tube.v (channels[(size_t) active].plate2); }
    double cathode1Volts() const noexcept { return channels[(size_t) active].tube.v (channels[(size_t) active].cathode1); }
    /** The solver of the hardest part, the tube's (0), or of what's before (1) or after it (2). */
    const Circuit& circuit (int part = 0) const noexcept { const auto& c = channels[(size_t) active]; return part == 0 ? c.tube : part == 1 ? c.front : c.post; }

private:
    struct Channel
    {
        Circuit front, tube, post;
        int frontIn = 0, frontOut = 0, gainTop = 0, gainBottom = 0;
        int tubeIn = 0, tubeOut = 0, trebleTop = 0, trebleBottom = 0, bassPot = 0, midTop = 0, midBottom = 0, plate1 = 0, plate2 = 0, cathode1 = 0;
        int postIn = 0, volumeTop = 0, volumeBottom = 0, voicingLeft = 0, voicingRight = 0, masterTop = 0, masterBottom = 0, ampOut = 0, mixerOut = 0;
    };

    /** Two zeners in series, back to back, between a and b: they conduct above `up` volts from a to b, `down` from b to a. */
    static void zeners (Circuit& c, int a, int b, double up, double down)
    {
        // at 1 mA; low-voltage zeners have a soft knee
        constexpr double is = 1e-9, n = 3.0, knee = 1.07;
        const auto x = c.node(), y = c.node();
        c.diode (a, x, is, n);
        c.voltageSource (x, b, up - knee);
        c.diode (b, y, is, n);
        c.voltageSource (y, a, down - knee);
    }

    /** From the input jack to the output of the channel's own op-amp. */
    static void buildFront (Channel& ch, int which, double fs)
    {
        auto& c = ch.front;
        const auto gnd = Circuit::gnd;
        c = {};
        c.setDcLeak (1e-12);
        const auto src = c.node(), a = c.node(), p1 = c.node(), m1 = c.node(), o1 = c.node(), l1 = c.node();
        ch.frontIn = c.voltageSource (src);
        c.resistor (src, a, 1e3);         // R1
        c.capacitor (a, p1, 22e-9);       // C1
        c.resistor (p1, gnd, 1e6);        // R2
        c.opAmp (p1, m1, o1, -swing, swing);
        c.resistor (m1, o1, 3.3e3);       // R3
        c.capacitor (m1, o1, 220e-12);    // C5
        c.resistor (m1, l1, 3.3e3);       // R4
        c.capacitor (l1, gnd, 10e-6);     // C3

        const auto p2 = c.node(), m2 = c.node(), o2 = c.node(), l2 = c.node(), bus = c.node();
        c.capacitor (o1, p2, 47e-9);      // C2
        c.resistor (p2, gnd, 22e3);       // R7
        c.opAmp (p2, m2, o2, -swing, swing);
        c.resistor (m2, o2, 15e3);        // R8
        c.capacitor (m2, o2, 220e-12);    // C7
        c.capacitor (m2, l2, 2.2e-6);     // C8
        c.resistor (l2, gnd, 6.8e3);      // R9
        if (which == 2)
            c.resistor (l2, gnd, 220.0);  // R44, switched in
        c.capacitor (o2, bus, 220e-9);    // C9
        c.resistor (bus, gnd, 10e3);      // R14

        const auto top = c.node(), wiper = c.node(), m3 = c.node(), o3 = c.node();
        ch.gainTop = c.resistor (top, wiper, 125e3);
        ch.gainBottom = c.resistor (wiper, gnd, 125e3);
        c.opAmp (wiper, m3, o3, -swing, swing);
        auto leg = [&] (double farads, double ohms)
        {
            const auto n = c.node();
            c.capacitor (m3, n, farads);
            c.resistor (n, gnd, ohms);
        };
        if (which == 0)
        {
            c.resistor (bus, top, 3.3e3);         // R103
            c.capacitor (top, wiper, 220e-12);    // C19
            c.resistor (m3, o3, 10e3);            // R21
            c.capacitor (m3, o3, 47e-12);         // C20
            leg (15e-9, 1e3);                     // C22, R22
            leg (470e-9, 6.8e3);                  // C21, R20
        }
        else if (which == 1)
        {
            c.resistor (bus, top, 3.3e3);         // R104
            c.capacitor (top, wiper, 470e-12);    // C18
            c.resistor (m3, o3, 15e3);            // R16
            c.capacitor (m3, o3, 47e-12);         // C15
            leg (2.2e-6, 1e3);                    // C16, R17
            leg (470e-9, 1e3);                    // C17, R18
        }
        else
        {
            const auto p = c.node(), q = c.node(), r = c.node();
            c.resistor (bus, p, 3.3e3);           // R105
            c.capacitor (p, top, 10e-9);          // C10
            c.resistor (p, q, 100e3);             // R10
            c.capacitor (q, gnd, 47e-9);          // C11
            c.resistor (q, wiper, 100e3);         // R11
            c.capacitor (top, r, 220e-12);        // C12
            c.resistor (r, wiper, 22e3);          // R12
            c.resistor (m3, o3, 10e3);            // R13
            zeners (c, o3, m3, 3.9 + 0.7, 4.7 + 0.7); // D1, D2
            leg (1e-6, 470.0);                    // C13, R15
        }
        ch.frontOut = c.addProbe (o3);
        c.prepare (fs);
    }

    /** The tube and the tone controls. */
    static void buildTube (Channel& ch, int which, double fs)
    {
        auto& c = ch.tube;
        const auto gnd = Circuit::gnd;
        c = {};
        c.setDcLeak (1e-12);
        const auto b = c.node(), src = c.node(), x = c.node(), y = c.node(), g = c.node(), g1 = c.node();
        c.voltageSource (b, gnd, supply);
        ch.tubeIn = c.voltageSource (src);
        if (which == 2)
        {
            c.capacitor (src, x, 100e-9);         // C14
            c.resistor (x, y, 16e3);              // R41
            c.resistor (y, gnd, 39e3);            // R42
            c.resistor (y, g, 47e3);              // R43
        }
        else
        {
            const auto n = c.node();
            c.resistor (src, x, 1e3);             // R23, R19
            c.capacitor (x, n, which == 0 ? 100e-9 : 47e-9);  // C75, C74
            c.resistor (n, y, which == 0 ? 18e3 : 27e3);      // R99, R98
            c.capacitor (n, y, which == 0 ? 4.7e-9 : 10e-9);  // C77, C76
            c.resistor (y, gnd, which == 0 ? 39e3 : 27e3);    // R100, R101
            c.resistor (y, g, 470e3);             // R49
            c.capacitor (y, g, 100e-12);          // C41
        }
        c.resistor (g, gnd, 1e6);                 // R48
        c.resistor (g, g1, 1e3);                  // R47

        const auto k1 = c.node(), p1 = c.node();
        c.triode (p1, g1, k1, {});
        c.capacitor (g1, p1, 1.7e-12);
        c.resistor (b, p1, 100e3);                // R50
        c.resistor (k1, gnd, 10e3);               // R46
        if (which == 1)
        {
            const auto n = c.node();
            c.resistor (k1, n, 4.7e3);            // R110
            c.capacitor (n, gnd, 470e-9);         // C80
        }
        if (which == 2)
            c.capacitor (p1, gnd, 1e-9);          // C43

        const auto n1 = c.node(), j = c.node(), n2 = c.node(), g2 = c.node(), k2 = c.node(), p2 = c.node();
        c.capacitor (p1, n1, 10e-9);              // C42
        c.resistor (n1, gnd, 330e3);              // R52
        c.capacitor (n1, n2, 2.2e-9);             // C78
        c.resistor (n1, j, 47e3);                 // R106
        c.resistor (j, n2, 47e3);                 // R107
        if (which == 1)
        {
            const auto n = c.node();
            c.capacitor (j, n, 4.7e-9);           // C79
            c.resistor (n, gnd, 82e3);            // R108
        }
        c.resistor (n2, g2, 220e3);               // R53
        c.triode (p2, g2, k2, {});
        c.capacitor (g2, p2, 1.7e-12);
        c.resistor (b, p2, 100e3);                // R51
        c.resistor (k2, gnd, 1e3);                // R45

        const auto t = c.node(), tt = c.node(), tw = c.node(), tb = c.node(), s = c.node(), mt = c.node(), mw = c.node(), u = c.node();
        c.capacitor (p2, t, 47e-9);               // C44
        c.capacitor (t, tt, 680e-12);             // C23
        ch.trebleTop = c.resistor (tt, tw, 125e3);
        ch.trebleBottom = c.resistor (tw, tb, 125e3);
        c.resistor (t, s, 33e3);                  // R24
        c.capacitor (s, gnd, 3.3e-9);             // C26
        c.capacitor (s, tb, 22e-9);               // C24
        ch.bassPot = c.resistor (tb, mt, 500e3);
        ch.midTop = c.resistor (mt, mw, 12.5e3);
        ch.midBottom = c.resistor (mw, gnd, 12.5e3);
        c.capacitor (s, mw, 22e-9);               // C25
        c.resistor (tw, u, 220e3);                // R25
        c.resistor (u, gnd, 47e3);                // R26
        ch.tubeOut = c.addProbe (u);
        ch.plate1 = p1; ch.plate2 = p2; ch.cathode1 = k1;
        c.prepare (fs);
    }

    /** From the tone controls' follower to both output jacks. */
    static void buildOutput (Channel& ch, int which, double fs)
    {
        auto& c = ch.post;
        const auto gnd = Circuit::gnd;
        c = {};
        c.setDcLeak (1e-12);
        const auto src = c.node(), bus = c.node();
        ch.postIn = c.voltageSource (src);
        if (which == 0)
        {
            const auto x = c.node();
            c.capacitor (src, x, 10e-6);          // C27
            c.resistor (x, bus, 470.0);           // R55
            zeners (c, bus, gnd, 7.5, 7.5);       // D12, D13
        }
        else if (which == 1)
        {
            const auto x = c.node(), top = c.node();
            c.capacitor (src, x, 10e-6);          // C27
            c.resistor (x, top, 4.7e3);           // R35
            ch.volumeTop = c.resistor (top, bus, 5e3);
            ch.volumeBottom = c.resistor (bus, gnd, 5e3);
        }
        else
        {
            // VOICING: a tilting notch, then a 2.2x low pass
            const auto x = c.node(), a = c.node(), bb = c.node(), cc = c.node(), d = c.node(), dl = c.node(), r = c.node(),
                       p = c.node(), m = c.node(), o = c.node(), y = c.node(), top = c.node();
            c.capacitor (src, x, 220e-9);         // C28
            c.resistor (x, a, 4.7e3);             // R27
            c.capacitor (a, bb, 1e-9);            // C32
            c.resistor (a, cc, 33e3);             // R28
            c.capacitor (a, d, 47e-9);            // C30
            c.capacitor (d, dl, 47e-9);           // C31
            c.resistor (dl, gnd, 2.2e3);          // R29
            c.capacitor (cc, r, 22e-9);           // C29
            ch.voicingLeft = c.resistor (d, gnd, 25e3);
            ch.voicingRight = c.resistor (r, gnd, 25e3);
            c.resistor (cc, bb, 47e3);            // R30
            c.resistor (bb, gnd, 100e3);          // R31
            c.resistor (bb, p, 47e3);             // R32
            c.capacitor (p, gnd, 330e-12);        // C33
            c.opAmp (p, m, o, -swing, swing);
            c.resistor (m, gnd, 12e3);            // R33
            c.resistor (m, o, 15e3);              // R34
            c.capacitor (bb, o, 680e-12);         // C34
            c.capacitor (o, y, 10e-6);            // C35
            c.resistor (y, top, 220.0);           // R38
            ch.volumeTop = c.resistor (top, bus, 5e3);
            ch.volumeBottom = c.resistor (bus, gnd, 5e3);
        }

        const auto w = c.node(), m = c.node(), o = c.node();
        c.resistor (bus, gnd, 470e3);             // R56
        ch.masterTop = c.resistor (bus, w, 25e3);
        ch.masterBottom = c.resistor (w, gnd, 25e3);
        c.resistor (w, gnd, 470e3);               // R37
        c.opAmp (w, m, o, -swing, swing);
        c.resistor (m, gnd, 10e3);                // R39
        c.resistor (m, o, 10e3);                  // R40
        c.capacitor (m, o, 47e-12);               // C36

        const auto e = c.node(), f = c.node(), amp = c.node();
        c.capacitor (o, e, 100e-9);               // C45
        c.capacitor (e, f, 100e-9);               // C46
        c.resistor (f, gnd, 47e3);                // R57
        c.vcvs (amp, gnd, f, gnd, 1.0);           // IC7
        c.resistor (e, amp, 3.9e3);               // R58
        ch.ampOut = c.addProbe (amp);

        // the Red Box: a loudspeaker in three coils
        const auto r1 = c.node(), n1 = c.node(), l1 = c.node(), n2 = c.node(), n3 = c.node(), i = c.node(), mm = c.node(), ml = c.node(), mix = c.node();
        c.resistor (amp, r1, 3.3e3);              // R61
        c.capacitor (r1, n1, 470e-9);             // C47
        c.resistor (n1, l1, 100.0);               // R62
        c.capacitor (l1, gnd, 220e-9);            // C48
        c.inductor (l1, gnd, 4.7e-3);             // L1
        auto trap = [&] (int at, double farads, double henries)
        {
            const auto t1 = c.node(), t2 = c.node();
            c.resistor (at, t1, 10.0);
            c.capacitor (t1, t2, farads);
            c.inductor (t2, gnd, henries);
        };
        trap (n1, 150e-9, 2.2e-3);                // R63, C49, L2
        c.resistor (n1, n2, 100.0);               // R64
        c.capacitor (n2, gnd, 100e-9);            // C51
        c.resistor (n2, n3, 100.0);               // R66
        trap (n3, 150e-9, 470e-6);                // R65, C50, L3
        c.resistor (n3, i, 100.0);                // R67
        c.capacitor (i, gnd, 47e-9);              // C52
        c.resistor (i, gnd, 10e3);                // R68
        c.opAmp (i, mm, mix, -swing, swing);
        c.resistor (mm, mix, 22e3);               // R69
        c.resistor (mm, ml, 1e3);                 // R70
        c.capacitor (ml, gnd, 10e-6);             // C53
        ch.mixerOut = c.addProbe (mix);
        c.prepare (fs);
    }

    std::array<Channel, 3> channels;
    int active = 0;
    bool toMixer = false;
};
} // namespace tubeman

class HKTubeman final : public CircuitPedal<tubeman::Model>
{
public:
    HKTubeman() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec channel { "Channel", 0.5f, [] (float v) { return juce::StringArray { "1 Clean", "2 Crunch", "3 Lead" }[rotaryIndex (v, 3)]; } };
        channel.isSwitch = true;
        channel.rotaryNames = { "1 Clean", "2 Crunch", "3 Lead" };
        KnobSpec output { "Output", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Mixer" : "Amp"); } };
        output.isSwitch = true;
        output.positionNames = { "AMP", "", "MIXER" };
        return withHelp ({ "hktubeman", "Tubeman II", "Hughes & Kettner",
                           juce::Colour (0xff222327), juce::Colour (0xffe8e8ea),
                           { { "Ch1 Volume", 0.55f, dial }, { "Ch2 Gain", 0.5f, dial }, { "Ch2 Volume", 0.5f, dial },
                             { "Ch3 Gain", 0.6f, dial }, { "Ch3 Voicing", 0.5f, dial }, { "Ch3 Volume", 0.5f, dial },
                             { "Bass", 0.3f, dial }, { "Mid", 0.35f, dial }, { "Treble", 0.2f, dial }, { "Master", 0.5f, dial }, channel, output } },
                         { "Level of channel 1, the clean one. Turned up, it warms the tube a little",
                           "Distortion of channel 2, from a light edge to a full crunch", "Level of channel 2",
                           "Distortion of channel 3, the lead channel", "Shapes channel 3's mids", "Level of channel 3",
                           "Lows, for all channels. With all three at 0 the tone is flat", "Mids, for all channels", "Highs, for all channels", "Output level, for all channels",
                           "Which of the three channels is on", "Amp: into a guitar amp or another pedal. Mixer: with the Red Box loudspeaker filter, to go straight to the speakers" });
    }
};
} // namespace pe
