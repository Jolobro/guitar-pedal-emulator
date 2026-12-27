#pragma once

// Boss's bucket-brigade pedals: CE-2 Chorus, VB-2 Vibrato, DC-2 Dimension C, DM-2 Delay, each with
// its Waza Craft switch.
//
//   CE-2  every value from ElectroSmash's redrawn schematic: emphasis, both Sallen-Key filters, the mixer,
//         the triangle LFO (0.32 to 3.6 Hz) and the clock (47p charged through 150k from a voltage the LFO
//         moves; one 1024-stage MN3007), which puts the delay at 3.5 to 6 ms with DEPTH up.
//   VB-2  no schematic found. Same delay path as its sibling the CE-2 without the dry signal. Guessed: RATE
//         1.5 to 11 Hz, +-1.4 ms of swing, a sine-like LFO, RISE TIME up to 4 s.
//   DC-2  Aion FX's Blueshift schematic (a DC-2): compander, two MN3207s swept in opposite directions, the
//         cross-feed between the outputs, the low-passed dry. LFO 0.32 or 0.66 Hz and the depths per button
//         follow from its resistors; 4.3 ms centre delay from the clock's (transistor drop assumed 0.6 V).
//   DM-2  madbean's Aquababy schematic (a DM-2): compander, filters, feedback into the compressor,
//         4096-stage MN3005, 20 to 300 ms. The filters peak 7.5 dB at 1.9 kHz, which I take to make up for the
//         chip's own treble loss, so that loss is added (one pole at 1.1 kHz, guessed to flatten it).
//
// Custom modes, from Boss's descriptions, not from circuits:
//   CE-2W  its switch has two: CHO and VIB, the CE-1. They use this board's CE-1 oscillators and clock.
//   VB-2W  "a new vibrato sound with unique filter wave": the vibrato with a filter swept by the same LFO.
//   DC-2W  "SDD-320", the rack Dimension D: longer, cleaner lines and wider filters (values guessed).
//   DM-2W  up to 800 ms and cleaner (wider filters, more headroom; amounts guessed).

#include "BossCE1.h" // the CE-1's LFO and clock
#include "BossParts.h"
#include "CircuitSolver.h"

