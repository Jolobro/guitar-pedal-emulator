#pragma once

// Ibanez DE7 Delay/Echo (Tone-Lok, 1999-2002), from the factory schematic (Scribd upload "Ibanez
// De7") plus the published ranges (30-160 ms, 120-650 ms, 480-2600 ms).
//
// The delay: a delay LSI (IC1) with 256 Kbit of DRAM (LH64256) that records the guitar as a
// 1-bit delta-modulated stream: an NJM311 comparator against an integrator, at a clock the
// Delay Time pot sets, with an SA571 compander around it to hide the noise. That's simulated
// here as a CVSD codec (continuously-variable-slope delta modulation): longer delays mean a
// slower clock, so they get grainier and darker, and turning Delay Time sweeps the clock and
// bends the pitch of what's already in memory. The Range switch uses 1/16, 1/4 or all of the
// memory, which is why each range is 4x the one below at the same knob position.
//
// Echo mode sends the delayed signal through an analog stage, run at component level:
// IC8A (NJM4580) inverting, 2.2k+2.2k in, 4.7k || 6800p || 1SS133 pair in its feedback (a soft
// clipper), then 1u, 1.5k into 0.068u (treble roll-off near 1.8 kHz) and IC8B inverting
// (8.2k in, 10k feedback), then 0.047u. Every repeat goes round that loop, so each one loses
// bass and treble and picks up a little grit.
//
// Not from the schematic (the scan is too coarse to follow every wire): what loads the 0.047u
// (taken as 22k, a ~150 Hz bass cut per repeat), the codec's step sizes and time constants, the
// compander's ratio and timing, and the reconstruction filter.
//
// Added beyond the real pedal (2026-12-13, at the user's request):
//  - a limiter in the feedback path, so maxed-out repeats settle at a steady level instead of
//    slamming into the compander's and output stage's hard limits (the source of the clicks);
//  - Infinite: the memory loops its own bits forever (lossless, never louder, new playing
//    passes dry over the top);
//  - Range changes bend the pitch of what's repeating, like turning Delay Time: the read point
//    glides to the new delay instead of jumping;
//  - Ping-Pong: two delay lines cross-fed, so repeats bounce left, right, left...;
//  - Sync: the delay follows the host tempo at a chosen note value.

