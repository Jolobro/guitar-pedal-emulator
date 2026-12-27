#pragma once

// Drum Runner: a four-head magnetic echo with a spring tank and a sound-on-sound looper, modelled on
// the Strymon Volante. A digital design with no schematic, so this is a behavioural model written from
// its manual (Rev E) and the Sound On Sound review; the name and the panel are our own.
//
// What those fix:
//  - Time is head 4's delay: 0.4 - 4 s at half speed, 0.2 - 2 s at normal, 0.1 - 1 s at double. Delay =
//    head distance / media speed, so here a real tape moves: Speed, Time and Mechanics bend the pitch.
//  - Spacing morphs Even (1/4 1/2 3/4 1) > Triplet (1/6 1/3 2/3 1) > Golden (each 1.618 apart) > Silver
//    (each 1.4 apart).
//  - Each head: playback off / half / full, feedback on / off (even when not heard), pan. With every head
//    centred the echoes get a stereo treatment.
//  - Spring is fed by the dry signal plus the echoes and sits last. Hidden: spring decay, pause ramp
//    speed, looper repeats, looper level.
//  - Looper: Splice starts recording, closes the loop and plays, then clears it. Up to 64 / 32 / 16 s at
//    half / normal / double. New playing is always added and the old fades, unless Infinite is on (record head
//    off, no wear). Reverse and Pause work on the loop; with no loop, Pause stops the echo tape.
// Guesses: all filters, saturation curves, the drum / tape / studio voices, wow and flutter depths, how
// often creases and splices come by, the spring tank, Silver as the square root of 2. Outside the looper
// Infinite runs the repeats into oscillation (the manual's words). Sync (host tempo) stands in for tap.
// Left out: Reverse on the echoes, MIDI, Line input, favourites.

#include "ReelParts.h"

