#pragma once

// Electro-Harmonix Deluxe Memory Man (the big-box MN3005 version, 1978 on), from madbean's Total
// Recall build document (2024 edition: schematic, BOM and the factory alignment procedure credited
// to Howard Davis, 1978, edited by David Morrin). No recordings of the user's pedal yet.
//
// Signal path, at component level where the schematic gives values:
//  - IC1A (4558) inverting preamp: 100n/100k in, 22k + LEVEL (1M audio rheostat) || 27p feedback.
//    Its output is the dry signal (and what the overload LED watches, roughly). Gain 0.22 to 10,
//    so LEVEL up = mild overdrive at the op-amp's rails.
//  - Mixing node: the preamp through 100k || 1n2 (treble lift into the delay above ~1.3 kHz) and the
//    repeats through FDBK (10k audio) -> 22n -> 100k, into IC1B (gain 2).
//  - NE570 compressor (2:1), then IC3A Sallen-Key low-pass (24k/51k, 16k, 2n7, 2n7, gain 2) and
//    1k/33n into the BBDs.
//  - Two MN3005s (4096 stages each = 4096 clock periods of delay), clocked by a CD4047 whose timing
//    resistance is DELAY (100k linear) + 8k2: about 42 ms to 550 ms.
//  - IC3B Sallen-Key (16k, 16k, 2n7, 2n7, gain 2.37) and IC5A Sallen-Key (470R/47n, 15k, 16k, 2n7,
//    2n7, gain 1.38) reconstruction filters, then the NE570 expander.
//  - FDBK is fed from the expander through 1k/47n and 470n. The repeats come back about level at
//    3:00 and full Feedback runs away (the alignment notes: "runaway oscillation ... with the
//    overload light flashing brightly"); the filters' +3 dB around 2.5 kHz makes it squeal.
//  - LFO: IC6A Schmitt trigger (910k/120k) + IC6B integrator (910k with 2u2 for Chorus, 470n for
//    Vibrato) = a triangle at 0.95 Hz or 4.4 Hz, through MOD (100k linear) and 7k5/2u2 (which
//    rounds the vibrato toward a sine) into the clock.
//
// Not from the schematic (my choices): how far the LFO pushes the clock (+/-6 % at full Depth,
// relative, so long delays warble more, as the real one does), the NE570's reference level and
// rectifier timing, the feedback tap's level (30 % over the wet output), the BBDs' clipping point (from the alignment notes: about 3.8 V p-p) and noise,
// and treating the gain trims as set for unity. The real pedal inverts the signal; this doesn't.

