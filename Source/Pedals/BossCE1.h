#pragma once

// Boss CE-1 Chorus Ensemble (1976), preamp included, from Roland's factory schematic "ET-10D" (PCB 151-010D)
// and the waveforms printed on it.
//
// The signal path, in volts:
//   HIGH puts the one-transistor MIC AMP (Q1, about x10) in front; LOW goes straight to LEVEL CONTROL (50k audio)
//   -> IC-1, a slow 741-type op-amp at x48 on +-13 V. Everything after it is divided down again, so LEVEL sets how
//      hard the preamp works and the dry sound clips there too.
//   -> dry: 12k / 1.5k divider.
//   -> wet: treble boost and a Sallen-Key low-pass, an MN3002 (512 stages), then treble cut and another low-pass.
//   -> JFET switches and a resistor mix. One jack in use: dry + wet. Both: dry on one, wet alone on the other.
//   A noise gate (IC-3, Q12) shorts the wet side when nobody plays.
//
// Added at the user's request: a PREAMP stomp switch. The real pedal's NORMAL keeps the preamp in the path; here that
// sound is PREAMP on (it overrides EFFECT), and with PREAMP off NORMAL is the untouched input.
//
// The LFO (IC-4) is really two oscillators round one integrator:
//   CHORUS: a triangle of fixed size. CHORUS INTENSITY only sets its speed (0.4 to 3 Hz), but a faster sweep of
//           the same delay bends the pitch further, so it does sound deeper.
//   VIBRATO: the integrator plus two RC lags and a pair of diodes, a phase-shift oscillator making a sine. RATE is
//           one of its resistors. DEPTH also moves the resting delay, as on the real one.
//   The clock: an astable whose timing capacitors (250p, 47k) start from the LFO's voltage. Worked out from the parts
//   it gives 5 to 16 us and 3 ms of delay in chorus: the figures on the schematic.
//
// Judgment calls: the MN3002's clip level and loss (loss set from the 2 V / 750 mV waveforms), hiss, JFET resistances and
// pinch-off, the op-amp's speed (as a 741), transistor beta, C42 = 0.47 uF (as fitted on real boards; the drawing
// says .047), 0.1 us of switching time in the clock. The pickup loading of the real 50k input isn't modelled.

#include "CircuitSolver.h"
#include "Pedal.h"

#include <atomic>

namespace pe
{
namespace ce1
{
using cs::Circuit;
enum Knob { level, input, intensity, depth, rate, effect, vibrato, output, preamp, numKnobs };

inline double coefFor (double seconds, double fs) noexcept { return 1.0 - std::exp (-1.0 / (seconds * fs)); }

/** IC-4 and everything round it. */
struct Lfo
{
    static constexpr double square = 13.5, c43 = 0.082e-6, r76 = 18e3;
    double y = 0.0, sq = square, v34 = 0.0, v35 = 0.0;

    void reset() noexcept { y = 0.0; sq = square; v34 = 0.3; v35 = 0.0; }

    static double ratePot (double x) noexcept
    {
        const auto p = 100e3 * cs::audioTaper (1.0 - x); // 100kC
        return 2.2e3 + p * 220e3 / (p + 220e3);
    }

    /** Current into the integrator per volt of square wave, through VR12. */
    static double chorusCurrent (double x) noexcept
    {
        const auto lower = 1.5e3 + 10e3 * x, load = 100e3 + r76, upper = 100e3 + 10e3 * (1.0 - x);
        const auto shunt = lower * load / (lower + load);
        return shunt / (shunt + upper) / load;
    }
    static double chorusHz (double x) noexcept
    {
        const auto peak = square * 180.0 / 220.0;
        return chorusCurrent (x) * square / c43 / (4.0 * peak);
    }

