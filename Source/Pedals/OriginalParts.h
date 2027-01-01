#pragma once

#include "Pedal.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

/** What Jonah Audio's own pedals share that were designed on listening pages: Thin Ice, Murmuration, Twelve Clocks and All Clear on the
    first (Tools/Originals), Fault Line, Porch Light and Heliopause on the second (Tools/Originals2), and Wax & Wane on the third
    (Tools/Originals3). Each of them takes one real thing literally. The user kept every sound the pages' engines made, so the tests hold these pedals to them. Don't retune them. */
namespace pe::original
{
constexpr double twoPi = juce::MathConstants<double>::twoPi;

/** To the nearest whole number, halves up (as JavaScript does it; juce::roundToInt goes to the even one). */
inline int nearest (double v) noexcept { return (int) std::floor (v + 0.5); }

// How much of the way to go in one sample...
/** ...as a one-pole filter at a frequency, */
inline double shareAtHz (double hz, double rate) noexcept { return 1.0 - std::exp (-twoPi * hz / rate); }
/** ...to be most of the way there after a time, */
inline double shareIn (double seconds, double rate) noexcept { return 1.0 - std::exp (-1.0 / (seconds * rate)); }
/** ...and for a share that the page gave per sample at 44.1 kHz: as long as that takes, at any other rate. */
inline double shareLike44k (double share, double rate) noexcept { return 1.0 - std::pow (1.0 - share, 44100.0 / rate); }

/** A row of chances that's the same every time, so that a bounce repeats. */
class Chance
{
public:
    explicit Chance (std::uint32_t s = 1) : seed (s) {}
    /** 0 up to 1. */
    double next() noexcept
    {
        seed += 0x6D2B79F5u;
        auto t = (seed ^ (seed >> 15)) * (1u | seed);
        t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
        return (double) (t ^ (t >> 14)) / 4294967296.0;
    }

private:
    std::uint32_t seed;
};

/** Between the samples of a ring, on a smooth curve through four of them. The ring's length is a power of two, and mask is
    that less one; `late` counts back from the place that's written next. */
inline double readRing (const float* ring, int mask, int write, double late) noexcept
{
    const auto at = (double) write - late, whole = std::floor (at), f = at - whole;
    const auto i = (int) whole;
    const auto b = (double) ring[i & mask];
    if (f <= 0.0)
        return b;
    const auto a = (double) ring[(i - 1) & mask], c = (double) ring[(i + 1) & mask], d = (double) ring[(i + 2) & mask];
    return b + 0.5 * f * (c - a + f * (2.0 * a - 5.0 * b + 4.0 * c - d + f * (3.0 * (b - c) + d - a)));
}

/** Hears the picking: the moment a string is struck and, 5 ms later, how hard. */
class PickEar
{
public:
    void prepare (double newRate) noexcept
    {
        rate = newRate;
        attack = shareLike44k (0.08, rate);
        reset();
    }
    void reset() noexcept
    {
        fast = slow = top = force = 0.0;
        since = 1.0e9;
        wait = 0;
        struck = false;
    }
    void hear (double x) noexcept
    {
        const auto size = std::abs (x);
        fast += (size - fast) * (size > fast ? attack : 30.0 / rate);
        slow += (fast - slow) * 9.0 / rate;
        since += 1.0;
        struck = false;
        force = 0.0;
        if (fast > 1.55 * slow + 0.012 && since > 0.11 * rate)
        {
            since = 0.0;
            struck = true;
            wait = nearest (0.005 * rate);
            top = 0.0;
        }
        if (wait > 0)
        {
            top = juce::jmax (top, size);
            if (--wait == 0)
                force = juce::jlimit (0.05, 1.0, 2.2 * top);
        }
    }

