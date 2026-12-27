#pragma once

// Boss TE-2 Tera Echo, DD-8 Digital Delay, RV-6 Reverb, PS-2 Digital Pitch Shifter/Delay, MO-2 Multi Overtone,
// DF-2 Super Feedbacker & Distortion, MZ-2 Digital Metalizer.
//
// Boss doesn't publish these algorithms. The controls, modes and time ranges are the manuals'; the sound inside is
// written to match what the manuals and reviews describe:
//   TE-2  "neither reverb nor delay": eight spreading echoes through a filter that follows your picking, into a
//         diffuse tail. S-TIME, FEEDBACK, and holding the pedal freezes it. All ranges guessed.
//   DD-8  reference manual: eleven modes with their time ranges (20-800 ms; REVERSE 300-5000; SHIM 200-800; GLT
//         10-400), E.LEVEL equal to the dry sound at 3 o'clock, GLT while held, TWIST, a 40 s looper worked by one
//         pedal (record, play, overdub; two quick presses stop; two seconds erase). Tones of each mode guessed.
//   RV-6  owner's manual: eight modes, TIME, TONE. Decay ranges guessed.
//   PS-2  PX-1 manual: 30-125 ms, 125-500 ms, 0.5-2 s, pitch +-1 octave, FEEDBACK round the shifter. 12 bits and
//         an 8 kHz top assumed.
//   MO-2  overtones made per frequency band, so chords stay clean. Which overtones each mode adds is a guess.
//   DF-2  the DS-1 circuit with more gain and softer attack (Boss's comparison; parts guessed). Holding the pedal
//         locks an oscillator to the note, the way the original's does; OVERTONE fades it up an octave.
//   MZ-2  an analogue distortion (DS-1 layout, parts guessed) with the manual's doubling and chorus modes.

#include "BossDrives.h" // DistCircuit

