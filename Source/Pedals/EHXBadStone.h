#pragma once

#include "EHXParts.h"
#include "Pedal.h"
#include "SharedSides.h"

#include <array>

namespace pe
{
namespace ehx
{
/** Electro-Harmonix Bad Stone, from the factory JFET schematic ("Bad Stone Phase Shifter
    Pedal", as posted on David Morrin's Bad Stone page). Bob Bednarz's design, ~1975:
    - Input: 0.01u / 100k into a 2N5087 PNP emitter follower (10M bias, 47k emitter load).
    - Six op-amp all-pass stages: 120k in, 120k feedback, 0.01u from the input to the + input,
      which goes to ground through 120k in parallel with a 2N4302 JFET. y/x = (sRC - 1)/(sRC + 1)
      with R = 120k || Rds. The last stage (B2) has a 75k input resistor, so it has 1.6x gain
      at low frequencies, falling to 1x.
    - The JFETs have no drain-gate linearising network: their resistance moves a little with
      the signal across them (even harmonics on loud notes). Modelled as
      Rds = Ron / (1 - (Vgs - Vds/2) / Vp).
    - Feedback: the "Color" pot (1M) + 75k + 0.047u from the output back to the input
      transistor's base (100k from the input jack): up to ~0.57 of the output comes back.
    - LFO: B3 integrator (10k + 1.8k + 1M Rate pot, 2.2u) and B4 Schmitt trigger (75k/120k):
      f = 1 / (4 * 0.625 * 2.2u * R), 0.18..15 Hz. The triangle reaches the gates through
      470k/470k trim networks and 10k / 0.047u.
    Controls follow the later Bad Stone layout (Rate, Feedback, Manual Shift, Auto/Manual,
    as on EHX's reissue): in Manual the LFO is disconnected and Manual Shift sets the gates.
    Guesses: JFET Ron 3.9k / Vp -2 V (2N4302s vary a lot; picked so the stages' poles sweep
    ~0.45..3.8 kHz once trimmed), the trim settings (sweep over 8%..92% of pinch-off), the
    Rate and Feedback pot tapers (audio), and the wet/dry trim (wet x0.8; the feedback is taken from B2 before it). Signal in volts. */
class BadStoneCircuit
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        gate.setHz (1.0 / (2.0 * pi * 10e3 * 0.047e-6), fs);
        fbHp.setHz (1.0 / (2.0 * pi * 175e3 * 0.047e-6), fs);
        reset();
    }

    void reset()
    {
        for (auto& s : stages)
            s = {};
        gate.reset (0.5);
        fbHp.reset();
        wetPrev = 0.0;
        lfo.phase = 0.25;
    }

    struct Controls
    {
        double rate = 0.4, feedback = 0.3, manual = 0.5;
        bool manualMode = false;
    };
    void setControls (const Controls& c) noexcept { ctl = c; }

    static double rateHz (double v) noexcept
    {
        const auto r = 11.8e3 + 1.0e6 * audioTaper (1.0 - v);
        return 1.0 / (4.0 * (75.0 / 120.0) * 2.2e-6 * r);
    }

    double process (double vin) noexcept
    {
        lfo.advance (rateHz (ctl.rate), fs);

        // ---- input node: 100k from the jack, 75k + Color pot from the output
        const auto rFb = 75e3 + 1.0e6 * audioTaper (1.0 - ctl.feedback);
        const auto gs = 1.0 / 100e3, gf = 1.0 / rFb;
        const auto fb = fbHp.highpass (wetPrev);
        const auto node = (vin * gs + fb * gf) / (gs + gf);
        const auto dry = node; // the PNP follower feeds the stages and the dry path

        // ---- gate drive: v = Vgs / Vp, 0 = fully on, 1 = pinched off
        const auto target = ctl.manualMode ? 0.92 - 0.84 * std::clamp (ctl.manual, 0.0, 1.0)
                                           : 0.5 - 0.42 * lfo.triangle();
        const auto v = gate.lowpass (target);

        auto x = dry;
        for (size_t i = 0; i < stages.size(); ++i)
            x = stages[i].process (x, v, i + 1 == stages.size() ? 120.0 / 75.0 : 1.0, fs);
        const auto wet = 0.8 * x; // wet/dry trim
        wetPrev = 6.0 * std::tanh (x / 6.0); // fed back from B2 itself, ahead of the trim

        return 0.5 * (dry + wet);
    }

private:
    struct Stage
    {
        double s = 0.0, vdPrev = 0.0;

