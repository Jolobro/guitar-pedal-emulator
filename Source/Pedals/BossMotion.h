#pragma once

// Boss TR-2 Tremolo, PN-2 Tremolo/Pan, BF-3 Flanger, SL-2 Slicer, TW-1 T Wah, AW-3 Dynamic Wah, AC-3 Acoustic Simulator.
//
// None of these has a schematic or algorithm I could get at, so they are behavioural models:
//   TR-2  controls from the owner's manual; volume only, no tone change. RATE 0.5 to 10 Hz (retailer's figure).
//         WAVE pushes the triangle into a clipper, as its op-amp does, up to a square.
//   PN-2  RATE 130 ms to 14 s per turn and the four modes from Roland's support page and the PX-1 manual.
//   BF-3  owner's manual: four modes, MANUAL does nothing with DEPTH fully up, MOMENTARY starts in the low
//         end and only sounds while the pedal is held. Delay range (0.3 to 13 ms), rates and resonance guessed.
//   SL-2  owner's manual: 8 types of 11 patterns, BALANCE, ATTACK, DUTY, tempo 40 to 300, output modes. Boss
//         prints no list of the 88 patterns, so these 88 are written for this plugin in the same categories.
//   TW-1  PX-1 manual: SENS, PEAK, DRIVE up or down. A state-variable filter, 250 Hz to 2.6 kHz (guessed).
//   AW-3  owner's manual: five modes, SENS and MANUAL become VOWEL 1 and 2 in HUMANIZER, tempo 200 ms to 4 s.
//         Vowels are three textbook formants each.
//   AC-3  owner's manual: four guitars, TOP, BODY, reverb. The equaliser curves are guesses by ear-lore.

#include "BossParts.h"

