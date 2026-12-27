#pragma once

// Death By Audio Fuzz War: the pedal as it's made now, and the very different first one behind a switch.
//
// NEW, four transistors: a Big Muff with most of it changed. From FuzzDog's trace of a real one ("Raw Fuzz V2", 2015),
// which Dirtbox Layouts' tested layout (2019) matches part for part; Death By Audio's manual for what the knobs do.
//   In: 1M to ground, 1k5, 100n -> Q1 (100k to ground, 470k || 470p back from the collector, 390R, 15k).
//   100n -> the WIPER of FUZZ (100k): one end goes on to Q2, the other to ground through 1k. Turned down, the pot
//     loads Q1 with 1k through that 100n, a high-pass, and puts 100k in front of Q2: not a mute but the "tone shifter"
//     the manual promises at the lowest setting. Then booster, overdrive, distortion, fuzz.
//   100n, 8k2 -> Q2 (as Q1, but 100R), with no diodes; 100n, 8k2 -> Q3 (470k, 390R, 15k), where 43k in series with two
//     1N34A and 100n from base to collector leave a gain of 5 once the diodes conduct, so that it clips on the supply too.
//   Tone, three curves in one: 33k / 100n lows at one end of TONE (100k), 2n2 into 6k8 + 6n8 (a shelf, not the Muff's
//     high-pass) at the other, and 680p straight past the pot.
//   100n -> Q4 (430k / 100k, 10k, 2k2), 100n -> VOLUME (100k).
//
// FIRST, seven transistors, all upside down (collector and emitter swapped, "reverse beta"). From PCB Guitar Mania's
// schematic, made from several units ("Death by Fuzz I", 2019).
//   Five stages in a row: 680n into the base, 820k up from it, 120k or 180k up from the emitter, which is the output
//     here, and 390R from the collector to ground. The first one's 390R goes through FUZZ, a trimmer inside the real
//     pedal. Then 680n into two 1N34A to ground, a Big Muff tone control (33k / 140n, 220n / 33k, 100k), and two more
//     such stages (910k, 180k), the first with 27k and two 1N34A from base to output. VOLUME is 1M wired backwards.
//
// Judgment calls:
//   - The pots are linear, VOLUME too: that's what both traces found. It's loud by 9 o'clock, as owners say.
//   - Upside down, a transistor's gain is its reverse one, which varies a lot from part to part and decides everything
//     here: at 4 the first version sustains for ever, at 10 it only sputters. 6 gives FUZZ its range.
//   - The first version's last stage swings over the whole supply and would be 14 dB louder. It's brought down to the
//     level of the new one, so that the switch compares the sound.
//   - The guitar is a 5k source, as in the other fuzzes.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace fuzzwar
{
using cs::Circuit;

enum Knob { volume, fuzz, tone, version, numKnobs };

constexpr double supply = 8.8;                      // 9 V through a 1N5817
constexpr double geIs = 2.0e-7, geN = 1.35;         // 1N34A
constexpr double pot = 100e3, guitarOhms = 5e3, nextOhms = 1e6;
constexpr double firstTrim = 0.2;                   // the first version's level (see above)

inline cs::BjtModel n2n5088() { return { 5.9e-15, 500.0, 6.0, 1.0 }; }

/** What's left of a pot on one side of its wiper. */
inline double share (double ohms, double turned) noexcept { return 1.0 + ohms * std::clamp (turned, 0.0, 1.0); }

/** The four-transistor circuit. */
class NewCircuit
{
public:
    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12);
        const auto rail = c.node(), guitar = c.node(), in = c.node();
        c.voltageSource (rail, Circuit::gnd, supply);
        input = c.voltageSource (guitar);
        c.resistor (guitar, in, guitarOhms);
        c.resistor (in, Circuit::gnd, 1e6);

        const auto q1 = stage (rail, in, 1.5e3, 390.0, 470e-12);
        const auto wiper = c.node(), toQ2 = c.node(), foot = c.node();
        c.capacitor (q1.collector, wiper, 100e-9);
        fuzzSeries = c.resistor (wiper, toQ2, 0.5 * pot);
        fuzzLoad = c.resistor (wiper, foot, 0.5 * pot);
        c.resistor (foot, Circuit::gnd, 1e3);

        const auto q2 = stage (rail, toQ2, 8.2e3, 100.0, 470e-12);
        const auto q3 = stage (rail, q2.collector, 8.2e3, 390.0, 0.0);
        const auto d1 = c.node(), d2 = c.node();
        c.resistor (q3.base, d1, 43e3);
        c.diodePair (d1, d2, geIs, geN);
        c.capacitor (d2, q3.collector, 100e-9);

        const auto high = c.node(), shelf = c.node(), low = c.node(), t = c.node();
        c.capacitor (q3.collector, t, 680e-12);
        c.capacitor (q3.collector, high, 2.2e-9);
        c.resistor (high, shelf, 6.8e3);
        c.capacitor (shelf, Circuit::gnd, 6.8e-9);
        c.resistor (q3.collector, low, 33e3);
        c.capacitor (low, Circuit::gnd, 100e-9);
        toneHigh = c.resistor (high, t, 0.5 * pot);
        toneLow = c.resistor (t, low, 0.5 * pot);

        const auto b4 = c.node(), c4 = c.node(), e4 = c.node(), top = c.node(), out = c.node();
        c.capacitor (t, b4, 100e-9);
        c.resistor (rail, b4, 430e3);
        c.resistor (b4, Circuit::gnd, 100e3);
        c.resistor (rail, c4, 10e3);
        c.resistor (e4, Circuit::gnd, 2.2e3);
        c.bjt (c4, b4, e4, false, n2n5088());
        c.capacitor (c4, top, 100e-9);
        volTop = c.resistor (top, out, 0.5 * pot);
        volBottom = c.resistor (out, Circuit::gnd, 0.5 * pot);
        c.resistor (out, Circuit::gnd, nextOhms);
        outProbe = c.addProbe (out);
        c.prepare (fs);
        rest = { c.v (q1.collector), c.v (q2.collector), c.v (q3.collector), c.v (c4) };
    }

    void reset() { c.reset(); }

    void set (const KnobValues& k)
    {
        c.setResistance (fuzzSeries, share (pot, 1.0 - k[fuzz]));
        c.setResistance (fuzzLoad, share (pot, k[fuzz]));
        c.setResistance (toneHigh, share (pot, 1.0 - k[tone]));
        c.setResistance (toneLow, share (pot, k[tone]));
        c.setResistance (volTop, share (pot, 1.0 - k[volume]));
        c.setResistance (volBottom, share (pot, k[volume]));
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.process();
        return c.probe (outProbe);
    }

    /** The four collectors' voltages with no signal, for tests. */
    std::array<double, 4> rest {};

