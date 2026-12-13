#pragma once

// Circuit-level model of the Hughes & Kettner Tube Factor (service schematic, 1997),
// fitted to recordings of the user's own unit. Plain C++ with no JUCE, so Tools/tubefactor
// compiles this exact file for fitting.
//
// Signal path:
//   IC1A  buffer, gain 2
//   IC1B  gain stage; FACTOR switches the gain leg (6k8 alone, or 6k8 || 220R + switch).
//         The relay's second contact isn't readable on the schematic; the recordings show
//         extra low end with Factor on, modelled as extra gain-leg capacitance (fitted).
//   DRIVE network: the 250k log pot blends a treble path (2n2 + 100k + 100p) against a
//         low-passed bass path (47k / 47n / 220k) into...
//   IC3   gain 5.5 with back-to-back 4V7 zeners across the feedback resistor (soft clip)
//   V1a   12AX7, 100k plate, 10k unbypassed cathode, 47k grid stopper. The FACTOR relay also
//         grounds C18 (1n) on this plate, a treble cut between the tubes when Factor is on.
//   V1b   12AX7, 100k plate, 1k unbypassed cathode, 220k grid stopper
//   VOICING: passive network on a dual-gang 50k pot, then the output buffer.
//         Plugin-only VOICE switch: Post (as the real pedal), Pre (the network sits at the
//         input, before all the gain) or Off (network bypassed). Pre and Off are level-matched
//         to Post at 1 kHz with Voicing at noon, so the gain structure stays the same.

#include "CircuitKit.h"

namespace pe::tf
{
/** Everything fitted or taken from the schematic. Field order matters:
    Tools/tubefactor/tf_py.py reads the names from tf_c.cpp. */
struct Params
{
    double inputVolts = 1.2;
    // IC1A (x2) and C2/R2 into IC1B
    double C2 = 47e-9, R2 = 22e3;
    // IC1B
    double R4 = 15e3, C6 = 220e-12, C8 = 2.2e-6, factorC8Extra = 0.0, R6 = 6.8e3, factorR = 400.0, rail1 = 10.5, knee1 = 0.1;
    // drive network
    double C4 = 220e-9, R10 = 10e3, R23 = 47e3, C15 = 47e-9, R21 = 220e3, C16 = 2.2e-9, R24 = 100e3, C21 = 100e-12;
    double drivePot = 250e3, driveTaperBase = 81.0;
    // IC3 + zeners
    double R25 = 10e3, R27 = 2.2e3, C10 = 10e-6, zenerV = 5.3, zenerKnee = 0.3, rail3 = 10.5;
    // triodes
    double supply = 280.0, gridScale = 2e-4, gridOnset = 0.0, mu = 100.0;
    double C14 = 47e-9, R19 = 220e3, R20 = 47e3, Ra1 = 100e3, Rk1 = 10e3;
    double C18 = 1e-9, plateOut1 = 91e3, plateCapOnFactor = 1.0; // C18 via the relay; V1a output impedance
    double C17 = 10e-9, R34 = 330e3, R35 = 220e3, Ra2 = 100e3, Rk2 = 1e3;
    // voicing network
    double voiceSourceR = 60e3, C19 = 47e-9, C20 = 680e-12, R28 = 120e3, R26 = 120e3, R36 = 47e3;
    double C22 = 22e-9, C23 = 22e-9, R37 = 470e3, R29 = 68e3, voicePot = 50e3, R38 = 22e3, C24 = 3.3e-9, outputLoad = 250e3;
    double voiceFlipA = 0.0, voiceFlipB = 0.0; // 1 = that gang runs the other way
    double outLowpassHz = 20000.0, outputScale = 0.01;
};

/** One channel, run at the (oversampled) rate given to prepare(). */
class Circuit
{
public:
    void setParams (const Params& newParams) { p = newParams; built = false; }
    const Params& getParams() const noexcept { return p; }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        if (! built)
            build();
        inHP.setup (1e6, 22e-9, fs);
        ic1aHP.setup (3.3e3, 10e-6, fs);
        ic1bIn.setup (p.R2, p.C2, fs);
        ic1b.setup (p.R4, p.C6, gainLeg(), gainLegCap(), fs);
        ic3HP.setup (p.R27, p.C10, fs);
        drive.prepare (fs);
        voice.prepare (fs);
        tube1.prepare (fs);
        tube2.prepare (fs);
        const auto w = std::exp (-2.0 * M_PI * std::min (p.outLowpassHz, 0.45 * fs) / fs);
        lpA = 1.0 - w;
        const auto fc = 1.0 / (2.0 * M_PI * p.plateOut1 * p.C18);
        plateA = 1.0 - std::exp (-2.0 * M_PI * std::min (fc, 0.45 * fs) / fs);
        applyKnobs();
        reset();
    }

