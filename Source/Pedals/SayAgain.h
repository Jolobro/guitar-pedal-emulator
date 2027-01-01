#pragma once

#include "DewPointParts.h"

#include <atomic>

namespace pe
{
namespace sayagain
{
using dewpoint::Chance;
using dewpoint::Glide;
using dewpoint::Line;
using dewpoint::shareIn;
using dewpoint::shareOf;

/** What a save does to a block of sound, worked out from the knobs. */
struct Recipe
{
    float least = 0.0f;  // what's quieter than this share of the loudest thing near it is thrown away
    float floor = 0.0f;  // the same against the loudest thing in the whole block
    float round = 0.0f;  // the loudness of the rest is rounded to steps of so many octaves
    float stick = 0.0f;  // how likely a frequency is to keep the loudness it had
    float hang = 0.0f;   // how long what has stuck stays when there's nothing under it any more, 0 .. 1
    double top = 20000.0; // Hz
    float ghost = 0.0f;  // 0 = what was kept, 1 = what was thrown away
    float saves = 0.0f;  // 0 .. 1
    float lean = 0.0f;   // how far each frequency leans to one side, when the sides are saved apart
    float lose = 0.0f;   // how likely a whole group of frequencies is to go missing for a moment (only the echoes do that)
    bool doesNothing() const noexcept { return least <= 0.0f && floor <= 0.0f && round <= 0.02f && stick <= 0.0f && top > 17900.0 && ghost <= 0.0f; }

    /** saves: 0 .. 1. The others are ingredients: 0 = as much as the saves ask for, -1 = none of it, 1 = far too much. */
    static Recipe from (float saves, float holes, float steps, float sticks, float treble, float ghost) noexcept
    {
        const auto q = saves;
        Recipe r;
        // these four lines are Dead Reckoning's Resaves, which the user loves. Don't retune them.
        r.top = 15000.0 * std::pow (2300.0 / 15000.0, (double) q);
        r.least = 0.006f * std::pow (75.0f, q);
        r.round = 1.4f * q;
        r.stick = 0.62f * q;
        const bool isFirst = q <= 0.001f; // nobody has saved it yet
        if (isFirst) r.top = 18000.0, r.least = 0.0f;

        if (holes < 0.0f) r.least *= juce::square (1.0f + holes);
        else r.least += (0.97f - r.least) * std::pow (holes, 1.6f), r.floor = 0.42f * std::pow (holes, 2.6f);
        r.round = steps < 0.0f ? r.round * (1.0f + steps) : r.round + 2.6f * steps;
        r.stick = sticks < 0.0f ? r.stick * (1.0f + sticks) : r.stick + (0.97f - r.stick) * std::pow (sticks, 0.7f);
        r.hang = juce::jmax (0.0f, sticks);
        r.top = treble < 0.0f ? r.top * std::pow (450.0 / r.top, (double) -treble) : r.top * std::pow (18000.0 / r.top, (double) treble);
        r.ghost = ghost;
        r.saves = q;
        r.lean = 0.85f * juce::jmin (1.0f, 1.5f * q);
        return r;
    }
};

/** Saves sound in blocks that overlap by half, as MP3 does. With the plain recipe, in medium blocks, it's the one in Dead Reckoning. */
class Saver
{
public:
    void prepare (double sampleRate, int order)
    {
        rate = sampleRate;
        size = 1 << order;
        fft = std::make_unique<juce::dsp::FFT> (order);
        window.resize ((size_t) size);
        for (int i = 0; i < size; ++i) window[(size_t) i] = (float) std::sin (juce::MathConstants<double>::pi * (i + 0.5) / size);
        work.assign ((size_t) (2 * size), 0.0f);
        const auto bins = (size_t) (size / 2 + 1);
        gains.assign (bins, 1.0f);
        peaks.assign (bins, 0.0f);
        for (auto& s : sides)
        {
            s.in.assign ((size_t) size, 0.0f);
            s.out.assign ((size_t) size, 0.0f);
            for (auto* v : { &s.held, &s.angle, &s.turn }) v->assign (bins, 0.0f);
        }
        // the neighbourhoods are as wide, in Hz, whatever the size of the blocks
        const auto medium = rate < 60000.0 ? 10 : rate < 120000.0 ? 11 : 12;
        firstBand = juce::jmax (1, (int) std::round (4.0 * std::exp2 (order - medium)));
        groupOf.assign (bins, 0);
        groups.clear();
        for (int from = 0, to = firstBand; from < (int) bins; from = to, to += juce::jmax (firstBand, to / 8))
        {
            for (int b = from; b < juce::jmin (to, (int) bins); ++b) groupOf[(size_t) b] = (int) groups.size();
            groups.emplace_back().most = juce::jlimit (0.25f, 1.0f, (float) (0.5 * (from + to) * rate / size / 450.0)); // (the lows stay near the middle)
        }
        const auto hop = 0.5 * size / rate;
        often = (float) juce::jmin (1.0, hop / 0.25), quickly = (float) (1.0 - std::exp (-hop / 0.03));
        reset();
    }
    void reset() noexcept
    {
        for (auto& s : sides)
        {
            for (auto* v : { &s.in, &s.out, &s.held, &s.angle, &s.turn }) std::fill (v->begin(), v->end(), 0.0f);
            s.lost = 1.0f;
            s.grown = 1.0f;
        }
        at = 0;
        sincePick = 1000;
        kept = 1.0f;
        chance = Chance (404);
        leans = Chance (808);
        for (auto& g : groups) g.to = g.now = 0.0f, g.thereTo = g.there = 1.0f;
    }
    /** How late the sound comes out, in samples. */
    int getLate() const noexcept { return size; }
    /** From here on the same accidents happen in the same order, so that a part comes out the same way each time it's played. */
    void startOver() noexcept { chance = Chance (404); leans = Chance (808); sincePick = 0; }

