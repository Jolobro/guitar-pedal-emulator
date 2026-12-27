#pragma once

// Chase Bliss BAD MOOD (Small Batch Bliss 2026): the MOOD's two-channel micro-looper / spatial
// effect with six new modes. Digital pedal, no schematic, no recordings: a behavioural model
// built from the BAD1.1 manual and its diagrams.
//
// What the manual fixes:
//  - CLOCK: one sample rate for everything, in the printed steps 2k .. 64k. The micro-loop is a
//    fixed number of clock samples: 1 s at 64k, 2 s at 32k .. 32 s at 2k = 65536 samples.
//  - Wet channel (tap = on/off, hold = freeze)
//      Soup: a spectral reverb that analyses and resynthesises. TIME = decay / size, MODIFY =
//            character, clockwise more synthetic.
//      Relay: a delay with an exact number of repeats, all equally loud. TIME = delay time,
//            MODIFY = number of repeats, at max they never stop and pile up like a looper.
//      Flip: pitch-shifted harmonies in 4ths, 5ths and octaves, up and down; TIME = the lag between
//            the notes (0 = a chord), MODIFY = which harmony, more notes (1 .. 4) the higher it is.
//  - Micro-looper (tap = record <-> play, hold = overdub), always listening while off; records the
//    input plus the wet channel, overdubs only the input.
//      Burst: up to 8 steps, one per sound detected in the loop, played as a steady sequence.
//            LENGTH = step size, MODIFY = sensitivity: input over the threshold scrambles it.
//            Overdubs go into the loop underneath, not where you hear them.
//      Radio: MODIFY scans five stations with static between them. Tape (LENGTH = speed and
//            direction), Ambient (stretch, LENGTH = speed), Orchestral (LENGTH = voices),
//            Shoegaze (frozen moments, LENGTH = which), Dance (rotates half / double / normal
//            speed, LENGTH = rotation speed).
//      Mask: loop sounds over the threshold are swapped for a disguise. LENGTH = its character,
//            MODIFY = threshold: 0 = the plain loop, max = always masked.
//  - ROUTING left to right IN | LOOP+IN | LOOP, only when both channels are on.
//  - Hidden options with the manual's defaults: Cross 0, Balance noon, Fade max, EQ noon, Glue
//    about 9 o'clock, Blend 0, Sync off, Input Mod = input. Spread is off (it's a dip switch).
//
// Judgment calls (no numbers in the manual): every time / threshold range; Soup's 2048-point
// frames; 1..7 repeats then endless; the Flip harmony table; Tape's eight speed zones (the manual's
// overdub diagram shows 1x about 2 o'clock, which is where they put it); the Orchestral voices'
// intervals; Mask's five disguises (octave down, reverse, ring, crush, octave up); how Cross, Glue
// and Spread do their jobs. Not modelled: presets toggle, ramping, Trails, Latch, Half, Smooth, Dry
// Kill, Dry Glue, Effect Volume.

#include "ChaseBlissMood.h" // CLOCK steps, Tape zones, footswitch values, softLimit

namespace pe
{
namespace badmood
{
using mood::expMap;
using mood::pi;
using mood::softLimit;

constexpr int loopSamples = 1 << 16;   // micro-loop, in clock samples (64k = 1 s)
constexpr int loopMask = loopSamples - 1;
constexpr int histSize = 1 << 19;      // Relay: room for 7 repeats of the longest delay
constexpr int lineSize = 1 << 16;      // Relay: the endless line
constexpr int maxRepeats = 7;
constexpr int flipSize = 1 << 17;
constexpr int shiftWin = 2048;         // pitch shifter window
constexpr int crossSize = 1 << 12;
constexpr int blockLen = 256, numBlocks = loopSamples / blockLen; // loop analysis
constexpr int maxSteps = 8, numMoments = 16, maxVoices = 8;

enum WetMode { soup, relay, flip };
enum LoopMode { burst, radio, mask };
enum Station { tape, ambient, orchestral, shoegaze, dance };
enum SyncMode { syncLoopToWet, syncOff, syncWetToLoop };
enum ModSource { wetModsLoop, inputMods, loopModsWet };

// ---- mappings
inline double relayDelay (float time) noexcept { return expMap (time, 1024.0, (double) lineSize); }

/** MODIFY in Relay: 1..7 repeats, then 0 = endless. */
inline int relayRepeats (float v) noexcept
{
    const int n = 1 + juce::jlimit (0, maxRepeats, (int) (v * (float) (maxRepeats + 1)));
    return n > maxRepeats ? 0 : n;
}

inline double flipLag (float time) noexcept { return 24576.0 * (double) time * (double) time; }

struct Harmony { int count; std::array<int, 4> semis; };
constexpr int numHarmonies = 16;
inline const Harmony& flipHarmony (float v) noexcept
{
    // 4ths, 5ths and octaves both ways; one note on the left, four on the right
    static constexpr Harmony table[numHarmonies] = {
        { 1, { -12 } },        { 1, { -5 } },         { 1, { 7 } },           { 1, { 12 } },
        { 2, { -12, 12 } },    { 2, { -5, 7 } },      { 2, { 5, 12 } },       { 2, { 7, 12 } },
        { 3, { -12, -5, 12 } }, { 3, { -5, 7, 12 } }, { 3, { 5, 12, 17 } },   { 3, { 7, 12, 19 } },
        { 4, { -12, -5, 7, 12 } }, { 4, { -12, 7, 12, 19 } }, { 4, { 5, 12, 17, 24 } }, { 4, { 7, 12, 19, 24 } },
    };
    return table[juce::jlimit (0, numHarmonies - 1, (int) (v * (float) numHarmonies))];
}

/** Sync, wet to loop: TIME in fractions of the micro-loop. */
inline double syncFraction (float time) noexcept
{
    static constexpr double f[] = { 1.0 / 32, 1.0 / 24, 1.0 / 16, 1.0 / 12, 1.0 / 8, 1.0 / 6, 3.0 / 16, 1.0 / 4,
                                    1.0 / 3, 3.0 / 8, 1.0 / 2, 2.0 / 3, 3.0 / 4, 1.0 };
    return f[juce::jlimit (0, 13, (int) (time * 14.0f))];
}

/** Where MODIFY sits on the Radio dial: the tuned station, the one leaking in, and how far off
    the clean spot it is (0 = tuned, 1 = half way between two stations). */
struct Tuning { int station = 0, neighbour = 0; double off = 0.0; };
inline Tuning tune (float v) noexcept
{
    const double s = juce::jlimit (0.0, 4.0, (double) v * 5.0 - 0.5);
    Tuning t;
    t.station = (int) std::lround (s);
    const double d = s - t.station;
    t.neighbour = juce::jlimit (0, 4, t.station + (d < 0.0 ? -1 : 1));
    t.off = juce::jlimit (0.0, 1.0, (std::abs (d) - 0.25) / 0.25);
    return t;
}

inline double burstStep (float length) noexcept { return expMap (length, 1.0 / 64.0, 0.5); } // of the loop
inline double ambientRate (float length) noexcept { return expMap (length, 1.0 / 32.0, 1.0); }
inline int orchestralVoices (float length) noexcept { return 1 + juce::jlimit (0, maxVoices - 1, (int) (length * (float) maxVoices)); }
inline double dancePeriod (float length) noexcept { return expMap (length, 2.0, 1.0 / 32.0); } // loops per version
inline int maskCharacter (float length) noexcept { return juce::jlimit (0, 4, (int) (length * 5.0f)); }

/** Detector level for Burst: 0 = never, then -6 .. -60 dBFS. */
inline double burstThreshold (float v) noexcept { return v < 0.02f ? 1.0e9 : std::pow (10.0, (-6.0 - 54.0 * (double) v) / 20.0); }
/** Mask threshold relative to the loop's own peak: 0 = never, max = always. */
inline double maskThreshold (float v) noexcept
{
    return v < 0.02f ? 1.0e9 : v > 0.98f ? -1.0 : std::pow (10.0, -42.0 * (double) v / 20.0);
}

struct Params
{
    double step = 1.0;
    int wetMode = soup, loopMode = radio, routing = 0;
    bool wetOn = false, freeze = false, loopOn = false, overdub = false;
    // Soup
    double rt60Samples = 64000.0, soupAttack = 1.0, character = 0.0;
    // Relay
    int delay = 16384, repeats = 3;
    // Flip
    const Harmony* harmony = nullptr;
    double lag = 0.0;
    // looper
    double loopLen = loopSamples;
    double stepFraction = 0.125, burstTh = 1.0e9, maskTh = 1.0e9;
    Tuning tuning;
    double tapeSpeed = 1.0, stretch = 1.0, momentPos = 0.0, rotation = 0.25;
    int voices = 4, disguise = 0;
    double fade = 1.0;
    // both
    double blend = 0.0, wetLevel = 1.0, loopLevel = 1.0, cross = 0.0;
    int modSource = inputMods;
    bool spreadWet = false, spreadLoop = false;
    // coefficients at the clock rate
    double ramp = 0.01, envAtk = 0.1, envRel = 0.001;
};

using Frame = std::array<double, 2>;

/** Small fast noise source; resets to the same sequence every time. */
struct Noise
{
    juce::uint32 s = 0x9e3779b9u;
    double next() noexcept // -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (double) s * (2.0 / 4294967296.0) - 1.0;
    }
    double unit() noexcept { return 0.5 * (next() + 1.0); }
    int pick (int n) noexcept { return juce::jlimit (0, n - 1, (int) (unit() * n)); }
};

/** Pitch shifter: two taps sweep a window behind the source, half a window apart, each faded out
    while it jumps back. A jump lands where the waveform best matches the other tap (looking a
    little further back), so a held note stays in tune instead of warbling at the splice rate.
    sample (pos) reads the source at a whole position. */
struct Shifter
{
    double q[2] { 0.0, 0.5 }, slip[2] {};

