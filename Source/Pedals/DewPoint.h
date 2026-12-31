#pragma once

#include "DewPointParts.h"

#include <atomic>

namespace pe
{
/** Dew Point: Jonah Audio's own pedal, which makes a guitar sound the way computers looked in 2007. That look has been called
    Frutiger Aero since: glass, water, grass and a blue sky, and a future that was going to be nice. (A dew point is the
    temperature at which drops begin to form. Pilots are told it with every weather report.)

    It isn't a model of anything. An ear hears which notes are being played, also in a chord, and the rest plays along with them:

        guitar -> Gloss -------------------------------------------.
             \-> the ear -> Glass  a mallet on every note           |
                         -> Dew    water drops on the same notes    +-> Mix -> Tide -> Hang -> Level
                         -> Sky    a choir, and the open air        |
                         -> Birds  sing the last few notes back     |
                     all of that -> Ripple (echoes) ---------------'

    Optimism is what gives it its harmony. Turned up, it puts a fifth on top of every note. The fifths of a plain major chord are
    its fifth, its major seventh and its ninth, so C becomes Cmaj9 and A minor becomes Am9; past halfway a second fifth follows,
    and that makes the chord Lydian, the brightest there is. Turned down it stacks the fifths underneath instead, which puts a
    darker chord under the same notes. A fifth that would land a semitone above one of the notes being played is left out: those
    are the ones that sound wrong ("avoid notes").

    The guitar itself is never held up: the dry sound comes out on the sample it went in on. (Only a high Tide makes it sway.) */
class DewPoint final : public Pedal
{
public:
    enum Knob { glass, dew, sky, optimism, gloss, ripple, tide, birds, mix, volume, mallet, drip, hello, hang, numKnobs };
    enum Dripping { freely, eighths, sixteenths, triplets, numDrippings };
    static constexpr int numMallets = 5;

    //==============================================================================
    // What the knobs mean

    static float volumeDb (float v) { return 36.0f * v - 24.0f; }
    /** -1 the glass is empty .. 0 half full, and nothing is added .. 1 overflowing */
    static float moodOf (float v)
    {
        const auto t = 2.0f * v - 1.0f, off = (std::abs (t) - 0.03f) / 0.97f;
        return off <= 0.0f ? 0.0f : std::copysign (juce::jmin (1.0f, off), t);
    }
    /** An amount that's right in the middle, nothing at the left and eleven decibels more at the right. */
    static float amountOf (float v) { return std::pow (2.0f * v, 1.8f); }

    static juce::String moodText (float v)
    {
        const auto m = moodOf (v);
        if (m <= -0.995f) return "empty";
        if (m >= 0.995f) return "overflowing";
        return m == 0.0f ? juce::String ("half full") : (m > 0.0f ? "+" : "") + juce::String (10.0f * m, 1);
    }

    static PedalInfo makeInfo()
    {
        const auto ten = [] (float v) { return juce::String (10.0f * v, 1); };
        const auto held = [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); };
        std::vector<KnobSpec> knobs {
            { "Glass",    0.50f, ten },
            { "Dew",      0.45f, ten },
            { "Sky",      0.45f, ten },
            { "Optimism", 0.75f, moodText },
            { "Gloss",    0.50f, ten },
            { "Ripple",   0.40f, ten },
            { "Tide",     0.00f, ten },
            { "Birds",    0.30f, ten },
            { "Mix",      0.50f, [] (float v) { return v < 0.005f ? juce::String ("guitar") : v > 0.995f ? juce::String ("world") : std::abs (v - 0.5f) < 0.005f ? juce::String ("both") : juce::String (juce::roundToInt (100.0f * v)) + "%"; } },
            { "Level",    24.0f / 36.0f, [] (float v) { const auto db = volumeDb (v); return (db > 0.05f ? "+" : "") + juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) + " dB"; } },
            { "Mallet",   0.0f, [] (float v) { return juce::String (malletNames[(size_t) rotaryIndex (v, numMallets)]); } },
            { "Drip",     rotaryValue (sixteenths, numDrippings), [] (float v) { return juce::String (dripNames[(size_t) rotaryIndex (v, numDrippings)]); } },
            { "Hello",    0.0f, held },
            { "Hang",     0.0f, held },
        };
        for (const auto* name : malletNames)
            knobs[mallet].rotaryNames.push_back (name);
        for (const auto* name : dripNames)
            knobs[drip].rotaryNames.push_back (name);
        for (const auto k : { hello, hang })
            knobs[(size_t) k].isFootswitch = knobs[(size_t) k].isMomentary = true;

