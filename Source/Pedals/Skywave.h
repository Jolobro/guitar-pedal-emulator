#pragma once

#include "Pedal.h"

#include <array>
#include <atomic>
#include <cmath>
#include <utility>
#include <vector>

namespace pe
{
/** Skywave: Jonah Audio's own Uni-Vibe, which can also behave like a radio losing its station. (The Uni-Vibe's inventor was
    after the sound of Radio Moscow fading in and out on shortwave; a skywave is a signal that arrives by way of the sky.)

    The real part: four phase-shift stages, each steered by a photocell, with one light bulb between them. The capacitors, the
    gains and the cells' resistances were measured on an original by Darabundit, Wedelich and Bischoff ("Digital grey box model of
    the Uni-Vibe effects pedal", DAFx 2019, table 1; the blocking capacitor is read off their figure 6). The bulb, and the way the
    cells lag behind it, is a model of our own, fitted to their figure 8 within about a tenth.

        guitar -> Fuzz -> preamp -> four stages, 1 to 8 times over -> Tuning -> Bend -> Mix with the dry sound -> Static -> + Noise -> Volume
                               ^------------------ Howl ------------------'

    It was designed on a listening page, and the user asked to keep everything it could do: the tests hold this class to that
    page's engine, in the nine settings the page had. So don't retune any of it. Two things differ on purpose. Bend is played
    through a delay that moves, and here that's no longer than the movement needs; a strum doesn't wait for it at all. And the
    page's Static had hiss and crackle in it: the user wanted only the octave up from it, and a knob of its own for the noise.

    Nothing is oversampled: the page wasn't, and the user likes it that way. */
class Skywave final : public Pedal
{
public:
    /** The message is stored two letters to a control, so that it's saved, undone and copied like any other setting. Noise came
        after it: a new knob goes to the end, or saved boards would load wrong. (`tear` is the knob called Static.) */
    enum Knob { speed, depth, mix, volume, bend, howl, tear, fuzz, spread, tuning, bulb, stages, surge, message, noise = message + 12, numKnobs };
    enum Move { throb, strum, blink, morse, loose, numMoves };
    static constexpr int messageParts = noise - message, messageLength = 2 * messageParts;
    static constexpr std::array<int, 4> stageCounts { 1, 2, 4, 8 };

    //==============================================================================
    // What the knobs mean

    static constexpr float topSpeed = 7.6f, topSpeedAt = 0.72f; // as fast as the original goes; past that, no real bulb could keep up
    static float speedHz (float v) { return v <= topSpeedAt ? 0.06f * std::pow (topSpeed / 0.06f, v / topSpeedAt) : topSpeed * std::pow (440.0f / topSpeed, (v - topSpeedAt) / (1.0f - topSpeedAt)); }
    static float speedKnob (float hz) { return hz <= topSpeed ? topSpeedAt * std::log (hz / 0.06f) / std::log (topSpeed / 0.06f) : topSpeedAt + (1.0f - topSpeedAt) * std::log (hz / topSpeed) / std::log (440.0f / topSpeed); }
    static float volumeDb (float v) { return 36.0f * v - 24.0f; }
    static float bendSemitones (float v) { return std::abs (v - 0.5f) < 0.012f ? 0.0f : 6.0f * v - 3.0f; }
    /** How far off the station Tuning is: nothing round the middle, then 0.08 Hz up to 300. */
    static float shiftHz (float v)
    {
        const auto t = 2.0f * v - 1.0f, off = (std::abs (t) - 0.03f) / 0.97f;
        return off <= 0.0f ? 0.0f : std::copysign (0.08f * std::pow (3750.0f, off), t);
    }

    static juce::String shiftText (float v)
    {
        const auto hz = shiftHz (v), size = std::abs (hz);
        return size <= 0.0f ? juce::String ("on the station")
                            : (hz > 0.0f ? "+" : "-") + juce::String (size, size < 9.995f ? 2 : 0) + " Hz" + (size >= 4.0f ? "" : hz > 0.0f ? ", falling forever" : ", rising forever");
    }