    /** Where tap t reads, relative to the newest usable sample, and how loud. */
    double offset (int t) const noexcept { return -shiftWin * (1.0 - q[t]) - slip[t]; }
    double gain (int t) const noexcept { const double w = std::sin (pi * q[t]); return w * w; }

    template <typename Sample>
    void advance (double ratio, double head, Sample&& sample) noexcept
    {
        const double step = (ratio - 1.0) / shiftWin;
        for (int t = 0; t < 2; ++t)
        {
            q[t] += step;
            if (q[t] >= 0.0 && q[t] < 1.0)
                continue;
            q[t] -= std::floor (q[t]);
            const long long base = (long long) std::floor (head - shiftWin * (1.0 - q[t])), ref = (long long) std::floor (head + offset (1 - t));
            float shape[96];
            for (int i = 0; i < 96; ++i)
                shape[i] = sample (ref - 6 * i);
            auto match = [&] (int d)
            {
                float xy = 0.0f, yy = 1.0e-9f;
                for (int i = 0; i < 96; ++i)
                {
                    const float y = sample (base - d - 6 * i);
                    xy += shape[i] * y;
                    yy += y * y;
                }
                return xy / std::sqrt (yy);
            };
            int best = 0;
            float bestMatch = match (0);
            auto tryAt = [&] (int d)
            {
                if (d >= 0)
                    if (const float m = match (d); m > bestMatch + 1.0e-6f)
                    {
                        bestMatch = m;
                        best = d;
                    }
            };
            for (int d = 4; d < 1024; d += 4)
                tryAt (d);
            for (int c = best, e = -3; e <= 3; ++e)
                tryAt (c + e);
            slip[t] = best;
        }
    }
};

//==============================================================================
/** Soup: every frame the input's spectrum tops up a held, decaying magnitude per bin, which is
    resynthesised with its own running phases. Low character: the phases wander (a smeared,
    reverb-like cloud). High character: only the spectral peaks sing, as steady sines. */
class Soup
{
public:
    static constexpr int order = 11, size = 1 << order, hop = size / 4, bins = size / 2;

    Soup() : fft (order), in ((size_t) size, 0.0f), ola ((size_t) size, 0.0f), window ((size_t) size), work ((size_t) (2 * size)),
             mag ((size_t) bins + 2, 0.0f), phase ((size_t) bins + 2, 0.0f), advance ((size_t) bins + 2, 0.0f), lastPhase ((size_t) bins + 2, 0.0f)
    {
        for (int i = 0; i < size; ++i)
            window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / size));
    }

    void reset() noexcept
    {
        for (auto* v : { &in, &ola, &mag, &phase, &lastPhase })
            std::fill (v->begin(), v->end(), 0.0f);
        for (int k = 0; k <= bins; ++k)
            advance[(size_t) k] = (float) (2.0 * pi * k * hop / size);
        pos = count = 0;
        rng = {};
    }

    /** offsetPhases: the right channel under SPREAD, fixed per-bin offsets that decorrelate it. */
    double process (double x, const Params& p, bool offsetPhases) noexcept
    {
        in[(size_t) pos] = p.freeze ? 0.0f : (float) x;
        const double y = 0.7 * ola[(size_t) pos]; // on real playing this sits at the dry level
        ola[(size_t) pos] = 0.0f;
        pos = (pos + 1) & (size - 1);
        if (++count >= hop)
        {
            count = 0;
            frame (p, offsetPhases);
        }
        return y;
    }

private:
    static float wrapPhase (float a) noexcept { return a - juce::MathConstants<float>::twoPi * std::round (a / juce::MathConstants<float>::twoPi); }

    void frame (const Params& p, bool offsetPhases) noexcept
    {
        constexpr float twoPiF = juce::MathConstants<float>::twoPi;
        if (! p.freeze)
        {
            for (int i = 0; i < size; ++i)
                work[(size_t) i] = in[(size_t) ((pos + i) & (size - 1))] * window[(size_t) i];
            std::fill (work.begin() + size, work.end(), 0.0f);
            fft.performRealOnlyForwardTransform (work.data(), true);
            for (int k = 1; k < bins; ++k)
            {
                auto& m = mag[(size_t) k];
                const float re = work[(size_t) (2 * k)], im = work[(size_t) (2 * k + 1)];
                const float a = std::sqrt (re * re + im * im);
                const float ph = a > 1.0e-6f ? std::atan2 (im, re) : 0.0f;
                // highs die sooner
                const double rt = p.rt60Samples * (1.0 - 0.6 * (double) k / bins);
                m *= (float) std::pow (10.0, -3.0 * hop / rt);
                if (a > m)
                {
                    m += (float) p.soupAttack * (a - m);
                    // the partial's true frequency, from the phase step between frames
                    const float centre = twoPiF * (float) k * (float) hop / (float) size;
                    advance[(size_t) k] = centre + wrapPhase (ph - lastPhase[(size_t) k] - centre);
                }
                lastPhase[(size_t) k] = ph;
            }
        }

        const float ch = (float) p.character;
        const float jitter = (1.0f - ch) * (1.0f - ch) * 1.9f, rest = (1.0f - ch) * (1.0f - ch);
        float top = 0.0f;
        for (int k = 1; k < bins; ++k)
            top = juce::jmax (top, mag[(size_t) k]);
        const float floorMag = top * 0.02f * ch;
        std::fill (work.begin(), work.end(), 0.0f);
        for (int k = 1; k < bins; ++k)
        {
            const size_t i = (size_t) k;
            phase[i] = wrapPhase (phase[i] + advance[i] + jitter * (float) rng.next());
            const bool peak = mag[i] >= mag[i - 1] && mag[i] > mag[i + 1] && mag[i] > floorMag;
            const float a = mag[i] * (peak ? 1.0f : rest);
            const float o = phase[i] + (offsetPhases ? 2.39996f * (float) ((k * k) % 97) : 0.0f);
            work[2 * i] = a * std::cos (o);
            work[2 * i + 1] = a * std::sin (o);
        }
        fft.performRealOnlyInverseTransform (work.data());
        for (int i = 0; i < size; ++i)
            ola[(size_t) ((pos + i) & (size - 1))] += work[(size_t) i] * window[(size_t) i];
    }

    juce::dsp::FFT fft;
    std::vector<float> in, ola, window, work, mag, phase, advance, lastPhase;
    int pos = 0, count = 0;
    Noise rng;
};