    void run (float& left, float& right, const Recipe& recipe, bool apart) noexcept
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
        if (apart)
            for (auto& g : groups)
            {
                if (sincePick == 0 || leans.next() < often) { const auto x = 2.0f * leans.next() - 1.0f; g.to = g.most * std::copysign (0.5f + 0.5f * std::abs (x), x); }
                g.now += (g.to - g.now) * (sincePick == 0 ? 1.0f : quickly);
            }
        if (recipe.lose > 0.0f)
            for (auto& g : groups)
            {
                if (leans.next() < often) g.thereTo = leans.next() < recipe.lose ? 0.0f : 1.0f;
                g.there += (g.thereTo - g.there) * quickly;
            }
        save (sides[0], recipe, apart ? recipe.lean : 0.0f);
        if (! apart) chance.seed = seed;
        save (sides[1], recipe, apart ? -recipe.lean : 0.0f);
        sincePick = juce::jmin (sincePick + 1, 1000);
    }

    float kept = 1.0f;                                       // the share of what was there that's still there
    float grownBy (int side) const noexcept { return sides[(size_t) side].grown; } // how much louder the last block came out than it went in

private:
    struct Side { std::vector<float> in, out, held, angle, turn; float lost = 1.0f, grown = 1.0f; };

    /** How much of something was lost. (What was only rounded off a little is still there, so it's no ghost.) */
    static float goneOf (float gain) noexcept { const auto lost = juce::jlimit (0.0f, 1.0f, 1.0f - gain); return lost * lost * lost; }

    void save (Side& s, const Recipe& r, float lean) noexcept
    {
        const auto half = size / 2;
        for (int i = 0; i < size; ++i) work[(size_t) i] = s.in[(size_t) i] * window[(size_t) i];
        std::fill (work.begin() + size, work.end(), 0.0f);
        fft->performRealOnlyForwardTransform (work.data(), true);
        if (r.doesNothing()) kept = 1.0f, s.grown = 1.0f;
        else throwAway (s, r, lean);
        for (int b = 1; b < half; ++b) work[(size_t) (2 * (size - b))] = work[(size_t) (2 * b)], work[(size_t) (2 * (size - b) + 1)] = -work[(size_t) (2 * b + 1)];
        fft->performRealOnlyInverseTransform (work.data());
        for (int i = 0; i < half; ++i)
        {
            s.out[(size_t) i] = s.out[(size_t) (half + i)] + work[(size_t) i] * window[(size_t) i];
            s.out[(size_t) (half + i)] = work[(size_t) (half + i)] * window[(size_t) (half + i)];
            s.in[(size_t) i] = s.in[(size_t) (half + i)];
        }
    }