namespace pe
{
namespace runner
{
using namespace reel;

/** Tape passing a record head and several playback heads. Every sample is stored with the tape position
    it was recorded at, so a head at a given distance plays whatever has reached it by now. */
class TapePath
{
public:
    static constexpr int numHeads = 4;
    void allocate (double sampleRate)
    {
        fs = sampleRate;
        size = nextPow2 (9.0 * fs);
        for (auto& s : signal)
            s.calloc ((size_t) size);
        where.calloc ((size_t) size);
        reset();
    }
    void reset() noexcept
    {
        written = 1;
        now = 0.0;
        where[0] = 0.0;
        signal[0][0] = signal[1][0] = 0.0f;
        std::fill (std::begin (at), std::end (at), 0);
    }
    /** Moves the tape on by `step` seconds of normal-speed tape. */
    void advance (double step) noexcept { now += step; }
    void write (double l, double r) noexcept
    {
        const auto i = (size_t) (written & (size - 1));
        signal[0][i] = (float) l;
        signal[1][i] = (float) r;
        where[i] = now;
        ++written;
    }
    /** What a head `distance` along (seconds of tape at normal speed) is playing. */
    void read (int head, double distance, double& l, double& r) noexcept
    {
        l = r = 0.0;
        const double wanted = now - distance;
        const juce::int64 oldest = juce::jmax<juce::int64> (1, written - size + 4), newest = written - 3;
        auto& p = at[head];
        p = juce::jlimit (oldest, juce::jmax (oldest, newest), p);
        while (p < newest && pos (p + 1) <= wanted)
            ++p;
        while (p > oldest && pos (p) > wanted)
            --p;
        if (wanted < pos (p) || p >= newest)
            return; // blank tape
        const double t = clamp01 ((wanted - pos (p)) / juce::jmax (1.0e-12, pos (p + 1) - pos (p)));
        l = cubic (signal[0], p, t);
        r = cubic (signal[1], p, t);
    }

private:
    double pos (juce::int64 i) const noexcept { return where[(size_t) (i & (size - 1))]; }
    double cubic (const juce::HeapBlock<float>& s, juce::int64 i, double t) const noexcept
    {
        const auto m = (juce::int64) size - 1;
        const double a = s[(size_t) ((i - 1) & m)], b = s[(size_t) (i & m)], c = s[(size_t) ((i + 1) & m)], d = s[(size_t) ((i + 2) & m)];
        return ((((0.5 * (d - a) + 1.5 * (b - c)) * t + (a - 2.5 * b + 2.0 * c - 0.5 * d)) * t) + 0.5 * (c - a)) * t + b;
    }
    double fs = 48000.0, now = 0.0;
    int size = 0;
    juce::int64 written = 1, at[numHeads] {};
    juce::HeapBlock<float> signal[2];
    juce::HeapBlock<double> where;
};

/** Two springs of a tank: a chain of stretched all-passes smears each echo into a chirp. */
class Spring
{
public:
    void prepare (double sampleRate, bool isRight)
    {
        fs = sampleRate;
        stretch = juce::jmax (1, juce::roundToInt (fs / 11000.0));
        for (int s = 0; s < 2; ++s)
        {
            line[s].allocate (nextPow2 (0.08 * fs));
            length[s] = fs * (isRight ? (s == 0 ? 0.0347 : 0.0431) : (s == 0 ? 0.0331 : 0.0449));
        }
        in.highPass (110.0, 0.7071, fs);
        out.lowPass (4300.0, 0.8, fs);
        damp = lpCoeff (3600.0, fs);
        reset();
    }
    void reset() noexcept
    {
        for (auto& l : line)
            l.clear();
        std::fill (&ap[0][0][0], &ap[0][0][0] + 2 * stages * maxStretch, 0.0);
        lp[0] = lp[1] = 0.0;
        in.reset();
        out.reset();
        now = 0;
    }
    double process (double x, double decay) noexcept
    {
        x = (1.12 - decay) * in.process (0, x); // a longer decay piles up more, so feed it less
        double y = 0.0;
        const int z = (int) (now % stretch);
        for (int s = 0; s < 2; ++s)
        {
            double v = x + decay * line[s].linear ((double) now - length[s]);
            lp[s] += damp * (v - lp[s]);
            v = lp[s];
            for (int a = 0; a < stages; ++a)
            {
                auto& m = ap[s][a][z];
                const double w = v - 0.62 * m;
                v = m + 0.62 * w;
                m = w;
            }
            line[s].write (now, -v);
            y += s == 0 ? v : -v;
        }
        ++now;
        return out.process (0, y);
    }

private:
    static constexpr int stages = 26, maxStretch = 20;
    double fs = 48000.0, length[2] {}, lp[2] {}, damp = 0.5;
    int stretch = 4;
    double ap[2][stages][maxStretch] {};
    Buffer line[2];
    Biquad in, out;
    juce::int64 now = 0;
};

/** The sound-on-sound loop: a piece of tape cut to length, playable at any speed in either direction. */
class SpliceLoop
{
public:
    enum State { empty, recording, playing };
    void allocate (double sampleRate)
    {
        fs = sampleRate;
        size = (int) (32.0 * fs) + 16;
        for (auto& t : tape)
            t.calloc ((size_t) size);
        reset();
    }
    void reset() noexcept { state = empty; head = length = fade = 0.0; std::fill (std::begin (lp), std::end (lp), 0.0); }

    void splice() noexcept
    {
        if (state == empty)
        {
            state = recording;
            head = length = fade = 0.0;
        }
        else if (state == recording)
            close();
        else
            state = empty;
    }

    /** speed: tape speed this sample (1 = normal, negative = reverse). */
    void process (const double* in, double* out, double speed, double keep, bool recordHead) noexcept
    {
        out[0] = out[1] = 0.0;
        if (state == recording)
        {
            const double to = head + juce::jmax (0.0, speed);
            for (int i = (int) std::ceil (head); i < to && i < size - 8; ++i)
                for (int c = 0; c < 2; ++c)
                    tape[c][i] = (float) in[c];
            head = to;
            length = to;
            if (head >= size - 9) // out of tape: the loop closes itself
                close();
            return;
        }
        const double wanted = state == playing ? 1.0 : 0.0;
        fade += juce::jlimit (-0.004, 0.004, wanted - fade);
        if (fade <= 0.0 && state == empty)
            return;
        const int len = (int) length;
        if (len < 32)
            return;
        const double dir = speed < 0.0 ? -1.0 : 1.0;
        for (int c = 0; c < 2; ++c)
            out[c] = fade * at (c, head + 3.0 * dir, len);
        // the record head writes every bit of tape that passes it
        const double to = head + speed;
        const int from = (int) std::ceil (juce::jmin (head, to)), until = (int) std::ceil (juce::jmax (head, to));
        if (recordHead && state == playing)
            for (int i = from; i < until; ++i)
            {
                const int cell = ((i % len) + len) % len;
                for (int c = 0; c < 2; ++c)
                {
                    lp[c] += 0.86 * (tape[c][cell] - lp[c]); // each pass wears the highs a little
                    tape[c][cell] = (float) softLimit (keep * (tape[c][cell] + 0.25 * (lp[c] - tape[c][cell])) + in[c]);
                }
            }
        head = to;
        while (head >= len) head -= len;
        while (head < 0.0) head += len;
    }