//==============================================================================
/** Everything that runs at the pedal's own clock. Both audio channels share one set of play
    heads, detectors and steps, so a stereo loop never drifts apart. */
class Engine
{
public:
    Engine()
        : hist ((size_t) (2 * histSize), 0)
    {
        for (int c = 0; c < 2; ++c)
        {
            loop[c].assign ((size_t) loopSamples, 0.0f);
            line[c].assign ((size_t) lineSize, 0.0f);
            flipBuf[c].assign ((size_t) flipSize, 0.0f);
            for (auto& b : crossBuf[c])
                b.assign ((size_t) crossSize, 0.0f);
        }
    }

    void reset() noexcept
    {
        std::fill (hist.begin(), hist.end(), (juce::int16) 0);
        for (int c = 0; c < 2; ++c)
        {
            std::fill (loop[c].begin(), loop[c].end(), 0.0f);
            std::fill (line[c].begin(), line[c].end(), 0.0f);
            std::fill (flipBuf[c].begin(), flipBuf[c].end(), 0.0f);
            for (auto& b : crossBuf[c])
                std::fill (b.begin(), b.end(), 0.0f);
            soups[c].reset();
            lpA[c] = lpB[c] = prevIn[c] = outPrev[c] = outCur[c] = lastWet[c] = 0.0;
        }
        st = {};
    }

    /** A mono loop carries over when the board turns stereo. */
    void copyLeftToRight() noexcept { std::copy (loop[0].begin(), loop[0].end(), loop[1].begin()); }

    /** One host sample in, the pedal's two channels mixed (no dry) out. */
    Frame process (const Frame& x, int chans, const Params& p, double outLp) noexcept
    {
        st.clock += p.step;
        while (st.clock >= 1.0)
        {
            st.clock -= 1.0;
            const double t = juce::jlimit (0.0, 1.0, 1.0 - st.clock / p.step);
            Frame in {};
            for (int c = 0; c < chans; ++c)
                in[(size_t) c] = prevIn[c] + (x[(size_t) c] - prevIn[c]) * t;
            const auto y = tick (in, chans, p);
            for (int c = 0; c < chans; ++c)
            {
                outPrev[c] = outCur[c];
                outCur[c] = y[(size_t) c];
            }
        }
        Frame out {};
        for (int c = 0; c < chans; ++c)
        {
            prevIn[c] = x[(size_t) c];
            const double held = outPrev[c] + (outCur[c] - outPrev[c]) * juce::jlimit (0.0, 1.0, st.clock);
            lpA[c] += outLp * (held - lpA[c]);
            lpB[c] += outLp * (lpA[c] - lpB[c]);
            out[(size_t) c] = lpB[c];
        }
        return out;
    }

    /** For tests: how many sounds Burst found in the loop. */
    int numSteps() const noexcept { return st.numSteps; }

private:
    //==========================================================================
    Frame tick (const Frame& in, int chans, const Params& p) noexcept
    {
        auto towards = [&p] (double& g, double target) { g += juce::jlimit (-p.ramp, p.ramp, target - g); };
        towards (st.wetG, p.wetOn ? 1.0 : 0.0);
        towards (st.loopG, p.loopOn ? 1.0 : 0.0);
        // a changed mode fades out, swaps, fades back in
        towards (st.wetDuck, p.wetMode == st.wetMode ? 1.0 : 0.0);
        towards (st.loopDuck, p.loopMode == st.loopMode ? 1.0 : 0.0);
        if (st.wetDuck <= 0.0)
            st.wetMode = p.wetMode;
        if (st.loopDuck <= 0.0)
            st.loopMode = p.loopMode;

        follow (st.inEnv, peakOf (in, chans), p);

        if (p.loopOn && ! st.engaged)
            engage();
        else if (! p.loopOn && st.engaged && st.loopG <= 0.0)
            st.engaged = false; // back to always listening, from the oldest sample on

        Frame loopOut {};
        if (st.engaged)
        {
            loopOut = playLoop (in, chans, p);
            for (int c = 0; c < chans; ++c)
                loopOut[(size_t) c] *= st.loopG * st.loopDuck;
        }

        // CROSS: one signal's loudness bends and chops the other channel
        const auto& source = p.modSource == inputMods ? in : (p.modSource == loopModsWet ? loopOut : lastWetFrame());
        const double s = peakOf (source, chans);
        st.modFast += 0.012 * (s / (s + 0.08) - st.modFast);
        st.modSlow += 0.0005 * (st.modFast - st.modSlow);
        if (p.modSource != loopModsWet)
            crossMod (0, loopOut, chans, p.cross);

        Frame wetIn = in, direct = loopOut;
        if (p.routing > 0)
            for (size_t c = 0; c < (size_t) chans; ++c)
            {
                wetIn[c] = (p.routing == 1 ? in[c] : in[c] * (1.0 - st.loopG)) + loopOut[c];
                direct[c] = loopOut[c] * juce::jmax (1.0 - st.wetG, p.blend);
            }
        for (size_t c = 0; c < (size_t) chans; ++c)
            wetIn[c] *= st.wetG;

        Frame wet {};
        switch (st.wetMode)
        {
            case soup:
                for (int c = 0; c < chans; ++c)
                    wet[(size_t) c] = soups[c].process (wetIn[(size_t) c], p, c == 1 && p.spreadWet);
                break;
            case relay: wet = playRelay (wetIn, chans, p); break;
            default:    wet = playFlip (wetIn, chans, p); break;
        }
        for (int c = 0; c < chans; ++c)
        {
            wet[(size_t) c] *= st.wetG * st.wetDuck;
            lastWet[c] = wet[(size_t) c];
        }
        if (p.modSource != wetModsLoop)
            crossMod (1, wet, chans, p.cross);
        st.crossWrite = (st.crossWrite + 1) & (crossSize - 1);

        if (! st.engaged)
        {
            for (int c = 0; c < chans; ++c)
                loop[c][(size_t) st.loopWrite] = (float) softLimit (in[(size_t) c] + wet[(size_t) c]);
            st.loopWrite = (st.loopWrite + 1) & loopMask;
        }

        Frame out {};
        for (size_t c = 0; c < (size_t) chans; ++c)
            out[c] = p.loopLevel * direct[c] + p.wetLevel * wet[c];
        return out;
    }

