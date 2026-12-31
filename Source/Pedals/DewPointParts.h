#pragma once

// What Dew Point is made of: an ear that hears which notes are being played, and the things that play along with them
// (mallets, water drops, a choir, birds), and the places it all happens in (echoes, open air, under water).

#include "Pedal.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace pe
{
namespace dewpoint
{
constexpr double twoPi = juce::MathConstants<double>::twoPi;

/** A row of chances that's the same every time, so that a bounce repeats. */
struct Chance
{
    explicit Chance (std::uint32_t s = 1) noexcept : seed (s) {}
    float next() noexcept // 0 .. 1
    {
        seed += 0x6D2B79F5u;
        auto t = (seed ^ (seed >> 15)) * (1u | seed);
        t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
        return (float) ((t ^ (t >> 14)) >> 8) / 16777216.0f;
    }
    float between (float a, float b) noexcept { return a + (b - a) * next(); }
    std::uint32_t seed;
};

/** How far a one-pole filter with this corner goes in one step. */
inline float shareOf (double hz, double rate) noexcept { return (float) (1.0 - std::exp (-twoPi * hz / rate)); }
/** How far something that takes about this long gets in one step. */
inline float shareIn (double seconds, double rate) noexcept { return (float) (1.0 - std::exp (-1.0 / (seconds * rate))); }

/** sin (2 pi x), for x from 0 to 1; off by less than 0.0002. */
inline float sine (float x) noexcept
{
    const auto t = x - 0.5f;                         // -0.5 .. 0.5, half a turn on
    const auto a = 8.0f * t - 16.0f * t * std::abs (t);
    return -(0.225f * (a * std::abs (a) - a) + a);
}

/** A gain that gets where it's going in a straight line, once per control step. */
struct Glide
{
    void aim (float target, int samples) noexcept { step = (target - now) / (float) samples; }
    void jump (float to) noexcept { now = to; step = 0.0f; }
    float next() noexcept { return now += step; }
    float now = 0.0f, step = 0.0f;
};

/** Between the samples, on a smooth curve through four of them. */
inline float curve (float a, float b, float c, float d, float f) noexcept
{
    return b + 0.5f * f * (c - a + f * (2.0f * a - 5.0f * b + 4.0f * c - d + f * (3.0f * (b - c) + d - a)));
}

/** A delay line. Its length is a power of two. */
struct Line
{
    void allocate (double samples)
    {
        size_t n = 16;
        while ((double) n < samples + 8.0)
            n *= 2;
        data.assign (n, 0.0f);
        mask = (int) n - 1;
        at = 0;
    }
    void clear() noexcept { std::fill (data.begin(), data.end(), 0.0f); }
    void write (float x) noexcept
    {
        at = (at + 1) & mask;
        data[(size_t) at] = x;
    }
    float back (int samples) const noexcept { return data[(size_t) ((at - samples) & mask)]; }
    /** late: at least 1 */
    float read (float late) const noexcept
    {
        const auto whole = (int) late;
        return curve (back (whole - 1), back (whole), back (whole + 1), back (whole + 2), late - (float) whole);
    }
    std::vector<float> data;
    int mask = 15, at = 0;
};

/** A two-pole filter that can be moved about while it works. */
struct Filter
{
    void set (double hz, double q, double rate) noexcept
    {
        g = (float) std::tan (juce::MathConstants<double>::pi * juce::jlimit (5.0, 0.47 * rate, hz) / rate);
        k = (float) (1.0 / q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() noexcept { s1 = s2 = 0.0f; }
    void run (float x) noexcept
    {
        const auto v3 = x - s2;
        band = a1 * s1 + a2 * v3;
        low = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * band - s1;
        s2 = 2.0f * low - s2;
        high = x - k * band - low;
    }
    float lowOf (float x) noexcept { run (x); return low; }
    float highOf (float x) noexcept { run (x); return high; }
    /** Unity at its middle. */
    float bandOf (float x) noexcept { run (x); return k * band; }

    float g = 0.1f, k = 1.0f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, s1 = 0.0f, s2 = 0.0f, low = 0.0f, band = 0.0f, high = 0.0f;
};

//==============================================================================
/** Hears which notes are sounding, also in a chord. The guitar goes through a row of narrow filters a semitone apart, and
    wherever one of them stands out among its neighbours there's a partial. Partials aren't notes yet: a pickup often hears a
    string's second to fifth much louder than the note itself. So it looks for the note that explains the most of them, takes
    away what that note explains, and looks again (after A. Klapuri's way of hearing chords). */
class Ear
{
public:
    static constexpr int bands = 56, most = 6;
    static constexpr double lowest = 69.2957; // C sharp, three semitones under a guitar's low E

    struct Note { int band = 0; float hz = 0.0f, level = 0.0f; };
    struct Notes
    {
        std::array<Note, (size_t) most> all;
        int count = 0;
        const Note* begin() const noexcept { return all.data(); }
        const Note* end() const noexcept { return all.data() + count; }
    };

    static double centreOf (int band) noexcept { return lowest * std::exp2 (band / 12.0); }
    static int bandOf (float hz) noexcept { return juce::roundToInt (12.0f * std::log2 (hz / (float) lowest)); }

    void prepare (double sampleRate)
    {
        step = juce::jmax (1, juce::roundToInt (sampleRate / 11500.0));
        rate = sampleRate / step;
        for (int i = 0; i < 3; ++i) // six poles, so that nothing from above folds back in between the notes
            keepOut[(size_t) i].set (2800.0, 0.5 / std::cos (juce::MathConstants<double>::pi * (2 * i + 1) / 12.0), sampleRate);
        for (int k = 0; k < bands; ++k)
        {
            const auto i = (size_t) k;
            const auto hz = centreOf (k), wide = 7.0 + 0.028 * hz, r = std::exp (-twoPi * wide / rate), w = twoPi * hz / rate;
            pr[i] = (float) (r * std::cos (w));
            pi[i] = (float) (r * std::sin (w));
            gain[i] = (float) (1.0 - r);
            turnRe[i] = (float) std::cos (w * stride);
            turnIm[i] = (float) -std::sin (w * stride);
            settles[i] = (float) (1.0 / (twoPi * wide));
        }
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : keepOut) f.reset();
        for (auto* a : { &re1, &im1, &re2, &im2, &wasRe, &wasIm, &level })
            a->fill (0.0f);
        wait = untilLook = found = 0;
        loudest = 0.0f;
    }

    /** True when there's something new to look at, about 1400 times a second. */
    bool push (float x) noexcept
    {
        for (auto& f : keepOut)
            x = f.lowOf (x);
        if (++wait < step)
            return false;
        wait = 0;
        for (size_t k = 0; k < (size_t) bands; ++k)
        {
            const auto a = re1[k] * pr[k] - im1[k] * pi[k] + x * gain[k], b = re1[k] * pi[k] + im1[k] * pr[k];
            const auto c = re2[k] * pr[k] - im2[k] * pi[k] + a * gain[k], d = re2[k] * pi[k] + im2[k] * pr[k] + b * gain[k];
            re1[k] = a, im1[k] = b, re2[k] = c, im2[k] = d;
        }
        if (++untilLook < stride)
            return false;
        untilLook = 0;
        look();
        return true;
    }
    double looksPerSecond() const noexcept { return rate / stride; }

    /** The notes that explain what's sounding, the clearest first. */
    Notes hear() const noexcept
    {
        std::array<float, mostPeaks> left {};
        for (size_t i = 0; i < (size_t) found; ++i)
            left[i] = peaks[i].level;
        return explain (left);
    }

    /** Only the notes that have come in since the bands were as loud as `before`, which was this many seconds ago. */
    Notes hearSince (const std::array<float, (size_t) bands>& before, float seconds) const noexcept
    {
        std::array<float, mostPeaks> left {};
        for (size_t i = 0; i < (size_t) found; ++i)
        {
            const auto k = (size_t) peaks[i].band;
            // the low bands take longest to come up: how loud are they going to be?
            const auto t = seconds / settles[k], share = juce::jmax (0.2f, 1.0f - (1.0f + t) * std::exp (-t));
            left[i] = juce::jmax (0.0f, peaks[i].level - before[k] * juce::jmax (0.75f, 1.0f - 2.5f * seconds)) / share;
        }
        return explain (left);
    }

    std::array<float, (size_t) bands> level {};
    float loudest = 0.0f;

private:
    static constexpr int mostPeaks = 24, stride = 8, harmonics = 10;

    void look() noexcept
    {
        loudest = 0.0f;
        for (size_t k = 0; k < (size_t) bands; ++k)
        {
            level[k] = 2.0f * std::sqrt (re2[k] * re2[k] + im2[k] * im2[k]);
            loudest = juce::jmax (loudest, level[k]);
        }
        found = 0;
        peakAt.fill (-1);
        const auto least = juce::jmax (3.0e-4f, 0.03f * loudest);
        for (int band = 1; band < bands - 1 && found < mostPeaks; ++band)
        {
            const auto k = (size_t) band;
            if (level[k] < least || level[k] <= level[k - 1] || level[k] < level[k + 1])
                continue;
            // how far it has turned since the last look, less what the middle of the band would have
            const auto re = re2[k] * wasRe[k] + im2[k] * wasIm[k], im = im2[k] * wasRe[k] - re2[k] * wasIm[k];
            const auto off = std::atan2 (re * turnIm[k] + im * turnRe[k], re * turnRe[k] - im * turnIm[k]);
            const auto hz = (float) centreOf (band) + off * (float) (rate / (twoPi * stride));
            if (std::abs (12.0f * std::log2 (juce::jmax (1.0f, hz) / (float) centreOf (band))) < 0.85f)
            {
                peakAt[k] = found;
                peaks[(size_t) found++] = { band, hz, level[k] };
            }
        }
        wasRe = re2;
        wasIm = im2;
    }

    /** The peak at a frequency, or -1. */
    int peakNear (float hz) const noexcept
    {
        const auto band = bandOf (hz);
        for (int k = juce::jmax (0, band - 1); k <= juce::jmin (bands - 1, band + 1); ++k)
            if (const auto i = peakAt[(size_t) k]; i >= 0 && std::abs (peaks[(size_t) i].hz / hz - 1.0f) < 0.024f)
                return i;
        return -1;
    }

    Notes explain (std::array<float, mostPeaks> left) const noexcept
    {
        const auto all = left;
        // how much each harmonic says about a note being there
        static constexpr std::array<float, (size_t) harmonics> says { 1.0f, 0.92f, 0.78f, 0.62f, 0.48f, 0.36f, 0.27f, 0.20f, 0.15f, 0.12f };
        const auto top = 0.97f * (float) centreOf (bands - 2);
        Notes notes;
        auto first = 0.0f;
        for (int round = 0; round < 9 && notes.count < most; ++round)
        {
            auto best = 0.0f, bestHz = 0.0f, bestNews = 0.0f;
            for (size_t i = 0; i < (size_t) found; ++i)
            {
                if (left[i] <= 0.0f)
                    continue;
                for (int h = 1; h <= 4; ++h) // whose harmonic could this one be?
                {
                    const auto hz = peaks[i].hz / (float) h;
                    if (hz < 72.0f)
                        break;
                    auto sum = 0.0f, missing = 0.0f, together = 0.0f, weights = 0.0f, inAll = 1.0e-9f;
                    bool hasFirst = false, hasSecond = false, hasThird = false;
                    for (int j = 1; j <= harmonics && hz * (float) j < top; ++j)
                    {
                        const auto w = says[(size_t) j - 1];
                        const auto p = peakNear (hz * (float) j);
                        const auto l = p >= 0 ? left[(size_t) p] : 0.0f;
                        if (l > 0.0f)
                        {
                            sum += w * l;
                            together += w * l * peaks[(size_t) p].hz / (float) j;
                            weights += w * l;
                            inAll += w * all[(size_t) p];
                            (j == 1 ? hasFirst : j == 2 ? hasSecond : j == 3 ? hasThird : hasThird) = true;
                        }
                        else if (j <= 5)
                            missing += w;
                    }
                    if (! hasFirst && ! (hasSecond && hasThird))
                        continue;
                    const auto score = sum - 0.22f * missing * left[i];
                    if (score > best)
                    {
                        best = score;
                        bestHz = together / weights;
                        bestNews = sum / inAll;
                    }
                }
            }
            if (best <= 0.0f || best < 0.14f * first)
                break;
            first = juce::jmax (first, best);

            // take away what this note explains: its harmonics go up and down smoothly, so whatever sticks out belongs to another one
            std::array<int, (size_t) harmonics + 2> at;
            at.fill (-1);
            for (int j = 1; j <= harmonics && bestHz * (float) j < top; ++j)
                at[(size_t) j] = peakNear (bestHz * (float) j);
            const auto leftAt = [&] (int j) { const auto p = at[(size_t) j]; return p >= 0 ? left[(size_t) p] : 0.0f; };
            std::array<float, (size_t) harmonics + 2> takes {};
            for (int j = 1; j <= harmonics; ++j)
                if (at[(size_t) j] >= 0)
                    takes[(size_t) j] = juce::jmin (leftAt (j), juce::jmax (0.35f * leftAt (j), 0.95f * juce::jmax (j > 1 ? leftAt (j - 1) : 0.0f, leftAt (j + 1), 0.4f * leftAt (1))));
            for (int j = 1; j <= harmonics; ++j)
                if (const auto p = at[(size_t) j]; p >= 0)
                    left[(size_t) p] = left[(size_t) p] - takes[(size_t) j] < 0.12f * peaks[(size_t) p].level ? 0.0f : left[(size_t) p] - takes[(size_t) j];

            const auto band = bandOf (bestHz);
            bool isKnown = band < 1 || band > bands - 2;
            for (const auto& n : notes)
                isKnown = isKnown || std::abs (n.band - band) <= 1;
            if (! isKnown && (bestNews > 0.45f || best > 0.6f * first)) // (what's mostly been explained already isn't a note)
                notes.all[(size_t) notes.count++] = { band, bestHz, 0.45f * best };
            else if (takes[1] + takes[2] + takes[3] <= 0.0f)
                break;
        }
        return notes;
    }

    double rate = 11025.0;
    int step = 4, wait = 0, untilLook = 0, found = 0;
    std::array<Filter, 3> keepOut;
    std::array<Note, mostPeaks> peaks;
    std::array<int, (size_t) bands> peakAt {};
    std::array<float, (size_t) bands> pr {}, pi {}, gain {}, turnRe {}, turnIm {}, settles {}, re1 {}, im1 {}, re2 {}, im2 {}, wasRe {}, wasIm {};
};

//==============================================================================
/** Things that ring when they're struck: a row of partials for each, every one with a decay of its own. */
class Mallets
{
public:
    static constexpr int voices = 28, parts = 8;
    struct Partial { float ratio, gain, seconds; };
    /** What it's made of. seconds: how long each partial takes to fade by 60 dB, for an A at 440 Hz. */
    struct Kind
    {
        std::array<Partial, (size_t) parts> partials;
        float level;        // so that they're all about as loud
        float shorter;      // how much sooner high notes fade: seconds go with pitch to this power
        float knock;        // the mallet itself
        float knockHz;
    };
    static const std::array<Kind, 5>& kinds() noexcept
    {
        static constexpr std::array<Kind, 5> all { {
            // Crystal: a digital bell, the sort that every computer made in 2007
            { { { { 1.0f, 1.0f, 2.2f }, { 1.0035f, 0.42f, 1.9f }, { 2.0f, 0.20f, 1.3f }, { 4.007f, 0.30f, 0.80f }, { 7.02f, 0.26f, 0.38f }, { 13.06f, 0.22f, 0.20f }, { 0.5f, 0.10f, 0.8f }, { 3.0f, 0.06f, 0.6f } } }, 0.80f, 0.45f, 0.16f, 6500.0f },
            // Kalimba: a steel tongue held at one end, and the box under it
            { { { { 1.0f, 1.0f, 1.15f }, { 2.0f, 0.07f, 0.5f }, { 5.92f, 0.23f, 0.17f }, { 6.05f, 0.10f, 0.12f }, { 15.1f, 0.07f, 0.045f }, { 0.5f, 0.12f, 0.09f }, { 1.002f, 0.30f, 0.9f }, { 3.0f, 0.03f, 0.3f } } }, 1.04f, 0.55f, 0.32f, 1500.0f },
            // Marimba: a bar tuned so that its second partial is two octaves up
            { { { { 1.0f, 1.0f, 0.72f }, { 3.98f, 0.24f, 0.13f }, { 9.2f, 0.10f, 0.04f }, { 1.0015f, 0.25f, 0.6f }, { 2.0f, 0.03f, 0.2f }, { 0.5f, 0.05f, 0.08f }, { 0.0f, 0.0f, 0.1f }, { 0.0f, 0.0f, 0.1f } } }, 1.28f, 0.65f, 0.42f, 700.0f },
            // Music box: a comb of small steel teeth
            { { { { 1.0f, 0.72f, 1.7f }, { 2.004f, 0.30f, 1.0f }, { 6.27f, 0.30f, 0.50f }, { 3.01f, 0.10f, 0.7f }, { 17.55f, 0.09f, 0.10f }, { 1.004f, 0.25f, 1.5f }, { 4.02f, 0.10f, 0.5f }, { 0.0f, 0.0f, 0.1f } } }, 1.18f, 0.40f, 0.16f, 6800.0f },
            // Firefly: a short bright synthesiser pluck
            { { { { 1.0f, 0.80f, 0.55f }, { 2.0f, 0.52f, 0.42f }, { 3.0f, 0.30f, 0.34f }, { 4.0f, 0.10f, 0.27f }, { 5.0f, 0.15f, 0.21f }, { 6.0f, 0.12f, 0.17f }, { 7.0f, 0.10f, 0.13f }, { 1.004f, 0.40f, 0.6f } } }, 1.28f, 0.30f, 0.05f, 4000.0f },
        } };
        return all;
    }

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        reset();
    }
    void reset() noexcept
    {
        for (auto& v : all)
            v = {};
        chance = Chance (71);
    }

    /** band: where the ear hears the note it belongs to, so that it can follow a bend; -1 = it stays where it is. */
    void strike (int kind, float hz, float loud, float pan, int band = -1, float ratio = 1.0f) noexcept
    {
        const auto claim = [] (const Voice& voice) { return voice.left > 0 ? voice.size : -1.0f; };
        auto& v = *std::min_element (all.begin(), all.end(), [&] (const Voice& a, const Voice& b) { return claim (a) < claim (b); });
        const auto& made = kinds()[(size_t) kind];
        v = {};
        v.kind = kind;
        v.hz = hz;
        v.band = band;
        v.ratio = ratio;
        const auto hard = juce::jlimit (0.25f, 1.6f, std::pow (juce::jmax (0.01f, loud) / 0.16f, 0.35f));
        const auto longer = std::pow (440.0f / hz, made.shorter);
        auto longest = 0.0f;
        for (size_t i = 0; i < (size_t) parts; ++i)
        {
            const auto& p = made.partials[i];
            if (p.gain <= 0.0f || p.ratio * hz > juce::jmin (17000.0, 0.45 * rate))
                continue;
            const auto seconds = juce::jlimit (0.02f, 6.0f, p.seconds * longer);
            v.fade[i] = (float) std::pow (10.0, -3.0 / (seconds * rate));
            v.re[i] = loud * made.level * p.gain * (p.ratio > 1.5f ? hard : 1.0f);
            longest = juce::jmax (longest, seconds);
        }
        v.left = (int) (longest * rate);
        v.size = loud;
        v.sizeFade = (float) std::pow (10.0, -3.0 / (juce::jmax (0.1f, longest) * rate));
        v.knock = loud * made.knock * hard;
        v.knockFade = (float) std::exp (-twoPi * 0.16 * made.knockHz / rate);
        v.knockShare = shareOf (made.knockHz, rate);
        const auto angle = 0.25f * juce::MathConstants<float>::pi * (1.0f + juce::jlimit (-1.0f, 1.0f, pan));
        v.toLeft = 1.41421f * std::cos (angle);
        v.toRight = 1.41421f * std::sin (angle);
        tune (v);
    }

    /** The note a voice belongs to has moved. */
    void follow (int band, int newBand, float hz) noexcept
    {
        for (auto& v : all)
            if (v.left > 0 && v.band == band)
            {
                v.band = newBand;
                if (const auto to = hz * v.ratio; std::abs (to / v.hz - 1.0f) > 0.0006f)
                {
                    v.hz += 0.12f * (to - v.hz);
                    tune (v);
                }
            }
    }
    /** From now on they ring at the pitch they have. */
    void letGo() noexcept
    {
        for (auto& v : all)
        {
            v.band = -1;
            v.isOld = true;
        }
    }
    /** Another chord: what was ringing before letGo() dies away within this many seconds. */
    void damp (float within) noexcept
    {
        const auto fade = (float) std::pow (10.0, -3.0 / (within * rate));
        for (auto& v : all)
            if (v.left > 0 && std::exchange (v.isOld, false))
            {
                for (auto& f : v.fade)
                    f = juce::jmin (f, fade);
                v.sizeFade = juce::jmin (v.sizeFade, fade);
                v.left = juce::jmin (v.left, (int) (within * rate));
                tune (v);
            }
    }

    void run (float& left, float& right) noexcept
    {
        for (auto& v : all)
        {
            if (v.left <= 0)
                continue;
            --v.left;
            auto sum = 0.0f;
            for (size_t i = 0; i < (size_t) parts; ++i)
            {
                const auto a = v.re[i] * v.cr[i] - v.im[i] * v.ci[i], b = v.re[i] * v.ci[i] + v.im[i] * v.cr[i];
                v.re[i] = a;
                v.im[i] = b;
                sum += b;
            }
            v.size *= v.sizeFade;
            if (v.knock > 1.0e-5f)
            {
                v.knockLow += (v.knock * (chance.next() - 0.5f) * 5.0f - v.knockLow) * v.knockShare;
                v.knock *= v.knockFade;
                sum += v.knockLow;
            }
            left += sum * v.toLeft;
            right += sum * v.toRight;
        }
    }

private:
    struct Voice
    {
        alignas (16) std::array<float, (size_t) parts> re {}, im {}, cr {}, ci {}, fade {};
        float hz = 440.0f, ratio = 1.0f, toLeft = 1.0f, toRight = 1.0f, size = 0.0f, sizeFade = 1.0f;
        float knock = 0.0f, knockFade = 0.0f, knockShare = 0.0f, knockLow = 0.0f;
        int kind = 0, band = -1, left = 0;
        bool isOld = false;
    };

    void tune (Voice& v) const noexcept
    {
        const auto& made = kinds()[(size_t) v.kind];
        for (size_t i = 0; i < (size_t) parts; ++i)
        {
            const auto w = (float) (twoPi * (double) (v.hz * made.partials[i].ratio) / rate);
            v.cr[i] = v.fade[i] * std::cos (w);
            v.ci[i] = v.fade[i] * std::sin (w);
        }
    }

    double rate = 44100.0;
    std::array<Voice, (size_t) voices> all;
    Chance chance { 71 };
};

//==============================================================================
/** Water drops. What you hear of one is the air bubble it pulls under: a ringing that fades quickly and rises in pitch as the
    bubble comes up. How long it rings, and how that depends on its pitch, is worked out from the physics (heat and sound carry
    its energy off; W. Moss et al., "Sounding Liquids", after K. van den Doel), then made longer, so that it holds a tune. The pitch
    ends up exactly on the note. */
class Drops
{
public:
    static constexpr int voices = 26;

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        reset();
    }
    void reset() noexcept
    {
        for (auto& d : all)
            d = {};
        chance = Chance (13);
    }

    /** How fast a bubble of this pitch dies away in real water, per second. */
    static double damping (double hz) noexcept { return juce::MathConstants<double>::pi * hz * (0.0139 + 0.000474 * std::sqrt (hz)); }

    /** ringing: how many times longer than in real water; dip: how far below its note it starts (0.3 = 30 per cent); splash: how
        much of the surface breaking is heard. */
    void drop (float hz, float loud, float pan, float ringing = 4.5f, float dip = 0.3f, float splash = 1.0f) noexcept
    {
        auto& d = *std::min_element (all.begin(), all.end(), [] (const Drop& a, const Drop& b) { return a.size < b.size; });
        const auto fall = damping (hz) / ringing;
        d = {};
        d.each = (float) (hz / rate);
        d.size = loud;
        d.fade = (float) std::exp (-fall / rate);
        d.dip = dip;
        d.dipFade = (float) std::exp (-5.0 * fall / rate); // (it's on its note long before it has died away)
        d.swell = 0.0f;
        d.swells = shareIn (0.0014, rate);
        d.tick = 0.35f * loud * splash;
        d.tickFade = (float) std::exp (-1.0 / (0.0009 * rate));
        const auto angle = 0.25f * juce::MathConstants<float>::pi * (1.0f + juce::jlimit (-1.0f, 1.0f, pan));
        d.toLeft = 1.41421f * std::cos (angle);
        d.toRight = 1.41421f * std::sin (angle);
    }

    void run (float& left, float& right) noexcept
    {
        for (auto& d : all)
        {
            if (d.size < 1.0e-5f)
            {
                d.size = 0.0f;
                continue;
            }
            d.phase += d.each * (1.0f - d.dip);
            d.phase -= std::floor (d.phase);
            d.dip *= d.dipFade;
            d.swell += (1.0f - d.swell) * d.swells;
            auto y = sine (d.phase) * d.size * d.swell;
            d.size *= d.fade;
            if (d.tick > 1.0e-5f) // it touches the surface
            {
                const auto noise = chance.next() - 0.5f;
                y += d.tick * (noise - d.tickWas);
                d.tickWas = noise;
                d.tick *= d.tickFade;
            }
            left += y * d.toLeft;
            right += y * d.toRight;
        }
    }

private:
    struct Drop
    {
        float phase = 0.0f, each = 0.0f, size = 0.0f, fade = 0.0f, dip = 0.0f, dipFade = 0.0f, swell = 0.0f, swells = 0.0f;
        float tick = 0.0f, tickFade = 0.0f, tickWas = 0.0f, toLeft = 1.0f, toRight = 1.0f;
    };
    double rate = 44100.0;
    std::array<Drop, (size_t) voices> all;
    Chance chance { 13 };
};

//==============================================================================
/** A choir of nobody in particular. Each table is a second and a half of many voices holding one note, made by smearing every
    harmonic out a little and giving it a random phase (P. Nasca's PADsynth); it repeats without a seam. */
class ChoirTables
{
public:
    static constexpr int order = 16, length = 1 << order, perOctave = 3, count = 14;
    static constexpr double rate = 44100.0, lowest = 98.0;
    enum Vowel { ooh, aah, numVowels };

    static const ChoirTables& get() // (made once, when the first pedal is; never on the audio thread)
    {
        static const ChoirTables tables;
        return tables;
    }
    static double hzOf (int table) noexcept { return lowest * std::exp2 ((double) table / perOctave); }

    std::array<std::array<std::vector<float>, (size_t) count>, (size_t) numVowels> table;

private:
    struct Formant { double hz, wide, db; };
    static double shape (Vowel vowel, double hz) noexcept
    {
        static constexpr std::array<Formant, 5> forOoh { { { 370.0, 130.0, 0.0 }, { 820.0, 160.0, -9.0 }, { 2700.0, 340.0, -27.0 }, { 3700.0, 480.0, -29.0 }, { 5200.0, 900.0, -34.0 } } };
        static constexpr std::array<Formant, 5> forAah { { { 780.0, 190.0, 0.0 }, { 1180.0, 210.0, -4.0 }, { 2850.0, 380.0, -13.0 }, { 3900.0, 560.0, -15.0 }, { 5600.0, 1200.0, -20.0 } } };
        auto sum = vowel == ooh ? 0.02 : 0.035;
        for (const auto& f : vowel == ooh ? forOoh : forAah)
        {
            const auto t = (hz - f.hz) / f.wide;
            sum += std::pow (10.0, f.db / 20.0) / (1.0 + t * t);
        }
        return sum;
    }

    ChoirTables()
    {
        juce::dsp::FFT fft (order);
        std::vector<float> spectrum ((size_t) (2 * length));
        std::vector<double> size ((size_t) (length / 2));
        const auto bin = rate / length;
        Chance chance (2007);
        for (int v = 0; v < (int) numVowels; ++v)
            for (int t = 0; t < count; ++t)
            {
                std::fill (size.begin(), size.end(), 0.0);
                const auto f0 = hzOf (t);
                for (int h = 1; h * f0 < 14500.0; ++h)
                {
                    const auto hz = h * f0, wide = juce::jmax (0.55, hz * (std::exp2 ((13.0 + 0.9 * h) / 1200.0) - 1.0)) / bin; // the higher, the breathier
                    const auto gain = std::pow (h, -0.95) * shape ((Vowel) v, hz) / std::sqrt (wide);
                    const auto middle = hz / bin;
                    for (int i = juce::jmax (1, (int) (middle - 4.0 * wide)); i <= juce::jmin (length / 2 - 1, (int) (middle + 4.0 * wide) + 1); ++i)
                    {
                        const auto x = (i - middle) / wide;
                        size[(size_t) i] += gain * std::exp (-x * x);
                    }
                }
                for (int i = (int) (2500.0 / bin); i < (int) (15000.0 / bin); ++i) // breath
                    size[(size_t) i] += 0.0020 * (0.06 + shape (aah, i * bin)) * std::sin (juce::MathConstants<double>::pi * (i * bin - 2500.0) / 12500.0);

                std::fill (spectrum.begin(), spectrum.end(), 0.0f);
                for (int i = 1; i < length / 2; ++i)
                {
                    const auto angle = twoPi * (double) chance.next();
                    spectrum[(size_t) (2 * i)] = (float) (size[(size_t) i] * std::cos (angle));
                    spectrum[(size_t) (2 * i + 1)] = (float) (size[(size_t) i] * std::sin (angle));
                }
                fft.performRealOnlyInverseTransform (spectrum.data());
                auto power = 0.0;
                for (int i = 0; i < length; ++i)
                    power += juce::square ((double) spectrum[(size_t) i]);
                const auto even = 1.0 / std::sqrt (power / length);
                auto& to = table[(size_t) v][(size_t) t];
                to.resize ((size_t) length);
                for (int i = 0; i < length; ++i)
                    to[(size_t) i] = (float) (even * spectrum[(size_t) i]);
            }
    }
};

class Choir
{
public:
    static constexpr int singers = 16;

    /** Makes the tables if nobody has yet. */
    Choir() : tables (ChoirTables::get()) {}

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : all)
            s = {};
        chance = Chance (5);
    }

    struct Part { int id = -1; float hz = 0.0f, level = 0.0f; };
    /** What to sing. Those who already hold one of these notes go on with it, the others fade out. (steps: how many of these there are in a second.) */
    void sing (const Part* parts, int count, double steps, float risingSeconds, float fallingSeconds) noexcept
    {
        for (auto& s : all)
            s.wanted = 0.0f;
        for (int i = 0; i < count; ++i)
        {
            const auto& part = parts[i];
            Singer* who = nullptr;
            for (auto& s : all)
                if (s.id >= 0 && std::abs (s.hz / part.hz - 1.0f) < 0.035f && s.wanted <= 0.0f)
                    who = &s;
            if (who == nullptr)
            {
                who = &*std::min_element (all.begin(), all.end(), [] (const Singer& a, const Singer& b) { return a.level + a.wanted < b.level + b.wanted; });
                if (who->level > 0.02f || who->wanted > 0.0f)
                    continue; // nobody is free
                *who = {};
                who->hz = part.hz;
                for (auto& p : who->at)
                    p = (std::uint32_t) (chance.next() * 4294967040.0f);
            }
            who->id = part.id;
            who->wanted = part.level;
            who->hz += 0.10f * (part.hz - who->hz); // slides after a bend
        }
        const auto rising = shareIn (risingSeconds, steps), falling = shareIn (fallingSeconds, steps);
        for (auto& s : all)
        {
            const auto level = s.level + (s.wanted - s.level) * (s.wanted > s.level ? rising : falling);
            s.step = (level - s.level) / (float) (rate / steps);
            if (s.wanted <= 0.0f && level < 1.0e-4f)
            {
                s.id = -1;
                s.level = s.step = 0.0f;
            }
            const auto table = juce::jlimit (0, ChoirTables::count - 1, (int) std::floor (ChoirTables::perOctave * std::log2 (juce::jmax (1.0f, s.hz) / (float) ChoirTables::lowest) + 0.25));
            s.table = (size_t) table;
            s.each = (std::uint32_t) (65536.0 * s.hz / ChoirTables::hzOf (table) * ChoirTables::rate / rate);
        }
    }

    /** open: 0 = ooh, 1 = aah. */
    void run (float open, float& left, float& right) noexcept
    {
        for (auto& s : all)
        {
            if (s.id < 0)
                continue;
            s.level += s.step;
            const auto& o = tables.table[ChoirTables::ooh][s.table];
            const auto& a = tables.table[ChoirTables::aah][s.table];
            const auto l = (1.0f - open) * read (o, s.at[0]) + open * read (a, s.at[1]);
            const auto r = (1.0f - open) * read (o, s.at[2]) + open * read (a, s.at[3]);
            for (auto& p : s.at)
                p += s.each;
            left += s.level * l;
            right += s.level * r;
        }
    }

