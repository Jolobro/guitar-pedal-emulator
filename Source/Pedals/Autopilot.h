#pragma once

#include "Pedal.h"

#include <atomic>
#include <cmath>
#include <vector>

namespace pe
{
/** The Autopilot: the user's own drive, grown from the Test Drive.

    Signal path:
      input -> Boost (Clean Boost copy, 0..20 dB) -> Handling (bass cut)
            -> Special (Sustain leveler / Freeze drone / Feedback bloom)
            -> Drive -> clipper -> Filter low-pass (6 or 12 dB/oct)
            -> Bass / Middle / Treble EQ -> Level -> Gate

    With both footswitches off, Handling off, Gate off, the EQ at noon and the 6 dB slope it is sample-for-sample
    the Test Drive. No oversampling, on purpose: the user likes the Test Drive's aliasing. */
class Autopilot final : public Pedal
{
public:
    enum Knob { drive, filter, level, handling, slope, gate, speed, boost, boostLevel, special, specialType, depth, curve, stages, knee, bass, middle, treble };
    static constexpr int maxStages = 4;
    enum Curve { tanhCurve, tube, wavefolder, rectifier, numCurves };
    enum Pattern { sustain, freeze, feedback };

    static PedalInfo makeInfo()
    {
        auto onOff = [] (float v) { return v >= 0.5f ? juce::String ("On") : juce::String ("Off"); };
        PedalInfo info { "autopilot", "The Autopilot", "Jonah Audio",
                         juce::Colour (0xff2f4f6f), juce::Colour (0xfff2efe6),
                         {
                             { "Drive", 0.4f, [] (float v) { return juce::String (v * 36.0f, 1) + " dB"; } },
                             { "Filter", 0.5f, [] (float v) { return juce::String (juce::roundToInt (toneHz (v))) + " Hz"; } },
                             { "Level", 0.6f, [] (float v) { return juce::String (levelDb (v), 1) + " dB"; } },
                             { "Handling", 0.0f, [] (float v) { return v < handlingOff ? juce::String ("Off") : juce::String (juce::roundToInt (handlingHz (v))) + " Hz"; } },
                             { "Slope", 0.0f, [] (float v) { return v >= 0.5f ? juce::String ("12 dB") : juce::String ("6 dB"); } },
                             { "Gate", 0.0f, [] (float v) { return v < gateOff ? juce::String ("Off") : juce::String (gateDb (v), 0) + " dB"; } },
                             { "Speed", 0.5f, [] (float v) { return juce::String (juce::roundToInt (gateReleaseMs (v))) + " ms"; } },
                             { "Boost", 0.0f, onOff },
                             { "Boost Level", 0.25f, [] (float v) { return juce::String (v * 20.0f, 1) + " dB"; } }, // = Clean Boost
                             { "Special", 0.0f, onOff },
                             { "Special Type", 0.0f, [] (float v) { return juce::StringArray { "Sustain", "Freeze", "Feedback" }[patternOf (v)]; } },
                             { "Depth", 0.5f, formatPercent },
                             // a plain knob stepping through 5 curves (not a rotary, so Logic shows one parameter)
                             { "Curve", 0.0f, [] (float v) { return curveName (curveOf (v)); } },
                             // the clipper repeated 1..4 times in a row, each copy with the full Drive in front of it
                             { "Stages", 0.0f, [] (float v) { return juce::String (stagesOf (v)) + "x"; } },
                             // how hard the curve bends over: noon = exact tanh, left blends toward a very soft
                             // curve, right toward a near-hard clip (Tanh, Tube and Rectifier curves)
                             { "Knee", 0.5f, [] (float v)
                               {
                                   const auto a = kneeAmount (v);
                                   if (a == 0.0f) return juce::String ("Tanh");
                                   return (a < 0.0f ? juce::String ("Softer ") : juce::String ("Harder ")) + juce::String (juce::roundToInt (std::abs (a) * 100.0f)) + "%";
                               } },
                             // 3-band EQ after the Filter: +/-12 dB, flat at noon
                             { "Bass", 0.5f, eqText },
                             { "Middle", 0.5f, eqText },
                             { "Treble", 0.5f, eqText },
                         } };
        info.knobs[curve].rotaryNames = { "Tanh", "Tube", "Fold", "Rectify" };
        info.knobs[stages].rotaryNames = { "1x", "2x", "3x", "4x" };
        info.knobs[slope].isSwitch = true;
        info.knobs[slope].positionNames = { "6 dB", "", "12 dB" };
        info.knobs[boost].isFootswitch = true;
        info.knobs[special].isFootswitch = true;
        info.knobs[specialType].isSwitch = true;
        info.knobs[specialType].isThreeWay = true;
        info.knobs[specialType].positionNames = { "SUSTAIN", "FREEZE", "FEEDBACK" };
        return withHelp (info, {
            "how hard the signal is pushed into the clipper.",
            "cuts highs after the clipper, 800 Hz to 8 kHz.",
            "output volume.",
            "cuts bass before the clipper, for a tighter low end.",
            "how steeply Filter cuts: 6 or 12 dB per octave.",
            "mutes the pedal when you stop playing; higher = stricter.",
            "how quickly the gate closes.",
            "a clean boost in front of the drive.",
            "how much Boost adds, 0 to 20 dB.",
            "turns the chosen Special effect on.",
            "Sustain evens out notes, Freeze holds the last sound, Feedback blooms into the octave.",
            "how strong the Special effect is.",
            "the shape of the clipping.",
            "runs the clipper 1 to 4 times in a row.",
            "softer or harder clipping; noon is pure Tanh.",
            "lows, 12 dB up or down.",
            "mids around 600 Hz, 12 dB up or down.",
            "highs, 12 dB up or down." });
    }