namespace pe
{
namespace boss
{
/** E.LEVEL on Boss's digital pedals: as loud as the dry sound at 3 o'clock. */
inline double effectLevel (double v) noexcept { return std::pow (std::max (0.0, v) / 0.833, 1.6); }

/** Keeps an LFO's phase in 0..1. (One phase can't serve two speeds: sin (2 pi * 0.9 * phase) jumps where it wraps.) */
inline void wrap (double& phase) noexcept { phase -= std::floor (phase); }
/** A fade without corners, 0..1. */
inline double smooth (double x) noexcept { x = std::clamp (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }

struct HoldGate { double g = 0.0; double tick (bool on, double up, double down) noexcept { return g = std::clamp (g + (on ? up : -down), 0.0, 1.0); } };

//==============================================================================
class TeraVoice
{
public:
    enum Knob { level, tone, feedback, spreadTime, outputs, hold };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::stereo : Wiring::mono; }
    static double secondsFor (double v) noexcept { return expRange (v, 0.12, 2.2); }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare (2.6, fs);
        tank.prepare (fs);
        touch.set (0.004, 0.35, fs);
        gateStep = 1.0 / (0.04 * fs);
        reset();
    }
    void reset()
    {
        line.reset();
        tank.reset();
        for (auto& f : filters) f.reset();
        for (auto& f : tops) f.reset();
        touch.e = 0.0;
        for (size_t i = 0; i < drift.size(); ++i)
            drift[i] = 0.13 * (double) i;
        sway = 0.0;
        seconds = target;
        freeze.g = 0.0;
        back = 0.0;
    }
    void set (const Knobs& k, double) noexcept
    {
        amount = effectLevel (k[level]);
        bright = k[tone];
        loop = 0.86 * k[feedback];
        target = secondsFor (k[spreadTime]);
        held = k[hold] >= 0.5;
        tank.set (0.9 + 0.5 * k[spreadTime], (0.5 + 5.5 * k[feedback] * k[feedback]) * (0.6 + 0.8 * k[spreadTime]), expRange (bright, 1600.0, 9000.0), 140.0, 0.25, 0.5, 0.66);
        for (auto& f : tops)
            f.setHz (expRange (bright, 1500.0, 11000.0), fs);
    }
    void tick (const double* in, double* out) noexcept
    {
        static constexpr double at[] = { 0.09, 0.17, 0.27, 0.39, 0.52, 0.67, 0.83, 1.0 };
        static constexpr double how[] = { 0.55, 0.72, 0.9, 1.0, 0.95, 0.85, 0.7, 0.6 };
        seconds += 6.0e-5 * (target - seconds);
        // every echo drifts at a speed of its own, and so does the filter
        for (size_t i = 0; i < drift.size(); ++i)
            wrap (drift[i] += 0.23 * (1.0 + 0.21 * (double) i) / fs);
        wrap (sway += 0.23 * 1.7 / fs);
        const auto x = 0.5 * (in[0] + in[1]);
        const auto frozen = freeze.tick (held, gateStep, gateStep);
        const auto e = touch.push (x);
        line.write (lostfound::softLimit ((1.0 - frozen) * x + loop * back));
        double s[2] {};
        for (int i = 0; i < 8; ++i)
        {
            const auto wander = 0.0016 * fs * (1.0 + std::sin (twoPi * drift[(size_t) i]));
            s[i & 1] += how[i] * ((i & 2) != 0 ? -1.0 : 1.0) * line.read (at[i] * seconds * fs + wander + 4.0);
        }
        back = 0.42 * (s[0] + s[1]);
        // each new note pushes the filter open, and it drifts by itself
        const auto open = std::clamp (0.25 + 1.6 * e / (e + 0.12) * 0.55 + 0.18 * std::sin (twoPi * sway), 0.0, 1.0);
        double w[2];
        for (int c = 0; c < 2; ++c)
        {
            filters[(size_t) c].tick (s[c], expRange (open, 350.0, 5200.0) * (c == 0 ? 1.0 : 1.12), 2.2, fs);
            w[c] = 0.62 * filters[(size_t) c].lp + 0.55 * filters[(size_t) c].bp;
        }
        double l = 0.0, r = 0.0;
        tank.tick (0.6 * w[0], 0.6 * w[1], l, r, held);
        const auto live = 1.0 - frozen;
        const double wet[2] { 0.62 * live * w[0] + l, 0.62 * live * w[1] + r };
        for (int c = 0; c < 2; ++c)
            out[c] = in[c] + amount * tops[(size_t) c].lowpass (wet[c]);
    }
    double light (int) const noexcept { return freeze.g; }

private:
    double fs = 48000.0, amount = 0.5, bright = 0.5, loop = 0.4, seconds = 0.5, target = 0.5, sway = 0.0, back = 0.0, gateStep = 0.001;
    std::array<double, 8> drift {};
    bool held = false;
    Line line;
    Tank tank;
    Follower touch;
    HoldGate freeze;
    struct Filter { double s1 = 0, s2 = 0, lp = 0, bp = 0; void reset() noexcept { s1 = s2 = lp = bp = 0; }
                    void tick (double x, double hz, double q, double rate) noexcept
                    {
                        const auto g = std::tan (pi * std::min (hz, 0.42 * rate) / rate), r = 1.0 / q, hp = (x - (r + g) * s1 - s2) / (1.0 + g * (r + g));
                        bp = g * hp + s1; s1 = g * hp + bp; lp = g * bp + s2; s2 = g * bp + lp;
                    } };
    std::array<Filter, 2> filters;
    std::array<ehx::OnePole, 2> tops;
};

//==============================================================================
/** One pedal, one loop: press to record, play, overdub; twice within a second to stop; hold two seconds to erase.
    Nothing starts or stops at once: playing, stopping and overdubbing fade over a few milliseconds, and the end of a
    loop runs on into its beginning (it goes on recording for a moment after the press). */
class Looper
{
public:
    enum State { empty, recording, playing, dubbing, stopped };
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        limit = (juce::int64) (40.0 * fs);
        overlap = (juce::int64) (0.01 * fs);
        for (auto& b : tape) b.allocate (lostfound::nextPow2 (40.0 * fs + (double) overlap + 16.0));
        reset();
    }
    /** (The tape itself is overwritten by the next recording, so there is nothing to clear.) */
    void reset() noexcept
    {
        state = empty;
        length = pos = seam = runOn = 0;
        since = heldFor = 1 << 28;
        down = wrapped = false;
        level = dub = 0.0;
    }
    void pedal (bool isDown) noexcept
    {
        if (isDown && ! down)
        {
            const bool twice = since < (juce::int64) fs;
            since = 0;
            heldFor = 0;
            if (state == empty) { state = recording; length = pos = runOn = 0; level = dub = 0.0; }
            else if (state == recording) { finish(); }
            else if (twice) { state = stopped; since = 1 << 28; }
            else if (state == stopped) { state = playing; start(); }
            else state = state == playing ? dubbing : playing;
        }
        down = isDown;
    }
    void tick (const double* in, double* wet) noexcept
    {
        since = std::min<juce::int64> (since + 1, 1 << 28);
        if (down && ++heldFor == (juce::int64) (2.0 * fs))
            state = empty;
        wet[0] = wet[1] = 0.0;
        if (state == recording)
        {
            for (int c = 0; c < 2; ++c)
                tape[(size_t) c].write (pos, in[c]);
            if (++pos >= limit)
                finish();
            return;
        }
        if (runOn > 0)
        {
            for (int c = 0; c < 2; ++c)
                tape[(size_t) c].write (length + seam - runOn, in[c]);
            --runOn;
        }
        const auto step = 1.0 / (0.005 * fs);
        const bool sounding = state == playing || state == dubbing;
        level = std::clamp (level + (sounding ? step : -step), 0.0, 1.0);
        dub = std::clamp (dub + (state == dubbing ? step : -step), 0.0, 1.0);
        if (level <= 0.0)
            return;

        // the first moments of every round: what came after the end fades out as the beginning fades in
        const bool joining = pos < seam;
        const auto fadeIn = joining && wrapped ? 0.5 - 0.5 * std::cos (pi * (double) pos / (double) seam) : 1.0;
        for (int c = 0; c < 2; ++c)
        {
            auto& t = tape[(size_t) c];
            const auto z = t.at (pos), over = fadeIn < 1.0 ? t.at (length + pos) : 0.0;
            wet[c] = level * (fadeIn * z + (1.0 - fadeIn) * over);
            if (dub > 0.0)
            {
                t.write (pos, lostfound::softLimit (z + dub * in[c]));
                if (joining && runOn == 0)
                    t.write (length + pos, lostfound::softLimit (t.at (length + pos) + dub * in[c]));
            }
        }
        if (++pos >= length)
        {
            pos = 0;
            wrapped = true;
        }
    }
    State current() const noexcept { return state; }

private:
    void start() noexcept { pos = 0; wrapped = false; level = 0.0; }
    void finish() noexcept
    {
        length = std::max<juce::int64> (pos, 64);
        seam = runOn = std::min (overlap, length / 2);
        state = playing;
        start();
    }
    double fs = 48000.0, level = 0.0, dub = 0.0; // how much of the loop is heard, and of you is recorded over it
    juce::int64 limit = 0, length = 0, pos = 0, since = 0, heldFor = 0;
    juce::int64 overlap = 0, seam = 0, runOn = 0; // the length of the join, this loop's, and what's left to record of it
    State state = empty;
    bool down = false, wrapped = false;
    std::array<lostfound::Buffer, 2> tape;
};

