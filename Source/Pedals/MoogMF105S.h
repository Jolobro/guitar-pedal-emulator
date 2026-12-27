#pragma once

// Moogerfooger MF-105S MuRF (Multiple Resonance Filter Array).
//
//   in - DRIVE -+-------------------------------------------------- MIX - OUTPUT - out
//               +- 8 fixed resonant filters - 8 sliders - 8 envelopes -^
//                                        step sequencer (PATTERN, RATE, SYNC, RESET) -> envelopes
//
// From the manuals (mostly the MF-105M's): the filter frequencies of both voicings, the lowest one a
// low-pass in BASS; peaks of +6 dB that don't overlap; all 24 patterns (MoogMurfPatterns.h); ENVELOPE
// morphing from a click (0) through a sharp attack (2), a tremolo-like triangle (5) and long
// crossfades (6) to backwards (8) and reversed clicks (10), its times following RATE; an envelope
// fired again starts from where it is; the sine LFO, 0.08-20 Hz, that shifts all the filters a little,
// "its rate determined by the pattern"; SYNC's divisions; RESET back to step 1.
// Guesses: RATE from 0.5 to 30 steps per second, each filter's Q (two sections of 4.5), the LFO's depth
// (0.2 octave either way) and speed (one cycle per pass of the pattern), the envelope times in steps.
// OUTPUT starts at +10 dB: with one filter sounding at a time the effect is quiet, as on the real one.
// It runs in mono like the pedal's LEFT/MONO output: all eight filters on both sides.

#include "MoogMurfPatterns.h"
#include "MoogerParts.h"

#include <tuple>

namespace pe
{
namespace moog105
{
class Model
{
public:
    static constexpr int controlInterval = 16;
    static constexpr bool alwaysUpdate = false;
    enum Knob { drive, mix, output, lfo, freq, envelope, pattern, rate, slider1, reset_ = slider1 + 8, sync };

    static constexpr std::array<double, 8> bassHz { 110, 160, 240, 350, 525, 775, 1200, 1800 }, midsHz { 200, 300, 450, 675, 1000, 1500, 2200, 3400 };
    static double stepsPerSecond (double v) noexcept { return mf::expRange (v, 0.5, 30.0); }

    /** Attack and decay, in steps, for ENVELOPE 0..1. */
    static std::pair<double, double> envelopeSteps (double v) noexcept
    {
        struct Knot { double at, up, down; };
        static constexpr Knot knots[] { { 0, 0.006, 0.2 }, { 2, 0.02, 1.0 }, { 3.5, 0.35, 1.5 }, { 5, 0.55, 0.55 }, { 6, 1.3, 1.2 },
                                        { 7, 1.2, 0.5 }, { 8, 0.9, 0.12 }, { 10, 0.2, 0.006 } };
        const auto x = std::clamp (v * 10.0, 0.0, 10.0);
        size_t i = 0;
        while (i + 2 < std::size (knots) && x > knots[i + 1].at)
            ++i;
        const auto t = (x - knots[i].at) / (knots[i + 1].at - knots[i].at);
        return { knots[i].up * std::pow (knots[i + 1].up / knots[i].up, t), knots[i].down * std::pow (knots[i + 1].down / knots[i].down, t) };
    }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        glide = mf::onePole (0.004, fs);
        reset();
    }
    void reset()
    {
        input.reset();
        bands = {};
        lfoPhase = 0.0;
        mids = midsTarget;
        retune = 0;
        restart();
    }
    void setTempo (double newBpm) noexcept { bpm = newBpm; updateRate(); }
    void setControls (const KnobValues& k)
    {
        gain = mf::levelGain (k[drive]);
        out = mf::levelGain (k[output]);
        wet = k[mix];
        for (int i = 0; i < 8; ++i)
            bands[(size_t) i].slider = std::pow ((double) k[(size_t) (slider1 + i)], 1.5);
        std::tie (attackSteps, decaySteps) = envelopeSteps (k[envelope]);
        lfoOn = k[lfo] >= 0.5f;
        midsTarget = k[freq] >= 0.5f ? 1.0 : 0.0;
        current = &patterns[(size_t) (rotaryIndex (k[pattern], 12) + (midsTarget > 0.5 ? 12 : 0))];
        rateKnob = k[rate];
        synced = k[sync] >= 0.5f;
        if (const bool pressed = k[reset_] >= 0.5f; pressed != resetDown)
        {
            resetDown = pressed;
            if (pressed)
                restart();
        }
        updateRate();
    }
    double process (double x) noexcept
    {
        const auto in = input.process (x, gain);

        // the sequencer
        toNextStep -= stepRate / fs;
        if (toNextStep <= 0.0)
        {
            toNextStep += 1.0;
            for (int i = 0; i < 8; ++i)
                if (current->fires (i, step))
                    bands[(size_t) i].rising = true;
            ++step;
        }
        // the LFO and the filters' tuning
        if (--retune <= 0)
        {
            retune = 32;
            lfoPhase += 32.0 * lfoRate / fs;
            lfoPhase -= std::floor (lfoPhase);
            mids += (1.0 - std::pow (1.0 - glide, 32.0)) * (midsTarget - mids);
            shift += 0.05 * ((lfoOn ? 1.0 : 0.0) - shift);
            const auto bend = std::exp2 (0.2 * shift * std::sin (2.0 * mf::pi * lfoPhase));
            for (size_t i = 0; i < 8; ++i)
                bands[i].tune (bend * bassHz[i] * std::pow (midsHz[i] / bassHz[i], mids), fs);
        }

        double sum = 0.0;
        for (size_t i = 0; i < 8; ++i)
        {
            auto& b = bands[i];
            if (! current->animated())
                b.level += glide * (1.0 - b.level);
            else if (b.rising)
            {
                b.level += up;
                if (b.level >= 1.0)
                {
                    b.level = 1.0;
                    b.rising = false;
                }
            }
            else
                b.level = std::max (0.0, b.level - down);
            b.gain += glide4 * (b.level * b.slider - b.gain);
            const auto y = i == 0 ? b.lowest (in, mids) : b.bandPass (in);
            sum += b.gain * y;
        }
        return out * (in + wet * (peakGain * sum - in));
    }
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? (toNextStep > 0.6 && current->animated() ? 1.0 : 0.0) : 0.0; }

