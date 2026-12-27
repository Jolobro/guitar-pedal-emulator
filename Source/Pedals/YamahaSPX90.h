#pragma once

// Yamaha SPX90, program "Early Reflections 2" (ER 2) with its ER TYPE parameter set to REVERSE, fitted to
// the user's own unit. The recordings were made with TYPE = REVERSE, not HALL: the reflections rise about
// 28 dB over the span, and their spacing matches the REVERSE pattern in the SPX90 manual's ER chart (the
// analysis was done in the Rack Unit Emulator project, whose full SPX90 matches this model to -74 dB).
// So this pedal is ER 2 / TYPE REVERSE only; the other ER types are not modelled here.
// The pedal's id stays "yamahaspx90er2" so saved boards keep loading. No schematic or code: the
// user recorded the test file through it at five settings (Room Size 0.1 / 10 / 20 with Liveness 5, and
// Room Size 10 with Liveness 0 and 10), and the impulse responses taken from those recordings turn out
// to have a simple, exact structure:
//
//   mono in -> 13 taps on a delay line -> two Schroeder allpasses in series -> each output
//
//   * The allpasses are fixed: 7.016 ms then 11.002 ms on the left, 7.016 ms then 11.512 ms on the right,
//     both with a gain of 0.580. (They fit the recordings to 0.3 % of the energy.)
//   * The 13 taps have fixed signs (+ + - - + + + - + + + - +). The first lands 26.6 ms after the input
//     at every setting; the others are spread out in proportion to Room Size (tap tables below, measured
//     at RS 10 and 20; the right channel's taps sit a little differently from the left's).
//   * Taps that would land after about half a second are left out: at RS 20 only the first seven play.
//   * Liveness only sets the taps' levels, identical left and right and independent of Room Size:
//     at 10 they rise gently (the last is 1.53 x the first), at 5 steeply (25.6 x). Every tap's log-level
//     at 5 is exactly 7.56 times its log-level at 10, so the levels are exp(a * E[i]) with one table E.
//     At 0 the levels are 1, 1, 2, 2, 1, 1, 1, 2 (the negative taps twice the others) and the whole
//     response, diffuser tails included, stops dead at 300 ms.
//   * The unit's own band: a steep anti-alias low-pass (-3 dB at 11.5 kHz, -40 dB by 13.5 kHz) and a low
//     cut (-3 dB near 55 Hz, -8 dB at 40 Hz), fitted to the same recordings.
//
// Guesses (nothing measured there): Liveness between the three recorded points (the a curve between
// 5 and 10, a blend of the 0 and 5 levels below 5, the 300 ms stop fading out by 1); the levels of
// taps 8..12 at Liveness 0 (1 or 2 by the sign rule); where the half-second limit sits (between 475
// and 528 ms); the 300 ms stop not moving with Room Size; tap positions between RS 0.1 and 10 (straight
// scaling, which the RS 0.1 recording roughly agrees with); the Init Delay, Balance and Output controls
// (recorded at 100% Balance, the default here, and the preset's own delay); and the absolute wet level (the bounces
// were normalised, so the wet sound here has the same energy as the dry at every setting).

#include "ReelParts.h"