class DigitalDelayVoice
{
public:
    enum Knob { level, feedback, time, mode, syncSwitch, outputs, pedal };
    enum Mode { standard, analog, tape, warm, reverse, plusReverb, shimmer, modulate, warp, glitch, loop };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues&) { return Wiring::stereo; } // (MONO is made here, so that switching it doesn't click)
    static double secondsFor (int m, double v) noexcept
    {
        return m == reverse ? expRange (v, 0.3, 5.0) : m == shimmer ? expRange (v, 0.2, 0.8) : m == glitch ? expRange (v, 0.010, 0.4) : expRange (v, 0.020, 0.8);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& l : lines) l.prepare (11.0, fs);
        for (auto& h : heads) h.prepare (fs, 0.06);
        tank.prepare (fs);
        tank.set (1.1, 2.6, 5200.0, 160.0, 0.2, 0.6, 0.65);
        ease = glideFor (0.004, fs);
        gateStep = 1.0 / (0.008 * fs);
        looper.prepare (fs);
        reset();
    }
    void reset()
    {
        if (wantedMode >= 0)
            change();
        for (auto& l : lines) l.reset();
        for (auto& h : heads) h.reset();
        for (auto& f : low) f.reset();
        for (auto& f : low2) f.reset();
        for (auto& f : high) f.reset();
        tank.reset();
        looper.reset();
        heard = 0;
        phase = wow = slow = turn = swell = twist = 0.0;
        startBackwards();
        seconds = target;
        amount = amountTo;
        repeat = repeatTo;
        dryGain = dryTo;
        wide = spread > 0 ? 1.0 : 0.0;
        gate = 1.0;
        stutter = false;
        stutterGate = 0.0;
        listening = 1.0;
    }
    void set (const Knobs& k, double bpm) noexcept
    {
        knobs = k;
        tempo = bpm;
        wantedMode = rotaryIndex ((float) k[mode], 11);
        wantedSpread = juce::roundToInt (2.0 * k[outputs]);
        if (which < 0 || gate <= 0.0)
            change();
        follow();
        held = k[pedal] >= 0.5;
        if (which == loop)
            looper.pedal (held);
    }
    void tick (const double* input, double* out) noexcept
    {
        // Another mode or output: the echoes fade out, change over in silence, and fade in again.
        const bool changing = wantedMode != which || wantedSpread != spread;
        gate = std::clamp (gate + (changing ? -gateStep : gateStep), 0.0, 1.0);
        const auto open = smooth (gate);
        wide = std::clamp (wide + (wantedSpread > 0 ? gateStep : -gateStep), 0.0, 1.0);
        amount += ease * (amountTo - amount);
        repeat += ease * (repeatTo - repeat);
        dryGain += ease * (dryTo - dryGain);
        const auto mid = 0.5 * (input[0] + input[1]);
        const double in[2] { mid + wide * (input[0] - mid), mid + wide * (input[1] - mid) };

        double wet[2] {}, dry = dryGain;
        if (which == loop)
        {
            looper.tick (in, wet);
            for (auto& w : wet)
                w *= amount;
        }
        else if (which == glitch)
            dry = 1.0 - open * glitchTick (in, wet, open);
        else
            echoTick (in, wet, open);
        for (int c = 0; c < 2; ++c)
            out[c] = dry * in[c] + open * wet[spread == 0 ? 0 : c];
    }
    /** The loop: 1 recording, 0.7 overdubbing, 0.4 playing. Elsewhere, the pedal's TWIST or GLT. */
    double light (int) const noexcept
    {
        if (which != loop)
            return std::max (twist, stutterGate);
        const auto s = looper.current();
        return s == Looper::recording ? 1.0 : s == Looper::dubbing ? 0.7 : s == Looper::playing ? 0.4 : 0.0;
    }
    Looper::State loopState() const noexcept { return looper.current(); }