namespace pe
{
namespace boss
{
/** A resonant state-variable filter whose corner may move every sample. */
struct Svf
{
    double s1 = 0.0, s2 = 0.0, lp = 0.0, bp = 0.0, hp = 0.0;
    void reset() noexcept { s1 = s2 = lp = bp = hp = 0.0; }
    void tick (double x, double hz, double q, double fs) noexcept
    {
        const auto g = std::tan (pi * std::min (hz, 0.42 * fs) / fs), r = 1.0 / q;
        hp = (x - (r + g) * s1 - s2) / (1.0 + g * (r + g));
        bp = g * hp + s1;
        s1 = g * hp + bp;
        lp = g * bp + s2;
        s2 = g * bp + lp;
    }
};

//==============================================================================
class TremoloVoice
{
public:
    enum Knob { rate, wave, depth, syncSwitch };
    static constexpr int copies = 2;
    static Wiring wiring (const KnobValues&) { return Wiring::perSide; }
    static double hzFor (double v) noexcept { return expRange (v, 0.5, 10.0); }
    void prepare (double sampleRate) { fs = sampleRate; smooth = glideFor (0.0012, fs); reset(); }
    void reset() { phase = 0.0; g = 1.0; }
    void set (const Knobs& k, double bpm) noexcept
    {
        hz = hzFor (k[rate]);
        if (k[syncSwitch] >= 0.5)
            hz = 1.0 / syncedSeconds (1.0 / hz, bpm, 2.0);
        drive = 1.0 + 40.0 * std::pow (k[wave], 2.5);
        amount = k[depth];
    }
    void tick (const double* in, double* out) noexcept
    {
        phase += hz / fs;
        phase -= std::floor (phase);
        const auto w = std::clamp (drive * triangle (phase), -1.0, 1.0);
        const auto target = 1.0 - amount * 0.5 * (1.0 + w);
        g += smooth * (target - g);
        now = w;
        // the real pedal is a little quieter than bypass; this makes up some of the average loss
        out[0] = out[1] = in[0] * g * (1.0 + 0.35 * amount);
    }
    double light (int) const noexcept { return 0.5 - 0.5 * now; }

private:
    double fs = 48000.0, phase = 0.0, hz = 4.0, drive = 1.0, amount = 0.5, g = 1.0, smooth = 0.02, now = 0.0;
};

class PanVoice
{
public:
    enum Knob { rate, depth, mode, syncSwitch };
    enum Mode { panTriangle, panSquare, tremTriangle, tremSquare };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues&) { return Wiring::stereo; } // (as a tremolo it moves both sides together)
    static double hzFor (double v) noexcept { return expRange (v, 1.0 / 14.0, 1.0 / 0.13); }
    void prepare (double sampleRate) { fs = sampleRate; smooth = glideFor (0.0015, fs); reset(); }
    void reset() { phase = 0.25; gl = gr = 1.0; }
    void set (const Knobs& k, double bpm) noexcept
    {
        hz = hzFor (k[rate]);
        if (k[syncSwitch] >= 0.5)
            hz = 1.0 / syncedSeconds (1.0 / hz, bpm, 16.0);
        amount = k[depth];
        which = rotaryIndex ((float) k[mode], 4);
    }
    void tick (const double* in, double* out) noexcept
    {
        phase += hz / fs;
        phase -= std::floor (phase);
        w = which == panSquare || which == tremSquare ? (phase < 0.5 ? 1.0 : -1.0) : triangle (phase);
        const auto fallR = amount * 0.5 * (1.0 + w), fallL = which < 2 ? amount * 0.5 * (1.0 - w) : fallR;
        // equal power: the sound keeps its loudness on its way across
        gl += smooth * ((which < 2 ? std::cos (0.5 * pi * fallL) * (1.0 + 0.2 * amount) : 1.0 - fallL) - gl);
        gr += smooth * ((which < 2 ? std::cos (0.5 * pi * fallR) * (1.0 + 0.2 * amount) : 1.0 - fallR) - gr);
        out[0] = in[0] * gl;
        out[1] = in[1] * gr;
    }
    double light (int) const noexcept { return 0.5 - 0.5 * w; }

private:
    double fs = 48000.0, phase = 0.0, hz = 1.0, amount = 0.5, gl = 1.0, gr = 1.0, smooth = 0.02, w = 0.0;
    int which = 0;
};

//==============================================================================
class FlangerVoice
{
public:
    enum Knob { manual, res, depth, rate, mode, syncSwitch, outputs, hold };
    enum Mode { ultra, standard, gatePan, momentary };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::stereo : Wiring::mono; }
    static double hzFor (double v) noexcept { return expRange (v, 0.05, 9.0); }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : lines) l.prepare (0.03, fs);
        for (auto& f : cut) f.setHz (110.0, fs);
        for (auto& f : top) f.setHz (9000.0, fs);
        smooth = glideFor (0.002, fs);
        reset();
    }
    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& f : cut) f.reset();
        for (auto& f : top) f.reset();
        fb[0] = fb[1] = 0.0;
        phase = 0.0;
        gate[0] = gate[1] = 1.0;
        wet = which == momentary && ! down ? 0.0 : 1.0;
    }
    void set (const Knobs& k, double bpm) noexcept
    {
        hz = hzFor (k[rate]);
        if (k[syncSwitch] >= 0.5)
            hz = 1.0 / syncedSeconds (1.0 / hz, bpm, 16.0);
        which = rotaryIndex ((float) k[mode], 4);
        const bool held = k[hold] >= 0.5;
        if (held && ! down && which == momentary)
            phase = 0.0; // "flanging starts in the low end": the longest delay
        down = held;
        amount = k[depth];
        // the sweep needs room: the more DEPTH, the less MANUAL can move its middle
        centre = 0.5 + (0.5 - k[manual]) * (1.0 - amount);
        feedback = (which == ultra ? 0.955 : 0.88) * std::pow (k[res], 0.7);
        spread = k[outputs] >= 0.5 ? 0.25 : 0.0;
    }
    void tick (const double* in, double* out) noexcept
    {
        phase += hz / fs;
        phase -= std::floor (phase);
        wet += smooth * ((which == momentary && ! down ? 0.0 : 1.0) - wet);
        const auto lo = which == ultra ? 0.30 : 0.55, hi = which == ultra ? 13.0 : 8.5; // ms
        for (int c = 0; c < 2; ++c)
        {
            auto p = phase + c * spread;
            p -= std::floor (p);
            const auto pos = std::clamp (centre - 0.5 * amount * triangle (p), 0.0, 1.0);
            const auto ms = lo * std::pow (hi / lo, pos);
            const auto x = in[c] - cut[(size_t) c].lowpass (in[c]) * 0.35;
            lines[(size_t) c].write (lostfound::softLimit (x + (which == ultra ? -feedback : feedback) * fb[c]));
            const auto z = lines[(size_t) c].read (ms * 0.001 * fs);
            fb[c] = top[(size_t) c].lowpass (z);
            // ULTRA mixes the delay upside down and louder: deeper, hollow notches
            const auto y = which == ultra ? 0.78 * (in[c] - 1.15 * z) : 0.72 * (in[c] + z);
            auto g = 1.0;
            if (which == gatePan)
            {
                const auto s = std::sin (twoPi * phase * 4.0);
                g = c == 0 || spread == 0.0 ? 0.5 + 0.5 * std::tanh (6.0 * s) : 0.5 - 0.5 * std::tanh (6.0 * s);
            }
            gate[c] += smooth * (g - gate[c]);
            out[c] = in[c] + wet * (gate[c] * y * (1.0 - 0.3 * feedback) - in[c]);
        }
    }
    double light (int) const noexcept { return wet * (0.55 + 0.45 * triangle (phase)); }