namespace pe
{
namespace spx90
{
using reel::clamp01;
using reel::pi;

constexpr int numTaps = 13;
constexpr double tapSign[numTaps] = { 1, 1, -1, -1, 1, 1, 1, -1, 1, 1, 1, -1, 1 };
/** Log-level of each tap at Liveness 5 (relative to the first). */
constexpr double rampExponent[numTaps] = { 0.0000, 0.4851, 0.9009, 1.0815, 1.4016, 1.6768, 1.9110, 2.1997, 2.2803, 2.4877, 2.7380, 3.0805, 3.2419 };
/** Levels at Liveness 0 (taps 8..12 guessed from the sign rule). */
constexpr double deadLevel[numTaps] = { 1, 1, 2, 2, 1, 1, 1, 2, 1, 1, 1, 2, 1 };
/** Each tap's distance after the first, in ms per unit of Room Size, measured at RS 10 and RS 20 [channel][tap]. */
constexpr double msPerSize10[2][numTaps] = {
    { 0.0000, 5.4787, 8.3679, 11.4549, 14.6726, 18.1326, 22.3931, 25.1102, 28.9975, 30.3911, 33.8321, 36.0739, 38.4593 },
    { 0.0000, 5.5616, 8.4732, 11.4294, 14.7459, 18.0306, 22.5207, 25.2377, 28.8987, 30.5283, 33.7779, 36.0293, 38.5614 } };
constexpr double msPerSize20[2][numTaps] = { // taps 7..12 can't be heard at RS 20: same as at RS 10
    { 0.0000, 5.4785, 8.3709, 11.4578, 14.7120, 18.1353, 22.4563, 25.1102, 28.9975, 30.3911, 33.8321, 36.0739, 38.4593 },
    { 0.0000, 5.5200, 8.4235, 11.4450, 14.7487, 18.0843, 22.5201, 25.2377, 28.8987, 30.5283, 33.7779, 36.0293, 38.5614 } };
constexpr double diffuserMs[2][2] = { { 7.016, 11.002 }, { 7.016, 11.512 } };
constexpr double diffuserGain = 0.58;
constexpr double memoryMs = 500.0;    // taps later than this are left out (somewhere in 475 .. 528 ms)
constexpr double gateMs = 300.0;      // where the response stops at Liveness 0
constexpr double presetDelayMs = 26.6; // first reflection in the recordings, less the reamp chain's 0.25 ms
constexpr double steepRatio = 7.56;   // log-levels at Liveness 5 over those at 10

inline double roomSize (float v) noexcept { return 0.1 + 19.9 * clamp01 (v); }
inline float roomSizeValue (double rs) noexcept { return (float) ((rs - 0.1) / 19.9); }
inline double liveness (float v) noexcept { return 10.0 * clamp01 (v); }
inline double initDelayMs (float v) noexcept { return reel::expMap (v, 1.0, 200.0); }
inline float initDelayValue (double ms) noexcept { return (float) (std::log (ms) / std::log (200.0)); }

/** A tap's level (unsigned, before the levels are normalised) at Liveness L, 0..10. */
inline double tapLevel (int i, double L) noexcept
{
    if (L >= 5.0)
        return std::exp (std::pow (steepRatio, -(L - 5.0) / 5.0) * rampExponent[i]);
    const double w = L / 5.0;
    return std::exp ((1.0 - w) * std::log (deadLevel[i]) + w * rampExponent[i]);
}
/** How much of the 300 ms stop is in force: all of it at Liveness 0, none from 1. */
inline double gateAmount (double L) noexcept { return clamp01 (1.0 - L); }

/** When tap i of channel c lands, in ms after the input. */
inline double tapMs (int c, int i, double rs, double firstMs) noexcept
{
    const double w = clamp01 ((rs - 10.0) / 10.0);
    return firstMs + rs * (msPerSize10[c][i] + w * (msPerSize20[c][i] - msPerSize10[c][i]));
}

/** RBJ-style section from analogue prototypes, each polynomial pre-warped at its own frequency, so the
    elliptic filter's poles and notches land where they should at any sample rate. Unity gain at DC. */
inline void ellipticSection (reel::Biquad& f, double zeroHz, double poleHz, double q, double fs) noexcept
{
    auto map = [fs] (double p0, double p1, double p2, double hz, double out[3])
    {
        const double w = 2.0 * pi * hz;
        const double c = w < 0.9 * pi * fs ? w / std::tan (w / (2.0 * fs)) : 2.0 * fs, c2 = c * c;
        out[0] = p0 * c2 + p1 * c + p2;
        out[1] = 2.0 * (p2 - p0 * c2);
        out[2] = p0 * c2 - p1 * c + p2;
    };
    const double wz = 2.0 * pi * zeroHz, wp = 2.0 * pi * poleHz;
    double b[3], a[3];
    map (1.0, 0.0, wz * wz, zeroHz, b);
    map (1.0, wp / q, wp * wp, poleHz, a);
    const double g = (a[0] + a[1] + a[2]) / (b[0] + b[1] + b[2]);
    f.b0 = g * b[0] / a[0];
    f.b1 = g * b[1] / a[0];
    f.b2 = g * b[2] / a[0];
    f.a1 = a[1] / a[0];
    f.a2 = a[2] / a[0];
}

/** The unit's converters and input stage: low cut, elliptic anti-alias low-pass, a little droop below it. */
struct Band
{
    reel::Biquad hp1, hp2, ell[3], droop;
    void prepare (double fs) noexcept
    {
        hp1.highPass (71.56, 0.73, fs);
        hp2.highPass (40.41, 1.13, fs);
        ellipticSection (ell[0], 13833.569, 12224.590, 13.3803, fs);
        ellipticSection (ell[1], 16503.988, 11024.714, 2.5536, fs);
        ellipticSection (ell[2], 38369.133, 7616.466, 0.6855, fs);
        droop.peak (12113.5, 2.317, -5.393, fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto* f : { &hp1, &hp2, &ell[0], &ell[1], &ell[2], &droop })
            f->reset();
    }
    double process (int ch, double x) noexcept
    {
        x = hp2.process (ch, hp1.process (ch, x));
        for (auto& e : ell)
            x = e.process (ch, x);
        return droop.process (ch, x);
    }
};

/** A Schroeder allpass: w = x + g w[n-D], y = -g w + w[n-D]. */
struct Allpass
{
    std::vector<double> buf;
    int mask = 0, pos = 0, delay = 1;
    void prepare (int samples)
    {
        delay = juce::jmax (1, samples);
        buf.assign ((size_t) reel::nextPow2 (delay + 1), 0.0);
        mask = (int) buf.size() - 1;
        pos = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0); }
    double process (double x) noexcept
    {
        const double old = buf[(size_t) ((pos - delay) & mask)];
        const double w = x + diffuserGain * old;
        buf[(size_t) pos] = w;
        pos = (pos + 1) & mask;
        return old - diffuserGain * w;
    }
};

class Engine
{
public:
    static constexpr int controlStep = 16;
    static constexpr int maxCorrections = 640; // per channel

