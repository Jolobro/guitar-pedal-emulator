// Skywave tests. Included by EngineTests.cpp (uses its helpers; run alone with --skywave, or one part of it with --skywave=2).

namespace skywavetests
{
namespace
{
using juce::String;
using S = pe::Skywave;
using Sound = juce::AudioBuffer<float>;

/** Plucked chords, half a second each: what the reference numbers below were made from. */
Sound chords (double seconds = 2.0, double rate = 44100.0, int channels = 2)
{
    static constexpr double notes[2][5] { { 138.59, 207.65, 277.18, 329.63, 493.88 }, { 103.83, 155.56, 207.65, 246.94, 369.99 } };
    Sound b (channels, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto t = i / rate, since = std::fmod (t, 0.5);
        auto v = 0.0;
        for (int string = 0; string < 5; ++string)
            for (int h = 1; h <= 6; ++h)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * h * notes[(int) std::floor (t / 0.5) % 2][string] * t) / h * std::exp (-(1.5 + 0.6 * h) * since);
        for (int ch = 0; ch < channels; ++ch)
            b.setSample (ch, i, (float) (0.09 * v * juce::jmin (1.0, since * 300.0)));
    }
    return b;
}

/** The settings that the user picked the pedal's sounds by. (The panel had a button for each at first; the user asked to take
    those off.) */
struct Setting
{
    static constexpr float beat = 4.0f / 2.993f; // one pulse a beat at the listening page's 80 beats a minute
    const char* name;
    float hz = beat, depth = 0.8f, mix = 1.0f, db = 0.0f, semitones = 0.0f, howl = 0.0f, tear = 0.0f, fuzz = 0.0f, spread = 0.0f, tuning = 0.0f; // tuning: -1..1
    S::Move move = S::throb;
    int stages = 0; // into S::stageCounts
};
const std::array<Setting, 9> settings {
    Setting { .name = "The original", .db = -2.4f },
    Setting { .name = "Seasick", .hz = 0.5f * Setting::beat, .depth = 0.9f, .mix = 0.0f, .db = -2.3f, .semitones = 0.7f, .spread = 0.3f },
    Setting { .name = "Tremolo arm", .hz = 1.0f, .depth = 1.0f, .mix = 0.3f, .db = -3.4f, .semitones = -1.5f, .fuzz = 0.42f, .move = S::strum },
    Setting { .name = "SOS", .hz = 2.0f * Setting::beat, .depth = 1.0f, .db = -2.4f, .howl = 0.55f, .spread = 1.0f, .move = S::morse },
    Setting { .name = "Losing signal", .hz = 0.25f * Setting::beat, .depth = 0.95f, .db = -2.3f, .howl = 0.2f, .tear = 0.7f },
    Setting { .name = "Endless fall", .hz = 0.25f * Setting::beat, .depth = 0.12f, .db = 0.5f, .howl = 0.75f, .tuning = 0.22f, .stages = 1 },
    Setting { .name = "Loose bulb", .hz = 1.5f * Setting::beat, .depth = 1.0f, .mix = 0.8f, .db = -1.9f, .howl = 0.45f, .spread = 0.4f, .move = S::loose, .stages = 1 },
    Setting { .name = "Robot", .hz = 138.6f, .depth = 0.45f, .mix = 0.3f, .db = -2.4f },
    Setting { .name = "Meltdown", .depth = 0.85f, .mix = 0.8f, .db = -1.5f, .howl = 0.6f, .fuzz = 0.5f, .stages = 1 },
};
String nameOf (int sound) { return settings[(size_t) sound].name; }
pe::KnobValues knobsOf (int sound)
{
    const auto& s = settings[(size_t) sound];
    auto k = defaultsFor ("skywave");
    const std::array<float, S::message> all { S::speedKnob (s.hz), s.depth, s.mix, (s.db + 24.0f) / 36.0f, (s.semitones + 3.0f) / 6.0f, s.howl, s.tear, s.fuzz, s.spread, 0.5f * (s.tuning + 1.0f),
                                              pe::rotaryValue (s.move, S::numMoves), pe::rotaryValue (s.stages, 4), 0.0f };
    std::copy (all.begin(), all.end(), k.begin());
    return k;
}
enum { original, seasick, arm, sos, signal, endless, looseBulb, robot, meltdown, numSounds };

using KnobsAt = std::function<pe::KnobValues (int)>;
Sound through (S& pedal, Sound b, const KnobsAt& knobsAt, double rate = 44100.0, int block = 512, const std::function<void (int)>& after = {})
{
    pedal.prepare (rate, block, b.getNumChannels());
    for (int s = 0; s < b.getNumSamples(); s += block)
    {
        pedal.process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (block, b.getNumSamples() - s)), knobsAt (s));
        if (after)
            after (s);
    }
    return b;
}
Sound through (const Sound& b, const pe::KnobValues& k, double rate = 44100.0, int block = 512)
{
    S pedal;
    return through (pedal, b, [&] (int) { return k; }, rate, block);
}
double dB (double a, double b = 1.0) { return 20.0 * std::log10 (juce::jmax (1.0e-10, a) / juce::jmax (1.0e-10, b)); }
double rmsFrom (const Sound& b, int ch, double from, double to, double rate = 44100.0) { return rmsOf (b, ch, (int) (from * rate), juce::jmin (b.getNumSamples(), (int) (to * rate))); }

