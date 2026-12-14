#pragma once

// EarthQuaker Devices Rainbow Machine (V2, 2020 manual EQDRMV2-EU-R3): a polyphonic pitch
// shifter with regeneration. It's a digital pedal, so its sound comes from DSP firmware and EQD
// publish no schematic. This model follows two sources:
//  - The madbean "Rainbow Puker" schematic (2024), a PCB trace of the PedalPCB "Leprechaun" clone:
//    a Spin FV-1 running its built-in "pitch shift" program (S0 = S1 = 1, S2 = 0), clocked by a
//    CD4069 RC oscillator whose timing resistor is the TRACK pot, so Tracking changes the FV-1's
//    SAMPLE RATE. The FV-1's two outputs are the two voices, each through its own level pot into
//    an inverting summer, then a passive pot-and-47n low pass (TONE) mixed with the dry signal.
//    MAGIC is an analog loop: the primary output through a gain stage with 1N914 diodes and 2n2
//    across it, back into the FV-1 input.
//  - The V2 manual for the control behaviour: Pitch a 4th down .. a 3rd up, noon = unison;
//    Primary/Secondary are levels with unity at about 2 o'clock (more boosts); Secondary is an
//    octave above the harmony when Pitch is above noon, below when under noon, and an extra chorus
//    voice at noon; Tracking fully CW tracks tightly, CCW lags more; Magic is regeneration of the
//    Primary and Secondary mix, active only with the Magic switch on; Tone CW = full bandwidth.
//
// The model, per channel:
//   input -> FV-1 ADC (decimation filter at 0.45 x the FV-1 clock, clips at full scale)
//   -> FV-1 at its own clock rate: a 2048-sample delay line read by crossfading two-tap pitch
//      shifters (one for the primary, three for the secondary: octave up / octave down / chorus)
//   -> DAC (reconstruction low pass at 0.45 x clock) -> TONE -> + dry.
//   With Magic on, the wet mix goes round a loop (gain set by Magic, 16 Hz high pass, 3.4 kHz
//   low pass, diode clip) back into the FV-1 input, so each pass is shifted again: trails rise
//   above noon and fall below it, and high settings self-oscillate and distort.
//
// Judgment calls (no source says): the FV-1 clock range 13.2-48 kHz (the clone's 25k TRACK
// rheostat in a 1/(2.2 RC) oscillator, scaled so fully CW is 48 kHz); the 2048-sample shifter
// window (so the wet lags ~21 ms CW .. ~78 ms CCW on average); the third up is a major third
// (+4 semitones, the FV-1 ROM program's range); the "slightly imperfect" drift (+/-7 cents on the
// primary, +/-12 on the chorus voice); the loop gain (Magic fully up = 1.6x the wet mix) and
// filters; the diode clip at half the ADC's full scale; and the FV-1's -96 dB noise floor, which
// is what seeds self-oscillation with no input. Not modelled: the EXP jack (automate Pitch
// instead), Flexi-Switch momentary use (the Magic switch latches; tap it twice instead), the
// relay bypass. The V2 manual's control list also says Secondary is "not present at noon" with an
// octave down CCW / up CW, which reads like the V1 text and contradicts its own description: the
// model follows the description (Secondary is a level, the Pitch knob picks up or down).

#include "Pedal.h"

#include <cmath>

