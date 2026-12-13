#pragma once

#include "LovetoneParts.h"
#include "Pedal.h"

#include <vector>

namespace pe
{
namespace lt
{
/** Collector currents of a BJT pair whose emitters share a resistor to ground (a long-tailed
    pair, or two emitter followers into one load). Each transistor has its own emitter
    resistance (which includes the base resistor divided by beta). Ebers-Moll forward model,
    solved by bisection on the shared emitter voltage. */
inline std::pair<double, double> sharedEmitterCurrents (double vb1, double re1, double vb2, double re2, double rTail) noexcept
{
    constexpr double vt = 0.02585, is = 7e-15;
    const double lnIs = std::log (is);
    // current through one transistor for a given emitter voltage: vt*ln(I/Is) + re*I = vb - ve
    auto current = [&] (double u, double re)
    {
        if (u < 0.2)
            return is * std::exp (u / vt); // re drop negligible
        auto x = u > 0.72 ? std::log ((u - 0.62) / re) : lnIs + u / vt;
        for (int i = 0; i < 8; ++i)
        {
            const auto ex = std::exp (x);
            const auto g = vt * (x - lnIs) + re * ex - u;
            x -= g / (vt + re * ex);
        }
        return std::exp (x);
    };
    double lo = 0.0, hi = std::max ({ vb1, vb2, 0.0 });
    for (int i = 0; i < 30; ++i)
    {
        const auto ve = 0.5 * (lo + hi);
        if (ve / rTail > current (vb1 - ve, re1) + current (vb2 - ve, re2))
            hi = ve;
        else
            lo = ve;
    }
    const auto ve = 0.5 * (lo + hi);
    return { current (vb1 - ve, re1), current (vb2 - ve, re2) };
}

/** Lovetone "?" Flange With No Name (2000), from the Aion FX "Xenotron" trace (checked against
    an original). Discrete transistor/JFET circuit plus an MN3207 BBD and MN3102 clock:
    - Q1 buffer, Input Gain (100kB into R5 10k), Q2 gain stage (x4.7, rising to x19 above 5 kHz).
    - Space: Q3 splits the signal into inverted and in-phase copies; two LDRs crossfade them at
      Q4's base, driven in anti-phase by a long-tailed pair (Q13/Q14) from the LFO. The
      tremolo passes through zero and flips phase every cycle. Off = in-phase leg fully lit.
    - Time: Q5 sums the input (R33 39k) with the regeneration (R39 100k) into the BBD
      (R78 10k / C29 2n2 filter). The clock is an MN3102 with C31 100p and R81 120k in parallel
      with LDR4: Manual and the LFO (via Depth) fight over LED4's current through Q15/Q16,
      so Manual clockwise = darker LED = slower clock = longer delay. Q17 splits the BBD output:
      Action and Reaction (100kB pots across the splitter) pick anything from inverted to
      in-phase. Reaction goes through a 4.4 kHz Sallen-Key (Q7), the regen trim and LDR3 into
      Q8, whose diodes limit the oscillation it can reach past 9:00 / 3:00.
    - LFO: integrator (C24 470n) + Schmitt trigger, Rate 100kA from the reference to the
      square output into R58 39k. Space and Time each choose triangle or square.
    - Mono: the Time output is mixed into the Space output through R26 39k. Stereo: left is
      the Space output, right the Time output (wet only while Time is on).
    Signal in volts. */
class FlangeCircuit
{
public:
    struct Controls
    {
        double inputGain = 0.8, action = 0.85, reaction = 0.5, rate = 0.4, depth = 0.6, manual = 0.5;
        bool spaceSquare = false, timeSquare = false, stereo = false, space = false, time = true;
    };

    static constexpr int controlInterval = 8; // LED/LDR network updated every 8 samples

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const auto controlRate = fs / controlInterval;
        for (auto* l : { &ldr1, &ldr2, &ldr4 })
        {
            l->rDark = 20e6;     // NSL-19M51: 20M dark, 20-100k lit
            l->rAt1mA = 40e3;
            l->gamma = 0.8;
            l->tauOn = 0.010;
            l->tauOff = 0.045;
            l->prepare (controlRate);
        }
        timeGateCoeff = onePole (0.04, fs);

        delay.assign ((size_t) juce::nextPowerOfTwo ((int) std::ceil (0.02 * fs) + 8), 0.0);
        mask = (int) delay.size() - 1;

