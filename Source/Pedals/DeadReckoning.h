#pragma once

#include "DewPointParts.h"

#include <atomic>

namespace pe
{
namespace reckoning
{
using dewpoint::Chance;
using dewpoint::Filter;
using dewpoint::Glide;
using dewpoint::Line;
using dewpoint::shareIn;
using dewpoint::shareOf;
using dewpoint::sine;

/** The last minute, at about 22 kHz, and where the pick strokes in it are. Pieces of it come back: slower, later, sometimes backwards. */
class Memory
{
public:
    static constexpr int voices = 5, strokesKept = 256;
    static constexpr double minute = 64.0;

    void prepare (double sampleRate)
    {
        rate = sampleRate;
        step = juce::jmax (1, juce::roundToInt (rate / 22050.0));
        tapeRate = rate / step;
        tape.allocate (minute * tapeRate);
        for (auto* f : { &in1, &in2 }) f->set (8200.0, 0.7, rate);
        out.set (7600.0, 0.7, rate);
        reset();
    }
    void reset() noexcept
    {
        tape.clear();
        for (auto* f : { &in1, &in2, &out }) f->reset();
        for (auto& v : all) v = {};
        written = strokes = 0;
        wait = 0;
        chance = Chance (1998);
    }

    void write (float x) noexcept
    {
        x = in2.lowOf (in1.lowOf (x));
        if (++wait < step) return;
        wait = 0;
        tape.write (x);
        ++written;
    }
    void markStroke() noexcept { stroke[(size_t) (strokes++ % strokesKept)] = written; }

    /** Something comes back. reach: how many seconds ago it may be; false if there's nothing yet, or nobody free. */
    bool recall (double reach, double speed, bool backwards, double seconds, float loud) noexcept
    {
        const auto length = seconds * speed * tapeRate; // of tape
        const auto oldest = juce::jmax ((juce::int64) 0, written - (juce::int64) (juce::jmin (reach, minute - 8.0) * tapeRate));
        std::array<juce::int64, strokesKept> fits;
        int count = 0;
        for (auto i = juce::jmax ((juce::int64) 0, strokes - strokesKept); i < strokes; ++i)
            if (const auto s = stroke[(size_t) (i % strokesKept)]; s >= oldest && s + (juce::int64) length < written - (juce::int64) (0.6 * tapeRate))
                fits[(size_t) count++] = s;
        const auto free = std::find_if (all.begin(), all.end(), [] (const Voice& v) { return v.left <= 0; });
        if (count == 0 || free == all.end())
            return false;
        const auto from = fits[(size_t) juce::jmin (count - 1, (int) (chance.next() * (float) count))];
        *free = {};
        free->at = backwards ? (double) from + length : (double) from - 0.02 * tapeRate;
        free->turn = backwards ? -1.0 : 1.0;
        free->length = free->left = (int) (seconds * rate);
        free->loud = loud;
        lastAge = (float) ((double) (written - from) / tapeRate);
        return true;
    }

    float run (double speed) noexcept
    {
        auto sum = 0.0f;
        for (auto& v : all)
        {
            if (v.left <= 0) continue;
            const auto done = (float) (v.length - v.left) / (float) rate, rest = (float) v.left / (float) rate;
            const auto in = juce::jmin (1.0f, done / 0.12f), away = juce::jmin (1.0f, rest / 0.7f);
            v.size = in * in * (3.0f - 2.0f * in) * away * away * (3.0f - 2.0f * away);
            const auto late = (double) (written - 1) - v.at;
            if (late >= 1.0 && late < (double) tape.mask - 4.0)
                sum += v.loud * v.size * tape.read ((float) late);
            v.at += v.turn * speed / step;
            if (--v.left <= 0) v.size = 0.0f;
        }
        return out.lowOf (sum);
    }
    float sizeOf (int voice) const noexcept { return all[(size_t) voice].size; }
    int busy() const noexcept { return (int) std::count_if (all.begin(), all.end(), [] (const Voice& v) { return v.left > 0; }); }
    void letGo() noexcept { for (auto& v : all) v.left = juce::jmin (v.left, (int) (0.7 * rate)); }

