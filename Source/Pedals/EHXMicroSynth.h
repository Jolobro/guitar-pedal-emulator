#pragma once

#include "EHXParts.h"
#include "Pedal.h"

#include <array>
#include <cmath>

namespace pe
{
namespace ehx
{
/** Generic TPT state-variable filter: low-, band- and high-pass from one cutoff and Q. */
struct Svf
{
    double g = 0.1, k = 1.414, s1 = 0.0, s2 = 0.0;
    double lp = 0.0, bp = 0.0, hp = 0.0;

    void set (double hz, double q, double fs) noexcept
    {
        g = std::tan (pi * std::clamp (hz, 1.0, 0.45 * fs) / fs);
        k = 1.0 / std::max (0.05, q);
    }
    void process (double x) noexcept
    {
        hp = (x - (k + g) * s1 - s2) / (1.0 + g * (k + g));
        bp = g * hp + s1;
        s1 = g * hp + bp;
        lp = g * bp + s2;
        s2 = g * bp + lp;
    }
    void reset() noexcept { s1 = s2 = lp = bp = hp = 0.0; }
};

/** Electro-Harmonix Micro Synthesizer (1978; the XO reissue is the same circuit), modelled
    from Rob Strand's analysis of the EC6000 schematic ("EH Microsynth Analysis", V1.0, 2003,
    reposted on the madbeanpedals forum) and the EHX manual. Signal in volts.
    - Preamp: x1..x22 (the internal GAIN TRIM, factory set for single coils), rails +8 / -10 V.
    - GUITAR: the preamp output straight to the pre-VCF mixer.
    - Everything else hangs off a 700 Hz 3rd-order low-pass (750 Hz + 681 Hz Q 1.48) that keeps
      the fundamental. Factory trim guessed at x12: enough for single coils to slam the
      square stage into its rails.
    - Full-wave rectifier (HP 56.4 Hz in, gain 1.8, negative output, LP 3.27 kHz out, SQUELCH
      trim offset -65.5..+81.8 mV): high-passed (469 Hz, Q 0.45) it is the OCTAVE voice.
    - Level detector: the rectified signal through a 4th-order smoother (56.3 Hz Q 0.457 +
      42.66 Hz Q 1.26), then a log amp Vlog = 2.404 + 0.1976 ln(1 - Vf / 0.455), a 73.93 Hz
      high-pass (differentiates: + pulse at a note's start, - pulse at its end), the TRIGGER
      divider and two comparators: attack > 11.4 mV, stop < -8.45 mV. A low-level squelch goes
      high when the smoother is above -12.2 mV (no signal).
    - Square-wave envelope: the rectifier through a 58.1 Hz one-pole into an ideal-diode peak
      detector (attack 1.03 ms). It holds; it decays toward 0 with 32 ms while the squelch is
      high, and 564 ms after a stop pulse. So the square's level is set by how hard the note
      was picked, as the manual says.
    - SQUARE WAVE: the 700 Hz LPF output through a 58.95 Hz high-pass and a x10 inverting stage
      that clips on the rails, a low-Q band-pass, then amplitude-modulated by that envelope.
    - VCF: an upward-sweeping 3rd-order low-pass (one pole + a resonant 2-pole OTA section). Each
      attack pulse resets the sweep to START; it then glides to STOP at RATE.
    - Output attack generator: ATTACK DELAY fades the voices in after each attack pulse.
    Guesses (Strand's notes stop before the sub-octave, the VCF and the output stage): the
    sub-octave is a flip-flop toggled by the square stage (Schmitt at +/-1 V) and shares the
    square's envelope and band-pass; the band-pass is 100 Hz..3 kHz; Start/Stop 70 Hz..5.5 kHz
    (log sliders), the glide an RC charge (linear in Hz) with tau 1.5 s..4 ms; Q 0.6..9;
    Attack Delay tau 0.3 ms..0.7 s; Trigger a linear divider; the voice mixer weights; the OTA
    soft limits; Squelch trim at mid (+8.2 mV); 2x oversampled. */
class MicroSynthCircuit
{
public:
    struct Controls
    {
        double guitar = 0.5, octave = 0.0, sub = 0.5, square = 0.5;
        double attack = 0.0, resonance = 0.5, start = 0.2, stop = 0.8, rate = 0.5, trigger = 0.5;
        double gainTrim = 0.5;
    };

