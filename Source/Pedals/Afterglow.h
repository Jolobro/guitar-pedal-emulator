#pragma once

// Afterglow: a reverb whose core runs at a variable rate, with shimmer, glimmer, drive, a synth filter,
// modulation and an 8-step pitch sequencer, modelled on the Strymon NightSky. A digital design with no
// schematic, so this is a behavioural model written from the plug-in manual (Rev A) and the Sound On
// Sound review of the pedal; the name and the panel are our own.
//
// What those fix:
//  - The core's processing rate IS Size/Pitch: slower = bigger and lower, and whatever is ringing changes
//    pitch with it. Smooth = +/-1.25 octaves; Half Step and Scale = +/-1 octave (eleven scales). Fully left
//    is highest. Glide smooths the steps.
//  - Sparse (granular), Dense (plate-like, quick), Diffuse (slow wash). Length: under 1 s to nearly endless.
//  - Low Cut acts in the core and at the output. High Cut acts in the core (Regen) or as a 24 dB/oct
//    resonant low-pass on the output (Low Pass).
//  - Mod: 0.06 - 12 Hz; triangle, square, ramp, saw, random, envelope + and -; onto the core's delay
//    lines, Size/Pitch (before quantizing) or High Cut.
//  - Shimmer -1 .. +1 octave with -/+ detune, at the core's input or regenerating inside it. Glimmer
//    enhances high or low harmonics. Drive before or after the core.
//  - Hold: Infinite (new notes pile up) or Freeze (they don't). Dry: off, unity at noon, +3 dB full up.
//  - Sequencer (the pedal's): up to 8 pitches; a step switched off is skipped, not a rest.
// Guesses: the reverb network itself, every curve, pre-delay to 1 s, glide to 2 s, detune of 12 cents,
// Quartals as stacked fourths. Left out: sidechain shapes, Morph (automate the knobs), MIDI. The
// sequencer follows the host's tempo but not its song position.

#include "ReelParts.h"

namespace pe
{
namespace glow
{
using namespace reel;

inline const std::vector<juce::String>& scaleNames()
{
    static const std::vector<juce::String> names { "Minor Pent", "Major Pent", "Major", "Dorian", "Minor Blues", "Harm Minor",
                                                   "Whole Tone", "Diminished", "Phrygian", "Lydian", "Quartals" };
    return names;
}
/** One bit per semitone above the root. */
constexpr int scaleBits (std::initializer_list<int> notes)
{
    int b = 0;
    for (int i : notes)
        b |= 1 << i;
    return b;
}
constexpr int scales[11] = {
    scaleBits ({ 0, 3, 5, 7, 10 }), scaleBits ({ 0, 2, 4, 7, 9 }), scaleBits ({ 0, 2, 4, 5, 7, 9, 11 }), scaleBits ({ 0, 2, 3, 5, 7, 9, 10 }),
    scaleBits ({ 0, 3, 5, 6, 7, 10 }), scaleBits ({ 0, 2, 3, 5, 7, 8, 11 }), scaleBits ({ 0, 2, 4, 6, 8, 10 }), scaleBits ({ 0, 2, 3, 5, 6, 8, 9, 11 }),
    scaleBits ({ 0, 1, 3, 5, 7, 8, 10 }), scaleBits ({ 0, 2, 4, 6, 7, 9, 11 }), scaleBits ({ 0, 5, 10 }) };

enum Quantize { smooth, halfStep, scale };

/** The core's pitch in semitones for a knob position (0 = highest). */
inline double coreSemitones (double v, int quantize, int scaleIndex) noexcept
{
    v = clamp01 (v);
    if (quantize == smooth)
        return 15.0 * (1.0 - 2.0 * v);
    const double want = 12.0 * (1.0 - 2.0 * v);
    if (quantize == halfStep)
        return std::round (want);
    double best = 0.0, error = 1.0e9;
    for (int s = -12; s <= 12; ++s)
        if ((scales[juce::jlimit (0, 10, scaleIndex)] >> ((s + 12) % 12)) & 1)
            if (std::abs (s - want) < error - 1.0e-9)
                best = s, error = std::abs (s - want);
    return best;
}

/** Shimmer intervals: 26 stops, -12 .. -1, - detune, + detune, +1 .. +12. */
constexpr int numIntervals = 26;
inline int intervalIndex (double v) noexcept { return juce::jlimit (0, numIntervals - 1, juce::roundToInt (v * (numIntervals - 1))); }
inline double intervalSemitones (int i) noexcept { return i < 12 ? i - 12.0 : i == 12 ? -0.12 : i == 13 ? 0.12 : i - 13.0; }

/** Two crossfading taps on a short delay: soft and grainless enough for a reverb. */
class Shifter
{
public:
    void allocate (double rate) { window = 0.075 * rate; line.allocate (nextPow2 (2.2 * window)); reset(); }
    void reset() noexcept { line.clear(); phase = 0.0; now = 0; }
    double process (double x, double ratio) noexcept
    {
        line.write (now, x);
        phase += (1.0 - ratio) / window;
        phase -= std::floor (phase);
        const double other = phase < 0.5 ? phase + 0.5 : phase - 0.5;
        const double g = std::sin (pi * phase), h = std::sin (pi * other);
        const double y = g * line.linear ((double) now - 2.0 - phase * window) + h * line.linear ((double) now - 2.0 - other * window);
        ++now;
        return y;
    }

private:
    Buffer line;
    double window = 2400.0, phase = 0.0;
    juce::int64 now = 0;
};

/** What the core is asked to do, refreshed every control step. */
struct CoreSettings
{
    int texture = 1;            // sparse, dense, diffuse
    double seconds = 3.0;       // decay (RT60) at the middle Size
    bool hold = false;
    double damp = 1.0;          // one-pole coefficient in the loop (1 = none)
    double lowCut = 0.0;        // one-pole high-pass coefficient (0 = none)
    double shimmer = 0.0, shimmerRatio = 2.0;
    bool regen = false;
    double wobble = 0.0;        // delay-line modulation from MOD, -1 .. 1
};

/** The reverb network. It ticks at its own rate; everything in it is counted in ticks. */
class Core
{
public:
    static constexpr double rate = 32000.0; // at the middle of Size
    static constexpr int lines = 8;