    static PedalInfo makeInfo()
    {
        const auto ten = [] (float v) { return juce::String (10.0f * v, 1); };
        std::vector<KnobSpec> knobs {
            { "Speed",  speedKnob (beat), [] (float v) { const auto hz = speedHz (v); return juce::String (hz, hz < 9.995f ? 2 : 0) + " Hz"; } },
            { "Depth",  0.8f, ten },
            { "Mix",    1.0f, [] (float v) { return v < 0.02f ? juce::String ("Vibrato") : v > 0.98f ? juce::String ("Chorus") : juce::String (juce::roundToInt (50.0f * v)) + "% dry"; } },
            { "Volume", (24.0f - 2.4f) / 36.0f, [] (float v) { const auto db = volumeDb (v); return (db > 0.05f ? "+" : "") + juce::String (std::abs (db) < 0.05f ? 0.0f : db, 1) + " dB"; } },
            { "Bend",   0.5f, [] (float v) { const auto st = bendSemitones (v); return juce::exactlyEqual (st, 0.0f) ? juce::String ("off") : (st > 0.0f ? "+" : "") + juce::String (st, 1) + " st"; } },
            { "Howl",   0.0f, ten },
            { "Static", 0.0f, ten },
            { "Fuzz",   0.0f, ten },
            { "Spread", 0.0f, [] (float v) { return juce::String (juce::roundToInt (180.0f * v)) + juce::String::fromUTF8 ("\xc2\xb0"); } },
            { "Tuning", 0.5f, shiftText },
            { "Bulb",   0.0f, [] (float v) { return juce::String (moveNames[(size_t) rotaryIndex (v, numMoves)]); } },
            { "Stages", 0.0f, [] (float v) { return juce::String (stageCounts[(size_t) rotaryIndex (v, 4)]) + "x"; } },
            { "Surge",  0.0f, [] (float v) { return juce::String (v >= 0.5f ? "On" : "Off"); } },
        };
        for (const auto* name : moveNames)
            knobs[bulb].rotaryNames.push_back (name);
        for (const auto count : stageCounts)
            knobs[stages].rotaryNames.push_back (juce::String (count) + "x");
        knobs[surge].isFootswitch = knobs[surge].isMomentary = true;

        std::vector<juce::String> help {
            "how fast the bulb pulses. The original tops out at 7.6 Hz. In the pale red part of the scale it's faster than any real bulb could go, and chords turn to metal.",
            "how far each pulse swings the light. The original calls it Intensity.",
            "fully left is Vibrato: only the moving sound. Fully right is Chorus: half of it dry, which is what makes notes cancel.",
            "how loud it comes out.",
            "the pitch follows the light, in semitones, like a hand on the tremolo arm. Left goes flat when the bulb flares, right goes sharp. In the middle it's off, and nothing holds your guitar up.",
            "feeds the sound back into itself. First it gets vocal, then it whistles along, and at the very top it sings by itself.",
            "the signal folds over whenever the light fades, the way a weak AM station does: clean while the bulb is bright, a torn octave up while it's dark.",
            "smooth fuzz in front of the bulb, with the same kind of clipping as the Test Drive.",
            "gives the right side a bulb of its own that runs late, up to the exact opposite of the left. Best on headphones.",
            "shifts every note by the same amount, like a shortwave radio that's slightly off the station. A little makes the sweep fall or rise forever. A lot turns chords into an alien broadcast.",
            "what makes the light move. Throb is the original: up fast, down slow. Strum stays dark until you play, then dies away at the rate set by Speed. Blink is hard on, hard off. Morse sends the message. Loose has a bad contact.",
            "how many times the sound goes through the four filters. 1x is the original. More means more gaps and a stretchier, more liquid sweep.",
            "too much current through the bulb. While you hold it, the speed and the howl run away. Let go and it calms down.",
        };
        const juce::String start ("SOS");
        for (int part = 0; part < messageParts; ++part)
        {
            knobs.push_back ({ "Message " + juce::String (2 * part + 1) + "-" + juce::String (2 * part + 2), packLetters (letterOf (start, 2 * part), letterOf (start, 2 * part + 1)),
                               [] (float v) { const auto [a, b] = unpackLetters (v); return "\"" + (juce::String::charToString (a) + juce::String::charToString (b)).trimEnd() + "\""; } });
            knobs.back().isText = true;
            help.push_back ("two letters of the message that the bulb sends in Morse code.");
        }
        knobs.push_back ({ "Noise", 0.0f, ten });
        help.push_back ("the hiss and crackle of a radio, louder while the light is down. It's there while you play and dies away when you stop.");
        return withHelp ({ "skywave", "Skywave", "Jonah Audio", juce::Colour (0xffdcece4), juce::Colour (0xff10343b), std::move (knobs) }, help);
    }

    //==============================================================================
    // The message

    /** Letters and numbers have a Morse code, and a space makes a longer gap. Anything else can be typed, but it's skipped. */
    static KnobValues withMessage (KnobValues k, const juce::String& text)
    {
        for (int part = 0; part < messageParts; ++part)
            k[(size_t) (message + part)] = packLetters (letterOf (text, 2 * part), letterOf (text, 2 * part + 1));
        return k;
    }
    static juce::String messageIn (const KnobValues& k)
    {
        juce::String text;
        for (int part = 0; part < messageParts; ++part)
        {
            const auto [a, b] = unpackLetters (k[(size_t) (message + part)]);
            text << juce::String::charToString (a) << juce::String::charToString (b);
        }
        return text.trimEnd();
    }

    /** A message as a row of light (true) and dark, each as long as one dot. */
    struct Code
    {
        std::array<bool, 640> lit {}; // 24 zeros, the longest there is, take 532
        int length = 0;

        void write (const KnobValues& k) noexcept
        {
            length = 0;
            bool inWord = false;
            for (int i = 0; i < messageLength; ++i)
            {
                const auto [first, second] = unpackLetters (k[(size_t) (message + i / 2)]);
                const auto letter = i % 2 == 0 ? first : second;
                if (letter == ' ')
                {
                    if (std::exchange (inWord, false))
                        add (false, 4);
                }
                else if (const auto* marks = codeOf (letter))
                {
                    inWord = true;
                    for (; *marks != 0; ++marks)
                    {
                        add (true, *marks == '-' ? 3 : 1);
                        add (false, 1);
                    }
                    add (false, 2);
                }
            }
            if (inWord)
                add (false, 4);
            if (length == 0) // nothing to send: it just blinks
            {
                add (true, 1);
                add (false, 1);
            }
        }

    private:
        void add (bool light, int dots) noexcept
        {
            while (--dots >= 0 && length < (int) lit.size())
                lit[(size_t) length++] = light;
        }
    };