    State state = empty;
    double head = 0.0, length = 0.0; // in samples of normal-speed tape

private:
    void close() noexcept
    {
        const int len = (int) length;
        if (len < (int) (0.05 * fs))
        {
            state = empty;
            return;
        }
        // bevel the splice so it doesn't click
        const int edge = juce::jmin (len / 4, (int) (0.004 * fs));
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < edge; ++i)
            {
                const float g = (float) (i + 1) / (float) (edge + 1);
                tape[c][i] *= g;
                tape[c][len - 1 - i] *= g;
            }
        length = len;
        head = 0.0;
        state = playing;
    }
    double at (int c, double p, int len) const noexcept
    {
        const double fl = std::floor (p), t = p - fl;
        auto cell = [&] (int i) { return (double) tape[c][((i % len) + len) % len]; };
        const int i = (int) fl;
        const double a = cell (i - 1), b = cell (i), cc = cell (i + 1), d = cell (i + 2);
        return ((((0.5 * (d - a) + 1.5 * (b - cc)) * t + (a - 2.5 * b + 2.0 * cc - 0.5 * d)) * t) + 0.5 * (cc - a)) * t + b;
    }
    double fs = 48000.0, fade = 0.0, lp[2] {};
    int size = 0;
    juce::HeapBlock<float> tape[2];
};
} // namespace runner

class DrumRunner final : public Pedal
{
public:
    enum Knob
    {
        recLevel, mechanics, time, repeats, echoLevel, lowCut, wear, spacing, spring,
        type, speed,
        play1, play2, play3, play4, feed1, feed2, feed3, feed4, pan1, pan2, pan3, pan4,
        infinite, sos, splice, reverse, pause,
        springDecay, pauseRamp, sosRepeats, sosLevel, sync, numControls
    };
    enum Type { drum, tape, studio };

    static double speedFor (int i) noexcept { return i == 0 ? 0.5 : i == 1 ? 1.0 : 2.0; }
    /** Head 4's distance in seconds of tape at normal speed. */
    static double headDistance (double v) noexcept { return reel::expMap (v, 0.2, 2.0); }
    static double headRatio (int head, double v) noexcept
    {
        static constexpr double g = 0.6180339887498949, s = 0.7071067811865476;
        static constexpr double table[4][4] = { { 0.25, 0.5, 0.75, 1.0 }, { 1.0 / 6.0, 1.0 / 3.0, 2.0 / 3.0, 1.0 },
                                                { g * g * g, g * g, g, 1.0 }, { s * s * s, s * s, s, 1.0 } };
        const double p = 3.0 * reel::clamp01 (v);
        const int i = juce::jmin (2, (int) p);
        return table[i][head] + (p - i) * (table[i + 1][head] - table[i][head]);
    }
    static double rampSeconds (double v) noexcept { return reel::expMap (v, 3.0, 0.15); }