#include "Pedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace dmm
{
using cs::Circuit;

enum Knob { level, blend, feedback, delay, depth, chorusVibrato, numKnobs };

/** Seconds of delay for a DELAY knob position: the clock's timing resistance is the pot + 8k2. */
inline double delayFor (double knob) noexcept
{
    return 0.550 * (8.2e3 + 100e3 * std::clamp (knob, 0.0, 1.0)) / 108.2e3;
}

/** Audio-taper pot: 10 % of its resistance at half rotation. */
inline double audioTaper (double v) noexcept
{
    return (std::pow (10.0, 2.0 * std::clamp (v, 0.0, 1.0)) - 1.0) / 99.0;
}

inline constexpr double rail = 6.5;   // a 4558 on 15 V, about its half-supply bias
inline constexpr int bbdPeriods = 4096; // two MN3005s: 8192 stages, two per clock period
inline constexpr double chorusHz = 1.0 / (4.0 * (120e3 / 910e3) * 910e3 * 2.2e-6);
inline constexpr double vibratoHz = 1.0 / (4.0 * (120e3 / 910e3) * 910e3 * 470e-9);

/** Preamp, mixing node and IC1B, with the feedback pot's network. Two sources: the guitar and
    the wet signal (whose value for this sample is already known: it left the BBDs earlier). */
class FrontEnd
{
public:
    void prepare (double fs, double levelOhms, double fbTaper)
    {
        c = {};
        const auto in = c.node(), a = c.node(), m1 = c.node(), lv = c.node(), o1 = c.node(), x = c.node();
        const auto m2 = c.node(), c5 = c.node(), o2 = c.node(), ci = c.node();
        const auto w = c.node(), wf = c.node(), pt = c.node(), wp = c.node(), wc = c.node();
        input = c.voltageSource (in);
        c.capacitor (in, a, 100e-9);  // C1
        c.resistor (a, m1, 100e3);    // R2
        c.slowOpAmp (Circuit::gnd, m1, o1, -rail, rail, gbw, slew); // IC1A
        c.resistor (m1, lv, 22e3);    // R3
        levelPot = c.resistor (lv, o1, levelOhms); // LEVEL, 1M audio, as a rheostat
        c.capacitor (m1, o1, 27e-12); // C2
        c.resistor (o1, x, 100e3);    // R6
        c.capacitor (o1, x, 1.2e-9);  // C4
        c.slowOpAmp (x, m2, o2, -rail, rail, gbw, slew); // IC1B
        c.resistor (m2, o2, 200e3);   // R8
        c.resistor (m2, c5, 200e3);   // R7
        c.capacitor (c5, Circuit::gnd, 1e-6); // C5
        c.capacitor (o2, ci, 220e-9); // C6
        c.resistor (ci, Circuit::gnd, 20e3); // into the NE570's input resistor (a virtual ground)
        wet = c.voltageSource (w);
        c.resistor (w, wf, 1e3);      // R45
        c.capacitor (wf, Circuit::gnd, 47e-9); // C32
        c.capacitor (wf, pt, 470e-9); // C31
        fbTop = c.resistor (pt, wp, potTop (fbTaper)); // FDBK, 10k audio
        fbBottom = c.resistor (wp, Circuit::gnd, potBottom (fbTaper));
        c.capacitor (wp, wc, 22e-9);  // C33
        c.resistor (wc, x, 100e3);    // R46
        dryProbe = c.addProbe (o1);
        compProbe = c.addProbe (ci);
        c.prepare (fs);
        c.reset();
    }

    void reset() { c.reset(); }

    void setControls (double levelOhms, double fbTaper) noexcept
    {
        c.setResistance (levelPot, levelOhms);
        c.setResistance (fbTop, potTop (fbTaper));
        c.setResistance (fbBottom, potBottom (fbTaper));
    }

    /** One sample. Returns the dry signal; compressorIn() is what reaches the NE570. */
    double process (double guitar, double wetIn) noexcept
    {
        c.setSource (input, guitar);
        c.setSource (wet, wetIn);
        c.process();
        return c.probe (dryProbe);
    }

    double compressorIn() const noexcept { return c.probe (compProbe); }

private:
    static double potTop (double t) noexcept { return 10e3 * (1.0 - t) + 1.0; }
    static double potBottom (double t) noexcept { return 10e3 * t + 1.0; }

    // a 4558: these two are the ones that reach the rails (Level up, or the runaway), and the
    // ideal op-amp's limiter doesn't hold its output inside a feedback loop
    static constexpr double gbw = 3e6, slew = 1.7e6;

    Circuit c;
    int input = 0, wet = 0, levelPot = 0, fbTop = 0, fbBottom = 0, dryProbe = 0, compProbe = 0;
};

/** IC3A anti-alias filter and the 1k/33n into the first BBD. */
class InputFilter
{
public:
    void prepare (double fs)
    {
        c = {};
        const auto s = c.node(), n1 = c.node(), n2 = c.node(), m = c.node(), o = c.node(), n4 = c.node();
        input = c.voltageSource (s);
        c.resistor (s, n1, 24e3);     // R12
        c.resistor (n1, Circuit::gnd, 51e3); // R13
        c.resistor (n1, n2, 16e3);    // R14
        c.capacitor (n1, o, 2.7e-9);  // C11
        c.capacitor (n2, Circuit::gnd, 2.7e-9); // C12
        c.opAmp (n2, m, o, -rail, rail); // IC3A
        c.resistor (o, m, 33e3);      // R15
        c.resistor (m, Circuit::gnd, 33e3); // R16
        c.resistor (o, n4, 1e3);      // R17
        c.capacitor (n4, Circuit::gnd, 33e-9); // C13
        out = c.addProbe (n4);
        c.prepare (fs);
        c.reset();
    }

    void reset() { c.reset(); }

    double process (double x) noexcept
    {
        c.setSource (input, x);
        c.process();
        return c.probe (out);
    }

private:
    Circuit c;
    int input = 0, out = 0;
};

/** IC3B and IC5A reconstruction filters after the BBDs. */
class OutputFilter
{
public:
    void prepare (double fs)
    {
        c = {};
        const auto s = c.node(), p1 = c.node(), p2 = c.node(), m4 = c.node(), o4 = c.node(), q = c.node();
        const auto p3 = c.node(), p4 = c.node(), p5 = c.node(), m5 = c.node(), o5 = c.node(), r = c.node();
        input = c.voltageSource (s);
        c.resistor (s, p1, 16e3);     // R29
        c.resistor (p1, p2, 16e3);    // R30
        c.capacitor (p1, o4, 2.7e-9); // C17
        c.capacitor (p2, Circuit::gnd, 2.7e-9); // C18
        c.opAmp (p2, m4, o4, -rail, rail); // IC3B
        c.resistor (o4, m4, 33.2e3);  // R31
        c.resistor (m4, q, 24.3e3);   // R32
        c.capacitor (q, Circuit::gnd, 4.7e-6); // C19
        c.resistor (o4, p3, 470.0);   // R33
        c.capacitor (p3, Circuit::gnd, 47e-9); // C20
        c.resistor (p3, p4, 15e3);    // R34
        c.resistor (p4, p5, 16e3);    // R35
        c.capacitor (p4, o5, 2.7e-9); // C21
        c.capacitor (p5, Circuit::gnd, 2.7e-9); // C22
        c.opAmp (p5, m5, o5, -rail, rail); // IC5A
        c.resistor (o5, m5, 15e3);    // R36
        c.resistor (m5, r, 39e3);     // R37
        c.capacitor (r, Circuit::gnd, 4.7e-6); // C23
        out = c.addProbe (o5);
        c.prepare (fs);
        c.reset();
    }

    void reset() { c.reset(); }

    double process (double x) noexcept
    {
        c.setSource (input, x);
        c.process();
        return c.probe (out);
    }

    /** Pass-band gain (IC3B x IC5A), which the gain trims take back out. */
    static constexpr double gain = (1.0 + 33.2 / 24.3) * (1.0 + 15.0 / 39.0);

private:
    Circuit c;
    int input = 0, out = 0;
};

/** Everything in one channel's delay path. */
class Channel
{
public:
    void prepare (double newFs, double levelOhms, double fbTaper)
    {
        fs = newFs;
        front.prepare (fs, levelOhms, fbTaper);
        inFilter.prepare (fs);
        outFilter.prepare (fs);
        bbd.assign ((size_t) bbdPeriods, 0.0);
        envCoeff = 1.0 - std::exp (-1.0 / (0.01 * fs)); // NE570: 1u on its 10k rectifier
        const auto onePole = [this] (double hz) { return 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * hz / fs); };
        hp8 = onePole (1.0 / (2.0 * juce::MathConstants<double>::pi * 1e-6 * 20e3)); // C24 into the expander
        reset();
    }

    void reset()
    {
        front.reset();
        inFilter.reset();
        outFilter.reset();
        std::fill (bbd.begin(), bbd.end(), 0.0);
        idx = 0;
        phase = 0.0;
        prevIn = held = 0.0;
        envC = envE = 1e-4;
        expIn = expDc = 0.0;
        lastWet = 0.0;
        noise = 12345u;
    }

    void setControls (double levelOhms, double fbTaper) noexcept { front.setControls (levelOhms, fbTaper); }

    /** One oversampled sample at the given BBD clock (Hz). Returns { dry, wet }. */
    std::pair<double, double> process (double guitar, double clockHz) noexcept
    {
        const auto dry = front.process (guitar, fbTapGain * lastWet);

        // NE570 compressor: 2:1 about `ref` (its rectifier averages |input|; steady state matches
        // the real one's output-sensing loop)
        const auto x = front.compressorIn();
        envC += envCoeff * (std::abs (x) - envC);
        const auto comp = std::clamp (x * std::sqrt (ref / std::max (envC, 1e-4)), -rail, rail);
        const auto toBbd = inFilter.process (comp);

        // the BBD pair: sampled once per clock period, read out 4096 periods later, held between
        // (the two outputs of each chip are summed, which cancels most of the clock). Each tick is
        // placed where it falls inside this sample and the held output is averaged over the sample.
        const auto inc = clockHz / fs;
        phase += inc;
        double acc = 0.0, t0 = 0.0;
        while (phase >= 1.0)
        {
            phase -= 1.0;
            const auto frac = std::clamp ((inc - phase) / inc, 0.0, 1.0);
            const auto sampled = prevIn + (toBbd - prevIn) * frac;
            acc += held * (frac - t0);
            t0 = frac;
            held = bbd[(size_t) idx];
            bbd[(size_t) idx] = bucketClip (sampled) + hiss();
            idx = idx + 1 == bbdPeriods ? 0 : idx + 1;
        }
        acc += held * (1.0 - t0);
        prevIn = toBbd;

        // gain trims set for unity from the compressor's output to the expander's input
        const auto filtered = outFilter.process (acc / (OutputFilter::gain * inGain));
        expDc += hp8 * (filtered - expDc);
        expIn = filtered - expDc;

        // NE570 expander: 1:2 about the same reference
        envE += envCoeff * (std::abs (expIn) - envE);
        const auto wet = std::clamp (expIn * envE / ref, -rail, rail);
        lastWet = wet;
        return { dry, wet };
    }

private:
    /** What the buckets can hold: about 3.8 V p-p before they clip (alignment notes), soft. */
    static double bucketClip (double v) noexcept
    {
        constexpr double lim = 1.9;
        return lim * std::tanh (v / lim);
    }

    /** BBD noise, roughly 75 dB below clipping for the pair. */
    double hiss() noexcept
    {
        noise = noise * 1664525u + 1013904223u;
        return 4.2e-4 * ((double) (noise >> 8) / 8388608.0 - 1.0);
    }

    static constexpr double ref = 0.9; // NE570 unity-gain level (volts), my choice
    /** FDBK is fed from the expander's output stage, a little hotter than the wet output (my
        choice: at exact unity the compander settles a full-Feedback loop into quiet ticking,
        where the real one runs away with the overload light flashing). */
    static constexpr double fbTapGain = 1.3;
    static constexpr double inGain = (51.0 / 75.0) * 2.0; // IC3A: R13 divider and gain of 2

    FrontEnd front;
    InputFilter inFilter;
    OutputFilter outFilter;
    std::vector<double> bbd;
    int idx = 0;
    uint32_t noise = 12345u;
    double fs = 192000.0, phase = 0.0, prevIn = 0.0, held = 0.0;
    double envCoeff = 0.001, envC = 1e-4, envE = 1e-4, hp8 = 0.0, expIn = 0.0, expDc = 0.0, lastWet = 0.0;
};
} // namespace dmm

