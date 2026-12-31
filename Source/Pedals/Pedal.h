#pragma once

#include "Oversampler.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

namespace pe
{
/** How many pedals the board can hold at once. Each slot owns a fixed set of
    host parameters, so this also decides how many parameters Logic sees. */
constexpr int kMaxSlots = 8;

/** Every slot exposes this many knob parameters; a pedal uses as many as it needs.
    The first 6 date from version 1; knobs 7..12 were added later (parameter version 2) and
    13..20 after that (version 3, for the Bad Mood's hidden options) and 21..40 last
    (version 4, for the four-head echo and the reverb with a step sequencer). */
constexpr int kKnobsPerPedal = 40;

/** How many knob parameters existed before the board grew to 12 controls per pedal. */
constexpr int kOriginalKnobsPerPedal = 6;

/** ... before it grew again to 20. */
constexpr int kVersion2KnobsPerPedal = 12;

/** ... and to 40. */
constexpr int kVersion3KnobsPerPedal = 20;

/** Knob positions handed to a pedal, normalised 0..1 (like a real pot's rotation). */
using KnobValues = std::array<float, kKnobsPerPedal>;

struct KnobSpec
{
    juce::String name;
    float defaultValue = 0.5f;
    /** Turns a normalised knob position into the text shown to the user. */
    std::function<juce::String (float)> format;
    /** Drawn as a two-way toggle switch instead of a knob: off below 0.5, on at or above. */
    bool isSwitch = false;
    /** With isSwitch: a three-position toggle. Bottom = 0, middle = 0.5, top = 1. */
    bool isThreeWay = false;
    /** Words printed beside a three-way switch: bottom, middle, top. A two-way switch prints
        [0] when off and [2] when on (instead of OFF/ON) if they're set. */
    std::array<juce::String, 3> positionNames {};
    /** Drawn as an extra stomp switch (with its own LED) next to the bypass footswitch. */
    bool isFootswitch = false;
    /** With isFootswitch: on only while held down (press-and-hold), like a soft-touch switch. */
    bool isMomentary = false;
    /** With isFootswitch: tap toggles off (0) / on (0.5); holding it down for longer than ~0.4 s
        sets 1 (on + held, e.g. freeze or overdub) until it's released, then back to on. */
    bool hasHold = false;
    /** When not empty: a rotary selector (Lovetone-style pointer knob) with one position per
        name. Position i of n is stored as i / (n - 1); read it back with rotaryIndex(). */
    std::vector<juce::String> rotaryNames {};
    /** What the control does, shown (after its name) when the mouse rests on it or its light. */
    juce::String help {};
    /** Holds a few letters of something that's typed in (Skywave's message). It's saved and undone like any other, but
        the panel has no knob for it, so nothing can be mapped to it. */
    bool isText = false;
};

/** Which position a rotary selector with numPositions positions is in, from its 0..1 value. */
inline int rotaryIndex (float value, int numPositions) noexcept
{
    if (numPositions <= 1)
        return 0;
    return juce::jlimit (0, numPositions - 1, juce::roundToInt (value * (float) (numPositions - 1)));
}

/** The 0..1 value that selects position index of a rotary selector with numPositions positions. */
inline float rotaryValue (int index, int numPositions) noexcept
{
    return numPositions <= 1 ? 0.0f : (float) index / (float) (numPositions - 1);
}

struct PedalInfo
{
    juce::String id;        // stable identifier written into presets: never change it
    juce::String name;      // printed on the pedal
    juce::String maker;     // small text under the name
    juce::Colour colour;    // enclosure colour
    juce::Colour textColour;
    std::vector<KnobSpec> knobs; // at most kKnobsPerPedal
    juce::String menuNote {};    // shown after the name in the Add Pedal menu only ("Deco-style")
    bool hasLoop = false;        // other pedals can be run through it, between its SEND and its RECEIVE: see Pedal::send()
};

/** Base class for one pedal's DSP. Each pedal on the board is its own instance, made when it's put
    there, so it may keep its own filter/oversampling state freely. */
class Pedal
{
public:
    virtual ~Pedal() = default;

    virtual void prepare (double sampleRate, int maxBlockSize, int numChannels) = 0;
    virtual void reset() = 0;

    /** Process in place. Called on the audio thread: no allocation, no locks.
        The block has two channels whenever the plugin's output does, also on a mono track (then both start out the
        same). A pedal with one output treats each side by itself, so it leaves a stereo signal's picture alone; one
        that makes its own stereo picture from one input starts from the sum of both, so that neither side gets lost. */
    virtual void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) = 0;

    /** The host's tempo, sent before each process() call (120 when the host doesn't say). */
    virtual void setTempo (double /*bpm*/) {}

    /** Panel lights that follow the sound (level, envelope, LFO...). Read by the editor while
        audio runs, so a pedal that has any must keep them in atomics. */
    virtual float light (int /*index*/) const { return 0.0f; }

    /** How many samples late the sound comes out (oversampling filters). The board uses it to keep the
        two paths between a Splitter and a Mixer in step. */
    virtual int latencySamples() const { return 0; }

    /** Whether the pedal is in a feedback loop now, sent before each process() call. There every sample it holds the
        signal up changes the pitch the loop howls at, so one that oversamples passes this on to its Oversampler. */
    virtual void setInLoop (bool) {}

    /** Which knobs an LFO or the envelope follower is moving now (one bit each), sent before each block. A knob is
        smoothed to take the steps out of a hand's or the host's moves; one of these comes in small steps already, so a
        pedal may follow it more closely, and a fast LFO keeps its depth. */
    virtual void setMoving (std::uint64_t /*knobs*/) {}

    /** True for a pedal that listens to the guitar as it comes into the board (a noise gate behind a
        fuzz). It's handed that signal before each process() call. */
    virtual bool wantsKey() const { return false; }
    virtual void setKey (const float* const* /*channels*/, int /*numChannels*/, int /*numSamples*/) {}

    /** One sample, left and right. */
    using Sample = std::array<float, 2>;
    /** For a pedal with a loop (PedalInfo::hasLoop). While any pedal in the loop is on, the board doesn't call process():
        it calls send() with one sample, which turns it into what goes out to the loop, runs the pedals there on that
        sample, and calls receive() to turn what they made of it into the output. Then the next sample. That way what
        comes back can go straight in again. */
    virtual void send (Sample&, int /*channels*/, const KnobValues&) {}
    virtual void receive (Sample&, int /*channels*/, const KnobValues&) {}
};

struct PedalType
{
    PedalInfo info;
    std::function<std::unique_ptr<Pedal>()> create;
};

/** All pedals the plugin knows about, in the order they appear in the Add menu. */
const std::vector<PedalType>& getPedalTypes();

/** Index into getPedalTypes() for a saved id, or -1 if unknown. */
int findPedalType (const juce::String& id);

/** Whether a pedal can go on sounding, or start to, with nothing coming in: echoes, reverbs, loops and
    fuzzes that sing by themselves. A board without any of these may rest while the track is silent. */
bool canSoundByItself (int typeIndex);

/** Gives a pedal's controls their hover help, in the order of its knobs. */
inline PedalInfo withHelp (PedalInfo info, const std::vector<juce::String>& help)
{
    jassert (help.size() == info.knobs.size());
    for (size_t i = 0; i < juce::jmin (help.size(), info.knobs.size()); ++i)
        info.knobs[i].help = help[i];
    return info;
}

// Common knob display helpers
juce::String formatPercent (float normalised);
} // namespace pe
