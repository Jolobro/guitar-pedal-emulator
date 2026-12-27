#pragma once

// Line 6 DL4 Delay Modeler, with the MkII's models as a second bank. The real one is firmware, so there is
// no schematic: this is a behavioural model written from the two owner's manuals, Line 6's knowledge base
// and the panel photo.
//
// What those fix:
//  - Both dials, position for position; which pedal each model imitates; what TWEAK and TWEEZ do on each.
//  - The original dial carries Echo Platter where the first DL4 had Rhythmic Delay, as the MkII's green
//    "legacy" bank does (the user's choice), so one bank covers both.
//  - Maximum delay: 2.5 s on the original models (Reverse 1.25 s); MkII times as in maxSeconds() below.
//  - Bass / treble -15.2 .. +8.8 dB, modulation 0.05 .. 9.4 Hz, Vintage Digital 6 .. 24 bits and 8 .. 48 kHz,
//    pitch +/-13 semitones and +/-50 cents, ADT 0 .. 200 ms, Cosmos head choices, eight Euclidean steps.
//  - Looper: A records, then overdubs; B plays / stops; C plays once (or retriggers); the fourth switch is
//    half speed, tapped twice reverse. 14 s, 28 s at half speed. An echo sits in front of it: TWEAK its
//    modulation, TWEEZ its volume, and MIX is the loop's volume with unity at noon. Older layers fade as you
//    overdub. As on the MkII, the loop keeps going when you turn to another model.
// Guesses: every filter, saturation curve and modulation depth; wow and flutter; how much a layer loses per
// pass (1 dB); MkII loop length (60 s stereo); Euclidean TWEAK = fill and TWEEZ = rotate; Ducked TWEEZ = speed
// (the manual's own table says amount); Multi Pass's eight patterns and bands; Harmony's list of modes;
// Glitch's odds; Heliosphere's reverb.
// Left out: A / B / C as preset memories (the board has presets), the MkII's separate reverbs, mic input, MIDI.

#include "ReelParts.h"

