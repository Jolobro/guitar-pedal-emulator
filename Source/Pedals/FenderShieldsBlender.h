#pragma once

// Fender Shields Blender (2023): Kevin Shields' own 1970s Fender Blender, copied, with a sag stage, a
// sub-octave stage and a switch for the octave-up.
//
// Sources: the owner's manual (every control's job, both modes, 100k in, 15k / 1k out) and Phillip
// Bryant's schematic of the original Blender (Fuzz Central). The Shields additions have no published
// schematic: they are behavioural, built to the manual's descriptions, and marked GUESS below.
//
// The original Blender, simulated at component level in three solvers (9 V):
//   A: 15k, .1u into Q1 (47k collector, 1k5 emitter; bias 150k to ground and 560k from Q2's emitter
//      through 120k / .05u). Q2 follower, 10k. 10u into SUSTAIN (10k-A), whose foot stands on 680R:
//      that foot is also the "dry" end of the Blend pot.
//   B: .1u into Q3, a phase splitter (220k / 150k, 8k2 / 8k2). Each phase through 10u, 27k to ground
//      and a germanium diode into Q4's base (100k up): the lower of the two phases wins, which folds
//      the wave over and doubles it. Q4 (10k, 820R || 10u), 10u, two germanium clippers.
//   C: 10u into the TONE network (27k + .1u against 3n + 25k-B + 3k9). S1 feeds VOLUME (50k-A) from the
//      Tone wiper, or for Tone Boost (here "Expand") straight from the clippers through 47k, with the Tone wiper
//      still joined through 100k. 10u + 10k into Q5 (150k / 18k, 10k, 820R || 10u, 3k9 + 1n feedback).
//      10u into BLEND (100k-B), its wiper through .1u to the output.
//   The solvers split at the Sustain wiper and the clippers, each side loaded with what the next
//   one draws. What leaks back from Q5 through the 100k Blend pot into the 680R (under 1%) is left out.
//
// GUESSES
//   - Transistors: 2N5088-class with hFE 400 (the 1970s units used 2N3391A-class parts, hFE 250-500).
//   - Octave-up off: Q4 is fed from Q3's emitter through 10k, past the rectifiers, so nothing folds. Both
//     27k resistors stay in circuit and Q4 keeps its bias.
//   - Sag: a trigger on the input level discharges the supply of the fuzz transistors (Q3 and Q4), which
//     then recharges. (Q5, after the Volume pot, keeps its 9 V: sagged too, it thumps far louder than the fuzz.)
//     Sag sets how deep and how long. While the input stays above the trigger it fires again,
//     which is the manual's "semi-chaotic tremolo". At low Sag only a note's attack can fire it.
//   - Sub-octave: one octave down, a comparator and flip-flop divider that follows the note's level a
//     little, low-passed. It is mixed in after the fuzz and is not sagged (Premier Guitar: strong
//     octave-down settings make the sag less nuanced).
//   - Octave mode's fuzz passes Q5 with the Volume pot parked at 6.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace shields
{
using cs::Circuit;
constexpr double geIs = 2.0e-7, geN = 1.35; // 1N34A
inline cs::BjtModel transistor() { return { 5.9e-15, 400.0, 3.0, 1.0 }; }

/** The sag stage: watches the input, returns the fuzz transistors' supply voltage. */
class SagSupply
{
public:
    static constexpr double full = 9.0;

    void prepare (double newFs) noexcept
    {
        fs = newFs;
        fastFall = std::exp (-1.0 / (0.012 * fs));
        slowRise = 1.0 - std::exp (-1.0 / (0.025 * fs));
        slowFall = 1.0 - std::exp (-1.0 / (0.250 * fs));
        discharge = 1.0 - std::exp (-1.0 / (0.006 * fs));
        release = 1.0 - std::exp (-1.0 / (0.020 * fs));
        lampFall = std::exp (-1.0 / (0.060 * fs));
        reset();
    }

    void reset() noexcept { fast = slow = lamp = 0.0; supply = full; hold = 0; }

    void setControls (bool isOn, double trigger, double amount) noexcept
    {
        on = isOn;
        sag = amount;
        // 1 = only a hard strum (0.7 V), 10 = any touch (4 mV)
        threshold = 0.7 * std::pow (0.004 / 0.7, trigger);
        floorVolts = 6.8 - 4.6 * std::pow (amount, 0.7);
        holdSeconds = 0.006 + 0.060 * amount * amount;
        recoverSeconds = 0.012 + 0.095 * amount * amount;
    }

    double process (double vin) noexcept
    {
        fast = std::max (std::abs (vin), fast * fastFall);
        slow += (fast > slow ? slowRise : slowFall) * (fast - slow);
        lamp *= lampFall;
        if (! on)
        {
            hold = 0;
            supply += release * (full - supply);
            return supply;
        }

        // a sustained note counts only as far as Sag is up; an attack always counts
        const auto drive = std::max (0.0, fast - slow * (1.3 - 0.3 * sag)) + sag * std::min (fast, slow);
        if (hold <= 0 && drive > threshold && supply > full - 0.12 * (full - floorVolts))
            hold = (int) (holdSeconds * fs * (0.7 + 0.6 * std::min (1.0, threshold / std::max (1e-6, fast))));
        if (hold > 0)
        {
            --hold;
            lamp = 1.0;
            supply += discharge * (floorVolts - supply);
        }
        else
        {
            // the weaker the input gets, the lazier the recharge: the tremolo slows to a stop
            const auto weak = std::min (1.0, threshold / std::max (1e-6, fast));
            supply += (full - supply) / (recoverSeconds * (0.7 + 0.8 * weak) * fs);
        }
        return supply;
    }

    double light() const noexcept { return lamp; }

private:
    double fs = 192000.0, fast = 0, slow = 0, lamp = 0, supply = full;
    double fastFall = 0, slowRise = 0, slowFall = 0, discharge = 0, release = 0, lampFall = 0;
    double sag = 0, threshold = 1, floorVolts = 6, holdSeconds = 0.01, recoverSeconds = 0.01;
    int hold = 0;
    bool on = false;
};

/** The sub-octave stage: one note at a time, a square wave an octave down. */
class SubOctave
{
public:
    void prepare (double fs) noexcept
    {
        input = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 220.0 / fs);
        output = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 900.0 / fs);
        block = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 25.0 / fs);
        fall = std::exp (-1.0 / (0.045 * fs));
        smooth = 1.0 - std::exp (-1.0 / (0.006 * fs));
        reset();
    }

    void reset() noexcept { l1 = l2 = dc = peak = level = o1 = o2 = 0.0; high = false; state = 1.0; }

    double process (double vin) noexcept
    {
        dc += block * (vin - dc);
        l1 += input * (vin - dc - l1);
        l2 += input * (l1 - l2);
        peak = std::max (std::abs (l2), peak * fall);
        // hysteresis rides on the note's own level, so overtones don't clock the divider
        const auto h = std::max (4.0e-4, 0.35 * peak);
        if (! high && l2 > h) { high = true; state = -state; }
        else if (high && l2 < -h) high = false;
        const auto target = peak > 1.2e-3 ? std::pow (std::min (1.0, peak / 0.15), 0.4) : 0.0;
        level += smooth * (target - level);
        o1 += output * (state * level - o1);
        o2 += output * (o1 - o2);
        return o2;
    }