    void allocate()
    {
        for (auto& l : line)
            l.allocate (8192);
        for (auto& l : loopAp)
            l.allocate (2048);
        for (auto& side : diffuser)
            for (auto& d : side)
                d.allocate (4096);
        for (auto& g : grainLine)
            g.allocate (32768);
        for (auto& s : shifter)
            s.allocate (rate);
        reset();
    }
    void reset() noexcept
    {
        for (auto& l : line) l.clear();
        for (auto& l : loopAp) l.clear();
        for (auto& side : diffuser) for (auto& d : side) d.clear();
        for (auto& g : grainLine) g.clear();
        for (auto& s : shifter) s.reset();
        std::fill (std::begin (lp), std::end (lp), 0.0);
        std::fill (std::begin (hp), std::end (hp), 0.0);
        last[0] = last[1] = 0.0;
        now = 0;
        drift = 0.0;
        rng.seed (23);
        for (auto& g : grains)
            g = {};
        swap = 1.0;
        running = -1;
        excursion = 0.0;
    }

    void set (const CoreSettings& c) noexcept
    {
        s = c;
        if (running < 0)
            running = s.texture;
        for (int i = 0; i < lines; ++i)
            gain[i] = s.hold ? 1.0 : std::pow (10.0, -3.0 * (length (i) + apLength (i)) / (s.seconds * rate));
    }

