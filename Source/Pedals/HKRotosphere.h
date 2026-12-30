#pragma once

// Hughes & Kettner Tube Rotosphere MK II: an analog rotating-speaker simulator with a 12AX7 in front.
//
// From H&K's manual (2005): DRIVE into the tube, OUTPUT, ROTOR BALANCE between the horn and the bass drum; SLOW/FAST;
// BREAKER, which lets the rotors run down to a standstill, always in the same position; BYPASS; a GUITAR/KEYBOARD mode
// switch for the input's sensitivity and filtering ("somewhat similar to the RED BOX"); two trimmers for the horn's and
// the drum's FAST speeds; a light for each rotor and one for the tube's saturation; stereo in and out, the left side with
// the stronger effect; speeds and run-up times fixed after an original Leslie.
// From Sound on Sound's review of the first one: the two bands hardly overlap, with a wide notch between them; the motion
// is "a scalloped triangle wave" that brings out the horn; the run-up is a tad quicker than a real one's.
// Speeds: a Leslie 122/147's as commonly measured (horn 48 and 400 rpm, drum 40 and 342 rpm; the horn gets there in about a
// second, the drum takes about five).
//
// Judgment calls (no schematic was read): everything else. Each side has its own half of the tube, as the stereo inputs
// suggest; the rotors are one moving tap (pitch), a swell and a moving low pass each; crossover points, depths, filters.

#include "CircuitKit.h"
#include "Oversampler.h"
#include "Pedal.h"

#include <atomic>
#include <cmath>

namespace pe
{
namespace rotosphere
{
constexpr double tau = 6.283185307179586;

/** A second-order filter (state variable, trapezoidal). */
struct Filter
{
    double g = 0.1, k = 1.4142, h = 1.0, s1 = 0.0, s2 = 0.0, low = 0.0, band = 0.0, high = 0.0;
    void set (double hz, double q, double fs) noexcept
    {
        g = std::tan (0.5 * tau * std::min (hz, 0.45 * fs) / fs);
        k = 1.0 / q;
        h = 1.0 / (1.0 + g * (g + k));
    }
    void process (double x) noexcept
    {
        high = (x - (g + k) * s1 - s2) * h;
        band = g * high + s1;
        low = g * band + s2;
        s1 = g * high + band;
        s2 = g * band + low;
    }
    void reset() noexcept { s1 = s2 = low = band = high = 0.0; }
};

/** One rotor: its speed creeps up on the motor's, and it parks facing the front. */
struct Rotor
{
    double turn = 0.0, hz = 0.0; // where it is (0..1, 0 = facing you) and how fast it goes
    bool parked = false;

    /** Called every sample. target 0 = the breaker is on. */
    void run (double target, double secondsUp, double secondsDown, double fs) noexcept
    {
        if (target > 0.0)
            parked = false;
        else if (parked)
            return;
        constexpr double crawl = 0.3; // turns a second: from here it rolls on to the front and stops
        const auto aim = target > 0.0 ? target : 0.0;
        hz += (aim - hz) / ((aim > hz ? secondsUp : secondsDown) * fs);
        if (target <= 0.0)
            hz = std::max (hz, crawl);
        turn += hz / fs;
        if (turn >= 1.0)
        {
            turn -= 1.0;
            if (target <= 0.0 && hz <= crawl * 1.001)
            {
                turn = hz = 0.0;
                parked = true;
            }
        }
    }

    /** How much it faces a microphone `ahead` turns further round: 1 = straight at it, 0 = away. A peak with rounded valleys. */
    double facing (double ahead) const noexcept { return 1.0 - std::abs (std::sin (0.5 * tau * (turn + ahead))); }
};
} // namespace rotosphere

class HKRotosphere final : public Pedal
{
public:
    enum Knob { drive, output, balance, slow, breaker, keyboard, drumFast, hornFast };
    enum Light { drumLight, hornLight, tubeLight };

