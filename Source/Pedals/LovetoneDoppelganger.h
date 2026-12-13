#pragma once

#include "LovetoneParts.h"
#include "Pedal.h"

namespace pe
{
namespace lt
{
/** Lovetone Doppelganger (V2, 1999), from the Aion FX "Quadratron" trace (checked against an
    original). Four op-amp all-pass stages whose resistors are LDRs (in parallel with 220k),
    with caps doubling stage to stage: 4n7 and 10n (HF pair), 22n and 47n (LF pair). Each pair
    has its own LEDs and Span pot (1kB). Color feeds stage 4 back into stage 2 through
    C9 6n8 + R15 270k. Blend sets how much phased signal the output mixer gets on top of the
    dry signal; Vibrato drops the dry signal. Spectral (the original's "spectral bypass")
    leaves the LEDs dark so the stages only add their static phase shift. Signal in volts. */
class DoppelgangerCircuit
{
public:
    struct Controls
    {
        double rate1 = 0.4, rate2 = 0.4, hfSpan = 0.6, lfSpan = 0.6, color = 0.3, blend = 1.0;
        bool antiphase = false, square = false, slow = false, spectral = false, vibrato = false, dual = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : ldrs)
            l.prepare (fs);
        colorHpCoeff = std::exp (-1.0 / (fs * 270e3 * 6.8e-9));
        reset();
    }

    void reset()
    {
        stages.fill (0.0);
        feedback = colorHpState = colorHpIn = 0.0;
        for (auto& l : ldrs)
            l.reset (0.0);
    }

    void setControls (const Controls& c) { ctl = c; }

    /** Both LFOs advance here; call once per sample before process() for each channel. */
    void advanceLfos (Lfo& lfo1, Lfo& lfo2) const noexcept
    {
        lfo1.advance (rcLfoHz (ctl.rate1, 100e3, 2.2e3, ctl.slow ? 40e-6 : 10e-6), fs);
        lfo2.advance (rcLfoHz (ctl.rate2, 100e3, 2.2e3, 10e-6), fs);
    }

    /** LED currents (mA) for the HF and LF pairs from the LFO states. */
    std::pair<double, double> ledCurrents (const Lfo& lfo1, const Lfo& lfo2) const noexcept
    {
        if (ctl.spectral)
            return { 0.0, 0.0 };
        // The LFO swings ~1.4..7.3 V; the LEDs hang from ~7.3 V (two diodes under the supply)
        // down to the LFO buffer, so they light while the LFO is low.
        auto volts = [] (double wave) { return 1.35 + 3.0 * (wave + 1.0); };
        const auto w1 = ctl.square ? lfo1.square() : lfo1.triangle();
        const auto lfV = volts (ctl.dual ? lfo2.triangle() : w1);
        auto hfV = volts (w1);
        if (ctl.antiphase)
            hfV = 2.0 * 4.35 - hfV;
        auto led = [] (double v, double span) { return ledCurrentMa (7.3 - v, 3.0 * 1e3 * (1.0 - std::clamp (span, 0.0, 1.0)) + 330.0); };
        return { led (hfV, ctl.hfSpan), led (lfV, ctl.lfSpan) };
    }

    double process (double in, double hfMa, double lfMa) noexcept
    {
        constexpr double crosstalk = 0.12; // unsealed LEDs/LDRs see a little of each other
        static constexpr double caps[4] = { 4.7e-9, 10e-9, 22e-9, 47e-9 };
        const double drive[4] = { hfMa + crosstalk * lfMa, hfMa + crosstalk * lfMa,
                                  lfMa + crosstalk * hfMa, lfMa + crosstalk * hfMa };

        const auto dry = std::clamp (in, -2.9, 2.9); // IC1A buffer
        auto x = dry;
        for (int s = 0; s < 4; ++s)
        {
            const auto r = 1.0 / (1.0 / ldrs[(size_t) s].process (drive[s]) + 1.0 / 220e3);
            const auto g = std::tan (std::min (0.49 * pi, 1.0 / (2.0 * fs * r * caps[s])));
            // first-order all-pass: (sRC - 1) / (sRC + 1) = x - 2 * lowpass(x)
            const auto v = (x - stages[(size_t) s]) * g / (1.0 + g);
            const auto lp = v + stages[(size_t) s];
            stages[(size_t) s] = lp + v;
            x = x - 2.0 * lp;
            if (s == 1)
                x -= feedback; // Color: into stage 2's inverting input
            x = std::clamp (x, -3.0, 3.0);
        }

        // Color pot (100kB from VB to stage 4) -> C9 6n8 -> R15 270k into stage 2's 220k feedback
        const auto c = std::clamp (ctl.color, 0.0, 1.0);
        const auto tap = c * x;
        colorHpState = colorHpCoeff * (colorHpState + tap - colorHpIn);
        colorHpIn = tap;
        feedback = colorHpState * 220e3 / (270e3 + 100e3 * c * (1.0 - c));

        // Output mixer IC1B (R17 91k): dry via R21/R22 (x0.93) and R20 100k, wet via Blend + R16 100k
        const auto b = std::clamp (ctl.blend, 0.0, 1.0);
        const auto wetGain = b * 100e3 / (100e3 + 100e3 * b * (1.0 - b));
        const auto dryGain = ctl.vibrato ? 0.0 : 0.934;
        return 0.91 * (dryGain * dry + wetGain * x);
    }

private:
    double fs = 48000.0;
    Controls ctl;
    std::array<Ldr, 4> ldrs;
    std::array<double, 4> stages {};
    double feedback = 0, colorHpState = 0, colorHpIn = 0, colorHpCoeff = 0;
};
} // namespace lt

