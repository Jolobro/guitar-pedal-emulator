#pragma once

// SIB! Echodrive: Rick Hamel's mains-powered 12AX7 echo. Noel Gallagher leaves its echo off and keeps it on as a
// tube preamp ("I never have the delay on it at all, but it's got a valve in"): every knob at zero, VOLUME about 3:00.
//
// The tube half and the red version's echo are at component level, from the schematic in Dead End FX's Reflektor
// build document (2023), traced from a red unit:
//   - V1A: 47k grid stopper, 2k2 || 47n cathode, 100k plate. The small cathode cap lifts the top end.
//   - its output is the dry signal, and reaches the echo through 470k. ECHODRIVE (RECORD LEVEL on the blue one) is
//     a 100k rheostat + 10k that loads that point down, REPEAT mixes the echo back in there: so both set the feedback.
//   - a 2N3819 booster, then the delay chip's input amplifier (33k in, 47k || 220p feedback)
//   - the delay's output through 470k into 220k || 470p (dark above ~2.3 kHz, once more on every repeat) and V1B
//     (4k7 || 10n cathode, 100k plate), so the tube drives every repeat again
//   - MIX is a 500k pot with its wiper grounded: it shorts out one side or the other. VOLUME, 500k linear, is last.
// Red: a PT2395 delta-modulation chip with 256 Kbit of memory; 20-400 ms or 200 ms-1.3 s (the maker's figures).
// Blue, the original and Noel's: the same tube stage (by an owner's recollection) with two MN3005 bucket brigades.
//
// Judgment calls:
//   - the blue one's delay board is undocumented: taken as straight MN3005s in place of the PT2395, over the chip's
//     own clock range (100 to 10 kHz = 41 to 410 ms), with 3.6 kHz filters either side and no compander
//   - the supply is the traced unit's ~165 V (the clone runs at 180-195 V)
//   - the JFET sits at the datasheet's low end, which matches the voltages in the schematic; the PT2395's step sizes
//     are the DE7 model's, and it uses a quarter of its memory in the short range
//   - chipGain, the delay's own gain: set by the build document's calibration (everything at half: 15 to 20 audible
//     repeats), which it says varies from chip to chip; the blue one is set the same way

#include "CircuitPedal.h"
#include "CircuitSolver.h"

namespace pe
{
namespace echodrive
{
using cs::Circuit;

enum Knob { mix, volume, delay, recordLevel, repeat, echoType, numKnobs };
enum class Echo { analog, digitalShort, digitalLong };

inline Echo echoOf (double v) noexcept { return v < 0.25 ? Echo::analog : v < 0.75 ? Echo::digitalShort : Echo::digitalLong; }

/** Seconds of delay for a DELAY position: the pot is the clock's timing resistor, so it runs evenly. */
inline double delayFor (double knob, Echo e) noexcept
{
    constexpr double lo[] { 0.04096, 0.020, 0.200 }, hi[] { 0.4096, 0.400, 1.300 };
    return lo[(int) e] + (hi[(int) e] - lo[(int) e]) * std::clamp (knob, 0.0, 1.0);
}

/** Two-pole Butterworth low-pass (trapezoidal state-variable). */
struct LowPass2
{
    void set (double hz, double fs) noexcept
    {
        g = std::tan (juce::MathConstants<double>::pi * hz / fs);
        a = 1.0 / (1.0 + g * (g + juce::MathConstants<double>::sqrt2));
    }
    double process (double x) noexcept
    {
        const auto v3 = x - s2, v1 = a * (s1 + g * v3), v2 = s2 + g * v1;
        s1 = 2.0 * v1 - s1;
        s2 = 2.0 * v2 - s2;
        return v2;
    }
    void reset() noexcept { s1 = s2 = 0.0; }
    double g = 0.1, a = 1.0, s1 = 0.0, s2 = 0.0;
};

/** Two MN3005s in a row: 8192 stages, two per clock period. */
class BucketBrigade
{
public:
    static constexpr int periods = 4096;

    void prepare (double newFs)
    {
        fs = newFs;
        line.assign ((size_t) periods, 0.0f);
        for (auto* f : { &in1, &in2, &out1, &out2 })
            f->set (3600.0, fs);
        reset();
    }

    void reset()
    {
        std::fill (line.begin(), line.end(), 0.0f);
        for (auto* f : { &in1, &in2, &out1, &out2 })
            f->reset();
        phase = previous = held = 0.0;
        index = 0;
        seed = 12345u;
    }

