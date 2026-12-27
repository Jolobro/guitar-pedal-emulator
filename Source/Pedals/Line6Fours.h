#pragma once

// Shared by the DL4's siblings: MM4, FM4, DM4 and AM4. All four have the DL4's face, a 16-way model dial
// and five knobs whose jobs change with the model.
//
// Where the facts come from (Line 6's own documents): the AM4 Pilot's Handbook, the FM4 manual, and for the
// MM4 and DM4 the "Model Gallery" and "FX Parameters" guides to the M5 / M9 / M13, which say which models
// came from which pedal and what each knob does.
// Dial order: the AM4 and FM4 panels are printed in their manuals. On both, the manual's first model sits at
// 7 o'clock and the rest follow clockwise, ending at 6. The MM4 and DM4 are ASSUMED to do the same with the
// order of the FX Parameters guide.
// Left out on all: the four stomp switches as memories (the board has presets) and the expression pedal
// (automate the knobs).

#include "Line6DL4.h"

namespace pe
{
namespace l6
{
using namespace reel;
using dl4::pct;
using dl4::Reading;
using dl4::shelfText;
using dl4::signedText;
using dl4::step;
using dl4::Svf;

constexpr int numModels = 16;
/** Dial position (0 = 12 o'clock, clockwise) to model (the manual's order), and back. */
inline int modelAt (int position) noexcept { return (position + 7) % numModels; }
inline int positionOf (int model) noexcept { return (model + 9) % numModels; }

inline KnobSpec modelDial (const char* const* names, int defaultModel)
{
    KnobSpec dial { "Model", rotaryValue (positionOf (defaultModel), numModels), {} };
    for (int i = 0; i < numModels; ++i)
        dial.rotaryNames.push_back (names[modelAt (i)]);
    return dial;
}

inline juce::String hzText (double hz) { return hz >= 1000.0 ? juce::String (hz / 1000.0, 2) + " kHz" : (hz < 10.0 ? juce::String (hz, 2) : juce::String (juce::roundToInt (hz))) + " Hz"; }
inline juce::String speedText (double hz, double v, bool synced) { return synced ? juce::String (dl4::division (v).name) : hzText (hz); }
/** One LFO turn (or one step) per note length. */
inline double syncedHz (double v, double bpm) noexcept { return bpm / 60.0 / dl4::division (v).beats; }

inline double triangle (double p) noexcept { return p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p; }
inline double sine (double p) noexcept { return std::sin (twoPi * p); }
/** A sine that squares up as `amount` goes to 1. */
inline double squared (double s, double amount) noexcept { const double k = 0.05 + 30.0 * amount * amount * amount; return std::tanh (k * s) / std::tanh (k); }
inline double wrap (double p) noexcept { return p - std::floor (p); }

/** Input level, and when a new note starts. */
struct Follower
{
    void prepare (double fs) noexcept
    {
        up = onePole (0.0015, fs);
        down = onePole (0.13, fs);
        slowUp = onePole (0.05, fs);
        slowDown = onePole (0.1, fs);
        wait = (int) (0.07 * fs);
        reset();
    }
    void reset() noexcept { env = slow = 0.0; since = 1 << 28; onset = false; }
    void push (double level) noexcept
    {
        env += (level > env ? up : down) * (level - env);
        slow += (env > slow ? slowUp : slowDown) * (env - slow);
        onset = false;
        if (since < (1 << 28)) ++since;
        if (env > 0.012 && env > 1.5 * slow)
        {
            if (since > wait) onset = true;
            since = 0;
        }
    }
    /** 0 = quiet, 0.5 = ordinary playing, 1 = loud. */
    double loudness() const noexcept { return clamp01 ((juce::Decibels::gainToDecibels (env, -100.0) + 44.0) / 36.0); }

    double env = 0.0, slow = 0.0, up = 0.01, down = 0.001, slowUp = 0.001, slowDown = 0.001;
    int wait = 3000, since = 0;
    bool onset = false;
};

/** Model dial, five knobs, Sync: what the MM4 and FM4 have in common. A derived class gives one sample of
    finished effect in tick(); MIX, knob smoothing and click-free model changes are done here. */
class KnobbedFx : public Pedal
{
public:
    enum Knob { model, k1, k2, k3, k4, mix, sync, numControls };

    void setTempo (double bpm) override { tempo = bpm > 1.0 ? bpm : 120.0; }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        chans = juce::jlimit (1, 2, numChannels);
        follower.prepare (fs);
        glide = onePole (0.015, fs / chunk);
        prepareFx();
        reset();
    }
    void reset() override
    {
        current = -1;
        gate = 1.0;
        fresh = true;
        follower.reset();
        resetFx();
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        const int n = (int) block.getNumSamples(), nc = juce::jmin (chans, (int) block.getNumChannels());
        const int wanted = modelAt (rotaryIndex (k[model], numModels));
        if (current < 0)
            current = wanted;
        synced = k[sync] >= 0.5f;
        for (int start = 0; start < n; start += chunk)
        {
            if (current != wanted && gate <= 0.0)
            {
                current = wanted;
                fresh = true;
                resetFx();
            }
            // (while a model fades out it keeps its old knobs)
            if (current == wanted || fresh)
                for (int i = 0; i < 5; ++i)
                    knob[i] = fresh ? (double) k[(size_t) (k1 + i)] : knob[i] + glide * (k[(size_t) (k1 + i)] - knob[i]);
            fresh = false;
            update();
            const int end = juce::jmin (n, start + chunk);
            for (int i = start; i < end; ++i)
            {
                double dry[2] { block.getSample (0, i), 0.0 }, wet[2] {};
                dry[1] = nc == 2 ? (double) block.getSample (1, i) : dry[0];
                gate = juce::jlimit (0.0, 1.0, gate + (current == wanted ? 1.0 : -1.0) / (0.006 * fs));
                follower.push (juce::jmax (std::abs (dry[0]), std::abs (dry[1])));
                tick (dry, wet);
                const double m = gate * knob[4];
                for (int c = 0; c < 2; ++c)
                    wet[c] = dry[c] + m * (wet[c] - dry[c]);
                if (nc == 2)
                {
                    block.setSample (0, i, (float) wet[0]);
                    block.setSample (1, i, (float) wet[1]);
                }
                else
                    block.setSample (0, i, (float) (0.5 * (wet[0] + wet[1])));
            }
        }
    }

protected:
    static constexpr int chunk = 16;
    virtual void prepareFx() = 0;
    virtual void resetFx() = 0;
    virtual void update() = 0; // every 16 samples
    virtual void tick (const double* dry, double* wet) = 0;

    double fs = 48000.0, tempo = 120.0, knob[5] {}, glide = 0.1, gate = 1.0;
    int chans = 2, current = -1;
    bool synced = false, fresh = true;
    Follower follower;
};
} // namespace l6
} // namespace pe
