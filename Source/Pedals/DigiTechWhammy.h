#pragma once

// DigiTech Whammy: the Whammy V (5th generation, 2012) and the Whammy II (WH-II, mid 90s, black
// steel) in one pedal, chosen with a II / V switch, plus the Drop Tune side of the Whammy DT
// (2011). All are digital, so their sound is DSP
// firmware and DigiTech publish no schematic. This is a behavioural model:
//  - Whammy V, from its owner's manual (5021752-A): one selector for 21 settings. Ten Whammy
//    settings bend the input from its own pitch (toe up) to the setting's interval (toe down)
//    with no dry signal; nine Harmony settings add dry and bend a harmony voice between two
//    intervals; two Detune settings (Shallow, Deep) mix a detuned copy in, toe up = dry only.
//    Classic / Chords picks the algorithm: Classic = the original Whammy's (single notes),
//    Chords = the Whammy DT's polyphonic one.
//  - Whammy II, from owner reviews (no manual found): 12 settings (5 shift, 6 harmony, Detune)
//    stepped by a footswitch, a wet/dry Mix knob, an optical (LED + LDR) treadle, monophonic: single
//    notes track smoothly, chords garble. Every II setting is also on the V, so the model shares
//    the V's selector; positions the II didn't have still work on the II, and the panel says so.
//  - Drop Tune, from the Whammy DT owner's manual (18-0873-B): a second, polyphonic shifter that
//    re-tunes the whole guitar by 1-7 semitones or an octave, down or up; the two OCT + DRY settings
//    add the unshifted signal ("12 string"). It has its own on / off switch, works together with any
//    Whammy, Harmony or Detune setting, and the MOMENTARY switch turns it on while it's off, or off
//    while it's on, for as long as it's held. The Whammy side has its own switch too, so either half
//    can be used alone.
//
// The algorithms:
//  - Classic (and the II): a two-tap delay-line pitch shifter whose splice length is a whole
//    number of pitch periods (found by a YIN tracker on a 12 kHz copy of the input), so single
//    notes splice in phase and glide cleanly. With chords the tracker can't settle on one period,
//    the splices go out of phase and the sound warbles: the classic Whammy's chord artefacts.
//  - Chords: a phase vocoder time-stretches by the ratio and a resampler plays it back at the ratio
//    (2048-sample sine-windowed frames at 44.1/48 kHz, 4096 at 88.2/96, 8x overlap), so every note
//    of a chord moves by the same ratio. It lags by about one frame (~45 ms): a shorter frame can't
//    hold the low notes of a chord apart.
//  - Drop Tune: the Chords algorithm, on whatever the Whammy side puts out. When that side uses Chords
//    as well, its voice gets both shifts in a single pass, so the two don't add up their delays.
//
// Judgment calls (no source gives them): the bend is linear in semitones along the treadle; the
// treadle is read at 7 bits (128 steps, the MIDI resolution of the V's treadle) then glides with
// a 10 ms lag (V) or 45 ms (the II's LDR); Detune Shallow = 10 cents flat, Deep = 25 cents flat,
// treadle = detuned level 0..1; the II's Detune is the V's Shallow; the II's 2nd-down shift mode is
// the V's "2nd Dn"; the splice target is 6 ms (whole periods, at least one); the tracker covers
// 70-1100 Hz; the II's converters are modelled as 11 kHz band limits with uninterpolated delay
// reads and a -86 dBFS noise floor; the II's Mix crossfades dry against the whole effect (so
// Harmony at full Mix still has its dry); Drop Tune comes after the Whammy side, so the "dry" of
// OCT + DRY is that side's output and a bend moves the whole 12-string; switching Drop Tune
// crossfades in about 30 ms; its selector runs from the lowest to the highest setting (clockwise on
// the DT's panel) with a stop between the two OCT + DRY ends. Not modelled: MIDI, the V's momentary / latching treadle
// options, the II's two-preset toggle and its buffered (not true) bypass.

#include "Pedal.h"

#include <cmath>
#include <memory>
#include <vector>