private:
    struct Singer
    {
        int id = -1;
        float hz = 220.0f, level = 0.0f, wanted = 0.0f, step = 0.0f;
        size_t table = 0;
        std::uint32_t each = 0;
        std::array<std::uint32_t, 4> at {};
    };
    static float read (const std::vector<float>& t, std::uint32_t at) noexcept
    {
        constexpr auto mask = (std::uint32_t) ChoirTables::length - 1u;
        const auto i = at >> 16;
        return curve (t[(i - 1u) & mask], t[i], t[(i + 1u) & mask], t[(i + 2u) & mask], (float) (at & 0xffffu) / 65536.0f);
    }

    const ChoirTables& tables;
    double rate = 44100.0;
    std::array<Singer, (size_t) singers> all;
    Chance chance { 5 };
};

//==============================================================================
/** Open air: a long, bright, wide reverb. Sixteen echoes that all feed each other, each drifting a little, behind a few short
    ones that blur what goes in. */
class Air
{
public:
    static constexpr int lines = 16;

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        static constexpr std::array<double, (size_t) lines> ms { 31.3, 35.9, 38.7, 43.3, 47.9, 53.1, 58.3, 62.9, 67.1, 72.7, 77.3, 83.9, 88.3, 95.1, 101.3, 108.7 };
        for (size_t i = 0; i < (size_t) lines; ++i)
        {
            length[i] = (float) (0.001 * ms[i] * rate);
            line[i].allocate (length[i] + 0.002 * rate + 8.0);
            pace[i] = (float) (0.11 + 0.047 * (double) ((7 * i) % 16));
        }
        static constexpr std::array<double, 4> blurs { 4.77, 3.59, 12.73, 9.31 };
        for (size_t i = 0; i < 4; ++i)
            for (size_t side = 0; side < 2; ++side)
            {
                blurLength[side][i] = (int) (0.001 * blurs[i] * (side == 0 ? 1.0 : 1.083) * rate);
                blur[side][i].allocate ((double) blurLength[side][i] + 4.0);
            }
        for (auto& b : before)
            b.allocate (0.03 * rate);
        wait = (int) (0.014 * rate);
        lowShare = shareOf (170.0, rate);
        darkShare = shareOf (4200.0, rate);
        cutShare = shareOf (90.0, rate);
        hazeShare = shareOf (5000.0, rate);
        seconds = -1.0f;
        set (4.0f);
        reset();
    }
    void reset() noexcept
    {
        for (auto& l : line) l.clear();
        for (auto& side : blur) for (auto& b : side) b.clear();
        for (auto& b : before) b.clear();
        dark.fill (0.0f);
        deep.fill (0.0f);
        lows = haze = {};
        for (size_t i = 0; i < (size_t) lines; ++i)
            turn[i] = (float) i / (float) lines;
        drift.fill (0.0f);
        driftStep.fill (0.0f);
    }

    /** How long it takes to die away by 60 dB. */
    void set (float newSeconds) noexcept
    {
        if (std::abs (newSeconds - seconds) < 0.002f * newSeconds)
            return;
        seconds = newSeconds;
        const auto treble = 0.42f * seconds + 0.5f; // the highs go sooner
        for (size_t i = 0; i < (size_t) lines; ++i)
        {
            const auto t = length[i] / (float) rate;
            keep[i] = std::pow (10.0f, -3.0f * t / seconds);
            keepHigh[i] = std::pow (10.0f, -3.0f * t * (1.0f / treble - 1.0f / seconds));
        }
    }

    void drifts (int samples) noexcept
    {
        for (size_t i = 0; i < (size_t) lines; ++i)
        {
            turn[i] += pace[i] * (float) samples / (float) rate;
            turn[i] -= std::floor (turn[i]);
            driftStep[i] = ((float) (0.00030 * rate) * (1.0f + sine (turn[i])) - drift[i]) / (float) samples;
        }
    }

    void run (float left, float right, float& outLeft, float& outRight) noexcept
    {
        std::array<float, 2> in { left, right };
        for (size_t side = 0; side < 2; ++side)
        {
            auto x = in[side];
            lows[side] += (x - lows[side]) * lowShare; // no mud
            x -= 0.85f * lows[side];
            before[side].write (x);
            x = before[side].back (wait);
            for (size_t i = 0; i < 4; ++i)
            {
                const auto g = i < 2 ? 0.72f : 0.62f;
                const auto late = blur[side][i].back (blurLength[side][i] - 1);
                const auto w = x - g * late;
                blur[side][i].write (w);
                x = late + g * w;
            }
            in[side] = 0.5f * x;
        }

        std::array<float, (size_t) lines> v;
        for (size_t i = 0; i < (size_t) lines; ++i)
        {
            drift[i] += driftStep[i];
            v[i] = line[i].read (length[i] + drift[i]);
        }
        auto l = 0.0f, r = 0.0f;
        for (size_t i = 0; i < (size_t) lines; ++i)
        {
            l += (i & 2u) != 0 ? -v[i] : v[i];
            r += ((i >> 2 ^ i) & 1u) != 0 ? -v[i] : v[i];
        }
        outLeft = 0.30f * l;
        outRight = 0.30f * r;
        for (auto [out, low] : { std::pair { &outLeft, &haze[0] }, { &outRight, &haze[1] } }) // and a little sky on top
        {
            *low += (*out - *low) * hazeShare;
            *out += 1.4f * (*out - *low);
        }

        for (size_t i = 0; i < (size_t) lines; ++i)
        {
            dark[i] += (v[i] - dark[i]) * darkShare;
            auto x = keep[i] * (dark[i] + keepHigh[i] * (v[i] - dark[i]));
            deep[i] += (x - deep[i]) * cutShare;
            v[i] = 0.25f * (x - 0.5f * deep[i]);
        }
        for (size_t half = 8; half > 0; half /= 2) // everything into everything
            for (size_t i = 0; i < (size_t) lines; i += 2 * half)
                for (size_t j = i; j < i + half; ++j)
                {
                    const auto a = v[j], b = v[j + half];
                    v[j] = a + b;
                    v[j + half] = a - b;
                }
        for (size_t i = 0; i < (size_t) lines; ++i)
            line[i].write (v[i] + in[i & 1u] * ((i & 4u) != 0 ? -1.0f : 1.0f));
    }

