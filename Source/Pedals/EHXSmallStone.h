#pragma once

#include "EHXParts.h"
#include "Pedal.h"
#include "SharedSides.h"

#include <array>

namespace pe
{
namespace ehx
{
/** Electro-Harmonix Small Stone, vintage V2 ("Issue J", 1977), from Bernard Duur's trace of a
    1977-05 unit (bernardduur.blogspot.com, "EHX - Small Stone / vintage versions"). David
    Cockerell's OTA phaser: four EH1048 (CA3094-type: OTA + Darlington follower) all-pass stages.
    - Input: R1 100k into node A, C1 6n8 / R2 470k to Q1 (BC239) + Q2 (BC309), a feedback pair
      with gain 1 + R5/R4 = 2. Q2's collector feeds the stages (C2 10u) and the dry mix (R24 30k).
    - Each stage: R7 (30k, then 27k) into the OTA's - input, R10 27k back from the follower,
      R9 1k to the bias; C 6n8 from the stage input to the OTA output. The OTA output current
      charges that cap, so y/x = (s - w)/(s + w) with w = gm * k / C (k = R9-divider ~1/29).
      The OTA's tanh input stage is kept: loud notes near the notch squash a little.
    - Mix: wet R25 27k + dry R24 30k, C7 100n / R26 470k out.
    - Color (DPDT): on, R27 is shorted and the last stage's output comes back through
      R30 3k3 / R29 4k7, R28 27k and C8 6n8 into node A (positive feedback, ~0.87 loop gain);
      off, R27 270k loads node A and the feedback network is grounded.
    - LFO: IC1 integrates its own Iabc into C12 33u, Q5/Q6 make the Schmitt trigger; the
      triangle drives the four Iabc pins (diode-like) through R44 100R, so the sweep is roughly
      exponential in frequency. Rate = P1 1M reverse-log. The Color switch's other pole changes
      the Schmitt network (R41 22k): slower and deeper.
    Guesses (no Iabc/threshold numbers on the trace): sweep of each stage's pole 180 Hz..2.6 kHz
    (Color: 140 Hz..3.3 kHz), Rate 0.15..7 Hz (Color: x0.7). Signal in volts. */
class SmallStoneCircuit
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        h = 1.0 / fs;
        inHp.setHz (1.0 / (2.0 * pi * 470e3 * 6.8e-9), fs); // C1 / R2
        outHp.setHz (1.0 / (2.0 * pi * 470e3 * 100e-9), fs); // C7 / R26
        for (size_t i = 0; i < stages.size(); ++i)
        {
            const auto r7 = i == 0 ? 30e3 : 27e3;
            const auto g = 1.0 / r7 + 1.0 / 27e3 + 1.0 / 1e3;
            stages[i].ka = (1.0 / r7) / g;
            stages[i].kb = (1.0 / 27e3) / g;
        }
        reset();
    }

    void reset()
    {
        for (auto& s : stages)
            s.s = s.xPrev = s.fPrev = 0.0;
        inHp.reset();
        outHp.reset();
        vc = iPrev = wetPrev = vinPrev = 0.0;
        lfo.phase = 0.25;
    }

    void setControls (double rateKnob, bool colorOn) noexcept
    {
        rate = rateKnob;
        color = colorOn;
    }

    static double rateHz (double v, bool colorOn) noexcept
    {
        return expRange (v, 0.15, 7.0) * (colorOn ? 0.7 : 1.0);
    }

