// Thin Ice tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --thinice, or one part of it with --thinice=2).

namespace thinicetests
{
namespace
{
using namespace originals;
using P = pe::ThinIce;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js -- ice   (see Tools/Originals/reference.js)
const std::vector<originals::Setting> settings {
    { "Skimming stones", { 0.899999976f, 0.449999988f, 0.419999987f, 0.419999987f, 0.5f, 0.0f, 0.219999999f, 0.460000008f, 0.536111116f } },
    { "Laser pond", { 1.0f, 0.899999976f, 0.119999997f, 0.300000012f, 0.5f, 0.0f, 0.0500000007f, 0.74000001f, 0.508333325f } },
    { "Falling through", { 0.550000012f, 0.0f, 0.5f, 0.720000029f, 0.0f, 0.0f, 0.349999994f, 0.560000002f, 0.605555534f } },
    { "Northern lights", { 0.5f, 0.0f, 0.550000012f, 0.720000029f, 1.0f, 0.0f, 0.419999987f, 0.5f, 0.572222233f } },
    { "It won't hold", { 0.920000017f, 0.150000006f, 0.600000024f, 0.550000012f, 0.5f, 0.800000012f, 0.200000003f, 0.5f, 0.51111114f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.104986f, 0.101630f, { -0.016916f, -0.133975f, 0.003385f, -0.157098f, -0.024979f, 0.060261f, -0.107335f, 0.010327f } },
      { 0.105337f, 0.102418f, { -0.016916f, -0.133975f, 0.003385f, -0.157098f, -0.022576f, -0.047809f, -0.161306f, 0.008185f } } }, // Skimming stones
    { { 0.118248f, 0.097539f, { 0.179454f, -0.027144f, 0.031228f, -0.026038f, -0.137847f, -0.028123f, 0.050295f, -0.117755f } },
      { 0.112256f, 0.095696f, { 0.179454f, -0.027144f, 0.031228f, -0.026038f, -0.145553f, -0.095001f, 0.102187f, -0.119675f } } }, // Laser pond
    { { 0.093805f, 0.126230f, { -0.032763f, -0.196369f, -0.041618f, -0.044458f, -0.153322f, 0.073886f, -0.054786f, -0.016186f } },
      { 0.093308f, 0.124406f, { -0.032763f, -0.196369f, -0.041618f, -0.044458f, -0.178726f, 0.025173f, -0.075711f, 0.003233f } } }, // Falling through
    { { 0.126957f, 0.098248f, { -0.051891f, -0.125366f, -0.093411f, 0.025233f, -0.085692f, 0.049575f, 0.195712f, 0.020238f } },
      { 0.126292f, 0.095688f, { -0.051891f, -0.125366f, -0.093411f, 0.025233f, -0.060758f, 0.050338f, 0.061869f, -0.035809f } } }, // Northern lights
    { { 0.094701f, 0.098812f, { -0.145261f, -0.183109f, -0.054745f, 0.140325f, -0.114325f, 0.124312f, -0.079519f, -0.042556f } },
      { 0.093173f, 0.097746f, { -0.145261f, -0.183109f, -0.054745f, 0.140325f, -0.067192f, -0.008958f, -0.056991f, -0.057393f } } }, // It won't hold
};
const Suspect pedal { "thinice", &settings, P::freeze };

//==============================================================================
constexpr double pi = juce::MathConstants<double>::pi;

/** The first sound without its stones, with some knobs elsewhere: the lake alone at 0 dB, unless they say otherwise. */
pe::KnobValues lakeWith (std::initializer_list<std::pair<int, float>> knobs)
{
    auto k = pedal.knobs (0);
    k[P::stone] = 0.0f;
    k[P::mix] = 1.0f;
    k[P::volume] = pe::original::MixAndVolume::volumeKnob (0.0f);
    for (const auto& [knob, place] : knobs)
        k[(size_t) knob] = place;
    return k;
}

/** One soft-edged note, a third of a second long, and then nothing. */
Sound note (double hz, double seconds, float loud = 0.4f)
{
    auto b = silence (seconds);
    for (int i = 0; i < juce::jmin (13230, b.getNumSamples()); ++i)
        for (int ch = 0; ch < 2; ++ch)
            b.setSample (ch, i, (float) (loud * std::sin (2.0 * pi * hz * i / 44100.0) * juce::square (std::sin (pi * i / 13230.0))));
    return b;
}
/** Plucks of the same string, one every so often: as hard as they're loud. */
Sound plucks (double seconds, double every, float loud, double rate = 44100.0)
{
    auto b = silence (seconds, rate);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto since = std::fmod (i / rate, every);
        for (int ch = 0; ch < 2; ++ch)
            b.setSample (ch, i, (float) (loud * std::cos (2.0 * pi * 220.0 * since) * std::exp (-7.0 * since)));
    }
    return b;
}

/** Everything that happens on the ice while the pedal plays. */
struct Happened { int kind; double size, side, at /* seconds */; };
std::vector<Happened> eventsIn (const Sound& x, const pe::KnobValues& k)
{
    auto p = pedal.make();
    std::vector<Happened> all;
    through (*p, x, [&] (int) { return k; }, 44100.0, 16, [&] (int end)
    {
        for (int seen = (int) all.size(); seen < (int) p->light (P::firstEvent); ++seen)
        {
            const auto value = [&] (int i) { return (double) p->light (P::firstEvent + 1 + 3 * (seen % 32) + i); };
            all.push_back ({ juce::roundToInt (value (0)), value (1), value (2), end / 44100.0 });
        }
    });
    return all;
}
String whole (double v) { return String (juce::roundToInt (v)); }
int count (const std::vector<Happened>& all, int kind, double from = 0.0) { return (int) std::count_if (all.begin(), all.end(), [=] (const Happened& h) { return h.kind == kind && h.at >= from; }); }

//==============================================================================
/** The first crossing: high notes run ahead, by the law for floating ice. */
void theLaw()
{
    // when a frequency's share of a click comes out, in ms (its group delay)
    const auto arrival = [] (const Sound& b, int ch, double hz)
    {
        auto re = 0.0, im = 0.0, lateRe = 0.0, lateIm = 0.0;
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const auto turn = 2.0 * pi * hz * i / 44100.0, c = b.getSample (ch, i) * std::cos (turn), s = -b.getSample (ch, i) * std::sin (turn);
            re += c;
            im += s;
            lateRe += i * c;
            lateIm += i * s;
        }
        return (lateRe * re + lateIm * im) / (re * re + im * im) / 44.1;
    };
    const auto clicked = [] (float chirp)
    {
        auto click = silence (0.58); // (the far shore of the widest lake answers after 0.6 s)
        for (int ch = 0; ch < 2; ++ch)
            click.setSample (ch, 0, 0.5f);
        return through (pedal, click, lakeWith ({ { P::chirp, chirp }, { P::lake, 1.0f }, { P::snow, 0.0f } }));
    };
    const auto pew = clicked (1.0f), plain = clicked (0.0f), half = clicked (0.5f);
    const auto law = [] (double hz) { return std::pow (hz, -0.6); };
    String times;
    auto off = 0.0;
    for (int ch = 0; ch < 2; ++ch)
    {
        const auto low = arrival (pew, ch, 300.0), high = arrival (pew, ch, 3000.0), slope = (low - high) / (law (300.0) - law (3000.0));
        for (int i = 0; i <= 8; ++i)
        {
            const auto hz = 300.0 * std::pow (10.0, i / 8.0), at = arrival (pew, ch, hz);
            off = juce::jmax (off, std::abs (at - (high + slope * (law (hz) - law (3000.0)))));
            if (ch == 0 && i % 2 == 0)
                times << (i > 0 ? ", " : "") << juce::roundToInt (hz) << " Hz after " << juce::roundToInt (at);
        }
    }
    const auto spread = [&] (const Sound& b) { return arrival (b, 0, 300.0) - arrival (b, 0, 3000.0); };
    check (off < 5.0 && spread (pew) > 90.0, "a click at Chirp 10 falls as on floating ice (" + times + " ms): never more than " + String (off, 1) + " ms off the law, f to the -0.6");
    check (std::abs (spread (plain)) < 0.5 && spread (half) > 5.0 && spread (half) < 0.4 * spread (pew), "at Chirp 0 it all arrives at once (300 Hz and 3 kHz " + String (std::abs (spread (plain)), 2) + " ms apart), at 5 there's " + whole (spread (half)) + " ms between them, at 10 " + whole (spread (pew)));

