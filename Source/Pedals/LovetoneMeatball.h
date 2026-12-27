#pragma once

#include "CircuitKit.h"
#include "LovetoneParts.h"
#include "Pedal.h"
#include "SharedSides.h"

namespace pe
{
namespace lt
{
/** Lovetone Meatball, from the Aion FX "Spectron" trace (checked against an original).
    A Mu-tron III style envelope filter:
    - Trigger: Sensitivity pot, a Bandwidth cap (470n full, 22n highs only, or off), and an
      LM358 inverting amp (x1M8 / ~5k) that slams to the rail on each negative half-cycle.
      Its pulses charge C7 10u through D5 + Attack (5kB); Decay (100kA) drains it.
    - Two green LEDs on that voltage (through Intensity 1kB) light two LDRs, which are the
      resistors of a two-integrator state-variable filter (R18 220k / R19 120k in parallel,
      Range caps 2n2..17n2). Sweep Down hangs the LEDs from the supply instead, so they
      dim as the envelope rises.
    - Color feeds the band-pass output back into the summing amp (resonance).
    - Mode picks LP / BP / HP, Blend mixes with the dry signal.
    Signal in volts. Runs at 2x so the resonant op-amp clipping stays clean. */
class MeatballCircuit
{
public:
    enum class Sweep { up, down };
    enum class Bandwidth { full, off, half };
    enum class Mode { lowPass, bandPass, highPass };

    struct Controls
    {
        double sensitivity = 0.7, attack = 0.1, decay = 0.4, color = 0.4, intensity = 0.8, blend = 1.0;
        Sweep sweep = Sweep::up;
        Bandwidth bandwidth = Bandwidth::full;
        Mode mode = Mode::lowPass;
        int range = 2; // 0 = lowest .. 3 = highest
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto* l : { &ldr1, &ldr2 })
            l->prepare (fs);
        reset();
    }

    void reset()
    {
        vcTrig = iTrigPrev = 0; env = 0; s1 = s2 = 0;
        const auto i = ledCurrent();
        ldr1.reset (i);
        ldr2.reset (i);
    }

    void setControls (const Controls& c) { ctl = c; }

    double envelopeVolts() const noexcept { return env; }

    double process (double in) noexcept
    {
        const auto dry = ck::softClip (in, -rail, rail, 0.15); // IC1A buffer

        // --- trigger amp and envelope
        double amp = 0.0;
        if (ctl.bandwidth != Bandwidth::off)
        {
            const auto s = std::clamp (ctl.sensitivity, 0.0, 1.0);
            const auto src = dry * s;                         // Sensitivity 10kB divider
            const auto r = 4.7e3 + 10e3 * s * (1.0 - s) + 1.0; // R5 + pot output impedance
            const auto c = ctl.bandwidth == Bandwidth::full ? 470e-9 : 22e-9;
            const auto k = 1.0 / (2.0 * fs * c);
            const auto vcNew = (vcTrig + k * (iTrigPrev + src / r)) / (1.0 + k / r);
            const auto i = (src - vcNew) / r;
            vcTrig = vcNew;
            iTrigPrev = i;
            amp = std::clamp (-1.8e6 * i, 0.0, 7.2); // LM358 on a single supply
        }
        {
            const auto rCharge = 100.0 + 5e3 * std::clamp (ctl.attack, 0.0, 1.0) + 1.0;
            const auto rDecay = 1.5e3 + 100e3 * audioTaper (ctl.decay);
            const auto dt = 1.0 / (fs * 10e-6);
            const auto source = amp - 0.6; // through D5
            const bool charging = source > env;
            const auto gIn = charging ? 1.0 / rCharge : 0.0;
            env = (env + dt * gIn * source) / (1.0 + dt * (gIn + 1.0 / rDecay));
        }

        // --- LEDs and LDRs
        const auto iLed = ledCurrent();
        const auto rA = parallel (ldr1.process (iLed), 220e3);
        const auto rB = parallel (ldr2.process (iLed), 120e3);

        // --- state-variable filter (topology-preserving, unequal integrators)
        static constexpr double caps[4] = { 17.2e-9, 9.0e-9, 5.5e-9, 2.2e-9 };
        const auto cap = caps[std::clamp (ctl.range, 0, 3)];
        const auto g1 = std::tan (std::min (0.49 * pi, 1.0 / (2.0 * fs * rA * cap)));
        const auto g2 = std::tan (std::min (0.49 * pi, 1.0 / (2.0 * fs * rB * cap)));
        const auto rColor = 100e3 * std::clamp (ctl.color, 0.0, 1.0) + 1.0;
        const auto k3 = 3.0 * 1.5e3 / (1.5e3 + rColor); // R15 1k5 sets how much BP reaches IC1B +

        const auto u = -dry; // IC1B inverts the input (R13 = R14 = R17 = 10k)
        auto hp = (u - (k3 + g2) * s1 - s2) / (1.0 + k3 * g1 + g1 * g2);
        hp = ck::softClip (hp, -rail, rail, 0.2);
        const auto b = ck::softClip (g1 * hp + s1, -rail, rail, 0.2);
        s1 = b + g1 * hp;
        const auto lp = ck::softClip (g2 * b + s2, -rail, rail, 0.2);
        s2 = lp + g2 * b;

        double wet = lp;
        if (ctl.mode == Mode::bandPass) wet = -b;
        else if (ctl.mode == Mode::highPass) wet = hp;

        const auto bl = std::clamp (ctl.blend, 0.0, 1.0); // Blend 10kB between two low-impedance outputs
        return dry * (1.0 - bl) + wet * bl;
    }

private:
    static constexpr double rail = 2.85;