    void step (double dt, bool vib, double intensityPot, double r1) noexcept
    {
        double current;
        if (vib)
        {
            const auto e = std::exp (std::clamp (v34, -0.9, 0.9) / 0.049);
            const auto diodes = 4e-9 * (e - 1.0 / e);
            current = v35 / r76;
            const auto link = (v34 - v35) / 3.9e3;
            v34 = std::clamp (v34 + dt * ((y - v34) / r1 - link - diodes) / 10e-6, -0.9, 0.9);
            v35 += dt * (link - current) / 4.7e-6;
        }
        else
            current = sq * chorusCurrent (intensityPot);
        y = std::clamp (y - dt * current / c43, -12.5, 12.5);
        if (y / 180.0 + sq / 220.0 < 0.0 && sq > 0.0)
            sq = -square;
        else if (y / 180.0 + sq / 220.0 > 0.0 && sq < 0.0)
            sq = square;
    }
};

/** The vibrato oscillator's frequency at a RATE setting, counted once from the simulated circuit. */
inline double vibratoHz (double x)
{
    static const auto table = []
    {
        std::array<double, 21> t {};
        for (size_t i = 0; i < t.size(); ++i)
        {
            Lfo l;
            l.reset();
            constexpr double dt = 1.0 / 12000.0;
            const auto r1 = Lfo::ratePot ((double) i / 20.0);
            int first = -1, last = -1, count = 0;
            for (int n = 0; n < 36000; ++n)
            {
                const auto before = l.y;
                l.step (dt, true, 0.0, r1);
                if (n > 12000 && before < 0.0 && l.y >= 0.0)
                {
                    if (first < 0) first = n; else ++count;
                    last = n;
                }
            }
            t[i] = count > 0 ? count / ((last - first) * dt) : 0.0;
        }
        return t;
    }();
    const auto p = std::clamp (x, 0.0, 1.0) * 20.0;
    const auto i = std::min (19, (int) p);
    return table[(size_t) i] + (p - i) * (table[(size_t) i + 1] - table[(size_t) i]);
}

/** The LFO's voltage to the MN3002's clock period. */
struct Clock
{
    double vc = 6.0, period = 11.7e-6;

    void reset() noexcept { vc = 6.0; period = 11.7e-6; }