//==============================================================================
/** The user fell for these nine sounds as they were on the listening page. The numbers are what that page's own engine, in
    JavaScript, makes of the chords above: the level of each side, and eight samples in turn from the left and the right. */
void sameAsThePage()
{
    struct Page { float left, right; std::array<float, 8> samples; };
    static constexpr std::array<Page, numSounds> page { {
        { 0.091911f, 0.091911f, { -0.068188f, 0.046626f, -0.105005f, -0.015712f, -0.056817f, 0.000626f, 0.044341f, 0.041452f } }, // The original
        { 0.103608f, 0.107109f, { -0.066693f, 0.105067f, -0.118145f, -0.037575f, 0.171275f, -0.051719f, 0.138958f, -0.004754f } }, // Seasick
        { 0.094118f, 0.094118f, { -0.020041f, -0.018765f, 0.108648f, 0.014846f, 0.056840f, 0.104701f, 0.063864f, -0.177494f } }, // Tremolo arm
        { 0.065906f, 0.065335f, { 0.009140f, 0.051373f, -0.043065f, -0.014711f, -0.093048f, -0.031301f, -0.006485f, -0.011270f } }, // SOS
        { 0.084210f, 0.084210f, { -0.095919f, 0.048234f, -0.017257f, 0.009971f, -0.196667f, -0.003144f, -0.033262f, 0.039635f } }, // Losing signal
        { 0.105197f, 0.105197f, { -0.117230f, -0.154637f, -0.139844f, -0.067522f, 0.204785f, 0.000843f, -0.013676f, 0.153030f } }, // Endless fall
        { 0.084120f, 0.087081f, { -0.009188f, 0.053217f, 0.000979f, -0.091555f, -0.029384f, -0.030509f, 0.022038f, -0.050842f } }, // Loose bulb
        { 0.108488f, 0.108488f, { 0.068775f, -0.094742f, -0.018936f, -0.052944f, 0.182811f, -0.041928f, -0.061427f, -0.019961f } }, // Robot
        { 0.093487f, 0.093487f, { -0.038398f, -0.060046f, 0.009086f, 0.021573f, 0.184237f, -0.053252f, -0.145942f, 0.011859f } }, // Meltdown
    } };
    const auto x = chords();
    for (int i = 0; i < numSounds; ++i)
    {
        const auto y = through (x, knobsOf (i));
        auto apart = 0.0f;
        for (int k = 0; k < 8; ++k)
            apart = juce::jmax (apart, std::abs (y.getSample (k % 2, 12000 + 10501 * k) - page[(size_t) i].samples[(size_t) k]));
        const auto level = juce::jmax (std::abs (dB (rmsFrom (y, 0, 0.0, 2.0), page[(size_t) i].left)), std::abs (dB (rmsFrom (y, 1, 0.0, 2.0), page[(size_t) i].right)));
        check (apart < 2.0e-4f && level < 0.01, nameOf (i) + " is the page's sound, sample for sample (" + String (apart, 6) + " apart, level " + String (level, 4) + " dB)");
    }
    const auto start = defaultsFor ("skywave");
    const auto same = knobsOf (original);
    check (std::equal (start.begin(), start.begin() + S::message, same.begin(), [] (float a, float b) { return std::abs (a - b) < 1.0e-5f; }) && S::messageIn (start) == "SOS",
           "a new one starts as " + nameOf (original) + ", with SOS to send");
}

