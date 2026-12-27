#pragma once

// Line 6 FM4 Filter Modeler: eleven filters and five monophonic synths. Sources in Line6Fours.h.
//
// From its manual: the models and every knob's job, including: Tron's SPEED picks the high or low range;
// Seeker has 2-9 steps and patterns on FREQ; Voice Box goes between two of a e i o u, four automatic ways or by
// pedal; V-Tron speaks once per note, up or up and back; Throbber's four waves; Spin Cycle is two wahs in
// opposition, left and right, whose speed can follow your playing; Comet Trails is seven filters; Octisynth is a
// ring modulator, an oscillator that follows your volume, and a vibrato; Synth-O-Matic's eight waves; Attack Synth's square / PWM / ramp; synth pitch covers two octaves.
// Guesses: every range in Hz and seconds, the vowels' formants (textbook values), Seeker's patterns, which eight
// waves Synth-O-Matic holds and the four automatic modes of Voice Box.
// In Voice Box's Pedal mode SPEED is the pedal: automate it. Added: Sync.

#include "Line6Fours.h"

namespace pe
{
namespace fm4
{
using namespace l6;
enum Model { tronDown, tronUp, seeker, obiWah, voiceBox, vTron, throbber, spinCycle, cometTrails, slowFilter, octisynth, synthOMatic, attackSynth, synthString, growler, qFilter };
inline const char* const names[numModels] = { "Tron Down", "Tron Up", "Seeker", "Obi-Wah", "Voice Box", "V-Tron", "Throbber", "Spin Cycle",
                                              "Comet Trails", "Slow Filter", "Octisynth", "Synth-O-Matic", "Attack Synth", "Synth String", "Growler", "Q Filter" };
inline const char* const sources[numModels] = { "Mu-Tron III, down", "Mu-Tron III, up", "Z.Vex Seek Wah", "Oberheim VCF sample & hold", "vocoders and talk boxes", "Voice Box meets Mu-Tron III", "Electrix Filter Factory", "Craig Anderton's wah / anti-wah",
                                                "seven filters chasing", "Line 6 original", "a very large octopus", "vintage analog synths", "Korg X911", "Roland GR-700", "GR-700 meets Mu-Tron III", "a parked wah" };

inline double cutoff (double v) noexcept { return expMap (v, 110.0, 5000.0); }
inline double resonance (double v) noexcept { return expMap (v, 0.8, 14.0); }
inline double moveHz (double v) noexcept { return expMap (v, 0.08, 12.0); }
inline double stepHz (double v) noexcept { return expMap (v, 0.6, 20.0); }
inline double sweepSeconds (double v) noexcept { return expMap (v, 2.5, 0.05); }
inline double attackSeconds (double v) noexcept { return expMap (v, 0.004, 1.5); }
inline int seekSteps (double v) noexcept { return 2 + step (v, 8); }
inline int synthSemis (double v) noexcept { return juce::roundToInt (24.0 * clamp01 (v)) - 12; }
constexpr int numPatterns = 16, numWaves = 8;
inline const char* const vowels[5] = { "A", "E", "I", "O", "U" };
inline const char* const modes[3] = { "LOW PASS", "BAND PASS", "HIGH PASS" };
inline const char* const waves[numWaves] = { "saw", "square", "pulse", "triangle", "two saws", "sub square", "fifth", "sync" };

/** Where Seeker's nine steps park the wah (0..1 of its range). */
inline double seekPattern (int pattern, int at) noexcept
{
    static constexpr double p[numPatterns][9] = {
        { 0, .125, .25, .375, .5, .625, .75, .875, 1 }, { 1, .875, .75, .625, .5, .375, .25, .125, 0 }, { 0, .33, .66, 1, .66, .33, 0, .33, .66 }, { 0, 1, 0, 1, 0, 1, 0, 1, 0 },
        { .2, .8, .3, .9, .4, 1, .5, .7, .1 }, { 0, .5, 1, 0, .5, 1, 0, .5, 1 }, { 0, 0, 1, 0, 0, 1, 0, 1, 1 }, { 1, .3, .6, .1, .8, .4, .9, .2, .5 },
        { .5, .5, .9, .5, .2, .5, .9, .2, .7 }, { 0, .7, .2, .9, .1, .6, .3, 1, .4 }, { 1, .1, .1, .7, .1, .1, .5, .1, .3 }, { .1, .1, .1, 1, .1, .1, .1, .8, .6 },
        { .4, .6, .3, .7, .2, .8, .1, .9, 0 }, { .9, .8, .2, .3, .7, .6, .1, .4, 1 }, { 0, .25, .1, .5, .2, .75, .35, 1, .6 }, { .3, .3, .8, .8, .1, .1, 1, 1, .5 } };
    return p[pattern][at];
}

inline std::array<Reading, 5> readings (int m, const double* v, bool synced)
{
    Reading f, q { "Q", juce::String (resonance (v[1]), 1) }, s, d;
    const auto filterMode = Reading { "MODE", modes[step (v[3], 3)] };
    const auto pitch = Reading { "PITCH", signedText (synthSemis (v[3])) + " st" };
    f = { "FREQ", hzText (cutoff (v[0])) };
    switch (m)
    {
        case tronDown: case tronUp: f = { "SWEEP", juce::String (5.0 * v[0], 1) + " oct" }; s = { "RANGE", v[2] < 0.5 ? "LOW" : "HIGH" }; d = filterMode; break;
        case seeker: f = { "PATTERN", juce::String (1 + step (v[0], numPatterns)) }; s = { "STEP RATE", speedText (stepHz (v[2]), v[2], synced) }; d = { "STEPS", juce::String (seekSteps (v[3])) }; break;
        case obiWah: s = { "STEP RATE", speedText (stepHz (v[2]), v[2], synced) }; d = filterMode; break;
        case voiceBox: case vTron:
            f = { "START VOWEL", vowels[step (v[0], 5)] };
            q = { "END VOWEL", vowels[step (v[1], 5)] };
            if (m == vTron) { s = { "SPEED", dl4::timeText (sweepSeconds (v[2])) }; d = { "MODE", v[3] < 0.5 ? "UP" : "UP & BACK" }; }
            else
            {
                const int mode = step (v[3], 5);
                s = mode == 4 ? Reading { "PEDAL", pct (v[2]) } : Reading { "SPEED", speedText (moveHz (v[2]), v[2], synced) };
                d = { "MODE", mode == 4 ? juce::String ("PEDAL") : "AUTO " + juce::String (mode + 1) };
            }
            break;
        case throbber: { static const char* const shapes[4] = { "RAMP UP", "RAMP DOWN", "TRIANGLE", "SQUARE" }; s = { "SPEED", speedText (moveHz (v[2]), v[2], synced) }; d = { "WAVE", shapes[step (v[3], 4)] }; break; }
        case spinCycle: s = { "SPEED", speedText (moveHz (v[2]), v[2], synced) }; d = { "VOL SENS", pct (v[3]) }; break;
        case cometTrails: s = { "SPEED", speedText (moveHz (v[2]), v[2], synced) }; d = { "GAIN", "+" + juce::String (juce::roundToInt (24.0 * v[3])) + " dB" }; break;
        case slowFilter: s = { "SPEED", dl4::timeText (sweepSeconds (v[2])) }; d = { "MODE", v[3] < 0.5 ? "UP" : "DOWN" }; break;
        case octisynth: s = { "VIB SPEED", hzText (moveHz (v[2])) }; d = { "VIB DEPTH", pct (v[3]) }; break;
        case synthOMatic: s = { "WAVE", waves[step (v[2], numWaves)] }; d = pitch; break;
        case attackSynth: { static const char* const w[3] = { "SQUARE", "PWM", "RAMP" }; q = { "WAVE", w[step (v[1], 3)] }; s = { "ATTACK", dl4::timeText (attackSeconds (v[2])) }; d = pitch; break; }
        case synthString: q = { "ATTACK", dl4::timeText (attackSeconds (v[1])) }; s = { "MOD SPEED", hzText (moveHz (v[2])) }; d = pitch; break;
        case growler: s = { "MOD SPEED", hzText (moveHz (v[2])) }; d = pitch; break;
        default: s = { "GAIN", "+" + juce::String (juce::roundToInt (24.0 * v[2])) + " dB" }; d = filterMode; break;
    }
    return { f, q, s, d, Reading { "MIX", pct (v[4]) } };
}

/** A band-limited step for the synth waves. */
inline double blep (double p, double inc) noexcept
{
    if (p < inc) { const double t = p / inc; return t + t - t * t - 1.0; }
    if (p > 1.0 - inc) { const double t = (p - 1.0) / inc; return t * t + t + t + 1.0; }
    return 0.0;
}
inline double saw (double p, double inc) noexcept { return 2.0 * p - 1.0 - blep (p, inc); }
inline double pulse (double p, double inc, double width) noexcept
{
    return (p < width ? 1.0 : -1.0) + blep (p, inc) - blep (wrap (p + 1.0 - width), inc) - (2.0 * width - 1.0);
}
} // namespace fm4

class Line6FM4 final : public l6::KnobbedFx
{
public:
    static PedalInfo makeInfo()
    {
        std::vector<KnobSpec> k { l6::modelDial (fm4::names, fm4::tronUp), reel::percent ("Freq", 0.55f), reel::percent ("Q", 0.45f), reel::percent ("Speed", 0.45f),
                                  reel::percent ("Mode", 0.5f), reel::percent ("Mix", 1.0f), ff::twoWay ("Sync", 0.0f, "Free", "Tempo") };
        return withHelp ({ "line6fm4", "FM4", "Line 6", juce::Colour (0xff6a43a8), juce::Colour (0xffffffff), std::move (k) }, {
            "which filter or synth you hear. The synths follow one note at a time and track best on the neck pickup.",
            "usually where the filter sits. The panel shows what it does on this model.",
            "usually how narrow and vocal the filter is. The panel shows what it does on this model.",
            "usually how fast it moves. The panel shows what it does on this model.",
            "picks the kind of filter, the synth's pitch and so on; the panel shows what it does now.",
            "from only your playing to only the effect.",
            "Tempo makes Speed pick note lengths and follow Logic, on the models that move by themselves.",
        });
    }

private:
    void prepareFx() override
    {
        tracker.prepare (fs);
        smooth = reel::onePole (0.004, fs);
        quick = reel::onePole (0.0015, fs);
        envDown = reel::onePole (0.28, fs);
        octLow = reel::lpCoeff (30.0, fs);
    }
    void resetFx() override
    {
        for (auto& c : filter) for (auto& f : c) f.reset();
        for (auto& f : formant) f = {};
        for (int c = 0; c < 2; ++c) dcIn[c] = dcOut[c] = 0.0;
        tracker.reset();
        lfo = 0.0;
        stepAt = 0;
        target = held = 0.5;
        env = 0.0;
        sweepPos = 1.0;
        talk = 0.0;
        phase = phase2 = phase3 = vib = 0.0;
        freq = freqTo = 0.0;
        amp = 0.0;
        w = 0;
        rng.seed (11);
    }