    void reset() noexcept
    {
        inHP.reset(); ic1aHP.reset(); ic1bIn.reset(); ic3HP.reset();
        ic1b.reset(); drive.reset(); voice.reset(); tube1.reset(); tube2.reset();
        lpZ = 0;
        plateZ = 0;
    }

    /** drive and voicing 0..1, factor on/off. Cheap enough to call every few samples. */
    void setControls (double newDrive, double newVoicing, bool newFactor) noexcept
    {
        if (std::abs (newDrive - driveKnob) > 1e-9 || std::abs (newVoicing - voiceKnob) > 1e-9 || newFactor != factor)
        {
            driveKnob = newDrive;
            voiceKnob = newVoicing;
            factor = newFactor;
            if (built)
                applyKnobs();
        }
    }

    enum class VoicePosition { post, pre, off };

    /** Plugin-only: where the Voicing network sits (Post = the real pedal). */
    void setVoicePosition (VoicePosition newPosition) noexcept
    {
        if (newPosition != voicePosition)
        {
            voicePosition = newPosition;
            voice.reset(); // its state belongs to the old position
        }
    }

    double process (double x) noexcept
    {
        auto in = inHP.process (x * p.inputVolts);
        if (voicePosition == VoicePosition::pre)
        {
            voice.process (in);
            in = voice.node (nM) / voiceGain1k;
        }
        // IC1A: gain 1 + 3k3 / (3k3 + 10u)
        const auto a = in + ic1aHP.process (in);
        // IC1B
        const auto b = ic1b.process (ic1bIn.process (a), -p.rail1, p.rail1, p.knee1);
        // drive network
        drive.process (b);
        const auto vp = drive.node (nP);
        // IC3: the gain-leg current is linear in v+, the zeners limit the feedback voltage
        const auto u = (p.R25 / p.R27) * ic3HP.process (vp);
        const auto c = ck::softClip (vp + ck::softClip (u, -p.zenerV, p.zenerV, p.zenerKnee), -p.rail3, p.rail3, 0.1);
        // triodes (each inverts)
        auto t1 = tube1.process (c);
        if (plateCapActive)
            t1 = (plateZ += plateA * (t1 - plateZ));
        const auto t2 = tube2.process (t1);
        // voicing network here in Post; otherwise just its 1 kHz level
        double out;
        if (voicePosition == VoicePosition::post)
        {
            voice.process (t2);
            out = voice.node (nM);
        }
        else
            out = t2 * voiceGain1k;
        lpZ += lpA * (out - lpZ);
        return lpZ * p.outputScale;
    }

private:
    double gainLegCap() const noexcept { return p.C8 + (factor ? p.factorC8Extra : 0.0); }
    double gainLeg() const noexcept { return factor ? p.R6 * p.factorR / (p.R6 + p.factorR) : p.R6; }