//==============================================================================
/** The user asked: nothing but Bend may hold the guitar up, and that as little as it can. */
void latency()
{
    for (int i = 0; i < numSounds; ++i)
    {
        Sound click (2, 24000);
        click.clear();
        click.setSample (0, 23000, 0.5f), click.setSample (1, 23000, 0.5f);
        auto quiet = click;
        quiet.clear();
        const auto with = through (click, knobsOf (i)), without = through (quiet, knobsOf (i));
        int first = 0;
        while (first < with.getNumSamples() && std::abs (with.getSample (0, first) - without.getSample (0, first)) < 1.0e-4f)
            ++first;
        if (i != seasick) // that one has no dry sound
            check (first == 23000, nameOf (i) + ": a click comes out on the sample it went in on (" + String (first - 23000) + " later)");
    }

    const auto held = [] (const pe::KnobValues& k, bool atStrums)
    {
        S pedal;
        std::vector<double> ms;
        through (pedal, chords (6.0), [&] (int) { return k; }, 44100.0, 16, [&] (int s)
        {
            const auto t = (s + 16) / 44100.0, since = std::fmod (t, 0.5);
            if (t > 1.0 && (! atStrums || (since > 0.008 && since < 0.012))) // (a strum is noticed within a few milliseconds)
                ms.push_back (pedal.heldUp (0) / 44.1);
        });
        std::sort (ms.begin(), ms.end());
        return std::array { ms.front(), ms[ms.size() / 2], ms.back() };
    };
    const auto wobble = held (knobsOf (seasick), false), strums = held (knobsOf (arm), true);
    check (wobble[0] < 0.2 && wobble[2] < 12.0, "Seasick's bend holds the guitar up no more than its swing takes: " + String (wobble[0], 1) + " to " + String (wobble[2], 1) + " ms, usually " + String (wobble[1], 1));
    check (strums[2] < 4.5, "Tremolo arm: a chord comes out " + String (strums[1], 1) + " ms after it's struck, at most " + String (strums[2], 1));
    auto off = knobsOf (arm);
    off[S::bend] = 0.5f;
    check (held (off, false)[2] <= 0.0 && S().latencySamples() == 0, "with Bend off nothing is held up at all");

    // the bend itself: flat when a chord is struck, and back up
    auto k = knobsOf (arm);
    k[S::mix] = k[S::fuzz] = 0.0f;
    S pedal;
    Sound tone (2, 44100 * 4);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            tone.setSample (ch, i, (float) (0.25 * std::sin (0.047 * i) * std::exp (-2.0 * std::fmod (i / 44100.0, 1.0))));
    std::vector<double> late; // while it grows, the pitch is flat
    through (pedal, tone, [&] (int) { return k; }, 44100.0, 64, [&] (int s) { if (s >= 3 * 44100) late.push_back (pedal.heldUp (0)); });
    const auto at = [&] (double t) { return late[(size_t) (t * 44100.0 / 64.0)]; };
    const auto cents = [&] (double from, double to) { return -1200.0 * std::log2 (1.0 + (at (to) - at (from)) / ((to - from) * 44100.0)); };
    check (cents (0.03, 0.10) < -90.0 && std::abs (cents (0.55, 0.95)) < 60.0, "a struck chord starts " + String (juce::roundToInt (cents (0.03, 0.10))) + " cents off and glides back (" + String (juce::roundToInt (cents (0.55, 0.95))) + ")");
}

