#pragma once

// Montreal Assembly Count to 5 (2017 manual, firmware 0.963): a continuous / 4 second /
// 8 second sampler. It's a digital pedal whose sound comes from closed firmware, so there's
// no schematic to follow and no recording to fit: this is a BEHAVIOURAL model of what the
// manual describes.
//
//  Mode 1 (M up): a buffer of fixed size is written all the time at a speed LEN B sets
//    (longer buffer = slower writes = lower fidelity), and read back by a read head at the
//    speed/direction DIR 1 sets. FBK feeds the read head back to the write head. Holding the
//    soft switch mutes the write head (the buffer loops); tapping it re-triggers the read head
//    at the DISTANCE behind the write head.
//  Mode 2 (M middle): hold the soft switch to sample up to 4 s, release to play it back as
//    slices: LEN S sets the slice length (CW short), RAND how randomly slice starts are chosen
//    (CCW = always from the beginning), DIR 1 the playback speed/direction. A new sample can be
//    recorded while the old one plays; it replaces it on release.
//  Mode 3 (M down): hold to sample up to 8 s, release to play it on read head 1 (DIR 1). Each
//    later hold overdubs onto the sample and brings in read head 2 (DIR 2), then 3 (DIR 3).
//    E picks how many heads play (up = 1, middle = 1 & 2, down = 1, 2 & 3).
//  In modes 2 and 3 a quick double tap stops and clears the sample.
//
// The Q switch's "held" layers on the real pedal (the same knobs reach a second set of values
// while Q is held up or down) are separate knobs here, so each can be automated:
//  FILTER / TEMPO: Mode 1 low pass on the feedback (Q down + DIR 1) | Mode 3 step tempo (Q up + DIR 1)
//  LFO / VARIANCE: Mode 1 LFO speed (Q down + LEN B)               | Mode 3 step variance (Q up + DIR 2)
//  DEPTH / HEADS:  Mode 1 LFO depth (Q down + FBK)                 | Mode 3 heads stepped (Q up + DIR 3)
//  DISTANCE:       Mode 1 read head distance (Q up + LEN B)
// and the Q switch itself picks the quantisation that tapping Q cycles through on the pedal
// (up = octaves, middle = free, down = semitones).
//
// Judgment calls (the manual doesn't say): DIR speed range 1/16x..2x each way, stopped at noon,
// 1x near 2:30 / 9:30; Mode 1 memory 65536 cells, LEN B 4 s..80 ms; LEN S 2 s..30 ms; the
// quantisation steps; LFO 0.05-12 Hz up to +/-12 semitones; step tempo 0.5-16 Hz, variance up
// to +/-12 semitones; the 12 kHz output filter; 5 ms slice crossfades; a tap is under 0.25 s,
// a double tap two taps within 0.6 s; overdubs line up with a 1x clock that runs over the
// first sample. Not modelled: Transcendence (here buffers survive LEN B changes, as in
// Transcendence, but are wiped when the mode changes, as in Normal), the expression jack,
// Mode 1's trigger threshold and Mode 3's per-head volumes (E or the Mix cover those).

#include "Pedal.h"

#include <cmath>
#include <limits>