private:
    double rate = 44100.0;
    float seconds = -1.0f, lowShare = 0.0f, darkShare = 0.0f, cutShare = 0.0f, hazeShare = 0.0f;
    int wait = 0;
    std::array<Line, (size_t) lines> line;
    std::array<std::array<Line, 4>, 2> blur;
    std::array<std::array<int, 4>, 2> blurLength {};
    std::array<Line, 2> before;
    std::array<float, 2> lows {}, haze {};
    std::array<float, (size_t) lines> length {}, keep {}, keepHigh {}, dark {}, deep {}, pace {}, turn {}, drift {}, driftStep {};
};

//==============================================================================
/** Echoes that hop from side to side, and spread and sway a little more each time, like rings on a pond. */
class Ripples
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        for (size_t s = 0; s < 2; ++s)
        {
            line[s].allocate (1.6 * rate);
            spread[s].allocate (0.03 * rate);
            spreads[s] = (int) ((s == 0 ? 0.0137 : 0.0171) * rate);
        }
        highShare = shareOf (8200.0, rate);
        lowShare = shareOf (190.0, rate);
        reset();
    }
    void reset() noexcept
    {
        for (auto& l : line) l.clear();
        for (auto& l : spread) l.clear();
        high = low = {};
        turn = 0.0f;
        sway = {};
        swayStep = {};
        late = next = 0.0f;
        change = 1.0f;
    }

    /** samples: the time from one echo to the next. */
    void set (float samples) noexcept
    {
        while (samples > 1.45f * (float) rate)
            samples *= 0.5f;
        if (late <= 0.0f)
            late = next = samples;
        else if (change >= 1.0f && std::abs (samples - next) > 1.0f)
        {
            late = next;
            next = samples;
            change = 0.0f; // the old echoes fade over into the new ones: no swoop
        }
    }
    void sways (int samples) noexcept
    {
        turn += 0.83f * (float) samples / (float) rate;
        turn -= std::floor (turn);
        for (size_t s = 0; s < 2; ++s)
        {
            const auto t = turn + 0.37f * (float) s;
            swayStep[s] = ((float) (0.00042 * rate) * (1.0f + sine (t - std::floor (t))) - sway[s]) / (float) samples;
        }
    }

    void run (float left, float right, float hop, float& outLeft, float& outRight) noexcept
    {
        if (change < 1.0f)
            change = juce::jmin (1.0f, change + (float) (1.0 / (0.06 * rate)));
        std::array<float, 2> heard;
        for (size_t s = 0; s < 2; ++s)
        {
            sway[s] += swayStep[s];
            auto y = line[s].read (next + sway[s]);
            if (change < 1.0f)
                y = change * y + (1.0f - change) * line[s].read (late + sway[s]);
            high[s] += (y - high[s]) * highShare;
            low[s] += (high[s] - low[s]) * lowShare;
            y = high[s] - low[s];
            const auto old = spread[s].back (spreads[s] - 1), w = y - 0.42f * old;
            spread[s].write (w);
            heard[s] = old + 0.42f * w;
        }
        line[0].write (0.7071f * (left + right) + hop * heard[1]); // in on the left, and across
        line[1].write (hop * heard[0]);
        outLeft = heard[0];
        outRight = heard[1];
    }

