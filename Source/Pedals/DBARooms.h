#pragma once

// Death By Audio Rooms: a stereo reverberator with six programs.
//
// No schematic, and none of its reviewers opened it. Three knobs that each program reads its own way, and six programs: that
// is how a Spin FV-1 chip is used (see DBAChip.h), and the 80 mA it draws fit. The programs here are my own, made from Death
// By Audio's manual and their descriptions of the six modes, with the reviews for what they sound like.
//
// What's documented:
//   FREQ and DEPTH, by mode (TIME is always the reverb time):
//     1 ROOM   tone of the decay, pre-delay. "Simulates many different rooms."
//     2 DIGIT  delay time, delay feedback. "A filter matrix verb capable of otherworldly resonances and fractured repeats."
//     3 PEAK   filter frequency, filter resonance. "A super intense bandpass filter combined with an ambient reverb."
//     4 GATE   tone of the decay, gate time. "Short reverb times create a classic gate effect, long reverb times create a
//              controllable freeze effect."
//     5 WAVE   modulation speed, modulation depth. "A pitch vibrato effect. Lowering TIME will blend out the reverb signal."
//     6 GONG   modulator frequency, and from aliasing and few bits on the left to ring modulation on the right.
//   DRY and FX: from nothing to 20 times. Unity at about 10 o'clock (owners).
//   ALT: a second FREQ, DEPTH and TIME (the small F, D and T) at the tap of a foot; "pitch swoops and slides" on the way
//     from one set to the other (Premier Guitar).
//   "The effected signal always cascades for an expanded stereo image."
//   Left out: the expression pedal (automate a knob instead) and the choice of jacks (both sides are always in and out).
//
// The reverb: eight delay lines in two rings of four. What goes in reaches the left four first; they feed the right four,
// and those the left ones again. Every line loses exactly what the reverb time asks of its length, for lows, middle and
// highs separately.
//
// Judgment calls: every range (they're next to their functions below); GATE opens as a note rises, stays open for DEPTH and
// then lets TIME decide: from cut off to held for ever, while the old sound gives way whenever a new one comes in; WAVE's
// vibrato runs a quarter turn apart on both sides; PEAK's filter, and GONG's, come after the reverb, so they answer at once;
// GONG also sends some of what it has mangled round again; both volume stages clip at 4 V.

#include "DBAChip.h"

namespace pe
{
namespace rooms
{
using namespace dbachip;

enum Knob { mode, freq, depth, time, dry, fx, alt, altFreq, altDepth, altTime, numKnobs };
enum Mode { room, digit, peak, gate, wave, gong, numModes };

inline const std::array<juce::String, numModes>& modeNames()
{
    static const std::array<juce::String, numModes> names { "Room", "Digit", "Peak", "Gate", "Wave", "Gong" };
    return names;
}
/** What FREQ and DEPTH do in each mode. */
inline const std::array<std::array<const char*, 2>, numModes>& knobMeanings()
{
    static constexpr std::array<std::array<const char*, 2>, numModes> m { { { "decay tone", "pre-delay" }, { "delay time", "feedback" },
                                                                            { "filter", "resonance" }, { "decay tone", "gate time" },
                                                                            { "speed", "vibrato" }, { "modulator", "bits / ring" } } };
    return m;
}

inline double between (double turned, double from, double to) noexcept { return from * std::pow (to / from, turned); }

/** The volume knobs: 20 times at the end, unity at 0.3. */
inline double volume (double turned) noexcept { return 20.0 * (std::pow (45.0, turned) - 1.0) / 44.0; }

inline double roomSeconds (double t) noexcept { return between (t, 0.2, 30.0); }
inline double preDelayMs (double d) noexcept { return 250.0 * d * d; }
inline double digitMs (double f) noexcept { return between (f, 9.0, 480.0); }
inline double digitFeedback (double d) noexcept { return 0.985 * d; }
inline double peakHz (double f) noexcept { return between (f, 70.0, 5000.0); }
inline double peakQ (double d) noexcept { return between (d, 0.6, 16.0); }
inline double gateSeconds (double d) noexcept { return between (d, 0.03, 1.6); }
/** What a closed gate leaves of the reverb: from cut off to for ever. */
inline double heldSeconds (double t) noexcept { return t >= 0.97 ? 1e9 : between (t / 0.97, 0.03, 90.0); }
inline double waveHz (double f) noexcept { return between (f, 0.1, 12.0); }
/** Milliseconds either way: less for fast ones, so that the pitch swings by up to about 1.7 semitones. */
inline double waveMs (double d, double hz) noexcept { return 21.0 * d * d / (1.0 + hz / 0.8); }
inline double ringHz (double f) noexcept { return between (f, 35.0, 3200.0); }
inline double crushHz (double f) noexcept { return between (f, 600.0, 16000.0); }

constexpr double railVolts = 4.0;

/** Eight delay lines in two rings of four. */
class Tank
{
public:
    static constexpr double longest = 1.35;

