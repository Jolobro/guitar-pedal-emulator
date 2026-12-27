#pragma once

#include "CircuitKit.h"
#include "LovetoneParts.h"
#include "Pedal.h"
#include "SharedSides.h"

namespace pe
{
namespace lt
{
/** Lovetone Brown Source, from the Aion FX "Obelisk" trace (V4, checked against an original):
    BC549C emitter follower, inverting TL072 stage with R4 220R + C2 470n in and
    R5 1k + (Drive 25kB || 1N914 pair) with C3 33n in the feedback, a Big-Muff-style tone
    stack whose high-pass leg the Mode rotary changes, then a x6.6 op-amp stage and Volume.
    Signal in volts. */
class BrownSourceCircuit
{
public:
    enum class Mode { off, one, two, three };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        inputHp.setup (600e3, 33e-9, fs); // C1 into R1 || R2 (1M2 each)

        tone = {};
        const auto s = tone.addNode(), t = tone.addNode(), h = tone.addNode();
        const auto l = tone.addNode(), w = tone.addNode(), p = tone.addNode();
        nT = t; nP = p;
        tone.setInput (s, 100.0); // op-amp output
        tone.addCapacitor (s, t, 2.2e-6);   // C4
        hpCap = tone.addCapacitor (t, h, 33e-9); // C5 (+ C7 / C6 from the Mode rotary)
        tone.addResistor (h, 0, 3.9e3);     // R8 (to VB)
        tone.addResistor (t, l, 3.9e3);     // R7
        tone.addCapacitor (l, 0, 33e-9);    // C8
        potLow = tone.addResistor (l, w, 50e3);
        potHigh = tone.addResistor (w, h, 50e3);
        tone.addCapacitor (w, p, 220e-9);   // C9
        tone.addResistor (p, 0, 1.2e6);     // R9
        tone.prepare (fs);

        setControls (0.5, 0.5, Mode::one);
        reset();
    }

    void reset()
    {
        inputHp.reset();
        tone.reset();
        vc2 = 0; iInPrev = 0; u = 0; iPrev = 0; vd = 0; outLp = 0;
    }

    /** drive, tone: 0..1 rotation. */
    void setControls (double drive, double toneKnob, Mode newMode)
    {
        rDrive = std::max (5.0, 25e3 * drive); // 25kB as a variable resistor
        const auto t = std::clamp (toneKnob, 0.0, 1.0);
        tone.setValue (potLow, std::max (50.0, 100e3 * t));         // lug 1 (low-pass leg) to wiper
        tone.setValue (potHigh, std::max (50.0, 100e3 * (1.0 - t))); // wiper to lug 3 (high-pass leg)
        if (newMode != mode)
        {
            mode = newMode;
            const double extra = mode == Mode::two ? 33e-9 : (mode == Mode::three ? 220e-9 : 0.0);
            tone.setValue (hpCap, 33e-9 + extra);
            const auto fc = 1.0 / (2.0 * pi * 220.0 * 33e-9); // C11 33n after R12 220R
            outLpCoeff = mode == Mode::two ? onePole (1.0 / (2.0 * pi * fc), fs) : 1.0;
        }
    }

    double process (double in) noexcept
    {
        const auto ve = inputHp.process (in); // emitter follower ~ unity

        // R4 + C2 into the op-amp's virtual ground (trapezoidal)
        const auto k2 = 1.0 / (2.0 * fs * 470e-9);
        const auto vcNew = (vc2 + k2 * (iInPrev + ve / 220.0)) / (1.0 + k2 / 220.0);
        const auto iIn = (ve - vcNew) / 220.0;
        vc2 = vcNew;

        // feedback: C3 across [R5 + (Drive || diodes)]; u = voltage across it = -out
        const auto k3 = 1.0 / (2.0 * fs * 33e-9);
        const auto target = u + k3 * (iIn + iInPrev - iPrev);
        auto branch = [this] (double x, double& di)
        {
            const auto e = std::exp (std::clamp (x / nvt, -60.0, 60.0));
            const auto sh = 0.5 * (e - 1.0 / e), ch = 0.5 * (e + 1.0 / e);
            di = 1.0 / rDrive + 2.0 * is * ch / nvt;
            return x / rDrive + 2.0 * is * sh;
        };
        // solve R5*i(vd) + vd + k3*i(vd) = target for vd (increasing)
        for (int it = 0; it < 30; ++it)
        {
            double di = 0.0;
            const auto i = branch (vd, di);
            const auto f = (1000.0 + k3) * i + vd - target;
            const auto step = f / ((1000.0 + k3) * di + 1.0);
            vd -= std::clamp (step, -0.2, 0.2);
            if (std::abs (step) < 1e-9)
                break;
        }
        double di = 0.0;
        const auto iBranch = branch (vd, di);
        u = 1000.0 * iBranch + vd;
        iPrev = iBranch;
        iInPrev = iIn;
        const auto out1 = ck::softClip (-u, -rail, rail, 0.15);

        tone.process (out1);
        const auto toneOut = mode == Mode::off ? tone.node (nT) : tone.node (nP);

        // IC1B: x(1 + 22k / 3k9), then C10 / R12 (+ C11 in Mode 2) into the Volume pot
        auto out2 = ck::softClip (toneOut * (1.0 + 22e3 / 3.9e3), -rail, rail, 0.15);
        outLp += outLpCoeff * (out2 - outLp);
        return outLp;
    }

private:
    static constexpr double rail = 2.85; // TL072 swing around half of ~8.7 V
    static constexpr double is = 2.52e-9, nvt = 1.752 * 0.025852;

