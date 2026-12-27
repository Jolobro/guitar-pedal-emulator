#pragma once

#include "CircuitKit.h"
#include "LovetoneParts.h"
#include "NonlinearCircuit.h"
#include "Pedal.h"
#include "SharedSides.h"

namespace pe
{
namespace lt
{
/** Lovetone Big Cheese, from the Aion FX "Monolith" trace (checked against an original):
    op-amp input buffer, a silicon Fuzz-Face-style pair (BC549C) with Curds as the 1kB
    emitter pot, C7 47n / R9 47k into a 1N914 + transistor-junction clipper, a Big Muff
    tone stack whose high-pass cap the Mode rotary changes, op-amp buffer and Whey (volume).
    "Cheese" adds a 1k5 path from the Curds wiper to ground, which shifts the bias into
    gated, sputtery territory. The transistor pair and clipper are solved at component level. */
class BigCheeseCircuit
{
public:
    enum class Mode { off, scoop, flat, cheese };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        buildFuzz();
        buildTone();
        setControls (0.5, 0.5, Mode::scoop, true);
        reset();
    }

    void reset()
    {
        fuzz.solveDcOperatingPoint();
        tone.reset();
        bypassHp.reset();
    }

    void setControls (double curds, double hogBee, Mode newMode, bool force = false)
    {
        const auto f = std::clamp (curds, 0.0, 1.0);
        fuzz.setValue (potTop, 1.0 + 1000.0 * (1.0 - f)); // Q2 emitter to wiper
        fuzz.setValue (potBottom, 1.0 + 1000.0 * f);      // wiper to ground
        const auto t = std::clamp (hogBee, 0.0, 1.0);
        tone.setValue (potLow, std::max (50.0, 100e3 * t));
        tone.setValue (potHigh, std::max (50.0, 100e3 * (1.0 - t)));
        if (newMode != mode || force)
        {
            mode = newMode;
            fuzz.setValue (cheeseLeg, mode == Mode::cheese ? 500.0 + 1000.0 : 1e12); // trim at half + R8 1k
            tone.setValue (hpCap, mode == Mode::flat ? 2.2e-9 + 6.8e-9 : 2.2e-9);  // C8 (+ C9)
        }
    }

    double process (double in) noexcept
    {
        fuzz.process (in);
        const auto m = fuzz.voltage (nM);
        double out;
        if (mode == Mode::off)
            out = 0.5 * bypassHp.process (m); // R19 / R20 halve the level to match the tone modes
        else
        {
            tone.process (m);
            out = tone.node (nToneOut);
        }
        return ck::softClip (out, -2.85, 2.85, 0.15); // IC1B buffer
    }

    int lastIterations() const noexcept { return fuzz.lastIterations(); }
    const ck::NonlinearCircuit<10>& fuzzCircuit() const noexcept { return fuzz; }

private:
    void buildFuzz()
    {
        using NC = ck::NonlinearCircuit<10>;
        fuzz = {};
        const auto va = fuzz.addRail (8.7);
        const auto in = fuzz.addNode(), b1 = fuzz.addNode(), c1 = fuzz.addNode(), e1 = fuzz.addNode();
        const auto nm = fuzz.addNode(), c2 = fuzz.addNode(), e2 = fuzz.addNode(), w = fuzz.addNode();
        const auto x = fuzz.addNode(), m = fuzz.addNode();
        nM = m;
        fuzz.setInput (in, 100.0);              // IC1A buffer output
        fuzz.addCapacitor (in, b1, 47e-9);      // C3
        fuzz.addResistor (b1, e2, 100e3);       // R7 (DC feedback)
        fuzz.addResistor (va, c1, 100e3);       // R3
        fuzz.addCapacitor (c1, c2, 47e-12);     // C4
        fuzz.addResistor (e1, NC::ground, 470.0); // R4
        fuzz.addResistor (e1, nm, 470e3);       // R5
        fuzz.addCapacitor (nm, c2, 47e-9);      // C5
        fuzz.addResistor (va, c2, 10e3);        // R6
        potTop = fuzz.addResistor (e2, w, 500.0);
        potBottom = fuzz.addResistor (w, NC::ground, 500.0);
        fuzz.addCapacitor (w, NC::ground, 4.7e-6); // C6
        cheeseLeg = fuzz.addResistor (w, NC::ground, 1e12);
        fuzz.addCapacitor (c2, x, 47e-9);       // C7
        fuzz.addResistor (x, m, 47e3);          // R9
        fuzz.addDiode (m, NC::ground, 2.52e-9, 1.752); // D2 1N914
        fuzz.addDiode (NC::ground, m, 1.0e-14, 1.0);   // Q3 used as a diode
        fuzz.addResistor (m, NC::ground, 60e3);        // tone stack load (approx.)
        // BC549C
        fuzz.addNpn (b1, c1, e1, 7.0e-15, 520.0, 10.0);
        fuzz.addNpn (c1, c2, e2, 7.0e-15, 520.0, 10.0);
        fuzz.prepare (fs);
    }