namespace pe
{
namespace eqd
{
constexpr double pi = juce::MathConstants<double>::pi;

/** Primary voice interval in semitones: -5 (a 4th down) fully CCW, 0 at noon, +4 (a major 3rd up) fully CW. */
inline double pitchSemitones (float v) noexcept
{
    const double d = (double) v - 0.5;
    return d >= 0.0 ? 8.0 * d : 10.0 * d;
}

/** FV-1 sample clock from the Tracking knob: the clone's CD4069 RC oscillator, f = 1 / (2.2 R C),
    R = 9.47k + 25k rheostat (fully CW = 0), C = 1n. 48 kHz CW, 13.2 kHz CCW. */
inline double clockHz (float tracking) noexcept
{
    const double r = 9.47e3 + 25.0e3 * (1.0 - (double) juce::jlimit (0.0f, 1.0f, tracking));
    return 1.0 / (2.2 * r * 1.0e-9);
}

constexpr int windowSamples = 2048; // the pitch shifter's crossfade window, in FV-1 samples

/** Average lag of the wet signal behind the dry, in ms, at a Tracking setting. */
inline double lagMs (float tracking) noexcept { return 1000.0 * 0.5 * windowSamples / clockHz (tracking); }

/** A voice level pot: unity at about 2 o'clock (0.7 of the travel), louder above. */
inline double levelGain (float v) noexcept { return (double) v / 0.7; }

/** Tone: lug 1 from the summer, wiper to 47n, lug 3 to the 10k into the output stage's virtual
    earth. Level stays put; the corner moves: fc = 20k / (2 pi 47n Ra (20k - Ra)), Ra = 10k (1 - v). */
inline double toneHz (float v) noexcept
{
    const double ra = juce::jmax (1.0, 10.0e3 * (1.0 - (double) v));
    return 20.0e3 / (2.0 * pi * 47.0e-9 * ra * (20.0e3 - ra));
}

inline juce::String formatPitch (float v)
{
    const double s = pitchSemitones (v);
    if (std::abs (s) < 0.05)
        return "Unison";
    return (s > 0.0 ? "+" : "") + juce::String (s, 1) + " st";
}

/** Second-order Butterworth low pass (RBJ) in two cascaded sections = 4th order. */
struct LowPass4
{
    struct Section
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void set (double fc, double fs, double q) noexcept
        {
            fc = juce::jlimit (10.0, 0.49 * fs, fc);
            const double w = 2.0 * pi * fc / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
            const double a0 = 1.0 + alpha;
            b0 = (1.0 - cw) * 0.5 / a0;
            b1 = (1.0 - cw) / a0;
            b2 = b0;
            a1 = -2.0 * cw / a0;
            a2 = (1.0 - alpha) / a0;
        }
        double process (double x) noexcept
        {
            const double y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
    } s1, s2;

    void set (double fc, double fs) noexcept { s1.set (fc, fs, 0.5412); s2.set (fc, fs, 1.3066); }
    void reset() noexcept { s1.z1 = s1.z2 = s2.z1 = s2.z2 = 0.0; }
    double process (double x) noexcept { return s2.process (s1.process (x)); }
};

/** One crossfading two-tap delay-line pitch shifter (the classic FV-1 pitch shift): the delay
    ramps at (1 - ratio) samples per sample through one window; a second tap half a window away
    takes over (sin^2 / cos^2) while the first wraps. */
struct Shifter
{
    double ramp = 0.5 * windowSamples; // 0 .. window

    double process (const float* buf, int mask, int writePos, double ratio) noexcept
    {
        constexpr double w = (double) windowSamples, minDelay = 2.0;
        ramp += 1.0 - ratio;
        if (ramp >= w) ramp -= w;
        if (ramp < 0.0) ramp += w;
        double rampB = ramp + 0.5 * w;
        if (rampB >= w) rampB -= w;
        const double ga = std::sin (pi * ramp / w);
        const double wa = ga * ga;
        return wa * read (buf, mask, writePos, minDelay + ramp) + (1.0 - wa) * read (buf, mask, writePos, minDelay + rampB);
    }

    /** Linear interpolation, as the FV-1 does. */
    static double read (const float* buf, int mask, int writePos, double delay) noexcept
    {
        const double pos = (double) writePos - delay;
        const double fl = std::floor (pos);
        const int i = (int) fl;
        const double f = pos - fl;
        return (1.0 - f) * (double) buf[i & mask] + f * (double) buf[(i + 1) & mask];
    }
};

/** The FV-1 and its analog surroundings for one channel. */
class RainbowCore
{
public:
    static constexpr int bufferSize = 4096, mask = bufferSize - 1;

    void reset() noexcept
    {
        std::fill (std::begin (buf), std::end (buf), 0.0f);
        writePos = 0;
        phase = 0.0;
        prevIn = 0.0;
        wetPrev = wetCur = 0.0;
        fbState = fbHp = fbHpPrevIn = fbLp = 0.0;
        primary = {};
        secUp = {};
        secDown = {};
        secChorus = {};
        adcLp.reset();
        dacLp.reset();
        toneState = 0.0;
        noise = 0x9e3779b9u;
    }