    static PedalInfo makeInfo()
    {
        auto dial = [] (float v) { return juce::String (v * 10.0f, 1); };
        auto rpm = [] (double at) { return juce::String (juce::roundToInt (60.0 * at)) + " rpm"; };
        KnobSpec speed { "Speed", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "Slow" : "Fast"); } };
        speed.isSwitch = speed.isFootswitch = true;
        KnobSpec stop { "Breaker", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Stopped" : "Running"); } };
        stop.isSwitch = stop.isFootswitch = true;
        KnobSpec mode { "Mode", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Keyboard" : "Guitar"); } };
        mode.isSwitch = true;
        mode.positionNames = { "GUITAR", "", "KEYS" };
        return withHelp ({ "hkrotosphere", "Rotosphere", "Hughes & Kettner",
                           juce::Colour (0xff222327), juce::Colour (0xffe8e8ea),
                           { { "Drive", 0.4f, dial }, { "Output", 0.6f, dial },
                             { "Rotor Balance", 0.5f, [] (float v) { const auto n = juce::roundToInt ((v - 0.5f) * 200.0f);
                                                                     return n == 0 ? juce::String ("Even") : n < 0 ? "Bass " + juce::String (-n) + "%" : "Horn " + juce::String (n) + "%"; } },
                             speed, stop, mode,
                             { "Drum Fast", 0.5f, [rpm] (float v) { return rpm (drumFastHz (v)); } },
                             { "Horn Fast", 0.5f, [rpm] (float v) { return rpm (hornFastHz (v)); } } } },
                         { "How hard the tube is driven: clean at first, then an organ amp's growl", "Output level",
                           "Loudness of the bass drum against the horn", "Slow or fast. The light is on when it's slow; the drum takes longer to change than the horn",
                           "Cuts the motors: the rotors run down and stop facing you. Again, and they start up",
                           "What's plugged in. Guitar: more gain and a guitar speaker's tone. Keys: less gain, full range",
                           "How fast the bass drum turns at Fast", "How fast the horn turns at Fast" });
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        const auto stages = juce::jmax (0, 2 - juce::jmax (0, juce::roundToInt (std::log2 (sampleRate / 48000.0))));
        oversampling = std::make_unique<Oversampler> ((size_t) numCh, (size_t) stages);
        oversampling->initProcessing ((size_t) maxBlockSize);
        osSteps = 1 << stages;
        gains.setSize (1, maxBlockSize);
        smoothing = 1.0 - std::exp (-1.0 / (0.03 * fs));
        closely = 1.0 - std::exp (-1.0 / (0.003 * fs));

        ck::TriodeStage::Config tube;
        tube.supply = 280.0;
        tube.Ra = 100e3;
        tube.Rk = 1.5e3;
        tube.Rstopper = 68e3;
        tube.Rleak = 1e6;
        tube.Ccouple = 22e-9;
        for (auto& s : sides)
        {
            s.tube.configure (tube);
            s.tube.prepare (fs * osSteps);
            s.line.assign ((size_t) juce::nextPowerOfTwo ((int) (0.01 * fs) + 8), 0.0);
            s.hornLine = s.line;
        }
        reset();
    }

    void reset() override
    {
        if (oversampling != nullptr)
            oversampling->reset();
        for (auto& s : sides)
        {
            s.tube.reset();
            for (auto* f : { &s.guitarLow, &s.guitarHigh, &s.lowBand, &s.highBand, &s.hornTop, &s.hornBody })
                f->reset();
            std::fill (s.line.begin(), s.line.end(), 0.0);
            std::fill (s.hornLine.begin(), s.hornLine.end(), 0.0);
            s.drumTone = s.hornTone = 0.0;
        }
        drumRotor = hornRotor = {};
        write = 0;
        saturation = 0.0;
        first = true;
    }

    int latencySamples() const override { return latencyOf (oversampling); }
    void setInLoop (bool inLoop) override { if (oversampling != nullptr) oversampling->setQuick (inLoop); }
    void setMoving (std::uint64_t knobs) override { moving = knobs; }
    float light (int index) const override { return juce::isPositiveAndBelow (index, 3) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (oversampling == nullptr)
            return;
        const bool keys = knobs[keyboard] >= 0.5f, isSlow = knobs[slow] >= 0.5f, stopped = knobs[breaker] >= 0.5f;
        if (first)
        {
            current = knobs;
            // it's running when it's switched on
            hornRotor.hz = stopped ? 0.0 : isSlow ? hornSlowHz : hornFastHz (knobs[hornFast]);
            drumRotor.hz = stopped ? 0.0 : isSlow ? drumSlowHz : drumFastHz (knobs[drumFast]);
            hornRotor.parked = drumRotor.parked = stopped;
            mode = keys ? 1.0 : 0.0;
            for (auto& s : sides)
            {
                s.guitarLow.set (95.0, 0.8, fs);
                s.guitarHigh.set (4800.0, 0.9, fs);
                s.lowBand.set (560.0, 0.6, fs);   // the two bands leave a dip round 800 Hz
                s.highBand.set (1050.0, 0.7, fs);
                s.hornTop.set (7000.0, 0.7, fs);
                s.hornBody.set (2400.0, 0.8, fs);
            }
            first = false;
        }

        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels());
        const auto n = block.getNumSamples();
        auto sub = block.getSubsetChannelBlock (0, channels);

        // the input: mode filters and DRIVE
        for (size_t i = 0; i < n; ++i)
        {
            for (int k : { (int) drive, (int) output, (int) balance, (int) drumFast, (int) hornFast })
                current[(size_t) k] += (float) (((moving >> k) & 1u) != 0 ? closely : smoothing) * (knobs[(size_t) k] - current[(size_t) k]);
            mode += smoothing * ((keys ? 1.0 : 0.0) - mode);
            const auto gain = std::pow (10.0, (-2.0 + 46.0 * current[drive]) / 20.0) * (1.0 - 0.68 * mode);
            gains.setSample (0, (int) i, (float) gain);
            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& s = sides[ch];
                const double x = sub.getChannelPointer (ch)[i];
                s.guitarLow.process (x);
                const auto thin = s.guitarLow.high + 1.25 * s.guitarLow.k * s.guitarLow.band + 0.55 * s.guitarLow.low;
                s.guitarHigh.process (thin);
                sub.getChannelPointer (ch)[i] = (float) (gain * (s.guitarHigh.low + mode * (x - s.guitarHigh.low)));
            }
        }

