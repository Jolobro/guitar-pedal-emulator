#pragma once

// Circuit-level model of the Tech 21 XXL distortion (after the J. Luja 2005 trace),
// fitted to recordings of the user's own pedal. Plain C++ with no JUCE, so the
// fitting tools in Tools/xxl can compile this exact file and drive it from Python.
//
// Signal path (voltages relative to the 4.5 V bias rail VB):
//   input buffer + coupling caps
//   -> stage 1: TL072 non-inverting, gain 1 + (330k||100p)/(3.3k + 47n), DC bias = WARP wiper.
//      Its gain-leg capacitor charges from the *clipped* output, so it acts as a DC servo:
//      once the stage clips, the duty cycle shifts until the average output matches the bias.
//      That is the WARP effect, and why it doesn't go away at high gain.
//   -> C6 coupling -> stage 2: TLC2262 non-inverting, gain 1 + (1M||22p)/(3.3k + DRIVE + 47n)
//   -> passive TONE network (fitted to the measured knob ratios) -> LEVEL -> output coupling.

#include <algorithm>
#include <cmath>

namespace pe::xxl
{
/** Everything that was fitted or taken from the schematic. Field order matters:
    Tools/xxl/xxl_py.py mirrors this struct with ctypes. */
struct Params
{
    double inputVolts = 1.0;         // volts at the pedal input per digital full scale
    double hi1 = 3.2, lo1 = -3.0, knee1 = 0.05;  // TL072 output swing (rel. VB) and softness
    double hi2 = 4.3, lo2 = -4.3, knee2 = 0.05;  // TLC2262 output swing
    double warpLow = 2.503, warpHigh = 7.830;    // WARP wiper voltage range (absolute volts)
    double warpTaper = 1.0;                      // wiper = low + (high-low) * w^taper
    double driveTaper = 1.0;                     // Rdrive = 100k * (1-d)^taper + driveMin
    double driveMin = 0.0;
    double stage2InputGain = 1.0;                // divider R7/R16 into stage 2 (+ fitted slack)
    // stage 1
    double R9 = 330e3, C7 = 100e-12, R8 = 3.3e3, C10 = 47e-9;
    // stage 2
    double R6 = 1e6, C5 = 22e-12, R5 = 3.3e3, C9 = 47e-9, C6 = 47e-9, R7R16 = 147e3;
    // tone network (fitted; only the ratios matter)
    double R1 = 22e3, C3 = 4.7e-9, R2 = 10e3, C4 = 47e-9, Rtone = 100e3, Rlevel = 100e3;
    double toneTaper = 1.0, toneEnd = 0.1;
    // input coupling (C12/R20 and C11/R10)
    double Cin = 27e-9, Rin = 1e6;
    // output coupling (C15 into the next input) and overall makeup
    double outHighpassHz = 5.0;
    double outputScale = 0.25;       // digital full scale per volt at the output
};

/** Smooth hard clip: linear between lo and hi, rounded over roughly +-knee volts. */
inline double softClip (double u, double lo, double hi, double knee) noexcept
{
    auto softplus = [] (double x) { return x > 0.0 ? x + std::log1p (std::exp (-x)) : std::log1p (std::exp (x)); };
    return u - knee * softplus ((u - hi) / knee) + knee * softplus ((lo - u) / knee);
}

/** Transposed direct form II biquad in double precision. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    double process (double x) noexcept
    {
        const auto y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0; }

    /** Set the state to the steady state for a constant input x0. */
    void settleTo (double x0) noexcept
    {
        const auto y = x0 * (b0 + b1 + b2) / (1.0 + a1 + a2);
        z2 = b2 * x0 - a2 * y;
        z1 = b1 * x0 - a1 * y + z2;
    }

    /** Bilinear transform of H(s) = (n0 + n1 s + n2 s^2) / (d0 + d1 s + d2 s^2). Keeps state. */
    void setAnalog (double n0, double n1, double n2, double d0, double d1, double d2, double fs) noexcept
    {
        const auto K = 2.0 * fs, K2 = K * K;
        const auto a0 = d0 + d1 * K + d2 * K2;
        b0 = (n0 + n1 * K + n2 * K2) / a0;
        b1 = (2 * n0 - 2 * n2 * K2) / a0;
        b2 = (n0 - n1 * K + n2 * K2) / a0;
        a1 = (2 * d0 - 2 * d2 * K2) / a0;
        a2 = (d0 - d1 * K + d2 * K2) / a0;
    }

    void setHighpass (double R, double C, double fs) noexcept { setAnalog (0, R * C, 0, 1, R * C, 0, fs); }
};

/** Non-inverting op-amp stage: feedback Rf||Cf from out to the minus input, and Rg in
    series with Cg from the minus input to VB. Capacitors are trapezoidal companion
    models, and their state follows the real (clipped) output. When the op-amp isn't
    clipping this is exactly the linear circuit. When it clips, the minus input is
    released from the plus input and the caps charge from the rail, as in hardware. */
struct OpAmpStage
{
    double Rf = 1, Gcf = 0, Rg = 1, Rcg = 1;
    double Jf = 0, Jg = 0; // capacitor history currents

    void setup (double newRf, double Cf, double newRg, double Cg, double fs) noexcept
    {
        Rf = newRf;
        Gcf = 2.0 * Cf * fs;
        Rg = newRg;
        Rcg = 1.0 / (2.0 * Cg * fs);
    }
    void setGainLegResistance (double newRg) noexcept { Rg = newRg; }
    void reset() noexcept { Jf = Jg = 0; }

