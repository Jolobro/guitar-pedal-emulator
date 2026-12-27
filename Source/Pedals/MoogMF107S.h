#pragma once

// Moogerfooger MF-107S FreqBox: an oscillator played by the guitar.
//
//   in - DRIVE -+------------------------------- MIX - OUTPUT - out
//               +- hard sync -> VCO - VCA --------^
//               +- FM AMOUNT -> VCO    ^
//               +- envelope -----------+- ENV AMOUNT -> VCO
//
// From the manuals: VCO 25 Hz-1.6 kHz on the panel (up to 20 kHz when swept); WAVEFORM crossfades
// triangle, sawtooth, square, narrow pulse; SYNC restarts the wave on every cycle of the input; the
// envelope sweeps the pitch up to 8 octaves, either way on the S version, and always sets the
// oscillator's loudness, ripple included; FM is linear and takes the driven signal.
// Guesses: FM depth, the narrowest pulse (8%), the envelope's times, the sync comparator's 10 mV
// threshold, the oscillator's level (its peaks a little above the input's average).

#include "MoogerParts.h"

namespace pe
{
namespace moog107
{
class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { freq, sync, waveform, drive, output, envAmount, fmAmount, mix };

    static double oscillatorHz (double v) noexcept { return mf::expRange (v, 25.0, 1600.0); }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        follower.prepare (fs);
        follower.setTimes (0.003, 0.060);
        reset();
    }
    void reset()
    {
        input.reset();
        follower.reset();
        phase = held = lastIn = dryHeld = 0.0;
        armed = false;
    }
    void setControls (const KnobValues& k)
    {
        gain = mf::levelGain (k[drive]);
        out = mf::levelGain (k[output]);
        wet = k[mix];
        base = std::log2 (oscillatorHz (k[freq]));
        octaves = 8.0 * (2.0 * k[envAmount] - 1.0);
        fm = 8.0 * std::pow ((double) k[fmAmount], 2.0);
        synced = k[sync] >= 0.5f;
        // triangle -> sawtooth -> square -> pulse
        const auto w = 3.0 * k[waveform];
        const auto toSaw = std::clamp (w, 0.0, 1.0), toSquare = std::clamp (w - 1.0, 0.0, 1.0);
        tri = 1.0 - toSaw;
        saw = toSaw * (1.0 - toSquare);
        sq = toSquare * 0.8;
        width = 0.5 - 0.42 * std::clamp (w - 2.0, 0.0, 1.0);
    }
    double process (double x) noexcept
    {
        const auto in = input.process (x, gain);
        follower.process (in);

        const auto hertz = std::clamp (std::exp2 (base + octaves * follower.control()) * std::max (0.0, 1.0 + fm * in), 0.0, std::min (20000.0, 0.2 * fs));
        const auto step = hertz / fs;

        // Each jump of the wave is smoothed over the two samples round it, so the output runs one behind.
        double before = 0.0, after = 0.0;
        // a comparator on the driven signal: fires on the way up through zero once it has been clearly below
        bool fire = false;
        double since = 0.0;
        if (in < -0.01)
            armed = true;
        else if (armed && in >= 0.0)
        {
            armed = false;
            fire = synced;
            since = std::clamp (in / std::max (1e-9, in - lastIn), 0.0, 0.999); // how long ago, in samples
        }
        lastIn = in;
        if (fire)
        {
            advance (step * (1.0 - since), step, since, before, after);
            jump (value (0.0) - value (phase), since, before, after);
            phase = 0.0;
            advance (step * since, step, 0.0, before, after);
        }
        else
            advance (step, step, 0.0, before, after);

        const auto ready = held + before;
        held = value (phase) + after;
        const auto vco = ready * 1.15 * follower.average();
        const auto dry = dryHeld;
        dryHeld = in;
        return out * (dry + wet * (vco - dry));
    }
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? follower.control() : 0.0; }

private:
    double value (double p) const noexcept
    {
        const auto t = p < 0.5 ? 4.0 * p - 1.0 : 3.0 - 4.0 * p;
        return tri * t + saw * (2.0 * p - 1.0) + sq * ((p < width ? 1.0 : -1.0) - (2.0 * width - 1.0)); // no DC from the pulse
    }
    /** A step of height h that happened `ago` samples before this one. */
    static void jump (double h, double ago, double& before, double& after) noexcept
    {
        before += h * 0.5 * ago * ago;
        after -= h * 0.5 * (1.0 - ago) * (1.0 - ago);
    }
    /** Moves the phase on, noting the wave's own edges; `rest` = samples from the end of this move to now. */
    void advance (double distance, double step, double rest, double& before, double& after) noexcept
    {
        const auto start = phase, end = phase + distance;
        if (step > 0.0)
        {
            if (sq > 0.0 && start < width && end >= width)
                jump (-2.0 * sq, std::min (1.0, (end - width) / step + rest), before, after);
            if (end >= 1.0)
                jump (2.0 * sq - 2.0 * saw, std::min (1.0, (end - 1.0) / step + rest), before, after);
        }
        phase = end >= 1.0 ? end - 1.0 : end;
    }

    double fs = 192000.0, gain = 1.0, out = 1.0, wet = 0.5, base = 8.0, octaves = 0.0, fm = 0.0;
    double tri = 1.0, saw = 0.0, sq = 0.0, width = 0.5;
    double phase = 0.0, held = 0.0, lastIn = 0.0, dryHeld = 0.0;
    bool synced = true, armed = false;
    mf::DriveStage input;
    mf::EnvelopeFollower follower;
};
} // namespace moog107

class MoogMF107S final : public CircuitPedal<moog107::Model>
{
public:
    MoogMF107S() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        return mf::makeInfo ("moogmf107s", "MF-107S FreqBox",
                             { { "Freq", 0.4f, [] (float v) { return mf::hz (moog107::Model::oscillatorHz (v)); } }, mf::rocker ("Sync", true, "Off", "On"),
                               { "Waveform", 0.667f, [] (float v)
                                 {
                                     const char* names[] { "Triangle", "Sawtooth", "Square", "Pulse" };
                                     const auto w = 3.0f * v;
                                     const auto i = juce::jlimit (0, 2, (int) w);
                                     const auto t = w - (float) i;
                                     return t < 0.04f ? juce::String (names[i]) : t > 0.96f ? juce::String (names[i + 1])
                                                                                            : juce::String (names[i]) + " > " + names[i + 1] + " " + formatPercent (t);
                                 } },
                               mf::level ("Drive"), mf::level ("Output"), mf::bipolar ("Env Amount", 0.65f), mf::knob ("FM Amount", 0.2f), mf::knob ("Mix", 0.5f) });
    }
};
} // namespace pe