    static const char* codeOf (juce::juce_wchar letter) noexcept
    {
        static constexpr const char* letters[] { ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---", "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-",
                                                 "..-", "...-", ".--", "-..-", "-.--", "--.." };
        static constexpr const char* digits[] { "-----", ".----", "..---", "...--", "....-", ".....", "-....", "--...", "---..", "----." };
        return letter >= 'a' && letter <= 'z' ? letters[letter - 'a'] : letter >= 'A' && letter <= 'Z' ? letters[letter - 'A'] : letter >= '0' && letter <= '9' ? digits[letter - '0'] : nullptr;
    }

    //==============================================================================
    void prepare (double newSampleRate, int, int numChannels) override
    {
        rate = newSampleRate;
        numCh = juce::jlimit (1, 2, numChannels);
        for (auto& side : sides)
            side.line.assign ((size_t) std::ceil (rate * 0.25), 0.0f);
        past.assign ((size_t) std::ceil (rate * 9.0), 0.0f); // half of the slowest pulse, for Spread
        ready = true;
        reset();
    }

    void reset() override
    {
        for (size_t s = 0; s < sides.size(); ++s)
            sides[s].reset (s == 0 ? 11u : 29u);
        std::fill (past.begin(), past.end(), 0.0f);
        pastAt = 0;
        now = {};
        phase = surging = fast = slow = flare = flareTo = codeAt = wander = wanderTo = awake = 0.0;
        since = 1.0e9;
        open = 1.0;
        loudness = 0.0;
        chance = Chance (5);
        contacts.clear();
        contact = {};
        untilControl = 0;
        fresh = true;
        for (auto& l : lights)
            l.store (0.0f, std::memory_order_relaxed);
    }

    void setMoving (std::uint64_t knobs) override { moving = knobs; }

    void process (juce::dsp::AudioBlock<float> block, const KnobValues& knobs) override
    {
        if (! ready)
            return;
        const auto channels = juce::jmin ((size_t) numCh, block.getNumChannels()), samples = block.getNumSamples();
        std::array<float*, 2> io { block.getChannelPointer (0), channels > 1 ? block.getChannelPointer (1) : nullptr };

        auto power = 0.0;
        for (size_t i = 0; i < samples; ++i)
        {
            if (--untilControl < 0)
            {
                control (knobs);
                untilControl = controlStep - 1;
            }
            const auto left = (double) io[0][i], right = io[1] != nullptr ? (double) io[1][i] : left;
            const auto played = 0.5 * (left + right);

            now.struck = false;
            const auto light = drive (played);
            past[(size_t) pastAt] = (float) light;
            const auto late = past[(size_t) (pastAt >= now.wait ? pastAt - now.wait : pastAt - now.wait + (int) past.size())];
            if (++pastAt == (int) past.size())
                pastAt = 0;

            // the noise is there while the guitar is, and for a moment after
            awake = std::abs (played) > 0.001 ? 1.0 : awake * now.sleep;

            // a change of Stages fades out, changes, settles for a moment and fades in again instead of clicking
            const bool change = now.wantedSets != now.sets;
            open = juce::jmin (1.0, open + (change ? -per.fade : per.fade));
            const auto heard = juce::jmax (0.0, open), gap = heard * heard * (3.0 - 2.0 * heard);
            if (change && open <= 0.0)
            {
                open = -0.75;
                now.sets = now.wantedSets;
                for (auto& side : sides)
                    side.clearStages (4);
                pushHowl();
            }

            io[0][i] = (float) (sides[0].run (preamp (left, sides[0]), restingVolts + now.swing * light, now, per, rate, awake) * gap * now.volume);
            if (io[1] != nullptr)
                io[1][i] = (float) (sides[1].run (preamp (right, sides[1]), restingVolts + now.swing * (double) late, now, per, rate, awake) * gap * now.volume);
            power += (double) io[0][i] * io[0][i];
        }
        if (samples > 0)
            loudness += (power / (double) samples - loudness) * (1.0 - std::exp (-(double) samples / (0.05 * rate)));
        show (channels > 1);
    }

    //==============================================================================
    // What the panel draws

    /** One side of the pedal at this moment. */
    struct Look
    {
        float heat = 0.0f;              // the bulb: 0 dark .. 1 bright
        std::array<float, 4> corners {}; // where the four stages turn the sound over, in Hz
        float angle = 0.0f;             // how far Tuning has turned it, in radians
        static constexpr int size = 6;
    };
    /** Lights 0 to 5 are the left side's Look, 6 to 11 the right side's; then how strongly the sound is fed back, and how
        loud it comes out (about its RMS level). */
    enum Light { leftLook = 0, rightLook = Look::size, howling = 2 * Look::size, sounding, numLights };
    float light (int index) const override { return juce::isPositiveAndBelow (index, (int) numLights) ? lights[(size_t) index].load (std::memory_order_relaxed) : 0.0f; }

    template <typename GetLight>
    static Look lookFrom (GetLight&& get, int first)
    {
        Look l;
        l.heat = get (first);
        for (int i = 0; i < 4; ++i)
            l.corners[(size_t) i] = get (first + 1 + i);
        l.angle = get (first + 5);
        return l;
    }