private:
    double rate = 44100.0;
    std::array<Line, 2> line, spread;
    std::array<int, 2> spreads {};
    std::array<float, 2> high {}, low {}, sway {}, swayStep {};
    float highShare = 0.0f, lowShare = 0.0f, turn = 0.0f, late = 0.0f, next = 0.0f, change = 1.0f;
};

//==============================================================================
/** A bird that has been listening. It sings in short syllables, each a whistle that swoops on to its note. */
class Bird
{
public:
    enum Syllable { tweet, chirp, trill, whistle, numSyllables };

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        reset();
    }
    void reset() noexcept { left = 0; phase = beat = 0.0f; size = 0.0f; }

    void sing (Syllable how, float hz, float seconds, float loud) noexcept
    {
        syllable = how;
        note = hz;
        length = left = juce::jmax (1, (int) (seconds * rate));
        size = loud;
        beat = 0.0f;
    }
    bool isSinging() const noexcept { return left > 0; }

    float run() noexcept
    {
        if (left <= 0)
            return 0.0f;
        const auto t = 1.0f - (float) left / (float) length; // 0 .. 1 through the syllable
        --left;
        auto bend = 0.0f, open = 1.0f;
        switch (syllable)
        {
            case tweet: // down on to the note and up again at the end
                bend = 0.30f * (1.0f - t) * (1.0f - t) * (1.0f - t) - 0.05f * t + 0.16f * t * t * t * t;
                break;
            case chirp:
                bend = -0.26f * (1.0f - t) * (1.0f - t);
                break;
            case trill:
                beat += (float) (27.0 / rate);
                beat -= std::floor (beat);
                bend = 0.055f * sine (beat);
                open = 0.55f + 0.45f * sine (beat < 0.75f ? beat + 0.25f : beat - 0.75f);
                break;
            case whistle:
                beat += (float) (17.0 / rate);
                beat -= std::floor (beat);
                bend = 0.012f * sine (beat);
                break;
            case numSyllables:
                break;
        }
        phase += note * (1.0f + bend) / (float) rate;
        phase -= std::floor (phase);
        const auto shape = juce::jmin (1.0f, 9.0f * t) * juce::jmin (1.0f, 3.2f * (1.0f - t));
        const auto twice = phase < 0.5f ? 2.0f * phase : 2.0f * phase - 1.0f;
        return size * open * shape * shape * (sine (phase) + 0.09f * sine (twice));
    }