        // the tube
        auto up = oversampling->processSamplesUp (sub);
        double peak = 0.0;
        for (size_t ch = 0; ch < channels; ++ch)
        {
            auto* x = up.getChannelPointer (ch);
            for (size_t i = 0; i < up.getNumSamples(); ++i)
            {
                peak = std::max (peak, (double) std::abs (x[i]));
                x[i] = (float) (-tubeGain * sides[ch].tube.process ((double) x[i]));
            }
        }
        oversampling->processSamplesDown (sub);
        saturation = std::max (peak, saturation * std::exp (-(double) n / (0.12 * fs)));
        lights[tubeLight].store ((float) juce::jlimit (0.0, 1.0, (saturation - 1.0) / 0.6), std::memory_order_relaxed);

        // the rotors
        for (size_t i = 0; i < n; ++i)
        {
            hornRotor.run (stopped ? 0.0 : isSlow ? hornSlowHz : hornFastHz (current[hornFast]), 0.32, 0.40, fs);
            drumRotor.run (stopped ? 0.0 : isSlow ? drumSlowHz : drumFastHz (current[drumFast]), 1.5, 1.4, fs);
            // turning it down also undoes DRIVE's loudness, most of it
            const auto g = (double) gains.getSample (0, (int) i) / (1.0 - 0.68 * mode);
            const auto level = 2.8 * std::pow ((double) current[output], 2.0) / std::pow (1.0 + g * g * 0.35, 0.36);
            const auto drumLevel = std::min (1.0, 2.0 * (1.0 - current[balance])), hornLevel = std::min (1.0, 2.0 * current[balance]);

            for (size_t ch = 0; ch < channels; ++ch)
            {
                auto& s = sides[ch];
                auto* data = sub.getChannelPointer (ch);
                const auto x = (double) data[i];
                s.lowBand.process (x);
                s.highBand.process (x);
                s.line[write] = s.lowBand.low;
                s.hornLine[write] = s.highBand.high;

                // a microphone either side of the front, a third of a turn apart; the left one hears more of the motion
                const bool left = ch == 0;
                const auto depth = left ? 1.0 : 0.78, ahead = left ? 0.165 : -0.165;
                const auto toHorn = hornRotor.facing (ahead), toDrum = drumRotor.facing (-ahead); // (it turns the other way)

                const auto h = tap (s.hornLine, (0.0006 + 0.00055 * depth * (1.0 - toHorn)) * fs);
                s.hornTone += (1.0 - std::exp (-tau * (2200.0 + 6500.0 * toHorn) / fs)) * (h - s.hornTone);
                const auto swell = 1.0 - 0.72 * depth * (1.0 - toHorn);
                s.hornBody.process (swell * (h + depth * 0.8 * (s.hornTone - h)));
                s.hornTop.process (swell * (h + depth * 0.8 * (s.hornTone - h)) + 0.45 * s.hornBody.k * s.hornBody.band);

                const auto d = tap (s.line, (0.0008 + 0.00035 * depth * (1.0 - toDrum)) * fs);
                const auto throb = 1.0 - 0.48 * depth * (1.0 - toDrum);

                data[i] = (float) (level * (left ? 1.15 : 1.0) * (1.15 * drumLevel * throb * d + 1.35 * hornLevel * s.hornTop.low));
            }
            write = (write + 1) & (sides[0].line.size() - 1);
        }
        const auto flash = [] (const rotosphere::Rotor& r) { return (float) (r.parked || r.turn < 0.25 || r.turn > 0.75 ? 1.0 : 0.0); };
        lights[drumLight].store (flash (drumRotor), std::memory_order_relaxed);
        lights[hornLight].store (flash (hornRotor), std::memory_order_relaxed);
    }

    /** For tests: the rotors now. */
    double hornSpeed() const noexcept { return hornRotor.hz; }
    double drumSpeed() const noexcept { return drumRotor.hz; }
    bool isParked() const noexcept { return hornRotor.parked && drumRotor.parked && hornRotor.turn == 0.0 && drumRotor.turn == 0.0; }

    static constexpr double hornSlowHz = 48.0 / 60.0, drumSlowHz = 40.0 / 60.0;
    static double hornFastHz (double v) noexcept { return 400.0 / 60.0 * std::exp2 (1.2 * (v - 0.5)); }
    static double drumFastHz (double v) noexcept { return 342.0 / 60.0 * std::exp2 (1.2 * (v - 0.5)); }

