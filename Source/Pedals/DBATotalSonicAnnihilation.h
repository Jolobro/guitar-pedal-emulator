#pragma once

// Death By Audio Total Sonic Annihilation 2: a feedback loop other pedals are run through.
//
// From Jordan Fontaine's trace of a real one, as laid out by Dirtbox Layouts (2024), with Death By Audio's manual
// for what everything does and Bonedo's test (2018) for how it behaves.
//
//   INPUT and SEND are one point, RECEIVE goes to OUTPUT, and the FEEDBACK pot (500k reverse log, as a rheostat)
//   joins the two: whatever comes out of the pedals in the loop is pushed back into the guitar's end of the
//   cable. That is all there is with the ACTIVE BOOST off, and it takes no power. How much gets through depends
//   on the guitar's own impedance, so feedback is strongest near the pickup's resonance (about 4 kHz here).
//   With nothing plugged in, SEND is wired to RECEIVE.
//
//   ACTIVE BOOST, an RC4558 between RECEIVE and OUTPUT: 1M to ground, 220n, then
//     - a stage that turns the signal upside down or doesn't: 10k to both inputs, 10k feedback, and PHASE ties
//       the + input to the bias. The next stage inverts, so with PHASE up (the crossed 0) the boost as a whole
//       doesn't, and the pedal by itself feeds back on itself.
//     - GAIN: 220n + 1k5 in, 1k5 + GAIN (1M) with 470p across them as the feedback. x1 to x668, minus the lows
//       below 480 Hz and, turned up, the highs. No diodes: it clips on its supply.
//     - 220n into LIMIT, a plain 100k volume control.
//   Bypassed, the loop stays in the signal and only the feedback and the boost go.
//
// Judgment calls:
//   - The trace has the phase stage's feedback resistor and the PHASE switch on each other's inputs. Wired like that
//     the op-amp latches up and the switch can't flip anything, though the manual says it does; swapping the two
//     inputs gives the textbook circuit, used here.
//   - It also has the 4.7 uF capacitor on the supply, next to the 100 uF, and none on the bias point. Then PHASE
//     would change the level by 13 dB as well. Taken to be on the bias.
//   - GAIN: traced as reverse log, which would put 47 dB in its first tenth. Bonedo heard light overdrive at 9 o'clock
//     and full fuzz at the end of the travel, which is an audio taper.
//   - The guitar: 7k, 3 H, 470 pF of cable and 250k of losses (as for the EQ-201), whatever stands in front of the
//     pedal. The pedals in the loop: 2k2 output impedance, coupling capacitors (10 Hz), and headroom that runs
//     out between 3 and 4.5 V, as with any pedal on 9 V.
//
// Two ways of working. With nothing (switched on) in the loop the whole circuit is solved at once, feedback and all.
// Otherwise the board runs the pedals between SEND and RECEIVE one sample at a time: send(), the pedals, receive(). What
// comes back goes in again on the next sample. Delay is what matters in there, so the boost has none to speak of and the
// pedals take a short cut through their own oversampling (see Oversampler). Checked against the whole loop, with eight
// different pedals' circuits in it, solved in steps of 1.3 us: with PHASE up the howls are nearly all as loud within a
// decibel or two and up to four or five semitones flat, where a loop round the usual oversampling jumped up by an octave
// or two. Squeals above 5 kHz (PHASE down) come out lower than the circuit's, by as much as an octave.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

#include <utility>