    struct Shape
    {
        double size = 1.0, seconds = 2.0;
        double lows = 1.0, highs = 0.5; // how long these last against the middle
        double diffusion = 0.62, early = 0.3, wobble = 1.0;
    };

    void prepare()
    {
        for (size_t i = 0; i < 4; ++i)
        {
            smear[i].prepare (smearLengths[i]);
            if (i < 2) spread[i].prepare (spreadLengths[i]);
        }
        cascade.prepare (samples (20.0));
        for (size_t i = 0; i < 8; ++i)
        {
            lines[i].prepare (longest * lengths[i] + 32.0);
            inside[i].prepare (insideLengths[i]);
            now[i] = lengths[i];
        }
        set ({});
        reset();
    }

    void reset() noexcept
    {
        for (auto& a : smear) a.reset();
        for (auto& a : spread) a.reset();
        for (auto& a : inside) a.reset();
        for (auto& l : lines) l.reset();
        cascade.reset();
        low = {};
        high = {};
        sway = {};
        swayStep = {};
        count = 0;
        settle = true;
    }

    /** At the control rate. */
    void set (const Shape& s) noexcept
    {
        diffusion = s.diffusion;
        early = s.early;
        wobble = s.wobble;
        const auto size = std::clamp (s.size, 0.1, longest);
        for (size_t i = 0; i < 8; ++i)
        {
            target[i] = std::round (size * lengths[i]);
            const auto loss = -3.0 * (target[i] + insideLengths[i]) / chipRate / s.seconds; // powers of ten
            const auto keep = std::pow (10.0, loss);
            middle[i] = keep;
            lowMore[i] = std::pow (10.0, loss / s.lows) - keep;
            highMore[i] = std::pow (10.0, loss / s.highs) - keep;
        }
    }

