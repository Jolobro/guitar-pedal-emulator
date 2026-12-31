// Dew Point tests. Included by EngineTests.cpp (uses its helpers; run alone with --dewpoint, or one part of it with --dewpoint=2).

#include "Pedals/DewPoint.h"

#include <map>
#include <set>

namespace dewpointtests
{
namespace
{
using juce::String;
using D = pe::DewPoint;
using Sound = juce::AudioBuffer<float>;
using KnobsAt = std::function<pe::KnobValues (int)>;

double hzOf (int midi) { return 440.0 * std::exp2 ((midi - 69) / 12.0); }
double midiOf (double hz) { return 69.0 + 12.0 * std::log2 (hz / 440.0); }
int classOf (double hz) { return ((juce::roundToInt (midiOf (hz)) % 12) + 12) % 12; }

/** What a pickup hears of a plucked string: the harmonics it has depend on where it's picked and where the pickup sits, and the
    note itself is often the weakest of them. */
void pluckInto (Sound& b, double at, int midi, double seconds, float loud, double rate, double pick = 0.13, double pickup = 0.11)
{
    juce::Random click (midi);
    const auto from = (int) (at * rate), length = juce::jmin (b.getNumSamples() - from, (int) (seconds * rate));
    for (int i = 0; i < length; ++i)
    {
        const auto t = i / rate;
        auto v = 0.0;
        for (int h = 1; h * hzOf (midi) < 6000.0 && h <= 24; ++h)
            v += std::sin (juce::MathConstants<double>::pi * h * pick) * std::sin (juce::MathConstants<double>::pi * h * pickup) / h
                 * std::sin (juce::MathConstants<double>::twoPi * h * hzOf (midi) * t) * std::exp (-(0.9 + 0.25 * h + h * hzOf (midi) / 900.0) * t);
        if (t < 0.004)
            v += 0.05 * (2.0 * click.nextDouble() - 1.0) * (1.0 - t / 0.004);
        const auto y = (float) (loud * v * juce::jmin (1.0, t / 0.0008) * juce::jmin (1.0, (length - i) / (0.02 * rate)));
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            b.addSample (ch, from + i, y);
    }
}

struct Chord { const char* name; std::vector<int> notes; };
const std::vector<Chord> chords { { "C", { 48, 52, 55, 60, 64 } }, { "Am", { 45, 52, 57, 60, 64 } }, { "Em", { 40, 47, 52, 55, 59, 64 } }, { "G7", { 43, 47, 50, 55, 59, 65 } },
                                  { "Fmaj7", { 53, 57, 60, 64 } }, { "Dm", { 50, 57, 62, 65 } }, { "E5", { 40, 47, 52 } }, { "Bm", { 47, 54, 59, 62, 66 } } };

/** Those chords, one after another. */
Sound progression (double each = 1.5, double rate = 44100.0, double tail = 0.0, int channels = 2)
{
    Sound b (channels, (int) (((double) chords.size() * each + 0.2 + tail) * rate));
    b.clear();
    for (size_t c = 0; c < chords.size(); ++c)
        for (size_t n = 0; n < chords[c].notes.size(); ++n)
            pluckInto (b, 0.1 + (double) c * each + 0.008 * (double) n, chords[c].notes[n], each - 0.02 - 0.008 * (double) n, 0.55f, rate);
    return b;
}
Sound melody (const std::vector<int>& notes, double gap = 0.3, double tail = 0.0, double rate = 44100.0)
{
    Sound b (2, (int) ((0.1 + gap * (double) notes.size() + 0.4 + tail) * rate));
    b.clear();
    for (size_t n = 0; n < notes.size(); ++n)
        pluckInto (b, 0.1 + gap * (double) n, notes[n], n + 1 < notes.size() ? gap + 0.02 : 0.45, 0.8f, rate);
    return b;
}

pe::KnobValues with (std::initializer_list<std::pair<int, float>> changes, bool isEmpty = false)
{
    auto k = defaultsFor ("dewpoint");
    if (isEmpty) // only what's asked for, and no guitar
    {
        for (const int i : { (int) D::glass, (int) D::dew, (int) D::sky, (int) D::gloss, (int) D::ripple, (int) D::birds, (int) D::tide })
            k[(size_t) i] = 0.0f;
        k[D::mix] = 1.0f;
        k[D::optimism] = 0.5f;
    }
    for (const auto& [knob, v] : changes)
        k[(size_t) knob] = v;
    return k;
}

Sound through (D& pedal, Sound b, const KnobsAt& knobsAt, double rate = 44100.0, int block = 512, const std::function<void (int)>& after = {}, double bpm = 120.0)
{
    pedal.prepare (rate, block, b.getNumChannels());
    for (int s = 0; s < b.getNumSamples(); s += block)
    {
        pedal.setTempo (bpm);
        pedal.process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (block, b.getNumSamples() - s)), knobsAt (s));
        if (after)
            after (s);
    }
    return b;
}
Sound through (const Sound& b, const pe::KnobValues& k, double rate = 44100.0, int block = 512)
{
    D pedal;
    return through (pedal, b, [&] (int) { return k; }, rate, block);
}

