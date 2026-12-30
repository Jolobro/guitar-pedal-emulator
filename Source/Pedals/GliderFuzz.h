#pragma once

#include "Pedal.h"
#include "Ramp.h"

#include <atomic>
#include <cmath>
#include <utility>

namespace pe
{
/** Glider Fuzz: Jonah Audio's own design, not a model of any real pedal. It started out on a listening page for Glider, the
    vibrato arm plug-in, so that people could hear Glider with a fuzz behind it:

        guitar -> high-pass 100 Hz -> x 30 -> tanh -> low-pass 5 kHz -> x 6 -> tanh -> low-pass 3.5 kHz -> x 0.11

    The knobs are the 30 (Fuzz), the 3.5 kHz (Tone) and the 0.11 (Level). With all three at noon it is that page's sound, and
    the tests hold it to the formula. Two details matter for that: each tanh runs at four times the sample rate by itself, with
    the filters at the normal rate, and Web Audio takes a filter's Q in decibels, so its default of 1 is really 1.122. */
class GliderFuzz final : public Pedal
{
public:
    enum Knob { fuzz, tone, level };

    static PedalInfo makeInfo()
    {
        return withHelp ({ "gliderfuzz", "Glider Fuzz", "Jonah Audio",
                           juce::Colour (0xff120a12), juce::Colour (0xfff7b9cf),
                           {
                               { "Fuzz",  0.5f, [] (float v) { const auto x = fuzzTimes (v); return juce::String (x, x < 9.95f ? 1 : 0) + "x"; } },
                               { "Tone",  0.5f, [] (float v) { const auto hz = toneHz (v); return hz < 999.5f ? juce::String (juce::roundToInt (hz)) + " Hz" : juce::String (hz * 0.001f, 1) + " kHz"; } },
                               { "Level", 0.5f, [] (float v)
                                 {
                                     const auto db = juce::Decibels::gainToDecibels (levelTimes (v));
                                     return v <= 0.0f ? juce::String ("Off") : (db >= 0.05f ? "+" : "") + juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) + " dB";
                                 } },
                           } },
                         {
                             "how many times louder the guitar goes into the fuzz. Left is a soft crunch, right sustains and sustains.",
                             "how much treble the fuzz keeps: dark to the left, bright to the right.",
                             "how loud the fuzz comes out. Noon is about as loud as the clean guitar.",
                         });
    }

    void prepare (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        sampleRate = newSampleRate;
        numCh = juce::jlimit (1, (int) sides.size(), numChannels);
        // four times 44.1 or 48 kHz; a faster project is part of the way there already
        const auto stages = juce::jlimit (0, 2, 2 - juce::roundToInt (std::log2 (sampleRate / 48000.0)));
        for (auto* clipper : { &first, &second })
        {
            *clipper = std::make_unique<Oversampler> ((size_t) numCh, (size_t) stages);
            (*clipper)->initProcessing ((size_t) maxBlockSize);
        }
        bass.set (100.0, sampleRate);
        middle.set (5000.0, sampleRate);
        attack = 1.0f - std::exp (-1.0f / (0.004f * (float) sampleRate));
        release = 1.0f - std::exp (-1.0f / (0.12f * (float) sampleRate));
        moving = false;
        fuzzGain.reset (sampleRate, 0.02);
        toneCorner.reset (sampleRate, 0.02);
        levelGain.reset (sampleRate, 0.02);
        reset();
    }

    void reset() override
    {
        for (auto* clipper : { first.get(), second.get() })
            if (clipper != nullptr)
                clipper->reset();
        sides = {};
        sound = 0.0f;
        glow.store (0.0f, std::memory_order_relaxed);
        fresh = true;
    }

    int latencySamples() const override
    {
        return first != nullptr ? juce::roundToInt (first->getLatencyInSamples() + second->getLatencyInSamples()) : 0;
    }

    void setInLoop (bool inLoop) override
    {
        for (auto* clipper : { first.get(), second.get() })
            if (clipper != nullptr)
                clipper->setQuick (inLoop);
    }

    void setMoving (std::uint64_t knobs) override
    {
        if (const bool now = knobs != 0; std::exchange (moving, now) != now)
        {
            const auto seconds = moving ? 0.003 : 0.02;
            setRampLength (fuzzGain, sampleRate, seconds);
            setRampLength (toneCorner, sampleRate, seconds);
            setRampLength (levelGain, sampleRate, seconds);
        }
    }

