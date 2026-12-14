#pragma once

// Chase Bliss MOOD MKII: a two-channel "granular micro-looper / delay". It's a digital pedal:
// its sound is firmware, Chase Bliss publish no schematic and the user has no recordings, so
// this is a behavioural model built from the MKII manual alone.
//
// What the manual fixes:
//  - CLOCK sets one sample rate for the whole pedal, in musical (harmonised) steps; 64k -> 32k
//    halves the micro-loop's speed and the wet effects' time. Low settings alias ("computer
//    noises"). The micro-loop's length is a fixed number of samples, so it's set by CLOCK too.
//  - Wet channel (left footswitch; hold = freeze): Reverb (TIME = decay and size together,
//    MODIFY = smear: min = a multi-tap echo cluster, max = reverb), Delay (TIME = delay time,
//    changes crossfade with no pitch bend; MODIFY = feedback, stable and looping at max), Slip
//    (continuously resamples the input and plays it back; TIME = sampling size, small = pitch
//    shifter, large = phrases that follow behind; MODIFY = speed and direction in semitone steps,
//    2x reverse .. neutral .. 2x forward).
//  - Micro-looper (right footswitch; tap = record <-> play, hold = overdub): always listening while
//    bypassed (records the input plus the wet channel's output), engaging it loops what was just
//    played; bypassing again starts replacing the loop. Overdubs record the clean input only.
//    Env (LENGTH = slice size, MODIFY = detector sensitivity: while the input is above threshold the
//    current slice repeats), Tape (LENGTH = loop length, shorter CCW; MODIFY = speed in octave
//    steps 4x/2x/1x/0.5x reverse | 0.5x/1x/2x/4x forward), Stretch (LENGTH = slice size, MODIFY =
//    progress speed and direction: noon frozen, the ends no stretch, reverse CCW).
//  - ROUTING (only when both channels are on): IN = the wet channel processes only the input and the
//    loop plays direct; IN + LOOP = both go through the wet channel; LOOP = only the loop does.
//    Loops routed through the wet channel become 100% wet.
//  - MIX blends the input with both channels. Hidden TONE is a hi-cut on the wet algorithms.
//
// CLOCK's steps are printed round the knob (photo of an MK1): 2k 3k 4k 6k 8k 12k 16k 24k 32k 48k 64k.
// Judgment calls (the manual gives no numbers): a 131072-sample loop (2.0 s at 64k,
// 4.1 s at 32k, 65 s at 2k); the wet channel's buffers (delay 1024..65536 clock samples = 16 ms ..
// 1 s at 64k); a 4-line FDN for Reverb with RT60 0.4..20 s and line lengths x0.3..x3; Slip sampling
// 128..32768 clock samples with a half-period crossfade, noon = 1x forward; the Env detector
// threshold -6..-80 dBFS; Tape LENGTH down to 1/64 of the loop; Env/Stretch slices 1/512 .. all of
// the loop. No anti-alias filter in front of the "ADC" (that's the aliasing); a 2-pole filter at
// half the clock after the "DAC". Not modelled: Spread / MISO (each channel is processed on its own),
// Classic mode, the presets toggle (use the plugin's presets), ramping/expression (automate the
// knobs instead), Sync, Fade, Direct micro-loop, Level balance, Trails, Latch, No Dub, Smooth clock.

#include "Pedal.h"

#include <cmath>
#include <vector>

