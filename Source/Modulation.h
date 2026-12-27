#pragma once

#include "Pedals/Pedal.h"

#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

/**
    What can move the controls on the board by itself: four LFOs, and an envelope follower that goes by how hard the
    guitar is played.

    - ModSources runs them. Once a block it works out where each of them is at every step (32 samples, two thirds of a
      millisecond).
    - ModLinks holds which of them moves which control, and how far.
    - The knob itself stays put. Its parameter belongs to the user and to Logic's automation; what an LFO does comes on
      top of that, on its way to the pedal.
*/
namespace pe
{
constexpr int kNumLfos = 4;
constexpr int kNumModSources = kNumLfos + 1; // and the envelope follower
constexpr int kEnvelope = kNumLfos;          // its number among them

/** "LFO 1" ... "LFO 4", "Envelope". */
inline juce::String modSourceName (int source) { return source == kEnvelope ? juce::String ("Envelope") : "LFO " + juce::String (source + 1); }

//==============================================================================
namespace lfo
{
enum Shape { sine, triangle, rampUp, rampDown, square, randomSteps, randomGlide, numShapes };

inline const juce::StringArray& shapeNames()
{
    static const juce::StringArray names { "Sine", "Triangle", "Ramp up", "Ramp down", "Square", "Random steps", "Random glide" };
    return names;
}

/** The number (-1..1) a random shape has for one of its cycles. Always the same one, so that a bounce sounds like the
    playback did. */
inline float randomFor (juce::int64 cycle, int which) noexcept
{
    auto z = (std::uint64_t) (cycle * kNumLfos + which) * 0x9e3779b97f4a7c15ull + 0x632be59bd9b4e019ull;
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
    z ^= z >> 31;
    return (float) (z >> 40) / (float) (1 << 23) - 1.0f;
}

/** An LFO's value (-1..1) at a position counted in cycles since the start. */
inline float valueAt (int shape, double position, int which = 0) noexcept
{
    const auto whole = std::floor (position);
    const auto phase = (float) (position - whole);
    const auto cycle = (juce::int64) whole;
    switch (shape)
    {
        case triangle: return phase < 0.25f ? 4.0f * phase : phase < 0.75f ? 2.0f - 4.0f * phase : 4.0f * phase - 4.0f;
        case rampUp: return 2.0f * phase - 1.0f;
        case rampDown: return 1.0f - 2.0f * phase;
        case square: return phase < 0.5f ? 1.0f : -1.0f;
        case randomSteps: return randomFor (cycle, which);
        case randomGlide:
        {
            const auto from = randomFor (cycle, which), to = randomFor (cycle + 1, which);
            return from + (to - from) * phase * phase * (3.0f - 2.0f * phase);
        }
        default: return std::sin (juce::MathConstants<float>::twoPi * phase);
    }
}

/** What the Rate knob means while the LFO runs by itself: 0.05 to 20 cycles a second, 1 in the middle. */
inline double hertz (float rate) noexcept { return 0.05 * std::pow (400.0, (double) juce::jlimit (0.0f, 1.0f, rate)); }

/** ... and while it keeps the song's time: how long one cycle takes. */
struct Length
{
    const char* name;
    double beats;
    bool inBars; // then it's this many bars
};
inline constexpr std::array<Length, 17> lengths { {
    { "8 bars", 8.0, true }, { "4 bars", 4.0, true }, { "2 bars", 2.0, true }, { "1 bar", 1.0, true },
    { "1/2 dotted", 3.0, false }, { "1/2", 2.0, false }, { "1/4 dotted", 1.5, false }, { "1/2 triplet", 4.0 / 3.0, false },
    { "1/4", 1.0, false }, { "1/8 dotted", 0.75, false }, { "1/4 triplet", 2.0 / 3.0, false }, { "1/8", 0.5, false },
    { "1/16 dotted", 0.375, false }, { "1/8 triplet", 1.0 / 3.0, false }, { "1/16", 0.25, false }, { "1/16 triplet", 1.0 / 6.0, false },
    { "1/32", 0.125, false } } };
inline const Length& lengthFor (float rate) noexcept { return lengths[(size_t) rotaryIndex (rate, (int) lengths.size())]; }

inline juce::String rateText (float rate, bool synced)
{
    if (synced)
        return lengthFor (rate).name;
    const auto hz = hertz (rate);
    return juce::String (hz, hz < 9.95 ? 2 : 1) + " Hz";
}
} // namespace lfo

//==============================================================================
/** Everything on the board that can be moved, numbered: the controls of the pedal in each slot, each slot's own on/off
    switch, and the Splitter's and the Mixer's. */
struct ModTarget
{
    static constexpr int perSlot = kKnobsPerPedal + 1; // the last one is the pedal's on/off switch
    static constexpr int firstSplit = kMaxSlots * perSlot, numSplit = 6, count = firstSplit + numSplit;