    /** Light 0 = the VU meter, 1 = 0 VU. It shows the distortion, not the volume: how much the clipper is changing the
        sound right now. So Drive, Boost, Stages and picking harder move it; Level, Filter and the EQ don't. */
    float light (int index) const override { return index == 0 ? vuLevel.load (std::memory_order_relaxed) : 0.0f; }

    void prepare (double newSampleRate, int, int) override
    {
        sampleRate = newSampleRate;
        for (auto* s : { &driveGain, &levelGain, &boostGain })
            s->reset (sampleRate, 0.02);
        for (auto& g : eqGain)
            g.reset (sampleRate, 0.03);
        loopLength = (int) (0.4 * sampleRate);
        for (auto& c : chans)
            c.history.assign ((size_t) loopLength, 0.0f), c.frozen.assign ((size_t) loopLength, 0.0f);
        dcCoeff = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 10.0f / (float) sampleRate);
        reset();
    }

    void reset() override
    {
        for (auto& c : chans)
        {
            std::fill (c.history.begin(), c.history.end(), 0.0f);
            std::fill (c.frozen.begin(), c.frozen.end(), 0.0f);
            c.st = {};
        }
        for (auto* s : { &driveGain, &levelGain, &boostGain })
            s->setCurrentAndTargetValue (s->getTargetValue());
        for (int band = 0; band < 3; ++band)
        {
            eqGain[(size_t) band].setCurrentAndTargetValue (eqGain[(size_t) band].getTargetValue());
            updateEq (band);
        }
        historyPos = 0;
        fastEnv = slowEnv = 0.0f;
        freezeActive = false;
        freezePhase = 0.0f;
        bloom = 0.0f;
        stableTime = 0.0f;
        vu1 = vu2 = bite = 0.0f;
        cleanPower = clippedPower = shared = 0.0;
        vuLevel.store (0.0f, std::memory_order_relaxed);
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        const bool burner = k[boost] >= 0.5f;
        const bool holding = k[special] >= 0.5f;
        const auto mode = patternOf (k[specialType]);
        const auto depthAmount = k[depth];

        driveGain.setTargetValue (juce::Decibels::decibelsToGain (k[drive] * 36.0f));
        levelGain.setTargetValue (juce::Decibels::decibelsToGain (levelDb (k[level])));
        boostGain.setTargetValue (burner ? juce::Decibels::decibelsToGain (k[boostLevel] * 20.0f) : 1.0f);

        const auto sr = (float) sampleRate;
        const auto onePole = [sr] (float hz) { return 1.0f - std::exp (-juce::MathConstants<float>::twoPi * hz / sr); };
        const auto toneCoeff = onePole (toneHz (k[filter]));
        const bool steepTone = k[slope] >= 0.5f;

        for (size_t band = 0; band < 3; ++band)
            eqGain[band].setTargetValue (eqDb (k[(size_t) bass + band]));

        const bool useHandling = k[handling] >= handlingOff;
        const auto handlingCoeff = onePole (handlingHz (k[handling]));

        const bool useGate = k[gate] >= gateOff;
        const auto gateThresh = juce::Decibels::decibelsToGain (gateDb (k[gate]));
        const auto gateDetect = onePole (1000.0f / 10.0f);
        const auto gateOpen = onePole (1000.0f / 2.0f);
        const auto gateClose = onePole (1000.0f / gateReleaseMs (k[speed]));

        // Sustain: leveler toward -20 dBFS, Hold = how hard (0 = none, 1 = every note the same level)
        const bool doSustain = holding && mode == sustain;
        const auto susAttack = onePole (1000.0f / 3.0f), susRelease = onePole (1000.0f / 250.0f);

        // Freeze: grab the last 0.4 s when it engages, loop it as a drone into the drive
        const bool wantFreeze = holding && mode == freeze;
        if (wantFreeze && ! freezeActive)
            for (auto& c : chans)
                for (int j = 0; j < loopLength; ++j)
                    c.frozen[(size_t) j] = c.history[(size_t) ((historyPos + j) % loopLength)];
        freezeActive = wantFreeze;
        const auto droneFade = onePole (1000.0f / 60.0f);
        const auto droneLevel = 2.0f * depthAmount;

        // Feedback: a held note blooms into its octave, like standing at a loud amp
        const bool doFeedback = holding && mode == feedback;
        const auto bloomMax = 0.6f + 1.4f * depthAmount;         // loop gain it grows to
        const auto bloomTime = 2.5f - 2.0f * depthAmount;        // seconds to get there

        const auto shape = curveOf (k[curve]);
        kneeMix = kneeAmount (k[knee]);
        const auto octHp = onePole (30.0f), octLp = onePole (1500.0f);
        const auto octEnvRelease = onePole (1000.0f / 300.0f);

        const auto meterCoeff = 1.0 - std::exp (-1.0 / (0.015 * sampleRate));
        const auto vuCoeff = onePole (1000.0f / (juce::MathConstants<float>::twoPi * 50.0f)); // two of these settle in about 300 ms, like a real VU
        const auto numChannels = juce::jmin (chans.size(), block.getNumChannels());
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const auto d = driveGain.getNextValue();
            const auto out = levelGain.getNextValue();
            const auto b = boostGain.getNextValue();

            for (int band = 0; band < 3; ++band)
                if (eqGain[(size_t) band].isSmoothing())
                {
                    eqGain[(size_t) band].getNextValue();
                    updateEq (band);
                }

            if (doFeedback && numChannels > 0)
                envelopeBloom (block.getChannelPointer (0)[i], bloomMax, bloomTime);
            else
                bloom = juce::jmax (0.0f, bloom - 20.0f / sr), stableTime = 0.0f;

            const auto w = freezePhase / (float) loopLength;
            double clean2 = 0.0, clipped2 = 0.0, product = 0.0; // for the meter
            auto open = 0.0f;
            for (size_t ch = 0; ch < numChannels; ++ch)
            {
                auto& s = block.getChannelPointer (ch)[i];
                auto& c = chans[ch];
                auto& st = c.st;
                auto x = s;

                c.history[(size_t) historyPos] = x;

                if (useGate)
                    st.gateEnv += gateDetect * (std::abs (x) - st.gateEnv);

                x *= b; // Boost

                if (useHandling)
                {
                    st.handlingLp += handlingCoeff * (x - st.handlingLp);
                    x -= st.handlingLp;
                }

                if (doSustain)
                {
                    const auto mag = std::abs (x);
                    st.susEnv += (mag > st.susEnv ? susAttack : susRelease) * (mag - st.susEnv);
                    x *= std::pow (0.1f / juce::jmax (st.susEnv, 0.003f), depthAmount);
                }

                // drone: two read heads half a loop apart, each under a sin^2 window (they sum to 1)
                st.drone += droneFade * ((freezeActive ? droneLevel : 0.0f) - st.drone);
                if (st.drone > 1.0e-4f)
                {
                    const auto p1 = (int) freezePhase;
                    const auto p2 = (p1 + loopLength / 2) % loopLength;
                    const auto w1 = std::pow (std::sin (juce::MathConstants<float>::pi * w), 2.0f);
                    x += st.drone * (w1 * c.frozen[(size_t) p1] + (1.0f - w1) * c.frozen[(size_t) p2]);
                }

                const auto numStages = stagesOf (k[stages]);
                const auto pre = x;
                x *= d;

                if (doFeedback || bloom > 0.0f)
                {
                    // Feedback: rectify the note (= its exact octave), smooth it toward a sine, and hold it
                    // at a steady level however much the string has decayed
                    const auto mag = std::abs (pre);
                    st.octEnv += (mag > st.octEnv ? 1.0f : octEnvRelease) * (mag - st.octEnv);
                    st.octHp += octHp * (mag - st.octHp);
                    st.octLp1 += octLp * ((mag - st.octHp) - st.octLp1);
                    st.octLp2 += octLp * (st.octLp1 - st.octLp2);
                    x += bloom * 0.8f * st.octLp2 / juce::jmax (st.octEnv, 0.002f);
                }

                auto clean = x;
                x = clip (x, shape, st.dc[0]);
                for (int n = 1; n < numStages; ++n)
                    x = clip (x * d, shape, st.dc[(size_t) n]);

                if (shape == tube) // its DC blockers shift low notes a little, which isn't distortion: shift the clean sound too
                    for (int n = 0; n < numStages; ++n)
                        clean = dcBlock (clean, st.cleanDc[(size_t) n]);
                clean2 += (double) clean * clean;
                clipped2 += (double) x * x;
                product += (double) clean * x;

                st.tone1 += toneCoeff * (x - st.tone1);
                x = st.tone1;
                if (steepTone)
                {
                    st.tone2 += toneCoeff * (x - st.tone2);
                    x = st.tone2;
                }

                for (size_t band = 0; band < 3; ++band)
                    x = eq[band].run (x, st.eq[band]);

                x *= out;

                if (useGate)
                {
                    // hysteresis: opens at the threshold, closes 6 dB below it.
                    // A drone or feedback keeps it open (they are meant to ring on).
                    if (st.gateEnv > gateThresh || st.drone > 0.01f || bloom > 0.05f) st.gateTarget = 1.0f;
                    else if (st.gateEnv < gateThresh * 0.5f) st.gateTarget = 0.0f;
                    st.gateGain += (st.gateTarget > st.gateGain ? gateOpen : gateClose) * (st.gateTarget - st.gateGain);
                    x *= st.gateGain;
                }
                open = juce::jmax (open, useGate ? st.gateGain : 1.0f);

                s = x;
            }

            cleanPower += meterCoeff * (clean2 - cleanPower);
            clippedPower += meterCoeff * (clipped2 - clippedPower);
            shared += meterCoeff * (product - shared);
            if (--untilMeter <= 0)
            {
                untilMeter = 16;
                bite = distortion ((double) juce::jmax ((size_t) 1, numChannels));
            }
            vu1 += vuCoeff * (bite * open - vu1);
            vu2 += vuCoeff * (vu1 - vu2);

            historyPos = (historyPos + 1) % loopLength;
            freezePhase += 1.0f;
            if (freezePhase >= (float) loopLength)
                freezePhase = 0.0f;
        }
        vuLevel.store (vu2 / zeroVu, std::memory_order_relaxed);
    }