namespace pe
{
namespace mood
{
constexpr double pi = juce::MathConstants<double>::pi;

constexpr int loopSamples = 1 << 17;   // micro-loop length, in clock samples
constexpr int delaySize = 1 << 16;     // Delay mode buffer
constexpr int slipSize = 1 << 17;      // Slip mode buffer
constexpr int fdnSize = 1 << 14;       // each reverb line
constexpr int apSize = 1 << 11;        // reverb allpasses

/** The CLOCK knob's sample rate: the 11 steps printed round the knob on the pedal, in octaves
    and fifths, 2k fully CCW up to 64k fully CW. */
constexpr int clockPositions = 11;
inline double clockHz (float v) noexcept
{
    static constexpr double rates[clockPositions] = { 2000, 3000, 4000, 6000, 8000, 12000, 16000, 24000, 32000, 48000, 64000 };
    return rates[juce::roundToInt (juce::jlimit (0.0f, 1.0f, v) * (float) (clockPositions - 1))];
}

/** Footswitch values: 0 = off, 0.5 = on, 1 = on and held (freeze / overdub). */
inline bool switchOn (float v) noexcept { return v >= 0.25f; }
inline bool switchHeld (float v) noexcept { return v >= 0.75f; }

inline double expMap (float v, double lo, double hi) noexcept
{
    return lo * std::pow (hi / lo, (double) juce::jlimit (0.0f, 1.0f, v));
}

// ---- Wet channel mappings
inline double reverbSize (float time) noexcept { return expMap (time, 0.3, 3.0); }
inline double reverbRt60 (float time) noexcept { return expMap (time, 0.4, 20.0); } // seconds at a 64k clock
inline double delaySamplesFor (float time) noexcept { return expMap (time, 1024.0, (double) delaySize - 64.0); }
inline double slipPeriod (float time) noexcept { return expMap (time, 128.0, 32768.0); }

/** Slip MODIFY: reverse 2x (CCW) .. reverse 1x just left of noon, 1x forward at noon, up to 2x
    forward (CW), in semitone steps. */
inline double slipSpeed (float v) noexcept
{
    const double d = (double) v - 0.5;
    if (std::abs (d) < 0.02)
        return 1.0;
    const double semis = std::round (juce::jmin (1.0, (std::abs (d) - 0.02) / 0.48) * 12.0);
    const double s = std::pow (2.0, semis / 12.0);
    return d < 0.0 ? -s : s;
}

// ---- Micro-looper mappings
/** Tape MODIFY: eight zones, 4x/2x/1x/0.5x reverse then 0.5x/1x/2x/4x forward. */
inline double tapeSpeed (float v) noexcept
{
    static constexpr double speeds[] = { -4.0, -2.0, -1.0, -0.5, 0.5, 1.0, 2.0, 4.0 };
    return speeds[juce::jlimit (0, 7, (int) (v * 8.0f))];
}
inline double tapeLength (float v) noexcept { return expMap (v, loopSamples / 64.0, (double) loopSamples); }
inline double sliceLength (float v) noexcept { return expMap (v, loopSamples / 512.0, (double) loopSamples); }
inline double envThreshold (float v) noexcept { return std::pow (10.0, (-6.0 - 74.0 * (double) juce::jlimit (0.0f, 1.0f, v)) / 20.0); }

/** Stretch MODIFY: -1 (reverse, no stretch) .. 0 at noon (frozen) .. +1 (no stretch). */
inline double stretchRate (float v) noexcept
{
    const double d = 2.0 * ((double) v - 0.5);
    return (d < 0.0 ? -1.0 : 1.0) * std::pow (std::abs (d), 1.5);
}

/** Hidden TONE option: a hi-cut, fully open at max. */
inline double toneHz (float v) noexcept { return expMap (v, 1000.0, 20000.0); }

inline juce::String formatClock (float v)
{
    const double f = clockHz (v);
    return juce::String (juce::roundToInt (f / 1000.0)) + " kHz";
}

inline juce::String formatSeconds (double s)
{
    return s < 1.0 ? juce::String (juce::roundToInt (s * 1000.0)) + " ms" : juce::String (s, 2) + " s";
}

/** Linear-interpolated read of a power-of-two circular buffer. */
inline double readBuf (const float* buf, int mask, double pos) noexcept
{
    const double fl = std::floor (pos);
    const int i = (int) fl;
    const double f = pos - fl;
    return (1.0 - f) * (double) buf[i & mask] + f * (double) buf[(i + 1) & mask];
}

/** Linear in the middle, rounding off towards +/-1.2: keeps feedback at 1 stable without
    colouring normal levels. */
inline double softLimit (double x) noexcept
{
    const double a = std::abs (x);
    if (a <= 0.7)
        return x;
    return (x < 0.0 ? -1.0 : 1.0) * (0.7 + 0.5 * std::tanh ((a - 0.7) / 0.5));
}

struct Params
{
    double step = 1.0;          // clock / host rate
    int wetMode = 0;            // 0 Reverb, 1 Delay, 2 Slip
    int loopMode = 1;           // 0 Env, 1 Tape, 2 Stretch
    int routing = 0;            // 0 In, 1 In + Loop, 2 Loop
    bool wetOn = false, freeze = false, loopOn = false, overdub = false;
    double size = 1.0, rt60Samples = 64000.0, smear = 0.5;
    double delaySamples = 16000.0, feedback = 0.4;
    double slipPeriod = 4096.0, slipSpeed = 1.0;
    double tapeSpeed = 1.0, tapeLen = loopSamples, slice = 4096.0, stretchRate = 1.0;
    bool envGate = false;
    double toneA = 1.0;         // one-pole coefficient at the clock rate
    double rampPerTick = 0.01;  // channel on/off ramps
};

/** Everything that runs at the MOOD's own clock, for one audio channel. */
class MoodCore
{
public:
    MoodCore()
        : loop ((size_t) loopSamples, 0.0f), delayBuf ((size_t) delaySize, 0.0f), slipBuf ((size_t) slipSize, 0.0f),
          fdn ((size_t) (4 * fdnSize), 0.0f), aps ((size_t) (8 * apSize), 0.0f)
    {
    }