private:
    /** Takes up the mode and the output that were asked for. Only while nothing is heard of the echoes. */
    void change() noexcept
    {
        if (wantedMode != which)
        {
            if (wantedMode == loop || which == loop)
                looper.reset();
            if (which == loop)
                heard = 0; // the echoes from before the loop are old news
            if (stutter)
                for (auto& l : lines)
                    l.fadeEnd (juce::roundToInt (0.003 * fs));
            which = wantedMode;
            settle();
            tank.reset(); // (these take no time if they weren't in use)
            for (auto& h : heads) h.reset();
            swell = stutterGate = 0.0;
            stutter = false;
            listening = 1.0;
            follow();
            seconds = target;
            startBackwards();
        }
        spread = wantedSpread;
    }
    /** Where the knobs want things, in this mode. */
    void follow() noexcept
    {
        target = secondsFor (which, knobs[time]);
        if (knobs[syncSwitch] >= 0.5)
            target = syncedSeconds (target, tempo, which == reverse ? 5.0 : which == glitch ? 0.4 : 0.8);
        amountTo = effectLevel (knobs[level]);
        dryTo = which == reverse ? std::clamp ((1.0 - knobs[level]) * 20.0, 0.0, 1.0) : 1.0; // MAX in REVERSE: only the effect
        if (which == reverse && knobs[level] > 0.95)
            amountTo += (1.0 - amountTo) * (knobs[level] - 0.95) * 20.0;
        repeatTo = 1.04 * knobs[feedback];
    }
    void echoTick (const double* in, double* wet, double open) noexcept
    {
        wrap (phase += 0.83 / fs);
        wrap (wow += 0.747 / fs);
        wrap (slow += 5.9 / fs);
        // TWIST: held down, the echoes spin up; let go and they fall back
        twist += (held ? 1.4 : -2.2) / fs;
        twist = std::clamp (twist, 0.0, 1.0);
        turn += expRange (twist, 0.8, 7.5) * (twist > 0.0 ? 1.0 : 0.0) / fs;
        turn -= std::floor (turn);
        seconds += (which == tape || which == analog ? 9.0e-5 : 2.6e-4) * (target - seconds);

        const auto rep = std::max (repeat, twist * 1.0);
        if (which == reverse)
            moveBackwards();
        for (int c = 0; c < 2; ++c)
        {
            auto d = seconds * fs;
            if (c == 1 && spread == 1)
                d += 0.017 * fs; // wide stereo: the right side a moment behind
            if (which == modulate || which == warp)
                d += 0.0022 * fs * (1.0 + std::sin (twoPi * (phase + 0.25 * c)));
            if (which == tape)
                d += 0.0011 * fs * (1.0 + std::sin (twoPi * wow)) + 0.00012 * fs * (1.0 + std::sin (twoPi * slow));
            d *= 1.0 + 0.42 * twist * std::sin (twoPi * turn);
            wet[c] = open * colour (which == reverse ? backwards (c) : echo (c, d), c); // (what the shifters and the reverb hear, too)
        }
        const double feed[2] { which == shimmer ? 0.55 * wet[0] + 0.62 * heads[0].tick (wet[0], 2.0) : wet[0],
                               which == shimmer ? 0.55 * wet[1] + 0.62 * heads[1].tick (wet[1], 2.006) : wet[1] };
        const auto mono = 0.5 * (in[0] + in[1]);
        for (int c = 0; c < 2; ++c)
        {
            const bool pan = spread == 2;
            const auto x = pan ? (c == 0 ? mono : 0.0) : in[c];
            const auto r = rep * (pan ? feed[1 - c] : feed[c]);
            // panning: the first echo lands left, and each repeat crosses over
            const auto into = pan && c == 1 ? feed[0] * std::max (rep, 0.0) : x + r;
            lines[(size_t) c].write (drive (open * into)); // (a change of mode mustn't leave a jump on the line either)
        }
        ++heard;
        if (which == plusReverb)
        {
            double l = 0.0, r = 0.0;
            tank.tick (wet[0] + 0.35 * open * in[0], wet[1] + 0.35 * open * in[1], l, r);
            wet[0] = 0.8 * wet[0] + 0.75 * l;
            wet[1] = 0.8 * wet[1] + 0.75 * r;
        }
        else if (which == warp)
        {
            // dreamlike: every echo swells out of a cloud
            const auto e = std::abs (mono);
            swell += (e > swell ? 1.2e-4 : 2.0e-5) * (e - swell);
            double l = 0.0, r = 0.0;
            tank.tick (wet[0], wet[1], l, r);
            const auto bloom = std::clamp (swell * 14.0, 0.0, 1.0);
            wet[0] = 0.35 * wet[0] + (0.5 + 0.7 * bloom) * l;
            wet[1] = 0.35 * wet[1] + (0.5 + 0.7 * bloom) * r;
        }
        for (int c = 0; c < 2; ++c)
            wet[c] *= amount * (1.0 + 0.4 * twist);
    }
    /** What went into the line that many samples ago. */
    double echo (int c, double samples) const noexcept { return samples < (double) heard ? lines[(size_t) c].read (samples) : 0.0; }
    void settle() noexcept
    {
        const auto lp = which == analog ? 2300.0 : which == tape ? 4300.0 : which == warm ? 5200.0 : which == warp ? 4200.0 : 14000.0;
        for (auto& f : low) f.setHz (lp, fs);
        for (auto& f : low2) f.setHz (which == analog ? 3400.0 : 1.3 * lp, fs);
        for (auto& f : high) f.setHz (which == tape ? 110.0 : which == analog ? 70.0 : 12.0, fs);
    }
    double colour (double z, int c) noexcept
    {
        const auto i = (size_t) c;
        return high[i].highpass (low2[i].lowpass (low[i].lowpass (z)));
    }
    double drive (double x) const noexcept
    {
        if (which == analog) return 0.9 * std::tanh (x / 0.9);
        if (which == tape) return 0.8 * std::tanh (1.15 * x / 0.8) / 1.1;
        return lostfound::softLimit (x);
    }
    /** Two heads running backwards through the last stretch, half a stretch apart. Each keeps its own distance and
        starts over only while it is silent, so turning Time changes the next stretch and never makes one jump. */
    void startBackwards() noexcept
    {
        back = 0.0;
        place = { 0.0, 0.5 };
        behind = { 4.0, target * fs + 4.0 };
    }
    void moveBackwards() noexcept
    {
        wrap (back += 1.0 / (seconds * fs));
        for (size_t h = 0; h < 2; ++h)
        {
            const auto was = place[h];
            wrap (place[h] = back + 0.5 * (double) h);
            behind[h] = place[h] < was ? 4.0 + 2.0 * place[h] * seconds * fs : behind[h] + 2.0;
        }
    }
    double backwards (int c) const noexcept
    {
        double y = 0.0;
        for (size_t h = 0; h < 2; ++h)
        {
            const auto g = std::sin (pi * place[h]);
            y += g * g * echo (c, behind[h]);
        }
        return y;
    }
    /** Returns how much of the dry sound the stutter takes the place of. */
    double glitchTick (const double* in, double* wet, double open) noexcept
    {
        if (held && ! stutter)
        {
            stutter = true;
            stutterPos = stutterAge = 0.0;
            grain = std::max (0.008, target) * fs;
        }
        else if (! held && stutter && stutterGate <= 0.0)
        {
            // It hears you again. What it heard before the stutter ends in a fade, and the new part starts with one:
            // held again soon, it may play both.
            stutter = false;
            for (auto& l : lines)
                l.fadeEnd (juce::roundToInt (0.003 * fs));
            listening = 0.0;
        }
        stutterGate = std::clamp (stutterGate + (held ? 1.0 : -1.0) / (0.004 * fs), 0.0, 1.0);
        if (! stutter)
        {
            listening = std::min (1.0, listening + 1.0 / (0.003 * fs));
            for (int c = 0; c < 2; ++c)
                lines[(size_t) c].write (open * smooth (listening) * in[c]);
            ++heard;
            return 0.0;
        }
        // FEEDBACK is depth here: chopped shorter and, further up, sagging in pitch as it is held
        const auto deep = std::min (1.0, repeat);
        const auto end = (1.0 - 0.55 * deep) * grain, fade = std::min (0.003 * fs, 0.25 * end);
        const auto g = smooth (stutterPos / fade) * smooth ((end - stutterPos) / fade), over = smooth (stutterGate);
        for (int c = 0; c < 2; ++c)
            wet[c] = over * 1.2 * amount * g * echo (c, grain - stutterPos + 4.0);
        stutterPos += 1.0 - 0.5 * std::max (0.0, deep - 0.4) * std::min (1.0, stutterAge);
        stutterAge += 1.0 / fs;
        if (stutterPos >= grain)
        {
            stutterPos = 0.0;
            grain = std::max (0.008, target) * fs; // Time only counts from one repeat to the next
        }
        return over * std::min (1.0, amount);
    }

    double fs = 48000.0, amount = 0.5, repeat = 0.3, seconds = 0.4, dryGain = 1.0, target = 0.4, amountTo = 0.5, repeatTo = 0.3, dryTo = 1.0;
    double phase = 0.0, wow = 0.0, slow = 0.0, turn = 0.0, twist = 0.0, swell = 0.0, back = 0.0;
    double stutterPos = 0.0, stutterAge = 0.0, stutterGate = 0.0, grain = 4800.0, listening = 1.0;
    double ease = 0.01, gate = 1.0, gateStep = 0.003, wide = 1.0, tempo = 120.0;
    int which = -1, spread = 0, wantedMode = -1, wantedSpread = 0;
    juce::int64 heard = 0; // samples since the lines last started from nothing
    bool held = false, stutter = false;
    Knobs knobs {};
    std::array<double, 2> behind {}, place { 0.0, 0.5 };
    std::array<Line, 2> lines;
    std::array<Heads, 2> heads;
    std::array<ehx::OnePole, 2> low, low2, high;
    Tank tank;
    Looper looper;
};