    double rateHz (double free) const noexcept { return synced ? l6::syncedHz (knob[2], tempo) : free; }

    void update() override
    {
        using namespace fm4;
        q = resonance (knob[1]);
        const int m = current;
        if (m == synthOMatic || m == attackSynth || m == synthString || m == growler)
        {
            if (const double p = tracker.period(); p > 1.0)
            {
                double f = fs / p * std::exp2 (synthSemis (knob[3]) / 12.0);
                while (f > 5000.0) f *= 0.5;
                freqTo = f;
                if (freq <= 0.0) freq = f;
            }
        }
        // loudness is worked out once per chunk
        loud = follower.loudness();
    }

    double pick (const l6::Svf& f, double x, int mode) const noexcept
    {
        // (low + band + high = the input)
        return mode == 0 ? f.low : mode == 1 ? f.band : x - f.low - f.band;
    }
    /** One filter per side at the same place. */
    void both (const double* x, double* wet, double hz, double res, int mode, double level) noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            auto& f = filter[c][0];
            if ((w & 3) == 0) f.set (juce::jlimit (30.0, 14000.0, hz), res, fs);
            f.process (x[c]);
            wet[c] = level * pick (f, x[c], mode);
        }
    }
    /** Louder at the output for a narrow band-pass, quieter for a peaky low / high-pass. */
    static double makeUp (int mode, double res) noexcept { return mode == 1 ? 1.7 + 0.45 * res : 1.15 / std::pow (juce::jmax (0.8, res), 0.3); }

    /** The mouth: three formants between two vowels. */
    void speak (const double* dry, double* wet, double position) noexcept
    {
        static constexpr double f[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
        static constexpr double g[5][3] = { { 1.0, 0.7, 0.32 }, { 1.0, 0.6, 0.4 }, { 1.0, 0.5, 0.42 }, { 1.0, 0.6, 0.18 }, { 1.0, 0.4, 0.15 } };
        const int a = l6::step (knob[0], 5), b = l6::step (knob[1], 5);
        talk += smooth * (position - talk);
        for (int i = 0; i < 3; ++i)
        {
            auto& s = formant[i];
            s.hz += smooth * (std::log (f[a][i]) + talk * std::log (f[b][i] / f[a][i]) - s.hz) * (s.on ? 1.0 : 1.0 / smooth);
            s.gain += smooth * (g[a][i] + talk * (g[b][i] - g[a][i]) - s.gain) * (s.on ? 1.0 : 1.0 / smooth);
            s.on = true;
            for (int c = 0; c < 2; ++c)
            {
                auto& flt = filter[c][i];
                if ((w & 7) == 0) flt.set (std::exp (s.hz), i == 0 ? 5.0 : 9.0, fs);
                flt.process (dry[c]);
                wet[c] += 2.6 * s.gain * (i == 0 ? 1.0 : 1.9) * flt.band;
            }
        }
    }

    /** The oscillator's level follows your playing, evened out a little. */
    double synthLevel (double attack) noexcept
    {
        const double want = follower.env < 0.004 ? 0.0 : 0.62 * std::pow (follower.env, 0.75);
        amp += (want > amp ? attack : quick * 0.5) * (want - amp);
        return amp;
    }
    void turn (double detune = 0.0) noexcept
    {
        freq += smooth * (freqTo - freq);
        inc = juce::jlimit (0.0, 0.24, freq * (1.0 + detune) / fs);
        phase = l6::wrap (phase + inc);
    }

    void tick (const double* dry, double* wet) override
    {
        using namespace fm4;
        const double mono = 0.5 * (dry[0] + dry[1]);
        const int mode = step (knob[3], 3);
        switch (current)
        {
            case tronDown: case tronUp:
            {
                env += (follower.env > env ? quick * 0.35 : envDown) * (follower.env - env);
                const double e = std::pow (clamp01 (env / 0.45), 0.65), span = 5.0 * knob[0], low = knob[2] < 0.5 ? 130.0 : 340.0;
                both (dry, wet, low * std::exp2 (span * (current == tronUp ? e : 1.0 - e)), q, mode, makeUp (mode, q));
                break;
            }
            case seeker:
            {
                lfo += rateHz (stepHz (knob[2])) / fs;
                if (lfo >= 1.0) { lfo = l6::wrap (lfo); stepAt = (stepAt + 1) % seekSteps (knob[3]); }
                held += quick * (seekPattern (step (knob[0], numPatterns), stepAt) - held);
                both (dry, wet, 330.0 * std::exp2 (2.9 * held), 1.4 * q, 1, makeUp (1, 1.4 * q));
                break;
            }
            case obiWah:
                lfo += rateHz (stepHz (knob[2])) / fs;
                if (lfo >= 1.0) { lfo = l6::wrap (lfo); target = rng.bipolar(); }
                held += quick * (target - held);
                both (dry, wet, cutoff (knob[0]) * std::exp2 (1.7 * held), q, mode, makeUp (mode, q));
                break;
            case voiceBox:
            {
                const int way = step (knob[3], 5);
                lfo = l6::wrap (lfo + rateHz (moveHz (knob[2])) / fs);
                const double p = way == 0 ? 0.5 - 0.5 * std::cos (twoPi * lfo)                                  // there and back, evenly
                               : way == 1 ? (lfo < 0.2 ? lfo / 0.2 : 1.0 - (lfo - 0.2) / 0.8)                    // quick there, slow back
                               : way == 2 ? (lfo < 0.8 ? lfo / 0.8 : 1.0 - (lfo - 0.8) / 0.2)                    // slow there, quick back
                               : way == 3 ? clamp01 (3.0 * (lfo < 0.5 ? lfo : 1.0 - lfo) - 0.25)                 // resting on each vowel
                                          : knob[2];
                speak (dry, wet, p);
                break;
            }
            case vTron:
            {
                if (follower.onset) sweepPos = 0.0;
                sweepPos = juce::jmin (2.0, sweepPos + 1.0 / (sweepSeconds (knob[2]) * fs));
                const double p = knob[3] < 0.5 ? juce::jmin (1.0, sweepPos) : sweepPos < 1.0 ? sweepPos : 2.0 - sweepPos;
                speak (dry, wet, p);
                break;
            }
            case throbber:
            {
                lfo = l6::wrap (lfo + rateHz (moveHz (knob[2])) / fs);
                const int shape = step (knob[3], 4);
                const double s = shape == 0 ? lfo : shape == 1 ? 1.0 - lfo : shape == 2 ? 0.5 + 0.5 * triangle (lfo) : lfo < 0.5 ? 1.0 : 0.0;
                held += quick * (s - held);
                both (dry, wet, cutoff (knob[0]) * std::exp2 (3.0 * held - 2.0), q, 0, makeUp (0, q));
                break;
            }
            case spinCycle:
            {
                const double fast = std::exp2 (3.5 * knob[3] * (loud - 0.5));
                lfo = l6::wrap (lfo + fast * rateHz (moveHz (knob[2])) / fs);
                const double s = 1.6 * l6::sine (lfo);
                for (int c = 0; c < 2; ++c)
                {
                    auto& f = filter[c][0];
                    if ((w & 3) == 0) f.set (juce::jlimit (40.0, 14000.0, 0.6 * cutoff (knob[0]) * std::exp2 (c == 0 ? s : -s)), 1.2 * q, fs);
                    f.process (dry[c]);
                    wet[c] = makeUp (1, 1.2 * q) * f.band;
                }
                break;
            }
            case cometTrails:
            {
                // seven filters on one loop, evenly spaced, up one side and down the other
                lfo = l6::wrap (lfo + 0.5 * rateHz (moveHz (knob[2])) / fs);
                const double centre = 0.55 * cutoff (knob[0]);
                for (int i = 0; i < 7; ++i)
                {
                    const double p = lfo + i / 7.0;
                    if ((w & 7) == 0)
                    {
                        const double hz = juce::jlimit (60.0, 12000.0, centre * std::exp2 (2.2 * l6::sine (p)));
                        cometPan[i] = 0.5 + 0.5 * std::cos (twoPi * p);
                        for (auto& c : filter) c[i].set (hz, 1.5 * q, fs);
                    }
                    for (int c = 0; c < 2; ++c)
                    {
                        filter[c][i].process (dry[c]);
                        wet[c] += 1.4 * std::sqrt (c == 0 ? cometPan[i] : 1.0 - cometPan[i]) * filter[c][i].band;
                    }
                }
                const double g = std::pow (10.0, 1.2 * knob[3]), make = std::pow (g, -0.55) * (0.75 + 0.09 * q);
                for (int c = 0; c < 2; ++c) wet[c] = make * 1.2 * std::tanh (g * wet[c] / 1.2);
                break;
            }
            case slowFilter:
            {
                if (follower.onset) sweepPos = 0.0;
                sweepPos = juce::jmin (1.0, sweepPos + 1.0 / (sweepSeconds (knob[2]) * fs));
                held += smooth * ((knob[3] < 0.5 ? sweepPos : 1.0 - sweepPos) - held);
                const double low = 0.5 * cutoff (knob[0]);
                both (dry, wet, low * std::pow (12000.0 / low, held), q, 0, makeUp (0, q));
                break;
            }
            case octisynth:
            {
                // softer = a bigger octopus
                env += (follower.env > env ? quick * 0.3 : envDown * 0.6) * (follower.env - env);
                vib = l6::wrap (vib + moveHz (knob[2]) / fs);
                const double e = clamp01 (std::sqrt (env / 0.6)), hz = 55.0 * std::exp2 (4.2 * e + 1.2 * knob[3] * l6::sine (vib));
                phase = l6::wrap (phase + hz / fs);
                // FREQ folds the oscillator's second harmonic in
                const double osc = l6::sine (phase) + 1.1 * knob[0] * l6::sine (2.0 * phase + 0.1);
                const double lv = synthLevel (quick);
                double x[2];
                for (int c = 0; c < 2; ++c) x[c] = 1.5 * dry[c] * osc + 0.55 * lv * osc;
                both (x, wet, 2.2 * hz, 0.5 + 0.8 * q, 1, 0.8 * makeUp (1, 0.5 + 0.8 * q));
                break;
            }
            case synthOMatic:
            {
                tracker.push (mono);
                turn();
                phase2 = l6::wrap (phase2 + 1.007 * inc);
                phase3 = l6::wrap (phase3 + 0.5 * inc);
                double y;
                switch (step (knob[2], numWaves))
                {
                    case 0: y = saw (phase, inc); break;
                    case 1: y = 0.8 * pulse (phase, inc, 0.5); break;
                    case 2: y = pulse (phase, inc, 0.2); break;
                    case 3: y = 1.5 * triangle (phase); break;
                    case 4: y = 0.6 * (saw (phase, inc) + saw (phase2, 1.007 * inc)); break;
                    case 5: y = 0.55 * (pulse (phase, inc, 0.5) + pulse (phase3, 0.5 * inc, 0.5)); break;
                    case 6: { phase4 = l6::wrap (phase4 + 1.5 * inc); y = 0.6 * (saw (phase, inc) + saw (phase4, 1.5 * inc)); break; }
                    default: y = 1.4 * std::sin (twoPi * 2.7 * phase) * (1.0 - phase); break; // a slave oscillator reset by the note
                }
                const double x[2] = { synthLevel (quick) * y, amp * y };
                both (x, wet, cutoff (knob[0]), q, 0, 1.3 * makeUp (0, q));
                break;
            }
            case attackSynth:
            {
                tracker.push (mono);
                turn();
                vib = l6::wrap (vib + 0.9 / fs);
                const int shape = step (knob[1], 3);
                const double y = shape == 0 ? 0.8 * pulse (phase, inc, 0.5) : shape == 1 ? 0.9 * pulse (phase, inc, 0.5 + 0.38 * l6::sine (vib)) : saw (phase, inc);
                if (follower.onset) sweepPos = 0.0;
                sweepPos = juce::jmin (1.0, sweepPos + 1.0 / (attackSeconds (knob[2]) * fs));
                held += smooth * (sweepPos - held);
                const double x[2] = { synthLevel (quick) * y, amp * y }, top = 1.6 * cutoff (knob[0]);
                both (x, wet, 90.0 * std::pow (top / 90.0, held), 2.6, 0, 1.1);
                break;
            }
            case synthString:
            {
                tracker.push (mono);
                vib = l6::wrap (vib + moveHz (knob[2]) / fs);
                turn (0.0035 * l6::sine (vib));
                phase2 = l6::wrap (phase2 + 1.006 * inc);
                if (follower.onset) sweepPos = 0.0;
                sweepPos = juce::jmin (1.0, sweepPos + 1.0 / (attackSeconds (knob[1]) * fs));
                held += quick * (sweepPos - held);
                const double lv = synthLevel (quick) * held;
                const double x[2] = { 0.75 * lv * (pulse (phase, inc, 0.5 + 0.35 * l6::sine (vib)) + 0.7 * saw (phase2, 1.006 * inc)),
                                      0.75 * lv * (pulse (phase, inc, 0.5 - 0.35 * l6::sine (vib)) + 0.7 * saw (phase2, 1.006 * inc)) };
                both (x, wet, 1.6 * cutoff (knob[0]), 0.75, 0, 1.0);
                break;
            }
            case growler:
            {
                tracker.push (mono);
                vib = l6::wrap (vib + moveHz (knob[2]) / fs);
                turn (0.002 * l6::sine (vib));
                env += (follower.env > env ? quick * 0.35 : envDown) * (follower.env - env);
                const double y = 0.9 * pulse (phase, inc, 0.5 + 0.38 * l6::sine (vib)), x[2] = { synthLevel (quick) * y, amp * y };
                both (x, wet, 0.4 * cutoff (knob[0]) * std::exp2 (3.4 * std::pow (clamp01 (env / 0.45), 0.65)), 1.2 * q, 0, 1.4 * makeUp (0, 1.2 * q));
                break;
            }
            default:
            {
                const double g = std::pow (10.0, 1.2 * knob[2]);
                both (dry, wet, cutoff (knob[0]), q, mode, 0.7 * g * makeUp (mode, q));
                break;
            }
        }
        for (int c = 0; c < 2; ++c) // no DC from the oscillators
        {
            dcOut[c] += octLow * 0.5 * (wet[c] - dcOut[c]);
            if (current >= octisynth && current <= growler) wet[c] -= dcOut[c];
            wet[c] = dl4::softLimit (wet[c]);
        }
        ++w;
    }

    struct Formant { double hz = 0.0, gain = 0.0; bool on = false; };
    l6::Svf filter[2][7];
    Formant formant[3];
    whammy::PitchTracker tracker;
    reel::Rng rng;
    double q = 1.0, loud = 0.5, lfo = 0.0, target = 0.5, held = 0.5, env = 0.0, sweepPos = 1.0, talk = 0.0, cometPan[7] {};
    double phase = 0.0, phase2 = 0.0, phase3 = 0.0, phase4 = 0.0, vib = 0.0, freq = 0.0, freqTo = 0.0, inc = 0.0, amp = 0.0;
    double smooth = 0.01, quick = 0.01, envDown = 0.001, octLow = 0.001, dcIn[2] {}, dcOut[2] {};
    juce::int64 w = 0;
    int stepAt = 0;
};
} // namespace pe