    void reset() noexcept
    {
        std::fill (loop.begin(), loop.end(), 0.0f);
        std::fill (delayBuf.begin(), delayBuf.end(), 0.0f);
        std::fill (slipBuf.begin(), slipBuf.end(), 0.0f);
        std::fill (fdn.begin(), fdn.end(), 0.0f);
        std::fill (aps.begin(), aps.end(), 0.0f);
        phase = prevIn = outPrev = outCur = 0.0;
        lpA = lpB = 0.0;
        loopWrite = loopStart = 0;
        loopEngaged = false;
        playPos = 0.0;
        fadePos = 0.0;
        fadeLeft = 0;
        sliceStart = -1.0;
        grainCount = 0.0;
        grains[0] = grains[1] = {};
        ptr = 0.0;
        delayWrite = 0;
        tapA = tapB = 16000.0;
        xfade = 1.0;
        slipWrite = 0;
        slipCount = 1e9;
        heads[0] = heads[1] = {};
        curHead = 0;
        fdnWrite = 0;
        std::fill (std::begin (fdnLen), std::end (fdnLen), 0.0);
        std::fill (std::begin (fdnFrac), std::end (fdnFrac), 0.0);
        std::fill (std::begin (apWrite), std::end (apWrite), 0);
        lfo = 0.0;
        toneState = 0.0;
        wetG = loopG = 0.0;
        loopWasOn = false;
    }

    /** One host sample in, the MOOD's channel output (wet + loop, no dry) out. */
    double process (double x, const Params& p, double outLpCoeff) noexcept
    {
        phase += p.step;
        while (phase >= 1.0)
        {
            phase -= 1.0;
            const double t = 1.0 - phase / p.step;
            outPrev = outCur;
            outCur = tick (prevIn + (x - prevIn) * juce::jlimit (0.0, 1.0, t), p);
        }
        prevIn = x;
        // DAC: a first-order hold, then a 2-pole smoothing filter near half the clock
        const double held = outPrev + (outCur - outPrev) * juce::jlimit (0.0, 1.0, phase);
        lpA += outLpCoeff * (held - lpA);
        lpB += outLpCoeff * (lpA - lpB);
        return lpB;
    }