    /** How loud a frequency comes through one side right now. */
    static float response (float hz, const Look& look, float feedback, int sets, float mixKnob) noexcept
    {
        double re = 1.0, im = 0.0;
        const auto times = [&] (double a, double b) { re = std::exchange (im, re * b + im * a) * -b + re * a; };
        for (size_t i = 0; i < 4; ++i)
        {
            const auto r = hz / juce::jmax (0.01, (double) look.corners[i]), d = 1.0 + r * r;
            times ((cells[i].low() - cells[i].high * r * r) / d, -(cells[i].low() + cells[i].high) * r / d);
            for (int set = 1; set < sets; ++set)
                times ((1.0 - r * r) / d, -2.0 * r / d);
        }
        if (look.angle != 0.0f)
            times (std::cos (look.angle), std::sin (look.angle));
        if (feedback > 0.001f) // round the loop, through its two filters
        {
            const auto u = hz / loopTop, v = loopBottom / hz, d = (1.0 + u * u) * (1.0 + v * v), a = (1.0 + u * v) / d, b = (v - u) / d;
            const auto lr = 1.0 - feedback * (re * a - im * b), li = -feedback * (re * b + im * a), m = juce::jmax (0.004, lr * lr + li * li);
            const auto was = re;
            re = (re * lr + im * li) / m;
            im = (im * lr - was * li) / m;
        }
        const auto dry = 0.5 * mixKnob, wet = 1.0 - dry;
        return (float) std::hypot (dry + wet * re, wet * im);
    }

    /** How late a side's effect comes out just now, in samples: only Bend holds it up. */
    double heldUp (int side) const noexcept { return sides[(size_t) side].bending > 0.0005 ? sides[(size_t) side].held : 0.0; }

private:
    static constexpr float beat = 4.0f / 2.993f; // one pulse a beat at the page's 80 beats a minute
    static constexpr std::array<const char*, numMoves> moveNames { "Throb", "Strum", "Blink", "Morse", "Loose" };

    static juce::juce_wchar letterOf (const juce::String& text, int i) { const auto c = i < text.length() ? text[i] : (juce::juce_wchar) ' '; return c >= 32 && c < 127 ? c : (juce::juce_wchar) ' '; }
    static constexpr int alphabet = 95; // everything on an American keyboard
    static float packLetters (juce::juce_wchar a, juce::juce_wchar b) { return (float) ((int) (a - 32) * alphabet + (int) (b - 32)) / (float) (alphabet * alphabet - 1); }
    static std::pair<char, char> unpackLetters (float v) noexcept
    {
        const auto n = juce::jlimit (0, alphabet * alphabet - 1, juce::roundToInt (v * (float) (alphabet * alphabet - 1)));
        return { (char) (n / alphabet + 32), (char) (n % alphabet + 32) };
    }

    //==============================================================================
    /** One stage and its photocell. */
    struct Cell
    {
        double c;                 // the stage's capacitor
        double plain, high;       // the gains of its two legs; far above its corner only the second is left, upside down
        double bright, dark;      // the cell's resistance in full light and with none
        double recovery;          // how fast that climbs back once the light goes, in ohms a second

        constexpr double share() const { return c / (c + blocking); }
        constexpr double low() const { return plain * (1.0 - share()) - high * share(); } // the gain far below the corner
        constexpr double together() const { return c * blocking / (c + blocking); }
        static constexpr double blocking = 1.8e-6;
    };
    static constexpr std::array<Cell, 4> cells { Cell { 15.0e-9, 1.01, 1.11, 11060.0, 2.96e6, 10.0e6 }, Cell { 220.0e-9, 0.98, 1.09, 5960.0, 2.75e6, 5.1e6 },
                                                 Cell { 470.0e-12, 0.97, 1.10, 6680.0, 3.52e6, 7.1e6 }, Cell { 4.7e-9, 0.95, 1.09, 5400.0, 4.41e6, 5.35e6 } };
    static constexpr double inSeries = 4700.0; // with each cell
    static constexpr double restingVolts = 0.422, fullSwing = 0.545, filament = 0.0245 /* seconds */, brightness = 4.3;
    static constexpr double loopTop = 1700.0, loopBottom = 85.0; // Howl's two filters, Hz
    static constexpr int controlStep = 32;

    /** A row of chances that's the same every time, so that a bounce repeats. */
    struct Chance
    {
        explicit Chance (std::uint32_t s = 1) : seed (s) {}
        double next() noexcept
        {
            seed += 0x6D2B79F5u;
            auto t = (seed ^ (seed >> 15)) * (1u | seed);
            t = (t + (t ^ (t >> 7)) * (61u | t)) ^ t;
            return (double) (t ^ (t >> 14)) / 4294967296.0;
        }
        std::uint32_t seed;
    };

    /** Shares per sample that the page used at 44.1 kHz, made to take as long at any other rate. */
    struct PerSample
    {
        double pick = 0.0, tuning = 0.0, bending = 0.0, fade = 0.0, spark = 0.0, hiss = 1.0;
        void set (double sampleRate) noexcept
        {
            const auto at = [&] (double share) { return 1.0 - std::pow (1.0 - share, 44100.0 / sampleRate); };
            pick = at (0.08);
            tuning = at (0.002);
            bending = at (0.001);
            fade = 1.0 / (0.004 * sampleRate);
            spark = 1.0 - at (0.14);
            hiss = std::sqrt (sampleRate / 44100.0); // spread over more treble that nobody hears
        }
    };