//==============================================================================
void bulb()
{
    /** How bright the left bulb is, every 64 samples. */
    const auto brightness = [] (const pe::KnobValues& k, const Sound& x)
    {
        S pedal;
        std::vector<float> heat;
        through (pedal, x, [&] (int) { return k; }, 44100.0, 64, [&] (int) { heat.push_back (pedal.light (S::leftLook)); });
        return heat;
    };
    const auto steps = [] (double seconds) { return (size_t) (seconds * 44100.0 / 64.0); };
    Sound silence (2, 44100 * 4);
    silence.clear();

    // the lopsided throb: what the cells do comes up faster than it goes down
    {
        auto k = knobsOf (original);
        k[S::depth] = 1.0f;
        k[S::speed] = S::speedKnob (4.0f);
        S pedal;
        std::vector<float> corner;
        through (pedal, silence, [&] (int) { return k; }, 44100.0, 64, [&] (int s) { if (s > 88200) corner.push_back (std::log (pedal.light (S::leftLook + 1))); });
        auto rises = 0.0, falls = 0.0;
        for (size_t i = 1; i < corner.size(); ++i)
            (corner[i] > corner[i - 1] ? rises : falls) += 1.0;
        check (falls > 1.5 * rises, "Throb goes up faster than it comes down (" + String (rises / (rises + falls), 2) + " of the time up)");
        // figure 8 of the paper: at 4 Hz and full Intensity the first cell swings between about 15 kilohms and 1.2 megohms
        const auto ohms = [] (float logHz) { return 1.0 / (2.0 * juce::MathConstants<double>::pi * std::exp ((double) logHz) * 15.0e-9 * 1.8e-6 / 1.815e-6) - 4700.0; };
        const auto [low, high] = std::minmax_element (corner.begin(), corner.end());
        check (ohms (*high) < 25.0e3 && ohms (*low) > 0.8e6 && ohms (*low) < 1.6e6, "and swings a cell from " + String (ohms (*high) / 1000.0, 1) + "k to " + String (ohms (*low) / 1.0e6, 2) + "M, as measured on a real one");
    }

    auto k = knobsOf (arm);
    const auto dark = brightness (k, silence), strummed = brightness (k, chords());
    check (*std::max_element (dark.begin() + (int) steps (1.0), dark.end()) < 0.05f && *std::max_element (strummed.begin(), strummed.end()) > 0.7f, "Strum stays dark until the guitar plays");

    k = S::withMessage (knobsOf (sos), "Hello!");
    k[S::speed] = S::speedKnob (2.0f); // a dot is a quarter of a second
    Sound longer (2, 44100 * 15);
    longer.clear();
    const auto sent = brightness (k, longer);
    S::Code code;
    code.write (k);
    int wrong = 0;
    for (int i = 0; i < juce::jmin (code.length, 56); ++i)
        wrong += (sent[steps ((i + 0.92) * 0.25)] > 0.42f) != code.lit[(size_t) i] ? 1 : 0;
    check (wrong == 0, "Morse blinks the message, dot by dot");

    k = knobsOf (looseBulb);
    silence.setSize (2, 44100 * 8, false, true);
    const auto shaky = brightness (k, silence);
    int turns = 0;
    for (size_t i = 2; i < shaky.size(); ++i)
        turns += (shaky[i] > shaky[i - 1]) != (shaky[i - 1] > shaky[i - 2]) ? 1 : 0;
    check (turns > 36, "Loose never settles (" + String (turns) + " turns of the light in eight seconds, 32 for a steady one)");

    // the knobs that leave the rest of the pedal
    const auto x = chords (4.0);
    k = knobsOf (original);
    const auto together = through (x, k);
    k[S::spread] = 1.0f;
    const auto apart = through (x, k);
    auto same = 0.0f, different = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i)
    {
        same = juce::jmax (same, std::abs (together.getSample (0, i) - together.getSample (1, i)));
        different = juce::jmax (different, std::abs (apart.getSample (0, i) - apart.getSample (1, i)));
    }
    check (same < 1.0e-5f && different > 0.1f, "Spread sets the two sides apart (by " + String (different, 2) + ")");

    k = knobsOf (endless);
    S falling;
    std::vector<float> angles;
    through (falling, x, [&] (int) { return k; }, 44100.0, 64, [&] (int s) { if (s > 44100) angles.push_back (falling.light (S::leftLook + 5)); });
    int back = 0;
    for (size_t i = 1; i < angles.size(); ++i)
        back += angles[i] < angles[i - 1] && angles[i - 1] - angles[i] < 3.0f ? 1 : 0;
    check (back == 0, "Endless fall only ever turns one way");

    // Howl once the guitar stops
    auto ending = chords (2.0);
    ending.setSize (2, 44100 * 7, true, true);
    const auto after = [&] (int knob, float to)
    {
        auto now = knobsOf (original);
        now[(size_t) knob] = to;
        return dB (rmsFrom (through (ending, now), 0, 6.0, 7.0));
    };
    const auto low = after (S::howl, 0.8f), high = after (S::howl, 1.0f);
    check (low < -90.0 && high > -40.0 && high < -10.0, "Howl sings by itself only at the top: " + String (juce::roundToInt (low)) + " dB at 8, " + String (juce::roundToInt (high)) + " dB at 10");

    // Static, on one long note once the bulb is dark: an octave up, and nothing else in it
    k = knobsOf (arm);
    k[S::mix] = k[S::fuzz] = 0.0f;
    k[S::bend] = 0.5f;
    k[S::tear] = 1.0f;
    Sound note (2, 44100 * 5);
    for (int i = 0; i < note.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            note.setSample (ch, i, (float) (0.2 * std::sin (juce::MathConstants<double>::twoPi * i / 200.0)));
    const auto torn = through (note, k);
    constexpr int length = 40000, start = 44100 * 5 - length; // 200 waves of the note
    auto all = 0.0, harmonics = 0.0, first = 0.0, second = 0.0;
    for (int i = start; i < start + length; ++i)
        all += juce::square ((double) torn.getSample (0, i)) / length;
    for (int h = 0; h <= 60; ++h)
    {
        auto re = 0.0, im = 0.0;
        for (int i = start; i < start + length; ++i)
        {
            const auto angle = juce::MathConstants<double>::twoPi * h * i / 200.0;
            re += torn.getSample (0, i) * std::cos (angle) / length;
            im += torn.getSample (0, i) * std::sin (angle) / length;
        }
        const auto power = (h == 0 ? 1.0 : 2.0) * (re * re + im * im);
        harmonics += power;
        (h == 1 ? first : h == 2 ? second : re) = power;
    }
    const auto rest = 10.0 * std::log10 (juce::jmax (1.0e-20, std::abs (all - harmonics)) / all);
    check (second > 100.0 * first && rest < -55.0, "Static in the dark is the note an octave up (" + String (juce::roundToInt (10.0 * std::log10 (second / juce::jmax (1.0e-20, first)))) + " dB over the note itself), with no noise in it (" + String (juce::roundToInt (rest)) + " dB)");

    // Noise is only ever added to the rest
    const auto playing = chords (8.0);
    k = knobsOf (original);
    k[S::speed] = S::speedKnob (0.25f);
    k[S::depth] = 1.0f;
    k[S::volume] = 24.0f / 36.0f; // 0 dB
    std::vector<float> heat;
    S lamp;
    const auto plain = through (lamp, playing, [&] (int) { return k; }, 44100.0, 64, [&] (int) { heat.push_back (lamp.light (S::leftLook)); });
    const auto noiseAt = [&] (float knob)
    {
        auto now = k;
        now[S::noise] = knob;
        auto y = through (playing, now);
        for (int ch = 0; ch < 2; ++ch)
            y.addFrom (ch, 0, plain, ch, 0, y.getNumSamples(), -1.0f);
        return y;
    };
    std::vector<double> levels;
    for (const float knob : { 0.1f, 0.3f, 0.5f, 0.7f, 1.0f })
        levels.push_back (dB (rmsFrom (noiseAt (knob), 0, 1.0, 8.0)));
    bool climbs = true;
    String text;
    for (size_t i = 0; i < levels.size(); ++i)
    {
        climbs = climbs && (i == 0 || levels[i] > levels[i - 1] + 3.0);
        text << " " << String (juce::roundToInt (levels[i]));
    }
    check (climbs && levels.front() < -70.0 && levels.back() > -26.0 && levels.back() < -16.0, "Noise at 1, 3, 5, 7 and 10:" + text + " dB, beside a guitar at " + String (juce::roundToInt (dB (rmsFrom (plain, 0, 1.0, 8.0)))));
    const auto full = noiseAt (1.0f);
    auto dim = 0.0, lit = 0.0, dims = 0.0, lits = 0.0, both = 0.0, left = 0.0, right = 0.0;
    for (int i = 44100; i < full.getNumSamples(); ++i)
    {
        const auto h = heat[(size_t) (i / 64)];
        const auto l = (double) full.getSample (0, i), r = (double) full.getSample (1, i);
        (h > 0.75f ? lit : h < 0.1f ? dim : both) += h > 0.75f || h < 0.1f ? l * l : 0.0;
        (h > 0.75f ? lits : h < 0.1f ? dims : both) += h > 0.75f || h < 0.1f ? 1.0 : 0.0;
        both += l * r;
        left += l * l;
        right += r * r;
    }
    const auto swells = 10.0 * std::log10 ((dim / dims) / (lit / lits));
    check (swells > 8.0 && std::abs (both) < 0.1 * std::sqrt (left * right), "it swells by " + String (juce::roundToInt (swells)) + " dB while the light is down, and each side has its own");
    check (after (S::noise, 1.0f) < -80.0, "and dies away when the guitar stops (" + String (juce::roundToInt (after (S::noise, 1.0f))) + " dB four seconds after)");

    S surged;
    k = knobsOf (meltdown);
    std::vector<float> flicker;
    through (surged, chords (5.0), [&] (int s) { auto now = k; now[S::surge] = s > 88200 && s < 176400 ? 1.0f : 0.0f; return now; }, 44100.0, 64, [&] (int) { flicker.push_back (surged.light (S::leftLook)); });
    const auto turnsIn = [&] (double from, double to) { int n = 0; for (auto i = steps (from) + 2; i < steps (to); ++i) n += (flicker[i] > flicker[i - 1]) != (flicker[i - 1] > flicker[i - 2]) ? 1 : 0; return n; };
    const int before = turnsIn (1.0, 2.0), during = turnsIn (3.0, 4.0);
    check (during > 15 * juce::jmax (1, before), "Surge runs away: " + String (before) + " turns of the light in the second before, " + String (during) + " a second into it");
}