namespace pe
{
namespace whammy
{
constexpr double pi = juce::MathConstants<double>::pi;

enum class Kind { whammy, harmony, detune };

struct Setting
{
    const char* name; // as printed on the V
    Kind kind;
    double heel, toe; // semitones toe up / toe down (Detune: toe = the detune)
    bool onII;        // the Whammy II had this setting
};

constexpr int numSettings = 21;

/** The V's 21 settings in selector order: the Whammy column top to bottom, the Harmony column top
    to bottom, then Detune Shallow and Deep. */
inline const Setting& setting (int i) noexcept
{
    static const Setting s[numSettings] = {
        { "2 Oct Up", Kind::whammy, 0, 24, true },
        { "Oct Up", Kind::whammy, 0, 12, true },
        { "5th Up", Kind::whammy, 0, 7, false },
        { "4th Up", Kind::whammy, 0, 5, false },
        { "2nd Down", Kind::whammy, 0, -2, true },
        { "4th Down", Kind::whammy, 0, -5, false },
        { "5th Down", Kind::whammy, 0, -7, false },
        { "Oct Down", Kind::whammy, 0, -12, true },
        { "2 Oct Down", Kind::whammy, 0, -24, true },
        { "Dive Bomb", Kind::whammy, 0, -36, false },
        { "Oct Dn / Oct Up", Kind::harmony, -12, 12, true },
        { "5th Dn / 4th Dn", Kind::harmony, -7, -5, false },
        { "4th Dn / 3rd Dn", Kind::harmony, -5, -3, true },
        { "5th Up / 7th Up", Kind::harmony, 7, 10, false },
        { "5th Up / 6th Up", Kind::harmony, 7, 9, true },
        { "4th Up / 5th Up", Kind::harmony, 5, 7, true },
        { "3rd Up / 4th Up", Kind::harmony, 4, 5, false },
        { "b3rd Up / 3rd Up", Kind::harmony, 3, 4, true },
        { "2nd Up / 3rd Up", Kind::harmony, 2, 4, true },
        { "Detune Shallow", Kind::detune, 0, -0.10, true },
        { "Detune Deep", Kind::detune, 0, -0.25, false },
    };
    return s[juce::jlimit (0, numSettings - 1, i)];
}

inline std::vector<juce::String> settingNames()
{
    std::vector<juce::String> names;
    for (int i = 0; i < numSettings; ++i)
        names.push_back (setting (i).name);
    return names;
}

/** Drop Tune's settings from the lowest to the highest: clockwise round the DT's selector. */
constexpr int numDrops = 18;

inline int dropSemitones (int i) noexcept
{
    i = juce::jlimit (0, numDrops - 1, i);
    if (i <= 1)
        return -12;
    if (i >= numDrops - 2)
        return 12;
    return i <= 8 ? i - 9 : i - 8; // -7 .. -1, 1 .. 7
}

/** The two OCT + DRY ends. */
inline bool dropAddsDry (int i) noexcept { return i <= 0 || i >= numDrops - 1; }

inline juce::String dropName (int i)
{
    const int st = dropSemitones (i);
    const juce::String way (st < 0 ? "Down " : "Up ");
    return std::abs (st) == 12 ? way + (dropAddsDry (i) ? "Oct + Dry" : "Oct") : way + juce::String (std::abs (st));
}

inline std::vector<juce::String> dropNames()
{
    std::vector<juce::String> names;
    for (int i = 0; i < numDrops; ++i)
        names.push_back (dropName (i));
    return names;
}

/** The treadle as the pedal reads it: 128 steps. */
inline double treadleSteps (float v) noexcept { return std::round (juce::jlimit (0.0, 1.0, (double) v) * 127.0) / 127.0; }

/** Semitones of the bent voice for a setting and treadle position (0 = toe up). */
inline double bendSemitones (const Setting& s, double t) noexcept
{
    return s.kind == Kind::detune ? s.toe : s.heel + (s.toe - s.heel) * t;
}

//==============================================================================
/** YIN pitch tracker on a low-passed, decimated (~12 kHz) copy of the input. Reports the period
    in host samples (for a chord: the best-repeating lag), or 0 in silence. */
class PitchTracker
{
public:
    void prepare (double fs) noexcept
    {
        dec = juce::jmax (1, juce::roundToInt (fs / 12000.0));
        fsd = fs / dec;
        tauMin = juce::jmax (2, (int) (fsd / 1100.0));
        tauMax = juce::jmin (maxTau, (int) (fsd / 70.0));
        lpA = 1.0 - std::exp (-2.0 * pi * 2500.0 / fs);
        holdHops = juce::roundToInt (0.1 * fsd / hop);
        reset();
    }