    bool struck = false; // on this very sample
    double force = 0.0;  // 0.05 to 1 on the one sample where it's known, 0 on all others

private:
    double rate = 44100.0, attack = 0.08, fast = 0.0, slow = 0.0, since = 1.0e9, top = 0.0;
    int wait = 0;
};

/** Listens for the note, the YIN way (de Cheveigne and Kawahara, 2002): how far does the sound have to be moved to land on itself?
    It always listens at 11025 Hz, which is every fourth sample at 44.1 kHz: which note it picks out of a chord depends on that. */
class NoteEar
{
public:
    void prepare (double sampleRate) noexcept
    {
        perSample = juce::jmin (1.0, rate / sampleRate);
        dull = shareAtHz (950.0, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        ring.fill (0.0f);
        at = waited = 0;
        due = low1 = low2 = hz = 0.0;
        last = {};
    }

    void hear (double x) noexcept
    {
        const auto before = low2;
        low1 += (x - low1) * dull;
        low2 += (low1 - low2) * dull;
        due += perSample;
        if (due < 1.0)
            return;
        due -= 1.0;
        ring[(size_t) at] = (float) (low2 - (low2 - before) * due / perSample); // (it was due between the last two samples)
        at = (at + 1) % ringLength;
        if (++waited >= 48) // about every 4 ms
        {
            waited = 0;
            find();
        }
    }

    double hz = 0.0; // the note, or 0 before there was any

private:
    void find() noexcept
    {
        constexpr int length = window + longest + 2;
        auto power = 0.0;
        for (int i = 0; i < length; ++i)
        {
            const auto v = ring[(size_t) ((at - length + i + ringLength) % ringLength)];
            line[(size_t) i] = v;
            power += (double) v * v;
        }
        if (power / length < 1.0e-6)
            return;

        // how badly it fits when it's moved by so many samples, compared with all the shorter moves
        auto sum = 0.0;
        for (int t = 1; t <= longest + 1; ++t)
        {
            const auto d = difference (line.data(), line.data() + t);
            sum += d;
            apart[(size_t) t] = sum > 0.0 ? (float) (d * t / sum) : 1.0f;
        }
        // the first move that fits well, or else the one that fits best
        int best = 0;
        auto least = 9.0;
        for (int t = shortest; t <= longest; ++t)
        {
            const auto d = (double) apart[(size_t) t];
            const bool fits = d < 0.16 && d <= apart[(size_t) (t - 1)] && d < apart[(size_t) (t + 1)];
            if (fits || (d < least && t > shortest))
            {
                least = d;
                best = t;
            }
            if (fits)
                break;
        }
        if (best == 0 || least > 0.42)
            return;

        const auto a = (double) apart[(size_t) (best - 1)], b = (double) apart[(size_t) best], c = (double) apart[(size_t) (best + 1)], bend = a - 2.0 * b + c;
        const auto found = rate / (best + (bend > 1.0e-9 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / bend) : 0.0));
        if (least > 0.2 && hz > 0.0 && std::abs (std::log2 (found / hz)) > 0.2)
            return; // not sure, and far from where we were

        // of the last three, the one in the middle: a single slip doesn't count
        last = { last[1], last[2], found };
        if (const auto middle = juce::jmax (juce::jmin (last[0], last[1]), juce::jmin (juce::jmax (last[0], last[1]), last[2])); middle > 0.0)
            hz = middle;
    }

    /** All squared differences, added up: in sixteen sums side by side, so that the compiler can work out several at once. */
    static double difference (const float* a, const float* b) noexcept
    {
        constexpr int lanes = 16, whole = window / lanes * lanes;
        std::array<double, (size_t) lanes> sums {};
        for (int i = 0; i < whole; i += lanes)
            for (int k = 0; k < lanes; ++k)
            {
                const auto e = (double) a[i + k] - (double) b[i + k];
                sums[(size_t) k] += e * e;
            }
        for (int i = whole; i < window; ++i)
        {
            const auto e = (double) a[i] - (double) b[i];
            sums[(size_t) (i - whole)] += e * e;
        }
        auto sum = 0.0;
        for (const auto v : sums)
            sum += v;
        return sum;
    }