struct Heard { double at; D::Event event; };
/** Everything that sounded, and when. */
std::vector<Heard> eventsOf (const Sound& b, const KnobsAt& knobsAt, double rate = 44100.0, double bpm = 120.0)
{
    D pedal;
    std::vector<Heard> all;
    int seen = 0;
    through (pedal, b, knobsAt, rate, 64, [&] (int s)
    {
        for (const int now = juce::roundToInt (pedal.light (D::eventNumber)); seen != now; seen = (seen + 1) % D::countTo)
            all.push_back ({ (s + 32) / rate, D::eventFrom ([&] (int i) { return pedal.light (i); }, seen) });
    }, bpm);
    return all;
}
std::vector<Heard> eventsOf (const Sound& b, const pe::KnobValues& k, double bpm = 120.0) { return eventsOf (b, [&] (int) { return k; }, 44100.0, bpm); }

double dB (double a, double b = 1.0) { return 20.0 * std::log10 (juce::jmax (1.0e-10, a) / juce::jmax (1.0e-10, b)); }
double rmsFrom (const Sound& b, int ch, double from, double to, double rate = 44100.0) { return rmsOf (b, ch, (int) (from * rate), juce::jmin (b.getNumSamples(), (int) (to * rate))); }
double both (const Sound& b, double from, double to, double rate = 44100.0) { return std::hypot (rmsFrom (b, 0, from, to, rate), rmsFrom (b, 1, from, to, rate)); }

/** Which of the notes in the air belong to a chord half a second after it was struck. */
struct Harmony { std::set<int> own; std::map<int, float> added; };
std::vector<Harmony> harmonies (float optimism)
{
    D pedal;
    const auto k = with ({ { D::optimism, optimism } });
    std::vector<Harmony> all (chords.size());
    through (pedal, progression(), [&] (int) { return k; }, 44100.0, 64, [&] (int s)
    {
        const auto t = s / 44100.0 - 0.1;
        const auto c = (int) (t / 1.5);
        if (t < 0.0 || c >= (int) chords.size() || std::abs (std::fmod (t, 1.5) - 0.5) > 32.0 / 44100.0)
            return;
        for (int i = 0; i < pedal.getToneCount(); ++i)
            if (const auto& tone = pedal.getTones()[i]; tone.fifths == 0 ? tone.weight > 0.2f : tone.weight > 0.12f)
            {
                if (tone.fifths == 0) all[(size_t) c].own.insert (classOf (tone.hz));
                else all[(size_t) c].added[classOf (tone.hz)] = tone.weight;
            }
    });
    return all;
}

//==============================================================================
/** It has to hear the right notes, or everything that's built on them is wrong. */
void ear()
{
    const auto heard = harmonies (0.5f);
    juce::StringArray wrong, missing;
    int found = 0, all = 0;
    for (size_t c = 0; c < chords.size(); ++c)
    {
        std::set<int> played;
        for (const auto n : chords[c].notes) played.insert (n % 12);
        for (const auto n : heard[c].own)
            if (played.count (n) == 0) wrong.add (String (chords[c].name) + ": " + juce::MidiMessage::getMidiNoteName (n, true, false, 4));
        for (const auto n : played)
            heard[c].own.count (n) != 0 ? ++found : (missing.add (String (chords[c].name) + ": " + juce::MidiMessage::getMidiNoteName (n, true, false, 4)), 0);
        all += (int) played.size();
    }
    check (wrong.isEmpty(), "chords: it hears no note that isn't there " + wrong.joinIntoString (", "));
    check (found >= all - 2, "and " + String (found) + " of the " + String (all) + " that are" + (missing.isEmpty() ? String() : " (not " + missing.joinIntoString (", ") + ")"));

    // one bell for each note of a melody, on that note, soon after it's picked
    const std::vector<int> tune { 64, 67, 69, 71, 74, 71, 69, 67, 64, 72, 71, 76 };
    const auto bells = eventsOf (melody (tune), with ({ { D::glass, 0.5f } }, true));
    int right = 0, extra = 0;
    std::vector<double> late;
    for (size_t n = 0; n < tune.size(); ++n)
    {
        bool isFirst = true;
        for (const auto& h : bells)
            if (const auto t = h.at - (0.1 + 0.3 * (double) n); h.event.what == D::glassNote && t >= 0.0 && t < 0.3)
            {
                const bool isRight = std::abs (midiOf (h.event.hz) - tune[n] - 12) < 0.4;
                if (isRight && std::exchange (isFirst, false)) ++right, late.push_back (t);
                else ++extra;
            }
    }
    std::sort (late.begin(), late.end());
    check (right == (int) tune.size() && extra <= 4, "a melody: " + String (right) + " of " + String ((int) tune.size()) + " notes have their bell an octave up, with " + String (extra) + " overtones besides");
    check (! late.empty() && late[late.size() / 2] < 0.028 && late.back() < 0.045, "it comes " + String (juce::roundToInt (1000.0 * late[late.size() / 2])) + " ms after the pick, " + String (juce::roundToInt (1000.0 * late.back())) + " at most");

    // in tune: the bell of an A at 440 Hz
    const auto rung = through (melody ({ 69 }, 0.9), with ({ { D::glass, 0.5f } }, true));
    auto best = 0.0f;
    auto bestHz = 0.0;
    for (double hz = 860.0; hz < 900.0; hz += 0.25)
        if (const auto m = (float) toneMagnitude (rung, 0, hz, 15000, 40000, 44100.0); m > best) best = m, bestHz = hz;
    check (std::abs (1200.0 * std::log2 (bestHz / 880.0)) < 6.0, "and is in tune (" + String (1200.0 * std::log2 (bestHz / 880.0), 1) + " cents)");

    Sound silence (2, 88200);
    silence.clear();
    check (eventsOf (silence, with ({})).empty(), "it doesn't imagine things in silence");
}