namespace pe
{
namespace dl4
{
using namespace reel;

enum Model
{
    // original dial, clockwise from 12 o'clock
    digital, digitalMod, echoPlatter, stereoDelays, pingPong, reverse, dynamic, autoVolume, looper,
    tubeEcho, tapeEcho, multiHead, sweepEcho, analogEcho, analogMod, loRes,
    // MkII dial, same positions (the looper is shared)
    vintageDigital, crisscross, euclidean, dualDelay, pitchEcho, adt, ducked, harmony,
    heliosphere, transistor, cosmos, multiPass, adriatic, elephantMan, glitch,
    numModels
};
enum Bank { originalBank, mk2Bank, numBanks };
constexpr int numPositions = 16, looperPosition = 8;

inline int bankIndex (float v) noexcept { return v < 0.5f ? originalBank : mk2Bank; }
inline int modelAt (int bank, int position) noexcept
{
    if (position == looperPosition)
        return looper;
    if (bank == mk2Bank)
        return vintageDigital + position - (position > looperPosition ? 1 : 0);
    return position;
}
inline const char* modelName (int m)
{
    static const char* const names[numModels] = {
        "Digital Delay", "Digital w/ Mod", "Echo Platter", "Stereo Delays", "Ping Pong", "Reverse", "Dynamic Delay", "Auto-Volume Echo", "Loop Sampler",
        "Tube Echo", "Tape Echo", "Multi-Head", "Sweep Echo", "Analog Echo", "Analog w/ Mod", "Lo Res Delay",
        "Vintage Digital", "Crisscross", "Euclidean", "Dual Delay", "Pitch Echo", "ADT", "Ducked", "Harmony",
        "Heliosphere", "Transistor", "Cosmos", "Multi Pass", "Adriatic", "Elephant Man", "Glitch"
    };
    return names[juce::jlimit (0, (int) numModels - 1, m)];
}
/** What the model imitates, for the panel's display. */
inline const char* modelSource (int m)
{
    switch (m)
    {
        case tubeEcho: return "Maestro EP-1 Echoplex";
        case tapeEcho: case transistor: return "Maestro EP-3 Echoplex";
        case multiHead: return "Roland RE-101 Space Echo";
        case cosmos: return "Roland RE-201 Space Echo";
        case sweepEcho: return "EP-1 with a sweeping filter";
        case analogEcho: return "Boss DM-2";
        case adriatic: return "Boss DM-2, modded";
        case analogMod: case elephantMan: return "EHX Deluxe Memory Man";
        case dynamic: case ducked: return "TC Electronic 2290";
        case echoPlatter: return "Binson Echorec";
        case looper: return "echo into a looper";
        case adt: return "two tape decks";
        default: return "Line 6 original";
    }
}

// ---- what the knobs mean
inline double maxSeconds (int m) noexcept
{
    switch (m)
    {
        case reverse: return 1.25;
        case adriatic: return 1.8;
        case adt: return 0.2;
        case cosmos: case crisscross: case dualDelay: case harmony: case transistor: return 2.0;
        case ducked: case heliosphere: case multiPass: case pitchEcho: case vintageDigital: return 4.0;
        case elephantMan: case euclidean: case glitch: return 0.5;
        default: return 2.5;
    }
}
inline double minSeconds (int m) noexcept { return m == adt ? 0.0 : m == reverse || m == glitch || m == euclidean ? 0.06 : 0.02; }
inline double timeSeconds (int m, double v) noexcept { return m == adt ? 0.2 * clamp01 (v) : expMap (v, minSeconds (m), maxSeconds (m)); }

struct Division { const char* name; double beats; };
constexpr int numDivisions = 12;
inline const Division& division (double v) noexcept
{
    static constexpr Division d[numDivisions] = { { "1/16", 0.25 }, { "1/16 dot", 0.375 }, { "1/8 trip", 1.0 / 3.0 }, { "1/8", 0.5 }, { "1/8 dot", 0.75 },
                                                  { "1/4 trip", 2.0 / 3.0 }, { "1/4", 1.0 }, { "1/4 dot", 1.5 }, { "1/2 trip", 4.0 / 3.0 }, { "1/2", 2.0 },
                                                  { "1/2 dot", 3.0 }, { "1/1", 4.0 } };
    return d[juce::jlimit (0, numDivisions - 1, juce::roundToInt (v * (numDivisions - 1)))];
}
inline double shelfDb (double v) noexcept { return v < 0.5 ? -15.2 * (1.0 - 2.0 * v) : 8.8 * (2.0 * v - 1.0); }
inline double modHz (double v) noexcept { return expMap (v, 0.05, 9.4); }
inline double bits (double v) noexcept { return 6.0 + 18.0 * clamp01 (v); }
inline double crushRate (double v) noexcept { return expMap (v, 8000.0, 48000.0); }
inline double swellSeconds (double v) noexcept { return expMap (v, 0.03, 2.5); }
inline double rightRatio (double v) noexcept { return 0.05 + 0.95 * clamp01 (v); }                  // Stereo Delays
inline double offsetRatio (double v) noexcept { return juce::jmax (0.05, 2.0 * clamp01 (v)); }      // Ping Pong
inline int step (double v, int n) noexcept { return juce::jlimit (0, n - 1, (int) (clamp01 (v) * n)); }
/** Heads lit by a head control: none, the first, both, the second (bit 0 / bit 1). */
inline int headPair (double v) noexcept { static constexpr int bitsFor[] = { 0, 1, 3, 2 }; return bitsFor[step (v, 4)]; }
inline int cosmosHeads (double v) noexcept { static constexpr int bitsFor[] = { 1, 2, 4, 5, 6, 7 }; return bitsFor[step (v, 6)]; }

struct Harmony { const char* name; bool minor; int left, right; }; // scale steps
constexpr int numHarmonies = 8;
inline const Harmony& harmonyMode (double v) noexcept
{
    static constexpr Harmony h[numHarmonies] = { { "Maj 3rd up", false, 2, 2 }, { "Maj 5th up", false, 4, 4 }, { "Maj 3rd dn", false, -2, -2 }, { "Maj 3rd+5th", false, 2, 4 },
                                                 { "Min 3rd up", true, 2, 2 }, { "Min 5th up", true, 4, 4 }, { "Min 3rd dn", true, -2, -2 }, { "Min 3rd+5th", true, 2, 4 } };
    return h[step (v, numHarmonies)];
}
/** Semitones from a note to the one `steps` scale steps away in a key (root 0 = C). */
inline int harmonySemis (int midi, int root, bool minor, int steps) noexcept
{
    static constexpr int scales[2][7] = { { 0, 2, 4, 5, 7, 9, 11 }, { 0, 2, 3, 5, 7, 8, 10 } };
    const auto& s = scales[minor ? 1 : 0];
    const int pc = ((midi - root) % 12 + 12) % 12;
    int degree = 0;
    while (degree < 6 && s[degree + 1] <= pc)
        ++degree;
    const int to = degree + steps, wrapped = ((to % 7) + 7) % 7;
    return s[wrapped] + 12 * ((to - wrapped) / 7) - s[degree];
}
/** Bjorklund's rhythm: is step i of 8 hit, with `fill` hits spread evenly and turned by `rotate`? */
inline bool euclid (int i, int fill, int rotate) noexcept { return ((((i - rotate) % 8 + 8) % 8) * fill) % 8 < fill; }

struct Tap { double at, hz, pan; };
constexpr int maxTaps = 6, numPatterns = 8;
struct Pattern { const char* name; int count; Tap tap[maxTaps]; };
inline const Pattern& tapPattern (double v) noexcept
{
    static constexpr double q = 0.25, t = 1.0 / 3.0;
    static constexpr Pattern p[numPatterns] = {
        { "Rise", 4, { { q, 320, -0.7 }, { 2 * q, 700, 0.7 }, { 3 * q, 1500, -0.4 }, { 1.0, 3000, 0.4 } } },
        { "Fall", 4, { { q, 3000, -0.7 }, { 2 * q, 1500, 0.7 }, { 3 * q, 700, -0.4 }, { 1.0, 320, 0.4 } } },
        { "Triplet", 3, { { t, 450, -0.8 }, { 2 * t, 1100, 0.0 }, { 1.0, 2600, 0.8 } } },
        { "Dotted", 3, { { 3 * q / 2, 500, -0.8 }, { 3 * q, 1200, 0.8 }, { 1.0, 2400, 0.0 } } },
        { "Gallop", 5, { { q, 400, -0.6 }, { 3 * q / 2, 800, 0.6 }, { 2 * q, 1400, -0.6 }, { 3 * q, 2200, 0.6 }, { 1.0, 700, 0.0 } } },
        { "Swing", 4, { { 2 * t / 2, 600, -0.6 }, { 0.5, 1800, 0.6 }, { 0.5 + t, 900, -0.6 }, { 1.0, 2800, 0.6 } } },
        { "Rush", 6, { { 0.4, 300, -0.9 }, { 0.64, 550, 0.6 }, { 0.79, 950, -0.4 }, { 0.88, 1600, 0.4 }, { 0.95, 2500, -0.6 }, { 1.0, 3600, 0.9 } } },
        { "Sixes", 6, { { 1.0 / 6.0, 350, -0.9 }, { t, 2400, 0.9 }, { 0.5, 600, -0.5 }, { 2 * t, 1700, 0.5 }, { 5.0 / 6.0, 1000, -0.2 }, { 1.0, 3000, 0.2 } } },
    };
    return p[step (v, numPatterns)];
}

// ---- the panel's read-out
inline juce::String pct (double v) { return juce::String (juce::roundToInt (100.0 * v)) + "%"; }
inline juce::String shelfText (double v) { const double d = shelfDb (v); return (d > 0.05 ? "+" : "") + juce::String (d, 1) + " dB"; }
inline juce::String signedText (int n) { return (n > 0 ? "+" : "") + juce::String (n); }
inline juce::String timeText (double s) { return s < 1.0 ? juce::String (juce::roundToInt (1000.0 * s)) + " ms" : juce::String (s, 2) + " s"; }
struct Reading { juce::String name, value; };

inline Reading timeReading (int m, double v, bool synced)
{
    const char* name = m == euclidean ? "STEP" : m == glitch ? "SLICE" : m == adt ? "DECK 2" : m == crisscross ? "TIME A" : m == dualDelay || m == stereoDelays ? "LEFT" : "TIME";
    return { name, synced ? juce::String (division (v).name) : timeText (timeSeconds (m, v)) };
}
inline Reading repeatsReading (int m, double v)
{
    return { m == adt ? "WOW/FLUTTER" : m == dualDelay || m == stereoDelays ? "LEFT" : m == looper ? "ECHO" : "REPEATS", pct (v) };
}
inline Reading mixReading (int m, double v)
{
    return m == looper ? Reading { "LOOP LEVEL", levelText ((float) v, 6.0) } : Reading { m == adt ? "DECK 1/2" : "MIX", pct (v) };
}
inline juce::String headNames (int mask, int first)
{
    juce::StringArray s;
    for (int i = 0; i < 3; ++i)
        if ((mask >> i) & 1)
            s.add (juce::String (first + i));
    return s.isEmpty() ? juce::String ("off") : s.joinIntoString ("+");
}
inline Reading tweakReading (int m, double v, bool synced)
{
    static const char* const keys[12] = { "A", "A#", "B", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#" };
    switch (m)
    {
        case digital: case tapeEcho: case analogEcho: return { "BASS", shelfText (v) };
        case digitalMod: case reverse: case analogMod: case adriatic: return { "MOD SPEED", juce::String (modHz (v), 2) + " Hz" };
        case stereoDelays: return { "RIGHT TIME", pct (rightRatio (v)) };
        case pingPong: return { "RIGHT TIME", pct (offsetRatio (v)) };
        case dynamic: case ducked: return { "THRESHOLD", pct (v) };
        case autoVolume: case looper: case elephantMan: return { "MOD DEPTH", pct (v) };
        case tubeEcho: case echoPlatter: return { "WOW/FLUTTER", pct (v) };
        case multiHead: return { "HEADS 1/2", headNames (headPair (v), 1) };
        case sweepEcho: return { "SWEEP SPEED", juce::String (modHz (v), 2) + " Hz" };
        case loRes: return { "TONE", pct (v) };
        case vintageDigital: return { "BITS/RATE", juce::String (juce::roundToInt (bits (v))) + "/" + juce::String (juce::roundToInt (crushRate (v) / 1000.0)) + "k" };
        case crisscross: case dualDelay: return { m == dualDelay ? "RIGHT TIME" : "TIME B", synced ? juce::String (division (v).name) : timeText (timeSeconds (m, v)) };
        case euclidean: return { "FILL", juce::String (1 + step (v, 8)) + " of 8" };
        case pitchEcho: return { "SEMITONES", signedText (juce::roundToInt (26.0 * v - 13.0)) };
        case adt: return { "DISTORTION", pct (v) };
        case harmony: return { "KEY", keys[step (v, 12)] };
        case heliosphere: return { "REVERB", pct (v) };
        case transistor: return { "HEADROOM", pct (v) };
        case cosmos: return { "HEADS", headNames (cosmosHeads (v), 1) };
        case multiPass: return { "PATTERN", tapPattern (v).name };
        case glitch: return { "OCTAVES", pct (v) };
        default: return {};
    }
}
inline Reading tweezReading (int m, double v)
{
    switch (m)
    {
        case digital: case tapeEcho: case analogEcho: return { "TREBLE", shelfText (v) };
        case digitalMod: case reverse: case analogMod: case adriatic: case vintageDigital: case heliosphere: case adt: return { "MOD DEPTH", pct (v) };
        case stereoDelays: case dualDelay: return { "RIGHT REPEATS", pct (v) };
        case pingPong: return { "SPREAD", pct (v) };
        case dynamic: return { "DUCKING", pct (v) };
        case ducked: return { "DUCK SPEED", v < 0.33 ? "fast" : v < 0.67 ? "medium" : "slow" };
        case autoVolume: return { "SWELL", timeText (swellSeconds (v)) };
        case looper: return { "ECHO LEVEL", pct (v) };
        case tubeEcho: case echoPlatter: return { "DRIVE", pct (v) };
        case multiHead: return { "HEADS 3/4", headNames (headPair (v), 3) };
        case sweepEcho: return { "SWEEP DEPTH", pct (v) };
        case loRes: return { "RESOLUTION", juce::String (juce::roundToInt (bits (v))) + " bit" };
        case crisscross: return { "CROSS", pct (v) };
        case euclidean: return { "ROTATE", juce::String (step (v, 8)) };
        case pitchEcho: return { "CENTS", signedText (juce::roundToInt (100.0 * v - 50.0)) };
        case harmony: return { "HARMONY", harmonyMode (v).name };
        case transistor: return { "WOW/FLUTTER", pct (v) };
        case cosmos: return { "WOW/TONE", pct (v) };
        case multiPass: return { "VOICE", v < 0.5 ? "Delay" : "Echo" };
        case elephantMan: return { "MODE", v < 0.5 ? "Chorus" : "Vibrato" };
        case glitch: return { "CHAOS", pct (v) };
        default: return {};
    }
}

/** A state-variable filter: low-pass and band-pass (unity at the centre), one channel. */
struct Svf
{
    double g = 0.1, r = 1.0, a = 1.0, s1 = 0.0, s2 = 0.0, low = 0.0, band = 0.0;
    void reset() noexcept { s1 = s2 = 0.0; }
    void set (double hz, double q, double fs) noexcept
    {
        g = std::tan (pi * juce::jmin (hz, 0.4 * fs) / fs);
        r = 1.0 / q;
        a = 1.0 / (1.0 + g * (g + r));
    }
    void process (double x) noexcept
    {
        const double b = a * (s1 + g * (x - s2)), l = s2 + g * b;
        s1 = 2.0 * b - s1;
        s2 = 2.0 * l - s2;
        band = r * b;
        low = l;
    }
};

/** Eight damped delay lines through a Hadamard matrix: the reverb on Heliosphere's repeats. */
class Tank
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        static constexpr double ms[8] = { 31.7, 37.9, 43.3, 50.9, 58.1, 66.7, 74.3, 86.9 };
        for (int i = 0; i < 8; ++i)
        {
            length[i] = juce::roundToInt (ms[i] * 0.001 * fs);
            line[i].allocate (nextPow2 (length[i] + 8.0));
        }
        damp = lpCoeff (4800.0, fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto& l : line) l.clear();
        std::fill (std::begin (lp), std::end (lp), 0.0);
        now = 0;
    }
    void setDecay (double seconds) noexcept
    {
        for (int i = 0; i < 8; ++i)
            gain[i] = std::pow (10.0, -3.0 * length[i] / (seconds * fs));
        in = 0.9 * std::pow (seconds, -0.35);
    }
    void process (double& l, double& r) noexcept
    {
        double v[8];
        for (int i = 0; i < 8; ++i)
        {
            lp[i] += damp * (line[i].at (now - length[i]) - lp[i]);
            v[i] = lp[i];
        }
        const double x[2] = { in * l, in * r };
        l = 0.5 * (v[0] + v[2] - v[4] + v[6]);
        r = 0.5 * (v[1] - v[3] + v[5] + v[7]);
        for (int half = 4; half > 0; half >>= 1)
            for (int i = 0; i < 8; ++i)
                if ((i & half) == 0)
                {
                    const double a = v[i], b = v[i + half];
                    v[i] = a + b;
                    v[i + half] = a - b;
                }
        for (int i = 0; i < 8; ++i)
            line[i].write (now, gain[i] * 0.35355339059327373 * v[i] + (i < 4 ? 1.0 : -1.0) * x[i & 1]);
        ++now;
    }

private:
    double fs = 48000.0, damp = 0.5, in = 0.5, lp[8] {}, gain[8] {};
    int length[8] {};
    Buffer line[8];
    juce::int64 now = 0;
};

/** The Loop Sampler. Button presses may come at any time; clicks are hidden by a 3 ms gate. */
class Looper
{
public:
    enum State { empty, recording, playing, overdubbing, stopped };
    static constexpr double originalSeconds = 14.0, mk2Seconds = 60.0, keepPerPass = 0.89;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        size = (int) (mk2Seconds * fs) + 16;
        for (auto& t : tape)
            t.calloc ((size_t) size); // pages are only touched when recorded on
        soften.lowPass (0.21 * fs, 0.7071, fs);
        reset();
    }
    void reset() noexcept
    {
        state = empty;
        head = length = gate = layer = 0.0;
        pending = seam = 0;
        once = half = backwards = false;
        soften.reset();
    }