    void throwAway (Side& s, const Recipe& r, float lean) noexcept
    {
        const auto half = size / 2;
        const auto top = (int) (r.top / rate * size), audible = (int) (18000.0 / rate * size);
        auto loudest = 0.0f;
        for (int b = 0; b <= half; ++b)
        {
            peaks[(size_t) b] = std::hypot (work[(size_t) (2 * b)], work[(size_t) (2 * b + 1)]); // (its own size, for now)
            loudest = juce::jmax (loudest, peaks[(size_t) b]);
        }
        const auto hangs = r.hang > 0.001f ? std::pow (0.55f + 0.447f * r.hang, std::exp2 ((float) size * 44100.0f / (1024.0f * (float) rate) - 1.0f)) : 0.0f;
        const bool isNew = r.hang > 0.001f && sincePick < 2; // a new note gets in, and then it's stuck
        auto was2 = 1.0e-12f, now2 = 1.0e-12f, gone2 = 1.0e-12f; // (squares: how loud it was, is, and what's missing)
        int there = 0, left = 0;
        for (int from = 0, to = firstBand; from <= half; from = to, to += juce::jmax (firstBand, to / 3))
        {
            const auto end = juce::jmin (to, half + 1);
            auto peak = 0.0f;
            for (int b = from; b < end; ++b) peak = juce::jmax (peak, peaks[(size_t) b]);
            for (int b = from; b < end; ++b)
            {
                const auto i = (size_t) b;
                auto& re = work[2 * i];
                auto& im = work[2 * i + 1];
                const auto was = peaks[i];
                auto now = was < r.least * peak || was < r.floor * loudest || b > top ? 0.0f : was;
                if (now > 1.0e-7f && r.round > 0.02f) now = std::exp2 (r.round * std::round (std::log2 (now) / r.round));
                const bool isStuck = chance.next() < r.stick && ! isNew;
                if (isStuck) now = juce::jmax (juce::jmin (s.held[i], 2.0f * peak), hangs * s.held[i]);
                s.held[i] = now;

                if (b <= audible && was > 1.0e-5f * loudest && was > 1.0e-6f) ++there, left += now > 0.0f ? 1 : 0;
                auto g = was > 1.0e-7f ? now / was : 0.0f;
                if (r.hang > 0.001f)
                {
                    // what hangs on goes on turning at the pace it had
                    if (isStuck && was < 0.3f * now)
                    {
                        s.angle[i] = std::remainder (s.angle[i] + s.turn[i], juce::MathConstants<float>::twoPi);
                        re = was * std::cos (s.angle[i]), im = was * std::sin (s.angle[i]);
                        if (was <= 1.0e-7f) re = now * std::cos (s.angle[i]), im = now * std::sin (s.angle[i]), g = 1.0f;
                    }
                    else if (was > 1.0e-7f)
                    {
                        const auto angle = std::atan2 (im, re);
                        s.turn[i] = angle - s.angle[i];
                        s.angle[i] = angle;
                    }
                }
                const auto gone = goneOf (g);
                was2 += was * was;
                gone2 += juce::square (gone * was);
                gains[i] = g;
            }
        }
        // what was thrown away is quiet: bring it up to where it can be heard
        const auto wanted = juce::jlimit (1.0f, 14.0f, 1.15f * std::sqrt (was2 / gone2));
        s.lost += (wanted - s.lost) * (wanted < s.lost ? 1.0f : 0.25f);
        for (int b = 0; b <= half; ++b)
        {
            const auto i = (size_t) b;
            const auto g = r.ghost <= 0.0f ? gains[i] : (1.0f - r.ghost) * gains[i] + r.ghost * s.lost * goneOf (gains[i]);
            const auto& group = groups[(size_t) groupOf[i]];
            const auto all = (1.0f + lean * group.now) * (r.lose > 0.0f ? group.there : 1.0f) * g; // (what leans away from one side the other gets: in mono nothing changes)
            work[2 * i] *= all;
            work[2 * i + 1] *= all;
            now2 += work[2 * i] * work[2 * i] + work[2 * i + 1] * work[2 * i + 1];
        }
        s.grown = std::sqrt (now2 / was2);
        kept += 0.2f * ((there > 0 ? (float) left / (float) there : 0.0f) - kept);
    }