namespace pe
{
namespace boss
{
using cs::Circuit;

/** Buckets: they round off loud signals, and hiss a little. */
inline double bucketClip (double v, double limit) noexcept
{
    const auto u = v / limit, u2 = u * u;
    return v / std::sqrt (std::sqrt (1.0 + u2 * u2));
}

struct Hiss
{
    std::uint32_t s = 22222u;
    double next (double level) noexcept { s = s * 1664525u + 1013904223u; return level * ((double) (s >> 8) / 8388608.0 - 1.0); }
};

/** Three RC poles round an emitter follower. Returns the output node. */
inline int sallenKey3 (Circuit& c, int in, double c1, double c2, double c3, int* ids = nullptr)
{
    const auto a = c.node(), b = c.node(), d = c.node(), o = c.node();
    c.resistor (in, a, 10e3);
    const auto i1 = c.capacitor (a, Circuit::gnd, c1);
    c.resistor (a, b, 10e3);
    const auto i2 = c.capacitor (b, o, c2);
    c.resistor (b, d, 10e3);
    const auto i3 = c.capacitor (d, Circuit::gnd, c3);
    c.vcvs (o, Circuit::gnd, d, Circuit::gnd, 0.99);
    if (ids != nullptr) { ids[0] = i1; ids[1] = i2; ids[2] = i3; }
    return o;
}

/** Input to the pre-emphasised signal (inverted): 47k || (6n8 + 10k) into 47k || 100p. */
inline int emphasis (Circuit& c, int in, double cap = 6.8e-9, double feedback = 47e3)
{
    const auto s = c.node(), m = c.node(), o = c.node();
    c.resistor (in, m, 47e3);
    c.capacitor (in, s, cap);
    c.resistor (s, m, 10e3);
    c.resistor (m, o, feedback);
    c.capacitor (m, o, 100e-12);
    c.vcvs (o, Circuit::gnd, Circuit::gnd, m, 1e6);
    return o;
}

/** The output mixer with matching de-emphasis: sums into the returned node; `out` is its output. */
inline int mixer (Circuit& c, int& out, double cap = 6.8e-9, double small = 100e-12)
{
    const auto m = c.node(), s = c.node();
    out = c.node();
    c.resistor (m, out, 47e3);
    c.capacitor (m, out, small);
    c.capacitor (m, s, cap);
    c.resistor (s, out, 10e3);
    c.vcvs (out, Circuit::gnd, Circuit::gnd, m, 1e6);
    return m;
}

//==============================================================================
/** The CE-2's signal path; the VB-2 uses it too. */
class ChorusPath
{
public:
    void prepare (double fs)
    {
        front = {}; back = {};
        {
            const auto in = front.node(), pre = emphasis (front, in), x = front.node();
            source = front.voltageSource (in);
            front.capacitor (pre, x, 33e-9);          // C5
            front.resistor (x, Circuit::gnd, 100e3);  // R8
            const auto o = sallenKey3 (front, x, 3.3e-9, 8.2e-9, 470e-12);
            preOut = front.addProbe (pre);
            toLine = front.addProbe (o);
            front.prepare (fs);
        }
        {
            const auto dry = back.node(), wet = back.node(), x = back.node(), n = back.node(), n2 = back.node();
            dryIn = back.voltageSource (dry);
            wetIn = back.voltageSource (wet);
            back.capacitor (wet, x, 33e-9);           // C10
            back.resistor (x, Circuit::gnd, 330e3);   // R15
            const auto o = sallenKey3 (back, x, 3.3e-9, 8.2e-9, 470e-12);
            back.capacitor (o, n, 33e-9);             // C14
            back.resistor (n, Circuit::gnd, 1e6);     // R20
            back.resistor (n, n2, 100.0);
            int out = 0;
            const auto sum = mixer (back, out);
            back.resistor (n2, sum, 47e3);            // R22
            back.resistor (dry, sum, 47e3);           // R21
            result = back.addProbe (out);
            back.prepare (fs);
        }
        line.prepare (0.03, fs);
    }
    void reset() { front.reset(); back.reset(); line.reset(); }
    double tick (double x, double delaySamples, double dryLevel, double wetLevel) noexcept
    {
        front.setSource (source, x);
        front.process();
        line.write (bucketClip (front.probe (toLine), 1.9) + hiss.next (2.0e-4));
        back.setSource (dryIn, dryLevel * front.probe (preOut));
        back.setSource (wetIn, wetLevel * 0.95 * line.read (delaySamples));
        back.process();
        return back.probe (result);
    }

private:
    Circuit front, back;
    int source = 0, preOut = 0, toLine = 0, dryIn = 0, wetIn = 0, result = 0;
    Line line;
    Hiss hiss;
};

inline double ce2Hz (double rate) noexcept { return 10.0 * (0.1 + rate) / 1.1 / (4.0 * 33.0 / 47.0); }
/** Seconds of delay for the LFO's voltage at the DEPTH wiper (4.5 V in the middle). */
inline double ce2Delay (double volts) noexcept
{
    const auto start = std::clamp (0.5 * (volts - 0.6) - 0.6, 0.0, 4.2);
    return 1024.0 * (150e3 * 47e-12 * std::log ((9.0 - start) / 4.5) + 1.0e-6);
}

class ChorusVoice
{
public:
    enum Knob { rate, depth, wazaSwitch, outputs };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::spread : Wiring::mono; }
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        path.prepare (fs);
        lag = glideFor (220e3 * 10e-9, fs);
        fade = glideFor (0.01, fs);
        reset();
    }
    void reset()
    {
        path.reset();
        lfo.reset();
        clock.reset();
        phase = 0.0;
        volts = 4.5;
        old = seconds = target = mode == 0 ? 0.0048 : clock.delaySeconds();
        dry = mode == 2 ? 0.0 : 1.0;
        countdown = 0;
    }
    void set (const Knobs& k, double) noexcept
    {
        hz = ce2Hz (k[rate]);
        rateKnob = k[rate];
        depthKnob = k[depth];
        mode = juce::jlimit (0, 2, juce::roundToInt (2.0 * k[wazaSwitch]));
        split = k[outputs] >= 0.5;
    }
    void tick (const double* in, double* out) noexcept
    {
        double delay;
        if (mode == 0)
        {
            phase += hz / fs;
            phase -= std::floor (phase);
            volts += lag * (4.5 + 2.6 * depthKnob * triangle (phase) - volts); // R35 / C21
            delay = ce2Delay (volts);
        }
        else
        {
            if (countdown-- <= 0)
            {
                countdown = 7;
                const auto dt = 8.0 / fs;
                const bool vib = mode == 2;
                lfo.step (dt, vib, rateKnob, ce1::Lfo::ratePot (rateKnob));
                clock.step (dt, vib ? lfo.y : lfo.y * (0.2 + 0.8 * depthKnob), vib, depthKnob);
                old = target;
                target = clock.delaySeconds();
            }
            delay = old + (target - old) * (8 - countdown) / 8.0;
        }
        seconds += (std::abs (delay - seconds) > 0.0004 ? 0.02 : 1.0) * (delay - seconds); // no click when the mode changes
        // one jack: the mix. Two: the CE-2 chorus beside the dry guitar, or the CE-1's dry beside wet
        dry += fade * ((mode == 2 || (split && mode == 1) ? 0.0 : 1.0) - dry);
        const auto y = path.tick (in[0], seconds * fs, dry, 1.0);
        const auto alone = 1.0 + 0.6 * (1.0 - dry); // without the dry beside it
        out[0] = split && mode == 1 ? in[0] : alone * y;
        out[1] = split && mode == 0 ? in[0] : alone * y;
    }
    double delayMs() const noexcept { return 1000.0 * seconds; }

private:
    ChorusPath path;
    ce1::Lfo lfo;
    ce1::Clock clock;
    double fs = 96000.0, phase = 0.0, hz = 1.0, rateKnob = 0.5, depthKnob = 0.5, volts = 4.5, lag = 0.01, fade = 0.01;
    double seconds = 0.005, old = 0.005, target = 0.005, dry = 1.0;
    int mode = 0, countdown = 0;
    bool split = false;
};