namespace pe
{
namespace ct5
{
constexpr double pi = juce::MathConstants<double>::pi;

enum class Quant { free, semitones, octaves };

/** A DIR knob as a playback speed: negative is reverse, noon is stopped, the ends are 2x. */
inline double dirSpeed (float v, Quant q = Quant::free) noexcept
{
    const double d = 2.0 * v - 1.0, a = std::abs (d);
    if (a < 0.04)
        return 0.0;
    const double u = (a - 0.04) / 0.96;
    double oct = -4.0 + 5.0 * u;
    if (q == Quant::semitones)
        oct = std::round (oct * 12.0) / 12.0;
    else if (q == Quant::octaves)
        oct = std::round (oct);
    const double s = std::pow (2.0, juce::jlimit (-4.0, 1.0, oct)) * std::min (1.0, u / 0.1); // slows into the stop
    return d < 0.0 ? -s : s;
}

inline juce::String formatDir (float v)
{
    const auto s = dirSpeed (v);
    if (s == 0.0)
        return "Stop";
    return juce::String (s > 0.0 ? "Fwd " : "Rev ") + juce::String (std::abs (s), 2) + "x";
}

inline double lenBSeconds (float v) noexcept { return 4.0 * std::pow (0.08 / 4.0, (double) v); }   // CW short
inline double lenSSeconds (float v) noexcept { return 2.0 * std::pow (0.03 / 2.0, (double) v); }   // CW short
inline double feedbackGain (float v) noexcept { return 1.05 * (double) v; }
inline double filterHz (float v) noexcept { return 200.0 * std::pow (100.0, (double) v); }         // 200 Hz..20 kHz
inline double lfoHz (float v) noexcept { return 0.05 * std::pow (240.0, (double) v); }             // 0.05..12 Hz
inline double lfoSemis (float v) noexcept { return 12.0 * (double) v * (double) v; }
inline double stepHz (float v) noexcept { return 0.5 * std::pow (32.0, (double) v); }              // 0.5..16 Hz
inline double stepSemis (float v) noexcept { return 12.0 * (double) v; }
inline int stepHeads (float v) noexcept { return juce::jlimit (0, 3, (int) std::lround (v * 3.0)); }

inline juce::String seconds (double s)
{
    return s < 1.0 ? juce::String (juce::roundToInt (s * 1000.0)) + " ms" : juce::String (s, 2) + " s";
}

inline juce::String hz (double h)
{
    return h >= 1000.0 ? juce::String (h / 1000.0, 1) + "k" : juce::String (h, h < 10.0 ? 2 : 0);
}

/** Two-pole low pass (RBJ), one state per channel. */
struct LowPass
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};

    void set (double fc, double fs, double q = 0.7071) noexcept
    {
        fc = juce::jlimit (10.0, 0.45 * fs, fc);
        const double w = 2.0 * pi * fc / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (1.0 - cw) * 0.5 / a0;
        b1 = (1.0 - cw) / a0;
        b2 = b0;
        a1 = -2.0 * cw / a0;
        a2 = (1.0 - alpha) / a0;
    }
    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }
    double process (double x, int ch) noexcept
    {
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }
};

/** Cubic (Hermite) read of a circular buffer of length n at a fractional position in [0, n). */
inline double readAt (const float* b, int n, double pos) noexcept
{
    const int i = (int) pos;
    const double f = pos - (double) i;
    auto at = [b, n] (int k) { k %= n; if (k < 0) k += n; return (double) b[k]; };
    const double xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
    const double c1 = 0.5 * (x1 - xm1);
    const double c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
    const double c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

/** A head that has (nearly) stopped goes quiet instead of holding a level and ticking each time
    the write head passes under it. */
inline double motionGain (double speed) noexcept { return std::min (1.0, std::abs (speed) * 32.0); }

inline double wrap (double p, double n) noexcept
{
    if (p >= n || p < 0.0)
    {
        p = std::fmod (p, n);
        if (p < 0.0)
            p += n;
    }
    return p;
}
} // namespace ct5

class MontrealCountTo5 final : public Pedal
{
public:
    enum Knob { mix, dir1, knob2, knob3, modeSw, qSw, eSw, soft, layerA, layerB, layerC, distance };