    float lastAge = 0.0f; // of what came back last, in seconds
    Chance chance { 1998 };

private:
    struct Voice { double at = 0.0, turn = 1.0; int length = 1, left = 0; float loud = 0.0f, size = 0.0f; };
    double rate = 44100.0, tapeRate = 22050.0;
    int step = 2, wait = 0;
    juce::int64 written = 0, strokes = 0;
    Line tape;
    Filter in1, in2, out;
    std::array<juce::int64, strokesKept> stroke {};
    std::array<Voice, voices> all;
};

/** The same note, a little wrong: two heads on a short loop of tape that runs too slowly. */
class Detune
{
public:
    void prepare (double sampleRate) { window = (float) (0.058 * sampleRate); line.allocate (window + 16.0); reset(); }
    void reset() noexcept { line.clear(); turn = 0.0f; }
    float run (float x, float ratio) noexcept
    {
        line.write (x);
        turn += (1.0f - ratio) / window;
        turn -= std::floor (turn);
        const auto other = turn < 0.5f ? turn + 0.5f : turn - 0.5f;
        const auto a = 0.5f - 0.5f * sine (turn < 0.75f ? turn + 0.25f : turn - 0.75f);
        return a * line.read (1.0f + turn * window) + (1.0f - a) * line.read (1.0f + other * window);
    }
private:
    Line line;
    float window = 2500.0f, turn = 0.0f;
};

/** Saves the sound again, and again, the way a picture gets when it has been passed around for years: what's quiet beside something
    loud is thrown away, what's left is rounded off, and some of it sticks from one moment to the next. */
class Resaver
{
public:
    void prepare (double sampleRate)
    {
        rate = sampleRate;
        const int order = rate < 60000.0 ? 10 : rate < 120000.0 ? 11 : 12;
        size = 1 << order;
        fft = std::make_unique<juce::dsp::FFT> (order);
        window.resize ((size_t) size);
        for (int i = 0; i < size; ++i) window[(size_t) i] = (float) std::sin (juce::MathConstants<double>::pi * (i + 0.5) / size);
        work.assign ((size_t) (2 * size), 0.0f);
        for (auto& s : sides) { s.in.assign ((size_t) size, 0.0f); s.out.assign ((size_t) size, 0.0f); s.held.assign ((size_t) (size / 2 + 1), 0.0f); }
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : sides) for (auto* v : { &s.in, &s.out, &s.held }) std::fill (v->begin(), v->end(), 0.0f);
        at = 0;
        chance = Chance (404);
    }
    void run (float& left, float& right, float saves) noexcept
    {
        const auto i = (size_t) at, half = (size_t) (size / 2);
        for (auto [x, s] : { std::pair { &left, &sides[0] }, { &right, &sides[1] } })
        {
            s->in[half + i] = *x;
            *x = s->out[i];
        }
        if (++at < size / 2) return;
        at = 0;
        const auto seed = chance.seed;
        for (auto& s : sides)
        {
            chance.seed = seed; // (both sides lose the same things, or the picture falls apart)
            save (s, saves);
        }
    }

private:
    struct Side { std::vector<float> in, out, held; };
    void save (Side& s, float q) noexcept
    {
        const auto half = size / 2;
        for (int i = 0; i < size; ++i) work[(size_t) i] = s.in[(size_t) i] * window[(size_t) i];
        std::fill (work.begin() + size, work.end(), 0.0f);
        fft->performRealOnlyForwardTransform (work.data(), true);
        if (q > 0.001f)
        {
            const auto top = (int) (15000.0 * std::pow (2300.0 / 15000.0, (double) q) / rate * size);
            const auto least = 0.006f * std::pow (75.0f, q), round = 1.4f * q; // in octaves of loudness
            for (int from = 0, to = 4; from <= half; from = to, to += juce::jmax (4, to / 3))
            {
                const auto end = juce::jmin (to, half + 1);
                auto peak = 0.0f;
                for (int b = from; b < end; ++b) peak = juce::jmax (peak, std::hypot (work[(size_t) (2 * b)], work[(size_t) (2 * b + 1)]));
                for (int b = from; b < end; ++b)
                {
                    auto& re = work[(size_t) (2 * b)];
                    auto& im = work[(size_t) (2 * b + 1)];
                    const auto was = std::hypot (re, im);
                    auto now = was < least * peak || b > top ? 0.0f : was;
                    if (now > 1.0e-7f && round > 0.02f) now = std::exp2 (round * std::round (std::log2 (now) / round));
                    if (chance.next() < 0.62f * q) now = juce::jmin (s.held[(size_t) b], 2.0f * peak);
                    s.held[(size_t) b] = now;
                    const auto g = was > 1.0e-7f ? now / was : 0.0f;
                    re *= g, im *= g;
                }
            }
        }
        for (int b = 1; b < half; ++b) work[(size_t) (2 * (size - b))] = work[(size_t) (2 * b)], work[(size_t) (2 * (size - b) + 1)] = -work[(size_t) (2 * b + 1)];
        fft->performRealOnlyInverseTransform (work.data());
        for (int i = 0; i < half; ++i)
        {
            s.out[(size_t) i] = s.out[(size_t) (half + i)] + work[(size_t) i] * window[(size_t) i];
            s.out[(size_t) (half + i)] = work[(size_t) (half + i)] * window[(size_t) (half + i)];
            s.in[(size_t) i] = s.in[(size_t) (half + i)];
        }
    }
    double rate = 44100.0;
    int size = 1024, at = 0;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, work;
    std::array<Side, 2> sides;
    Chance chance { 404 };
};
} // namespace reckoning

