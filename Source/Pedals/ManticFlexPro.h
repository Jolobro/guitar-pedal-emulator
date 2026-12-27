#pragma once

// Mantic Flex Pro (phase-locked-loop synth fuzz). No schematic or manual has been published. What
// is known comes from Mantic's product text, retailers' control lists and Premier Guitar's review
// of the original Flex (the same PLL):
//   - FOCUS: the lock range; works like an attack control and, with PUMP, sets tracking stability
//   - PUMP: the resistance between the phase comparator and the VCO input; also the length of the
//     VCO's discharge (the divebomb)
//   - $: up = longer decay.   &: up = slower attack
//   - FILTER: six VCO decay / range sizes (x the two toggles = the advertised 24 settings)
//   - LFO (right stomp, RATE): modulates the tracking, with octave jumps in step with it
//   - both FOCUS and PUMP down: an octave below the note; PUMP up: a siren that gets slower and smoother
//
// So this runs the loop itself, the way a CD4046 does it (Mantic doesn't name its chip):
//
//   in -+- preamp - squarer -(/2)- phase comparator 2 - PUMP - & / $ -+- VCO - square - FILTER - LVL -(+)- out
//       |                                ^                    FOCUS + C                |              |
//       |                                +------------ (/2, LFO on) -------------------+              |
//       +--------------------------------------------- MIX -------------------------------------------+
//
// The comparator is edge-triggered: it pulls the loop's capacitor up while the note leads, down
// while the VCO leads, and lets go when they agree. With no resistor in series with the capacitor
// (FOCUS down) nothing damps that loop, and the VCO input's own small lag tips it over into
// hunting round the note: that is the siren. PUMP sets its speed, from a broken-up warble to a slow
// swoop. When the note dies the VCO's own edges pull the capacitor down, and the pitch dives until it stops.
//
// Guesses: every value (loop times, VCO spans, squarer threshold, output filter), FOCUS as the
// damping resistor, FILTER also moving the output low-pass, how the LFO jumps octaves, and
// the octave-down corner (fitted to the review, see setControls).

#include "FairfieldParts.h"

namespace pe
{
namespace flexpro
{
class Model
{
public:
    static constexpr int controlInterval = 64;
    static constexpr bool alwaysUpdate = false;
    enum Knob { lvl, focus, pump, mix, filter, rate, decay, attack, lfo };

    static constexpr int numFilters = 6;
    static double lfoHz (double v) noexcept { return ff::expRange (v, 0.3, 25.0); }

    void prepare (double newFs)
    {
        fs = newFs;
        dt = 1.0 / fs;
        inDc.setHz (30.0, fs);
        outDc.setHz (25.0, fs);
        tone.set (900.0, 0.7, fs);
        reset();
    }
    void reset()
    {
        inDc.reset();
        outDc.reset();
        tone.reset();
        outLp.reset();
        cap = control = phase = lfoPhase = 0.0;
        detector = 0;
        high = inputHalf = vcoHalf = false;
        jump = 0;
        vcoCount = 0;
        lockTime = 0.0;
        hz = 0.0;
    }
    void setControls (const KnobValues& k)
    {
        level = 5.0 * ff::audioTaper (k[lvl]);
        wet = std::sin (0.5 * ff::pi * k[mix]);
        dry = std::cos (0.5 * ff::pi * k[mix]);

        const auto size = rotaryIndex (k[filter], numFilters);
        span = 700.0 * std::exp2 (0.65 * size);         // the VCO's top: 700 Hz - 6.7 kHz
        const auto c = std::exp2 (-0.35 * size);        // smaller ranges come with a bigger capacitor
        outLp.set (1500.0 * std::exp2 (0.45 * size), 0.8, fs);

        const auto tau = c * ff::expRange (k[pump], 0.012, 1.3);
        lag = ff::onePole (0.1 * tau, fs);
        up = 1.0 / (tau * (k[attack] >= 0.5f ? 4.0 : 1.0));
        down = 1.0 / (tau * (k[decay] >= 0.5f ? 8.0 : 1.0));
        damping = 0.6 * k[focus] * k[focus];

        // Both knobs near the bottom: the review's steady octave below. The modelled loop warbles
        // there instead, so this corner is fitted: the note divided by two, and damped
        const auto corner = std::clamp (3.0 - 10.0 * (double) std::max (k[pump], k[focus]), 0.0, 1.0);
        octaveDown = corner > 0.5;
        damping = std::max (damping, 0.5 * corner);

        lfoOn = k[lfo] >= 0.5f;
        lfoStep = lfoHz (k[rate]) * dt;
    }
    double process (double x) noexcept
    {
        // squarer: gain, the top rolled off so the fundamental wins, then a Schmitt trigger
        const auto in = tone.process (inDc.highpass (x));
        bool inputEdge = false;
        if (high ? in < -threshold : in > threshold)
        {
            high = ! high;
            inputEdge = high;
        }

        // the LFO: each half cycle catches the running VCO counter wherever it happens to be, and
        // that decides whether the loop then tracks the note, its octave up or its octave down
        lfoPhase += lfoStep;
        if (lfoPhase >= 1.0)
        {
            lfoPhase -= 1.0;
            constexpr int jumps[] { 0, 1, 0, -1 };
            jump = lfoOn ? jumps[(vcoCount >> 1) & 3] : 0;
        }
        if (! lfoOn)
            jump = 0;

        // the control voltage (0..1); the VCO stops below its threshold
        const auto drive = detector > 0 ? (1.0 - cap) * up : detector < 0 ? -cap * down : 0.0;
        const auto resistorDrop = detector > 0 ? (1.0 - cap) * damping : detector < 0 ? -cap * damping : 0.0;
        cap += dt * drive;
        control += lag * (cap + resistorDrop - control);
        const auto v = std::clamp (control, 0.0, 1.0);
        hz = span * std::max (0.0, v - cutoff) / (1.0 - cutoff);

        const auto step = hz * dt;
        const auto square = squareAverage (phase, step);
        phase += step;
        bool vcoEdge = false;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            vcoEdge = true;
            ++vcoCount;
        }