    bool isLoopEngaged() const noexcept { return loopEngaged; }
    /** Where the loop's play head is, 0..1 (tests / display). */
    double loopPhase() const noexcept { return playPos / (double) loopSamples; }

private:
    //==========================================================================
    double tick (double in, const Params& p) noexcept
    {
        // channel on/off ramps
        wetG += juce::jlimit (-p.rampPerTick, p.rampPerTick, (p.wetOn ? 1.0 : 0.0) - wetG);
        loopG += juce::jlimit (-p.rampPerTick, p.rampPerTick, (p.loopOn ? 1.0 : 0.0) - loopG);

        if (p.loopOn && ! loopWasOn)
            engageLoop();
        if (! p.loopOn && loopWasOn)
            loopEngaged = false; // back to always-listening: overwrite from the oldest sample on
        loopWasOn = p.loopOn;

        const double loopOut = loopEngaged ? playLoop (in, p) : 0.0;

        // routing
        double wetIn = in, direct = loopG * loopOut;
        if (p.routing == 1)
        {
            wetIn = in + loopG * loopOut;
            direct = loopG * (1.0 - wetG) * loopOut;
        }
        else if (p.routing == 2)
        {
            wetIn = in * (1.0 - loopG) + loopG * loopOut;
            direct = loopG * (1.0 - wetG) * loopOut;
        }

        double wet = 0.0;
        switch (p.wetMode)
        {
            case 0: wet = reverb (wetIn * wetG, p); break;
            case 1: wet = delay (wetIn * wetG, p); break;
            default: wet = slip (wetIn * wetG, p); break;
        }
        toneState += p.toneA * (wet - toneState);
        const double wetOut = wetG * toneState;

        // always listening while the looper is bypassed: input plus the wet channel
        if (! loopEngaged)
        {
            loop[(size_t) loopWrite] = (float) softLimit (in + wetOut);
            loopWrite = (loopWrite + 1) & (loopSamples - 1);
        }

        return direct + wetOut;
    }

    //==========================================================================
    // Micro-looper
    void engageLoop() noexcept
    {
        loopEngaged = true;
        loopStart = loopWrite; // the oldest sample: the loop is the last loopSamples played
        playPos = 0.0;
        fadeLeft = 0;
        sliceStart = -1.0;
        ptr = 0.0;
        grainCount = 0.0;
        grains[0] = { 0.0, 0.0, 1.0, true };
        grains[1] = {};
    }

    double readLoop (double pos) const noexcept
    {
        return readBuf (loop.data(), loopSamples - 1, (double) loopStart + pos);
    }

    static double wrap (double pos, double len) noexcept
    {
        pos = std::fmod (pos, len);
        return pos < 0.0 ? pos + len : pos;
    }

    /** Jumps the play head, crossfading from where it was over 64 clock samples. */
    void jump (double to, double speed) noexcept
    {
        fadePos = playPos;
        fadeSpeed = speed;
        fadeLeft = fadeLen;
        playPos = to;
    }

    double withFade (double y) noexcept
    {
        if (fadeLeft <= 0)
            return y;
        const double g = (double) fadeLeft / (double) fadeLen;
        const double old = readLoop (wrap (fadePos, (double) loopSamples));
        fadePos += fadeSpeed;
        --fadeLeft;
        return y * (1.0 - g) + old * g;
    }

