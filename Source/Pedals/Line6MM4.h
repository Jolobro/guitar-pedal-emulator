#pragma once

// Line 6 MM4 Modulation Modeler: sixteen modulation effects. Sources in Line6Fours.h.
//
// From the guides: the models, the units behind them and every knob's job, including: volume sensitivity
// speeds an effect up as you play louder; Phaser has 4 / 8 / 12 / 16 stages; Panned Phaser is 4-stage; U-Vibe is
// 4-stage and turns to vibrato at full MIX; the A/DA sweeps 35:1 and has a compressor; Dimension's knobs are
// four switches; Tri Chorus is three delay lines on twelve LFOs; the rotaries have two speeds; the ring
// modulator blends AM into FM. MIX is dry to finished effect, except on U-Vibe.
// Guesses: every range in Hz and ms, filter and depth; Dimension's four settings; rotor speeds and spin-up
// times; how stereo is spread. Pitch Vibrato's rise starts at each note after a silence (the plugin doesn't tell a
// pedal it was switched on).
// Added: Sync.

#include "Line6Fours.h"

namespace pe
{
namespace mm4
{
using namespace l6;
enum Model { optoTrem, biasTrem, phaser, dualPhaser, pannedPhaser, uVibe, analogFlanger, jetFlanger,
             analogChorus, triChorus, pitchVibrato, panner, rotaryDrum, drumHorn, dimension, ringMod };
inline const char* const names[numModels] = { "Opto Tremolo", "Bias Tremolo", "Phaser", "Dual Phaser", "Panned Phaser", "U-Vibe", "Analog Flanger", "Jet Flanger",
                                              "Analog Chorus", "Tri Chorus", "Pitch Vibrato", "Panner", "Rotary Drum", "Drum & Horn", "Dimension", "Ring Modulator" };
inline const char* const sources[numModels] = { "Fender Deluxe Reverb, 1964", "Vox AC-15, 1960", "MXR Phase 90", "Mu-Tron Bi-Phase", "Ibanez Flying Pan", "Uni-Vibe", "MXR Flanger", "A/DA Flanger",
                                                "Boss CE-1", "DyTronics Tri-Stereo Chorus", "Boss VB-2", "Line 6 original", "Fender Vibratone", "Leslie 145", "Roland Dimension D", "Line 6 original" };

inline double speedHz (int m, double v) noexcept
{
    switch (m)
    {
        case optoTrem: case biasTrem: case panner: return expMap (v, 0.4, 14.0);
        case analogFlanger: case jetFlanger:       return expMap (v, 0.04, 8.0);
        case pitchVibrato:                         return expMap (v, 0.6, 14.0);
        case analogChorus: case triChorus:         return expMap (v, 0.1, 9.0);
        case ringMod:                              return expMap (v, 4.0, 2500.0);
        default:                                   return expMap (v, 0.05, 9.0);
    }
}
inline int stages (double v) noexcept { return 4 * (1 + step (v, 4)); }
inline double manualMs (double v) noexcept { return expMap (v, 0.6, 9.0); }
inline double riseSeconds (double v) noexcept { return expMap (v, 3.0, 0.01); }
inline double panHz (double v) noexcept { return v < 0.02 ? 0.0 : expMap (v, 0.05, 6.0); }
/** Panned Phaser's OUTPUT: -1 left, 0 centre, 1 right. The centre has the middle half of the knob, so that TWEAK's
    default doesn't park the model on the left the moment it's dialled in. */
inline int panSide (double v) noexcept { return v < 0.25 ? -1 : v > 0.75 ? 1 : 0; }
inline bool canSync (int m) noexcept { return m != ringMod && m != dimension && m != rotaryDrum && m != drumHorn; }
inline juce::String onOff (double v) { return v >= 0.5 ? "ON" : "OFF"; }

inline std::array<Reading, 5> readings (int m, const double* v, bool synced)
{
    const auto speed = m == dimension ? Reading { "SWITCH 1", onOff (v[0]) }
                     : m == rotaryDrum || m == drumHorn ? Reading { "SPEED", v[0] >= 0.5 ? "FAST" : "SLOW" }
                                                        : Reading { "SPEED", speedText (speedHz (m, v[0]), v[0], synced && canSync (m)) };
    const auto depth = m == dimension ? Reading { "SWITCH 2", onOff (v[1]) } : Reading { m == triChorus ? "DEPTH 1" : m == drumHorn ? "DRUM DEPTH" : "DEPTH", pct (v[1]) };
    Reading a, b;
    switch (m)
    {
        case optoTrem: case biasTrem: a = { "SHAPE", pct (v[2]) }; b = { "VOL SENS", pct (v[3]) }; break;
        case phaser: a = { "FEEDBACK", pct (v[2]) }; b = { "STAGES", juce::String (stages (v[3])) }; break;
        case dualPhaser: a = { "FEEDBACK", pct (v[2]) }; b = { "LFO SHAPE", v[3] < 0.02 ? juce::String ("sine") : v[3] > 0.98 ? juce::String ("square") : pct (v[3]) }; break;
        case pannedPhaser: a = { "OUTPUT", panSide (v[2]) < 0 ? "LEFT" : panSide (v[2]) > 0 ? "RIGHT" : "CENTER" }; b = { "PAN SPEED", v[3] < 0.02 ? juce::String ("off") : hzText (panHz (v[3])) }; break;
        case uVibe: a = { "FEEDBACK", pct (v[2]) }; b = { "VOL SENS", pct (v[3]) }; break;
        case analogFlanger: case jetFlanger: a = { "FEEDBACK", pct (v[2]) }; b = { "MANUAL", juce::String (manualMs (v[3]), 1) + " ms" }; break;
        case analogChorus: a = { "EFFECT", v[2] < 0.5 ? "CHORUS" : "VIBRATO" }; b = { "TONE", pct (v[3]) }; break;
        case triChorus: a = { "DEPTH 2", pct (v[2]) }; b = { "DEPTH 3", pct (v[3]) }; break;
        case pitchVibrato: a = { "RISE TIME", dl4::timeText (riseSeconds (v[2])) }; b = { "VOL SENS", pct (v[3]) }; break;
        case panner: a = { "SHAPE", v[2] < 0.05 ? juce::String ("triangle") : std::abs (v[2] - 0.5) < 0.05 ? juce::String ("sine") : v[2] > 0.95 ? juce::String ("square") : pct (v[2]) }; b = { "VOL SENS", pct (v[3]) }; break;
        case rotaryDrum: a = { "TONE", pct (v[2]) }; b = { "DRIVE", pct (v[3]) }; break;
        case drumHorn: a = { "HORN DEPTH", pct (v[2]) }; b = { "DRIVE", pct (v[3]) }; break;
        case dimension: a = { "SWITCH 3", onOff (v[2]) }; b = { "SWITCH 4", onOff (v[3]) }; break;
        default: a = { "SHAPE", pct (v[2]) }; b = { "AM / FM", v[3] < 0.02 ? juce::String ("AM") : v[3] > 0.98 ? juce::String ("FM") : pct (v[3]) }; break;
    }
    return { speed, depth, a, b, Reading { "MIX", pct (v[4]) } };
}

/** First-order all-pass stages with feedback round the lot. */
struct Phase
{
    double z[16] {}, last = 0.0;
    void reset() noexcept { std::fill (std::begin (z), std::end (z), 0.0); last = 0.0; }
    static double coeff (double hz, double fs) noexcept { const double t = std::tan (pi * juce::jlimit (5.0, 0.45 * fs, hz) / fs); return (t - 1.0) / (t + 1.0); }
    double process (double x, const double* a, int stride, int n, double feedback) noexcept
    {
        double y = x + feedback * last;
        for (int i = 0; i < n; ++i)
        {
            const double c = a[i * stride], out = c * y + z[i];
            z[i] = y - c * out;
            y = out;
        }
        return last = y;
    }
};
} // namespace mm4

class Line6MM4 final : public l6::KnobbedFx
{
public:
    static PedalInfo makeInfo()
    {
        std::vector<KnobSpec> k { l6::modelDial (mm4::names, mm4::analogChorus), reel::percent ("Speed", 0.35f), reel::percent ("Depth", 0.6f), reel::percent ("Tweak", 0.3f),
                                  reel::percent ("Tweez", 0.3f), reel::percent ("Mix", 1.0f), ff::twoWay ("Sync", 0.0f, "Free", "Tempo") };
        return withHelp ({ "line6mm4", "MM4", "Line 6", juce::Colour (0xff2f62b8), juce::Colour (0xffffffff), std::move (k) }, {
            "which modulation effect you hear.",
            "how fast it moves. The rotary speakers have two speeds: slow below noon, fast above. On Dimension it is a switch.",
            "how far it moves. On Dimension it is a switch.",
            "changes job with the model; the panel shows what it does now.",
            "changes job with the model; the panel shows what it does now.",
            "from only your playing to only the effect. U-Vibe is deepest at noon and becomes a vibrato at full.",
            "Tempo makes Speed pick note lengths and follow Logic.",
        });
    }

private:
    using M = mm4::Model;