    /** between (std::array<double, 4>&) may change what goes back from the right ring to the left one. */
    template <typename Between>
    std::array<double, 2> tick (double in, Between&& between) noexcept
    {
        const bool smooth = diffusion > 0.0;
        if (smooth)
            for (auto& a : smear)
                in = a.process (in, diffusion);
        cascade.write (in);
        auto later = cascade.read (311); // the right side always answers a little after the left
        if (smooth)
            for (auto& a : spread)
                later = a.process (later, diffusion);

        if (settle)
        {
            now = target;
            settle = false;
        }
        turn += 0.31 / chipRate;
        turn -= std::floor (turn);
        if (--count <= 0)
        {
            count = 32;
            for (size_t i = 0; i < 8; ++i)
                swayStep[i] = (9.0 * wobble * std::sin (twoPi * (turn * (double) (i % 3 + 1) + 0.137 * (double) i)) - sway[i]) / 32.0;
        }

        static const double glide = rateFor (0.16), lowRate = rate (300.0), highRate = rate (2600.0);
        std::array<std::array<double, 4>, 2> ring;
        for (size_t i = 0; i < 8; ++i)
        {
            const auto way = target[i] - now[i];
            now[i] = std::abs (way) < 0.02 ? target[i] : now[i] + glide * way;
            sway[i] += swayStep[i];
            const auto x = lines[i].read (now[i] + sway[i]);
            const auto l = low[i].process (x, lowRate), h = x - high[i].process (x, highRate);
            ring[i / 4][i % 4] = middle[i] * x + lowMore[i] * l + highMore[i] * h;
        }

        auto toRight = mixed (ring[0]), toLeft = mixed (ring[1]);
        between (toLeft);
        for (size_t i = 0; i < 4; ++i)
        {
            lines[i].write (soften (inside[i].process (toLeft[i] + feed[i] * in, 0.5), 1.6) + 1e-12);
            lines[i + 4].write (soften (inside[i + 4].process (toRight[i] + feed[i] * later, 0.5), 1.6) + 1e-12);
        }
        return { early * in + ring[0][0] - ring[0][1] + ring[0][2] + ring[0][3], early * later + ring[1][0] + ring[1][1] - ring[1][2] + ring[1][3] };
    }

private:
    /** Every line hears every other, and nothing gets lost or added (a Hadamard matrix). */
    static std::array<double, 4> mixed (const std::array<double, 4>& x) noexcept
    {
        const auto a = x[0] + x[1], b = x[0] - x[1], c = x[2] + x[3], d = x[2] - x[3];
        return { 0.5 * (a + c), 0.5 * (b + d), 0.5 * (a - c), 0.5 * (b - d) };
    }

    static constexpr std::array<double, 8> lengths { 1307, 1559, 1867, 2281, 1409, 1693, 2017, 2447 }; // 40 to 75 ms
    static constexpr std::array<int, 8> insideLengths { 173, 251, 313, 389, 199, 277, 337, 421 };
    static constexpr std::array<int, 4> smearLengths { 113, 191, 283, 457 };
    static constexpr std::array<int, 2> spreadLengths { 149, 367 };
    static constexpr std::array<double, 4> feed { 0.5, -0.5, 0.5, 0.5 };

    std::array<Allpass, 4> smear;
    std::array<Allpass, 2> spread;
    std::array<Allpass, 8> inside;
    std::array<Line, 8> lines;
    Line cascade;
    std::array<Lowpass, 8> low, high;
    std::array<double, 8> now {}, target {}, middle {}, lowMore {}, highMore {}, sway {}, swayStep {};
    double diffusion = 0.6, early = 0.3, wobble = 1.0, turn = 0.0;
    int count = 0;
    bool settle = true;
};

/** A two-pole filter that can be swept while it rings. */
struct Resonator
{
    double band = 0.0, lowState = 0.0;
    /** The band-pass, 1 at its centre whatever its width. */
    double process (double x, double g, double damping) noexcept // g = tan (pi f / fs), damping = 1 / Q
    {
        const auto h = (x - (damping + g) * band - lowState) / (1.0 + g * (g + damping));
        const auto b = g * h + band, l = g * b + lowState;
        band = g * h + b;
        lowState = g * b + l;
        return damping * b;
    }
};

struct Settings
{
    int mode = 0;
    double freq = 0.5, depth = 0.5, time = 0.5;
};

/** All of it but the volume knobs: in at the chip's clock, the reverb out. */
class Program
{
public:
    void prepare()
    {
        tank.prepare();
        before.prepare (samples (300.0));
        for (auto& l : echo) l.prepare (samples (1100.0));
        for (auto& l : bend) l.prepare (samples (60.0));
        reset();
    }

    void reset() noexcept
    {
        clear();
        fresh = true;
        fade = 1.0;
    }