    double playLoop (double in, const Params& p) noexcept
    {
        const double n = (double) loopSamples;
        double y = 0.0;
        if (p.loopMode == 1) // Tape
        {
            const double len = juce::jlimit (64.0, n, p.tapeLen);
            if (playPos >= len || playPos < 0.0)
                playPos = wrap (playPos, len);
            y = withFade (readLoop (playPos));
            overdubAt (playPos, in, p);
            playPos += p.tapeSpeed;
            if (playPos >= len || playPos < 0.0)
                jump (wrap (playPos, len), p.tapeSpeed);
        }
        else if (p.loopMode == 0) // Env: the current slice repeats while the input is loud
        {
            const double slice = juce::jlimit (64.0, n, p.slice);
            if (p.envGate && sliceStart < 0.0)
                sliceStart = std::floor (playPos / slice) * slice;
            if (! p.envGate)
                sliceStart = -1.0;
            y = withFade (readLoop (playPos));
            overdubAt (playPos, in, p);
            playPos += 1.0;
            if (sliceStart >= 0.0 && playPos >= sliceStart + slice)
                jump (sliceStart, 1.0);
            if (playPos >= n)
                jump (playPos - n, 1.0);
        }
        else // Stretch: overlapping Hann grains read at 1x from a pointer moving at the stretch rate
        {
            const double g = juce::jlimit (64.0, n, p.slice), hop = 0.5 * g;
            const double dir = p.stretchRate < 0.0 ? -1.0 : 1.0;
            grainCount += 1.0;
            if (grainCount >= hop)
            {
                grainCount -= hop;
                auto& gr = grains[nextGrain];
                gr = { ptr, 0.0, dir, true };
                nextGrain ^= 1;
            }
            for (auto& gr : grains)
            {
                if (! gr.active)
                    continue;
                const double w = std::sin (pi * gr.age / g);
                y += w * w * readLoop (wrap (gr.pos, n));
                gr.pos += gr.dir;
                gr.age += 1.0;
                if (gr.age >= g)
                    gr.active = false;
            }
            playPos = wrap (ptr, n);
            overdubAt (playPos, in, p);
            ptr = wrap (ptr + p.stretchRate, n);
        }
        return y;
    }

    void overdubAt (double pos, double in, const Params& p) noexcept
    {
        if (! p.overdub)
            return;
        auto& s = loop[(size_t) (((int) pos + loopStart) & (loopSamples - 1))];
        s = (float) softLimit ((double) s + in);
    }

    //==========================================================================
    // Wet channel: Reverb
    double reverb (double x, const Params& p) noexcept
    {
        static constexpr double baseLen[4] = { 2903.0, 3517.0, 4211.0, 4831.0 };
        static constexpr int apLen[8] = { 142, 107, 379, 277, 1021, 1327, 863, 1153 }; // 4 input, 4 in-loop
        lfo += 0.4 / 64000.0;
        if (lfo >= 1.0) lfo -= 1.0;

        // input diffusion: smear 0 leaves the taps discrete
        const double gIn = 0.65 * p.smear, gLoop = 0.5 * p.smear;
        double d = p.freeze ? 0.0 : x;
        for (int i = 0; i < 4; ++i)
            d = allpass (i, apLen[i], gIn, d);

        double out[4], sum = 0.0;
        for (int i = 0; i < 4; ++i)
        {
            // line lengths glide to the TIME setting (moving it bends the trails)
            const double target = baseLen[i] * p.size + 6.0 * std::sin (2.0 * pi * (lfo + 0.25 * i));
            if (fdnLen[i] <= 0.0)
                fdnLen[i] = target;
            fdnLen[i] += 0.0005 * (target - fdnLen[i]);
            // first-order allpass fractional delay (lossless, so a frozen pad keeps its top end)
            const double len = juce::jlimit (8.0, fdnSize - 4.0, fdnLen[i]);
            const int whole = (int) std::floor (len - 0.5);
            const double frac = len - (double) whole; // 0.5 .. 1.5
            const double c = (1.0 - frac) / (1.0 + frac);
            const float* line = fdn.data() + i * fdnSize;
            const double xa = (double) line[(fdnWrite - whole) & (fdnSize - 1)];
            const double xb = (double) line[(fdnWrite - whole - 1) & (fdnSize - 1)];
            fdnFrac[i] = c * xa + xb - c * fdnFrac[i];
            out[i] = fdnFrac[i];
            out[i] = allpass (4 + i, apLen[4 + i], gLoop, out[i]);
            sum += out[i];
        }
        // Hadamard feedback, decay per line from RT60 (frozen: lossless)
        const double h[4] = { out[0] + out[1] + out[2] + out[3], out[0] - out[1] + out[2] - out[3],
                              out[0] + out[1] - out[2] - out[3], out[0] - out[1] - out[2] + out[3] };
        for (int i = 0; i < 4; ++i)
        {
            const double g = p.freeze ? 1.0 : std::pow (10.0, -3.0 * fdnLen[i] / p.rt60Samples);
            fdn[(size_t) (i * fdnSize + fdnWrite)] = (float) softLimit (0.5 * g * h[i] + d * (i % 2 == 0 ? 0.2 : -0.2));
        }
        fdnWrite = (fdnWrite + 1) & (fdnSize - 1);
        return 1.5 * sum; // lines run at a low level so the limiter stays out of a frozen pad
    }