    /** Put the stage at its DC operating point for a constant input (caps fully charged). */
    void settle (double vPlusDC) noexcept
    {
        Jf = 0.0;                 // no DC across the feedback cap (DC gain is 1)
        Jg = vPlusDC / Rcg;       // gain-leg cap sits at the input DC, no current
    }

    double process (double vPlus, double lo, double hi, double knee) noexcept
    {
        const auto Gf = 1.0 / Rf + Gcf;
        const auto Gs = 1.0 / (Rg + Rcg);
        const auto Eg = Jg * Rcg;                   // Thevenin source of the gain-leg cap
        const auto alpha = Gf / (Gf + Gs);
        const auto beta = (-Jf + Eg * Gs) / (Gf + Gs); // vMinus = alpha * vOut + beta
        const auto vOut = softClip ((vPlus - beta) / alpha, lo, hi, knee);
        const auto vMinus = alpha * vOut + beta;
        // update feedback cap
        const auto vCf = vOut - vMinus;
        const auto iCf = Gcf * vCf - Jf;
        Jf = Gcf * vCf + iCf;
        // update gain-leg cap
        const auto iG = (vMinus - Eg) * Gs;
        const auto vCg = vMinus - iG * Rg;
        Jg = vCg / Rcg + iG;
        return vOut;
    }
};

/** One channel of the pedal, run at the (oversampled) rate given to prepare(). */
class Circuit
{
public:
    void setParams (const Params& newParams) noexcept { p = newParams; }
    const Params& getParams() const noexcept { return p; }

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        inHP1.setHighpass (p.Rin, p.Cin, fs);
        inHP2.setHighpass (p.Rin, p.Cin, fs);
        couple.setHighpass (p.R7R16, p.C6, fs);
        outHP.setHighpass (1.0, 1.0 / (2.0 * M_PI * p.outHighpassHz), fs);
        stage1.setup (p.R9, p.C7, p.R8, p.C10, fs);
        stage2.setup (p.R6, p.C5, p.R5 + driveResistance (drive), p.C9, fs);
        updateTone();
        reset();
    }

    void reset() noexcept
    {
        for (auto* f : { &inHP1, &inHP2, &couple, &tone, &outHP })
            f->reset();
        stage1.reset();
        stage2.reset();
        settle();
    }

    /** Start from the DC operating point for the current WARP setting (avoids a start-up thump). */
    void settle() noexcept
    {
        const auto b = warpBias();
        stage1.settle (b);
        stage2.settle (0.0);
        // the coupling cap C6 holds the stage-1 bias, so its high-pass output starts at 0
        couple.settleTo (b);
        tone.reset();
        outHP.reset();
    }

    /** Knob positions 0..1. Cheap to call every few samples; filter state is kept. */
    void setKnobs (double newTone, double newWarp, double newDrive) noexcept
    {
        if (std::abs (newDrive - drive) > 1e-9)
        {
            drive = newDrive;
            stage2.setGainLegResistance (p.R5 + driveResistance (drive));
        }
        if (std::abs (newTone - toneKnob) > 1e-9)
        {
            toneKnob = newTone;
            updateTone();
        }
        warp = newWarp;
    }

    double warpBias() const noexcept
    {
        return p.warpLow + (p.warpHigh - p.warpLow) * std::pow (std::clamp (warp, 0.0, 1.0), p.warpTaper) - 4.5;
    }

    /** x in digital full scale; bias = warpBias() (passed in so the caller can smooth it). */
    double process (double x, double bias) noexcept
    {
        auto u = inHP2.process (inHP1.process (x * p.inputVolts));
        const auto v1 = stage1.process (u + bias, p.lo1, p.hi1, p.knee1);
        const auto v2 = stage2.process (couple.process (v1) * p.stage2InputGain, p.lo2, p.hi2, p.knee2);
        return outHP.process (tone.process (v2)) * p.outputScale;
    }

private:
    double driveResistance (double d) const noexcept
    {
        return 100e3 * std::pow (std::clamp (1.0 - d, 0.0, 1.0), p.driveTaper) + p.driveMin;
    }

    void updateTone() noexcept
    {
        // Source -> R1 -> node; node to VB via C3, Rlevel, and (R2||Ra) + (Rb||C4).
        // H = D / (D + R1*N) with D = R2a + Rb + s R2a Rb C4,
        // N = (s C3 + 1/Rl) D + (1 + s Rb C4).
        const auto pos = std::pow (std::clamp (toneKnob, 0.0, 1.0), p.toneTaper);
        const auto Ra = p.Rtone * pos + p.toneEnd, Rb = p.Rtone * (1.0 - pos) + p.toneEnd;
        const auto R2a = p.R2 * Ra / (p.R2 + Ra);
        const auto D0 = R2a + Rb, D1 = R2a * Rb * p.C4;
        const auto N0 = D0 / p.Rlevel + 1.0;
        const auto N1 = p.C3 * D0 + D1 / p.Rlevel + Rb * p.C4;
        const auto N2 = p.C3 * D1;
        tone.setAnalog (D0, D1, 0, D0 + p.R1 * N0, D1 + p.R1 * N1, p.R1 * N2, fs);
    }

    Params p;
    double fs = 176400.0;
    double toneKnob = 0.5, warp = 0.5, drive = 0.5;
    Biquad inHP1, inHP2, couple, tone, outHP;
    OpAmpStage stage1, stage2;
};
} // namespace pe::xxl