private:
    double input = 0, output = 0, block = 0, fall = 0, smooth = 0;
    double l1 = 0, l2 = 0, dc = 0, peak = 0, level = 0, o1 = 0, o2 = 0, state = 1.0;
    bool high = false;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { fuzzLevel, octaveLevel, sagTrigger, sagLevel, volume, blend, tone, octaveUp, sustain, octaveStage, sagStage, expand };

    void prepare (double fs)
    {
        a = {};
        b = {};
        c = {};
        const auto q = transistor();
        // A: Q1, Q2, Sustain
        {
            const auto vcc = a.node(), in = a.node(), rin = a.node(), base = a.node(), c1 = a.node(), e1 = a.node(), e2 = a.node();
            const auto fb = a.node(), top = a.node(), wiper = a.node(), foot = a.node();
            a.voltageSource (vcc, Circuit::gnd, 9.0);
            input = a.voltageSource (in);
            a.resistor (in, rin, 15e3);
            a.capacitor (rin, base, 100e-9);
            a.resistor (base, Circuit::gnd, 150e3);
            a.resistor (base, fb, 560e3);
            a.resistor (vcc, c1, 47e3);
            a.bjt (c1, base, e1, false, q);
            a.resistor (e1, Circuit::gnd, 1.5e3);
            a.bjtActive (vcc, c1, e2, false, q);
            a.resistor (e2, Circuit::gnd, 10e3);
            a.resistor (e2, fb, 120e3);
            a.capacitor (fb, Circuit::gnd, 50e-9);
            a.capacitor (e2, top, 10e-6);
            sustainTop = a.resistor (top, wiper, 5e3);
            sustainBottom = a.resistor (wiper, foot, 5e3);
            a.resistor (foot, Circuit::gnd, 680.0);
            a.resistor (wiper, Circuit::gnd, 89e3); // Q3's bias network, seen through its .1u
            wiperProbe = a.addProbe (wiper);
            footProbe = a.addProbe (foot);
            nodes[0] = c1; nodes[1] = e2;
            a.prepare (fs);
        }
        // B: Q3 .. Q5
        {
            const auto vcc = b.node(), in = b.node();
            supply = b.voltageSource (vcc, Circuit::gnd, 9.0);
            fuzzIn = b.voltageSource (in);
            const auto b3 = b.node(), c3 = b.node(), e3 = b.node();
            b.capacitor (in, b3, 100e-9);
            b.resistor (vcc, b3, 220e3);
            b.resistor (b3, Circuit::gnd, 150e3);
            b.resistor (vcc, c3, 8.2e3);
            b.resistor (e3, Circuit::gnd, 8.2e3);
            b.bjt (c3, b3, e3, false, q);
            const auto up = b.node(), down = b.node(), leg = b.node(), b4 = b.node(), c4 = b.node(), e4 = b.node();
            b.capacitor (c3, up, 10e-6);
            b.capacitor (e3, down, 10e-6);
            b.resistor (down, Circuit::gnd, 27e3);
            b.resistor (up, Circuit::gnd, 1e6);  // keeps the unused side of the switch at 0 V
            b.resistor (leg, Circuit::gnd, 27e3);
            foldOn = b.resistor (up, leg, 10.0);
            foldOff = b.resistor (down, leg, openSwitch);
            straight = b.resistor (down, b4, openSwitch);
            b.diode (b4, leg, geIs, geN);
            b.diode (b4, down, geIs, geN);
            b.resistor (vcc, b4, 100e3);
            b.resistor (vcc, c4, 10e3);
            b.bjt (c4, b4, e4, false, q);
            b.resistor (e4, Circuit::gnd, 820.0);
            b.capacitor (e4, Circuit::gnd, 10e-6);
            const auto clip = b.node(), l0 = b.node(), l1 = b.node(), l2 = b.node();
            b.capacitor (c4, clip, 10e-6);
            b.diodePair (clip, Circuit::gnd, geIs, geN);
            // what the tone network draws: 27k into .1u, the 3n branch, and (Expand) 47k into Volume
            b.capacitor (clip, l0, 10e-6);
            b.resistor (l0, l1, 27e3);
            b.capacitor (l1, Circuit::gnd, 100e-9);
            b.capacitor (l0, l2, 3e-9);
            b.resistor (l2, Circuit::gnd, 16e3);
            boostLoad = b.resistor (l0, Circuit::gnd, openSwitch);
            clipProbe = b.addProbe (clip);
            nodes[2] = c3; nodes[3] = e3; nodes[4] = b4; nodes[5] = c4;
            b.prepare (fs);
        }
        // C: Tone, Volume, Q5 and Blend
        {
            const auto steady = c.node(), in = c.node(), dry = c.node();
            c.voltageSource (steady, Circuit::gnd, 9.0);
            lastIn = c.voltageSource (in);
            dryIn = c.voltageSource (dry);
            const auto t = c.node(), low = c.node(), th = c.node(), tw = c.node(), tl = c.node(), v = c.node(), vw = c.node();
            c.capacitor (in, t, 10e-6);
            c.resistor (t, low, 27e3);
            c.capacitor (low, Circuit::gnd, 100e-9);
            c.capacitor (t, th, 3e-9);
            toneTop = c.resistor (th, tw, 12.5e3);
            toneBottom = c.resistor (tw, tl, 12.5e3);
            c.resistor (tl, low, 3.9e3);
            normal = c.resistor (tw, v, 10.0);       // S1, with the 100k that always joins them
            boost = c.resistor (t, v, openSwitch);   // S1's other side, through 47k
            volumeTop = c.resistor (v, vw, 25e3);
            volumeBottom = c.resistor (vw, Circuit::gnd, 25e3);
            const auto k1 = c.node(), b5 = c.node(), c5 = c.node(), e5 = c.node(), f5 = c.node();
            c.capacitor (vw, k1, 10e-6);
            c.resistor (k1, b5, 10e3);
            c.resistor (steady, b5, 150e3);
            c.resistor (b5, Circuit::gnd, 18e3);
            c.resistor (b5, f5, 3.9e3);
            c.capacitor (f5, c5, 1e-9);
            c.resistor (steady, c5, 10e3);
            c.bjt (c5, b5, e5, false, q);
            c.resistor (e5, Circuit::gnd, 820.0);
            c.capacitor (e5, Circuit::gnd, 10e-6);
            const auto top = c.node(), bw = c.node(), out = c.node();
            c.capacitor (c5, top, 10e-6);
            blendTop = c.resistor (top, bw, 50e3);
            blendBottom = c.resistor (bw, dry, 50e3);
            c.capacitor (bw, out, 100e-9);
            c.resistor (out, Circuit::gnd, 470e3);   // whatever comes next
            topProbe = c.addProbe (top);
            outProbe = c.addProbe (out);
            nodes[6] = c5;
            c.prepare (fs);
        }
        sag.prepare (fs);
        sub.prepare (fs);
        modeStep = 1.0 - std::exp (-1.0 / (0.004 * fs));
        fuzzBlock = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 12.0 / fs);
        reset();
    }

    void reset()
    {
        a.reset();
        b.setSource (supply, SagSupply::full);
        b.setSource (fuzzIn, 0.0);
        b.reset();
        c.setSource (lastIn, 0.0);
        c.setSource (dryIn, 0.0);
        c.reset();
        sag.reset();
        sub.reset();
        mode = modeTarget;
        fuzzDc = 0.0;
    }

    void setControls (const KnobValues& k)
    {
        // rotation -> resistance from the clockwise lug to the wiper, and on to the other lug
        auto split = [] (Circuit& net, int top, int bottom, double total, double share)
        {
            share = std::clamp (share, 0.0, 1.0);
            net.setResistance (top, std::max (1.0, total * (1.0 - share)));
            net.setResistance (bottom, std::max (1.0, total * share));
        };
        const bool octaves = k[octaveStage] >= 0.5f, folded = k[octaveUp] >= 0.5f, expanded = k[expand] >= 0.5f;
        split (a, sustainTop, sustainBottom, 10e3, cs::audioTaper (k[sustain]));
        split (c, toneTop, toneBottom, 25e3, k[tone]);
        split (c, volumeTop, volumeBottom, 50e3, cs::audioTaper (octaves ? 0.6 : (double) k[volume]));
        split (c, blendTop, blendBottom, 100e3, k[blend]);
        b.setResistance (foldOn, folded ? 10.0 : openSwitch);
        b.setResistance (foldOff, folded ? openSwitch : 10.0);
        b.setResistance (straight, folded ? openSwitch : 10e3);
        c.setResistance (normal, expanded ? 100e3 : 10.0);
        c.setResistance (boost, expanded ? 47e3 : openSwitch);
        b.setResistance (boostLoad, expanded ? 80e3 : openSwitch);
        sag.setControls (k[sagStage] >= 0.5f, k[sagTrigger], k[sagLevel]);
        modeTarget = octaves ? 1.0 : 0.0;
        fuzzGain = cs::audioTaper (k[fuzzLevel]);
        subGain = subVolts * cs::audioTaper (k[octaveLevel]);
    }

    double process (double vin) noexcept
    {
        a.setSource (input, vin);
        a.process();
        volts = sag.process (vin);
        b.setSource (supply, volts);
        b.setSource (fuzzIn, a.probe (wiperProbe));
        b.process();
        c.setSource (lastIn, b.probe (clipProbe));
        c.setSource (dryIn, a.probe (footProbe));
        c.process();
        const auto divided = sub.process (vin);

        mode += modeStep * (modeTarget - mode);
        const auto fuzz = c.probe (topProbe);
        fuzzDc += fuzzBlock * (fuzz - fuzzDc);
        // Octave Blender mode: an op-amp mixer on the 9 V supply, no dry signal
        const auto mixed = 4.0 * std::tanh ((fuzzGain * (fuzz - fuzzDc) + subGain * divided) / 4.0);
        return c.probe (outProbe) * (1.0 - mode) + mixed * mode;
    }

    double light (int index) const noexcept { return index == 0 ? sag.light() : 0.0; }

    /** For tests. */
    double supplyVolts() const noexcept { return volts; }
    const Circuit& circuit() const noexcept { return b; }
    std::vector<std::pair<juce::String, double>> operatingPoint() const
    {
        return { { "Q1c", a.v (nodes[0]) }, { "Q2e", a.v (nodes[1]) }, { "Q3c", b.v (nodes[2]) }, { "Q3e", b.v (nodes[3]) },
                 { "Q4b", b.v (nodes[4]) }, { "Q4c", b.v (nodes[5]) }, { "Q5c", c.v (nodes[6]) } };
    }

