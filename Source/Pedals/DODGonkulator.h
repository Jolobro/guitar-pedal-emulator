#pragma once

// DOD Gonkulator: a ring modulator with a fixed carrier beside DOD's Grunge distortion. From DOD's own schematic of the
// FX13 Gonkulator Modulator (rev A5, 28 June 1996, designators as there), every audio part of it:
//
//   U2A: unity inverting buffer (R1 10k, C4 47n, R2 = R3 470k). It feeds two paths:
//   Distortion: C10 47n, R13 33k -> U4B, non-inverting: R19 10k + GUNK 100k || C11 50p over R14 470 + C12 10u (27 to
//     47 dB) -> C13 1u, R15 2k -> D1/D3 (1N4148) -> SUCK 100k -> R59 10k.
//   Ring modulator: Q1 follower -> R57 1k, C30 10u into about 1.3k -> a signal input of U5 (MC1496, R51 100 between
//     its emitters, R25 9k1 sets 0.86 mA) -> 1k loads -> U4A as a difference amp (C16, C7 .22u; R24, R54 4k7: x4.7) ->
//     C33 1u -> SMEAR 100k -> R60 10k. Some 30 dB of gain, so an ordinary guitar already clips U4A.
//   Carrier: U3A integrator (R43 33k, C8 33n) and U3B Schmitt trigger (R8 47k, R9 100k) make a triangle at
//     R9 / (4 R43 C8 R8) = 488 Hz, which C9, R56 1M, D7/D8, R10 470k, R11 1M, D9/D10 round off to almost a sine,
//     then Q5 and R20/R21.
//   The two meet at C1 1u -> HEAVE 100k -> Q6 follower -> U2B, inverting x1.33 (R18 15k, R40 20k).
//
// Knob names: those of the 2015 reissue, which says what they do; its FX13 names are in brackets: Gain (Gunk),
// Dist (Suck), Ring (Smear), Output (Heave). The reissue also added Freq for the carrier.
//
// Judgment calls:
//   - Freq's range isn't published. Here it's three octaves each side of the original's 488 Hz, which is at noon.
//   - The carrier is taken as perfectly nulled (the FX13 has a trimmer for that, P5), so it's silent when you are.
//     A real one lets a little of it through.
//   - The pots are all the same "100K C" in DOD's parts list, whatever that taper was. Linear is used: with every knob
//     at noon the pedal then comes out 7 dB louder than the guitar; with audio taper it would be some 20 dB quieter.
//   - The 1496 is its textbook equation (signal pair with emitter resistor, times a tanh of the carrier).
//   - Left out: the electronic bypass (Q2, Q4, Q7).

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace dodgonk
{
using cs::Circuit;

enum Knob { gain, dist, output, freq, ring, numKnobs };

constexpr double siIs = 2.52e-9, siN = 1.752;           // 1N4148
constexpr double railLo = -3.2, railHi = 3.3;           // a 4558 on 9 V
constexpr double carrierHz = 100e3 / (4.0 * 33e3 * 33e-9 * 47e3);

/** The carrier's frequency for a Freq knob position; the FX13's own at noon. */
inline double carrierAt (double knob) noexcept { return carrierHz * std::pow (2.0, 6.0 * (std::clamp (knob, 0.0, 1.0) - 0.5)); }

/** The MC1496. The signal pair turns a voltage into a current i (up to its tail current each way), and the
    carrier's cross-coupled pairs steer it from one output to the other. */
struct Mc1496
{
    static constexpr double tail = 0.86e-3, emitterOhms = 100.0;

    /** Solves v = 2 Vt atanh (i / tail) + i * emitterOhms. */
    double signalCurrent (double v) noexcept
    {
        // in terms of u = atanh (i / tail), which never runs out of range
        for (int n = 0; n < 8; ++n)
        {
            const auto t = std::tanh (u);
            const auto error = 2.0 * cs::thermalVoltage * u + tail * emitterOhms * t - v;
            const auto step = error / (2.0 * cs::thermalVoltage + tail * emitterOhms * (1.0 - t * t));
            u -= step;
            if (std::abs (step) < 1e-9)
                break;
        }
        return tail * std::tanh (u);
    }
    double u = 0.0;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    // In every circuit node 0 is the 4.5 V bias.
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        {
            auto& c = front;
            c = {};
            c.setDcLeak (1e-12);
            const auto up = c.node(), down = c.node();
            c.voltageSource (up, Circuit::gnd, 4.5);
            c.voltageSource (down, Circuit::gnd, -4.5);

            const auto src = c.node(), a = c.node(), b = c.node(), m = c.node(), buf = c.node();
            input = c.voltageSource (src);
            c.resistor (src, a, 5e3 + 10e3);          // the guitar and R1
            c.capacitor (a, Circuit::gnd, 120e-12);   // C3
            c.capacitor (a, b, 47e-9);                // C4
            c.resistor (b, Circuit::gnd, 1e6);        // R6
            c.resistor (b, m, 470e3);                 // R2
            c.resistor (m, buf, 470e3);               // R3
            c.capacitor (m, buf, 15e-12);             // C5
            c.opAmp (Circuit::gnd, m, buf, railLo, railHi); // U2A

            const auto plus = c.node(), minus = c.node(), leg = c.node(), o = c.node();
            c.capacitor (buf, plus, 47e-9);           // C10
            c.resistor (plus, Circuit::gnd, 33e3);    // R13
            c.slowOpAmp (plus, minus, o, railLo, railHi, 3.0e6, 1.7e6); // U4B
            c.resistor (minus, leg, 470.0);           // R14
            c.capacitor (leg, Circuit::gnd, 10e-6);   // C12
            gainPot = c.resistor (minus, o, 60e3);    // R19 + GUNK
            c.capacitor (minus, o, 50e-12);           // C11
            driven = c.addProbe (o);

            const auto base = c.node(), e = c.node(), f = c.node(), pin1 = c.node();
            c.capacitor (buf, base, 1e-6);            // C2
            c.resistor (base, Circuit::gnd, 50e3);    // R4, R5
            c.bjtActive (up, base, e, false, cs::models::n2n5089()); // Q1 (2N5088)
            c.resistor (e, down, 10e3);               // R7
            c.resistor (e, f, 1e3);                   // R57
            c.capacitor (f, pin1, 10e-6);             // C30
            c.resistor (pin1, Circuit::gnd, 1.3e3);   // R45 and the bias network (R44, R46, R49, R52)
            signal = c.addProbe (pin1);
            c.prepare (fs);
        }
        {
            auto& c = shaper;
            c = {};
            c.setDcLeak (1e-12);
            const auto src = c.node(), a = c.node(), one = c.node(), two = c.node(), base = c.node();
            triangleIn = c.voltageSource (src);
            c.capacitor (src, a, 33e-9);              // C9
            c.resistor (a, one, 1e6);                 // R56
            c.diodePair (one, Circuit::gnd, siIs, siN); // D7, D8
            c.resistor (one, Circuit::gnd, 470e3);    // R10
            c.resistor (one, two, 1e6);               // R11
            c.diodePair (two, Circuit::gnd, siIs, siN); // D9, D10
            c.capacitor (two, base, 47e-9);           // C26
            c.resistor (base, Circuit::gnd, 580e3);   // R12 and Q5's base
            carrier = c.addProbe (base);
            c.prepare (fs);
        }
        {
            auto& c = difference;
            c = {};
            const auto v6 = c.node(), v12 = c.node(), a = c.node(), b = c.node(), plus = c.node(), minus = c.node(), o = c.node();
            outPlus = c.voltageSource (v6);
            outMinus = c.voltageSource (v12);
            c.resistor (v6, a, 1e3);                  // R26
            c.resistor (v12, b, 1e3);                 // R37
            c.capacitor (a, plus, 0.22e-6);           // C16
            c.resistor (plus, Circuit::gnd, 4.7e3);   // R54
            c.capacitor (b, minus, 0.22e-6);          // C7
            c.resistor (minus, o, 4.7e3);             // R24
            c.slowOpAmp (plus, minus, o, railLo, railHi, 3.0e6, 1.7e6); // U4A
            ringOut = c.addProbe (o);
            c.prepare (fs);
        }
        {
            auto& c = mixer;
            c = {};
            const auto d = c.node(), a = c.node(), clip = c.node(), w1 = c.node(), r = c.node(), b = c.node(), w2 = c.node(),
                       mix = c.node(), top = c.node(), w = c.node(), buf = c.node(), e = c.node(), out = c.node();
            drivenIn = c.voltageSource (d);
            c.capacitor (d, a, 1e-6);                 // C13
            c.resistor (a, clip, 2e3);                // R15
            c.diodePair (clip, Circuit::gnd, siIs, siN); // D1, D3
            distTop = c.resistor (clip, w1, 50e3);
            distBottom = c.resistor (w1, Circuit::gnd, 50e3);
            c.resistor (w1, mix, 10e3);               // R59
            ringIn = c.voltageSource (r);
            c.capacitor (r, b, 1e-6);                 // C33
            ringTop = c.resistor (b, w2, 50e3);
            ringBottom = c.resistor (w2, Circuit::gnd, 50e3);
            c.resistor (w2, mix, 10e3);               // R60
            c.capacitor (mix, top, 1e-6);             // C1
            outTop = c.resistor (top, w, 50e3);
            outBottom = c.resistor (w, Circuit::gnd, 50e3);
            c.vcvs (buf, Circuit::gnd, w, Circuit::gnd, -20.0 / 15.0); // Q6 and U2B, which can't reach its rails
            c.capacitor (buf, e, 1e-6);               // C20
            c.resistor (e, out, 100.0);               // R22
            c.resistor (out, Circuit::gnd, 91e3);     // R23 and the next input
            outProbe = c.addProbe (out);
            clipProbe = c.addProbe (clip);
            c.prepare (fs);
        }
        reset();
    }

    void reset()
    {
        front.setSource (input, 0.0);
        shaper.setSource (triangleIn, 0.0);
        difference.setSource (outPlus, 0.0);
        difference.setSource (outMinus, 0.0);
        mixer.setSource (drivenIn, 0.0);
        mixer.setSource (ringIn, 0.0);
        for (auto* c : { &front, &shaper, &difference, &mixer })
            c->reset();
        chip = {};
        phase = 0.0;
    }

    void setControls (const KnobValues& k)
    {
        front.setResistance (gainPot, 10e3 + 100e3 * (double) k[gain]);
        auto pot = [this] (int top, int bottom, float knob)
        {
            const auto v = (double) knob;
            mixer.setResistance (top, std::max (1.0, 100e3 * (1.0 - v)));
            mixer.setResistance (bottom, std::max (1.0, 100e3 * v));
        };
        pot (distTop, distBottom, k[dist]);
        pot (ringTop, ringBottom, k[ring]);
        pot (outTop, outBottom, k[output]);
        step = carrierAt (k[freq]) / fs;
    }

    double process (double vin) noexcept
    {
        front.setSource (input, vin);
        front.process();

        phase += step;
        if (phase >= 1.0)
            phase -= 1.0;
        // the triangle turns round where the Schmitt trigger does: R8 / R9 of U3B's swing
        constexpr double swing = 0.5 * (railHi - railLo) * 47.0 / 100.0;
        shaper.setSource (triangleIn, swing * (phase < 0.25 ? 4.0 * phase : phase < 0.75 ? 2.0 - 4.0 * phase : 4.0 * phase - 4.0));
        shaper.process();

        constexpr double q5 = 0.95 * (2.2 / 2.4) * 0.845; // the follower, R20 / R21, and R48 1k across them
        const auto turned = chip.signalCurrent (front.probe (signal)) * std::tanh (q5 * shaper.probe (carrier) / (2.0 * cs::thermalVoltage));
        difference.setSource (outPlus, 1e3 * turned);
        difference.setSource (outMinus, -1e3 * turned);
        difference.process();

        mixer.setSource (drivenIn, front.probe (driven));
        mixer.setSource (ringIn, difference.probe (ringOut));
        mixer.process();
        return mixer.probe (outProbe);
    }

    /** For tests. */
    double clipNode() const noexcept { return mixer.probe (clipProbe); }
    double carrierNode() const noexcept { return shaper.probe (carrier); }
    std::array<const Circuit*, 4> circuits() const noexcept { return { &front, &shaper, &difference, &mixer }; }

private:
    double fs = 192000.0, phase = 0.0, step = 0.0;
    Circuit front, shaper, difference, mixer;
    Mc1496 chip;
    int input = 0, gainPot = 0, driven = 0, signal = 0;
    int triangleIn = 0, carrier = 0;
    int outPlus = 0, outMinus = 0, ringOut = 0;
    int drivenIn = 0, ringIn = 0, distTop = 0, distBottom = 0, ringTop = 0, ringBottom = 0, outTop = 0, outBottom = 0, outProbe = 0, clipProbe = 0;
};
} // namespace dodgonk

class DODGonkulator final : public CircuitPedal<dodgonk::Model>
{
public:
    DODGonkulator() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto hertz = [] (float v)
        {
            const auto hz = dodgonk::carrierAt (v);
            return hz < 1000.0 ? juce::String (juce::roundToInt (hz)) + " Hz" : juce::String (hz / 1000.0, 2) + " kHz";
        };
        return withHelp ({ "dodgonkulator", "Gonkulator", "DOD", juce::Colour (0xff23257e), juce::Colour (0xffcdf08a),
                           { { "Gain", 0.5f, dial }, { "Dist", 0.5f, dial }, { "Output", 0.35f, dial }, { "Freq", 0.5f, hertz }, { "Ring", 0.5f, dial } } },
                         { "How hard the distortion is driven (Gunk on the 1996 pedal). It doesn't change the ring modulator",
                           "How much of the distortion you hear (Suck on the 1996 pedal)",
                           "How loud the pedal is (Heave on the 1996 pedal)",
                           "The tone your guitar is multiplied by. At noon it's 488 Hz, where the 1996 pedal is fixed; low settings growl and warble, high ones clang",
                           "How much of the ring modulator you hear (Smear on the 1996 pedal)" });
    }
};
} // namespace pe