    static double peakOf (const Frame& f, int chans) noexcept
    {
        return chans > 1 ? juce::jmax (std::abs (f[0]), std::abs (f[1])) : std::abs (f[0]);
    }
    static void follow (double& env, double peak, const Params& p) noexcept { env += (peak > env ? p.envAtk : p.envRel) * (peak - env); }
    Frame lastWetFrame() const noexcept { return { lastWet[0], lastWet[1] }; }

    void crossMod (int which, Frame& y, int chans, double depth) noexcept
    {
        const double d = juce::jmin (crossSize - 4.0, depth * 1100.0 * st.modSlow);
        const double g = 1.0 - 0.9 * depth * st.modFast;
        for (int c = 0; c < chans; ++c)
        {
            auto* b = crossBuf[c][(size_t) which].data();
            b[st.crossWrite] = (float) y[(size_t) c];
            if (depth > 0.0)
                y[(size_t) c] = g * mood::readBuf (b, crossSize - 1, (double) (st.crossWrite + crossSize) - d);
        }
    }

    //==========================================================================
    // Micro-looper. Positions run 0..loopSamples from the oldest sample; the loop is the newest
    // loopLen of them (all of them unless SYNC shortens it).
    void engage() noexcept
    {
        st.engaged = true;
        st.loopStart = st.loopWrite;
        st.analyse = true;
        st.transport = st.tapePos = st.ambientPtr = 0.0;
        st.lastCell = -1;
        st.seqIndex = -1;
        st.stepAge = 1.0e9;
        st.danceAge = 0.0;
        st.danceIndex = 2;
        st.dancePrev = 2;
        for (int i = 0; i < maxVoices; ++i)
            st.voicePos[i] = loopSamples * 0.381966 * i;
        for (auto& d : st.dancePos)
            d = 0.0;
        for (auto& g : st.grains)
            g = {};
        st.grainCount = 1.0e9;
        st.loopEnv = st.maskG = 0.0;
    }

    static double wrapInto (double pos, double start, double len) noexcept
    {
        if (pos >= start && pos < start + len)
            return pos;
        const double r = std::fmod (pos - start, len);
        return start + (r < 0.0 ? r + len : r);
    }

    /** Reads the loop, with a tiny dip where its end meets its start so the seam doesn't click. */
    double read (int c, double pos, double start) const noexcept
    {
        constexpr double edge = 48.0;
        const double toEdge = juce::jmin (pos - start, loopSamples - pos);
        const double g = toEdge < edge ? juce::jmax (0.0, toEdge / edge) : 1.0;
        return g * mood::readBuf (loop[c].data(), loopMask, (double) st.loopStart + pos);
    }

    /** Finds the sounds in the loop: Burst's steps, Shoegaze's moments, Mask's reference level. */
    void analyseLoop (int chans, double start) noexcept
    {
        std::array<float, numBlocks> pk;
        float top = 0.0f;
        const int first = juce::jlimit (0, numBlocks - 1, (int) (start / blockLen));
        for (int b = 0; b < numBlocks; ++b)
        {
            float m = 0.0f;
            if (b >= first)
                for (int i = b * blockLen; i < (b + 1) * blockLen; ++i)
                    for (int c = 0; c < chans; ++c)
                        m = juce::jmax (m, std::abs (loop[c][(size_t) ((st.loopStart + i) & loopMask)]));
            pk[(size_t) b] = m;
            top = juce::jmax (top, m);
        }
        st.loopPeak = juce::jmax (1.0e-4, (double) top);

        struct Onset { int block; float strength; };
        std::array<Onset, maxSteps> found;
        int n = 0, lastBlock = -100;
        float env = 0.0f;
        for (int b = first; b < numBlocks; ++b)
        {
            const float m = pk[(size_t) b];
            if (m > 0.08f * top && m > 1e-5f && m > 1.5f * env && b - lastBlock >= 5)
            {
                const Onset o { b, m - env };
                lastBlock = b;
                if (n < maxSteps)
                    found[(size_t) n++] = o;
                else
                {
                    auto weakest = std::min_element (found.begin(), found.end(), [] (auto& x, auto& y) { return x.strength < y.strength; });
                    if (o.strength > weakest->strength)
                        *weakest = o;
                }
            }
            env = juce::jmax (m, env * 0.85f);
        }
        std::sort (found.begin(), found.begin() + n, [] (auto& x, auto& y) { return x.block < y.block; });
        st.numSteps = juce::jmax (1, n);
        st.stepStart[0] = start; // nothing stands out: the whole loop is one step
        for (int i = 0; i < n; ++i)
            st.stepStart[i] = juce::jmax (start, (double) (found[(size_t) i].block * blockLen - 64));
        st.stepStart[st.numSteps] = loopSamples;

        const double span = (double) (numBlocks - first) / numMoments;
        for (int i = 0; i < numMoments; ++i)
        {
            const int a = first + (int) (span * i), z = juce::jmax (a + 1, first + (int) (span * (i + 1)));
            int best = a;
            for (int b = a; b < z && b < numBlocks; ++b)
                if (pk[(size_t) b] > pk[(size_t) best])
                    best = b;
            st.moment[i] = (best + 1.0) * blockLen;
        }
    }

    Frame playLoop (const Frame& in, int chans, const Params& p) noexcept
    {
        const double len = juce::jlimit (1024.0, (double) loopSamples, p.loopLen), start = loopSamples - len;
        if (st.analyse || std::abs (len - st.analysedLen) > 0.5)
        {
            // at most every few ms: SYNC can sweep the length
            if (st.analyse || ++st.sinceAnalysis > 2048)
            {
                analyseLoop (chans, start);
                st.analyse = false;
                st.analysedLen = len;
                st.sinceAnalysis = 0;
            }
        }
        st.transport = wrapInto (st.transport, start, len);

        Frame y {};
        bool tapeWrites = false;
        if (st.loopMode == burst)
            y = playBurst (chans, p, len, start);
        else if (st.loopMode == mask)
            y = playMask (chans, p, len, start);
        else
        {
            y = playRadio (chans, p, len, start);
            tapeWrites = p.tuning.station == tape;
        }

        if (p.overdub)
            overdub (tapeWrites ? st.tapePos : st.transport, in, chans, p.fade);
        else if (st.lastCell >= 0)
        {
            st.lastCell = -1;
            st.analyse = true; // new sounds: find the steps again
        }
        st.tapePos = wrapInto (st.tapePos + p.tapeSpeed, start, len);
        st.transport += 1.0;
        if (st.transport >= loopSamples)
        {
            st.transport -= len;
            st.analyse = st.analyse || p.overdub;
        }
        return y;
    }

    /** Adds the input at a play head, once per loop sample however fast the head moves. */
    void overdub (double pos, const Frame& in, int chans, double fade) noexcept
    {
        const int cell = juce::jlimit (0, loopSamples - 1, (int) pos);
        if (cell == st.lastCell)
            return;
        int from = cell;
        const int d = cell - st.lastCell;
        if (st.lastCell >= 0 && std::abs (d) <= 4)
            from = st.lastCell + (d > 0 ? 1 : -1);
        for (int i = from;; i += d > 0 ? 1 : -1)
        {
            for (int c = 0; c < chans; ++c)
            {
                auto& s = loop[c][(size_t) ((st.loopStart + i) & loopMask)];
                s = (float) softLimit ((double) s * fade + in[(size_t) c]);
            }
            if (i == cell)
                break;
        }
        st.lastCell = cell;
    }