    std::array<double, 2> tick (const std::array<double, 2>& in, const Settings& wanted) noexcept
    {
        if (fresh)
        {
            playing = wanted.mode;
            f.now = wanted.freq;
            d.now = wanted.depth;
            t.now = wanted.time;
            jump = true;
            fresh = false;
        }
        const bool leaving = wanted.mode != playing;
        fade = std::clamp (fade + (leaving ? -1.0 : 1.0) / samples (12.0), 0.0, 1.0);
        if (leaving && fade <= 0.0) // another program: it starts from nothing
        {
            playing = wanted.mode;
            clear();
            jump = true;
            countdown = 0;
        }

        static const double knobRate = rateFor (0.05);
        f.to (wanted.freq, knobRate);
        d.to (wanted.depth, knobRate);
        t.to (wanted.time, knobRate);
        if (--countdown <= 0)
        {
            countdown = 32;
            control();
        }

        static const double rumbleRate = rate (35.0);
        const std::array<double, 2> x { rumble[0].process (in[0], rumbleRate), rumble[1].process (in[1], rumbleRate) };
        std::array<double, 2> y;
        switch (playing)
        {
            case room: y = playRoom (x); break;
            case digit: y = playDigit (x); break;
            case peak: y = playPeak (x); break;
            case gate: y = playGate (x); break;
            case wave: y = playWave (x); break;
            default: y = playGong (x); break;
        }
        return { fade * y[0], fade * y[1] };
    }

    /** For tests. */
    bool gateOpen() const noexcept { return holding > 0; }

private:
    static void leave (std::array<double, 4>&) noexcept {}

    void clear() noexcept
    {
        tank.reset();
        before.reset();
        for (auto& l : echo) l.reset();
        for (auto& l : bend) l.reset();
        rumble = {};
        color = {};
        repeats = {};
        filters = {};
        held = {};
        quick = slow = open = 0.0;
        heldCount = {};
        holding = 0;
        phase = 0.0;
    }

    void glideTo (Glide& what, double to, double time) noexcept { what.now = jump ? to : what.now + rateFor (time, chipRate / 32.0) * (to - what.now); }

    /** Every 32 samples: what the knobs mean now. */
    void control() noexcept
    {
        const auto turnedF = f.now, turnedD = d.now, turnedT = t.now;
        Tank::Shape s;
        seconds = roomSeconds (turnedT);
        s.seconds = seconds;
        switch (playing)
        {
            case room:
                s.size = 0.3 + 0.95 * turnedT;
                s.early = 0.7 - 0.35 * turnedT;
                tone (s, turnedF);
                glideTo (delay, samples (preDelayMs (turnedD)), 0.2);
                input = 0.9 * std::pow (seconds, -0.22);
                break;

            case digit:
            {
                const auto ms = digitMs (turnedF);
                glideTo (delay, samples (ms), 0.12);
                s.size = std::clamp (0.007 * ms, 0.09, 1.2); // the matrix is cut to the delay
                s.seconds = between (turnedT, 0.12, 20.0);
                s.lows = 0.8;
                s.highs = 0.85;
                s.diffusion = 0.0;    // no smearing: hard edges
                s.early = 0.0;
                s.wobble = 0.35;
                input = 0.6 * std::pow (s.seconds, -0.2);
                echoBack = digitFeedback (turnedD);
                break;
            }

            case peak:
            {
                s.size = 0.5 + 0.75 * turnedT;
                s.highs = 0.75;
                const auto q = peakQ (turnedD);
                g = std::tan (juce::MathConstants<double>::pi * peakHz (turnedF) / chipRate);
                damping = 1.0 / q;
                level = 1.5 * std::pow (q, 0.6);
                input = 0.9 * std::pow (seconds, -0.22);
                break;
            }

            case gate:
            {
                // open: a reverb that hardly falls. Closed: whatever TIME leaves of it.
                const auto kept = heldSeconds (turnedT);
                s.seconds = open > 0.5 ? std::min (2.2, std::max (kept, 2.2)) : kept;
                s.size = 0.6 + 0.35 * turnedT;
                s.early = 0.5;
                s.wobble = 0.6;
                tone (s, turnedF);
                if (kept > 20.0 && open <= 0.5)
                    s.lows = s.highs = 1.0;
                cut = rateFor (std::max (0.012, 0.16 * std::min (kept, 1e4)));
                input = 0.75;
                break;
            }

            case wave:
            {
                step = waveHz (turnedF) / chipRate;
                glideTo (delay, samples (waveMs (turnedD, waveHz (turnedF))), 0.05);
                blend = std::clamp (1.6 * turnedT, 0.0, 1.0);
                blend *= 2.0 - blend;
                s.seconds = between (turnedT, 0.3, 18.0);
                s.size = 0.45 + 0.65 * turnedT;
                s.highs = 0.45;
                input = 0.8 * std::pow (s.seconds, -0.2);
                break;
            }

            default:
            {
                s.size = 0.4 + 0.65 * turnedT;
                s.highs = 0.8;
                s.seconds = between (turnedT, 0.18, 25.0);
                input = 0.9 * std::pow (s.seconds, -0.22);
                step = ringHz (turnedF) / chipRate;
                hold = crushHz (turnedF) / chipRate;
                const auto left = std::clamp (1.0 - 2.0 * turnedD, 0.0, 1.0), right = std::clamp (2.0 * turnedD - 1.0, 0.0, 1.0);
                crush = std::sqrt (left);
                ring = std::sqrt (right);
                grain = std::pow (2.0, -between (left, 9.0, 4.2)); // from nine bits to four
                break;
            }
        }
        tank.set (s);
        jump = false;
    }