    /** Everything that's worked out every 32 samples. */
    struct Controls
    {
        double hz = 0.0, depth = 0.0, mix = 0.0, db = 0.0, bend = 0.0, howl = 0.0, weak = 0.0, noise = 0.0, fuzz = 0.0, spread = 0.0; // the smoothed knobs
        double speed = 1.0, hurry = 1.0, swing = 0.0, shift = 0.0, volume = 1.0;
        double feedback = 0.0, howlNow = 0.0, loopLow = 0.0, loopHigh = 0.0;
        double bendRoom = 1.0, bendHome = 0.0, usual = 0.0;
        double wet = 0.5, dry = 0.5, even = 1.0;
        double push = 1.0, fuzzed = 0.0, calm = 1.0, fuzzTone = 0.0;
        double weakGain = 1.0, levelUp = 0.0, levelDown = 0.0, dcSpeed = 0.0, bandLow = 0.0, bandHigh = 0.0;
        double hiss = 0.0, crackle = 0.0, sparks = 0.0, noiseLow = 0.0, noiseHigh = 0.0, sleep = 0.0;
        int sets = 1, wantedSets = 1, wait = 0;
        Move move = throb;
        bool struck = false; // a strum, on this very sample
    };

    /** Four sections in a row that leave the level alone. Two different rows are a quarter turn apart at every frequency, which
        is what it takes to shift them all by the same number of hertz. */
    struct Turner
    {
        explicit Turner (const std::array<double, 4>& roots) { for (size_t i = 0; i < 4; ++i) k[i] = roots[i] * roots[i]; }
        void reset() noexcept { m = {}; before = 0.0; }
        double run (double x) noexcept
        {
            for (size_t i = 0; i < 4; ++i)
            {
                auto* s = m.data() + 4 * i;
                const auto y = k[i] * (x + s[3]) - s[1];
                s[1] = std::exchange (s[0], x);
                s[3] = std::exchange (s[2], y);
                x = y;
            }
            return x;
        }
        double runLate (double x) noexcept { return std::exchange (before, run (x)); }

        std::array<double, 4> k;
        std::array<double, 16> m {};
        double before = 0.0;
        static constexpr std::array<double, 4> first { 0.6923878, 0.9360654322959, 0.9882295226860, 0.9987488452737 }, second { 0.4021921162426, 0.8561710882420, 0.9722909545651, 0.9952884791278 };
    };

    //==============================================================================
    /** One side of the stereo picture, with a bulb of its own. */
    struct Side
    {
        void reset (std::uint32_t seed) noexcept
        {
            heat = restingVolts;
            conductance.fill (1.0 / 300000.0);
            position = usual = 0.4;
            clearStages (0);
            back = backLow = backHigh = angle = off = 0.0;
            turnA.reset();
            turnB.reset();
            turnDry.reset();
            std::fill (line.begin(), line.end(), 0.0f);
            write = 0;
            bending = spare = jump = jumpFrom = 0.0;
            delay = held = 2.0;
            level = dc = hp = lp1 = lp2 = spark = noiseHp = noiseLp1 = noiseLp2 = fuzzLow = 0.0;
            chance = Chance (seed);
        }
        void clearStages (size_t from) noexcept { std::fill (memory.begin() + (std::ptrdiff_t) from, memory.end(), 0.0); }

        double run (double x, double volts, const Controls& p, const PerSample& shares, double fs, double lively) noexcept
        {
            light (volts, p.hurry / fs);
            std::array<double, 4> corner;
            for (size_t i = 0; i < 4; ++i)
            {
                const auto g = std::tan (juce::jmin (1.45, 0.5 / (fs * cells[i].together() * (1.0 / conductance[i] + inSeries))));
                corner[i] = g / (1.0 + g);
            }

            // the stages, with what came out of them fed back in (Howl)
            auto y = x + back * p.feedback;
            for (size_t set = 0, j = 0; set < (size_t) p.sets; ++set)
                for (size_t i = 0; i < 4; ++i, ++j)
                {
                    const auto v = (y - memory[j]) * corner[i], low = v + memory[j];
                    memory[j] = low + v;
                    y = set == 0 ? cells[i].low() * low - cells[i].high * (y - low) : 2.0 * low - y;
                }

            // off the station (Tuning)
            auto dry = x;
            off += ((p.shift != 0.0 ? 1.0 : 0.0) - off) * shares.tuning;
            if (off > 0.0005)
            {
                angle += juce::MathConstants<double>::twoPi * p.shift / fs;
                if (angle > juce::MathConstants<double>::twoPi)
                    angle -= juce::MathConstants<double>::twoPi;
                else if (angle < 0.0)
                    angle += juce::MathConstants<double>::twoPi;
                const auto shifted = turnA.runLate (y) * std::cos (angle) - turnB.run (y) * std::sin (angle);
                y += (shifted - y) * off;
                dry += (turnDry.runLate (dry) - dry) * off;
            }

            backLow += (y - backLow) * p.loopLow;
            backHigh += (backLow - backHigh) * p.loopHigh;
            back = std::tanh ((backLow - backHigh) * 3.4) / 3.4;

            y = bent (y, p, shares, fs);
            const auto out = (y * p.wet + dry * p.dry) * p.even;
            return (p.weak > 0.001 ? received (out, p) : out) + (p.noise > 0.001 ? lively * airwaves (p, shares) : 0.0);
        }

        /** What the bulb does to the cells. A cell takes to the light quickly and is slow to recover in the dark. */
        void light (double volts, double seconds) noexcept
        {
            heat += (juce::jlimit (0.0, 1.0, volts) - heat) * juce::jmin (1.0, seconds / filament);
            const auto shine = std::pow (heat, brightness);
            for (size_t i = 0; i < 4; ++i)
            {
                const auto wanted = shine / cells[i].bright + 1.0 / cells[i].dark;
                conductance[i] = (conductance[i] + seconds * cells[i].recovery * wanted * wanted) / (1.0 + seconds * cells[i].recovery * conductance[i]);
            }
            position = juce::jlimit (0.0, 1.0, 1.0 + std::log (conductance[0] * cells[0].bright) / range); // 0 in the dark, 1 in full light, in even steps to the ear
        }

