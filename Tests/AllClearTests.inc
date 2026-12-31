// All Clear tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --allclear, or one part of it with --allclear=2).

namespace allcleartests
{
namespace
{
using namespace originals;
using P = pe::AllClear;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js -- siren   (see Tools/Originals/reference.js)
const std::vector<originals::Setting> settings {
    { "Lone siren", { 0.479999989f, 0.0f, 0.25f, 0.100000001f, 0.200000003f, 0.0f, 0.439999998f, 0.622222245f, 0.333333343f, 0.200000003f } },
    { "Ghost in the wires", { 0.419999987f, 0.0f, 0.0f, 0.0f, 0.419999987f, 0.0f, 0.5f, 0.600000024f, 0.666666687f, 0.0f } },
    { "Whole town", { 0.660000026f, 1.0f, 0.100000001f, 0.100000001f, 0.5f, 0.140000001f, 0.5f, 0.602777779f, 0.666666687f, 0.200000003f } },
    { "Rotor synth", { 0.129999995f, 0.0f, 0.5f, 0.400000006f, 0.0f, 0.0f, 0.860000014f, 0.697222233f, 0.0f, 1.0f } },
    { "Far side of town", { 0.75f, 0.400000006f, 0.0500000007f, 0.100000001f, 1.0f, 0.200000003f, 0.400000006f, 0.63611114f, 0.666666687f, 0.200000003f } },
    { "Motor on fire", { 0.300000012f, 0.200000003f, 0.600000024f, 0.949999988f, 0.100000001f, 0.720000029f, 0.699999988f, 0.591666639f, 0.333333343f, 0.600000024f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.097458f, 0.097554f, { -0.027028f, -0.216952f, -0.092831f, -0.040661f, -0.069508f, 0.003230f, 0.056569f, -0.022035f } },
      { 0.105638f, 0.105660f, { -0.027028f, -0.216952f, -0.092831f, -0.040661f, -0.049094f, 0.041394f, 0.057640f, -0.018240f } } }, // Lone siren
    { { 0.095372f, 0.094603f, { -0.024649f, -0.197863f, -0.085545f, -0.050959f, 0.004698f, -0.011991f, 0.104006f, -0.054797f } },
      { 0.097170f, 0.097505f, { -0.024649f, -0.197863f, -0.085545f, -0.050959f, -0.062068f, -0.000921f, 0.059557f, -0.129586f } } }, // Ghost in the wires
    { { 0.088248f, 0.089343f, { -0.024935f, -0.200154f, -0.085821f, -0.031488f, -0.055598f, -0.001719f, 0.053275f, 0.022197f } },
      { 0.088619f, 0.093254f, { -0.024935f, -0.200154f, -0.085821f, -0.031488f, -0.056421f, -0.013820f, 0.076653f, 0.295774f } } }, // Whole town
    { { 0.061509f, 0.061509f, { -0.010327f, -0.082894f, -0.025914f, -0.022058f, 0.045689f, 0.045092f, 0.027634f, 0.010259f } },
      { 0.058379f, 0.058379f, { -0.010327f, -0.082894f, -0.025914f, -0.022058f, -0.023339f, -0.050450f, 0.038209f, -0.017577f } } }, // Rotor synth
    { { 0.100787f, 0.100838f, { -0.028629f, -0.229807f, -0.098500f, -0.039319f, -0.062968f, 0.000125f, 0.055191f, -0.018337f } },
      { 0.106138f, 0.101129f, { -0.028629f, -0.229807f, -0.098500f, -0.039319f, -0.062028f, 0.004436f, 0.114762f, -0.049034f } } }, // Far side of town
    { { 0.079464f, 0.072880f, { -0.014288f, -0.114687f, -0.049495f, -0.016365f, 0.028688f, -0.000565f, -0.019077f, -0.026368f } },
      { 0.070488f, 0.066749f, { -0.014288f, -0.114687f, -0.049495f, -0.016365f, -0.030538f, 0.008585f, -0.337125f, 0.077011f } } }, // Motor on fire
};
const Suspect pedal { "allclear", &settings, P::crank };

//==============================================================================
/** One siren with the lightest wheel and one row of holes, close by and blown with plain air, and nothing of the guitar itself. */
pe::KnobValues bare (std::initializer_list<std::pair<int, float>> others = {})
{
    auto k = defaultsFor (pedal.id);
    for (const int zero : { (int) P::weight, (int) P::town, (int) P::breath, (int) P::grit, (int) P::distance, (int) P::turn, (int) P::row })
        k[(size_t) zero] = 0.0f;
    k[P::mix] = 1.0f;
    k[P::volume] = 24.0f / 36.0f; // 0 dB
    for (const auto& [knob, place] : others)
        k[(size_t) knob] = place;
    return k;
}

/** A steady note with a few harmonics. dying: how fast it does that, if at all, as a share of it per second. */
Sound note (double hz, double seconds, double rate = 44100.0, double dying = 0.0)
{
    Sound b (2, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto t = i / rate;
        auto v = 0.0;
        for (int h = 1; h <= 5; ++h)
            v += std::sin (juce::MathConstants<double>::twoPi * h * hz * t + 0.7 * h * h) / h;
        for (int ch = 0; ch < 2; ++ch)
            b.setSample (ch, i, (float) (0.16 * v * std::exp (-dying * t) * juce::jmin (1.0, 300.0 * t)));
    }
    return b;
}

/** Plays it, and looks at the pedal after every 32 samples. */
Sound watch (const Sound& x, const KnobsAt& knobs, double rate, const std::function<void (const pe::Pedal&, double seconds)>& look)
{
    auto p = pedal.make();
    return through (*p, x, knobs, rate, 32, [&] (int end) { look (*p, end / rate); });
}
Sound watch (const Sound& x, const pe::KnobValues& k, const std::function<void (const pe::Pedal&, double seconds)>& look) { return watch (x, [&] (int) { return k; }, 44100.0, look); }

double cents (double a, double b) { return 1200.0 * std::log2 (juce::jmax (1.0e-6, a) / juce::jmax (1.0e-6, b)); }
String whole (double v) { return String (juce::roundToInt (v)); }

/** The strongest tone within a quarter tone of hz, in one second of sound: how many cents off it is, and how loud (dB). */
struct Tone { double off, dB; };
Tone toneNear (const Sound& b, double hz, double from = 1.0)
{
    const auto loud = [&] (double off)
    {
        auto re = 0.0, im = 0.0;
        for (int i = 0; i < 44100; ++i)
        {
            const auto turn = juce::MathConstants<double>::twoPi * i / 44100.0, at = turn * hz * std::pow (2.0, off / 1200.0);
            const auto v = b.getSample (0, (int) (from * 44100.0) + i) * (1.0 - std::cos (turn));
            re += v * std::cos (at) / 22050.0;
            im += v * std::sin (at) / 22050.0;
        }
        return std::hypot (re, im);
    };
    auto best = 0.0, most = loud (0.0);
    const auto tried = [&] (double off) { if (const auto v = loud (off); v > most) { most = v; best = off; } };
    for (double off = -48.0; off <= 48.0; off += 3.0)
        tried (off);
    for (double step = 1.5; step > 0.05; step *= 0.5)
    {
        const auto middle = best;
        tried (middle - step);
        tried (middle + step);
    }
    return { best, dB (most) };
}

//==============================================================================
/** What the ear hears, and how the motors follow it. */
void chasing()
{
    // every note on the neck
    auto worst = 0.0, slowest = 0.0;
    for (const double rate : { 44100.0, 96000.0 })
        for (int fret = 0; fret <= 36; ++fret)
        {
            const auto hz = 82.407 * std::pow (2.0, fret / 12.0);
            auto tunedAt = 0.0;
            watch (note (hz, 0.8, rate), [] (int) { return bare(); }, rate, [&] (const pe::Pedal& p, double t)
            {
                if (t > 0.2)
                    worst = juce::jmax (worst, std::abs (cents (p.light (P::chased), hz)));
                if (std::abs (cents (p.light (P::sung), hz)) > 50.0)
                    tunedAt = t;
            });
            slowest = juce::jmax (slowest, tunedAt);
        }
    check (worst < 5.0, "every note from 82 to 660 Hz is heard right (at most " + String (worst, 1) + " cents off)");
    check (slowest < 0.080, "with the lightest wheel the siren is in tune " + whole (1000.0 * slowest) + " ms after any of them is struck, at the latest");

    String times;
    bool isSlower = true;
    auto before = 0.0;
    for (const float w : { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
    {
        auto tunedAt = 0.0;
        watch (note (220.0, 16.0), bare ({ { P::weight, w } }), [&] (const pe::Pedal& p, double t) { if (std::abs (cents (p.light (P::sung), 220.0)) > 50.0) tunedAt = t; });
        isSlower = isSlower && tunedAt > 1.5 * before;
        before = tunedAt;
        times << (times.isEmpty() ? "" : ", ") << whole (1000.0 * tunedAt);
    }
    check (isSlower && before > 10.0 && before < 15.0, "a heavier wheel takes longer: with Weight at 0, 2, 4, 6, 8 and 10 it's there after " + times + " ms");

    auto drift = 0.0;
    for (const double hz : { 82.41, 146.83, 329.63, 587.33 })
        watch (note (hz, 10.0, 44100.0, 0.18), bare(), [&] (const pe::Pedal& p, double t) { if (t > 0.3) drift = juce::jmax (drift, std::abs (cents (p.light (P::sung), hz))); });
    check (drift < 5.0, "a note that's held for ten seconds keeps its pitch (within " + String (drift, 1) + " cents)");

    // a chord is hard to make out, but it has to come out the same in every project
    const auto heardIn = [] (double rate)
    {
        std::vector<double> notes;
        watch (chords (3.0, rate), [] (int) { return bare(); }, rate, [&] (const pe::Pedal& p, double t) { if (t >= 0.05 * (double) (notes.size() + 1)) notes.push_back (p.light (P::chased)); });
        return notes;
    };
    const auto usual = heardIn (44100.0);
    auto different = 0.0;
    for (const double rate : { 48000.0, 88200.0, 96000.0, 192000.0 })
    {
        const auto notes = heardIn (rate);
        for (size_t i = 0; i < juce::jmin (usual.size(), notes.size()); ++i)
            different += std::abs (cents (notes[i], usual[i])) > 20.0 ? 1.0 / (double) usual.size() : 0.0;
    }
    check (usual.back() > 100.0 && different < 0.1, "chords: it picks out the same notes at 48, 88.2, 96 and 192 kHz as at 44.1 (" + whole (25.0 * different) + "% of the time another one)");

    // Strings that make the ear change its mind by octaves, over and over: the wheel is too heavy to go along with that
    auto jump = 0.0, slide = 0.0;
    for (const auto& strings : std::vector<std::vector<std::pair<double, double>>> { { { 165.4, 0.71 }, { 392.1, 0.94 }, { 391.4, 0.92 }, { 155.3, 0.37 } }, { { 312.4, 0.43 }, { 330.2, 0.94 }, { 392.8, 0.44 }, { 103.7, 0.34 } } })
    {
        Sound chord (2, 3 * 44100);
        for (int i = 0; i < chord.getNumSamples(); ++i)
        {
            auto v = 0.0;
            for (size_t n = 0; n < strings.size(); ++n)
                for (int h = 1; h <= 3; ++h)
                    v += std::sin (juce::MathConstants<double>::twoPi * h * strings[n].first * i / 44100.0 + (double) n) / h * strings[n].second;
            for (int ch = 0; ch < 2; ++ch)
                chord.setSample (ch, i, (float) (0.12 * v * juce::jmin (1.0, i / 441.0)));
        }
        std::vector<double> heard, sung;
        watch (chord, bare ({ { P::weight, 0.5f } }), [&] (const pe::Pedal& p, double) { heard.push_back (p.light (P::chased)); sung.push_back (p.light (P::sung)); });
        for (size_t i = 1400; i < sung.size(); ++i) // from the second second on
        {
            jump = juce::jmax (jump, std::abs (cents (heard[i], heard[i - 1])));
            slide = juce::jmax (slide, std::abs (cents (sung[i], sung[i - 28])));
        }
    }
    check (jump > 1150.0 && slide < 400.0, "a chord can make the ear jump by " + whole (jump) + " cents, but with Weight at 5 the siren never moves more than " + whole (slide) + " in 20 ms");
}

//==============================================================================
/** The siren itself. */
void singing()
{
    const auto info = pe::getPedalTypes()[(size_t) pe::findPedalType (pedal.id)].info;
    {
        static constexpr const char* names[] { "Off", "Minor 3rd", "Major 3rd", "4th", "5th", "Octave" };
        static constexpr double wanted[] { 0.0, 315.6, 386.3, 498.0, 702.0, 1200.0 };
        const auto alone = through (pedal, note (220.0, 2.0), bare());
        String text;
        bool fine = info.knobs[P::row].rotaryNames.size() == 6 && toneNear (alone, 220.0).dB > -30.0;
        for (int r = 1; r < 6; ++r)
        {
            const auto y = through (pedal, note (220.0, 2.0), bare ({ { P::row, pe::rotaryValue (r, 6) } }));
            const auto hz = 220.0 * std::pow (2.0, wanted[r] / 1200.0);
            const auto first = toneNear (y, 220.0), second = toneNear (y, hz), without = toneNear (alone, hz);
            fine = fine && info.knobs[P::row].rotaryNames[(size_t) r] == names[r] && std::abs (first.off) < 3.0 && std::abs (second.off) < 3.0
                   && std::abs (second.dB - first.dB) < 12.0 && second.dB > without.dB + 8.0;
            text << (r > 1 ? ", " : "") << names[r] << " " << whole (wanted[r] + second.off - first.off);
        }
        check (fine, "the second row sings what it's called, in cents above the first: " + text);
    }
    {
        String text;
        bool fine = true;
        for (int o = 0; o < 4; ++o)
        {
            const auto y = through (pedal, note (220.0, 2.0), bare ({ { P::octave, pe::rotaryValue (o, 4) } }));
            const auto hz = 110.0 * std::pow (2.0, o);
            const auto lowest = toneNear (y, hz), below = toneNear (y, 0.5 * hz);
            fine = fine && std::abs (lowest.off) < 3.0 && lowest.dB > -35.0 && below.dB < lowest.dB - 60.0;
            text << (o > 0 ? ", " : "") << whole (hz * std::pow (2.0, lowest.off / 1200.0));
        }
        check (fine, "for a note of 220 Hz the four Octave keys sing " + text + " Hz");
    }

    // the guitar stops after two seconds
    {
        const auto k = bare ({ { P::weight, 0.6f } });
        std::vector<double> hz;
        const auto y = watch (andThenNothing (note (330.0, 2.0), 6.0), k, [&] (const pe::Pedal& p, double) { hz.push_back (p.light (P::sung)); });
        const auto at = [&] (double t) { return hz[(size_t) (t * 44100.0 / 32.0)]; };
        bool falls = true;
        for (double t = 3.0; t < 7.8; t += 0.1)
            falls = falls && at (t + 0.1) < at (t);
        const auto level = [&] (double t) { return dB (rmsFrom (y, 0, t, t + 0.2)); };
        check (falls && at (2.0) > 300.0 && at (3.5) < 200.0 && at (7.9) < 20.0 && level (1.8) > -30.0 && level (3.5) < level (1.8) - 20.0 && level (7.8) < -100.0,
               "when the guitar stops it slides down and dies away: " + whole (at (2.0)) + " Hz at " + whole (level (1.8)) + " dB, 1.5 s later " + whole (at (3.5)) + " Hz at " + whole (level (3.5)) + ", and after 6 s nothing");
        auto loudest = 0.0f;
        for (size_t i = 0; i < settings.size(); ++i)
        {
            const auto quiet = through (pedal, silence (3.0), pedal.knobs (i));
            loudest = juce::jmax (loudest, quiet.getMagnitude (0, quiet.getNumSamples()));
        }
        check (loudest <= 0.0f, "with nobody playing there's nothing at all, in any of the six sounds");
    }

    // Crank, from the second second to the sixth
    {
        String tops;
        bool fine = true;
        for (const double hz : { 0.0, 110.0, 440.0 })
        {
            auto x = hz > 0.0 ? note (hz, 9.0) : silence (9.0);
            auto top = 0.0, back = 0.0;
            const auto y = watch (x, [] (int s) { return bare ({ { P::weight, 0.48f }, { P::crank, s >= 88200 && s < 264600 ? 1.0f : 0.0f } }); }, 44100.0, [&] (const pe::Pedal& p, double t)
            {
                if (t < 6.0)
                    top = p.light (P::sung);
                back = p.light (P::sung);
            });
            fine = fine && std::abs (top - 1150.0) < 12.0 && toneNear (y, 1150.0, 4.9).dB > -30.0 && (hz > 0.0 ? std::abs (cents (back, hz)) < 5.0 : back < 10.0);
            tops << (tops.isEmpty() ? "" : ", ") << whole (top);
        }
        check (fine, "Crank takes it up to " + tops + " Hz while nobody plays, and over a 110 and a 440 Hz note, and it comes back down to each");
    }

    // Town
    {
        std::array<double, P::numSirens> early {}, settled {}, start {};
        watch (note (330.0, 14.0), bare ({ { P::town, 1.0f }, { P::weight, 0.5f } }), [&] (const pe::Pedal& p, double t)
        {
            for (int i = 0; i < P::numSirens; ++i)
                (t < 0.8 ? early : settled)[(size_t) i] = p.light (P::sung + i);
        });
        const auto spread = [] (std::array<double, P::numSirens> hz) // the two that are closest together
        {
            std::sort (hz.begin(), hz.end());
            auto least = 1.0e9;
            for (size_t i = 1; i < hz.size(); ++i)
                least = juce::jmin (least, cents (hz[i], hz[i - 1]));
            return least;
        };
        const auto [low, high] = std::minmax_element (settled.begin(), settled.end());
        String text;
        for (const auto hz : early)
            text << (text.isEmpty() ? "" : ", ") << whole (hz);
        check (spread (early) > 15.0 && spread (settled) > 1.0 && cents (*high, 330.0) < 20.0 && cents (*low, 330.0) > -25.0,
               "a whole town on its way to 330 Hz: " + text + "; and once they're there they're still " + whole (cents (*high, *low)) + " cents apart");

        // each is switched on as much later as it should be: what the motors remember of the notes goes by time, not by samples
        auto off = 0.0;
        for (const double rate : { 44100.0, 192000.0 })
        {
            start = {};
            watch (note (330.0, 1.0, rate), [] (int) { return bare ({ { P::town, 1.0f }, { P::weight, 1.0f } }); }, rate, [&] (const pe::Pedal& p, double t)
            {
                for (int i = 0; i < P::numSirens; ++i)
                    if (start[(size_t) i] <= 0.0 && p.light (P::sung + i) > 0.0f)
                        start[(size_t) i] = t;
            });
            static constexpr std::array<double, P::numSirens> late { 0.0, 0.22, 0.41, 0.13, 0.63, 0.35 };
            for (size_t i = 0; i < late.size(); ++i)
                off = juce::jmax (off, std::abs (start[i] - start[0] - late[i]));
        }
        check (off < 0.004, "with Weight at 10 they start up to 630 ms after the first, at any sample rate (within " + String (1000.0 * off, 1) + " ms)");
    }

    // Breath at 10: a note that repeats every 140 samples goes through the holes. Once the wheel is in step with it, what comes out repeats too.
    {
        const auto y = through (pedal, note (315.0, 5.0), bare ({ { P::breath, 1.0f }, { P::weight, 0.6f } }));
        const auto strange = [&] (double from)
        {
            auto apart = 0.0, all = 0.0;
            for (int i = (int) (from * 44100.0); i < (int) ((from + 0.2) * 44100.0); ++i)
            {
                apart += juce::square ((double) y.getSample (0, i) - y.getSample (0, i - 140));
                all += juce::square ((double) y.getSample (0, i));
            }
            return 10.0 * std::log10 (apart / juce::jmax (1.0e-12, all));
        };
        const auto hunting = strange (0.2), there = strange (4.5);
        check (hunting > -6.0 && there < -30.0, "the guitar blown through the holes is metal while the wheel hunts (what doesn't belong to the note: " + whole (hunting) + " dB), and in tune once it's there (" + whole (there) + ")");
    }

    // Turn: a siren that goes round is louder on one side, then on the other
    {
        int turns[2] {}, n = 0;
        for (const double rate : { 44100.0, 96000.0 })
        {
            const auto y = through (pedal, note (330.0, 5.0, rate), bare ({ { P::turn, 0.5f } }), rate);
            bool wasLeft = false;
            for (double t = 1.0; t < 5.0; t += 0.01)
                if (const bool isLeft = rmsFrom (y, 0, t, t + 0.01, rate) > rmsFrom (y, 1, t, t + 0.01, rate); std::exchange (wasLeft, isLeft) && ! isLeft)
                    ++turns[n];
            ++n;
        }
        check (turns[0] == 9 && turns[1] == 9, "Turn at 2.25 Hz goes round " + String (turns[0]) + " times in four seconds, at 96 kHz " + String (turns[1]));
    }

    // nothing clicks when another second row is switched in under a note
    {
        const auto x = note (220.0, 3.0);
        const auto sharpest = [&] (const KnobsAt& knobs)
        {
            const auto y = through (*pedal.make(), x, knobs, 44100.0, 64);
            auto most = 0.0f; // how suddenly the wave bends
            for (int i = 22050; i < y.getNumSamples(); ++i)
                most = juce::jmax (most, std::abs (y.getSample (0, i) - 2.0f * y.getSample (0, i - 1) + y.getSample (0, i - 2)));
            return most;
        };
        auto usual = 0.0f;
        for (int r = 0; r < 6; ++r)
            usual = juce::jmax (usual, sharpest ([&] (int) { return bare ({ { P::row, pe::rotaryValue (r, 6) } }); }));
        const auto changing = sharpest ([] (int s) { static constexpr int order[] { 0, 1, 0, 4, 2, 0, 5, 3, 0, 2, 0, 3 }; return bare ({ { P::row, pe::rotaryValue (order[s / 9000 % 12], 6) } }); });
        check (changing < 1.3f * usual, "no click when the second row is changed under a note (the wave bends " + String (changing / usual, 2) + " times as sharply as when it stays put)");
    }

    // a knob that an LFO moves eight times a second keeps its depth
    {
        const auto swing = [&] (bool isLfo)
        {
            auto p = pedal.make();
            p->setMoving (isLfo ? std::uint64_t (1) << P::town : 0);
            auto low = 1.0f, high = 0.0f;
            through (*p, note (220.0, 2.0), [] (int s) { return bare ({ { P::town, 0.1f + 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * 8.0 * s / 44100.0) } }); }, 44100.0, 64, [&] (int end)
            {
                if (end > 44100)
                {
                    low = juce::jmin (low, p->light (P::there + 1));
                    high = juce::jmax (high, p->light (P::there + 1));
                }
            });
            return high - low;
        };
        const auto lfo = swing (true), hand = swing (false);
        check (lfo > 0.95f && hand < 0.7f, "an LFO on Town brings a siren in and out all the way (" + whole (100.0 * lfo) + "% of it; without knowing about the LFO it would be " + whole (100.0 * hand) + ")");
    }
}

//==============================================================================
/** What the picture shows is what the pedal does. (Places are the picture's own, at its real size.) */
void picture()
{
    Panel panel (pedal);
    panel.sceneHeight = 248;
    int position = 0;
    /** The picture once it has gone on for a while, with a note (0: nobody plays). */
    const auto after = [&] (double hz, int pictures)
    {
        const auto x = hz > 0.0 ? note (hz, 0.1 * pictures, 48000.0) : silence (0.1 * pictures, 48000.0);
        position = 0;
        panel.run (pictures, false, [&]
        {
            juce::MidiBuffer midi;
            for (int block = 0; block < 3; ++block, position += 512)
            {
                Sound b (2, 512);
                for (int ch = 0; ch < 2; ++ch)
                    b.copyFrom (ch, 0, x, ch, position % (x.getNumSamples() - 512), 512);
                panel.p.processBlock (b, midi);
            }
        });
        return panel.scenePicture();
    };
    const auto at = [] (const juce::Image& i, int x, int y) { return i.getPixelAt (x - 2, y - 2); }; // (scenePicture() leaves out the frame)
    const auto isRed = [] (juce::Colour c) { return c.getRed() > 150 && c.getGreen() < 110 && c.getBlue() < 100; };
    const auto isDark = [] (juce::Colour c) { return c.getPerceivedBrightness() < 0.42f; };
    /** How high something is on average, between two places across, in the sky below the words. */
    const auto heightOf = [&] (const juce::Image& i, int from, int to, auto&& isIt)
    {
        auto sum = 0.0;
        int n = 0;
        for (int x = from; x < to; ++x)
            for (int y = 52; y < 150; ++y)
                if (isIt (at (i, x, y)))
                {
                    sum += y;
                    ++n;
                }
        return n > 0 ? sum / n : 0.0;
    };

    // the line and the dots: first with a heavy wheel that starts from a standstill
    panel.set (bare ({ { P::weight, 0.75f } }));
    const auto starting = after (440.0, 20);
    const auto dots = heightOf (starting, 590, 624, [] (juce::Colour c) { return c.getRed() < 130; }), behind = heightOf (starting, 620, 625, isRed);
    panel.set (bare ({ { P::weight, 0.2f } }));
    const auto low = heightOf (after (110.0, 24), 604, 622, isRed), high = heightOf (after (440.0, 24), 604, 622, isRed);
    check (low - high > 38.0 && low - high < 52.0 && low < 150.0, "the line ends higher up for a higher note (110 Hz: " + whole (low) + " px down, 440: " + whole (high) + ")");
    check (std::abs (dots - high) < 3.0 && behind > dots + 12.0, "while a heavy wheel gets going, the dots are up where the note is (" + whole (dots) + ") and the line is still on its way (" + whole (behind) + ")");

    // the horns
    const auto glow = [&] (const juce::Image& i) { int n = 0; for (int x = 282; x < 294; ++x) for (int y = 70; y < 98; ++y) n += at (i, x, y).getRed() > 215 && at (i, x, y).getBlue() < 150 ? 1 : 0; return n; };
    panel.set (bare ({ { P::weight, 0.2f } }));
    const auto sounding = after (330.0, 30), silent = after (0.0, 55);
    check (glow (sounding) > 100 && glow (silent) == 0, "the horn glows while it sounds (" + String (glow (sounding)) + " px) and is dark when it's quiet (" + String (glow (silent)) + ")");

    // the sirens
    const auto masts = [&] (const juce::Image& i) { int n = 0; for (const int x : { 318, 112, 548, 452, 214, 604 }) n += isDark (at (i, x, 140)) && ! isDark (at (i, x - 8, 140)) ? 1 : 0; return n; };
    const auto one = masts (silent);
    panel.set (bare ({ { P::weight, 0.6f }, { P::town, 1.0f }, { P::octave, 1.0f }, { P::turn, 0.3f }, { P::crank, 1.0f } }));
    const auto town = after (660.0, 60);
    check (one == 1 && masts (town) == 6, "one mast with Town at zero, and " + String (masts (town)) + " with Town at 10");

    // The pedal's name, with everything going on at once. The line and the dots would only get there after four seconds, but beside the words
    // in the other corner they're as high already as they will be then.
    const auto changed = [&] (juce::Rectangle<int> area)
    {
        int n = 0;
        for (int x = area.getX(); x < area.getRight(); ++x)
            for (int y = area.getY(); y < area.getBottom(); ++y)
                n += std::abs (at (town, x, y).getPerceivedBrightness() - at (silent, x, y).getPerceivedBrightness()) > 0.12f ? 1 : 0;
        return n;
    };
    const auto onName = changed ({ 12, 14, 162, 32 }), besideWords = changed ({ 455, 4, 45, 48 });
    check (onName < 50 && besideWords == 0, "nothing gets in the way of the pedal's name, however high they sing (" + String (onName) + " px of it change, and " + String (besideWords) + " where the line comes in)");

    // switched off, it calms down
    panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    const auto off = after (330.0, 15);
    int reds = 0;
    for (int x = 4; x < 632; ++x)
        for (int y = 52; y < 200; ++y)
            reds += isRed (at (off, x, y)) ? 1 : 0;
    check (masts (off) == 6 && reds == 0, "half a second after it's switched off the sirens stand there quietly: no line, no rings, no glow (" + String (reds) + " red px)");
}
} // namespace
} // namespace allcleartests

constexpr int allClearTestParts = 6;
/** part: 0 to allClearTestParts - 1, or -1 for all of them. */
static void allClearTests (int part)
{
    using namespace allcleartests;
    std::cout << "All Clear\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page);
    if (part < 0 || part == 1) engineChecks (pedal, 0.5, 5.0);
    if (part < 0 || part == 2) panelChecks (pedal, 0.5);
    if (part < 0 || part == 3) chasing();
    if (part < 0 || part == 4) singing();
    if (part < 0 || part == 5) picture();
}