    void prepareFx() override
    {
        for (auto& l : line)
            l.allocate (reel::nextPow2 (0.05 * fs));
        optoOn = reel::onePole (0.005, fs);
        optoOff = reel::onePole (0.022, fs);
        lampUp = reel::onePole (0.02, fs);
        lampDown = reel::onePole (0.045, fs);
        smoothA = reel::onePole (0.0012, fs);
        toneLow = reel::lpCoeff (900.0, fs);
        drumLow = reel::lpCoeff (1100.0, fs);
        compA = reel::onePole (0.004, fs);
        compR = reel::onePole (0.15, fs);
    }
    void resetFx() override
    {
        for (int c = 0; c < 2; ++c)
        {
            line[c].clear();
            chain[c].reset();
            chainB[c].reset();
            opto[c] = lamp[c] = 0.0;
            lpA[c] = lpB[c] = dc[c] = 0.0;
        }
        for (auto* f : { &bbd, &post, &cross, &crossB, &body })
            f->reset();
        lfo = lfo2 = lfo3 = 0.0;
        drum = horn = 0.0;
        drumHz = hornHz = 0.0;
        rise = 0.0;
        comp = 0.0;
        w = 0;
    }

    void update() override
    {
        using namespace mm4;
        const int m = current;
        hz = synced && canSync (m) ? syncedHz (knob[0], tempo) : speedHz (m, knob[0]);
        // louder playing speeds these up, softer slows them down
        if (m == optoTrem || m == biasTrem || m == uVibe || m == pitchVibrato || m == panner)
            hz *= std::exp2 (3.2 * knob[3] * (follower.loudness() - 0.5));
        depth = knob[1];
        a = knob[2];
        b = knob[3];
        switch (m)
        {
            case analogFlanger: bbd.lowPass (7500.0, 0.7, fs); break;
            case jetFlanger:    bbd.lowPass (11000.0, 0.7, fs); break;
            case analogChorus:  bbd.lowPass (6500.0, 0.7, fs); break;
            case triChorus:     bbd.lowPass (10000.0, 0.7, fs); break;
            case dimension:     bbd.lowPass (9000.0, 0.7, fs); break;
            default:            bbd.lowPass (8000.0, 0.7, fs); break;
        }
        if (m == rotaryDrum || m == drumHorn)
        {
            const bool fast = knob[0] >= 0.5;
            const double t = chunk / fs;
            // (starts at speed rather than from a standstill)
            const double drumTo = fast ? (m == rotaryDrum ? 6.3 : 5.8) : 0.7, hornTo = fast ? 6.7 : 0.8;
            if (drumHz <= 0.0) drumHz = drumTo, hornHz = hornTo;
            drumHz += (drumTo - drumHz) * (1.0 - std::exp (-t / (m == rotaryDrum ? 0.7 : fast ? 1.6 : 2.2)));
            hornHz += (hornTo - hornHz) * (1.0 - std::exp (-t / (fast ? 0.35 : 0.6)));
            cross.lowPass (800.0, 0.7071, fs);
            crossB.highPass (800.0, 0.7071, fs);
            body.peak (220.0, 0.7, 2.5, fs);
            post.lowPass (m == rotaryDrum ? expMap (a, 1400.0, 6500.0) : 6500.0, 0.8, fs);
        }
        if (m == phaser || m == pannedPhaser)
        {
            const double s = l6::sine (lfo);
            sweep[0] = Phase::coeff (640.0 * std::exp2 (2.3 * depth * s), fs);
        }
        if (m == pitchVibrato)
            riseStep = 1.0 / (riseSeconds (a) * fs);
    }

