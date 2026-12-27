#pragma once

// The plugin's own noise gate (not a copy of a real pedal).
//
// Set to GUITAR it listens to the signal as it comes into the board (after Pre-Gain) while it gates the
// sound where it stands. Behind a fuzz that matters: the fuzz squashes notes and noise to nearly the same
// level, but the clean guitar still tells them apart. Set to HERE it listens to its own input.
//
// It isn't an on/off gate but a steep downward expander: below the threshold the volume falls 10 dB for
// every dB the guitar drops, so noise 6 dB under it is already gone, and no faster than Decay allows, so a
// dying note fades away instead of being chopped. Opening takes about half a millisecond.

#include "Pedal.h"

#include <cmath>

namespace pe
{
class NoiseGate final : public Pedal
{
public:
    enum Knob { threshold, decay, depth, listen };

    static PedalInfo makeInfo()
    {
        PedalInfo info { "noisegate", "Noise Gate", "Utility", juce::Colour (0xff2f4550), juce::Colour (0xfff2efe6),
                         {
                             { "Threshold", 0.4f, [] (float v) { return juce::String (thresholdDb (v), 1) + " dB"; } },
                             { "Decay", 0.5f, [] (float v) { return juce::String (juce::roundToInt (1000.0f * decaySeconds (v))) + " ms"; } },
                             { "Depth", 1.0f, [] (float v) { return v >= silentFrom ? juce::String ("Silent") : juce::String (depthDb (v), 1) + " dB"; } },
                             { "Listen", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Guitar" : "Here"); } },
                         } };
        info.knobs[listen].isSwitch = true;
        info.knobs[listen].positionNames = { "HERE", "", "GUITAR" };
        return withHelp (std::move (info),
                         { "how loud the guitar must be to open the gate. Raise it until the hiss and hum between notes go away.",
                           "how quickly the gate may close. Slower lets notes ring; faster is tighter for stops.",
                           "how far the sound is turned down when the gate is closed.",
                           "GUITAR opens the gate by the clean signal coming into the board, which works best behind fuzz and distortion. HERE uses the sound arriving at this pedal." });
    }

    void prepare (double newSampleRate, int, int) override
    {
        sampleRate = newSampleRate;
        reset();
    }

    void reset() override
    {
        level = 0.0;
        dcIn = dcOut = {};
        gainDb = 0.0;
        gain = 1.0;
        count = 0;
        key = nullptr;
        open.store (1.0f, std::memory_order_relaxed);
    }

    bool wantsKey() const override { return true; }
    void setKey (const float* const* channels, int numChannels, int numSamples) override
    {
        key = channels;
        keyChannels = numChannels;
        keySamples = numSamples;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        const auto n = (int) block.getNumSamples();
        const auto channels = juce::jmin (2, (int) block.getNumChannels());
        const bool guitar = k[listen] >= 0.5f && key != nullptr && keyChannels > 0 && keySamples >= n;
        const auto heard = guitar ? juce::jmin (2, keyChannels) : channels;

        const auto thresholdNow = (double) thresholdDb (k[threshold]);
        const auto floorDb = k[depth] >= silentFrom ? -120.0 : (double) depthDb (k[depth]);
        const auto fall = 60.0 / decaySeconds (k[decay]) * interval / sampleRate; // dB per step: Decay is the time for 60 dB
        const auto rise = 1.0 - std::exp (-interval / (0.0004 * sampleRate));
        const auto release = std::exp (-1.0 / (0.05 * sampleRate)); // holds through the gaps in a low string's waveform
        const auto dcPole = std::exp (-juce::MathConstants<double>::twoPi * 20.0 / sampleRate);

        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < heard; ++ch)
            {
                const auto x = (double) (guitar ? key[ch][i] : block.getSample (ch, i));
                auto& in = dcIn[(size_t) ch];
                auto& out = dcOut[(size_t) ch];
                out = x - in + dcPole * out;
                in = x;
                level = juce::jmax (level, std::abs (out));
            }
            level *= release;

            if (--count < 0)
            {
                count = interval - 1;
                const auto below = thresholdNow - 20.0 * std::log10 (level + 1e-9);
                const auto target = below > 0.0 ? juce::jmax (floorDb, -slope * below) : 0.0;
                if (target > gainDb)
                    gainDb += rise * (target - gainDb);
                else
                    gainDb = juce::jmax (target, gainDb - fall);
                const auto next = gainDb <= -119.0 ? 0.0 : std::pow (10.0, gainDb / 20.0);
                gainStep = (next - gain) / interval;
            }
            gain += gainStep;
            for (int ch = 0; ch < channels; ++ch)
                block.setSample (ch, i, (float) (block.getSample (ch, i) * gain));
        }
        key = nullptr; // only good for one block
        open.store ((float) juce::jlimit (0.0, 1.0, 1.0 + gainDb / 24.0), std::memory_order_relaxed);
    }

    /** Light 0: lit while the gate is open, dimming as it closes. */
    float light (int index) const override { return index == 0 ? open.load (std::memory_order_relaxed) : 0.0f; }

    static float thresholdDb (float v) { return -80.0f + 60.0f * v; }                // -80 .. -20 dB
    static float decaySeconds (float v) { return 0.02f * std::pow (50.0f, v); }      // 20 ms .. 1 s
    static float depthDb (float v) { return -80.0f * v; }

private:
    static constexpr float silentFrom = 0.995f; // Depth all the way up shuts it completely
    static constexpr double slope = 10.0;       // dB down per dB below the threshold
    static constexpr int interval = 8;          // samples between gain decisions

    double sampleRate = 44100.0, level = 0.0, gainDb = 0.0, gain = 1.0, gainStep = 0.0;
    std::array<double, 2> dcIn {}, dcOut {};
    int count = 0, keyChannels = 0, keySamples = 0;
    const float* const* key = nullptr;
    std::atomic<float> open { 1.0f };
};
} // namespace pe