    double allpass (int i, int len, double g, double x) noexcept
    {
        float* b = aps.data() + i * apSize;
        const double delayed = (double) b[(apWrite[i] - len) & (apSize - 1)];
        const double v = x + g * delayed;
        b[apWrite[i]] = (float) v;
        apWrite[i] = (apWrite[i] + 1) & (apSize - 1);
        return delayed - g * v;
    }

    //==========================================================================
    // Wet channel: Delay (time changes crossfade between two taps: no pitch bend)
    double delay (double x, const Params& p) noexcept
    {
        if (xfade >= 1.0 && std::abs (p.delaySamples - tapB) > 0.002 * tapB)
        {
            tapA = tapB;
            tapB = p.delaySamples;
            xfade = 0.0;
        }
        const double a = readBuf (delayBuf.data(), delaySize - 1, (double) delayWrite - tapA);
        const double b = readBuf (delayBuf.data(), delaySize - 1, (double) delayWrite - tapB);
        const double y = xfade >= 1.0 ? b : a + (b - a) * xfade;
        xfade = juce::jmin (1.0, xfade + 1.0 / 2048.0);
        const double fb = p.freeze ? 1.0 : p.feedback;
        delayBuf[(size_t) delayWrite] = (float) softLimit ((p.freeze ? 0.0 : x) + fb * y);
        delayWrite = (delayWrite + 1) & (delaySize - 1);
        return y;
    }

    //==========================================================================
    // Wet channel: Slip (restarts a playback head at the write head every period)
    double slip (double x, const Params& p) noexcept
    {
        const double period = p.slipPeriod, fade = 0.5 * period, s = p.slipSpeed;
        if (! p.freeze)
        {
            slipBuf[(size_t) slipWrite] = (float) x;
            slipWrite = (slipWrite + 1) & (slipSize - 1);
        }
        slipCount += 1.0;
        if (slipCount >= period)
        {
            slipCount = 0.0;
            curHead ^= 1;
            const double lead = 2.0 + juce::jmax (0.0, s - 1.0) * (period + fade);
            heads[curHead] = { (double) slipWrite - lead, s, 0.0, true };
        }
        double y = 0.0;
        for (int h = 0; h < 2; ++h)
        {
            auto& hd = heads[h];
            if (! hd.active)
                continue;
            // fades in over `fade`, holds, then the other head takes over and this one fades out
            double g = 1.0;
            if (h == curHead)
                g = hd.age < fade ? std::sin (0.5 * pi * hd.age / fade) : 1.0;
            else
            {
                const double out = slipCount / fade;
                g = out >= 1.0 ? 0.0 : std::cos (0.5 * pi * out);
                if (out >= 1.0)
                    hd.active = false;
            }
            y += g * g * readBuf (slipBuf.data(), slipSize - 1, hd.pos);
            hd.pos += hd.speed;
            hd.age += 1.0;
        }
        return y;
    }