    static PedalInfo makeInfo()
    {
        using namespace ct5;
        PedalInfo info { "mtlasmcountto5", "Count to 5", "Montreal Assembly",
                         juce::Colour (0xff3f8fd6), juce::Colour (0xff111316),
                         {
                             { "Mix", 0.5f, formatPercent },
                             { "Dir 1", 0.9f, formatDir },
                             { "Len B / Len S / Dir 2", 0.35f, [] (float v)
                               { return seconds (lenBSeconds (v)) + " | " + seconds (lenSSeconds (v)) + " | " + formatDir (v); } },
                             { "Fbk / Rand / Dir 3", 0.3f, [] (float v)
                               { return formatPercent (v) + " | " + formatPercent (v) + " | " + formatDir (v); } },
                             { "M", 1.0f, [] (float v) { return juce::String ("Mode ") + juce::String (modeOf (v)); } },
                             { "Q", 0.5f, [] (float v) { return v >= 0.75f ? juce::String ("Octaves") : v >= 0.25f ? juce::String ("Free") : juce::String ("Semitones"); } },
                             { "E", 0.0f, [] (float v) { return juce::String (headsAllowed (v)) + (headsAllowed (v) == 1 ? " head" : " heads"); } },
                             { "Soft", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Held" : "Up"); } },
                             { "Filter / Tempo", 1.0f, [] (float v) { return hz (filterHz (v)) + " Hz | " + hz (stepHz (v)) + " Hz"; } },
                             { "LFO / Variance", 0.4f, [] (float v) { return hz (lfoHz (v)) + " Hz | " + juce::String (stepSemis (v), 1) + " st"; } },
                             { "Depth / Heads", 0.0f, [] (float v) { return juce::String (lfoSemis (v), 1) + " st | " + juce::String (stepHeads (v)); } },
                             { "Distance", 0.5f, formatPercent },
                         } };
        for (auto k : { modeSw, qSw, eSw })
        {
            info.knobs[(size_t) k].isSwitch = true;
            info.knobs[(size_t) k].isThreeWay = true;
        }
        info.knobs[soft].isFootswitch = true;
        info.knobs[soft].isMomentary = true;
        return info;
    }

    /** M switch: up = Mode 1, middle = Mode 2, down = Mode 3. */
    static int modeOf (float v) noexcept { return v >= 0.75f ? 1 : v >= 0.25f ? 2 : 3; }
    /** E switch in Mode 3: up = head 1 only, middle = 1 & 2, down = all three. */
    static int headsAllowed (float v) noexcept { return v >= 0.75f ? 1 : v >= 0.25f ? 2 : 3; }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        maxRec = (int) std::ceil (8.0 * fs);
        for (int ch = 0; ch < 2; ++ch)
        {
            ring[ch].assign ((size_t) ringCells, 0.0f);
            bufA[ch].assign ((size_t) maxRec, 0.0f);
            bufB[ch].assign ((size_t) maxRec, 0.0f);
        }
        tapSamples = (int64_t) (0.25 * fs);
        doubleTapSamples = (int64_t) (0.6 * fs);
        fade = juce::jmax (8, (int) (0.005 * fs));
        glide = 1.0 - std::exp (-1.0 / (0.02 * fs));
        lenGlide = 1.0 - std::exp (-1.0 / (0.05 * fs));
        dcR = 1.0 - 2.0 * ct5::pi * 8.0 / fs;
        outLp.set (12000.0, fs);
        reset();
    }

    void reset() override
    {
        clearAll();
        mode = 0;
        held = false;
        now = 0;
        lastTapEnd = std::numeric_limits<int64_t>::min() / 2;
        lenLog = std::log (ct5::lenBSeconds (0.35f));
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace ct5;
        const int newMode = modeOf (k[modeSw]);
        if (newMode != mode)
        {
            clearAll(); // Normal mode: the sample is wiped between modes
            mode = newMode;
        }
        const auto quant = k[qSw] >= 0.75f ? Quant::octaves : k[qSw] >= 0.25f ? Quant::free : Quant::semitones;

        const bool press = k[soft] >= 0.5f;
        if (press && ! held)
            onPress();
        else if (! press && held)
            onRelease();
        held = press;

        // what the knobs ask for this block
        const double wetGain = std::sin (0.5 * pi * k[mix]), dryGain = std::cos (0.5 * pi * k[mix]);
        speedTarget[0] = dirSpeed (k[dir1], quant);
        speedTarget[1] = dirSpeed (k[knob2], mode == 3 ? quant : Quant::free);
        speedTarget[2] = dirSpeed (k[knob3], mode == 3 ? quant : Quant::free);
        const double lenTarget = std::log (lenBSeconds (k[knob2]));
        if (first)
        {
            for (int h = 0; h < 3; ++h)
                speed[h] = speedTarget[h];
            lenLog = lenTarget;
            first = false;
        }
        fbFilter.set (filterHz (k[layerA]), fs);
        const double fbk = feedbackGain (k[knob3]);
        const double lfoInc = lfoHz (k[layerB]) / fs, lfoDepth = lfoSemis (k[layerC]) / 12.0;
        const double sliceLen = lenSSeconds (k[knob2]) * fs;
        const double randAmount = k[knob3];
        const double stepInc = stepHz (k[layerA]) / fs, stepVar = stepSemis (k[layerB]);
        const int stepCount = stepHeads (k[layerC]);
        const int heads = std::min (headsRec, headsAllowed (k[eSw]));
        distanceFrac = k[distance];

        const auto channels = (int) juce::jmin ((size_t) numCh, block.getNumChannels());
        for (size_t i = 0; i < block.getNumSamples(); ++i, ++now)
        {
            double in[2] {}, wet[2] {};
            for (int ch = 0; ch < channels; ++ch)
                in[ch] = block.getSample (ch, (int) i);
            if (channels == 1)
                in[1] = in[0];

            for (int h = 0; h < 3; ++h)
                speed[h] += (speedTarget[h] * std::pow (2.0, stepOffset[h] / 12.0) - speed[h]) * glide;

            if (mode == 1)
                mode1Sample (in, wet, lenTarget, fbk, lfoInc, lfoDepth);
            else if (mode == 2)
                mode2Sample (in, wet, sliceLen, randAmount);
            else
                mode3Sample (in, wet, heads, stepInc, stepVar, stepCount, quant);

            for (int ch = 0; ch < channels; ++ch)
            {
                // DC block (a stopped head holds a level) and the converter's roll-off
                const double x = wet[ch];
                const double y = x - dcX[ch] + dcR * dcY[ch];
                dcX[ch] = x;
                dcY[ch] = y;
                const double w = outLp.process (y, ch);
                block.setSample (ch, (int) i, (float) (dryGain * in[ch] + wetGain * std::tanh (w)));
            }
        }
    }