namespace pe
{
namespace tsa2
{
using cs::Circuit;

enum Knob { feedback, phase, activeBoost, gain, limit, numKnobs };

constexpr double railLow = -3.2, railHigh = 3.3;      // a 4558's swing on 9 V, about the bias
constexpr double pickupOhms = 7e3, pickupHenries = 3.0, cableFarads = 470e-12, pickupLoad = 200e3; // (250k of losses, 1M)
constexpr double pedalOhms = 2.2e3;                   // what the last pedal in the loop drives RECEIVE with
constexpr double nextOhms = 1e6;                      // and what comes after OUTPUT or SEND
constexpr double limitOhms = 100e3;

inline double feedbackOhms (double knob) noexcept { return 10.0 + 500e3 * cs::audioTaper (1.0 - knob); }
inline double gainOhms (double knob) noexcept { return 1.5e3 + 1e6 * cs::audioTaper (knob); }
inline double limitShare (double knob) noexcept { return cs::audioTaper (knob); }

/** Hiss, about 2 uV: enough to set an oscillation off in silence. */
struct Hiss
{
    uint32_t state = 20021u;
    double next() noexcept
    {
        state = state * 1664525u + 1013904223u;
        return 3.5e-6 * ((double) (state >> 8) / 8388608.0 - 1.0);
    }
};

/** The active boost, from RECEIVE to the second op-amp's output. */
struct BoostParts
{
    int phaseSwitch = 0, gainPot = 0, out = 0;

    void build (Circuit& c, int in)
    {
        const auto n = c.node(), plus = c.node(), minus = c.node(), a = c.node(), leg = c.node(), inv = c.node();
        out = c.node();
        c.resistor (in, Circuit::gnd, 1e6);
        c.capacitor (in, n, 220e-9);
        c.resistor (n, Circuit::gnd, 100e3); // to the bias, which is node 0 here
        c.resistor (n, plus, 10e3);
        c.resistor (n, minus, 10e3);
        c.resistor (minus, a, 10e3);
        phaseSwitch = c.resistor (plus, Circuit::gnd, 1.0);
        c.opAmp (plus, minus, a, railLow, railHigh);
        c.capacitor (a, leg, 220e-9);
        c.resistor (leg, inv, 1.5e3);
        gainPot = c.resistor (inv, out, 100e3);
        c.capacitor (inv, out, 470e-12);
        c.opAmp (Circuit::gnd, inv, out, railLow, railHigh);
    }

    void set (Circuit& c, const KnobValues& k) const
    {
        c.setResistance (phaseSwitch, k[phase] >= 0.5f ? 1.0 : 1e9);
        c.setResistance (gainPot, gainOhms (k[gain]));
    }
};

/** The whole pedal with nothing in its loop. */
class AloneModel
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12);
        const auto guitar = c.node(), coil = c.node(), in = c.node(), top = c.node(), out = c.node();
        source = c.voltageSource (guitar);
        // in series with the signal, because that's how it was recorded: at the end of this cable
        c.resistor (guitar, coil, pickupOhms);
        c.inductor (coil, in, pickupHenries);
        c.capacitor (guitar, in, cableFarads);
        c.resistor (guitar, in, pickupLoad);
        boost.build (c, in);
        c.capacitor (boost.out, top, 220e-9);
        limitTop = c.resistor (top, out, 0.5 * limitOhms);
        limitBottom = c.resistor (out, Circuit::gnd, 0.5 * limitOhms);
        c.resistor (out, Circuit::gnd, nextOhms);
        feedbackPot = c.resistor (out, in, 100e3);
        outProbe = c.addProbe (out);
        c.prepare (fs);
    }

    void reset()
    {
        c.reset();
        hiss = {};
    }

    void setControls (const KnobValues& k)
    {
        boost.set (c, k);
        const auto share = limitShare (k[limit]);
        // With PHASE up, FEEDBACK and LIMIT both at the top would have the op-amps snap from rail to rail in a microsecond,
        // which the solver can't follow in steps of five. 9k between output and input is enough to slow that down.
        const auto least = k[phase] >= 0.5f ? 9e3 - limitOhms * (1.0 - share) : 0.0;
        c.setResistance (feedbackPot, std::max (feedbackOhms (k[feedback]), least));
        c.setResistance (limitTop, 1.0 + limitOhms * (1.0 - share));
        c.setResistance (limitBottom, 1.0 + limitOhms * share);
    }

    double process (double vin) noexcept
    {
        c.setSource (source, vin + hiss.next());
        c.process();
        return c.probe (outProbe);
    }

    /** For tests. */
    const Circuit& circuit() const noexcept { return c; }