    /** From dark, where the highs die first, to thin, where the lows do. */
    static void tone (Tank::Shape& s, double turned) noexcept
    {
        s.highs = between (std::min (1.0, 1.35 * turned), 0.07, 1.0);
        s.lows = turned > 0.55 ? between ((turned - 0.55) / 0.45, 1.0, 0.18) : 1.0;
    }

    std::array<double, 2> playRoom (const std::array<double, 2>& in) noexcept
    {
        before.write (0.5 * (in[0] + in[1]));
        // the tone knob is also there from the start, not only in the tail
        const auto x = color[0].process (before.read (delay.now + 2.0), rate (between (f.now, 1400.0, 15000.0)));
        const auto y = tank.tick (input * x, leave);
        return { 0.95 * y[0], 0.95 * y[1] };
    }

    std::array<double, 2> playDigit (const std::array<double, 2>& in) noexcept
    {
        // the delay bounces: what comes out on the left goes in on the right
        static const double low = rate (120.0), high = rate (9000.0);
        const auto a = echo[0].read (delay.now), b = echo[1].read (delay.now);
        const auto back = color[0].process (repeats[0].process (b, low), high) * echoBack;
        echo[0].write (soften (0.5 * (in[0] + in[1]) + back, 0.9));
        echo[1].write (soften (a * (0.35 + 0.65 * std::min (1.0, 1.4 * echoBack)), 0.9));
        const auto y = tank.tick (input * (0.5 * (in[0] + in[1]) + 0.8 * (a + b)), leave);
        return { 0.8 * y[0] + 0.55 * a, 0.8 * y[1] + 0.55 * b };
    }

    std::array<double, 2> playPeak (const std::array<double, 2>& in) noexcept
    {
        const auto y = tank.tick (input * 0.5 * (in[0] + in[1]), leave);
        std::array<double, 2> out;
        for (size_t i = 0; i < 2; ++i)
        {
            const auto once = filters[i][0].process (level * y[i], g, damping);
            out[i] = soften (filters[i][1].process (soften (once, 1.5), g, std::min (1.6, 1.8 * damping)), 1.2);
        }
        return out;
    }

    std::array<double, 2> playGate (const std::array<double, 2>& in) noexcept
    {
        static const double up = rateFor (0.0008), down = rateFor (0.05), follow = rateFor (0.045), opening = rateFor (0.002);
        const auto x = 0.5 * (in[0] + in[1]), size = std::abs (x);
        quick += (size > quick ? up : down) * (size - quick);
        slow += follow * (quick - slow);
        // it opens while a sound is growing, and stays open for a while after that
        const bool rising = quick > 0.006 && quick > 1.12 * slow;
        const bool wasOpen = holding > 0;
        if (rising)
            holding = (int) (gateSeconds (d.now) * chipRate);
        else if (holding > 0)
            --holding;
        const bool isOpen = holding > 0;
        if (isOpen != wasOpen)
            countdown = 0; // another reverb time from now on
        open += opening * ((isOpen ? 1.0 : 0.0) - open);

        const auto y = tank.tick (input * open * color[0].process (x, rate (between (f.now, 1600.0, 15000.0))), leave);
        vca += (isOpen ? opening : cut) * ((isOpen ? 1.0 : heldSeconds (t.now) > 2.0 ? 1.0 : 0.0) - vca);
        return { 1.1 * vca * y[0], 1.1 * vca * y[1] };
    }