#include "Pedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace de7
{
using cs::Circuit;

/** The echo-mode analog stage (single 5 V supply, simulated about its 2.5 V reference). */
class EchoStage
{
public:
    void prepare (double fs)
    {
        c = {};
        const auto in = c.node(), mid = c.node(), m1 = c.node(), o1 = c.node(), a = c.node(), b = c.node();
        const auto m2 = c.node(), o2 = c.node();
        out = c.node();
        constexpr double swing = 2.2; // a 4580 on 5 V, about its 2.5 V reference
        input = c.voltageSource (in);
        c.resistor (in, mid, 2.2e3);   // R26
        c.resistor (mid, m1, 2.2e3);   // R28
        c.opAmp (Circuit::gnd, m1, o1, -swing, swing); // IC8A
        c.resistor (m1, o1, 4.7e3);    // R27
        c.capacitor (m1, o1, 6.8e-9);  // C33
        c.diodePair (m1, o1, 2.52e-9, 1.752); // D6, D7 (1SS133)
        c.capacitor (o1, a, 1e-6);     // C25
        c.resistor (a, b, 1.5e3);      // R31
        c.capacitor (b, Circuit::gnd, 68e-9); // C32
        c.resistor (b, m2, 8.2e3);     // R30
        c.opAmp (Circuit::gnd, m2, o2, -swing, swing); // IC8B
        c.resistor (m2, o2, 10e3);     // R29
        c.capacitor (o2, out, 47e-9);  // C34
        c.resistor (out, Circuit::gnd, 22e3); // what C34 drives (assumed)
        probe = c.addProbe (out);
        c.prepare (fs);
        c.reset();
    }

    void reset() { c.reset(); }

    double process (double x) noexcept
    {
        c.setSource (input, x);
        c.process();
        return c.probe (probe);
    }

private:
    Circuit c;
    int input = 0, out = 0, probe = 0;
};

/** What the pedal tells each delay line. */
struct LineParams
{
    double clockHz = 200e3;   // codec clock
    double lagBits = 65536.0; // how much memory the delay spans (sets delay = lagBits / clockHz)
    double feedback = 0.3;
    bool echo = false, hold = false;
    bool add = false; // with hold: new playing is recorded into the loop (sound-on-sound)
};

/** One delay line: CVSD codec, memory, compander, reconstruction and (in Echo mode) the
    analog echo stage. The memory is written and read by separate pointers, so a Range change
    can glide the read point to the new delay (bending the pitch) instead of jumping. */
class DE7Line
{
public:
    static constexpr int ramSize = 262144 + 8192; // 256 Kbit plus headroom for the glide

    void prepare (double newFs)
    {
        fs = newFs;
        ram.assign ((size_t) ramSize, 0);
        echo.prepare (fs);
        const auto onePole = [this] (double hz) { return 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * hz / fs); };
        envCoeff = onePole (1.0 / (2.0 * juce::MathConstants<double>::pi * 0.01)); // SA571: 1u x 10k rectifier
        dcCoeff = onePole (20.0);
        ratioCoeff = 1.0 - std::exp (-1.0 / (0.01 * fs));  // Range bend: 10 ms to get going
        limRelease = std::exp (-1.0 / (0.25 * fs));       // limiter: 250 ms release
        limAttack = 1.0 - std::exp (-1.0 / (0.0005 * fs)); // 0.5 ms attack
        limRecover = 1.0 - std::exp (-1.0 / (0.05 * fs));
        inRelease = std::exp (-1.0 / (0.15 * fs)); // Add: keep recording 150 ms after the last sound
        reset();
    }

    /** Silence, as a delta modulator records it (alternating up/down steps), with the delay
        already at its target. */
    void reset()
    {
        for (size_t i = 0; i < ram.size(); ++i)
            ram[i] = (uint8_t) (i & 1);
        lag = (int) std::lround (params.lagBits);
        readIdx = 0;
        settled = true;
        ratioSmooth = 1.0;
        writeIdx = lag;
        ratio = 1.0;
        writePhase = readPhase = 0.0;
        enc = dec = {};
        envIn = envOut = 0.03;
        lp1 = lp2 = lp3 = lp4 = 0.0;
        held = dcIn = dcWet = 0.0;
        limEnv = 0.0;
        limGain = 1.0;
        inEnv = codecOut = 0.0;
        echo.reset();
    }

    void setParams (const LineParams& p)
    {
        params = p;
        const auto clock = p.clockHz;
        leak = std::exp (-1.0 / (clock * 0.001));     // integrator, 1 ms
        syllabic = std::exp (-1.0 / (clock * 0.005)); // step-size memory, 5 ms
        stepMax = 0.25 * std::sqrt (100e3 / clock);   // largest step: 0.25 V at the slowest clock
        stepMin = stepMax * 0.012;
        // reconstruction: the fixed output filters, plus the codec's own smoothing at slow clocks
        const auto fc = std::min (6500.0, 0.06 * clock);
        recon = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * fc / fs);
    }

    /** One sample. `fbWet` is what feeds back: this line's last output, or the other line's in
        ping-pong. `partner` is the line whose memory Infinite copies from (itself, or the other
        line in ping-pong). Returns the delayed signal. */
    double process (double vin, double fbWet, const DE7Line& partner) noexcept
    {
        // where the read point should be. After a Range change the read point runs at up to
        // 4x (or down to 1/4) speed, like flicking Delay Time across a 4:1 span: what's in
        // memory bends up or down and swings back to pitch as the new delay arrives.
        const auto err = ((double) lag - params.lagBits) / params.lagBits;
        double target = 1.0;
        if (settled && std::abs ((double) lag - params.lagBits) > 64.0)
            settled = false;
        if (! settled)
        {
            if (std::abs ((double) lag - params.lagBits) < 1.5)
                target = 1.0;
            else if (std::abs ((double) lag - params.lagBits) < 512.0)
                target = err > 0.0 ? 1.01 : 0.99; // the last few bits: a nudge nobody can hear
            else
                target = std::clamp (1.0 + 4.0 * err, 0.25, 4.0);
        }
        ratioSmooth += ratioCoeff * (target - ratioSmooth);
        if (! settled && target == 1.0 && std::abs (ratioSmooth - 1.0) < 2e-3)
            settled = true;
        ratio = settled ? 1.0 : ratioSmooth;
        if (settled)
            ratioSmooth = 1.0;
        const bool gliding = ratio != 1.0;
        // Add: while you play, the loop is re-recorded with your playing mixed in; between
        // phrases it goes back to copying bits, so the loop only ages while you add to it
        dcIn += dcCoeff * (vin - dcIn);
        const auto played = std::abs (vin - dcIn);
        inEnv = played > inEnv ? played : inEnv * inRelease;
        const bool adding = params.hold && params.add && inEnv > addThreshold;
        const bool copying = params.hold && ! gliding && ! adding;

        // what goes into the delay: the guitar plus the (limited) repeats; in Infinite only the
        // loop itself, re-recorded while a Range glide is under way and copied bit-for-bit otherwise
        double compressed;
        if (params.hold)
        {
            // Re-recording the loop (while adding, or during a Range glide): record the codec's own
            // output again, before the expander, so the old loop doesn't go through the compander a
            // second time (that made it drift up or down a little on every pass). New playing gets the
            // compressor on its own.
            const auto input = adding ? vin - dcIn : 0.0;
            envIn += envCoeff * (std::abs (input) - envIn);
            const auto newPart = input * std::sqrt (ref / std::max (envIn, 1e-4));
            compressed = 2.2 * std::tanh ((partner.codecOut + newPart) / 2.2);
        }
        else
        {
            const auto fb = legacyLoop ? params.feedback * fbWet : limit (params.feedback * fbWet);
            const auto x = vin - dcIn + fb;
            envIn += envCoeff * (std::abs (x) - envIn);
            const auto raw = x * std::sqrt (ref / std::max (envIn, 1e-4));
            compressed = legacyLoop ? std::clamp (raw, -2.2, 2.2) : 2.2 * std::tanh (raw / 2.2);
        }

        writePhase += params.clockHz / fs;
        while (writePhase >= 1.0)
        {
            writePhase -= 1.0;
            auto bit = (uint8_t) (compressed > enc.y ? 1 : 0);
            step (enc, bit);
            if (copying)
                bit = partner.ram[(size_t) wrap (writeIdx - (int) std::lround (params.lagBits))];
            ram[(size_t) writeIdx] = bit;
            writeIdx = wrap (writeIdx + 1);
            ++lag;
        }
        readPhase += params.clockHz * ratio / fs;
        while (readPhase >= 1.0)
        {
            readPhase -= 1.0;
            const auto bit = ram[(size_t) readIdx];
            readIdx = wrap (readIdx + 1);
            --lag;
            step (dec, bit);
            held = dec.y;
        }

        // reconstruction filter (two 2-pole sections) and the expander half of the SA571
        lp1 += recon * (held - lp1);
        lp2 += recon * (lp1 - lp2);
        lp3 += recon * (lp2 - lp3);
        lp4 += recon * (lp3 - lp4);
        codecOut = lp4;
        envOut += envCoeff * (std::abs (lp4) - envOut);
        auto wet = lp4 * (envOut / ref);
        wet = 2.2 * std::tanh (wet / 2.2);
        dcWet += dcCoeff * (wet - dcWet); // output coupling cap
        wet -= dcWet;
        return params.echo ? echo.process (wet) : wet;
    }

    bool isGliding() const noexcept { return ratio != 1.0; }

    /** For tests: compander envelopes, codec step sizes, reconstruction output, limiter gain. */
    /** For tests: run the loop the way the first version did (no limiter, hard clamp into the
        codec), to compare against. */
    bool legacyLoop = false;

    /** Repeats settle here (volts, about a firm pick on a guitar) however high Repeat goes. */
    static constexpr double limitLevel = 0.35;