    static constexpr int knob (int slot, int knobIndex) noexcept { return slot * perSlot + knobIndex; }
    static constexpr int onOff (int slot) noexcept { return slot * perSlot + kKnobsPerPedal; }
    static constexpr int split (int control) noexcept { return firstSplit + control; }

    static constexpr bool isSplit (int target) noexcept { return target >= firstSplit && target < count; }
    /** The slot a target is in, or -1 for the Splitter's and the Mixer's. */
    static constexpr int slotOf (int target) noexcept { return target >= 0 && target < firstSplit ? target / perSlot : -1; }
    /** Its number in there (kKnobsPerPedal = the on/off switch), or which of the Splitter's and the Mixer's it is. */
    static constexpr int controlOf (int target) noexcept { return isSplit (target) ? target - firstSplit : target % perSlot; }
};

/** One source moving one control. The amount is a share of the control's whole travel, -1..1: an LFO swings it that far
    to either side of where it stands, the envelope pushes it that far from there. */
struct ModLink
{
    int source = 0, target = 0;
    float amount = 0.0f;
    bool operator== (const ModLink& other) const noexcept { return source == other.source && target == other.target && juce::exactlyEqual (amount, other.amount); }
};

/** Which source moves which control. The interface changes this while the audio thread reads it: every link is a number
    of its own, so neither ever waits for the other. */
class ModLinks
{
public:
    ModLinks() { clear(); }

    bool has (int source, int target) const noexcept { return isLink (at (source, target).load (std::memory_order_relaxed)); }
    /** 0 if there's no such link. */
    float get (int source, int target) const noexcept
    {
        const auto a = at (source, target).load (std::memory_order_relaxed);
        return isLink (a) ? a : 0.0f;
    }

    void set (int source, int target, float amount) noexcept
    {
        at (source, target).store (juce::jlimit (-1.0f, 1.0f, amount), std::memory_order_relaxed);
        masks[(size_t) groupOf (target)].fetch_or (bitOf (target));
        ++version;
    }

    void remove (int source, int target) noexcept
    {
        at (source, target).store (none, std::memory_order_relaxed);
        for (int s = 0; s < kNumModSources; ++s)
            if (has (s, target))
            {
                ++version;
                return;
            }
        masks[(size_t) groupOf (target)].fetch_and (~bitOf (target));
        ++version;
    }

    /** Everything that moved the pedal in a slot (kMaxSlots: the Splitter and the Mixer), for when it goes. */
    void removeSlot (int slot) noexcept
    {
        if (linkedIn (slot) == 0)
            return;
        const auto first = ModTarget::knob (slot, 0), end = juce::jmin (first + ModTarget::perSlot, (int) ModTarget::count);
        for (int t = first; t < end; ++t)
            for (int s = 0; s < kNumModSources; ++s)
                at (s, t).store (none, std::memory_order_relaxed);
        masks[(size_t) slot].store (0);
        ++version;
    }

