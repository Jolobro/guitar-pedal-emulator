#pragma once

// MXR Phaser: the Phase 95, the Phase 100 and the Deep Phase behind one selector.
//
// Phase 95 = a Phase 45 and a Phase 90 with a Script switch. From General Guitar Gadgets' redrawings of the
// originals (the 95's own surface-mount board is not published):
//   Phase 90: 10n / 480k input -> buffer -> four stages of 10k / 10k, 47n into 22k || 2N5952 -> dry and wet
//     into a 2N4125 inverting mixer (150k each, 56k collector load). R15 (22k) from the last stage back to
//     stage 2's inverting input: that is the "block" sound, and the Script switch takes it out.
//     LFO: Schmitt oscillator (150k / 470k, 15u through 4k7 + 500k reverse log), through 3M9 / 1M and 47n to the gates.
//   Phase 45: x1.5 input stage, two stages of 47n into 20k || 2N5952 with half the drain signal on the gate
//     (which cancels the JFET's distortion), 10k + 10k mix. LFO 150k / 150k, 10u through 7k5 + 500k.
//     The original has no feedback; Dunlop says the 95 has a block 45, so here its Script-off sound feeds the
//     last stage back to the input stage through the 90's 22k. GUESS.
// Phase 100 (GGG again): x1.5 input stage, ten stages of 10n: two fixed (20k), six swept (100k || a photocell),
//   two fixed; 6k2 + 6k2 mix. Intensity is two switches: regeneration (15k from stage 9 back to stage 3) and
//   sweep width (3k9 across the 6k2 that the LFO's 100k works into). A Darlington with 20R drives the three LEDs.
// Deep Phase: NO SCHEMATIC. From the M279 manual: Speed 0.15 to 50 Hz (its figure), feedback "adjusts the
//   intensity and sharpness of the peaks", 4 stages or 8 with Mode II, level-matched. Everything else is a guess:
//   clean stages swept 130 Hz to 2.6 kHz, feedback round all of them up to 0.82.
//
// Other guesses: 2N5952 Vp -2 V / Ron 180 ohms, both trimmers, op-amp swing 1.2 .. 8 V, the photocell
// (9.8k at 1 mA, power 0.85, 5 / 35 ms) and its 1 mA centre current.

#include "CircuitPedal.h"
#include "LovetoneParts.h"

namespace pe
{
namespace mxrphase
{
enum Knob { speed, feedback, mode, intensity, stages90, script, modeII, numKnobs };
enum Mode { phase95, phase100, deepPhase, numModes };

inline const std::array<juce::String, numModes>& modeNames()
{
    static const std::array<juce::String, numModes> names { "Phase 95", "Phase 100", "Deep Phase" };
    return names;
}

/** The four Intensity positions in the order printed on the Phase 100, clockwise. */
inline const std::array<juce::String, 4>& intensityNames()
{
    static const std::array<juce::String, 4> names { "Wide + Feedback", "Wide", "Narrow + Feedback", "Narrow" };
    return names;
}

/** Straight up to 80% of the way to either rail, then rounds off into it. */
inline double softClip (double v, double lo, double hi) noexcept
{
    const auto rail = v >= 0.0 ? hi : -lo, x = std::abs (v), knee = 0.8 * rail;
    if (x <= knee)
        return v;
    const auto y = knee + (rail - knee) * std::tanh ((x - knee) / (rail - knee));
    return v >= 0.0 ? y : -y;
}

/** The two-op-amp-threshold oscillator MXR used: a capacitor charged through the Speed pot towards the
    op-amp's output, which flips when the capacitor passes a fraction of that output. */
struct SchmittLfo
{
    static constexpr double outLo = 1.2, outHi = 8.0;
    double thLo = 4.0, thHi = 5.8, farads = 15e-6, rFixed = 4.7e3;
    double v = 5.0;
    bool high = true;