    // ---- Burst
    Frame playBurst (int chans, const Params& p, double len, double start) noexcept
    {
        const double size = juce::jmax (64.0, len * p.stepFraction);
        st.stepAge += 1.0;
        if (st.stepAge >= size)
        {
            st.stepAge = 0.0;
            ++st.stepCount;
            // the pattern keeps its place underneath; playing over the threshold scrambles it
            st.seqIndex = (st.seqIndex + 1) % st.numSteps;
            int i = st.seqIndex;
            if (st.inEnv > p.burstTh && st.numSteps > 1)
                i = (st.lastStep + 1 + st.rng.pick (st.numSteps - 1)) % st.numSteps;
            st.lastStep = i;
            st.stepFrom = st.stepStart[i];
            st.stepLen = juce::jmax (64.0, st.stepStart[i + 1] - st.stepStart[i]);
        }
        const double n = juce::jmin (size, st.stepLen), release = juce::jmin (256.0, n * 0.25);
        if (st.stepAge >= n)
            return {};
        const double g = juce::jmin (1.0, st.stepAge / 32.0, (n - st.stepAge) / release);
        const double pos = wrapInto (st.stepFrom + st.stepAge, start, len);
        Frame y {};
        for (int c = 0; c < chans; ++c)
        {
            const double pan = p.spreadLoop ? ((st.stepCount + c) % 2 == 0 ? 1.0 : 0.3) : 1.0;
            y[(size_t) c] = g * pan * read (c, pos, start);
        }
        return y;
    }

    // ---- Radio
    Frame playRadio (int chans, const Params& p, double len, double start) noexcept
    {
        const auto& t = p.tuning;
        // the dial glides so a jump between stations doesn't click
        for (int s = 0; s < 5; ++s)
        {
            double target = s == t.station ? 1.0 - 0.35 * t.off : 0.0;
            if (s == t.neighbour && s != t.station)
                target = 0.65 * t.off;
            st.stationG[s] += 0.004 * (target - st.stationG[s]);
        }
        st.staticG += 0.004 * (t.off - st.staticG);

        advanceGrains (p, len, start);
        Frame y {};
        if (st.stationG[tape] > 1e-4)
            for (int c = 0; c < chans; ++c)
            {
                // SPREAD: the right side runs a touch behind
                const double pos = p.spreadLoop && c == 1 ? wrapInto (st.tapePos - 400.0, start, len) : wrapInto (st.tapePos, start, len);
                y[(size_t) c] += st.stationG[tape] * read (c, pos, start);
            }
        playGrains (y, chans, p, len, start);
        playOrchestral (y, chans, p, len, start);
        playDance (y, chans, p, len, start);

        if (st.staticG > 1e-4)
        {
            // off station: the signal flutters in and out under the static
            if (--st.flutterLeft <= 0)
            {
                st.flutterLeft = 200 + st.rng.pick (2400);
                st.flutterTo = st.rng.unit();
            }
            st.flutter += 0.01 * (st.flutterTo - st.flutter);
            const double noise = st.rng.next();
            st.hissLp += 0.35 * (noise - st.hissLp);
            st.hissHp += 0.02 * (st.hissLp - st.hissHp);
            const double hiss = 0.11 * st.staticG * st.staticG * (0.35 + 0.65 * st.flutter) * (st.hissLp - st.hissHp);
            for (int c = 0; c < chans; ++c)
                y[(size_t) c] = y[(size_t) c] * (1.0 - 0.75 * st.staticG * st.flutter) + hiss;
        }
        return y;
    }

    /** Ambient and Shoegaze are both clouds of four overlapping grains per layer: Ambient's
        follow a slow pointer, Shoegaze's three layers hover round chosen moments. */
    struct Grain { double pos = 0.0, age = 0.0, side = 0.0; bool active = false; };
    static constexpr int cloud = 4, layers = 4; // layer 0 = Ambient, 1..3 = Shoegaze

    void advanceGrains (const Params& p, double len, double start) noexcept
    {
        st.ambientPtr = wrapInto (st.ambientPtr + p.stretch, start, len);
        const double size = len / 8.0;
        st.grainSize = size;
        st.grainCount += 1.0;
        if (st.grainCount < size / cloud)
            return;
        st.grainCount = 0.0;
        st.grainNext = (st.grainNext + 1) % cloud;
        for (int l = 0; l < layers; ++l)
        {
            double centre = st.ambientPtr, wander = 0.25 * size * juce::jmin (1.0, 2.0 * (1.0 - p.stretch));
            if (l > 0)
            {
                static constexpr int offsets[] = { 0, 5, 10 }; // the layers stacked on the chosen moment
                const int m = (juce::roundToInt (p.momentPos * (numMoments - 1)) + offsets[l - 1]) % numMoments;
                centre = st.moment[m] - 0.25 * size;
                wander = 0.12 * size;
            }
            st.grains[l * cloud + st.grainNext] = { wrapInto (centre + wander * st.rng.next(), start, len), 0.0, st.rng.next(), true };
        }
    }

    void playGrains (Frame& y, int chans, const Params& p, double len, double start) noexcept
    {
        for (int i = 0; i < layers * cloud; ++i)
        {
            auto& g = st.grains[i];
            if (! g.active)
                continue;
            if (g.age >= st.grainSize)
            {
                g.active = false;
                continue;
            }
            const bool isAmbient = i < cloud;
            const double level = st.stationG[isAmbient ? ambient : shoegaze] * (isAmbient ? 0.65 : 0.5);
            if (level > 1e-4)
            {
                const double w = std::sin (pi * g.age / st.grainSize);
                for (int c = 0; c < chans; ++c)
                {
                    const double pan = p.spreadLoop ? 1.0 + (c == 0 ? -0.7 : 0.7) * g.side : 1.0;
                    y[(size_t) c] += level * w * w * pan * read (c, wrapInto (g.pos, start, len), start);
                }
            }
            g.pos += 1.0;
            g.age += 1.0;
        }
    }

    void playOrchestral (Frame& y, int chans, const Params& p, double len, double start) noexcept
    {
        static constexpr double speeds[maxVoices] = { 1.0, 0.5, 1.5, 2.0, -1.0, 0.75, -0.5, 1.0 };
        static constexpr double swell[maxVoices] = { 2.7, 1.9, 1.3, 1.1, 2.3, 1.7, 3.1, 0.9 }; // in loops
        const double g = st.stationG[orchestral];
        double power = 0.0;
        for (int v = 0; v < maxVoices; ++v)
        {
            auto& vg = st.voiceG[v];
            vg += 0.001 * ((v < p.voices ? 1.0 : 0.0) - vg);
            power += vg;
        }
        const double norm = 1.0 / std::sqrt (juce::jmax (1.0, 0.6 * power));
        for (int v = 0; v < maxVoices; ++v)
        {
            st.voiceLfo[v] += 1.0 / (swell[v] * len);
            if (st.voiceLfo[v] >= 1.0)
                st.voiceLfo[v] -= 1.0;
            if (g > 1e-4 && st.voiceG[v] > 1e-4)
            {
                // each player swells in and out on their own; the first never leaves completely
                const double s = std::sin (pi * st.voiceLfo[v] + 0.9 * (v + 1));
                const double a = g * norm * st.voiceG[v] * (v == 0 ? 0.55 + 0.45 * s * s : s * s);
                for (int c = 0; c < chans; ++c)
                {
                    const double pan = p.spreadLoop && v > 0 ? ((v + c) % 2 == 0 ? 1.25 : 0.4) : 1.0;
                    y[(size_t) c] += a * pan * read (c, wrapInto (st.voicePos[v], start, len), start);
                }
            }
            st.voicePos[v] = wrapInto (st.voicePos[v] + speeds[v], start, len);
        }
    }