    void reset() noexcept
    {
        std::fill (std::begin (buf), std::end (buf), 0.0f);
        lp1 = lp2 = 0.0;
        w = decCount = hopCount = 0;
        periodHost = 0.0;
        lastGood = 0.0;
        sinceGood = 1 << 20;
    }

    void push (double x) noexcept
    {
        lp1 += lpA * (x - lp1);
        lp2 += lpA * (lp1 - lp2);
        if (++decCount < dec)
            return;
        decCount = 0;
        buf[w] = (float) lp2;
        w = (w + 1) & mask;
        if (++hopCount >= hop)
        {
            hopCount = 0;
            analyse();
        }
    }

    double period() const noexcept { return periodHost; }

private:
    static constexpr int size = 1024, mask = size - 1, window = 256, hop = 64, maxTau = 400;

    void analyse() noexcept
    {
        const int n = window + tauMax;
        float x[window + maxTau];
        double energy = 0.0;
        for (int j = 0; j < n; ++j)
            x[j] = buf[(w - n + j) & mask];
        for (int j = 0; j < window; ++j)
            energy += (double) x[j] * x[j];

        double found = 0.0;
        if (energy > window * 1.0e-7)
        {
            // cumulative-mean-normalised difference
            double d[maxTau + 1];
            d[0] = 1.0;
            double running = 0.0;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                double s = 0.0;
                for (int j = 0; j < window; ++j)
                {
                    const double diff = (double) x[j] - x[j + tau];
                    s += diff * diff;
                }
                running += s;
                d[tau] = running > 0.0 ? s * tau / running : 1.0;
            }
            int best = -1;
            for (int tau = tauMin; tau < tauMax; ++tau)
                if (d[tau] < 0.15)
                {
                    while (tau + 1 < tauMax && d[tau + 1] < d[tau])
                        ++tau;
                    best = tau;
                    break;
                }
            if (best < 0)
            {
                // no clear single pitch (a chord, noise): the best-matching lag anyway, so the
                // splices still land where the waveform repeats best (SOLA-style)
                int m = tauMin;
                for (int tau = tauMin; tau < tauMax; ++tau)
                    if (d[tau] < d[m])
                        m = tau;
                best = m;
            }
            if (best > 0)
            {
                // parabolic refinement
                const double a = d[best - 1], b = d[best], c = d[juce::jmin (best + 1, tauMax)];
                const double den = a - 2.0 * b + c;
                const double off = std::abs (den) > 1.0e-12 ? juce::jlimit (-0.5, 0.5, 0.5 * (a - c) / den) : 0.0;
                found = ((double) best + off) * dec;
            }
        }

        if (found > 0.0)
        {
            lastGood = found;
            sinceGood = 0;
        }
        else
            ++sinceGood;
        // hold the last pitch briefly through gaps (note decays, pick noise)
        periodHost = sinceGood <= holdHops ? lastGood : 0.0;
    }

    float buf[size] {};
    double lp1 = 0.0, lp2 = 0.0, lpA = 0.2, fsd = 12000.0, periodHost = 0.0, lastGood = 0.0;
    int dec = 4, tauMin = 11, tauMax = 171, w = 0, decCount = 0, hopCount = 0, holdHops = 20, sinceGood = 0;
};

//==============================================================================
/** The classic Whammy shifter: two crossfading delay taps (sin^2 / cos^2); each tap jumps while
    silent to sit a whole number of pitch periods from the other, so the crossfades are in phase. */
class ClassicShifter
{
public:
    void prepare (double fs) noexcept
    {
        int sz = 1;
        while (sz < (int) (0.25 * fs))
            sz <<= 1;
        buf.assign ((size_t) sz, 0.0f);
        mask = sz - 1;
        dMin = 0.0006 * fs;
        halfTarget = 0.006 * fs;
        minSpeedCycle = 0.08 * fs;
        reset();
    }

