#pragma once

// Line 6 AM4 Amp Modeler: sixteen amps in front of your amp. Sources in Line6Fours.h (this one's own handbook).
//
// From the handbook: the amps and their years, the dial, and which tone controls are the amp's own: the Champ has
// none, the Deluxe and AC-15 only a treble roll-off (the Treble knob), the Deluxe Reverb and Twinmaster no Mid; the
// AC-30's Mid is its Cut knob. The spare knobs are plain EQ, flat at noon. The JTM-45's tone controls come
// before the distortion and lose their grip as Drive goes up; the JCM-800's come after it (it has a master volume, so its power stage stays fairly clean here). The Twin mostly just
// gets louder; the Twinmaster distorts in its power stage and sags; the Deluxe Reverb loses highs as it is
// driven; Insane is a Soldano into a Rectifier. The noise gate was a hidden option (a switch here).
// Tone stacks: the standard Fender / Marshall / Vox network with each amp's usual published part values.
// Guesses: gain per amp, stages, bias, sag, voicing around the stack.
// Added: CAB, a plain guitar speaker curve. The handbook mentions no speaker simulation and the pedal is meant for a
// real amp's input; without an amp or cab after it, it will sound harsh. Off by default.

#include "Line6DM4.h"

namespace pe
{
namespace am4
{
using namespace l6;
enum Model { tinyTweed, smallTweed, tweed410, blackface112, blackface212, classA15, classA30, matchChief, zenMaster, plexi45, plexi50, brit800, solo100, rectified, insane, tubePreamp };
inline const char* const names[numModels] = { "Tiny Tweed", "Small Tweed", "Tweed 410", "Blackface 112", "Blackface 212", "Class A-15", "Class A-30", "Match Chief",
                                              "Zen Master", "Plexi 45", "Plexi 50", "Brit 800", "Solo 100", "Rectified", "Insane", "Tube Preamp" };
inline const char* const sources[numModels] = { "Fender Champ, 1961", "Fender Deluxe, 1953", "Fender Bassman, 1959", "Fender Deluxe Reverb, 1964", "Fender Twin Reverb, 1965", "Vox AC-15, 1960", "Vox AC-30 Top Boost, 1967", "Matchless Chieftain, 1996",
                                                "Budda Twinmaster, 2000", "Marshall JTM-45, 1965", "Marshall Plexi 50, 1968", "Marshall JCM-800, 1987", "Soldano SLO-100, 1995", "Mesa Dual Rectifier, 2001", "Line 6 original", "Line 6 original" };
enum Knob { model, drive, bass, mid, treble, volume, gate, cab, numControls };

enum Stack { none, tweedStack, fenderStack, marshallStack, plexiStack, moddedStack, voxStack };
enum Role { stackKnob, flat, rolloff, cut }; // what a tone knob is on an amp
struct Amp
{
    int stages;
    double gainLo, gainHi;      // dB, across DRIVE, over all preamp stages
    double coupling, bias;      // Hz between stages; asymmetry
    double bright;              // dB of extra top at low DRIVE
    Stack stack;
    bool after;                 // tone controls after the preamp's distortion
    double power, powerBias, sag; // dB into the power stage; class A lean; how far it droops
    double lp, peakHz, peakDb;  // voicing
    Role bass, mid, treble;
};
inline const Amp& amp (int m) noexcept
{
    static constexpr Amp a[numModels] = {
        { 1, 2, 34,   60, 0.30, 0, none,          true,  12, 0.30, 0.5,  6500, 500, 2,    flat, flat, flat },
        { 1, 4, 38,   70, 0.28, 0, none,          true,  12, 0.18, 0.7,  7000, 600, 2,    flat, flat, rolloff },
        { 2, 4, 42,   45, 0.18, 3, tweedStack,    true,  8,  0.06, 0.4,  8000, 1200, 1,   stackKnob, stackKnob, stackKnob },
        { 2, 0, 40,   50, 0.16, 6, fenderStack,   false, 9,  0.06, 0.4,  8500, 2500, 1,   stackKnob, flat, stackKnob },
        { 2, 0, 28,   40, 0.12, 5, fenderStack,   false, 2,  0.02, 0.1,  10000, 3000, 1.5, stackKnob, stackKnob, stackKnob },
        { 2, 2, 38,   80, 0.26, 2, none,          true,  9,  0.22, 0.4,  7500, 900, 2.5,  flat, flat, rolloff },
        { 2, 4, 42,   90, 0.24, 5, voxStack,      true,  8,  0.20, 0.35, 10000, 2200, 3,  stackKnob, cut, stackKnob },
        { 2, 4, 42,   80, 0.22, 3, marshallStack, true,  8,  0.18, 0.4,  9000, 1500, 2,   stackKnob, stackKnob, stackKnob },
        { 2, 0, 34,   60, 0.16, 2, marshallStack, true,  16, 0.10, 0.9,  8000, 800, 2,    stackKnob, flat, stackKnob },
        { 2, 6, 48,   60, 0.18, 4, tweedStack,    false, 7,  0.06, 0.35, 8000, 900, 1.5,  stackKnob, stackKnob, stackKnob },
        { 2, 8, 52,   90, 0.18, 5, plexiStack,    false, 8,  0.05, 0.3,  9500, 1600, 2,   stackKnob, stackKnob, stackKnob },
        { 3, 14, 62,  110, 0.18, 4, plexiStack,   true,   -8, 0.04, 0.2,  9000, 1500, 2.5, stackKnob, stackKnob, stackKnob },
        { 4, 20, 76,  100, 0.18, 2, moddedStack,  true,  -8, 0.03, 0.15, 8500, 1200, 2,   stackKnob, stackKnob, stackKnob },
        { 4, 22, 78,  70, 0.20, 0, moddedStack,   true,   -6, 0.03, 0.3,  7500, 110, 4,    stackKnob, stackKnob, stackKnob },
        { 4, 34, 92,  80, 0.18, 0, moddedStack,   true,   -6, 0.03, 0.2,  7000, 100, 5,    stackKnob, stackKnob, stackKnob },
        { 1, -4, 34,  15, 0.35, 0, none,          true,  -8, 0.02, 0.0,  18000, 1000, 0,  flat, flat, flat },
    };
    return a[m];
}

/** The Fender / Marshall / Vox tone stack (D. T. Yeh's coefficients), bilinear, at any sample rate. */
class ToneStack
{
public:
    struct Parts { double r1, r2, r3, r4, c1, c2, c3; };
    static const Parts& parts (Stack s) noexcept
    {
        static constexpr Parts p[] = { {}, { 250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9 },   // 5F6-A, JTM-45
                                       { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 },   // blackface
                                       { 250e3, 1e6, 25e3, 56e3, 330e-12, 22e-9, 22e-9 },
                                       { 220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9 },       // plexi, JCM-800
                                       { 250e3, 1e6, 25e3, 47e3, 500e-12, 20e-9, 20e-9 },       // Soldano, Mesa
                                       { 1e6, 1e6, 10e3, 100e3, 50e-12, 22e-9, 22e-9 } };       // Top Boost
        return p[s];
    }
    void reset() noexcept { z1 = z2 = z3 = 0.0; }
    void set (const Parts& p, double bassKnob, double m, double t, double fs) noexcept
    {
        const double l = std::exp ((clamp01 (bassKnob) - 1.0) * 3.4);
        const auto [r1, r2, r3, r4, c1, c2, c3] = p;
        b1 = t * c1 * r1 + m * c3 * r3 + l * (c1 * r2 + c2 * r2) + (c1 * r3 + c2 * r3);
        b2 = t * (c1 * c2 * r1 * r4 + c1 * c3 * r1 * r4) - m * m * (c1 * c3 * r3 * r3 + c2 * c3 * r3 * r3) + m * (c1 * c3 * r1 * r3 + c1 * c3 * r3 * r3 + c2 * c3 * r3 * r3)
           + l * (c1 * c2 * r1 * r2 + c1 * c2 * r2 * r4 + c1 * c3 * r2 * r4) + l * m * (c1 * c3 * r2 * r3 + c2 * c3 * r2 * r3) + (c1 * c2 * r1 * r3 + c1 * c2 * r3 * r4 + c1 * c3 * r3 * r4);
        const double ccc = c1 * c2 * c3;
        b3 = l * m * ccc * (r1 * r2 * r3 + r2 * r3 * r4) - m * m * ccc * (r1 * r3 * r3 + r3 * r3 * r4) + m * ccc * (r1 * r3 * r3 + r3 * r3 * r4)
           + t * ccc * r1 * r3 * r4 - t * m * ccc * r1 * r3 * r4 + t * l * ccc * r1 * r2 * r4;
        a1 = (c1 * r1 + c1 * r3 + c2 * r3 + c2 * r4 + c3 * r4) + m * c3 * r3 + l * (c1 * r2 + c2 * r2);
        a2 = m * (c1 * c3 * r1 * r3 - c2 * c3 * r3 * r4 + c1 * c3 * r3 * r3 + c2 * c3 * r3 * r3) + l * m * (c1 * c3 * r2 * r3 + c2 * c3 * r2 * r3) - m * m * (c1 * c3 * r3 * r3 + c2 * c3 * r3 * r3)
           + l * (c1 * c2 * r2 * r4 + c1 * c2 * r1 * r2 + c1 * c3 * r2 * r4 + c2 * c3 * r2 * r4)
           + (c1 * c2 * r1 * r4 + c1 * c3 * r1 * r4 + c1 * c2 * r3 * r4 + c1 * c2 * r1 * r3 + c1 * c3 * r3 * r4 + c2 * c3 * r3 * r4);
        a3 = l * m * ccc * (r1 * r2 * r3 + r2 * r3 * r4) - m * m * ccc * (r1 * r3 * r3 + r3 * r3 * r4) + m * ccc * (r3 * r3 * r4 + r1 * r3 * r3 - r1 * r3 * r4)
           + l * ccc * r1 * r2 * r4 + ccc * r1 * r3 * r4;
        const double c = 2.0 * fs, k = c * c, h = c * k;
        const double A0 = 1.0 + a1 * c + a2 * k + a3 * h;
        n0 = (b1 * c + b2 * k + b3 * h) / A0;
        n1 = (b1 * c - b2 * k - 3.0 * b3 * h) / A0;
        n2 = (-b1 * c - b2 * k + 3.0 * b3 * h) / A0;
        n3 = (-b1 * c + b2 * k - b3 * h) / A0;
        d1 = (3.0 + a1 * c - a2 * k - 3.0 * a3 * h) / A0;
        d2 = (3.0 - a1 * c - a2 * k + 3.0 * a3 * h) / A0;
        d3 = (1.0 - a1 * c + a2 * k - a3 * h) / A0;
    }
    /** Gain of the analogue network, for tests. */
    double gainAt (double hz) const noexcept
    {
        const std::complex<double> s (0.0, twoPi * hz);
        return std::abs (s * (b1 + s * (b2 + s * b3)) / (1.0 + s * (a1 + s * (a2 + s * a3))));
    }
    double process (double x) noexcept
    {
        const double y = n0 * x + z1;
        z1 = n1 * x - d1 * y + z2;
        z2 = n2 * x - d2 * y + z3;
        z3 = n3 * x - d3 * y;
        return y;
    }

private:
    double b1 = 0, b2 = 0, b3 = 0, a1 = 0, a2 = 0, a3 = 0, n0 = 1, n1 = 0, n2 = 0, n3 = 0, d1 = 0, d2 = 0, d3 = 0, z1 = 0, z2 = 0, z3 = 0;
};

inline double rolloffHz (double v) noexcept { return expMap (v, 900.0, 12000.0); }
inline double cutHz (double v) noexcept { return expMap (v, 14000.0, 1500.0); }

inline std::array<Reading, 5> readings (int m, const double* v)
{
    const auto& a = amp (m);
    const auto dial = [] (double x) { return juce::String (10.0 * x, 1); };
    const auto knob = [&] (Role role, const char* name, double x)
    {
        return role == flat ? Reading { juce::String (name) + " EQ", dm4::dbText (0.8 * dm4::eqDb (x)) }
             : role == cut ? Reading { "CUT", dial (x) } : role == rolloff ? Reading { "TONE", dial (x) } : Reading { name, dial (x) };
    };
    return { Reading { "DRIVE", dial (v[0]) }, knob (a.bass, "BASS", v[1]), knob (a.mid, "MID", v[2]), knob (a.treble, "TREBLE", v[3]), Reading { "VOLUME", levelText ((float) v[4], 12.0) } };
}

class Model16
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        eq.prepare (fs);
        brightA = lpCoeff (1500.0, fs);
        dcA = lpCoeff (12.0, fs);
        sagUp = onePole (0.012, fs);
        sagDown = onePole (0.15, fs);
        envUp = onePole (0.0008, fs);
        envDown = onePole (0.05, fs);
        openA = onePole (0.0015, fs);
        closeA = onePole (0.06, fs);
        cabHp.highPass (75.0, 0.9, fs);
        cabDip.peak (420.0, 0.8, -4.0, fs);
        cabPeak.peak (2700.0, 1.1, 5.0, fs);
        cabLp1.lowPass (4600.0, 0.54, fs);
        cabLp2.lowPass (4600.0, 1.3, fs);
        reset();
    }
    void reset()
    {
        stack.reset();
        eq.reset();
        for (auto* f : { &input, &voice, &top, &roll, &cabHp, &cabDip, &cabPeak, &cabLp1, &cabLp2 })
            f->reset();
        for (auto& c : couple) c = 0.0;
        brightLp = dc = droop = env = 0.0;
        fade = 1.0;
        door = 1.0;
    }
    void setControls (const KnobValues& k)
    {
        wanted = modelAt (rotaryIndex (k[Knob::model], numModels));
        knobs = k;
        if (current < 0)
            current = wanted;
        if (current == wanted)
            apply();
    }

