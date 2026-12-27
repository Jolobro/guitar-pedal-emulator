#pragma once

#include "EHXParts.h"
#include "Pedal.h"
#include "SharedSides.h"

#include <array>

namespace pe
{
namespace ehx
{
/** Electro-Harmonix Echoflanger (1977-79), the bucket-brigade flanger/chorus/echo that later
    became the Polyflange and Polychorus. Behavioural: no schematic was readable, so the
    controls follow EHX's own descriptions (Polychorus manual and the 2026 Echoflanger reissue
    page): Feedback, Rate (about 0.1 to 10 Hz), Width, Tune, the Mode switch (Filter Matrix,
    Flange, Chorus + Flange, Chorus, Slap Back) and the Blend switch (dry on/off).
    Chorus + Flange comes from the Adrian Belew reissue: the sound Belew got by parking his
    vintage unit's mode switch between Chorus and Flange. Modelled as that in-between switch
    position: the chorus's 1024 stages with the clock between the two modes' ranges, a sweep
    and feedback between the two (Tune CW = longer, as in Chorus).
    - Filter Matrix: the LFO is off; Tune sets a fixed comb (CW = high and airy = shorter delay).
    - Flange: Tune sets the centre, Width how far the triangle LFO sweeps the clock.
    - Chorus: a longer modulated echo; Tune CW = longer delay, Width = modulation depth.
    - Slap Back: Chorus with the LFO off, the longest delays; Feedback = number of repeats.
    - Feedback is positive and can self-oscillate at the top in Flange/Filter Matrix (the
      manual warns of squealing); the BBD's headroom limits it.
    - The sweep moves the clock, so delay = stages / (2 * clock); the BBD's bandwidth follows
      the clock, so long slap-backs get dark, as they did.
    Guesses: delays 0.6..8 ms (Flange/Filter Matrix, 512 stages), 6..30 ms (Chorus, 1024),
    30..110 ms (Slap Back, 2048 - two SAD1024s in series); sweep up to +-80% of the clock
    (Chorus +-35%); filters 9 / 7 / 6 kHz; feedback up to 1.05 (Flange) / 0.9 (echo modes).
    Chorus + Flange: 2.5..15 ms, +-60% sweep, 8 kHz, feedback up to 1.0.
    Signal in volts. */
class EchoflangerCircuit
{
public:
    enum Mode { filterMatrix, flange, chorusFlange, chorus, slapBack };

    struct Controls
    {
        double feedback = 0.3, rate = 0.4, width = 0.6, tune = 0.5;
        int mode = flange;
        bool blend = true;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        bbd.prepare (fs, 0.16);
        inHp.setHz (20.0, fs);
        fbHp.setHz (25.0, fs);
        clockSmooth = onePole (0.04, fs); // the clock's control voltage settles over ~40 ms
        reset();
    }

    void reset()
    {
        bbd.reset();
        inHp.reset();
        fbHp.reset();
        lfo.phase = 0.25;
        fb = 0.0;
        logDelay = std::log (targetDelay (ctl));
        blendSm = ctl.blend ? 1.0 : 0.0;
        counter = 0;
    }

    void setControls (const Controls& c) noexcept { ctl = c; }

    static double rateHz (double v) noexcept { return expRange (v, 0.1, 10.0); }

    static double stagesFor (int mode) noexcept
    {
        return mode == slapBack ? 2048.0 : (mode == chorus || mode == chorusFlange) ? 1024.0 : 512.0;
    }

    /** Centre delay in seconds for the Tune knob in a mode. */
    static double targetDelay (const Controls& c) noexcept
    {
        switch (c.mode)
        {
            case filterMatrix:
            case flange:   return expRange (1.0 - c.tune, 0.6e-3, 8e-3);
            case chorusFlange: return expRange (c.tune, 2.5e-3, 15e-3);
            case chorus:   return expRange (c.tune, 6e-3, 30e-3);
            default:       return expRange (c.tune, 30e-3, 110e-3);
        }
    }