    //==========================================================================
    std::vector<float> loop, delayBuf, slipBuf, fdn, aps;
    double phase = 0.0, prevIn = 0.0, outPrev = 0.0, outCur = 0.0, lpA = 0.0, lpB = 0.0;

    // looper
    int loopWrite = 0, loopStart = 0;
    bool loopEngaged = false, loopWasOn = false;
    double playPos = 0.0, fadePos = 0.0, fadeSpeed = 1.0, sliceStart = -1.0;
    static constexpr int fadeLen = 64;
    int fadeLeft = 0;
    struct Grain { double pos = 0.0, age = 0.0, dir = 1.0; bool active = false; };
    Grain grains[2];
    int nextGrain = 1;
    double grainCount = 0.0, ptr = 0.0;

    // delay
    int delayWrite = 0;
    double tapA = 16000.0, tapB = 16000.0, xfade = 1.0;

    // slip
    struct Head { double pos = 0.0, speed = 1.0, age = 0.0; bool active = false; };
    Head heads[2];
    int slipWrite = 0, curHead = 0;
    double slipCount = 1e9;

    // reverb
    int fdnWrite = 0;
    int apWrite[8] {};
    double fdnLen[4] {}, fdnFrac[4] {};
    double lfo = 0.0;

    double toneState = 0.0, wetG = 0.0, loopG = 0.0;
};
} // namespace mood

class ChaseBlissMood final : public Pedal
{
public:
    enum Knob { timeK, mixK, lengthK, modifyWetK, clockK, modifyLoopK, wetModeK, routingK, loopModeK, wetSw, loopSw, toneK };

    static PedalInfo makeInfo()
    {
        using namespace mood;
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
            KnobSpec k { name, def, [heldText] (float v) { return switchHeld (v) ? heldText : juce::String (switchOn (v) ? "On" : "Off"); } };
            k.isFootswitch = true;
            k.hasHold = true;
            return k;
        };
        PedalInfo info { "chaseblissmood", "MOOD", "Chase Bliss",
                         juce::Colour (0xff1d2a44), juce::Colour (0xfff2ece0),
                         {
                             { "Time", 0.5f, formatPercent },
                             { "Mix", 0.5f, formatPercent },
                             { "Length", 1.0f, formatPercent },
                             { "Modify", 0.5f, formatPercent },
                             { "Clock", 0.8f, formatClock },
                             { "Modify", 0.75f, formatPercent },
                             threeWay ("Wet Mode", 1.0f, { "Slip", "Delay", "Reverb" }),
                             threeWay ("Routing", 1.0f, { "Loop", "In+Loop", "In" }),
                             threeWay ("Loop Mode", 0.5f, { "Stretch", "Tape", "Env" }),
                             footswitch ("Wet", 0.5f, "Freeze"),
                             footswitch ("Loop", 0.0f, "Overdub"),
                             { "Tone", 1.0f, [] (float v) { return v >= 0.995f ? juce::String ("Open") : juce::String (toneHz (v) / 1000.0, 1) + " kHz"; } },
                         } };
        return info;
    }