        return withHelp ({ "dewpoint", "Dew Point", "Jonah Audio", juce::Colour (0xff2f9fe0), juce::Colours::white, std::move (knobs), "Frutiger Aero" }, {
            "a mallet on every note you play, also in chords, an octave or two up. What it hits is up to the row of icons.",
            "water drops that fall on the notes you're playing. More of them the further it's turned.",
            "a choir that sings your chord, and the open air it all happens in.",
            "is the glass half full? In the middle your chords stay as they are. Turned up, it puts a fifth on top of every note: C becomes Cmaj9, and near the top it turns Lydian, the brightest there is. Turned down, the fifths go underneath, and the weather changes.",
            "polishes the guitar itself: evened out, less mud, more shine, and a wide chorus. At 0 it's exactly what went in.",
            "echoes that hop from side to side, three sixteenths apart at the song's tempo.",
            "how high the water stands. It gets duller and starts to sway, and bubbles come up. You can also drag the duck.",
            "stop playing for a moment, and a bird sings your last few notes back to you. Further up a second one answers.",
            "fully left is only the guitar, fully right only the world around it. In the middle you get all of both.",
            "how loud it comes out.",
            "what the notes are struck on.",
            "when the drops fall: whenever they like, or in step with the song, counted from your last pick stroke.",
            "a start-up sound, made from the last chord you played.",
            "the pedal stops responding for as long as you hold it. When you let go, it rushes through everything it missed.",
        });
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int numChannels) override
    {
        rate = newSampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        controlStep = juce::jmax (8, juce::roundToInt (rate / 1500.0));
        ear.prepare (rate);
        polish.prepare (rate);
        mallets.prepare (rate);
        drops.prepare (rate);
        choir.prepare (rate);
        for (auto& b : bird)
            b.prepare (rate);
        ripples.prepare (rate);
        air.prepare (rate);
        water.prepare (rate);
        stuck.prepare (rate);
        pickLowShare = dewpoint::shareOf (900.0, rate);
        fastUp = dewpoint::shareIn (0.0004, rate);
        fastDown = dewpoint::shareIn (0.014, rate);
        slowly = dewpoint::shareIn (0.05, rate);
        ready = true;
        reset();
    }

    void reset() override
    {
        ear.reset();
        polish.reset();
        mallets.reset();
        drops.reset();
        choir.reset();
        for (auto& b : bird)
            b.reset();
        ripples.reset();
        air.reset();
        water.reset();
        stuck.reset();
        chance = dewpoint::Chance (2007);
        pickLow = fast = slow = 0.0f;
        sincePick = longAgo;
        strikes = 0;
        for (auto* a : { &before, &held, &heldHz })
            a->fill (0.0f);
        steady.fill (0);
        streak.fill (0);
        struck.fill (false);
        looksSince = untilLook = 0;
        strongest = 0.0f;
        toneCount = ownCount = rungs = rung = dripsDue = 0;
        untilDrip = untilChoir = 0;
        for (auto& l : later)
            l.what = Later::nothing;
        phraseLength = phraseGap = songs = untilSong = 0;
        greeting = breath = 0.0f;
        wasHello = false;
        rising = 0.0f;
        loudness = 0.0f;
        untilControl = 0;
        fresh = true;
        eventCount = 0;
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
    }

    void setTempo (double newBpm) override { bpm = juce::jlimit (30.0, 400.0, newBpm); }
    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (! ready)
            return;
        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels()), samples = block.getNumSamples();
        std::array<float*, 2> io { block.getChannelPointer (0), channels > 1 ? block.getChannelPointer (1) : nullptr };

        auto power = 0.0f;
        for (size_t i = 0; i < samples; ++i)
        {
            if (--untilControl < 0)
            {
                control (knobs);
                untilControl = controlStep - 1;
            }
            auto left = io[0][i], right = io[1] != nullptr ? io[1][i] : left;
            const auto played = 0.5f * (left + right);
            hearPick (played);
            if (ear.push (played))
                listen();

            polish.run (left, right);

            std::array<float, 2> glassy {}, wet {}, sung {}, echo {}, open {};
            mallets.run (glassy[0], glassy[1]);
            drops.run (wet[0], wet[1]);
            choir.run (vowel.next(), sung[0], sung[1]);
            const std::array<float, 2> tweets { bird[0].run(), bird[1].run() };
            const auto g = gGlass.next(), d = gDew.next(), c = gChoir.next(), e = gEcho.next(), a = gAir.next(), b = gBirds.next();
            for (size_t s = 0; s < 2; ++s)
            {
                glassy[s] *= g;
                wet[s] *= d;
                sung[s] *= c;
            }
            const std::array<float, 2> chirps { b * (tweets[0] + 0.22f * tweets[1]), b * (tweets[1] + 0.22f * tweets[0]) };
            ripples.run (0.42f * left + glassy[0] + 0.8f * wet[0], 0.42f * right + glassy[1] + 0.8f * wet[1], hop.next(), echo[0], echo[1]);
            for (auto& s : echo)
                s *= e;
            const auto into = [&] (size_t s, float guitar) { return 0.30f * guitar + 0.75f * glassy[s] + 0.9f * wet[s] + sung[s] + 0.55f * echo[s] + 0.8f * chirps[s]; };
            air.run (into (0, left), into (1, right), open[0], open[1]);

            const auto guitar = gDry.next(), world = gWorld.next();
            left = guitar * left + world * gently (glassy[0] + 0.6f * sung[0] + echo[0] + a * open[0] + chirps[0]);
            right = guitar * right + world * gently (glassy[1] + 0.6f * sung[1] + echo[1] + a * open[1] + chirps[1]);
            water.run (left, right);
            left += world * wet[0]; // the drops are in the water with you
            right += world * wet[1];
            stuck.run (left, right, isHeld, loopLength);

            const auto v = gVolume.next();
            if (io[1] != nullptr)
            {
                io[0][i] = v * left;
                io[1][i] = v * right;
            }
            else
                io[0][i] = 0.5f * v * (left + right);
            power += io[0][i] * io[0][i];
        }
        if (samples > 0)
            loudness += (power / (float) samples - loudness) * (float) (1.0 - std::exp (-(double) samples / (0.05 * rate)));
        show();
    }

    //==============================================================================
    // What the panel draws

    /** Something that has just sounded, so that it can be seen as well. */
    enum Happening { nothingYet, glassNote, waterDrop, deepBubble, leftBird, rightBird, greetings };
    struct Event { Happening what = nothingYet; float hz = 0.0f, pan = 0.0f; };

    enum Light { eventNumber, sounding, stuckness /* 1 stuck, 2 catching up */, eventsStart };
    static constexpr int eventsKept = 32, countTo = 1 << 16;
    static constexpr int numLights = eventsStart + 2 * eventsKept;
    float light (int index) const override { return juce::isPositiveAndBelow (index, numLights) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f; }

    /** The event with this number; getLight is asked for lights by number. (eventNumber counts them and starts again after countTo.) */
    template <typename GetLight>
    static Event eventFrom (GetLight&& getLight, int number)
    {
        const auto at = eventsStart + 2 * (number % eventsKept);
        const auto packed = juce::roundToInt (getLight (at));
        return { (Happening) (packed / 1000), getLight (at + 1), (float) (packed % 1000) / 400.0f - 1.0f };
    }

    /** The harmony it has worked out, for the tests: every note, with how many fifths it's away from one that's being played. */
    struct Tone { float hz = 0.0f, weight = 0.0f; int fifths = 0; };
    static constexpr int mostTones = 24;
    const Tone* getTones() const noexcept { return tones.data(); }
    int getToneCount() const noexcept { return toneCount; }
    /** The notes that Glass has struck since the last pick stroke. */
    int getStrikes() const noexcept { return strikes; }