    /** What went in `seconds` ago. */
    double tap (int c, double seconds) const noexcept { return line[c].hermite ((double) w - juce::jmax (3.0, seconds * fs)); }

    void tick (const double* dry, double* wet) override
    {
        using namespace mm4;
        lfo = l6::wrap (lfo + hz / fs);
        switch (current)
        {
            case optoTrem:
            {
                // a lamp on a photocell: quick to dip, slow to come back
                const double s = squared (l6::sine (lfo), a), want = std::pow (0.5 + 0.5 * s, 1.3);
                opto[0] += (want > opto[0] ? optoOn : optoOff) * (want - opto[0]);
                for (int c = 0; c < 2; ++c) wet[c] = dry[c] * (1.0 - 0.97 * depth * opto[0]) * (1.0 + 0.25 * depth);
                break;
            }
            case biasTrem:
                for (int c = 0; c < 2; ++c)
                {
                    // the bias swings the output tubes toward cut-off, a little of the wave's top with it
                    const double s = squared (l6::sine (lfo + 0.25 * c), a);
                    opto[c] += smoothA * (0.5 + 0.5 * s - opto[c]);
                    const double g = 1.0 - depth * opto[c], x = dry[c] * g * (1.0 + 0.3 * depth);
                    wet[c] = x + 0.35 * depth * opto[c] * (x * x - (dc[c] += toneLow * 0.01 * (x * x - dc[c])));
                }
                break;
            case phaser:
            {
                const int n = stages (b);
                const double fb = 0.86 * a;
                for (int c = 0; c < 2; ++c)
                    wet[c] = (1.0 - 0.3 * a) * 0.62 * (dry[c] + chain[c].process (dry[c], sweep, 0, n, fb));
                break;
            }
            case dualPhaser:
            {
                // two 6-stage phasers a quarter turn apart, one per side
                if ((w & 7) == 0)
                    for (int c = 0; c < 2; ++c)
                        sweep[c] = Phase::coeff (700.0 * std::exp2 (2.4 * depth * lamp[c]), fs);
                for (int c = 0; c < 2; ++c)
                {
                    lamp[c] += smoothA * (squared (l6::sine (lfo + 0.25 * c), b) - lamp[c]);
                    wet[c] = (1.0 - 0.3 * a) * 0.62 * (dry[c] + chain[c].process (dry[c], sweep + c, 0, 6, 0.88 * a));
                }
                break;
            }
            case pannedPhaser:
            {
                const double pan = panHz (b), base = panSide (a);
                lfo2 = l6::wrap (lfo2 + pan / fs);
                const double p = pan > 0.0 ? juce::jlimit (-1.0, 1.0, 0.6 * base + 0.9 * l6::sine (lfo2)) : base;
                opto[0] += smoothA * (p - opto[0]);
                const double th = 0.25 * pi * (opto[0] + 1.0), g[2] = { std::cos (th), std::sin (th) };
                for (int c = 0; c < 2; ++c)
                    wet[c] = 1.35 * g[c] * 0.62 * (dry[c] + chain[c].process (dry[c], sweep, 0, 4, 0.25));
                break;
            }
            case uVibe:
            {
                // a lamp and four photocells; the capacitors are far from equal (15n, 220n, 470p, 4n7)
                static constexpr double spread[4] = { 0.616, 0.042, 19.7, 1.97 };
                const double s = 0.5 + 0.5 * l6::sine (lfo), want = std::pow (s, 1.7);
                lamp[0] += (want > lamp[0] ? lampUp : lampDown) * (want - lamp[0]);
                if ((w & 7) == 0)
                    for (int i = 0; i < 4; ++i)
                        sweep[i] = Phase::coeff (spread[i] * 260.0 * std::exp2 (4.4 * depth * (lamp[0] - 0.25)), fs);
                for (int c = 0; c < 2; ++c)
                {
                    const double x = 0.9 * std::tanh (1.1 * dry[c]);
                    wet[c] = (1.0 - 0.35 * a) * chain[c].process (x, sweep, 1, 4, 0.75 * a);
                }
                break;
            }
            case analogFlanger: case jetFlanger:
            {
                const bool jet = current == jetFlanger;
                const double range = jet ? std::log2 (35.0) : 3.4, centre = manualMs (b);
                double gain = 1.0;
                if (jet) // its built-in compressor
                {
                    const double lv = juce::jmax (std::abs (dry[0]), std::abs (dry[1]));
                    comp += (lv > comp ? compA : compR) * (lv - comp);
                    gain = 1.6 / (1.0 + 2.6 * comp);
                }
                for (int c = 0; c < 2; ++c)
                {
                    const double t = triangle (l6::wrap (lfo + 0.12 * c));
                    // MXR: an even sweep of the delay, rounded; A/DA: an even sweep of the pitch, so it lingers at the top
                    const double shape = jet ? t : std::sin (0.5 * pi * t);
                    const double ms = juce::jlimit (0.25, 16.0, centre * std::exp2 (0.5 * range * depth * shape));
                    const double x = gain * dry[c], y = bbd.process (c, tap (c, 0.001 * ms));
                    line[c].write (w, std::tanh (x + (jet ? -0.9 : 0.86) * a * y));
                    wet[c] = (1.0 - 0.25 * a) * (jet ? 0.75 : 0.72) * (x + y);
                }
                break;
            }
            case analogChorus:
                for (int c = 0; c < 2; ++c)
                {
                    const double t = triangle (l6::wrap (lfo + 0.5 * c)), swing = juce::jmin (0.0026, 0.0045 * depth / juce::jmax (0.4, hz));
                    line[c].write (w, std::tanh (dry[c]));
                    const double y = bbd.process (c, tap (c, 0.0042 + swing * std::sin (0.5 * pi * t)));
                    const double x = a < 0.5 ? 0.72 * (dry[c] + y) : y;
                    lpA[c] += toneLow * (x - lpA[c]);
                    wet[c] = (b < 0.5 ? 1.0 : 1.0 - 0.7 * (2.0 * b - 1.0)) * lpA[c] + expMap (b, 0.2, 2.0) / 0.6325 * (x - lpA[c]);
                }
                break;
            case triChorus:
            {
                // each line has a slow and a fast LFO a third of a turn apart from the next line's
                lfo2 = l6::wrap (lfo2 + 6.1 * hz / fs);
                const double x = 0.5 * (dry[0] + dry[1]), d[3] = { depth, a, b };
                static constexpr double pan[3] = { 0.0, 0.5, 1.0 };
                line[0].write (w, x);
                double y[3];
                for (int i = 0; i < 3; ++i)
                {
                    const double third = i / 3.0, limit = juce::jmin (0.0042, 0.0045 / juce::jmax (0.5, hz));
                    y[i] = d[i] < 0.005 ? 0.0 : juce::jmin (1.0, 6.0 * d[i]) * tap (0, 0.0075 + 0.0013 * i + limit * d[i] * (l6::sine (lfo + third) + 0.13 * l6::sine (lfo2 + third)));
                }
                double l = 0.0, r = 0.0;
                for (int i = 0; i < 3; ++i) l += (1.0 - pan[i]) * y[i], r += pan[i] * y[i];
                wet[0] = 0.62 * dry[0] + 0.6 * bbd.process (0, l);
                wet[1] = 0.62 * dry[1] + 0.6 * bbd.process (1, r);
                break;
            }
            case pitchVibrato:
            {
                if (follower.env < 0.003) quiet = true;
                if (follower.onset && quiet) rise = 0.0, quiet = false;
                rise = juce::jmin (1.0, rise + riseStep);
                lfo = l6::wrap (lfo - 0.55 * (1.0 - rise) * hz / fs); // it speeds up as it comes in
                const double swing = juce::jmin (0.0035, 0.0075 * depth / juce::jmax (0.6, hz)) * rise;
                for (int c = 0; c < 2; ++c)
                {
                    line[c].write (w, dry[c]);
                    wet[c] = bbd.process (c, tap (c, 0.0045 + swing * l6::sine (lfo)));
                }
                break;
            }
            case panner:
            {
                const double t = triangle (l6::wrap (lfo + 0.25)), s = std::sin (0.5 * pi * t);
                const double p = a < 0.5 ? t + 2.0 * a * (s - t) : squared (s, 2.0 * a - 1.0);
                opto[0] += smoothA * (depth * p - opto[0]);
                const double th = 0.25 * pi * (opto[0] + 1.0);
                wet[0] = 1.4142 * std::cos (th) * dry[0];
                wet[1] = 1.4142 * std::sin (th) * dry[1];
                break;
            }
            case rotaryDrum: case drumHorn:
            {
                drum = l6::wrap (drum + drumHz / fs);
                horn = l6::wrap (horn - hornHz / fs); // the horn turns the other way
                double x = 0.5 * (dry[0] + dry[1]);
                const double g = 1.0 + 11.0 * b * b;
                x = std::tanh (g * x + 0.12 * b) - std::tanh (0.12 * b);
                x *= 1.0 / std::pow (g, 0.62);
                x = body.process (0, x);
                const bool two = current == drumHorn;
                line[0].write (w, two ? cross.process (0, x) : x);
                line[1].write (w, two ? crossB.process (0, x) : 0.0);
                for (int c = 0; c < 2; ++c)
                {
                    // each side's microphone sees the slot come round a quarter turn apart
                    const double s = std::cos (twoPi * (drum + 0.25 * c));
                    double y = tap (0, 0.0009 + 0.00045 * depth * (1.0 - s));
                    lpA[c] += drumLow * (y - lpA[c]);
                    const double facing = 0.5 + 0.5 * s;
                    y = lpA[c] * (1.0 - 0.22 * depth * (1.0 - facing)) + (y - lpA[c]) * (1.0 - 0.8 * depth * (1.0 - facing)); // the highs beam
                    if (two)
                    {
                        const double h = std::cos (twoPi * (horn + 0.25 * c)), hf = 0.5 + 0.5 * h;
                        y += 1.1 * tap (1, 0.0007 + 0.0005 * a * (1.0 - h)) * (1.0 - 0.72 * a * (1.0 - hf * hf));
                    }
                    wet[c] = 0.95 * post.process (c, y);
                }
                break;
            }
            case dimension:
            {
                // two lines on one LFO, in opposite directions, each fed inverted into the other side
                static constexpr double rate[4] = { 0.25, 0.5, 0.5, 0.65 }, swing[4] = { 0.0005, 0.00055, 0.0010, 0.0015 };
                double r = 0.0, d = 0.0;
                int lit = 0;
                for (int i = 0; i < 4; ++i)
                    if (knob[i] >= 0.5) { ++lit; r = juce::jmax (r, rate[i]); d += swing[i]; }
                lamp[0] += smoothA * ((lit > 0 ? 1.0 : 0.0) - lamp[0]);
                lamp[1] += 0.02 * smoothA * (d - lamp[1]);
                lfo2 = l6::wrap (lfo2 + juce::jmax (0.25, r) / fs);
                const double x = 0.5 * (dry[0] + dry[1]), t = std::sin (0.5 * pi * triangle (lfo2));
                line[0].write (w, x);
                double y[2] = { bbd.process (0, tap (0, 0.005 + lamp[1] * t)), bbd.process (1, tap (0, 0.005 - lamp[1] * t)) };
                for (int c = 0; c < 2; ++c) { lpA[c] += drumLow * 0.18 * (y[c] - lpA[c]); y[c] -= lpA[c]; } // the low end stays put
                for (int c = 0; c < 2; ++c)
                    wet[c] = dry[c] * (1.0 - 0.12 * lamp[0]) + lamp[0] * (0.72 * y[c] - 0.42 * y[1 - c]);
                break;
            }
            default: // ring modulator
            {
                const double s = squared (l6::sine (lfo), a), swing = juce::jmin (0.0018, 0.35 * depth / hz);
                for (int c = 0; c < 2; ++c)
                {
                    line[c].write (w, dry[c]);
                    const double am = dry[c] * (1.0 - depth + 1.25 * depth * s);
                    // FM: the carrier bends your notes' pitch instead of their level
                    opto[c] += 4.0 * smoothA * (s - opto[c]);
                    const double fm = tap (c, 0.002 + swing * (a > 0.01 ? opto[c] : s));
                    wet[c] = (1.0 - b) * am + b * fm;
                }
                break;
            }
        }
        ++w;
    }

    reel::Buffer line[2];
    mm4::Phase chain[2], chainB[2];
    reel::Biquad bbd, post, cross, crossB, body;
    double hz = 1.0, depth = 0.5, a = 0.5, b = 0.5, lfo = 0.0, lfo2 = 0.0, lfo3 = 0.0, sweep[16] {}, opto[2] {}, lamp[2] {}, lpA[2] {}, lpB[2] {}, dc[2] {};
    double drum = 0.0, horn = 0.0, drumHz = 0.0, hornHz = 0.0, rise = 0.0, riseStep = 0.001, comp = 0.0;
    double optoOn = 0.01, optoOff = 0.01, lampUp = 0.01, lampDown = 0.01, smoothA = 0.01, toneLow = 0.1, drumLow = 0.1, compA = 0.01, compR = 0.01;
    juce::int64 w = 0;
    bool quiet = true;
};
} // namespace pe