        /** The pitch follows the light (Bend): it goes through a delay, and is sharp while that gets shorter and flat while it
            gets longer. */
        double bent (double y, const Controls& p, const PerSample& shares, double fs) noexcept
        {
            line[(size_t) write] = (float) y;
            usual += (position - usual) * p.usual;
            bending += ((p.bend != 0.0 ? 1.0 : 0.0) - bending) * shares.bending;
            if (bending > 0.0005)
            {
                const auto away = (delay - p.bendRoom) / p.bendRoom;
                if (p.bend != 0.0) // (switched off, it stays where it is and fades out)
                    delay += 1.0 - std::pow (2.0, p.bend * juce::jlimit (-1.3, 1.3, 2.0 * (position - usual)) / 12.0) - (delay - p.bendRoom) * p.bendHome * (1.0 + 6.0 * away * away);
                delay = juce::jlimit (2.0, (double) line.size() - 8.0, delay);
                // Only as late as the movement needs: what this swing never uses is taken off, slowly enough that nobody hears it...
                spare = juce::jmin (spare + 0.0006, delay - 2.0);
                // ...and when a strum starts a bend downwards, the new chord skips the queue, under cover of its own attack
                if (const auto soon = 0.003 * fs; p.struck && p.bend < 0.0 && delay - spare > soon + 0.001 * fs)
                {
                    jumpFrom = delay - spare - soon;
                    jump = 1.0;
                    spare = delay - soon;
                }
                held = delay - spare;
                auto late = read (held);
                if (jump > 0.0)
                {
                    late += (read (held + jumpFrom) - late) * jump * jump * (3.0 - 2.0 * jump);
                    jump -= 1.0 / (0.005 * fs);
                }
                y += (late - y) * bending;
            }
            else
            {
                delay = p.bendRoom;
                spare = delay - 2.0;
                held = 2.0;
                jump = 0.0;
            }
            if (++write == (int) line.size())
                write = 0;
            return y;
        }

        /** Between the samples, on a smooth curve through four of them. */
        double read (double late) const noexcept
        {
            const auto n = (int) line.size();
            const auto at = (double) write - late + 2.0 * n;
            const auto i = (int) at;
            const auto f = at - i;
            const auto sample = [&] (int k) { return (double) line[(size_t) (k % n)]; };
            const auto a = sample (i - 1), b = sample (i), c = sample (i + 1), d = sample (i + 2);
            return b + 0.5 * f * (c - a + f * (2.0 * a - 5.0 * b + 4.0 * c - d + f * (3.0 * (b - c) + d - a)));
        }

        /** A weak signal (Static): an AM radio folds the sound over whenever the station fades below it. */
        double received (double out, const Controls& p) noexcept
        {
            const auto size = std::abs (out);
            level += (size - level) * (size > level ? p.levelUp : p.levelDown);
            const auto fade = juce::jlimit (0.0, 1.0, 1.15 - p.weak * 1.75 * (1.0 - position)), carrier = 1.3 * level * fade;
            auto r = std::abs (carrier + out) - carrier;
            dc += (r - dc) * p.dcSpeed;
            r -= dc;
            hp += (r - hp) * p.bandLow;
            r -= hp;
            lp1 += (r - lp1) * p.bandHigh;
            lp2 += (lp1 - lp2) * p.bandHigh;
            return out + (lp2 * p.weakGain - out) * juce::jmin (1.0, 8.0 * p.weak);
        }

        /** Hiss and crackle as they come out of a small radio (Noise). They come up while the light is down, when a real set turns
            itself up to look for its station. */
        double airwaves (const Controls& p, const PerSample& shares) noexcept
        {
            const auto lost = 1.2 - juce::jlimit (0.0, 1.0, 1.15 - 1.75 * (1.0 - position));
            const auto hiss = chance.next() - 0.5;
            if (chance.next() < p.sparks * (0.1 + lost))
                spark = 0.5 * hiss;
            spark *= shares.spark;
            const auto x = lost * (hiss * p.hiss * shares.hiss + spark * p.crackle);
            noiseHp += (x - noiseHp) * p.noiseLow;
            noiseLp1 += (x - noiseHp - noiseLp1) * p.noiseHigh;
            noiseLp2 += (noiseLp1 - noiseLp2) * p.noiseHigh;
            return noiseLp2;
        }

        double heat = 0.0, position = 0.4;
        const double range = std::log (cells[0].dark / cells[0].bright);
        std::array<double, 4> conductance {};
        std::array<double, 32> memory {}; // of 8 x 4 stages
        double back = 0.0, backLow = 0.0, backHigh = 0.0;
        Turner turnA { Turner::first }, turnB { Turner::second }, turnDry { Turner::first };
        double angle = 0.0, off = 0.0;
        std::vector<float> line;
        int write = 0;
        double delay = 2.0, held = 2.0, spare = 0.0, usual = 0.4, bending = 0.0, jump = 0.0, jumpFrom = 0.0;
        double level = 0.0, dc = 0.0, hp = 0.0, lp1 = 0.0, lp2 = 0.0, spark = 0.0, noiseHp = 0.0, noiseLp1 = 0.0, noiseLp2 = 0.0, fuzzLow = 0.0;
        Chance chance;
    };