//==============================================================================
class VibratoVoice
{
public:
    enum Knob { rate, depth, rise, mode, wazaSwitch, hold };
    enum Mode { unlatch, bypass, latch };
    static constexpr int copies = 2;
    static Wiring wiring (const KnobValues&) { return Wiring::perSide; }
    static double hzFor (double v) noexcept { return expRange (v, 1.5, 11.0); }
    static double riseSeconds (double v) noexcept { return 0.02 + 4.0 * v * v; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        path.prepare (fs);
        reset();
    }
    void reset()
    {
        path.reset();
        phase = 0.0;
        ramp = 0.0;
        on = true;
        wasDown = down;
        through = 1.0;
        s1 = s2 = 0.0;
    }
    void set (const Knobs& k, double) noexcept
    {
        hz = hzFor (k[rate]);
        amount = k[depth];
        step = 1.0 / (riseSeconds (k[rise]) * fs);
        which = rotaryIndex ((float) k[mode], 3);
        custom = k[wazaSwitch] >= 0.5;
        down = k[hold] >= 0.5;
        if (down && ! wasDown)
            on = ! on;
        wasDown = down;
    }
    void tick (const double* in, double* out) noexcept
    {
        const bool active = which == unlatch ? down : on;
        ramp = active ? std::min (1.0, ramp + step) : std::max (0.0, ramp - 1.0 / (0.06 * fs));
        phase += hz / fs;
        phase -= std::floor (phase);
        const auto t = triangle (phase);
        const auto wave = 1.5 * t * (1.0 - t * t / 3.0); // a triangle rounded towards a sine
        const auto swing = 1.4 * std::min (1.0, 5.0 / hz) * amount * ramp;
        auto y = 1.6 * path.tick (in[0], (5.0 + swing * wave) * 0.001 * fs, 0.0, 1.0); // (made up to about the dry level)
        if (custom)
        {
            // the filter wave: a low-pass with a peak, opening and closing with the pitch
            const auto f = std::tan (pi * std::min (0.4 * fs, expRange (0.5 - 0.5 * wave * (0.35 + 0.65 * amount) * ramp, 350.0, 3800.0)) / fs);
            const auto r = 1.0 / 1.6;
            const auto hp = (y - (r + f) * s1 - s2) / (1.0 + f * (r + f));
            const auto bp = f * hp + s1;
            s1 = f * hp + bp;
            const auto lp = f * bp + s2;
            s2 = f * bp + lp;
            y += ramp * (lp + 0.4 * bp - y);
        }
        // BYPASS mode leaves the buckets when the effect is off; the other two stay in them
        through += 0.002 * ((which == bypass && ! active && ramp <= 0.0 ? 0.0 : 1.0) - through);
        out[0] = out[1] = in[0] + through * (y - in[0]);
    }
    double light (int) const noexcept { return ramp > 0.0 ? 0.25 + 0.75 * ramp : 0.0; }
    double depthNow() const noexcept { return ramp; }

private:
    ChorusPath path;
    double fs = 96000.0, phase = 0.0, hz = 5.0, amount = 0.5, step = 0.001, ramp = 0.0, through = 1.0, s1 = 0.0, s2 = 0.0;
    int which = latch;
    bool custom = false, on = true, down = false, wasDown = false;
};

