#pragma once

#include "EHXParts.h"
#include "Pedal.h"
#include "SharedSides.h"

#include <array>

namespace pe
{
namespace ehx
{
/** Electro-Harmonix Small Clone (EH4600 "Mini-Chorus"), the early Reticon SAD1024 version
    (1979-81): input buffer, anti-alias filter, BBD, reconstruction filter, then the delayed
    signal mixed equally with the dry signal (no feedback). One Rate knob and a Depth switch.

    The LFO and the clock follow the schematic of the MN3007 version (madbean's Touchstone, whose
    listed voltages they reproduce); none for the SAD1024 version could be found, but both delay
    1024 stages here (the SAD1024 = two 512-stage halves in series).
    - LFO: an LM358 integrator (2.2 uF, charged through 47k + the 1M Rate pot) and a Schmitt
      trigger (120k / 470k): a triangle between 0.86 and 2.84 V, 0.42 to 9.4 Hz. 47n at the
      pot rounds its corners a little.
    - Clock: a CD4047 whose 150p discharges through 39k towards the LFO's voltage (a diode makes
      the other half of its cycle very short), so the delay = 1024 * 39k * 150p *
      ln ((Vdd + Vth - V) / (Vth - V)). That bends the triangle a little towards the long side.
    - Depth: the whole LFO voltage (7.8 to 12 ms), or 4.7k / 2.7k of it (7.5 to 8.4 ms), which also
      rounds it off with the 10 uF at the clock.
    Guesses: the switch's wiring around those two resistors, 0.3 us for the clock's short half. And, still
    behavioural: filters ~7 kHz, ~1 V of BBD headroom, the mix. Signal in volts. */
class SmallCloneCircuit
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        bbd.prepare (fs, 0.03);
        inHp.setHz (16.0, fs);
        reset();
    }

    void reset()
    {
        bbd.reset();
        inHp.reset();
        lfo = 0.5 * (lfoLow + lfoHigh);
        charge = 0.0;
        falling = false;
        depthSm = depth;
        control = clockVolts();
        counter = 0;
    }

    void setControls (double rateKnob, bool deep) noexcept
    {
        depth = deep ? 1.0 : 0.0;
        if (std::abs (rateKnob - rate) > 1.0e-9)
        {
            rate = rateKnob;
            rateOhms = potOhms (rate);
        }
    }

    static double rateHz (double v) noexcept
    {
        return 1.0 / ((r26 + potOhms (v)) * c13 * (lfoHigh - lfoLow) * (1.0 / (squareHigh - lfoRef) + 1.0 / (lfoRef - squareLow)));
    }

    /** How long the BBD holds the sound (seconds) with this voltage (V) on the clock. */
    static double delayFor (double volts) noexcept
    {
        return 1024.0 * (3.0e-7 + r30 * c15 * std::log ((vdd + 0.5 * vdd - volts) / (0.5 * vdd - volts)));
    }

    double process (double vin) noexcept
    {
        const auto delay = delayFor (moveLfo());
        if (counter == 0)
            bbd.setBandwidth (7.0e3, 512.0 / delay);
        counter = (counter + 1) & 15;

        const auto dry = inHp.highpass (vin);
        const auto wet = bbd.process (dry, delay * fs, 1.0);
        return 0.55 * (dry + wet);
    }

    /** For tests: the delay right now (seconds). */
    double delayNow() const noexcept { return delayFor (control); }

private:
    // volts, ohms, farads
    static constexpr double vcc = 9.1, vdd = 8.5;                                        // the supply, and the clock's own
    static constexpr double lfoRef = vcc * 150.0 / 330.0, schmittRef = vcc * 82.0 / 330.0; // 180k + 68k + 82k across it
    static constexpr double squareHigh = 7.8, squareLow = 0.05;                          // as far as an LM358 swings
    static constexpr double lfoLow = (schmittRef * 590.0 - squareHigh * 120.0) / 470.0, lfoHigh = (schmittRef * 590.0 - squareLow * 120.0) / 470.0;
    static constexpr double r26 = 47.0e3, c13 = 2.2e-6, c14 = 47.0e-9, r30 = 39.0e3, c15 = 150.0e-12, c16 = 10.0e-6;
    static constexpr double upper = 4.7e3, lower = 2.7e3;                                // the Depth switch's two resistors