    void tick (double inL, double inR, double& outL, double& outR) noexcept
    {
        // changing texture: fade out, rebuild, fade in
        swap += juce::jlimit (-0.002, 0.002, (running == s.texture ? 1.0 : 0.0) - swap);
        if (running != s.texture && swap <= 0.0)
        {
            const auto keep = s;
            reset();
            running = keep.texture;
            swap = 0.0;
            set (keep);
        }

        double in[2] = { inL, inR };
        if (s.shimmer > 1.0e-4)
            for (int c = 0; c < 2; ++c)
            {
                // Regen shifts the tail itself again and again; it takes over part of the loop's energy
                const double up = shifter[c].process (s.regen ? last[c] : in[c], s.shimmerRatio);
                in[c] = s.regen ? in[c] + (s.hold ? 0.12 : 0.38) * s.shimmer * up : (1.0 - 0.45 * s.shimmer) * in[c] + 1.1 * s.shimmer * up;
            }

        if (running == 0)
            grain (in);
        else
            for (int c = 0; c < 2; ++c)
                for (int d = 0; d < 4; ++d)
                {
                    static constexpr int dense[2][4] = { { 142, 107, 379, 277 }, { 151, 113, 367, 283 } };
                    static constexpr int slow[2][4] = { { 673, 1193, 1871, 2843 }, { 709, 1153, 1933, 2767 } };
                    const double g = running == 1 ? (d < 2 ? 0.72 : 0.62) : 0.7;
                    auto& b = diffuser[c][d];
                    const double old = b.at (now - (running == 1 ? dense : slow)[c][d]);
                    const double w = in[c] + g * old;
                    in[c] = old - g * w;
                    b.write (now, w);
                }

        // a little constant movement keeps long tails from ringing; Hold stills it
        drift += (s.hold ? 0.0 : 0.43) / rate;
        drift -= std::floor (drift);
        excursion += 0.004 * (s.wobble - excursion);
        double v[lines], total = 0.0;
        for (int i = 0; i < lines; ++i)
        {
            const double still = std::round (length (i));
            double move = 0.0;
            if (! s.hold)
                move = 2.5 * std::sin (twoPi * (drift + 0.125 * i));
            move += 90.0 * excursion * ((i & 1) ? -1.0 : 1.0) * (1.0 - 0.07 * i);
            const double d = still + move;
            v[i] = std::abs (move) < 1.0e-6 ? line[i].at (now - (juce::int64) still) : line[i].hermite ((double) now - d);
            if (running != 0)
            {
                const double g = running == 1 ? 0.5 : 0.62, old = loopAp[i].at (now - (juce::int64) apLength (i));
                const double w = v[i] + g * old;
                v[i] = old - g * w;
                loopAp[i].write (now, w);
            }
            if (! s.hold)
            {
                lp[i] += s.damp * (v[i] - lp[i]);
                hp[i] += s.lowCut * (lp[i] - hp[i]);
                v[i] = lp[i] - hp[i];
            }
            else
                lp[i] = v[i];
            v[i] *= gain[i];
            total += v[i];
        }
        total *= 2.0 / lines;
        const double open = 0.5;
        for (int i = 0; i < lines; ++i)
            line[i].write (now, softLimit (v[i] - total + open * ((i & 1) ? in[1] : in[0]) * (i & 2 ? -1.0 : 1.0)));
        ++now;
        last[0] = v[0] - v[2] + v[4] - v[6];
        last[1] = v[1] - v[3] + v[5] - v[7];
        const double level = (running == 0 ? 0.8 : running == 1 ? 0.55 : 0.5) * swap;
        outL = level * last[0];
        outR = level * last[1];
        last[0] *= 0.5;
        last[1] *= 0.5;
    }

private:
    double length (int i) const noexcept
    {
        static constexpr double dense[] = { 887, 1031, 1187, 1361, 1543, 1741, 1949, 2179 };
        return dense[i] * (running == 0 ? 2.4 : running == 1 ? 1.0 : 1.9);
    }
    double apLength (int i) const noexcept
    {
        static constexpr int ap[] = { 331, 353, 389, 421, 457, 487, 523, 557 };
        return running == 0 ? 0.0 : (double) (running == 1 ? ap[i] : 2 * ap[i] + 1);
    }
    /** Sparse: short windowed snatches of the last second, each at its own distance and side. */
    void grain (double* in) noexcept
    {
        grainLine[0].write (now, in[0]);
        grainLine[1].write (now, in[1]);
        double y[2] = { 0.55 * in[0], 0.55 * in[1] };
        for (auto& g : grains)
        {
            if (g.left <= 0)
            {
                g.total = g.left = (int) (rate * (0.03 + 0.12 * rng.next()));
                g.back = (int) (rate * (0.02 + 0.8 * rng.next() * rng.next()));
                g.side = rng.next();
                g.level = 0.35 + 0.65 * rng.next();
            }
            const double w = std::sin (pi * (double) g.left / g.total), l = g.level * w * w;
            const auto p = now - g.back;
            y[0] += l * (1.0 - g.side) * grainLine[0].at (p);
            y[1] += l * g.side * grainLine[1].at (p);
            --g.left;
        }
        in[0] = 0.7 * y[0];
        in[1] = 0.7 * y[1];
    }