//==============================================================================
/** Half of an NE570: the averaged signal sets the gain. Unity at 0.7 V. */
struct Compander
{
    double e = 0.0, k = 0.01;
    void prepare (double cap, double fs) noexcept { k = glideFor (10e3 * cap, fs); }
    void reset() noexcept { e = 0.0; }
    double compress (double x) noexcept
    {
        const auto y = x * std::min (30.0, 0.7 / std::max (e, 1e-3));
        e += k * (std::abs (std::clamp (y, -3.0, 3.0)) - e);
        return std::clamp (y, -3.6, 3.6); // the chip's own output swing
    }
    double expand (double x) noexcept
    {
        e += k * (std::abs (x) - e);
        return x * e / 0.7;
    }
};

class DimensionVoice
{
public:
    enum Knob { button, wazaSwitch, outputs };
    static constexpr int copies = 1;
    static Wiring wiring (const KnobValues& k) { return k[outputs] >= 0.5f ? Wiring::spread : Wiring::mono; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        front = {}; mix = {};
        {
            const auto in = front.node(), pre = emphasis (front, in, 4.7e-9, 33e3);
            source = front.voltageSource (in);
            preOut = front.addProbe (pre);
            front.prepare (fs);
        }
        filter (before, beforeIn, beforeOut, 1e-6, 100e3);
        filter (afterA, aIn, aOut, 22e-9, 340e3);
        filter (afterB, bIn, bOut, 22e-9, 340e3);
        {
            const auto dry = mix.node(), wa = mix.node(), wb = mix.node();
            dryIn = mix.voltageSource (dry);
            wetA = mix.voltageSource (wa);
            wetB = mix.voltageSource (wb);
            int outA = 0, outB = 0;
            const auto a = mixer (mix, outA, 4.7e-9, 47e-12), b = mixer (mix, outB, 4.7e-9, 47e-12);
            mix.resistor (dry, a, 33e3);              // R71
            mix.resistor (dry, b, 33e3);              // R92
            const auto low = mix.node(), buf = mix.node();
            mix.resistor (dry, low, 68e3);            // R12
            mix.capacitor (low, Circuit::gnd, 22e-9); // C11
            mix.vcvs (buf, Circuit::gnd, low, Circuit::gnd, 0.99);
            mix.resistor (buf, a, 220e3);             // R87
            mix.resistor (buf, b, 220e3);             // R88
            const auto x1 = mix.node(), x2 = mix.node(), x3 = mix.node(), x4 = mix.node();
            mix.capacitor (wa, x1, 18e-9);            // C59
            mix.resistor (x1, a, 47e3);               // R82
            mix.capacitor (wb, x2, 18e-9);            // C60
            mix.resistor (x2, b, 47e3);               // R85
            mix.capacitor (wb, x3, 18e-9);            // C62: Q3 adds the other line when only one jack is used
            q3 = mix.resistor (x3, x4, 1e8);
            mix.resistor (x4, a, 39e3);               // R86
            cross (outB, a);
            cross (outA, b);
            left = mix.addProbe (outA);
            right = mix.addProbe (outB);
            mix.prepare (fs);
        }
        squeeze.prepare (0.47e-6, fs);
        openA.prepare (0.47e-6, fs);
        openB.prepare (0.47e-6, fs);
        lineA.prepare (0.03, fs);
        lineB.prepare (0.03, fs);
        reset();
    }
    void reset()
    {
        for (Circuit* c : std::initializer_list<Circuit*> { &front, &before, &afterA, &afterB, &mix })
            c->reset();
        squeeze.reset(); openA.reset(); openB.reset();
        lineA.reset(); lineB.reset();
        phase = 0.0;
        centreNow = centre;
        depthNow = depth;
    }
    void set (const Knobs& k, double) noexcept
    {
        const auto mode = rotaryIndex ((float) k[button], 4);
        const bool rack = k[wazaSwitch] >= 0.5;
        hz = mode < 2 ? 0.316 : 0.656;
        static constexpr double gains[] = { 0.855, 1.424, 0.870, 0.887 };
        depth = 0.9 * gains[mode] / 3.45 * (rack ? 0.85 : 1.0);
        centre = rack ? 0.0056 : 0.0043;
        limit = rack ? 3.2 : 1.5;
        mix.setResistance (q3, k[outputs] >= 0.5 ? 1e8 : 150.0);
        if (rack != wide)
        {
            wide = rack;
            for (auto* f : { &before, &afterA, &afterB })
                f->change (rack ? 0.7 : 1.0);
        }
    }
    void tick (const double* in, double* out) noexcept
    {
        phase += hz / fs;
        phase -= std::floor (phase);
        centreNow += 1e-4 * (centre - centreNow);
        depthNow += 1e-4 * (depth - depthNow);
        const auto t = depthNow * triangle (phase);
        front.setSource (source, in[0]);
        front.process();
        const auto dry = front.probe (preOut);
        before.setSource (beforeIn, squeeze.compress (dry));
        before.process();
        const auto v = bucketClip (before.probe (beforeOut), limit);
        lineA.write (v + hiss.next (4.0e-4));
        lineB.write (v + hiss.next (4.0e-4));
        afterA.setSource (aIn, 0.95 * lineA.read (centreNow * (1.0 + t) * fs));
        afterB.setSource (bIn, 0.95 * lineB.read (centreNow * (1.0 - t) * fs));
        afterA.process();
        afterB.process();
        mix.setSource (dryIn, dry);
        mix.setSource (wetA, openA.expand (afterA.probe (aOut)));
        mix.setSource (wetB, openB.expand (afterB.probe (bOut)));
        mix.process();
        out[0] = mix.probe (left);
        out[1] = mix.probe (right);
    }

private:
    struct Filter : Circuit
    {
        int ids[3] {};
        void change (double scale) noexcept
        {
            static constexpr double c[] = { 470e-12, 1.8e-9, 220e-12 };
            for (int i = 0; i < 3; ++i)
                setCapacitance (ids[i], c[i] * scale);
        }
    };
    void filter (Filter& f, int& in, int& out, double coupling, double r)
    {
        f = {};
        const auto s = f.node(), x = f.node();
        in = f.voltageSource (s);
        f.capacitor (s, x, coupling);
        f.resistor (x, Circuit::gnd, r);
        out = f.addProbe (sallenKey3 (f, x, 470e-12, 1.8e-9, 220e-12, f.ids));
        f.prepare (fs);
    }
    /** What each output hears of the other, upside down. */
    void cross (int from, int into)
    {
        const auto x = mix.node(), y = mix.node();
        mix.capacitor (from, x, 3.3e-9);
        mix.resistor (x, into, 180e3);
        mix.capacitor (x, y, 1.2e-9);
        mix.resistor (y, into, 33e3);
    }
    double fs = 96000.0, phase = 0.0, hz = 0.3, depth = 0.2, depthNow = 0.2, centre = 0.0043, centreNow = 0.0043, limit = 1.5;
    bool wide = false;
    Circuit front, mix;
    Filter before, afterA, afterB;
    int source = 0, preOut = 0, beforeIn = 0, beforeOut = 0, aIn = 0, aOut = 0, bIn = 0, bOut = 0;
    int dryIn = 0, wetA = 0, wetB = 0, q3 = 0, left = 0, right = 0;
    Compander squeeze, openA, openB;
    Line lineA, lineB;
    Hiss hiss;
};

