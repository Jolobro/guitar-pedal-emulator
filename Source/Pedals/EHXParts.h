#pragma once

// Parts shared by the vintage Electro-Harmonix modulation pedals (Small Stone, Bad Stone,
// Small Clone, Echoflanger): simple filters, a variable-clock bucket-brigade delay line and
// a triangle LFO. Plain C++ apart from the LFO/taper helpers borrowed from LovetoneParts.h.

#include "LovetoneParts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace pe::ehx
{
using lt::audioTaper;
using lt::expRange;
using lt::Lfo;
using lt::onePole;
using lt::pi;

/** Topology-preserving one-pole low-pass (the high-pass is x - lp). */
struct OnePole
{
    double g = 0.5, s = 0.0;

    void setHz (double hz, double fs) noexcept
    {
        const auto w = std::tan (pi * std::clamp (hz, 1.0, 0.45 * fs) / fs);
        g = w / (1.0 + w);
    }
    double lowpass (double x) noexcept
    {
        const auto v = (x - s) * g;
        const auto y = v + s;
        s = y + v;
        return y;
    }
    double highpass (double x) noexcept { return x - lowpass (x); }
    void reset (double v = 0.0) noexcept { s = v; }
};

/** Two-pole state-variable low-pass (TPT form), for Sallen-Key style anti-alias filters. */
struct TwoPoleLp
{
    double g = 0.1, k = 1.414, s1 = 0.0, s2 = 0.0;

    void set (double hz, double q, double fs) noexcept
    {
        g = std::tan (pi * std::clamp (hz, 1.0, 0.45 * fs) / fs);
        k = 1.0 / std::max (0.1, q);
    }
    double process (double x) noexcept
    {
        const auto hp = (x - (k + g) * s1 - s2) / (1.0 + g * (k + g));
        const auto bp = g * hp + s1;
        s1 = g * hp + bp;
        const auto lp = g * bp + s2;
        s2 = g * bp + lp;
        return lp;
    }
    void reset() noexcept { s1 = s2 = 0.0; }
};

/** A bucket-brigade delay (Reticon SAD1024 here) as seen from its pins: a delay of
    stages / (2 * clock) seconds, filtered in and out by the pedal's anti-alias and
    reconstruction filters, whose top is limited by the clock (a BBD can only carry
    signal up to half its clock). The charge transfer is not perfect, so loud signals
    round off, and there is a little hiss. Signal in volts. */
class BbdLine
{
public:
    void prepare (double sampleRate, double maxDelaySeconds)
    {
        fs = sampleRate;
        buffer.assign ((size_t) nextPow2 ((int) std::ceil (maxDelaySeconds * fs) + 8), 0.0);
        mask = (int) buffer.size() - 1;
        reset();
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0);
        writePos = 0;
        inLp.reset();
        outLp.reset();
        inLp2.reset();
        outLp2.reset();
    }

    /** The filters' corner: the pedal's own filter (filterHz) or ~0.3 of the clock, whichever is lower. */
    void setBandwidth (double filterHz, double clockHz) noexcept
    {
        const auto hz = std::min (filterHz, 0.3 * clockHz);
        inLp.set (hz, 0.75, fs);
        outLp.set (hz, 0.75, fs);
        inLp2.set (hz * 1.3, 0.55, fs);
        outLp2.set (hz * 1.3, 0.55, fs);
    }

    /** Write one sample in and read the line delaySamples back. headroom ~ the chip's clip level (V). */
    double process (double x, double delaySamples, double headroom) noexcept
    {
        auto v = inLp2.process (inLp.process (x));
        v = headroom * std::tanh (v / headroom);
        // a touch of white noise (~-80 dB re 1 V) for the chip's hiss
        noise = noise * 1664525u + 1013904223u;
        v += 1.0e-4 * ((double) (noise >> 8) / 8388608.0 - 1.0);
        buffer[(size_t) writePos] = v;
        const auto y = read (std::clamp (delaySamples, 1.0, (double) buffer.size() - 4.0));
        writePos = (writePos + 1) & mask;
        return outLp2.process (outLp.process (y));
    }

private:
    static int nextPow2 (int n) noexcept
    {
        int p = 1;
        while (p < n)
            p <<= 1;
        return p;
    }

    double read (double samples) const noexcept
    {
        // 4-point Hermite; the newest sample (just written) sits at writePos
        const auto pos = (double) writePos - samples;
        const auto i = (int) std::floor (pos);
        const auto t = pos - i;
        auto at = [this] (int k) { return buffer[(size_t) (k & mask)]; };
        const auto xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const auto c1 = 0.5 * (x1 - xm1);
        const auto c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const auto c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    double fs = 48000.0;
    std::vector<double> buffer;
    int writePos = 0, mask = 0;
    TwoPoleLp inLp, outLp, inLp2, outLp2;
    std::uint32_t noise = 12345u;
};
} // namespace pe::ehx