private:
    double fs = 48000.0, phase = 0.0, hz = 0.3, amount = 0.5, centre = 0.5, feedback = 0.5, spread = 0.0, smooth = 0.01, wet = 1.0;
    double fb[2] {}, gate[2] { 1.0, 1.0 };
    int which = standard;
    bool down = false;
    std::array<Line, 2> lines;
    std::array<ehx::OnePole, 2> cut, top;
};

//==============================================================================
class SlicerVoice
{
public:
    enum Knob { balance, attack, variation, type, tempo, duty, syncSwitch, outMode };
    enum Out { fixed, effectDirect, randomPan, pingPong, autoPan, cross3d, rotate3d };
    static constexpr int numTypes = 8, numVariations = 11;
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues&) { return Wiring::stereo; } // (Fixed slices each side where it is)
    static double bpmFor (double v) noexcept { return 40.0 + 260.0 * v; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& h : shift) h.prepare (fs, 0.045);
        for (auto& l : comb) l.prepare (0.02, fs);
        edge = glideFor (0.0009, fs);
        reset();
    }
    void reset()
    {
        for (auto& h : shift) h.reset();
        for (auto& l : comb) l.reset();
        for (auto& f : filters) f.reset();
        for (auto& f : split) f.reset();
        beat = 0.0;
        env[0] = env[1] = 0.0;
        step = -1;
        random.seed (7);
        place = 0.0;
        side = 1.0;
        crushed[0] = crushed[1] = 0.0;
        crushCount = 0;
    }
    void set (const Knobs& k, double hostBpm) noexcept
    {
        mix = k[balance];
        hit = k[attack];
        var = rotaryIndex ((float) k[variation], numVariations);
        kind = rotaryIndex ((float) k[type], numTypes);
        beatsPerSample = (k[syncSwitch] >= 0.5 ? hostBpm : bpmFor (k[tempo])) / 60.0 / fs;
        length = 0.06 + 0.94 * k[duty];
        outs = rotaryIndex ((float) k[outMode], 7);
    }

    /** Sixteen sixteenth-notes, first step in the top bit. */
    static int pattern (int typeIndex, int variationIndex, bool second) noexcept
    {
        static constexpr int one[11] = { 0xffff, 0xaaaa, 0x8888, 0xeeee, 0xbbbb, 0xaeae, 0xb6b6, 0x9292, 0xeaea, 0xfafa, 0xa8a8 };
        static constexpr int two[11] = { 0x9249, 0x924a, 0xb6db, 0xaaab, 0xa2ab, 0xd6d6, 0xab6a, 0x8aba, 0xe4e4, 0xcdcd, 0x9f5a };
        static constexpr int three[11] = { 0x8080, 0x8888, 0xa0a0, 0x8a8a, 0x8282, 0x9090, 0xaaaa, 0x8c8c, 0xc0c0, 0x8092, 0xa8a0 };
        static constexpr int answer[11] = { 0x0808, 0x2222, 0x0a0a, 0x2020, 0x2828, 0x0606, 0x5555, 0x2121, 0x0c0c, 0x2424, 0x0505 };
        static constexpr int four[11] = { 0xb6b6, 0xd6d6, 0x924a, 0xabab, 0xe8e8, 0xb5b5, 0x9a9a, 0xfcfc, 0xdada, 0xa5a5, 0xeb5a };
        static constexpr int under[11] = { 0x4949, 0x2929, 0x6db5, 0x5454, 0x1717, 0x4a4a, 0x6565, 0x0303, 0x2525, 0x5a5a, 0x14a5 };
        const auto v = (size_t) variationIndex;
        switch (typeIndex)
        {
            case 0: return one[v];
            case 1: return two[v];
            case 2: return second ? answer[v] : three[v];
            case 3: return second ? under[v] : four[v];
            case 5: return v < 6 ? one[v] : two[v];
            case 6: return v < 4 ? one[v] : v < 8 ? 0xffff : two[v];
            case 7: return v < 6 ? one[v] : two[v];
            default: return 0xffff;
        }
    }
    void tick (const double* in, double* out) noexcept
    {
        beat += beatsPerSample;
        if (beat >= 4.0)
            beat -= 4.0;
        const auto position = beat * 4.0; // sixteenths
        const int now = std::min (15, (int) position);
        if (now != step)
        {
            step = now;
            if (open (now, false) || open (now, true))
            {
                draw = random.next();
                side = -side;
                place = outs == randomPan ? std::floor (random.next() * 3.0) - 1.0 : side;
            }
        }
        const auto within = position - now;
        double level[2];
        if (kind == 4)
            level[0] = level[1] = tremolo (beat);
        else
            for (int s = 0; s < 2; ++s)
                level[s] = slice (now, within, s == 1);
        for (int s = 0; s < 2; ++s)
            env[s] += edge * (level[s] - env[s]);

        for (int c = 0; c < 2; ++c)
        {
            const auto x = in[c];
            double y = 0.0;
            if (kind == 2 || kind == 3) // two slicers: one on the lows and mids, one on the top
            {
                split[(size_t) c].tick (x, 900.0, 0.707, fs);
                const auto high = split[(size_t) c].hp + 0.7 * split[(size_t) c].bp, body = x - high;
                y = env[0] * (body + 0.35 * high) + env[1] * (1.35 * high + 0.35 * body);
            }
            else
                y = env[0] * voiced (x, c, now);
            out[c] = y;
        }
        // where it goes
        double l = 1.0, r = 1.0;
        const auto turn = twoPi * beat / 4.0;
        double p = 0.0, near = 1.0;
        if (outs == randomPan || outs == pingPong) p = place;
        else if (outs == autoPan) p = std::sin (turn);
        else if (outs == cross3d) { p = side * 0.9; near = 0.75 + 0.25 * std::cos (2.0 * turn); }
        else if (outs == rotate3d) { p = std::sin (2.0 * turn); near = 0.75 + 0.25 * std::cos (2.0 * turn); }
        pan += edge * 0.5 * (p - pan);
        if (outs >= randomPan)
        {
            l = std::cos (0.25 * pi * (1.0 + pan)) * 1.2 * near;
            r = std::sin (0.25 * pi * (1.0 + pan)) * 1.2 * near;
        }
        // BALANCE: at noon both are full
        const auto e = std::min (1.0, 2.0 * mix), d = std::min (1.0, 2.0 * (1.0 - mix));
        if (outs == effectDirect)
        {
            out[0] = e * out[0];
            out[1] = in[1];
        }
        else
        {
            out[0] = e * l * out[0] + d * in[0];
            out[1] = e * r * out[1] + d * in[1];
        }
    }
    double light (int) const noexcept { return std::fmod (beat, 1.0) < 0.25 ? 1.0 : 0.25; }