    auto click = silence (0.3);
    click.setSample (0, 4410, 0.5f), click.setSample (1, 4410, 0.5f);
    const auto dry = through (pedal, click, pedal.knobs (0));
    int first = 0;
    while (first < dry.getNumSamples() && std::abs (dry.getSample (0, first)) < 1.0e-4f)
        ++first;
    check (first == 4410 && pedal.make()->latencySamples() == 0, "the guitar itself comes out on the sample it went in on");
}

/** What the lake does with a note after that. */
void theLake()
{
    // Melt, on the widest lake: the first answer from the far shore, and the one after it
    const auto level = [] (const Sound& b, double hz, double from, double to)
    {
        Sound soft (1, (int) ((to - from) * 44100.0));
        for (int i = 0; i < soft.getNumSamples(); ++i)
            soft.setSample (0, i, (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / soft.getNumSamples())) * b.getSample (0, i + (int) (from * 44100.0)));
        return dB (toneMagnitude (soft, 0, hz, 0, soft.getNumSamples(), 44100.0));
    };
    const auto melted = [&] (float melt, double once, double twice)
    {
        const auto y = through (pedal, note (440.0, 3.0), lakeWith ({ { P::melt, melt }, { P::lake, 1.0f }, { P::decay, 0.8f } }));
        return std::array { level (y, once, 0.65, 1.65) - level (y, 440.0, 0.65, 1.65), level (y, twice, 1.7, 2.7) - level (y, once, 1.7, 2.7), level (y, once, 0.65, 1.65) };
    };
    const auto up = melted (1.0f, 880.0, 1760.0), down = melted (0.0f, 220.0, 110.0);
    check (up[0] > 40.0 && up[1] > 40.0 && up[2] > -50.0, "Melt at +12: A comes back an octave up (" + whole (up[0]) + " dB over the note itself), then another (" + whole (up[1]) + ")");
    check (down[0] > 40.0 && down[1] > 40.0 && down[2] > -50.0, "at -12 an octave down (" + whole (down[0]) + " dB), then another (" + whole (down[1]) + ")");

    // Decay
    String texts;
    auto worst = 0.0;
    for (const float knob : { 0.1f, 0.3f, 0.5f, 0.7f, 0.9f })
    {
        const auto says = P::decaySeconds (knob), from = 0.6, to = 0.6 + 0.6 * says, look = 0.15 + 0.1 * says;
        const auto y = through (pedal, note (700.0, 1.2 + says), lakeWith ({ { P::decay, knob }, { P::lake, 0.35f }, { P::snow, 0.0f } }));
        const auto lasts = 60.0 * (to - from) / (dB (loudness (y, from, from + look)) - dB (loudness (y, to, to + look)));
        worst = juce::jmax (worst, std::abs (lasts / says - 1.0));
        texts << (texts.isEmpty() ? "" : ", ") << String (says, 1) << " s: " << String (lasts, 1);
    }
    check (worst < 0.15, "Decay lasts as long as it says, give or take " + String (juce::roundToInt (100.0 * worst)) + "% (" + texts + ")");

    // the common test has the guitar in it: how the two line up differs a little from rate to rate, how loud the lake is doesn't
    auto drift = 0.0;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        auto k = pedal.knobs (i);
        k[P::mix] = 1.0f;
        const auto usual = loudness (through (pedal, chords (4.0), k), 0.2, 4.0);
        for (const double rate : { 48000.0, 96000.0, 192000.0 })
            drift = juce::jmax (drift, std::abs (dB (loudness (through (pedal, chords (4.0, rate), k, rate), 0.2, 4.0, rate), usual)));
    }
    check (drift < 0.5, "the lake by itself is as loud at 48, 96 and 192 kHz as at 44.1 (within " + String (drift, 2) + " dB, in every sound)");
}