    void step (double dt, double lfo, bool vib, double depthPot) noexcept
    {
        constexpr double r = 1.0 / (1.0 / 8.2e3 + 1.0 / 4.7e3);
        auto v = (13.0 / 8.2e3 + lfo / 4.7e3) * r;
        const auto lower = 4.7e3 + 50e3 * (vib ? depthPot : 1.0), upper = r + 50e3 * (vib ? 1.0 - depthPot : 0.0);
        v *= lower / (lower + upper);
        const auto source = lower * upper / (lower + upper);
        // the timing capacitors dump what is left of each swing into this node, which lifts it when the clock is fast
        const auto dumped = 2.0 / period * 250e-12 * std::max (0.0, 12.3 - (vc + 0.6));
        auto pin = (v / source + vc / 1e3) / (1.0 / source + 1.0 / 1e3);
        pin = std::max (pin, -0.6); // D05
        vc += dt * ((pin - vc) / 1e3 + dumped) / 1e-6;
        vc = std::clamp (vc, -0.6, 11.7);
        period = 2.0 * (47e3 * 250e-12 * std::log ((vc + 0.6 + 13.5) / 12.3) + 0.1e-6);
    }
    double delaySeconds() const noexcept { return 256.0 * period; }
};

/** The whole pedal, mono in, two jacks out. */
class Model
{
public:
    static constexpr int controlInterval = 8;
    static constexpr double bbdGain = 0.6, bbdClip = 2.6;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const auto gnd = Circuit::gnd;
        {
            mic = {};
            const auto vcc = mic.node(), in = mic.node(), a = mic.node(), b = mic.node(), col = mic.node(), e = mic.node(), o = mic.node();
            mic.voltageSource (vcc, gnd, 14.0);
            micIn = mic.voltageSource (in);
            mic.capacitor (in, a, 1e-6);
            mic.resistor (a, b, 1.5e3);
            mic.capacitor (b, gnd, 1e-9);
            mic.resistor (b, gnd, 56e3);
            mic.resistor (b, col, 330e3);
            mic.resistor (vcc, col, 10e3);
            mic.resistor (e, gnd, 680.0);
            cs::BjtModel q;
            q.is = 1e-14;
            q.bf = 300.0;
            mic.bjt (col, b, e, false, q);
            mic.capacitor (col, o, 1e-6);
            mic.resistor (o, gnd, 33.3e3); // R04 and the Level pot
            micOut = mic.addProbe (o);
            micCollector = col;
            mic.prepare (fs);
        }
        {
            pre = {};
            const auto in = pre.node(), p = pre.node(), m = pre.node(), g = pre.node(), o = pre.node();
            preIn = pre.voltageSource (in);
            pre.resistor (in, p, 10e3);
            pre.capacitor (p, gnd, 100e-12);
            pre.resistor (m, o, 470e3);
            pre.resistor (m, g, 10e3);
            pre.capacitor (g, gnd, 0.47e-6);
            pre.slowOpAmp (p, m, o, -12.0, 12.0, 1.0e6, 0.5e6);
            preOut = pre.addProbe (o);
            pre.prepare (fs);
        }
        {
            before = {};
            const auto in = before.node(), a = before.node(), b = before.node(), c = before.node(), o = before.node();
            beforeIn = before.voltageSource (in);
            before.resistor (in, a, 22e3);
            before.capacitor (in, a, 6.8e-9);
            before.resistor (a, gnd, 10e3);
            before.resistor (a, b, 10e3);
            before.capacitor (b, o, 4.7e-9);
            before.resistor (b, c, 10e3);
            before.capacitor (c, gnd, 1e-9);
            before.vcvs (o, gnd, c, gnd, 0.99);
            beforeOut = before.addProbe (o);
            before.prepare (fs);
        }
        {
            after = {};
            const auto in = after.node(), a = after.node(), b = after.node(), c = after.node(), d = after.node(), o = after.node();
            afterIn = after.voltageSource (in);
            after.resistor (in, a, 22e3);
            after.capacitor (a, gnd, 4.7e-9);
            after.resistor (a, b, 6.8e3);
            after.capacitor (b, o, 1e-9);
            after.resistor (b, c, 15e3);
            after.capacitor (c, o, 1e-9);
            after.resistor (c, d, 15e3);
            after.capacitor (d, gnd, 470e-12);
            after.vcvs (o, gnd, d, gnd, 0.99);
            afterOut = after.addProbe (o);
            after.prepare (fs);
        }
        size_t n = 1;
        while (n < (size_t) (0.006 * fs) + 8)
            n <<= 1;
        line.assign (n, 0.0);
        dryHp = coefFor (13.3e3 * 0.47e-6, fs);
        wetHp = coefFor (9.1e3 * 0.47e-6, fs);
        blockDc = coefFor (0.01, fs);
        holdFall = std::exp (-1.0 / (0.011 * fs));
        const auto controlRate = fs / controlInterval;
        gateUp = coefFor (0.0047, controlRate);
        gateDown = coefFor (0.155, controlRate);
        switchGlide = coefFor (0.010, controlRate);
        inputGlide = coefFor (0.004, fs);
        reset();
    }

    void reset()
    {
        for (auto* c : { &mic, &pre, &before, &after })
            c->reset();
        std::fill (line.begin(), line.end(), 0.0);
        pos = 0;
        counter = 0;
        lfo.reset();
        clock.reset();
        dryLow = wetLow = dcLow = hold = brightHold = gate = 0.0;
        effectSm = effectOn ? 1.0 : 0.0;
        stereoSm = stereoOn ? 1.0 : 0.0;
        cleanSm = cleanOn ? 1.0 : 0.0;
        highSm = highOn ? 1.0 : 0.0;
        delay = nextDelay = clock.delaySeconds() * fs;
        mix (1.0);
    }

    void setControls (const std::array<double, numKnobs>& k) noexcept
    {
        gain = cs::audioTaper (k[level]);
        highOn = k[input] >= 0.5;
        intensityPot = k[intensity];
        depthPot = k[depth];
        rateResistor = Lfo::ratePot (k[rate]);
        const bool preampOnly = k[preamp] >= 0.5;
        effectOn = k[effect] >= 0.5 && ! preampOnly;
        cleanOn = k[effect] < 0.5 && ! preampOnly;
        vibratoOn = k[vibrato] >= 0.5;
        stereoOn = k[output] >= 0.5;
    }