    static constexpr double rate = 11025.0;
    static constexpr int ringLength = 1024, window = 170, longest = (int) (rate / 72.0), shortest = (int) (rate / 1050.0); // 72 Hz to 1050
    std::array<float, (size_t) ringLength> ring {};
    std::array<float, (size_t) (window + longest + 2)> line {};
    std::array<float, (size_t) (longest + 2)> apart {};
    double perSample = 0.25, due = 0.0, dull = 0.0, low1 = 0.0, low2 = 0.0;
    int at = 0, waited = 0;
    std::array<double, 3> last {};
};

//==============================================================================
/** Runs a stage at twice the rate, so that the overtones it adds don't fold back into wrong notes: two rows of allpass filters
    (Valenzuela and Constantinides) that let nothing through above. It works sample by sample and holds the sound up by one or two of them. */
template <size_t Length>
class Twice
{
public:
    explicit constexpr Twice (const std::array<double, Length>& c) noexcept : filters (c) {}
    void reset() noexcept
    {
        in = {};
        out = {};
    }
    /** One sample becomes two. */
    std::array<double, 2> up (double x) noexcept { return run (in, x, x); }
    /** And back. */
    double down (double first, double second) noexcept
    {
        const auto rows = run (out, second, first);
        return 0.5 * (rows[0] + rows[1]);
    }

private:
    using Past = std::array<double, 2 * Length>;
    std::array<double, 2> run (Past& z, double a, double b) const noexcept
    {
        for (size_t i = 0, k = 0; i < Length; i += 2, k += 4)
        {
            const auto p = (a - z[k + 1]) * filters[i] + z[k], q = (b - z[k + 3]) * filters[i + 1] + z[k + 2];
            z[k] = a;
            z[k + 1] = p;
            z[k + 2] = b;
            z[k + 3] = q;
            a = p;
            b = q;
        }
        return { a, b };
    }

    std::array<double, Length> filters;
    Past in {}, out {};
};
/** For twice the rate: -75 dB above, 1.4 samples each way. And for twice that again: -79 dB, 0.6 samples. */
inline constexpr std::array<double, 6> twiceFilters { 0.068204076045, 0.240270357972, 0.448676235926, 0.641122367146, 0.799997563690, 0.934482235535 };
inline constexpr std::array<double, 4> twiceAgainFilters { 0.067013490646, 0.246876758233, 0.499129126676, 0.809598426383 };

/** The last two knobs of each of these pedals. In the middle, Mix has the guitar and the effect both in full. */
class MixAndVolume
{
public:
    void prepare (double rate) noexcept
    {
        slow = shareIn (0.02, rate);
        quick = shareIn (0.003, rate);
        fresh = true;
    }
    void reset() noexcept { fresh = true; }

    /** Now and then, with the two knobs, and whether an LFO moves them (see Pedal::setMoving). */
    void set (float mixKnob, float volumeKnob, bool mixMoves = false, bool volumeMoves = false) noexcept
    {
        mixTo = mixKnob;
        volumeTo = std::pow (10.0, volumeDb (volumeKnob) / 20.0);
        mixShare = mixMoves ? quick : slow;
        volumeShare = volumeMoves ? quick : slow;
        if (std::exchange (fresh, false))
        {
            mix = mixTo;
            volume = volumeTo;
        }
    }
    /** Once a sample, before of(). */
    void step() noexcept
    {
        mix += (mixTo - mix) * mixShare;
        volume += (volumeTo - volume) * volumeShare;
        dry = juce::jmin (1.0, 2.0 - 2.0 * mix);
        wet = juce::jmin (1.0, 2.0 * mix);
    }
    double of (double guitar, double effect) const noexcept { return (guitar * dry + effect * wet) * volume; }

    static double volumeDb (float v) noexcept { return 36.0 * (double) v - 24.0; }
    static float volumeKnob (float db) noexcept { return (db + 24.0f) / 36.0f; }

private:
    double slow = 0.0, quick = 0.0, mixShare = 0.0, volumeShare = 0.0;
    double mix = 0.5, mixTo = 0.5, volume = 1.0, volumeTo = 1.0, dry = 1.0, wet = 1.0;
    bool fresh = true;
};

//==============================================================================
/** Things that happen while the pedal plays (a stone that touches the ice, say), handed to the panel as lights: how many there
    have been, then the last few of them, three numbers each. */
template <int Length>
class Happenings
{
public:
    static constexpr int numLights = 1 + 3 * Length;

    void clear() noexcept { count.store (0, std::memory_order_relaxed); }
    void add (float kind, float size, float side) noexcept
    {
        const auto n = count.load (std::memory_order_relaxed);
        const auto at = 3 * (size_t) (n % Length);
        values[at].store (kind, std::memory_order_relaxed);
        values[at + 1].store (size, std::memory_order_relaxed);
        values[at + 2].store (side, std::memory_order_relaxed);
        count.store ((n + 1) % (1 << 22), std::memory_order_release);
    }
    float light (int i) const noexcept { return i == 0 ? (float) count.load (std::memory_order_acquire) : values[(size_t) (i - 1)].load (std::memory_order_relaxed); }

