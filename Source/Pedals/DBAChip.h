#pragma once

// What the Death By Audio Space Bender and Rooms have in common: a program running on a small audio chip (a Spin FV-1, by
// all appearances: see either pedal), at that chip's own clock, whatever sample rate the project has.

#include "Pedal.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace pe
{
namespace dbachip
{
constexpr double chipRate = 32768.0;     // Hz: the watch crystal these chips are run from
constexpr double twoPi = juce::MathConstants<double>::twoPi;

inline double samples (double milliseconds) noexcept { return 0.001 * chipRate * milliseconds; }

/** How far a one-pole filter moves each sample. */
inline double rate (double hz, double fs = chipRate) noexcept { return 1.0 - std::exp (-twoPi * std::min (hz, 0.49 * fs) / fs); }
inline double rateFor (double seconds, double fs = chipRate) noexcept { return 1.0 - std::exp (-1.0 / (seconds * fs)); }

/** Straight up to about 0.6 of the limit, then rounding off to it. */
inline double soften (double x, double limit) noexcept
{
    const auto a = std::abs (x) / limit;
    if (a <= 0.6)
        return x;
    const auto over = (a - 0.6) / 0.4;
    return std::copysign (limit * (0.6 + 0.4 * over / std::sqrt (1.0 + over * over)), x);
}

struct Lowpass
{
    double y = 0.0;
    double process (double x, double a) noexcept { return y += a * (x - y); }
};

struct Highpass
{
    double low = 0.0;
    double process (double x, double a) noexcept { low += a * (x - low); return x - low; }
};

/** A knob as the chip sees it: it takes a moment to get there. */
struct Glide
{
    double now = 0.0;
    double to (double target, double a) noexcept { return now += a * (target - now); }
};

/** A delay line. Its length is a power of two; read (d) gives what was written d samples ago (1 = the last one). */
class Line
{
public:
    void prepare (double longest)
    {
        size_t n = 16;
        while ((double) n < longest + 8.0)
            n *= 2;
        data.assign (n, 0.0f);
        mask = n - 1;
        at = 0;
    }
    void reset() noexcept { std::fill (data.begin(), data.end(), 0.0f); }
    void write (double x) noexcept { data[at = (at + 1) & mask] = (float) x; }

    double read (int d) const noexcept { return data[(at + 1 - (size_t) d) & mask]; }

    /** In between samples, on a curve through the nearest four. */
    double read (double d) const noexcept
    {
        d = std::clamp (d, 2.0, (double) mask - 3.0);
        const auto whole = (int) d;
        const auto t = d - whole;
        const double before = read (whole - 1), a = read (whole), b = read (whole + 1), after = read (whole + 2);
        const auto c1 = 0.5 * (b - before), v = a - b, w = c1 + v, c3 = w + v + 0.5 * (after - a), c2 = w + c3;
        return ((c3 * t - c2) * t + c1) * t + a;
    }

private:
    std::vector<float> data;
    size_t mask = 0, at = 0;
};

/** An all-pass on a delay line: smears without colouring. */
class Allpass
{
public:
    void prepare (int samplesLong, double mostWobble = 0.0) { length = samplesLong; line.prepare (samplesLong + mostWobble); }
    void reset() noexcept { line.reset(); }
    double process (double x, double g) noexcept { return finish (x, line.read (length), g); }
    double process (double x, double g, double wobble) noexcept { return finish (x, line.read ((double) length + wobble), g); }

private:
    double finish (double x, double held, double g) noexcept
    {
        const auto in = x - g * held;
        line.write (in);
        return held + g * in;
    }
    Line line;
    int length = 1;
};

/** A fourth-order Butterworth low-pass. */
class Smooth4
{
public:
    void set (double hz, double fs) noexcept
    {
        const auto w = twoPi * std::min (hz, 0.45 * fs) / fs, cosine = std::cos (w);
        for (size_t i = 0; i < 2; ++i)
        {
            const auto alpha = std::sin (w) * std::cos (juce::MathConstants<double>::pi * (2.0 * (double) i + 1.0) / 8.0);
            b[i] = 0.5 * (1.0 - cosine) / (1.0 + alpha);
            a1[i] = -2.0 * cosine / (1.0 + alpha);
            a2[i] = (1.0 - alpha) / (1.0 + alpha);
        }
    }
    void reset() noexcept { s = {}; }
    double process (double x) noexcept
    {
        for (size_t i = 0; i < 2; ++i)
        {
            const auto y = b[i] * x + s[2 * i];
            s[2 * i] = 2.0 * b[i] * x - a1[i] * y + s[2 * i + 1];
            s[2 * i + 1] = b[i] * x - a2[i] * y;
            x = y;
        }
        return x;
    }

private:
    std::array<double, 2> b { 1.0, 1.0 }, a1 {}, a2 {};
    std::array<double, 4> s {};
};

/** Runs a program at the chip's clock inside the project's: what comes in is band-limited and read at the chip's sample
    times, what the program makes of it is read back at the project's and smoothed. */
template <size_t Ins, size_t Outs>
class Clocked
{
public:
    void prepare (double hostRate)
    {
        step = chipRate / hostRate;
        for (auto& f : before) f.set (14.5e3, hostRate);
        for (auto& f : after) f.set (14.5e3, hostRate);
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : before) f.reset();
        for (auto& f : after) f.reset();
        in = {};
        out = {};
        phase = 0.0;
    }

    /** One project sample. tick (const std::array<double, Ins>&) gives the chip's outputs as std::array<double, Outs>. */
    template <typename Tick>
    std::array<double, Outs> process (const std::array<double, Ins>& x, Tick&& tick) noexcept
    {
        for (size_t c = 0; c < Ins; ++c)
            push (in[c], before[c].process (x[c]));
        phase += step;
        while (phase >= 1.0)
        {
            phase -= 1.0;
            const auto t = 1.0 - phase / step; // where between the last two samples but one this falls
            std::array<double, Ins> now;
            for (size_t c = 0; c < Ins; ++c)
                now[c] = curve (in[c], t);
            const auto made = tick (now);
            for (size_t c = 0; c < Outs; ++c)
                push (out[c], made[c]);
        }
        std::array<double, Outs> y;
        for (size_t c = 0; c < Outs; ++c)
            y[c] = after[c].process (curve (out[c], phase));
        return y;
    }

private:
    using Four = std::array<double, 4>;
    static void push (Four& f, double x) noexcept { f = { f[1], f[2], f[3], x }; }
    static double curve (const Four& f, double t) noexcept
    {
        const auto c1 = 0.5 * (f[2] - f[0]), v = f[1] - f[2], w = c1 + v, c3 = w + v + 0.5 * (f[3] - f[1]), c2 = w + c3;
        return ((c3 * t - c2) * t + c1) * t + f[1];
    }

    std::array<Smooth4, Ins> before;
    std::array<Smooth4, Outs> after;
    std::array<Four, Ins> in {};
    std::array<Four, Outs> out {};
    double step = 0.7, phase = 0.0;
};

/** An op-amp's supply rails: straight between them. The clipping is averaged over the way from one sample to the next
    instead of taken at one instant (first-order antiderivative), which keeps it from ringing against the sample rate.
    What that costs in treble is put back beforehand (flat within 0.3 dB up to 10 kHz at 44.1 kHz). */
class Rails
{
public:
    void reset() noexcept { before = last = 0.0; }
    double process (double x, double limit) noexcept
    {
        const auto to = x + 0.27 * (x - before), step = to - last;
        const auto y = std::abs (step) > 1e-6 * limit ? (area (to, limit) - area (last, limit)) / step
                                                       : std::clamp (0.5 * (to + last), -limit, limit);
        before = x;
        last = to;
        return y;
    }

private:
    static double area (double x, double limit) noexcept
    {
        const auto a = std::abs (x);
        return a <= limit ? 0.5 * x * x : limit * a - 0.5 * limit * limit;
    }
    double before = 0.0, last = 0.0;
};
} // namespace dbachip
} // namespace pe