private:
    bool open (int s, bool second) const noexcept { return ((pattern (kind, var, second) >> (15 - s)) & 1) != 0; }
    double slice (int s, double within, bool second) const noexcept
    {
        if (! open (s, second) || within > length)
            return length >= 0.999 && open (s, second) ? 1.0 : 0.0;
        // ATTACK: a hit at the front of each slice, or below noon a softer entry
        const auto front = std::exp (-within * 7.0);
        return hit >= 0.5 ? 1.0 + 2.2 * (hit - 0.5) * front : 1.0 - (1.0 - 2.0 * hit) * front;
    }
    /** Type 5: eleven shapes, slow to fast. */
    double tremolo (double b) const noexcept
    {
        static constexpr double perBeat[] = { 0.5, 1.0, 1.5, 2.0, 3.0, 4.0, 6.0, 8.0, 2.0, 4.0, 3.0 };
        auto p = b * perBeat[var];
        p -= std::floor (p);
        const auto shape = var < 8 ? 0.5 + 0.5 * std::cos (twoPi * p) : (var == 8 ? 1.0 - p : var == 9 ? p : std::pow (1.0 - p, 2.5));
        return std::pow (shape, expRange (1.0 - length, 0.4, 3.0)) * (0.6 + 0.8 * hit);
    }
    double voiced (double x, int c, int s) noexcept
    {
        static constexpr double notes[11][4] = { { 0, 12, 0, 12 }, { 0, 7, 12, 7 }, { -12, 0, 12, 0 }, { 0, 5, 7, 12 }, { 12, 7, 5, 0 }, { 0, 0, 12, 12 },
                                                 { 0, 7, -12, 7 }, { 0, 12, 19, 24 }, { -12, 0, -12, 7 }, { 0, 5, 0, -7 }, { 0, 24, 12, 7 } };
        if (kind == 5)
        {
            const auto semis = notes[var][(s / (var < 6 ? 2 : 1)) & 3];
            const auto y = shift[(size_t) c].tick (x, std::pow (2.0, semis / 12.0));
            return semis == 0.0 ? x : 1.15 * y;
        }
        if (kind == 6) // a filter jumping to a new place on every slice, or stepping round
        {
            const auto where = var < 4 ? draw : var < 8 ? (double) ((s * (var - 2)) % 8) / 7.0 : (var == 8 ? s / 15.0 : var == 9 ? 1.0 - s / 15.0 : 0.5 + 0.5 * std::sin (twoPi * s / 16.0));
            filters[(size_t) c].tick (x, expRange (where, 220.0, 4200.0), 3.5, fs);
            return filters[(size_t) c].lp + 0.6 * filters[(size_t) c].bp;
        }
        if (kind == 7)
        {
            if (var % 3 == 0) // combs at a new pitch each slice
            {
                const auto z = comb[(size_t) c].linear (fs / expRange (draw, 110.0, 880.0));
                comb[(size_t) c].write (lostfound::softLimit (x + 0.82 * z));
                return 0.6 * (x + z);
            }
            if (var % 3 == 1) // sample-rate steps
            {
                if (c == 0)
                    ++crushCount;
                if (crushCount % (4 + (int) (28.0 * draw)) == 0)
                    crushed[c] = std::round (x * 48.0) / 48.0;
                return crushed[c];
            }
            ringPhase += c == 0 ? expRange (draw, 90.0, 900.0) / fs : 0.0;
            ringPhase -= std::floor (ringPhase);
            return 1.3 * x * std::sin (twoPi * ringPhase);
        }
        return x;
    }

    double fs = 48000.0, beat = 0.0, beatsPerSample = 0.0, mix = 1.0, hit = 0.5, length = 0.5, edge = 0.02, place = 0.0, pan = 0.0, side = 1.0, draw = 0.5, ringPhase = 0.0;
    double env[2] {}, crushed[2] {};
    int var = 0, kind = 0, outs = 0, step = -1, crushCount = 0;
    lostfound::Rng random;
    std::array<Heads, 2> shift;
    std::array<Line, 2> comb;
    std::array<Svf, 2> filters, split;
};