    void playDance (Frame& y, int chans, const Params& p, double len, double start) noexcept
    {
        static constexpr double speeds[3] = { 0.5, 2.0, 1.0 };
        constexpr double fade = 128.0;
        st.danceAge += 1.0;
        if (st.danceAge >= p.rotation * len)
        {
            st.danceAge = 0.0;
            st.dancePrev = st.danceIndex;
            st.danceIndex = (st.danceIndex + 1) % 3;
        }
        const double g = st.stationG[dance], in = juce::jmin (1.0, st.danceAge / fade);
        for (int v = 0; v < 3; ++v)
        {
            const double a = g * (v == st.danceIndex ? in : (v == st.dancePrev ? 1.0 - in : 0.0));
            if (a > 1e-4)
                for (int c = 0; c < chans; ++c)
                {
                    const double pan = ! p.spreadLoop || v == 2 ? 1.0 : (v == c ? 1.25 : 0.4);
                    y[(size_t) c] += a * pan * read (c, wrapInto (st.dancePos[v], start, len), start);
                }
            st.dancePos[v] = wrapInto (st.dancePos[v] + speeds[v], start, len);
        }
    }

    // ---- Mask
    Frame playMask (int chans, const Params& p, double len, double start) noexcept
    {
        Frame plain {}, y {};
        for (int c = 0; c < chans; ++c)
            plain[(size_t) c] = read (c, st.transport, start);
        follow (st.loopEnv, peakOf (plain, chans), p);
        const bool on = st.loopEnv > p.maskTh * st.loopPeak;
        st.maskG += on ? juce::jmin (1.0 / 64.0, 1.0 - st.maskG) : -juce::jmin (1.0 / 512.0, st.maskG);

        // the pitch masks' two overlapping taps just behind the play head
        const double ratio = p.disguise == 0 ? 0.5 : 2.0;
        if (p.disguise == 0 || p.disguise == 4)
            st.maskShift.advance (ratio, st.transport, [&] (long long pos) noexcept
            {
                return loop[0][(size_t) ((st.loopStart + (int) wrapInto ((double) pos, start, len)) & loopMask)];
            });
        st.ring += 0.0171; // clock-relative, so CLOCK transposes it with the loop
        if (st.ring >= 1.0)
            st.ring -= 1.0;
        const bool hold = ++st.crushCount >= 20;
        if (hold)
            st.crushCount = 0;

        const double chunk = len / 16.0;
        const double into = std::fmod (st.transport - start, chunk);
        for (int c = 0; c < chans; ++c)
        {
            const double x = plain[(size_t) c];
            if (hold)
                st.crushed[c] = std::round (x / st.loopPeak * 12.0) / 12.0 * st.loopPeak;
            double m = 0.0;
            if (st.maskG > 0.0)
                switch (p.disguise)
                {
                    case 1: // backwards, a slice at a time
                    {
                        const double g = juce::jmin (1.0, into / 64.0, (chunk - into) / 64.0);
                        m = g * read (c, wrapInto (st.transport - 2.0 * into + chunk, start, len), start);
                        break;
                    }
                    case 2: m = 1.4 * x * std::sin (2.0 * pi * st.ring); break;
                    case 3: m = st.crushed[c]; break;
                    default:
                        for (int t = 0; t < 2; ++t)
                            m += st.maskShift.gain (t) * read (c, wrapInto (st.transport + st.maskShift.offset (t), start, len), start);
                        break;
                }
            // SPREAD: the mask leans to one side, the bare loop to the other
            const double maskPan = p.spreadLoop ? (c == 0 ? 1.0 : 0.5) : 1.0;
            const double bare = p.spreadLoop && c == 1 ? 0.5 * st.maskG : 0.0;
            y[(size_t) c] = x * (1.0 - st.maskG + bare) + maskPan * st.maskG * m;
        }
        return y;
    }

    //==========================================================================
    // Relay: the repeats are separate taps on a long recording, so each is as loud as the last.
    // The endless setting (and freeze) plays a line that recirculates whole.
    Frame playRelay (const Frame& x, int chans, const Params& p) noexcept
    {
        if (st.tapFade >= 1.0 && p.delay != st.tapB)
        {
            st.tapA = st.tapB;
            st.tapB = p.delay;
            st.tapFade = 0.0;
        }
        st.tapFade = juce::jmin (1.0, st.tapFade + 1.0 / 2048.0);
        const bool endless = p.freeze || p.repeats == 0;
        st.endless += juce::jlimit (-1.0 / 256.0, 1.0 / 256.0, (endless ? 1.0 : 0.0) - st.endless);
        for (int n = 1; n <= maxRepeats; ++n)
            st.repeatG[n - 1] += 0.004 * ((p.repeats == 0 || n <= p.repeats ? 1.0 : 0.0) - st.repeatG[n - 1]);

        auto tapSet = [&] (int c, int d)
        {
            double finite = 0.0;
            if (st.endless < 1.0)
                for (int n = 1; n <= maxRepeats; ++n)
                    if (st.repeatG[n - 1] > 1e-4)
                    {
                        const double pan = p.spreadWet ? ((n + c) % 2 == 1 ? 1.0 : 0.3) : 1.0;
                        finite += st.repeatG[n - 1] * pan * histScale * hist[(size_t) (c * histSize + ((st.histWrite - n * d) & (histSize - 1)))];
                    }
            return finite + st.endless * ((double) line[c][(size_t) ((st.histWrite - d) & (lineSize - 1))] - finite);
        };

        Frame y {};
        for (int c = 0; c < chans; ++c)
        {
            const double b = tapSet (c, st.tapB);
            y[(size_t) c] = st.tapFade >= 1.0 ? b : b + (1.0 - st.tapFade) * (tapSet (c, st.tapA) - b);
        }
        for (int c = 0; c < chans; ++c)
        {
            const double in = p.freeze ? 0.0 : x[(size_t) c];
            hist[(size_t) (c * histSize + (st.histWrite & (histSize - 1)))] = (juce::int16) juce::roundToInt (juce::jlimit (-32767.0, 32767.0, in / histScale));
            // spread: ping-pong, every pass swaps sides
            const bool swap = p.spreadWet && chans > 1;
            line[c][(size_t) (st.histWrite & (lineSize - 1))] = (float) softLimit (in * (swap && c == 1 ? 0.3 : 1.0) + y[(size_t) (swap ? 1 - c : c)]);
        }
        st.histWrite = (st.histWrite + 1) & (histSize - 1);
        return y;
    }

    //==========================================================================
    // Flip: up to four pitch-shifted copies, each a little later than the one before
    Frame playFlip (const Frame& x, int chans, const Params& p) noexcept
    {
        st.lag += 0.0004 * (p.lag - st.lag);

        // freeze recirculates the last stretch of input, long enough for the whole pattern
        double seam = 1.0;
        if (p.freeze)
        {
            if (st.frozenLen == 0)
            {
                st.frozenLen = juce::jlimit (16384, 98304, (int) (4.0 * p.lag));
                st.frozenAge = 0;
            }
            if (st.frozenAge < st.frozenLen)
            {
                seam = juce::jmin (1.0, st.frozenAge / 64.0, (st.frozenLen - 1 - st.frozenAge) / 64.0);
                ++st.frozenAge;
            }
        }
        else
            st.frozenLen = 0;

        const int w = st.flipWrite;
        for (int c = 0; c < chans; ++c)
            flipBuf[c][(size_t) w] = p.freeze ? (float) (seam * flipBuf[c][(size_t) ((w - st.frozenLen) & (flipSize - 1))]) : (float) x[(size_t) c];

        Frame y {};
        double power = 0.0;
        for (int v = 0; v < 4; ++v)
        {
            const bool on = v < p.harmony->count;
            st.noteG[v] += 0.002 * ((on ? 1.0 : 0.0) - st.noteG[v]);
            power += st.noteG[v];
            if (on)
                st.noteRatio[v] = std::exp2 (p.harmony->semis[(size_t) v] / 12.0);
        }
        const double norm = 1.0 / std::sqrt (juce::jmax (1.0, power));
        for (int v = 0; v < 4; ++v)
        {
            if (st.noteG[v] < 1e-4)
                continue;
            auto& shift = st.note[v];
            const double head = (double) (w + flipSize) - 2.0 - v * st.lag;
            shift.advance (st.noteRatio[v], head, [this] (long long pos) noexcept { return flipBuf[0][(size_t) (pos & (flipSize - 1))]; });
            for (int t = 0; t < 2; ++t)
            {
                const double a = norm * st.noteG[v] * shift.gain (t), pos = head + shift.offset (t);
                for (int c = 0; c < chans; ++c)
                {
                    const double pan = p.spreadWet ? ((v + c) % 2 == 0 ? 1.2 : 0.45) : 1.0;
                    y[(size_t) c] += a * pan * mood::readBuf (flipBuf[c].data(), flipSize - 1, pos);
                }
            }
        }
        st.flipWrite = (w + 1) & (flipSize - 1);
        return y;
    }