    double rate = 44100.0;
    int size = 1024, at = 0, firstBand = 4, sincePick = 1000;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::vector<float> window, work, gains, peaks;
    std::array<Side, 2> sides;
    Chance chance { 404 }, leans { 808 };
    /** Frequencies that lean to the same side, and go missing together. */
    struct Group { float most = 1.0f, to = 0.0f, now = 0.0f, thereTo = 1.0f, there = 1.0f; };
    std::vector<Group> groups;
    std::vector<int> groupOf;
    float often = 0.0f, quickly = 1.0f;
};
} // namespace sayagain

/** Say Again: Jonah Audio's own pedal, made out of the one knob on Dead Reckoning that the user loved most, Resaves. ("Say again" is what
    a pilot says when a message came through garbled.)

    It does to a guitar what MP3 does to music and JPEG to a picture, far too often: it cuts the sound into blocks, throws away what's
    quiet beside something loud, rounds off the loudness of the rest, and some of it sticks. Each of those has a knob of its own here.
    Ghost plays what was thrown away. (Ryan Maguire made a whole piece of music out of what "Tom's Diner" loses as an MP3, the song that
    MP3 was tuned with.)

        guitar -> Room -> + -> saved ------------------> Mix -> Level
             \            ^      |                        ^
              \           '- saved once more <- Again     |
               '-> Pick ----------------------------------'

    Blocks take time: in medium ones the sound comes out 23 ms late, and quicker ways of doing it didn't sound like it. So Pick lets the
    start of every note through at once, as far as it was struck hard, and the damage takes over when it gets there. Nothing is remembered for longer than an echo,
    and the accidents start over at every pick stroke: what's played the same comes out the same. */
class SayAgain final : public Pedal
{
public:
    enum Knob { resaves, holes, steps, stick, top, ghost, room, again, pick, mix, volume, blocks, time, sides, resave, numKnobs };
    static constexpr int numBlocks = 5, numTimes = 3;

    static float volumeDb (float v) { return 36.0f * v - 24.0f; }
    /** An ingredient: -1 none, 0 what the recipe asks for, 1 far too much. */
    static float partOf (float v) { const auto t = 2.0f * v - 1.0f, off = (std::abs (t) - 0.03f) / 0.97f; return off <= 0.0f ? 0.0f : std::copysign (juce::jmin (1.0f, off), t); }
    static int timesSaved (float v) { return juce::roundToInt (std::pow (1000.0f, v)); }