    void pressRecord (double maxSeconds) noexcept
    {
        if (state == recording) { close(); if (state == playing) state = overdubbing; }
        else if (state == playing) { state = overdubbing; once = false; }
        else if (state == overdubbing) state = playing;
        else
        {
            state = recording;
            limit = juce::jmin ((double) size - 9.0, maxSeconds * fs);
            head = length = gate = layer = 0.0;
            pending = seam = 0;
            once = backwards = false;
        }
    }
    void pressPlay() noexcept
    {
        once = false;
        if (state == recording) close();
        else if (state == overdubbing) state = playing;
        else if (state == playing) state = stopped;
        else if (state == stopped) { state = playing; pending |= toStart; }
    }
    void pressOnce() noexcept
    {
        if (state == empty)
            return;
        if (state == recording) close();
        else pending |= toStart;
        if (state != empty)
        {
            state = playing;
            once = true;
        }
    }
    void toggleHalf() noexcept
    {
        if (gate > 0.0) pending ^= flipHalf;
        else { half = ! half; head = std::floor (head); }
    }
    void toggleReverse() noexcept
    {
        if (state == recording) return; // the manual: not while recording
        if (gate > 0.0) pending ^= flipReverse;
        else backwards = ! backwards;
    }
    bool isHalf() const noexcept { return half != ((pending & flipHalf) != 0); }
    bool isReverse() const noexcept { return backwards != ((pending & flipReverse) != 0); }
    bool isOnce() const noexcept { return once && state == playing; }
    double seconds() const noexcept { return length / fs; }