//==============================================================================
class ReverbVoice
{
public:
    enum Knob { level, tone, time, mode, outputs };
    enum Mode { room, hall, plate, spring, modulate, plusDelay, shimmer, dynamic };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::stereo : Wiring::mono; }
    static double decayFor (int m, double v) noexcept
    {
        static constexpr double lo[] = { 0.25, 0.8, 0.5, 0.8, 1.0, 0.8, 1.5, 1.5 }, hi[] = { 1.6, 7.0, 4.5, 4.0, 9.0, 6.0, 12.0, 12.0 };
        return expRange (v, lo[m], hi[m]);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        tank.prepare (fs);
        pre.prepare (0.1, fs);
        for (auto& l : echo) l.prepare (0.8, fs);
        for (auto& l : coil) l.prepare (0.12, fs);
        octave.prepare (fs, 0.07);
        octave2.prepare (fs, 0.09);
        play.set (0.006, 0.25, fs);
        reset();
    }
    void reset()
    {
        tank.reset();
        pre.reset();
        for (auto& l : echo) l.reset();
        for (auto& l : coil) l.reset();
        for (auto& f : tops) f.reset();
        for (auto& c : chirp) std::fill (std::begin (c.x), std::end (c.x), 0.0f), std::fill (std::begin (c.y), std::end (c.y), 0.0f);
        octave.reset();
        octave2.reset();
        play.e = 0.0;
        lastL = lastR = 0.0;
        fade = 1.0;
    }
    void set (const Knobs& k, double) noexcept
    {
        const auto wanted = rotaryIndex ((float) k[mode], 8);
        if (wanted != which)
        {
            which = wanted;
            fade = 0.0;
        }
        amount = 0.9 * effectLevel (k[level]);
        seconds = decayFor (which, k[time]);
        static constexpr double size[] = { 0.42, 1.25, 0.75, 0.6, 1.3, 1.1, 1.5, 1.6 }, diffusion[] = { 0.6, 0.62, 0.74, 0.5, 0.65, 0.6, 0.7, 0.68 };
        static constexpr double wobble[] = { 0.03, 0.15, 0.08, 0.05, 1.1, 0.12, 0.4, 0.25 }, top[] = { 0.7, 0.8, 1.5, 0.6, 0.8, 0.8, 0.9, 0.9 };
        const auto t = expRange (k[tone], 1500.0, 11000.0);
        const auto w = (size_t) which;
        tank.set (size[w] * (0.85 + 0.3 * k[time]), seconds, t * top[w], which == dynamic || which == shimmer ? 180.0 : 110.0, wobble[w], which == modulate ? 0.9 : 0.45, diffusion[w]);
        for (auto& f : tops)
            f.setHz (std::min (16000.0, 1.6 * t), fs);
        predelay = (which == room ? 0.004 : which == plate ? 0.001 : 0.004 + 0.04 * k[time]) * fs;
        coilGain = std::pow (10.0, -3.0 * 0.041 / seconds);
    }
    void tick (const double* in, double* out) noexcept
    {
        const auto mono = 0.5 * (in[0] + in[1]);
        pre.write (mono);
        const auto x = pre.linear (predelay + 3.0);
        fade = std::min (1.0, fade + 1.0 / (0.05 * fs));
        double l = 0.0, r = 0.0;
        if (which == spring)
        {
            // two springs: each pass through a coil smears high notes behind low ones, the "drip"
            static constexpr double ms[] = { 33.1, 41.3 };
            double z[2];
            for (int i = 0; i < 2; ++i)
            {
                const auto y = chirp[(size_t) i].tick (coil[(size_t) i].linear (ms[i] * 0.001 * fs));
                coil[(size_t) i].write (0.75 * x - coilGain * y);
                z[i] = y;
            }
            tank.tick (0.25 * z[0], 0.25 * z[1], l, r);
            l = 0.95 * z[0] + 0.25 * z[1] + 0.5 * l;
            r = 0.95 * z[1] + 0.25 * z[0] + 0.5 * r;
        }
        else
        {
            double a = x, b = x;
            if (which == plusDelay)
            {
                const auto e0 = echo[0].linear (0.375 * fs), e1 = echo[1].linear (0.5 * fs);
                echo[0].write (mono + 0.38 * e0);
                echo[1].write (mono + 0.32 * e1);
                a = 0.7 * x + 0.8 * e0;
                b = 0.7 * x + 0.8 * e1;
                tank.tick (a, b, l, r);
                l = l + 0.55 * e0;
                r = r + 0.55 * e1;
            }
            else
            {
                if (which == shimmer)
                {
                    const auto up = octave.tick (0.5 * (lastL + lastR), 2.0), up2 = octave2.tick (0.5 * (lastL - lastR) + 0.3 * x, 2.004);
                    a = 0.75 * x + 0.36 * up;
                    b = 0.75 * x + 0.36 * up2;
                }
                tank.tick (a, b, l, r);
                lastL = lostfound::softLimit (l);
                lastR = lostfound::softLimit (r);
            }
        }
        auto g = amount * fade;
        if (which == dynamic) // steps back while you play, comes forward in the gaps
        {
            const auto e = play.push (mono);
            g *= 1.45 / (1.0 + 11.0 * e);
        }
        out[0] = in[0] + g * tops[0].lowpass (l);
        out[1] = in[1] + g * tops[1].lowpass (r);
    }

private:
    /** 72 stretched all-pass sections: a spring's dispersion. */
    struct Chirp
    {
        static constexpr int n = 72;
        float x[n * 2] {}, y[n * 2] {};
        double tick (double in) noexcept
        {
            auto v = (float) in;
            constexpr float a = 0.58f;
            for (int i = 0; i < n; ++i)
            {
                const auto o = -a * v + x[2 * i + 1] + a * y[2 * i + 1];
                x[2 * i + 1] = x[2 * i];
                x[2 * i] = v;
                y[2 * i + 1] = y[2 * i];
                y[2 * i] = o;
                v = o;
            }
            return v;
        }
    };
    double fs = 48000.0, amount = 0.5, seconds = 2.0, predelay = 100.0, coilGain = 0.7, lastL = 0.0, lastR = 0.0, fade = 1.0;
    int which = -1;
    Tank tank;
    Line pre;
    std::array<Line, 2> echo, coil;
    std::array<Chirp, 2> chirp;
    std::array<ehx::OnePole, 2> tops;
    Heads octave, octave2;
    Follower play;
};