    void prepare (double newFs)
    {
        fs = newFs;
        band.prepare (fs);
        line.assign ((size_t) reel::nextPow2 (1.05 * fs), 0.0);
        mask = (int) line.size() - 1;
        for (int c = 0; c < 2; ++c)
        {
            for (int s = 0; s < 2; ++s)
                diffuser[c][s].prepare ((int) std::lround (diffuserMs[c][s] * 0.001 * fs));
            // every path through the two allpasses (j trips round the first, k round the second) and its
            // gain, for cutting the tails off at Liveness 0
            paths[c].clear();
            const int d1 = diffuser[c][0].delay, d2 = diffuser[c][1].delay;
            const double g = diffuserGain;
            auto coef = [g] (int n) { return n == 0 ? -g : (1.0 - g * g) * std::pow (g, n - 1); };
            for (int j = 0; j < 40; ++j)
                for (int k = 0; k < 40; ++k)
                    if (std::abs (coef (j) * coef (k)) > 2.0e-4 && j * d1 + k * d2 < (int) (0.45 * fs))
                        paths[c].push_back ({ j * d1 + k * d2, coef (j) * coef (k) });
            cuts[c].assign ((size_t) maxCorrections, {});
        }
        reset();
    }

    void reset()
    {
        band.reset();
        std::fill (line.begin(), line.end(), 0.0);
        for (auto& ch : diffuser)
            for (auto& d : ch)
                d.reset();
        write = 0;
        counter = 0;
        started = false;
        numCuts[0] = numCuts[1] = 0;
    }

