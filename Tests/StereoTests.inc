// Left and right: what every pedal does with a stereo signal, and what the board does on a mono track.
// (Included by EngineTests.cpp; run alone with --stereo, or one part of it with --stereo=0/8.)

#include "Pedals/SharedSides.h"

namespace stereotests
{
namespace
{
using juce::String;
using Sound = juce::AudioBuffer<float>;
using Signal = std::function<float (int)>;
constexpr double rate = 48000.0;

float nothing (int) { return 0.0f; }
/** Another player than pluck(): other notes at other times. */
float other (int i)
{
    const auto t = i / rate, since = std::fmod (t + 0.17, 0.37);
    double v = 0.0;
    for (int h = 1; h <= 6; ++h)
        v += std::sin (2.0 * juce::MathConstants<double>::pi * 164.8 * h * t) / h;
    return (float) (0.25 * std::exp (-7.0 * since) * v);
}
float guitar (int i) { return pluck (i, rate); }

/** Runs a pedal made ready for `prepared` channels on blocks with `channels` of them. */
Sound run (int type, const pe::KnobValues& k, int samples, const Signal& left, const Signal& right, int prepared = 2, int channels = 2)
{
    auto pedal = pe::getPedalTypes()[(size_t) type].create();
    pedal->prepare (rate, 512, prepared);
    pedal->reset();
    Sound out (2, samples);
    for (int i = 0; i < samples; ++i)
        out.setSample (0, i, left (i)), out.setSample (1, i, right (i));
    Sound key (2, 512);
    for (int pos = 0; pos < samples; pos += 512)
    {
        const int n = juce::jmin (512, samples - pos);
        float* at[] { out.getWritePointer (0, pos), out.getWritePointer (1, pos) };
        for (int ch = 0; ch < 2; ++ch)
            key.copyFrom (ch, 0, at[juce::jmin (ch, channels - 1)], n);
        if (pedal->wantsKey())
            pedal->setKey (key.getArrayOfReadPointers(), 2, n);
        pedal->process (juce::dsp::AudioBlock<float> (at, (size_t) channels, (size_t) n), k);
    }
    return out;
}

float level (const Sound& s, int ch, int from, int to) { return rmsOf (s, ch, from, to); }
float difference (const Sound& a, int chA, const Sound& b, int chB, int from, int to)
{
    double sum = 0.0;
    for (int i = from; i < to; ++i)
        sum += juce::square ((double) a.getSample (chA, i) - b.getSample (chB, i));
    return (float) std::sqrt (sum / juce::jmax (1, to - from));
}
float dB (float a, float b) { return juce::Decibels::gainToDecibels (a / juce::jmax (1.0e-9f, b), -200.0f); }

struct Setting
{
    String name;
    pe::KnobValues knobs;
};
/** The pedal's defaults, then every position of every switch and selector on its own. */
std::vector<Setting> settingsOf (const pe::PedalInfo& info)
{
    std::vector<Setting> all { { "defaults", defaultsFor (info.id) } };
    for (size_t c = 0; c < info.knobs.size(); ++c)
    {
        const auto& spec = info.knobs[c];
        const int positions = ! spec.rotaryNames.empty() ? (int) spec.rotaryNames.size() : spec.isThreeWay ? 3 : spec.isSwitch || spec.isFootswitch ? 2 : 0;
        for (int p = 0; p < positions; ++p)
        {
            auto k = all.front().knobs;
            if (const auto v = pe::rotaryValue (p, positions); std::abs (v - k[c]) > 1.0e-4f)
            {
                k[c] = v;
                all.push_back ({ spec.name + " " + String (p + 1) + "/" + String (positions), k });
            }
        }
    }
    return all;
}

/** Whether one of its controls says MONO at this setting: only then may a pedal fold a stereo signal. */
bool saysMono (const pe::PedalInfo& info, const pe::KnobValues& k)
{
    for (size_t c = 0; c < info.knobs.size(); ++c)
    {
        const auto& spec = info.knobs[c];
        if (spec.isSwitch && k[c] < 0.25f && (spec.positionNames[0].equalsIgnoreCase ("mono") || (spec.format && spec.format (k[c]).equalsIgnoreCase ("mono"))))
            return true;
    }
    return false;
}

void everyPedal (int part, int parts)
{
    std::cout << "Left and right, every pedal\n";
    juce::StringArray feedsBack, loses, foldsUp, mixesUp;
    int pedals = 0, settings = 0;
    const int length = (int) (0.35 * rate), start = 2400;

    // the slices of the SL-2 jump from side to side
    const juce::StringArray jumps { "bosssl2" };
    // one synthesiser voice plays both sides
    const juce::StringArray oneVoice { "line6fm4" };
    // one envelope, or one tape machine, for both sides: each side hears a little of what the other does
    const juce::StringArray linked { "line6fm4", "drumrunner" };

    const auto& types = pe::getPedalTypes();
    for (int t = part; t < (int) types.size(); t += parts)
    {
        const auto& info = types[(size_t) t].info;
        ++pedals;
        bool apart = false; // at its defaults: what comes in on one side stays there
        for (const auto& s : settingsOf (info))
        {
            ++settings;
            const auto name = info.name + " (" + s.name + ")";

            // one channel through a pedal that's ready for two: the same as through one that's ready for one
            const auto alone = run (t, s.knobs, length, guitar, nothing, 1, 1), spare = run (t, s.knobs, length, guitar, nothing, 2, 1);
            if (dB (difference (alone, 0, spare, 0, start, length), level (alone, 0, start, length)) > -60.0f)
                feedsBack.add (name);

            // a guitar on one side only is heard, whichever side it's on (something that pans may just be on the other one)
            const auto l = run (t, s.knobs, length, guitar, nothing), r = run (t, s.knobs, length, nothing, guitar);
            const auto total = [&] (const Sound& o) { return std::hypot (level (o, 0, start, length), level (o, 1, start, length)); };
            if (std::abs (dB (total (r), total (l))) > 20.0f && ! jumps.contains (info.id))
                loses.add (name + " " + String (dB (total (r), total (l)), 1) + " dB");

            // and is only on both sides, just the same, where a switch says so
            const auto own = level (l, 0, start, length), across = level (l, 1, start, length);
            if (across > 0.1f * own && dB (difference (l, 0, l, 1, start, length), own) < -40.0f && ! saysMono (info, s.knobs) && ! oneVoice.contains (info.id))
                foldsUp.add (name);
            if (s.name == "defaults")
            {
                const auto alike = run (t, s.knobs, 48000, guitar, guitar); // (long enough for the first echo)
                apart = across < 0.03f * own && difference (alike, 0, alike, 1, start, 48000) < 0.001f * level (alike, 0, start, 48000);
            }
        }

        // Pedals with one output: each side sounds as if it had the pedal to itself. First both sides are alike, then they
        // aren't, then they are again, and at the end nobody plays: a side's echo mustn't be swapped for the other's.
        if (apart && ! linked.contains (info.id))
        {
            const int n = (int) (1.5 * rate), differs = 9700, again = 28900, stop = 43300;
            const Signal one = [=] (int i) { return i < stop ? guitar (i) : 0.0f; };
            const Signal two = [=] (int i) { return i < stop ? (i < differs || i >= again ? guitar (i) : other (i)) : 0.0f; };
            const auto k = defaultsFor (info.id);
            const auto both = run (t, k, n, one, two), first = run (t, k, n, one, nothing, 1, 1), second = run (t, k, n, two, nothing, 1, 1);
            const auto wrongLeft = dB (difference (both, 0, first, 0, start, n), level (first, 0, start, stop));
            const auto wrongRight = dB (difference (both, 1, second, 0, start, n), level (second, 0, start, stop));
            if (juce::jmax (wrongLeft, wrongRight) > -60.0f)
                mixesUp.add (info.name + " " + String (wrongLeft, 0) + " / " + String (wrongRight, 0) + " dB");
        }
    }

    const auto what = String (pedals) + " pedals, " + String (settings) + " settings: ";
    const auto list = [] (const juce::StringArray& a) { return a.isEmpty() ? String() : " - not " + a.joinIntoString (", "); };
    check (feedsBack.isEmpty(), what + "one channel works as well as two" + list (feedsBack));
    check (loses.isEmpty(), what + "neither side gets lost" + list (loses));
    check (foldsUp.isEmpty(), what + "only a switch that says MONO makes stereo mono" + list (foldsUp));
    check (mixesUp.isEmpty(), what + "two sides, two pedals" + list (mixesUp));
}

/** Chords, full enough that a comb filter can't tip the balance, at uneven times, so that no tremolo or pan can fall in step. */
Sound chords (double seconds)
{
    static constexpr double roots[4][5] = { { 82.4, 123.5, 164.8, 196.0, 246.9 }, { 98.0, 146.8, 196.0, 246.9, 392.0 },
                                            { 130.8, 164.8, 196.0, 261.6, 329.6 }, { 146.8, 220.0, 293.7, 370.0, 440.0 } };
    static constexpr double waits[] = { 0.50, 0.31, 0.67, 0.43, 0.29, 0.59, 0.37 };
    Sound s (1, (int) (seconds * rate));
    double struck = 0.0;
    int strums = 0;
    for (int i = 0; i < s.getNumSamples(); ++i)
    {
        const auto t = i / rate;
        if (t - struck >= waits[strums % 7])
        {
            struck = t;
            ++strums;
        }
        const auto since = t - struck;
        const auto& chord = roots[strums & 3];
        double v = 0.0;
        for (int string = 0; string < 5; ++string)
            for (int h = 1; h * chord[string] < 5000.0 && h <= 16; ++h)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * h * chord[string] * t * (1.0 + 0.0002 * string)) / h * std::exp (-(2.0 + 0.7 * h) * since);
        s.setSample (0, i, (float) (0.09 * v * juce::jmin (1.0, since * 400.0)));
    }
    return s;
}

void balance (int part, int parts)
{
    std::cout << "Balance of the stereo pedals\n";
    const auto played = chords (4.8);
    const Signal in = [&] (int i) { return played.getSample (0, i); };
    // These tip to one side because that's what the setting is for: one side dry and the other wet, or one side switched off.
    // On the CE-1 the wet jack really is hotter than the dry one, by the resistors in its schematic.
    const juce::StringArray meantTo { "bossps2", "bosssl2", "bossce1", "lovetoneflange", "lovetonewobulator (Left", "lovetonewobulator (Right" };
    juce::StringArray tipped;
    int stereo = 0;
    const auto& types = pe::getPedalTypes();
    for (int t = part; t < (int) types.size(); t += parts)
        for (const auto& s : settingsOf (types[(size_t) t].info))
        {
            const auto name = types[(size_t) t].info.id + " (" + s.name;
            const auto brief = run (t, s.knobs, 24000, in, in);
            if (dB (difference (brief, 0, brief, 1, 0, 24000), level (brief, 0, 0, 24000)) < -60.0f)
                continue; // both sides alike
            ++stereo;
            const auto out = run (t, s.knobs, played.getNumSamples(), in, in);
            const auto d = dB (level (out, 1, 0, out.getNumSamples()), level (out, 0, 0, out.getNumSamples()));
            const bool expected = std::any_of (meantTo.begin(), meantTo.end(), [&] (const String& m) { return name.startsWith (m); });
            if (std::abs (d) > 3.0f && ! expected)
                tipped.add (name + ") " + String (d, 1) + " dB");
        }
    check (tipped.isEmpty(), String (stereo) + " stereo settings: right as loud as left" + (tipped.isEmpty() ? String() : " - not " + tipped.joinIntoString (", ")));
}

void sharing()
{
    std::cout << "One model for two equal sides\n";
    Sound b (2, 480);
    juce::dsp::AudioBlock<float> block (b);
    pe::SharedSides sides;
    sides.prepare (rate);
    int copies = 0;
    const auto copy = [&copies] { ++copies; };
    const auto fill = [&b] (float l, float r) { for (int i = 0; i < 480; ++i) b.setSample (0, i, l), b.setSample (1, i, r); };

    fill (0.1f, 0.1f);
    int working = sides.begin (block, copy);
    fill (0.5f, 0.2f); // (the left model has done its work, the right side still holds what went in)
    sides.share (block);
    sides.end (block);
    check (working == 1 && copies == 0 && juce::exactlyEqual (b.getSample (1, 100), 0.5f), "the same on both sides: one works, the other copies");

    fill (0.1f, 0.2f);
    working = sides.begin (block, copy);
    sides.end (block);
    fill (0.0f, 0.0f);
    const int silent = sides.begin (block, copy);
    fill (0.0f, 0.3f); // an echo that only the right side has
    sides.share (block);
    sides.end (block);
    check (working == 2 && silent == 2 && copies == 1 && b.getSample (1, 100) > 0.0f, "different sides: both work, and go on when the playing stops");

    int blocks = 0;
    do
    {
        fill (0.0f, 0.0f);
        working = sides.begin (block, copy);
        sides.end (block);
    } while (working == 2 && ++blocks < 5000);
    check (std::abs (blocks * 480 / rate - 10.0) < 0.1, "they share again after " + String (blocks * 480 / rate, 1) + " s without a difference");
    fill (0.0f, 0.1f);
    check (sides.begin (block, copy) == 2 && copies == 2, "and the right one takes over the left one's state when they part again");
}

void onTheBoard()
{
    std::cout << "A mono track with a stereo output\n";
    const auto play = [] (PedalProcessor& p, int samples, const Signal& in, int from = 0) { return boardtests::play (p, samples, [&] (int i) { return in (from + i); }); };
    const auto type = [] (const char* id) { return pe::findPedalType (id); };
    const auto open = [] (PedalProcessor& p, int ins) { p.setPlayConfigDetails (ins, 2, rate, 512); p.prepareToPlay (rate, 512); };

    // These six used to be handed their own last block back on a mono track. The distortions howled on by themselves.
    for (const char* id : { "bossmz2", "bossdf2", "bossdm2", "bossce2", "bossvb2", "bossdc2" })
    {
        PedalProcessor p;
        open (p, 1);
        p.addPedal (type (id));
        const auto out = play (p, 3 * 48000, [] (int i) { return i < 48000 ? guitar (i) : 0.0f; });
        const auto after = dB (level (out, 0, 2 * 48000, 3 * 48000), level (out, 0, 0, 48000));
        check (after < -45.0f, pe::getPedalTypes()[(size_t) type (id)].info.name + ": quiet once you stop playing (" + String (after, 0) + " dB)");
    }

    // turn a pedal's knobs, then put a stereo pedal in front of it: the right side has to have followed
    // (a chorus: its sides differ from the first sample, so nothing can put it right by chance)
    for (const char* id : { "bossmt2", "kloncentaur", "jhspackrat", "fairfieldmeetmaude", "mxrdynacomp" })
    {
        PedalProcessor p;
        open (p, 1);
        p.addPedal (type (id));
        play (p, 4800, guitar);
        for (int k = 0; k < (int) pe::getPedalTypes()[(size_t) type (id)].info.knobs.size(); ++k)
            if (auto* knob = p.apvts.getParameter (PedalProcessor::knobParamId (0, k)); pe::getPedalTypes()[(size_t) type (id)].info.knobs[(size_t) k].rotaryNames.empty())
                knob->setValueNotifyingHost (knob->getValue() < 0.5f ? knob->getValue() + 0.4f : knob->getValue() - 0.3f);
        play (p, 24000, guitar);
        p.addPedal (type ("line6mm4"), 0);
        const auto out = play (p, 96000, guitar);
        const auto d = dB (level (out, 1, 24000, 96000), level (out, 0, 24000, 96000));
        check (std::abs (d) < 2.0f, "a stereo chorus put before the " + pe::getPedalTypes()[(size_t) type (id)].info.name + ": right as loud as left (" + String (d, 1) + " dB)");
    }

    // whatever is on the board and whatever happens to it, a mono track sounds like a stereo track with the guitar on both sides
    juce::Random dice (20261225);
    bool same = true;
    String worst;
    for (int go = 0; go < 6; ++go)
    {
        PedalProcessor mono, stereo;
        open (mono, 1);
        open (stereo, 2);
        juce::StringArray story;
        const auto both = [&] (const std::function<void (PedalProcessor&)>& change) { change (mono); change (stereo); };
        for (int step = 0; step < 9; ++step)
        {
            const int what = step < 3 ? 0 : dice.nextInt (5), number = (int) mono.getChain().size();
            const int chosen = dice.nextInt ((int) pe::getPedalTypes().size()), place = dice.nextInt (number + 1), slot = number > 0 ? mono.getChain()[(size_t) dice.nextInt (number)] : 0;
            const float value = dice.nextFloat();
            const int knob = dice.nextInt (6);
            if (what == 0 && number < 5)
                both ([&] (PedalProcessor& p) { p.addPedal (chosen, place); }), story.add ("+" + pe::getPedalTypes()[(size_t) chosen].info.id);
            else if (what == 1)
                both ([&] (PedalProcessor& p) { p.movePedal (number - 1, 0); }), story.add ("move");
            else if (what == 2)
                both ([&] (PedalProcessor& p) { boardtests::set (p, PedalProcessor::bypassParamId (slot), value < 0.5f ? 1.0f : 0.0f); }), story.add ("bypass");
            else
                both ([&] (PedalProcessor& p) { boardtests::set (p, PedalProcessor::knobParamId (slot, knob), value); }), story.add ("knob");

            const auto a = play (mono, 4800, guitar, step * 4800), b = play (stereo, 4800, guitar, step * 4800);
            for (int ch = 0; ch < 2 && same; ++ch)
                if (difference (a, ch, b, ch, 0, 4800) > 0.0f)
                {
                    same = false;
                    worst = " - not after " + story.joinIntoString (" ");
                }
        }
    }
    check (same, "random boards: mono track = stereo track with the same on both sides" + worst);

    // pedals that make stereo do so on a mono track without being asked
    for (const char* id : { "lovetonewobulator", "bosspn2", "bossrv6", "afterglow" })
    {
        PedalProcessor p;
        open (p, 1);
        p.addPedal (type (id));
        const auto out = play (p, 48000, guitar);
        check (difference (out, 0, out, 1, 4800, 48000) > 0.05f * level (out, 0, 4800, 48000), pe::getPedalTypes()[(size_t) type (id)].info.name + ": stereo on a mono track");
    }
}
} // namespace
} // namespace stereotests

/** Parts 0 .. parts - 1 share out the pedals; the board's own tests go with the first two. */
static void stereoTests (int part, int parts)
{
    stereotests::everyPedal (part, parts);
    stereotests::balance (part, parts);
    if (part == 0)
        stereotests::sharing();
    if (part == juce::jmin (1, parts - 1))
        stereotests::onTheBoard();
}