//==============================================================================
class PitchDelayVoice
{
public:
    enum Knob { balance, feedback, fine, mode, syncSwitch, outputs };
    static constexpr int copies = 2;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::spread : Wiring::perSide; }
    static double secondsFor (int m, double v) noexcept { return m == 0 ? expRange (v, 0.03, 0.125) : m == 1 ? expRange (v, 0.125, 0.5) : expRange (v, 0.5, 2.0); }
    static double octavesFor (double v) noexcept { const auto x = 2.0 * v - 1.0; return std::abs (x) < 0.02 ? 0.0 : x; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        line.prepare (2.1, fs);
        heads.prepare (fs, 0.042);
        for (auto& f : in1) f.set (8000.0, 0.7, fs);
        for (auto& f : out1) f.set (8000.0, 0.7, fs);
        reset();
    }
    void reset()
    {
        line.reset();
        heads.reset();
        for (auto& f : in1) f.reset();
        for (auto& f : out1) f.reset();
        z = 0.0;
        seconds = target;
    }
    void set (const Knobs& k, double bpm) noexcept
    {
        which = rotaryIndex ((float) k[mode], 6);
        const auto b = k[balance];
        dry = std::min (1.0, 2.0 * (1.0 - b));
        wet = std::min (1.0, 2.0 * b);
        repeat = (which < 3 ? 0.98 : 0.85) * k[feedback];
        if (which < 3)
        {
            target = secondsFor (which, k[fine]);
            if (k[syncSwitch] >= 0.5)
                target = syncedSeconds (target, bpm, which == 0 ? 0.125 : which == 1 ? 0.5 : 2.0);
        }
        ratio = std::pow (2.0, which == 3 ? octavesFor (k[fine]) : which == 4 ? 1.0 : -1.0);
        split = k[outputs] >= 0.5;
    }
    void tick (const double* in, double* out) noexcept
    {
        const auto x = in[0];
        auto v = in1[1].process (in1[0].process (x)) + repeat * z;
        // 12-bit converters
        v = std::round (std::clamp (v, -2.0, 2.0) * 1024.0) / 1024.0;
        if (which < 3)
        {
            seconds += 2.0e-4 * (target - seconds);
            z = line.read (seconds * fs);
            line.write (v);
            if (wasPitch)
                heads.reset();
            wasPitch = false;
        }
        else
        {
            z = heads.tick (v, ratio);
            wasPitch = true;
        }
        const auto y = out1[1].process (out1[0].process (z));
        out[0] = split ? wet * y : dry * x + wet * y;
        out[1] = split ? dry * x : out[0];
    }

private:
    double fs = 48000.0, dry = 1.0, wet = 1.0, repeat = 0.3, seconds = 0.3, target = 0.3, ratio = 1.0, z = 0.0;
    int which = 1;
    bool split = false, wasPitch = false;
    Line line;
    Heads heads;
    std::array<ehx::TwoPoleLp, 2> in1, out1;
};

//==============================================================================
/** Overtones of everything at once: the sound is split into narrow bands; in each, the wave's angle is
    doubled, tripled or quadrupled, which is one octave, a twelfth or two octaves up. */
class Overtones
{
public:
    static constexpr int bands = 80;
    void prepare (double fs)
    {
        // Each band's input is turned by a fixed angle so that neighbours agree half way between their centres.
        // Otherwise multiplying the angles multiplies their disagreement too, and notes between two bands cancel.
        double turn = 0.0, lastF = 0.0, lastR = 0.0;
        for (int i = 0; i < bands; ++i)
        {
            const auto f = 78.0 * std::pow (2.0, i / 13.5);
            const auto width = 0.62 * f * (std::pow (2.0, 1.0 / 13.5) - 1.0) + 9.0;
            const auto r = std::exp (-twoPi * width / fs), w = twoPi * f / fs;
            if (i > 0)
            {
                auto angle = [fs] (double tone, double centre, double radius) { return -2.0 * std::arg (1.0 - std::polar (radius, twoPi * (centre - tone) / fs)); };
                const auto between = std::sqrt (lastF * f);
                turn += angle (between, lastF, lastR) - angle (between, f, r);
            }
            lastF = f;
            lastR = r;
            pr[i] = (float) (r * std::cos (w));
            pi_[i] = (float) (r * std::sin (w));
            g[i] = (float) (1.0 - r);
            gr[i] = (float) ((1.0 - r) * std::cos (turn));
            gi[i] = (float) ((1.0 - r) * std::sin (turn));
            const auto nyquist = 0.45 * fs;
            two[i] = 2.0 * f < nyquist ? 1.0f : 0.0f;
            three[i] = 3.0 * f < nyquist ? 1.0f : 0.0f;
            four[i] = 4.0 * f < nyquist ? 1.0f : 0.0f;
        }
        reset();
    }
    void reset() noexcept
    {
        for (auto* a : { ar, ai, br, bi })
            std::fill (a, a + bands, 0.0f);
    }
    void tick (float x, float& octave, float& twelfth, float& double_) noexcept
    {
        float s2 = 0.0f, s3 = 0.0f, s4 = 0.0f;
        for (int i = 0; i < bands; ++i)
        {
            const auto r1 = gr[i] * x + pr[i] * ar[i] - pi_[i] * ai[i], i1 = gi[i] * x + pr[i] * ai[i] + pi_[i] * ar[i];
            ar[i] = r1; ai[i] = i1;
            const auto r2 = g[i] * r1 + pr[i] * br[i] - pi_[i] * bi[i], i2 = g[i] * i1 + pr[i] * bi[i] + pi_[i] * br[i];
            br[i] = r2; bi[i] = i2;
            const auto m = std::sqrt (r2 * r2 + i2 * i2) + 1.0e-9f;
            const auto c = r2 / m, s = i2 / m, c2 = c * c - s * s, sn2 = 2.0f * c * s;
            s2 += two[i] * m * c2;
            s3 += three[i] * m * (c2 * c - sn2 * s);
            s4 += four[i] * m * (c2 * c2 - sn2 * sn2);
        }
        octave = s2; twelfth = s3; double_ = s4;
    }

private:
    float pr[bands] {}, pi_[bands] {}, g[bands] {}, gr[bands] {}, gi[bands] {}, two[bands] {}, three[bands] {}, four[bands] {}, ar[bands] {}, ai[bands] {}, br[bands] {}, bi[bands] {};
};