        inHpCoeff = std::exp (-2.0 * pi * 8.0 / fs);
        q2ShelfG = std::tan (pi * std::min (0.45 * fs, 1.0 / (2.0 * pi * 330.0 * 100e-9)) / fs);
        bbdInG = std::tan (pi * std::min (0.45 * fs, 1.0 / (2.0 * pi * 10e3 * 2.2e-9)) / fs);
        // Sallen-Key in the regeneration path: R41 10k, R42 39k, C20 3n3, C19 1n
        const auto skHz = 1.0 / (2.0 * pi * std::sqrt (10e3 * 39e3 * 3.3e-9 * 1e-9));
        skG = std::tan (pi * std::min (0.45 * fs, skHz) / fs);
        skK = 1.0 / 0.73;
        reset();
    }

    void reset()
    {
        std::fill (delay.begin(), delay.end(), 0.0);
        writePos = 0;
        lfo = {};
        inHpX = inHpY = q2Shelf = bbdIn = bbdOut = sk1 = sk2 = fb = 0.0;
        counter = 0;
        first = true;
        timeGate = ctl.time ? 1.0 : 0.0;
    }

    void setControls (const Controls& c) { ctl = c; }

    static double rateHz (double v) noexcept
    {
        // integrator slope t * Vsat / (Rs * C24), Schmitt thresholds +-Vsat * 10k/39k
        const auto t = 0.003 + 0.997 * audioTaper (v);
        const auto rs = 39e3 + 100e3 * t * (1.0 - t);
        return t / (4.0 * (10.0 / 39.0) * rs * 470e-9);
    }

    /** One mono input sample in, a left/right pair out. */
    std::pair<double, double> process (double in) noexcept
    {
        if (counter == 0)
            updateControlNetwork();
        const auto frac = (double) counter / controlInterval;
        counter = (counter + 1) % controlInterval;

        lfo.advance (rateHz (ctl.rate), fs);

        // Input coupling and Q1 buffer
        const auto hp = inHpCoeff * (inHpY + in - inHpX);
        inHpX = in;
        inHpY = hp;

        // Input Gain: 100kB from Q1 (R4 330R) with R5 10k (and Q2's base) from the wiper to ground
        const auto g = std::clamp (ctl.inputGain, 0.0, 1.0);
        const auto lower = parallel (100e3 * g + 1.0, 9.56e3);
        const auto x = hp * lower / (lower + 100e3 * (1.0 - g) + 330.0);

        // Q2: -R7 / (R8 || (R9 + C5)); the C5 branch is a 4.8 kHz high-pass current
        const auto v = (x - q2Shelf) * q2ShelfG / (1.0 + q2ShelfG);
        const auto lp = v + q2Shelf;
        q2Shelf = lp + v;
        auto s = -(4.7 * x + (4.7e3 / 330.0) * (x - lp));
        s = s > 0.0 ? 3.9 * std::tanh (s / 3.9) : 4.2 * std::tanh (s / 4.2); // collector swing ~5.1 V +-4

        // ---- Time: Q5 sums the input and the regeneration into the BBD
        const auto gate = 0.676 * s + 0.264 * fb;
        auto drive = 0.92 * gate;
        drive = 1.6 * std::tanh (drive / 1.6); // BBD headroom / D5-D6
        const auto vIn = (drive - bbdIn) * bbdInG / (1.0 + bbdInG);
        const auto bbdFiltered = vIn + bbdIn;
        bbdIn = bbdFiltered + vIn;
        delay[(size_t) writePos] = bbdFiltered;

        const auto d = juce::jmap (frac, prevDelay, nextDelay);
        const auto raw = readDelay (d);
        writePos = (writePos + 1) & mask;
        const auto og = juce::jmap (frac, prevOutG, nextOutG);
        const auto vo = (raw - bbdOut) * og / (1.0 + og);
        const auto y = vo + bbdOut;
        bbdOut = y + vo;

        // Q17 splitter -> Action (to the Time output) and Reaction (regeneration) wipers
        const auto split = 0.9 * y;
        const auto actionSig = (2.0 * std::clamp (ctl.action, 0.0, 1.0) - 1.0) * split;
        const auto r = 2.0 * std::clamp (ctl.reaction, 0.0, 1.0) - 1.0;

        // Sallen-Key low-pass (TPT state variable form)
        const auto hpS = (r * split - (skK + skG) * sk1 - sk2) / (1.0 + skG * (skK + skG));
        const auto bp = skG * hpS + sk1;
        sk1 = skG * hpS + bp;
        const auto lpS = skG * bp + sk2;
        sk2 = skG * bp + lpS;
        // Q8 + D2/D3: loop gain r / 0.6 (oscillates past 9:00 / 3:00), limited to ~0.7 V
        timeGate += timeGateCoeff * ((ctl.time ? 1.0 : 0.0) - timeGate); // LDR3 lit while Time is on
        fb = 0.7 * std::tanh (timeGate * lpS / (0.6 * 0.264 * 0.92 * 0.9) / 0.7);

        const auto timeSig = ctl.time ? actionSig : 0.9 * s; // bypassed Time: in-phase copy

        // ---- Space: inverted (LDR1) and in-phase (LDR2) legs into Q4's base
        const auto g1 = juce::jmap (frac, prevG1, nextG1), g2 = juce::jmap (frac, prevG2, nextG2);
        constexpr double gLoad = 1.0 / 350e3, gTime = 1.0 / 39e3;
        const auto legs = g2 * 0.9 * s - g1 * 0.9 * s;
        const auto spaceMono = 0.98 * (legs + gTime * timeSig) / (g1 + g2 + gLoad + gTime);
        if (! ctl.stereo)
            return { spaceMono, spaceMono };
        const auto spaceOnly = 0.98 * legs / (g1 + g2 + gLoad);
        return { spaceOnly, timeSig };
    }

