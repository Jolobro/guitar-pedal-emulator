#pragma once

#include "CircuitKit.h"
#include "LovetoneParts.h"
#include "Pedal.h"
#include "SharedSides.h"

namespace pe
{
namespace lt
{
/** Lovetone Ring Stinger, from the Aion FX "Neurotron" trace (checked against an original):
    - Drive: inverting op-amp (R5 150R + C4 47u in) with Drive 100kA || C5 3n3 || two
      1N914 pairs (clip at about +-1.2 V) || an LDR that is lit in Octave mode.
    - Transformer diode-ring modulator (germanium/Schottky ring, LT44 transformers), modelled
      with Parker & Valimaki's diode-ring equations. The carrier is the VCO in Ring mode,
      and the driven guitar itself in Octave mode (full-wave rectified = octave up fuzz).
    - VCO: sine / triangle / saw / square, with the LFO (triangle or square) on its pulse
      width or its frequency. LFO Lock freezes the LFO.
    - Timbre: 100kB pot bridged by C7 1n5 with C8 6n8 from the wiper to ground.
    - Blend between the buffered dry signal and the effect.
    Signal in volts. Runs at 4x. */
class RingStingerCircuit
{
public:
    enum class Shape { sine, triangle, saw, square };
    enum class LfoType { triPwm, squarePwm, triFm, squareFm };

    struct Controls
    {
        double depth = 0.4, rate = 0.4, vcoFreq = 0.5, drive = 0.5, timbre = 0.5, blend = 1.0;
        Shape shape = Shape::sine;
        LfoType lfoType = LfoType::triFm;
        bool lock = false, octave = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        timbre = {};
        const auto s = timbre.addNode(), w = timbre.addNode(), o = timbre.addNode(), p = timbre.addNode();
        nOut = p;
        timbre.setInput (s, 600.0);              // transformer secondary
        potA = timbre.addResistor (s, w, 50e3);  // Timbre 100kB, lug 3 side
        potB = timbre.addResistor (w, o, 50e3);  // lug 1 side
        timbre.addCapacitor (s, o, 1.5e-9);      // C7 bridges the pot
        timbre.addCapacitor (w, 0, 6.8e-9);      // C8 from the wiper
        timbre.addCapacitor (o, p, 100e-9);      // C9
        timbre.addResistor (p, 0, 100e3);        // R8 (IC2A input bias)
        timbre.prepare (fs);
        octaveLdr.prepare (fs);
        reset();
    }

    void reset()
    {
        timbre.reset();
        vc4 = iInPrev = u = iPrev = 0;
        lfo = {};
        vcoPhase = 0;
        octaveLdr.reset (ctl.octave ? octaveLedMa : 0.0);
    }

    void setControls (const Controls& c)
    {
        ctl = c;
        const auto t = std::clamp (ctl.timbre, 0.0, 1.0);
        timbre.setValue (potA, std::max (50.0, 100e3 * (1.0 - t)));
        timbre.setValue (potB, std::max (50.0, 100e3 * t));
    }

    static double lfoHz (double v) noexcept { return expRange (v, 0.15, 30.0); }
    static double vcoHz (double v) noexcept { return expRange (v, 8.0, 4000.0); }