    double bandLevel (int i) const noexcept { return bands[(size_t) i].level; }

private:
    struct Band
    {
        double level = 0.0, gain = 0.0, slider = 1.0;
        bool rising = false;
        double g = 0.01, h = 1.0, a1 = 0.0, a2 = 0.0, b1 = 0.0, b2 = 0.0;
        static constexpr double k = 1.0 / 4.5; // 1 / Q of each section
        void tune (double hz, double sampleRate) noexcept
        {
            g = std::tan (mf::pi * std::min (hz, 0.4 * sampleRate) / sampleRate);
            h = 1.0 / (1.0 + g * (k + g));
        }
        static double section (double x, double& s1, double& s2, double g, double h, double damping, double* low) noexcept
        {
            const auto hp = (x - (damping + g) * s1 - s2) * h;
            const auto bp = g * hp + s1;
            s1 = g * hp + bp;
            const auto lp = g * bp + s2;
            s2 = g * bp + lp;
            if (low != nullptr)
                *low = lp;
            return bp * damping; // peak of 1
        }
        double bandPass (double x) noexcept { return section (section (x, a1, a2, g, h, k, nullptr), b1, b2, g, h, k, nullptr); }
        /** Filter 1: resonant in MIDS, a gentle low-pass in BASS. */
        double lowest (double x, double resonance) noexcept
        {
            double low = 0.0;
            const auto damping = kLow + resonance * (k - kLow);
            const auto hh = resonance > 0.999 ? h : 1.0 / (1.0 + g * (damping + g));
            const auto first = section (x, a1, a2, g, hh, damping, &low);
            const auto resonant = section (first, b1, b2, g, h, k, nullptr);
            return 0.8 * low + resonance * (resonant - 0.8 * low);
        }
        static constexpr double kLow = 1.414;
    };

    void restart() noexcept
    {
        step = 0;
        toNextStep = 0.0;
    }
    void updateRate() noexcept
    {
        stepRate = std::min (100.0, synced ? mf::divisionHz (rateKnob, bpm) : stepsPerSecond (rateKnob));
        // a real VCA can't jump: nothing faster than a millisecond
        up = 1.0 / (fs * std::max (0.001, attackSteps / stepRate));
        down = 1.0 / (fs * std::max (0.001, decaySteps / stepRate));
        glide4 = mf::onePole (0.0005, fs);
        lfoRate = std::clamp (stepRate / (double) (current->animated() ? current->length() : 16), 0.08, 20.0);
    }

    static constexpr double peakGain = 2.25; // +6 dB at the peaks once the neighbours have taken their bite

    double fs = 96000.0, gain = 1.0, out = 1.0, wet = 1.0, bpm = 120.0, rateKnob = 0.5;
    double attackSteps = 0.02, decaySteps = 1.0, stepRate = 5.0, toNextStep = 0.0, up = 0.01, down = 0.001;
    double lfoPhase = 0.0, lfoRate = 1.0, shift = 0.0, mids = 1.0, midsTarget = 1.0, glide = 0.01, glide4 = 0.05;
    long long step = 0;
    int retune = 0;
    bool lfoOn = false, synced = false, resetDown = false;
    const Pattern* current = &patterns[13];
    std::array<Band, 8> bands {};
    mf::DriveStage input;
};
} // namespace moog105

class MoogMF105S final : public CircuitPedal<moog105::Model>
{
public:
    MoogMF105S() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        using M = moog105::Model;
        std::vector<juce::String> numbers;
        for (int i = 1; i <= 12; ++i)
            numbers.push_back (juce::String (i));
        auto pattern = mf::selector ("Pattern", 1, numbers);
        pattern.format = [] (float v)
        {
            const auto i = (size_t) rotaryIndex (v, 12);
            const juce::String bass (moog105::patterns[i].name), mids (moog105::patterns[i + 12].name);
            return juce::String ((int) i + 1) + " " + (bass == mids ? bass : bass + " / " + mids);
        };
        std::vector<KnobSpec> k { mf::level ("Drive"), mf::knob ("Mix", 1.0f), mf::level ("Output", 0.75f), mf::rocker ("LFO", false, "Off", "On"),
                                  mf::rocker ("Freq", true, "Bass", "Mids"), mf::knob ("Envelope", 0.2f), pattern,
                                  mf::rate ("Rate", 0.6f, [] (float v) { return juce::String (M::stepsPerSecond (v), 1) + " steps/s"; }) };
        for (size_t i = 0; i < 8; ++i)
            k.push_back (KnobSpec { "Filter " + juce::String ((int) i + 1), 1.0f, ff::dial });
        k.push_back (mf::stomp ("Reset", true));
        k.push_back (mf::stomp ("Sync"));
        return mf::makeInfo ("moogmf105s", "MF-105S MuRF", std::move (k));
    }
};
} // namespace pe