    double fs = 48000.0, rDrive = 12.5e3;
    Mode mode = Mode::off;
    ck::HighPass inputHp;
    ck::LinearNetwork<6> tone;
    int nT = 0, nP = 0, hpCap = 0, potLow = 0, potHigh = 0;
    double vc2 = 0, iInPrev = 0, u = 0, iPrev = 0, vd = 0, outLp = 0, outLpCoeff = 1.0;
};
} // namespace lt

class LovetoneBrownSource final : public Pedal
{
public:
    enum Knob { drive, tone, volume, mode };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        PedalInfo info { "lovetonebrownsource", "Brown Source", "Lovetone",
                         juce::Colour (0xffad2f30), juce::Colour (0xfffaf1ea),
                         {
                             { "Drive", 0.5f, dial },
                             { "Tone", 0.5f, dial },
                             { "Volume", 0.5f, dial },
                             { "Mode", rotaryValue (1, 4), [] (float v) { return modeNames()[(size_t) rotaryIndex (v, 4)]; } },
                         } };
        info.knobs[mode].rotaryNames = modeNames();
        return info;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        oversampling = std::make_unique<Oversampler> (
            (size_t) numCh, 2);
        oversampling->initProcessing ((size_t) maxBlockSize);
        for (auto& c : circuits)
            c.prepare (sampleRate * 4.0);
        sides.prepare (sampleRate);
        driveSm.reset (sampleRate * 4.0, 0.03);
        toneSm.reset (sampleRate * 4.0, 0.03);
        volumeSm.reset (sampleRate, 0.03);
        first = true;
    }

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& c : circuits)
            c.reset();
        sides.reset();
        first = true;
    }

    int latencySamples() const override { return latencyOf (oversampling); }
    void setInLoop (bool inLoop) override { if (oversampling != nullptr) oversampling->setQuick (inLoop); }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (oversampling == nullptr)
            return;
        driveSm.setTargetValue (knobs[drive]);
        toneSm.setTargetValue (knobs[tone]);
        volumeSm.setTargetValue ((float) lt::audioTaper (knobs[volume]));
        const auto m = (lt::BrownSourceCircuit::Mode) rotaryIndex (knobs[mode], 4);
        if (first)
        {
            driveSm.setCurrentAndTargetValue (driveSm.getTargetValue());
            toneSm.setCurrentAndTargetValue (toneSm.getTargetValue());
            volumeSm.setCurrentAndTargetValue (volumeSm.getTargetValue());
            first = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);
        const auto working = (size_t) sides.begin (sub, [this] { circuits[1] = circuits[0]; });
        auto up = oversampling->processSamplesUp (sub);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const auto d = (double) driveSm.getNextValue();
            const auto t = (double) toneSm.getNextValue();
            for (size_t ch = 0; ch < working; ++ch)
            {
                if (i % 16 == 0)
                    circuits[ch].setControls (d, t, m);
                auto* x = up.getChannelPointer (ch);
                x[i] = (float) circuits[ch].process ((double) x[i]);
            }
        }
        sides.share (up);
        oversampling->processSamplesDown (sub);
        sides.end (sub);
        for (size_t i = 0; i < sub.getNumSamples(); ++i)
        {
            const auto g = volumeSm.getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
                sub.getChannelPointer (ch)[i] *= g;
        }
    }

private:
    static std::vector<juce::String> modeNames() { return { "Off", "1", "2", "3" }; }

    int numCh = 2;
    bool first = true;
    std::unique_ptr<Oversampler> oversampling;
    SharedSides sides;
    std::array<lt::BrownSourceCircuit, 2> circuits;
    juce::SmoothedValue<float> driveSm, toneSm, volumeSm;
};
} // namespace pe