//==============================================================================
void freezing()
{
    // Two seconds of chords. Then the switch goes down for nine and a half, and nobody plays any more.
    constexpr double down = 2.0, up = 11.5;
    String steady, gone;
    auto worst = 0.0, least = 1.0e9;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        auto k = pedal.knobs (i);
        k[P::mix] = 1.0f;
        const auto y = through (*pedal.make(), andThenNothing (chords (down), 14.0), [&] (int s) { auto now = k; now[P::freeze] = s >= down * 44100.0 && s < up * 44100.0 ? 1.0f : 0.0f; return now; });
        auto low = 1.0e9, high = -1.0e9;
        for (int second = 0; second < 8; ++second) // from a second on, when all that was still under way has got there
        {
            const auto now = dB (loudness (y, down + 1.0 + second, down + 2.0 + second));
            low = juce::jmin (low, now);
            high = juce::jmax (high, now);
        }
        const auto played = dB (loudness (y, 1.0, 2.0)), after = 0.5 * (low + high) - dB (loudness (y, up + 3.5, up + 4.0));
        check (low > played - 14.0 && high < played + 1.0, pedal.nameOf (i) + " goes on under the switch, " + whole (played - 0.5 * (low + high)) + " dB softer than while it's played");
        worst = juce::jmax (worst, high - low);
        least = juce::jmin (least, after);
        steady << (i > 0 ? ", " : "") << String (high - low, 1);
        gone << (i > 0 ? ", " : "") << whole (after);
    }
    check (worst < 2.0, "Freeze holds every sound for eight seconds: up and down by " + steady + " dB");
    check (least > 20.0, "and lets go: four seconds later they're down by " + gone + " dB");

    // what's played meanwhile goes past the lake
    const auto solo = plucks (1.0, 0.25, 0.5f);
    const auto held = [&] (bool playsOn, float mix)
    {
        auto x = andThenNothing (chords (2.0), 4.0);
        for (int ch = 0; ch < 2 && playsOn; ++ch)
            x.addFrom (ch, 3 * 44100, solo, ch, 0, solo.getNumSamples());
        return through (*pedal.make(), x, [&] (int s) { auto now = lakeWith ({ { P::stone, 0.45f }, { P::mix, mix } }); now[P::freeze] = s >= 88200 ? 1.0f : 0.0f; return now; });
    };
    const auto without = held (false, 0.5f), with = held (true, 0.5f), lakeOnly = held (true, 1.0f);
    auto added = with;
    auto off = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        added.addFrom (ch, 0, without, ch, 0, added.getNumSamples(), -1.0f);
    for (int i = 0; i < solo.getNumSamples(); ++i)
        off = juce::jmax (off, std::abs (with.getSample (0, i + 3 * 44100) - lakeOnly.getSample (0, i + 3 * 44100) - solo.getSample (0, i)));
    const auto during = dB (loudness (added, 3.0, 4.0), loudness (without, 3.0, 4.0)), caught = dB (loudness (added, 5.0, 6.0), loudness (without, 5.0, 6.0));
    check (during > 0.0 && off < 1.0e-5f, "what's played while it's held is heard, the guitar itself in full (" + whole (during) + " dB over the held chord)");
    check (caught < -80.0, "but it isn't caught: a second later there's nothing of it (" + whole (caught) + " dB)");
}