    static PedalInfo makeInfo()
    {
        const auto ten = [] (float v) { return juce::String (10.0f * v, 1); };
        const auto part = [] (float v) { const auto p = partOf (v); return p <= -0.995f ? juce::String ("none") : juce::exactlyEqual (p, 0.0f) ? juce::String ("as is") : (p > 0.0f ? "+" : "") + juce::String (10.0f * p, 1); };
        std::vector<KnobSpec> knobs {
            { "Resaves", 0.72f, [] (float v) { return juce::String (timesSaved (v)) + "x"; } },
            { "Holes",   0.50f, part },
            { "Steps",   0.50f, part },
            { "Stick",   0.50f, part },
            { "Top",     0.50f, part },
            { "Ghost",   0.00f, ten },
            { "Room",    0.25f, ten },
            { "Again",   0.00f, ten },
            { "Pick",    0.50f, ten },
            { "Mix",     1.00f, [] (float v) { return v < 0.005f ? juce::String ("guitar") : v > 0.995f ? juce::String ("copy") : std::abs (v - 0.5f) < 0.005f ? juce::String ("both") : juce::String (juce::roundToInt (100.0f * v)) + "%"; } },
            { "Level",   24.0f / 36.0f, [] (float v) { const auto db = volumeDb (v); return (db > 0.05f ? "+" : "") + juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) + " dB"; } },
            { "Blocks",  rotaryValue (2, numBlocks), [] (float v) { return juce::String (blockNames[(size_t) rotaryIndex (v, numBlocks)]); } },
            { "Time",    0.0f, [] (float v) { return juce::String (timeNames[(size_t) rotaryIndex (v, numTimes)]); } },
            { "Sides",   0.0f, [] (float v) { return juce::String (v < 0.5f ? "Same" : "Apart"); } },
            { "Resave",  0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
        };
        for (const auto* n : blockNames) knobs[blocks].rotaryNames.push_back (n);
        for (const auto* n : timeNames) knobs[time].rotaryNames.push_back (n);
        knobs[sides].rotaryNames = { "Same", "Apart" };
        knobs[resave].isFootswitch = knobs[resave].isMomentary = true;
        return withHelp ({ "sayagain", "Say Again", "Jonah Audio", juce::Colour (0xffe6e2d8), juce::Colours::black, std::move (knobs), "Weirdcore, MP3 damage" }, {
            "how many times your guitar has been saved. The same knob as on Dead Reckoning. It sets how much there is of Holes, Steps, Stick and Top.",
            "what gets thrown away. In the middle it's as Resaves has it. To the left nothing is lost; all the way right only a few bare tones survive.",
            "loudness gets rounded off. To the left it's smooth; to the right it comes in a few rough steps, and notes jump instead of fading.",
            "some of the sound sticks where it was: the underwater warble. To the left nothing does. To the right notes hang in the air after you've let go of them.",
            "how much treble survives. To the right all of it does, to the left hardly any.",
            "plays what was thrown away instead of what was kept: breath, fingers, the edges of notes. It needs some Resaves, or there's nothing in it.",
            "puts your guitar in a room before it's saved, so that the echoes of the room get damaged too.",
            "echoes, in step with the song. Every repeat is saved again, so each is worse than the last.",
            "lets the start of each note through clean and at once. The damage takes a moment to arrive. At 0 it's only damage.",
            "fully left is only your guitar, fully right only the copy. In the middle you get all of both.",
            "how loud it comes out.",
            "how large the pieces are that it saves. Small ones are quick and gritty, large ones are slow and smeared.",
            "the time from one echo to the next.",
            "Same: both sides lose the same things. Apart: each side is saved by itself, and every frequency leans its own way. Very wide, and safe in mono.",
            "saves it over and over for as long as you hold it. It falls apart within two beats, and it's back when you let go.",
        });
    }

    void prepare (double newRate, int, int channels) override
    {
        rate = newRate;
        numCh = juce::jlimit (1, 2, channels);
        controlStep = juce::jmax (8, juce::roundToInt (rate / 1500.0));
        const auto medium = rate < 60000.0 ? 10 : rate < 120000.0 ? 11 : 12;
        for (int i = 0; i < numBlocks; ++i) savers[(size_t) i].prepare (rate, medium + i - 2);
        onceMore.prepare (rate, medium);
        air.prepare (rate);
        for (auto& e : echo) e.allocate (2.1 * rate);
        pickLowShare = shareOf (2200.0, rate), dampShare = shareOf (4500.0, rate);
        fastUp = shareIn (0.0005, rate), fastDown = shareIn (0.010, rate), slowly = shareIn (0.035, rate);
        ready = true;
        reset();
    }