/** Optimism is music theory: fifths on top of the chord, or underneath it, and never one that would clash. */
void optimism()
{
    const auto names = [] (const std::map<int, float>& notes) { juce::StringArray s; for (const auto& [n, w] : notes) s.add (juce::MidiMessage::getMidiNoteName (n, true, false, 4)); return s.joinIntoString (" "); };
    const auto up = harmonies (0.74f), over = harmonies (1.0f), down = harmonies (0.26f), half = harmonies (0.5f);
    const auto has = [] (const Harmony& h, int n) { return h.own.count (n) != 0 || h.added.count (n) != 0; };
    constexpr int C = 0, D_ = 2, F = 5, Fs = 6, G = 7, A = 9, B = 11;

    bool nothing = true;
    for (const auto& h : half) nothing = nothing && h.added.empty();
    check (nothing, "half full: the chord stays as it is");
    check (has (up[0], B) && has (up[0], D_) && ! has (up[0], F) && ! has (up[0], Fs), "a little: C has its major seventh and its ninth (C E G + " + names (up[0].added) + ")");
    check (has (up[1], B) && has (up[1], G) && ! has (up[1], F), "Am becomes Am9 (A C E + " + names (up[1].added) + ")");
    check (has (up[2], Fs) && has (up[2], D_) && ! has (up[2], C), "Em becomes Em9 (E G B + " + names (up[2].added) + ")");
    check (has (up[3], A) && ! has (up[3], Fs) && ! has (up[3], C), "G7 becomes G9, and the F sharp and the C that would clash with it are left out (G B D F + " + names (up[3].added) + ")");
    check (has (over[0], Fs) && has (over[0], A), "overflowing: C is Lydian, with its raised fourth (C E G + " + names (over[0].added) + ")");
    check (has (down[0], F) && has (down[0], A) && ! has (down[0], Fs), "down: the same C stands on an F, Fmaj9 (" + names (down[0].added) + " + C E G)");
    check (has (down[1], D_) && has (down[1], F), "and Am on a D (" + names (down[1].added) + " + A C E)");
    check (D::moodText (0.5f) == "half full" && D::moodText (0.0f) == "empty" && D::moodText (1.0f) == "overflowing" && D::moodText (0.75f).startsWith ("+4"), "the knob says so (" + D::moodText (0.75f) + ")");
}

//==============================================================================
/** Drops: on the notes of the chord, in step with the song, climbing or falling with Optimism. */
void dew()
{
    // one chord that rings on; the pick stroke is at 0.1 s
    Sound held (2, 44100 * 4);
    held.clear();
    for (const int n : { 48, 52, 55, 60, 64 })
        pluckInto (held, 0.1, n, 3.8, 0.55f, 44100.0);

    struct Case { D::Dripping how; double beats; const char* name; };
    for (const auto& c : { Case { D::eighths, 0.5, "1/8" }, { D::sixteenths, 0.25, "1/16" }, { D::triplets, 1.0 / 3.0, "1/8T" } })
    {
        const auto step = c.beats * 60.0 / 100.0; // at 100 beats a minute
        auto worst = 0.0;
        int drops = 0, wrong = 0;
        for (const auto& h : eventsOf (held, with ({ { D::dew, 0.7f }, { D::drip, pe::rotaryValue (c.how, D::numDrippings) } }, true), 100.0))
            if (h.event.what == D::waterDrop)
            {
                ++drops;
                const auto steps = (h.at - 0.1) / step;
                worst = juce::jmax (worst, std::abs (steps - std::round (steps)) * step);
                wrong += std::set<int> { 0, 4, 7 }.count (classOf (h.event.hz)) == 0 ? 1 : 0;
            }
        check (drops >= (int) (3.0 / step * 0.6) && worst < 0.006 && wrong == 0, "Drip " + String (c.name) + ": " + String (drops) + " drops, all on the beat (within " + String (1000.0 * worst, 1) + " ms) and on C, E and G");
    }
    std::vector<double> gaps;
    auto last = -1.0;
    for (const auto& h : eventsOf (held, with ({ { D::dew, 0.7f }, { D::drip, 0.0f } }, true)))
        if (h.event.what == D::waterDrop)
        {
            if (last >= 0.0) gaps.push_back (h.at - last);
            last = h.at;
        }
    std::sort (gaps.begin(), gaps.end());
    check (gaps.size() > 15 && gaps[gaps.size() * 9 / 10] > 2.5 * gaps[gaps.size() / 4], "Free: they fall whenever they like (" + String ((int) gaps.size() + 1) + " of them)");

    const auto climbs = [&] (float optimism)
    {
        int up = 0, down = 0;
        auto was = 0.0f;
        for (const auto& h : eventsOf (held, with ({ { D::dew, 1.0f }, { D::optimism, optimism } }, true)))
            if (h.event.what == D::waterDrop)
            {
                if (was > 0.0f) (h.event.hz > was ? up : down) += 1;
                was = h.event.hz;
            }
        return std::pair { up, down };
    };
    const auto [upUp, upDown] = climbs (0.9f);
    const auto [downUp, downDown] = climbs (0.1f);
    check (upUp > 1.3 * upDown && downDown > 1.3 * downUp, "they climb the chord with Optimism up (" + String (upUp) + " steps up, " + String (upDown) + " down) and come down it with Optimism down (" + String (downUp) + ", " + String (downDown) + ")");

    // a single drop starts low and comes up to its note
    pe::dewpoint::Drops drops;
    drops.prepare (44100.0);
    drops.drop (1000.0f, 0.5f, 0.0f, 4.0f, 0.3f);
    Sound one (1, 8192);
    for (int i = 0; i < one.getNumSamples(); ++i)
    {
        auto l = 0.0f, r = 0.0f;
        drops.run (l, r);
        one.setSample (0, i, l);
    }
    const auto pitch = [&] (int from, int to) { int crossings = 0; double first = 0.0, end = 0.0; for (int i = from + 1; i < to; ++i) if (one.getSample (0, i - 1) < 0.0f && one.getSample (0, i) >= 0.0f) { const auto at = i - (double) one.getSample (0, i) / (one.getSample (0, i) - one.getSample (0, i - 1)); if (crossings++ == 0) first = at; end = at; } return 44100.0 * (crossings - 1) / (end - first); };
    check (pitch (30, 240) < 880.0 && std::abs (pitch (1800, 3600) - 1000.0) < 5.0, "a drop rises on to its note (" + String (juce::roundToInt (pitch (30, 240))) + " to " + String (juce::roundToInt (pitch (1800, 3600))) + " Hz)");
}