    double process (double vin) noexcept
    {
        lfo.advance (rateHz (rate, color), fs);

        // ---- Node A: input through R1, Color feedback through C8 + R28
        constexpr double r1 = 100e3, rq = 470e3, r27 = 270e3, c8 = 6.8e-9;
        constexpr double rth = 3.3e3 * 4.7e3 / 8.0e3, rf = 27e3 + rth;
        const auto vth = wetPrev * 4.7 / 8.0;
        double vA;
        if (color)
        {
            constexpr double gt = 1.0 / r1 + 1.0 / rf + 1.0 / rq;
            constexpr double alpha = (1.0 - 1.0 / (rf * gt)) / rf, beta = 1.0 / (r1 * rf * gt);
            vc = (vc + h / (2.0 * c8) * (iPrev + alpha * vth - beta * vin)) / (1.0 + h * alpha / (2.0 * c8));
            iPrev = alpha * (vth - vc) - beta * vin;
            vA = (vin / r1 + (vth - vc) / rf) / gt;
        }
        else
        {
            // C8 hangs from the grounded switch: it just follows the divider through R28
            constexpr double a = 1.0 / rf;
            vc = (vc + h / (2.0 * c8) * (iPrev + a * vth)) / (1.0 + h * a / (2.0 * c8));
            iPrev = a * (vth - vc);
            constexpr double load = r27 * rq / (r27 + rq);
            vA = vin * load / (r1 + load);
        }
        vinPrev = vin;

        // ---- Q1/Q2: gain 2, ~2.9 V of swing before Q2 saturates
        auto amp = 2.0 * inHp.highpass (vA);
        amp = 2.9 * std::tanh (amp / 2.9);

        // ---- the four OTA stages, sharing one Iabc
        const auto tri = lfo.triangle();
        const auto lo = color ? 140.0 : 180.0, hi = color ? 3300.0 : 2600.0;
        const auto f0 = lo * std::pow (hi / lo, 0.5 * (tri + 1.0));
        constexpr double vt2 = 2.0 * 0.02585, cStage = 6.8e-9;
        // Iabc for that pole in stages 2-4 (kb is the same in all four)
        const auto iabc = f0 * 2.0 * pi * vt2 * cStage / stages[1].kb;
        const auto wT = pi * f0 / fs;
        const auto prewarp = std::tan (wT) / wT;
        const auto rateConst = iabc / cStage * prewarp; // I/C, scaled so the pole lands where it should

        auto x = amp;
        for (auto& st : stages)
            x = st.process (x, rateConst, h, vt2);
        const auto wet = x;
        wetPrev = wet;

        // ---- mixer (R24 30k dry, R25 27k wet), C7 / R26 out
        const auto mix = (amp / 30e3 + wet / 27e3) / (1.0 / 30e3 + 1.0 / 27e3);
        return outHp.highpass (mix);
    }

private:
    /** One OTA all-pass stage. State s = voltage across the 6n8 = y - x. */
    struct Stage
    {
        double ka = 0.0345, kb = 0.0345, s = 0.0, xPrev = 0.0, fPrev = 0.0;

        double process (double x, double iOverC, double dt, double vt2) noexcept
        {
            // ds/dt = -(I/C) tanh((ka x + kb (x + s)) / 2Vt), trapezoidal, two Newton steps
            auto f = [&] (double sv) { return -iOverC * std::tanh ((ka * x + kb * (x + sv)) / vt2); };
            auto sNew = s + dt * fPrev; // predictor
            for (int it = 0; it < 3; ++it)
            {
                const auto t = std::tanh ((ka * x + kb * (x + sNew)) / vt2);
                const auto fv = -iOverC * t;
                const auto df = -iOverC * (1.0 - t * t) * kb / vt2;
                const auto res = sNew - s - 0.5 * dt * (fPrev + fv);
                sNew -= res / (1.0 - 0.5 * dt * df);
            }
            s = sNew;
            fPrev = f (s);
            xPrev = x;
            return x + s;
        }
    };

    double fs = 48000.0, h = 1.0 / 48000.0;
    double rate = 0.5;
    bool color = false;
    std::array<Stage, 4> stages;
    OnePole inHp, outHp;
    double vc = 0.0, iPrev = 0.0, wetPrev = 0.0, vinPrev = 0.0;
    Lfo lfo;
};
} // namespace ehx

class EHXSmallStone final : public Pedal
{
public:
    enum Knob { rate, color };

    static PedalInfo makeInfo()
    {
        PedalInfo info { "ehxsmallstone", "Small Stone", "Electro-Harmonix",
                         juce::Colour (0xffc7c9c8), juce::Colour (0xffb3262c),
                         {
                             { "Rate", 0.4f, [] (float v) { return juce::String (ehx::SmallStoneCircuit::rateHz (v, false), 2) + " Hz"; } },
                             { "Color", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
                         } };
        info.knobs[color].isSwitch = true;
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
        const bool colorOn = knobs[color] >= 0.5f;
        block = block.getSubsetChannelBlock (0, juce::jmin ((size_t) numCh, block.getNumChannels()));
        const auto working = sides.begin (block, [this] { circuits[1] = circuits[0]; });
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const auto r = rateSm.getNextValue();
            for (int ch = 0; ch < working; ++ch)
            {
                circuits[(size_t) ch].setControls (r, colorOn);
                block.setSample (ch, (int) i, (float) circuits[(size_t) ch].process (block.getSample (ch, (int) i)));
            }
        }
        sides.share (block);
        sides.end (block);
    }

private:
    int numCh = 2;
    bool first = true;
    std::array<ehx::SmallStoneCircuit, 2> circuits; // left and right
    SharedSides sides;
    juce::SmoothedValue<float> rateSm;
};
} // namespace pe