    struct Grain { int left = 0, total = 1, back = 100; double side = 0.5, level = 0.0; };
    CoreSettings s;
    Buffer line[lines], loopAp[lines], diffuser[2][4], grainLine[2];
    Shifter shifter[2];
    Grain grains[7];
    Rng rng;
    double gain[lines] {}, lp[lines] {}, hp[lines] {}, last[2] {}, drift = 0.0, swap = 1.0, excursion = 0.0;
    int running = -1;
    juce::int64 now = 0;
};
} // namespace glow

class Afterglow final : public Pedal
{
public:
    enum Knob
    {
        length, preDelay, size, glideTime, lowCut, highCut, resonance, modSpeed, modDepth,
        shimmer, interval, glimmer, drive, reverbMix, dryMix,
        texture, quantize, scale, filterType, modTarget, modShape, shimmerType, enhance, drivePosition,
        hold, holdMode, sequencer, seqRate, step1, numControls = step1 + 8
    };
    enum Texture { sparse, dense, diffuse };
    enum Shape { triangle, square, ramp, saw, random, envUp, envDown };
    enum Target { toVerb, toPitch, toFilter };

    static double decaySeconds (double v) noexcept { return 0.5 * std::pow (400.0, std::pow (reel::clamp01 (v), 1.35)); } // 0.5 .. 200 s
    static double modHz (double v) noexcept { return reel::expMap (v, 0.06, 12.0); }
    static double cutHz (double v) noexcept { return reel::expMap (v, 20000.0, 180.0); }
    static double bassHz (double v) noexcept { return reel::expMap (v, 20.0, 1200.0); }
    static double rateBeats (int i) noexcept
    {
        static constexpr double b[] = { 4.0, 2.0, 1.0, 0.5, 1.0 / 3.0, 0.25 };
        return b[juce::jlimit (0, 5, i)];
    }
    /** A step knob: off at the bottom, then Size/Pitch's whole travel (low to high, unlike Size). */
    static bool stepOn (float v) noexcept { return v >= 0.05f; }
    static double stepPosition (float v) noexcept { return 1.0 - reel::clamp01 ((v - 0.06) / 0.94); }

