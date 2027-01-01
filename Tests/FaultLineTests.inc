// Fault Line tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --faultline, or one part of it with --faultline=2).

namespace faultlinetests
{
namespace
{
using namespace originals;
using P = pe::FaultLine;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js -- fault   (see Tools/Originals2/reference.js)
const std::vector<originals::Setting> settings {
    { "Main shock", { 0.45714286f, 0.319999993f, 0.200000003f, 0.119999997f, 0.170000002f, 0.0f, 0.0f, 1.0f, 0.544444442f } },
    { "Bedrock", { 0.742857158f, 0.0f, 0.119999997f, 0.5f, 0.100000001f, 0.0f, 0.0f, 1.0f, 0.497222215f } },
    { "Old lake bed", { 0.45714286f, 1.0f, 0.280000001f, 0.0500000007f, 0.219999999f, 0.0f, 0.419999987f, 1.0f, 0.563888907f } },
    { "Creep", { 0.514285743f, 0.419999987f, 0.119999997f, 0.860000014f, 0.0799999982f, 0.0f, 0.0f, 1.0f, 0.594444454f } },
    { "Three kilometres off", { 0.514285743f, 0.449999988f, 0.219999999f, 0.140000001f, 0.870000005f, 0.0f, 0.0f, 1.0f, 0.51111114f } },
    { "Aftershocks", { 0.54285717f, 0.300000012f, 0.159999996f, 0.200000003f, 0.200000003f, 0.899999976f, 0.0f, 1.0f, 0.666666687f } },
    { "Nothing left standing", { 0.914285719f, 0.800000012f, 0.200000003f, 0.300000012f, 0.449999988f, 1.0f, 1.0f, 1.0f, 0.477777779f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.094439f, 0.090998f, { 0.104455f, -0.146437f, -0.109144f, -0.056992f, 0.023450f, 0.006550f, -0.134428f, 0.088547f } },
      { 0.102795f, 0.095392f, { 0.104455f, -0.146437f, -0.109144f, -0.056992f, -0.002314f, 0.000087f, -0.119406f, 0.131865f } } }, // Main shock
    { { 0.084277f, 0.083627f, { 0.084808f, -0.100065f, -0.088201f, -0.102868f, 0.113847f, -0.071433f, -0.062216f, -0.049251f } },
      { 0.092089f, 0.090791f, { 0.084808f, -0.100065f, -0.088201f, -0.102868f, 0.019801f, 0.036205f, -0.115245f, -0.105526f } } }, // Bedrock
    { { 0.098793f, 0.102711f, { 0.058994f, -0.107035f, 0.050204f, 0.087165f, -0.149499f, -0.117084f, -0.093697f, -0.124008f } },
      { 0.105919f, 0.110120f, { 0.058994f, -0.107035f, 0.050204f, 0.087165f, -0.020597f, -0.000051f, -0.215825f, -0.054781f } } }, // Old lake bed
    { { 0.127783f, 0.131413f, { -0.170648f, 0.140118f, -0.179206f, -0.118935f, -0.087367f, 0.145740f, 0.143392f, -0.160982f } },
      { 0.138300f, 0.142373f, { -0.170648f, 0.140118f, -0.179206f, -0.118935f, -0.000000f, -0.000000f, 0.206523f, -0.260890f } } }, // Creep
    { { 0.082846f, 0.079286f, { -0.021510f, 0.069877f, -0.036973f, 0.104293f, 0.174663f, -0.059208f, 0.016868f, -0.105689f } },
      { 0.079228f, 0.076430f, { -0.021510f, 0.069877f, -0.036973f, 0.104293f, 0.076341f, -0.017306f, 0.044392f, -0.077213f } } }, // Three kilometres off
    { { 0.158718f, 0.170154f, { -0.001848f, 0.266919f, -0.196849f, 0.178127f, -0.049930f, -0.138675f, -0.143531f, 0.061555f } },
      { 0.171092f, 0.190940f, { -0.001848f, 0.266919f, -0.196849f, 0.178127f, -0.100352f, -0.000000f, -0.200598f, -0.077737f } } }, // Aftershocks
    { { 0.097280f, 0.096090f, { -0.170787f, -0.194430f, -0.062930f, 0.018512f, -0.037944f, -0.045103f, -0.010158f, 0.223359f } },
      { 0.103354f, 0.099502f, { -0.170787f, -0.194430f, -0.062930f, 0.018512f, 0.029065f, -0.018694f, 0.093946f, 0.240842f } } }, // Nothing left standing
};
const Suspect pedal { "faultline", &settings, P::strain };

//==============================================================================
/** One sound of the page's to start from, with some of its knobs elsewhere. */
pe::KnobValues with (pe::KnobValues k, std::initializer_list<std::pair<int, double>> others)
{
    for (const auto& [knob, place] : others)
        k[(size_t) knob] = (float) place;
    return k;
}
/** Nothing but the distortion, at 0 dB: no friction, no distance, nothing that comes after. */
pe::KnobValues bare (double richter, double ground, std::initializer_list<std::pair<int, double>> others = {})
{
    auto k = defaultsFor (pedal.id);
    for (const int zero : { (int) P::depth, (int) P::stick, (int) P::distance, (int) P::after, (int) P::liquefy })
        k[(size_t) zero] = 0.0f;
    k[P::magnitude] = P::magnitudeKnob (richter);
    k[P::ground] = (float) ground;
    k[P::mix] = 1.0f;
    k[P::volume] = 24.0f / 36.0f; // 0 dB
    return with (k, others);
}

using Wave = std::function<double (double seconds)>;
Sound sound (double seconds, const Wave& left, const Wave& right, double rate = 44100.0)
{
    Sound b (2, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        b.setSample (0, i, (float) left (i / rate));
        b.setSample (1, i, (float) right (i / rate));
    }
    return b;
}
Sound sound (double seconds, const Wave& both, double rate = 44100.0) { return sound (seconds, both, both, rate); }
Wave tone (double hz, double size) { return [=] (double t) { return size * std::sin (juce::MathConstants<double>::twoPi * hz * t); }; }
const Wave nothing = [] (double) { return 0.0; };

/** How much of one frequency there is, as the size of its wave. */
double partOf (const Sound& b, int ch, double hz, double from, double to, double rate = 44100.0)
{
    auto re = 0.0, im = 0.0;
    const int first = (int) (from * rate), last = juce::jmin (b.getNumSamples(), (int) (to * rate));
    for (int i = first; i < last; ++i)
    {
        const auto angle = juce::MathConstants<double>::twoPi * hz * i / rate;
        re += b.getSample (ch, i) * std::cos (angle);
        im += b.getSample (ch, i) * std::sin (angle);
    }
    return 2.0 * std::hypot (re, im) / juce::jmax (1, last - first);
}
String whole (double v) { return String (juce::roundToInt (v)); }

//==============================================================================
/** The distortion: how clean it is, how much there is of it, and the friction in front of it. */
void breaking()
{
    // a high note, as hard as it goes: whatever isn't one of its harmonics has folded back from above
    {
        String text;
        auto worst = -200.0;
        for (const double ground : { 0.0, 1.0 })
        {
            const auto y = through (pedal, sound (2.0, tone (1661.0, 0.25)), bare (7.5, ground));
            const auto all = 2.0 * juce::square (rmsFrom (y, 0, 1.0, 2.0)); // (the squares of the sizes of all its waves, added up)
            auto harmonics = 0.0;
            for (int h = 1; h * 1661 < 22050; ++h)
                harmonics += juce::square (partOf (y, 0, 1661.0 * h, 1.0, 2.0));
            const auto fizz = 0.5 * dB (juce::jmax (0.0, all - harmonics), harmonics);
            worst = juce::jmax (worst, fizz);
            text << (text.isEmpty() ? "on rock " : " dB, on a lake bed ") << String (fizz, 1);
        }
        check (worst < -45.0, "a 1661 Hz note at Magnitude 7.5: everything that isn't a harmonic of it is at least 45 dB down (" + text + " dB)");
    }

    // Richter's scale
    {
        std::array<double, 4> levels {};
        for (size_t i = 0; i < levels.size(); ++i)
            levels[i] = dB (rmsFrom (through (pedal, sound (1.0, tone (440.0, 1.0e-6)), bare (4.0 + (double) i + (i == 0 ? 0.5 : 0.0), 0.0)), 0, 0.5, 1.0));
        String text;
        auto off = 0.0;
        for (size_t i = 2; i < levels.size(); ++i)
        {
            const auto more = levels[i] - levels[i - 1];
            off = juce::jmax (off, std::abs (more - 20.0));
            text << (i > 2 ? " and " : "") << String (more, 2);
        }
        check (off < 0.1, "one more on Magnitude is ten times the shaking: " + text + " dB more of a very quiet note, from 5 to 6 and from 6 to 7");
    }

    // nobody plays
    {
        auto loudest = 0.0f;
        for (int ground = 0; ground <= 10; ++ground)
            for (const double richter : { 4.0, 5.6, 7.5 })
            {
                const auto y = through (pedal, silence (0.3), bare (richter, 0.1 * ground, { { P::stick, 0.12 }, { P::distance, 0.3 }, { P::after, 1.0 }, { P::liquefy, 1.0 } }));
                loudest = juce::jmax (loudest, y.getMagnitude (0, y.getNumSamples()));
            }
        check (loudest <= 0.0f, "silence in, silence out, from the very first sample, on eleven kinds of ground (" + String (loudest, 9) + ")");
    }

    // a note that dies away, with the fault free and with it stuck
    {
        const auto dying = sound (4.0, [] (double t) { return 0.4 * std::exp (-2.2 * t) * std::sin (juce::MathConstants<double>::twoPi * 196.0 * t); });
        const auto steepest = [&] (double stick) // the most that it drops within 30 ms, in dB; and where
        {
            const auto y = through (pedal, dying, bare (5.8, 0.3, { { P::stick, stick } }));
            std::pair<double, double> most { 0.0, 0.0 };
            for (double t = 0.1; t < 3.8; t += 0.01)
                if (const auto drop = dB (rmsFrom (y, 0, t, t + 0.02)) - juce::jmax (-100.0, dB (rmsFrom (y, 0, t + 0.05, t + 0.07))); drop > most.first)
                    most = { drop, t };
            return most;
        };
        const auto stuck = steepest (0.5), loose = steepest (0.0);
        check (stuck.first > 40.0 && loose.first < 3.0, "with Stick at 5 a dying note stops dead (" + whole (stuck.first) + " dB down in 50 ms, after " + String (stuck.second, 1) + " s), and with Stick at 0 it doesn't (never faster than " + String (loose.first, 1) + ")");
    }

    // hum between the notes
    {
        const auto hum = tone (50.0, 0.001);
        const auto played = sound (3.0, [&] (double t) { return hum (t) + (t < 0.7 ? 0.3 * std::exp (-3.0 * t) * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t) * juce::jlimit (0.0, 1.0, (0.7 - t) * 50.0) : 0.0); });
        const auto between = [&] (double stick) { return dB (rmsFrom (through (pedal, played, bare (5.6, 0.32, { { P::stick, stick } })), 0, 1.5, 3.0)); };
        const auto shut = between (0.12), open = between (0.0);
        check (shut < -110.0 && open > -60.0, "hum at -60 dB is shut out between the notes with Stick at 1.2 (" + whole (shut) + " dB; at 0 it's " + whole (open) + ")");
    }

