#pragma once

// Parts shared by the eight Moogerfoogers (MF-101S ... MF-109S). No schematic of any of them was
// found, so these are behavioural models built from Moog's own manuals: the hardware ones
// (MF-101, 102, 103, 105M, 107, 108M with their specification pages) and the online manuals of
// the plug-in versions the user pictured. What is a number from a manual and what is a guess is
// listed at the top of each pedal's header. Signals are in volts.

#include "CircuitPedal.h"
#include "FairfieldParts.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pe::mf
{
using ehx::OnePole;
using ff::dbToGain;
using ff::gainToDb;
using lt::expRange;
using lt::onePole;
using lt::pi;

//==============================================================================
// DRIVE and OUTPUT

/** Both knobs run from -21 to +21 dB (MF-109S manual), 0 dB at noon. */
inline double levelDb (double v) noexcept { return (v - 0.5) * 42.0; }
inline double levelGain (double v) noexcept { return dbToGain (levelDb (v)); }

/** The input stage every Moogerfooger shares. Clean while the LEVEL light is green, "some low order
    distortion" in the yellow (around 0.5 V rms), then it runs into its rails, a little earlier on
    one side than the other. */
class DriveStage
{
public:
    void prepare (double fs) noexcept
    {
        input.setHz (12.0, fs);
        output.setHz (8.0, fs);
        fall = onePole (0.12, fs);
        reset();
    }
    void reset() noexcept
    {
        input.reset();
        output.reset();
        peak = 0.0;
    }
    double process (double x, double gain) noexcept
    {
        const auto v = gain * input.highpass (x);
        const auto a = std::abs (v);
        peak = a > peak ? a : peak + fall * (a - peak);
        return output.highpass (shape (v));
    }
    /** Peak volts in front of the clipping, for the LEVEL light. */
    double level() const noexcept { return peak; }

    static double shape (double v) noexcept
    {
        constexpr double rail = 1.25, bias = 0.12;
        static const double offset = std::tanh (bias), slope = 1.0 - offset * offset;
        return rail * (std::tanh (v / rail + bias) - offset) / slope;
    }

private:
    OnePole input, output;
    double peak = 0.0, fall = 0.001;
};

/** Rectifier and smoothing. average() is the mean rectified signal in volts; control() is the
    0..1 voltage the pedals steer with, reaching most of its travel by the time LEVEL is yellow. */
class EnvelopeFollower
{
public:
    void prepare (double newFs) noexcept
    {
        fs = newFs;
        setTimes (up, down);
        reset();
    }
    void reset() noexcept { first = value = 0.0; }
    void setTimes (double attack, double release) noexcept
    {
        up = attack;
        down = release;
        aUp = onePole (attack, fs);
        aDown = onePole (release, fs);
        aRipple = onePole (std::min (0.004, attack), fs);
    }
    /** FOLLOW RATE: 0 = slow and smooth, 1 = fast; `range` widens both ends (the MF-109S). */
    void setRate (double v, double range = 1.0) noexcept
    {
        setTimes (expRange (v, 0.060 * range, 0.002 / range), expRange (v, 0.50 * range, 0.030 / range));
    }
    double process (double x) noexcept
    {
        first += aRipple * (std::abs (x) - first);
        value += (first > value ? aUp : aDown) * (first - value);
        return value;
    }
    double average() const noexcept { return value; }
    double control() const noexcept { return std::tanh (3.0 * value); }

private:
    double fs = 48000.0, up = 0.003, down = 0.05;
    double aUp = 0.1, aDown = 0.01, aRipple = 0.1, first = 0.0, value = 0.0;
};

//==============================================================================
// Tempo sync

/** The divisions a synced RATE knob steps through, slow to fast: the table in the MF-105M manual,
    in MIDI clocks (24 to the quarter note). */
struct Division { double clocks; const char* name; };
inline constexpr std::array<Division, 20> divisions { {
    { 384, "4 bars" }, { 288, "3 bars" }, { 192, "2 bars" }, { 144, "1/1 D" }, { 96, "1/1" }, { 72, "1/2 D" }, { 64, "1/1 T" },
    { 48, "1/2" }, { 36, "1/4 D" }, { 32, "1/2 T" }, { 24, "1/4" }, { 18, "1/8 D" }, { 16, "1/4 T" }, { 12, "1/8" },
    { 9, "1/16 D" }, { 6, "1/16" }, { 4, "1/16 T" }, { 3, "1/32" }, { 2, "1/32 T" }, { 1.5, "1/64" } } };

/** Divisions short enough for the delay's SHORT range, short to long; LONG doubles them. */
inline constexpr std::array<Division, 9> timeDivisions { {
    { 3, "1/32" }, { 4, "1/16 T" }, { 6, "1/16" }, { 8, "1/8 T" }, { 9, "1/16 D" }, { 12, "1/8" }, { 16, "1/4 T" }, { 18, "1/8 D" }, { 24, "1/4" } } };

template <size_t N>
const Division& pickDivision (const std::array<Division, N>& table, double v) noexcept
{
    return table[(size_t) std::clamp ((int) std::lround (v * (double) (N - 1)), 0, (int) N - 1)];
}
inline double divisionHz (double v, double bpm) noexcept { return bpm * 24.0 / (60.0 * pickDivision (divisions, v).clocks); }
inline double divisionSeconds (double clocks, double bpm) noexcept { return 60.0 * clocks / (24.0 * bpm); }

//==============================================================================
/** The LFO of the MF-104 and MF-108 (six shapes, in the order printed round the selector); the
    simpler pedals use its triangle, square and sine. Runs -1..1. */
class Lfo
{
public:
    enum Wave { sine, triangle, square, sawtooth, ramp, random };

    void prepare (double newFs) noexcept { fs = newFs; reset(); }
    void reset() noexcept
    {
        phase = 0.0;
        noise.state = 4711u;
        held = noise.next();
        edge = 0.0;
        edgeSpeed = onePole (0.0004, fs);
    }
    /** The value next() last returned. */
    double last() const noexcept { return edge; }
    double next (double hz, int wave) noexcept
    {
        phase += std::min (hz / fs, 0.5);
        if (phase >= 1.0)
        {
            phase -= std::floor (phase);
            held = noise.next();
        }
        switch (wave)
        {
            case sine: return edge = std::sin (2.0 * pi * phase);
            case triangle: return edge = phase < 0.25 ? 4.0 * phase : phase < 0.75 ? 2.0 - 4.0 * phase : 4.0 * phase - 4.0;
            default: break;
        }
        // the shapes with jumps: slewed over a fraction of a millisecond, as a real voltage would be
        const auto target = wave == square ? (phase < 0.5 ? 1.0 : -1.0) : wave == sawtooth ? 1.0 - 2.0 * phase : wave == ramp ? 2.0 * phase - 1.0 : held;
        return edge += edgeSpeed * (target - edge);
    }

private:
    double fs = 48000.0, phase = 0.0, held = 0.0, edge = 0.0, edgeSpeed = 0.1;
    ff::Noise noise;
};

//==============================================================================
/** A bucket-brigade line the way the chip works: a fixed number of buckets pushed along by a clock.
    Samples are stored with the clock's running count and come out when the count has advanced by
    one whole line, so changing the delay time speeds up or slows down what is already inside (a
    square LFO gives steady pitch steps, the RANGE switch an octave), as on the real thing. */
class ClockedDelay
{
public:
    void prepare (double sampleRate, double maxSeconds)
    {
        fs = sampleRate;
        size_t n = 1;
        while (n < (size_t) std::ceil (maxSeconds * fs) + 16)
            n <<= 1;
        signal.assign (n, 0.0f);
        count.assign (n, 0.0);
        mask = (std::int64_t) n - 1;
        reset();
    }
    void reset() noexcept
    {
        std::fill (signal.begin(), signal.end(), 0.0f);
        fresh = true;
    }
    /** What leaves the line now, with the clock set for a delay of `seconds`. Then call write(). */
    double read (double seconds) noexcept
    {
        const auto step = 1.0 / (seconds * fs);
        if (fresh)
        {
            // pretend the clock has been running at this speed all along
            writePos = mask + 1;
            for (std::int64_t i = 0; i <= mask; ++i)
                count[(size_t) i] = (double) (i - writePos) * step;
            now = -step;
            readPos = std::max<std::int64_t> (1, writePos - (std::int64_t) std::ceil (seconds * fs) - 2);
            fresh = false;
        }
        now += step;
        const auto wanted = now - 1.0;
        readPos = std::max (readPos, writePos - mask + 2);
        while (readPos + 3 < writePos && count[(size_t) ((readPos + 1) & mask)] <= wanted)
            ++readPos;
        const auto c0 = count[(size_t) (readPos & mask)], c1 = count[(size_t) ((readPos + 1) & mask)];
        const auto t = std::clamp ((wanted - c0) / std::max (1e-12, c1 - c0), 0.0, 1.0);
        const double xm = signal[(size_t) ((readPos - 1) & mask)], x0 = signal[(size_t) (readPos & mask)],
                     x1 = signal[(size_t) ((readPos + 1) & mask)], x2 = signal[(size_t) ((readPos + 2) & mask)];
        const auto a = 0.5 * (x1 - xm), b = xm - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c = 0.5 * (x2 - xm) + 1.5 * (x0 - x1);
        return ((c * t + b) * t + a) * t + x0;
    }
    void write (double x) noexcept
    {
        signal[(size_t) (writePos & mask)] = (float) x;
        count[(size_t) (writePos & mask)] = now;
        ++writePos;
    }

private:
    double fs = 48000.0, now = 0.0;
    std::int64_t mask = 0, writePos = 0, readPos = 0;
    bool fresh = true;
    std::vector<float> signal;
    std::vector<double> count;
};

/** The delay time the LFO leaves: `position` is where TIME sits (0 shortest .. 1 longest, on a log
    scale). Turning AMOUNT up eats into TIME's travel so the result never leaves the range (manual). */
inline double sweptPosition (double position, double amount, double lfo) noexcept
{
    const auto depth = 0.03 * amount + 0.97 * std::pow (amount, 4.0); // ~2 octaves of 10:1 at 9
    return std::clamp (position * (1.0 - depth) + 0.5 * depth * (1.0 - lfo), 0.0, 1.0);
}

//==============================================================================
// Control descriptions

inline KnobSpec knob (const char* name, float v) { return { name, v, ff::dial }; }
/** -10 to 10 with nothing happening at noon. */
inline KnobSpec bipolar (const char* name, float v)
{
    return { name, v, [] (float x) { const auto n = 0.1f * (float) juce::roundToInt ((x * 20.0f - 10.0f) * 10.0f); return (n > 0.0f ? "+" : "") + juce::String (n, 1); } };
}
inline KnobSpec level (const char* name, float v = 0.5f)
{
    return { name, v, [] (float x) { const auto db = (float) levelDb (x); return (db > 0.04f ? "+" : "") + juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) + " dB"; } };
}
inline juce::String hz (double f)
{
    return f >= 1000.0 ? juce::String (f / 1000.0, 2) + " kHz" : juce::String (f, f < 1.0 ? 2 : f < 100.0 ? 1 : 0) + " Hz";
}
/** A RATE knob that can be synced: shows its speed and, after it, the division it means in sync. */
template <typename Map>
KnobSpec rate (const char* name, float v, Map map)
{
    return { name, v, [map] (float x) { return map (x) + " (sync " + pickDivision (divisions, x).name + ")"; } };
}
inline KnobSpec rocker (const char* name, bool right, const char* left, const char* rightName) { return ff::twoWay (name, right ? 1.0f : 0.0f, left, rightName); }
inline KnobSpec stomp (const char* name, bool momentary = false)
{
    KnobSpec k { name, 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
    k.isSwitch = k.isFootswitch = true;
    k.isMomentary = momentary;
    return k;
}
inline KnobSpec selector (const char* name, int index, std::vector<juce::String> names)
{
    KnobSpec k { name, rotaryValue (index, (int) names.size()), [names] (float v) { return names[(size_t) rotaryIndex (v, (int) names.size())]; } };
    k.rotaryNames = names;
    return k;
}
inline std::vector<juce::String> lfoNames() { return { "Sine", "Triangle", "Square", "Sawtooth", "Ramp", "Random" }; }

inline PedalInfo makeInfo (const char* id, const char* name, std::vector<KnobSpec> knobs)
{
    return { id, name, "Moog", juce::Colour (0xff1d1e20), juce::Colour (0xffe9eaec), std::move (knobs) };
}
} // namespace pe::mf