private:
    double rate = 44100.0;
    Syllable syllable = tweet;
    int length = 1, left = 0;
    float note = 3000.0f, size = 0.0f, phase = 0.0f, beat = 0.0f;
};

//==============================================================================
/** A computer that has stopped responding. While it's stuck the last moment goes round and round. Everything that happened
    meanwhile is still waiting when it comes back, and it rushes through that until it has caught up. */
class Stuck
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        for (auto& t : tape)
            t.allocate (9.0 * rate);
        reset();
    }
    void reset() noexcept
    {
        for (auto& t : tape)
            t.clear();
        state = live;
        behind = 0.0;
        inLoop = sounded = 0;
        quiet = 1 << 24;
        fade = recording = 1.0f;
        lastLeft = lastRight = 0.0f;
    }

    bool isStuck() const noexcept { return state == stuck; }
    bool isCatchingUp() const noexcept { return state == catching; }

    /** Once per sample. loop: how long the moment is, in samples. */
    void run (float& left, float& right, bool held, int loop) noexcept
    {
        // the tape has room for nine seconds; what comes after that is lost
        const auto room = (double) (tape[0].mask - length - 16);
        const bool isFull = state == stuck && behind >= room;
        const auto brief = (float) (1.0 / (0.008 * rate));
        recording = juce::jlimit (0.0f, 1.0f, recording + (state == stuck && room - behind < 0.01 * rate ? -brief : brief));
        if (! isFull)
        {
            tape[0].write (left * recording);
            tape[1].write (right * recording);
        }

        quiet = juce::jmax (std::abs (left), std::abs (right)) > 0.0008f ? 0 : juce::jmin (quiet + 1, 1 << 24);
        sounded = quiet < (int) (0.05 * rate) ? juce::jmin (sounded + 1, 1 << 24) : 0;

        if (held && state != stuck && (state == catching || sounded >= loop)) // (in silence there's nothing to get stuck on yet)
        {
            startFade();
            length = loop;
            inLoop = 0;
            state = stuck;
        }
        else if (! held && state == stuck)
        {
            startFade();
            state = catching;
            start = behind;
            through = 0.0;
            takes = rate * juce::jlimit (0.15, 1.5, 0.5 * start / rate);
        }

        if (state == stuck)
        {
            // where it stopped is `behind` samples ago; it goes over the last `length` before that
            if (! isFull)
                behind += 1.0;
            const auto at = (int) behind + length - 1 - inLoop, rest = length - 1 - inLoop, seam = juce::jmin (length / 4, (int) (0.003 * rate));
            left = tape[0].back (at);
            right = tape[1].back (at);
            if (rest < seam && at + length < tape[0].mask) // into the next time round
            {
                const auto f = 1.0f - (float) (rest + 1) / (float) (seam + 1);
                left += f * (tape[0].back (at + length) - left);
                right += f * (tape[1].back (at + length) - right);
            }
            if (++inLoop >= length)
                inLoop = 0;
        }
        else if (state == catching)
        {
            through = juce::jmin (1.0, through + 1.0 / takes);
            const auto was = behind;
            behind = start * (1.0 - through) * (1.0 - through);
            const auto speed = was - behind + 1.0;
            const auto points = juce::jlimit (1, 12, (int) std::ceil (speed));
            auto l = 0.0f, r = 0.0f;
            for (int i = 0; i < points; ++i) // the mean of what it runs over, or it would whistle
            {
                const auto at = (float) juce::jmax (1.0, behind + speed * i / points);
                l += tape[0].read (at);
                r += tape[1].read (at);
            }
            left = l / (float) points;
            right = r / (float) points;
            if (through >= 1.0)
            {
                behind = 0.0;
                state = live;
                startFade();
            }
        }

        if (fade < 1.0f) // from where the sound was to where it is, over three milliseconds
        {
            fade = juce::jmin (1.0f, fade + (float) (1.0 / (0.003 * rate)));
            const auto f = fade * fade * (3.0f - 2.0f * fade);
            left = fromLeft + f * (left - fromLeft);
            right = fromRight + f * (right - fromRight);
        }
        lastLeft = left;
        lastRight = right;
    }