private:
    Circuit c;
    BoostParts boost;
    Hiss hiss;
    int source = 0, limitTop = 0, limitBottom = 0, feedbackPot = 0, outProbe = 0;
};

/** A steep low-pass (eighth-order Butterworth) for the way back down from the finer steps. */
class SmoothOut
{
public:
    void prepare (double cutoff, double rate)
    {
        const auto w = juce::MathConstants<double>::twoPi * cutoff / rate, cosine = std::cos (w);
        for (size_t i = 0; i < sections.size(); ++i)
        {
            const auto alpha = std::sin (w) * std::sin (juce::MathConstants<double>::pi * (2.0 * (double) i + 1.0) / (4.0 * (double) sections.size()));
            auto& s = sections[i];
            s.b = 0.5 * (1.0 - cosine) / (1.0 + alpha);
            s.a1 = -2.0 * cosine / (1.0 + alpha);
            s.a2 = (1.0 - alpha) / (1.0 + alpha);
        }
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : sections)
            s.s1 = s.s2 = 0.0;
    }
    double process (double x) noexcept
    {
        for (auto& s : sections)
        {
            const auto y = s.b * x + s.s1;
            s.s1 = 2.0 * s.b * x - s.a1 * y + s.s2;
            s.s2 = s.b * x - s.a2 * y;
            x = y;
        }
        return x;
    }

private:
    struct Section { double b = 1.0, a1 = 0.0, a2 = 0.0, s1 = 0.0, s2 = 0.0; };
    std::array<Section, 4> sections;
};

/** Just the active boost, driven by the last pedal in the loop. What it gives out is the second op-amp's voltage:
    LIMIT belongs to the Junction. */
class LoopBoostModel
{
public:
    void prepare (double fs)
    {
        c = {};
        c.setDcLeak (1e-12);
        const auto pedal = c.node(), in = c.node();
        source = c.voltageSource (pedal);
        c.resistor (pedal, in, pedalOhms);
        boost.build (c, in);
        outProbe = c.addProbe (boost.out);
        c.prepare (fs);
    }

    void reset()
    {
        c.reset();
        hiss = {};
    }

    void setControls (const KnobValues& k) { boost.set (c, k); }

    double process (double vin) noexcept
    {
        c.setSource (source, vin + hiss.next());
        c.process();
        return c.probe (outProbe);
    }

private:
    Circuit c;
    BoostParts boost;
    Hiss hiss;
    int source = 0, outProbe = 0;
};

/** Runs it for both sides, one sample at a time, in finer steps between one sample and the next. The usual oversampling
    filters would hold the signal up for four samples, and in a feedback loop that is what decides the pitch: it would
    whistle at 4 to 8 kHz where the pedal howls at a few hundred Hz. So the steps in between are read off a straight line,
    and what goes round again is simply their mean. Only the sound on its way out is filtered properly. */
class LoopBoost
{
public:
    void prepare (double sampleRate)
    {
        steps = 1 << juce::jmax (0, 2 - juce::jmax (0, juce::roundToInt (std::log2 (sampleRate / 48000.0))));
        const auto fine = sampleRate * steps;
        smoothing = 1.0 - std::exp (-1.0 / (0.03 * sampleRate / knobInterval));
        for (auto& m : models)
            m.prepare (fine);
        sides.prepare (sampleRate);
        for (auto& f : outFilters)
            f.prepare (0.4 * sampleRate, fine);
        fresh = true;
    }

    void reset()
    {
        for (auto& m : models)
            m.reset();
        for (auto& f : outFilters)
            f.reset();
        sides.reset();
        last = {};
        fresh = true;
    }

    /** What goes round again, and what's heard (the same, if it's in a loop itself and can't wait for the filters). */
    struct Result { std::array<double, 2> round {}, out {}; };
    static constexpr int outSamplesLate = 2;
    void setQuick (bool shouldBe) noexcept { quick = shouldBe; }