    static PedalInfo makeInfo()
    {
        using namespace reel;
        auto semis = [] (double s) { return juce::String (s > 0.004 ? "+" : "") + juce::String (s, std::abs (s - std::round (s)) < 0.005 ? 0 : 2) + " st"; };
        auto amount = [] (const char* name, float d) { return KnobSpec { name, d, [] (float v) { return v < 0.005f ? juce::String ("Off") : formatPercent (v); } }; };
        std::vector<KnobSpec> k {
            { "Length", 0.45f, [] (float v) { return v > 0.995f ? juce::String ("Nearly endless") : secondsText (decaySeconds (v)); } },
            { "Pre-Delay", 0.1f, [] (float v) { return secondsText (v * v); } },
            { "Size / Pitch", 0.5f, [semis] (float v) { return semis (glow::coreSemitones (v, glow::smooth, 0)) + " smooth, " + semis (std::round (12.0 - 24.0 * v)) + " stepped"; } },
            { "Glide", 0.15f, [] (float v) { return secondsText (2.0 * v * v); } },
            { "Low Cut", 0.15f, [] (float v) { return v < 0.005f ? juce::String ("Off") : mf::hz (bassHz (v)); } },
            { "High Cut", 0.25f, [] (float v) { return v < 0.005f ? juce::String ("Off") : mf::hz (cutHz (v)); } },
            percent ("Resonance", 0.0f),
            { "Speed", 0.4f, [] (float v) { return mf::hz (modHz (v)); } },
            amount ("Depth", 0.0f),
            amount ("Shimmer", 0.0f),
            { "Interval", 1.0f, [] (float v)
              {
                  const int i = glow::intervalIndex (v);
                  return i == 12 ? juce::String ("- Detune") : i == 13 ? juce::String ("+ Detune")
                                 : (i > 13 ? "+" : "") + juce::String (juce::roundToInt (glow::intervalSemitones (i))) + " st";
              } },
            amount ("Glimmer", 0.0f),
            amount ("Drive", 0.0f),
            levelKnob ("Reverb", 0.5f, 6.0),
            levelKnob ("Dry", 0.5f, 3.0),
            ff::threeWay ("Texture", 0.5f, { "Sparse", "Dense", "Diffuse" }),
            ff::threeWay ("Quantize", 0.0f, { "Smooth", "Half Step", "Scale" }),
            mf::selector ("Scale", 0, glow::scaleNames()),
            ff::twoWay ("Filter", 0.0f, "Regen", "Low Pass"),
            ff::threeWay ("Mod Target", 0.0f, { "Verb", "Pitch", "Filter" }),
            mf::selector ("Mod Shape", 0, { "Triangle", "Square", "Ramp", "Saw", "Random", "Env +", "Env -" }),
            ff::twoWay ("Shimmer Type", 0.0f, "Input", "Regen"),
            ff::twoWay ("Enhance", 1.0f, "Low", "High"),
            ff::twoWay ("Drive At", 0.0f, "Pre", "Post"),
            mf::stomp ("Hold"),
            ff::twoWay ("Hold Mode", 0.0f, "Infinite", "Freeze"),
            mf::stomp ("Sequence"),
            mf::selector ("Seq Rate", 2, { "1 Bar", "1/2", "1/4", "1/8", "1/8T", "1/16" }),
        };
        static constexpr float tune[8] = { 0.53f, 0.7625f, 0.53f, 0.84f, 0.0f, 0.0f, 0.0f, 0.0f };
        for (int i = 0; i < 8; ++i)
            k.push_back ({ "Step " + juce::String (i + 1), tune[i], [semis] (float v)
                           { return stepOn (v) ? semis (std::round (12.0 - 24.0 * stepPosition (v))) : juce::String ("Skip"); } });
        return withHelp ({ "afterglow", "Afterglow", "Strymon-style", juce::Colour (0xff15244d), juce::Colour (0xfff7dcc4), std::move (k), "NightSky-style" }, {
            "how long the reverb lasts.",
            "gap before the reverb starts.",
            "size of the space and its pitch together. Turning it retunes whatever is ringing: left is higher.",
            "slides between pitches instead of jumping.",
            "removes lows, in the reverb and at its output.",
            "removes highs, where Filter says.",
            "emphasis at the cutoff. Only with Filter on Low Pass.",
            "rate of the modulation.",
            "amount of modulation. Fully left is off.",
            "amount of pitch-shifted reverb. Fully left is off.",
            "how far the shimmer is shifted, an octave down to an octave up.",
            "adds new harmonics to the reverb. Fully left is off.",
            "overdrives the reverb. Fully left is off.",
            "level of the reverb.",
            "level of your untouched signal. Noon is unchanged.",
            "Sparse is grainy, Dense is quick like a plate, Diffuse swells slowly.",
            "makes Size / Pitch glide freely, step in semitones, or follow a scale.",
            "the scale used when Quantize is on Scale.",
            "Regen darkens the tail as it fades; Low Pass is a synth-style filter on the output.",
            "what the modulation moves: the reverb itself, its pitch, or High Cut.",
            "shape of the movement. The Env shapes follow how hard you play.",
            "Input shifts once; Regen keeps climbing or falling as it rings.",
            "which harmonics Glimmer brings out.",
            "drive before the reverb, or on its tail.",
            "keeps the reverb ringing. Hold Mode decides what new notes do.",
            "Infinite lets new notes join the held sound; Freeze keeps them out.",
            "plays the eight steps as reverb pitches.",
            "how long each step lasts, in Logic's tempo.",
            "pitch of step 1. Fully left skips it.",
            "pitch of step 2. Fully left skips it.",
            "pitch of step 3. Fully left skips it.",
            "pitch of step 4. Fully left skips it.",
            "pitch of step 5. Fully left skips it.",
            "pitch of step 6. Fully left skips it.",
            "pitch of step 7. Fully left skips it.",
            "pitch of step 8. Fully left skips it.",
        });
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        chans = juce::jlimit (1, 2, numChannels);
        core.allocate();
        for (auto& p : pre)
            p.allocate (reel::nextPow2 (1.1 * fs));
        reset();
    }

    void reset() override
    {
        core.reset();
        for (auto& p : pre)
            p.clear();
        for (auto* f : { &aa1, &aa2, &image1, &image2, &cutOut, &glimmerIn, &glimmerOut })
            f->reset();
        for (auto& c : history) std::fill (std::begin (c), std::end (c), 0.0);
        for (auto& c : ticks) std::fill (std::begin (c), std::end (c), 0.0);
        for (auto& c : ladder) std::fill (std::begin (c), std::end (c), 0.0);
        rng.seed (5);
        phase = lfo = env = glimmerEnv = 0.0;
        held = rng.bipolar();
        now = 0;
        counter = step = 0;
        stepClock = 0.0;
        started = seqWas = false;
        lamp[0] = lamp[1] = 0.0f;
    }