    double resistance (double knob) const noexcept { return rFixed + 500e3 * lt::audioTaper (1.0 - knob); }
    double hz (double knob) const noexcept
    {
        const auto t = std::log ((outHi - thLo) / (outHi - thHi)) + std::log ((thHi - outLo) / (thLo - outLo));
        return 1.0 / (resistance (knob) * farads * t);
    }
    double step (double coeff) noexcept // dt / RC
    {
        v += coeff * ((high ? outHi : outLo) - v);
        if (high ? v >= thHi : v <= thLo)
            high = ! high;
        v = std::clamp (v, thLo, thHi);
        return v;
    }
    double centre() const noexcept { return 0.5 * (thLo + thHi); }
};

inline SchmittLfo lfo90()
{
    // + input: 150k from the 5.1 V reference, 470k from the output
    auto th = [] (double out) { return (5.1 * 470.0 + out * 150.0) / 620.0; };
    return { th (SchmittLfo::outLo), th (SchmittLfo::outHi), 15e-6, 4.7e3 };
}
inline SchmittLfo lfo45()  { return { (9.0 + SchmittLfo::outLo) / 3.0, (9.0 + SchmittLfo::outHi) / 3.0, 10e-6, 7.5e3 }; }
inline SchmittLfo lfo100() { return { (9.0 + SchmittLfo::outLo) / 3.0, (9.0 + SchmittLfo::outHi) / 3.0, 15e-6, 4.7e3 }; }

/** Deep Phase: 0.15 .. 50 Hz, with about 1.2 Hz at noon. */
inline double deepHz (double knob) noexcept { return 0.15 * std::pow (50.0 / 0.15, std::pow (std::clamp (knob, 0.0, 1.0), 1.5)); }

/** A 2N5952 as a gate-controlled resistor. x = 1 - Vgs/Vp: 0 at pinch-off. */
struct Jfet
{
    static constexpr double ron = 180.0, vp = 2.0;
    /** Conductance with vds across the channel; `linearised` = half of vds is on the gate. */
    static double conductance (double x, double vds, bool linearised) noexcept
    {
        const auto d = vds / vp;
        if (linearised)
            x += 0.5 * d;
        if (std::abs (d) < 1e-6)
            return std::max (0.0, x) / ron;
        const auto s = std::max (0.0, x), t = std::max (0.0, x - d); // the source end and the drain end
        return (s * s - t * t) / (2.0 * d * ron);
    }
};

class Model
{
public:
    static constexpr int controlInterval = 16;
    static constexpr bool alwaysUpdate = false;
    static constexpr int maxStages = 10;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        aIn = coefficient (1.0 / (2.0 * lt::pi * 480e3 * 10e-9));
        aGate = lt::onePole (796e3 * 47e-9, fs); // 3M9 || 1M into 47n
        cell.rDark = 1.0e6;
        cell.rAt1mA = 9.8e3;
        cell.gamma = 0.85;
        cell.tauOn = 0.005;
        cell.tauOff = 0.035;
        cell.prepare (fs / lampInterval);
        reset();
    }

    void reset()
    {
        clearAudio();
        sweep = { lfo45(), lfo90(), lfo100() };
        gate45 = 0.0;
        gate90 = 0.0;
        cell.reset (1.0);
        cellOhms = cell.resistance();
        lampMa = 1.0;
        deepPhasePos = 0.0;
    }

    void setControls (const KnobValues& kv)
    {
        const auto m = rotaryIndex (kv[mode], numModes);
        const auto four = kv[stages90] >= 0.5f, eight = kv[modeII] >= 0.5f;
        if (m != active || four != is90 || eight != isEight)
            clearAudio();
        active = m;
        is90 = four;
        isEight = eight;
        isScript = kv[script] >= 0.5f;
        const auto pos = rotaryIndex (kv[intensity], 4);
        wide = pos < 2;
        regen = pos == 0 || pos == 2;
        fb = 0.82 * kv[feedback];
        for (size_t i = 0; i < sweep.size(); ++i)
            sweepRate[i] = 1.0 / (sweep[i].resistance (kv[speed]) * sweep[i].farads * fs);
        deepStep = deepHz (kv[speed]) / fs;

        aOut = coefficient (active == phase95 ? 25.0 : active == phase100 ? 1.2 : 8.0);
    }

    double process (double vin) noexcept
    {
        // 10n into 480k, the same in all the schematics (the last 10k of it is in series)
        const auto lp = inState + (vin - inState) * aIn;
        inState = 2.0 * lp - inState;
        const auto x = (vin - lp) * 0.979;

        double y = 0.0;
        if (active == phase95)
            y = is90 ? run90 (x) : run45 (x);
        else
            y = active == phase100 ? run100 (x) : runDeep (x);

        const auto dc = outState + (y - outState) * aOut;
        outState = 2.0 * dc - outState;
        return y - dc;
    }

    /** For tests: where the swept stages' poles are now, Hz. */
    double poleHz() const noexcept { return lastPole; }
    /** ... and the speed at a knob position. */
    static double rateHz (int m, bool four, double knob)
    {
        return m == deepPhase ? deepHz (knob) : (m == phase100 ? lfo100() : four ? lfo90() : lfo45()).hz (knob);
    }

private:
    struct Stage
    {
        double s = 0.0, a = 0.1, vPlus = 0.0;
    };
    static constexpr int lampInterval = 16;
    static constexpr double railLo = -3.7, railHi = 3.4; // op-amp swing about the reference