    double process (double x, double seconds) noexcept
    {
        const auto y = in2.process (in1.process (x));
        // each tick is placed where it falls inside this sample; the held output is averaged over the sample
        const auto inc = (double) periods / (seconds * fs);
        phase += inc;
        double acc = 0.0, t0 = 0.0;
        while (phase >= 1.0)
        {
            phase -= 1.0;
            const auto t = std::clamp ((inc - phase) / inc, 0.0, 1.0);
            acc += held * (t - t0);
            t0 = t;
            held = line[(size_t) index];
            line[(size_t) index] = (float) (limit * std::tanh ((previous + (y - previous) * t) / limit) + hiss());
            index = index + 1 == periods ? 0 : index + 1;
        }
        acc += held * (1.0 - t0);
        previous = y;
        return out2.process (out1.process (acc));
    }

private:
    static constexpr double limit = 1.9; // volts a bucket holds, as in the Memory Man

    double hiss() noexcept // about 75 dB below clipping
    {
        seed = seed * 1664525u + 1013904223u;
        return 4.2e-4 * ((double) (seed >> 8) / 8388608.0 - 1.0);
    }

    std::vector<float> line;
    LowPass2 in1, in2, out1, out2;
    double fs = 192000.0, phase = 0.0, previous = 0.0, held = 0.0;
    int index = 0;
    uint32_t seed = 12345u;
};

/** The PT2395: a one-bit adaptive delta modulator writing into a RAM. A longer delay is a slower clock, so grainier. */
class DeltaDelay
{
public:
    static constexpr int longBits = 262144, shortBits = longBits / 4;

    void prepare (double newFs)
    {
        fs = newFs;
        ram.assign ((size_t) longBits, 0);
        smoothing.set (6000.0, fs);
        reset();
    }

    void reset()
    {
        for (size_t i = 0; i < ram.size(); ++i)
            ram[i] = (uint8_t) (i & 1); // silence: steps up and down in turn
        enc = dec = {};
        phase = 0.0;
        index = 0;
        smoothing.reset();
    }

    void setDelay (double seconds, bool isLong) noexcept
    {
        bits = isLong ? longBits : shortBits;
        clock = (double) bits / seconds;
        leak = std::exp (-1.0 / (clock * 0.001));
        syllabic = std::exp (-1.0 / (clock * 0.005));
        stepMax = 0.25 * std::sqrt (100e3 / clock);
        stepMin = stepMax * 0.012;
    }

    double process (double x) noexcept
    {
        phase += clock / fs;
        while (phase >= 1.0)
        {
            phase -= 1.0;
            const auto old = ram[(size_t) ((index - bits + longBits) & (longBits - 1))];
            const auto bit = (uint8_t) (x > enc.y ? 1 : 0);
            step (enc, bit);
            step (dec, old);
            ram[(size_t) index] = bit;
            index = (index + 1) & (longBits - 1);
        }
        return smoothing.process (dec.y);
    }

private:
    struct Codec { double y = 0.0, step = 0.0; int run = 0, last = -1; };

    void step (Codec& c, uint8_t bit) const noexcept
    {
        c.run = bit == c.last ? c.run + 1 : 1;
        c.last = bit;
        c.step = c.step * syllabic + (c.run >= 3 ? (1.0 - syllabic) * stepMax : 0.0);
        const auto delta = stepMin + c.step;
        c.y = std::clamp (c.y * leak + (bit != 0 ? delta : -delta), -2.4, 2.4);
    }

    std::vector<uint8_t> ram;
    LowPass2 smoothing;
    Codec enc, dec;
    double fs = 192000.0, clock = 300e3, phase = 0.0, leak = 0.99, syllabic = 0.999, stepMax = 0.1, stepMin = 0.001;
    int bits = shortBits, index = 0;
};

class Model
{
public:
    static constexpr int controlInterval = 32;
    static constexpr bool alwaysUpdate = false;

    static constexpr double supply = 165.0;
    static constexpr double chipGain = 0.86;
    static constexpr double chipSwing = 2.2; // the PT2395's amplifier on 5 V, either way

