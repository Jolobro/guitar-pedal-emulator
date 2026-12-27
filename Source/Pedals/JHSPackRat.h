#pragma once

// JHS PackRat: nine RAT circuits behind one Volume / Filter / Distortion and a mode rotary, each a
// separate component-level simulation.
//
// Shared topology (designators of the "Multi-RAT" drawing, G. Tranter / GGBB, rev. I, traced from
// real units):
//   input C3 into R4 (bias) -> R5 1k, C4 1n -> op-amp +, gain set by the DISTORTION rheostat || C5
//   100p over two legs to ground (R7 560 + C6 4u7, R6 47 + C7 2u2) -> R8 1k, C9 4u7 -> clipping
//   diodes to ground -> FILTER rheostat + R9, C11 to ground -> C12 -> JFET follower (R11 10k) ->
//   C13 -> VOLUME. Most of a RAT's character is its slow op-amp: the gain (up to x2300) runs out
//   of bandwidth and slew rate long before it runs out of ohms, so both are simulated.
//
//   OG (1979)          Multi-RAT, "early big-box": LM308 with 33p, 150k Distortion, 3n filter cap,
//                      TONE pot reverse log and wired the other way round (clockwise = brighter)
//   White Face (1984)  Multi-RAT, "RAT" column: 30p, 100k, 3n3; clockwise = darker from here on
//   Turbo (1989)       "TR" column: red LEDs, follower biased to half supply, 10u out
//   BRAT (1997)        NO SCHEMATIC FOUND. JHS: "adds an input buffer, soft clipping (in addition to
//                      the traditional hard clipping) and several capacitor changes". The part
//                      values are guesses: two 1N4148s in series each way in the op-amp's feedback,
//                      10u / 1u gain legs and a 2n2 filter cap (a reviewer hears scooped mids)
//   Dirty (2004)       "YDR" column: OP07, 1N34A germaniums
//   LA (1986)          Ibanez LM7 "LA Metal", Dirk Hendrik's schematic (2007): input buffer, JRC5534
//                      slowed to RAT speed by a 1n8 compensation cap, a single 56R + 10u leg, NO
//                      clipping diodes (the op-amp hits its rails), 2SK118 follower, 1n2 filter cap
//   MO'D (2005)        IvIark's verified Landgraff MO'D layout (tagboardeffects): LM308 with 51p,
//                      1N4148s one against two. The real pedal's clipping switch is fixed there
//   Wave Cannon (2010) Storyboardist's trace (effectslayouts): TL071, 180R + 3u3 and 820R + 4u7
//                      legs with a 1k Shape pot in the first (fixed at half: JHS has no such knob),
//                      red/green LEDs, 50k linear Tone with 10n
//   JHS                NO SCHEMATIC FOUND. "Louder, bigger and has a huge range of tones": guessed as
//                      the White Face with LEDs, an OP07 and larger input, gain-leg and output caps
//
// Filter directions on the real PackRat (bonedo's test): modes 1, 4, 7 and 8 are brightest fully
// clockwise, the others fully counter-clockwise. Reproduced here. The real pedal has one set of pots for
// every mode, so Volume and Distortion keep one (audio) taper even where an original differed.

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace packrat
{
using cs::Circuit;

enum Mode { og, whiteFace, turbo, brat, dirty, la, landgraff, waveCannon, jhs, numModes };

inline const std::array<juce::String, numModes>& modeNames()
{
    static const std::array<juce::String, numModes> names { "OG", "White Face", "Turbo", "BRAT", "Dirty", "LA",
                                                            "Landgraff MO'D", "Wave Cannon", "JHS" };
    return names;
}

enum class Clip { silicon, led, germanium, oneAgainstTwo, none };

constexpr double siIs = 2.52e-9, siN = 1.752; // 1N914 / 1N4148
constexpr double ledIs = 5e-19, ledN = 2.0;   // red LED, ~1.7 V
constexpr double geIs = 2.0e-7, geN = 1.35;   // 1N34A, ~0.35 V at 5 mA

/** One op-amp's speed: gain-bandwidth (Hz), slew rate (V/s) and swing either side of half supply. */
struct Amp
{
    double gbw, slew, swing;
};
/** An LM308's speed is set by its compensation cap: 1 MHz and 0.3 V/us at 30 pF. */
constexpr Amp lm308 (double pF) { return { 1.0e6 * 30.0 / pF, 0.3e6 * 30.0 / pF, 3.5 }; }
constexpr Amp op07 { 0.6e6, 0.3e6, 3.3 };
constexpr Amp tl071 { 3.0e6, 13.0e6, 3.1 };
constexpr Amp ne5534With1n8 { 0.23e6, 0.135e6, 3.4 }; // 10 MHz, 6 V/us at 22 pF plus ~19 pF inside

constexpr cs::JfetModel j2n5458 { 0.87e-3, -2.4 }; // Idss ~5 mA
constexpr cs::JfetModel j2n5457 { 1.125e-3, -1.372 };
constexpr cs::JfetModel j2sk118 { 1.23e-3, -0.9 }; // O grade: Idss ~1 mA

struct Values
{
    double cBuffer;              // input cap of a buffer stage; 0 = the guitar drives the op-amp stage directly
    double rIn, cIn, rBias;      // pulldown at the input, C3, R4
    double rSeries, cShunt;      // R5, C4 (0 = none)
    double leg1R, leg1C, leg2R, leg2C; // gain legs (leg2R 0 = none)
    double distortion;
    bool softClip;               // diodes in the op-amp's feedback as well
    Amp amp; double rOut;        // resistance inside the loop, after the op-amp
    Clip clip;
    bool filterBrightCw, linearFilter; double filter, rFilter, cFilter;
    double rGate, gateBias; cs::JfetModel jfet;
    double cOut, rOutLoad;
};

constexpr double k = 1e3, M = 1e6, u = 1e-6, n = 1e-9;

inline const Values& valuesFor (int mode)
{
    // clang-format off
    static const std::array<Values, numModes> all { {
        // buffer rIn   cIn    rBias  R5     C4     leg 1         leg 2          distort  soft   op-amp         rOut clip                 filter: cw, lin, pot, R, C          gate R, bias, JFET        cOut  load
        { 0,     10*M,  22*n,  1*M,   1*k,   1*n,   560, 4.7*u,   47, 2.2*u,     150*k,  false, lm308 (33),    0,   Clip::silicon,       true,  false, 100*k, 1.5*k, 3*n,      1*M,   0,   j2n5458,   1*u,  1*M },
        { 0,     10*M,  22*n,  1*M,   1*k,   1*n,   560, 4.7*u,   47, 2.2*u,     100*k,  false, lm308 (30),    0,   Clip::silicon,       false, false, 100*k, 1.6*k, 3.3*n,    1*M,   0,   j2n5458,   1*u,  1*M },
        { 0,     2.2*M, 22*n,  2.2*M, 1*k,   1*n,   560, 4.7*u,   47, 2.2*u,     100*k,  false, lm308 (30),    0,   Clip::led,           false, false, 100*k, 1.6*k, 3.3*n,    1.1*M, 4.5, j2n5458,   10*u, 10*k },
        { 47*n,  1*M,   22*n,  1*M,   1*k,   1*n,   560, 10*u,    47, 1*u,       100*k,  true,  lm308 (30),    0,   Clip::silicon,       true,  false, 100*k, 1.6*k, 2.2*n,    1*M,   0,   j2n5458,   1*u,  1*M },
        { 0,     10*M,  22*n,  1*M,   1*k,   1*n,   560, 4.7*u,   47, 2.2*u,     100*k,  false, op07,          0,   Clip::germanium,     false, false, 100*k, 1.6*k, 3.3*n,    1*M,   0,   j2n5458,   1*u,  1*M },
        { 47*n,  510*k, 39*n,  1*M,   10*k,  0,     56,  10*u,    0,  0,         100*k,  false, ne5534With1n8, 200, Clip::none,          false, false, 100*k, 2.2*k, 1.2*n,    1*M,   0,   j2sk118,   1*u,  510*k },
        { 0,     1*M,   22*n,  1*M,   1*k,   1*n,   560, 4.7*u,   47, 2.2*u,     100*k,  false, lm308 (51),    0,   Clip::oneAgainstTwo, true,  false, 100*k, 1.5*k, 3.3*n,    1*M,   0,   j2n5457,   1*u,  1*M },
        { 0,     1*M,   47*n,  1*M,   1*k,   1*n,   820, 4.7*u,   680, 3.3*u,    100*k,  false, tl071,         0,   Clip::led,           true,  true,  50*k,  1*k,   10*n,     1*M,   0,   j2n5457,   1*u,  1*M },
        { 0,     1*M,   47*n,  1*M,   1*k,   1*n,   560, 10*u,    47, 4.7*u,     100*k,  false, op07,          0,   Clip::led,           false, false, 100*k, 1.6*k, 3.3*n,    1.1*M, 4.5, j2n5458,   10*u, 1*M },
    } };
    // clang-format on
    return all[(size_t) mode];
}

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, filter, distortion, mode };

    void prepare (double fs)
    {
        for (int m = 0; m < numModes; ++m)
            build (rats[(size_t) m], valuesFor (m), fs);
    }

    void reset() { rats[(size_t) active].reset(); }

    void setControls (const KnobValues& kv)
    {
        const auto m = rotaryIndex (kv[mode], numModes);
        const bool switched = m != active;
        active = m;
        auto& r = rats[(size_t) active];
        const auto& x = valuesFor (active);

        r.gain.setResistance (r.distPot, 50.0 + x.distortion * cs::audioTaper (kv[distortion]));
        // rheostat: more ohms = darker. A reversed (clockwise-bright) pot is the mirror image.
        const auto turned = x.filterBrightCw ? 1.0f - kv[filter] : kv[filter];
        const auto f = x.linearFilter ? cs::linearTaper (turned) : cs::audioTaper (turned);
        r.gain.setResistance (r.filterPot, 10.0 + x.filter * f);
        const auto v = cs::audioTaper (kv[volume]);
        r.out.setResistance (r.volTop, std::max (1.0, 100e3 * (1.0 - v)));
        r.out.setResistance (r.volBottom, std::max (1.0, 100e3 * v));

        if (switched) // the new circuit starts from its operating point
            r.reset();
    }

    double process (double vin) noexcept
    {
        auto& r = rats[(size_t) active];
        r.gain.setSource (r.input, vin);
        r.gain.process();
        r.out.setSource (r.gateInput, r.gain.probe (r.gateProbe));
        r.out.process();
        return r.out.probe (r.outProbe);
    }

    /** For tests. */
    int activeMode() const noexcept { return active; }
    const Circuit& gainCircuit (int m) const noexcept { return rats[(size_t) m].gain; }
    const Circuit& outCircuit (int m) const noexcept { return rats[(size_t) m].out; }
    double followerSource (int m) const { return rats[(size_t) m].out.v (rats[(size_t) m].source); }