//==============================================================================
void stonesAndCracks()
{
    // Stone
    String text;
    std::vector<int> touches;
    for (const float loud : { 0.06f, 0.15f, 0.25f, 0.5f })
    {
        const auto all = eventsIn (plucks (1.5, 2.0, loud), lakeWith ({ { P::stone, 1.0f } }));
        touches.push_back (count (all, P::touch));
        text << (text.isEmpty() ? "" : ", ") << touches.back();
    }
    check (std::is_sorted (touches.begin(), touches.end(), std::less_equal<int>()) && touches.front() >= 1 && touches.back() == 8, "the harder the pick, the more often its stone skips: " + text + " times");
    const auto skips = eventsIn (plucks (1.5, 2.0, 0.5f), lakeWith ({ { P::stone, 1.0f } }));
    std::vector<Happened> stone;
    std::copy_if (skips.begin(), skips.end(), std::back_inserter (stone), [] (const Happened& h) { return h.kind == P::touch; });
    bool quickens = stone.size() == 8, fades = quickens, leaves = quickens && std::abs (stone[0].side) <= 0.0;
    for (size_t i = 1; i < stone.size(); ++i)
    {
        fades = fades && stone[i].size < 0.85 * stone[i - 1].size;
        leaves = leaves && std::abs (stone[i].side) >= std::abs (stone[i - 1].side) && stone[i].side * stone[1].side > 0.0;
        if (i > 1 && i < 6) // (the last gaps are a few steps of this test long)
            quickens = quickens && std::abs ((stone[i].at - stone[i - 1].at) / (stone[i - 1].at - stone[i - 2].at) - 0.76) < 0.02;
    }
    check (quickens && fades && leaves, "faster and faster, each time more lightly, and further to one side" + (stone.size() > 2 ? " (the first two gaps: " + String (stone[1].at - stone[0].at, 2) + " and " + String (stone[2].at - stone[1].at, 2) + " s)" : String()));
    check (count (eventsIn (plucks (1.5, 2.0, 0.5f), lakeWith ({})), P::touch) == 0, "with Stone at none there isn't one");

    // the pews of its own that it makes
    const auto thrown = [] (float knob) { return through (pedal, plucks (1.5, 2.0, 0.5f), lakeWith ({ { P::stone, knob }, { P::lake, 1.0f } })); };
    auto splash = thrown (1.0f);
    const auto none = thrown (0.0f);
    for (int ch = 0; ch < 2; ++ch)
        splash.addFrom (ch, 0, none, ch, 0, splash.getNumSamples(), -1.0f);
    check (dB (loudness (splash, 0.0, 0.5), loudness (none, 0.0, 0.5)) > -20.0, "and it can be heard (" + whole (dB (loudness (splash, 0.0, 0.5), loudness (none, 0.0, 0.5))) + " dB beside the note's own reverb)");

    // Crack
    text = {};
    std::vector<int> cracks;
    for (const float knob : { 0.0f, 0.25f, 0.5f, 1.0f })
    {
        cracks.push_back (count (eventsIn (plucks (30.0, 0.5, 0.3f), lakeWith ({ { P::crack, knob } })), P::split));
        text << (text.isEmpty() ? "" : ", ") << cracks.back();
    }
    check (cracks[0] == 0 && cracks[1] > 0 && cracks[2] > 1.5 * cracks[1] && cracks[3] > 1.5 * cracks[2], "Crack at 0, 2.5, 5 and 10: the ice gives way " + text + " times in thirty seconds of playing");
    const auto soft = count (eventsIn (plucks (30.0, 0.5, 0.05f), lakeWith ({ { P::crack, 0.5f } })), P::split), hard = count (eventsIn (plucks (30.0, 0.5, 0.5f), lakeWith ({ { P::crack, 0.5f } })), P::split);
    check (hard > 1.7 * juce::jmax (1, soft), "soft picking cracks it " + String (soft) + " times, hard picking " + String (hard));

    // by themselves: all that Crack adds to the sound
    const auto cracksAlone = [] (double rate)
    {
        const auto x = plucks (20.0, 0.5, 0.3f, rate);
        auto y = through (pedal, x, lakeWith ({ { P::crack, 1.0f } }), rate);
        const auto without = through (pedal, x, lakeWith ({}), rate);
        for (int ch = 0; ch < 2; ++ch)
            y.addFrom (ch, 0, without, ch, 0, y.getNumSamples(), -1.0f);
        return dB (loudness (y, 0.0, 20.0, rate), loudness (without, 0.0, 20.0, rate));
    };
    const auto usual = cracksAlone (44100.0), fast = cracksAlone (192000.0);
    check (usual > -20.0 && std::abs (fast - usual) < 2.0, "cracks are " + whole (usual) + " dB beside the note's own reverb, and as loud at 192 kHz (" + String (fast - usual, 1) + " dB more; they don't fall the same there)");

    const auto crackling = lakeWith ({ { P::crack, 1.0f } });
    const auto quiet = eventsIn (silence (20.0), crackling);
    const auto stopped = eventsIn (andThenNothing (plucks (6.0, 0.25, 0.5f), 20.0), crackling);
    check (quiet.empty() && count (stopped, P::split) > 5 && count (stopped, P::split, 7.3) == 0, "nobody plays: nothing cracks, in twenty seconds. After playing, the last one has run off within a second");
}