private:
    struct Ends { int base, collector; };

    Ends stage (int rail, int from, double seriesOhms, double emitterOhms, double feedbackFarads)
    {
        const auto a = c.node(), b = c.node(), col = c.node(), e = c.node();
        c.resistor (from, a, seriesOhms);
        c.capacitor (a, b, 100e-9);
        c.resistor (b, Circuit::gnd, 100e3);
        c.resistor (b, col, 470e3);
        if (feedbackFarads > 0.0)
            c.capacitor (b, col, feedbackFarads);
        c.resistor (e, Circuit::gnd, emitterOhms);
        c.resistor (rail, col, 15e3);
        c.bjt (col, b, e, false, n2n5088());
        return { b, col };
    }

    Circuit c;
    int input = 0, fuzzSeries = 0, fuzzLoad = 0, toneHigh = 0, toneLow = 0, volTop = 0, volBottom = 0, outProbe = 0;
};

/** The seven-transistor circuit. It's solved in two halves, cut at the diodes to ground: they hold that point still
    enough that the first half only needs to know roughly what the second one draws from it (0.1 dB, and a third of
    the work saved). */
class FirstCircuit
{
public:
    void prepare (double fs)
    {
        {
            auto& c = fuzzHalf;
            c = {};
            c.setDcLeak (1e-12);
            const auto rail = c.node(), guitar = c.node(), in = c.node(), foot = c.node();
            c.voltageSource (rail, Circuit::gnd, supply);
            input = c.voltageSource (guitar);
            c.resistor (guitar, in, guitarOhms);
            c.resistor (in, Circuit::gnd, 1e6);
            fuzzPot = c.resistor (foot, Circuit::gnd, 0.5 * pot);
            const auto q1 = stage (c, rail, in, 820e3, 120e3, foot), q2 = stage (c, rail, q1.out, 820e3, 180e3, Circuit::gnd),
                       q3 = stage (c, rail, q2.out, 820e3, 120e3, Circuit::gnd), q4 = stage (c, rail, q3.out, 820e3, 180e3, Circuit::gnd),
                       q5 = stage (c, rail, q4.out, 820e3, 180e3, Circuit::gnd);
            const auto t = c.node(), next = c.node();
            c.capacitor (q5.out, t, 680e-9);
            c.diodePair (t, Circuit::gnd, geIs, geN);
            c.capacitor (toneControl (c, t, tonePots[0]), next, 680e-9);
            c.resistor (next, Circuit::gnd, 8e3); // about what Q6's base looks like
            clipProbe = c.addProbe (t);
            c.prepare (fs);
            rest = { c.v (q1.out), c.v (q2.out), c.v (q3.out), c.v (q4.out), c.v (q5.out) };
        }
        {
            auto& c = lastHalf;
            c = {};
            c.setDcLeak (1e-12);
            const auto rail = c.node(), t = c.node();
            c.voltageSource (rail, Circuit::gnd, supply);
            clipped = c.voltageSource (t);
            const auto q6 = stage (c, rail, toneControl (c, t, tonePots[1]), 910e3, 180e3, Circuit::gnd);
            const auto d = c.node();
            c.resistor (q6.base, d, 27e3);
            c.diodePair (d, q6.out, geIs, geN);
            const auto q7 = stage (c, rail, q6.out, 910e3, 180e3, Circuit::gnd);
            const auto wiper = c.node(), out = c.node();
            c.capacitor (q7.out, wiper, 680e-9);
            volLoad = c.resistor (wiper, Circuit::gnd, 0.5e6);
            volSeries = c.resistor (wiper, out, 0.5e6);
            c.resistor (out, Circuit::gnd, nextOhms);
            outProbe = c.addProbe (out);
            c.prepare (fs);
        }
    }