    double process (double vin) noexcept
    {
        lfo.advance (rateHz (ctl.rate), fs);
        logDelay += clockSmooth * (std::log (targetDelay (ctl)) - logDelay);
        blendSm += 0.003 * ((ctl.blend ? 1.0 : 0.0) - blendSm);

        const auto n = stagesFor (ctl.mode);
        const auto centreClock = n / (2.0 * std::exp (logDelay));
        const auto sweep = ctl.mode == flange ? 0.8 : ctl.mode == chorusFlange ? 0.6 : ctl.mode == chorus ? 0.35 : 0.0;
        const auto clock = centreClock * (1.0 + sweep * std::clamp (ctl.width, 0.0, 1.0) * lfo.triangle());
        if (counter == 0)
            bbd.setBandwidth (ctl.mode == slapBack ? 6e3 : ctl.mode == chorus ? 7e3 : ctl.mode == chorusFlange ? 8e3 : 9e3, clock);
        counter = (counter + 1) & 15;
        const auto delay = n / (2.0 * clock) * fs;

        const auto dry = inHp.highpass (vin);
        const auto fbMax = (ctl.mode == filterMatrix || ctl.mode == flange) ? 1.05 : ctl.mode == chorusFlange ? 1.0 : 0.9;
        const auto into = dry + fbMax * std::clamp (ctl.feedback, 0.0, 1.0) * fb;
        const auto wet = bbd.process (into, delay, 1.2);
        fb = fbHp.highpass (wet);

        return blendSm * 0.5 * (dry + wet) + (1.0 - blendSm) * wet;
    }

private:
    double fs = 48000.0;
    Controls ctl;
    BbdLine bbd;
    OnePole inHp, fbHp;
    Lfo lfo;
    double fb = 0.0, logDelay = std::log (2e-3), clockSmooth = 0.001, blendSm = 1.0;
    int counter = 0;
};
} // namespace ehx

class EHXEchoflanger final : public Pedal
{
public:
    enum Knob { feedback, rate, width, tune, mode, blend };
    static constexpr int numModes = 5, slapBackPos = 4;

    static std::vector<juce::String> modeNames() { return { "Filter Matrix", "Flange", "Chorus + Flange", "Chorus", "Slap Back" }; }

    static PedalInfo makeInfo()
    {
        PedalInfo info { "ehxechoflanger", "Echoflanger", "Electro-Harmonix",
                         juce::Colour (0xffc9c6c0), juce::Colour (0xffb5202a),
                         {
                             { "Feedback", 0.35f, formatPercent },
                             { "Rate", 0.35f, [] (float v) { return juce::String (ehx::EchoflangerCircuit::rateHz (v), 2) + " Hz"; } },
                             { "Width", 0.6f, formatPercent },
                             { "Tune", 0.5f, formatPercent },
                             { "Mode", pe::rotaryValue (1, numModes), [] (float v) { return modeNames()[(size_t) rotaryIndex (v, numModes)]; } },
                             { "Blend", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
                         } };
        info.knobs[mode].rotaryNames = modeNames();
        info.knobs[blend].isSwitch = true;
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        for (auto& c : circuits)
            c.prepare (sampleRate);
        sides.prepare (sampleRate);
        for (auto* s : { &fbSm, &rateSm, &widthSm, &tuneSm })
            s->reset (sampleRate, 0.05);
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
        const std::array<std::pair<juce::SmoothedValue<float>*, int>, 4> pots {
            { { &fbSm, feedback }, { &rateSm, rate }, { &widthSm, width }, { &tuneSm, tune } }
        };
        for (auto& [sm, k] : pots)
        {
            sm->setTargetValue (knobs[(size_t) k]);
            if (first)
                sm->setCurrentAndTargetValue (knobs[(size_t) k]);
        }

        ehx::EchoflangerCircuit::Controls c;
        c.mode = rotaryIndex (knobs[mode], numModes);
        c.blend = knobs[blend] >= 0.5f;
        if (first)
        {
            c.feedback = knobs[feedback]; c.rate = knobs[rate]; c.width = knobs[width]; c.tune = knobs[tune];
            for (auto& circuit : circuits)
            {
                circuit.setControls (c);
                circuit.reset(); // start at the right delay, not swooping in from the default
            }
        }
        first = false;

        block = block.getSubsetChannelBlock (0, juce::jmin ((size_t) numCh, block.getNumChannels()));
        const auto working = sides.begin (block, [this] { circuits[1] = circuits[0]; });
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            c.feedback = fbSm.getNextValue();
            c.rate = rateSm.getNextValue();
            c.width = widthSm.getNextValue();
            c.tune = tuneSm.getNextValue();
            for (int ch = 0; ch < working; ++ch)
            {
                circuits[(size_t) ch].setControls (c);
                block.setSample (ch, (int) i, (float) circuits[(size_t) ch].process (block.getSample (ch, (int) i)));
            }
        }
        sides.share (block);
        sides.end (block);
    }

private:
    int numCh = 2;
    bool first = true;
    std::array<ehx::EchoflangerCircuit, 2> circuits; // left and right
    SharedSides sides;
    juce::SmoothedValue<float> fbSm, rateSm, widthSm, tuneSm;
};
} // namespace pe