    void build()
    {
        drive = {};
        nS = drive.addNode(); nI = drive.addNode(); nJ = drive.addNode(); nK = drive.addNode(); nX = drive.addNode(); nP = drive.addNode();
        drive.setInput (nS, 1.0);
        drive.addCapacitor (nS, nI, p.C4);
        drive.addResistor (nI, 0, p.R10);
        drive.addResistor (nI, nJ, p.R23);
        drive.addCapacitor (nJ, 0, p.C15);
        drive.addResistor (nJ, nP, p.R21);
        drive.addCapacitor (nI, nK, p.C16);
        drive.addResistor (nK, nX, p.R24);
        drive.addCapacitor (nX, nP, p.C21);
        potTop = drive.addResistor (nX, nP, p.drivePot);
        potBottom = drive.addResistor (nP, 0, p.drivePot);

        voice = {};
        const auto s = voice.addNode();
        const auto A = voice.addNode(), B = voice.addNode(), T = voice.addNode();
        nM = voice.addNode();
        const auto N = voice.addNode(), L = voice.addNode(), W = voice.addNode(), Q = voice.addNode(), Z = voice.addNode();
        voice.setInput (s, p.voiceSourceR);
        voice.addCapacitor (s, A, p.C19);
        voice.addResistor (A, B, p.R36);
        voice.addCapacitor (A, T, p.C20);
        voice.addResistor (T, nM, p.R28);
        voice.addResistor (nM, N, p.R26);
        voice.addCapacitor (B, N, p.C22);
        voice.addCapacitor (B, W, p.C23);
        voice.addResistor (N, L, p.R37);
        vaTop = voice.addResistor (L, W, p.voicePot);
        vaBottom = voice.addResistor (W, 0, p.voicePot);
        voice.addResistor (L, 0, p.R29);
        voice.addResistor (nM, 0, p.outputLoad);
        voice.addCapacitor (nM, Q, p.C24);
        vbQ = voice.addResistor (Q, 0, p.voicePot);
        vbZ = voice.addResistor (Z, 0, p.voicePot);
        voice.addResistor (Z, Q, p.R38);
        for (auto e : { vaTop, vaBottom, vbQ, vbZ })
            voice.setValue (e, 0.5 * p.voicePot);
        voiceGain1k = std::abs (voice.response (nM, 1000.0));

        ck::TriodeStage::Config t;
        t.supply = p.supply;
        t.tube.mu = p.mu;
        t.tube.gridScale = p.gridScale;
        t.tube.gridOnset = p.gridOnset;
        t.Ra = p.Ra1; t.Rk = p.Rk1; t.Rstopper = p.R20; t.Rleak = p.R19; t.Ccouple = p.C14;
        t.tableMin = -40.0; t.tableMax = 40.0;
        tube1.configure (t);
        t.Ra = p.Ra2; t.Rk = p.Rk2; t.Rstopper = p.R35; t.Rleak = p.R34; t.Ccouple = p.C17;
        t.tableMin = -300.0; t.tableMax = 300.0;
        tube2.configure (t);
        built = true;
    }

    void applyKnobs() noexcept
    {
        constexpr double minR = 1.0;
        const auto base = std::max (p.driveTaperBase, 1.0001);
        const auto frac = (std::pow (base, std::clamp (driveKnob, 0.0, 1.0)) - 1.0) / (base - 1.0); // wiper height from ground
        drive.setValue (potBottom, p.drivePot * frac + minR);
        drive.setValue (potTop, p.drivePot * (1.0 - frac) + minR);

        const auto v = std::clamp (voiceKnob, 0.0, 1.0);
        const auto a = p.voiceFlipA > 0.5 ? 1.0 - v : v;
        const auto b = p.voiceFlipB > 0.5 ? 1.0 - v : v;
        voice.setValue (vaBottom, p.voicePot * a + minR);
        voice.setValue (vaTop, p.voicePot * (1.0 - a) + minR);
        voice.setValue (vbQ, p.voicePot * b + minR);
        voice.setValue (vbZ, p.voicePot * (1.0 - b) + minR);

        ic1b.setup (p.R4, p.C6, gainLeg(), gainLegCap(), fs); // keeps capacitor state
        plateCapActive = factor == (p.plateCapOnFactor > 0.5);
    }

    Params p;
    bool built = false, factor = false, plateCapActive = false;
    VoicePosition voicePosition = VoicePosition::post;
    double voiceGain1k = 1.0;
    double plateA = 1.0, plateZ = 0.0;
    double fs = 176400.0, driveKnob = 0.5, voiceKnob = 0.5, lpA = 1.0, lpZ = 0.0;
    ck::HighPass inHP, ic1aHP, ic1bIn, ic3HP;
    ck::OpAmpStage ic1b;
    ck::LinearNetwork<6> drive;
    ck::LinearNetwork<10> voice;
    ck::TriodeStage tube1, tube2;
    int nS = 0, nI = 0, nJ = 0, nK = 0, nX = 0, nP = 0, nM = 0;
    int potTop = 0, potBottom = 0, vaTop = 0, vaBottom = 0, vbQ = 0, vbZ = 0;
};
} // namespace pe::tf