    /** The Rate pot: 1M, reverse log. */
    static double potOhms (double v) noexcept { return 1.0e6 * audioTaper (1.0 - v); }

    /** The voltage the clock would settle at: the LFO's through the Depth switch, pushed up a little by the clock itself. */
    double clockVolts() const noexcept
    {
        const auto part = lower / (upper + lower), share = part + depthSm * (1.0 - part), source = depthOhms();
        return (share * lfo * r30 + 7.4 * source) / (r30 + source);
    }
    double depthOhms() const noexcept { return (1.0 - depthSm) * upper * lower / (upper + lower); }

    double moveLfo() noexcept
    {
        const auto dt = 1.0 / fs;
        const auto square = falling ? squareHigh : squareLow;
        const auto corner = c14 * r26 * rateOhms / (r26 + rateOhms);
        charge += dt / (corner + dt) * ((square - lfoRef) / (r26 + rateOhms) - charge);
        lfo -= charge * dt / c13;
        if (falling ? lfo < lfoLow : lfo > lfoHigh)
            falling = ! falling;

        depthSm += onePole (0.01, fs) * (depth - depthSm); // the switch doesn't click
        control += dt / (depthOhms() * c16 + dt) * (clockVolts() - control);
        return control;
    }

private:
    double fs = 48000.0, rate = 0.25, rateOhms = potOhms (0.25), depth = 0.0, depthSm = 0.0;
    double lfo = 1.8, charge = 0.0, control = 1.0; // V, A, V
    bool falling = false;
    int counter = 0;
    BbdLine bbd;
    OnePole inHp;
};
} // namespace ehx

class EHXSmallClone final : public Pedal
{
public:
    enum Knob { rate, depth };

    static PedalInfo makeInfo()
    {
        PedalInfo info { "ehxsmallclone", "Small Clone", "Electro-Harmonix",
                         juce::Colour (0xffc4c8cc), juce::Colour (0xff1f4f9e),
                         {
                             { "Rate", 0.25f, [] (float v) { return juce::String (ehx::SmallCloneCircuit::rateHz (v), 2) + " Hz"; } },
                             { "Depth", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Deep" : "Shallow"); } },
                         } };
        info.knobs[depth].isSwitch = true;
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        for (auto& c : circuits)
            c.prepare (sampleRate);
        sides.prepare (sampleRate);
        rateSm.reset (sampleRate, 0.05);
        first = true;
    }

    void reset() override
    {
        for (auto& c : circuits)
            c.reset();
        sides.reset();
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        rateSm.setTargetValue (knobs[rate]);
        if (first)
            rateSm.setCurrentAndTargetValue (knobs[rate]);
        first = false;
        const bool deep = knobs[depth] >= 0.5f;
        block = block.getSubsetChannelBlock (0, juce::jmin ((size_t) numCh, block.getNumChannels()));
        const auto working = sides.begin (block, [this] { circuits[1] = circuits[0]; });
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const auto r = rateSm.getNextValue();
            for (int ch = 0; ch < working; ++ch)
            {
                circuits[(size_t) ch].setControls (r, deep);
                block.setSample (ch, (int) i, (float) circuits[(size_t) ch].process (block.getSample (ch, (int) i)));
            }
        }
        sides.share (block);
        sides.end (block);
    }

private:
    int numCh = 2;
    bool first = true;
    std::array<ehx::SmallCloneCircuit, 2> circuits; // left and right
    SharedSides sides;
    juce::SmoothedValue<float> rateSm;
};
} // namespace pe