    void process (const double* input, double* out) noexcept
    {
        out[0] = out[1] = 0.0;
        if (state == empty)
            return;
        double in[2] = { input[0], input[1] };
        if (half)
            for (int c = 0; c < 2; ++c)
                in[c] = soften.process (c, in[c]); // half the cells, half the band
        const double speed = half ? 0.5 : 1.0;
        if (state == recording)
        {
            const double to = head + speed;
            for (int i = (int) std::ceil (head); i < to; ++i)
                for (int c = 0; c < 2; ++c)
                    tape[c][i] = (float) in[c];
            head = length = to;
            if (head >= limit)
                close();
            return;
        }
        const bool sounding = (state == playing || state == overdubbing) && pending == 0;
        gate = juce::jlimit (0.0, 1.0, gate + (sounding ? 1.0 : -1.0) / (0.003 * fs));
        if (gate <= 0.0)
        {
            if (pending != 0)
            {
                if (pending & flipHalf) { half = ! half; head = std::floor (head); }
                if (pending & flipReverse) backwards = ! backwards;
                if (pending & toStart) { head = backwards ? length - 1.0 : 0.0; seam = 0; }
                pending = 0;
            }
            if (state == stopped)
                return;
        }
        const int len = (int) length;
        for (int c = 0; c < 2; ++c)
            out[c] = gate * at (c, head, len);

        layer = juce::jlimit (0.0, 1.0, layer + (state == overdubbing ? 1.0 : -1.0) / (0.003 * fs));
        const double to = head + (backwards ? -speed : speed);
        const int from = (int) std::ceil (juce::jmin (head, to)), until = (int) std::ceil (juce::jmax (head, to));
        for (int i = from; i < until; ++i)
        {
            const int cell = ((i % len) + len) % len;
            if (seam > 0 && ! backwards)
            {
                // what you play just past the end is folded into the start, so the join is seamless
                const double old = (double) seam / seamLength;
                for (int c = 0; c < 2; ++c)
                    tape[c][cell] = (float) ((1.0 - old) * tape[c][cell] + old * in[c]);
                --seam;
            }
            else if (layer > 0.0)
                for (int c = 0; c < 2; ++c)
                    tape[c][cell] = (float) softLimit ((1.0 - layer * (1.0 - keepPerPass)) * tape[c][cell] + layer * in[c]);
        }
        head = to;
        if (head >= len || head < 0.0)
        {
            head += head < 0.0 ? len : -len;
            if (once)
            {
                once = false;
                state = stopped;
            }
        }
    }

    State state = empty;

private:
    enum Pending { toStart = 1, flipHalf = 2, flipReverse = 4 };
    void close() noexcept
    {
        if (length < 0.05 * fs)
        {
            state = empty;
            return;
        }
        length = std::floor (length);
        head = gate = layer = 0.0;
        seamLength = seam = juce::jmin ((int) (0.012 * fs), (int) length / 4);
        state = playing;
    }
    double at (int c, double p, int len) const noexcept
    {
        const double fl = std::floor (p), t = p - fl;
        const int i = (int) fl;
        auto cell = [&] (int k) { return (double) tape[c][((k % len) + len) % len]; };
        if (t == 0.0)
            return cell (i);
        const double a = cell (i - 1), b = cell (i), d = cell (i + 1), e = cell (i + 2);
        return ((((0.5 * (e - a) + 1.5 * (b - d)) * t + (a - 2.5 * b + 2.0 * d - 0.5 * e)) * t) + 0.5 * (d - a)) * t + b;
    }
    double fs = 48000.0, head = 0.0, length = 0.0, gate = 0.0, layer = 0.0, limit = 0.0;
    int size = 0, pending = 0, seam = 0, seamLength = 1;
    bool once = false, half = false, backwards = false;
    Biquad soften;
    juce::HeapBlock<float> tape[2];
};
} // namespace dl4

class Line6DL4 final : public Pedal
{
public:
    enum Knob { model, bank, time, repeats, tweak, tweez, mix, sync, switchA, switchB, switchC, switchTap, numControls };

    static PedalInfo makeInfo()
    {
        using namespace reel;
        KnobSpec dial { "Model", 0.0f, {} };
        for (int i = 0; i < dl4::numPositions; ++i)
        {
            juce::String n = dl4::modelName (dl4::modelAt (dl4::originalBank, i));
            if (i != dl4::looperPosition)
                n << " / " << dl4::modelName (dl4::modelAt (dl4::mk2Bank, i));
            dial.rotaryNames.push_back (n);
        }
        std::vector<KnobSpec> k {
            dial,
            ff::twoWay ("Bank", 0.0f, "DL4", "MkII"),
            percent ("Delay Time", 0.6f),
            percent ("Repeats", 0.35f),
            percent ("Tweak", 0.5f),
            percent ("Tweez", 0.5f),
            percent ("Mix", 0.4f),
            ff::twoWay ("Sync", 0.0f, "Free", "Tempo"),
            mf::stomp ("Record / Overdub", true),
            mf::stomp ("Play / Stop", true),
            mf::stomp ("Play Once", true),
            mf::stomp ("Tap / Half Speed", true),
        };
        return withHelp ({ "line6dl4", "DL4", "Line 6", juce::Colour (0xff2f9a58), juce::Colour (0xffffffff), std::move (k) }, {
            "which delay you hear. The names round the dial follow the Bank switch.",
            "DL4 is the original's dial, with Echo Platter in place of Rhythmic Delay. MkII is the newer pedal's fifteen models. Loops run 14 s on DL4, 60 s on MkII.",
            "how long the delay is. With Sync on Tempo it picks a note length instead.",
            "how many times the delay repeats. The top of most models runs on forever.",
            "changes job with the model; the panel shows what it does now.",
            "changes job with the model; the panel shows what it does now.",
            "from only your playing to only the delay. On the Loop Sampler it is the loop's volume.",
            "Free uses Delay Time or your taps. Tempo follows Logic.",
            "press to record a loop, again to close it and overdub, again to just play. Works on every model.",
            "stops the loop, or plays it from the start.",
            "plays the loop once and stops. Press while it plays to restart it.",
            "tap the delay time in. On the Loop Sampler: one tap for half speed, two quick taps for reverse.",
        });
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        using namespace reel;
        fs = sampleRate;
        chans = juce::jlimit (1, 2, numChannels);
        for (int c = 0; c < 2; ++c)
        {
            line[c].allocate (reel::nextPow2 (5.3 * fs));
            aux[c].allocate (reel::nextPow2 (1.4 * fs));
            shifter[c].prepare (fs);
        }
        tracker.prepare (fs);
        tank.prepare (fs);
        loop.prepare (fs);
        onePoleFast = onePole (0.0015, fs);
        releaseFast = onePole (0.06, fs);
        attackSlow = onePole (0.05, fs);
        releaseSlow = onePole (0.12, fs);
        releaseEnv = onePole (0.09, fs);
        quickFall = onePole (0.006, fs);
        duckFast = onePole (0.01, fs);
        duckSlow = onePole (0.25, fs);
        bassA = lpCoeff (250.0, fs);
        trebleA = lpCoeff (2200.0, fs);
        reset();
    }

    void reset() override
    {
        for (int c = 0; c < 2; ++c)
        {
            line[c].clear();
            aux[c].clear();
        }
        w = 0;
        loop.reset();
        current = -1;
        rng.seed (4);
        clock = 0;
        lastTap = lastHalfTap = never;
        tapped = 0.0;
        loopGain = 1.0;
        std::fill (std::begin (wasDown), std::end (wasDown), false);
        blink = 0.0;
        startModel();
        for (auto& l : lamps)
            l = 0.0f;
    }