    std::array<double, 2> playWave (const std::array<double, 2>& in) noexcept
    {
        phase += step;
        phase -= std::floor (phase);
        const std::array<double, 2> swing { std::sin (twoPi * phase), std::cos (twoPi * phase) };
        std::array<double, 2> bent;
        for (size_t i = 0; i < 2; ++i)
        {
            bend[i].write (in[i]);
            bent[i] = bend[i].read (3.0 + delay.now * (1.0 + swing[i]));
        }
        const auto y = tank.tick (input * 0.5 * (bent[0] + bent[1]), leave);
        const auto direct = 1.0 - 0.45 * blend;
        return { direct * bent[0] + 0.95 * blend * y[0], direct * bent[1] + 0.95 * blend * y[1] };
    }

    std::array<double, 2> playGong (const std::array<double, 2>& in) noexcept
    {
        phase += step;
        phase -= std::floor (phase);
        const std::array<double, 2> carrier { std::sin (twoPi * phase), std::cos (twoPi * phase) };
        // some of what goes round is mangled again on each pass
        const auto y = tank.tick (input * 0.5 * (in[0] + in[1]), [&] (std::array<double, 4>& x)
        {
            const auto m = 1.0 + 0.45 * ring * (1.25 * carrier[0] - 1.0);
            for (auto& v : x)
                v *= m;
        });
        std::array<double, 2> out;
        for (size_t i = 0; i < 2; ++i)
        {
            heldCount[i] += hold;
            if (heldCount[i] >= 1.0)
            {
                heldCount[i] -= std::floor (heldCount[i]);
                held[i] = grain * std::round (y[i] / grain);
            }
            const auto plain = (1.0 - 0.92 * crush) * (1.0 - 0.95 * ring) * y[i];
            out[i] = plain + crush * held[i] + 1.35 * ring * y[i] * carrier[i];
        }
        return out;
    }