class OvertoneVoice
{
public:
    enum Knob { balance, tone, detune, mode, outputs };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::spread : Wiring::mono; }
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        overtones.prepare (fs);
        for (auto& h : heads) h.prepare (fs, 0.05);
        for (auto& f : high) f.setHz (180.0, fs);
        reset();
    }
    void reset()
    {
        overtones.reset();
        for (auto& h : heads) h.reset();
        for (auto& f : top) f.reset();
        for (auto& f : high) f.reset();
        phase = 0.0;
    }
    void set (const Knobs& k, double) noexcept
    {
        dry = std::min (1.0, 2.0 * (1.0 - k[balance]));
        wet = std::min (1.0, 2.0 * k[balance]);
        for (auto& f : top) f.setHz (expRange (k[tone], 900.0, 14000.0), fs);
        cents = 28.0 * k[detune] * k[detune] + 1.0 * k[detune];
        thick = std::min (1.0, 4.0 * k[detune]);
        which = rotaryIndex ((float) k[mode], 3);
        wide = k[outputs] >= 0.5;
    }
    void tick (const double* in, double* out) noexcept
    {
        float o = 0, t = 0, q = 0;
        overtones.tick ((float) in[0], o, t, q);
        // 1: an octave. 2: the octave with a twelfth, like organ drawbars. 3: up to two octaves, with some of your note
        const double y = 1.1 * (which == 0 ? 1.0 * o : which == 1 ? 0.85 * o + 0.55 * t : 0.8 * o + 0.35 * t + 0.6 * q) + (which == 2 ? 0.3 * in[0] : 0.0);
        phase += 0.6 / fs;
        phase -= std::floor (phase);
        const auto c = cents * (1.0 + 0.25 * std::sin (twoPi * phase));
        const auto a = heads[0].tick (y, std::pow (2.0, c / 1200.0)), b = heads[1].tick (y, std::pow (2.0, -c / 1200.0));
        const double w[2] { y * (1.0 - 0.35 * thick) + thick * (wide ? 0.95 * a : 0.55 * (a + b)), y * (1.0 - 0.35 * thick) + thick * (wide ? 0.95 * b : 0.55 * (a + b)) };
        for (int i = 0; i < 2; ++i)
            out[i] = dry * in[0] + 0.8 * wet * top[(size_t) i].lowpass (high[(size_t) i].highpass (w[i]));
    }

private:
    double fs = 48000.0, dry = 1.0, wet = 1.0, cents = 5.0, thick = 0.5, phase = 0.0;
    int which = 0;
    bool wide = false;
    Overtones overtones;
    std::array<Heads, 2> heads;
    std::array<ehx::OnePole, 2> top, high;
};

//==============================================================================
class FeedbackerVoice
{
public:
    enum Knob { level, tone, dist, overtone, hold };
    static constexpr int copies = 2;
    static Wiring wiring (const KnobValues&) { return Wiring::perSide; }
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        circuit.prepare (fs, DistParts { 2.2e3, 470e-12, 47e-9, 15e-9, 22e-9, 2.2e3, 100e-9, 5.6e3 });
        tracker.prepare (fs);
        reset();
    }
    void reset()
    {
        circuit.reset();
        tracker.reset();
        grow = phase = wobble = 0.0;
        hz = 0.0;
        listening = 0;
    }
    void set (const Knobs& k, double) noexcept
    {
        circuit.set (k[tone], k[level], k[dist]);
        volume = k[level];
        high = k[overtone];
        const bool now = k[hold] >= 0.5;
        if (now && ! held)
            listening = (int) (0.12 * fs); // settle on the note first
        held = now;
    }
    void tick (const double* in, double* out) noexcept
    {
        tracker.push (in[0]);
        const auto period = tracker.period();
        if ((listening > 0 || (held && hz <= 0.0) || ! held) && period > 0.0)
        {
            const auto f = fs / period;
            hz += (hz <= 0.0 || std::abs (f / hz - 1.0) > 0.03 ? 1.0 : 0.002) * (f - hz);
        }
        if (listening > 0)
            --listening;
        const bool sing = held && listening == 0 && hz > 0.0;
        grow = std::clamp (grow + (sing ? 1.0 / (0.7 * fs) : -1.0 / (0.12 * fs)), 0.0, 1.0);
        wobble += 4.6 / fs;
        wobble -= std::floor (wobble);
        phase += hz * (1.0 + 0.0018 * grow * std::sin (twoPi * wobble)) / fs;
        phase -= std::floor (phase);
        const auto one = std::sin (twoPi * phase), two = std::sin (2.0 * twoPi * phase);
        const auto sound = std::cos (0.5 * pi * high) * std::tanh (1.6 * one) * 0.95 + std::sin (0.5 * pi * high) * two;
        const auto g = grow * grow * (3.0 - 2.0 * grow);
        // the feedback takes over from the note, as a howling amp does
        out[0] = out[1] = (1.0 - 0.55 * g) * circuit.process (in[0]) + 0.42 * volume * g * sound;
    }
    double light (int) const noexcept { return grow; }
    double trackedHz() const noexcept { return hz; }

private:
    double fs = 192000.0, volume = 0.5, high = 0.3, grow = 0.0, phase = 0.0, wobble = 0.0, hz = 0.0;
    int listening = 0;
    bool held = false;
    DistCircuit circuit;
    pe::whammy::PitchTracker tracker;
};

class MetalizerVoice
{
public:
    enum Knob { level, tone, drive, mode, outputs };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::spread : Wiring::mono; }
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        circuit.prepare (fs, DistParts { 1.5e3, 250e-12, 33e-9, 15e-9, 15e-9, 1.5e3, 150e-9, 8.2e3 });
        for (auto& f : shape) f.reset();
        shape[0].peak (115.0, 1.1, 5.0, fs);
        shape[1].peak (620.0, 0.8, -7.0, fs);
        shape[2].lowPass (6800.0, 0.8, fs);
        line.prepare (0.06, fs);
        digital.setHz (7500.0, fs);
        reset();
    }
    void reset()
    {
        circuit.reset();
        for (auto& f : shape) f.reset();
        line.reset();
        digital.reset();
        phase = 0.0;
    }
    void set (const Knobs& k, double) noexcept
    {
        circuit.set (k[tone], k[level], k[drive]);
        which = rotaryIndex ((float) k[mode], 6);
        split = k[outputs] >= 0.5;
    }
    void tick (const double* in, double* out) noexcept
    {
        auto y = circuit.process (in[0]);
        for (auto& f : shape)
            y = f.process (0, y);
        line.write (y);
        phase += (which == 5 ? 0.75 : 0.5) / fs;
        phase -= std::floor (phase);
        static constexpr double ms[] = { 0.0, 13.0, 23.0, 38.0, 7.5, 9.5 }, swing[] = { 0.0, 0.0, 0.0, 0.0, 1.1, 3.0 };
        want += 2.0e-4 * (ms[which] - want);
        const auto z = digital.lowpass (line.read ((want + swing[which] * triangle (phase)) * 0.001 * fs));
        const auto both = which == 0 ? y : 0.72 * (y + 0.9 * z);
        // TYPE 2: the distortion alone on the left, with its double on the right
        out[0] = split ? y : both;
        out[1] = both;
    }

private:
    double fs = 192000.0, phase = 0.0, want = 13.0;
    int which = 0;
    bool split = false;
    DistCircuit circuit;
    std::array<reel::Biquad, 3> shape;
    Line line;
    ehx::OnePole digital;
};
} // namespace boss