//==============================================================================
class DelayVoice
{
public:
    enum Knob { repeatRate, echo, intensity, wazaSwitch, syncSwitch };
    static constexpr int copies = 2;
    static Wiring wiring (const KnobValues&) { return Wiring::perSide; }
    /** RATE is a speed: clockwise is shorter. The clock's period follows the pot's resistance. */
    static double secondsFor (double v, bool custom) noexcept { return 0.020 + (custom ? 0.780 : 0.280) * (1.0 - v); }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        front = {}; aa = {}; rec = {}; mix = {};
        {
            const auto in = front.node(), pre = emphasis (front, in);
            source = front.voltageSource (in);
            preOut = front.addProbe (pre);
            front.prepare (fs);
        }
        {
            const auto in = aa.node();
            aaIn = aa.voltageSource (in);
            aaOut = aa.addProbe (sallenKey3 (aa, in, 6.8e-9, 82e-9, 330e-12, aaCaps)); // C13-C15
            aa.prepare (fs);
        }
        {
            const auto in = rec.node();
            recIn = rec.voltageSource (in);
            const auto x = sallenKey3 (rec, in, 2.2e-9, 33e-9, 1e-9, recCaps); // C18-C20
            const auto a = rec.node(), b = rec.node(), o = rec.node();
            rec.resistor (x, a, 10e3);
            recCaps[3] = rec.capacitor (a, o, 39e-9);              // C21
            rec.resistor (a, b, 10e3);
            recCaps[4] = rec.capacitor (b, Circuit::gnd, 330e-12); // C22
            rec.vcvs (o, Circuit::gnd, b, Circuit::gnd, 0.99);
            recOut = rec.addProbe (o);
            rec.prepare (fs);
        }
        {
            const auto dry = mix.node(), wet = mix.node(), w = mix.node(), x = mix.node();
            dryIn = mix.voltageSource (dry);
            wetIn = mix.voltageSource (wet);
            int out = 0;
            const auto sum = mixer (mix, out);
            mix.resistor (dry, sum, 47e3);            // R8
            potTop = mix.resistor (wet, w, 25e3);     // ECHO
            potBottom = mix.resistor (w, Circuit::gnd, 25e3);
            mix.capacitor (w, x, 1e-6);               // C27
            mix.resistor (x, sum, 47e3);              // R29
            result = mix.addProbe (out);
            mix.prepare (fs);
        }
        squeeze.prepare (220e-9, fs);
        open.prepare (220e-9, fs);
        buckets.prepare (fs, 0.85);
        hp = glideFor (100e-9 * 34e3, fs);
        reset();
    }
    void reset()
    {
        for (auto* c : { &front, &aa, &rec, &mix })
            c->reset();
        squeeze.reset(); open.reset();
        buckets.reset();
        loss.reset();
        z = low = 0.0;
        seconds = target;
    }
    void set (const Knobs& k, double bpm) noexcept
    {
        const bool custom = k[wazaSwitch] >= 0.5;
        target = secondsFor (k[repeatRate], custom);
        if (k[syncSwitch] >= 0.5)
            target = syncedSeconds (target, bpm, custom ? 0.8 : 0.3);
        // INTENSITY's far end is past the point where the echoes feed themselves
        feedback = 1.12 * k[intensity];
        loss.setHz (custom ? 1700.0 : 1100.0, fs);
        limit = custom ? 2.6 : 1.35;
        const auto e = std::clamp (k[echo], 0.0, 1.0);
        mix.setResistance (potTop, std::max (5.0, 50e3 * (1.0 - e)));
        mix.setResistance (potBottom, std::max (5.0, 50e3 * e));
        if (custom != clean)
        {
            clean = custom;
            const auto s = custom ? 0.68 : 1.0;
            static constexpr double a[] = { 6.8e-9, 82e-9, 330e-12 }, r[] = { 2.2e-9, 33e-9, 1e-9, 39e-9, 330e-12 };
            for (int i = 0; i < 3; ++i) aa.setCapacitance (aaCaps[i], s * a[i]);
            for (int i = 0; i < 5; ++i) rec.setCapacitance (recCaps[i], s * r[i]);
        }
    }
    void tick (const double* in, double* out) noexcept
    {
        seconds += glideFor (0.04, fs) * (target - seconds);
        front.setSource (source, in[0]);
        front.process();
        const auto dry = front.probe (preOut);
        low += hp * (z - low); // C28
        aa.setSource (aaIn, squeeze.compress (dry + 0.91 * feedback * (z - low)));
        aa.process();
        const auto y = buckets.read (seconds);
        buckets.write (bucketClip (aa.probe (aaOut), limit) + hiss.next (clean ? 3.0e-4 : 7.0e-4));
        rec.setSource (recIn, 0.95 * loss.lowpass (y));
        rec.process();
        z = open.expand (rec.probe (recOut));
        mix.setSource (dryIn, dry);
        mix.setSource (wetIn, 1.6 * z);
        mix.process();
        out[0] = out[1] = mix.probe (result);
    }