    void clearAudio() noexcept
    {
        for (auto& s : st)
            s = {};
        inState = outState = 0.0;
        lampCounter = 0;
    }

    double coefficient (double hz) const noexcept
    {
        // tan() to well within a component's tolerance over the range used here
        const auto w = std::min (lt::pi * hz / fs, 0.9), w2 = w * w;
        const auto g = w * (1.0 + w2 * (1.0 / 3.0 + w2 * (2.0 / 15.0)));
        return g / (1.0 + g);
    }
    double pole (double farads, double siemens) const noexcept { return coefficient (siemens / (2.0 * lt::pi * farads)); }

    /** A row of n all-pass stages, y = 2 v+ - x, with v+ the input through a capacitor into a resistance.
        The output of stage `from` comes back with gain `gain` to the output of stage `into` (through its
        inverting input, which also raises what v+ is multiplied by), or to the row's input when into < 0.
        The loop is solved within the sample. Returns the last output; `first` becomes the row's input. */
    double runStages (double& first, int n, int from, int into, double gain) noexcept
    {
        double f = 0.0;
        if (gain != 0.0)
        {
            double c0 = first, c1 = into < 0 ? gain : 0.0; // signal = c0 + c1 * f
            for (int i = 0; i <= from; ++i)
            {
                const auto& s = st[(size_t) i];
                const auto m = i == into ? 2.0 - gain : 2.0;
                const auto k = m * (1.0 - s.a) - 1.0;
                c0 = c0 * k - m * (1.0 - s.a) * s.s;
                c1 = c1 * k + (i == into ? gain : 0.0);
            }
            f = softClip (c0 / (1.0 - c1), railLo, railHi);
        }
        if (into < 0)
            first = softClip (first + gain * f, railLo, railHi);
        auto x = first;
        for (int i = 0; i < n; ++i)
        {
            auto& s = st[(size_t) i];
            const auto low = s.s + (x - s.s) * s.a;
            s.s = 2.0 * low - s.s;
            s.vPlus = x - low;
            x = softClip ((i == into ? 2.0 - gain : 2.0) * s.vPlus - x + (i == into ? gain * f : 0.0), railLo, railHi);
        }
        return x;
    }