    // ---- for tests ---------------------------------------------------------------
    int currentMode() const noexcept { return mode; }
    int recordedHeads() const noexcept { return headsRec; }
    double sampleSeconds() const noexcept { return (mode == 3 ? loopLen : sampleLen) / fs; }

private:
    static constexpr int ringCells = 65536;

    double fs = 48000.0;
    int numCh = 2, maxRec = 384000, fade = 240;
    int64_t now = 0, pressTime = 0, lastTapEnd = 0, tapSamples = 12000, doubleTapSamples = 28800;
    double glide = 0.001, lenGlide = 0.0004, dcR = 0.999;
    int mode = 0;
    bool held = false, first = true;
    juce::Random rng { 5 };

    double speedTarget[3] {}, speed[3] {}, stepOffset[3] {};
    double dcX[2] {}, dcY[2] {};
    ct5::LowPass outLp;

    // Mode 1
    std::vector<float> ring[2];
    ct5::LowPass pre, post, fbFilter;
    double lenLog = 0.0, writePhase = 0.0, readPos = 0.0, lfoPhase = 0.0, distanceFrac = 0.5;
    double lastRate = 0.0, lastPostHz = 0.0;
    int writeIdx = 0, frozenIdx = 0, ringLen = ringCells, coefCountdown = 0;
    bool frozen = false, needTrigger = true;

    // Modes 2 and 3: bufA / bufB swap in Mode 2; in Mode 3 bufA is the loop and bufB the overdub
    std::vector<float> bufA[2], bufB[2];
    bool playIsA = true, recording = false;
    int recLen = 0, sampleLen = 0;
    /** One slice; it keeps reading the buffer it started on, so a new sample takes over cleanly. */
    struct Voice { bool on = false, fromA = true; int bufLen = 0; double pos = 0.0, age = 0.0, length = 0.0; };
    Voice voices[2];
    int newest = 0;

    int loopLen = 0, headsRec = 0, loopClock = 0, layerStart = 0;
    double headPos[3] {}, stepPhase = 0.0;

    std::vector<float>* recBuf() noexcept { return mode == 3 ? (headsRec == 0 ? bufA : bufB) : (playIsA ? bufB : bufA); }

    void clearAll() noexcept
    {
        for (auto& r : ring)
            std::fill (r.begin(), r.end(), 0.0f);
        pre.reset();
        post.reset();
        fbFilter.reset();
        outLp.reset();
        writePhase = 0.0;
        writeIdx = 0;
        readPos = 0.0;
        frozen = false;
        needTrigger = true;
        lastRate = lastPostHz = 0.0;
        coefCountdown = 0;
        recording = false;
        recLen = sampleLen = loopLen = headsRec = loopClock = 0;
        for (auto& v : voices)
            v = {};
        for (int h = 0; h < 3; ++h)
            headPos[h] = stepOffset[h] = 0.0;
        stepPhase = 0.0;
        dcX[0] = dcX[1] = dcY[0] = dcY[1] = 0.0;
    }

    // ---- soft switch ---------------------------------------------------------------
    void onPress() noexcept
    {
        pressTime = now;
        if (mode == 1)
        {
            frozen = true; // mute the write head: the buffer loops
            frozenIdx = writeIdx;
            return;
        }
        recording = true;
        recLen = 0;
        layerStart = loopClock;
    }

    void onRelease() noexcept
    {
        const bool tap = now - pressTime < tapSamples;
        if (mode == 1)
        {
            frozen = false;
            if (tap)
                triggerReadHead();
            return;
        }
        if (tap)
        {
            recording = false; // a tap doesn't keep what it caught
            if (now - lastTapEnd < doubleTapSamples)
            {
                clearAll(); // double tap: stop and cancel the sample
                lastTapEnd = std::numeric_limits<int64_t>::min() / 2;
            }
            else
                lastTapEnd = now;
            return;
        }
        commitRecording();
    }