    void setTempo (double bpm) override { tempo = bpm > 1.0 ? bpm : 120.0; }
    /** 0: recording / overdubbing, 1: loop playing, 2: play once, 3: delay time, or half speed / reverse. */
    float light (int i) const override { return i >= 0 && i < 4 ? lamps[i].load() : 0.0f; }

    /** For tests. */
    const dl4::Looper& getLoop() const { return loop; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace dl4;
        const int n = (int) block.getNumSamples(), nc = juce::jmin (chans, (int) block.getNumChannels());
        const int wanted = modelAt (bankIndex (k[bank]), rotaryIndex (k[model], numPositions));
        if (current < 0)
            current = wanted;
        handleSwitches (k, wanted, n);

        for (int start = 0; start < n; start += 32)
        {
            const int count = juce::jmin (32, n - start);
            if (current != wanted && modelGate <= 0.0)
            {
                current = wanted;
                startModel();
            }
            update (k, wanted);
            for (int i = start; i < start + count; ++i)
            {
                double dry[2] {}, wet[2] {};
                for (int c = 0; c < nc; ++c)
                    dry[c] = block.getSample ((int) c, i);
                if (nc == 1)
                    dry[1] = dry[0];
                for (int p = 0; p < numSmoothed; ++p)
                    sm[p] += (p == sTime || p == sRight ? slide : glide) * (target[p] - sm[p]);
                modelGate = juce::jlimit (0.0, 1.0, modelGate + (current == wanted ? 1.0 : -1.0) / (0.006 * fs));

                tick (dry, wet);

                double out[2], played[2];
                for (int c = 0; c < 2; ++c)
                    out[c] = sm[sDry] * dry[c] + modelGate * sm[sWet] * wet[c];
                loop.process (out, played);
                for (int c = 0; c < 2; ++c)
                    out[c] += sm[sLoop] * played[c];
                if (nc == 2)
                {
                    block.setSample (0, i, (float) out[0]);
                    block.setSample (1, i, (float) out[1]);
                }
                else
                    block.setSample (0, i, (float) (0.5 * (out[0] + out[1])));
            }
        }
        blink += n / (juce::jmax (0.05, target[sTime]) * fs);
        blink -= std::floor (blink);
        flash += 3.0 * n / fs;
        flash -= std::floor (flash);
        clock += n;

        using L = Looper;
        lamps[0] = loop.state == L::recording ? 1.0f : loop.state == L::overdubbing ? (flash < 0.6 ? 1.0f : 0.25f) : 0.0f;
        lamps[1] = (loop.state == L::playing && ! loop.isOnce()) || loop.state == L::overdubbing ? 1.0f : 0.0f;
        lamps[2] = loop.isOnce() ? 1.0f : 0.0f;
        lamps[3] = wanted == looper ? (loop.isReverse() ? (flash < 0.5 ? 1.0f : 0.0f) : loop.isHalf() ? 1.0f : 0.0f) : (blink < 0.15 ? 1.0f : 0.0f);
    }

private:
    enum Smoothed { sTime, sRight, sFb, sFbR, sDry, sWet, sTweak, sTweez, sLoop, numSmoothed };

    void handleSwitches (const KnobValues& k, int wanted, int blockSize) noexcept
    {
        bool pressed[4];
        for (int s = 0; s < 4; ++s)
        {
            const bool down = k[(size_t) (switchA + s)] >= 0.5f;
            pressed[s] = down && ! wasDown[s];
            wasDown[s] = down;
        }
        if (pressed[0]) loop.pressRecord (dl4::bankIndex (k[bank]) == dl4::originalBank ? dl4::Looper::originalSeconds : dl4::Looper::mk2Seconds);
        if (pressed[1]) loop.pressPlay();
        if (pressed[2]) loop.pressOnce();
        if (std::abs (k[time] - timeWas) > 0.002f) // turning the knob takes over from the taps
        {
            tapped = 0.0;
            timeWas = k[time];
        }
        if (! pressed[3])
            return;
        if (wanted == dl4::looper)
        {
            loop.toggleHalf();
            if ((double) (clock - lastHalfTap) < 0.4 * fs) // the second of two taps: undo the first one's half speed
            {
                loop.toggleReverse();
                lastHalfTap = never;
            }
            else
                lastHalfTap = clock;
            return;
        }
        const double gap = (double) (clock - lastTap) / fs;
        lastTap = clock;
        if (gap > 0.06 && gap < 4.2)
        {
            tapped = tapped > 0.0 && std::abs (gap / tapped - 1.0) < 0.2 ? 0.5 * (tapped + gap) : gap;
            blink = 0.0;
        }
        juce::ignoreUnused (blockSize);
    }

    static double fit (double seconds, double longest) noexcept
    {
        while (seconds > longest * 1.0001)
            seconds *= 0.5;
        return seconds;
    }

    void startModel() noexcept
    {
        epoch = w; // nothing recorded before this is heard
        snap = true;
        for (auto* f : { &low, &high, &wetHigh })
            f->reset();
        for (int c = 0; c < 2; ++c)
        {
            sweep[c].reset();
            for (auto& t : tapFilter[c])
                t.reset();
            bassLp[c] = trebleLp[c] = held[c] = 0.0;
            shifter[c].reset();
            ratio[c] = 1.0;
        }
        std::fill (std::begin (headLevel), std::end (headLevel), 0.0);
        std::fill (std::begin (stepLevel), std::end (stepLevel), 0.0);
        falling = true;
        rolledOctaves = rolledChaos = -1.0;
        tracker.reset();
        tank.reset();
        wow.reset();
        flutter.reset();
        lfo = 0.0;
        holdPhase = 1.0;
        env = fast = slow = swell = 0.0;
        duck = 1.0;
        revAge[0] = 0.0;
        revAge[1] = 1.0e9;
        glitchAge = 1.0e9;
        glitchStep = -1;
        for (auto& g : sequence)
            g = {};
    }