/** Dead Reckoning: Jonah Audio's own pedal, the bad dream of Dew Point. The style is called weirdcore: snapshots of empty places from an
    old digital camera, saved too often, that you seem to remember. (Dead reckoning is finding your way with nothing to go by but
    how long you've been travelling, and in which direction.)

        guitar ---------------------------------------------------------------------------.
             \-> Wrong (a little flat, and wandering) --.                                  |
              \-> the last minute -> Remember, Slow ----+-> Distance -> the place -> Resaves -> Lights -> Mix -> Turn -> Level

    The dry guitar isn't held up. What's behind it comes a few hundredths of a second late, as from another room. */
class DeadReckoning final : public Pedal
{
public:
    enum Knob { remember, slow, wrong, distance, resaves, lights_, mix, volume, place, leave, turn, numKnobs };
    enum Place { field, hallway, pool, mall, numPlaces };

    static float volumeDb (float v) { return 36.0f * v - 24.0f; }
    static float speedOf (float v) { return std::exp2 (-1.0f * v); }
    static float centsOf (float v) { return 100.0f * v * v; }

    static PedalInfo makeInfo()
    {
        const auto ten = [] (float v) { return juce::String (10.0f * v, 1); };
        const auto held = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        std::vector<KnobSpec> knobs {
            { "Remember", 0.50f, ten },
            { "Slow",     0.42f, [] (float v) { return juce::String (juce::roundToInt (100.0f * speedOf (v))) + "%"; } },
            { "Wrong",    0.40f, [] (float v) { return v < 0.02f ? juce::String ("right") : "-" + juce::String (juce::roundToInt (centsOf (v))) + " cents"; } },
            { "Distance", 0.35f, ten },
            { "Resaves",  0.30f, [] (float v) { return juce::String (juce::roundToInt (std::pow (1000.0f, v))) + "x"; } },
            { "Lights",   0.15f, ten },
            { "Mix",      0.50f, [] (float v) { return v < 0.005f ? juce::String ("here") : v > 0.995f ? juce::String ("there") : std::abs (v - 0.5f) < 0.005f ? juce::String ("both") : juce::String (juce::roundToInt (100.0f * v)) + "%"; } },
            { "Level",    24.0f / 36.0f, [] (float v) { const auto db = volumeDb (v); return (db > 0.05f ? "+" : "") + juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) + " dB"; } },
            { "Place",    0.0f, [] (float v) { return juce::String (placeNames[(size_t) rotaryIndex (v, numPlaces)]); } },
            { "Leave",    0.0f, held },
            { "Turn",     0.0f, held },
        };
        for (const auto* name : placeNames) knobs[place].rotaryNames.push_back (name);
        for (const auto k : { leave, turn }) knobs[(size_t) k].isFootswitch = knobs[(size_t) k].isMomentary = true;
        return withHelp ({ "deadreckoning", "Dead Reckoning", "Jonah Audio", juce::Colour (0xffc3c1b8), juce::Colours::black, std::move (knobs), "Weirdcore" }, {
            "pieces of what you played up to a minute ago come back. Further up they come more often, and from longer ago. It needs a few seconds before it has something to remember.",
            "how slowly the memories play. 50% is an octave down, and twice as long.",
            "what comes from the other room is a little flat, and doesn't hold still. You aren't.",
            "how far away the other room is. The walls get thicker.",
            "how many times it has been saved, like a picture that gets passed around. Details go missing.",
            "the tube lights. They hum, and they aren't working properly.",
            "fully left is only your guitar, here. Fully right is only the other room. In the middle you get all of both.",
            "how loud it comes out.",
            "where you are. A field with one far echo, a hallway that flutters, a tiled pool that rings, or a mall after closing time.",
            "the door closes behind you for as long as you hold it. The guitar is gone. What it remembers is right beside you, and plays backwards.",
            "don't turn round. While you hold it, everything slows down and sinks.",
        });
    }

    void prepare (double newRate, int, int channels) override
    {
        rate = newRate;
        numCh = juce::jlimit (1, 2, channels);
        controlStep = juce::jmax (8, juce::roundToInt (rate / 1500.0));
        memory.prepare (rate);
        detune.prepare (rate);
        resaver.prepare (rate);
        air.prepare (rate);
        for (size_t s = 0; s < 2; ++s)
        {
            flutter[s].allocate (0.05 * rate);
            slap[s].allocate (0.6 * rate);
            past[s].allocate (8.0 * rate);
        }
        pickLowShare = shareOf (900.0, rate);
        fastUp = shareIn (0.0004, rate), fastDown = shareIn (0.014, rate), slowly = shareIn (0.05, rate);
        slapShare = shareOf (2400.0, rate);
        ready = true;
        reset();
    }

    void reset() override
    {
        memory.reset(), detune.reset(), resaver.reset(), air.reset();
        for (auto* f : { &wall1, &wall2, &boom, &roomLow[0], &roomLow[1], &roomHigh[0], &roomHigh[1] }) f->reset();
        for (size_t s = 0; s < 2; ++s) flutter[s].clear(), slap[s].clear(), past[s].clear(), slapLow[s] = 0.0f;
        pickLow = fast = slowEnv = loudness = awake = 0.0f;
        sincePick = 1 << 29;
        untilRecall = 0;
        wander = wanderTo = 0.0f;
        flick = flickTo = 1.0f;
        untilFlick = 0;
        hum = 0.0f;
        speed = 1.0, lag = 0.0, fade = 0.0f;
        wasTurning = wasGone = false;
        chance = Chance (31);
        untilControl = 0;
        fresh = true;
        for (auto& l : shown) l.store (0.0f, std::memory_order_relaxed);
    }
    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (! ready) return;
        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels()), samples = block.getNumSamples();
        std::array<float*, 2> io { block.getChannelPointer (0), channels > 1 ? block.getChannelPointer (1) : nullptr };
        auto power = 0.0f;
        for (size_t i = 0; i < samples; ++i)
        {
            if (--untilControl < 0) { control (knobs); untilControl = controlStep - 1; }
            const auto left = io[0][i], right = io[1] != nullptr ? io[1][i] : left, played = 0.5f * (left + right);
            hearPick (played);
            memory.write (played);

            // the other room, through the wall
            const auto gone = away.next(), near = gNear.next(), told = gMemory.next();
            const auto ratio = flat.next();
            auto x = detune.run (played, ratio) * near * (1.0f - 0.72f * gone);
            const auto past1 = memory.run ((double) (pace.next() * ratio)) * told;
            x += past1 * (1.0f - gone);
            x = wall2.lowOf (wall1.lowOf (x));
            x += gBoom.next() * boom.bandOf (x);

            // the place
            std::array<float, 2> room {}, echo;
            const auto close = 1.4f * gone * past1, sent = x + close;
            const auto r = gRoom.next(), f = gFlutter.next(), fb = keep.next(), sl = gSlap.next();
            air.run (roomIn.next() * sent, roomIn.now * 0.94f * sent, room[0], room[1]);
            for (size_t s = 0; s < 2; ++s)
            {
                const auto ping = flutter[s].back ((int) ((s == 0 ? 0.0231 : 0.0287) * rate));
                flutter[s].write (sent + fb * ping);
                const auto far = slap[s].back ((int) ((s == 0 ? 0.341 : 0.447) * rate));
                slapLow[s] += (far - slapLow[s]) * slapShare;
                slap[s].write (sent + 0.30f * slapLow[s]);
                echo[s] = f * ping + sl * slapLow[s];
                room[s] = roomHigh[s].highOf (roomLow[s].lowOf (r * room[s] + echo[s]));
            }
            // the door is on the left
            const auto d = door.next();
            auto l = x * d + close + room[0], q = x * (2.0f - d) * 0.8f + close + room[1];
            const auto saves = gSaves.next();
            resaver.run (l, q, saves);

            // the lights
            flick += (flickTo - flick) * 0.004f * (float) (44100.0 / rate);
            hum += (float) (120.0 / rate);
            hum -= std::floor (hum);
            const auto buzz = gHum.next() * awake * flick * (sine (hum) + 0.6f * sine (wrap (3.0f * hum)) + 0.45f * sine (wrap (5.0f * hum)) + 0.3f * sine (wrap (9.0f * hum)) + 0.2f * sine (wrap (17.0f * hum)));
            awake = std::abs (played) > 0.001f ? 1.0f : awake * sleep;
            const auto lit = 1.0f - dim.next() * (1.0f - flick), there = gThere.next(), here = gHere.next() * (1.0f - gone);
            std::array<float, 2> out { here * left + there * gently (l * lit + buzz), here * right + there * gently (q * lit + 0.8f * buzz) };
            sink (out);

            const auto v = gVolume.next();
            if (io[1] != nullptr) io[0][i] = v * out[0], io[1][i] = v * out[1];
            else io[0][i] = 0.5f * v * (out[0] + out[1]);
            power += io[0][i] * io[0][i];
        }
        if (samples > 0) loudness += (power / (float) samples - loudness) * (float) (1.0 - std::exp (-(double) samples / (0.05 * rate)));
        shown[sounding].store (std::sqrt (loudness), std::memory_order_relaxed);
        shown[flicker].store (1.0f - dim.now * (1.0f - flick), std::memory_order_relaxed);
        shown[ago].store (memory.lastAge, std::memory_order_relaxed);
        shown[sinking].store ((float) speed, std::memory_order_relaxed);
        for (int m = 0; m < reckoning::Memory::voices; ++m) shown[(size_t) (memories + m)].store (memory.sizeOf (m), std::memory_order_relaxed);
    }

    /** sinking: how fast everything runs (1 = as always); ago: how old the last memory was, in seconds; memories: how much there is of each. */
    enum Light { sounding, flicker, ago, sinking, memories, numLights = memories + reckoning::Memory::voices };
    float light (int i) const override { return juce::isPositiveAndBelow (i, (int) numLights) ? shown[(size_t) i].load (std::memory_order_relaxed) : 0.0f; }