    void clear() noexcept
    {
        for (auto& a : amounts)
            a.store (none, std::memory_order_relaxed);
        for (auto& m : masks)
            m.store (0);
        ++version;
    }

    /** Every link: those of the first source first, along its controls. */
    std::vector<ModLink> all() const
    {
        std::vector<ModLink> links;
        for (int s = 0; s < kNumModSources; ++s)
            for (int t = 0; t < ModTarget::count; ++t)
                if (has (s, t))
                    links.push_back ({ s, t, get (s, t) });
        return links;
    }

    void replaceAll (const std::vector<ModLink>& links) noexcept
    {
        clear();
        for (const auto& l : links)
            set (l.source, l.target, l.amount);
    }

    /** One bit for each control of the pedal in a slot that something moves (kMaxSlots: the Splitter's and the Mixer's). */
    std::uint64_t linkedIn (int slot) const noexcept { return masks[(size_t) slot].load(); }
    bool isEmpty() const noexcept
    {
        for (const auto& m : masks)
            if (m.load() != 0)
                return false;
        return true;
    }

    /** Changes whenever a link does. */
    int getVersion() const noexcept { return version.load(); }

    /** The links of one slot (or of the Splitter and the Mixer), as the audio thread uses them. */
    struct Moves
    {
        struct Move { int control = 0, source = 0; float amount = 0.0f; };
        std::array<Move, (size_t) (ModTarget::perSlot * kNumModSources)> list {};
        int count = 0;
        std::uint64_t controls = 0; // one bit for each control that moves

        bool any() const noexcept { return count > 0; }
    };
    void collect (int slot, Moves& moves) const noexcept
    {
        moves.count = 0;
        moves.controls = 0;
        for (auto bits = linkedIn (slot); bits != 0; bits &= bits - 1)
        {
            const auto control = std::countr_zero (bits);
            const auto target = slot < kMaxSlots ? ModTarget::knob (slot, control) : ModTarget::split (control);
            for (int s = 0; s < kNumModSources; ++s)
                if (const auto a = at (s, target).load (std::memory_order_relaxed); isLink (a) && ! juce::exactlyEqual (a, 0.0f))
                {
                    moves.list[(size_t) moves.count++] = { control, s, a };
                    moves.controls |= std::uint64_t (1) << control;
                }
        }
    }

private:
    static constexpr float none = -100.0f;
    static bool isLink (float a) noexcept { return a > -50.0f; }
    static size_t indexOf (int source, int target) noexcept { return (size_t) (source * ModTarget::count + target); }
    static int groupOf (int target) noexcept { return ModTarget::isSplit (target) ? kMaxSlots : ModTarget::slotOf (target); }
    static std::uint64_t bitOf (int target) noexcept { return std::uint64_t (1) << ModTarget::controlOf (target); }
    std::atomic<float>& at (int source, int target) noexcept { return amounts[indexOf (source, target)]; }
    const std::atomic<float>& at (int source, int target) const noexcept { return amounts[indexOf (source, target)]; }

    std::array<std::atomic<float>, (size_t) (kNumModSources * ModTarget::count)> amounts;
    std::array<std::atomic<std::uint64_t>, (size_t) kMaxSlots + 1> masks;
    std::atomic<int> version { 0 };
};

//==============================================================================
/** The LFOs and the envelope follower themselves. */
class ModSources
{
public:
    struct Lfo
    {
        float rate = 0.5f, depth = 1.0f; // knob positions
        int shape = lfo::sine;
        bool synced = false;
    };
    struct Envelope
    {
        float gainDb = 12.0f, attackMs = 10.0f, releaseMs = 200.0f, depth = 1.0f;
    };
    struct Settings
    {
        std::array<Lfo, (size_t) kNumLfos> lfos;
        Envelope envelope;
    };
    /** Where the song is. */
    struct Clock
    {
        double bpm = 120.0, beatsPerBar = 4.0;
        double beat = 0.0, seconds = 0.0; // since its start
        bool playing = false;
    };