    void prepare (double newFs)
    {
        fs = newFs;
        c = {};
        c.setDcLeak (1e-12);
        const auto raw = c.node(), b = c.node();
        c.voltageSource (raw, Circuit::gnd, supply);
        c.resistor (raw, b, 10e3);               // R32
        c.capacitor (b, Circuit::gnd, 22e-6);    // C33

        // V1A
        const auto in = c.node(), g1 = c.node(), k1 = c.node(), p1 = c.node(), dry = c.node();
        input = c.voltageSource (in);
        c.resistor (in, g1, 47e3);               // R7
        c.resistor (g1, Circuit::gnd, 1e6);      // R6
        c.triode (p1, g1, k1, {});
        c.capacitor (g1, p1, 1.7e-12);
        c.resistor (b, p1, 100e3);               // R5
        c.resistor (k1, Circuit::gnd, 2.2e3);    // R8
        c.capacitor (k1, Circuit::gnd, 47e-9);   // C6
        c.capacitor (p1, dry, 100e-9);           // C5
        const auto zobel = c.node();
        c.capacitor (dry, zobel, 220e-12);       // C11
        c.resistor (zobel, Circuit::gnd, 33e3);  // R17

        // V1B, driven by the delay through R26
        const auto e = c.node(), ec = c.node(), g2 = c.node(), k2 = c.node(), p2 = c.node(), wet = c.node();
        echo = c.voltageSource (e);
        c.resistor (e, ec, 470e3);               // R26
        c.capacitor (ec, g2, 100e-9);            // C4
        c.resistor (g2, Circuit::gnd, 220e3);    // R3
        c.capacitor (g2, Circuit::gnd, 470e-12); // C3
        c.triode (p2, g2, k2, {});
        c.capacitor (g2, p2, 1.7e-12);
        c.resistor (b, p2, 100e3);               // R4
        c.resistor (k2, Circuit::gnd, 4.7e3);    // R2
        c.capacitor (k2, Circuit::gnd, 10e-9);   // C2
        c.capacitor (p2, wet, 100e-9);           // C9

        // MIX (its wiper grounded) and VOLUME
        const auto a1 = c.node(), a2 = c.node(), sum = c.node();
        c.resistor (dry, a1, 220e3);             // R11
        c.capacitor (dry, a1, 100e-12);          // C7
        c.resistor (wet, a2, 220e3);             // R12
        c.capacitor (wet, a2, 100e-12);          // C8
        mixDry = c.resistor (a1, Circuit::gnd, 250e3);
        mixWet = c.resistor (a2, Circuit::gnd, 250e3);
        c.resistor (a1, sum, 220e3);             // R9
        c.resistor (a2, sum, 220e3);             // R10
        c.resistor (sum, Circuit::gnd, 500e3);   // VOLUME

        // what gets recorded: the dry signal and REPEAT, loaded down by ECHODRIVE
        const auto x = c.node(), rt = c.node(), rw = c.node();
        c.resistor (dry, x, 470e3);              // R18
        c.resistor (wet, rt, 220e3);             // R13
        repeatTop = c.resistor (rt, rw, 50e3);
        repeatBottom = c.resistor (rw, Circuit::gnd, 50e3);
        c.resistor (rw, x, 100e3);               // R15
        record = c.resistor (x, Circuit::gnd, 60e3); // R16 10k + ECHODRIVE

        // the JFET booster, into the virtual ground of the delay chip's amplifier
        const auto v12 = c.node(), g3 = c.node(), s3 = c.node(), d3 = c.node(), r22 = c.node();
        c.voltageSource (v12, Circuit::gnd, 12.0);
        c.resistor (x, g3, 100.0);               // R19
        c.jfet (d3, g3, s3, false, { 2.0e-3 / (0.66 * 0.66), -0.66 }); // 2N3819: 0.385 V on the source
        c.diode (g3, s3, 1e-14, 1.0);
        c.capacitor (g3, d3, 3e-12);
        c.resistor (v12, d3, 2.2e3);             // R20
        c.resistor (s3, Circuit::gnd, 1e3);      // R21
        c.capacitor (s3, Circuit::gnd, 2.2e-6);  // C12
        c.capacitor (d3, r22, 110e-9);           // C13 and C14, 220n each, in series
        c.resistor (r22, Circuit::gnd, 33e3);    // R22

        outProbe = c.addProbe (sum);
        chipProbe = c.addProbe (r22);
        plate1 = p1; plate2 = p2; cathode1 = k1; source3 = s3; drain3 = d3;
        c.prepare (fs);

        feedbackCoeff = 1.0 - std::exp (-1.0 / (47e3 * 220e-12 * fs)); // R29, C25
        inputCoeff = 1.0 - std::exp (-1.0 / (2.2e3 * 10e-9 * fs));     // R30, C31
        bbd.prepare (fs);
        chip.prepare (fs);
        resetDelays();
    }

    void reset()
    {
        c.setSource (input, 0.0);
        c.setSource (echo, 0.0);
        c.reset();
        bbd.reset();
        chip.reset();
        resetDelays();
    }