    void setTempo (double bpm) override { tempo = bpm > 1.0 ? bpm : 120.0; }
    /** 0: the modulation (0 .. 1); 1: the tail's level; 2 .. 9: the sequencer's current step. */
    float light (int i) const override
    {
        return i < 2 ? lamp[juce::jmax (0, i)].load() : (stepLamp.load() == i - 2 ? 1.0f : 0.0f);
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace reel;
        const int n = (int) block.getNumSamples(), nc = juce::jmin (chans, (int) block.getNumChannels());
        const int shape = rotaryIndex (k[modShape], 7), target3 = juce::jlimit (0, 2, juce::roundToInt (k[modTarget] * 2.0f));
        const int quant = juce::jlimit (0, 2, juce::roundToInt (k[quantize] * 2.0f)), whichScale = rotaryIndex (k[scale], 11);
        const bool lowPass = k[filterType] >= 0.5f, holding = k[hold] >= 0.5f, freeze = holding && k[holdMode] >= 0.5f;
        const bool seq = k[sequencer] >= 0.5f, post = k[drivePosition] >= 0.5f, high = k[enhance] >= 0.5f;

        const double target[numSmoothed] = { levelAtNoon (k[reverbMix], 6.0), levelAtNoon (k[dryMix], 3.0), (double) k[preDelay] * k[preDelay] * fs,
                                             freeze ? 0.0 : 1.0, post ? 0.0 : 1.0, k[drive], k[glimmer], lowPass ? 1.0 : 0.0, high ? 1.0 : 0.0,
                                             k[shimmer], k[highCut], k[lowCut], k[resonance] };
        if (seq && ! seqWas)
        {
            step = -1; // the next tick lands on the first step that is on
            stepClock = 1.0;
        }
        seqWas = seq;
        bool anyStep = false;
        for (int i = 0; i < 8; ++i)
            anyStep = anyStep || stepOn (k[(size_t) (step1 + i)]);
        const double stepInc = tempo / (60.0 * rateBeats (rotaryIndex (k[seqRate], 6)) * fs);
        if (! started)
        {
            std::copy (std::begin (target), std::end (target), std::begin (sm));
            pitch = glow::coreSemitones (k[size], quant, whichScale);
            started = true;
        }

        const double glide = onePole (0.015, fs), slow = onePole (0.08, fs), lfoInc = modHz (k[modSpeed]) / fs;
        const double depth = k[modDepth], sense = 14.0 * depth * depth;
        const double envUpA = onePole (0.004, fs), envDownA = onePole (0.18, fs);
        // (smooth knob moves always take a moment, or they'd zip)
        const double pitchGlide = onePole (juce::jmax (0.012, 0.6 * k[glideTime] * k[glideTime] * 2.0), fs / controlStep);
        double tail = 0.0;

        for (int i = 0; i < n; ++i, ++now)
        {
            for (int p = 0; p < numSmoothed; ++p)
                sm[p] += (p == 2 ? slow : glide) * (target[p] - sm[p]);
            double dry[2] {};
            for (int c = 0; c < nc; ++c)
                dry[c] = block.getSample (c, i);
            if (nc == 1)
                dry[1] = dry[0];

            const double loud = juce::jmax (std::abs (dry[0]), std::abs (dry[1]));
            env += (loud > env ? envUpA : envDownA) * (loud - env);
            lfo += lfoInc;
            if (lfo >= 1.0)
            {
                lfo -= std::floor (lfo);
                held = rng.bipolar();
            }
            if (seq && anyStep && (stepClock += stepInc) >= 1.0)
            {
                stepClock -= std::floor (stepClock);
                do
                    step = (step + 1) & 7;
                while (! stepOn (k[(size_t) (step1 + step)]));
            }

            if (--counter <= 0)
            {
                counter = controlStep;
                // MOD: LFOs swing both ways round the knob; envelopes push one way from it
                double mod = 0.0;
                switch (shape)
                {
                    case triangle: mod = 1.0 - 4.0 * std::abs (lfo - 0.5); break;
                    case square: mod = lfo < 0.5 ? 1.0 : -1.0; break;
                    case ramp: mod = 2.0 * lfo - 1.0; break;
                    case saw: mod = 1.0 - 2.0 * lfo; break;
                    case random: mod = held; break;
                    default: mod = juce::jmin (1.0, sense * env) * (shape == envUp ? 1.0 : -1.0);
                }
                if (shape < envUp)
                    mod *= depth;
                lamp[0] = (float) (0.5 + 0.5 * mod);

                double position = k[size];
                if (seq && anyStep && step >= 0)
                    position = stepPosition (k[(size_t) (step1 + step)]);
                if (target3 == toPitch)
                    position -= 0.5 * mod; // up = higher
                const double wanted = glow::coreSemitones (position, quant, whichScale);
                pitch += pitchGlide * (wanted - pitch);
                inc = glow::Core::rate * std::pow (2.0, pitch / 12.0) / fs;

                const double cut = clamp01 (sm[10] - (target3 == toFilter ? 0.5 * mod : 0.0));
                const double cutoff = cutHz (cut);
                glow::CoreSettings c;
                c.texture = juce::jlimit (0, 2, juce::roundToInt (k[texture] * 2.0f));
                c.seconds = decaySeconds (k[length]);
                c.hold = holding;
                // filters inside the core are set for its middle rate, so they move with its pitch
                c.damp = sm[7] > 0.5 ? 0.93 : juce::jmin (0.96, 1.0 - std::exp (-twoPi * juce::jmin (cutoff, 20000.0) / glow::Core::rate));
                c.lowCut = sm[11] < 0.004 ? 0.0004 : 1.0 - std::exp (-twoPi * 0.6 * bassHz (sm[11]) / glow::Core::rate);
                c.shimmer = sm[9];
                c.shimmerRatio = std::pow (2.0, glow::intervalSemitones (glow::intervalIndex (k[interval])) / 12.0);
                c.regen = k[shimmerType] >= 0.5f;
                c.wobble = target3 == toVerb ? mod : 0.0;
                core.set (c);

                const double edge = juce::jmin (0.45 * fs, 0.42 * inc * fs);
                for (auto* f : { &aa1, &image1 })
                    f->lowPass (edge, 0.5412, fs);
                for (auto* f : { &aa2, &image2 })
                    f->lowPass (edge, 1.3066, fs);
                cutOut.highPass (bassHz (sm[11]), 0.7071, fs);
                ladderG = std::tan (pi * juce::jmin (cutoff, 0.45 * fs) / fs);
                glimmerIn.highPass (sm[8] > 0.5 ? 1400.0 : 90.0, 0.7071, fs);
                glimmerOut.highPass (sm[8] > 0.5 ? 3200.0 : 40.0, 0.7071, fs);
            }

            // ---- into the core: pre-delay, drive, band-limiting to the core's rate
            double in[2];
            for (int c = 0; c < 2; ++c)
            {
                pre[c].write (now, dry[c]);
                double v = pre[c].linear ((double) now - sm[2]) * sm[3];
                v += sm[4] * (distort (v, sm[5]) - v);
                in[c] = aa2.process (c, aa1.process (c, v));
                for (int h = 0; h < 3; ++h)
                    history[c][h] = history[c][h + 1];
                history[c][3] = in[c];
            }
            phase += inc;
            while (phase >= 1.0)
            {
                phase -= 1.0;
                const double t = 1.0 - juce::jmin (1.0, phase / inc);
                double out[2];
                core.tick (hermite (history[0], t), hermite (history[1], t), out[0], out[1]);
                for (int c = 0; c < 2; ++c)
                {
                    for (int h = 0; h < 3; ++h)
                        ticks[c][h] = ticks[c][h + 1];
                    ticks[c][3] = out[c];
                }
            }

            double wet[2];
            for (int c = 0; c < 2; ++c)
                wet[c] = image2.process (c, image1.process (c, hermite (ticks[c], phase)));

            // ---- glimmer: new harmonics from the tail, stronger the harder you play
            if (sm[6] > 1.0e-4)
            {
                const double level = juce::jmax (std::abs (wet[0]), std::abs (wet[1]));
                glimmerEnv += (level > glimmerEnv ? envUpA : envDownA) * (level - glimmerEnv);
                const double push = sm[6] * juce::jmin (1.0, 0.45 + 5.0 * env), norm = 1.0 / (glimmerEnv + 0.004);
                for (int c = 0; c < 2; ++c)
                {
                    const double band = glimmerIn.process (c, wet[c]) * norm;
                    double made;
                    if (sm[8] > 0.5)
                        made = std::abs (std::tanh (2.5 * band)) + 0.5 * std::tanh (4.0 * band);
                    else
                    {
                        lowGlow[c] += lpCoeff (520.0, fs) * (band - lowGlow[c]);
                        made = 1.3 * std::tanh (5.0 * lowGlow[c]) + 0.6 * std::abs (lowGlow[c]);
                        lowGlow2[c] += lpCoeff (1300.0, fs) * (made - lowGlow2[c]);
                        made = lowGlow2[c];
                    }
                    wet[c] += push * glimmerOut.process (c, made) * glimmerEnv * (sm[8] > 0.5 ? 1.1 : 0.45);
                }
            }

            for (int c = 0; c < 2; ++c)
            {
                double v = cutOut.process (c, wet[c]);
                // 4-pole low-pass: two state-variable stages, the second one resonant
                const double low = sm[7] > 1.0e-4 ? fourPole (c, v) : v;
                v += sm[7] * (low - v);
                v += (1.0 - sm[4]) * (distort (v, sm[5]) - v);
                wet[c] = sm[0] * v;
                tail = juce::jmax (tail, std::abs (wet[c]));
            }
            if (nc == 2)
            {
                block.setSample (0, i, (float) (sm[1] * dry[0] + wet[0]));
                block.setSample (1, i, (float) (sm[1] * dry[1] + wet[1]));
            }
            else
                block.setSample (0, i, (float) (sm[1] * dry[0] + 0.5 * (wet[0] + wet[1])));
        }
        lamp[1] = juce::jmax ((float) juce::jmin (1.0, 4.0 * tail), lamp[1].load() * 0.9f);
        stepLamp = seq && anyStep ? step : -1;
    }