    /** Light 0 is for the wave on the panel: how strongly the fuzz is sounding, 0..1, whatever Level does to it afterwards. */
    float light (int index) const override { return index == 0 ? glow.load (std::memory_order_relaxed) : 0.0f; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (first == nullptr)
            return;
        fuzzGain.setTargetValue (fuzzTimes (knobs[fuzz]));
        toneCorner.setTargetValue (toneHz (knobs[tone]));
        levelGain.setTargetValue (0.11f * levelTimes (knobs[level]));
        if (std::exchange (fresh, false)) // starts where the knobs are, not on its way there
        {
            fuzzGain.setCurrentAndTargetValue (fuzzGain.getTargetValue());
            toneCorner.setCurrentAndTargetValue (toneCorner.getTargetValue());
            levelGain.setCurrentAndTargetValue (levelGain.getTargetValue());
            treble.set (toneCorner.getCurrentValue(), sampleRate);
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels()), samples = block.getNumSamples();
        auto sub = block.getSubsetChannelBlock (0, channels);

        for (size_t i = 0; i < samples; ++i)
        {
            const auto times = (double) fuzzGain.getNextValue();
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& x = sub.getChannelPointer (ch)[i];
                x = (float) (times * bass.run (x, sides[ch].bass).high);
            }
        }
        clip (*first, sub);

        for (size_t ch = 0; ch < channels; ++ch)
            for (size_t i = 0; i < samples; ++i)
            {
                auto& x = sub.getChannelPointer (ch)[i];
                x = (float) (6.0 * middle.run (x, sides[ch].middle).low);
            }
        clip (*second, sub);

        for (size_t i = 0; i < samples; ++i)
        {
            if (toneCorner.isSmoothing())
                treble.set (toneCorner.getNextValue(), sampleRate);
            const auto out = (double) levelGain.getNextValue();
            auto loudest = 0.0f;
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& x = sub.getChannelPointer (ch)[i];
                loudest = juce::jmax (loudest, std::abs (x));
                x = (float) (out * treble.run (x, sides[ch].treble).low);
            }
            sound += (loudest > sound ? attack : release) * (loudest - sound);
        }
        glow.store (juce::jmin (1.0f, sound), std::memory_order_relaxed);
    }

private:
    /** A knob that gives `low` fully left, `noon` at noon and `high` fully right, in even steps to the ear in between. */
    static float taper (float v, float low, float noon, float high)
    {
        const auto t = 2.0f * v - 1.0f;
        return noon * std::pow (high / low, 0.5f * t) * std::pow (std::sqrt (high * low) / noon, t * t);
    }
    static float fuzzTimes (float v) { return taper (v, 1.0f, 30.0f, 300.0f); }
    static float toneHz (float v) { return taper (v, 800.0f, 3500.0f, 12000.0f); }
    static float levelTimes (float v) { return 4.0f * v * v; } // silent, 1 at noon, +12 dB

    /** A two-pole filter, a decibel up at its corner. It does exactly what Web Audio's does, in a form whose corner can move
        without a click. */
    struct TwoPole
    {
        struct State { double band = 0.0, low = 0.0; };
        struct Outputs { double low, high; };

        void set (double hz, double rate) noexcept
        {
            g = std::tan (juce::MathConstants<double>::pi * juce::jmin (hz, 0.45 * rate) / rate);
            h = 1.0 / (1.0 + g * (g + damping));
        }

        Outputs run (double x, State& s) const noexcept
        {
            const auto high = h * (x - (g + damping) * s.band - s.low);
            const auto band = g * high + s.band;
            const auto low = g * band + s.low;
            s.band = g * high + band;
            s.low = g * band + low;
            return { low, high };
        }

        static constexpr double damping = 0.89125093813374556; // 1 / 10^(1/20)
        double g = 0.0, h = 1.0;
    };

    static void clip (Oversampler& oversampler, juce::dsp::AudioBlock<float>& block) noexcept
    {
        auto fine = oversampler.processSamplesUp (block);
        for (size_t ch = 0; ch < fine.getNumChannels(); ++ch)
        {
            auto* x = fine.getChannelPointer (ch);
            for (size_t i = 0; i < fine.getNumSamples(); ++i)
                x[i] = std::tanh (x[i]);
        }
        oversampler.processSamplesDown (block);
    }

    struct Side { TwoPole::State bass, middle, treble; };

    double sampleRate = 44100.0;
    int numCh = 2;
    bool fresh = true, moving = false;
    std::unique_ptr<Oversampler> first, second;
    TwoPole bass, middle, treble;
    std::array<Side, 2> sides {};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> fuzzGain { 30.0f }, toneCorner { 3500.0f };
    juce::SmoothedValue<float> levelGain { 0.11f };

    float sound = 0.0f, attack = 1.0f, release = 1.0f;
    std::atomic<float> glow { 0.0f };
};
} // namespace pe