    void reset() override
    {
        for (auto& s : savers) s.reset();
        onceMore.reset();
        air.reset();
        for (auto& e : echo) e.clear();
        pickLow = { 0.0f, 0.0f }, damp = { 0.0f, 0.0f };
        fast = slow = loudness = 0.0f;
        sincePick = 1 << 29;
        open = openTo = 0.0f;
        openFor = 0;
        isEchoing = false;
        worse = 0.0f;
        current = 2;
        gate = 1.0f;
        untilOpen = 0;
        late = lateTo = 0.0f, change = 1.0f;
        untilControl = 0;
        fresh = true;
        for (auto& l : shown) l.store (0.0f, std::memory_order_relaxed);
    }
    void setTempo (double newBpm) override { bpm = juce::jlimit (30.0, 400.0, newBpm); }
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
            const std::array<float, 2> in { io[0][i], io[1] != nullptr ? io[1][i] : io[0][i] };
            hearPick (0.5f * (in[0] + in[1]));

            std::array<float, 2> space {}, x, back {};
            const auto r = gRoom.next(), d = gDirect.next(), a = gAgain.next();
            air.run (in[0], in[1], space[0], space[1]);
            if (change < 1.0f) change = juce::jmin (1.0f, change + blend);
            auto& saver = savers[(size_t) current];
            if (std::exchange (isEchoing, a > 0.0f) != (a > 0.0f)) onceMore.reset(), damp = { 0.0f, 0.0f };
            if (isEchoing)
            {
                for (size_t s = 0; s < 2; ++s)
                {
                    back[s] = echo[s].read (lateTo);
                    if (change < 1.0f) back[s] = change * back[s] + (1.0f - change) * echo[s].read (late);
                }
                onceMore.run (back[0], back[1], worn, isApart);
                for (size_t s = 0; s < 2; ++s) damp[s] += (back[s] * neverMore (onceMore, s) - damp[s]) * dampShare, back[s] = gently (a * damp[s]);
            }
            for (size_t s = 0; s < 2; ++s) x[s] = d * in[s] + r * space[s] + back[s];
            saver.run (x[0], x[1], recipe, isApart);
            for (size_t s = 0; s < 2; ++s) echo[s].write (x[s] * neverMore (saver, s));

            // another size of block: shut, change, wait until something comes out again, open
            if (wanted != current)
            {
                gate = juce::jmax (0.0f, gate - step);
                if (gate <= 0.0f) { current = wanted; savers[(size_t) current].reset(); untilOpen = savers[(size_t) current].getLate(); aimEcho(); }
            }
            else if (untilOpen > 0) --untilOpen;
            else gate = juce::jmin (1.0f, gate + step);

            const auto start = pickGain();
            const auto there = gThere.next() * gCopy.next() * gate, here = gHere.next(), first = gPick.next() * gThere.now * start, v = gVolume.next();
            for (size_t s = 0; s < 2; ++s) x[s] = v * ((here + first * (1.0f - here)) * in[s] + there * x[s]);
            if (io[1] != nullptr) io[0][i] = x[0], io[1][i] = x[1];
            else io[0][i] = 0.5f * (x[0] + x[1]);
            power += io[0][i] * io[0][i];
        }
        if (samples > 0) loudness += (power / (float) samples - loudness) * (float) (1.0 - std::exp (-(double) samples / (0.05 * rate)));
        shown[sounding].store (std::sqrt (loudness), std::memory_order_relaxed);
        shown[keeping].store (savers[(size_t) current].kept, std::memory_order_relaxed);
        shown[damage].store (worse, std::memory_order_relaxed);
    }

    /** keeping: the share of what was there that's still there; damage: how far Resave has got, 0 .. 1. */
    enum Light { sounding, keeping, damage, numLights };
    float light (int i) const override { return juce::isPositiveAndBelow (i, (int) numLights) ? shown[(size_t) i].load (std::memory_order_relaxed) : 0.0f; }

    /** What the knobs come to, with Resave held for so long. */
    static sayagain::Recipe recipeFor (const KnobValues& k, float worse) noexcept
    {
        const auto more = [worse] (float part, float by) { return part + (juce::jmax (part, by) - part) * worse; };
        return sayagain::Recipe::from (k[resaves] + (1.0f - k[resaves]) * worse, more (partOf (k[holes]), 0.55f), more (partOf (k[steps]), 0.5f), more (partOf (k[stick]), 0.35f),
                                       partOf (k[top]) - 0.5f * worse * (partOf (k[top]) + 0.5f), k[ghost]);
    }

