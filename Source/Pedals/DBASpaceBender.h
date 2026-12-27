#pragma once

// Death By Audio Space Bender: a chorus modulator, "an array of dynamically modulated delay lines".
//
// No schematic. It's digital (its sellers say so); a reviewer who opened one took the chip for a Spin FV-1, and the panel
// agrees: such a chip has eight programs picked by three switches, and that's what DELAY TIME, MODULATOR and INTENSITY
// make. So this is a program of my own that does what Death By Audio's manual and the reviews describe, on a chip like that
// (see DBAChip.h).
//
// What's documented:
//   - DELAY TIME x1 very short delays (chorus, flanger, "tightly clustered" and glassy), x10 longer ones. It also turns the
//     envelope's effect round.
//   - MODULATOR LFO: a sine moves the delay time. ENV: the level of what you play does. (The manual's text for ENV is a
//     copy of the one for LFO; the reviews describe it.)
//   - INTENSITY LO / HI: HI "can give oscillation, feedback and noise".
//   - SPEED: the LFO's speed or the envelope's sensitivity, "additionally this adjusts overall delay time". It works
//     backwards: fully LEFT is the fastest and the most sensitive (Russo Music's review). Taken together: it's a delay time
//     knob, and the longer the delay, the slower everything.
//   - DEPTH, 1 to 12: how far the delay time moves, and the feedback.
//   - Inside, a GAIN trimmer from unity to about +40 dB, after everything else (a small knob here).
//
// Judgment calls (nothing gives numbers): delays of 0.6 to 6 ms and 6 to 60 ms, LFO from 8 down to 0.08 Hz; four delays
// a quarter turn apart, at uneven distances, evenly mixed on LO and led by one of them on HI; feedback up to 0.55 on LO
// and past the point of oscillation from about 11 on HI; the clean signal always mixed in; on x1 playing harder makes the
// delays longer, on x10 shorter; the op-amp after it clips at 2.3 V.

#include "DBAChip.h"
#include "SharedSides.h"

namespace pe
{
namespace spacebender
{
using namespace dbachip;

enum Knob { delayTime, modulator, intensity, speed, depth, gain, numKnobs };

inline double delayMs (double turned, bool longer) noexcept { return (longer ? 6.0 : 0.6) * std::pow (10.0, turned); }
inline double lfoHz (double turned) noexcept { return 8.0 * std::pow (100.0, -turned); }
inline double sensitivity (double turned) noexcept { return 14.0 * std::pow (20.0, -turned); }
inline double feedbackFor (double turned, bool high) noexcept { return (high ? 1.16 : 0.55) * turned; }
inline double gainDb (double turned) noexcept { return 40.0 * turned; }

constexpr int voices = 4;
constexpr std::array<double, voices> apart { 1.0, 0.71, 1.27, 0.53 };           // the delays, against each other
constexpr std::array<double, voices> evenly { 0.38, 0.38, 0.38, 0.38 }, led { 0.72, 0.36, 0.2, 0.36 };
constexpr double loudest = 0.65; // V, where the loop runs out of numbers
constexpr double railVolts = 2.3;

struct Settings
{
    double speed = 0.5, depth = 0.5;
    bool longer = false, envelope = false, high = false;
    bool sameProgram (const Settings& o) const noexcept { return longer == o.longer && envelope == o.envelope && high == o.high; }
};

/** The program, for one side. */
class Program
{
public:
    void prepare() { line.prepare (samples (320.0)); reset(); }

    void reset() noexcept
    {
        line.reset();
        rumble = {};
        top = {};
        level = follow = feedback = phase = 0.0;
        fresh = true;
        countdown = 0;
        fade = 1.0;
    }