class EHXDeluxeMemoryMan final : public Pedal
{
public:
    EHXDeluxeMemoryMan()
    {
        const auto info = makeInfo();
        for (size_t i = 0; i < info.knobs.size(); ++i)
            stepped[i] = info.knobs[i].isSwitch || ! info.knobs[i].rotaryNames.empty();
    }

    static PedalInfo makeInfo()
    {
        using namespace dmm;
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        PedalInfo info { "ehxdeluxememoryman", "Deluxe Memory Man", "Electro-Harmonix",
                         juce::Colour (0xffc4c6c8), juce::Colour (0xff1b1b1d),
                         {
                             { "Level", 0.5f, dial },
                             { "Blend", 0.5f, dial },
                             { "Feedback", 0.6f, dial },
                             { "Delay", 0.5f, [] (float v) { return juce::String (juce::roundToInt (delayFor (v) * 1000.0)) + " ms"; } },
                             { "Depth", 0.3f, dial },
                             { "Chorus/Vibrato", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Vibrato" : "Chorus"); }, true },
                         } };
        info.knobs[chorusVibrato].positionNames = { "Chorus", "", "Vibrato" };
        return info;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampling->initProcessing ((size_t) maxBlockSize);
        osRate = sampleRate * 4.0;
        smoothing = 1.0 - std::exp (-(double) controlInterval / (0.03 * osRate));
        for (auto& ch : channels)
            ch.prepare (osRate, levelOhms (0.5f), dmm::audioTaper (0.6));
        first = true;
    }

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& ch : channels)
            ch.reset();
        lfoPhase = 0.0;
        lfoSmooth = 0.0;
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        using namespace dmm;
        if (oversampling == nullptr)
            return;
        if (first)
        {
            current = knobs;
            pushControls();
            for (auto& ch : channels)
                ch.reset();
            counter = 0;
            first = false;
        }