    Tank tank;
    Line before;
    std::array<Line, 2> echo, bend;
    std::array<Highpass, 2> rumble, repeats;
    std::array<Lowpass, 2> color;
    std::array<std::array<Resonator, 2>, 2> filters;
    std::array<double, 2> held {}, heldCount {};
    Glide f, d, t, delay;
    double fade = 1.0, seconds = 2.0, input = 1.0, echoBack = 0.0, g = 0.1, damping = 1.0, level = 1.0;
    double quick = 0.0, slow = 0.0, open = 0.0, vca = 0.0, cut = 0.01;
    double phase = 0.0, step = 0.0, blend = 0.0, hold = 1.0, crush = 0.0, ring = 0.0, grain = 0.01;
    int playing = 0, countdown = 0, holding = 0;
    bool fresh = true, jump = true;
};
} // namespace rooms

class DBARooms final : public Pedal
{
public:
    static PedalInfo makeInfo()
    {
        using namespace rooms;
        auto gainText = [] (float v)
        {
            const auto g = volume (v);
            return g < 0.001 ? juce::String ("Off") : (g >= 1.0 ? "+" : "") + juce::String (20.0 * std::log10 (g), 1) + " dB";
        };
        PedalInfo info { "dbarooms", "Rooms", "Death By Audio", juce::Colour (0xff131114), juce::Colour (0xffa9bcc0),
                         {
                             { "Mode", 0.0f, [] (float v) { return modeNames()[(size_t) rotaryIndex (v, numModes)]; } },
                             { "Freq", 0.45f, formatPercent },
                             { "Depth", 0.2f, formatPercent },
                             { "Time", 0.45f, formatPercent },
                             { "Dry", 0.3f, gainText },
                             { "FX", 0.3f, gainText },
                             { "Alt", 0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
                             { "Alt Freq", 0.6f, formatPercent },
                             { "Alt Depth", 0.2f, formatPercent },
                             { "Alt Time", 0.8f, formatPercent },
                         } };
        info.knobs[mode].rotaryNames.assign (modeNames().begin(), modeNames().end());
        info.knobs[alt].isFootswitch = true;
        const juce::String freqHelp ("ROOM and GATE: the tone of the decay, from dark to thin. DIGIT: delay time. PEAK: the filter's frequency. "
                                     "WAVE: the speed of the vibrato. GONG: the modulator's frequency."),
            depthHelp ("ROOM: pre-delay. DIGIT: how often the delay repeats. PEAK: the filter's resonance. GATE: how long the gate stays open. "
                       "WAVE: how deep the vibrato is. GONG: few bits and aliasing on the left, ring modulation on the right, mellow in between."),
            timeHelp ("how long the reverb lasts. GATE: short cuts it off, long holds it, for ever at the end. WAVE: all the way down leaves only the vibrato.");
        return withHelp (info, { "1 ROOM: natural spaces, small to cosmic. 2 DIGIT: cold repeats in a matrix of resonances. 3 PEAK: ambience through a fierce band-pass "
                                 "filter. 4 GATE: gated reverb, or a freeze. 5 WAVE: vibrato and reverb. 6 GONG: crushed and ring-modulated reverb.",
                                 freqHelp, depthHelp, timeHelp,
                                 "the clean signal, from nothing to 20 times. Unity is at about 10 o'chipRate.",
                                 "the reverb, from nothing to 20 times. Unity is at about 10 o'chipRate.",
                                 "switches FREQ, DEPTH and TIME over to the small F, D and T.",
                                 "FREQ while ALT is on. " + freqHelp,
                                 "DEPTH while ALT is on. " + depthHelp,
                                 "TIME while ALT is on. " + timeHelp });
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        chip.prepare (fs);
        program.prepare();
        reset();
    }

    void reset() override
    {
        chip.reset();
        program.reset();
        for (auto& r : rails)
            r.reset();
        first = true;
    }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace rooms;
        const bool second = k[alt] >= 0.5f;
        const Settings settings { rotaryIndex (k[mode], numModes), second ? k[altFreq] : k[freq], second ? k[altDepth] : k[depth], second ? k[altTime] : k[time] };
        const auto toDry = volume (k[dry]), toFx = volume (k[fx]), glide = rateFor (0.02, fs);
        if (first)
        {
            dryGain.now = toDry;
            fxGain.now = toFx;
            first = false;
        }

        const bool two = numCh > 1 && block.getNumChannels() > 1;
        auto *l = block.getChannelPointer (0), *r = block.getChannelPointer (two ? 1 : 0);
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const std::array<double, 2> in { l[i], r[i] };
            const auto wet = chip.process (in, [&] (const std::array<double, 2>& x) { return program.tick (x, settings); });
            const auto a = dryGain.to (toDry, glide), b = fxGain.to (toFx, glide);
            if (two)
            {
                l[i] = (float) rails[0].process (a * in[0] + b * wet[0], railVolts);
                r[i] = (float) rails[1].process (a * in[1] + b * wet[1], railVolts);
            }
            else
                l[i] = (float) rails[0].process (a * in[0] + 0.707 * b * (wet[0] + wet[1]), railVolts);
        }
    }

    /** For tests. */
    const rooms::Program& reverb() const noexcept { return program; }

private:
    double fs = 48000.0;
    int numCh = 2;
    dbachip::Clocked<2, 2> chip;
    rooms::Program program;
    std::array<dbachip::Rails, 2> rails;
    dbachip::Glide dryGain, fxGain;
    bool first = true;
};
} // namespace pe