    static double startStopHz (double v) noexcept { return expRange (v, 70.0, 5500.0); }
    static double sweepTau (double v) noexcept { return expRange (v, 1.5, 0.004); }
    static double attackTau (double v) noexcept { return expRange (v, 0.0003, 0.7); }
    static double resonanceQ (double v) noexcept { return expRange (v, 0.6, 9.0); }
    static double preampGain (double v) noexcept { return expRange (v, 1.0, 22.0); }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        fundLp1.setHz (750.0, fs);
        fundLp2.set (681.0, 1.48, fs);
        rectInHp.setHz (56.4, fs);
        rectOutLp.setHz (3270.0, fs);
        octaveHp.set (469.1, 0.4496, fs);
        smooth1.set (56.3, 0.4572, fs);
        smooth2.set (42.66, 1.2618, fs);
        logHp.setHz (73.93, fs);
        envLp.setHz (58.1, fs);
        squareHp.setHz (58.95, fs);
        bandHp.setHz (100.0, fs);
        bandLp.setHz (3000.0, fs);
        subHp.setHz (100.0, fs);
        subLp.setHz (3000.0, fs);
        outHp.setHz (20.0, fs);
        kEnvAttack = 1.0 - std::exp (-1.0 / (0.00103 * fs));
        kSquelch = 1.0 - std::exp (-1.0 / (0.032 * fs));
        kStop = 1.0 - std::exp (-1.0 / (0.564 * fs));
        kReset = 1.0 - std::exp (-1.0 / (0.0008 * fs));
        reset();
    }

    void reset()
    {
        for (auto* f : { &fundLp1, &rectInHp, &rectOutLp, &logHp, &envLp, &squareHp, &bandHp, &bandLp, &subHp, &subLp, &vcfPole, &outHp })
            f->reset();
        for (auto* f : { &fundLp2, &octaveHp, &smooth1, &smooth2, &vcf })
            f->reset();
        logHp.reset (2.404 + 0.1976 * std::log (1.0 - squelchOffset / 0.455));
        env = 0.0;
        stopLatched = false;
        attackHigh = false;
        sweep = 1.0; // parked at STOP until the first note
        vca = 1.0;
        flip = 1.0;
        flipArmed = true;
    }

    void setControls (const Controls& c) noexcept { ctl = c; }

    /** For tests: 1 while the attack comparator is high. */
    bool attackPulse() const noexcept { return attackHigh; }
    double sweepPosition() const noexcept { return sweep; }
    double cutoffHz() const noexcept { return fcNow; }
    double squareEnvelope() const noexcept { return -env; }