    void reset() noexcept
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        w = 0;
        phase = 0.0;
        half = halfTarget;
        dB = dMin + half;
        dA = dMin + 2.0 * half;
    }

    /** period = the tracked pitch period in samples (0 = none); nearest = no read interpolation. */
    double process (double x, double ratio, double period, bool nearest) noexcept
    {
        buf[(size_t) w] = (float) x;
        const double slope = 1.0 - ratio;
        dA = juce::jlimit (1.0, (double) mask - 4.0, dA + slope);
        dB = juce::jlimit (1.0, (double) mask - 4.0, dB + slope);

        const double wa = std::sin (pi * phase);
        const double gA = wa * wa;
        const double y = gA * read (dA, nearest) + (1.0 - gA) * read (dB, nearest);

        // the crossfade runs at the tap speed (or at least once per 80 ms, so the splice keeps
        // following the pitch when the ratio is close to 1)
        const double speed = juce::jmax (std::abs (slope), 2.0 * half / minSpeedCycle);
        const double prev = phase;
        phase += speed / (2.0 * half);
        const double sign = ratio >= 1.0 ? 1.0 : -1.0;
        if (phase >= 1.0)
        {
            phase -= 1.0;
            place (dA, dB, sign, period);
        }
        else if (prev < 0.5 && phase >= 0.5)
            place (dB, dA, sign, period);

        w = (w + 1) & mask;
        return y;
    }

private:
    void place (double& moving, double other, double sign, double period) noexcept
    {
        if (period > 1.0)
            half = juce::jmax (1.0, std::round (halfTarget / period)) * period;
        else
            half = halfTarget;
        // a whole number of steps from the other tap, at the far end of the range the tap is about to
        // travel (2 x half over one crossfade cycle): the top going up, the bottom going down
        const double step = period > 1.0 ? period : half;
        double d = other + sign * half;
        if (sign > 0.0)
        {
            const double top = dMin + 2.0 * half + step;
            while (d + step <= top)
                d += step;
            while (d > top)
                d -= step;
        }
        else
        {
            while (d - step >= dMin)
                d -= step;
            while (d < dMin)
                d += step;
        }
        moving = d;
    }

    double read (double delay, bool nearest) const noexcept
    {
        const double pos = (double) w - delay;
        if (nearest)
            return (double) buf[(size_t) ((int) std::floor (pos + 0.5) & mask)];
        const double fl = std::floor (pos);
        const int i = (int) fl;
        const double f = pos - fl;
        return (1.0 - f) * (double) buf[(size_t) (i & mask)] + f * (double) buf[(size_t) ((i + 1) & mask)];
    }

    std::vector<float> buf;
    int mask = 0, w = 0;
    double dMin = 29.0, halfTarget = 576.0, minSpeedCycle = 3840.0, half = 576.0;
    double phase = 0.0, dA = 0.0, dB = 0.0;
};

//==============================================================================
/** The Chords algorithm: a phase vocoder time-stretches the input by the pitch ratio (each bin's
    phase advanced by its own measured frequency, locked to its partial's peak when they agree),
    and a resampler reads the stretched signal back
    at the ratio, so every partial moves by exactly the ratio, even ones closer together than the
    FFT can resolve. Sine analysis and synthesis windows, 8x analysis overlap; bins the resampler
    would alias are dropped. Latency about one frame (2048 samples at 44.1/48 kHz). Ratios up to half
    the overlap (4 with 8x) keep the stretched frames overlapping. */
class ChordShifter
{
public:
    void prepare (double fs, int overlap = 8)
    {
        const int order = fs > 60000.0 ? 12 : 11;
        n = 1 << order;
        ha = n / overlap;
        fft = std::make_unique<juce::dsp::FFT> (order);
        win.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
            win[(size_t) i] = (float) std::sin (pi * (i + 0.5) / n);
        inBuf.assign ((size_t) n, 0.0f);
        ringSize = 8 * n;
        acc.assign ((size_t) ringSize, 0.0f);
        wsum.assign ((size_t) ringSize, 0.0f);
        data.assign ((size_t) (2 * n), 0.0f);
        const size_t bins = (size_t) (n / 2 + 1);
        lastPh.assign (bins, 0.0f);
        psi.assign (bins, 0.0f);
        ph.assign (bins, 0.0f);
        freq.assign (bins, 0.0f);
        mag.assign (bins, 0.0f);
        reset();
    }