//==============================================================================
void birds()
{
    const std::vector<int> tune { 64, 67, 71, 69 };
    const auto played = melody (tune, 0.3, 8.0);
    const auto stopped = 0.1 + 0.3 * 4;
    const auto songs = [&] (float knob)
    {
        std::vector<Heard> all;
        for (const auto& h : eventsOf (played, with ({ { D::birds, knob } })))
            if (h.event.what == D::leftBird || h.event.what == D::rightBird)
                all.push_back (h);
        return all;
    };
    const auto one = songs (0.3f), two = songs (0.5f), many = songs (1.0f);
    bool sameNotes = one.size() == tune.size();
    for (size_t i = 0; i < one.size() && sameNotes; ++i)
        sameNotes = classOf (one[i].event.hz) == tune[i] % 12 && one[i].event.hz > 2000.0f && one[i].event.what == D::leftBird;
    check (songs (0.0f).empty(), "no birds with the knob at 0");
    check (sameNotes && one.front().at > stopped + 0.2 && one.front().at < stopped + 1.6, "a bird sings the last notes back, " + String (one.empty() ? 0.0 : one.front().at - stopped, 1) + " s after the playing stops");
    check (std::any_of (two.begin(), two.end(), [] (const Heard& h) { return h.event.what == D::rightBird; }) && many.size() > two.size(), "further up a second one answers, and they go on longer (" + String ((int) one.size()) + ", " + String ((int) two.size()) + ", " + String ((int) many.size()) + " syllables)");
    auto firstEnds = 0.0, secondStarts = 100.0;
    for (const auto& h : two)
        h.event.what == D::leftBird ? firstEnds = juce::jmax (firstEnds, h.at) : secondStarts = juce::jmin (secondStarts, h.at);
    check (secondStarts > firstEnds + 0.4, "and waits its turn (" + String (secondStarts - firstEnds, 1) + " s)");
    int during = 0;
    for (const auto& h : eventsOf (melody ({ 64, 67, 71, 69, 64, 67, 71, 69, 64, 67, 71, 69 }), with ({ { D::birds, 1.0f } })))
        during += h.event.what == D::leftBird || h.event.what == D::rightBird ? 1 : 0;
    check (during == 0, "they never sing over the guitar");
    auto interrupted = melody (tune, 0.3, 4.0); // it's still singing when the guitar comes back in
    const auto comesBack = one.empty() ? 2.0 : one[1].at + 0.01;
    pluckInto (interrupted, comesBack, 64, 1.0, 0.8f, 44100.0);
    int after = 0;
    for (const auto& h : eventsOf (interrupted, with ({ { D::birds, 0.3f } })))
        after += (h.event.what == D::leftBird || h.event.what == D::rightBird) && h.at > comesBack + 0.02 && h.at < comesBack + 0.8 ? 1 : 0;
    check (after == 0, "and stop when you start again");
}