    /** The panel's end: calls use (kind, size, side) for everything that's new. It keeps count of the pedal and of its twin (see
        LivingFace) separately. */
    class Reader
    {
    public:
        template <typename GetLight, typename Use>
        void read (GetLight&& light, int firstLight, bool isTwin, Use&& use)
        {
            auto& seen = counts[isTwin ? 1 : 0];
            const auto now = (int) light (firstLight);
            if (seen < 0 || now < seen || (seen == 0 && now > 4 && ! isTwin)) // new here, or the pedal was off or started again
                seen = now;
            for (seen = juce::jmax (seen, now - Length); seen < now; ++seen)
            {
                const auto at = firstLight + 1 + 3 * (seen % Length);
                use (light (at), light (at + 1), light (at + 2));
            }
        }

    private:
        std::array<int, 2> counts { -1, 0 };
    };

private:
    std::array<std::atomic<float>, 3 * (size_t) Length> values {};
    std::atomic<int> count { 0 };
};

//==============================================================================
/** A stream of numbers for the panel (what a seismograph draws, say), handed over as lights: how many there have been, and then the
    last of them. Length is a power of two, and more than what comes in between two pictures. */
template <int Length>
class Stream
{
public:
    static constexpr int numLights = 1 + Length;

    void clear() noexcept { count.store (0, std::memory_order_relaxed); }
    void add (float v) noexcept
    {
        const auto n = count.load (std::memory_order_relaxed);
        values[(size_t) (n % Length)].store (v, std::memory_order_relaxed);
        count.store ((n + 1) % (1 << 22), std::memory_order_release);
    }
    float light (int i) const noexcept { return i == 0 ? (float) count.load (std::memory_order_acquire) : values[(size_t) (i - 1)].load (std::memory_order_relaxed); }

    /** The panel's end: calls use (value) for everything that's new. It keeps count of the pedal and of its twin (see LivingFace) separately. */
    class Reader
    {
    public:
        template <typename GetLight, typename Use>
        void read (GetLight&& light, int firstLight, bool isTwin, Use&& use)
        {
            auto& seen = counts[isTwin ? 1 : 0];
            const auto now = (int) light (firstLight);
            if (seen < 0 || now < seen) // new here, or the pedal was off or started again
                seen = now;
            for (seen = juce::jmax (seen, now - Length); seen < now; ++seen)
                use (light (firstLight + 1 + seen % Length));
        }

    private:
        std::array<int, 2> counts { -1, -1 };
    };

private:
    std::array<std::atomic<float>, (size_t) Length> values {};
    std::atomic<int> count { 0 };
};

//==============================================================================
// How the knobs' settings are written
inline juce::String outOfTen (float v) { return juce::String (10.0f * v, 1); }
inline juce::String timeText (double seconds)
{
    return seconds < 0.0095 ? juce::String (1000.0 * seconds, 1) + " ms" : seconds < 0.9995 ? juce::String (nearest (1000.0 * seconds)) + " ms" : juce::String (seconds, 1) + " s";
}
inline juce::String signedText (double v, const juce::String& unit, int decimals)
{
    const auto text = juce::String (std::abs (v), decimals);
    return (text.containsAnyOf ("123456789") ? (v > 0.0 ? "+" : "-") : "") + text + unit;
}

/** What a knob adds, out of ten, with a word for nothing. */
inline juce::String orNone (float v) { return v < 0.01f ? juce::String ("none") : outOfTen (v); }

inline KnobSpec mixSpec (float start)
{
    return { "Mix", start, [] (float v) { return v < 0.005f ? juce::String ("dry only") : v > 0.995f ? juce::String ("effect only") : std::abs (v - 0.5f) < 0.006f ? juce::String ("half, half")
                                               : v < 0.5f ? juce::String (juce::roundToInt (200.0f * v)) + "% effect" : juce::String (juce::roundToInt (200.0f - 200.0f * v)) + "% dry"; } };
}
inline KnobSpec volumeSpec (float db) { return { "Volume", MixAndVolume::volumeKnob (db), [] (float v) { return signedText (MixAndVolume::volumeDb (v), " dB", 1); } }; }
inline KnobSpec holdSpec (const juce::String& name)
{
    KnobSpec k { name, 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } };
    k.isFootswitch = k.isMomentary = true;
    return k;
}
inline const char* const mixHelp = "in the middle you hear your guitar and the effect, both in full. Left takes the effect down, right takes the guitar away.";
inline const char* const volumeHelp = "how loud it comes out.";
} // namespace pe::original