    void reset() noexcept
    {
        std::fill (inBuf.begin(), inBuf.end(), 0.0f);
        inPos = 0;
        wake();
        count = 0;
    }

    /** While it isn't needed: keeps the last frame of input, at next to no cost, for wake(). */
    void listen (double x) noexcept
    {
        inBuf[(size_t) inPos] = (float) x;
        inPos = (inPos + 1) % n;
    }

    /** Starts shifting afresh from the input it already has: sound from the next sample or so. */
    void wake() noexcept
    {
        std::fill (acc.begin(), acc.end(), 0.0f);
        std::fill (wsum.begin(), wsum.end(), 0.0f);
        std::fill (lastPh.begin(), lastPh.end(), 0.0f);
        std::fill (psi.begin(), psi.end(), 0.0f);
        count = ha - 1;
        synthPos = 0;
        clearPos = 0;
        readPos = 0.0;
        carry = 0.0;
        trim = 1.0;
        first = true;
    }

    double process (double x, double ratio) noexcept
    {
        inBuf[(size_t) inPos] = (float) x;
        inPos = (inPos + 1) % n;
        if (++count >= ha)
        {
            count = 0;
            frame (ratio);
        }

        // read the stretched signal back at the ratio; never past what's complete
        const double limit = (double) synthPos - 3.0;
        if (readPos > limit)
            readPos = limit;
        double y = 0.0;
        if (readPos >= 1.0)
        {
            const double fl = std::floor (readPos);
            const juce::int64 i = (juce::int64) fl;
            const double t = readPos - fl;
            const double a = hermite (acc, i, t), w = hermite (wsum, i, t);
            y = w > 1.0e-3 ? a / w : 0.0;
            // free the slots behind the reader
            for (; clearPos < i - 2; ++clearPos)
            {
                const auto k = (size_t) (clearPos & (ringSize - 1));
                acc[k] = 0.0f;
                wsum[k] = 0.0f;
            }
        }
        readPos += ratio * trim;
        return y;
    }

private:
    static double wrap (double a) noexcept { return a - 2.0 * pi * std::floor ((a + pi) / (2.0 * pi)); }

