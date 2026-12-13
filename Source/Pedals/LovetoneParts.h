#pragma once

// Parts shared by the Lovetone pedals: pot tapers, the green LED + photocell pairs
// Lovetone used for every modulated element (unsealed GL5537-style LDRs), and LFOs.
// Plain C++ with no JUCE.

#include <algorithm>
#include <cmath>

namespace pe::lt
{
constexpr double pi = 3.14159265358979323846;

/** Fraction of an audio-taper ("A") pot's resistance at rotation v (0..1): ~10% at noon. */
inline double audioTaper (double v) noexcept
{
    v = std::clamp (v, 0.0, 1.0);
    return (std::pow (10.0, 2.0 * v) - 1.0) / 99.0;
}

/** One-pole smoothing coefficient for a time constant in seconds. */
inline double onePole (double seconds, double sampleRate) noexcept
{
    return 1.0 - std::exp (-1.0 / (std::max (1e-6, seconds) * sampleRate));
}

/** Current (mA) through a green LED with series resistance rOhms when vVolts is across both.
    Forward drop about 2 V with a soft knee, so dim settings fade out instead of snapping off. */
inline double ledCurrentMa (double vVolts, double rOhms) noexcept
{
    constexpr double vf = 1.95, knee = 0.06;
    const auto x = (vVolts - vf) / knee;
    const auto soft = x > 30.0 ? x : std::log1p (std::exp (x));
    return 1000.0 * knee * soft / std::max (1.0, rOhms);
}

/** A photoresistor lit by a LED. Resistance falls with light as a power law, and it
    responds faster to light arriving than to light going away (the "optical" lag that
    gives these pedals their smooth, slightly lazy sweep). */
struct Ldr
{
    double rDark = 2.0e6;   // ohms in the dark
    double rAt1mA = 16.0e3; // ohms with 1 mA through the LED
    double gamma = 0.75;    // resistance ~ current^-gamma
    double tauOn = 0.008, tauOff = 0.035;

    void prepare (double sampleRate) noexcept
    {
        aOn = onePole (tauOn, sampleRate);
        aOff = onePole (tauOff, sampleRate);
    }
    void reset (double ledMa = 0.0) noexcept { light = std::max (0.0, ledMa); }

    /** Feed the LED current (mA) for one sample; returns the resistance in ohms. */
    double process (double ledMa) noexcept
    {
        const auto target = std::max (0.0, ledMa);
        light += (target > light ? aOn : aOff) * (target - light);
        return resistance();
    }
    double resistance() const noexcept
    {
        const auto g = 1.0 / rDark + std::pow (light, gamma) / rAt1mA;
        return 1.0 / g;
    }

    double light = 0.0, aOn = 0.1, aOff = 0.1;
};

/** Triangle/square LFO like an integrator + Schmitt trigger: the triangle runs -1..+1. */
struct Lfo
{
    double phase = 0.25; // 0..1; 0.25 = top of the triangle

    void advance (double hz, double sampleRate) noexcept
    {
        phase += hz / sampleRate;
        phase -= std::floor (phase);
    }
    double triangle() const noexcept { return phase < 0.5 ? 4.0 * phase - 1.0 : 3.0 - 4.0 * phase; }
    double square() const noexcept { return phase < 0.5 ? 1.0 : -1.0; }
    double sine() const noexcept { return std::sin (2.0 * pi * (phase - 0.25)); }
};

/** Frequency of an RC-timed LFO with a linear rate pot plus a series resistor.
    Clockwise = faster. Returns Hz for period = periodFactor * R * C. */
inline double rcLfoHz (double rate, double potOhms, double seriesOhms, double farads, double periodFactor = 4.0) noexcept
{
    const auto r = seriesOhms + potOhms * (1.0 - std::clamp (rate, 0.0, 1.0));
    return 1.0 / (periodFactor * r * farads);
}

/** Exponential knob mapping between two frequencies. */
inline double expRange (double v, double lo, double hi) noexcept
{
    return lo * std::pow (hi / lo, std::clamp (v, 0.0, 1.0));
}
} // namespace pe::lt
