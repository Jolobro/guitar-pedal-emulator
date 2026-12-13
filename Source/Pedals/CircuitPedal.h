#pragma once

#include "Pedal.h"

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

    /** Oversampling stages (each doubles the rate): 0 = none, 2 = 4x (the default). Takes effect at prepare(). */
    void setOversamplingStages (int stages) noexcept { osStages = juce::jlimit (0, 3, stages); }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numCh, (size_t) osStages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampling->initProcessing ((size_t) maxBlockSize);
        osRate = sampleRate * (double) (1 << osStages);
        smoothing = 1.0 - std::exp (-(double) Model::controlInterval / (0.03 * osRate));
        for (auto& m : models)
            m.prepare (osRate);
        first = true;
    }

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& m : models)
            m.reset();
        first = true;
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
            counter = 0;
            first = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);

        // A guitar track usually feeds the same signal to both sides: then one circuit
        // does the work and the other side copies it (the circuits are kept in step).
        bool same = channels == 2;
        for (size_t i = 0; same && i < sub.getNumSamples(); ++i)
            same = juce::exactlyEqual (sub.getSample (0, (int) i), sub.getSample (1, (int) i));
        if (same && ! wasSame)
            wasSame = true;
        else if (! same && wasSame)
        {
            models[1] = models[0]; // same structure, so this copies without allocating
            wasSame = false;
        }
        const auto modelled = same ? (size_t) 1 : channels;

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
                        current[k] += (float) smoothing * (target - current[k]);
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
        if (same)
            up.getSingleChannelBlock (1).copyFrom (up.getSingleChannelBlock (0));
        oversampling->processSamplesDown (sub);
    }

    /** For tests: the circuit model of one channel. */
    const Model& model (size_t channel) const noexcept { return models[channel]; }

private:
    int numCh = 2, counter = 0, osStages = 2;
    bool first = true, wasSame = false;
    double osRate = 192000.0, smoothing = 0.1;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::array<Model, 2> models;
    KnobValues current {};
    std::array<bool, kKnobsPerPedal> stepped {};
};
} // namespace pe
