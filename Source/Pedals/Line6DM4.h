#pragma once

// Line 6 DM4 Distortion Modeler: sixteen drives and fuzzes. Sources in Line6Fours.h.
//
// From the guides: the models and the pedals behind them; the knobs (Drive, Bass, Mid, Treble, Volume; Mid
// flat at noon) and their exceptions: Screamer's Mid is the TS's Tone, Classic Distortion's is the Rat's Filter
// (darker clockwise), Jet Fuzz has Feedback / Tone / phaser Speed, Line 6 Drive morphs from a '70s fuzz
// through a Rat / DS sound at noon to a Tone Bender, Sub Octave Fuzz has Sub, Boost Comp has a Dyna Comp-like Comp.
// Everything about the sound is a behavioural guess at each original: a recipe of filters, gain range, clipper,
// bias and voicing. (Where this board has the pedal itself - Rat, Tube Screamer, Big Muff, Tone Bender... -
// that one is simulated from its circuit and will be closer to the hardware.)

#include "CircuitPedal.h"
#include "Line6Fours.h"

namespace pe
{
namespace dm4
{
using namespace l6;
enum Model { tubeDrive, screamer, overdrive, classicDist, heavyDist, colorDrive, buzzSaw, facialFuzz, jumboFuzz, fuzzPi, jetFuzz, line6Drive, line6Dist, subOctave, octaveFuzz, boostComp };
inline const char* const names[numModels] = { "Tube Drive", "Screamer", "Overdrive", "Classic Distortion", "Heavy Distortion", "Color Drive", "Buzz Saw", "Facial Fuzz",
                                              "Jumbo Fuzz", "Fuzz Pi", "Jet Fuzz", "Line 6 Drive", "Line 6 Distortion", "Sub Octave Fuzz", "Octave Fuzz", "Boost Comp" };
inline const char* const sources[numModels] = { "Chandler Tube Driver", "Ibanez Tube Screamer", "DOD Overdrive 250", "ProCo Rat", "Boss Metal Zone", "Colorsound Overdriver", "Maestro Fuzz-Tone", "Arbiter Fuzz Face",
                                                "Vox Tone Bender", "EHX Big Muff Pi", "Roland Jet Phaser", "Line 6 original", "Line 6 original", "PAiA Roctave Divider", "Tycobrahe Octavia", "MXR Micro Amp" };

enum Knob { model, drive, bass, mid, treble, volume, numControls };
inline double eqDb (double v) noexcept { return 30.0 * (v - 0.5); }
inline juce::String dbText (double d) { return (d > 0.05 ? "+" : "") + juce::String (d, 1) + " dB"; }
inline double toneHz (double v) noexcept { return expMap (v, 700.0, 6500.0); }
inline double filterHz (double v) noexcept { return expMap (v, 15000.0, 480.0); }
inline double jetHz (double v) noexcept { return expMap (v, 0.05, 7.0); }

inline std::array<Reading, 5> readings (int m, const double* v)
{
    std::array<Reading, 5> r { Reading { "DRIVE", pct (v[0]) }, Reading { "BASS", dbText (eqDb (v[1])) }, Reading { "MID", dbText (eqDb (v[2])) },
                               Reading { "TREBLE", dbText (eqDb (v[3])) }, Reading { "VOLUME", levelText ((float) v[4], 12.0) } };
    switch (m)
    {
        case screamer:    r[2] = { "TONE", hzText (toneHz (v[2])) }; break;
        case classicDist: r[2] = { "FILTER", hzText (filterHz (v[2])) }; break;
        case jetFuzz:     r[1] = { "FEEDBACK", pct (v[1]) }; r[2] = { "TONE", pct (v[2]) }; r[3] = { "SPEED", hzText (jetHz (v[3])) }; break;
        case line6Drive:  r[2] = { "CHARACTER", v[2] < 0.25 ? "'70s fuzz" : v[2] < 0.75 ? "high gain" : "bender" }; break;
        case subOctave:   r[2] = { "SUB", pct (v[2]) }; break;
        case boostComp:   r[2] = { "COMP", pct (v[2]) }; break;
        default: break;
    }
    return r;
}

/** One distortion. Every entry is a number, so Line 6 Drive can blend between three of them. */
struct Recipe
{
    double hp, preHz, preQ, preDb;       // before the clipper
    double gainLo, gainHi;               // dB, across DRIVE
    double edge, bias, starve, second;   // clipper: 0 round .. 1 hard; asymmetry; level it needs to open; second stage dB
    double clean;                        // unclipped signal added back (feedback clippers)
    double lp, aHz, aQ, aDb, bHz, bQ, bDb; // voicing after it
    double trim;                         // dB, evens the models out
};
inline const Recipe& recipe (int m) noexcept
{
    static constexpr Recipe r[numModels] = {
        { 35, 900, 0.6, 3,     4, 44,  0.10, 0.35, 0.00, 6,   0.0,  7500, 450, 0.7, 2,     3000, 0.8, 1.5,  0 },
        { 20, 720, 0.4, 0,     10, 38, 0.35, 0.00, 0.00, 0,   1.0,  9000, 720, 0.6, 4,     100, 0.7, -3,    0 },
        { 45, 1200, 0.5, 1,    12, 46, 0.70, 0.18, 0.00, 0,   0.0,  8500, 800, 0.6, 1.5,   4000, 0.8, 1,    0 },
        { 60, 1500, 0.4, 6,    18, 62, 0.92, 0.00, 0.00, 0,   0.0,  14000, 1000, 0.5, 1,   3000, 0.7, 0,    0 },
        { 70, 1100, 0.7, 10,   14, 60, 0.75, 0.00, 0.00, 14,  0.0,  7000, 110, 1.1, 8,     4700, 1.2, 6,    0 },
        { 25, 600, 0.4, 1,     2, 42,  0.25, 0.28, 0.00, 0,   0.0,  9500, 250, 0.5, 2,     2500, 0.6, 2,    0 },
        { 190, 1800, 0.6, 5,   26, 54, 0.95, 0.45, 0.10, 0,   0.0,  8000, 350, 0.8, -5,    2600, 0.8, 5,    0 },
        { 30, 700, 0.5, 1,     8, 50,  0.45, 0.42, 0.02, 0,   0.0,  5200, 180, 0.6, 2,     1200, 0.7, 1,    0 },
        { 60, 1100, 0.6, 5,    20, 58, 0.65, 0.30, 0.03, 6,   0.0,  6000, 1300, 0.8, 5,    160, 0.8, 1,     0 },
        { 45, 500, 0.4, 0,     12, 58, 0.40, 0.00, 0.00, 18,  0.0,  5500, 950, 0.7, -8,    110, 0.8, 4,     0 },
        { 50, 900, 0.5, 3,     22, 56, 0.70, 0.25, 0.02, 6,   0.0,  8000, 700, 0.5, 1,     3500, 0.8, 2,    0 },
        { 50, 1300, 0.5, 5,    22, 62, 0.85, 0.05, 0.00, 4,   0.0,  8000, 900, 0.6, 2,     3000, 0.8, 1,    0 },
        { 55, 900, 0.5, 6,     26, 74, 0.80, 0.06, 0.00, 20,  0.0,  7000, 95, 0.9, 6,      2600, 0.8, 4,    0 },
        { 40, 800, 0.5, 0,     26, 58, 0.95, 0.00, 0.05, 6,   0.0,  4500, 200, 0.6, 3,     1500, 0.7, 0,    0 },
        { 50, 900, 0.5, 2,     20, 54, 0.60, 0.10, 0.02, 0,   0.0,  7500, 800, 0.6, 2,     2500, 0.8, 2,    0 },
        { 20, 900, 0.5, 0,     0, 26,  0.10, 0.05, 0.00, 0,   0.0,  18000, 900, 0.5, 0,    3000, 0.8, 0,    0 },
    };
    return r[m];
}
/** Line 6 Drive's three characters. */
inline Recipe character (double v) noexcept
{
    static constexpr Recipe ends[3] = {
        { 40, 500, 0.4, 0,     20, 54, 0.35, 0.35, 0.03, 10,  0.0,  4800, 900, 0.7, -5,    130, 0.8, 4,     1 },
        { 50, 1300, 0.5, 5,    22, 62, 0.85, 0.05, 0.00, 4,   0.0,  8000, 900, 0.6, 2,     3000, 0.8, 1,    0 },
        { 80, 1500, 0.6, 7,    24, 60, 0.95, 0.40, 0.05, 6,   0.0,  8500, 1700, 0.8, 7,    250, 0.8, -3,    -1 } };
    const double x = 2.0 * clamp01 (v);
    const int i = x < 1.0 ? 0 : 1;
    const double t = x - i;
    Recipe out {};
    const auto* a = reinterpret_cast<const double*> (&ends[i]);
    const auto* b = reinterpret_cast<const double*> (&ends[i + 1]);
    auto* o = reinterpret_cast<double*> (&out);
    static_assert (sizeof (Recipe) == 19 * sizeof (double));
    for (int k = 0; k < 19; ++k)
        o[k] = a[k] + t * (b[k] - a[k]);
    return out;
}

/** Round to hard, always unity at the bottom and 1 at the top. */
inline double clip (double x, double edge) noexcept
{
    const double x2 = x * x;
    return (1.0 - edge) * std::tanh (x) + edge * x / std::sqrt (std::sqrt (1.0 + x2 * x2));
}

/** Tone controls that are exactly flat at noon. */
struct FlatEq
{
    double low = 0.0, high = 0.0, lowA = 0.01, highA = 0.1, bassG = 1.0, trebleG = 1.0;
    Biquad middle;
    void prepare (double fs) noexcept { lowA = lpCoeff (180.0, fs); highA = lpCoeff (2600.0, fs); }
    void reset() noexcept { low = high = 0.0; middle.reset(); }
    void set (double bassDb, double midDb, double trebleDb, double fs) noexcept
    {
        bassG = dbToGain (bassDb);
        trebleG = dbToGain (trebleDb);
        middle.peak (750.0, 0.6, midDb, fs);
    }
    double process (double x) noexcept
    {
        low += lowA * (x - low);
        high += highA * (x - high);
        return middle.process (0, x + (bassG - 1.0) * low + (trebleG - 1.0) * (x - high));
    }
};

class Model16
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        eq.prepare (fs);
        dcA = lpCoeff (18.0, fs);
        subA = lpCoeff (220.0, fs);
        envUp = onePole (0.004, fs);
        envDown = onePole (0.12, fs);
        reset();
    }
    void reset()
    {
        for (auto* f : { &hp, &pre, &lp, &va, &vb, &tone, &track })
            f->reset();
        eq.reset();
        dc1 = dc2 = sub1 = env = lfo = last = 0.0;
        for (auto& z : ap) z = 0.0;
        flip = flop = above = false;
        gate = 1.0;
    }
    void setControls (const KnobValues& k)
    {
        wanted = modelAt (rotaryIndex (k[Knob::model], numModels));
        knobs = k;
        if (current < 0)
            current = wanted;
        if (current == wanted)
            apply();
    }