    double tick (double x, const Settings& wanted) noexcept
    {
        if (fresh)
        {
            playing = wanted;
            knobSpeed.now = wanted.speed;
            knobDepth.now = wanted.depth;
            fresh = false;
        }
        // Another program: the delays go quiet, it's swapped, and they come back.
        const bool leaving = ! playing.sameProgram (wanted);
        fade = std::clamp (fade + (leaving ? -1.0 : 1.0) / samples (8.0), 0.0, 1.0);
        if (leaving && fade <= 0.0)
        {
            playing.longer = wanted.longer;
            playing.envelope = wanted.envelope;
            playing.high = wanted.high;
            countdown = 0;
        }

        static const double knobRate = rateFor (0.04);
        const auto turned = knobSpeed.to (wanted.speed, knobRate), deep = knobDepth.to (wanted.depth, knobRate);
        if (--countdown <= 0)
        {
            countdown = 16;
            base = samples (delayMs (turned, playing.longer));
            step = lfoHz (turned) / chipRate;
            sense = sensitivity (turned);
        }
        phase += step;
        phase -= std::floor (phase);

        static const double attack = rateFor (0.008), release = rateFor (0.2), smoothing = rateFor (0.025);
        const auto size = std::abs (x);
        level += (size > level ? attack : release) * (size - level);
        const auto pushed = sense * level;
        follow += smoothing * (pushed / std::sqrt (1.0 + pushed * pushed) - follow);

        const auto& mix = playing.high ? led : evenly;
        double wet = 0.0, first = 0.0;
        const auto moved = playing.longer ? 1.0 - 0.88 * deep * follow : 1.0 + 3.5 * deep * follow;
        const auto turn = twoPi * phase, sine = std::sin (turn), cosine = std::cos (turn);
        const std::array<double, voices> swing { sine, cosine, -sine, -cosine };
        for (size_t v = 0; v < voices; ++v)
        {
            const auto length = base * apart[v] * (playing.envelope ? moved : 1.0 + 0.9 * deep * swing[v]);
            const auto heard = line.read (length);
            wet += mix[v] * heard;
            if (v == 0)
                first = heard;
        }
        static const double low = rate (90.0), high = rate (7500.0);
        // on LO all four go round again, which keeps it soft; on HI the first one does, which makes it ring
        const auto round = playing.high ? first : 0.66 * wet;
        const auto back = top.process (rumble.process (round, low), high) * feedbackFor (deep, playing.high);
        line.write (soften (x + back, loudest) + 1e-9);
        return fade * wet * (playing.high ? 1.0 : 0.95);
    }

private:
    Line line;
    Highpass rumble;
    Lowpass top;
    Glide knobSpeed, knobDepth;
    Settings playing;
    double level = 0.0, follow = 0.0, feedback = 0.0, phase = 0.0, base = 20.0, step = 0.0, sense = 1.0, fade = 1.0;
    int countdown = 0;
    bool fresh = true;
};
} // namespace spacebender

class DBASpaceBender final : public Pedal
{
public:
    static PedalInfo makeInfo()
    {
        using namespace spacebender;
        PedalInfo info { "dbaspacebender", "Space Bender", "Death By Audio", juce::Colour (0xff17181c), juce::Colour (0xffb9bfba),
                         {
                             { "Delay Time", 1.0f, [] (float v) { return juce::String (v >= 0.5f ? "x10" : "x1"); } },
                             { "Modulator", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "Envelope" : "LFO"); } },
                             { "Intensity", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "High" : "Low"); } },
                             { "Speed", 0.45f, [] (float v) { const auto hz = lfoHz (v); return juce::String (hz, hz < 1.0 ? 2 : 1) + " Hz"; } },
                             { "Depth", 0.35f, [] (float v) { return juce::String (1.0f + 11.0f * v, 1); } },
                             { "Gain", 0.0f, [] (float v) { return "+" + juce::String (gainDb (v), 1) + " dB"; } },
                         } };
        for (const auto& [index, names] : { std::pair { delayTime, std::array<juce::String, 3> { "x1", "", "x10" } },
                                            std::pair { modulator, std::array<juce::String, 3> { "LFO", "", "ENV" } },
                                            std::pair { intensity, std::array<juce::String, 3> { "LO", "", "HI" } } })
        {
            info.knobs[(size_t) index].isSwitch = true;
            info.knobs[(size_t) index].positionNames = names;
        }
        return withHelp (info, { "x1: very short delays, from flanger to tight chorus. x10: longer ones, from lush chorus to wobbling slapback. It also turns the envelope round: "
                                 "on x1 playing harder makes the delays longer, on x10 shorter.",
                                 "what moves the delay time. LFO: a slow or fast sine wave. ENV: how hard you play.",
                                 "HI is louder, wobblier and rings on, up to howling by itself with DEPTH near 12.",
                                 "backwards, as on the real one: fully left is fastest (LFO) or most sensitive (ENV), with the shortest delays. Turning right makes "
                                 "the delays longer and everything slower.",
                                 "how far the delay time moves, and how much goes round again.",
                                 "the trimmer inside the real pedal: from no boost to +40 dB, after the effect. Way too loud." });
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        for (auto& s : side)
        {
            s.chip.prepare (fs);
            s.program.prepare();
            s.rails.reset();
        }
        sides.prepare (fs);
        boost.now = -1.0;
    }

    void reset() override
    {
        for (auto& s : side)
        {
            s.chip.reset();
            s.program.reset();
            s.rails.reset();
        }
        sides.reset();
        boost.now = -1.0;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace spacebender;
        const Settings settings { k[speed], k[depth], k[delayTime] >= 0.5f, k[modulator] >= 0.5f, k[intensity] >= 0.5f };
        const auto wanted = std::pow (10.0, gainDb (k[gain]) / 20.0), glide = rateFor (0.02, fs);
        if (boost.now < 0.0)
            boost.now = wanted;

        auto sub = block.getSubsetChannelBlock (0, juce::jmin (block.getNumChannels(), (size_t) numCh));
        const auto working = (size_t) sides.begin (sub, [this] { side[1] = side[0]; }); // (same sizes: nothing to allocate)
        for (size_t i = 0; i < sub.getNumSamples(); ++i)
        {
            const auto up = boost.to (wanted, glide);
            for (size_t ch = 0; ch < working; ++ch)
            {
                auto& s = side[ch];
                auto* x = sub.getChannelPointer (ch);
                const double dry = x[i];
                const auto wet = s.chip.process ({ dry }, [&] (const std::array<double, 1>& in) { return std::array<double, 1> { s.program.tick (in[0], settings) }; })[0];
                x[i] = (float) s.rails.process (up * (dry + wet), railVolts);
            }
        }
        sides.share (sub);
        sides.end (sub);
    }

private:
    struct Side
    {
        dbachip::Clocked<1, 1> chip;
        spacebender::Program program;
        dbachip::Rails rails;
    };
    double fs = 48000.0;
    int numCh = 2;
    std::array<Side, 2> side;
    SharedSides sides;
    dbachip::Glide boost;
};
} // namespace pe