    double hermite (const std::vector<float>& b, juce::int64 i, double t) const noexcept
    {
        const auto m = (juce::int64) ringSize - 1;
        const double y0 = b[(size_t) ((i - 1) & m)], y1 = b[(size_t) (i & m)], y2 = b[(size_t) ((i + 1) & m)], y3 = b[(size_t) ((i + 2) & m)];
        const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    void frame (double ratio) noexcept
    {
        const int half = n / 2;
        const double hsExact = ha * ratio + carry;
        const int hs = juce::jmax (1, (int) std::floor (hsExact));
        carry = hsExact - hs;

        for (int j = 0; j < n; ++j)
            data[(size_t) j] = inBuf[(size_t) ((inPos + j) % n)] * win[(size_t) j];
        std::fill (data.begin() + n, data.end(), 0.0f);
        fft->performRealOnlyForwardTransform (data.data(), true);

        // only bins the resampler can play without aliasing (reading at the ratio scales them up)
        const int top = ratio > 1.0 ? juce::jmin (half, (int) (0.97 * half / ratio)) : half;
        const double expect = 2.0 * pi * ha / n;
        for (int k = 0; k <= half; ++k)
        {
            const double re = data[(size_t) (2 * k)], im = data[(size_t) (2 * k + 1)];
            const double p = std::atan2 (im, re);
            const double w = (expect * k + wrap (p - lastPh[(size_t) k] - expect * k)) / ha; // rad / sample
            lastPh[(size_t) k] = (float) p;
            ph[(size_t) k] = (float) p;
            freq[(size_t) k] = (float) w;
            mag[(size_t) k] = (float) std::sqrt (re * re + im * im);
            psi[(size_t) k] = (float) (first ? p : wrap (psi[(size_t) k] + w * hs));
        }
        first = false;

        // Phase locking: bins next to a peak that read the same frequency as it belong to the same
        // partial, so they take the peak's phase plus their analysis offset. That keeps each partial's
        // lobe coherent (plain per-bin propagation lets onset errors smear it for good), while bins of
        // partials too close to resolve read different frequencies and keep their own phases.
        const double tol = 2.0 * pi * 0.3 / n;
        for (int k = 2; k < half - 2; ++k)
        {
            const float mk = mag[(size_t) k];
            if (! (mk > mag[(size_t) k - 1] && mk >= mag[(size_t) k + 1] && mk > 1.0e-6f))
                continue;
            for (int j = k - 2; j <= k + 2; ++j)
                if (j != k && std::abs (freq[(size_t) j] - freq[(size_t) k]) < tol && mag[(size_t) j] < mk)
                    psi[(size_t) j] = (float) wrap ((double) psi[(size_t) k] + ph[(size_t) j] - ph[(size_t) k]);
        }

        for (int k = 0; k <= half; ++k)
        {
            const double m = k < top ? (double) mag[(size_t) k] : 0.0;
            data[(size_t) (2 * k)] = (float) (m * std::cos (psi[(size_t) k]));
            data[(size_t) (2 * k + 1)] = (float) (m * std::sin (psi[(size_t) k]));
        }
        data[1] = 0.0f;
        data[(size_t) n + 1] = 0.0f;
        for (int k = 1; k < half; ++k)
        {
            data[(size_t) (2 * (n - k))] = data[(size_t) (2 * k)];
            data[(size_t) (2 * (n - k) + 1)] = -data[(size_t) (2 * k + 1)];
        }
        fft->performRealOnlyInverseTransform (data.data());

        // overlap-add at the synthesis hop, keeping the window sum for normalising
        const auto m = (juce::int64) ringSize - 1;
        for (int j = 0; j < n; ++j)
        {
            const auto k = (size_t) ((synthPos + j) & m);
            acc[k] += data[(size_t) j] * win[(size_t) j];
            wsum[k] += win[(size_t) j] * win[(size_t) j];
        }
        synthPos += hs;

        // keep the reader about one synthesis hop (+ a margin) behind what's complete
        const double lag = (double) synthPos - readPos, want = ha * ratio + 6.0;
        trim = 1.0 + juce::jlimit (-0.05, 0.05, 0.25 * (lag - want) / (ha * ratio));
    }

    int n = 2048, ha = 256, inPos = 0, count = 0, ringSize = 16384;
    juce::int64 synthPos = 0, clearPos = 0;
    double readPos = 0.0, carry = 0.0, trim = 1.0;
    bool first = true;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> win, inBuf, acc, wsum, data, lastPh, psi, ph, freq, mag;
};

//==============================================================================
/** 2-pole Butterworth low pass (RBJ). */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void lowPass (double fc, double fs, double q) noexcept
    {
        fc = juce::jlimit (10.0, 0.45 * fs, fc);
        const double w = 2.0 * pi * fc / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const double a0 = 1.0 + alpha;
        b0 = (1.0 - cw) * 0.5 / a0;
        b1 = (1.0 - cw) / a0;
        b2 = b0;
        a1 = -2.0 * cw / a0;
        a2 = (1.0 - alpha) / a0;
    }
    double process (double x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0.0; }
};
} // namespace whammy

class DigiTechWhammy final : public Pedal
{
public:
    enum Knob { treadleK, selectorK, classicK, modelK, mixK, dropK, dropOnK, momentaryK, whammyOnK };

    /** Whether Drop Tune is sounding: its switch, turned over while MOMENTARY is held. */
    static bool dropSounds (float dropOn, float momentary) noexcept { return (dropOn >= 0.5f) != (momentary >= 0.5f); }