    /** One oversampled sample; the two jacks land in m (dry, or the mono mix) and n (wet). */
    void process (double x, double& m, double& n) noexcept
    {
        if (counter == 0)
            control();
        counter = (counter + 1) % controlInterval;

        highSm += inputGlide * ((highOn ? 1.0 : 0.0) - highSm);
        auto v = x;
        if (highSm > 1e-4)
        {
            mic.setSource (micIn, x);
            mic.process();
            v += highSm * (mic.probe (micOut) - x);
        }
        pre.setSource (preIn, gain * v);
        pre.process();
        const auto c = pre.probe (preOut);
        hold = std::max (std::abs (c), hold * holdFall);

        before.setSource (beforeIn, c);
        before.process();
        const auto d = before.probe (beforeOut);
        brightHold = std::max (std::abs (d), brightHold * holdFall);

        // the MN3002 (C14 blocks DC in front of it)
        dcLow += blockDc * (d - dcLow);
        const auto u = (d - dcLow) / bbdClip, u2 = u * u;
        noise = noise * 1664525u + 1013904223u;
        line[pos] = bbdClip * u / std::sqrt (std::sqrt (1.0 + u2 * u2)) + 3.0e-4 * ((double) (noise >> 8) / 8388608.0 - 1.0);
        delay += delayStep;
        const auto delayed = read (delay);
        pos = (pos + 1) & (line.size() - 1);

        after.setSource (afterIn, bbdGain * delayed);
        after.process();
        const auto f = after.probe (afterOut);

        dryLow += dryHp * (c - dryLow);
        wetLow += wetHp * (f - wetLow);
        m = dryToM * (c - dryLow) + wetToM * (f - wetLow);
        n = dryToN * (c - dryLow) + wetToN * (f - wetLow);
        cleanSm += inputGlide * ((cleanOn ? 1.0 : 0.0) - cleanSm);
        m += cleanSm * (x - m);
        n += cleanSm * (x - n);
    }

    /** 0 = the lamp that blinks with the LFO (steady with the preamp alone, dark when clean), 1 = PEAK LEVEL. */
    double light (int i) const noexcept
    {
        if (cleanOn)
            return 0.0;
        if (i == 0)
            return ! effectOn ? 1.0 : std::clamp (-0.5 * lfo.y - 0.2, 0.0, 1.0);
        return i == 1 ? std::clamp ((2.0 * brightHold - 2.9) / 0.8, 0.0, 1.0) : 0.0;
    }

    /** For tests. */
    double delayMs() const noexcept { return 1000.0 * clock.delaySeconds(); }
    double clockPeriod() const noexcept { return clock.period; }
    double lfoVolts() const noexcept { return lfo.y; }
    double preampVolts() const noexcept { return pre.probe (preOut); }
    double wetVolts() const noexcept { return after.probe (afterOut); }
    double micCollectorVolts() const noexcept { return mic.v (micCollector); }

private:
    void control() noexcept
    {
        const auto dt = controlInterval / fs;
        lfo.step (dt, vibratoOn, intensityPot, rateResistor);
        clock.step (dt, lfo.y, vibratoOn, depthPot);
        delay = nextDelay;
        nextDelay = clock.delaySeconds() * fs;
        delayStep = (nextDelay - delay) / controlInterval;

        effectSm += switchGlide * ((effectOn ? 1.0 : 0.0) - effectSm);
        stereoSm += switchGlide * ((stereoOn ? 1.0 : 0.0) - stereoSm);
        // IC-3 (x143, clipping) and its rectifier: how far below ground Q12's gate is held
        const auto wanted = std::clamp (std::min (25.0, 2.0 * 143.0 * hold) - 1.2, 0.0, 4.0);
        gate += (wanted > gate ? gateUp : gateDown) * (wanted - gate);
        mix (0.2);
    }