    void setControls (const KnobValues& k)
    {
        constexpr double tiny = 1.0;
        const auto m = std::clamp ((double) k[mix], 0.0, 1.0), r = std::clamp ((double) k[repeat], 0.0, 1.0);
        c.setResistance (mixDry, tiny + 500e3 * (1.0 - m));
        c.setResistance (mixWet, tiny + 500e3 * m);
        c.setResistance (repeatTop, tiny + 100e3 * (1.0 - r));
        c.setResistance (repeatBottom, tiny + 100e3 * r);
        c.setResistance (record, 10e3 + 100e3 * std::clamp ((double) k[recordLevel], 0.0, 1.0));
        level = k[volume]; // 500k linear

        const auto now = echoOf (k[echoType]);
        if ((now == Echo::analog) != (type == Echo::analog)) // a different board: start it empty
        {
            now == Echo::analog ? bbd.reset() : chip.reset();
            resetDelays();
        }
        type = now;
        seconds = delayFor (k[delay], type);
        if (type != Echo::analog)
            chip.setDelay (seconds, type == Echo::digitalLong);
    }

    double process (double vin) noexcept
    {
        c.setSource (input, vin);
        c.setSource (echo, delayed);
        c.process();

        amp += feedbackCoeff * (-c.probe (chipProbe) * 47.0 / 33.0 - amp);
        const auto a = chipSwing * std::tanh (amp / chipSwing);
        if (type == Echo::analog)
            delayed = chipGain * bbd.process (a, seconds);
        else
        {
            chipIn += inputCoeff * (a - chipIn);
            delayed = chipGain * chip.process (chipIn);
        }
        return level * c.probe (outProbe);
    }

    /** For tests: resting voltages and the solver. */
    double plate1Volts() const noexcept { return c.v (plate1); }
    double plate2Volts() const noexcept { return c.v (plate2); }
    double cathodeVolts() const noexcept { return c.v (cathode1); }
    double jfetSourceVolts() const noexcept { return c.v (source3); }
    double jfetDrainVolts() const noexcept { return c.v (drain3); }
    const Circuit& circuit() const noexcept { return c; }

private:
    void resetDelays() noexcept { amp = chipIn = delayed = 0.0; }

    Circuit c;
    BucketBrigade bbd;
    DeltaDelay chip;
    Echo type = Echo::analog;
    int input = 0, echo = 0, mixDry = 0, mixWet = 0, repeatTop = 0, repeatBottom = 0, record = 0, outProbe = 0, chipProbe = 0,
        plate1 = 0, plate2 = 0, cathode1 = 0, source3 = 0, drain3 = 0;
    double fs = 192000.0, level = 0.0, seconds = 0.2, feedbackCoeff = 0.1, inputCoeff = 0.1, amp = 0.0, chipIn = 0.0, delayed = 0.0;
};
} // namespace echodrive

class SIBEchodrive final : public CircuitPedal<echodrive::Model>
{
public:
    SIBEchodrive() : CircuitPedal (makeInfo()) { setOversamplingStages (1); } // one gentle tube: 2x is plenty

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        KnobSpec type { "Echo Type", 0.0f, [] (float v)
        {
            const auto e = echodrive::echoOf (v);
            return juce::String (e == echodrive::Echo::analog ? "Analog (blue)" : e == echodrive::Echo::digitalShort ? "Short (red)" : "Long (red)");
        } };
        type.isSwitch = type.isThreeWay = true;
        type.positionNames = { "ANALOG", "SHORT", "LONG" };
        // the default is Noel's: Mix at zero, so only the tube is heard. The other knobs wait at useful places.
        return withHelp ({ "sibechodrive", "Echodrive", "SIB!",
                           juce::Colour (0xff20406e), juce::Colour (0xfff4f4f4),
                           { { "Mix", 0.0f, dial }, { "Volume", 0.3f, dial }, { "Delay", 0.6f, dial },
                             { "Record Level", 0.5f, dial }, { "Repeat", 0.4f, dial }, type } },
                         { "Tube-driven dry signal to echo only. At zero it is a pure tube preamp, the way Noel Gallagher uses it",
                           "Output level of the tube. It has a lot in hand, to push the next pedal or amp",
                           "Echo time: the panel shows it in milliseconds",
                           "How hard the echo is driven (the ECHODRIVE knob on the red version). Up also means more repeats",
                           "Number of repeats. With Record Level up too, they run away",
                           "Analog: the original blue version (41-410 ms). Short and Long: the red version's digital echo (20-400 ms, 200 ms-1.3 s)" });
    }
};
} // namespace pe