private:
    /** One RAT: everything up to the follower's gate (which draws no current), then the follower and Volume. */
    struct Rat
    {
        Circuit gain, out;
        int input = 0, distPot = 0, filterPot = 0, gateProbe = 0;
        int gateInput = 0, volTop = 0, volBottom = 0, outProbe = 0, source = 0;
        void reset()
        {
            gain.reset();
            out.setSource (gateInput, 0.0);
            out.reset();
        }
    };

    static void build (Rat& r, const Values& x, double fs)
    {
        r = {};
        {
            // the op-amp stage is written relative to its 4.5 V reference, everything after C9
            // relative to ground: C9 separates them, so both are node 0 here
            auto& c = r.gain;
            const auto src = c.node(), in = c.node();
            r.input = c.voltageSource (src);
            c.resistor (src, in, 5e3); // the pickup's source resistance
            int drive = in;
            if (x.cBuffer > 0.0)
            {
                const auto a = c.node(), b = c.node(), e = c.node();
                c.capacitor (in, a, x.cBuffer);
                c.resistor (a, b, 1e3);
                c.resistor (b, Circuit::gnd, x.rIn);
                c.vcvs (e, Circuit::gnd, b, Circuit::gnd, 1.0); // follower
                drive = e;
            }
            else
                c.resistor (in, Circuit::gnd, x.rIn);

            const auto bias = c.node(), plus = c.node(), minus = c.node(), opOut = c.node();
            c.capacitor (drive, bias, x.cIn);
            c.resistor (bias, plus, x.rSeries);
            c.resistor (bias, Circuit::gnd, x.rBias);
            if (x.cShunt > 0.0)
                c.capacitor (plus, Circuit::gnd, x.cShunt);
            c.slowOpAmp (plus, minus, opOut, -x.amp.swing, x.amp.swing, x.amp.gbw, x.amp.slew);
            int o = opOut;
            if (x.rOut > 0.0)
            {
                o = c.node();
                c.resistor (opOut, o, x.rOut);
            }
            r.distPot = c.resistor (minus, o, 50e3);
            c.capacitor (minus, o, 100e-12);
            auto leg = [&] (double ohms, double farads)
            {
                const auto l = c.node();
                c.resistor (minus, l, ohms);
                c.capacitor (l, Circuit::gnd, farads);
            };
            leg (x.leg1R, x.leg1C);
            if (x.leg2R > 0.0)
                leg (x.leg2R, x.leg2C);
            if (x.softClip)
                c.diodePair (minus, o, siIs, 2.0 * siN); // two in series each way

            const auto cc = c.node(), clip = c.node(), f = c.node(), lp = c.node(), gate = c.node();
            c.resistor (o, cc, 1e3);
            c.capacitor (cc, clip, 4.7e-6);
            c.resistor (clip, Circuit::gnd, 1e6);
            switch (x.clip)
            {
                case Clip::silicon: c.diodePair (clip, Circuit::gnd, siIs, siN); break;
                case Clip::led: c.diodePair (clip, Circuit::gnd, ledIs, ledN); break;
                case Clip::germanium: c.diodePair (clip, Circuit::gnd, geIs, geN); break;
                case Clip::oneAgainstTwo:
                    c.diode (clip, Circuit::gnd, siIs, siN);
                    c.diode (Circuit::gnd, clip, siIs, 2.0 * siN);
                    break;
                case Clip::none: break;
            }
            r.filterPot = c.resistor (clip, f, 50e3);
            c.resistor (f, lp, x.rFilter);
            c.capacitor (lp, Circuit::gnd, x.cFilter);
            c.capacitor (lp, gate, 22e-9);
            c.resistor (gate, Circuit::gnd, x.rGate);
            r.gateProbe = c.addProbe (gate);
            c.prepare (fs);
        }
        {
            auto& c = r.out;
            const auto rail = c.node(), bias = c.node(), gate = c.node(), s = c.node(), top = c.node(), out = c.node();
            c.voltageSource (rail, Circuit::gnd, 9.0);
            c.voltageSource (bias, Circuit::gnd, x.gateBias);
            r.gateInput = c.voltageSource (gate, bias);
            c.jfetActive (rail, gate, s, false, x.jfet);
            c.resistor (s, Circuit::gnd, 10e3);
            c.capacitor (s, top, x.cOut);
            if (x.rOutLoad < 100e3) // R15 sits across the pot; larger values are the next input's
                c.resistor (top, Circuit::gnd, x.rOutLoad);
            r.volTop = c.resistor (top, out, 50e3);
            r.volBottom = c.resistor (out, Circuit::gnd, 50e3);
            c.resistor (out, Circuit::gnd, std::max (x.rOutLoad, 510e3));
            r.source = s;
            r.outProbe = c.addProbe (out);
            c.prepare (fs);
        }
    }

    std::array<Rat, numModes> rats;
    int active = og;
};
} // namespace packrat

class JHSPackRat final : public CircuitPedal<packrat::Model>
{
public:
    JHSPackRat() : CircuitPedal (makeInfo()) {}

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        PedalInfo info { "jhspackrat", "PackRat", "JHS",
                         juce::Colour (0xff3b3b3c), juce::Colour (0xffe8e8e6),
                         { { "Volume", 0.65f, dial }, { "Filter", 0.5f, dial }, { "Distortion", 0.5f, dial } } };
        KnobSpec m { "Mode", 0.0f, [] (float v) { return packrat::modeNames()[(size_t) rotaryIndex (v, packrat::numModes)]; } };
        for (auto& name : packrat::modeNames())
            m.rotaryNames.push_back (name);
        info.knobs.push_back (m);
        return info;
    }
};
} // namespace pe
