#pragma once

#include "EHXParts.h"
#include "Pedal.h"

namespace pe
{
namespace ehx
{
/** Electro-Harmonix Small Clone (EH4600 "Mini-Chorus"), the early Reticon SAD1024 version
    (1979-81). Behavioural: no SAD1024-version schematic could be found (the known schematics
    are the later MN3007 ones), so this follows the Small Clone's layout: input buffer,
    anti-alias filter, BBD, reconstruction filter, then the delayed signal mixed equally with
    the dry signal (no feedback). One Rate knob and a Depth switch.
    - SAD1024: two 512-stage halves, taken here in series (1024 stages, like the MN3007).
    - The LFO (a triangle) sweeps the clock, so the delay = 1024 / (2 * clock) moves
      hyperbolically: it lingers on the short side and swoops through the long side.
    Guesses: clock centred at 85 kHz (6 ms), +-20% (Depth up: +-50%, ~4..12 ms, the
    seasick setting), Rate 0.1..8 Hz, filters ~7 kHz, ~1 V of BBD headroom. Signal in volts. */
class SmallCloneCircuit
{
public:
    static constexpr double stagesN = 1024.0, clockCentre = 85.0e3;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        bbd.prepare (fs, 0.03);
        inHp.setHz (16.0, fs);
        depthSm = depth;
        reset();
    }

    void reset()
    {
        bbd.reset();
        inHp.reset();
        lfo.phase = 0.25;
        depthSm = depth;
        counter = 0;
    }

    void setControls (double rateKnob, bool deep) noexcept
    {
        rate = rateKnob;
        depth = deep ? 0.5 : 0.2;
    }

    static double rateHz (double v) noexcept { return expRange (v, 0.1, 8.0); }

    double process (double vin) noexcept
    {
        lfo.advance (rateHz (rate), fs);
        depthSm += 0.002 * (depth - depthSm); // the switch moves the LFO amplitude smoothly
        const auto clock = clockCentre * (1.0 + depthSm * lfo.triangle());
        if (counter == 0)
            bbd.setBandwidth (7.0e3, clock);
        counter = (counter + 1) & 15;
        const auto delay = stagesN / (2.0 * clock) * fs;

        const auto dry = inHp.highpass (vin);
        const auto wet = bbd.process (dry, delay, 1.0);
        return 0.55 * (dry + wet);
    }

private:
    double fs = 48000.0, rate = 0.4, depth = 0.2, depthSm = 0.2;
    int counter = 0;
    BbdLine bbd;
    OnePole inHp;
    Lfo lfo;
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
                             { "Rate", 0.35f, [] (float v) { return juce::String (ehx::SmallCloneCircuit::rateHz (v), 2) + " Hz"; } },
                             { "Depth", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Deep" : "Shallow"); } },
                         } };
        info.knobs[depth].isSwitch = true;
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        numCh = juce::jmax (1, numChannels);
        circuit.prepare (sampleRate);
        rateSm.reset (sampleRate, 0.05);
        first = true;
    }

    void reset() override
    {
        circuit.reset();
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        rateSm.setTargetValue (knobs[rate]);
        if (first)
            rateSm.setCurrentAndTargetValue (knobs[rate]);
        first = false;
        const bool deep = knobs[depth] >= 0.5f;
        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            circuit.setControls (rateSm.getNextValue(), deep);
            double in = 0.0;
            for (size_t ch = 0; ch < channels; ++ch)
                in += block.getSample ((int) ch, (int) i);
            const auto out = (float) circuit.process (in / (double) channels);
            for (size_t ch = 0; ch < channels; ++ch)
                block.setSample ((int) ch, (int) i, out);
        }
    }

private:
    int numCh = 2;
    bool first = true;
    ehx::SmallCloneCircuit circuit;
    juce::SmoothedValue<float> rateSm;
};
} // namespace pe