    /** Everything that only needs working out every 32 samples. */
    void update (const KnobValues& k, int wanted) noexcept
    {
        using namespace dl4;
        const int m = current;
        const double beat = 60.0 / tempo, longest = maxSeconds (m);
        const bool synced = k[sync] >= 0.5f;
        const double a = k[tweak], b = k[tweez];
        double t = timeSeconds (m, k[time]);
        if (synced)
            t = fit (division (k[time]).beats * beat, longest);
        else if (tapped > 0.0)
            t = fit (tapped, longest);
        target[sTime] = t;
        target[sRight] = m == stereoDelays ? t * rightRatio (a)
                       : m == pingPong     ? t * offsetRatio (a)
                       : m == crisscross || m == dualDelay ? (synced ? fit (division (a).beats * beat, longest) : timeSeconds (m, a))
                                           : t;

        // ---- voices: what one trip through the delay does to the sound
        double hp = 20.0, lp = 19000.0, top = 1.0, slideTime = 0.06;
        ceiling = 0.0;
        drive = 1.0;
        wowDepth = modDepth = 0.0;
        modRate = 0.7;
        crushBits = 0.0;
        crushHz = 1.0e9;
        bassGain = trebleGain = 1.0;
        flutterHz = 7.5;
        switch (m)
        {
            case tubeEcho:    hp = 70; lp = 4300; top = 1.15; ceiling = 0.7; drive = 1.0 + 11.0 * b * b; wowDepth = 1.6 * a; break;
            case tapeEcho:    hp = 60; lp = 6200; top = 1.12; ceiling = 0.9; wowDepth = 0.15; break;
            case transistor:  hp = 60; lp = 6200; top = 1.12; ceiling = 0.85; drive = expMap (1.0 - a, 1.0, 11.0); wowDepth = 1.4 * b; break;
            case multiHead:   hp = 90; lp = 4600; top = 1.15; ceiling = 0.75; wowDepth = 0.2; break;
            case cosmos:      hp = 80; lp = expMap (b, 6000.0, 1900.0); top = 1.15; ceiling = 0.75; wowDepth = 0.1 + 1.3 * b; break;
            case sweepEcho:   hp = 70; lp = 5200; top = 1.1; ceiling = 0.75; wowDepth = 0.15; break;
            case echoPlatter: hp = 110; lp = 4900; top = 1.12; ceiling = 0.7; drive = 1.0 + 9.0 * b * b; wowDepth = 1.2 * a; flutterHz = 4.6; break;
            case analogEcho:  hp = 45; lp = 2900; top = 1.15; ceiling = 0.6; break;
            case adriatic:    hp = 45; lp = 3100; top = 1.15; ceiling = 0.6; break;
            case analogMod:   hp = 40; lp = 3300; top = 1.15; ceiling = 0.65; break;
            case elephantMan: hp = 40; lp = 3300; top = 1.15; ceiling = 0.65; break;
            case autoVolume:  hp = 50; lp = 6800; top = 1.05; ceiling = 0.9; wowDepth = 1.5 * a; break;
            case adt:         hp = 40; lp = 12000; wowDepth = 1.2 * k[repeats]; break;
            case loRes:       lp = 9000; crushBits = bits (b); break;
            case vintageDigital: crushBits = bits (a); crushHz = crushRate (a); lp = 0.46 * crushHz; break;
            case crisscross:  crushBits = 11.0; crushHz = 26000.0; lp = 10000; break;
            case multiPass:   if (b >= 0.5) { hp = 80; lp = 4200; top = 1.1; ceiling = 0.6; drive = 2.5; } break;
            case ducked: case dynamic: lp = 17000; break;
            default: break;
        }
        if (ceiling > 0.0)
            slideTime = 0.13; // tape and bucket brigades bend the pitch as the time moves
        low.highPass (hp, 0.7071, fs);
        high.lowPass (lp, 0.65, fs);
        wetHigh.lowPass (m == loRes ? expMap (a, 900.0, 12000.0) : m == vintageDigital ? juce::jmin (18000.0, 0.5 * crushHz) : 19000.0, 0.7071, fs);
        switch (m)
        {
            case digitalMod: case reverse: case analogMod: case adriatic: modRate = modHz (a); modDepth = b; break;
            case vintageDigital: modRate = 0.6; modDepth = b; break;
            case heliosphere:    modRate = 0.85; modDepth = 0.9 * b; break;
            case elephantMan:    modRate = b < 0.5 ? 0.8 : 4.8; modDepth = a; break;
            case looper:         modRate = 0.8; modDepth = a; break;
            case adt:            modRate = 0.45; modDepth = b; break;
            case sweepEcho:      modRate = modHz (a); break;
            default: break;
        }
        // constant pitch swing (up to about 35 cents) at any speed, but never more than 7 ms
        modSwing = juce::jmin (0.007, 0.02 * modDepth / (twoPi * modRate));
        if (m == digital || m == tapeEcho || m == analogEcho)
        {
            bassGain = dbToGain (shelfDb (a));
            trebleGain = dbToGain (shelfDb (b));
        }
        if (m == ducked) // Tweez slows the attack and the release together
        {
            duckIn = onePole (expMap (b, 0.004, 0.08), fs);
            duckOut = onePole (expMap (b, 0.05, 0.9), fs);
        }
        if (m == heliosphere)
            tank.setDecay (expMap (a, 0.6, 14.0));
        if (m == multiPass)
        {
            const auto& p = tapPattern (a);
            for (int i = 0; i < p.count; ++i)
                for (auto& f : tapFilter)
                    f[i].set (p.tap[i].hz, 1.1, fs);
        }

        const double wetMix = juce::jmin (1.0, 2.0 * k[mix]), dryMix = juce::jmin (1.0, 2.0 * (1.0 - k[mix]));
        target[sFb] = top * k[repeats];
        target[sFbR] = top * (m == stereoDelays || m == dualDelay ? k[tweez] : k[repeats]);
        // (while a model fades out it keeps its old levels)
        if (m == wanted || snap)
        {
            target[sDry] = m == looper ? 1.0 : dryMix;
            target[sWet] = m == looper ? (double) k[tweez] : wetMix;
        }
        target[sTweak] = a;
        target[sTweez] = b;
        if (wanted == looper)
            loopGain = levelAtNoon (k[mix], 6.0);
        target[sLoop] = loopGain;
        if (snap)
        {
            const double keepDry = sm[sDry], keepLoop = sm[sLoop];
            const bool first = ! started;
            std::copy (std::begin (target), std::end (target), std::begin (sm));
            if (! first)
            {
                sm[sDry] = keepDry;
                sm[sLoop] = keepLoop;
            }
            started = true;
            snap = false;
        }
        glide = onePole (0.012, fs);
        slide = onePole (slideTime, fs);

        if (m == harmony)
        {
            const auto& h = harmonyMode (b);
            if (const double period = tracker.period(); period > 1.0)
                note = juce::roundToInt (69.0 + 12.0 * std::log2 (fs / period / 440.0));
            const int root = (9 + step (a, 12)) % 12; // the key list starts at A
            targetRatio[0] = std::pow (2.0, harmonySemis (note, root, h.minor, h.left) / 12.0);
            targetRatio[1] = std::pow (2.0, harmonySemis (note, root, h.minor, h.right) / 12.0);
        }
        else if (m == pitchEcho)
            targetRatio[0] = targetRatio[1] = std::pow (2.0, (juce::roundToInt (26.0 * a - 13.0) + (b - 0.5)) / 12.0);
    }

    /** What was recorded `seconds` ago. */
    double heard (int c, double seconds) const noexcept
    {
        const double pos = (double) w - juce::jmax (4.0, seconds * fs);
        return pos < (double) epoch + 2.0 ? 0.0 : line[c].hermite (pos);
    }
    /** Records one sample after the model's colouring. */
    void record (int c, double x) noexcept
    {
        x = high.process (c, low.process (c, x));
        if (crushBits > 0.0)
        {
            if (holdNow)
            {
                const double levels = std::exp2 (crushBits - 1.0); // one bit is the sign
                held[c] = std::round (x * levels) / levels;
            }
            x = held[c];
        }
        line[c].write (w, ceiling > 0.0 ? ceiling * std::tanh (x / ceiling) : dl4::softLimit (x));
    }
    double driven (double x) const noexcept { return drive > 1.001 ? std::tanh (drive * x) / std::pow (drive, 0.6) : x; }