    //==========================================================================
    static constexpr double histScale = 4.0 / 32768.0;
    std::vector<float> loop[2], line[2], flipBuf[2];
    std::array<std::vector<float>, 2> crossBuf[2]; // per channel: looper, wet
    std::vector<juce::int16> hist;
    Soup soups[2];
    double lpA[2] {}, lpB[2] {}, prevIn[2] {}, outPrev[2] {}, outCur[2] {}, lastWet[2] {};

    struct State
    {
        double clock = 0.0, wetG = 0.0, loopG = 0.0, wetDuck = 0.0, loopDuck = 0.0;
        int wetMode = soup, loopMode = radio;
        double inEnv = 0.0, modFast = 0.0, modSlow = 0.0;
        int crossWrite = 0;
        // looper
        bool engaged = false, analyse = false;
        int loopWrite = 0, loopStart = 0, lastCell = -1, sinceAnalysis = 0;
        double transport = 0.0, tapePos = 0.0, loopPeak = 1.0e-4, analysedLen = loopSamples;
        Noise rng;
        // Burst
        int numSteps = 1, seqIndex = -1, lastStep = 0, stepCount = 0;
        double stepStart[maxSteps + 1] {}, stepAge = 0.0, stepFrom = 0.0, stepLen = loopSamples;
        // Radio
        double stationG[5] {}, staticG = 0.0, flutter = 0.0, flutterTo = 0.0, hissLp = 0.0, hissHp = 0.0;
        int flutterLeft = 0;
        double ambientPtr = 0.0, grainCount = 0.0, grainSize = 8192.0;
        int grainNext = 0;
        Grain grains[layers * cloud];
        double moment[numMoments] {};
        double voicePos[maxVoices] {}, voiceG[maxVoices] {}, voiceLfo[maxVoices] {};
        double dancePos[3] {}, danceAge = 0.0;
        int danceIndex = 2, dancePrev = 2;
        // Mask
        double loopEnv = 0.0, maskG = 0.0, ring = 0.0, crushed[2] {};
        int crushCount = 0;
        Shifter maskShift;
        // Relay
        int histWrite = 0, tapA = 16384, tapB = 16384;
        double tapFade = 1.0, endless = 0.0, repeatG[maxRepeats] {};
        // Flip
        int flipWrite = 0, frozenLen = 0, frozenAge = 0;
        double lag = 0.0, noteG[4] {}, noteRatio[4] { 1.0, 1.0, 1.0, 1.0 };
        Shifter note[4];
    };
    State st;
};

//==============================================================================
/** EQ and GLUE, end of chain, at the host's rate. */
struct Finish
{
    double lp[2] {}, hp[2] {}, dcX = 0.0, dcY = 0.0;
    double xPrev = 0.0, fPrev = 0.0;

    static double logCosh (double x) noexcept
    {
        const double a = std::abs (x);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
    }

    /** tanh with first-order antiderivative antialiasing. */
    double saturate (double x) noexcept
    {
        const double f = logCosh (x), d = x - xPrev;
        const double y = std::abs (d) < 1.0e-5 ? std::tanh (0.5 * (x + xPrev)) : (f - fPrev) / d;
        xPrev = x;
        fPrev = f;
        return y;
    }

    double process (double x, double lpA, double hpA, double glue, double drive) noexcept
    {
        for (auto& s : lp)
            x = s += lpA * (x - s);
        for (auto& s : hp)
        {
            s += hpA * (x - s);
            x -= s;
        }
        const double sat = saturate (drive * x);
        if (glue <= 0.0)
            return x;
        // makeup so a medium signal keeps its level as GLUE comes up
        double y = sat * 0.25 / std::tanh (0.25 * drive);
        const double wreck = juce::jmax (0.0, 2.0 * glue - 1.0);
        if (wreck > 0.0)
        {
            // past noon: rectified octave grit folded into the fuzz
            const double r = std::abs (y);
            dcY = r - dcX + 0.998 * dcY;
            dcX = r;
            y = y * (1.0 - 0.5 * wreck) + dcY * 1.1 * wreck;
        }
        const double in = juce::jmin (1.0, glue * 8.0);
        return x + in * (y - x);
    }
};

inline double glueDrive (float v) noexcept { return expMap (v, 1.0, 60.0); }
} // namespace badmood

class ChaseBlissBadMood final : public Pedal
{
public:
    /** The eleven controls on the face, then the hidden options. */
    enum Knob { timeK, mixK, lengthK, modifyWetK, clockK, modifyLoopK, wetModeK, routingK, loopModeK, wetSw, loopSw,
                crossK, balanceK, fadeK, eqK, glueK, blendK, syncK, spreadK, inputModK, numControls };

    static PedalInfo makeInfo()
    {
        // toggles lean left (0), middle, right (1), as printed under them
        auto threeWay = [] (const char* name, float def, std::array<juce::String, 3> names)
        {
            KnobSpec k { name, def, [names] (float v) { return names[(size_t) juce::jlimit (0, 2, juce::roundToInt (v * 2.0f))]; } };
            k.isSwitch = true;
            k.isThreeWay = true;
            k.positionNames = names;
            return k;
        };
        auto footswitch = [] (const char* name, float def, const char* held)
        {
            const juce::String heldText (held);
            KnobSpec k { name, def, [heldText] (float v) { return mood::switchHeld (v) ? heldText : juce::String (mood::switchOn (v) ? "On" : "Off"); } };
            k.isFootswitch = true;
            k.hasHold = true;
            return k;
        };
        auto selector = [] (const char* name, int def, std::vector<juce::String> names)
        {
            const int n = (int) names.size();
            KnobSpec k { name, rotaryValue (def, n), [names, n] (float v) { return names[(size_t) rotaryIndex (v, n)]; } };
            k.rotaryNames = names;
            return k;
        };
        auto centred = [] (const char* name, const char* left, const char* right)
        {
            const juce::String l (left), r (right);
            return KnobSpec { name, 0.5f, [l, r] (float v)
                              {
                                  const int n = juce::roundToInt ((v - 0.5f) * 200.0f);
                                  return n == 0 ? juce::String ("Even") : (n < 0 ? l : r) + " " + juce::String (std::abs (n)) + "%";
                              } };
        };
        return PedalInfo { "chaseblissbadmood", "Bad Mood", "Chase Bliss",
                           juce::Colour (0xffc8323c), juce::Colour (0xfffff8f5),
                           {
                               { "Time", 0.5f, formatPercent },
                               { "Mix", 0.5f, formatPercent },
                               { "Length", 0.69f, formatPercent }, // 1x forward on Radio's Tape station
                               { "Modify Wet", 0.4f, formatPercent },
                               { "Clock", 0.8f, mood::formatClock },
                               { "Modify Loop", 0.1f, formatPercent }, // tuned to Tape
                               threeWay ("Wet Mode", 0.0f, { "Soup", "Relay", "Flip" }),
                               threeWay ("Routing", 0.0f, { "In", "Loop+In", "Loop" }),
                               threeWay ("Loop Mode", 0.5f, { "Burst", "Radio", "Mask" }),
                               footswitch ("Wet", 0.5f, "Freeze"),
                               footswitch ("Loop", 0.0f, "Overdub"),
                               { "Cross", 0.0f, formatPercent },
                               centred ("Balance", "Wet", "Loop"),
                               { "Fade", 1.0f, [] (float v) { return v > 0.99f ? juce::String ("Never") : formatPercent (v); } },
                               centred ("EQ", "Darker", "Brighter"),
                               { "Glue", 0.17f, formatPercent },
                               { "Blend", 0.0f, formatPercent },
                               selector ("Sync", badmood::syncOff, { "Loop follows Time", "Off", "Time follows Loop" }),
                               selector ("Spread", 0, { "Off", "Wet", "Both", "Loop" }),
                               selector ("Input Mod", badmood::inputMods, { "Wet > Loop", "Input", "Loop > Wet" }),
                           } };
    }