    void commitRecording() noexcept
    {
        if (! recording)
            return;
        recording = false;
        if (mode == 2)
        {
            if (recLen < 2 * fade)
                return;
            fadeEdges (recBuf(), recLen);
            playIsA = ! playIsA;
            sampleLen = recLen;
            voices[newest].length = std::min (voices[newest].length, voices[newest].age + fade); // fade the old sample out
            startSlice();
        }
        else if (headsRec == 0)
        {
            if (recLen < 2 * fade)
                return;
            fadeEdges (bufA, recLen);
            loopLen = recLen;
            headsRec = 1;
            loopClock = 0;
            for (int h = 0; h < 3; ++h)
                headPos[h] = speedTarget[h] < 0.0 ? (double) loopLen - 1.0 : 0.0;
        }
        else
        {
            // overdub: lay the take onto the loop from where it started, and bring in the next head
            const int n = std::min (recLen, loopLen);
            if (n < 2 * fade)
                return;
            fadeEdges (bufB, n);
            for (int ch = 0; ch < 2; ++ch)
                for (int j = 0; j < n; ++j)
                    bufA[ch][(size_t) ((layerStart + j) % loopLen)] += bufB[ch][(size_t) j];
            if (headsRec < 3)
            {
                headPos[headsRec] = headPos[0];
                ++headsRec;
            }
        }
    }

    void fadeEdges (std::vector<float>* b, int n) noexcept
    {
        const int f = std::min (fade, n / 2);
        for (int ch = 0; ch < 2; ++ch)
            for (int j = 0; j < f; ++j)
            {
                const auto g = (float) j / (float) f;
                b[ch][(size_t) j] *= g;
                b[ch][(size_t) (n - 1 - j)] *= g;
            }
    }

    // ---- Mode 1: the continuous sampler --------------------------------------------
    double seamWidth (double rate) const noexcept { return std::max (8.0, 0.004 * rate); }

    void triggerReadHead() noexcept
    {
        const auto rate = currentRate();
        const double d = std::max (2.0 * seamWidth (rate), distanceFrac * (double) ringLen);
        readPos = ct5::wrap ((double) writeIdx - d, (double) ringLen);
    }

    double currentRate() const noexcept
    {
        const double len = std::exp (lenLog);
        return len * fs <= (double) ringCells ? fs : (double) ringCells / len;
    }

    void mode1Sample (const double* in, double* wet, double lenTarget, double fbk, double lfoInc, double lfoDepth) noexcept
    {
        lenLog += (lenTarget - lenLog) * lenGlide;
        const double len = std::exp (lenLog);
        const double rate = currentRate();
        const int L = rate >= fs ? juce::jlimit (64, ringCells, (int) std::lround (len * fs)) : ringCells;
        if (L != ringLen)
        {
            ringLen = L;
            writeIdx %= L;
            frozenIdx %= L;
            readPos = ct5::wrap (readPos, (double) L);
        }
        if (needTrigger)
        {
            needTrigger = false;
            triggerReadHead(); // start the read head DISTANCE behind the write head
        }

        lfoPhase += lfoInc;
        if (lfoPhase >= 1.0)
            lfoPhase -= 1.0;
        const double sp = speed[0] * std::pow (2.0, lfoDepth * std::sin (2.0 * ct5::pi * lfoPhase));

        if (--coefCountdown <= 0)
        {
            coefCountdown = 32;
            if (std::abs (rate - lastRate) > 1.0)
            {
                pre.set (std::min (0.45 * rate, 20000.0), fs);
                lastRate = rate;
            }
            const double postHz = std::min (0.45 * rate * std::max (std::abs (sp), 0.25), 20000.0);
            if (std::abs (postHz - lastPostHz) > 10.0)
            {
                post.set (postHz, fs);
                lastPostHz = postHz;
            }
        }

        // the read head, faded out where it crosses the seam (the write head, or where it froze)
        const double seam = (double) (frozen ? frozenIdx : writeIdx);
        const double behind = ct5::wrap (seam - readPos, (double) ringLen);
        const double gap = std::min (behind, (double) ringLen - behind);
        const double seamGain = juce::jlimit (0.0, 1.0, gap / seamWidth (rate) - 0.5) * ct5::motionGain (sp);

        double fb[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            const double r = ct5::readAt (ring[ch].data(), ringLen, readPos) * seamGain;
            wet[ch] = post.process (r, ch);
            fb[ch] = fbFilter.process (r, ch);
        }
        readPos = ct5::wrap (readPos + sp * rate / fs, (double) ringLen);

        double w[2];
        for (int ch = 0; ch < 2; ++ch)
            w[ch] = std::tanh (pre.process (in[ch], ch) + fbk * fb[ch]);
        writePhase += rate / fs;
        while (writePhase >= 1.0)
        {
            writePhase -= 1.0;
            if (! frozen)
                for (int ch = 0; ch < 2; ++ch)
                    ring[ch][(size_t) writeIdx] = (float) w[ch];
            writeIdx = (writeIdx + 1) % ringLen;
        }
    }