    static PedalInfo makeInfo()
    {
        using namespace reel;
        std::vector<KnobSpec> k {
            { "Rec Level", 0.5f, [] (float v) { return juce::String (40.0f * v - 20.0f, 1) + " dB"; } },
            percent ("Mechanics", 0.25f),
            { "Time", 0.35f, [] (float v) { return secondsText (headDistance (v)) + " at normal"; } },
            percent ("Repeats", 0.4f),
            levelKnob ("Echo Level", 0.5f, 6.0),
            percent ("Low Cut", 0.15f),
            percent ("Wear", 0.3f),
            { "Spacing", 0.0f, [] (float v)
              {
                  static const char* names[] = { "Even", "Triplet", "Golden", "Silver" };
                  const int i = juce::roundToInt (3.0f * v);
                  return std::abs (3.0f * v - (float) i) < 0.06f ? juce::String (names[i]) : juce::String (names[(int) (3.0f * v)]) + " > " + names[(int) (3.0f * v) + 1];
              } },
            percent ("Spring", 0.0f),
            ff::threeWay ("Type", 0.5f, { "Drum", "Tape", "Studio" }),
            ff::threeWay ("Speed", 0.5f, { "Half", "Normal", "Double" }),
        };
        for (int h = 1; h <= 4; ++h)
            k.push_back (ff::threeWay (("Playback " + juce::String (h)).toRawUTF8(), h == 4 ? 1.0f : 0.0f, { "Off", "Half", "Full" }));
        for (int h = 1; h <= 4; ++h)
            k.push_back (toggle (("Feedback " + juce::String (h)).toRawUTF8(), h == 4));
        for (int h = 1; h <= 4; ++h)
            k.push_back ({ "Pan " + juce::String (h), 0.5f, [] (float v)
                           {
                               const int p = juce::roundToInt (200.0f * v - 100.0f);
                               return p == 0 ? juce::String ("Centre") : juce::String (std::abs (p)) + (p < 0 ? " L" : " R");
                           } });
        k.push_back (mf::stomp ("Infinite"));
        k.push_back (mf::stomp ("Looper"));
        k.push_back (mf::stomp ("Splice", true));
        k.push_back (mf::stomp ("Reverse"));
        k.push_back (mf::stomp ("Pause"));
        k.push_back (percent ("Spring Decay", 0.5f));
        k.push_back ({ "Pause Ramp", 0.5f, [] (float v) { return secondsText (rampSeconds (v)); } });
        k.push_back (percent ("Loop Repeats", 0.85f));
        k.push_back (levelKnob ("Loop Level", 0.5f, 6.0));
        k.push_back (ff::twoWay ("Sync", 0.0f, "Free", "Tempo"));
        return withHelp ({ "drumrunner", "Drum Runner", "Strymon-style", juce::Colour (0xff63652a), juce::Colour (0xfff6ead2), std::move (k), "Volante-style" }, {
            "how hot your signal hits the tape. Higher saturates the echoes.",
            "wear in the transport: wobble, creases and splices.",
            "delay of head 4. The other heads follow at the distances Spacing sets.",
            "how much of the heads with Feedback lit is recorded again. The top runs away into oscillation.",
            "volume of the echoes.",
            "thins the low end of the repeats.",
            "dulls the repeats, like old tape and heads.",
            "how the four heads are spread: even, triplet, golden or silver, and anywhere between.",
            "spring reverb on your playing and the echoes. Fully left is off.",
            "Drum is thick and saturates early, Tape is warm, Studio is clean.",
            "tape speed. Half doubles the delay, Double halves it, and the pitch bends as it changes.",
            "whether you hear head 1's echo. Click for on or off; hold for half (amber) or full (green) volume.",
            "whether you hear head 2's echo. Click for on or off; hold for half (amber) or full (green) volume.",
            "whether you hear head 3's echo. Click for on or off; hold for half (amber) or full (green) volume.",
            "whether you hear head 4's echo. Click for on or off; hold for half (amber) or full (green) volume.",
            "sends head 1's echo back to be recorded again, so it repeats. Works even when you can't hear the head. Repeats sets how much.",
            "sends head 2's echo back to be recorded again, so it repeats. Works even when you can't hear the head. Repeats sets how much.",
            "sends head 3's echo back to be recorded again, so it repeats. Works even when you can't hear the head. Repeats sets how much.",
            "sends head 4's echo back to be recorded again, so it repeats. Works even when you can't hear the head. Repeats sets how much.",
            "where head 1's echo sits between the speakers.",
            "where head 2's echo sits between the speakers.",
            "where head 3's echo sits between the speakers.",
            "where head 4's echo sits between the speakers.",
            "repeats build without end. With a loop playing, it protects the loop from wear and new playing.",
            "turns the sound-on-sound looper on. Turning it off clears the loop.",
            "press to start recording a loop, again to close and play it, once more to clear it.",
            "plays the loop backwards.",
            "slows the tape to a stop, and back up when released.",
            "how long the spring reverb rings.",
            "how quickly Pause stops and starts the tape.",
            "how much of the loop survives each pass.",
            "volume of the loop.",
            "snaps Time to a note length in Logic's tempo.",
        });
    }

    void prepare (double sampleRate, int, int numChannels) override
    {
        fs = sampleRate;
        chans = juce::jlimit (1, 2, numChannels);
        path.allocate (fs);
        loop.allocate (fs);
        tank[0].prepare (fs, false);
        tank[1].prepare (fs, true);
        reset();
    }