    double process (double vin) noexcept
    {
        // ---- preamp (rails +8 / -10 V, op-amps swing to ~1.3 V short of them)
        const auto pre = rail (vin * preampGain (ctl.gainTrim));

        // ---- the fundamental filter
        fundLp2.process (fundLp1.lowpass (pre));
        const auto fund = fundLp2.lp;

        // ---- full-wave rectifier: negative output plus the squelch trim's offset
        auto rect = -1.8 * std::abs (rectInHp.highpass (fund)) + squelchOffset;
        rect = rectOutLp.lowpass (rect);

        // ---- octave up
        octaveHp.process (rect);
        const auto octaveVoice = 2.2 * octaveHp.hp;

        // ---- level detector, log amp and the two trigger comparators
        smooth1.process (rect);
        smooth2.process (smooth1.lp);
        const auto vf = smooth2.lp;
        const bool squelch = vf > -0.0122;
        const auto vlog = 2.404 + 0.1976 * std::log (std::max (1.0e-6, 1.0 - vf / 0.455));
        const auto trig = logHp.highpass (vlog) * std::clamp (ctl.trigger, 0.0, 1.0);
        const bool attackNow = trig > 0.0114;
        const bool stopNow = trig < -0.00845;
        if (attackNow)
            stopLatched = false;
        else if (stopNow)
            stopLatched = true;
        attackHigh = attackNow;

        // ---- square-wave envelope (negative, like the rectifier)
        const auto er = envLp.lowpass (rect);
        if (er < env)
            env += (er - env) * kEnvAttack;
        else if (squelch && stopLatched)
            env -= env * (kSquelch + kStop - kSquelch * kStop);
        else if (squelch)
            env -= env * kSquelch;
        else if (stopLatched)
            env -= env * kStop;
        env = std::min (env, 0.0);
        const auto envGain = -env / 1.15; // ~ the picked note's peak amplitude, in volts

        // ---- square wave: x10 inverting, clips on the rails
        const auto sq = rail (-10.0 * squareHp.highpass (fund));
        const auto squareVoice = bandLp.lowpass (bandHp.highpass (sq / 6.7)) * envGain;

        // ---- sub-octave: a flip-flop toggled by the square stage
        if (flipArmed && sq > 1.0)
        {
            flip = -flip;
            flipArmed = false;
        }
        else if (sq < -1.0)
            flipArmed = true;
        const auto subVoice = subLp.lowpass (subHp.highpass (flip)) * envGain;

        // ---- pre-VCF mixer (slide pots, log)
        const auto mix = audioTaper (ctl.guitar) * pre + audioTaper (ctl.octave) * octaveVoice
                       + audioTaper (ctl.sub) * 1.1 * subVoice + audioTaper (ctl.square) * 1.1 * squareVoice;

        // ---- sweep generator: held at START while the attack comparator is high
        if (attackHigh)
            sweep += (0.0 - sweep) * kReset;
        else
            sweep += (1.0 - sweep) * (1.0 - std::exp (-1.0 / (sweepTau (ctl.rate) * fs)));
        const auto f0 = startStopHz (ctl.start), f1 = startStopHz (ctl.stop);
        fcNow = f0 + (f1 - f0) * sweep;

        // ---- VCF: one pole + a resonant OTA 2-pole, soft limits for the OTAs
        constexpr double vOta = 1.6;
        const auto q = resonanceQ (ctl.resonance);
        vcfPole.setHz (fcNow, fs);
        vcf.set (fcNow, q, fs);
        const auto x = vOta * std::tanh (0.5 * mix / vOta);
        vcf.process (vcfPole.lowpass (x));
        vcf.s1 = vOta * 1.5 * std::tanh (vcf.s1 / (vOta * 1.5));
        // "Higher settings ... add a slight boost": the resonant peak, part made up
        const auto filtered = vcf.lp * (1.0 + 0.25 * ctl.resonance) / std::sqrt (std::max (1.0, q * 0.6));

        // ---- output attack generator
        const auto tauA = attackTau (ctl.attack);
        const auto dip = std::clamp ((tauA - 0.002) / 0.01, 0.0, 1.0); // short settings don't chop the pick
        if (attackHigh)
            vca += ((1.0 - dip) - vca) * kReset;
        else
            vca += (1.0 - vca) * (1.0 - std::exp (-1.0 / (tauA * fs)));

        // back to roughly guitar level (the preamp's nominal x12 and the mixer's /2 undone)
        return outHp.highpass (2.0 * filtered * vca / 12.0);
    }

private:
    static double rail (double v) noexcept
    {
        // +6.7 / -8.7 V output swing; op-amps clip hard, with a knee of a few hundred mV
        const auto lim = v >= 0.0 ? 6.7 : 8.7;
        const auto r = std::pow (std::abs (v) / lim, 8.0);
        return v / std::pow (1.0 + r, 1.0 / 8.0);
    }

    static constexpr double squelchOffset = 0.0082;

    double fs = 96000.0;
    Controls ctl;
    OnePole fundLp1, rectInHp, rectOutLp, logHp, envLp, squareHp, bandHp, bandLp, subHp, subLp, vcfPole, outHp;
    Svf fundLp2, octaveHp, smooth1, smooth2, vcf;
    double kEnvAttack = 0.01, kSquelch = 0.001, kStop = 0.0001, kReset = 0.01;
    double env = 0.0, sweep = 1.0, vca = 1.0, flip = 1.0, fcNow = 1000.0;
    bool stopLatched = false, attackHigh = false, flipArmed = true;
};
} // namespace ehx