    /** Where every source is at one step: the LFOs -1..1, the envelope 0..1, all before their Depth. */
    struct Step
    {
        std::array<float, (size_t) kNumModSources> value {}, depth {};
        /** How far a source pushes a control that has travel. */
        float push (int source, float amount) const noexcept { return amount * depth[(size_t) source] * value[(size_t) source]; }
        /** Whether it flips one that has only two positions. There the amount is how easily: at 100% an LFO flips it for
            half of every cycle, less of it for only the tip of the wave, and a negative amount takes the other half. The
            envelope flips it once the guitar is loud enough, or with a negative amount while it's quiet. (wasFlipped: it
            takes a little more to flip than to stay flipped, so that a dying note doesn't make it chatter.) */
        bool flips (int source, float amount, bool wasFlipped = false) const noexcept
        {
            const auto a = amount * depth[(size_t) source], v = value[(size_t) source];
            const bool isEnvelope = source == kEnvelope;
            const auto way = a > 0.0f ? v : isEnvelope ? 1.0f - v : -v;
            auto line = 1.0f - std::abs (a);
            if (isEnvelope)
                line = juce::jmax (0.02f, wasFlipped ? line - 0.06f : line);
            return ! juce::exactlyEqual (a, 0.0f) && way > line;
        }
    };

    void prepare (double newSampleRate, int maxBlockSize)
    {
        sampleRate = newSampleRate;
        stepSize = 32 << juce::jmax (0, juce::roundToInt (std::log2 (sampleRate / 48000.0)));
        const auto perStep = [this] (double seconds) { return (float) (1.0 - std::exp (-stepSize / (seconds * sampleRate))); };
        soften = perStep (0.0015);
        holdLength = juce::roundToInt (0.013 * sampleRate);
        fall = (float) std::exp (-1.0 / (0.015 * sampleRate));
        steps.resize ((size_t) (juce::jmax (1, maxBlockSize) / stepSize + 2));
        positions = {};
        last = {};
        held = level = 0.0f;
        holding = 0;
        wasPlaying = false;
    }

