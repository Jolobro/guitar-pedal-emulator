#pragma once

// Shared parts of the three pedals modelled on Strymon's designs (TwinDeck, DrumRunner, Afterglow).

#include "LostFoundParts.h"
#include "MoogerParts.h"

namespace pe
{
/** Names and small DSP blocks for the tape machines and the reverb. */
namespace reel
{
using lostfound::Buffer;
using lostfound::Rng;
using lostfound::SmoothRandom;
using lostfound::clamp01;
using lostfound::expMap;
using lostfound::lpCoeff;
using lostfound::nextPow2;
using lostfound::onePole;
using lostfound::pi;
using lostfound::softClip;
using lostfound::softLimit;
using lostfound::twoPi;
using ff::dbToGain;

/** A level knob: silent at zero, unity at noon, +topDb at the end. */
inline double levelAtNoon (double v, double topDb) noexcept
{
    return v <= 0.5 ? 4.0 * v * v : dbToGain (topDb * (2.0 * v - 1.0));
}
inline juce::String levelText (float v, double topDb)
{
    const double g = levelAtNoon (v, topDb);
    return g < 1.0e-4 ? juce::String ("Off") : juce::String (ff::gainToDb (g), 1) + " dB";
}
inline juce::String secondsText (double s)
{
    return std::abs (s) < 1.0 ? juce::String (s * 1000.0, std::abs (s) < 0.01 ? 2 : 0) + " ms" : juce::String (s, 2) + " s";
}
inline KnobSpec levelKnob (const char* name, float def, double topDb)
{
    return { name, def, [topDb] (float v) { return levelText (v, topDb); } };
}
inline KnobSpec percent (const char* name, float def) { return { name, def, formatPercent }; }
inline KnobSpec toggle (const char* name, bool on) { return ff::twoWay (name, on ? 1.0f : 0.0f, "Off", "On"); }

/** Second-order filters (RBJ), one set of coefficients for up to two channels. */
struct Biquad
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, z1[2] {}, z2[2] {};
    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0; }
    double process (int ch, double x) noexcept
    {
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }
    void lowPass (double hz, double q, double fs) noexcept { pass (hz, q, fs, false); }
    void highPass (double hz, double q, double fs) noexcept { pass (hz, q, fs, true); }
    void peak (double hz, double q, double db, double fs) noexcept
    {
        const double w = twoPi * juce::jmin (hz, 0.45 * fs) / fs, a = std::pow (10.0, db / 40.0), al = std::sin (w) / (2.0 * q), c = std::cos (w);
        set (1.0 + al * a, -2.0 * c, 1.0 - al * a, 1.0 + al / a, -2.0 * c, 1.0 - al / a);
    }

private:
    void pass (double hz, double q, double fs, bool high) noexcept
    {
        const double w = twoPi * juce::jmin (hz, 0.45 * fs) / fs, al = std::sin (w) / (2.0 * q), c = std::cos (w);
        const double k = high ? 1.0 + c : 1.0 - c;
        set (0.5 * k, high ? -k : k, 0.5 * k, 1.0 + al, -2.0 * c, 1.0 - al);
    }
    void set (double n0, double n1, double n2, double d0, double d1, double d2) noexcept
    {
        b0 = n0 / d0; b1 = n1 / d0; b2 = n2 / d0; a1 = d1 / d0; a2 = d2 / d0;
    }
};
} // namespace reel
} // namespace pe