//==============================================================================
class TouchWahVoice
{
public:
    enum Knob { sens, peak, drive };
    static constexpr int copies = 2;
    static Wiring wiring (const KnobValues&) { return Wiring::perSide; }
    void prepare (double sampleRate) { fs = sampleRate; follower.set (0.004, 0.16, fs); smooth = glideFor (0.004, fs); reset(); }
    void reset() { filter.reset(); follower.e = 0.0; move = 0.0; }
    void set (const Knobs& k, double) noexcept
    {
        gain = expRange (k[sens], 0.6, 40.0);
        q = expRange (k[peak], 0.9, 11.0);
        up = k[drive] >= 0.5;
    }
    void tick (const double* in, double* out) noexcept
    {
        const auto e = gain * follower.push (in[0]);
        move += smooth * (e / (1.0 + e) * 1.15 - move);
        const auto m = std::clamp (move, 0.0, 1.0);
        filter.tick (in[0], expRange (up ? m : 1.0 - m, 250.0, 2600.0), q, fs);
        // a low-pass leaning on its peak, levelled so PEAK doesn't run away with the volume
        out[0] = out[1] = 1.5 * (0.55 * filter.lp + filter.bp / std::pow (q, 0.35));
    }
    double light (int) const noexcept { return std::clamp (move, 0.0, 1.0); }

private:
    double fs = 48000.0, gain = 5.0, q = 4.0, move = 0.0, smooth = 0.01;
    bool up = true;
    Svf filter;
    Follower follower;
};

class DynamicWahVoice
{
public:
    enum Knob { decay, manual, sens, mode };
    enum Mode { up, down, sharp, humanizer, tempoMode };
    static constexpr int copies = 2;
    static Wiring wiring (const KnobValues&) { return Wiring::perSide; }
    static int vowel (double v) noexcept { return std::clamp ((int) (v * 5.0), 0, 4); }
    static const char* vowelName (double v) noexcept { static constexpr const char* n[] = { "a", "e", "i", "o", "u" }; return n[vowel (v)]; }