private:
    using Ear = dewpoint::Ear;
    static constexpr std::array<const char*, (size_t) numMallets> malletNames { "Crystal", "Kalimba", "Marimba", "Music box", "Firefly" };
    static constexpr std::array<const char*, (size_t) numDrippings> dripNames { "Free", "1/8", "1/16", "1/8T" };
    static constexpr int longAgo = 1 << 29;

    /** Clean until it gets loud, and never past 1.4. */
    static float gently (float x) noexcept
    {
        const auto size = std::abs (x);
        return size < 0.8f ? x : std::copysign (0.8f + 0.6f * std::tanh ((size - 0.8f) / 0.6f), x);
    }
    static float smooth (float from, float to, float x) noexcept
    {
        const auto t = juce::jlimit (0.0f, 1.0f, (x - from) / (to - from));
        return t * t * (3.0f - 2.0f * t);
    }
    /** The same note in the octave that starts at `lowest`. */
    static float foldInto (float hz, float lowest) noexcept
    {
        if (! (hz > 1.0f && hz < 1.0e6f))
            return lowest;
        while (hz < lowest) hz *= 2.0f;
        while (hz >= 2.0f * lowest) hz *= 0.5f;
        return hz;
    }
    double seconds (int samples) const noexcept { return samples / rate; }

    //==============================================================================
    // The ear

    /** Notices a pick stroke, within a millisecond or two. */
    void hearPick (float x) noexcept
    {
        pickLow += (x - pickLow) * pickLowShare;
        const auto size = std::abs (x - pickLow) + 0.3f * std::abs (x);
        fast += (size - fast) * (size > fast ? fastUp : fastDown);
        slow += (fast - slow) * slowly;
        sincePick = juce::jmin (sincePick + 1, longAgo);
        if (fast > 1.75f * slow + 0.004f && sincePick > (int) (0.07 * rate))
        {
            phraseGap = sincePick;
            if (seconds (sincePick) > 2.5)
                phraseLength = 0; // a new one
            for (auto& l : later) // the birds fall silent
                if (l.what == Later::birdOnTheLeft || l.what == Later::birdOnTheRight)
                    l.what = Later::nothing;
            sincePick = 0;
            strikes = 0;
            strongest = 0.0f;
            before = ear.level;
            struck.fill (false);
            mallets.letGo();
            songs = untilSong = 0;
            isNewPhraseNote = true;
            if (const auto step = dripStep(); step > 0)
            {
                untilDrip = step; // the drops count from here
                dripsDue = 5;
            }
        }
    }

    /** Looks at what the ear hears, about 1400 times a second. */
    void listen() noexcept
    {
        const auto since = (float) seconds (sincePick);
        // It takes a moment to tell the notes of a chord apart. The lowest strings come in a little later than the others.
        if (since > 0.009f && since < 0.13f)
        {
            if (++looksSince % 4 == 1 && strikes < Ear::most)
                strikeWhatCameIn (since);
        }
        else
        {
            looksSince = 0;
            streak.fill (0);
        }
        if (--untilLook > 0)
            return;
        untilLook = 6;
        const auto often = ear.looksPerSecond() / 6.0;

        const auto notes = ear.hear();
        std::array<float, (size_t) Ear::bands> now {};
        for (const auto& n : notes)
            now[(size_t) n.band] = n.level;
        for (size_t k = 0; k < now.size(); ++k)
            steady[k] = now[k] > 0.0f || (k > 0 && now[k - 1] > 0.0f) || (k + 1 < now.size() && now[k + 1] > 0.0f) ? juce::jmin (steady[k] + 1, 1 << 20) : 0;

        for (const auto& n : notes)
        {
            // a bend moves on into the next band
            for (const int from : { 0, -1, 1 })
                if (from == 0 || now[(size_t) juce::jlimit (0, Ear::bands - 1, n.band + from)] <= 0.0f)
                    mallets.follow (n.band + from, n.band, n.hz);
            // a hammer-on or a slide: another note, with no pick stroke
            if (since > (strikes > 2 ? 0.45f : 0.13f) && &n == notes.begin() && ! struck[(size_t) n.band] && n.level > 2.5f * held[(size_t) n.band] + 0.004f && steady[(size_t) n.band] > (int) (0.03 * often))
                strike (n, 0.7f * n.level);
        }

        // the notes that are in the air: they stay a while after they've been played, unless other ones take their place
        const bool isReplaced = since > 0.03f && since < 0.25f && strikes > 0;
        const auto linger = dewpoint::shareIn (1.9, often), leave = dewpoint::shareIn (strikes >= 3 ? 0.06 : 0.16, often), arrive = dewpoint::shareIn (0.015, often);
        for (size_t k = 0; k < now.size(); ++k)
        {
            const bool beside = (k > 0 && now[k - 1] > now[k]) || (k + 1 < now.size() && now[k + 1] > now[k]);
            if (now[k] > held[k])
                held[k] += (now[k] - held[k]) * (since < 0.02f ? 0.3f : 1.0f) * arrive; // (not much stock in what it hears in the click of a pick)
            else
                held[k] -= held[k] * (beside ? 0.5f * arrive : isReplaced && now[k] < 0.4f * held[k] ? leave : linger);
        }
        for (const auto& n : notes)
        {
            auto& hz = heldHz[(size_t) n.band];
            if (n.level > 0.25f * held[(size_t) n.band])
                hz = hz > 0.0f && std::abs (n.hz / hz - 1.0f) < 0.02f ? hz + 0.25f * (n.hz - hz) : n.hz;
        }
        harmonize();
    }

    void strikeWhatCameIn (float since) noexcept
    {
        // A strum takes a while, and the click of a pick sounds like all sorts of notes. The real ones are those that are still
        // there a few milliseconds later.
        const auto came = ear.hearSince (before, since);
        std::array<int, (size_t) Ear::bands> longer {};
        for (const auto& n : came)
        {
            const auto k = (size_t) n.band;
            longer[k] = 1 + juce::jmax (streak[k], k > 0 ? streak[k - 1] : 0, k + 1 < streak.size() ? streak[k + 1] : 0);
        }
        streak = longer;
        for (const auto& n : came)
        {
            // (a high note could still turn out to be an overtone of a lower one, which takes longer to come up)
            const int surely = (n.hz > 480.0f ? 7 : n.hz > 300.0f ? 5 : 4) - (came.count == 1 ? 1 : 0);
            if (streak[(size_t) n.band] < surely || n.level < 0.2f * came.all[0].level || n.level < 0.0012f || struck[(size_t) n.band] || strikes >= Ear::most)
                continue;
            strongest = juce::jmax (strongest, n.level);
            bool isLeftOver = n.level < (n.hz < 480.0f ? 0.25f : came.count > 2 ? 0.85f : 0.5f) * strongest;
            for (int i = 0; i < strikes; ++i) // an overtone of what's there already
                for (const float h : { 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 9.0f })
                    isLeftOver = isLeftOver || (n.level < 0.7f * strongest && std::abs (n.hz / (struckHz[(size_t) i] * h) - 1.0f) < 0.022f);
            if (! isLeftOver)
                strike (n, n.level);
        }
    }

    //==============================================================================
    // The harmony

    /** Whether a note would sound wrong with the ones being played: a semitone above one of them if it's added on top, a
        semitone below one if it's added underneath. (A major seventh is fine; a minor ninth isn't.) */
    bool clashes (float hz, bool isAbove) const noexcept
    {
        for (int i = 0; i < ownCount; ++i)
        {
            if (tones[(size_t) i].weight < 0.22f)
                continue;
            auto steps = std::fmod (12.0f * std::log2 (hz / tones[(size_t) i].hz) + 120.0f, 12.0f);
            if (! isAbove)
                steps = 12.0f - steps;
            if (steps > 0.45f && steps < 1.55f)
                return true;
        }
        return false;
    }

    /** How much of the first and the second fifth there is. */
    static float shareOfFifth (int which, float mood) noexcept { return which == 1 ? 0.9f * smooth (0.0f, 0.5f, std::abs (mood)) : 0.8f * smooth (0.45f, 1.0f, std::abs (mood)); }
    static float ratioOfFifth (int which, float mood) noexcept { const auto up = which == 1 ? 1.5f : 2.25f; return mood > 0.0f ? up : 1.0f / up; }

    /** Writes down the notes in the air, the strongest first, and then the fifths that Optimism adds to them. */
    void harmonize() noexcept
    {
        std::array<int, (size_t) Ear::bands> order;
        int found = 0;
        auto most = 0.0f;
        for (int k = 1; k < Ear::bands - 1; ++k)
        {
            const auto h = held[(size_t) k];
            if (h > 6.0e-4f && h >= held[(size_t) k - 1] && h > held[(size_t) k + 1])
                order[(size_t) found++] = k;
            most = juce::jmax (most, h);
        }
        std::sort (order.begin(), order.begin() + found, [this] (int a, int b) { return held[(size_t) a] > held[(size_t) b]; });
        inTheAir = most;
        ownCount = 0;
        for (int i = 0; i < found && ownCount < 8; ++i)
            if (const auto k = (size_t) order[(size_t) i]; held[k] > (heldHz[k] > 560.0f ? 0.34f : 0.15f) * most) // (what's quiet and high is mostly overtones)
                tones[(size_t) ownCount++] = { heldHz[k], held[k] / most, 0 };
        toneCount = ownCount;
        for (int which = 1; which <= 2; ++which)
            if (const auto share = shareOfFifth (which, mood); share > 0.02f)
                for (int i = 0; i < ownCount && toneCount < mostTones; ++i)
                {
                    if (tones[(size_t) i].weight < 0.2f)
                        continue; // (it may only be an overtone)
                    const auto hz = tones[(size_t) i].hz * ratioOfFifth (which, mood);
                    if (! clashes (hz, mood > 0.0f))
                        tones[(size_t) toneCount++] = { hz, tones[(size_t) i].weight * share, mood > 0.0f ? which : -which };
                }
    }

    //==============================================================================
    // Glass

    float panFor (float hz) noexcept { return juce::jlimit (-0.8f, 0.8f, 0.30f * std::log2 (hz / 900.0f) + chance.between (-0.35f, 0.35f)); }

    void strike (const Ear::Note& n, float level) noexcept
    {
        for (int k = juce::jmax (0, n.band - 1); k <= juce::jmin (Ear::bands - 1, n.band + 1); ++k)
            struck[(size_t) k] = true;
        struckHz[(size_t) (strikes++ % Ear::most)] = n.hz;
        if (strikes == 3) // a chord: it takes the last one's place
            mallets.damp (0.5f);
        const auto up = n.hz < 185.0f ? 4.0f : 2.0f; // clear of the guitar
        const auto loud = 0.068f * std::pow (juce::jmin (1.0f, level) / 0.1f, 0.62f), pan = panFor (up * n.hz);
        mallets.strike (malletNow, up * n.hz, loud, pan, n.band, up);
        happened (glassNote, up * n.hz, pan);

        // its fifths follow a moment later. By then the whole chord is known.
        const auto after = juce::jlimit (0.045, 0.085, 7.5 / bpm);
        for (int which = 1; which <= 2; ++which)
            if (shareOfFifth (which, mood) > 0.02f)
                plan ({ (int) (after * which * rate), Later::bloom, n.hz, loud, up, n.band, which });

        // what a bird would remember of it: the highest strong note of each stroke
        if (n.level > 0.4f * strongest)
        {
            if (std::exchange (isNewPhraseNote, false))
            {
                if (phraseLength == (int) phrase.size())
                    std::rotate (phrase.begin(), phrase.begin() + 1, phrase.end()), --phraseLength;
                phrase[(size_t) phraseLength++] = { n.hz, (float) seconds (phraseGap) };
            }
            else if (phraseLength > 0)
                phrase[(size_t) phraseLength - 1].hz = juce::jmax (phrase[(size_t) phraseLength - 1].hz, n.hz);
        }
    }

    void bloom (int which, float hz, float loud, float up, int band) noexcept
    {
        for (int i = 0; i < ownCount; ++i) // (it knows the pitch better by now)
            if (std::abs (tones[(size_t) i].hz / hz - 1.0f) < 0.03f)
                hz = tones[(size_t) i].hz;
        const auto ratio = ratioOfFifth (which, mood);
        if (const auto share = shareOfFifth (which, mood); share > 0.02f && ! clashes (hz * ratio, mood > 0.0f))
        {
            const auto pan = panFor (hz * up * ratio);
            mallets.strike (malletNow, hz * up * ratio, 0.62f * share * loud, pan, band, up * ratio);
            happened (glassNote, hz * up * ratio, pan);
        }
    }

    //==============================================================================
    // Dew

    /** The time from one drop to the next, in samples; 0 = they fall as they like. */
    int dripStep() const noexcept
    {
        const auto beat = 60.0 / bpm * rate;
        return dripping == eighths ? (int) (0.5 * beat) : dripping == sixteenths ? (int) (0.25 * beat) : dripping == triplets ? (int) (beat / 3.0) : 0;
    }

    /** The notes in the air over two octaves, from the bottom up. */
    void buildLadder() noexcept
    {
        rungs = 0;
        for (int i = 0; i < toneCount; ++i)
            for (const float octave : { 560.0f, 1120.0f })
            {
                const auto hz = foldInto (tones[(size_t) i].hz, octave);
                bool isThere = rungs >= (int) ladder.size() || tones[(size_t) i].weight < 0.2f;
                for (int j = 0; j < rungs; ++j)
                    isThere = isThere || std::abs (ladder[(size_t) j] / hz - 1.0f) < 0.035f;
                if (! isThere)
                    ladder[(size_t) rungs++] = hz;
            }
        std::sort (ladder.begin(), ladder.begin() + rungs);
    }

    /** The next drop climbs a rung or two, or falls a little: up the chord when Optimism is up, down it when it's down, anywhere in between. */
    void letDropFall (float loud) noexcept
    {
        buildLadder();
        if (rungs == 0)
            return;
        const auto how = chance.next();
        int step = how < 0.55f ? 1 : how < 0.76f ? 2 : how < 0.92f ? -1 : 3;
        if (chance.next() > 0.5f + 0.5f * juce::jmin (1.0f, 3.0f * std::abs (mood)))
            step = (int) (chance.next() * (float) rungs);
        rung += mood < 0.0f ? -step : step;
        if (rung >= rungs || rung < 0) // and again from the other end
            rung = juce::jlimit (0, rungs - 1, (int) (0.4f * chance.next() * (float) rungs) + (mood < 0.0f ? (int) (0.6f * (float) rungs) : 0));
        const auto hz = ladder[(size_t) rung] * (chance.next() < 0.07f ? 2.0f : 1.0f), pan = chance.between (-0.85f, 0.85f);
        drops.drop (hz, loud * std::pow (1100.0f / hz, 0.25f), pan, chance.between (3.8f, 5.6f), chance.between (0.18f, 0.42f));
        happened (waterDrop, hz, pan);
    }

    void bubbleUp (float loud) noexcept // the deep ones, which come with the tide
    {
        const auto hz = foldInto (toneCount > 0 ? tones[(size_t) (chance.next() * (float) toneCount)].hz : 196.0f, 150.0f) * (chance.next() < 0.6f ? 1.0f : 2.0f), pan = chance.between (-0.7f, 0.7f);
        drops.drop (hz, loud, pan, chance.between (1.8f, 2.8f), chance.between (0.25f, 0.5f), 0.0f);
        happened (deepBubble, hz, pan);
    }

    void drizzle (float amount) noexcept
    {
        const auto wetness = juce::jmin (1.0f, std::pow (inTheAir / 0.025f, 0.6f)); // dries up a few seconds after the last chord
        const auto step = (float) (controlStep / rate);
        if (amount > 0.004f && wetness > 0.12f)
        {
            const auto loud = [&] { return 0.105f * wetness * chance.between (0.55f, 1.0f); };
            if (dripping == freely)
            {
                if (chance.next() < step * wetness * (0.8f + 26.0f * amount * amount))
                    letDropFall (loud());
            }
            else if ((untilDrip -= controlStep) <= 0)
            {
                untilDrip += juce::jmax (controlStep, dripStep());
                // so many out of every eight steps, spread as evenly as they'll go (E. Bjorklund, G. Toussaint: "Euclidean" rhythms)
                const auto hits = juce::jlimit (1, 8, juce::roundToInt (1.0f + 8.5f * amount));
                dripsDue += hits;
                if (dripsDue >= 8)
                {
                    dripsDue -= 8;
                    letDropFall (loud());
                    if (chance.next() < 1.6f * (amount - 0.6f)) // two at once
                        letDropFall (0.6f * loud());
                }
            }
        }
        // the tide's own bubbles: always a few, and many more while it's rising
        if (chance.next() < step * (3.5f * tideNow * wetness + 55.0f * juce::jmax (0.0f, rising)))
            bubbleUp (0.062f * (0.4f + tideNow) * chance.between (0.4f, 1.0f));
    }

    //==============================================================================
    // Sky

    void conduct() noexcept
    {
        std::array<dewpoint::Choir::Part, (size_t) mostTones> parts;
        int count = 0;
        auto sum = 1.0e-6f;
        for (int i = 0; i < toneCount && count < 13; ++i)
        {
            const auto& t = tones[(size_t) i];
            const auto hz = t.fifths == 0 ? (t.hz < 165.0f ? 2.0f * t.hz : t.hz > 700.0f ? 0.5f * t.hz : t.hz) : t.fifths > 0 ? foldInto (t.hz, 330.0f) : foldInto (t.hz, 110.0f);
            bool isDouble = false;
            for (int j = 0; j < count; ++j)
                isDouble = isDouble || std::abs (parts[(size_t) j].hz / hz - 1.0f) < 0.035f;
            if (isDouble)
                continue;
            parts[(size_t) count++] = { i, hz, std::sqrt (t.weight) * std::pow (330.0f / hz, 0.35f) };
            sum += t.weight;
        }
        // once the strings have stopped it runs out of breath, sooner or later depending on Sky
        const auto often = rate / (controlStep * choirEvery), skies = (double) smoothed[sky];
        const bool isPlaying = ear.loudest > juce::jmax (0.0015f, 0.12f * strongest) || greeting > 0.3f;
        breath += ((isPlaying ? 1.0f : 0.0f) - breath) * dewpoint::shareIn (isPlaying ? 0.1 : 0.8 + 6.0 * skies * skies, often);
        const auto loud = juce::jmin (1.1f, std::pow (inTheAir / 0.05f, 0.45f)) * (1.0f + 0.4f * greeting) * breath;
        for (int i = 0; i < count; ++i)
            parts[(size_t) i].level *= loud / std::sqrt (sum + 0.7f);
        choir.sing (parts.data(), inTheAir > 8.0e-4f ? count : 0, often, greeting > 0.2f ? 0.16f : 0.38f, strikes >= 3 && seconds (sincePick) < 1.0 ? 0.4f : 1.5f);
    }

    //==============================================================================
    // Birds

    void letBirdsSing (float amount) noexcept
    {
        const auto pause = juce::jlimit (0.8, 1.6, 90.0 / bpm);
        const int most = amount < 0.05f ? 0 : amount < 0.4f ? 1 : amount < 0.7f ? 2 : 4; // how many times
        const bool isQuiet = ear.loudest < juce::jmax (0.004f, 0.22f * strongest) || seconds (sincePick) > 3.5;
        untilSong = juce::jmax (0, untilSong - controlStep * choirEvery);
        if (phraseLength < 2 || songs >= most || seconds (sincePick) < pause || ! isQuiet || untilSong > 0)
            return;
        const int who = songs % 2, count = juce::jmin (phraseLength, 5 - (songs > 1 ? 1 : 0)), from = phraseLength - count;
        auto at = 0.0;
        for (int i = 0; i < count; ++i)
        {
            const auto& note = phrase[(size_t) (from + i)];
            if (i > 0)
                at += juce::jlimit (0.10, 0.30, 0.42 * note.gap); // birds are in more of a hurry
            const bool isLast = i == count - 1;
            const auto pick = chance.next();
            const auto how = isLast ? (pick < 0.6f ? dewpoint::Bird::trill : dewpoint::Bird::whistle) : pick < 0.55f ? dewpoint::Bird::tweet : pick < 0.85f ? dewpoint::Bird::chirp : dewpoint::Bird::whistle;
            const auto hz = foldInto (note.hz * (songs > 0 && ! clashes (1.5f * note.hz, true) ? 1.5f : 1.0f), who == 0 ? 2150.0f : 2500.0f);
            plan ({ (int) (at * rate), who == 0 ? Later::birdOnTheLeft : Later::birdOnTheRight, hz, songs == 0 ? 1.0f : 0.7f, isLast ? 0.36f : 0.10f, 0, (int) how });
        }
        ++songs;
        untilSong = (int) ((at + 0.36 + (double) chance.between (0.45f, 0.95f)) * rate); // the other one waits its turn
    }

    //==============================================================================
    // Hello

    void greet() noexcept
    {
        // the chord that's in the air, or was; nothing yet = an open E
        std::array<float, 8> notes;
        int count = 0;
        const auto add = [&] (float hz)
        {
            hz = foldInto (hz, root);
            for (int i = 0; i < count; ++i)
                if (std::abs (12.0f * std::log2 (hz / notes[(size_t) i])) < 0.6f)
                    return;
            if (count < 5)
                notes[(size_t) count++] = hz;
        };
        if (ownCount > 0)
        {
            auto lowest = tones[0].hz;
            for (int i = 0; i < ownCount; ++i)
                if (tones[(size_t) i].weight > 0.2f)
                    lowest = juce::jmin (lowest, tones[(size_t) i].hz);
            root = foldInto (lowest, 330.0f);
            for (int i = 0; i < ownCount; ++i)
                add (tones[(size_t) i].hz);
        }
        else
        {
            root = 329.63f;
            for (const float hz : { 329.63f, 415.30f, 493.88f })
                add (hz);
        }
        if (! clashes (1.5f * root, true)) add (1.5f * root);
        if (! clashes (2.25f * root, true)) add (2.25f * root);
        std::sort (notes.begin(), notes.begin() + count);

        // a drop, then up through the chord and over the top
        const auto beat = juce::jlimit (0.095, 0.15, 15.0 / bpm);
        plan ({ 0, Later::greetWithDrop, 2.0f * root, 0.10f, -0.2f });
        auto at = 0.7 * beat;
        for (int i = 0; i < count; ++i, at += beat)
            plan ({ (int) (at * rate), Later::greetWithNote, 2.0f * notes[(size_t) i], 0.080f + 0.006f * (float) i, -0.6f + 1.2f * (float) i / (float) juce::jmax (1, count - 1) });
        at += 0.5 * beat;
        plan ({ (int) (at * rate), Later::greetWithNote, 4.0f * root, 0.105f, 0.15f });
        plan ({ (int) (at * rate), Later::greetWithNote, 2.0f * root, 0.06f, -0.15f });
        plan ({ (int) ((at + 0.6 * beat) * rate), Later::greetWithDrop, 6.0f * root, 0.05f, 0.5f });
        plan ({ (int) ((at + 1.3 * beat) * rate), Later::greetWithDrop, 8.0f * root, 0.035f, -0.5f });
        greeting = 1.0f;
        happened (greetings, root, 0.0f);

        // the choir needs something to sing if nobody has played
        if (ownCount == 0)
            for (int i = 0; i < count; ++i)
            {
                const auto k = juce::jlimit (1, Ear::bands - 2, juce::roundToInt (12.0 * std::log2 (0.5f * notes[(size_t) i] / Ear::lowest)));
                held[(size_t) k] = 0.05f;
                heldHz[(size_t) k] = 0.5f * notes[(size_t) i];
            }
    }

    //==============================================================================
    // Things that happen a little later

    struct Later
    {
        enum What { nothing, bloom, greetWithNote, greetWithDrop, birdOnTheLeft, birdOnTheRight };
        int wait = 0; // samples
        What what = nothing;
        float hz = 0.0f, loud = 0.0f, extra = 0.0f; // extra: where it is, or how much higher it's played, or how long it takes
        int band = -1, which = 0;
    };

    void plan (const Later& l) noexcept
    {
        for (auto& place : later)
            if (place.what == Later::nothing)
            {
                place = l;
                return;
            }
    }

    void carryOut() noexcept
    {
        for (auto& l : later)
        {
            if (l.what == Later::nothing || (l.wait -= controlStep) > 0)
                continue;
            switch (const auto now = std::exchange (l.what, Later::nothing))
            {
                case Later::bloom:
                    bloom (l.which, l.hz, l.loud, l.extra, l.band);
                    break;
                case Later::greetWithNote:
                    mallets.strike (malletNow, l.hz, l.loud, l.extra);
                    happened (glassNote, l.hz, l.extra);
                    break;
                case Later::greetWithDrop:
                    drops.drop (l.hz, l.loud, l.extra, 4.5f, 0.45f);
                    happened (waterDrop, l.hz, l.extra);
                    break;
                case Later::birdOnTheLeft:
                case Later::birdOnTheRight:
                    bird[now == Later::birdOnTheLeft ? 0 : 1].sing ((dewpoint::Bird::Syllable) l.which, l.hz, l.extra * chance.between (0.85f, 1.2f), 0.068f * l.loud);
                    happened (now == Later::birdOnTheLeft ? leftBird : rightBird, l.hz, now == Later::birdOnTheLeft ? -0.7f : 0.7f);
                    break;
                case Later::nothing:
                    break;
            }
        }
    }

    //==============================================================================
    void control (const KnobValues& k) noexcept
    {
        const auto step = controlStep / rate;
        const auto towards = [&] (Knob knob, float wanted)
        {
            // one that an LFO moves comes in small steps already
            auto& value = smoothed[(size_t) knob];
            value += (wanted - value) * (fresh ? 1.0f : (float) (1.0 - std::exp (-step / ((moving >> knob & 1u) != 0 ? 0.003 : 0.022))));
            return value;
        };
        const auto wasTide = tideNow;
        const auto g = towards (glass, k[glass]), d = towards (dew, k[dew]), s = towards (sky, k[sky]), shine = towards (gloss, k[gloss]),
                   r = towards (ripple, k[ripple]), b = towards (birds, k[birds]), m = towards (mix, k[mix]), db = towards (volume, volumeDb (k[volume]));
        mood = moodOf (towards (optimism, k[optimism]));
        tideNow = towards (tide, k[tide]);
        if (tideNow < 0.0005f)
            tideNow = 0.0f;
        rising = fresh ? 0.0f : rising + 0.02f * ((float) ((tideNow - wasTide) / step) - rising);
        malletNow = rotaryIndex (k[mallet], numMallets);
        dripping = (Dripping) rotaryIndex (k[drip], numDrippings);

        const auto aim = [&] (dewpoint::Glide& gain, float to) { if (fresh) gain.jump (to); gain.aim (to, controlStep); };
        const auto welcome = smooth (0.0f, 0.05f, greeting); // Hello is heard wherever the knobs are
        aim (gGlass, juce::jmax (amountOf (g), 0.8f * welcome));
        aim (gDew, juce::jmax (juce::jmin (1.0f, 12.0f * d) * (0.75f + 0.75f * d), 0.8f * welcome));
        aim (gChoir, 0.027f * juce::jmax (amountOf (s), 0.7f * welcome));
        aim (gAir, 0.80f * juce::jmax (std::pow (2.0f * s, 1.1f), 0.7f * welcome));
        aim (gEcho, 0.72f * std::pow (2.0f * r, 1.1f));
        aim (hop, 0.40f + 0.46f * r);
        aim (gBirds, amountOf (b));
        aim (gDry, juce::jmin (1.0f, 2.0f - 2.0f * m));
        aim (gWorld, juce::jmin (1.0f, 2.0f * m));
        aim (gVolume, std::pow (10.0f, 0.05f * db));
        aim (vowel, juce::jlimit (0.0f, 1.0f, 0.42f + 0.5f * mood + 0.25f * greeting));
        polish.set (shine, controlStep);
        water.set (tideNow, controlStep);
        air.set (1.1f + 8.6f * std::pow (s, 1.5f) + 2.0f * greeting);
        air.drifts (controlStep);
        ripples.set ((float) (45.0 / bpm * rate));
        ripples.sways (controlStep);
        greeting = greeting < 0.001f ? 0.0f : greeting - greeting * (float) (step / 1.4);

        isHeld = k[hang] >= 0.5f;
        loopLength = (int) (rate * juce::jlimit (0.06, 0.16, 15.0 / bpm));
        if (const bool pressed = k[hello] >= 0.5f; std::exchange (wasHello, pressed) != pressed && pressed)
            greet();
        fresh = false;

        carryOut();
        drizzle (d);
        if (--untilChoir < 0)
        {
            untilChoir = choirEvery - 1;
            conduct();
            letBirdsSing (b);
        }
    }

    //==============================================================================
    void happened (Happening what, float hz, float pan) noexcept
    {
        const auto at = (size_t) (eventsStart + 2 * (eventCount % eventsKept));
        lights[at].store ((float) (1000 * (int) what + juce::jlimit (0, 999, juce::roundToInt (400.0f * (pan + 1.0f)))), std::memory_order_relaxed);
        lights[at + 1].store (hz, std::memory_order_relaxed);
        eventCount = (eventCount + 1) % countTo;
        lights[eventNumber].store ((float) eventCount, std::memory_order_release);
    }

    void show() noexcept
    {
        lights[sounding].store (std::sqrt (loudness), std::memory_order_relaxed);
        lights[stuckness].store (stuck.isStuck() ? 1.0f : stuck.isCatchingUp() ? 2.0f : 0.0f, std::memory_order_relaxed);
    }

    //==============================================================================
    double rate = 44100.0, bpm = 120.0;
    int numCh = 2, controlStep = 32, untilControl = 0;
    bool ready = false, fresh = true;
    std::uint64_t moving = 0;

    Ear ear;
    dewpoint::Polish polish;
    dewpoint::Mallets mallets;
    dewpoint::Drops drops;
    dewpoint::Choir choir;
    std::array<dewpoint::Bird, 2> bird;
    dewpoint::Ripples ripples;
    dewpoint::Air air;
    dewpoint::Water water;
    dewpoint::Stuck stuck;
    dewpoint::Chance chance { 2007 };

    std::array<float, (size_t) numKnobs> smoothed {};
    dewpoint::Glide gGlass, gDew, gChoir, gAir, gEcho, gBirds, gDry, gWorld, gVolume, hop, vowel;
    float mood = 0.0f, tideNow = 0.0f, rising = 0.0f, greeting = 0.0f, breath = 0.0f, loudness = 0.0f;
    int malletNow = 0, loopLength = 4000;
    Dripping dripping = sixteenths;
    bool isHeld = false, wasHello = false;

    // the ear
    float pickLow = 0.0f, fast = 0.0f, slow = 0.0f, pickLowShare = 0.0f, fastUp = 0.0f, fastDown = 0.0f, slowly = 0.0f;
    int sincePick = longAgo, strikes = 0, looksSince = 0, untilLook = 0;
    float strongest = 0.0f;
    std::array<float, (size_t) Ear::bands> before {}, held {}, heldHz {};
    std::array<int, (size_t) Ear::bands> steady {}, streak {};
    std::array<bool, (size_t) Ear::bands> struck {};
    std::array<float, (size_t) Ear::most> struckHz {};

    // the harmony
    std::array<Tone, (size_t) mostTones> tones {};
    int toneCount = 0, ownCount = 0;
    float inTheAir = 0.0f, root = 329.63f;

    std::array<float, 20> ladder {};
    int untilDrip = 0, dripsDue = 0, rungs = 0, rung = 0, untilChoir = 0;
    static constexpr int choirEvery = 8; // control steps
    std::array<Later, 48> later;

    struct Remembered { float hz = 0.0f, gap = 0.0f; };
    std::array<Remembered, 6> phrase {};
    int phraseLength = 0, phraseGap = 0, songs = 0, untilSong = 0;
    bool isNewPhraseNote = false;

    int eventCount = 0;
    std::array<std::atomic<float>, (size_t) numLights> lights {};
};
} // namespace pe