//==============================================================================
class BossTE2 final : public boss::Fx<boss::TeraVoice>
{
public:
    BossTE2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bosste2", "TE-2 Tera Echo", 0xffe9ecee, 0xff17a2b4,
                                     { boss::knob ("E.Level", 0.55f), boss::knob ("Tone", 0.5f), boss::knob ("Feedback", 0.45f),
                                       boss::mapped ("S-Time", 0.5f, [] (float v) { return boss::msText (1000.0 * boss::TeraVoice::secondsFor (v)); }), boss::output (true), mf::stomp ("Hold", true) }),
                         { "Volume of the effect", "Darker or brighter", "How slowly it dies away", "Spread time: how long the echoes spread out", "MONO: the same on both sides. ST: spreads left and right",
                           "Freezes the sound for as long as you hold it" });
    }
};

class BossDD8 final : public boss::Fx<boss::DigitalDelayVoice>
{
public:
    BossDD8() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        KnobSpec out = ff::threeWay ("Output", 0.5f, { "MONO", "ST", "PAN" });
        return withHelp (boss::info ("bossdd8", "DD-8 Digital Delay", 0xffdcd3b8, 0xff1d2766,
                                     { boss::knob ("E.Level", 0.55f), boss::knob ("Feedback", 0.35f),
                                       boss::mapped ("Time", 0.8f, [] (float v) { return boss::msText (1000.0 * boss::DigitalDelayVoice::secondsFor (0, v)); }),
                                       mf::selector ("Mode", 0, { "Standard", "Analog", "Tape", "Warm", "Reverse", "+RV", "Shim", "Mod", "Warp", "GLT", "Loop" }),
                                       boss::sync(), out, mf::stomp ("Pedal", true) }),
                         { "Volume of the echoes: as loud as you at 3 o'clock", "How many echoes. In GLT: how deep the effect is",
                           "Delay time, 20 to 800 ms (REVERSE 0.3 to 5 s, SHIM 200 to 800 ms, GLT 10 to 400 ms)",
                           "Ten delays and a looper", "SYNC: the nearest note length in Logic's tempo", "MONO: the same on both sides. ST: a wide stereo. PAN: echoes that cross from side to side",
                           "GLT: stutters while held. LOOP: press to record, play, overdub; twice quickly stops, hold 2 s erases. Other modes: hold for TWIST" });
    }
};

class BossRV6 final : public boss::Fx<boss::ReverbVoice>
{
public:
    BossRV6() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossrv6", "RV-6 Reverb", 0xff3c3a39, 0xffd8dadc,
                                     { boss::knob ("E.Level", 0.45f), boss::knob ("Tone", 0.5f), boss::knob ("Time", 0.45f),
                                       mf::selector ("Mode", 1, { "Room", "Hall", "Plate", "Spring", "Modulate", "+Delay", "Shimmer", "Dynamic" }), boss::output (true) }),
                         { "Volume of the reverb", "Darker or brighter", "How long it lasts", "SHIMMER adds an octave above. DYNAMIC steps back while you play. +DELAY adds echoes", "MONO: the same on both sides. ST: spreads left and right" });
    }
};

class BossPS2 final : public boss::Fx<boss::PitchDelayVoice>
{
public:
    BossPS2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossps2", "PS-2 Pitch Shifter/Delay", 0xff34608f, 0xffc6ccd2,
                                     { boss::knob ("Balance", 0.45f), boss::knob ("F.Back", 0.25f),
                                       KnobSpec { "Fine/Manual", 0.7f, [] (float v) { return boss::dial (v) + " (mode 4: " + juce::String (12.0 * boss::PitchDelayVoice::octavesFor (v), 1) + " semitones)"; } },
                                       mf::selector ("Mode", 1, { "Delay 125 ms", "Delay 500 ms", "Delay 2 s", "Pitch, manual", "Pitch +1 oct", "Pitch -1 oct" }),
                                       boss::sync(), ff::twoWay ("Output", 0.0f, "MIX", "SPLIT") }),
                         { "Dry on the left, effect on the right, both at noon", "Delay: how many echoes. Pitch: feeds the shifted note back, climbing or falling",
                           "Delay: the time within the mode's range. Mode 4: the pitch, an octave either way, none at noon", "1 to 3: delays. 4: pitch set by FINE/MANUAL. 5: an octave up. 6: an octave down",
                           "SYNC: delay time to the nearest note length in Logic's tempo", "SPLIT: effect left, dry right" });
    }
};

class BossMO2 final : public boss::Fx<boss::OvertoneVoice>
{
public:
    BossMO2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossmo2", "MO-2 Multi Overtone", 0xff8fb4d2, 0xff2b2f6b,
                                     { boss::knob ("Balance", 0.45f), boss::knob ("Tone", 0.55f), boss::knob ("Detune", 0.4f), mf::selector ("Mode", 0, { "1", "2", "3" }), boss::output (true) }),
                         { "Dry on the left, overtones on the right", "Darker or brighter overtones", "Thickens them like a twelve-string", "Which overtones: more, and higher, from 1 to 3",
                           "MONO: the same on both sides. ST: the detuned halves left and right" });
    }
};

class BossDF2 final : public boss::Fx<boss::FeedbackerVoice, 2>
{
public:
    BossDF2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossdf2", "DF-2 Super Feedbacker", 0xffe39a2f, 0xff17130d,
                                     { boss::knob ("Level", 0.5f), boss::knob ("Tone", 0.4f), boss::knob ("Dist", 0.6f), boss::knob ("Overtone", 0.4f), mf::stomp ("Feedback", true) }),
                         { "Volume", "Left: softer and fuller. Right: more bite", "How much distortion", "The feedback's pitch: the note itself, fading to an octave above",
                           "Play one note, then hold this: feedback swells up and sings until you let go" });
    }
};

class BossMZ2 final : public boss::Fx<boss::MetalizerVoice, 2>
{
public:
    BossMZ2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossmz2", "MZ-2 Digital Metalizer", 0xff1b1b1d, 0xffe0332c,
                                     { boss::knob ("Level", 0.7f), boss::knob ("Tone", 0.5f), boss::knob ("Drive", 0.65f),
                                       mf::selector ("Mode", 1, { "Single", "Doubling I", "Doubling II", "Doubling III", "Chorus I", "Chorus II" }), boss::output (false) }),
                         { "Volume", "Lows to highs", "How much distortion", "SINGLE: distortion alone. DOUBLING: a second guitar just behind, further each step. CHORUS: gentle or deep",
                           "MONO: the same on both sides. ST: distortion left, distortion with its double right" });
    }
};
} // namespace pe