    void prepare (double sampleRate) { fs = sampleRate; smooth = glideFor (0.003, fs); fast.set (0.001, 0.03, fs); slow.set (0.02, 0.12, fs); reset(); }
    void reset()
    {
        filter.reset();
        for (auto& f : formants) f.reset();
        env = move = travel = phase = 0.0;
        fast.e = slow.e = 0.0;
        wait = 0;
    }
    void set (const Knobs& k, double bpm) noexcept
    {
        fall = glideFor (expRange (k[decay], 0.04, 1.2), fs);
        glideSeconds = expRange (k[decay], 0.05, 1.5);
        start = k[manual];
        gain = k[sens] <= 0.005 ? 0.0 : expRange (k[sens], 0.8, 40.0);
        first = vowel (k[sens]);
        second = vowel (k[manual]);
        which = rotaryIndex ((float) k[mode], 5);
        cycle = std::clamp (60.0 / std::max (15.0, bpm), 0.2, 4.0);
    }
    void tick (const double* in, double* out) noexcept
    {
        const auto x = in[0];
        const auto a = fast.push (x), b = slow.push (x);
        const auto level = std::abs (x);
        env += (level > env ? 0.02 : fall) * (level - env);
        wait = std::max (0, wait - 1);
        if (a > 1.6 * b + 0.004 && wait == 0) // a new note
        {
            travel = 0.0;
            wait = (int) (0.09 * fs);
        }
        travel = std::min (1.0, travel + 1.0 / (glideSeconds * fs));

        if (which == humanizer)
        {
            static constexpr double hz[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
            static constexpr double level3[5][3] = { { 1.0, 0.6, 0.25 }, { 1.0, 0.55, 0.35 }, { 1.0, 0.5, 0.45 }, { 1.0, 0.5, 0.15 }, { 1.0, 0.35, 0.12 } };
            const auto t = travel * travel * (3.0 - 2.0 * travel);
            double y = 0.0;
            for (int i = 0; i < 3; ++i)
            {
                const auto f = hz[first][i] * std::pow (hz[second][i] / hz[first][i], t);
                const auto q = i == 0 ? 7.0 : 11.0;
                formants[(size_t) i].tick (x, f, q, fs);
                y += (level3[first][i] + t * (level3[second][i] - level3[first][i])) * formants[(size_t) i].bp;
            }
            move = travel;
            out[0] = out[1] = 0.85 * y + 0.04 * x;
            return;
        }
        double m;
        if (which == tempoMode)
        {
            phase += 1.0 / (cycle * fs);
            phase -= std::floor (phase);
            m = std::exp (-phase * cycle / glideSeconds * 1.6) * (1.0 - std::exp (-phase * cycle / 0.012));
        }
        else
        {
            const auto e = gain * env;
            m = 1.15 * e / (1.0 + e);
        }
        move += smooth * (m - move);
        const auto from = 0.75 * start, w = std::clamp (which == down ? 1.0 - 0.75 * (1.0 - start) - move : from + move, 0.0, 1.0);
        const auto q = which == sharp ? 13.0 : 4.5;
        filter.tick (x, expRange (w, 220.0, which == sharp ? 3600.0 : 2600.0), q, fs);
        out[0] = out[1] = which == sharp ? 0.7 * filter.bp + 0.2 * filter.lp : 1.2 * filter.bp + 0.7 * filter.lp;
    }
    double light (int) const noexcept { return std::clamp (move, 0.0, 1.0); }

private:
    double fs = 48000.0, env = 0.0, move = 0.0, travel = 0.0, phase = 0.0, fall = 0.001, glideSeconds = 0.3, start = 0.3, gain = 5.0, cycle = 0.5, smooth = 0.01;
    int first = 0, second = 2, which = up, wait = 0;
    Svf filter;
    std::array<Svf, 3> formants;
    Follower fast, slow;
};

//==============================================================================
class AcousticVoice
{
public:
    enum Knob { reverb, level, body, top, mode, outputs };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::spread : Wiring::mono; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        tank.prepare (fs);
        pick.set (0.0008, 0.018, fs);
        rest.set (0.012, 0.09, fs);
        shine.setHz (3200.0, fs);
        for (auto& l : wood) l.prepare (0.02, fs);
        kind = -1;
        reset();
    }
    void reset()
    {
        for (auto& f : eq) f.reset();
        for (auto& l : wood) l.reset();
        tank.reset();
        shine.reset();
        pick.e = rest.e = 0.0;
    }
    void set (const Knobs& k, double) noexcept
    {
        volume = db (-60.0) + 4.2 * cs_taper (k[level]);
        wet = 0.55 * k[reverb] * k[reverb];
        wide = k[outputs] >= 0.5;
        const auto wanted = rotaryIndex ((float) k[mode], 4);
        if (wanted == kind && std::abs (k[body] - lastBody) < 1e-4 && std::abs (k[top] - lastTop) < 1e-4)
            return;
        kind = wanted;
        lastBody = k[body];
        lastTop = k[top];
        struct Guitar { double lowHz, lowDb, boxHz, boxDb, scoopHz, scoopDb, airHz, airDb, cutHz, snap; };
        static constexpr Guitar guitars[] = {
            { 105, 5.0, 210, 3.5, 800, -11.0, 5200, 9.0, 75, 0.7 },    // STANDARD: a dreadnought
            { 88, 8.0, 175, 5.0, 720, -11.0, 6200, 10.0, 55, 0.5 },    // JUMBO: big lows, sweet top
            { 120, 2.5, 230, 2.0, 650, -12.0, 4200, 12.0, 100, 1.5 },  // ENHANCE: cuts through
            { 150, -2.0, 300, 0.5, 950, -7.0, 3300, 9.0, 110, 1.8 },   // PIEZO: little body, all attack
        };
        const auto& g = guitars[kind];
        const auto b = 14.0 * (k[body] - 0.5), t = 14.0 * (k[top] - 0.5);
        eq[0].highPass (g.cutHz, 0.8, fs);
        eq[1].peak (g.lowHz, 1.6, g.lowDb + b, fs);
        eq[2].peak (g.boxHz, 2.2, g.boxDb + 0.7 * b, fs);
        eq[3].peak (g.scoopHz, 0.75, g.scoopDb, fs);
        eq[4].peak (g.airHz, 0.6, g.airDb + t, fs);
        eq[5].lowPass (13500.0, 0.6, fs);
        snap = g.snap * (0.4 + 1.2 * k[top]);
        box = (kind == 3 ? 0.08 : kind == 1 ? 0.30 : 0.22) * (0.4 + 1.2 * k[body]);
        tank.set (0.55, 1.1, 5200.0, 180.0, 0.05, 0.6, 0.62);
    }
    void tick (const double* in, double* out) noexcept
    {
        const auto x = in[0];
        // the pick: louder treble for the first moment of each note, plus a trace of new harmonics
        const auto a = pick.push (x), b = rest.push (x);
        const auto edge = std::clamp ((a - b) / (b + 0.01), 0.0, 1.5);
        const auto bright = shine.highpass (x);
        auto y = x + bright * snap * (0.35 + edge) + 0.25 * snap * std::abs (bright) * bright;
        // the box: a few short reflections inside the body
        wood[0].write (y + 0.45 * wood[0].linear (0.0043 * fs));
        wood[1].write (y - 0.4 * wood[1].linear (0.0071 * fs));
        y += box * (wood[0].linear (0.0043 * fs) - wood[1].linear (0.0071 * fs));
        for (auto& f : eq)
            y = f.process (0, y);
        double l = 0.0, r = 0.0;
        tank.tick (y, y, l, r);
        out[0] = volume * (y + wet * l);
        out[1] = volume * (y + wet * r);
        if (! wide)
            out[0] = volume * (y + wet * 0.7 * (l + r));
    }

private:
    static double cs_taper (double v) noexcept { return (std::pow (10.0, 2.0 * v) - 1.0) / 99.0; }
    double fs = 48000.0, volume = 0.5, wet = 0.1, snap = 0.5, box = 0.2, lastBody = -1.0, lastTop = -1.0;
    int kind = -1;
    bool wide = false;
    std::array<reel::Biquad, 6> eq;
    std::array<Line, 2> wood;
    ehx::OnePole shine;
    Follower pick, rest;
    Tank tank;
};
} // namespace boss