class EHXMicroSynth final : public Pedal
{
public:
    enum Knob { trigger, subOctave, guitar, octave, squareWave, attackDelay, resonance, startFreq, stopFreq, rate, gainTrim };

    static PedalInfo makeInfo()
    {
        using C = ehx::MicroSynthCircuit;
        auto tenths = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto hz = [] (float v)
        {
            const auto f = C::startStopHz (v);
            return f >= 1000.0 ? juce::String (f / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz";
        };
        auto ms = [] (double s) { return s >= 1.0 ? juce::String (s, 2) + " s" : juce::String (s * 1000.0, s < 0.01 ? 1 : 0) + " ms"; };
        PedalInfo info { "ehxmicrosynth", "Micro Synthesizer", "Electro-Harmonix",
                         juce::Colour (0xffcfd0cd), juce::Colour (0xff1b1c1e),
                         {
                             { "Trigger", 0.5f, tenths },
                             { "Sub Octave", 0.6f, tenths },
                             { "Guitar", 0.5f, tenths },
                             { "Octave", 0.0f, tenths },
                             { "Square Wave", 0.5f, tenths },
                             { "Attack Delay", 0.0f, [ms] (float v) { return ms (C::attackTau (v)); } },
                             { "Resonance", 0.5f, tenths },
                             { "Start Freq", 0.2f, hz },
                             { "Stop Freq", 0.75f, hz },
                             { "Rate", 0.5f, [ms] (float v) { return ms (C::sweepTau (v)); } },
                             { "Gain Trim", 0.8f, [] (float v) { return "x" + juce::String (C::preampGain (v), 1); } },
                         } };
        return info;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        numCh = juce::jmax (1, numChannels);
        oversampling.initProcessing ((size_t) juce::jmax (1, maxBlockSize));
        circuit.prepare (sampleRate * 2.0);
        mono.setSize (1, juce::jmax (1, maxBlockSize));
        for (auto& s : smoothed)
            s.reset (sampleRate * 2.0, 0.03);
        first = true;
    }

    void reset() override
    {
        oversampling.reset();
        circuit.reset();
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        for (size_t k = 0; k < smoothed.size(); ++k)
        {
            if (first)
                smoothed[k].setCurrentAndTargetValue (knobs[k]);
            else
                smoothed[k].setTargetValue (knobs[k]);
        }
        first = false;

        const auto n = block.getNumSamples();
        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        auto* m = mono.getWritePointer (0);
        for (size_t i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (size_t ch = 0; ch < channels; ++ch)
                s += block.getSample ((int) ch, (int) i);
            m[i] = s / (float) channels; // mono pedal
        }

        juce::dsp::AudioBlock<float> monoBlock (mono.getArrayOfWritePointers(), 1, n);
        auto up = oversampling.processSamplesUp (monoBlock);
        auto* u = up.getChannelPointer (0);
        ehx::MicroSynthCircuit::Controls c;
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            c.trigger = smoothed[trigger].getNextValue();
            c.guitar = smoothed[guitar].getNextValue();
            c.sub = smoothed[subOctave].getNextValue();
            c.octave = smoothed[octave].getNextValue();
            c.square = smoothed[squareWave].getNextValue();
            c.attack = smoothed[attackDelay].getNextValue();
            c.resonance = smoothed[resonance].getNextValue();
            c.start = smoothed[startFreq].getNextValue();
            c.stop = smoothed[stopFreq].getNextValue();
            c.rate = smoothed[rate].getNextValue();
            c.gainTrim = smoothed[gainTrim].getNextValue();
            circuit.setControls (c);
            u[i] = (float) circuit.process (u[i]);
        }
        oversampling.processSamplesDown (monoBlock);

        for (size_t ch = 0; ch < channels; ++ch)
            for (size_t i = 0; i < n; ++i)
                block.setSample ((int) ch, (int) i, m[i]);
    }

private:
    int numCh = 2;
    bool first = true;
    ehx::MicroSynthCircuit circuit;
    juce::dsp::Oversampling<float> oversampling { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true };
    juce::AudioBuffer<float> mono;
    std::array<juce::SmoothedValue<float>, 11> smoothed;
};
} // namespace pe