private:
    using Glide = reckoning::Glide;
    using Chance = reckoning::Chance;
    static float shareIn (double s, double r) noexcept { return dewpoint::shareIn (s, r); }
    static float shareOf (double h, double r) noexcept { return dewpoint::shareOf (h, r); }
    static float sine (float x) noexcept { return dewpoint::sine (x); }
    static float wrap (float x) noexcept { return x - std::floor (x); }
    static constexpr std::array<const char*, (size_t) numPlaces> placeNames { "Field", "Hallway", "Pool", "Mall" };
    struct Room { float seconds, gain, flutter, keep, slap; double low, high; };
    static constexpr std::array<Room, (size_t) numPlaces> rooms { {
        { 1.2f, 0.16f, 0.00f, 0.00f, 0.85f, 7000.0, 160.0 },
        { 1.7f, 0.40f, 0.34f, 0.82f, 0.00f, 5200.0, 180.0 },
        { 6.5f, 0.92f, 0.12f, 0.70f, 0.00f, 15000.0, 240.0 },
        { 4.6f, 0.95f, 0.00f, 0.00f, 0.34f, 2600.0, 260.0 } } };

    static float gently (float x) noexcept
    {
        const auto size = std::abs (x);
        return size < 0.8f ? x : std::copysign (0.8f + 0.6f * std::tanh ((size - 0.8f) / 0.6f), x);
    }

    void hearPick (float x) noexcept
    {
        pickLow += (x - pickLow) * pickLowShare;
        const auto size = std::abs (x - pickLow) + 0.3f * std::abs (x);
        fast += (size - fast) * (size > fast ? fastUp : fastDown);
        slowEnv += (fast - slowEnv) * slowly;
        sincePick = juce::jmin (sincePick + 1, 1 << 29);
        if (fast > 1.75f * slowEnv + 0.004f && sincePick > (int) (0.09 * rate))
        {
            sincePick = 0;
            memory.markStroke();
        }
    }

    /** Turn: time runs slower and slower. Letting go is like waking up. */
    void sink (std::array<float, 2>& out) noexcept
    {
        for (size_t s = 0; s < 2; ++s) past[s].write (out[s]);
        if (isTurning && ! wasTurning) speed = 1.0, lag = 0.0, fade = 0.0f;
        if (! isTurning && wasTurning) fade = 1.0f;
        wasTurning = isTurning;
        if (isTurning)
        {
            speed += (0.30 - speed) * sinkShare;
            lag += 1.0 - speed;
            if (lag > (double) past[0].mask - 16.0 || lag > 8.0 * rate) lag = 8.0 * rate - 8.0; // it can't get further behind than this
            fade = juce::jmin (1.0f, fade + wake);
        }
        else if (fade > 0.0f)
        {
            lag += 1.0 - speed;
            fade = juce::jmax (0.0f, fade - wake);
            if (fade <= 0.0f) speed = 1.0, lag = 0.0;
        }
        if (fade <= 0.0f || (isTurning && lag <= 0.0)) return;
        const auto at = 1.0f + (float) lag;
        for (size_t s = 0; s < 2; ++s) out[s] += fade * (past[s].read (at) - out[s]);
    }

    void control (const KnobValues& k) noexcept
    {
        const auto step = controlStep / rate;
        const auto towards = [&] (Knob knob, float wanted)
        {
            auto& v = smoothed[(size_t) knob];
            v += (wanted - v) * (fresh ? 1.0f : (float) (1.0 - std::exp (-step / ((moving >> knob & 1u) != 0 ? 0.003 : 0.022))));
            return v;
        };
        const auto aim = [&] (Glide& g, float to) { if (fresh) g.jump (to); g.aim (to, controlStep); };
        const auto re = towards (remember, k[remember]), sp = towards (slow, k[slow]), wr = towards (wrong, k[wrong]), di = towards (distance, k[distance]),
                   sa = towards (resaves, k[resaves]), li = towards (lights_, k[lights_]), m = towards (mix, k[mix]), db = towards (volume, volumeDb (k[volume]));
        const auto& to = rooms[(size_t) rotaryIndex (k[place], numPlaces)];

        // it never quite holds its pitch
        if (chance.next() < 0.9f * (float) step) wanderTo = chance.between (-1.0f, 1.0f);
        wander += (wanderTo - wander) * shareIn (0.55, 1.0 / step);
        aim (flat, std::exp2 (-(centsOf (wr) + 22.0f * wr * wander) / 1200.0f));
        aim (pace, speedOf (sp));
        aim (gNear, 0.55f);
        aim (gMemory, re < 0.004f ? 0.0f : 0.48f * std::pow (2.0f * re, 0.7f));
        const auto wallHz = 13000.0 * std::pow (420.0 / 13000.0, std::pow ((double) di, 0.8));
        wall1.set (wallHz, 0.6, rate), wall2.set (1.3 * wallHz, 0.8, rate), boom.set (165.0, 1.1, rate);
        aim (gBoom, 0.9f * di);
        aim (door, 1.0f + 0.55f * di);
        aim (roomIn, 0.8f + 0.9f * di);

        const auto place_ = fresh ? 1.0f : shareIn (0.09, 1.0 / step);
        const auto glide = [&] (float& v, float want) { v += (want - v) * place_; return v; };
        aim (gRoom, glide (now[0], to.gain));
        aim (gFlutter, glide (now[1], to.flutter));
        aim (keep, glide (now[2], to.keep));
        aim (gSlap, glide (now[3], to.slap));
        air.set (glide (now[4], to.seconds)), air.drifts (controlStep);
        for (size_t s = 0; s < 2; ++s) roomLow[s].set ((double) glide (tone[0], (float) to.low), 0.7, rate), roomHigh[s].set ((double) glide (tone[1], (float) to.high), 0.7, rate);

        aim (gSaves, sa);
        aim (gHum, 0.030f * li * li);
        aim (dim, juce::jmin (1.0f, 1.25f * li));
        sleep = (float) std::exp (-1.0 / (0.9 * rate));
        if (--untilFlick <= 0) // a tube that goes off, stutters, and is all right again for a while
        {
            const bool isDark = flickTo < 0.5f;
            flickTo = isDark ? 1.0f : chance.between (0.0f, 0.35f);
            const auto stutters = chance.next() < 0.68f;
            const auto seconds = isDark ? (stutters ? chance.between (0.03f, 0.16f) : chance.between (0.7f, 4.5f) * (1.25f - li)) : chance.between (0.03f, 0.15f);
            untilFlick = juce::jmax (1, (int) (seconds / step));
        }
        aim (gHere, juce::jmin (1.0f, 2.0f - 2.0f * m));
        aim (gThere, juce::jmin (1.0f, 2.0f * m));
        aim (gVolume, std::pow (10.0f, 0.05f * db));

        const bool gone = k[leave] >= 0.5f;
        if (fresh) away.jump (gone ? 1.0f : 0.0f), goneNow = away.now;
        goneNow += ((gone ? 1.0f : 0.0f) - goneNow) * shareIn (gone ? 0.02 : 0.05, 1.0 / step);
        if (goneNow < 0.0005f) goneNow = 0.0f;
        aim (away, goneNow);
        if (std::exchange (wasGone, gone) != gone) memory.letGo(), untilRecall = 0;
        isTurning = k[turn] >= 0.5f;
        sinkShare = 1.0 - std::exp (-1.0 / (0.9 * rate));
        wake = (float) (1.0 / (0.03 * rate));
        fresh = false;

        // Does anything come to mind? Only while somebody plays, and for a quarter of a minute after.
        untilRecall -= controlStep;
        if (untilRecall <= 0)
        {
            untilRecall = (int) (0.1 * rate);
            const bool isAwake = sincePick < (int) (14.0 * rate);
            if (isAwake && (gone || re > 0.004f))
            {
                const auto seconds = gone ? chance.between (1.0f, 2.4f) : chance.between (1.8f, 5.0f);
                const bool backwards = gone || chance.next() < 0.45f * re * re;
                if (memory.busy() < (gone ? 3 : 1 + juce::roundToInt (3.2f * re)) && memory.recall (6.0 + 50.0 * re, (double) speedOf (sp), backwards, seconds, chance.between (0.6f, 1.0f)))
                    untilRecall = (int) ((gone ? 0.35 : (double) (chance.between (0.7f, 1.3f) * (4.2f - 3.4f * re))) * rate);
            }
        }
    }

    double rate = 44100.0;
    int numCh = 2, controlStep = 32, untilControl = 0;
    bool ready = false, fresh = true;
    std::uint64_t moving = 0;
    std::array<float, (size_t) numKnobs> smoothed {};
    reckoning::Memory memory;
    reckoning::Detune detune;
    reckoning::Resaver resaver;
    dewpoint::Air air;
    dewpoint::Filter wall1, wall2, boom;
    std::array<dewpoint::Filter, 2> roomLow, roomHigh;
    std::array<dewpoint::Line, 2> flutter, slap, past;
    std::array<float, 2> slapLow {}, tone { 7000.0f, 160.0f };
    std::array<float, 5> now {};
    Glide away, gNear, gMemory, flat, pace, gBoom, door, roomIn, gRoom, gFlutter, keep, gSlap, gSaves, gHum, dim, gHere, gThere, gVolume;
    float pickLow = 0.0f, fast = 0.0f, slowEnv = 0.0f, pickLowShare = 0.0f, fastUp = 0.0f, fastDown = 0.0f, slowly = 0.0f, slapShare = 0.0f;
    float wander = 0.0f, wanderTo = 0.0f, flick = 1.0f, flickTo = 1.0f, hum = 0.0f, awake = 0.0f, sleep = 0.0f, loudness = 0.0f, goneNow = 0.0f, fade = 0.0f, wake = 0.001f;
    double speed = 1.0, lag = 0.0, sinkShare = 0.0;
    int sincePick = 1 << 29, untilRecall = 0, untilFlick = 0;
    bool wasGone = false, isTurning = false, wasTurning = false;
    Chance chance { 31 };
    std::array<std::atomic<float>, (size_t) numLights> shown {};
};
} // namespace pe
