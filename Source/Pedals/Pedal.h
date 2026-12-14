#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace pe
{
/** How many pedals the board can hold at once. Each slot owns a fixed set of
    host parameters, so this also decides how many parameters Logic sees. */
constexpr int kMaxSlots = 8;

/** Every slot exposes this many knob parameters; a pedal uses as many as it needs.
    The first 6 date from version 1; knobs 7..12 were added later (parameter version 2). */
constexpr int kKnobsPerPedal = 12;

/** How many knob parameters existed before the board grew to 12 controls per pedal. */
constexpr int kOriginalKnobsPerPedal = 6;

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
};

/** Base class for one pedal's DSP. One instance per slot per pedal type,
    so a pedal may keep its own filter/oversampling state freely. */
class Pedal
{
public:
    virtual ~Pedal() = default;

    virtual void prepare (double sampleRate, int maxBlockSize, int numChannels) = 0;
    virtual void reset() = 0;

    /** Process in place. Called on the audio thread: no allocation, no locks. */
    virtual void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) = 0;

    /** The host's tempo, sent before each process() call (120 when the host doesn't say). */
    virtual void setTempo (double /*bpm*/) {}

    /** True when this pedal makes a stereo signal from a mono one (a ping-pong delay, say):
        on a mono track the board then processes in stereo from this pedal on. */
    virtual bool needsStereo (const KnobValues& /*knobs*/) const { return false; }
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

// Common knob display helpers
juce::String formatPercent (float normalised);
} // namespace pe