    /** One sample: dry in (Auto-Volume and ADT change it), delay out. */
    void tick (double* dry, double* wet) noexcept
    {
        using namespace dl4;
        lfo += modRate / fs;
        lfo -= std::floor (lfo);
        holdPhase += crushHz / fs;
        holdNow = holdPhase >= 1.0;
        if (holdNow)
            holdPhase -= std::floor (holdPhase);
        double wander = 0.0;
        if (wowDepth > 0.0)
            wander = wowDepth * (0.0022 * wow.step (0.9 / fs, rng) + 0.00011 * flutter.step (2.0 * flutterHz / fs, rng));
        const double mod[2] = { wander + modSwing * std::sin (twoPi * lfo),
                                wander + modSwing * std::sin (twoPi * (lfo + (current == digitalMod || current == heliosphere || current == vintageDigital ? 0.25 : 0.0))) };
        const double t = sm[sTime], fb = sm[sFb], mono = 0.5 * (dry[0] + dry[1]), level = juce::jmax (std::abs (dry[0]), std::abs (dry[1]));

        switch (current)
        {
            case stereoDelays: case dualDelay: case crisscross:
            {
                const double x[2] = { heard (0, t), heard (1, sm[sRight]) };
                double back[2] = { x[0], x[1] };
                if (current == crisscross)
                {
                    // a rotation: the two delays trade places without gaining energy
                    const double turn = 0.5 * pi * sm[sTweez], c = std::cos (turn), s = std::sin (turn);
                    back[0] = c * x[0] + s * x[1];
                    back[1] = c * x[1] - s * x[0];
                }
                record (0, dry[0] + fb * back[0]);
                record (1, dry[1] + sm[sFbR] * back[1]);
                wet[0] = x[0];
                wet[1] = x[1];
                break;
            }
            case pingPong:
            {
                const double l = heard (0, t), r = heard (1, sm[sRight]);
                record (0, mono + fb * r);
                record (1, l);
                const double s = 0.5 + 0.5 * sm[sTweez];
                wet[0] = s * l + (1.0 - s) * r;
                wet[1] = s * r + (1.0 - s) * l;
                break;
            }
            case reverse: tickReverse (dry, wet, mod, fb, t); break;
            case multiHead: case cosmos:
            {
                const int mask = current == cosmos ? cosmosHeads (target[sTweak]) : headPair (target[sTweak]) | (headPair (target[sTweez]) << 2);
                const int heads = current == cosmos ? 3 : 4;
                int lit = 0;
                for (int h = 0; h < heads; ++h)
                {
                    const double want = (mask >> h) & 1 ? 1.0 : 0.0;
                    lit += (mask >> h) & 1;
                    headLevel[h] += glide * (want - headLevel[h]);
                    if (headLevel[h] > 1.0e-4)
                        for (int c = 0; c < 2; ++c)
                            wet[c] += headLevel[h] * heard (c, t * (h + 1.0) / heads + mod[c]);
                }
                const double share = 1.0 / juce::jmax (1, lit);
                for (int c = 0; c < 2; ++c)
                {
                    record (c, dry[c] + fb * share * wet[c]);
                    wet[c] *= std::sqrt (share);
                }
                break;
            }
            case euclidean:
            {
                const int fill = 1 + step (target[sTweak], 8), turn = step (target[sTweez], 8);
                for (int i = 0; i < 8; ++i)
                {
                    stepLevel[i] += glide * ((euclid (i, fill, turn) ? 1.0 : 0.0) - stepLevel[i]);
                    if (stepLevel[i] > 1.0e-4)
                        for (int c = 0; c < 2; ++c)
                            wet[c] += stepLevel[i] * heard (c, t * (i + 1.0));
                }
                fillLevel += glide * (1.0 / std::sqrt ((double) fill) - fillLevel); // more hits, each a little quieter
                for (int c = 0; c < 2; ++c)
                {
                    wet[c] *= fillLevel;
                    record (c, dry[c] + fb * heard (c, 8.0 * t)); // the whole bar comes round again
                }
                break;
            }
            case multiPass:
            {
                const auto& p = tapPattern (target[sTweak]);
                for (int i = 0; i < p.count; ++i)
                    for (int c = 0; c < 2; ++c)
                    {
                        auto& f = tapFilter[c][i];
                        f.process (heard (c, t * p.tap[i].at));
                        wet[c] += 1.7 * (1.0 + (c == 0 ? -p.tap[i].pan : p.tap[i].pan)) * f.band;
                    }
                for (int c = 0; c < 2; ++c)
                    record (c, driven (dry[c]) + fb * heard (c, t));
                break;
            }
            case pitchEcho: case harmony:
            {
                const bool harmonise = current == harmony;
                const double x[2] = { heard (0, t - shiftSeconds), heard (1, t - shiftSeconds) };
                tracker.push (harmonise ? mono : 0.5 * (x[0] + x[1]));
                // no shift at all: skip the shifter and its crossfades
                unison += glide * ((! harmonise && std::abs (targetRatio[0] - 1.0) < 1.0e-5 ? 1.0 : 0.0) - unison);
                for (int c = 0; c < 2; ++c)
                {
                    ratio[c] += glide * (targetRatio[c] - ratio[c]);
                    // Pitch Echo shifts again on every trip; Harmony shifts once, on the way in
                    double y = shifter[c].process (harmonise ? dry[c] : x[c], ratio[c], tracker.period(), false);
                    if (unison > 1.0e-4)
                        y += unison * (heard (c, t) - y);
                    record (c, harmonise ? y + fb * heard (c, t) : dry[c] + fb * y);
                    wet[c] = harmonise ? x[c] : y;
                }
                break;
            }
            case adt:
            {
                const double g = 1.0 + 17.0 * sm[sTweak] * sm[sTweak], make = std::pow (g, -0.55);
                for (int c = 0; c < 2; ++c)
                {
                    if (g > 1.0001)
                        dry[c] = make * std::tanh (g * dry[c]);
                    record (c, dry[c]);
                    // both wobbles only ever add delay, so deck 2 never runs ahead of deck 1
                    wet[c] = heard (c, t + modSwing + 0.0026 * wowDepth + mod[c]);
                }
                break;
            }
            case glitch: tickGlitch (dry, wet, fb, t); break;
            default:
            {
                if (current == autoVolume)
                {
                    fast += (level > fast ? onePoleFast : releaseFast) * (level - fast);
                    slow += (fast > slow ? attackSlow : releaseSlow) * (fast - slow);
                    if (fast > 0.02 && fast > 1.9 * slow) // a new note
                        falling = true;
                    if (fast < 0.004)
                        falling = true;
                    if (falling)
                    {
                        swell -= swell * quickFall;
                        if (swell < 0.02 && fast >= 0.006)
                            falling = false;
                    }
                    else
                        swell = juce::jmin (1.0, swell + 1.0 / (swellSeconds (sm[sTweez]) * fs));
                    const double g = swell * swell * (3.0 - 2.0 * swell);
                    dry[0] *= g;
                    dry[1] *= g;
                }
                if (current == dynamic || current == ducked)
                {
                    env += (level > env ? onePoleFast : releaseEnv) * (level - env);
                    const double threshold = expMap (sm[sTweak], 0.008, 0.6), over = clamp01 ((env / threshold - 0.7) / 0.6);
                    const double depth = current == ducked ? 0.92 : (double) sm[sTweez], goal = 1.0 - depth * over;
                    if (goal < duck) duck += (current == ducked ? duckIn : duckFast) * (goal - duck);
                    else             duck += (current == ducked ? duckOut : duckSlow) * (goal - duck);
                }
                for (int c = 0; c < 2; ++c)
                {
                    double x = heard (c, t + mod[c]);
                    if (current == sweepEcho)
                    {
                        if ((w & 7) == 0)
                            sweep[c].set (900.0 * std::exp2 (1.9 * sm[sTweez] * std::sin (twoPi * lfo)), 2.2, fs);
                        sweep[c].process (x);
                        x += juce::jmin (1.0, 4.0 * sm[sTweez]) * (0.55 * sweep[c].low + 0.8 * sweep[c].band - x);
                    }
                    record (c, driven (dry[c]) + fb * x);
                    if (bassGain != 1.0 || trebleGain != 1.0)
                    {
                        bassLp[c] += bassA * (x - bassLp[c]);
                        trebleLp[c] += trebleA * (x - trebleLp[c]);
                        x += (bassGain - 1.0) * bassLp[c] + (trebleGain - 1.0) * (x - trebleLp[c]);
                    }
                    wet[c] = duck * x;
                }
                if (current == heliosphere)
                {
                    double l = wet[0], r = wet[1];
                    tank.process (l, r);
                    const double m = sm[sTweak];
                    wet[0] = std::cos (0.5 * pi * m) * wet[0] + std::sin (0.5 * pi * m) * l;
                    wet[1] = std::cos (0.5 * pi * m) * wet[1] + std::sin (0.5 * pi * m) * r;
                }
                break;
            }
        }
        if (current == loRes || current == vintageDigital)
            for (int c = 0; c < 2; ++c)
                wet[c] = wetHigh.process (c, wet[c]);
        ++w;
    }