    /** The JFET switches and the resistor network at the output jacks, solved for its four gains. */
    void mix (double glide) noexcept
    {
        constexpr double on = 1.0 / 150.0, off = 1e-9;
        const auto open = std::max (0.0, 1.0 - gate / 1.5);
        const auto g12 = on * open * open;
        const auto g13 = off + on * effectSm * effectSm, g11 = off + on * (1.0 - effectSm) * (1.0 - effectSm);
        const auto link = off + 1.0 * (1.0 - stereoSm) * (1.0 - stereoSm);

        const auto gm = 1.0 / 2.2e3 + 1.0 / 100e3 + g12;
        const auto wetSource = 1.0 / 2.2e3 / gm;
        const auto gw = 1.0 / (1.0 / gm + 2.2e3 + 1.0 / g13);
        const auto gd = 1.0 / (3.3e3 + 1.0 / g11);
        // nodes: a (after the 12k), M and N
        const auto aa = 1.0 / 12e3 + 1.0 / 1.5e3 + 1.0 / 3.3e3 + gd;
        const auto am = 1.0 / 3.3e3;
        const auto mm = 1.0 / 3.3e3 + 1.0 / 4.7e3 + link - am * am / aa;
        const auto nn = 1.0 / 4.7e3 + link + gw + gd - gd * gd / aa;
        const auto mn = link + am * gd / aa;
        const auto det = mm * nn - mn * mn;
        const auto dryA = 1.0 / 12e3 / aa, iM = am * dryA, iN = gd * dryA, iW = gw * wetSource;
        dryToM += glide * ((iM * nn + iN * mn) / det - dryToM);
        dryToN += glide * ((iN * mm + iM * mn) / det - dryToN);
        wetToM += glide * (iW * mn / det - wetToM);
        wetToN += glide * (iW * mm / det - wetToN);
    }