    //==============================================================================
    void control (const KnobValues& k) noexcept
    {
        const auto step = (double) controlStep / rate;
        const auto towards = [&] (double& value, double wanted, int knob)
        {
            // one that an LFO moves comes in small steps already
            const auto seconds = (moving >> knob & 1u) != 0 ? 0.003 : 0.022;
            value += (wanted - value) * (fresh ? 1.0 : 1.0 - std::exp (-step / seconds));
        };
        auto& p = now;
        towards (p.hz, speedHz (k[speed]), speed);
        towards (p.depth, k[depth], depth);
        towards (p.mix, k[mix], mix);
        towards (p.db, volumeDb (k[volume]), volume);
        towards (p.bend, bendSemitones (k[bend]), bend);
        towards (p.howl, k[howl], howl);
        towards (p.weak, k[tear], tear);
        towards (p.noise, k[noise], noise);
        towards (p.fuzz, k[fuzz], fuzz);
        towards (p.spread, k[spread], spread);
        if (std::abs (bendSemitones (k[bend])) < 0.02f)
            p.bend = 0.0;

        p.move = (Move) rotaryIndex (k[bulb], numMoves);
        p.wantedSets = stageCounts[(size_t) rotaryIndex (k[stages], 4)];
        if (std::exchange (fresh, false))
        {
            p.sets = p.wantedSets;
            per.set (rate);
            newMessage (k);
        }
        else if (! std::equal (sent.begin(), sent.end(), k.begin() + message))
            newMessage (k);

        // Surge: it takes a second to run away, and half of one to calm down
        const bool pressed = k[surge] >= 0.5f;
        surging += ((pressed ? 1.0 : 0.0) - surging) * (1.0 - std::exp (-step / (pressed ? 0.9 : 0.4)));
        const auto run = surging < 0.001 ? 0.0 : surging;
        p.speed = juce::jmin (900.0, p.hz * std::pow (juce::jmax (3.0, 55.0 / p.hz), run));
        p.howlNow = p.howl + juce::jmax (0.0, 0.9 - p.howl) * run * 0.85;
        pushHowl();

        const auto share = [&] (double hz) { return 1.0 - std::exp (-juce::MathConstants<double>::twoPi * hz / rate); };
        p.hurry = juce::jmax (1.0, p.speed / topSpeed);
        p.swing = fullSwing * (p.depth + (1.0 - p.depth) * run);
        p.shift = shiftHz (k[tuning]);
        p.loopLow = share (loopTop);
        p.loopHigh = share (loopBottom);
        // Turning Bend makes room for a wider swing at once, and takes it away slowly, while that dies down. Nobody has to hear it.
        auto room = rate * (0.002 + 0.0085 * juce::jmin (3.0, std::abs (p.bend)));
        if (room < p.bendRoom)
            room = p.bendRoom + (room - p.bendRoom) * (1.0 - std::exp (-step / 0.35));
        for (auto& side : sides)
        {
            const auto by = juce::jmax (room - p.bendRoom, 2.0 - side.delay);
            side.delay += by;
            side.spare += by;
        }
        p.bendRoom = room;
        p.bendHome = 1.4 / rate;
        p.usual = 0.7 / rate;
        p.wet = 1.0 - 0.5 * p.mix;
        p.dry = 0.5 * p.mix;
        p.even = 1.0 / std::sqrt (p.wet * p.wet + p.dry * p.dry) / (1.0 + 0.8 * p.howlNow * p.howlNow);
        p.push = std::pow (10.0, p.fuzz * 44.0 / 20.0);
        p.fuzzed = juce::jmin (1.0, 12.0 * p.fuzz);
        p.calm = 0.13 / std::tanh (0.13 * p.push);
        p.fuzzTone = share (3000.0);
        p.weakGain = 1.0 + 0.5 * p.weak;
        p.levelUp = 1.0 - std::exp (-1.0 / (0.002 * rate));
        p.levelDown = 1.0 - std::exp (-1.0 / (0.22 * rate));
        p.dcSpeed = juce::MathConstants<double>::twoPi * 25.0 / rate;
        p.bandLow = share (20.0 + 330.0 * p.weak * p.weak);
        p.bandHigh = share (juce::jmin (0.45 * rate, 15000.0 * std::pow (0.24, p.weak)));
        p.hiss = 0.815 * p.noise * p.noise * p.noise; // at 3 it's what the page had with Static all the way up, at 10 the guitar has to fight it
        p.crackle = 4.0 * p.noise * p.noise;
        p.sparks = 14.0 / rate; // so many a second
        p.noiseLow = share (350.0);
        p.noiseHigh = share (3600.0);
        p.sleep = std::exp (-1.0 / (0.6 * rate));
        p.volume = std::pow (10.0, p.db / 20.0);
        p.wait = juce::jlimit (0, (int) past.size() - 2, juce::roundToInt (p.spread * 0.5 * rate / p.speed));
    }

    void pushHowl() noexcept { now.feedback = now.howlNow * (now.howlNow > 0.9 ? 1.0 + 2.2 * (now.howlNow - 0.9) : 1.0) * 0.96 / std::pow ((double) now.sets, 0.12); }

    void newMessage (const KnobValues& k) noexcept
    {
        std::copy_n (k.begin() + message, sent.size(), sent.begin());
        code.write (k);
        codeAt = 0.0;
    }

    /** Fuzz, and then the preamp's own lopsided warmth. */
    double preamp (double x, Side& side) const noexcept
    {
        if (now.fuzzed > 0.0)
        {
            side.fuzzLow += (std::tanh (x * now.push) - side.fuzzLow) * now.fuzzTone;
            x += (side.fuzzLow * now.calm * 1.25 - x) * now.fuzzed;
        }
        return (std::tanh (1.15 * x + 0.09) - 0.0897578) * 0.8768;
    }