    double currentDelayMs() const noexcept { return 1000.0 * nextDelay / fs; }

private:
    static double parallel (double a, double b) noexcept { return a * b / (a + b); }

    double readDelay (double samples) const noexcept
    {
        // 4-point Hermite; the newest sample (just written) sits at writePos
        const auto pos = (double) writePos - samples;
        const auto i = (int) std::floor (pos);
        const auto t = pos - i;
        auto at = [this] (int k) { return delay[(size_t) (k & mask)]; };
        const auto xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const auto c1 = 0.5 * (x1 - xm1);
        const auto c2 = xm1 - 2.5 * x0 + 2.0 * x1 - 0.5 * x2;
        const auto c3 = 0.5 * (x2 - xm1) + 1.5 * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    void updateControlNetwork() noexcept
    {
        constexpr double vc = 8.7, vd = 0.5 * vc, vsat = 3.6;
        const auto tri = -2.564 * (10.0 / 39.0) * vsat * lfo.triangle(); // IC2A
        const auto sq = vsat * lfo.square();

        // Time: Q15 (Manual, via R73 120k) and Q16 (Depth wiper) share R72 330R; LED4 on Q15
        const auto timeLfo = ctl.timeSquare ? sq * 100e3 / 122e3 : tri; // square through R62 22k
        const auto vb16 = vd + audioTaper (ctl.depth) * timeLfo;
        const auto m = std::clamp (ctl.manual, 0.0, 1.0);
        const auto vb15 = vc * (100e3 * (1.0 - m) + 68e3) / 168e3;
        const auto [i15, i16] = sharedEmitterCurrents (vb15, 47.0 + 120e3 / 500.0, vb16, 47.0 + 50.0, 330.0);
        juce::ignoreUnused (i16);
        const auto rClock = parallel (120e3, ldr4.process (1000.0 * i15));
        const auto clockHz = std::min (1.0e6, 1.0 / (2.49 * rClock * 100e-12)); // MN3102, C31 100p
        const auto delaySamples = std::clamp (1024.0 / (2.0 * clockHz) * fs, 2.0, (double) delay.size() - 4.0);

        // Space: long-tailed pair Q13/Q14 (1k each, R68 2k2); Q13's base grounded when Space is off
        const auto spaceLfo = ctl.spaceSquare ? sq : tri;
        const auto vb13 = ctl.space ? vd + spaceLfo : 0.0;
        const auto [i13, i14] = sharedEmitterCurrents (vb13, 1e3 + 39e3 / 500.0, vd, 1e3, 2.2e3);
        const auto g1 = 1.0 / ldr1.process (1000.0 * i13) + 1.0 / 2.2e6;
        const auto g2 = 1.0 / ldr2.process (1000.0 * i14) + 1.0 / 2.2e6;

        // BBD output filter (R83/R85 10k, C35 2n2) and the clock's own sample-and-hold roll-off
        const auto outHz = std::min ({ 14.5e3, 0.22 * clockHz, 0.45 * fs });
        const auto outG = std::tan (pi * outHz / fs);

        if (first)
        {
            prevDelay = delaySamples;
            prevG1 = g1;
            prevG2 = g2;
            prevOutG = outG;
            first = false;
        }
        else
        {
            prevDelay = nextDelay;
            prevG1 = nextG1;
            prevG2 = nextG2;
            prevOutG = nextOutG;
        }
        nextDelay = delaySamples;
        nextG1 = g1;
        nextG2 = g2;
        nextOutG = outG;
    }

    double fs = 48000.0;
    Controls ctl;
    Lfo lfo;
    Ldr ldr1, ldr2, ldr4;
    std::vector<double> delay;
    int writePos = 0, mask = 0, counter = 0;
    bool first = true;
    double inHpCoeff = 0, inHpX = 0, inHpY = 0, q2ShelfG = 0.1, q2Shelf = 0;
    double bbdInG = 0.1, bbdIn = 0, bbdOut = 0, skG = 0.1, skK = 1.4, sk1 = 0, sk2 = 0, fb = 0;
    double timeGate = 1.0, timeGateCoeff = 0.01;
    double prevDelay = 100, nextDelay = 100, prevG1 = 0, nextG1 = 0, prevG2 = 0, nextG2 = 0;
    double prevOutG = 0.5, nextOutG = 0.5;
};
} // namespace lt

class LovetoneFlange final : public Pedal
{
public:
    enum Knob { inputGain, action, reaction, rate, depth, manual, lfoShape, stereo, space, time };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto bipolar = [] (float v) { return juce::String (juce::roundToInt ((2.0f * v - 1.0f) * 100.0f)) + "%"; };
        auto onOff = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        PedalInfo info { "lovetoneflange", "Flange With No Name", "Lovetone",
                         juce::Colour (0xff5d3a98), juce::Colour (0xfff2a6dc),
                         {
                             { "I/P Gain", 0.9f, dial },
                             { "Action", 0.85f, bipolar },
                             { "Reaction", 0.5f, bipolar },
                             { "Rate", 0.45f, [] (float v) { return juce::String (lt::FlangeCircuit::rateHz (v), 2) + " Hz"; } },
                             { "Depth", 0.75f, dial },
                             { "Manual", 0.8f, dial },
                             { "LFO Shape", 0.0f, [] (float v) { return shapeNames()[(size_t) rotaryIndex (v, 4)]; } },
                             { "Stereo", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Stereo" : "Mono"); } },
                             { "Space", 0.0f, onOff },
                             { "Time", 1.0f, onOff },
                         } };
        info.knobs[lfoShape].rotaryNames = shapeNames();
        info.knobs[stereo].isSwitch = true;
        for (auto k : { space, time })
        {
            info.knobs[(size_t) k].isSwitch = true;
            info.knobs[(size_t) k].isFootswitch = true;
        }
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        numCh = juce::jlimit (1, 2, numChannels);
        circuit.prepare (sampleRate);
        for (auto* s : { &gainSm, &actionSm, &reactionSm, &rateSm, &depthSm, &manualSm })
            s->reset (sampleRate, 0.05);
        first = true;
    }