    void setFilters (double hostFs, double fv1Fs, double toneFc) noexcept
    {
        const double band = 0.45 * juce::jmin (fv1Fs, hostFs);
        adcLp.set (band, hostFs);
        dacLp.set (band, hostFs);
        toneA = 1.0 - std::exp (-2.0 * pi * juce::jmin (toneFc, 0.45 * hostFs) / hostFs);
        fbHpA = std::exp (-2.0 * pi * 16.0 / fv1Fs);
        fbLpA = 1.0 - std::exp (-2.0 * pi * juce::jmin (3.4e3, 0.45 * fv1Fs) / fv1Fs);
    }

    struct Params
    {
        double step;                    // FV-1 clock / host rate
        double rPrimary, rUp, rDown, rChorus;
        double wUp, wDown, wChorus;     // secondary voice weights (sum to 1)
        double gPrimary, gSecondary;    // level pots
        double loopGain;                // Magic (0 when the switch is off)
    };

    /** One host sample in, the wet signal (after Tone) out. */
    double process (double x, const Params& p) noexcept
    {
        const double xa = adcLp.process (x);
        phase += p.step;
        while (phase >= 1.0)
        {
            phase -= 1.0;
            // where this FV-1 sample falls between the last host sample and this one
            const double t = 1.0 - phase / p.step;
            tick (prevIn + (xa - prevIn) * juce::jlimit (0.0, 1.0, t), p);
        }
        prevIn = xa;

        // DAC: linear interpolation between FV-1 output samples, then the reconstruction filter
        const double frac = juce::jlimit (0.0, 1.0, phase);
        const double wet = dacLp.process (wetPrev + (wetCur - wetPrev) * frac);
        toneState += toneA * (wet - toneState);
        return toneState;
    }

private:
    void tick (double in, const Params& p) noexcept
    {
        // FV-1 input: the guitar plus the Magic loop, with the converter's noise floor; hard clip at full scale
        noise = noise * 1664525u + 1013904223u;
        const double dither = ((double) (noise >> 8) / 16777216.0 - 0.5) * 3.0e-5;
        const double adc = juce::jlimit (-1.0, 1.0, in + fbState + dither);
        buf[writePos] = (float) adc;

        const double pv = primary.process (buf, mask, writePos, p.rPrimary);
        double sv = 0.0;
        if (p.wUp > 0.0) sv += p.wUp * secUp.process (buf, mask, writePos, p.rUp);
        if (p.wDown > 0.0) sv += p.wDown * secDown.process (buf, mask, writePos, p.rDown);
        if (p.wChorus > 0.0) sv += p.wChorus * secChorus.process (buf, mask, writePos, p.rChorus);
        writePos = (writePos + 1) & mask;

        const double wet = p.gPrimary * pv + p.gSecondary * sv;
        wetPrev = wetCur;
        wetCur = wet;

        // Magic: gain, DC block (1u / 10k), the 2n2 low pass, then the 1N914 pair
        const double g = p.loopGain * wet;
        fbHp = fbHpA * (fbHp + g - fbHpPrevIn);
        fbHpPrevIn = g;
        fbLp += fbLpA * (fbHp - fbLp);
        constexpr double diode = 0.5;
        fbState = diode * std::tanh (fbLp / diode);
    }

    float buf[bufferSize] {};
    int writePos = 0;
    double phase = 0.0, prevIn = 0.0, wetPrev = 0.0, wetCur = 0.0;
    double fbState = 0.0, fbHp = 0.0, fbHpPrevIn = 0.0, fbLp = 0.0, fbHpA = 0.99, fbLpA = 0.3;
    Shifter primary, secUp, secDown, secChorus;
    LowPass4 adcLp, dacLp;
    double toneState = 0.0, toneA = 1.0;
    juce::uint32 noise = 0x9e3779b9u;
};
} // namespace eqd

class EQDRainbowMachine final : public Pedal
{
public:
    enum Knob { primaryK, pitchK, secondaryK, magicK, toneK, trackingK, magicSw };