    double process (double x) noexcept
    {
        if (current != wanted || gate < 1.0)
        {
            gate = juce::jlimit (0.0, 1.0, gate + (current == wanted ? 1.0 : -1.0) / (0.005 * fs));
            if (current != wanted && gate <= 0.0)
            {
                current = wanted;
                reset();
                gate = 0.0;
                apply();
            }
        }
        const double in = x;
        const double level = std::abs (in);
        env += (level > env ? envUp : envDown) * (level - env);

        if (current == boostComp && comp > 0.0) // evens you out by up to 20 dB
            x *= std::pow (0.35 / juce::jmax (0.02, env), 0.72 * comp);
        x = pre.process (0, hp.process (0, x));

        if (current == octaveFuzz)
        {
            // full-wave rectifying doubles the note; the two diodes aren't quite a match
            const double u = 6.0 * x;
            x = (std::sqrt (u * u + 0.0025) - 0.05) / 6.0 * 1.5 + 0.12 * x;
            dc2 += dcA * (x - dc2);
            x -= dc2;
        }
        double y = gain * x;
        if (r.starve > 0.0) // a badly biased transistor: nothing until the signal is big enough
        {
            const double a = std::abs (y);
            y *= a / (a + r.starve * 4.0);
        }
        y = clip (y + r.bias, r.edge) - offset;
        if (r.second > 0.0)
        {
            dc1 += dcA * (y - dc1);
            y = clip (second * (y - dc1), r.edge);
        }
        y += r.clean * in * 1.6;

        if (current == subOctave)
        {
            // flip-flops: one and two octaves down
            const double t = track.process (0, in);
            const double th = 0.18 * env + 0.0008;
            if (! above && t > th) { above = true; flip = ! flip; if (flip) flop = ! flop; }
            else if (above && t < -th) above = false;
            const double open = clamp01 ((env - 0.004) / 0.02);
            const double sq = open * ((flip ? 0.6 : -0.6) + (flop ? 0.55 : -0.55));
            sub1 += subA * 4.0 * (sq - sub1);
            y = (1.0 - 0.55 * sub) * y * open + 1.25 * sub * sub1;
        }
        y = vb.process (0, va.process (0, lp.process (0, y)));
        if (toneOn)
            y = tone.process (0, y);
        if (current == jetFuzz)
        {
            // eight stages, a slow triangle
            lfo = wrap (lfo + jet / fs);
            if ((count++ & 31) == 0)
            {
                const double t = std::tan (pi * 520.0 * std::exp2 (2.2 * std::sin (0.5 * pi * triangle (lfo))) / fs);
                apc = (t - 1.0) / (t + 1.0);
            }
            double p = y + feedback * last;
            for (auto& z : ap)
            {
                const double out = apc * p + z;
                z = p - apc * out;
                p = out;
            }
            last = p;
            y = (1.0 - 0.35 * feedback) * 0.7 * (y + p);
        }
        else
            y = eq.process (y);
        dcOut += dcA * (y - dcOut);
        return gate * level_ * (y - dcOut);
    }

private:
    void apply() noexcept
    {
        const double v[5] = { knobs[drive], knobs[bass], knobs[mid], knobs[treble], knobs[volume] };
        r = current == line6Drive ? character (v[2]) : recipe (current);
        gain = dbToGain (r.gainLo + (r.gainHi - r.gainLo) * v[0]);
        second = dbToGain (r.second);
        offset = clip (r.bias, r.edge);
        hp.highPass (r.hp, 0.6, fs);
        pre.peak (r.preHz, r.preQ, r.preDb, fs);
        if (current == screamer) // only what is above 720 Hz is driven hard
            pre.highPass (300.0, 0.5, fs);
        lp.lowPass (r.lp, 0.6, fs);
        va.peak (r.aHz, r.aQ, r.aDb, fs);
        vb.peak (r.bHz, r.bQ, r.bDb, fs);
        track.lowPass (300.0, 0.7, fs);
        toneOn = current == screamer || current == classicDist || current == jetFuzz;
        if (toneOn)
            tone.lowPass (current == screamer ? toneHz (v[2]) : current == classicDist ? filterHz (v[2]) : expMap (v[2], 900.0, 9000.0), 0.6, fs);
        const bool midIsMid = ! (toneOn || current == line6Drive || current == subOctave || current == boostComp);
        eq.set (eqDb (v[1]), midIsMid ? eqDb (v[2]) : 0.0, eqDb (v[3]), fs);
        feedback = 0.85 * v[1];
        jet = jetHz (v[3]);
        sub = v[2];
        comp = v[2];


        level_ = levelAtNoon (v[4], 12.0) * dbToGain (r.trim + trims[current]);
    }
    static constexpr double trims[numModels] = { -15.4, -9.6, -15.4, -17.3, -24.3, -14.1, -13.5, -16.4, -18.0, -20.9, -16.1, -17.2, -22.4, -18.2, -16.0, -5.0 };