    Result process (const Pedal::Sample& in, int channels, const KnobValues& target)
    {
        if (--countdown <= 0 || fresh)
        {
            countdown = knobInterval;
            bool moved = fresh;
            for (const auto k : { (int) gain, (int) phase })
            {
                const auto to = target[(size_t) k];
                auto& now = current[(size_t) k];
                if (fresh || k == phase)
                {
                    moved |= ! juce::exactlyEqual (now, to);
                    now = to;
                }
                else if (std::abs (to - now) > 1e-5f)
                {
                    now += (float) smoothing * (to - now);
                    moved = true;
                }
            }
            if (moved)
                for (auto& m : models)
                    m.setControls (current);
            fresh = false;
        }

        auto heard = in;
        float* const pointers[] { &heard[0], &heard[1] };
        const juce::dsp::AudioBlock<float> block (pointers, (size_t) channels, 1);
        const auto working = (size_t) sides.begin (block, [this]
        {
            models[1] = models[0]; // (same structure: nothing to allocate)
            outFilters[1] = outFilters[0];
            last[1] = last[0];
        });
        Result r;
        for (size_t ch = 0; ch < working; ++ch)
        {
            const auto from = last[ch], step = ((double) in[ch] - from) / steps;
            for (int i = 1; i <= steps; ++i)
            {
                const auto y = models[ch].process (from + step * i);
                r.round[ch] += y / steps;
                r.out[ch] = steps > 1 ? outFilters[ch].process (y) : y;
            }
            last[ch] = in[ch];
        }
        if (working < 2)
        {
            r.round[1] = r.round[0];
            r.out[1] = r.out[0];
            last[1] = last[0];
        }
        shortCut = juce::jlimit (0.0, 1.0, shortCut + (quick ? 1.0 : -1.0) / 256.0);
        for (size_t ch = 0; ch < 2; ++ch)
            r.out[ch] += shortCut * (r.round[ch] - r.out[ch]);
        for (size_t ch = 0; ch < (size_t) channels; ++ch)
            heard[ch] = (float) r.out[ch];
        sides.end (block);
        return r;
    }

private:
    static constexpr int knobInterval = 8;
    std::array<LoopBoostModel, 2> models;
    std::array<SmoothOut, 2> outFilters;
    SharedSides sides;
    std::array<double, 2> last {};
    KnobValues current {};
    double smoothing = 0.1, shortCut = 0.0;
    int steps = 4, countdown = 0;
    bool fresh = true, quick = false;
};

/** Where the loop closes: the guitar's end (INPUT and SEND) and the OUTPUT, joined by the FEEDBACK pot. One side,
    one sample at a time. The output isn't known yet when the signal has to go off to the pedals, so send() goes
    by its last two values; the coil and the cable, which hold most of what makes up the voltage, are exact. (Two, not
    one: at the top of the band that keeps the feedback below unity, as it is in wires and a pot. Otherwise a plain
    cable in the loop could whistle at 20 kHz.) */
class Junction
{
public:
    void prepare (double fs) noexcept
    {
        coilG = 1.0 / (2.0 * pickupHenries * fs + pickupOhms);
        coilK = 2.0 * pickupHenries * fs - pickupOhms;
        cableG = 2.0 * cableFarads * fs;
        guitarG = coilG + cableG + 1.0 / pickupLoad;
        reset();
    }

    void reset() noexcept { across = coil = cable = driven = before = 0.0; }

    /** The FEEDBACK pot, and the impedance of whatever drives the output. */
    void set (double feedbackR, double outputR) noexcept
    {
        const auto f = 1.0 / feedbackR, o = 1.0 / outputR, next = 1.0 / nextOhms, sum = f + o + next;
        toInput = f * o / sum;
        inputScale = 1.0 / (guitarG + next + f * (o + next) / sum);
        outputFromDrive = o / sum;
        outputFromInput = f / sum;
    }

    double send (double guitar) noexcept
    {
        source = guitar;
        history = coilG * (across + coilK * coil) - cableG * across - cable;
        return inputScale * (guitarG * guitar + history + toInput * 0.5 * (driven + before));
    }