/** Hello: a start-up sound out of the last chord. */
void hello()
{
    auto b = progression (1.5, 44100.0, 6.0);
    const auto pressAt = [] (double from) { return [from] (int s) { return with ({ { D::dew, 0.0f }, { D::birds, 0.0f }, { D::hello, s / 44100.0 >= from && s / 44100.0 < from + 0.2 ? 1.0f : 0.0f } }); }; };
    b.clear (0, (int) (1.6 * 44100.0), b.getNumSamples() - (int) (1.6 * 44100.0)); // only the first chord, C
    b.clear (1, (int) (1.6 * 44100.0), b.getNumSamples() - (int) (1.6 * 44100.0));
    std::vector<Heard> notes;
    for (const auto& h : eventsOf (b, pressAt (2.5)))
        if (h.event.what == D::glassNote && h.at > 2.45)
            notes.push_back (h);
    bool climbs = notes.size() >= 5, fits = true;
    for (size_t i = 1; i + 2 < notes.size(); ++i) climbs = climbs && notes[i].event.hz > notes[i - 1].event.hz;
    for (const auto& n : notes) fits = fits && std::set<int> { 0, 2, 4, 7, 9, 11 }.count (classOf (n.event.hz)) != 0;
    check (climbs && fits, "Hello climbs through the last chord, C (" + String ((int) notes.size()) + " notes, up to " + (notes.empty() ? String() : juce::MidiMessage::getMidiNoteName (juce::roundToInt (midiOf (notes[notes.size() - 2].event.hz)), true, true, 4)) + ")");

    // it's a greeting, not an alarm: no louder than the playing was
    {
        D pedal;
        const auto y = through (pedal, b, pressAt (2.5));
        auto loudest = 0.0;
        for (double t = 2.5; t < 5.0; t += 0.1) loudest = juce::jmax (loudest, both (y, t, t + 0.4));
        const auto before = both (y, 0.1, 0.5);
        check (dB (loudest, before) < 0.0 && dB (loudest, before) > -14.0, "and is no louder than the playing was (" + String (dB (loudest, before), 1) + " dB)");
    }

    Sound silence (2, 44100 * 4);
    silence.clear();
    D pedal;
    const auto greeted = through (pedal, silence, pressAt (0.5));
    D bare;
    const auto still = through (bare, silence, [&] (int s) { auto k = with ({}, true); k[D::hello] = pressAt (0.5) (s)[D::hello]; return k; });
    check (dB (both (still, 0.6, 2.5)) > -45.0 && dB (both (still, 3.6, 4.0)) < dB (both (still, 0.6, 2.5)) - 10.0, "also with every other knob at 0");
    check (rmsFrom (greeted, 0, 0.0, 0.45) <= 0.0f && dB (both (greeted, 0.6, 2.5)) > -45.0, "it greets you even if nothing has been played yet (" + String (juce::roundToInt (dB (both (greeted, 0.6, 2.5)))) + " dB)");
}