    void reset()
    {
        lastHalf.setSource (clipped, 0.0);
        fuzzHalf.reset();
        lastHalf.reset();
    }

    void set (const KnobValues& k)
    {
        fuzzHalf.setResistance (fuzzPot, share (pot, 1.0 - k[fuzz]));
        for (size_t i = 0; i < 2; ++i)
        {
            auto& c = i == 0 ? fuzzHalf : lastHalf;
            c.setResistance (tonePots[i].high, share (pot, 1.0 - k[tone]));
            c.setResistance (tonePots[i].low, share (pot, k[tone]));
        }
        lastHalf.setResistance (volLoad, share (1e6, k[volume]));
        lastHalf.setResistance (volSeries, share (1e6, 1.0 - k[volume]));
    }

    double process (double vin) noexcept
    {
        fuzzHalf.setSource (input, vin);
        fuzzHalf.process();
        lastHalf.setSource (clipped, fuzzHalf.probe (clipProbe));
        lastHalf.process();
        return firstTrim * lastHalf.probe (outProbe);
    }

    /** The first five stages' outputs with no signal, for tests. */
    std::array<double, 5> rest {};

private:
    struct Ends { int base, out; };
    struct TonePot { int high = 0, low = 0; };

    static Ends stage (Circuit& c, int rail, int from, double baseOhms, double loadOhms, int foot)
    {
        const auto b = c.node(), e = c.node(), col = c.node();
        c.capacitor (from, b, 680e-9);
        c.resistor (rail, b, baseOhms);
        c.resistor (rail, e, loadOhms);
        c.resistor (col, foot, 390.0);
        c.bjt (col, b, e, false, n2n5088()); // the collector at the bottom
        return { b, e };
    }

    /** Returns its wiper. */
    static int toneControl (Circuit& c, int from, TonePot& p)
    {
        const auto low = c.node(), high = c.node(), wiper = c.node();
        c.resistor (from, low, 33e3);
        c.capacitor (low, Circuit::gnd, 140e-9);
        c.capacitor (from, high, 220e-9);
        c.resistor (high, Circuit::gnd, 33e3);
        p.high = c.resistor (high, wiper, 0.5 * pot);
        p.low = c.resistor (wiper, low, 0.5 * pot);
        return wiper;
    }

    Circuit fuzzHalf, lastHalf;
    std::array<TonePot, 2> tonePots;
    int input = 0, fuzzPot = 0, clipProbe = 0, clipped = 0, volLoad = 0, volSeries = 0, outProbe = 0;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double fs)
    {
        current.prepare (fs);
        original.prepare (fs);
    }

    void reset() { first ? original.reset() : current.reset(); }

    void setControls (const KnobValues& k)
    {
        const bool wanted = k[version] >= 0.5f, switched = wanted != first;
        first = wanted;
        first ? original.set (k) : current.set (k);
        if (switched)
            reset(); // starts from rest, as if its power had just come on
    }

    double process (double vin) noexcept { return first ? original.process (vin) : current.process (vin); }

    /** For tests. */
    const NewCircuit& newCircuit() const noexcept { return current; }
    const FirstCircuit& firstCircuit() const noexcept { return original; }

private:
    NewCircuit current;
    FirstCircuit original;
    bool first = false;
};
} // namespace fuzzwar

class DBAFuzzWar final : public CircuitPedal<fuzzwar::Model>
{
public:
    DBAFuzzWar() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        PedalInfo info { "dbafuzzwar", "Fuzz War", "Death By Audio", juce::Colour (0xffd7dadb), juce::Colour (0xff141414),
                         {
                             { "Volume", 0.12f, formatPercent },
                             { "Fuzz", 0.7f, formatPercent },
                             { "Tone", 0.5f, formatPercent },
                             { "Version", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "First (7 transistors)" : "Current (4 transistors)"); } },
                         } };
        auto& v = info.knobs[fuzzwar::version];
        v.isSwitch = true;
        v.positionNames = { "NOW", "", "FIRST" };
        return withHelp (info, { "how loud it comes out. A little goes a long way: it's loud from about 9 o'clock.",
                                 "at the bottom it only shifts the tone, then it goes from clean boost through overdrive and thick distortion to a blown-out fuzz.",
                                 "from deep bass sludge to screaming highs, with a scoop on the way.",
                                 "NOW is the pedal as it's sold today, a heavily modified Big Muff. FIRST is the original: seven upside-down transistors in a row, "
                                 "rougher, with notes that choke off when FUZZ is low. Not a switch on the real pedal." });
    }
};
} // namespace pe