        // the dividers, then the comparator: two flip-flops that cancel when both are set
        if (inputEdge && (jump < 0 || octaveDown))
            inputEdge = (inputHalf = ! inputHalf);
        if (vcoEdge && jump > 0)
            vcoEdge = (vcoHalf = ! vcoHalf);
        if (inputEdge)
            detector = std::min (1, detector + 1);
        if (vcoEdge)
            detector = std::max (-1, detector - 1);
        lockTime += (dt / 0.05) * ((detector == 0 && hz > 0.0 ? 1.0 : 0.0) - lockTime);

        // the stopped VCO rests at one rail: the coupling capacitor takes that away
        const auto w = outDc.highpass (outLp.process (0.16 * square));
        return level * (dry * x + wet * w);
    }

    /** 0: the loop is in lock (middle lamp). 1: the LFO's square wave (right lamp). */
    double light (int i) const noexcept
    {
        return i == 0 ? std::clamp (1.6 * lockTime - 0.6, 0.0, 1.0) : i == 1 ? (lfoOn && lfoPhase < 0.5 ? 1.0 : 0.0) : 0.0;
    }
    /** For tests: the VCO's frequency now. */
    double vcoHz() const noexcept { return hz; }

private:
    static constexpr double threshold = 0.006; // volts at the input: below this the squarer stops
    static constexpr double cutoff = 0.15;     // control voltage where the VCO starts

    /** A +/-1 square averaged over one sample, so its edges don't alias much. step < 0.5. */
    static double squareAverage (double p, double step) noexcept
    {
        if (step <= 0.0)
            return p < 0.5 ? 1.0 : -1.0;
        const auto end = p < 0.5 ? 0.5 : 1.0, sign = p < 0.5 ? 1.0 : -1.0;
        const auto before = std::min (1.0, (end - p) / step);
        return sign * (2.0 * before - 1.0);
    }

    double fs = 192000.0, dt = 1.0 / 192000.0, level = 0.3, wet = 1.0, dry = 0.0, span = 2000.0;
    double up = 10.0, down = 10.0, damping = 0.0, lfoStep = 0.0;
    double lag = 1.0, control = 0.0, cap = 0.0, phase = 0.0, lfoPhase = 0.0, lockTime = 0.0, hz = 0.0;
    int detector = 0, jump = 0;
    unsigned vcoCount = 0;
    bool octaveDown = false, high = false, inputHalf = false, vcoHalf = false, lfoOn = false;
    ff::OnePole inDc, outDc;
    ehx::TwoPoleLp tone, outLp;
};
} // namespace flexpro

class ManticFlexPro final : public CircuitPedal<flexpro::Model>
{
public:
    ManticFlexPro() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        using M = flexpro::Model;
        const std::vector<juce::String> sizes { "1", "2", "3", "4", "5", "6" };
        KnobSpec filter { "Filter", rotaryValue (2, M::numFilters), [sizes] (float v) { return sizes[(size_t) rotaryIndex (v, M::numFilters)]; } };
        filter.rotaryNames = sizes;
        KnobSpec lfo { "LFO", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
        lfo.isFootswitch = true;
        return { "manticflexpro", "Flex Pro", "Mantic", juce::Colour (0xffeeeef0), juce::Colour (0xff1a181c),
                 { ff::knob ("Level", 0.5f), ff::knob ("Focus", 0.65f), ff::knob ("Pump", 0.55f), ff::knob ("Mix", 0.8f), filter,
                   { "Rate", 0.5f, [] (float v) { return juce::String (M::lfoHz (v), 1) + " Hz"; } },
                   ff::twoWay ("$ Decay", 0.0f, "Short", "Long"), ff::twoWay ("& Attack", 0.0f, "Fast", "Slow"), lfo } };
    }
};
} // namespace pe