    // ---- Mode 2: the 4 second slicing sampler ---------------------------------------
    void record (const double* in, int limit) noexcept
    {
        if (! recording)
            return;
        auto* b = recBuf();
        for (int ch = 0; ch < 2; ++ch)
            b[ch][(size_t) recLen] = (float) in[ch];
        if (++recLen >= limit)
            commitRecording(); // full: playback starts as if released
    }

    void startSlice() noexcept
    {
        if (sampleLen <= 0)
            return;
        const auto lengthNow = sliceLength;
        const auto start = (double) rng.nextFloat() * randNow * (double) sampleLen;
        auto& v = voices[newest = 1 - newest];
        v.on = true;
        v.fromA = playIsA;
        v.bufLen = sampleLen;
        v.age = 0.0;
        v.length = std::max (lengthNow, 3.0 * fade);
        v.pos = speed[0] < 0.0 ? ct5::wrap ((double) sampleLen - 1.0 - start, (double) sampleLen) : start;
    }

    double sliceLength = 48000.0, randNow = 0.0;

    void mode2Sample (const double* in, double* wet, double sliceLen, double rand) noexcept
    {
        sliceLength = sliceLen;
        randNow = rand;
        record (in, (int) std::min ((double) maxRec, 4.0 * fs));
        if (sampleLen <= 0)
            return;
        if (! voices[newest].on || voices[newest].age >= voices[newest].length - fade)
            startSlice();
        for (auto& v : voices)
        {
            if (! v.on)
                continue;
            const auto* b = v.fromA ? bufA : bufB;
            const double env = std::min ({ 1.0, v.age / fade, (v.length - v.age) / fade }) * ct5::motionGain (speed[0]);
            for (int ch = 0; ch < 2; ++ch)
                wet[ch] += env * ct5::readAt (b[ch].data(), v.bufLen, v.pos);
            v.pos = ct5::wrap (v.pos + speed[0], (double) v.bufLen);
            if (++v.age >= v.length)
                v.on = false;
        }
    }

    // ---- Mode 3: the 8 second, three head sampler -----------------------------------
    void mode3Sample (const double* in, double* wet, int heads, double stepInc, double stepVar, int stepCount, ct5::Quant q) noexcept
    {
        record (in, headsRec == 0 ? maxRec : std::max (1, loopLen));
        if (headsRec == 0)
            return;

        // step modulation: every beat, the stepped heads jump to a new random pitch
        stepPhase += stepInc;
        if (stepPhase >= 1.0)
        {
            stepPhase -= 1.0;
            for (int h = 0; h < 3; ++h)
            {
                double st = h < stepCount ? (2.0 * rng.nextDouble() - 1.0) * stepVar : 0.0;
                if (q == ct5::Quant::semitones)
                    st = std::round (st);
                else if (q == ct5::Quant::octaves)
                    st = 12.0 * std::round (st / 12.0);
                stepOffset[h] = st;
            }
        }
        if (stepCount == 0)
            stepOffset[0] = stepOffset[1] = stepOffset[2] = 0.0;

        for (int h = 0; h < heads; ++h)
        {
            const double g = ct5::motionGain (speed[h]);
            for (int ch = 0; ch < 2; ++ch)
                wet[ch] += g * ct5::readAt (bufA[ch].data(), loopLen, headPos[h]);
            headPos[h] = ct5::wrap (headPos[h] + speed[h], (double) loopLen);
        }
        for (int h = heads; h < headsRec; ++h) // heads E has switched off keep their place
            headPos[h] = ct5::wrap (headPos[h] + speed[h], (double) loopLen);
        loopClock = (loopClock + 1) % loopLen;
    }
};
} // namespace pe