    double read (double samples) const noexcept
    {
        const auto mask = line.size() - 1;
        const auto whole = std::floor (samples);
        const auto t = samples - whole;
        const auto i = pos - (size_t) whole; // wraps with the mask
        const auto xm = line[(i + 1) & mask], x0 = line[i & mask], x1 = line[(i - 1) & mask], x2 = line[(i - 2) & mask];
        const auto c1 = 0.5 * (x1 - xm), c2 = xm - 2.5 * x0 + 2.0 * x1 - 0.5 * x2, c3 = 0.5 * (x2 - xm) + 1.5 * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    double fs = 192000.0;
    Circuit mic, pre, before, after;
    int micIn = 0, micOut = 0, micCollector = 0, preIn = 0, preOut = 0, beforeIn = 0, beforeOut = 0, afterIn = 0, afterOut = 0;
    std::vector<double> line;
    size_t pos = 0;
    int counter = 0;
    std::uint32_t noise = 22222u;
    Lfo lfo;
    Clock clock;
    double gain = 0.3, intensityPot = 0.4, depthPot = 0.5, rateResistor = 10e3;
    bool highOn = false, effectOn = true, vibratoOn = false, stereoOn = false, cleanOn = false;
    double effectSm = 1.0, stereoSm = 0.0, highSm = 0.0, cleanSm = 0.0, delay = 600.0, nextDelay = 600.0, delayStep = 0.0;
    double dryLow = 0.0, wetLow = 0.0, dcLow = 0.0, hold = 0.0, brightHold = 0.0, gate = 0.0;
    double dryHp = 0.0, wetHp = 0.0, blockDc = 0.0, holdFall = 0.0, gateUp = 0.0, gateDown = 0.0, switchGlide = 0.0, inputGlide = 0.0;
    double dryToM = 0.0, dryToN = 0.0, wetToM = 0.0, wetToN = 0.0;
};
} // namespace ce1

class BossCE1 final : public Pedal
{
public:
    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec input { "Input", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "High" : "Low"); } };
        input.isSwitch = true;
        input.positionNames = { "LOW", "", "HIGH" };
        KnobSpec effect { "Effect", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Effect" : "Normal"); } };
        effect.isFootswitch = true;
        KnobSpec vibrato { "Vibrato", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Vibrato" : "Chorus"); } };
        vibrato.isFootswitch = true;
        KnobSpec output { "Output", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Stereo" : "Mono"); } };
        output.isSwitch = true;
        output.positionNames = { "MONO", "", "STEREO" };
        KnobSpec preamp { "Preamp", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Preamp only" : "Off"); } };
        preamp.isFootswitch = true;
        return withHelp ({ "bossce1", "CE-1 Chorus Ensemble", "Boss",
                           juce::Colour (0xff4a463d), juce::Colour (0xffe8e4da),
                           { { "Level", 0.85f, dial }, input,
                             { "Chorus Intensity", 0.4f, [dial] (float v) { return dial (v) + " (" + juce::String (ce1::Lfo::chorusHz (v), 1) + " Hz)"; } },
                             { "Vibrato Depth", 0.5f, dial },
                             { "Vibrato Rate", 0.4f, [] (float v) { return juce::String (ce1::vibratoHz (v), 1) + " Hz"; } },
                             effect, vibrato, output, preamp } },
                         { "How hard the preamp is driven, and the volume with it. Turn up until PEAK LEVEL flickers for warmth and grit",
                           "Low: guitar level. High: adds the microphone preamp, ten times the gain, for real overdrive",
                           "Chorus mode's one knob: slow and wide to fast and wobbly",
                           "Vibrato mode only: how far the pitch bends",
                           "Vibrato mode only: how fast. Near the top it is a fast rotary-speaker flutter",
                           "Effect: chorus or vibrato, through the preamp. Normal: your clean signal. Waits while Preamp is on",
                           "Swaps between Chorus and Vibrato, each with its own knobs",
                           "Mono: dry and wet mixed, the same on both sides. Stereo: dry left, wet right, like running two amps",
                           "On: the preamp alone, with no chorus. Step again to go back to what Effect / Normal says" });
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        over = std::make_unique<Oversampler> ((size_t) numCh, (size_t) 2);
        over->initProcessing ((size_t) maxBlockSize);
        glide = ce1::coefFor (0.02, sampleRate * 4.0 / controlInterval);
        circuit.prepare (sampleRate * 4.0);
        first = true;
    }

    void reset() override
    {
        if (over != nullptr)
            over->reset();
        circuit.reset();
        first = true;
    }

    float light (int i) const override { return juce::isPositiveAndBelow (i, 2) ? lights[(size_t) i].load (std::memory_order_relaxed) : 0.0f; }

    int latencySamples() const override { return latencyOf (over); }
    void setInLoop (bool inLoop) override { if (over != nullptr) over->setQuick (inLoop); }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (over == nullptr)
            return;
        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        const auto n = block.getNumSamples();
        auto sub = block.getSubsetChannelBlock (0, channels);
        if (channels == 2) // the real one has one input
            for (int i = 0; i < (int) n; ++i)
            {
                const auto x = 0.5f * (sub.getSample (0, i) + sub.getSample (1, i));
                sub.setSample (0, i, x);
                sub.setSample (1, i, x);
            }
        if (first)
        {
            for (size_t k = 0; k < current.size(); ++k)
                current[k] = knobs[k];
            circuit.setControls (current);
            circuit.reset();
            first = false;
            counter = 0;
        }
        auto up = over->processSamplesUp (sub);
        auto* a = up.getChannelPointer (0);
        auto* b = channels == 2 ? up.getChannelPointer (1) : nullptr;
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            if (counter == 0)
            {
                for (size_t k = 0; k < current.size(); ++k)
                    current[k] = k == ce1::level || k == ce1::intensity || k == ce1::depth || k == ce1::rate
                                     ? current[k] + glide * (knobs[k] - current[k]) : (double) knobs[k];
                circuit.setControls (current);
            }
            counter = (counter + 1) % controlInterval;
            double m = 0.0, w = 0.0;
            circuit.process (a[i], m, w);
            a[i] = (float) m;
            if (b != nullptr)
                b[i] = (float) w;
        }
        over->processSamplesDown (sub);
        for (int i = 0; i < 2; ++i)
            lights[(size_t) i].store ((float) circuit.light (i), std::memory_order_relaxed);
    }

private:
    static constexpr int controlInterval = 32;
    int numCh = 2, counter = 0;
    bool first = true;
    double glide = 0.1;
    std::unique_ptr<Oversampler> over;
    std::array<double, ce1::numKnobs> current {};
    ce1::Model circuit;
    std::array<std::atomic<float>, 2> lights {};
};
} // namespace pe