/** Hang: stuck while it's held, then a rush to catch up, and after that as if nothing had happened. */
void hang()
{
    const auto x = progression (0.75);
    const auto free = with ({ { D::birds, 0.0f } });
    const auto hold = [&] (double from, double to) { return [&free, from, to] (int s) { auto k = free; k[D::hang] = s / 44100.0 >= from && s / 44100.0 < to ? 1.0f : 0.0f; return k; }; };
    D a, b;
    const auto usual = through (a, x, [&] (int) { return free; }, 44100.0, 63), hung = through (b, x, hold (2.0, 3.2), 44100.0, 63);
    const auto apart = [&] (double from, double to) { auto most = 0.0f; for (int i = (int) (from * 44100.0); i < (int) (to * 44100.0); ++i) most = juce::jmax (most, std::abs (usual.getSample (0, i) - hung.getSample (0, i))); return most; };
    check (apart (0.0, 1.99) <= 0.0f, "nothing changes before it's pressed");
    const auto loop = (int) (44100.0 * 0.125); // a sixteenth at 120
    auto repeats = 0.0, all = 0.0;
    for (int i = (int) (2.3 * 44100.0); i < (int) (3.0 * 44100.0); ++i)
    {
        repeats += juce::square ((double) hung.getSample (0, i) - hung.getSample (0, i - loop));
        all += juce::square ((double) hung.getSample (0, i));
    }
    check (all > 0.1 && repeats < 1.0e-3 * all, "while it's held, one sixteenth goes round and round (" + String (juce::roundToInt (10.0 * std::log10 (juce::jmax (1.0e-15, repeats / all)))) + " dB off)");
    check (apart (3.2, 3.6) > 0.05f && apart (4.0, 5.9) <= 0.0f, "let go, and 0.6 s later it has caught up with itself, to the sample");
    // (while it catches up everything is higher, and so steeper: that doesn't count)
    auto click = 0.0f, normal = 0.0f;
    for (int i = 1; i < x.getNumSamples(); ++i)
    {
        normal = juce::jmax (normal, std::abs (usual.getSample (0, i) - usual.getSample (0, i - 1)));
        if (i < (int) (3.2 * 44100.0) || i > (int) (3.75 * 44100.0))
            click = juce::jmax (click, std::abs (hung.getSample (0, i) - hung.getSample (0, i - 1)));
    }
    check (click < 1.15f * normal, "without a click at the seams (" + String (click, 3) + " from one sample to the next, " + String (normal, 3) + " without it)");

    // held for longer than it can remember: it stays stuck, and still comes back
    D longer;
    Sound tone (2, 44100 * 20);
    for (int i = 0; i < tone.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            tone.setSample (ch, i, 0.2f * std::sin (0.05f * (float) i));
    const auto plain = [] (int s) { auto k = with ({ { D::hang, s > 44100 && s < 44100 * 15 ? 1.0f : 0.0f } }, true); k[D::mix] = 0.0f; return k; };
    const auto back = through (longer, tone, plain);
    auto off = 0.0f;
    for (int i = 44100 * 18; i < tone.getNumSamples(); ++i)
        off = juce::jmax (off, std::abs (back.getSample (0, i) - tone.getSample (0, i)));
    check (off < 1.0e-6f && rmsFrom (back, 0, 13.0, 14.9) > 0.1f, "held for fourteen seconds it's still stuck, and comes back");
}

//==============================================================================
void engine()
{
    const auto x = progression (0.75);

    // the guitar isn't held up, and with everything off it isn't touched
    const auto off = with ({ { D::gloss, 0.0f }, { D::mix, 0.0f } });
    const auto dry = through (x, off);
    auto touched = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i)
        touched = juce::jmax (touched, std::abs (dry.getSample (0, i) - x.getSample (0, i)));
    check (touched < 1.0e-6f && D().latencySamples() == 0, "Mix on the guitar and Gloss at 0: exactly what went in (" + String (touched, 8) + ")");
    Sound click (2, 24000), quiet (2, 24000);
    click.clear(), quiet.clear();
    click.setSample (0, 20000, 0.5f), click.setSample (1, 20000, 0.5f);
    const auto clicked = through (click, defaultsFor ("dewpoint")), still = through (quiet, defaultsFor ("dewpoint"));
    int first = 0;
    while (first < 24000 && std::abs (clicked.getSample (0, first) - still.getSample (0, first)) < 1.0e-4f) ++first;
    check (first == 20000, "as it comes, a click comes out on the sample it went in on");

    // the same in blocks of any size
    for (const auto& [name, k] : { std::pair { "as it comes", with ({}) }, { "everything up", with ({ { D::dew, 1.0f }, { D::sky, 1.0f }, { D::ripple, 1.0f }, { D::tide, 0.6f }, { D::optimism, 1.0f }, { D::birds, 1.0f } }) } })
    {
        const auto whole = through (x, k), single = through (x, k, 44100.0, 1), odd = through (x, k, 44100.0, 77);
        auto apart = 0.0f;
        for (int i = 0; i < x.getNumSamples(); ++i)
            apart = juce::jmax (apart, std::abs (whole.getSample (1, i) - single.getSample (1, i)), std::abs (whole.getSample (1, i) - odd.getSample (1, i)));
        check (apart <= 0.0f, String (name) + ": the same in blocks of any size, down to one sample");
    }

    String levels;
    auto most = 0.0;
    const auto usual = both (through (x, defaultsFor ("dewpoint")), 0.2, 6.0);
    for (const double rate : { 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        const auto d = dB (both (through (progression (0.75, rate), defaultsFor ("dewpoint"), rate), 0.2, 6.0, rate), usual);
        most = juce::jmax (most, std::abs (d));
        levels << " " << String (d, 2);
    }
    check (most < 1.0, "as loud at 48, 88.2, 96 and 192 kHz as at 44.1 (" + levels.trim() + " dB)");

    const auto on = dB (both (through (x, defaultsFor ("dewpoint")), 0.1, 6.0), both (x, 0.1, 6.0));
    check (std::abs (on) < 3.0, "switching it on doesn't make it much louder (" + String (on, 1) + " dB)");

    // each knob brings in its part: silence without it, more of it further up
    juce::StringArray lacking;
    for (const auto& [knob, name] : { std::pair { D::glass, "Glass" }, { D::dew, "Dew" }, { D::sky, "Sky" }, { D::ripple, "Ripple" } })
    {
        std::vector<double> at;
        for (const float v : { 0.0f, 0.3f, 0.6f, 1.0f })
            at.push_back (dB (both (through (x, with ({ { knob, v } }, true)), 0.1, 6.0)));
        if (at[0] > -90.0 || at[1] < at[0] + 20.0 || at[2] < at[1] + 1.0 || at[3] < at[2] + 1.0)
            lacking.add (String (name) + " " + String (at[0], 0) + " " + String (at[1], 0) + " " + String (at[2], 0) + " " + String (at[3], 0));
    }
    check (lacking.isEmpty(), "Glass, Dew, Sky and Ripple: silent at 0, louder the further they're turned " + lacking.joinIntoString (", "));

    // Tide takes the treble away. (The drops stay clear; there are none here.)
    const auto treble = [&] (float tide)
    {
        auto y = through (x, with ({ { D::tide, tide }, { D::dew, 0.0f } }));
        for (int pass = 0; pass < 5; ++pass)
        {
            pe::dewpoint::Filter above;
            above.set (2500.0, 0.75, 44100.0);
            for (int i = 0; i < y.getNumSamples(); ++i)
                y.setSample (0, i, above.highOf (y.getSample (0, i)));
        }
        return dB (rmsFrom (y, 0, 0.1, 6.0));
    };
    const auto low = treble (0.0f), middle = treble (0.5f), high = treble (1.0f);
    check (middle < low - 8.0 && high < middle - 8.0, "Tide: what's above 2.5 kHz goes from " + String (juce::roundToInt (low)) + " to " + String (juce::roundToInt (middle)) + " to " + String (juce::roundToInt (high)) + " dB");

    // it all dies away once nobody plays
    auto ending = progression (0.75, 44100.0, 24.0);
    const auto over = through (ending, with ({ { D::sky, 0.6f }, { D::birds, 0.0f } }));
    check (dB (both (over, 28.0, 30.0)) < -85.0, "half a minute after the last chord it's quiet (" + String (juce::roundToInt (dB (both (over, 28.0, 30.0)))) + " dB)");

    juce::Random random (11);
    auto loudest = 0.0f;
    bool fine = true;
    for (int run = 0; run < 24; ++run)
    {
        D pedal;
        auto k = defaultsFor ("dewpoint");
        const auto y = through (pedal, x, [&] (int) // the knobs jump about while it plays
        {
            if (random.nextInt (9) == 0)
                k[(size_t) random.nextInt (D::numKnobs)] = random.nextInt (4) == 0 ? (float) random.nextInt (2) : random.nextFloat();
            return k;
        }, 44100.0, 256, {}, 40.0 + 200.0 * random.nextDouble());
        fine = fine && allFiniteIn (y);
        loudest = juce::jmax (loudest, y.getMagnitude (0, y.getNumSamples()));
    }
    check (fine && loudest < 9.0f, "24 takes with knobs jumping about: nothing breaks, peak " + String (loudest, 2));

    auto everything = with ({ { D::glass, 1.0f }, { D::dew, 1.0f }, { D::sky, 1.0f }, { D::ripple, 1.0f }, { D::tide, 0.5f }, { D::optimism, 1.0f }, { D::birds, 1.0f } });
    const auto five = progression (0.6, 48000.0);
    through (five, everything, 48000.0); // (the choir's voices are made the first time)
    const auto start = juce::Time::getMillisecondCounterHiRes();
    through (five, everything, 48000.0);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    check (ms < 600.0, "CPU: 5 s of stereo with everything up took " + String (juce::roundToInt (ms)) + " ms (" + String (ms / 50.0, 1) + "% of one core)");
}

//==============================================================================
void panel()
{
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.addPedal (pe::findPedalType ("dewpoint"));
    pe::PedalLookAndFeel look;
    pe::BoardComponent board (p);
    board.setLookAndFeel (&look);
    board.setSize (1100, 520);
    auto& pedal = *board.getItems()[0];
    std::vector<juce::Component*> parts;
    boardui::collect (pedal, parts);
    const auto part = [&] (const String& name) { const auto it = std::find_if (parts.begin(), parts.end(), [&] (auto* c) { return c->getName() == name; }); return it != parts.end() ? *it : nullptr; };
    const auto param = [&] (int k) { return p.apvts.getParameter (PedalProcessor::knobParamId (0, k)); };
    const auto press = [&] (const String& name, bool down)
    {
        auto* c = part (name);
        if (c != nullptr)
        {
            const auto e = boardui::mouseAt (*c, { 12.0f, 12.0f }, { 12.0f, 12.0f });
            down ? c->mouseDown (e) : c->mouseUp (e);
        }
        return c != nullptr;
    };

    int right = 0;
    const auto& specs = pe::getPedalTypes()[(size_t) pe::findPedalType ("dewpoint")].info.knobs;
    for (int k = 0; k <= D::volume; ++k)
        if (auto* slider = dynamic_cast<juce::Slider*> (part (specs[(size_t) k].name)))
        {
            slider->setValue (0.3, juce::sendNotificationSync);
            right += std::abs (param (k)->getValue() - 0.3f) < 1.0e-4f ? 1 : 0;
        }
    check (right == 10, "every knob and the duck turn what they say (" + String (right) + ")");
    right = 0;
    for (int i = D::numMallets; --i >= 0;)
        right += press ("Mallet " + String (i + 1), true) && press ("Mallet " + String (i + 1), false) && pe::rotaryIndex (param (D::mallet)->getValue(), D::numMallets) == i ? 1 : 0;
    for (int i = D::numDrippings; --i >= 0;)
        right += press ("Drip " + String (i + 1), true) && press ("Drip " + String (i + 1), false) && pe::rotaryIndex (param (D::drip)->getValue(), D::numDrippings) == i ? 1 : 0;
    check (right == D::numMallets + D::numDrippings, "so do the dock and the keys (" + String (right) + ")");

    for (const auto& [name, k] : { std::pair { "Hello", D::hello }, { "Hang", D::hang } })
    {
        press (name, true);
        const auto down = param (k)->getValue();
        press (name, false);
        check (down > 0.5f && param (k)->getValue() < 0.5f, String (name) + " is on only while it's held");
    }
    const auto* bypass = p.apvts.getParameter (PedalProcessor::bypassParamId (0));
    press ("Pedal", true), press ("Pedal", false);
    const bool isOff = bypass->getValue() > 0.5f;
    press ("Pedal", true), press ("Pedal", false);
    check (isOff && bypass->getValue() < 0.5f, "On switches it off and on");

    // the duck: dragging it moves the water, and it's where the water is
    auto* duck = dynamic_cast<juce::Slider*> (part ("Tide"));
    param (D::tide)->setValueNotifyingHost (0.0f);
    juce::Timer::callPendingTimersSynchronously();
    const auto spot = [&] { return juce::Point<float> (116.0f, (float) duck->getPositionOfValue (duck->getValue()) - 10.0f); };
    const auto from = spot();
    const bool isOnDuck = duck->hitTest ((int) from.x, (int) from.y), isOnSky = duck->hitTest ((int) from.x, (int) from.y - 100);
    duck->mouseDown (boardui::mouseAt (*duck, from, from));
    duck->mouseDrag (boardui::mouseAt (*duck, from.translated (0.0f, -68.0f), from));
    duck->mouseUp (boardui::mouseAt (*duck, from.translated (0.0f, -68.0f), from));
    check (isOnDuck && ! isOnSky && std::abs (param (D::tide)->getValue() - 0.5f) < 0.03f, "dragging the duck halfway up puts Tide at " + String (10.0f * param (D::tide)->getValue(), 1));

    const auto fresh = defaultsFor ("dewpoint");
    for (int i = 0; i < D::numKnobs; ++i)
        param (i)->setValueNotifyingHost (fresh[(size_t) i]);
    const auto look1 = [&] (juce::Rectangle<int> area) { return pedal.createComponentSnapshot (area, true, 1.0f).convertedToFormat (juce::Image::RGB); };
    const auto apart = [] (const juce::Image& a, const juce::Image& b)
    {
        auto sum = 0;
        for (int y = 0; y < a.getHeight(); y += 2)
            for (int x = 0; x < a.getWidth(); x += 2)
                for (const auto& [p1, p2] : { std::pair { a.getPixelAt (x, y), b.getPixelAt (x, y) } })
                    sum += std::abs ((int) p1.getRed() - (int) p2.getRed()) + std::abs ((int) p1.getGreen() - (int) p2.getGreen()) + std::abs ((int) p1.getBlue() - (int) p2.getBlue());
        return 4.0 * sum / (3.0 * a.getWidth() * a.getHeight());
    };
    juce::MidiBuffer midi;
    int position = 0;
    const auto played = progression (0.6, 48000.0);
    const auto play = [&] (double seconds)
    {
        for (int blocks = juce::jmax (1, (int) (seconds * 48000.0 / 512.0)); blocks > 0; --blocks)
        {
            Sound b (2, 512);
            for (int i = 0; i < 512; ++i, ++position)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, played.getSample (ch, position % played.getNumSamples()));
            p.processBlock (b, midi);
        }
    };
    const auto tick = [] { juce::Thread::sleep (34); juce::Timer::callPendingTimersSynchronously(); };
    auto thinking = 0.0, drawing = 0.0;
    for (int i = 0; i < 14; ++i)
    {
        play (0.035);
        juce::Thread::sleep (34);
        const auto a = juce::Time::getMillisecondCounterHiRes();
        juce::Timer::callPendingTimersSynchronously();
        const auto b = juce::Time::getMillisecondCounterHiRes();
        pedal.createComponentSnapshot ({ 0, 0, 660, 222 }, true, 2.0f);
        if (i >= 4)
        {
            thinking += (b - a) / 10.0;
            drawing += (juce::Time::getMillisecondCounterHiRes() - b) / 10.0;
        }
    }
    check (thinking + drawing < 12.0, "one picture of the landscape takes " + String (thinking, 1) + " ms to work out and " + String (drawing, 1) + " to draw");

    // the weather, the water, and a window that has stopped responding
    const juce::Rectangle<int> sky { 300, 20, 180, 60 }, meadow { 180, 110, 260, 60 }, all { 20, 20, 600, 420 };
    const auto settle = [&] (int ticks) { for (int i = 0; i < ticks; ++i) play (0.02), tick(); };
    settle (3);
    const auto fair = look1 (sky), dryLand = look1 (meadow);
    param (D::optimism)->setValueNotifyingHost (0.0f);
    settle (3);
    check (apart (fair, look1 (sky)) > 40.0, "with Optimism empty the sky is grey (" + String (juce::roundToInt (apart (fair, look1 (sky)))) + " apart)");
    param (D::optimism)->setValueNotifyingHost (fresh[D::optimism]);
    param (D::tide)->setValueNotifyingHost (1.0f);
    settle (3);
    check (apart (dryLand, look1 (meadow)) > 25.0, "at high tide the meadow is under water (" + String (juce::roundToInt (apart (dryLand, look1 (meadow)))) + ")");
    param (D::tide)->setValueNotifyingHost (0.0f);
    settle (3);
    const auto awake = look1 (all);
    param (D::hang)->setValueNotifyingHost (1.0f);
    settle (12);
    const auto pale = look1 (all);
    settle (6);
    check (apart (awake, pale) > 20.0 && apart (pale, look1 (all)) < 4.0, "while it hangs the picture goes pale and stands still (" + String (juce::roundToInt (apart (awake, pale))) + ", then " + String (apart (pale, look1 (all)), 1) + ")");
    param (D::hang)->setValueNotifyingHost (0.0f);
    settle (12);

    // it moves while the pedal is on, whether Logic plays or not, and not at all while it's off
    const juce::Rectangle<int> shoreline { 100, 176, 380, 40 };
    const auto movement = [&] (bool playing)
    {
        auto most = 0.0;
        auto last = look1 (shoreline);
        for (int i = 0; i < 10; ++i)
        {
            if (playing) play (0.035);
            tick();
            auto now = look1 (shoreline);
            if (i > 3) most = juce::jmax (most, apart (now, last));
            last = std::move (now);
        }
        return most;
    };
    const auto live = movement (true);
    juce::Thread::sleep (450);
    const auto idle = movement (false);
    p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    const auto off = movement (true);
    check (live > 0.5 && idle > 0.2 && off <= 0.0, "the water moves (by " + String (live, 1) + ", and " + String (idle, 1) + " while nothing plays), and stands still with the pedal off (" + String (off, 1) + ")");
    board.setLookAndFeel (nullptr);
}
} // namespace
} // namespace dewpointtests

static constexpr int dewPointTestParts = 6;

/** part: 0 to 5, or -1 for all of them. */
static void dewPointTests (int part)
{
    using namespace dewpointtests;
    std::cout << "Dew Point\n";
    if (part < 0 || part == 0) ear();
    if (part < 0 || part == 1) optimism(), birds();
    if (part < 0 || part == 2) dew(), hello();
    if (part < 0 || part == 3) hang();
    if (part < 0 || part == 4) engine();
    if (part < 0 || part == 5) panel();
}