    void reset() override
    {
        path.reset();
        loop.reset();
        for (auto& t : tank)
            t.reset();
        for (auto* f : { &low, &voiceBump, &high, &lowF, &voiceBumpF, &highF })
            f->reset();
        rng.seed (11);
        wow.reset();
        flutter.reset();
        flutterPhase = spool = 0.0;
        crease = creaseTarget = 1.0;
        creaseLeft = spliceLeft = spliceKick = 0.0;
        std::fill (std::begin (spread), std::end (spread), 0.0);
        started = spliceWas = false;
        for (auto& l : lamps)
            l = 0.0f;
    }

    void setTempo (double bpm) override { tempo = bpm > 1.0 ? bpm : 120.0; }
    /** 0..3: each playback head's level; 4: record level (volts); 5: the loop (0.35 recording, 1 playing);
        6: one blink per head-4 delay; 7: 1 while the tape is moving. */
    float light (int i) const override { return i >= 0 && i < numLamps ? lamps[i].load() : 0.0f; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& k) override
    {
        using namespace reel;
        const int n = (int) block.getNumSamples(), nc = juce::jmin (chans, (int) block.getNumChannels());
        const int kind = juce::jlimit (0, 2, juce::roundToInt (k[type] * 2.0f));
        const double wantedSpeed = speedFor (juce::jlimit (0, 2, juce::roundToInt (k[speed] * 2.0f)));
        const bool looper = k[sos] >= 0.5f, hold = k[infinite] >= 0.5f, paused = k[pause] >= 0.5f;

        const bool spliceNow = k[splice] >= 0.5f;
        if (spliceNow && ! spliceWas && looper)
            loop.splice();
        spliceWas = spliceNow;
        if (! looper && loop.state != runner::SpliceLoop::empty)
            loop.state = runner::SpliceLoop::empty;
        const bool looping = loop.state != runner::SpliceLoop::empty;

        double distance = headDistance (k[time]);
        if (k[sync] >= 0.5f)
        {
            // Time picks the note length nearest to it, within this speed's range
            const double beat = 60.0 / tempo;
            distance = lostfound::syncSeconds (distance / wantedSpeed, beat, 2.0 / wantedSpeed) * wantedSpeed;
        }

        double target[numSmoothed] {};
        int feeding = 0;
        bool centred = true;
        for (int h = 0; h < 4; ++h)
        {
            const double level = juce::jlimit (0, 2, juce::roundToInt (k[(size_t) (play1 + h)] * 2.0f)) * 0.5;
            target[sPlay + h] = level;
            target[sFeed + h] = k[(size_t) (feed1 + h)] >= 0.5f ? 1.0 : 0.0;
            target[sPan + h] = k[(size_t) (pan1 + h)];
            feeding += k[(size_t) (feed1 + h)] >= 0.5f;
            if (level > 0.0 && std::abs (k[(size_t) (pan1 + h)] - 0.5f) > 0.01f)
                centred = false;
        }
        target[sRec] = dbToGain (40.0 * k[recLevel] - 20.0);
        // several heads feeding back add up; keep the top of Repeats just past the edge
        const double oscillate = kind == drum ? 0.98 : kind == tape ? 1.2 : 1.12;
        target[sRepeats] = (hold && ! looper ? oscillate : oscillate * std::pow ((double) k[repeats], 0.9)) / std::pow ((double) juce::jmax (1, feeding), 0.8);
        target[sEcho] = levelAtNoon (k[echoLevel], 6.0);
        target[sSpring] = 3.2 * std::pow ((double) k[spring], 1.4);
        target[sSpread] = centred ? 1.0 : 0.0;
        target[sLoop] = levelAtNoon (k[sosLevel], 6.0);
        target[sSpace] = k[spacing];
        target[sDistance] = distance;
        if (! started)
        {
            std::copy (std::begin (target), std::end (target), std::begin (sm));
            motor = wantedSpeed;
            started = true;
        }

        // ---- the machine's voice, once per trip round
        const double cut = expMap (std::pow ((double) k[lowCut], 1.1), 22.0, 1500.0), worn = expMap (k[wear], 1.0, 0.11);
        static constexpr double lows[] = { 95.0, 48.0, 22.0 }, humpHz[] = { 420.0, 190.0, 90.0 }, humpDb[] = { 4.0, 1.8, 0.8 }, highs[] = { 5200.0, 8200.0, 16000.0 };
        const double fastTape = std::pow (wantedSpeed, 0.35); // faster tape keeps more highs
        for (auto* f : { &low, &lowF })
            f->highPass (juce::jmax (cut, lows[kind]), 0.65, fs);
        for (auto* f : { &voiceBump, &voiceBumpF })
            f->peak (humpHz[kind], 0.7, humpDb[kind], fs);
        for (auto* f : { &high, &highF })
            f->lowPass (highs[kind] * worn * fastTape, 0.65, fs);
        static constexpr double ceilings[] = { 0.42, 0.6, 1.1 };
        const double ceiling = ceilings[kind];

        const double glide = onePole (0.015, fs), slideHeads = onePole (0.12, fs), motorGlide = onePole (0.14, fs);
        const double mech = std::pow ((double) k[mechanics], 1.4);
        const double wowDepth = 0.014 * mech, flutterDepth = 0.0045 * mech;
        const double tankDecay = 0.5 + 0.42 * k[springDecay];
        const double spoolStep = 1.0 / (rampSeconds (k[pauseRamp]) * fs);
        const double keep = 0.2 + 0.8 * std::pow ((double) k[sosRepeats], 0.6), creaseGlide = onePole (0.006, fs);
        const double spreadA = 0.72, spreadB = 0.25;
        double headPeak[4] {}, recPeak = 0.0;

        for (int i = 0; i < n; ++i)
        {
            for (int p = 0; p < numSmoothed; ++p)
                sm[p] += (p == sDistance || p == sSpace ? slideHeads : glide) * (target[p] - sm[p]);
            motor += motorGlide * (wantedSpeed - motor);
            spool += juce::jlimit (-spoolStep, spoolStep, (paused ? 1.0 : 0.0) - spool);
            // a flywheel: it lets go gently and stops firmly
            const double turning = std::cos (0.5 * pi * spool);

            // ---- mechanics: wow, flutter, creases and splices going past
            flutterPhase += (kind == drum ? 5.3 : 7.7) / fs;
            flutterPhase -= std::floor (flutterPhase);
            const double wobble = wowDepth * wow.step (0.7 / fs, rng) + flutterDepth * (0.6 * std::sin (twoPi * flutterPhase) + 0.7 * flutter.step (11.0 / fs, rng));
            if (mech > 0.0 && creaseLeft <= 0.0 && rng.next() < 1.6 * mech / fs)
            {
                creaseLeft = (0.015 + 0.09 * rng.next()) * fs;
                creaseTarget = 1.0 - juce::jmin (0.85, mech * (0.35 + 0.7 * rng.next()));
            }
            if (creaseLeft > 0.0 && --creaseLeft <= 0.0)
                creaseTarget = 1.0;
            crease += creaseGlide * (creaseTarget - crease);
            if (mech > 0.0 && --spliceLeft <= 0.0) // the join comes round about every 7 s
            {
                spliceKick = 0.035 * mech;
                spliceLeft = (6.0 + 2.0 * rng.next()) * fs / wantedSpeed;
            }
            spliceKick *= 1.0 - 1.0 / (0.03 * fs);
            const double running = motor * (1.0 + wobble - spliceKick);
            const double echoSpeed = running * (looping ? 1.0 : turning);

            double dry[2] {};
            for (int c = 0; c < nc; ++c)
                dry[c] = block.getSample (c, i);
            if (nc == 1)
                dry[1] = dry[0];

            // ---- playback heads
            const bool moving = echoSpeed > 1.0e-3;
            double heard[2] {}, back[2] {};
            if (moving)
            {
                path.advance (echoSpeed / fs);
                for (int h = 0; h < 4; ++h)
                {
                    if (sm[sPlay + h] < 1.0e-5 && sm[sFeed + h] < 1.0e-5)
                        continue;
                    double l, r;
                    path.read (h, sm[sDistance] * headRatio (h, sm[sSpace]), l, r);
                    const double pan = sm[sPan + h];
                    const double toLeft = juce::jmin (1.0, 2.0 - 2.0 * pan), toRight = juce::jmin (1.0, 2.0 * pan);
                    // panning moves the whole head, so what leaves one side turns up on the other
                    heard[0] += sm[sPlay + h] * (toLeft * l + (1.0 - toRight) * r);
                    heard[1] += sm[sPlay + h] * (toRight * r + (1.0 - toLeft) * l);
                    back[0] += sm[sFeed + h] * l;
                    back[1] += sm[sFeed + h] * r;
                    headPeak[h] = juce::jmax (headPeak[h], sm[sPlay + h] * juce::jmax (std::abs (l), std::abs (r)));
                }
                // slow tape gives heads less signal
                const double pickup = crease * juce::jmin (1.0, 1.6 * turning + (looping ? 1.0 : 0.0));
                double rec[2] {};
                for (int c = 0; c < 2; ++c)
                {
                    heard[c] = pickup * high.process (c, voiceBump.process (c, low.process (c, heard[c])));
                    back[c] = pickup * highF.process (c, voiceBumpF.process (c, lowF.process (c, back[c])));
                    const double in = sm[sRec] * dry[c] + sm[sRepeats] * back[c];
                    const double bias = kind == studio ? 0.0 : 0.06;
                    rec[c] = ceiling * (std::tanh (in / ceiling + bias) - std::tanh (bias));
                    recPeak = juce::jmax (recPeak, std::abs (sm[sRec] * dry[c]));
                }
                path.write (rec[0], rec[1]);
            }

            // ---- all heads centred: spread them with two different phase rotations
            for (int c = 0; c < 2; ++c)
            {
                const double a = c == 0 ? spreadA : spreadB;
                const double w = heard[c] - (-a) * spread[c];
                const double y = -a * w + spread[c];
                spread[c] = w;
                heard[c] += sm[sSpread] * (y - heard[c]);
            }

            // (the head mixer has a ceiling of its own)
            double wet[2] = { sm[sEcho] * 2.0 * softLimit (0.5 * heard[0]), sm[sEcho] * 2.0 * softLimit (0.5 * heard[1]) };
            // ---- the loop records what goes down on tape: your playing and its echoes
            if (looper || looping)
            {
                const double in[2] = { dry[0] + wet[0], dry[1] + wet[1] };
                double out[2];
                loop.process (in, out, running * turning * (k[reverse] >= 0.5f && loop.state != runner::SpliceLoop::recording ? -1.0 : 1.0), keep, ! hold);
                wet[0] += sm[sLoop] * out[0];
                wet[1] += sm[sLoop] * out[1];
            }
            if (sm[sSpring] > 1.0e-5)
                for (int c = 0; c < 2; ++c)
                    wet[c] += sm[sSpring] * tank[c].process (dry[c] + wet[c], tankDecay);

            blink += motor / (juce::jmax (0.05, sm[sDistance]) * fs);
            blink -= std::floor (blink);
            if (nc == 2)
            {
                block.setSample (0, i, (float) (dry[0] + wet[0]));
                block.setSample (1, i, (float) (dry[1] + wet[1]));
            }
            else
                block.setSample (0, i, (float) (dry[0] + 0.5 * (wet[0] + wet[1])));
        }
        for (int h = 0; h < 4; ++h)
            lamps[h] = juce::jmax ((float) juce::jmin (1.0, 4.0 * headPeak[h]), lamps[h].load() * 0.88f);
        lamps[4] = juce::jmax ((float) recPeak, lamps[4].load() * 0.88f);
        lamps[5] = loop.state == runner::SpliceLoop::recording ? 0.35f : loop.state == runner::SpliceLoop::playing ? 1.0f : 0.0f;
        lamps[6] = blink < 0.15 ? 1.0f : 0.0f;
        lamps[7] = spool < 0.99 ? 1.0f : 0.0f;
    }

    /** For tests. */
    const runner::SpliceLoop& getLoop() const { return loop; }

private:
    enum Smoothed { sPlay = 0, sFeed = 4, sPan = 8, sRec = 12, sRepeats, sEcho, sSpring, sSpread, sLoop, sSpace, sDistance, numSmoothed };
    static constexpr int numLamps = 8;
    double fs = 48000.0, tempo = 120.0;
    int chans = 2;
    runner::TapePath path;
    runner::SpliceLoop loop;
    runner::Spring tank[2];
    reel::Biquad low, voiceBump, high, lowF, voiceBumpF, highF; // heard / fed back
    reel::Rng rng;
    reel::SmoothRandom wow, flutter;
    double sm[numSmoothed] {}, motor = 1.0, spool = 0.0, flutterPhase = 0.0, blink = 0.0, spread[2] {};
    double crease = 1.0, creaseTarget = 1.0, creaseLeft = 0.0, spliceLeft = 0.0, spliceKick = 0.0;
    bool started = false, spliceWas = false;
    std::atomic<float> lamps[numLamps] {};
};
} // namespace pe