    double process (double x) noexcept
    {
        if (current != wanted || fade < 1.0)
        {
            fade = juce::jlimit (0.0, 1.0, fade + (current == wanted ? 1.0 : -1.0) / (0.005 * fs));
            if (current != wanted && fade <= 0.0)
            {
                current = wanted;
                reset();
                fade = 0.0;
                apply();
            }
        }
        if (gateOn) // listens to the guitar, closes after the amp
        {
            const double lv = std::abs (x);
            env += (lv > env ? envUp : envDown) * (lv - env);
            if (env > 0.0032) open = true;
            else if (env < 0.0016) open = false;
        }
        else
            open = true;
        door += (open ? openA : closeA) * ((open ? 1.0 : 0.0) - door);

        x = input.process (0, x);
        brightLp += brightA * (x - brightLp);
        x += (bright - 1.0) * (x - brightLp);
        if (! a.after)
            x = tone (x);
        double lean = a.bias;
        for (int i = 0; i < a.stages; ++i)
        {
            x = std::tanh (perStage * x + lean) - offset * (lean > 0.0 ? 1.0 : -1.0);
            lean = -lean; // each stage turns the signal over
            couple[i] += coupleA * (x - couple[i]);
            x -= couple[i];
        }
        if (a.after)
            x = tone (x);
        // power stage: the supply droops under load and comes back
        const double p = power * x;
        const double load = std::abs (p);
        droop += (load > droop ? sagUp : sagDown) * (load - droop);
        const double rail = 1.0 / (1.0 + 0.45 * a.sag * juce::jmin (2.5, droop));
        x = rail * (std::tanh (p / rail + a.powerBias) - powerOffset);
        x = top.process (0, voice.process (0, x));
        if (cabOn)
            x = 1.35 * cabLp2.process (0, cabLp1.process (0, cabPeak.process (0, cabDip.process (0, cabHp.process (0, x)))));
        dc += dcA * (x - dc);
        return fade * door * level * (x - dc);
    }

private:
    double tone (double x) noexcept
    {
        if (a.stack != none)
            x = 4.0 * stack.process (x);
        if (rolled)
            x = roll.process (0, x);
        return eq.process (x);
    }
    void apply() noexcept
    {
        a = amp (current);
        const double v = knobs[drive], b = knobs[bass], m = knobs[mid], t = knobs[treble];
        const double total = a.gainLo + (a.gainHi - a.gainLo) * v;
        perStage = dbToGain (total / a.stages);
        offset = std::tanh (a.bias);
        powerOffset = std::tanh (a.powerBias);
        power = dbToGain (a.power + (current == blackface212 || a.stages > 2 ? 0.0 : 4.0 * v));
        bright = dbToGain (a.bright * (1.0 - v));
        coupleA = lpCoeff (a.coupling, fs);
        input.highPass (current == tubePreamp ? 10.0 : 40.0, 0.6, fs);
        if (a.stack != none) // (amps without a Mid have a fixed resistor there)
            stack.set (ToneStack::parts (a.stack), b, a.mid == stackKnob ? m : a.mid == cut ? 1.0 : 0.68, t, fs);
        rolled = a.treble == rolloff || a.mid == cut;
        if (rolled)
            roll.lowPass (a.treble == rolloff ? rolloffHz (t) : cutHz (m), 0.55, fs);
        eq.set (a.bass == flat ? 0.8 * dm4::eqDb (b) : 0.0, a.mid == flat ? 0.8 * dm4::eqDb (m) : 0.0, a.treble == flat ? 0.8 * dm4::eqDb (t) : 0.0, fs);
        voice.peak (a.peakHz, 0.7, a.peakDb, fs);
        top.lowPass (a.lp, 0.6, fs);
        gateOn = knobs[Knob::gate] >= 0.5f;
        cabOn = knobs[Knob::cab] >= 0.5f;
        level = levelAtNoon (knobs[volume], 12.0) * dbToGain (trims[current]);
    }
    static constexpr double trims[numModels] = { -12.5, -12.2, -14.2, -12.6, -6.7, -11.8, -13.6, -14.0, -12.1, -14.5, -14.8, -11.8, -12.8, -18.0, -18.9, -2.5 };