//==============================================================================
class BossTR2 final : public boss::Fx<boss::TremoloVoice>
{
public:
    BossTR2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bosstr2", "TR-2 Tremolo", 0xff1f7f80, 0xfff1f4f2,
                                     { boss::mapped ("Rate", 0.6f, [] (float v) { return boss::hzText (boss::TremoloVoice::hzFor (v)); }), boss::knob ("Wave", 0.2f), boss::knob ("Depth", 0.6f), boss::sync() }),
                         { "How fast the volume moves", "Left: a smooth triangle. Right: an on/off square", "How far the volume drops", "SYNC: the nearest note length in Logic's tempo" });
    }
};

class BossPN2 final : public boss::Fx<boss::PanVoice>
{
public:
    BossPN2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bosspn2", "PN-2 Tremolo/Pan", 0xff55b981, 0xff14201a,
                                     { boss::mapped ("Rate", 0.6f, [] (float v) { return boss::hzText (boss::PanVoice::hzFor (v)); }), boss::knob ("Depth", 0.8f),
                                       mf::selector ("Mode", 0, { "Pan, smooth", "Pan, square", "Tremolo, smooth", "Tremolo, square" }), boss::sync() }),
                         { "How fast it moves: up to 14 seconds for one trip", "How far it moves", "Pan moves the sound left and right (stereo). Tremolo moves the volume",
                           "SYNC: the nearest note length in Logic's tempo" });
    }
};