    static PedalInfo makeInfo()
    {
        using namespace eqd;
        PedalInfo info { "eqdrainbowmachine", "Rainbow Machine", "EarthQuaker Devices",
                         juce::Colour (0xffe8559c), juce::Colour (0xffffffff),
                         {
                             { "Primary", 0.5f, formatPercent },
                             { "Pitch", 0.5f, formatPitch },
                             { "Secondary", 0.5f, formatPercent },
                             { "Magic", 0.5f, formatPercent },
                             { "Tone", 0.5f, [] (float v)
                               { const auto f = toneHz (v);
                                 return v >= 0.995f ? juce::String ("Open") : f >= 1000.0 ? juce::String (f / 1000.0, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; } },
                             { "Tracking", 0.5f, [] (float v) { return juce::String (juce::roundToInt (lagMs (v))) + " ms lag"; } },
                             { "Magic", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
                         } };
        info.knobs[magicSw].isFootswitch = true;
        return info;
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        reset();
    }

    void reset() override
    {
        for (auto& c : core)
            c.reset();
        lfoA = 0.0;
        lfoB = 0.3;
        smoothed = false;
        counter = 0;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        using namespace eqd;
        const int n = (int) block.getNumSamples();
        const int chans = juce::jmin ((int) block.getNumChannels(), numCh);

        const double target[] = { levelGain (knobs[primaryK]), pitchSemitones (knobs[pitchK]), levelGain (knobs[secondaryK]),
                                  knobs[magicSw] >= 0.5f ? 1.6 * (double) knobs[magicK] : 0.0,
                                  (double) knobs[toneK], (double) knobs[trackingK], (double) knobs[pitchK] };
        if (! smoothed)
        {
            std::copy (std::begin (target), std::end (target), std::begin (sm));
            smoothed = true;
        }
        const double a = 1.0 - std::exp (-1.0 / (0.02 * fs)); // 20 ms knob smoothing

        for (int i = 0; i < n; ++i)
        {
            for (int k = 0; k < 7; ++k)
                sm[k] += a * (target[k] - sm[k]);

            const double fv1 = clockHz ((float) sm[5]);
            if (counter == 0)
                for (int c = 0; c < chans; ++c)
                    core[c].setFilters (fs, fv1, toneHz ((float) sm[4]));
            counter = (counter + 1) & 31;

            // the "slightly imperfect" drift: slow LFOs on the voices, in cents
            lfoA += 0.37 / fs;
            lfoB += 0.23 / fs;
            if (lfoA >= 1.0) lfoA -= 1.0;
            if (lfoB >= 1.0) lfoB -= 1.0;
            const double driftP = 7.0 * std::sin (2.0 * pi * lfoA);
            const double driftC = 12.0 * std::sin (2.0 * pi * lfoB);

            const double semis = sm[1] + driftP / 100.0;
            const double r1 = std::pow (2.0, semis / 12.0);
            // Secondary: octave up above noon, octave down below, a chorus voice right at noon
            const double pv = sm[6];
            const double up = smoothstep ((pv - 0.505) / 0.03), down = smoothstep ((0.495 - pv) / 0.03);

            eqd::RainbowCore::Params p;
            p.step = fv1 / fs;
            p.rPrimary = r1;
            p.rUp = 2.0 * r1;
            p.rDown = 0.5 * r1;
            p.rChorus = std::pow (2.0, (sm[1] - driftC / 100.0) / 12.0);
            p.wUp = up;
            p.wDown = down;
            p.wChorus = juce::jmax (0.0, 1.0 - up - down);
            p.gPrimary = sm[0];
            p.gSecondary = sm[2];
            p.loopGain = sm[3];

            for (int c = 0; c < chans; ++c)
            {
                auto* d = block.getChannelPointer ((size_t) c);
                const double x = d[i];
                d[i] = (float) (x + core[c].process (x, p));
            }
        }
    }

private:
    static double smoothstep (double t) noexcept
    {
        t = juce::jlimit (0.0, 1.0, t);
        return t * t * (3.0 - 2.0 * t);
    }

    double fs = 48000.0;
    int numCh = 2, counter = 0;
    eqd::RainbowCore core[2];
    double sm[7] {};
    bool smoothed = false;
    double lfoA = 0.0, lfoB = 0.3;
};
} // namespace pe