    /** What moves the bulb: -1 dark, 1 bright. */
    double drive (double x) noexcept
    {
        auto hz = now.speed;
        if (now.move == loose)
            hz = shaken (hz);
        phase += hz / rate;
        if (phase >= 1.0)
            phase -= std::floor (phase);

        switch (now.move)
        {
            case strum: // every pick lights it, then it dies away
            {
                const auto size = std::abs (x);
                fast += (size - fast) * (size > fast ? per.pick : 30.0 / rate);
                slow += (fast - slow) * 9.0 / rate;
                since += 1.0;
                if (fast > 1.55 * slow + 0.012 && since > 0.11 * rate)
                {
                    since = 0.0;
                    now.struck = true;
                    flareTo = juce::jlimit (0.0, 1.0, 0.62 + fast * 1.3);
                }
                if (flareTo > 0.0)
                {
                    flare += (flareTo - flare) * 260.0 / rate;
                    if (flare > flareTo * 0.95)
                        flareTo = 0.0;
                }
                else
                    flare -= flare * hz / (0.42 * rate);
                return 2.0 * flare - 1.0;
            }
            case blink:
                return phase < 0.5 ? 1.0 : -1.3;
            case morse:
                codeAt += 2.0 * hz / rate;
                if (codeAt >= code.length)
                    codeAt -= code.length;
                return code.lit[(size_t) juce::jlimit (0, code.length - 1, (int) codeAt)] ? 1.0 : -1.3;
            case loose:
                if (contact.isStuck)
                    return contact.value;
                break;
            case throb:
            case numMoves:
                break;
        }
        return std::sin (juce::MathConstants<double>::twoPi * phase);
    }

    /** A bulb with a bad contact: now and then it flickers, goes out or flares, and it never keeps quite the same time. */
    double shaken (double hz) noexcept
    {
        wander += (wanderTo - wander) * 3.0 / rate;
        if (chance.next() < 1.5 / rate)
            wanderTo = 2.0 * chance.next() - 1.0;
        hz *= std::pow (2.0, 0.9 * wander);
        if (--contact.samples <= 0.0)
        {
            if (contacts.isEmpty())
            {
                constexpr auto out = -1.7;
                const auto kind = chance.next(), beatLength = rate / juce::jlimit (0.4, 8.0, hz);
                contacts.add ({ false, 0.0, beatLength * (0.35 + 1.5 * chance.next()) });
                if (kind < 0.6)
                    for (int i = 2 + (int) (6.0 * chance.next()); i > 0; --i)
                    {
                        contacts.add ({ true, out, rate * (0.02 + 0.09 * chance.next()) });
                        const bool full = chance.next() < 0.5;
                        contacts.add ({ full, 1.0, rate * (0.015 + 0.07 * chance.next()) });
                    }
                else if (kind < 0.85)
                    contacts.add ({ true, out, beatLength * (0.25 + 0.6 * chance.next()) });
                else
                    contacts.add ({ true, 1.1, rate * (0.08 + 0.2 * chance.next()) });
            }
            contact = contacts.take();
        }
        return hz;
    }

    void show (bool stereo) noexcept
    {
        for (int s = 0; s < 2; ++s)
        {
            const auto& side = sides[stereo ? (size_t) s : 0];
            const auto put = [&] (int i, double v) { lights[(size_t) (s * Look::size + i)].store ((float) v, std::memory_order_relaxed); };
            put (0, side.heat);
            for (int i = 0; i < 4; ++i)
                put (1 + i, 1.0 / (juce::MathConstants<double>::twoPi * cells[(size_t) i].together() * (1.0 / side.conductance[(size_t) i] + inSeries)));
            put (5, side.off > 0.01 ? side.angle : 0.0);
        }
        lights[howling].store ((float) now.feedback, std::memory_order_relaxed);
        lights[sounding].store ((float) std::sqrt (loudness), std::memory_order_relaxed);
    }

    //==============================================================================
    /** How the contact is, and for how long. */
    struct Contact { bool isStuck = false; double value = 0.0, samples = 0.0; };
    struct Contacts
    {
        void clear() noexcept { from = to = 0; }
        bool isEmpty() const noexcept { return from == to; }
        void add (const Contact& c) noexcept { if (to < all.size()) all[to++] = c; }
        Contact take() noexcept { const auto c = all[from++]; if (from == to) clear(); return c; }
        std::array<Contact, 16> all {};
        size_t from = 0, to = 0;
    };

    double rate = 44100.0;
    int numCh = 2;
    bool ready = false, fresh = true;
    std::uint64_t moving = 0;
    int untilControl = 0;
    Controls now;
    PerSample per;
    std::array<Side, 2> sides;

    std::vector<float> past; // what the left bulb was told, for the right one
    int pastAt = 0;
    double phase = 0.0, surging = 0.0, open = 1.0, awake = 0.0, loudness = 0.0;
    double fast = 0.0, slow = 0.0, since = 1.0e9, flare = 0.0, flareTo = 0.0;
    Code code;
    double codeAt = 0.0;
    std::array<float, (size_t) messageParts> sent {};
    Chance chance { 5 };
    double wander = 0.0, wanderTo = 0.0;
    Contacts contacts;
    Contact contact;
    std::array<std::atomic<float>, (size_t) numLights> lights {};
};
} // namespace pe
