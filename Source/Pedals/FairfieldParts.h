#pragma once

// Parts shared by the Fairfield Circuitry pedals: the JFET feedback compressor (Accountant, and
// the first stage of Meet Maude), the random-voltage modulation (Shallow Water, Meet Maude), an
// envelope-driven low-pass "gate" (Shallow Water, Meet Maude, 20% More) and a JFET preamp curve.

#include "CircuitPedal.h"
#include "EHXParts.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace pe::ff
{
using ehx::OnePole;
using lt::audioTaper;
using lt::expRange;
using lt::onePole;
using lt::pi;

inline double dbToGain (double db) noexcept { return std::exp (db * 0.11512925464970229); }
inline double gainToDb (double g) noexcept { return 8.685889638065037 * std::log (std::max (g, 1e-9)); }

/** A common-source JFET stage's transfer curve for a signal already at its output level (volts):
    it rounds off early on one side (the JFET reaching its full current) and late on the other
    (cut-off at the rail), so it makes even harmonics first. Slope 1 at the origin. */
inline double jfetCurve (double v, double loLimit, double hiLimit) noexcept
{
    return v >= 0.0 ? hiLimit * std::tanh (v / hiLimit) : loLimit * std::tanh (v / loLimit);
}

/** White noise in -1..1; both channels start from the same seed, so a mono track stays mono. */
struct Noise
{
    std::uint32_t state = 22222u;
    double next() noexcept
    {
        state = state * 1664525u + 1013904223u;
        return (double) (state >> 8) / 8388608.0 - 1.0;
    }
};

/** A feedback compressor with a JFET as the bottom half of a voltage divider. The detector reads
    the output, so the threshold and ratio hold at the output: out - T = (in - T) / ratio (in dB).
    The JFET isn't a perfect resistor: its resistance depends on the signal across it, which adds
    a second harmonic that grows with gain reduction and level. */
class JfetCompressor
{
public:
    void prepare (double newFs) noexcept
    {
        fs = newFs;
        peakUp = onePole (0.0002, fs);
        peakDown = onePole (0.012, fs);
        release = onePole (0.5, fs);
        setRatio (ratio);
        reset();
    }
    void reset() noexcept { peak = 0.0; reduction = 0.0; gain = 1.0; }

    /** thresholdVolts: peak volts at the compressor's output. */
    void setThreshold (double thresholdVolts) noexcept { thresholdDb = gainToDb (thresholdVolts); }
    void setRatio (double r) noexcept
    {
        ratio = r;
        // the loop speeds the attack up by the ratio: slow the detector to match, so that the
        // closed loop takes the specified 5 ms at every ratio
        attack = onePole (0.005 * ratio, fs);
    }

    double process (double x) noexcept
    {
        // the divider: series resistor over the JFET's channel, whose conductance follows Vds
        const auto linear = x * gain;
        const auto depth = 1.0 - gain; // share of the divider current the JFET takes
        const auto skew = 0.35 * depth * std::tanh (linear / 0.25);
        const auto y = linear * (1.0 + skew);

        const auto a = std::abs (y);
        peak += (a > peak ? peakUp : peakDown) * (a - peak);
        const auto over = gainToDb (peak) - thresholdDb;
        constexpr double knee = 0.6; // dB at the output (several dB at the input): the JFET turns on gradually
        const auto soft = over > 12.0 * knee ? over : knee * std::log1p (std::exp (over / knee));
        const auto target = (ratio - 1.0) * soft;
        reduction += (target > reduction ? attack : release) * (target - reduction);
        gain = dbToGain (-reduction);
        return y;
    }

    double reductionDb() const noexcept { return reduction; }

private:
    double fs = 48000.0, thresholdDb = -23.0, ratio = 3.0;
    double peakUp = 0.1, peakDown = 0.01, attack = 0.01, release = 0.001;
    double peak = 0.0, reduction = 0.0, gain = 1.0;
};

/** Steps of random voltage (-1..1) at random intervals, run through a noise filter and an
    integrator whose time constant sets the slope of each step. */
class RandomSteps
{
public:
    void prepare (double newFs) noexcept { fs = newFs; reset(); }
    void reset() noexcept
    {
        rng.state = 777u;
        countdown = 0.0;
        step = filtered = out = 0.0;
        setSlope (slopeSeconds);
    }
    void setMeanInterval (double seconds) noexcept { interval = seconds; }
    void setSlope (double seconds) noexcept
    {
        slopeSeconds = seconds;
        slope = onePole (seconds, fs);
        noiseFilter = onePole (0.006, fs);
    }
    double next() noexcept
    {
        countdown -= 1.0 / (fs * interval); // in units of the mean interval, so RATE acts at once
        if (countdown <= 0.0)
        {
            countdown += 1.0 + 0.8 * rng.next();
            step = rng.next();
        }
        filtered += noiseFilter * (step - filtered);
        out += slope * (filtered - out);
        return out;
    }

private:
    double fs = 48000.0, interval = 0.5, slopeSeconds = 0.05, slope = 0.01, noiseFilter = 0.01;
    double countdown = 0.0, step = 0.0, filtered = 0.0, out = 0.0;
    Noise rng;
};

/** Rectifier and smoothing capacitor: rises fast, falls slowly. Volts in, volts out. */
struct Envelope
{
    double value = 0.0, up = 0.1, down = 0.001;
    void set (double attackSeconds, double releaseSeconds, double fs) noexcept
    {
        up = onePole (attackSeconds, fs);
        down = onePole (releaseSeconds, fs);
    }
    double process (double x) noexcept
    {
        const auto a = std::abs (x);
        value += (a > value ? up : down) * (a - value);
        return value;
    }
    void reset() noexcept { value = 0.0; }
};

/** Two-pole low-pass whose corner can move every sample (a topology-preserving filter, with a
    cheap tan approximation good to the top of its range). */
class MovingLowPass
{
public:
    void prepare (double newFs) noexcept { fs = newFs; reset(); }
    void reset() noexcept { s1 = s2 = 0.0; }
    double process (double x, double hz, double q) noexcept
    {
        const auto w = pi * std::clamp (hz, 5.0, 0.4 * fs) / fs;
        const auto w2 = w * w;
        const auto g = w * (15.0 - w2) / (15.0 - 6.0 * w2); // Pade tan
        const auto k = 1.0 / q;
        const auto hp = (x - (k + g) * s1 - s2) / (1.0 + g * (k + g));
        const auto bp = g * hp + s1;
        s1 = g * hp + bp;
        const auto lp = g * bp + s2;
        s2 = g * bp + lp;
        return lp;
    }

private:
    double fs = 48000.0, s1 = 0.0, s2 = 0.0;
};

/** Panel colours: bare aluminium, black stamped letters. */
inline PedalInfo makeInfo (const char* id, const char* name, std::vector<KnobSpec> knobs)
{
    return { id, name, "Fairfield Circuitry", juce::Colour (0xffb4b5b6), juce::Colour (0xff1c1c1d), std::move (knobs) };
}
inline juce::String dial (float v) { return juce::String (v * 10.0f, 1); }

inline KnobSpec knob (const char* name, float defaultValue) { return { name, defaultValue, dial }; }

/** A toggle: positions named bottom, middle, top (or left, middle, right). */
inline KnobSpec threeWay (const char* name, float defaultValue, std::array<juce::String, 3> names)
{
    KnobSpec k { name, defaultValue, [names] (float v) { return names[(size_t) juce::jlimit (0, 2, juce::roundToInt (v * 2.0f))]; } };
    k.isSwitch = k.isThreeWay = true;
    k.positionNames = names;
    return k;
}
inline KnobSpec twoWay (const char* name, float defaultValue, juce::String off, juce::String on)
{
    KnobSpec k { name, defaultValue, [off, on] (float v) { return v >= 0.5f ? on : off; } };
    k.isSwitch = true;
    k.positionNames = { off, {}, on };
    return k;
}
} // namespace pe::ff