private:
    struct Codec
    {
        double y = 0.0, step = 0.0;
        int run = 0, last = -1;
    };

    static int wrap (int i) noexcept { return i >= ramSize ? i - ramSize : (i < 0 ? i + ramSize : i); }

    void step (Codec& c, uint8_t bit) const noexcept
    {
        // three equal bits in a row: the signal is outrunning the steps, so grow them
        c.run = bit == c.last ? c.run + 1 : 1;
        c.last = bit;
        c.step = c.step * syllabic + (c.run >= 3 ? (1.0 - syllabic) * stepMax : 0.0);
        const auto delta = stepMin + c.step;
        c.y = std::clamp (c.y * leak + (bit != 0 ? delta : -delta), -2.4, 2.4);
    }

    /** Peak limiter on the feedback: instant peak detection, 0.5 ms gain attack, slow release,
        and a soft ceiling just above the limit to catch what the attack lets through. */
    double limit (double s) noexcept
    {
        const auto a = std::abs (s);
        limEnv = a > limEnv ? a : limEnv * limRelease;
        const auto target = limEnv > limitLevel ? limitLevel / limEnv : 1.0;
        limGain += (target < limGain ? limAttack : limRecover) * (target - limGain);
        const auto y = s * limGain;
        const auto ay = std::abs (y);
        if (ay <= limitLevel)
            return y;
        constexpr double knee = 0.25 * limitLevel;
        return std::copysign (limitLevel + knee * std::tanh ((ay - limitLevel) / knee), y);
    }

    static constexpr double ref = 0.3; // compander's unity-gain level, volts

    LineParams params;
    EchoStage echo;
    std::vector<uint8_t> ram;
    Codec enc, dec;
    double fs = 192000.0, writePhase = 0.0, readPhase = 0.0, ratio = 1.0, ratioSmooth = 1.0, ratioCoeff = 0.001;
    bool settled = true;
    double leak = 0.99, syllabic = 0.999, stepMax = 0.25, stepMin = 0.003;
    double recon = 0.1, envCoeff = 0.001, dcCoeff = 0.001, envIn = 0.03, envOut = 0.03, dcIn = 0.0, dcWet = 0.0;
    double lp1 = 0.0, lp2 = 0.0, lp3 = 0.0, lp4 = 0.0, held = 0.0;
    double limEnv = 0.0, limGain = 1.0, limRelease = 0.9999, limAttack = 0.01, limRecover = 0.0001;
    double inEnv = 0.0, inRelease = 0.9999, codecOut = 0.0;
    static constexpr double addThreshold = 0.003; // about -50 dBFS: anything you'd call playing
    int lag = 65536, readIdx = 0, writeIdx = 65536;
};

