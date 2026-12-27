#pragma once

#include "LovetoneParts.h"
#include "Pedal.h"

namespace pe
{
namespace lt
{
/** Lovetone Wobulator: mono in, stereo out, two LFOs and two optical (LED + LDR) level
    controls, one per output. No verified schematic is public, so this follows the published
    description of the original (Sound On Sound, 1998) built from the same opto parts as the
    other Lovetone models:
    - Tremulant: both sides pulse together; the left output is low-pass shelved and the
      right high-pass shelved for a subtle stereo spread. (Corner and depth are guesses, chosen so
      that a guitar, dark or bright, is about as loud on the right as on the left.)
    - Panner: the sides pulse in anti-phase.
    - Vibrato: anti-phase with the filtering, a swirling harmonic tremolo.
    - Dual: LFO 1 on the left, LFO 2 (which runs up to audio rates) on the right.
    The Left / Right footswitches switch the effect on each side. Signal in volts. */
class WobulatorCircuit
{
public:
    enum class Mode { tremulant, panner, vibrato, dual };

    struct Controls
    {
        double rate1 = 0.4, rate2 = 0.5, depthL = 0.7, depthR = 0.7;
        Mode mode = Mode::tremulant;
        bool square1 = false, square2 = false, left = true, right = true;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        ldrL.prepare (fs);
        ldrR.prepare (fs);
        lpCoeff = onePole (1.0 / (2.0 * pi * 450.0), fs);
        reset();
    }

    void reset()
    {
        lfo1 = {};
        lfo2 = {};
        ldrL.reset();
        ldrR.reset();
        lp = 0;
    }

    void setControls (const Controls& c) { ctl = c; }

    static double rate1Hz (double v) noexcept { return expRange (v, 0.4, 14.0); }
    static double rate2Hz (double v) noexcept { return expRange (v, 0.4, 90.0); }

    /** One mono input sample in, a left/right pair out. */
    std::pair<double, double> process (double in) noexcept
    {
        lfo1.advance (rate1Hz (ctl.rate1), fs);
        lfo2.advance (rate2Hz (ctl.rate2), fs);

        auto wave = [] (const Lfo& l, bool sq) { return 0.5 * ((sq ? l.square() : l.triangle()) + 1.0); }; // 0..1
        const auto w1 = wave (lfo1, ctl.square1);
        auto wl = w1, wr = w1;
        if (ctl.mode == Mode::panner || ctl.mode == Mode::vibrato)
            wr = 1.0 - w1;
        else if (ctl.mode == Mode::dual)
            wr = wave (lfo2, ctl.square2);

        // Depth sets how hard each LED is driven (peak ~10 mA at full depth)
        auto led = [] (double w, double depth) { return ledCurrentMa (1.6 + 4.9 * w * std::clamp (depth, 0.0, 1.0), 470.0); };
        const auto rl = ldrL.process (ctl.left ? led (wl, ctl.depthL) : 0.0);
        const auto rr = ldrR.process (ctl.right ? led (wr, ctl.depthR) : 0.0);
        constexpr double rSeries = 22e3; // LDR shunts the signal after a series resistor
        const auto gl = rl / (rSeries + rl), gr = rr / (rSeries + rr);

        const auto x = std::clamp (in, -2.9, 2.9);
        lp += lpCoeff * (x - lp);
        auto outL = x, outR = x;
        if (ctl.mode == Mode::tremulant || ctl.mode == Mode::vibrato)
        {
            outL = 0.55 * x + 0.45 * lp;       // low-pass shelf
            outR = x - 0.45 * lp;              // high-pass shelf
        }
        return { ctl.left ? outL * gl : x, ctl.right ? outR * gr : x };
    }

private:
    double fs = 48000.0, lpCoeff = 0.1, lp = 0;
    Controls ctl;
    Lfo lfo1, lfo2;
    Ldr ldrL, ldrR;
};
} // namespace lt

class LovetoneWobulator final : public Pedal
{
public:
    enum Knob { rate1, rate2, depthL, depthR, mode, wave, left, right };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto names = [] (std::vector<juce::String> n) { return [n] (float v) { return n[(size_t) rotaryIndex (v, (int) n.size())]; }; };
        auto onOff = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        PedalInfo info { "lovetonewobulator", "Wobulator", "Lovetone",
                         juce::Colour (0xff1d6863), juce::Colour (0xffefd534),
                         {
                             { "Rate 1", 0.4f, [] (float v) { return juce::String (lt::WobulatorCircuit::rate1Hz (v), 2) + " Hz"; } },
                             { "Rate 2", 0.45f, [] (float v) { return juce::String (lt::WobulatorCircuit::rate2Hz (v), 2) + " Hz"; } },
                             { "Depth L", 0.55f, dial },
                             { "Depth R", 0.55f, dial },
                             { "Mode", 0.0f, names (modeNames()) },
                             { "Wave", 0.0f, names (waveNames()) },
                             { "Left", 1.0f, onOff },
                             { "Right", 1.0f, onOff },
                         } };
        info.knobs[mode].rotaryNames = modeNames();
        info.knobs[wave].rotaryNames = waveNames();
        for (auto k : { left, right })
        {
            info.knobs[(size_t) k].isSwitch = true;
            info.knobs[(size_t) k].isFootswitch = true;
        }
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        circuit.prepare (sampleRate);
        for (auto* s : { &rate1Sm, &rate2Sm, &depthLSm, &depthRSm })
            s->reset (sampleRate, 0.05);
        first = true;
    }

    void reset() override
    {
        circuit.reset();
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        const std::array<std::pair<juce::SmoothedValue<float>*, int>, 4> pots {
            { { &rate1Sm, rate1 }, { &rate2Sm, rate2 }, { &depthLSm, depthL }, { &depthRSm, depthR } }
        };
        for (auto& [sm, k] : pots)
        {
            sm->setTargetValue (knobs[(size_t) k]);
            if (first)
                sm->setCurrentAndTargetValue (knobs[(size_t) k]);
        }
        first = false;

        lt::WobulatorCircuit::Controls c;
        c.mode = (lt::WobulatorCircuit::Mode) rotaryIndex (knobs[mode], 4);
        const auto w = rotaryIndex (knobs[wave], 4);
        c.square1 = w == 1 || w == 3;
        c.square2 = w == 2 || w == 3;
        c.left = knobs[left] >= 0.5f;
        c.right = knobs[right] >= 0.5f;

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto* l = block.getChannelPointer (0);
        auto* r = channels > 1 ? block.getChannelPointer (1) : nullptr;
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            c.rate1 = rate1Sm.getNextValue();
            c.rate2 = rate2Sm.getNextValue();
            c.depthL = depthLSm.getNextValue();
            c.depthR = depthRSm.getNextValue();
            circuit.setControls (c);
            const auto in = r != nullptr ? 0.5 * ((double) l[i] + (double) r[i]) : (double) l[i]; // mono input jack
            const auto [outL, outR] = circuit.process (in);
            l[i] = (float) outL;
            if (r != nullptr)
                r[i] = (float) outR;
        }
    }

private:
    static std::vector<juce::String> modeNames() { return { "Tremulant", "Panner", "Vibrato", "Dual" }; }
    static std::vector<juce::String> waveNames() { return { "Tri/Tri", "Sq/Tri", "Tri/Sq", "Sq/Sq" }; }

    int numCh = 2;
    bool first = true;
    lt::WobulatorCircuit circuit;
    juce::SmoothedValue<float> rate1Sm, rate2Sm, depthLSm, depthRSm;
};
} // namespace pe