    double process (double in) noexcept
    {
        const auto dry = std::clamp (in, -2.9, 2.9); // IC1B buffer

        // --- drive stage
        const auto k4 = 1.0 / (2.0 * fs * 47e-6);
        const auto vcNew = (vc4 + k4 * (iInPrev + dry / 150.0)) / (1.0 + k4 / 150.0);
        const auto iIn = (dry - vcNew) / 150.0;
        vc4 = vcNew;
        const auto rLdr = octaveLdr.process (ctl.octave ? octaveLedMa : 0.0);
        const auto rDrive = 100e3 * audioTaper (ctl.drive) + 0.5;
        const auto gLin = 1.0 / rDrive + 1.0 / rLdr;
        const auto k5 = 1.0 / (2.0 * fs * 3.3e-9);
        const auto target = u + k5 * (iIn + iInPrev - iPrev);
        // solve u + k5 * i(u) = target, i(u) = u * gLin + 2 Is sinh(u / 2nVt)
        auto branch = [gLin] (double x, double& di)
        {
            const auto e = std::exp (std::clamp (x / nvt2, -60.0, 60.0));
            di = gLin + is * (e + 1.0 / e) / nvt2;
            return x * gLin + is * (e - 1.0 / e);
        };
        for (int it = 0; it < 30; ++it)
        {
            double di = 0.0;
            const auto i = branch (u, di);
            const auto f = u + k5 * i - target;
            const auto step = std::clamp (f / (1.0 + k5 * di), -0.3, 0.3);
            u -= step;
            if (std::abs (step) < 1e-9)
                break;
        }
        double di = 0.0;
        iPrev = branch (u, di);
        iInPrev = iIn;
        const auto modulator = -u;

        // --- LFO and VCO
        double lfoValue = 0.0;
        const bool squareLfo = ctl.lfoType == LfoType::squarePwm || ctl.lfoType == LfoType::squareFm;
        if (! ctl.lock)
            lfo.advance (lfoHz (ctl.rate), fs);
        lfoValue = squareLfo ? lfo.square() : lfo.triangle();
        if (ctl.lock && squareLfo)
            lfoValue = 1.0; // locked square: Depth becomes a manual offset
        const auto depth = std::clamp (ctl.depth, 0.0, 1.0);
        const bool fm = ctl.lfoType == LfoType::triFm || ctl.lfoType == LfoType::squareFm;

        double carrier;
        if (ctl.octave)
        {
            carrier = modulator; // the guitar rings itself
        }
        else
        {
            const auto hz = vcoHz (ctl.vcoFreq) * (fm ? std::exp2 (2.5 * depth * lfoValue) : 1.0);
            const auto dt = std::min (0.45, hz / fs);
            vcoPhase += dt;
            vcoPhase -= std::floor (vcoPhase);
            const auto duty = fm ? 0.5 : std::clamp (0.5 + 0.45 * depth * lfoValue, 0.05, 0.95);
            carrier = vco (vcoPhase, duty, dt);
        }

        // --- diode ring
        const auto ring = diodeRing (modulator, carrier);

        // --- Timbre and output
        timbre.process (ring);
        const auto wet = std::clamp (timbre.node (nOut), -2.9, 2.9); // IC2A buffer
        const auto b = std::clamp (ctl.blend, 0.0, 1.0);
        return dry * (1.0 - b) + wet * b;
    }

private:
    static constexpr double is = 2.52e-9, nvt2 = 2.0 * 1.752 * 0.025852; // two 1N914 in series
    static constexpr double octaveLedMa = 2.2;

    /** VCO output in volts. The pulse width warps the cycle; edges are polyBLEP-smoothed. */
    double vco (double p, double duty, double dt) const noexcept
    {
        auto blep = [dt] (double t)
        {
            if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
            if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
            return 0.0;
        };
        const auto warped = p < duty ? 0.5 * p / duty : 0.5 + 0.5 * (p - duty) / (1.0 - duty);
        switch (ctl.shape)
        {
            case Shape::sine: return 3.0 * std::sin (2.0 * pi * warped);
            case Shape::triangle: return 1.5 * (warped < 0.5 ? 4.0 * warped - 1.0 : 3.0 - 4.0 * warped);
            case Shape::saw: return 3.0 * (2.0 * warped - 1.0 - blep (p));
            case Shape::square:
            default:
            {
                auto s = p < duty ? 1.0 : -1.0;
                s += blep (p);
                auto q = p - duty;
                q -= std::floor (q);
                s -= blep (q);
                return 3.0 * s;
            }
        }
    }

    /** Parker & Valimaki diode-ring model with low-drop (germanium/Schottky) diodes. */
    static double diodeRing (double m, double c) noexcept
    {
        auto g = [] (double v)
        {
            constexpr double vb = 0.2, vl = 0.4, h = 1.0;
            if (v <= vb) return 0.0;
            if (v <= vl) return h * (v - vb) * (v - vb) / (2.0 * (vl - vb));
            return h * (v - vl) + h * (vl - vb) * (vl - vb) / (2.0 * (vl - vb));
        };
        const auto half = 0.5 * m;
        return g (c + half) - g (c - half) - g (-c + half) + g (-c - half);
    }