enum Knob { delayLevel, repeat, delayTime, range, mode, infinite, pingPong, sync, add, numKnobs };

/** Shortest and longest delay of each range, seconds. */
inline constexpr double rangeMin[3] { 0.030, 0.120, 0.480 };
inline constexpr double rangeMax[3] { 0.160, 0.650, 2.600 };
inline constexpr int ramBits = 262144; // LH64256: 256 Kbit
inline constexpr int rangeBits[3] { ramBits / 16, ramBits / 4, ramBits };

/** Sync note values, in beats (quarter notes). Index 0 is Off. */
inline const std::vector<juce::String> syncNames { "Off", "1/2", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16" };
inline constexpr double syncBeats[] { 0.0, 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };
} // namespace de7

class IbanezDE7 final : public Pedal
{
public:
    IbanezDE7()
    {
        const auto info = makeInfo();
        for (size_t i = 0; i < info.knobs.size(); ++i)
            stepped[i] = info.knobs[i].isSwitch || ! info.knobs[i].rotaryNames.empty();
    }

    static PedalInfo makeInfo()
    {
        using namespace de7;
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto onOff = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        PedalInfo info { "ibanezde7", "DE7 Delay/Echo", "Ibanez",
                         juce::Colour (0xffa4a7ab), juce::Colour (0xff222326),
                         {
                             { "Delay Level", 0.5f, dial },
                             { "Repeat", 0.35f, dial },
                             { "Delay Time", 0.5f, [] (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; } },
                             { "Range", 0.5f, [] (float v) { return juce::String (v < 0.25f ? "S (30-160 ms)" : (v < 0.75f ? "M (120-650 ms)" : "L (480-2600 ms)")); }, true },
                             { "Mode", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Echo" : "Delay"); }, true },
                             { "Infinite", 0.0f, onOff, true },
                             { "Ping-Pong", 0.0f, onOff, true },
                             { "Sync", 0.0f, [] (float v) { return syncNames[(size_t) rotaryIndex (v, (int) syncNames.size())]; } },
                             { "Add", 0.0f, onOff, true },
                         } };
        info.knobs[range].isThreeWay = true;
        info.knobs[range].positionNames = { "S", "M", "L" };
        info.knobs[mode].positionNames = { "Delay", "", "Echo" };
        info.knobs[sync].rotaryNames = syncNames;
        return info;
    }

    void setTempo (double bpm) override { tempo = std::clamp (bpm, 20.0, 400.0); }

    /** On a mono track the board goes stereo here while Ping-Pong is on (and while its
        last bounces ring out after it's switched off). */
    bool needsStereo (const KnobValues& k) const override { return k[de7::pingPong] >= 0.5f || stereoTail > 0; }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
        oversampling->initProcessing ((size_t) maxBlockSize);
        hostRate = sampleRate;
        osRate = sampleRate * 4.0;
        smoothing = 1.0 - std::exp (-(double) controlInterval / (0.03 * osRate));
        for (auto& l : lines)
            l.prepare (osRate);
        first = true;
    }

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& l : lines)
            l.reset();
        lastWet = { 0.0, 0.0 };
        stereoTail = 0;
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        using namespace de7;
        if (oversampling == nullptr)
            return;
        if (first)
        {
            current = knobs;
            clock = targetClock (current);
            pushParams();
            for (auto& l : lines)
                l.reset();
            counter = 0;
            first = false;
        }

        const auto channels = juce::jmin ((size_t) 2, block.getNumChannels());
        auto sub = block.getSubsetChannelBlock (0, channels);
        const bool ping = knobs[pingPong] >= 0.5f;
        if (ping)
            stereoTail = (int) (hostRate * 8.0);
        else if (knobs[infinite] < 0.5f)
            stereoTail = juce::jmax (0, stereoTail - (int) sub.getNumSamples());

        // the same signal on both sides and no ping-pong (or its tail): one line does the work
        bool same = channels == 2 && ! ping && stereoTail == 0;
        for (size_t i = 0; same && i < sub.getNumSamples(); ++i)
            same = juce::exactlyEqual (sub.getSample (0, (int) i), sub.getSample (1, (int) i));
        if (! same && wasSame && channels == 2)
            lines[1] = lines[0]; // same size, so this copies without allocating
        wasSame = same;

        auto up = oversampling->processSamplesUp (sub);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            if (counter-- <= 0)
            {
                counter = controlInterval - 1;
                for (size_t k = 0; k < numKnobs; ++k)
                {
                    if (stepped[k])
                        current[k] = knobs[k];
                    else if (std::abs (knobs[k] - current[k]) > 1e-5f)
                    {
                        current[k] += (float) smoothing * (knobs[k] - current[k]);
                        if (std::abs (knobs[k] - current[k]) < 1e-4f)
                            current[k] = knobs[k];
                    }
                }
                // the clock follows the knob (or tempo) smoothly, so changes bend the pitch
                clock *= std::pow (targetClock (current) / clock, smoothing);
                pushParams();
            }
            const auto lvl = 1.3 * std::clamp ((double) current[delayLevel], 0.0, 1.0);
            auto* l = up.getChannelPointer (0);
            auto* r = channels == 2 ? up.getChannelPointer (1) : nullptr;
            if (ping)
            {
                // input to the left line only; each line feeds the other
                const auto in = r != nullptr ? 0.5 * ((double) l[i] + r[i]) : (double) l[i];
                const auto wl = lines[0].process (in, lastWet[1], lines[1]);
                const auto wr = lines[1].process (0.0, lastWet[0], lines[0]);
                lastWet = { wl, wr };
                if (r != nullptr)
                {
                    l[i] = (float) (l[i] + lvl * wl);
                    r[i] = (float) (r[i] + lvl * wr);
                }
                else
                    l[i] = (float) (l[i] + lvl * (wl + wr));
            }
            else
            {
                const auto modelled = (same || r == nullptr) ? 1 : 2;
                for (int ch = 0; ch < modelled; ++ch)
                {
                    auto* x = up.getChannelPointer ((size_t) ch);
                    const auto w = lines[(size_t) ch].process (x[i], lastWet[(size_t) ch], lines[(size_t) ch]);
                    lastWet[(size_t) ch] = w;
                    x[i] = (float) (x[i] + lvl * w);
                }
                if (same)
                {
                    r[i] = l[i];
                    lastWet[1] = lastWet[0];
                }
            }
        }
        oversampling->processSamplesDown (sub);
    }

    /** For tests: the delay currently set, seconds (after any glide settles). */
    double delaySeconds() const noexcept { return de7RangeBits (current) / clock; }