    void buildTone()
    {
        tone = {};
        const auto s = tone.addNode(), h = tone.addNode(), l = tone.addNode();
        const auto w = tone.addNode(), o = tone.addNode();
        nToneOut = o;
        tone.setInput (s, 10.0);
        hpCap = tone.addCapacitor (s, h, 2.2e-9); // C8 (+ C9 6n8 in "flat")
        tone.addResistor (h, 0, 47e3);            // R11
        tone.addResistor (s, l, 47e3);            // R10
        tone.addCapacitor (l, 0, 10e-9);          // C10
        potLow = tone.addResistor (l, w, 50e3);   // Tone 100kB: lug 1 (bass) to wiper
        potHigh = tone.addResistor (w, h, 50e3);  // wiper to lug 3 (treble)
        tone.addCapacitor (w, o, 47e-9);          // C11
        tone.addResistor (o, 0, 330e3);           // R12
        tone.prepare (fs);
        bypassHp.setup (330e3 + 23.5e3, 47e-9, fs);
    }

    double fs = 48000.0;
    Mode mode = Mode::scoop;
    ck::NonlinearCircuit<10> fuzz;
    ck::LinearNetwork<5> tone;
    ck::HighPass bypassHp;
    int nM = 0, nToneOut = 0, potTop = 0, potBottom = 0, cheeseLeg = 0, hpCap = 0, potLow = 0, potHigh = 0;
};
} // namespace lt

class LovetoneBigCheese final : public Pedal
{
public:
    enum Knob { curds, hogBee, whey, mode };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        PedalInfo info { "lovetonebigcheese", "Big Cheese", "Lovetone",
                         juce::Colour (0xffec7a2e), juce::Colour (0xff2a1608),
                         {
                             { "Curds", 0.6f, dial },
                             { "Hog/Bee", 0.5f, dial },
                             { "Whey", 0.85f, dial },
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
        curdsSm.reset (sampleRate * 4.0, 0.03);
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
        curdsSm.setTargetValue (knobs[curds]);
        toneSm.setTargetValue (knobs[hogBee]);
        volumeSm.setTargetValue ((float) lt::audioTaper (knobs[whey]));
        const auto m = (lt::BigCheeseCircuit::Mode) rotaryIndex (knobs[mode], 4);
        if (first)
        {
            curdsSm.setCurrentAndTargetValue (curdsSm.getTargetValue());
            toneSm.setCurrentAndTargetValue (toneSm.getTargetValue());
            volumeSm.setCurrentAndTargetValue (volumeSm.getTargetValue());
            for (auto& c : circuits)
            {
                c.setControls (knobs[curds], knobs[hogBee], m, true);
                c.reset(); // settle the bias for these settings
            }
            first = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);
        const auto working = (size_t) sides.begin (sub, [this] { circuits[1] = circuits[0]; });
        auto up = oversampling->processSamplesUp (sub);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const auto f = (double) curdsSm.getNextValue();
            const auto t = (double) toneSm.getNextValue();
            for (size_t ch = 0; ch < working; ++ch)
            {
                if (i % 16 == 0)
                    circuits[ch].setControls (f, t, m);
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
    static std::vector<juce::String> modeNames() { return { "Off", "Scoop", "Flat", "Cheese" }; }

    int numCh = 2;
    bool first = true;
    std::unique_ptr<Oversampler> oversampling;
    SharedSides sides;
    std::array<lt::BigCheeseCircuit, 2> circuits;
    juce::SmoothedValue<float> curdsSm, toneSm, volumeSm;
};
} // namespace pe