private:
    double fs = 96000.0, seconds = 0.2, target = 0.2, feedback = 0.4, limit = 1.35, z = 0.0, low = 0.0, hp = 0.001;
    bool clean = false;
    Circuit front, aa, rec, mix;
    int source = 0, preOut = 0, aaIn = 0, aaOut = 0, recIn = 0, recOut = 0, dryIn = 0, wetIn = 0, potTop = 0, potBottom = 0, result = 0;
    int aaCaps[3] {}, recCaps[5] {};
    Compander squeeze, open;
    mf::ClockedDelay buckets;
    ehx::OnePole loss;
    Hiss hiss;
};
} // namespace boss

//==============================================================================
class BossCE2 final : public boss::Fx<boss::ChorusVoice, 1>
{
public:
    BossCE2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        KnobSpec w = ff::threeWay ("Waza", 0.0f, { "S", "CHO", "VIB" });
        w.format = [] (float v) { return juce::String (v < 0.25f ? "Standard" : v < 0.75f ? "CE-1 Chorus" : "CE-1 Vibrato"); };
        return withHelp (boss::info ("bossce2", "CE-2 Chorus", 0xff3aa3bd, 0xff11181b,
                                     { boss::mapped ("Rate", 0.35f, [] (float v) { return boss::hzText (boss::ce2Hz (v)); }), boss::knob ("Depth", 0.5f), w, boss::output (false) }),
                         { "How fast the chorus moves", "How far it moves",
                           "S: the original CE-2. CHO and VIB: the CE-2W's Custom modes, a CE-1's chorus and vibrato",
                           "MONO: the same on both sides. ST: like using both of the CE-2W's jacks" });
    }
};