    static int leftToRight (float v) noexcept { return juce::jlimit (0, 2, juce::roundToInt (v * 2.0f)); }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        reset();
    }

    void reset() override
    {
        engine.reset();
        finish[0] = finish[1] = {};
        anyOn = -1.0;
        smoothed = false;
        lastChans = 0;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace badmood;
        const int n = (int) block.getNumSamples();
        const int chans = juce::jmin ((int) block.getNumChannels(), numCh);
        if (chans == 2 && lastChans == 1)
            engine.copyLeftToRight();
        lastChans = chans;

        const double fc = mood::clockHz (k[clockK]);
        Params p;
        p.step = fc / fs;
        p.ramp = 1.0 / (0.008 * fc);
        p.envAtk = 1.0 - std::exp (-1.0 / (0.001 * fc));
        p.envRel = 1.0 - std::exp (-1.0 / (0.06 * fc));
        p.wetMode = leftToRight (k[wetModeK]);
        p.routing = leftToRight (k[routingK]);
        p.loopMode = leftToRight (k[loopModeK]);
        p.wetOn = mood::switchOn (k[wetSw]);
        p.freeze = mood::switchHeld (k[wetSw]);
        p.loopOn = mood::switchOn (k[loopSw]);
        p.overdub = mood::switchHeld (k[loopSw]);

        // knobs that glide
        const double target[] = { k[mixK], k[crossK], k[balanceK], k[eqK], k[glueK], k[blendK], k[modifyWetK] };
        static_assert (std::size (target) == numSmoothed);
        const double a = smoothed ? 1.0 - std::exp (-(double) n / (0.03 * fs)) : 1.0;
        smoothed = true;
        for (int i = 0; i < numSmoothed; ++i)
            sm[i] += a * (target[i] - sm[i]);

        // Wet channel
        const int sync = rotaryIndex (k[syncK], 3), spread = rotaryIndex (k[spreadK], 4);
        const double time = k[timeK];
        p.rt60Samples = expMap (k[timeK], 0.4, 30.0) * 64000.0;
        p.soupAttack = 1.0 - 0.7 * time;
        p.character = sm[6];
        if (sync == syncLoopToWet)
            p.loopLen = std::round (relayDelay (k[timeK]));
        const double timeSamples = sync == syncWetToLoop ? syncFraction (k[timeK]) * loopSamples : 0.0;
        p.delay = juce::roundToInt (sync == syncWetToLoop ? timeSamples : relayDelay (k[timeK]));
        p.repeats = relayRepeats (k[modifyWetK]);
        p.lag = sync == syncWetToLoop ? juce::jmin (24576.0, timeSamples) : flipLag (k[timeK]);
        p.harmony = &flipHarmony (k[modifyWetK]);

        // Micro-looper
        const float length = k[lengthK], modify = k[modifyLoopK];
        p.stepFraction = burstStep (length);
        p.burstTh = burstThreshold (modify);
        p.tuning = tune (modify);
        p.tapeSpeed = mood::tapeSpeed (length);
        p.stretch = ambientRate (length);
        p.voices = orchestralVoices (length);
        p.momentPos = length;
        p.rotation = dancePeriod (length);
        p.disguise = maskCharacter (length);
        p.maskTh = maskThreshold (modify);

        // Hidden options
        p.fade = k[fadeK] > 0.99f ? 1.0 : (double) k[fadeK];
        p.blend = sm[5];
        p.cross = sm[1] < 1.0e-3 ? 0.0 : sm[1];
        p.modSource = rotaryIndex (k[inputModK], 3);
        p.wetLevel = juce::jmin (1.0, 2.0 * (1.0 - sm[2]));
        p.loopLevel = juce::jmin (1.0, 2.0 * sm[2]);
        p.spreadWet = chans > 1 && (spread == 1 || spread == 2);
        p.spreadLoop = chans > 1 && (spread == 2 || spread == 3);

        const double tilt = sm[3] - 0.5, cut = juce::jmax (0.0, (std::abs (tilt) - 0.015) / 0.485);
        auto onePole = [this] (double hz) { return 1.0 - std::exp (-2.0 * mood::pi * hz / fs); };
        const double lpA = tilt < 0.0 && cut > 0.0 ? onePole (20000.0 * std::pow (350.0 / 20000.0, cut)) : 1.0;
        const double hpA = onePole (tilt > 0.0 ? 5.0 * std::pow (1500.0 / 5.0, cut) : 5.0);
        const double glue = sm[4] < 0.005 ? 0.0 : sm[4], drive = glueDrive ((float) sm[4]);

        const double dryMix = juce::jmin (1.0, 2.0 * (1.0 - sm[0])), wetMix = juce::jmin (1.0, 2.0 * sm[0]);
        const double outLp = onePole (juce::jmin (0.5 * fc, 0.45 * fs));
        const double onTarget = (p.wetOn || p.loopOn) ? 1.0 : 0.0, onStep = 1.0 / (0.01 * fs);
        if (anyOn < 0.0)
            anyOn = onTarget;

        for (int i = 0; i < n; ++i)
        {
            anyOn += juce::jlimit (-onStep, onStep, onTarget - anyOn);
            const double dryG = 1.0 - anyOn * (1.0 - dryMix);
            Frame x {};
            for (int c = 0; c < chans; ++c)
                x[(size_t) c] = block.getSample (c, i);
            const auto y = engine.process (x, chans, p, outLp);
            for (int c = 0; c < chans; ++c)
                block.setSample (c, i, (float) (dryG * x[(size_t) c]
                                                + anyOn * wetMix * finish[c].process (y[(size_t) c], lpA, hpA, glue, drive)));
        }
    }

    /** For tests. */
    const badmood::Engine& getEngine() const { return engine; }

private:
    static constexpr int numSmoothed = 7;
    double fs = 48000.0;
    int numCh = 2, lastChans = 0;
    badmood::Engine engine;
    badmood::Finish finish[2];
    double sm[numSmoothed] {};
    bool smoothed = false;
    double anyOn = -1.0;
};
} // namespace pe