    void setJfets (int n, double gate, double shunt, bool linearised) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            auto& s = st[(size_t) i];
            s.a = pole (47e-9, 1.0 / shunt + Jfet::conductance (gate, s.vPlus, linearised));
        }
        lastPole = (1.0 / shunt + Jfet::conductance (gate, 0.0, linearised)) / (2.0 * lt::pi * 47e-9);
    }

    double run90 (double x) noexcept
    {
        auto& l = sweep[1];
        const auto drive = (l.step (sweepRate[1]) - l.centre()) * (1.0 / 4.9) / Jfet::vp;
        gate90 += aGate * (drive - gate90);
        setJfets (4, 0.09 + gate90, 22e3, false);
        auto dry = x;
        const auto wet = runStages (dry, 4, 3, 1, isScript ? 0.0 : -10.0 / 22.0);
        // Q5 inverts, rests at 3.2 V and tops out at the 5.1 V reference its emitter sits on
        return 0.93 * softClip (-0.95 * (dry + wet), -3.1, 1.8);
    }

    double run45 (double x) noexcept
    {
        auto& l = sweep[0];
        const auto drive = (l.step (sweepRate[0]) - l.centre()) * (1.0 / 4.9) / Jfet::vp;
        gate45 += aGate * (drive - gate45);
        setJfets (2, 0.12 + gate45, 20e3, true);
        const auto q = isScript ? 0.0 : 10.0 / 22.0;
        auto dry = softClip (x * (1.5 + q), railLo, railHi);
        const auto wet = runStages (dry, 2, 1, -1, -q);
        return 0.963 * 0.5 * (dry + wet);
    }

    double run100 (double x) noexcept
    {
        auto& l = sweep[2];
        const auto v = l.step (sweepRate[2]) - l.centre();
        if (--lampCounter < 0)
        {
            lampCounter = lampInterval - 1;
            // what is left of the LFO at the Darlington's base: 100k into 6k2, or 6k2 || 3k9 (|| 150k)
            const auto r = wide ? 6.2e3 : 1.0 / (1.0 / 6.2e3 + 1.0 / 3.9e3 + 1.0 / 150e3);
            const auto dv = v * r / (100e3 + r);
            // dv = 20R (I - Ic) + 2 Vt ln (I / Ic), I in mA round a centre of 1 mA
            for (int i = 0; i < 3; ++i)
            {
                const auto err = 0.020 * (lampMa - 1.0) + 0.0517 * std::log (lampMa) - dv;
                lampMa = std::max (0.02, lampMa - err / (0.020 + 0.0517 / lampMa));
            }
            cellOhms = cell.process (lampMa);
            const auto swept = 1.0 / 100e3 + 1.0 / cellOhms;
            lastPole = swept / (2.0 * lt::pi * 10e-9);
            for (int i = 0; i < 10; ++i)
                st[(size_t) i].a = pole (10e-9, i >= 2 && i < 8 ? swept : 1.0 / 20e3);
        }
        auto dry = softClip (1.5 * x, railLo, railHi);
        const auto wet = runStages (dry, 10, 8, 2, regen ? -10.0 / 15.0 : 0.0);
        return 0.977 * 0.5 * (dry + wet);
    }

    double runDeep (double x) noexcept
    {
        deepPhasePos += deepStep;
        deepPhasePos -= std::floor (deepPhasePos);
        if (--lampCounter < 0)
        {
            lampCounter = 3;
            const auto t = 0.5 - 0.5 * std::cos (2.0 * lt::pi * deepPhasePos);
            lastPole = lt::expRange (t, 130.0, 2600.0);
            const auto a = coefficient (lastPole);
            for (auto& s : st)
                s.a = a;
        }
        const auto n = isEight ? 8 : 4;
        auto dry = x;
        const auto wet = runStages (dry, n, n - 1, -1, fb);
        return 0.72 * std::pow (1.0 - fb, 0.4) * (dry + wet); // the level match
    }

    double fs = 96000.0;
    int active = phase95;
    bool is90 = true, isScript = false, isEight = false, wide = true, regen = true;
    double fb = 0.0;

    std::array<Stage, maxStages> st;
    double aIn = 0.1, aOut = 0.001, aGate = 0.001, inState = 0.0, outState = 0.0;

    std::array<SchmittLfo, 3> sweep { lfo45(), lfo90(), lfo100() };
    std::array<double, 3> sweepRate {}; // dt / RC
    double gate45 = 0.0, gate90 = 0.0, lampMa = 1.0, cellOhms = 9.8e3, deepPhasePos = 0.0, deepStep = 0.0, lastPole = 0.0;
    lt::Ldr cell;
    int lampCounter = 0;
};
} // namespace mxrphase

class MXRPhaser final : public CircuitPedal<mxrphase::Model>
{
public:
    MXRPhaser() : CircuitPedal (makeInfo()) { setOversamplingStages (1); }

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        PedalInfo info { "mxrphaser", "Phaser", "MXR", juce::Colour (0xfff47a16), juce::Colour (0xff17110c),
                         { { "Speed", 0.35f, dial }, { "Feedback", 0.4f, dial } } };

        KnobSpec model { "Mode", 0.0f, [] (float v) { return mxrphase::modeNames()[(size_t) rotaryIndex (v, mxrphase::numModes)]; } };
        for (auto& n : mxrphase::modeNames())
            model.rotaryNames.push_back (n);
        info.knobs.push_back (model);

        KnobSpec intensity { "Intensity", 0.0f, [] (float v) { return mxrphase::intensityNames()[(size_t) rotaryIndex (v, 4)]; } };
        for (auto& n : mxrphase::intensityNames())
            intensity.rotaryNames.push_back (n);
        info.knobs.push_back (intensity);

        auto toggle = [&info] (const char* name, float value, const char* off, const char* on)
        {
            KnobSpec s { name, value, [=] (float v) { return juce::String (v >= 0.5f ? on : off); } };
            s.isSwitch = true;
            s.positionNames = { off, "", on };
            info.knobs.push_back (s);
        };
        toggle ("45/90", 1.0f, "45", "90");
        toggle ("Script", 0.0f, "Off", "On");
        toggle ("Mode II", 0.0f, "4 stages", "8 stages");

        return withHelp (info, { "how fast it sweeps, in every mode",
                                 "Deep Phase only: sharper, more vocal peaks",
                                 "which MXR phaser this is",
                                 "Phase 100 only: how far it sweeps, with or without feedback",
                                 "Phase 95 only: two stages (45, subtle) or four (90)",
                                 "Phase 95 only: takes the feedback out for the softer 1970s sound",
                                 "Deep Phase only: eight stages instead of four" });
    }
};
} // namespace pe