        /** gainIn = Rf / Rin of the op-amp (1 for 120k/120k, 1.6 for 75k/120k). */
        double process (double x, double v, double gainIn, double sampleRate) noexcept
        {
            constexpr double ron = 3.9e3, vp = -2.0, c = 0.01e-6;
            // 1 - (Vgs - Vds/2)/Vp, with v = Vgs/Vp: positive Vds pinches the drain end more
            const auto on = std::max (0.03, 1.0 - v + vdPrev / (2.0 * vp));
            const auto rds = ron / on;
            const auto r = rds * 120e3 / (rds + 120e3);
            const auto g = std::tan (pi * std::min (1.0 / (2.0 * pi * r * c), 0.45 * sampleRate) / sampleRate);
            const auto a = g / (1.0 + g);
            // + input = high-passed x (C in series, R to ground)
            const auto vv = (x - s) * a;
            const auto lp = vv + s;
            s = lp + vv;
            const auto vPlus = x - lp;
            vdPrev = vPlus;
            return (1.0 + gainIn) * vPlus - gainIn * x;
        }
    };

    double fs = 48000.0;
    Controls ctl;
    std::array<Stage, 6> stages;
    OnePole gate, fbHp;
    double wetPrev = 0.0;
    Lfo lfo;
};
} // namespace ehx

class EHXBadStone final : public Pedal
{
public:
    enum Knob { rate, feedback, manualShift, mode };

    static PedalInfo makeInfo()
    {
        PedalInfo info { "ehxbadstone", "Bad Stone", "Electro-Harmonix",
                         juce::Colour (0xffc3c5c7), juce::Colour (0xffe2621d),
                         {
                             { "Rate", 0.35f, [] (float v) { return juce::String (ehx::BadStoneCircuit::rateHz (v), 2) + " Hz"; } },
                             { "Feedback", 0.3f, formatPercent },
                             { "Manual Shift", 0.5f, formatPercent },
                             { "Mode", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Auto" : "Manual"); } },
                         } };
        info.knobs[mode].isSwitch = true;
        info.knobs[mode].positionNames = { "Manual", "", "Auto" };
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        for (auto& c : circuits)
            c.prepare (sampleRate);
        sides.prepare (sampleRate);
        for (auto* s : { &rateSm, &fbSm, &manualSm })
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
        const std::array<std::pair<juce::SmoothedValue<float>*, int>, 3> pots {
            { { &rateSm, rate }, { &fbSm, feedback }, { &manualSm, manualShift } }
        };
        for (auto& [sm, k] : pots)
        {
            sm->setTargetValue (knobs[(size_t) k]);
            if (first)
                sm->setCurrentAndTargetValue (knobs[(size_t) k]);
        }
        first = false;

        ehx::BadStoneCircuit::Controls c;
        c.manualMode = knobs[mode] < 0.5f;
        block = block.getSubsetChannelBlock (0, juce::jmin ((size_t) numCh, block.getNumChannels()));
        const auto working = sides.begin (block, [this] { circuits[1] = circuits[0]; });
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            c.rate = rateSm.getNextValue();
            c.feedback = fbSm.getNextValue();
            c.manual = manualSm.getNextValue();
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
    std::array<ehx::BadStoneCircuit, 2> circuits; // left and right
    SharedSides sides;
    juce::SmoothedValue<float> rateSm, fbSm, manualSm;
};
} // namespace pe