    /** Before the board plays a block, with what goes into its first pedal. */
    void run (const float* const* in, int channels, int numSamples, const Settings& settings, const Clock& clock)
    {
        const auto numSteps = (size_t) ((numSamples + stepSize - 1) / stepSize);
        if (steps.size() < numSteps)
            steps.resize (numSteps); // (a block longer than the host said they'd be)

        tempo.store (clock.bpm, std::memory_order_relaxed);
        bar.store (clock.beatsPerBar, std::memory_order_relaxed);
        const bool starting = clock.playing && ! wasPlaying;
        wasPlaying = clock.playing;
        for (int i = 0; i < kNumLfos; ++i)
        {
            const auto& set = settings.lfos[(size_t) i];
            auto& position = positions[(size_t) i];
            double perSample = 0.0; // cycles
            if (set.synced)
            {
                // with the song playing it goes by the song's position, so it's at the same place in every take
                const auto& length = lfo::lengthFor (set.rate);
                const auto beats = length.beats * (length.inBars ? clock.beatsPerBar : 1.0);
                perSample = clock.bpm / 60.0 / beats / sampleRate;
                if (clock.playing)
                    position = clock.beat / beats;
            }
            else
            {
                // by itself it keeps running, but playback always starts it from where the song is, for the same reason
                perSample = lfo::hertz (set.rate) / sampleRate;
                if (starting)
                    position = clock.seconds * lfo::hertz (set.rate);
            }
            for (size_t s = 0; s < numSteps; ++s)
            {
                // corners take a millisecond or two, or every one would click
                auto& now = last.value[(size_t) i];
                now += soften * (lfo::valueAt (set.shape, position + perSample * (double) ((int) s * stepSize), i) - now);
                steps[s].value[(size_t) i] = now;
                steps[s].depth[(size_t) i] = set.depth;
            }
            position += perSample * numSamples;
            phases[(size_t) i].store ((float) (position - std::floor (position)), std::memory_order_relaxed);
            cycles[(size_t) i].store ((juce::int64) std::floor (position), std::memory_order_relaxed);
        }

        const auto& env = settings.envelope;
        const auto perSampleRate = [this] (float ms) { return (float) (1.0 - std::exp (-1000.0 / ((double) juce::jmax (0.05f, ms) * sampleRate))); };
        const auto rise = perSampleRate (env.attackMs), drop = perSampleRate (env.releaseMs), gain = juce::Decibels::decibelsToGain (env.gainDb);
        for (size_t s = 0; s < numSteps; ++s)
        {
            const auto end = juce::jmin (numSamples, (int) (s + 1) * stepSize);
            for (int n = (int) s * stepSize; n < end; ++n)
            {
                // the loudest peak stands until a low string has had time for its next one: the follower rides over the
                // waveform instead of buzzing along with it
                auto now = 0.0f;
                for (int ch = 0; ch < channels; ++ch)
                    now = juce::jmax (now, std::abs (in[ch][n]));
                if (now >= held)
                {
                    held = now;
                    holding = holdLength;
                }
                else if (holding > 0)
                    --holding;
                else
                    held *= fall;
                level += (held > level ? rise : drop) * (held - level);
            }
            if (! std::isfinite (level))
                held = level = 0.0f;
            // up to 1, which it nears more and more slowly
            const auto x = level * gain;
            last.value[(size_t) kEnvelope] = x < 0.8f ? x : 1.0f - 0.2f * std::exp ((0.8f - x) / 0.2f);
            steps[s].value[(size_t) kEnvelope] = last.value[(size_t) kEnvelope];
            steps[s].depth[(size_t) kEnvelope] = env.depth;
        }

        if (numSteps > 0)
            for (size_t i = 0; i < (size_t) kNumModSources; ++i)
            {
                values[i].store (steps[numSteps - 1].value[i], std::memory_order_relaxed);
                last.depth[i] = steps[numSteps - 1].depth[i];
            }
    }

    /** How many samples each step lasts. */
    int samplesPerStep() const noexcept { return stepSize; }
    const Step& at (int step) const noexcept { return steps[(size_t) step]; }

    // ---- for the interface
    /** The latest value of a source, before its Depth. */
    float getValue (int source) const noexcept { return values[(size_t) source].load (std::memory_order_relaxed); }
    /** How fast an LFO would run with its knob here, in cycles a second, at the tempo the song last had. */
    double cyclesPerSecond (float rate, bool synced) const noexcept
    {
        if (! synced)
            return lfo::hertz (rate);
        const auto& length = lfo::lengthFor (rate);
        return tempo.load (std::memory_order_relaxed) / 60.0 / (length.beats * (length.inBars ? bar.load (std::memory_order_relaxed) : 1.0));
    }
    /** Where an LFO is, in cycles since the start. */
    double getPosition (int which) const noexcept
    {
        return (double) cycles[(size_t) which].load (std::memory_order_relaxed) + phases[(size_t) which].load (std::memory_order_relaxed);
    }

private:
    double sampleRate = 44100.0;
    int stepSize = 32, holdLength = 600, holding = 0;
    float soften = 1.0f, fall = 0.999f, held = 0.0f, level = 0.0f;
    std::array<double, (size_t) kNumLfos> positions {};
    Step last;
    std::vector<Step> steps { Step() };
    bool wasPlaying = false;
    std::array<std::atomic<float>, (size_t) kNumModSources> values {};
    std::array<std::atomic<float>, (size_t) kNumLfos> phases {};
    std::array<std::atomic<juce::int64>, (size_t) kNumLfos> cycles {};
    std::atomic<double> tempo { 120.0 }, bar { 4.0 };
};
} // namespace pe