    double fs = 48000.0;
    Controls ctl;
    ck::LinearNetwork<4> timbre;
    int nOut = 0, potA = 0, potB = 0;
    Ldr octaveLdr;
    Lfo lfo;
    double vc4 = 0, iInPrev = 0, u = 0, iPrev = 0, vcoPhase = 0;
};
} // namespace lt

class LovetoneRingStinger final : public Pedal
{
public:
    enum Knob { depth, rate, vcoFreq, drive, timbre, blend, shape, lfoType, lock, octave, volume };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto names = [] (std::vector<juce::String> n) { return [n] (float v) { return n[(size_t) rotaryIndex (v, (int) n.size())]; }; };
        auto onOff = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        PedalInfo info { "lovetoneringstinger", "Ring Stinger", "Lovetone",
                         juce::Colour (0xffe2569f), juce::Colour (0xff1b0f17),
                         {
                             { "LFO Depth", 0.3f, dial },
                             { "LFO Rate", 0.4f, [] (float v) { return juce::String (lt::RingStingerCircuit::lfoHz (v), 2) + " Hz"; } },
                             { "VCO Freq", 0.55f, [] (float v) { return juce::String (lt::RingStingerCircuit::vcoHz (v), 1) + " Hz"; } },
                             { "Drive", 0.2f, dial },
                             { "Timbre", 0.5f, dial },
                             { "Blend", 1.0f, dial },
                             { "VCO Shape", 0.0f, names (shapeNames()) },
                             { "LFO Type", rotaryValue (2, 4), names (lfoNames()) },
                             { "LFO Lock", 0.0f, onOff },
                             { "Octave", 0.0f, onOff },
                             // Not on the original (it has no volume control): the 25kA output pot
                             // from the Neurotron build notes. Full = the original pedal's level.
                             { "Volume", 0.8f, [] (float v) { return v <= 0.0f ? juce::String ("-inf dB")
                                                                               : juce::String (juce::Decibels::gainToDecibels ((float) lt::audioTaper (v)), 1) + " dB"; } },
                         } };
        info.knobs[shape].rotaryNames = shapeNames();
        info.knobs[lfoType].rotaryNames = lfoNames();
        for (auto k : { lock, octave })
        {
            info.knobs[(size_t) k].isSwitch = true;
            info.knobs[(size_t) k].isFootswitch = true;
        }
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
        for (auto* s : { &depthSm, &rateSm, &vcoSm, &driveSm, &timbreSm, &blendSm })
            s->reset (sampleRate * 4.0, 0.03);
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
        const std::array<std::pair<juce::SmoothedValue<float>*, int>, 6> pots {
            { { &depthSm, depth }, { &rateSm, rate }, { &vcoSm, vcoFreq }, { &driveSm, drive }, { &timbreSm, timbre }, { &blendSm, blend } }
        };
        for (auto& [sm, k] : pots)
        {
            sm->setTargetValue (knobs[(size_t) k]);
            if (first)
                sm->setCurrentAndTargetValue (knobs[(size_t) k]);
        }
        volumeSm.setTargetValue ((float) lt::audioTaper (knobs[volume]));
        if (first)
            volumeSm.setCurrentAndTargetValue (volumeSm.getTargetValue());
        first = false;

        lt::RingStingerCircuit::Controls c;
        c.shape = (lt::RingStingerCircuit::Shape) rotaryIndex (knobs[shape], 4);
        c.lfoType = (lt::RingStingerCircuit::LfoType) rotaryIndex (knobs[lfoType], 4);
        c.lock = knobs[lock] >= 0.5f;
        c.octave = knobs[octave] >= 0.5f;

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);
        const auto working = (size_t) sides.begin (sub, [this] { circuits[1] = circuits[0]; });
        auto up = oversampling->processSamplesUp (sub);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            c.depth = depthSm.getNextValue();
            c.rate = rateSm.getNextValue();
            c.vcoFreq = vcoSm.getNextValue();
            c.drive = driveSm.getNextValue();
            c.timbre = timbreSm.getNextValue();
            c.blend = blendSm.getNextValue();
            for (size_t ch = 0; ch < working; ++ch)
            {
                if (i % 8 == 0)
                    circuits[ch].setControls (c);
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
    static std::vector<juce::String> shapeNames() { return { "Sine", "Tri", "Saw", "Square" }; }
    static std::vector<juce::String> lfoNames() { return { "Tri PW", "Sq PW", "Tri FM", "Sq FM" }; }

    int numCh = 2;
    bool first = true;
    std::unique_ptr<Oversampler> oversampling;
    SharedSides sides;
    std::array<lt::RingStingerCircuit, 2> circuits;
    juce::SmoothedValue<float> depthSm, rateSm, vcoSm, driveSm, timbreSm, blendSm, volumeSm;
};
} // namespace pe
