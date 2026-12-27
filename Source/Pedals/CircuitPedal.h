#pragma once

#include "Pedal.h"
#include "SharedSides.h"

#include <atomic>
#include <cmath>

namespace pe
{
/** Runs a circuit model (one per channel) at 4x the host rate (a pedal can choose otherwise
    with setOversamplingStages), with smoothed knobs.

    The Model type provides:
        void prepare (double sampleRate);    // oversampled rate
        void reset();
        void setControls (const KnobValues& k); // called at the control rate when knobs move
        double process (double volts);          // one oversampled sample
        static constexpr int controlInterval;   // oversampled samples between setControls calls
    and, if it wants them:
        void setTempo (double bpm);             // before every block
        double light (int index) const;         // panel lights (0..numLights-1), read after every block
*/
template <typename Model>
class CircuitPedal : public Pedal
{
public:
    explicit CircuitPedal (const PedalInfo& info)
    {
        for (size_t i = 0; i < info.knobs.size() && i < (size_t) kKnobsPerPedal; ++i)
        {
            const auto& k = info.knobs[i];
            stepped[i] = k.isSwitch || k.isFootswitch || ! k.rotaryNames.empty();
        }
    }

    /** Oversampling stages (each doubles the rate) at 44.1 or 48 kHz: 0 = none, 2 = 4x (the default).
        Faster projects need fewer. Takes effect at prepare(). */
    void setOversamplingStages (int stages) noexcept { osStages = juce::jlimit (0, 3, stages); }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        // The stages are meant for 44.1 or 48 kHz. An 88.2 or 96 kHz project is already one of them up:
        // the circuit then runs at the same rate as ever instead of twice as fast for nothing.
        const auto stages = juce::jmax (0, osStages - juce::jmax (0, juce::roundToInt (std::log2 (sampleRate / 48000.0))));
        oversampling = std::make_unique<Oversampler> (
            (size_t) numCh, (size_t) stages);
        oversampling->initProcessing ((size_t) maxBlockSize);
        osRate = sampleRate * (double) (1 << stages);
        smoothing = 1.0 - std::exp (-(double) Model::controlInterval / (0.03 * osRate));
        closely = 1.0 - std::exp (-(double) Model::controlInterval / (0.003 * osRate));
        for (auto& m : models)
            m.prepare (osRate);
        sides.prepare (sampleRate);
        first = true;
    }

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& m : models)
            m.reset();
        sides.reset();
        first = true;
    }

    void setTempo (double bpm) override
    {
        if constexpr (requires (Model m) { m.setTempo (bpm); })
            for (auto& m : models)
                m.setTempo (bpm);
        else
            juce::ignoreUnused (bpm);
    }

    int latencySamples() const override { return latencyOf (oversampling); }
    void setInLoop (bool inLoop) override { if (oversampling != nullptr) oversampling->setQuick (inLoop); }
    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    static constexpr int numLights = 4;
    float light (int index) const override
    {
        return juce::isPositiveAndBelow (index, numLights) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (oversampling == nullptr)
            return;
        if (first)
        {
            current = knobs;
            for (auto& m : models)
            {
                m.setControls (current);
                m.reset();
            }
            sides.reset();
            counter = 0;
            first = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);

        const auto modelled = (size_t) sides.begin (sub, [this] { models[1] = models[0]; }); // (same structure: nothing to allocate)

        auto up = oversampling->processSamplesUp (sub);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            if (counter-- <= 0)
            {
                counter = Model::controlInterval - 1;
                bool moved = false;
                for (size_t k = 0; k < (size_t) kKnobsPerPedal; ++k)
                {
                    const auto target = knobs[k];
                    if (stepped[k])
                    {
                        moved |= ! juce::exactlyEqual (current[k], target);
                        current[k] = target;
                    }
                    else if (std::abs (target - current[k]) > 1e-5f)
                    {
                        current[k] += (float) ((moving >> k & 1u) != 0 ? closely : smoothing) * (target - current[k]);
                        if (std::abs (target - current[k]) < 1e-4f)
                            current[k] = target;
                        moved = true;
                    }
                }
                if (moved || Model::alwaysUpdate)
                    for (size_t ch = 0; ch < modelled; ++ch)
                        models[ch].setControls (current);
            }
            for (size_t ch = 0; ch < modelled; ++ch)
            {
                auto* x = up.getChannelPointer (ch);
                x[i] = (float) models[ch].process ((double) x[i]);
            }
        }
        sides.share (up);
        oversampling->processSamplesDown (sub);
        sides.end (sub);
        if constexpr (requires (const Model m) { m.light (0); })
            for (int i = 0; i < numLights; ++i)
                lights[(size_t) i].store ((float) models[0].light (i), std::memory_order_relaxed);
    }

    /** For tests: the circuit model of one side (the right one only works while the sides differ). */
    const Model& model (size_t channel) const noexcept { return models[channel]; }

private:
    int numCh = 2, counter = 0, osStages = 2;
    bool first = true;
    double osRate = 192000.0, smoothing = 0.1, closely = 0.5; // how fast the knobs follow, and those an LFO moves
    std::uint64_t moving = 0;
    std::unique_ptr<Oversampler> oversampling;
    std::array<Model, 2> models; // left and right
    SharedSides sides;
    KnobValues current {};
    std::array<bool, kKnobsPerPedal> stepped {};
    std::array<std::atomic<float>, numLights> lights {};
};
} // namespace pe