    /** rs 0.1..20, L 0..10, firstMs = time of the first reflection, balance 0 (dry) .. 1 (wet). */
    void setTargets (double rs, double L, double firstMs, double newBalance, double newOutput) noexcept
    {
        target[0] = rs;
        target[1] = L;
        target[2] = firstMs;
        target[3] = newBalance;
        target[4] = newOutput;
        if (! started)
        {
            std::copy (std::begin (target), std::end (target), std::begin (smooth));
            updateTaps (true);
            started = true;
        }
    }

    /** One sample in (per channel, nc of them), two out. */
    void process (const double* in, int nc, double* out) noexcept
    {
        if (--counter <= 0)
        {
            counter = controlStep;
            const double a = reel::onePole (0.06, fs / controlStep), quick = reel::onePole (0.015, fs / controlStep);
            for (int p = 0; p < 5; ++p)
                smooth[p] += (p >= 3 ? quick : a) * (target[p] - smooth[p]);
            updateTaps (false);
        }

        double dry[2] {}, mono = 0.0;
        for (int c = 0; c < nc; ++c)
            mono += dry[c] = band.process (c, in[c]);
        mono /= (double) juce::jmax (1, nc);
        if (nc == 1)
            dry[1] = dry[0];
        line[(size_t) write] = mono;

        for (int c = 0; c < 2; ++c)
        {
            double s = 0.0;
            for (int i = 0; i < numTaps; ++i)
            {
                pos[c][i] += step[c][i];
                gain[c][i] += gainStep[c][i];
                if (gain[c][i] != 0.0)
                    s += gain[c][i] * read (pos[c][i]);
            }
            double wet = diffuser[c][1].process (diffuser[c][0].process (s));
            for (int n = 0; n < numCuts[c]; ++n)
                wet -= cuts[c][(size_t) n].gain * read (cuts[c][(size_t) n].delay);
            out[c] = smooth[4] * (dry[c] + smooth[3] * (wet - dry[c]));
        }
        write = (write + 1) & mask;
    }

private:
    struct Path { int delay; double gain; };
    struct Cut { double delay = 2.0, gain = 0.0; };

    /** 4-point Hermite read, delay in samples (>= 2). */
    double read (double delay) const noexcept
    {
        const double p = (double) write - delay;
        const double fl = std::floor (p);
        const int i = (int) fl;
        const double f = p - fl;
        const double xm = line[(size_t) ((i - 1) & mask)], x0 = line[(size_t) (i & mask)];
        const double x1 = line[(size_t) ((i + 1) & mask)], x2 = line[(size_t) ((i + 2) & mask)];
        const double c1 = 0.5 * (x1 - xm), c2 = xm - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm) + 1.5 * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }

    /** New tap times and levels from the smoothed controls, reached by the end of the next control step. */
    void updateTaps (bool jump) noexcept
    {
        const double rs = smooth[0], L = smooth[1], first = smooth[2];
        const double gate = gateAmount (L), gateAt = gateMs * 0.001 * fs, limit = memoryMs * 0.001 * fs, fade = 0.002 * fs;
        const double maxDelay = (double) mask - 4.0;
        for (int c = 0; c < 2; ++c)
        {
            double t[numTaps], level[numTaps], energy = 0.0;
            for (int i = 0; i < numTaps; ++i)
            {
                t[i] = juce::jlimit (2.0, maxDelay, tapMs (c, i, rs, first) * 0.001 * fs);
                // left out past the memory, and (by the gate's share) past the stop at Liveness 0
                double present = clamp01 ((limit - t[i]) / fade);
                present *= 1.0 - gate * clamp01 ((t[i] - gateAt) / fade + 1.0);
                level[i] = tapSign[i] * tapLevel (i, L) * present;
                energy += level[i] * level[i];
            }
            const double norm = energy > 1.0e-12 ? 1.0 / std::sqrt (energy) : 0.0;
            for (int i = 0; i < numTaps; ++i)
            {
                const double g = level[i] * norm;
                if (jump)
                {
                    pos[c][i] = t[i];
                    gain[c][i] = g;
                    step[c][i] = gainStep[c][i] = 0.0;
                }
                else
                {
                    step[c][i] = (t[i] - pos[c][i]) / controlStep;
                    gainStep[c][i] = (g - gain[c][i]) / controlStep;
                }
            }

            // Liveness 0: take away every part of the diffusers' tails that comes after the stop
            numCuts[c] = 0;
            if (gate <= 0.0)
                continue;
            for (int i = 0; i < numTaps; ++i)
            {
                const double g = level[i] * norm * gate;
                if (g == 0.0 || t[i] >= gateAt)
                    continue;
                for (const auto& p : paths[c]) // (terms under -80 dB are left in: they can't be heard)
                    if (t[i] + p.delay >= gateAt && t[i] + p.delay < maxDelay && std::abs (g * p.gain) > 1.0e-4 && numCuts[c] < maxCorrections)
                        cuts[c][(size_t) numCuts[c]++] = { t[i] + p.delay, g * p.gain };
            }
        }
    }

    double fs = 48000.0;
    Band band;
    std::vector<double> line;
    int mask = 0, write = 0, counter = 0;
    Allpass diffuser[2][2];
    std::vector<Path> paths[2];
    std::vector<Cut> cuts[2];
    int numCuts[2] {};
    double pos[2][numTaps] {}, step[2][numTaps] {}, gain[2][numTaps] {}, gainStep[2][numTaps] {};
    double target[5] {}, smooth[5] {};
    bool started = false;
};
} // namespace spx90

class YamahaSPX90 final : public Pedal
{
public:
    enum Knob { size, live, delay, balance, output };

    static PedalInfo makeInfo()
    {
        using namespace spx90;
        return withHelp ({ "yamahaspx90er2", "SPX90", "Yamaha", juce::Colour (0xff2b2c2e), juce::Colour (0xffe8e8e4),
                           { { "Room Size", roomSizeValue (10.0), [] (float v) { return juce::String (roomSize (v), 1); } },
                             { "Liveness", 0.5f, [] (float v) { return juce::String (liveness (v), 1); } },
                             { "Init Delay", initDelayValue (presetDelayMs), [] (float v) { return juce::String (initDelayMs (v), 1) + " ms"; } },
                             { "Balance", 1.0f, formatPercent },
                             reel::levelKnob ("Output", 0.5f, 6.0) },
                           "Early Reflections 2, Type Reverse" },
                         { "spreads the reflections out: 0.1 packs them into a few milliseconds, 20 spaces them over half a second.",
                           "how the reflections build. 10: nearly level. 5: they swell towards the end. 0: level, then cut dead at 300 ms.",
                           "time to the first reflection (26.6 ms as recorded).",
                           "wet share of the output: 0% dry only, 100% reflections only (as recorded).",
                           "output level; noon is unchanged." });
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        chans = juce::jlimit (1, 2, numChannels);
        engine.prepare (sampleRate);
    }
    void reset() override { engine.reset(); }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace spx90;
        const int n = (int) block.getNumSamples(), nc = juce::jmin (chans, (int) block.getNumChannels());
        engine.setTargets (roomSize (k[size]), liveness (k[live]), initDelayMs (k[delay]), clamp01 (k[balance]),
                           reel::levelAtNoon (k[output], 6.0));
        for (int i = 0; i < n; ++i)
        {
            double in[2] {}, out[2] {};
            for (int c = 0; c < nc; ++c)
                in[c] = block.getSample (c, i);
            engine.process (in, nc, out);
            for (int c = 0; c < (int) block.getNumChannels() && c < 2; ++c)
                block.setSample (c, i, (float) out[c]);
        }
    }

private:
    spx90::Engine engine;
    int chans = 2;
};
} // namespace pe