        const auto nCh = juce::jmin ((size_t) 2, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, nCh);

        // the same signal on both sides: one channel does the work, the other copies it
        bool same = nCh == 2;
        for (size_t i = 0; same && i < sub.getNumSamples(); ++i)
            same = juce::exactlyEqual (sub.getSample (0, (int) i), sub.getSample (1, (int) i));
        if (! same && wasSame && nCh == 2)
            channels[1] = channels[0]; // same sizes, so this copies without allocating
        wasSame = same;

        auto up = oversampling->processSamplesUp (sub);
        const auto modelled = (same || nCh == 1) ? 1 : 2;
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            if (counter-- <= 0)
            {
                counter = controlInterval - 1;
                bool moved = false;
                for (size_t k = 0; k < numKnobs; ++k)
                {
                    if (stepped[k])
                        current[k] = knobs[k];
                    else if (std::abs (knobs[k] - current[k]) > 1e-5f)
                    {
                        current[k] += (float) smoothing * (knobs[k] - current[k]);
                        if (std::abs (knobs[k] - current[k]) < 1e-4f)
                            current[k] = knobs[k];
                        moved = true;
                    }
                }
                if (moved)
                    pushControls();
                // MOD pot's wiper (Thevenin) and C37 2u2 behind R53 7k5: the LFO's smoothing
                const auto d = std::clamp ((double) current[depth], 0.0, 1.0);
                const auto rc = (7.5e3 + 100e3 * d * (1.0 - d)) * 2.2e-6;
                lfoCoeff = 1.0 - std::exp (-1.0 / (rc * osRate));
            }