    static PedalInfo makeInfo()
    {
        using namespace whammy;
        PedalInfo info { "digitechwhammy", "Whammy", "DigiTech",
                         juce::Colour (0xffd0202a), juce::Colour (0xffffffff),
                         {
                             { "Treadle", 0.0f, [] (float v)
                               { const auto t = treadleSteps (v);
                                 return t <= 0.0 ? juce::String ("Toe up") : t >= 1.0 ? juce::String ("Toe down") : juce::String (juce::roundToInt (t * 100.0)) + "%"; } },
                             { "Setting", rotaryValue (1, numSettings), [] (float v) { return juce::String (setting (rotaryIndex (v, numSettings)).name); } },
                             { "Classic / Chords", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Classic" : "Chords"); } },
                             { "Model", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Whammy V" : "Whammy II"); } },
                             { "II Mix", 1.0f, formatPercent },
                             { "Drop Tune", rotaryValue (8, numDrops), [] (float v) { return dropName (rotaryIndex (v, numDrops)); } },
                             { "Drop Tune On", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
                             { "Momentary", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Held" : "Off"); } },
                             { "Whammy On", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
                         } };
        info.knobs[selectorK].rotaryNames = settingNames();
        info.knobs[classicK].isSwitch = true;
        info.knobs[classicK].positionNames = { "Chords", "", "Classic" };
        info.knobs[modelK].isSwitch = true;
        info.knobs[modelK].positionNames = { "II", "", "V" };
        info.knobs[dropK].rotaryNames = dropNames();
        info.knobs[dropK].help = "re-tunes the whole guitar by this many semitones, chords too.";
        info.knobs[dropOnK].isFootswitch = true;
        info.knobs[dropOnK].help = "switches Drop Tune in and out.";
        info.knobs[momentaryK].isFootswitch = true;
        info.knobs[momentaryK].isMomentary = true;
        info.knobs[momentaryK].help = "while held, turns Drop Tune on if it's off, or off if it's on.";
        info.knobs[whammyOnK].isFootswitch = true;
        info.knobs[whammyOnK].help = "switches the treadle's half in and out. Turn it off to use Drop Tune alone.";
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        for (int c = 0; c < 2; ++c)
        {
            tracker[c].prepare (fs);
            classicV[c].prepare (fs);
            classicII[c].prepare (fs);
            chords[c].prepare (fs);
            drop[c].prepare (fs);
            both[c].prepare (fs, 16); // up to three octaves
            for (auto* f : { &adc[c][0], &adc[c][1], &dac[c][0], &dac[c][1] })
                f->lowPass (11000.0, fs, f == &adc[c][0] || f == &dac[c][0] ? 0.5412 : 1.3066);
        }
        reset();
    }

    void reset() override
    {
        for (int c = 0; c < 2; ++c)
        {
            tracker[c].reset();
            classicV[c].reset();
            classicII[c].reset();
            chords[c].reset();
            drop[c].reset();
            both[c].reset();
            for (auto& f : adc[c]) f.reset();
            for (auto& f : dac[c]) f.reset();
        }
        primed = dropRuns = bothRun = false;
        noise = 0x2545f491u;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        using namespace whammy;
        const int n = (int) block.getNumSamples();
        const int chans = juce::jmin ((int) block.getNumChannels(), numCh);

        const auto& s = setting (rotaryIndex (knobs[selectorK], numSettings));
        const bool isII = knobs[modelK] < 0.5f;
        const double tTarget = treadleSteps (knobs[treadleK]);
        const double dryT = s.kind == Kind::whammy ? 0.0 : 1.0;
        const double classicT = knobs[classicK] >= 0.5f ? 1.0 : 0.0;
        const double modelT = isII ? 1.0 : 0.0;
        const double mixT = juce::jlimit (0.0f, 1.0f, knobs[mixK]);
        const double whammyT = knobs[whammyOnK] >= 0.5f ? 1.0 : 0.0;
        const int dropIndex = rotaryIndex (knobs[dropK], numDrops);
        const double dropSemisT = dropSemitones (dropIndex);
        const double dropDryT = dropAddsDry (dropIndex) ? 1.0 : 0.0;
        const double dropT = dropSounds (knobs[dropOnK], knobs[momentaryK]) ? 1.0 : 0.0;
        if (! primed)
        {
            treadle = tTarget;
            dry = dryT;
            algo = classicT;
            model = modelT;
            mix = mixT;
            semis = bendSemitones (s, treadle);
            whammyLevel = whammyT;
            dropLevel = dropT;
            primed = true;
        }

        // Drop Tune's shifters rest while it's off
        if (dropT > 0.0 && ! dropRuns)
        {
            for (int c = 0; c < chans; ++c)
                drop[c].wake();
            dropSemis = dropSemisT;
            dropDry = dropDryT;
            dropRuns = true;
        }
        else if (dropT <= 0.0 && dropLevel < 1.0e-4)
        {
            dropLevel = 0.0;
            dropRuns = false;
        }
        // the second is for a Chords voice that is bent as well
        const bool needBoth = dropRuns && (whammyT > 0.0 || whammyLevel > 1.0e-4) && (classicT < 1.0 || algo < 0.9999) && (modelT < 1.0 || model < 0.9999);
        if (needBoth && ! bothRun)
            for (int c = 0; c < chans; ++c)
                both[c].wake();
        bothRun = needBoth;

        const double glide = 1.0 - std::exp (-1.0 / ((isII ? 0.045 : 0.010) * fs));
        const double fade = 1.0 - std::exp (-1.0 / (0.012 * fs));

        for (int i = 0; i < n; ++i)
        {
            treadle += glide * (tTarget - treadle);
            dry += fade * (dryT - dry);
            algo += fade * (classicT - algo);
            model += fade * (modelT - model);
            mix += fade * (mixT - mix);
            // a new setting jumps (as the pedal does); the treadle glides within one
            semis += fade * (bendSemitones (s, treadle) - semis);
            const double ratio = std::pow (2.0, semis / 12.0);
            const double wetGain = s.kind == Kind::detune ? treadle : 1.0;
            whammyLevel += fade * (whammyT - whammyLevel);
            double dropRatio = 1.0;
            if (dropRuns)
            {
                dropLevel += fade * (dropT - dropLevel);
                dropDry += fade * (dropDryT - dropDry);
                dropSemis += fade * (dropSemisT - dropSemis);
                dropRatio = std::pow (2.0, dropSemis / 12.0);
            }

            for (int c = 0; c < chans; ++c)
            {
                auto* d = block.getChannelPointer ((size_t) c);
                const double x = d[i];
                tracker[c].push (x);
                const double period = tracker[c].period();

                // every engine runs all the time, so switching crossfades without a cold start
                const double classic = classicV[c].process (x, ratio, period, false);
                const double poly = chords[c].process (x, ratio);
                double out = 0.0;
                if (model < 0.9999)
                    out += (1.0 - model) * (dry * x + wetGain * (algo * classic + (1.0 - algo) * poly));

                // Whammy II: band-limited converters, uninterpolated reads, a noisier floor, Mix
                const double xa = adc[c][1].process (adc[c][0].process (x));
                double wetII = classicII[c].process (xa, ratio, period, true);
                noise = noise * 1664525u + 1013904223u;
                wetII = dac[c][1].process (dac[c][0].process (wetII)) + ((double) (noise >> 8) / 16777216.0 - 0.5) * 1.0e-4;
                if (model > 1.0e-4)
                    out += model * ((1.0 - mix) * x + mix * (dry * x + wetGain * wetII));

                out = whammyLevel * out + (1.0 - whammyLevel) * x;

                if (dropRuns)
                {
                    // everything but the Chords voice goes through Drop Tune's shifter; that voice is
                    // shifted by both ratios at once
                    const double voice = bothRun ? whammyLevel * (1.0 - model) * wetGain * (1.0 - algo) : 0.0;
                    double tuned = drop[c].process (out - voice * poly, dropRatio);
                    if (bothRun)
                        tuned += voice * both[c].process (x, ratio * dropRatio);
                    else
                        both[c].listen (x);
                    out = (1.0 - dropLevel) * out + dropLevel * (tuned + dropDry * out);
                }
                else
                {
                    drop[c].listen (out);
                    both[c].listen (x);
                }

                d[i] = (float) out;
            }
        }
    }

private:
    double fs = 48000.0;
    int numCh = 2;
    whammy::PitchTracker tracker[2];
    whammy::ClassicShifter classicV[2], classicII[2];
    whammy::ChordShifter chords[2], drop[2], both[2];
    whammy::Biquad adc[2][2], dac[2][2];
    double treadle = 0.0, dry = 0.0, algo = 1.0, model = 0.0, mix = 1.0, semis = 0.0;
    double whammyLevel = 1.0, dropLevel = 0.0, dropSemis = -1.0, dropDry = 0.0;
    bool primed = false, dropRuns = false, bothRun = false;
    juce::uint32 noise = 0x2545f491u;
};
} // namespace pe