class BossVB2 final : public boss::Fx<boss::VibratoVoice, 1>
{
public:
    BossVB2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossvb2", "VB-2 Vibrato", 0xff1a93c4, 0xff0f1417,
                                     { boss::mapped ("Rate", 0.55f, [] (float v) { return boss::hzText (boss::VibratoVoice::hzFor (v)); }), boss::knob ("Depth", 0.4f),
                                       boss::mapped ("Rise Time", 0.2f, [] (float v) { return boss::msText (1000.0 * boss::VibratoVoice::riseSeconds (v)); }),
                                       mf::selector ("Mode", 2, { "Unlatch", "Bypass", "Latch" }), boss::waza(), mf::stomp ("Vibrato", true) }),
                         { "How fast the pitch wobbles", "How far the pitch bends", "How long the vibrato takes to reach full depth once it starts",
                           "UNLATCH: vibrato only while you hold the VIBRATO stomp. LATCH: each press turns it on or off. BYPASS: the same, but off is your dry signal",
                           "S: the original VB-2. C: the VB-2W's Custom mode, with a filter moving along",
                           "Hold it in UNLATCH mode, press it in the other two" });
    }
};

class BossDC2 final : public boss::Fx<boss::DimensionVoice, 1>
{
public:
    BossDC2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossdc2", "DC-2 Dimension C", 0xffad8fdd, 0xff16131b,
                                     { mf::selector ("Mode", 1, { "1", "2", "3", "4" }), boss::waza ("320", "SDD-320"), boss::output (false) }),
                         { "1: subtle. 2: deeper. 3: faster. 4: faster and a touch deeper", "S: the original DC-2. 320: the DC-2W's SDD-320 mode, after the Dimension D rack",
                           "MONO: the same on both sides. ST: like using both jacks, much wider" });
    }
};

class BossDM2 final : public boss::Fx<boss::DelayVoice, 1>
{
public:
    BossDM2() : Fx (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        return withHelp (boss::info ("bossdm2", "DM-2 Delay", 0xffb3173b, 0xff150c0e,
                                     { boss::mapped ("Repeat Rate", 0.25f, [] (float v) { return boss::msText (1000.0 * boss::DelayVoice::secondsFor (v, false)) + " (C: "
                                                                                                      + boss::msText (1000.0 * boss::DelayVoice::secondsFor (v, true)) + ")"; }),
                                       boss::knob ("Echo", 0.5f), boss::knob ("Intensity", 0.35f), boss::waza(), boss::sync() }),
                         { "Time between echoes: clockwise is shorter", "Volume of the echoes", "How many echoes. Near the top they build up on their own",
                           "S: the original DM-2, dark, up to 300 ms. C: the DM-2W's Custom mode, cleaner, up to 800 ms", "SYNC: the nearest note length in Logic's tempo" });
    }
};
} // namespace pe
