#pragma once

// Moogerfooger MF-108S Cluster Flux: flanger, chorus and vibrato on a short bucket-brigade line.
//
//   in - DRIVE -+-------------------------------------------- MIX - OUTPUT - out
//               +-(+)- low-pass - bucket brigade - low-pass -+-^
//                  ^------------- +/- FEEDBACK --------------+     LFO -> clock
//
// From the manuals: TIME 0.6-10 ms (FLANGE) and 5-50 ms (CHORUS); FEEDBACK in both polarities with
// nothing at noon, oscillating from the fourth line either side; positive feedback peaks at every
// multiple of 1/TIME, negative at the odd halves; LFO 0.05-50 Hz, six shapes; AMOUNT narrows TIME's
// travel as it widens the sweep; LFO SYNC.
// Guesses: bandwidth 11 kHz (FLANGE) and 7 kHz (CHORUS), the buckets' clipping level. The hardware's
// right output carries the wet signal upside down; here both sides get the left output.

#include "MoogerParts.h"

namespace pe
{
namespace moog108
{
class Model
{
public:
    static constexpr int controlInterval = 16;
    static constexpr bool alwaysUpdate = false;
    enum Knob { time, range, feedback, drive, output, mix, wave, lfoRate, amount, sync };

    static double delaySeconds (double v, bool chorus) noexcept { return chorus ? mf::expRange (v, 0.005, 0.05) : mf::expRange (v, 0.0006, 0.01); }
    static double lfoHz (double v) noexcept { return mf::expRange (v, 0.05, 50.0); }

    void prepare (double newFs)
    {
        fs = newFs;
        input.prepare (fs);
        lfo.prepare (fs);
        line.prepare (fs, 0.055);
        coupling.setHz (20.0, fs);
        setRange();
        reset();
    }
    void reset()
    {
        input.reset();
        lfo.reset();
        line.reset();
        before.reset();
        after.reset();
        coupling.reset();
        noise.state = 555u;
    }
    void setTempo (double newBpm) noexcept { bpm = newBpm; updateRate(); }
    void setControls (const KnobValues& k)
    {
        gain = mf::levelGain (k[drive]);
        out = mf::levelGain (k[output]);
        wet = k[mix];
        const auto f = std::clamp (2.0 * k[feedback] - 1.0, -1.0, 1.0);
        loop = std::copysign (1.02 * std::pow (std::abs (f) / 0.8, 0.8), f);
        position = k[time];
        depth = k[amount];
        shape = rotaryIndex (k[wave], 6);
        rateKnob = k[lfoRate];
        synced = k[sync] >= 0.5f;
        if (const bool c = k[range] >= 0.5f; c != chorus)
        {
            chorus = c;
            setRange();
        }
        updateRate();
    }
    double process (double x) noexcept
    {
        const auto in = input.process (x, gain);
        const auto seconds = shortest * std::exp2 (octaves * mf::sweptPosition (position, depth, lfo.next (rate, shape)));
        // the filters' own delay is part of the time the maker quotes
        const auto delayed = coupling.highpass (after.process (line.read (std::max (seconds - filterDelay, 4.0 / fs))));
        constexpr double full = 1.5;
        const auto v = before.process (in + loop * delayed);
        line.write (full * std::tanh (v / full) + 1.5e-5 * noise.next());
        return out * (in + wet * (delayed - in));
    }
    double light (int i) const noexcept { return i == 0 ? input.level() : i == 1 ? 0.5 + 0.5 * lfo.last() : 0.0; }

private:
    void setRange() noexcept
    {
        const auto hz = chorus ? 7000.0 : 11000.0;
        before.set (hz, 0.707, fs);
        after.set (hz, 0.707, fs);
        filterDelay = 2.0 * 1.414 / (2.0 * mf::pi * hz);
        shortest = delaySeconds (0.0, chorus);
        octaves = std::log2 (delaySeconds (1.0, chorus) / shortest);
    }
    void updateRate() noexcept { rate = synced ? mf::divisionHz (rateKnob, bpm) : lfoHz (rateKnob); }

    double fs = 96000.0, gain = 1.0, out = 1.0, wet = 0.5, loop = 0.0, position = 0.5, depth = 0.0, rate = 1.0, rateKnob = 0.5, bpm = 120.0;
    double shortest = 0.0006, octaves = 4.0, filterDelay = 0.0;
    int shape = 0;
    bool chorus = false, synced = false;
    mf::DriveStage input;
    mf::Lfo lfo;
    mf::ClockedDelay line;
    ehx::TwoPoleLp before, after;
    mf::OnePole coupling;
    ff::Noise noise;
};
} // namespace moog108

class MoogMF108S final : public CircuitPedal<moog108::Model>
{
public:
    MoogMF108S() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        using M = moog108::Model;
        return mf::makeInfo ("moogmf108s", "MF-108S Cluster Flux",
                             { { "Time", 0.5f, [] (float v)
                                 { return juce::String (1000.0 * M::delaySeconds (v, false), 1) + " / " + juce::String (1000.0 * M::delaySeconds (v, true), 1) + " ms"; } },
                               mf::rocker ("Range", false, "Flange (0.6 - 10 ms)", "Chorus (5 - 50 ms)"), mf::bipolar ("Feedback", 0.7f),
                               mf::level ("Drive"), mf::level ("Output"), mf::knob ("Mix", 0.5f), mf::selector ("LFO Wave", 1, mf::lfoNames()),
                               mf::rate ("LFO Rate", 0.25f, [] (float v) { return mf::hz (M::lfoHz (v)); }), mf::knob ("LFO Amount", 0.8f),
                               mf::stomp ("LFO Sync") });
    }
};
} // namespace pe