class LovetoneDoppelganger final : public Pedal
{
public:
    enum Knob { rate1, rate2, hfSpan, lfSpan, color, blend, antiphase, square, slow, spectral, vibrato, dual };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto onOff = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        PedalInfo info { "lovetonedoppelganger", "Doppelganger", "Lovetone",
                         juce::Colour (0xff922539), juce::Colour (0xfff1dfb8),
                         {
                             { "LFO 1 Rate", 0.35f, [] (float v) { return hzText (v, 10e-6); } },
                             { "LFO 2 Rate", 0.5f, [] (float v) { return hzText (v, 10e-6); } },
                             { "HF Span", 0.6f, dial },
                             { "LF Span", 0.6f, dial },
                             { "Color", 0.25f, dial },
                             { "Blend", 1.0f, dial },
                             { "Antiphase", 0.0f, onOff },
                             { "Square", 0.0f, onOff },
                             { "Slow", 0.0f, onOff },
                             { "Spectral", 0.0f, onOff },
                             { "Vibrato", 0.0f, onOff },
                             { "Dual LFO", 0.0f, onOff },
                         } };
        for (auto k : { antiphase, square, slow, spectral, vibrato, dual })
            info.knobs[(size_t) k].isSwitch = true;
        info.knobs[vibrato].isFootswitch = true;
        info.knobs[dual].isFootswitch = true;
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        for (auto& c : circuits)
            c.prepare (sampleRate);
        for (auto* s : { &rate1Sm, &rate2Sm, &hfSm, &lfSm, &colorSm, &blendSm })
            s->reset (sampleRate, 0.05);
        first = true;
    }

    void reset() override
    {
        for (auto& c : circuits)
            c.reset();
        lfo1 = {};
        lfo2 = {};
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        const std::array<std::pair<juce::SmoothedValue<float>*, int>, 6> pots {
            { { &rate1Sm, rate1 }, { &rate2Sm, rate2 }, { &hfSm, hfSpan }, { &lfSm, lfSpan }, { &colorSm, color }, { &blendSm, blend } }
        };
        for (auto& [sm, k] : pots)
        {
            sm->setTargetValue (knobs[(size_t) k]);
            if (first)
                sm->setCurrentAndTargetValue (knobs[(size_t) k]);
        }
        first = false;

        lt::DoppelgangerCircuit::Controls c;
        c.antiphase = knobs[antiphase] >= 0.5f;
        c.square = knobs[square] >= 0.5f;
        c.slow = knobs[slow] >= 0.5f;
        c.spectral = knobs[spectral] >= 0.5f;
        c.vibrato = knobs[vibrato] >= 0.5f;
        c.dual = knobs[dual] >= 0.5f;

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            c.rate1 = rate1Sm.getNextValue();
            c.rate2 = rate2Sm.getNextValue();
            c.hfSpan = hfSm.getNextValue();
            c.lfSpan = lfSm.getNextValue();
            c.color = colorSm.getNextValue();
            c.blend = blendSm.getNextValue();
            for (auto& circuit : circuits)
                circuit.setControls (c);
            circuits[0].advanceLfos (lfo1, lfo2);
            const auto [hf, lf] = circuits[0].ledCurrents (lfo1, lfo2);
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto* x = block.getChannelPointer (ch);
                x[i] = (float) circuits[ch].process ((double) x[i], hf, lf);
            }
        }
    }

private:
    static juce::String hzText (float v, double farads)
    {
        const auto hz = lt::rcLfoHz (v, 100e3, 2.2e3, farads);
        return hz < 1.0 ? juce::String (1.0 / hz, 2) + " s" : juce::String (hz, 2) + " Hz";
    }

    int numCh = 2;
    bool first = true;
    lt::Lfo lfo1, lfo2;
    std::array<lt::DoppelgangerCircuit, 2> circuits;
    juce::SmoothedValue<float> rate1Sm, rate2Sm, hfSm, lfSm, colorSm, blendSm;
};
} // namespace pe