    double fs = 192000.0;
    int current = -1, wanted = 0, count = 0;
    KnobValues knobs {};
    Recipe r {};
    Biquad hp, pre, lp, va, vb, tone, track;
    FlatEq eq;
    double gain = 1.0, second = 1.0, offset = 0.0, level_ = 1.0, feedback = 0.0, jet = 1.0, sub = 0.0, comp = 0.0;
    double dc1 = 0.0, dc2 = 0.0, dcOut = 0.0, dcA = 0.001, sub1 = 0.0, subA = 0.01, env = 0.0, envUp = 0.01, envDown = 0.001, lfo = 0.0, last = 0.0, ap[8] {}, apc = 0.0, gate = 1.0;
    bool toneOn = false, flip = false, flop = false, above = false;
};
} // namespace dm4

class Line6DM4 final : public CircuitPedal<dm4::Model16>
{
public:
    Line6DM4() : CircuitPedal (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        std::vector<KnobSpec> k { l6::modelDial (dm4::names, dm4::screamer), reel::percent ("Drive", 0.5f), reel::percent ("Bass", 0.5f), reel::percent ("Mid", 0.5f),
                                  reel::percent ("Treble", 0.5f), reel::levelKnob ("Volume", 0.5f, 12.0) };
        return withHelp ({ "line6dm4", "DM4", "Line 6", juce::Colour (0xffc79a3a), juce::Colour (0xff17130a), std::move (k) }, {
            "which distortion you hear.",
            "how hard it distorts.",
            "low end, flat at noon. On Jet Fuzz it is the phaser's feedback.",
            "midrange, flat at noon. On some models it does another job; the panel shows which.",
            "high end, flat at noon. On Jet Fuzz it is the phaser's speed.",
            "output level.",
        });
    }
};
} // namespace pe