    void reset() override
    {
        circuit.reset();
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        const std::array<std::pair<juce::SmoothedValue<float>*, int>, 6> pots {
            { { &gainSm, inputGain }, { &actionSm, action }, { &reactionSm, reaction },
              { &rateSm, rate }, { &depthSm, depth }, { &manualSm, manual } }
        };
        for (auto& [sm, k] : pots)
        {
            sm->setTargetValue (knobs[(size_t) k]);
            if (first)
                sm->setCurrentAndTargetValue (knobs[(size_t) k]);
        }
        first = false;

        lt::FlangeCircuit::Controls c;
        const auto shape = rotaryIndex (knobs[lfoShape], 4); // Space / Time
        c.spaceSquare = shape >= 2;
        c.timeSquare = shape == 1 || shape == 3;
        c.stereo = knobs[stereo] >= 0.5f;
        c.space = knobs[space] >= 0.5f;
        c.time = knobs[time] >= 0.5f;

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto* l = block.getChannelPointer (0);
        auto* r = channels > 1 ? block.getChannelPointer (1) : nullptr;
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            c.inputGain = gainSm.getNextValue();
            c.action = actionSm.getNextValue();
            c.reaction = reactionSm.getNextValue();
            c.rate = rateSm.getNextValue();
            c.depth = depthSm.getNextValue();
            c.manual = manualSm.getNextValue();
            circuit.setControls (c);
            const auto in = r != nullptr ? 0.5 * ((double) l[i] + (double) r[i]) : (double) l[i]; // mono input jack
            const auto [outL, outR] = circuit.process (in);
            l[i] = (float) outL;
            if (r != nullptr)
                r[i] = (float) outR;
        }
    }

    static std::vector<juce::String> shapeNames() { return { "Tri/Tri", "Tri/Sq", "Sq/Tri", "Sq/Sq" }; }

private:
    int numCh = 2;
    bool first = true;
    lt::FlangeCircuit circuit;
    juce::SmoothedValue<float> gainSm, actionSm, reactionSm, rateSm, depthSm, manualSm;
};
} // namespace pe