private:
    static float shareIn (double s, double r) noexcept { return dewpoint::shareIn (s, r); }
    static float shareOf (double h, double r) noexcept { return dewpoint::shareOf (h, r); }
    static constexpr std::array<const char*, (size_t) numBlocks> blockNames { "Tiny", "Short", "Medium", "Long", "Huge" };
    static constexpr std::array<const char*, (size_t) numTimes> timeNames { "1/8", "1/8.", "1/4" };
    static constexpr std::array<double, (size_t) numTimes> beats { 0.5, 0.75, 1.0 };

    /** Rounding up must not keep an echo alive for ever. */
    static float neverMore (const sayagain::Saver& s, size_t side) noexcept { return juce::jmin (1.0f, 1.0f / juce::jmax (0.05f, s.grownBy ((int) side))); }
    /** Keeps the echoes from ever running away. (The guitar doesn't go through here: it may be as loud as it likes.) */
    static float gently (float x) noexcept
    {
        const auto size = std::abs (x);
        return size < 3.0f ? x : std::copysign (3.0f + 2.0f * std::tanh ((size - 3.0f) / 2.0f), x);
    }

    /** Listens to the top of the sound only, where a pick is heard and low strings don't wobble. Tuned on the user's own recording. */
    void hearPick (float x) noexcept
    {
        for (auto& low : pickLow) low += (x - low) * pickLowShare, x -= low;
        const auto size = std::abs (x);
        fast += (size - fast) * (size > fast ? fastUp : fastDown);
        slow += (fast - slow) * slowly;
        const auto rising = fast / (slow + 0.0006f);

        // open as far as the stroke is strong, until the copy of it has arrived
        const auto strong = juce::jlimit (0.0f, 1.0f, 2.0f * (rising - 1.2f));
        if (strong > 0.0f && strong >= openTo) openTo = strong, openFor = savers[(size_t) current].getLate();
        else if (--openFor <= 0) openTo = strong, openFor = 0;

        sincePick = juce::jmin (sincePick + 1, 1 << 29);
        if (rising > 1.5f && sincePick > (int) (0.07 * rate))
        {
            if (sincePick > (int) rate) onceMore.startOver(); // (after a rest only: if the same pieces went missing at every stroke, the echoes wouldn't get any worse)
            sincePick = 0;
            savers[(size_t) current].startOver();
        }
    }
    float pickGain() noexcept { return open += (openTo - open) * (openTo > open ? pickIn : pickOut); }

    void aimEcho() noexcept
    {
        auto wait = beats[(size_t) rotaryIndex (timeKnob, numTimes)] * 60.0 / bpm * rate;
        while (wait > 2.0 * rate) wait *= 0.5;
        const auto held = (double) (savers[(size_t) current].getLate() + onceMore.getLate()); // it's that late already
        while (wait < held + 16.0) wait *= 2.0;
        const auto to = (float) (wait - held - 1.0);
        if (late <= 0.0f) late = lateTo = to;
        else if (change >= 1.0f && std::abs (to - lateTo) > 1.0f) late = lateTo, lateTo = to, change = 0.0f;
    }

    void control (const KnobValues& k) noexcept
    {
        const auto seconds = controlStep / rate;
        for (const auto i : { (int) resaves, (int) holes, (int) steps, (int) stick, (int) top, (int) ghost, (int) room, (int) again, (int) pick, (int) mix, (int) volume })
        {
            auto& v = smoothed[(size_t) i];
            v += (k[(size_t) i] - v) * (fresh ? 1.0f : (float) (1.0 - std::exp (-seconds / ((moving >> i & 1u) != 0 ? 0.003 : 0.022))));
            if (std::abs (v - k[(size_t) i]) < 1.0e-5f) v = k[(size_t) i];
        }
        const auto& s = smoothed;
        const auto aim = [&] (Glide& g, float to) { if (fresh) g.jump (to); g.aim (to, controlStep); };

        if (k[resave] >= 0.5f) worse = juce::jmin (1.0f, worse + (float) (seconds / (120.0 / bpm)));
        else worse = worse < 0.002f ? 0.0f : worse - worse * shareIn (0.05, 1.0 / seconds);
        recipe = recipeFor (smoothed, worse);
        worn = sayagain::Recipe::from (0.35f + 0.5f * recipe.saves, 0.15f, 0.0f, 0.1f, -0.1f, 0.0f); // what happens to an echo each time round, on top of that
        worn.lean = 0.0f, worn.lose = 0.25f;
        isApart = k[sides] >= 0.5f;
        wanted = rotaryIndex (k[blocks], numBlocks);
        timeKnob = k[time];
        if (fresh) current = wanted;
        step = (float) (1.0 / (0.008 * rate)), blend = (float) (1.0 / (0.05 * rate));
        pickIn = shareIn (0.0006, rate), pickOut = shareIn (0.006, rate);
        aimEcho();
        air.set (1.0f + 3.6f * s[room]), air.drifts (controlStep);
        aim (gRoom, 0.95f * std::pow (s[room], 1.07f));
        aim (gDirect, 1.0f - 0.5f * s[room] * s[room]);
        aim (gAgain, 0.94f * std::pow (s[again], 0.85f));
        aim (gPick, 1.5f * s[pick]);
        // every knob leaves it about as loud as it was
        const auto over = [&] (int knob) { return juce::jmax (0.0f, partOf (s[(size_t) knob])); };
        aim (gCopy, (1.0f + 0.04f * s[resaves] + 0.45f * std::pow (over (holes), 3.0f)) / ((1.0f + 0.4f * over (steps)) * (1.0f + 0.3f * over (stick)) * std::sqrt (1.0f + 0.9f * s[room] * s[room])));
        aim (gHere, juce::jmin (1.0f, 2.0f - 2.0f * s[mix]));
        aim (gThere, juce::jmin (1.0f, 2.0f * s[mix]));
        aim (gVolume, std::pow (10.0f, 0.05f * volumeDb (s[volume])));
        fresh = false;
    }

    double rate = 44100.0, bpm = 120.0;
    int numCh = 2, controlStep = 32, untilControl = 0;
    bool ready = false, fresh = true;
    std::uint64_t moving = 0;
    KnobValues smoothed {};
    std::array<sayagain::Saver, (size_t) numBlocks> savers;
    sayagain::Saver onceMore;      // the echoes go round through this one too
    sayagain::Recipe recipe, worn;
    dewpoint::Air air;
    std::array<dewpoint::Line, 2> echo;
    using Glide = sayagain::Glide;
    Glide gRoom, gDirect, gAgain, gPick, gCopy, gHere, gThere, gVolume;
    int current = 2, wanted = 2, untilOpen = 0, sincePick = 1 << 29;
    bool isApart = false, isEchoing = false;
    float gate = 1.0f, step = 0.0f, blend = 0.0f, worse = 0.0f, late = 0.0f, lateTo = 0.0f, change = 1.0f, timeKnob = 0.0f, loudness = 0.0f;
    std::array<float, 2> pickLow {}, damp {};
    int openFor = 0;
    float openTo = 0.0f, dampShare = 1.0f, fast = 0.0f, slow = 0.0f, pickLowShare = 0.0f, fastUp = 0.0f, fastDown = 0.0f, slowly = 0.0f, open = 0.0f, pickIn = 0.0f, pickOut = 0.0f;
    std::array<std::atomic<float>, (size_t) numLights> shown {};
};
} // namespace pe