class BossBF3 final : public boss::Fx<boss::FlangerVoice>
{
public:
    BossBF3() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossbf3", "BF-3 Flanger", 0xffa24a9c, 0xff1a121a,
                                     { boss::knob ("Manual", 0.5f), boss::knob ("Res", 0.5f), boss::knob ("Depth", 0.7f),
                                       boss::mapped ("Rate", 0.3f, [] (float v) { return boss::hzText (boss::FlangerVoice::hzFor (v)); }),
                                       mf::selector ("Mode", 1, { "Ultra", "Standard", "Gate/Pan", "Momentary" }), boss::sync(), boss::output (false), mf::stomp ("Hold", true) }),
                         { "Where the sweep sits, low to high. Does nothing with DEPTH fully up", "Resonance: how sharp and metallic", "How wide the sweep is", "How fast it sweeps",
                           "ULTRA: stronger. GATE/PAN: chops the sound, or throws it left and right in stereo. MOMENTARY: flanges only while HOLD is down",
                           "SYNC: the nearest note length in Logic's tempo", "MONO: the same on both sides. ST: they sweep a quarter turn apart", "MOMENTARY mode only: flanging while you hold it" });
    }
};

class BossSL2 final : public boss::Fx<boss::SlicerVoice>
{
public:
    BossSL2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bosssl2", "SL-2 Slicer", 0xff1b8f72, 0xff101a17,
                                     { boss::knob ("Balance", 1.0f), boss::knob ("Attack", 0.5f), mf::selector ("Variation", 1, { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" }),
                                       mf::selector ("Type", 0, { "Single 1", "Single 2", "Dual 3", "Dual 4", "Tremolo 5", "Harmonic 6", "SFX 7", "SFX 8" }),
                                       boss::mapped ("Tempo", 0.31f, [] (float v) { return juce::String (juce::roundToInt (boss::SlicerVoice::bpmFor (v))) + " BPM"; }), boss::knob ("Duty", 0.6f),
                                       boss::sync (true), mf::selector ("Output", 0, { "Fixed", "Efx / Dir", "Random", "Ping-pong", "Auto", "3D Cross", "3D Rotation" }) }),
                         { "Dry on the left, sliced on the right", "How hard each slice hits. Below noon they fade in", "Eleven patterns for each type",
                           "Single: one slicer. Dual: two, on lows and highs. Tremolo: smooth shapes. Harmonic: slices at other pitches. SFX: filters, combs, crushed and ringing slices",
                           "The speed when SYNC is off", "How long each slice sounds", "SYNC: follows Logic's tempo", "FIXED leaves the sound where it is. The others: six ways to throw the slices round in stereo" });
    }
};

class BossTW1 final : public boss::Fx<boss::TouchWahVoice>
{
public:
    BossTW1() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bosstw1", "TW-1 T Wah", 0xffe9b77e, 0xff1b1410, { boss::knob ("Sens", 0.5f), boss::knob ("Peak", 0.5f), ff::twoWay ("Drive", 1.0f, "DOWN", "UP") }),
                         { "How little picking it takes to open the filter", "How sharp the wah is", "UP: the wah opens as you play. DOWN: it closes" });
    }
};

class BossAW3 final : public boss::Fx<boss::DynamicWahVoice>
{
public:
    BossAW3() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        auto vowels = [] (float v) { return boss::dial (v) + " (vowel " + boss::DynamicWahVoice::vowelName (v) + ")"; };
        return withHelp (boss::info ("bossaw3", "AW-3 Dynamic Wah", 0xffb8a982, 0xff17150f,
                                     { boss::knob ("Decay", 0.4f), KnobSpec { "Manual", 0.3f, vowels }, KnobSpec { "Sens", 0.5f, vowels },
                                       mf::selector ("Mode", 0, { "Up", "Down", "Sharp", "Humanizer", "Tempo" }) }),
                         { "How long each wah, or the move between vowels, takes", "Where the wah starts from. In HUMANIZER: the second vowel",
                           "How little picking it takes. In HUMANIZER: the first vowel", "UP, DOWN and SHARP follow your picking. HUMANIZER talks. TEMPO wahs on every beat of Logic's tempo" });
    }
};

class BossAC3 final : public boss::Fx<boss::AcousticVoice>
{
public:
    BossAC3() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossac3", "AC-3 Acoustic Simulator", 0xfff2b46c, 0xff1b1510,
                                     { boss::knob ("Reverb", 0.3f), boss::knob ("Level", 0.6f), boss::knob ("Body", 0.5f), boss::knob ("Top", 0.5f),
                                       mf::selector ("Mode", 0, { "Standard", "Jumbo", "Enhance", "Piezo" }), boss::output (false) }),
                         { "How much room", "Volume", "The wood: warmth and boom", "The strings: attack and sparkle",
                           "STANDARD: a dreadnought. JUMBO: bigger and deeper. ENHANCE: cuts through a band. PIEZO: a round-back's pickup", "MONO: the same on both sides. ST: the reverb in stereo" });
    }
};
} // namespace pe