private:
    static constexpr double openSwitch = 1.0e8, subVolts = 1.2;
    Circuit a, b, c;
    SagSupply sag;
    SubOctave sub;
    std::array<int, 7> nodes {};
    int input = 0, sustainTop = 0, sustainBottom = 0, wiperProbe = 0, footProbe = 0;
    int supply = 0, fuzzIn = 0, dryIn = 0, foldOn = 0, foldOff = 0, straight = 0, toneTop = 0, toneBottom = 0, normal = 0, boost = 0;
    int volumeTop = 0, volumeBottom = 0, blendTop = 0, blendBottom = 0, topProbe = 0, clipProbe = 0, boostLoad = 0, lastIn = 0, outProbe = 0;
    double mode = 0, modeTarget = 0, modeStep = 0, fuzzBlock = 0, fuzzDc = 0, fuzzGain = 0, subGain = 0, volts = 9.0;
};

inline juce::String dial (float v) { return juce::String (1.0f + v * 9.0f, 1); } // printed 1 to 10
} // namespace shields

class FenderShieldsBlender final : public CircuitPedal<shields::Model>
{
public:
    FenderShieldsBlender() : CircuitPedal (makeInfo()) {} // 4x: at 2x high notes alias 5-10 dB more

    static PedalInfo makeInfo()
    {
        auto button = [] (const juce::String& name, float value, bool stomp)
        {
            KnobSpec s { name, value, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
            s.isSwitch = ! stomp;
            s.isFootswitch = stomp;
            return s;
        };
        return withHelp ({ "fendershieldsblender", "Shields Blender", "Fender",
                           juce::Colour (0xffc9cbcd), juce::Colour (0xff17181a),
                           {
                               { "Fuzz Level", 0.5f, shields::dial },
                               { "Octave Level", 0.5f, shields::dial },
                               { "Sag Trigger", 0.6f, shields::dial },
                               { "Sag Level", 0.6f, shields::dial },
                               { "Volume", 0.4f, shields::dial },
                               { "Blend", 0.85f, shields::dial },
                               { "Tone", 0.5f, shields::dial },
                               button ("Octave Up", 1.0f, false),
                               { "Sustain", 0.6f, shields::dial },
                               button ("Octave Stage", 0.0f, true),
                               button ("Sag Stage", 0.0f, true),
                               button ("Expand", 0.0f, true),
                           } },
                         { "Volume of the fuzz while the Octave stage is on",
                           "Volume of the sub-octave while the Octave stage is on",
                           "How easily your playing sets off the sag. 10: any touch. 1: only a hard strum",
                           "How deep and how long the sound ducks. 10: a chaotic tremolo. 1: only the attack changes",
                           "Volume of the fuzz (not used while the Octave stage is on)",
                           "1: your dry guitar. 10: fuzz only (not used while the Octave stage is on)",
                           "Darker to brighter fuzz",
                           "Adds the octave above to the fuzz, as the original Blender always did",
                           "How much fuzz",
                           "Red: original Blender. White: fuzz plus a sub-octave, with no dry guitar",
                           "Starves the fuzz of voltage when you play hard, so it ducks and sputters",
                           "Louder fuzz with more mids and highs (the original's Tone Boost)" });
    }
};
} // namespace pe