    // what's left when the guitar stops
    {
        juce::StringArray wrong;
        for (size_t i = 0; i < settings.size(); ++i)
            if (const auto y = through (pedal, andThenNothing (chords(), 10.0), pedal.knobs (i)); juce::jmax (y.getMagnitude (0, 88200, 22050), y.getMagnitude (1, 88200, 22050)) < 1.0e-4f || y.getMagnitude (11 * 44100, 44100) > 0.0f)
                wrong.add (pedal.nameOf (i) + " " + String (dB (y.getMagnitude (11 * 44100, 44100)), 0) + " dB");
        check (wrong.isEmpty(), "ten seconds after the guitar stops there's nothing at all, in any of the seven sounds" + (wrong.isEmpty() ? String() : " - not " + wrong.joinIntoString (", ")));

        juce::Random random (29);
        auto loudest = 0.0f;
        for (int go = 0; go < 60; ++go) // and wherever the knobs are
        {
            auto k = pedal.knobs (0);
            for (int knob = P::magnitude; knob <= P::liquefy; ++knob)
                k[(size_t) knob] = random.nextFloat();
            loudest = juce::jmax (loudest, through (pedal, andThenNothing (chords (0.9), 9.0), k).getMagnitude (8 * 44100, 44100));
        }
        check (loudest <= 0.0f, "nor with the knobs anywhere else (60 takes; " + String (dB (loudest), 0) + " dB)");
    }
}

//==============================================================================
/** What comes later. */
void arriving()
{
    // one short knock
    const auto knock = [] (double t) { return t >= 0.1 && t < 0.104 ? 0.5 * std::sin (juce::MathConstants<double>::twoPi * 1500.0 * (t - 0.1)) : 0.0; };
    for (const double rate : { 44100.0, 96000.0 })
        for (const double km : { 1.0, 3.0 })
        {
            const auto k = bare (5.8, 0.3, { { P::distance, std::sqrt (km / 4.0) } });
            // (the first second is for the strong wave to get out to its distance)
            const auto y = through (pedal, sound (3.0, [&] (double t) { return knock (t - 1.0); }, rate), k, rate);
            const auto loudestIn = [&] (int ch, double from, double to) { return rmsFrom (y, ch, from, to, rate); };
            std::array<double, 2> strong {}, first {};
            for (int ch = 0; ch < 2; ++ch)
            {
                // the first 2 ms with anything in them, and after a while the loudest 6 ms
                for (double t = 1.05; t < 2.5 && first[(size_t) ch] <= 0.0; t += 0.001)
                    if (loudestIn (ch, t, t + 0.002) > 0.002)
                        first[(size_t) ch] = 1000.0 * (t - 1.1);
                auto most = 0.0;
                for (double t = 1.13; t < 2.0; t += 0.001)
                    if (const auto now = loudestIn (ch, t, t + 0.006); now > most)
                    {
                        most = now;
                        strong[(size_t) ch] = 1000.0 * (t - 1.1);
                    }
            }
            const auto wanted = 1000.0 * km / 8.0;
            check (std::abs (first[0]) < 4.0 && std::abs (first[1]) < 4.0 && std::abs (strong[0] - 0.84 * wanted) < 5.0 && std::abs (strong[1] - 1.16 * wanted) < 5.0,
                   String (km, 0) + " km away at " + String (rate / 1000.0, 1) + " kHz: the fast wave comes at once (" + whole (first[0]) + " and " + whole (first[1]) + " ms), the strong one after " + whole (strong[0]) + " ms on the left and " + whole (strong[1]) + " on the right (an eighth of a second for every kilometre is " + whole (wanted) + ")");
        }

    // With Distance hardly open the strong wave is less than two samples late. The past is a ring that comes round after twelve seconds, and
    // what's still in it from then mustn't be heard.
    {
        const auto y = through (pedal, sound (14.0, [] (double t) { return t < 1.0 ? 0.4 * std::sin (juce::MathConstants<double>::twoPi * 330.0 * t) : 0.0; }), bare (5.8, 0.3, { { P::distance, 0.005 } }));
        check (rmsFrom (y, 0, 0.3, 1.0) > 0.05 && y.getMagnitude (9 * 44100, 5 * 44100) <= 0.0f, "with Distance hardly open nothing comes back twelve seconds later (" + whole (dB (y.getMagnitude (9 * 44100, 5 * 44100))) + " dB)");
    }

    // Omori's law
    {
        std::vector<double> when;
        P p;
        P::Happened::Reader reader;
        const auto k = bare (5.8, 0.3, { { P::after, 1.0 } });
        const auto x = sound (9.0, [&] (double t) { return t >= 0.5 && t < 1.5 ? 0.35 * std::exp (-4.0 * (t - 0.5)) * std::sin (juce::MathConstants<double>::twoPi * 220.0 * t) : 0.0; });
        int strums = 0;
        const auto y = through (p, x, [&] (int) { return k; }, 44100.0, 32, [&] (int done)
        {
            reader.read ([&] (int i) { return p.light (i); }, P::newsAt, true, [&] (float kind, float, float) { if (kind < 0.5f) ++strums; else when.push_back (done / 44100.0 - 0.5); });
        });
        // the first three gaps and the last three, on average
        const auto gaps = [&] (size_t from, size_t to) { return (when[to] - when[from]) / (double) (to - from); };
        const bool enough = when.size() >= 8;
        const auto early = enough ? gaps (0, 3) : 1.0, late = enough ? gaps (when.size() - 4, when.size() - 1) : 0.0;
        String text;
        for (const auto t : when)
            text << (text.isEmpty() ? "" : ", ") << String (t, 2);
        check (strums == 1 && enough && late > 3.0 * early && when.back() < 5.0 && y.getMagnitude (8 * 44100, 44100) <= 0.0f, "one strum has " + String ((int) when.size()) + " aftershocks, less and less often (after " + text + " s), and then it's over");
        auto quietest = 1.0e9;
        for (const auto t : when)
            if (t > 1.3) // (by then the note itself is gone)
                quietest = juce::jmin (quietest, loudness (y, 0.5 + t, 0.5 + t + 0.07));
        check (dB (quietest) > -60.0, "and each of them can be heard (the softest at " + whole (dB (quietest)) + " dB)");
    }

    // Liquefy: how far a held note is from where it was played, in semitones, over a tenth of a second
    {
        const auto x = sound (9.0, [] (double t) { return t < 4.5 || (t > 7.5 && t < 8.0) ? 0.3 * std::sin (juce::MathConstants<double>::twoPi * 330.0 * t) : 0.0; });
        const auto sinking = [&] (double liquefy)
        {
            const auto y = through (pedal, x, bare (5.6, 1.0, { { P::liquefy, liquefy } }));
            const auto pitchAt = [&] (double from) // the move that makes it land on itself best
            {
                auto best = 0.0, most = -1.0e9;
                for (double lag = 44100.0 / 400.0; lag < 44100.0 / 200.0; lag += 0.25)
                {
                    auto same = 0.0;
                    for (int i = 0; i < 4410; i += 2)
                    {
                        const auto at = from * 44100.0 + i + lag;
                        const auto j = (int) at;
                        same += y.getSample (0, (int) (from * 44100.0) + i) * juce::jmap ((float) (at - j), y.getSample (0, j), y.getSample (0, j + 1));
                    }
                    if (same > most)
                    {
                        most = same;
                        best = lag;
                    }
                }
                return 12.0 * std::log2 (44100.0 / best / 330.0);
            };
            auto sum = 0.0, lowest = 0.0;
            for (int i = 0; i < 20; ++i)
            {
                const auto now = pitchAt (2.3 + 0.1 * i);
                sum += now / 20.0;
                lowest = juce::jmin (lowest, now);
            }
            return std::array<double, 4> { pitchAt (0.05), sum, lowest, pitchAt (7.55) };
        };
        const auto wet = sinking (1.0), dry = sinking (0.0);
        check (std::abs (wet[0]) < 0.3 && wet[1] < -1.5 && wet[1] > -4.0 && wet[2] < -3.0 && std::abs (wet[3]) < 0.3 && std::abs (dry[1]) < 0.05,
               "on liquid ground a note that's held sinks and sways (by " + String (-wet[1], 1) + " semitones on average in the third and fourth second, at most " + String (-wet[2], 1) + "), and after a rest it's back (" + String (wet[3], 2) + "). With Liquefy at 0 it stays (" + String (dry[1], 2) + ")");
    }

    // Strain: single notes, picked twice a second, and it's held from the second second to the fourth
    {
        static constexpr std::array<double, 8> tune { 220.0, 277.18, 329.63, 246.94, 185.0, 220.0, 164.81, 207.65 };
        const auto x = sound (6.0, [] (double t)
        {
            const auto n = (int) std::floor (2.0 * t);
            const auto since = t - 0.5 * n;
            auto v = 0.0;
            for (int h = 1; h <= 6; ++h)
                v += std::sin (juce::MathConstants<double>::twoPi * h * tune[(size_t) (n % 8)] * since) / h * std::exp (-(5.0 + 1.5 * h) * since);
            return 0.28 * v * juce::jmin (1.0, 600.0 * since);
        });
        // a note that's only played while it's held, and can only be heard afterwards
        const auto secret = through (*pedal.make(), sound (3.0, [] (double t) { return t >= 0.5 && t < 1.3 ? 0.2 * std::sin (juce::MathConstants<double>::twoPi * 660.0 * t) : 0.0; }),
                                     [&] (int s) { return bare (5.6, 0.0, { { P::stick, 0.12 }, { P::strain, s >= 11025 && s < 66150 ? 1.0 : 0.0 } }); }, 44100.0, 64);
        const auto soon = partOf (secret, 0, 660.0, 1.5, 1.9);
        check (soon > 0.1 && soon > 0.5 * rmsFrom (secret, 0, 1.5, 1.9), "what's played while it's held comes out when it's let go (a 660 Hz note at " + whole (dB (soon)) + " dB)");

        juce::StringArray wrong;
        String text;
        for (size_t i = 0; i < settings.size(); ++i)
        {
            const auto k = pedal.knobs (i);
            const auto y = through (*pedal.make(), x, [&] (int s) { return with (k, { { P::strain, s >= 2 * 44100 && s < 4 * 44100 ? 1.0 : 0.0 } }); }, 44100.0, 64);
            const auto before = loudness (y, 1.0, 2.0), during = dB (loudness (y, 2.1, 4.0), before);
            auto most = 0.0; // the loudest tenth of a second
            for (double t = 4.0; t < 5.0; t += 0.02)
                most = juce::jmax (most, loudness (y, t, t + 0.1));
            const auto after = dB (most, before);
            text << (i > 0 ? ", " : "") << String (during, 1) << " and +" << String (after, 1);
            if (during > -6.0 || after < (i == 0 ? 8.0 : 7.0))
                wrong.add (pedal.nameOf (i));
        }
        check (wrong.isEmpty(), "while Strain is held at least 6 dB less gets out, and letting go is at least 8 dB louder than the same playing was before (in the first sound; 7 in the others): " + text + (wrong.isEmpty() ? String() : " - not " + wrong.joinIntoString (", ")));
    }
}

//==============================================================================
/** Left and right, and what the host has to know. */
void bothSides()
{
    const auto x = chords (3.0);
    auto leftOnly = x;
    leftOnly.clear (1, 0, x.getNumSamples());
    {
        auto across = 0.0f;
        auto softest = 1.0e9;
        for (size_t i = 0; i < settings.size(); ++i)
        {
            const auto y = through (pedal, leftOnly, pedal.knobs (i));
            across = juce::jmax (across, y.getMagnitude (1, 0, y.getNumSamples()));
            softest = juce::jmin (softest, rmsFrom (y, 0, 0.5, 3.0));
        }
        check (across <= 0.0f && dB (softest) > -30.0, "a guitar on the left alone stays there with the effect fully on, in all seven sounds (right: " + String (across, 6) + ", left: at least " + whole (dB (softest)) + " dB)");
    }

    // As long as both sides are the same, one does the work for both. That mustn't make a difference: here's one that never does (a speck of
    // dust on the right, far too small to be heard or to change anything), and one that stops when another guitar comes in on the right.
    {
        auto apart = 0.0f;
        for (size_t i = 0; i < settings.size(); ++i)
        {
            auto joined = x;
            for (int s = 50000; s < joined.getNumSamples(); ++s)
                joined.setSample (1, s, 0.7f * x.getSample (1, s - 9000));
            auto dusty = joined;
            dusty.setSample (1, 0, 1.0e-30f);
            const KnobsAt knobs = [&] (int s) { return with (pedal.knobs (i), { { P::strain, s >= 30000 && s < 60000 ? 1.0 : 0.0 } }); };
            const auto a = through (*pedal.make(), joined, knobs, 44100.0, 100), b = through (*pedal.make(), dusty, knobs, 44100.0, 100);
            for (int ch = 0; ch < 2; ++ch)
                for (int s = 0; s < a.getNumSamples(); ++s)
                    apart = juce::jmax (apart, std::abs (a.getSample (ch, s) - b.getSample (ch, s)));
        }
        check (apart <= 0.0f, "two sides that were the same and then part sound exactly as if each had worked by itself from the start (" + String (apart, 9) + " apart)");
    }

    // the host is told how late it is
    {
        pe::original::Twice<6> twice { pe::original::twiceFilters };
        pe::original::Twice<4> again { pe::original::twiceAgainFilters };
        auto re = 0.0, im = 0.0;
        for (int i = 0; i < 44100; ++i)
        {
            const auto turn = juce::MathConstants<double>::twoPi * 1000.0 * i / 44100.0;
            const auto halves = twice.up (std::sin (turn)), a = again.up (halves[0]), b = again.up (halves[1]);
            const auto first = again.down (a[0], a[1]), y = twice.down (first, again.down (b[0], b[1]));
            if (i >= 22050)
            {
                re += y * std::cos (turn);
                im += y * std::sin (turn);
            }
        }
        const auto late = -std::atan2 (re, im) / (juce::MathConstants<double>::twoPi * 1000.0) * 44100.0 + 0.25; // (and a quarter for the averaging in the two layers)
        check (P().latencySamples() == juce::roundToInt (late), "it says that it holds the sound up by " + String (P().latencySamples()) + " samples (it's " + String (late, 2) + " at 1 kHz)");
    }

    // a knob that an LFO moves eight times a second keeps its depth
    {
        const auto swing = [&] (bool isLfo)
        {
            auto p = pedal.make();
            p->setMoving (isLfo ? std::uint64_t (1) << P::magnitude : 0);
            const auto y = through (*p, sound (2.0, tone (220.0, 1.0e-5)), [] (int s) { return bare (5.75 + 0.75 * std::sin (juce::MathConstants<double>::twoPi * 8.0 * s / 44100.0), 0.0); }, 44100.0, 64);
            auto low = 1.0e9, high = 0.0;
            for (double t = 1.0; t < 1.97; t += 0.005)
            {
                const auto now = rmsFrom (y, 0, t, t + 0.0091);
                low = juce::jmin (low, now);
                high = juce::jmax (high, now);
            }
            return dB (high, low);
        };
        const auto lfo = swing (true), hand = swing (false);
        check (lfo > 26.0 && hand < 20.0, "an LFO that swings Magnitude by 1.5 eight times a second is heard as such (" + String (lfo, 1) + " dB; without knowing about the LFO it would be " + String (hand, 1) + ")");
    }

    // the most it ever has to do: two different sides, and everything that was stored coming out at once
    {
        String times;
        auto slowest = 0.0;
        auto wide = chords (4.0, 48000.0);
        for (int s = wide.getNumSamples(); --s >= 0;)
            wide.setSample (1, s, s >= 7000 ? 0.8f * wide.getSample (0, s - 7000) : 0.0f);
        for (size_t i = 0; i < settings.size(); ++i)
        {
            auto best = 1.0e9;
            for (int go = 0; go < 2; ++go)
            {
                const auto start = juce::Time::getMillisecondCounterHiRes();
                through (*pedal.make(), wide, [&] (int s) { return with (pedal.knobs (i), { { P::strain, s % 96000 < 48000 ? 1.0 : 0.0 } }); }, 48000.0);
                best = juce::jmin (best, juce::Time::getMillisecondCounterHiRes() - start);
            }
            slowest = juce::jmax (slowest, best / 40.0);
            times << (i > 0 ? ", " : "") << pedal.nameOf (i) << " " << String (best / 40.0, 1);
        }
        check (slowest < 4.0, "CPU with two different sides and Strain held every other second, in percent of one core: " + times);
    }
}

//==============================================================================
/** What the picture shows is what the pedal does. (Places are the picture's own, at its real size.) */
void picture()
{
    Panel panel (pedal);
    panel.sceneHeight = 282;
    int position = 0;
    /** The picture once it has gone on for a while, with something played on both sides. */
    const auto after = [&] (const pe::KnobValues& k, const Wave& wave, int pictures)
    {
        panel.set (k);
        panel.run (pictures, false, [&]
        {
            juce::MidiBuffer midi;
            for (int block = 0; block < 3; ++block, position += 512)
            {
                Sound b (2, 512);
                for (int i = 0; i < 512; ++i)
                    for (int ch = 0; ch < 2; ++ch)
                        b.setSample (ch, i, (float) wave ((position + i) / 48000.0));
                panel.p.processBlock (b, midi);
            }
        });
        return panel.scenePicture();
    };
    const auto at = [] (const juce::Image& i, int x, int y) { return i.getPixelAt (x - 2, y - 2); }; // (scenePicture() leaves out the frame)
    const Wave strums = [] (double t)
    {
        const auto since = std::fmod (t, 0.4);
        return 0.35 * std::exp (-4.0 * since) * std::sin (juce::MathConstants<double>::twoPi * 196.0 * t) * juce::jmin (1.0, 400.0 * since);
    };
    const auto bypass = [&] (bool off) { panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (off ? 1.0f : 0.0f); };
    /** How high the grass stands, where there's no house or tree in front of the sky. */
    const auto grassAt = [&] (const juce::Image& i, int x)
    {
        for (int y = 50; y < 250; ++y)
            if (const auto c = at (i, x, y); c.getGreen() > c.getRed() && c.getGreen() > 1.6f * (float) c.getBlue() && c.getGreen() > 90)
                return y;
        return 999;
    };
    const auto average = [&] (const juce::Image& i, juce::Rectangle<int> area)
    {
        std::array<double, 3> sum {};
        for (int x = area.getX(); x < area.getRight(); ++x)
            for (int y = area.getY(); y < area.getBottom(); ++y)
            {
                const auto c = at (i, x, y);
                sum[0] += c.getRed(), sum[1] += c.getGreen(), sum[2] += c.getBlue();
            }
        for (auto& v : sum)
            v /= area.getWidth() * area.getHeight();
        return sum;
    };

    // the ground that the knob chooses, and where the sand begins under it
    bypass (true);
    {
        String text;
        std::array<std::array<double, 3>, 3> colours {};
        std::array<int, 3> sand {};
        for (size_t i = 0; i < 3; ++i)
        {
            const auto now = after (bare (5.6, 0.5 * (double) i), nothing, i == 0 ? 20 : 3);
            colours[i] = average (now, { 190, 146, 30, 9 });
            for (sand[i] = 146; sand[i] < 240; ++sand[i])
                if (const auto c = average (now, { 200, sand[i], 12, 1 }); c[0] > 210.0 && c[0] - c[2] > 110.0)
                    break;
            text << (i > 0 ? ", " : "") << whole (colours[i][0]) << "/" << whole (colours[i][1]) << "/" << whole (colours[i][2]) << " down to " << sand[i];
        }
        check (std::abs (colours[0][0] - colours[0][2]) < 30.0 && colours[1][0] > colours[1][2] + 70.0 && colours[2][2] > colours[2][0] + 35.0 && sand[1] > sand[0] + 8 && sand[2] > sand[1] + 8,
               "Ground turns it from grey rock to brown clay to a blue-green lake bed, and the softer the thicker (red/green/blue: " + text + " px)");
    }
    bypass (false);

    // the glow: where Depth says, and brightest in its middle
    {
        String text;
        std::array<int, 2> found {};
        bool isBrightest = true;
        for (const bool played : { false, true })
            for (size_t i = 0; i < 2; ++i)
            {
                const auto now = after (bare (5.6, 0.3, { { P::depth, (double) i } }), played ? strums : nothing, 12);
                const auto lightAt = [&] (double x, double y) { return at (now, juce::roundToInt (x), juce::roundToInt (y)).getPerceivedBrightness(); };
                const auto faultAt = [] (double y) { return 0.63 * 636.0 + 0.3 * (y - 121.0); };
                auto most = 0.0f;
                for (int y = 150; y < 236; ++y)
                    if (const auto light = lightAt (faultAt (y), y); light > most)
                    {
                        most = light;
                        found[i] = y;
                    }
                const auto x = faultAt (found[i]);
                for (const int away : { 3, 6, 9, 13 })
                    for (const int side : { -1, 1 })
                        isBrightest = isBrightest && lightAt (x + side * away, found[i]) <= most + 0.01f && lightAt (faultAt (found[i] + side * away), found[i] + side * away) <= most + 0.01f;
                isBrightest = isBrightest && most > 0.85f;
                text << (text.isEmpty() ? "" : ", ") << found[i];
            }
        check (isBrightest && found[1] > found[0] + 40, "the spot where it slips is as deep as Depth says (at " + text + " px down) and brightest in its middle, quiet or not: no dark spot, no dark ring");
    }

    // the seismograph
    {
        const auto writes = [&] (const juce::Image& i) // how far its line gets from the middle
        {
            int most = 0;
            for (int x = 110; x < 590; ++x)
                for (int y = 236; y < 279; ++y)
                    if (const auto c = at (i, x, y); c.getRed() > 200 && c.getGreen() > 185 && c.getBlue() > 150)
                        most = juce::jmax (most, std::abs (y - 257));
            return most;
        };
        const auto loud = writes (after (pedal.knobs (0), strums, 60)), quiet = writes (after (pedal.knobs (0), nothing, 150));
        check (loud >= 11 && loud <= 20 && quiet <= 1, "the seismograph swings " + String (loud) + " px while there's playing, and " + String (quiet) + " four seconds after it stopped");
    }

    // Strain: the layers bend, but at the fault they stay where they are; let go, and they snap
    {
        const auto calm = after (bare (5.6, 0.3), nothing, 30);
        const auto held = after (bare (5.6, 0.3, { { P::strain, 1.0 } }), nothing, 90);
        /** How much further the grass at one place is above the grass at another than it was at first. (Both swing with the sound, but together.) */
        const auto step = [&] (const juce::Image& i, int x1, int x2) { return grassAt (calm, x1) - grassAt (i, x1) - (grassAt (calm, x2) - grassAt (i, x2)); };
        const auto ends = step (held, 52, 625), edges = step (held, 394, 446);
        auto snapped = edges;
        for (int i = 0; i < 8; ++i)
            if (const auto now = step (after (bare (5.6, 0.3), nothing, 2), 394, 446); now < 200) // (the dust can hide the grass)
                snapped = juce::jmax (snapped, now);
        check (ends > 28 && edges >= 0 && edges < ends / 2, "while Strain is held the left end goes up and the right one down, by " + String (ends) + " px altogether, but on both sides of the fault it's only " + String (edges));
        check (snapped > edges + 14, "and when it's let go the edges snap apart too, by " + String (snapped) + " px");
    }

    // liquid ground
    {
        const auto walls = [&] (const juce::Image& i) { int n = 0; for (int x = 14; x < 46; ++x) for (int y = 60; y < 170; ++y) n += at (i, x, y).getRed() > 205 && at (i, x, y).getBlue() > 150 && at (i, x, y).getRed() > at (i, x, y).getBlue() + 20 ? 1 : 0; return n; };
        const auto soilAt = [&] (const juce::Image& i) { const auto y = grassAt (i, 99); return average (i, { 95, y + 8, 8, 3 }); };
        const auto dry = after (bare (5.6, 1.0), strums, 90), wet = after (bare (5.6, 1.0, { { P::liquefy, 1.0 } }), strums, 90);
        const auto before = soilAt (dry), now = soilAt (wet);
        check (before[0] > before[2] + 25.0 && now[2] > now[0] && walls (wet) < 0.75 * walls (dry), "with Liquefy up the soil turns from brown to wet (red - blue: " + whole (before[0] - before[2]) + ", then " + whole (now[0] - now[2]) + ") and the first house sinks (" + String (walls (dry)) + " px of its walls to be seen, then " + String (walls (wet)) + ")");
    }

    // the pedal's name, with everything going on at once
    {
        bypass (true);
        const auto clean = after (pedal.knobs (6), nothing, 20);
        bypass (false);
        int changed = 0;
        const auto look = [&] (const juce::Image& i)
        {
            for (int x = 11; x < 196; ++x)
                for (int y = 9; y < 49; ++y)
                    changed += std::abs (at (i, x, y).getPerceivedBrightness() - at (clean, x, y).getPerceivedBrightness()) > 0.03f ? 1 : 0;
        };
        for (int go = 0; go < 2; ++go)
        {
            look (after (with (pedal.knobs (6), { { P::strain, 1.0 } }), strums, 50));
            for (int i = 0; i < 12; ++i)
                look (after (pedal.knobs (6), strums, 2));
        }
        check (changed == 0, "nothing gets in the way of the pedal's name, not even when Strain is let go twice in a row (" + String (changed) + " px)");

        // switched off, it's still there, and still
        bypass (true);
        const auto off = after (pedal.knobs (6), strums, 15), later = after (pedal.knobs (6), strums, 6);
        check (apart (off, later) <= 0.0 && apart (off, clean) <= 0.0 && grassAt (off, 52) < 140, "half a second after it's switched off it stands still, and the village is where it was");
        bypass (false);
    }

    // what it costs when every picture is a new one (panelChecks only measures how long it takes to draw one again)
    for (const float zoom : { 1.0f, 1.13f })
    {
        after (pedal.knobs (6), strums, 20);
        panel.scenePicture (2.0f * zoom);
        std::vector<double> times;
        for (int i = 0; i < 20; ++i)
        {
            panel.play (1.0 / 30.0);
            juce::Thread::sleep (35);
            const auto start = juce::Time::getMillisecondCounterHiRes();
            juce::Timer::callPendingTimersSynchronously();
            panel.scenePicture (2.0f * zoom);
            times.push_back (juce::Time::getMillisecondCounterHiRes() - start);
        }
        std::sort (times.begin(), times.end());
        check (times.front() < 12.0, "a new picture with everything going on, at " + whole (100.0 * zoom) + "%, takes " + String (times[10], 1) + " ms from start to finish (real time; the middle one of twenty, the fastest " + String (times.front(), 1) + ")");
    }
}
} // namespace
} // namespace faultlinetests

constexpr int faultLineTestParts = 7;
/** part: 0 to faultLineTestParts - 1, or -1 for all of them. */
static void faultLineTests (int part)
{
    using namespace faultlinetests;
    std::cout << "Fault Line\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page);
    if (part < 0 || part == 1) engineChecks (pedal, 0.5, 4.0);
    if (part < 0 || part == 2) panelChecks (pedal, 0.5);
    if (part < 0 || part == 3) breaking();
    if (part < 0 || part == 4) arriving();
    if (part < 0 || part == 5) bothSides();
    if (part < 0 || part == 6) picture();
}