//==============================================================================
/** A knob that an LFO moves is followed ten times as closely as one that a hand turns, and that stays affordable. */
void following()
{
    // Snow falls all at once on a bright hiss: when has half of it settled?
    juce::Random random (4);
    auto hiss = silence (1.0);
    for (int i = 0; i < hiss.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            hiss.setSample (ch, i, ch == 0 ? 0.3f * (random.nextFloat() - 0.5f) : hiss.getSample (0, i));
    const auto settles = [&] (int knob, bool lfo)
    {
        auto p = pedal.make();
        p->setMoving (lfo ? 1ull << knob : 0);
        const auto y = through (*p, hiss, [&] (int s) { auto k = lakeWith ({ { P::chirp, 0.0f }, { P::decay, 0.0f }, { P::snow, 0.0f } }); if (s >= 22050) k[(size_t) knob] = knob == P::snow ? 1.0f : 0.0f; return k; }, 44100.0, 64);
        const auto bright = [&] (double at) { auto s = 0.0; for (int i = (int) (at * 44100.0); i < (int) ((at + 0.002) * 44100.0); ++i) s += juce::square ((double) y.getSample (0, i) - y.getSample (0, i - 1)); return std::sqrt (s); };
        auto before = 0.0, after = 0.0;
        for (int i = 0; i < 100; ++i)
        {
            before += 0.01 * bright (0.25 + 0.002 * i);
            after += 0.01 * bright (0.79 + 0.002 * i);
        }
        for (double t = 0.5; t < 0.8; t += 0.0005)
            if (bright (t) < 0.5 * (before + after))
                return 1000.0 * (t - 0.5);
        return 1000.0;
    };
    const auto byHand = settles (P::snow, false), byLfo = settles (P::snow, true), volumeByHand = settles (P::volume, false), volumeByLfo = settles (P::volume, true);
    check (byLfo < 0.3 * byHand && byHand < 40.0, "a knob under an LFO is followed closely: Snow is halfway after " + String (byLfo, 1) + " ms, and after " + String (byHand, 1) + " when a hand turns it");
    check (volumeByLfo < 0.3 * volumeByHand && volumeByHand < 40.0, "so is Volume (" + String (volumeByLfo, 1) + " and " + String (volumeByHand, 1) + " ms)");

    auto best = 1.0e9;
    for (int go = 0; go < 3; ++go)
    {
        auto p = pedal.make();
        p->setMoving (1ull << P::chirp);
        const auto x = chords (4.0, 48000.0);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        const auto y = through (*p, x, [&] (int s) { auto k = pedal.knobs (0); k[P::chirp] = (float) (0.5 + 0.5 * std::sin (2.0 * pi * 3.0 * s / 48000.0)); return k; }, 48000.0, 32);
        best = juce::jmin (best, juce::Time::getMillisecondCounterHiRes() - start);
        if (go == 0)
            check (allFiniteIn (y) && y.getMagnitude (0, y.getNumSamples()) < 2.0f, "Chirp can swing from end to end three times a second (peak " + String (y.getMagnitude (0, y.getNumSamples()), 2) + ")");
    }
    check (best / 40.0 < 6.0, "CPU with Chirp under an LFO, which moves all 936 filters at every step: " + String (best / 40.0, 1) + "% of one core");
}

//==============================================================================
/** The picture: rings while somebody plays, and under the switch frost, with the rings standing still in it. */
void thePicture()
{
    Panel panel (pedal);
    panel.set (pedal.knobs (0));
    const auto rest = [&] (int pictures) // the pedal runs on, but nobody plays
    {
        juce::MidiBuffer midi;
        for (int i = 0; i < pictures; ++i)
        {
            for (int blocks = 0; blocks < 3; ++blocks)
            {
                Sound b (2, 512);
                b.clear();
                panel.p.processBlock (b, midi);
            }
            juce::Thread::sleep (35);
            juce::Timer::callPendingTimersSynchronously();
        }
        return panel.scenePicture();
    };
    const auto playFor = [&] (int pictures) { panel.run (pictures, true); return panel.scenePicture(); };
    const juce::Rectangle<int> middle (190, 150, 250, 80), edge (0, 150, 60, 80);
    // How much fine drawing there is on the lake: rings and cracks, but not the soft light under them, nor the haze of the frost
    const auto lines = [&] (const juce::Image& i)
    {
        auto sum = 0;
        const auto at = [&] (int x, int y) { return (int) i.getPixelAt (x, y).getGreen(); };
        for (int y = middle.getY(); y < middle.getBottom(); ++y)
            for (int x = middle.getX(); x < middle.getRight(); ++x)
                sum += std::abs (2 * at (x, y) - at (x, y - 2) - at (x, y + 2));
        return (double) sum / (middle.getWidth() * middle.getHeight());
    };
    const auto frost = [&] (const juce::Image& i, const juce::Image& before) { return apart (i.getClippedImage (edge).createCopy(), before.getClippedImage (edge).createCopy()); };

    const auto empty = rest (80), played = playFor (32); // (a new panel starts with rings on it: they run out first)
    panel.param (P::freeze).setValueNotifyingHost (1.0f);
    const auto frozen = rest (36), later = rest (44);
    panel.param (P::freeze).setValueNotifyingHost (0.0f);
    const auto thawed = rest (80);
    const auto none = lines (empty), drawn = lines (played) - none, standing = lines (later) - none, left = lines (thawed) - none;
    const auto told = [] (double v) { return String (v, 1); };
    check (drawn > 4.0, "playing draws rings on the lake (" + told (drawn) + " of 255 in fine lines, over " + told (none) + " at rest)");
    check (standing > 0.6 * drawn, "with Freeze held they're still there three seconds later (" + told (standing) + ")");
    check (left < 0.05 * drawn, "let go, and three seconds later the lake is at rest again (" + told (left) + ")");
    check (frost (frozen, played) > 25.0 && frost (thawed, empty) < 3.0, "meanwhile frost has come to the edges (" + whole (frost (frozen, played)) + "), and melted again (" + told (frost (thawed, empty)) + ")");

    const auto busy = lines (playFor (14)) - none;
    panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    const auto off = playFor (15), still = playFor (4);
    check (busy > 4.0 && lines (off) - none < 0.05 * busy && apart (off, still) <= 0.0, "switched off, it lies still within half a second (" + told (lines (off) - none) + " of the " + told (busy) + " there were)");
}
} // namespace
} // namespace thinicetests

constexpr int thinIceTestParts = 7;
/** part: 0 to thinIceTestParts - 1, or -1 for all of them. */
static void thinIceTests (int part)
{
    using namespace thinicetests;
    std::cout << "Thin Ice\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page);
    if (part < 0 || part == 1) engineChecks (pedal, 1.3 /* see theLake() */, 5.0);
    if (part < 0 || part == 2) panelChecks (pedal, 0.5);
    if (part < 0 || part == 3) theLaw(), theLake();
    if (part < 0 || part == 4) freezing();
    if (part < 0 || part == 5) stonesAndCracks(), following();
    if (part < 0 || part == 6) thePicture();
}