private:
    enum State { live, stuck, catching };
    void startFade() noexcept
    {
        fade = 0.0f;
        fromLeft = lastLeft;
        fromRight = lastRight;
    }

    double rate = 44100.0;
    std::array<Line, 2> tape;
    State state = live;
    double behind = 0.0, start = 0.0, through = 0.0, takes = 1.0;
    int length = 1, inLoop = 0, sounded = 0, quiet = 1 << 24;
    float fade = 1.0f, recording = 1.0f, lastLeft = 0.0f, lastRight = 0.0f, fromLeft = 0.0f, fromRight = 0.0f;
};

//==============================================================================
/** The guitar itself, polished: evened out, less mud, more shine, and a wide slow chorus. At nothing it's left exactly as it was. */
class Polish
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        for (auto& s : sides)
        {
            s.mud.set (360.0, 0.75, rate);
            s.shine.set (3300.0, 0.8, rate);
            s.air.set (7200.0, 0.6, rate);
            s.spark.set (3000.0, 0.8, rate);
            s.over.set (4800.0, 0.7, rate);
            s.glint.set (6600.0, 0.9, rate);
            s.top.set (9500.0, 0.7, rate);
            s.under.set (260.0, 0.7, rate);
            s.line.allocate (0.02 * rate);
        }
        up = shareIn (0.005, rate);
        down = shareIn (0.16, rate);
        sparkDown = shareIn (0.03, rate);
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : sides)
        {
            for (auto* f : { &s.mud, &s.shine, &s.air, &s.spark, &s.over, &s.glint, &s.top, &s.under })
                f->reset();
            s.line.clear();
            s.size = s.glintSize = 0.0f;
        }
        energy = 0.0f;
        amount.jump (0.0f);
        gain.jump (1.0f);
        turn = 0.0f;
        for (auto& t : tap)
            t.jump (0.0f);
        fresh = true;
    }

    /** Once per control step. */
    void set (float wanted, int samples) noexcept
    {
        const auto db = 10.0f * std::log10 (energy + 1.0e-9f), over = juce::jmax (0.0f, db + 36.0f);
        const auto to = std::pow (10.0f, 0.05f * wanted * (11.5f - 0.6f * over * over / (over + 5.0f))); // louder when it's quiet, softer when it's loud
        if (std::exchange (fresh, false))
            amount.jump (wanted), gain.jump (to);
        amount.aim (wanted, samples);
        gain.aim (to, samples);
        turn += (float) samples / (float) rate;
        if (turn > 1000.0f)
            turn -= 1000.0f;
        static constexpr std::array<float, 4> ms { 7.3f, 11.9f, 8.7f, 13.4f }, hz { 0.41f, 0.57f, 0.49f, 0.67f };
        for (size_t i = 0; i < 4; ++i)
        {
            const auto t = turn * hz[i] + 0.29f * (float) i;
            const auto at = (float) (0.001 * rate) * (ms[i] + 0.95f * sine (t - std::floor (t)));
            if (tap[i].now <= 0.0f)
                tap[i].jump (at);
            tap[i].aim (at, samples);
        }
    }

    void run (float& left, float& right) noexcept
    {
        const auto power = 0.5f * (left * left + right * right);
        energy += (power - energy) * (power > energy ? up : down);
        const auto a = amount.next(), g = gain.next();
        std::array<float, 4> at;
        for (size_t i = 0; i < 4; ++i)
            at[i] = tap[i].next();
        if (a < 1.0e-5f && ! busy)
            return;
        busy = a >= 1.0e-5f;
        std::array<float*, 2> io { &left, &right };
        std::array<float, 2> wide;
        for (size_t i = 0; i < 2; ++i)
        {
            auto& s = sides[i];
            const auto x = *io[i] * g;
            // Overtones that a guitar doesn't have: what's round 3 kHz, an octave up, and that once more. (Each is squared, which
            // doubles its pitch, and divided by its size, so that it's there for soft notes too.)
            const auto doubled = [this] (float b, float& size)
            {
                size = juce::jmax (std::abs (b), size - size * sparkDown); // (never smaller than what's divided by it)
                return b * b / (size + 0.0005f);
            };
            const auto spark = s.over.highOf (doubled (s.spark.bandOf (x), s.size));
            const auto glint = s.top.highOf (doubled (s.glint.bandOf (x + 1.4f * spark), s.glintSize));
            const auto y = x + a * (-0.34f * s.mud.bandOf (x) + 0.38f * s.shine.bandOf (x) + 0.95f * s.air.highOf (x) + 2.3f * spark + 4.5f * glint);
            s.line.write (s.under.highOf (y));
            wide[i] = s.line.read (at[2 * i]) + s.line.read (at[2 * i + 1]);
            *io[i] = y;
        }
        left += a * (0.40f * wide[0] - 0.14f * wide[1]);
        right += a * (0.40f * wide[1] - 0.14f * wide[0]);
        const auto even = 1.0f - 0.16f * a;
        left *= even;
        right *= even;
    }

