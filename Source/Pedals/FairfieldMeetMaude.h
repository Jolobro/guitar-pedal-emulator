#pragma once

// Fairfield Circuitry Meet Maude (analogue delay). From the manual's text and block diagram (no
// schematic has been published):
//
//   in -+------------------------------------------------------------- MIX - VOLUME - out
//       +-(+)- JFET feedback compressor - TONE - BBD delay - level-controlled low-pass -+-^
//          +------------------------------ FEED ------------------------------------<---+
//
//   - The dry signal skips the compressor; the repeats go through it every time round.
//   - C: 0 light, 1 heavy compression. M: random delay-time modulation, 0 off, 1 light, 2 heavy.
//   - TONE accentuates highs (clockwise) or lows; centred it dips the lower mids slightly. The
//     further from centre, the sooner FEED runs away, since the loop gets louder.
//   - The output filter opens on loud signals and closes as they fade, so repeats get darker.
//   - TIME 50 to 500 ms.
// Guesses: compressor thresholds and make-up, tone corner frequencies, 8192 BBD stages (so long
// times are darker), the filter's 500 Hz to 5 kHz travel, modulation rate and depth, FEED's
// range (it can pass unity, where the compressor holds the runaway in check).

#include "FairfieldParts.h"

namespace pe
{
namespace meetmaude
{
class Model
{
public:
    static constexpr int controlInterval = 16;
    static constexpr bool alwaysUpdate = false;
    enum Knob { volume, feed, modulation, time, tone, mix, compression };

    static double timeMs (double v) noexcept { return ff::expRange (v, 50.0, 500.0); }

    void prepare (double newFs)
    {
        fs = newFs;
        comp.prepare (fs);
        random.prepare (fs);
        random.setMeanInterval (0.35);
        random.setSlope (0.09);
        bbd.prepare (fs, 0.56);
        vcf.prepare (fs);
        env.set (0.003, 0.09, fs);
        lows.setHz (350.0, fs);
        highs.setHz (700.0, fs);
        dc.setHz (30.0, fs);
        glide = ff::onePole (0.07, fs); // the clock's control voltage slews as TIME turns
        reset();
    }
    void reset()
    {
        comp.reset();
        random.reset();
        bbd.reset();
        vcf.reset();
        env.reset();
        lows.reset();
        highs.reset();
        dc.reset();
        delaySamples = targetSamples;
        hz = 500.0;
        last = 0.0;
    }
    void setControls (const KnobValues& k)
    {
        const auto seconds = 0.001 * timeMs (k[time]);
        targetSamples = seconds * fs;
        bbd.setBandwidth (4200.0, 8192.0 / (2.0 * seconds));
        const auto t = 2.0 * (double) k[tone] - 1.0; // -1 .. 1
        lowGain = t <= 0.0 ? 1.0 - 0.45 * t : 1.0 - 0.85 * t;
        highGain = t >= 0.0 ? 1.0 + 0.45 * t : 1.0 + 0.85 * t;
        const bool heavy = k[compression] >= 0.5f;
        comp.setRatio (heavy ? 10.0 : 3.0);
        comp.setThreshold (heavy ? 0.06 : 0.12);
        makeup = heavy ? 1.8 : 1.2;
        const auto m = juce::roundToInt (k[modulation] * 2.0f);
        swing = m == 0 ? 0.0 : (m == 1 ? 0.004 : 0.016);
        feedback = 1.5 * (double) k[feed];
        wet = k[mix];
        level = 5.0 * std::pow ((double) k[volume], 2.32); // x1 at noon
    }
    double process (double x) noexcept
    {
        const auto c = makeup * comp.process (x + feedback * last);
        const auto l = lows.lowpass (c), h = highs.highpass (c);
        const auto toned = lowGain * l + highGain * h;

        delaySamples += glide * (targetSamples - delaySamples);
        const auto d = delaySamples * (1.0 + swing * random.next());
        const auto delayed = dc.highpass (bbd.process (toned, d, 0.6));

        const auto e = env.process (delayed);
        const auto target = 500.0 + 4500.0 * e / (e + 0.035);
        hz += 0.02 * (target - hz);
        last = vcf.process (delayed, hz, 0.7);
        return level * ((1.0 - wet) * x + wet * last);
    }

private:
    double fs = 48000.0, delaySamples = 9600.0, targetSamples = 9600.0, glide = 0.001, swing = 0.0;
    double lowGain = 1.0, highGain = 1.0, makeup = 1.0, feedback = 0.0, wet = 0.5, level = 1.0, hz = 500.0, last = 0.0;
    ff::JfetCompressor comp;
    ff::RandomSteps random;
    ehx::BbdLine bbd;
    ff::MovingLowPass vcf;
    ff::Envelope env;
    ff::OnePole lows, highs, dc;
};
} // namespace meetmaude

class FairfieldMeetMaude final : public CircuitPedal<meetmaude::Model>
{
public:
    FairfieldMeetMaude() : CircuitPedal (makeInfo()) { setOversamplingStages (0); }

    static PedalInfo makeInfo()
    {
        auto time = ff::knob ("Time", 0.8f);
        time.format = [] (float v) { return juce::String (juce::roundToInt (meetmaude::Model::timeMs (v))) + " ms"; };
        return ff::makeInfo ("fairfieldmeetmaude", "Meet Maude",
                             { ff::knob ("Volume", 0.55f), ff::knob ("Feed", 0.4f),
                               ff::threeWay ("Modulation", 0.5f, { "0 (off)", "1 (light)", "2 (heavy)" }),
                               std::move (time), ff::knob ("Tone", 0.5f), ff::knob ("Mix", 0.4f),
                               ff::twoWay ("Compression", 0.0f, "0 (light)", "1 (heavy)") });
    }
};
} // namespace pe
