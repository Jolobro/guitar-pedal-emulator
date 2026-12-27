#pragma once

// JHS Bonsai: nine Tube Screamer relatives behind one Volume / Tone / Drive and a mode rotary, each
// a separate component-level simulation.
//
// Shared topology (General Guitar Gadgets ITS8 = TS808 designators; R.G. Keen, "The Technology of
// the Tube Screamer"):
//   C1 22n, R1 1k, R2 510k -> buffer -> C2 1u, R5 10k -> IC1a (4558) non-inverting: R7 51k + DRIVE
//   500k log || C4 51p || the clipping diodes, over R6 4k7 + C3 47n -> R8 1k, C5 220n low-pass ->
//   IC1b with TONE (20k) between its inputs, the wiper to ground through R11 220R + C9 220n -> 1k,
//   C8 1u -> VOLUME 100k log -> C10 100n -> output follower -> R15, 10u, R13.
//
//   OD-1 (1977)     GGG's OD-1 schematic: 47n / 4n7 coupling, 33k + 1M Drive, no 51p, one diode against
//                   two, then an inverting stage (10k / 10k || 18n) and a 10k Level. No tone
//                   control: Tone does nothing in this mode, as on the Bonsai. Inverts the signal
//   808 (1979)      as above, 100R / 10k output
//   TS9 (1982)      470R / 100k output: the only change (Keen), so it sounds almost the same
//   MSL (1985)      Metal Screamer: a TS9 with 82n instead of 47n (Mirosol's teardown)
//   TS10 (1986)     a TS9 with 220R in series with the op-amp's input (Keen): also almost the same
//   Exar OD-1 (1989) a Polish Tube Screamer clone. Documented only as "asymmetrical clipping,
//                   different pot values": one diode against two and a 1M Drive are the guess
//   TS7+ (1999)     the TS7's Hot switch: 4k7 + 47n becomes 1k + 470n, and 470n joins a 220n tone cap in
//                   series (forum trace; which tone cap is a guess: C5 here)
//   Keeley Mod Plus (2002) R6 2k4, R7 20k, C3 100n, C9 180n (GGG's mod list), 808 output
//   JHS Strong (2009) NO VALUES PUBLISHED. JHS: asymmetric clipping, more volume and gain range, more high
//                   end. Guessed: one diode against two, R6 3k3, R7 20k, C3 100n, C5 120n

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace bonsai
{
using cs::Circuit;

enum Mode { od1, ts808, ts9, msl, ts10, exar, ts7, keeley, jhs, numModes };

inline const std::array<juce::String, numModes>& modeNames()
{
    static const std::array<juce::String, numModes> names { "OD-1", "808", "TS9", "MSL", "TS10", "Exar OD-1",
                                                            "TS7+", "Keeley Mod Plus", "JHS Strong" };
    return names;
}

constexpr double siIs = 2.52e-9, siN = 1.752;                // 1N914-class silicon
constexpr double gbw4558 = 3.0e6, slew4558 = 1.7e6, rail = 3.3; // swing either side of the 4.5 V reference
inline cs::BjtModel c1815() { return { 1.0e-14, 300.0, 4.0, 1.0 }; } // 2SC1815-GR

struct Values
{
    double c1, rBias, c2, r5;       // input cap and bias, coupling cap and bias at the op-amp
    double rPlus;                   // TS10's 220R
    double r6, c3, r7, drive, c4;   // gain leg, minimum gain, Drive pot, feedback cap (0 = none)
    bool asymmetric;                // one diode against two
    double c5, c9;                  // tone: low-pass cap, wiper cap
    double rOutSeries, rOutShunt;
};

constexpr double k = 1e3, u = 1e-6, n = 1e-9, p = 1e-12;

inline const Values& valuesFor (int mode)
{
    // clang-format off
    static const std::array<Values, numModes> all { {
        // C1    R2     C2     R5     R+   R6     C3     R7    Drive  C4     asym   C5     C9     Rser Rshunt
        { 47*n, 470*k, 4.7*n, 100*k, 0,   4.7*k, 47*n,  33*k, 1e6,   0,     true,  18*n,  0,     1*k, 100*k }, // OD-1 (C5 is C13 across the inverting stage)
        { 22*n, 510*k, 1*u,   10*k,  0,   4.7*k, 47*n,  51*k, 500*k, 51*p,  false, 220*n, 220*n, 100, 10*k },
        { 22*n, 510*k, 1*u,   10*k,  0,   4.7*k, 47*n,  51*k, 500*k, 51*p,  false, 220*n, 220*n, 470, 100*k },
        { 22*n, 510*k, 1*u,   10*k,  0,   4.7*k, 82*n,  51*k, 500*k, 51*p,  false, 220*n, 220*n, 470, 100*k },
        { 22*n, 510*k, 1*u,   10*k,  220, 4.7*k, 47*n,  51*k, 500*k, 51*p,  false, 220*n, 220*n, 470, 100*k },
        { 22*n, 510*k, 1*u,   10*k,  0,   4.7*k, 47*n,  51*k, 1e6,   51*p,  true,  220*n, 220*n, 470, 100*k },
        { 22*n, 510*k, 1*u,   10*k,  0,   1*k,   470*n, 51*k, 500*k, 51*p,  false, 150*n, 220*n, 470, 100*k },
        { 22*n, 510*k, 1*u,   10*k,  0,   2.4*k, 100*n, 20*k, 500*k, 51*p,  false, 220*n, 180*n, 100, 10*k },
        { 22*n, 510*k, 1*u,   10*k,  0,   3.3*k, 100*n, 20*k, 500*k, 51*p,  true,  120*n, 220*n, 470, 100*k },
    } };
    // clang-format on
    return all[(size_t) mode];
}

/** The Tone pot's S-shaped "G" taper: slow at both ends, where this circuit does all its work. */
inline double gTaper (double v) noexcept
{
    v = std::clamp (v, 0.0, 1.0);
    return v * v * (3.0 - 2.0 * v);
}

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, tone, drive, mode };

    void prepare (double fs)
    {
        for (int m = 0; m < numModes; ++m)
            build (screamers[(size_t) m], m, fs);
    }

    void reset() { screamers[(size_t) active].reset(); }

    void setControls (const KnobValues& kv)
    {
        const auto m = rotaryIndex (kv[mode], numModes);
        const bool switched = m != active;
        active = m;
        auto& s = screamers[(size_t) active];
        const auto& x = valuesFor (active);
        auto r = [] (double ohms) { return std::max (1.0, ohms); };

        s.clipper.setResistance (s.drivePot, x.r7 + x.drive * cs::audioTaper (kv[drive]));
        if (active != od1)
        {
            const auto t = gTaper (kv[tone]); // right = treble: the wiper moves to the inverting input
            s.output.setResistance (s.tonePlus, r (20e3 * t));
            s.output.setResistance (s.toneMinus, r (20e3 * (1.0 - t)));
        }
        const auto pot = active == od1 ? 10e3 : 100e3;
        const auto v = cs::audioTaper (kv[volume]); // one physical pot for every mode, so one taper
        s.output.setResistance (s.volTop, r (pot * (1.0 - v)));
        s.output.setResistance (s.volBottom, r (pot * v));

        if (switched) // the new circuit starts from its operating point
            s.reset();
    }

    double process (double vin) noexcept
    {
        auto& s = screamers[(size_t) active];
        s.clipper.setSource (s.input, vin);
        s.clipper.process();
        s.output.setSource (s.toneInput, s.clipper.probe (s.clipProbe));
        s.output.process();
        return s.output.probe (s.outProbe);
    }

    /** For tests. */
    int activeMode() const noexcept { return active; }
    const Circuit& clipCircuit (int m) const noexcept { return screamers[(size_t) m].clipper; }
    const Circuit& outCircuit (int m) const noexcept { return screamers[(size_t) m].output; }
    double followerEmitter (int m) const { return screamers[(size_t) m].output.v (screamers[(size_t) m].emitter) + 4.5; }