    /** drive: what the output is driven with, open circuit; heard: the same as it should sound at the OUTPUT jack,
        whose voltage this returns. */
    double receive (double drive, double heard) noexcept
    {
        before = std::exchange (driven, drive);
        const auto input = inputScale * (guitarG * source + history + toInput * drive), now = source - input;
        coil = coilG * (now + across + coilK * coil);
        cable = cableG * (now - across) - cable;
        across = now;
        return outputFromDrive * heard + outputFromInput * input;
    }

private:
    double coilG = 0, coilK = 0, cableG = 0, guitarG = 1;                                // the guitar's parts, for one sample
    double toInput = 0, inputScale = 1, outputFromDrive = 1, outputFromInput = 0;        // the network they hang on
    double across = 0, coil = 0, cable = 0;                                              // voltage across the guitar, currents through it
    double source = 0, history = 0, driven = 0, before = 0;
};

/** Keeps the loop from whistling where the real one doesn't. With PHASE down and the feedback well up, the circuit holds
    itself back by a few degrees of phase at 8 to 14 kHz, less than a single sample's delay costs. So when something above
    6 kHz takes over, the feedback comes down until it stops, and creeps back up. If it's no quieter a second later, it isn't
    the loop's doing (a Fuzz Factory squeals up there by itself) and the feedback goes back to where it was. */
class Watchdog
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        const auto w = std::tan (juce::MathConstants<double>::pi * juce::jmin (0.4, 6500.0 / fs)), a0 = 1.0 + std::sqrt (2.0) * w + w * w;
        b0 = 1.0 / a0; // a second-order Butterworth high-pass
        a1 = 2.0 * (w * w - 1.0) / a0;
        a2 = (1.0 - std::sqrt (2.0) * w + w * w) / a0;
        follow = 1.0 - std::exp (-1.0 / (0.002 * fs));
        reset();
    }

    void reset() noexcept
    {
        memory = {};
        high = highBefore = all = 0.0;
        share = 1.0;
        excused = moving = held = 0;
    }

    /** A knob is turning: whatever was too much may not be any more. */
    void knobMoved() noexcept { moving = (int) (0.1 * fs); }
    /** A switch was thrown. */
    void startAgain() noexcept
    {
        share = 1.0;
        excused = held = 0;
    }

    /** What goes round, both sides: how much of it may. */
    double process (const std::array<double, 2>& x) noexcept
    {
        auto highNow = 0.0, allNow = 0.0;
        for (size_t ch = 0; ch < 2; ++ch)
        {
            auto& m = memory[ch];
            const auto y = b0 * x[ch] + m[0];
            m[0] = -2.0 * b0 * x[ch] - a1 * y + m[1];
            m[1] = b0 * x[ch] - a2 * y;
            highNow += y * y;
            allNow += x[ch] * x[ch];
        }
        high += follow * (highNow - high);
        all += follow * (allNow - all);
        highBefore += 0.3 * follow * (high - highBefore);

        const bool whistling = all > 2.0 * 5e-4 * 5e-4 && high > 0.5 * all;
        if (excused > 0)
        {
            share = juce::jmin (1.0, share * (1.0 + 1.0 / (0.01 * fs)));
            excused = whistling ? (int) fs : excused - 1; // until it has been over for a second
        }
        else if (! whistling)
        {
            held = 0;
            share = juce::jmin (1.0, share * (1.0 + (moving > 0 ? 4.6 : 0.17) / fs)); // 40 dB a second, or 1.5
        }
        else if (share > least)
        {
            if (high > 0.7 * highBefore) // (once it's dying away, enough is enough)
                share *= 1.0 - 1.0 / (0.003 * fs);
        }
        else
        {
            // As far down as it goes, and still whistling. A delay in the loop may be repeating it: that dies away.
            if (held++ == 0)
                heldAt = high;
            if (held > (int) fs)
            {
                excused = high > 0.25 * heldAt ? (int) fs : 0;
                held = 0;
            }
        }
        moving = juce::jmax (0, moving - 1);
        return share;
    }

