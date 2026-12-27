#pragma once

// EBS MultiDrive (Black Label), a behavioural model: no readable schematic was found.
//
// From EBS's manual:
//   - DRIVE runs from 0 dB (clean) to 60 dB, into a "pure class A" circuit that imitates a preamp tube.
//   - STD keeps the low end out of the drive engine and passes it clean.
//   - TUBESIM is STD plus a second tube simulator: more harmonics, more compression, slightly less high-end attack.
//   - FLAT sends the whole spectrum through the engine: less low end left over, harder compression, fuzz-like up high.
//   - ACTIVE / PASSIVE sets the nominal input: -8 or -20 dBV, so 12 dB less gain in ACTIVE.
//   - Effect bandwidth 35 Hz - 12 kHz.
//
// Judgment calls: the steep 200 Hz split in STD and TUBESIM; the shape of DRIVE (the manual's "clean, edgy" sample
// has it at 3 o'clock, so most of the gain comes late); the engine as two lopsided soft clippers sharing the gain;
// everything inside the second simulator; VOLUME's +20 dB maximum.

#include "CircuitPedal.h"

namespace pe
{
namespace multidrive
{
/** First-order low-pass; the high-pass is what it leaves behind. */
struct OnePole
{
    double a = 0.0, s = 0.0;
    void set (double hz, double fs) noexcept { const auto g = std::tan (juce::MathConstants<double>::pi * hz / fs); a = g / (1.0 + g); }
    double low (double x) noexcept { const auto v = a * (x - s), y = v + s; s = y + v; return y; }
    double high (double x) noexcept { return x - low (x); }
};

/** Two-pole Butterworth low- and high-pass together. */
struct TwoPole
{
    struct Out { double low, high; };
    double g = 0.0, d = 1.0, s1 = 0.0, s2 = 0.0;
    static constexpr double k = 1.41421356237;
    void set (double hz, double fs) noexcept { g = std::tan (juce::MathConstants<double>::pi * hz / fs); d = 1.0 / (1.0 + g * (g + k)); }
    Out process (double x) noexcept
    {
        const auto high = (x - (g + k) * s1 - s2) * d;
        const auto band = g * high + s1; s1 = band + g * high;
        const auto low = g * band + s2; s2 = low + g * band;
        return { low, high };
    }
};

/** A class-A stage at rest at `bias`: soft both ways, but it runs out sooner on one side. Unity gain when quiet. */
inline double classA (double x, double ceiling, double bias) noexcept
{
    const auto t = std::tanh (bias);
    return ceiling * (std::tanh (x / ceiling + bias) - t) / (1.0 - t * t);
}

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { drive, volume, mode, input };
    enum Mode { flat, standard, tubeSim };

    void prepare (double fs)
    {
        for (auto& f : split)
            f.set (200.0, fs);
        effectLow.set (25.0, fs);
        between.set (12.0, fs);
        after.set (12.0, fs);
        simOut.set (20.0, fs);
        top.set (12000.0, fs);
        simTop.set (4500.0, fs);
        attack = 1.0 - std::exp (-1.0 / (0.004 * fs));
        release = 1.0 - std::exp (-1.0 / (0.09 * fs));
        reset();
    }

    void reset() noexcept
    {
        for (auto* f : { &effectLow, &between, &after, &simOut, &top, &simTop })
            f->s = 0.0;
        for (auto& f : split)
            f.s1 = f.s2 = 0.0;
        envelope = 0.0;
    }

    void setControls (const KnobValues& k)
    {
        const auto db = 60.0 * (double) k[drive] * k[drive];
        half = std::pow (10.0, db / 40.0); // each of the two stages
        level = 11.0 * (std::pow (10.0, 2.0 * k[volume]) - 1.0) / 99.0;
        inputGain = k[input] >= 0.5f ? 0.2512 : 1.0;
        which = (Mode) rotaryIndex (k[mode], 3);
    }

    double process (double vin) noexcept
    {
        // the filters all keep running, so changing mode doesn't thump
        // (a Linkwitz-Riley crossover: steep, so the lows don't leak into 60 dB of gain, and its halves stay in
        // phase, so they never cancel around the split however much gain one of them gets)
        const auto both = split[0].process (vin);
        const auto low = split[1].process (both.low).low, high = split[2].process (both.high).high;
        const auto full = effectLow.high (vin);
        const auto x = inputGain * half * (which == flat ? full : high);

        const auto first = between.high (classA (x, 1.5, 0.35));
        auto y = after.high (classA (-half * first, 0.45, 0.35)); // each stage inverts, so they lean opposite ways
        if (which == tubeSim)
        {
            // the second simulator: hot, lopsided, and it backs off while a note is loud
            const auto e = std::abs (y);
            envelope += (e > envelope ? attack : release) * (e - envelope);
            const auto hot = 3.0 * y / (1.0 + 5.0 * envelope);
            y = 0.65 * simTop.low (simOut.high (classA (hot, 0.55, 0.6)));
        }
        y = -top.low (y); // back in phase with the clean lows
        return level * (which == flat ? y : y + low);
    }

private:
    std::array<TwoPole, 3> split;
    OnePole effectLow, between, after, simOut, top, simTop;
    double half = 1.0, level = 1.0, inputGain = 1.0, attack = 0.0, release = 0.0, envelope = 0.0;
    Mode which = standard;
};
} // namespace multidrive

class EBSMultiDrive final : public CircuitPedal<multidrive::Model>
{
public:
    EBSMultiDrive() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec mode { "Mode", 0.5f, [] (float v) { return juce::StringArray { "Flat", "Standard", "Tubesim" }[rotaryIndex (v, 3)]; } };
        mode.isSwitch = mode.isThreeWay = true;
        mode.positionNames = { "Flat", "Std", "Tubesim" };
        KnobSpec input { "Input", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Active" : "Passive"); } };
        input.isSwitch = true;
        input.positionNames = { "Passive", "", "Active" };
        return withHelp ({ "ebsmultidrive", "MultiDrive", "EBS",
                           juce::Colour (0xff1c1d20), juce::Colour (0xfff2f2f2),
                           { { "Drive", 0.5f, dial }, { "Volume", 0.5f, dial }, mode, input } },
                         { "Gain into the drive circuit, 0 to 60 dB. Most of it comes in the last half",
                           "Output level, with plenty left for a boost",
                           "Flat: distorts everything. Std: keeps the low end clean. Tubesim: Std with more harmonics and compression, softer attack",
                           "Active takes 12 dB off the drive, for hot signals (on the side of the real pedal)" });
    }
};
} // namespace pe