//==============================================================================
void engine()
{
    const auto x = chords();
    for (const int i : { (int) seasick, (int) arm, (int) signal, (int) looseBulb })
    {
        const auto whole = through (x, knobsOf (i)), single = through (x, knobsOf (i), 44100.0, 1), odd = through (x, knobsOf (i), 44100.0, 77);
        auto apart = 0.0f;
        for (int s = 0; s < x.getNumSamples(); ++s)
            apart = juce::jmax (apart, std::abs (whole.getSample (1, s) - single.getSample (1, s)), std::abs (whole.getSample (1, s) - odd.getSample (1, s)));
        check (apart <= 0.0f, nameOf (i) + " is the same in blocks of any size, down to one sample");
    }
    for (int i = 0; i < numSounds; ++i)
    {
        String levels;
        auto most = 0.0;
        const auto usual = rmsFrom (through (x, knobsOf (i)), 0, 0.2, 2.0);
        for (const double rate : { 48000.0, 96000.0, 192000.0 })
        {
            const auto d = dB (rmsFrom (through (chords (2.0, rate), knobsOf (i), rate), 0, 0.2, 2.0, rate), usual);
            most = juce::jmax (most, std::abs (d));
            levels << " " << String (d, 2);
        }
        check (most < (i == looseBulb ? 1.5 : 0.5) /* that one flickers differently at every rate */, nameOf (i) + " at 48, 96 and 192 kHz: as loud as at 44.1 (" + levels.trim() + " dB)");
    }

    // going from one sound to another while a note rings, Bend and Stages with it: nowhere a step like a click's
    Sound note (2, 44100 * 6);
    for (int i = 0; i < note.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            note.setSample (ch, i, 0.2f * std::sin (0.03f * (float) i));
    const auto smooth = [&] (const KnobsAt& knobsAt)
    {
        S pedal;
        const auto y = through (pedal, note, knobsAt, 44100.0, 64);
        auto most = 0.0f; // how suddenly the slope changes
        for (int i = 4410; i < y.getNumSamples(); ++i)
            most = juce::jmax (most, std::abs (y.getSample (0, i) - 2.0f * y.getSample (0, i - 1) + y.getSample (0, i - 2)));
        return most;
    };
    const auto clean = [] (int i, float bend, int stages) { auto now = knobsOf (i); now[S::fuzz] = now[S::howl] = now[S::spread] = 0.0f; now[S::bend] = bend; now[S::stages] = pe::rotaryValue (stages, 4); return now; };
    const auto usual = juce::jmax (smooth ([&] (int) { return clean (seasick, 0.25f, 0); }), smooth ([&] (int) { return clean (seasick, 0.75f, 0); }));
    const auto turned = smooth ([&] (int s) { static constexpr float bends[] { 0.25f, 0.5f, 0.75f, 0.5f, 0.0f, 1.0f, 0.5f }; return clean (seasick, bends[s / 9000 % 7], 0); });
    auto staged = 0.0f;
    for (int stages = 0; stages < 4; ++stages)
        staged = juce::jmax (staged, smooth ([&] (int) { return clean (original, 0.5f, stages); }));
    const auto restaged = smooth ([&] (int s) { return clean (original, 0.5f, s / 9000 % 4); });
    check (turned < 2.5f * usual && restaged < 2.5f * staged, "no click when Bend or Stages change under a note (the wave bends " + String (turned / usual, 2) + " and " + String (restaged / staged, 2) + " times as sharply as when they stay put)");

    // a mono plug-in, and a stereo signal: each side goes its own way
    const auto alone = through (chords (2.0, 44100.0, 1), knobsOf (original));
    auto leftOnly = x;
    leftOnly.clear (1, 0, x.getNumSamples());
    const auto both = through (x, knobsOf (original)), left = through (leftOnly, knobsOf (original));
    auto mono = 0.0f, side = 0.0f;
    for (int s = 0; s < x.getNumSamples(); ++s)
    {
        mono = juce::jmax (mono, std::abs (alone.getSample (0, s) - both.getSample (0, s)));
        side = juce::jmax (side, std::abs (left.getSample (0, s) - both.getSample (0, s)));
    }
    check (mono <= 0.0f && side <= 0.0f && rmsFrom (left, 1, 0.2, 2.0) < 1.0e-3, "the same in mono, and the two sides of a stereo signal stay apart");

    juce::Random random (11);
    auto loudest = 0.0f;
    bool fine = true;
    for (int run = 0; run < 24; ++run)
    {
        S pedal;
        auto k = knobsOf (run % numSounds);
        const auto y = through (pedal, x, [&] (int) // the knobs jump about while it plays
        {
            if (random.nextInt (9) == 0)
                k[(size_t) random.nextInt (S::numKnobs)] = random.nextInt (4) == 0 ? (float) random.nextInt (2) : random.nextFloat();
            return k;
        }, 44100.0, 256);
        fine = fine && allFiniteIn (y);
        loudest = juce::jmax (loudest, y.getMagnitude (0, y.getNumSamples()));
    }
    check (fine && loudest < 6.0f, "24 takes with knobs jumping about: nothing breaks, peak " + String (loudest, 2));

    const auto start = juce::Time::getMillisecondCounterHiRes();
    through (chords (5.0, 48000.0), knobsOf (meltdown), 48000.0);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    check (ms < 400.0, "CPU: 5 s of stereo Meltdown took " + String (juce::roundToInt (ms)) + " ms (" + String (ms / 50.0, 1) + "% of one core)");
}

//==============================================================================
void messages()
{
    const auto k = defaultsFor ("skywave");
    const auto codeOf = [&] (const String& text)
    {
        S::Code code;
        code.write (S::withMessage (k, text));
        String row;
        for (int i = 0; i < code.length; ++i)
            row << (code.lit[(size_t) i] ? "#" : ".");
        return row;
    };
    check (codeOf ("SOS") == "#.#.#...###.###.###...#.#.#.......", "SOS is three short, three long, three short: " + codeOf ("SOS"));
    check (codeOf ("Hello!") == codeOf ("HELLO") && codeOf ("  a - b") == codeOf ("A B"), "small letters count as capitals, and what has no code is skipped");
    check (codeOf ("e e").contains ("#.......#") && codeOf ({}) == "#." && codeOf ("?!") == "#.", "a space is a longer gap; with nothing to send it just blinks");
    check (codeOf (String::repeatedString ("0", S::messageLength)).length() == 24 * 22 + 4, "the longest one there is fits (" + String (codeOf (String::repeatedString ("0", S::messageLength)).length()) + " dots)");

    int lost = 0;
    juce::Random random (2);
    for (int run = 0; run < 300; ++run)
    {
        String text;
        for (int i = random.nextInt (S::messageLength + 1); i > 0; --i)
            text << String::charToString ((juce::juce_wchar) (33 + random.nextInt (94)));
        lost += S::messageIn (S::withMessage (k, text)) != text ? 1 : 0;
    }
    check (lost == 0, "any 24 characters come back as they were typed");
    check (S::messageIn (S::withMessage (k, String::fromUTF8 ("caf\xc3\xa9"))) == "caf", "one that isn't on an American keyboard becomes a space");

    // it's saved with the board, and Undo brings it back
    PedalProcessor p, q;
    p.addPedal (pe::findPedalType ("skywave"));
    const auto write = [] (PedalProcessor& to, const String& text)
    {
        const auto wanted = S::withMessage ({}, text);
        for (int i = S::message; i < S::noise; ++i)
            setParam (to, PedalProcessor::knobParamId (0, i), wanted[(size_t) i]);
    };
    const auto read = [] (PedalProcessor& from)
    {
        pe::KnobValues now {};
        for (int i = 0; i < S::numKnobs; ++i)
            now[(size_t) i] = from.apvts.getParameter (PedalProcessor::knobParamId (0, i))->getValue();
        return S::messageIn (now);
    };
    write (p, "Hello, Radio Moscow 1968");
    juce::MemoryBlock state;
    p.getStateInformation (state);
    q.setStateInformation (state.getData(), (int) state.getSize());
    check (read (q) == "Hello, Radio Moscow 1968", "the message is saved with the project (\"" + read (q) + "\")");
    q.rememberForUndo ("Remove");
    q.removePedalAt (0);
    q.addPedal (pe::findPedalType ("testdrive"));
    while (q.canUndo())
        q.undo();
    check (read (q) == "Hello, Radio Moscow 1968", "and comes back with Undo");
    // a board from before there was a Noise knob: it's off there, whatever its slot last held
    setParam (p, PedalProcessor::knobParamId (0, S::noise), 0.7f);
    auto older = p.createStateXml();
    if (auto* chain = older->getChildByName ("Chain"); check (chain != nullptr && chain->getFirstChildElement() != nullptr, "(the board as it's saved)"), chain != nullptr)
        chain->getFirstChildElement()->setAttribute ("controls", (int) S::noise);
    q.applyStateXml (*older);
    check (q.apvts.getParameter (PedalProcessor::knobParamId (0, S::noise))->getValue() <= 0.0f && read (q) == "Hello, Radio Moscow 1968", "an older board loads as it was, with Noise off");
    check (p.apvts.getParameter (PedalProcessor::knobParamId (0, S::message))->getCurrentValueAsText() == "\"He\"", "Logic shows two letters of it at a time (" + p.apvts.getParameter (PedalProcessor::knobParamId (0, S::message))->getCurrentValueAsText() + ")");
}

//==============================================================================
void panel()
{
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.addPedal (pe::findPedalType ("skywave"));
    pe::PedalLookAndFeel look;
    pe::BoardComponent board (p);
    board.setLookAndFeel (&look);
    board.setSize (1100, 520);
    auto& pedal = *board.getItems()[0];
    std::vector<juce::Component*> parts;
    boardui::collect (pedal, parts);
    const auto part = [&] (const String& name) { const auto it = std::find_if (parts.begin(), parts.end(), [&] (auto* c) { return c->getName() == name; }); return it != parts.end() ? *it : nullptr; };
    const auto param = [&] (int k) { return p.apvts.getParameter (PedalProcessor::knobParamId (0, k)); };
    const auto standing = [&] { pe::KnobValues k {}; for (int i = 0; i < S::numKnobs; ++i) k[(size_t) i] = param (i)->getValue(); return k; };
    const auto click = [&] (const String& name)
    {
        auto* c = part (name);
        if (c != nullptr)
        {
            const auto e = boardui::mouseAt (*c, { 12.0f, 12.0f }, { 12.0f, 12.0f });
            c->mouseDown (e);
            c->mouseUp (e);
        }
        return c != nullptr;
    };

    int right = 0;
    for (const int k : { 0, 1, 2, 3, 4, 5, 6, 7, 8, (int) S::tuning, (int) S::noise })
        if (auto* slider = dynamic_cast<juce::Slider*> (part (p.getTargetName (pe::ModTarget::knob (0, k)).fromLastOccurrenceOf (": ", false, false))))
        {
            slider->setValue (0.3, juce::sendNotificationSync);
            right += std::abs (param (k)->getValue() - 0.3f) < 1.0e-4f ? 1 : 0;
        }
    check (right == 11, "every knob and the dial turn what they say (" + String (right) + ")");

    right = 0;
    for (int i = S::numMoves; --i >= 0;)
        right += click ("Bulb " + String (i + 1)) && pe::rotaryIndex (param (S::bulb)->getValue(), S::numMoves) == i ? 1 : 0;
    for (int i = 4; --i >= 0;)
        right += click ("Stages " + String (i + 1)) && pe::rotaryIndex (param (S::stages)->getValue(), 4) == i ? 1 : 0;
    check (right == S::numMoves + 4, "so do the bulb's and the stages' keys");

    auto* editor = dynamic_cast<juce::TextEditor*> (part ("Message"));
    check (editor != nullptr && editor->getText() == "SOS", "the message box shows what's being sent");
    if (editor != nullptr)
    {
        editor->setText ("Hello!", false);
        editor->onTextChange();
        check (S::messageIn (standing()) == "Hello!", "typing in it changes the message");
        const auto other = S::withMessage ({}, "OK 1997");
        for (int i = S::message; i < S::noise; ++i)
            param (i)->setValueNotifyingHost (other[(size_t) i]);
        check (editor->getText() == "OK 1997", "and a message from a preset shows up in it (" + editor->getText() + ")");
    }

    auto* surge = dynamic_cast<juce::Button*> (part ("Surge"));
    auto* stomp = dynamic_cast<juce::Button*> (part ("Pedal"));
    if (check (surge != nullptr && stomp != nullptr, "both stomp switches are there"); surge != nullptr && stomp != nullptr)
    {
        surge->setState (juce::Button::buttonDown);
        const auto down = param (S::surge)->getValue();
        surge->setState (juce::Button::buttonNormal);
        check (down > 0.5f && param (S::surge)->getValue() < 0.5f, "Surge is on only while it's held");
    }

    // the sky
    const auto fresh = defaultsFor ("skywave");
    for (int i = 0; i < S::numKnobs; ++i)
        param (i)->setValueNotifyingHost (fresh[(size_t) i]);
    const auto sky = [&] { return pedal.createComponentSnapshot ({ 14, 54, 632, 104 }, true, 1.0f).convertedToFormat (juce::Image::RGB); };
    const auto apart = [] (const juce::Image& a, const juce::Image& b)
    {
        auto sum = 0;
        for (int y = 0; y < a.getHeight(); y += 2)
            for (int x = 0; x < a.getWidth(); x += 2)
                sum += std::abs ((int) a.getPixelAt (x, y).getGreen() - (int) b.getPixelAt (x, y).getGreen());
        return 4.0 * sum / (a.getWidth() * a.getHeight());
    };
    juce::MidiBuffer midi;
    int position = 0;
    const auto played = chords (2.0, 48000.0);
    const auto play = [&] (double seconds)
    {
        for (int blocks = (int) (seconds * 48000.0 / 512.0); blocks > 0; --blocks)
        {
            Sound b (2, 512);
            for (int i = 0; i < 512; ++i, ++position)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, played.getSample (ch, position % played.getNumSamples()));
            p.processBlock (b, midi);
        }
    };
    const auto tick = [] { juce::Thread::sleep (35); juce::Timer::callPendingTimersSynchronously(); };
    auto thinking = 0.0, drawing = 0.0;
    for (int i = 0; i < 12; ++i)
    {
        play (0.035);
        juce::Thread::sleep (35);
        const auto a = juce::Time::getMillisecondCounterHiRes();
        juce::Timer::callPendingTimersSynchronously();
        const auto b = juce::Time::getMillisecondCounterHiRes();
        pedal.createComponentSnapshot ({ 12, 12, 636, 232 }, true, 2.0f);
        if (i >= 2)
        {
            thinking += (b - a) / 10.0;
            drawing += (juce::Time::getMillisecondCounterHiRes() - b) / 10.0;
        }
    }
    check (thinking + drawing < 12.0, "one picture of the sky takes " + String (thinking, 1) + " ms to work out and " + String (drawing, 1) + " to draw");

    // it moves while Logic plays, and by itself while it doesn't; it stands still while the pedal is off
    std::vector<float> heats;
    const auto movement = [&] (bool playing)
    {
        auto most = 0.0;
        auto last = sky();
        for (int i = 0; i < 24; ++i)
        {
            if (playing)
                play (0.035);
            tick();
            heats.push_back (p.getPedalLight (0, S::leftLook));
            if (i % 3 == 0)
            {
                auto now = sky();
                if (i > 14) // (once it has settled)
                    most = juce::jmax (most, apart (now, last));
                last = std::move (now);
            }
        }
        return most;
    };
    const auto live = movement (true);
    const auto [dim, bright] = std::minmax_element (heats.begin(), heats.end());
    check (*dim < 0.3f && *bright > 0.6f, "the panel can see the bulb (" + String (*dim, 2) + " to " + String (*bright, 2) + ")");
    const auto idle = movement (false);
    p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    const auto off = movement (true);
    check (live > 3.0 && idle > 3.0 && off < 0.5 * live, "the sky moves with it (by " + String (live, 1) + ", and " + String (idle, 1) + " while nothing plays; " + String (off, 1) + " with the pedal off)");
    board.setLookAndFeel (nullptr);
}
} // namespace
} // namespace skywavetests

/** part: 0 to 3, or -1 for all of them. */
static void skywaveTests (int part)
{
    using namespace skywavetests;
    std::cout << "Skywave\n";
    if (part < 0 || part == 0) sameAsThePage(), latency();
    if (part < 0 || part == 1) bulb();
    if (part < 0 || part == 2) engine();
    if (part < 0 || part == 3) messages(), panel();
}