private:
    /** Where the needle belongs, 0..1. What the clipper puts out is partly the sound that went in, only louder or
        softer; the rest is distortion. A note clipped flat has about 45 % of it, which is full scale. Quiet sounds
        count for less: Rectify turns even those inside out, and hiss shouldn't move the needle. */
    float distortion (double channels) const
    {
        if (cleanPower < 1.0e-12 || clippedPower < 1.0e-12)
            return 0.0f;
        const auto rest = std::sqrt (juce::jlimit (0.0, 1.0, 1.0 - shared * shared / (cleanPower * clippedPower)));
        const auto loud = std::sqrt (clippedPower / channels);
        return (float) (std::sqrt (juce::jmin (1.0, rest / 0.45)) * juce::jmin (1.0, 1.25 * loud / (loud + 0.15)));
    }

    struct BiquadState { double s1 = 0.0, s2 = 0.0; }; // double: float rounding was measurable at noon

    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

        float run (float x, BiquadState& s) const
        {
            const auto y = b0 * x + s.s1;
            s.s1 = b1 * x - a1 * y + s.s2;
            s.s2 = b2 * x - a2 * y;
            return (float) y;
        }
    };

    /** Bass = low shelf at 120 Hz, Middle = wide bell at 600 Hz, Treble = high shelf at 2.5 kHz
        (standard audio-EQ-cookbook filters). At 0 dB each one passes the signal untouched. */
    void updateEq (int band)
    {
        const auto db = (double) eqGain[(size_t) band].getCurrentValue();
        const auto A = std::pow (10.0, db / 40.0);
        const auto w = juce::MathConstants<double>::twoPi * (band == 0 ? 120.0 : (band == 1 ? 600.0 : 2500.0)) / sampleRate;
        const auto c = std::cos (w), alpha = std::sin (w) / (2.0 * (band == 1 ? 0.6 : 0.7071));
        double b0, b1, b2, a0, a1, a2;
        if (band == 1)
        {
            b0 = 1.0 + alpha * A;  b1 = -2.0 * c;  b2 = 1.0 - alpha * A;
            a0 = 1.0 + alpha / A;  a1 = -2.0 * c;  a2 = 1.0 - alpha / A;
        }
        else
        {
            // the high shelf is the low shelf with the sign of cos flipped (and b1, a1 negated)
            const auto sgn = band == 0 ? 1.0 : -1.0;
            const auto cs = sgn * c, r = 2.0 * std::sqrt (A) * alpha;
            b0 = A * ((A + 1.0) - (A - 1.0) * cs + r);
            b1 = sgn * 2.0 * A * ((A - 1.0) - (A + 1.0) * cs);
            b2 = A * ((A + 1.0) - (A - 1.0) * cs - r);
            a0 = (A + 1.0) + (A - 1.0) * cs + r;
            a1 = sgn * -2.0 * ((A - 1.0) + (A + 1.0) * cs);
            a2 = (A + 1.0) + (A - 1.0) * cs - r;
        }
        eq[(size_t) band] = { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    static float eqDb (float v) { return (v - 0.5f) * 24.0f; } // -12 .. +12 dB
    static juce::String eqText (float v)
    {
        const auto db = eqDb (v);
        return std::abs (db) < 0.05f ? juce::String ("Flat") : (db > 0.0f ? "+" : "") + juce::String (db, 1) + " dB";
    }

    struct State
    {
        float handlingLp = 0.0f, tone1 = 0.0f, tone2 = 0.0f;
        float gateEnv = 0.0f, gateGain = 1.0f, gateTarget = 1.0f;
        float susEnv = 0.0f, drone = 0.0f;
        float octEnv = 0.0f, octHp = 0.0f, octLp1 = 0.0f, octLp2 = 0.0f;
        std::array<float, maxStages> dc {}, cleanDc {};
        std::array<BiquadState, 3> eq {};
    };

    struct ChannelState
    {
        std::vector<float> history, frozen;
        State st;
    };

    static int curveOf (float v) { return rotaryIndex (v, numCurves); }

    static juce::String curveName (int c)
    {
        return juce::StringArray { "Tanh", "Tube", "Wavefolder", "Rectifier" }[c];
    }

    /** The clipper. Every curve has a slope of 1 at zero and tops out near +/-1, with a makeup gain
        so switching curves at Drive noon on a guitar-level note doesn't jump in volume. The
        lopsided ones (Tube, Rectifier) go through a 10 Hz DC blocker. Tanh is untouched. */
    float clip (float x, int c, float& dc) const
    {
        switch (c)
        {
            case tube:       return dcBlock (x >= 0.0f ? sig (x) : 0.6f * sig (x / 0.6f), dc) * tubeMakeup;
            case wavefolder: return std::sin (x);
            case rectifier:  return sig (rectifierMakeup * dcBlock (std::abs (x), dc)); // rectify, drop the DC, then clip (octave fuzz)
            default:         return sig (x);
        }
    }

    /** tanh, bent by the Knee knob: blended toward 1.4 x / (1 + |x|) (soft) or x / (1 + |x|^12)^(1/12) (near-hard).
        (A doubled, logarithmic range, n = 0.5 .. 24, was tried and sounded worse: keep these ends.) */
    float sig (float x) const
    {
        const auto t = std::tanh (x);
        if (kneeMix == 0.0f)
            return t;
        if (kneeMix < 0.0f)
            return t - kneeMix * (softMakeup * x / (1.0f + std::abs (x)) - t);
        const auto xc = juce::jlimit (-50.0f, 50.0f, x);
        const auto hard = xc / std::pow (1.0f + std::pow (std::abs (xc), 12.0f), 1.0f / 12.0f);
        return t + kneeMix * (hard - t);
    }

    static float kneeAmount (float v)
    {
        const auto a = (v - 0.5f) * 2.0f;
        return std::abs (a) < 0.01f ? 0.0f : juce::jlimit (-1.0f, 1.0f, a);
    }

    float dcBlock (float x, float& dc) const
    {
        dc += dcCoeff * (x - dc);
        return x - dc;
    }

    static int stagesOf (float v) { return 1 + rotaryIndex (v, maxStages); }

    static constexpr float softMakeup = 1.4f, tubeMakeup = 1.1f, rectifierMakeup = 2.3f;

    static int patternOf (float v) { return v < 0.25f ? sustain : (v < 0.75f ? freeze : feedback); }

    /** Feedback needs no pitch: the bloom grows while the note rings on, and a new pick
        attack (the fast envelope jumping well above the slow one) restarts it. */
    void envelopeBloom (float in, float bloomMax, float bloomTime)
    {
        const auto sr = (float) sampleRate;
        const auto mag = std::abs (in);
        fastEnv += (mag > fastEnv ? 1.0f - std::exp (-1.0f / (0.001f * sr)) : 1.0f - std::exp (-1.0f / (0.02f * sr))) * (mag - fastEnv);
        slowEnv += (1.0f - std::exp (-1.0f / (0.08f * sr))) * (mag - slowEnv);
        if (fastEnv > 1.8f * slowEnv + 0.002f)
            stableTime = 0.0f;
        if (slowEnv > 0.003f)
        {
            stableTime += 1.0f / sr;
            const auto target = bloomMax * juce::jlimit (0.0f, 1.0f, (stableTime - 0.15f) / bloomTime);
            bloom += (target - bloom) * (1.0f / (0.05f * sr));
        }
        else
        {
            stableTime = 0.0f;
            bloom = juce::jmax (0.0f, bloom - 4.0f / sr);
        }
        if (stableTime < 0.15f)
            bloom = juce::jmax (0.0f, bloom - 8.0f / sr);
    }

    static float toneHz (float v) { return 800.0f * std::pow (10.0f, v); }        // 800 Hz .. 8 kHz
    static float levelDb (float v) { return -30.0f + v * 36.0f; }                 // -30 .. +6 dB
    static float handlingHz (float v) { return 20.0f * std::pow (20.0f, v); }      // 20 .. 400 Hz
    static float gateReleaseMs (float v) { return 20.0f * std::pow (20.0f, v); }   // 20 .. 400 ms
    static float gateDb (float v) { return -90.0f + 50.0f * v; }                   // -90 .. -40 dBFS

    static constexpr float handlingOff = 0.005f;
    static constexpr float gateOff = 0.005f;

    double sampleRate = 44100.0;
    float dcCoeff = 0.001f, kneeMix = 0.0f;
    std::array<ChannelState, 2> chans {};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> driveGain { 1.0f }, levelGain { 1.0f }, boostGain { 1.0f };

    std::array<juce::SmoothedValue<float>, 3> eqGain {}; // in dB
    std::array<Biquad, 3> eq {};

    int loopLength = 1, historyPos = 0;
    float fastEnv = 0.0f, slowEnv = 0.0f;
    bool freezeActive = false;
    float freezePhase = 0.0f;

    float bloom = 0.0f, stableTime = 0.0f;

    static constexpr float zeroVu = 0.70795f; // how far along the dial 0 VU is
    double cleanPower = 0.0, clippedPower = 0.0, shared = 0.0; // of the clipper's two ends, and what they have in common
    int untilMeter = 0;
    float bite = 0.0f, vu1 = 0.0f, vu2 = 0.0f;
    std::atomic<float> vuLevel { 0.0f };
};
} // namespace pe