    /** The three-way switches: top = 0 (Reverb / In / Env), middle = 1, bottom = 2. */
    static int switchIndex (float v) noexcept { return 2 - juce::jlimit (0, 2, juce::roundToInt (v * 2.0f)); }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        reset();
    }

    void reset() override
    {
        for (auto& c : core)
            c.reset();
        env = 0.0;
        gate = false;
        anyOn = -1.0;
        smoothed = false;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        using namespace mood;
        const int n = (int) block.getNumSamples();
        const int chans = juce::jmin ((int) block.getNumChannels(), numCh);

        const double fc = clockHz (knobs[clockK]);
        Params p;
        p.step = fc / fs;
        p.wetMode = switchIndex (knobs[wetModeK]);
        p.routing = switchIndex (knobs[routingK]);
        p.loopMode = switchIndex (knobs[loopModeK]);
        p.wetOn = switchOn (knobs[wetSw]);
        p.freeze = switchHeld (knobs[wetSw]);
        p.loopOn = switchOn (knobs[loopSw]);
        p.overdub = switchHeld (knobs[loopSw]);
        p.rampPerTick = 1.0 / (0.008 * fc);
        p.toneA = 1.0 - std::exp (-2.0 * pi * juce::jmin (toneHz (knobs[toneK]), 0.45 * fc) / fc);

        // knobs that glide (the rest step or crossfade on their own)
        const double target[] = { (double) knobs[timeK], (double) knobs[mixK], (double) knobs[modifyWetK] };
        if (! smoothed)
        {
            std::copy (std::begin (target), std::end (target), std::begin (sm));
            smoothed = true;
        }
        const double a = 1.0 - std::exp (-(double) n / (0.03 * fs));
        for (int k = 0; k < 3; ++k)
            sm[k] += a * (target[k] - sm[k]);

        p.size = reverbSize ((float) sm[0]);
        p.rt60Samples = reverbRt60 ((float) sm[0]) * 64000.0;
        p.smear = sm[2];
        p.delaySamples = delaySamplesFor (knobs[timeK]);
        p.feedback = (double) knobs[modifyWetK];
        p.slipPeriod = slipPeriod (knobs[timeK]);
        p.slipSpeed = slipSpeed (knobs[modifyWetK]);
        p.tapeSpeed = tapeSpeed (knobs[modifyLoopK]);
        p.tapeLen = tapeLength (knobs[lengthK]);
        p.slice = sliceLength (knobs[lengthK]);
        p.stretchRate = stretchRate (knobs[modifyLoopK]);

        const double mix = sm[1];
        const double dryMix = juce::jmin (1.0, 2.0 * (1.0 - mix)), wetMix = juce::jmin (1.0, 2.0 * mix);
        const double outLp = 1.0 - std::exp (-2.0 * pi * juce::jmin (0.5 * fc, 0.45 * fs) / fs);
        const double threshold = envThreshold (knobs[modifyLoopK]);
        const double atk = 1.0 - std::exp (-1.0 / (0.001 * fs)), rel = 1.0 - std::exp (-1.0 / (0.06 * fs));
        const double onTarget = (p.wetOn || p.loopOn) ? 1.0 : 0.0, onStep = 1.0 / (0.01 * fs);
        if (anyOn < 0.0)
            anyOn = onTarget;

        for (int i = 0; i < n; ++i)
        {
            // Env mode's audio detector, shared by both channels so they stay in step
            double peak = 0.0;
            for (int c = 0; c < chans; ++c)
                peak = juce::jmax (peak, (double) std::abs (block.getSample (c, i)));
            env += (peak > env ? atk : rel) * (peak - env);
            if (! gate && env > threshold)
                gate = true;
            else if (gate && env < 0.5 * threshold)
                gate = false;
            p.envGate = gate;

            anyOn += juce::jlimit (-onStep, onStep, onTarget - anyOn);
            const double dryG = 1.0 - anyOn * (1.0 - dryMix);

            for (int c = 0; c < chans; ++c)
            {
                auto* d = block.getChannelPointer ((size_t) c);
                const double x = d[i];
                d[i] = (float) (dryG * x + wetMix * core[c].process (x, p, outLp));
            }
        }
    }

    /** For tests. */
    const mood::MoodCore& getCore (int channel) const { return core[channel]; }

private:
    double fs = 48000.0;
    int numCh = 2;
    mood::MoodCore core[2];
    double sm[3] {};
    bool smoothed = false;
    double env = 0.0, anyOn = -1.0;
    bool gate = false;
};
} // namespace pe