private:
    /** Split at IC1a's output, which is a voltage source as far as the next stage can tell. */
    struct Screamer
    {
        Circuit clipper, output;
        int input = 0, drivePot = 0, clipProbe = 0;
        int toneInput = 0, tonePlus = 0, toneMinus = 0, volTop = 0, volBottom = 0, outProbe = 0, emitter = 0;
        void reset()
        {
            clipper.reset();
            output.setSource (toneInput, 0.0);
            output.reset();
        }
    };

    // Node 0 is the 4.5 V reference throughout; the supply rails are at +/-4.5 V.
    static void build (Screamer& s, int m, double fs)
    {
        s = {};
        const auto& x = valuesFor (m);
        {
            auto& c = s.clipper;
            const auto src = c.node(), in = c.node(), a = c.node(), b = c.node(), buffered = c.node();
            s.input = c.voltageSource (src);
            c.resistor (src, in, 5e3); // the pickup's source resistance
            c.capacitor (in, a, x.c1);
            c.resistor (a, b, 1e3);
            c.resistor (b, Circuit::gnd, x.rBias);
            c.vcvs (buffered, Circuit::gnd, b, Circuit::gnd, 1.0); // Q1, an emitter follower

            const auto bias = c.node(), minus = c.node(), out = c.node(), leg = c.node();
            c.capacitor (buffered, bias, x.c2);
            c.resistor (bias, Circuit::gnd, x.r5);
            int plus = bias;
            if (x.rPlus > 0.0)
            {
                plus = c.node();
                c.resistor (bias, plus, x.rPlus);
            }
            c.slowOpAmp (plus, minus, out, -rail, rail, gbw4558, slew4558);
            c.resistor (minus, leg, x.r6);
            c.capacitor (leg, Circuit::gnd, x.c3);
            s.drivePot = c.resistor (minus, out, 100e3);
            if (x.c4 > 0.0)
                c.capacitor (minus, out, x.c4);
            if (x.asymmetric)
            {
                c.diode (minus, out, siIs, siN);
                c.diode (out, minus, siIs, 2.0 * siN);
            }
            else
                c.diodePair (minus, out, siIs, siN);
            s.clipProbe = c.addProbe (out);
            c.prepare (fs);
        }
        {
            auto& c = s.output;
            const auto in = c.node(), minus = c.node(), o = c.node(), cc = c.node(), top = c.node(), wiper = c.node();
            s.toneInput = c.voltageSource (in);
            if (m == od1)
            {
                c.resistor (in, minus, 10e3);
                c.resistor (minus, o, 10e3);
                c.capacitor (minus, o, x.c5);
                c.opAmp (Circuit::gnd, minus, o, -rail, rail);
            }
            else
            {
                const auto plus = c.node(), w = c.node(), foot = c.node();
                c.resistor (in, plus, 1e3);
                c.capacitor (plus, Circuit::gnd, x.c5);
                c.resistor (plus, Circuit::gnd, 10e3);
                c.resistor (minus, o, 1e3);
                s.tonePlus = c.resistor (plus, w, 10e3);
                s.toneMinus = c.resistor (w, minus, 10e3);
                c.resistor (w, foot, 220.0);
                c.capacitor (foot, Circuit::gnd, x.c9);
                c.opAmp (plus, minus, o, -rail, rail);
            }
            c.capacitor (o, cc, 1e-6);
            c.resistor (cc, top, m == od1 ? 4.7e3 : 1e3);
            s.volTop = c.resistor (top, wiper, 50e3);
            s.volBottom = c.resistor (wiper, Circuit::gnd, 50e3);

            // Q2, the output follower: its pull-down is where the 808 and the TS9 differ
            const auto up = c.node(), down = c.node(), base = c.node(), e = c.node(), ser = c.node(), out = c.node();
            c.voltageSource (up, Circuit::gnd, 4.5);
            c.voltageSource (down, Circuit::gnd, -4.5);
            c.capacitor (wiper, base, m == od1 ? 47e-9 : 100e-9);
            c.resistor (base, Circuit::gnd, m == od1 ? 1e6 : 510e3);
            c.bjtActive (up, base, e, false, c1815());
            c.resistor (e, down, 10e3);
            c.resistor (e, ser, x.rOutSeries);
            c.capacitor (ser, out, m == od1 ? 1e-6 : 10e-6);
            c.resistor (out, Circuit::gnd, x.rOutShunt);
            c.resistor (out, Circuit::gnd, 1e6); // the amp
            s.emitter = e;
            s.outProbe = c.addProbe (out);
            c.prepare (fs);
        }
    }

    std::array<Screamer, numModes> screamers;
    int active = ts808;
};
} // namespace bonsai

class JHSBonsai final : public CircuitPedal<bonsai::Model>
{
public:
    JHSBonsai() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        PedalInfo info { "jhsbonsai", "Bonsai", "JHS",
                         juce::Colour (0xff3dbb3a), juce::Colour (0xff1b2420),
                         { { "Volume", 0.8f, dial }, { "Tone", 0.5f, dial }, { "Drive", 0.5f, dial } } };
        KnobSpec m { "Mode", rotaryValue (bonsai::ts808, bonsai::numModes),
                     [] (float v) { return bonsai::modeNames()[(size_t) rotaryIndex (v, bonsai::numModes)]; } };
        for (auto& name : bonsai::modeNames())
            m.rotaryNames.push_back (name);
        info.knobs.push_back (m);
        return info;
    }
};
} // namespace pe