private:
    static constexpr double tau = rotosphere::tau, tubeGain = 1.0 / 55.0; // about unity through the tube

    struct Side
    {
        ck::TriodeStage tube;
        rotosphere::Filter guitarLow, guitarHigh, lowBand, highBand, hornTop, hornBody;
        std::vector<double> line, hornLine;
        double drumTone = 0.0, hornTone = 0.0;
    };

    /** What was written `samples` ago (a third-order curve through the four around it). */
    double tap (const std::vector<double>& line, double samples) const noexcept
    {
        const auto mask = line.size() - 1;
        const auto whole = (size_t) samples;
        const auto f = samples - (double) whole;
        const auto at = [&] (size_t back) { return line[(write - back) & mask]; };
        const auto a = at (whole - 1), b = at (whole), c = at (whole + 1), d = at (whole + 2);
        return b + 0.5 * f * (c - a + f * (2.0 * a - 5.0 * b + 4.0 * c - d + f * (3.0 * (b - c) + d - a)));
    }

    double fs = 48000.0, smoothing = 0.001, closely = 0.01, mode = 0.0, saturation = 0.0;
    int numCh = 2, osSteps = 4;
    bool first = true;
    std::uint64_t moving = 0;
    size_t write = 0;
    std::unique_ptr<Oversampler> oversampling;
    std::array<Side, 2> sides;
    rotosphere::Rotor hornRotor, drumRotor;
    juce::AudioBuffer<float> gains;
    KnobValues current {};
    std::array<std::atomic<float>, 3> lights {};
};
} // namespace pe