    double fs = 192000.0;
    int current = -1, wanted = 0;
    KnobValues knobs {};
    Amp a {};
    ToneStack stack;
    dm4::FlatEq eq;
    Biquad input, voice, top, roll, cabHp, cabDip, cabPeak, cabLp1, cabLp2;
    double perStage = 1.0, offset = 0.0, powerOffset = 0.0, power = 1.0, bright = 1.0, level = 1.0, couple[4] {}, coupleA = 0.001, brightLp = 0.0, brightA = 0.1, dc = 0.0, dcA = 0.001;
    double droop = 0.0, sagUp = 0.01, sagDown = 0.001, env = 0.0, envUp = 0.01, envDown = 0.001, door = 1.0, openA = 0.01, closeA = 0.001, fade = 1.0;
    bool rolled = false, gateOn = false, cabOn = false, open = true;
};
} // namespace am4

class Line6AM4 final : public CircuitPedal<am4::Model16>
{
public:
    Line6AM4() : CircuitPedal (makeInfo()) {}
    static PedalInfo makeInfo()
    {
        std::vector<KnobSpec> k { l6::modelDial (am4::names, am4::matchChief), reel::percent ("Drive", 0.5f), reel::percent ("Bass", 0.5f), reel::percent ("Mid", 0.5f),
                                  reel::percent ("Treble", 0.5f), reel::levelKnob ("Volume", 0.5f, 12.0), ff::twoWay ("Gate", 0.0f, "Off", "On"), ff::twoWay ("Cab", 0.0f, "Off", "On") };
        return withHelp ({ "line6am4", "AM4", "Line 6", juce::Colour (0xffa52a2a), juce::Colour (0xffffffff), std::move (k) }, {
            "which amp you hear.",
            "how hard the amp is driven.",
            "the amp's own bass control, or a plain EQ if it had none; the panel shows which.",
            "the amp's own middle control, a plain EQ if it had none, or the AC-30's Cut.",
            "the amp's own treble or tone control, or a plain EQ if it had none.",
            "output level.",
            "closes when you stop playing, to hide hum. A hidden option on the real one.",
            "adds a plain guitar speaker. Turn it on when no amp or cabinet follows on the track.",
        });
    }
};
} // namespace pe