    /** For tests: the core's pitch now, in semitones. */
    double currentPitch() const noexcept { return pitch; }

private:
    static constexpr int numSmoothed = 13, controlStep = 16;

    static double hermite (const double* p, double t) noexcept
    {
        return ((((0.5 * (p[3] - p[0]) + 1.5 * (p[1] - p[2])) * t + (p[0] - 2.5 * p[1] + 2.0 * p[2] - 0.5 * p[3])) * t) + 0.5 * (p[2] - p[0])) * t + p[1];
    }
    /** Soft clipping with up to 36 dB of gain, most of it given back. */
    static double distort (double x, double amount) noexcept
    {
        if (amount < 1.0e-4)
            return x;
        const double g = reel::dbToGain (36.0 * amount), in = juce::jmin (1.0, 12.0 * amount);
        return x + in * (0.9 * std::tanh (g * x) / std::pow (g, 0.62) - x);
    }
    double fourPole (int c, double x) noexcept
    {
        for (int s = 0; s < 2; ++s)
        {
            const double r = s == 0 ? 0.9 : juce::jmap (std::sqrt (sm[12]), 0.6, 0.045); // damping
            auto* z = ladder[c] + 2 * s;
            const double g = ladderG, h = (x - (2.0 * r + g) * z[0] - z[1]) / (1.0 + 2.0 * r * g + g * g);
            const double b = g * h + z[0], l = g * b + z[1];
            z[0] = softLimit2 (g * h + b);
            z[1] = g * b + l;
            x = l;
        }
        return x;
    }
    static double softLimit2 (double x) noexcept { return 2.0 * reel::softLimit (0.5 * x); }

    double fs = 48000.0, tempo = 120.0;
    int chans = 2;
    glow::Core core;
    reel::Buffer pre[2];
    reel::Biquad aa1, aa2, image1, image2, cutOut, glimmerIn, glimmerOut;
    reel::Rng rng;
    double sm[numSmoothed] {}, history[2][4] {}, ticks[2][4] {}, ladder[2][4] {}, lowGlow[2] {}, lowGlow2[2] {};
    double phase = 0.0, inc = 0.66, pitch = 0.0, lfo = 0.0, held = 0.0, env = 0.0, glimmerEnv = 0.0, stepClock = 0.0, ladderG = 0.5;
    int counter = 0, step = 0;
    juce::int64 now = 0;
    bool started = false, seqWas = false;
    std::atomic<float> lamp[2] {};
    std::atomic<int> stepLamp { -1 };
};
} // namespace pe