private:
    double fs = 48000.0, b0 = 1.0, a1 = 0.0, a2 = 0.0, follow = 0.01;
    std::array<std::array<double, 2>, 2> memory {};
    static constexpr double least = 0.02;
    double high = 0.0, highBefore = 0.0, all = 0.0, heldAt = 0.0; // powers
    double share = 1.0;
    int excused = 0, moving = 0, held = 0;
};

/** What a chain of 9 V pedals does to a signal that keeps growing: untouched below 3 V, never past 4.5 V. Beyond 3 V it's
    more and more the mean of the curve between one sample and the next, which keeps the aliasing down. */
class Headroom
{
public:
    void reset() noexcept { last = lastIntegral = 0.0; }

    double process (double x) noexcept
    {
        const auto over = juce::jmax (std::abs (x), std::abs (last)) - knee;
        const auto now = integral (x), step = x - last;
        auto y = curve (x);
        if (over > 0.0 && std::abs (step) > 1e-6)
            y += juce::jmin (1.0, over) * ((now - lastIntegral) / step - y);
        last = x;
        lastIntegral = now;
        return y;
    }

private:
    static constexpr double knee = 3.0, room = 1.5;
    static double curve (double x) noexcept
    {
        const auto over = std::abs (x) - knee;
        return over <= 0.0 ? x : std::copysign (knee + room * std::tanh (over / room), x);
    }
    static double integral (double x) noexcept
    {
        const auto over = std::abs (x) - knee;
        if (over <= 0.0)
            return 0.5 * x * x;
        const auto u = over / room;
        return 0.5 * knee * knee + knee * over + room * room * (u + std::log1p (std::exp (-2.0 * u)) - 0.69314718055994531); // ln cosh u
    }

    double last = 0.0, lastIntegral = 0.0;
};
} // namespace tsa2