    /** Plays the last stretch of `t` seconds backwards, over and over; repeats follow in the same direction. */
    void tickReverse (const double* dry, double* wet, const double* mod, double fb, double t) noexcept
    {
        const double len = t * fs, fade = juce::jmin (0.012 * fs, 0.2 * len);
        for (int v = 0; v < 2; ++v)
        {
            if (revAge[v] >= len + fade)
                continue;
            const double g = juce::jmin (1.0, juce::jmin (revAge[v], len + fade - revAge[v]) / fade);
            for (int c = 0; c < 2; ++c)
                wet[c] += g * heard (c, 2.0 * revAge[v] / fs + modSwing + mod[c]);
            const bool before = revAge[v] < len;
            revAge[v] += 1.0;
            if (before && revAge[v] >= len) // hand over to the other head
                revAge[1 - v] = 0.0;
        }
        if (revAge[0] >= len + fade && revAge[1] >= len + fade)
            revAge[0] = 0.0; // the time was turned down a long way
        for (int c = 0; c < 2; ++c)
        {
            const double pos = (double) w - juce::jmax (4.0, len);
            wet[c] = dl4::softLimit (wet[c] + fb * (pos < (double) epoch + 2.0 ? 0.0 : aux[c].hermite (pos)));
            aux[c].write (w, wet[c]);
            record (c, dry[c]);
        }
    }

    struct Slice { int from = 1; double speed = 1.0; bool backwards = false; int again = 1; };

    Slice rollSlice (double octaves, double chaos) noexcept
    {
        Slice s;
        if (rng.next() < chaos * 0.85)
            s.from = 1 + (int) (rng.next() * 6.99);          // shuffle: an older slice
        if (rng.next() < octaves)
            s.speed = rng.next() < 0.55 ? 2.0 : 0.5;
        if (rng.next() < 0.35 * juce::jmax (chaos, 0.6 * octaves))
            s.backwards = true;
        s.again = 1 + (int) (rng.next() * 3.99 * chaos);     // slice feedback: stutters
        return s;
    }

    /** A sequence of eight slices of what you just played. */
    void tickGlitch (const double* dry, double* wet, double fb, double t) noexcept
    {
        const double len = juce::jmax (64.0, t * fs), octaves = sm[sTweak], chaos = sm[sTweez];
        if (glitchAge >= sliceLength)
        {
            glitchAge = 0.0;
            sliceLength = std::floor (len);
            if (++glitchStep >= 8)
                glitchStep = 0;
            auto& s = sequence[glitchStep];
            // a new sequence when the knobs move; after that Sequence Drift decides
            if (std::abs (octaves - rolledOctaves) + std::abs (chaos - rolledChaos) > 0.02)
            {
                for (auto& each : sequence)
                    each = rollSlice (octaves, chaos);
                rolledOctaves = octaves;
                rolledChaos = chaos;
            }
            else if (rng.next() < 0.7 * chaos * chaos)
                s = rollSlice (octaves, chaos);
            slice = s;
            sliceStart = (double) w - slice.from * sliceLength;
        }
        const double part = sliceLength / slice.again, edge = juce::jmin (0.004 * fs, 0.2 * part);
        const double inPart = std::fmod (glitchAge, part), g = juce::jmin (1.0, juce::jmin (inPart, part - inPart) / edge);
        double p = std::fmod (inPart * slice.speed, sliceLength);
        if (slice.backwards)
            p = sliceLength - 1.0 - p;
        const double pos = juce::jmin (sliceStart + p, (double) w - 4.0);
        for (int c = 0; c < 2; ++c)
        {
            wet[c] = pos < (double) epoch + 2.0 ? 0.0 : g * line[c].hermite (pos);
            record (c, dry[c] + 0.97 * fb * wet[c]);
        }
        glitchAge += 1.0;
    }

    static constexpr juce::int64 never = -1000000000000LL;
    static constexpr double shiftSeconds = 0.0095; // what the pitch shifter itself adds
    double fs = 48000.0, tempo = 120.0;
    int chans = 2, current = -1, note = 69;
    juce::int64 w = 0, epoch = 0, clock = 0, lastTap = 0, lastHalfTap = 0;
    reel::Buffer line[2], aux[2];
    dl4::Looper loop;
    dl4::Tank tank;
    dl4::Svf sweep[2], tapFilter[2][dl4::maxTaps];
    whammy::PitchTracker tracker;
    whammy::ClassicShifter shifter[2];
    reel::Biquad low, high, wetHigh;
    reel::Rng rng;
    reel::SmoothRandom wow, flutter;

    double target[numSmoothed] {}, sm[numSmoothed] {}, glide = 0.01, slide = 0.01, modelGate = 1.0, loopGain = 1.0;
    double ceiling = 0.0, drive = 1.0, wowDepth = 0.0, flutterHz = 7.5, modRate = 0.7, modDepth = 0.0, modSwing = 0.0, crushBits = 0.0, crushHz = 1.0e9;
    double bassGain = 1.0, trebleGain = 1.0, bassLp[2] {}, trebleLp[2] {}, held[2] {}, lfo = 0.0, holdPhase = 1.0;
    double headLevel[4] {}, stepLevel[8] {}, fillLevel = 1.0, unison = 0.0, ratio[2] { 1.0, 1.0 }, targetRatio[2] { 1.0, 1.0 };
    double env = 0.0, fast = 0.0, slow = 0.0, swell = 0.0, duck = 1.0, revAge[2] {};
    double onePoleFast = 0.02, releaseFast = 0.001, attackSlow = 0.001, releaseSlow = 0.001, releaseEnv = 0.001, quickFall = 0.01;
    double duckIn = 0.01, duckOut = 0.01, duckFast = 0.01, duckSlow = 0.01, bassA = 0.03, trebleA = 0.3;
    double glitchAge = 1.0e9, sliceLength = 0.0, sliceStart = 0.0, rolledOctaves = -1.0, rolledChaos = -1.0;
    int glitchStep = -1;
    Slice sequence[8], slice;
    double tapped = 0.0, blink = 0.0, flash = 0.0;
    float timeWas = -1.0f;
    bool started = false, snap = true, holdNow = true, falling = true, wasDown[4] {};
    std::atomic<float> lamps[4] {};
};
} // namespace pe