    static double parallel (double a, double b) noexcept { return a * b / (a + b); }

    /** Current through each of the three LEDs (two LDR LEDs + the Sense LED). */
    double ledCurrent() const noexcept
    {
        const auto rInt = 1e3 * (1.0 - std::clamp (ctl.intensity, 0.0, 1.0)); // 1kB, clockwise = brighter
        const auto e = std::min (env, 7.2);                                     // IC2B buffer swing
        const auto drive = ctl.sweep == Sweep::up ? e : 8.7 - e;
        return ledCurrentMa (drive, 3.0 * (330.0 + rInt) + 330.0);
    }

    double fs = 48000.0;
    Controls ctl;
    Ldr ldr1, ldr2;
    double vcTrig = 0, iTrigPrev = 0, env = 0, s1 = 0, s2 = 0;
};
} // namespace lt

class LovetoneMeatball final : public Pedal
{
public:
    enum Knob { sensitivity, attack, decay, color, intensity, blend, sweep, bandwidth, mode, range };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto names = [] (std::vector<juce::String> n) { return [n] (float v) { return n[(size_t) rotaryIndex (v, (int) n.size())]; }; };
        PedalInfo info { "lovetonemeatball", "Meatball", "Lovetone",
                         juce::Colour (0xff2459a8), juce::Colour (0xfff2f5fb),
                         {
                             { "Sensitivity", 0.75f, dial },
                             { "Attack", 0.05f, dial },
                             { "Decay", 0.35f, dial },
                             { "Color", 0.35f, dial },
                             { "Intensity", 0.85f, dial },
                             { "Blend", 1.0f, dial },
                             { "Sweep", 0.0f, names (sweepNames()) },
                             { "Bandwidth", 0.0f, names (bandwidthNames()) },
                             { "Mode", 0.0f, names (modeNames()) },
                             { "Range", rotaryValue (2, 4), names (rangeNames()) },
                         } };
        info.knobs[sweep].rotaryNames = sweepNames();
        info.knobs[bandwidth].rotaryNames = bandwidthNames();
        info.knobs[mode].rotaryNames = modeNames();
        info.knobs[range].rotaryNames = rangeNames();
        return info;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        oversampling = std::make_unique<Oversampler> (
            (size_t) numCh, 1);
        oversampling->initProcessing ((size_t) maxBlockSize);
        for (auto& c : circuits)
            c.prepare (sampleRate * 2.0);
        sides.prepare (sampleRate);
        for (auto* s : { &sensSm, &attackSm, &decaySm, &colorSm, &intensitySm, &blendSm })
            s->reset (sampleRate * 2.0, 0.03);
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
        const std::array<std::pair<juce::SmoothedValue<float>*, int>, 6> pots {
            { { &sensSm, sensitivity }, { &attackSm, attack }, { &decaySm, decay },
              { &colorSm, color }, { &intensitySm, intensity }, { &blendSm, blend } }
        };
        for (auto& [sm, k] : pots)
        {
            sm->setTargetValue (knobs[(size_t) k]);
            if (first)
                sm->setCurrentAndTargetValue (knobs[(size_t) k]);
        }

        lt::MeatballCircuit::Controls c;
        c.sweep = (lt::MeatballCircuit::Sweep) rotaryIndex (knobs[sweep], 2);
        c.bandwidth = (lt::MeatballCircuit::Bandwidth) rotaryIndex (knobs[bandwidth], 3);
        c.mode = (lt::MeatballCircuit::Mode) rotaryIndex (knobs[mode], 3);
        c.range = rotaryIndex (knobs[range], 4);
        if (first)
        {
            fillPots (c);
            for (auto& circuit : circuits)
            {
                circuit.setControls (c);
                circuit.reset();
            }
            first = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);
        const auto working = (size_t) sides.begin (sub, [this] { circuits[1] = circuits[0]; });
        auto up = oversampling->processSamplesUp (sub);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            fillPots (c, true);
            for (size_t ch = 0; ch < working; ++ch)
            {
                circuits[ch].setControls (c);
                auto* x = up.getChannelPointer (ch);
                x[i] = (float) circuits[ch].process ((double) x[i]);
            }
        }
        sides.share (up);
        oversampling->processSamplesDown (sub);
        sides.end (sub);
    }

private:
    void fillPots (lt::MeatballCircuit::Controls& c, bool advance = false)
    {
        auto next = [advance] (juce::SmoothedValue<float>& s) { return (double) (advance ? s.getNextValue() : s.getCurrentValue()); };
        c.sensitivity = next (sensSm);
        c.attack = next (attackSm);
        c.decay = next (decaySm);
        c.color = next (colorSm);
        c.intensity = next (intensitySm);
        c.blend = next (blendSm);
    }

    static std::vector<juce::String> sweepNames() { return { "Up", "Down" }; }
    static std::vector<juce::String> bandwidthNames() { return { "Full", "Off", "Half" }; }
    static std::vector<juce::String> modeNames() { return { "LP", "BP", "HP" }; }
    static std::vector<juce::String> rangeNames() { return { "1", "2", "3", "4" }; }

    int numCh = 2;
    bool first = true;
    std::unique_ptr<Oversampler> oversampling;
    SharedSides sides;
    std::array<lt::MeatballCircuit, 2> circuits;
    juce::SmoothedValue<float> sensSm, attackSm, decaySm, colorSm, intensitySm, blendSm;
};
} // namespace pe