class DBATotalSonicAnnihilation final : public Pedal
{
public:
    DBATotalSonicAnnihilation() : alone (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec phase { "Phase", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Up (flipped)" : "Down"); } };
        phase.isSwitch = true;
        KnobSpec on { "Active Boost", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
        on.isSwitch = true;
        auto info = withHelp ({ "dbatsa2", "Total Sonic Annihilation 2", "Death By Audio",
                                juce::Colour (0xfff3f3f1), juce::Colour (0xff939598),
                                { { "Feedback", 0.3f, dial }, phase, on, { "Gain", 0.3f, dial }, { "Limit", 0.55f, dial } },
                                "feedback loop" },
                              { "how much of what comes out of the loop is forced back into it. Even at 0 a little gets through, enough to set off a high-gain fuzz.",
                                "turns the boost's signal upside down, so the pedals in the loop feed each other or fight each other. Changes the pitch it squeals at.",
                                "the boost behind the loop. Off, only Feedback works.",
                                "how hard the boost drives, from a light overdrive to a fuzz that breaks into oscillation.",
                                "the output volume while the boost is on. Down, it also tames the feedback." });
        info.hasLoop = true;
        return info;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        alone.prepare (sampleRate, maxBlockSize, numChannels);
        boost.prepare (sampleRate);
        for (auto& j : junctions)
            j.prepare (sampleRate);
        glide = 1.0 - std::exp (-(double) knobInterval / (0.02 * sampleRate));
        for (auto* f : { &boosted, &looped })
            f->prepare (sampleRate);
        watchdog.prepare (sampleRate);
        const auto pole = [sampleRate] (double hz) { return std::exp (-juce::MathConstants<double>::twoPi * hz / sampleRate); };
        pedalPole = pole (10.0);
        limitPole = pole (1.0 / (juce::MathConstants<double>::twoPi * tsa2::limitOhms * 220e-9));
        reset();
    }

    void reset() override
    {
        alone.reset();
        boost.reset();
        for (auto& j : junctions)
            j.reset();
        for (auto& h : headroom)
            h.reset();
        pedalLow = limitLow = heardLow = {};
        watchdog.reset();
        hiss = {};
        fresh = true;
    }

    int latencySamples() const override { return boosted.target <= 0.0 ? 0 : looped.target > 0.0 ? tsa2::LoopBoost::outSamplesLate : alone.latencySamples(); }
    /** In another one's loop. */
    void setInLoop (bool inLoop) override
    {
        alone.setInLoop (inLoop);
        boost.setQuick (inLoop);
    }

    /** With nothing in the loop. */
    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        const auto channels = (int) juce::jmin ((size_t) 2, block.getNumChannels());
        aim (k, 0.0);
        size_t i = 0;
        // whatever is still fading, sample by sample: the loop as it was, with a cable in it, or the boost
        for (; i < block.getNumSamples() && ! (looped.isThere() && boosted.isThere()); ++i)
        {
            Sample in {}, round {};
            for (int ch = 0; ch < channels; ++ch)
                in[(size_t) ch] = round[(size_t) ch] = block.getSample (ch, (int) i);
            if (looped.now > 0.0)
            {
                goOut (round, channels, k);
                comeBack (round, channels, k);
            }
            else
                boosted.step();
            looped.step();
            const auto direct = throughAlone (in, channels, k);
            for (size_t ch = 0; ch < (size_t) channels; ++ch)
                block.setSample ((int) ch, (int) i, looped.between (direct[ch], round[ch]));
        }
        if (i < block.getNumSamples() && boosted.now > 0.0)
            alone.process (block.getSubBlock (i), k);
        // (with the boost off it's only cables: what comes in goes out)
    }

    void send (Sample& sample, int channels, const KnobValues& k) override
    {
        aim (k, 1.0);
        entered = sample;
        goOut (sample, channels, k);
    }

    void receive (Sample& sample, int channels, const KnobValues& k) override
    {
        comeBack (sample, channels, k);
        if (looped.isThere())
            return;
        looped.step(); // there was nothing in the loop until now: that fades out
        const auto before = throughAlone (entered, channels, k);
        for (size_t ch = 0; ch < (size_t) channels; ++ch)
            sample[ch] = looped.between (before[ch], sample[ch]);
    }

private:
    static constexpr int knobInterval = 16;

    /** How much of one way of working is in the sound, 0..1. A circuit that has been standing still comes back with a
        thump, so a change waits a moment, with both of them running, before it fades. */
    struct Fader
    {
        double now = 0.0, target = 0.0, by = 0.001;
        int wait = 0, warmUp = 1000;

        void prepare (double sampleRate) noexcept
        {
            by = 1.0 / (0.008 * sampleRate);
            warmUp = (int) (0.02 * sampleRate);
        }
        void jumpTo (double t) noexcept { now = target = t; }
        void aimAt (double t) noexcept
        {
            if (juce::exactlyEqual (t, target))
                return;
            target = t;
            wait = warmUp;
        }
        bool isThere() const noexcept { return juce::exactlyEqual (now, target); }
        void step() noexcept
        {
            if (! isThere() && --wait < 0)
                now = target > now ? juce::jmin (target, now + by) : juce::jmax (target, now - by);
        }
        float between (float a, float b) const noexcept { return now >= 1.0 ? b : (float) (a + now * (b - a)); }
    };

    /** Before anything else on a block (or a sample, in the loop): where the switches are, and is there a loop. */
    void aim (const KnobValues& k, double loop) noexcept
    {
        const auto on = k[tsa2::activeBoost] >= 0.5f ? 1.0 : 0.0;
        if (fresh)
        {
            fresh = false;
            boosted.jumpTo (on);
            looped.jumpTo (loop);
            feedbackAt = k[tsa2::feedback];
            limitAt = k[tsa2::limit];
            setJunctions();
            countdown = 0;
        }
        if (! juce::exactlyEqual (boosted.target, on) || ! juce::exactlyEqual (phaseWas, k[tsa2::phase]))
            watchdog.startAgain();
        if (! juce::exactlyEqual (gainWas, k[tsa2::gain]))
            watchdog.knobMoved();
        phaseWas = k[tsa2::phase];
        gainWas = k[tsa2::gain];
        boosted.aimAt (on);
        looped.aimAt (loop);
    }

    void setJunctions() noexcept
    {
        const auto share = tsa2::limitShare (limitAt);
        const auto outputR = tsa2::pedalOhms + boosted.now * (50.0 + tsa2::limitOhms * share * (1.0 - share) - tsa2::pedalOhms);
        limitGain = share;
        for (auto& j : junctions)
            j.set (tsa2::feedbackOhms (feedbackAt), outputR);
    }

    /** SEND: the guitar and what came round last time. */
    void goOut (Sample& s, int channels, const KnobValues& k) noexcept
    {
        bool moved = ! boosted.isThere();
        boosted.step();
        if (--countdown <= 0)
        {
            countdown = knobInterval;
            for (auto [now, target] : { std::pair { &feedbackAt, (double) k[tsa2::feedback] }, std::pair { &limitAt, (double) k[tsa2::limit] } })
                if (std::abs (target - *now) > 1e-5)
                {
                    *now += glide * (target - *now);
                    moved = true;
                    watchdog.knobMoved();
                }
        }
        if (moved)
            setJunctions();
        const auto noise = hiss.next();
        for (size_t ch = 0; ch < (size_t) channels; ++ch)
            s[ch] = (float) junctions[ch].send ((double) s[ch] + noise);
    }

    /** RECEIVE: what the pedals made of it, through the boost if that's on, to the output and the next round. */
    void comeBack (Sample& s, int channels, const KnobValues& k) noexcept
    {
        tsa2::LoopBoost::Result driven;
        if (boosted.now > 0.0 || boosted.target > 0.0)
            driven = boost.process (s, channels, k);
        std::array<double, 2> round {}, heard {};
        for (size_t ch = 0; ch < (size_t) channels; ++ch)
        {
            const auto fromPedals = headroom[ch].process (withoutDc (pedalLow[ch], s[ch], pedalPole));
            const auto fromBoost = limitGain * withoutDc (limitLow[ch], driven.round[ch], limitPole);
            const auto fromBoostOut = limitGain * withoutDc (heardLow[ch], driven.out[ch], limitPole);
            round[ch] = fromPedals + boosted.now * (fromBoost - fromPedals);
            heard[ch] = fromPedals + boosted.now * (fromBoostOut - fromPedals);
        }
        const auto share = watchdog.process (round);
        for (size_t ch = 0; ch < (size_t) channels; ++ch)
            s[ch] = (float) junctions[ch].receive (share * round[ch], heard[ch]);
    }

    static double withoutDc (double& low, double x, double pole) noexcept
    {
        low = x + pole * (low - x);
        return x - low;
    }

    Sample throughAlone (const Sample& in, int channels, const KnobValues& k)
    {
        if (boosted.now <= 0.0 && boosted.target <= 0.0)
            return in;
        auto out = in;
        float* const sides[] { &out[0], &out[1] };
        alone.process (juce::dsp::AudioBlock<float> (sides, (size_t) channels, 1), k);
        for (size_t ch = 0; ch < (size_t) channels; ++ch)
            out[ch] = boosted.between (in[ch], out[ch]);
        return out;
    }

    CircuitPedal<tsa2::AloneModel> alone;
    tsa2::LoopBoost boost;
    std::array<tsa2::Junction, 2> junctions; // left and right
    std::array<tsa2::Headroom, 2> headroom;
    tsa2::Watchdog watchdog;
    std::array<double, 2> pedalLow {}, limitLow {}, heardLow {}; // what the coupling capacitors keep back
    Sample entered {};
    tsa2::Hiss hiss;
    double feedbackAt = 0.0, limitAt = 0.0, limitGain = 0.0;
    float phaseWas = 0.0f, gainWas = 0.0f;
    Fader boosted, looped; // the boost, and pedals in the loop
    double glide = 0.01, pedalPole = 0.0, limitPole = 0.0;
    int countdown = 0;
    bool fresh = true;
};
} // namespace pe