private:
    struct Side
    {
        Filter mud, shine, air, spark, over, glint, top, under;
        Line line;
        float size = 0.0f, glintSize = 0.0f;
    };
    double rate = 44100.0;
    std::array<Side, 2> sides;
    std::array<Glide, 4> tap;
    Glide amount, gain;
    float energy = 0.0f, up = 0.0f, down = 0.0f, sparkDown = 0.0f, turn = 0.0f;
    bool fresh = true, busy = false;
};

//==============================================================================
/** Under water: the higher the tide, the duller it gets, and the more everything sways. */
class Water
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        for (auto& s : sides)
            s.line.allocate (0.016 * rate);
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : sides)
        {
            s.first.reset();
            s.second.reset();
            s.line.clear();
        }
        turn = 0.0f;
        depth = -1.0f;
        wet.jump (0.0f);
        lift.jump (1.0f);
        for (auto& l : late)
            l.jump (1.0f);
    }

    /** Once per control step. */
    void set (float tide, int samples) noexcept
    {
        if (std::abs (tide - depth) > 1.0e-4f)
        {
            depth = tide;
            const auto hz = 15000.0 * std::pow (300.0 / 15000.0, std::pow ((double) tide, 0.72));
            for (auto& s : sides)
            {
                s.first.set (hz, 0.62, rate);
                s.second.set (1.05 * hz, 1.15, rate);
            }
        }
        wet.aim (juce::jlimit (0.0f, 1.0f, 40.0f * tide), samples);
        lift.aim (1.0f + 0.55f * tide, samples);
        turn += (float) samples / (float) rate;
        if (turn > 1000.0f)
            turn -= 1000.0f;
        for (size_t i = 0; i < 2; ++i)
        {
            const auto wave = [&] (float hz, float from) { const auto t = turn * hz + from; return sine (t - std::floor (t)); };
            const auto sway = 1.0f + 0.62f * wave (0.31f, 0.19f * (float) i) + 0.38f * wave (0.83f, 0.31f * (float) i);
            late[i].aim (1.0f + (float) (0.0036 * rate) * tide * sway, samples);
        }
    }

    void run (float& left, float& right) noexcept
    {
        const auto w = wet.next(), up = lift.next();
        const std::array<float, 2> at { late[0].next(), late[1].next() };
        std::array<float*, 2> io { &left, &right };
        for (size_t i = 0; i < 2; ++i)
        {
            sides[i].line.write (*io[i]);
            if (w > 1.0e-5f)
                *io[i] += w * (up * sides[i].second.lowOf (sides[i].first.lowOf (sides[i].line.read (juce::jmax (1.0f, at[i])))) - *io[i]);
        }
    }

private:
    struct Side
    {
        Filter first, second;
        Line line;
    };
    double rate = 44100.0;
    std::array<Side, 2> sides;
    std::array<Glide, 2> late;
    Glide wet, lift;
    float turn = 0.0f, depth = -1.0f;
};
} // namespace dewpoint
} // namespace pe