private:
    static constexpr int controlInterval = 32;

    double tempoDelay() const noexcept
    {
        const auto idx = rotaryIndex (current[de7::sync], (int) de7::syncNames.size());
        return std::clamp (de7::syncBeats[(size_t) idx] * 60.0 / tempo, de7::rangeMin[0], de7::rangeMax[2]);
    }

    int rangeIndex (const KnobValues& k) const noexcept
    {
        if (rotaryIndex (k[de7::sync], (int) de7::syncNames.size()) > 0)
        {
            const auto t = tempoDelay();
            return t <= de7::rangeMax[0] ? 0 : (t <= de7::rangeMax[1] ? 1 : 2);
        }
        return k[de7::range] < 0.25f ? 0 : (k[de7::range] < 0.75f ? 1 : 2); // S / M / L
    }

    double de7RangeBits (const KnobValues& k) const noexcept { return (double) de7::rangeBits[rangeIndex (k)]; }

    double targetClock (const KnobValues& k) const noexcept
    {
        const auto r = rangeIndex (k);
        double seconds;
        if (rotaryIndex (k[de7::sync], (int) de7::syncNames.size()) > 0)
            seconds = tempoDelay();
        else
            seconds = de7::rangeMin[r] * std::pow (de7::rangeMax[r] / de7::rangeMin[r], std::clamp ((double) k[de7::delayTime], 0.0, 1.0));
        return (double) de7::rangeBits[r] / seconds;
    }

    void pushParams() noexcept
    {
        de7::LineParams p;
        p.clockHz = clock;
        p.lagBits = de7RangeBits (current);
        p.feedback = 1.02 * std::clamp ((double) current[de7::repeat], 0.0, 1.0);
        p.echo = current[de7::mode] >= 0.5f;
        p.hold = current[de7::infinite] >= 0.5f;
        p.add = current[de7::add] >= 0.5f;
        for (auto& l : lines)
            l.setParams (p);
    }

    int numCh = 2, counter = 0, stereoTail = 0;
    bool first = true, wasSame = false;
    double hostRate = 48000.0, osRate = 192000.0, smoothing = 0.1, tempo = 120.0, clock = 200e3;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    std::array<de7::DE7Line, 2> lines;
    std::array<double, 2> lastWet {};
    KnobValues current {};
    std::array<bool, kKnobsPerPedal> stepped {};
};
} // namespace pe