            // triangle LFO (IC6), through the Depth pot and its smoothing, into the clock
            const auto hz = current[chorusVibrato] >= 0.5f ? vibratoHz : chorusHz;
            lfoPhase += hz / osRate;
            if (lfoPhase >= 1.0)
                lfoPhase -= 1.0;
            const auto tri = 4.0 * std::abs (lfoPhase - 0.5) - 1.0;
            lfoSmooth += lfoCoeff * (std::clamp ((double) current[depth], 0.0, 1.0) * tri - lfoSmooth);
            const auto clock = (double) bbdPeriods / delayFor (current[delay]) * (1.0 + modAmount * lfoSmooth);

            const auto b = std::clamp ((double) current[blend], 0.0, 1.0);
            for (int ch = 0; ch < modelled; ++ch)
            {
                auto* x = up.getChannelPointer ((size_t) ch);
                const auto [dry, wet] = channels[(size_t) ch].process (x[i], clock);
                // the blend pot crossfades the two; the real pedal's output is inverted, this isn't
                x[i] = (float) -((1.0 - b) * dry + b * wet);
            }
            if (modelled == 1 && nCh == 2)
                up.getChannelPointer (1)[i] = up.getChannelPointer (0)[i];
        }
        oversampling->processSamplesDown (sub);
    }

private:
    static constexpr int controlInterval = 32;
    static constexpr double modAmount = 0.06; // clock swing at full Depth (my choice)

    static double levelOhms (float v) noexcept { return 1e6 * dmm::audioTaper (v) + 1.0; }

    void pushControls() noexcept
    {
        const auto lv = levelOhms (current[dmm::level]);
        const auto fb = dmm::audioTaper (current[dmm::feedback]);
        for (auto& ch : channels)
            ch.setControls (lv, fb);
    }

    int numCh = 2, counter = 0;
    bool first = true, wasSame = false;
    double osRate = 192000.0, smoothing = 0.1, lfoPhase = 0.0, lfoSmooth = 0.0, lfoCoeff = 0.001;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::array<dmm::Channel, 2> channels;
    KnobValues current {};
    std::array<bool, kKnobsPerPedal> stepped {};
};
} // namespace pe
