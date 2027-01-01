// Porch Light tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --porchlight, or one part of it with --porchlight=2).

namespace porchlighttests
{
namespace
{
using namespace originals;
using P = pe::PorchLight;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js -- porch   (see Tools/Originals2/reference.js)
const std::vector<originals::Setting> settings {
    { "The Becoming", { 0.680126488f, 0.0f, 0.0f, 0.0799999982f, 0.0f, 0.779999971f, 0.119999997f, 0.340000004f, 1.0f, 0.641666651f, 0.5f, 0.0f, 0.0f } },
    { "The Becoming, rougher", { 0.680126488f, 0.0f, 0.0f, 0.0799999982f, 0.0f, 0.620000005f, 0.119999997f, 0.300000012f, 1.0f, 0.524999976f, 0.5f, 0.0f, 1.0f } },
    { "The Night Mare", { 0.524448454f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.349999994f, 0.300000012f, 0.699999988f, 0.633333325f, 0.5f, 0.0f, 0.0f } },
    { "The Night Mare, higher", { 0.711318612f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.349999994f, 0.349999994f, 0.519999981f, 0.594444454f, 0.5f, 0.0f, 0.0f } },
    { "The Night Mare, slower", { 0.26230222f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.349999994f, 0.25f, 0.800000012f, 0.649999976f, 0.5f, 0.0f, 0.0f } },
    { "Love song", { 0.694905996f, 1.0f, 0.0f, 0.0f, 0.0f, 0.300000012f, 0.400000006f, 0.349999994f, 0.800000012f, 0.616666675f, 0.5f, 0.0f, 0.0f } },
    { "June bugs", { 0.633609116f, 0.0f, 1.0f, 0.550000012f, 0.419999987f, 0.0f, 1.0f, 0.25f, 0.720000029f, 0.666666687f, 0.5f, 0.0f, 0.0f } },
    { "One slow moth", { 0.104223423f, 0.0f, 0.0f, 0.200000003f, 0.0f, 0.0f, 1.0f, 0.200000003f, 0.720000029f, 0.63611114f, 0.5f, 0.0f, 0.0f } },
    { "Both wings open", { 0.625659049f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.300000012f, 0.620000005f, 0.61944443f, 0.5f, 0.0f, 0.0f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.165053f, 0.164969f, { 0.005351f, -0.046496f, 0.053172f, -0.065192f, -0.105153f, 0.052955f, 0.073027f, 0.141272f } },
      { 0.166092f, 0.166291f, { 0.005351f, -0.046496f, 0.053172f, -0.065192f, 0.214822f, 0.100537f, 0.140424f, -0.129170f } } }, // The Becoming
    { { 0.097798f, 0.097245f, { -0.100803f, -0.106634f, -0.115251f, 0.063073f, 0.093601f, -0.098673f, -0.126470f, 0.047534f } },
      { 0.096422f, 0.096196f, { -0.100803f, -0.106634f, -0.115251f, 0.063073f, -0.167228f, -0.129783f, -0.018197f, -0.064260f } } }, // The Becoming, rougher
    { { 0.110736f, 0.113367f, { 0.012440f, -0.238874f, -0.158431f, -0.036113f, -0.086530f, -0.019235f, 0.042319f, 0.036855f } },
      { 0.112229f, 0.113409f, { 0.012440f, -0.238874f, -0.158431f, -0.036113f, 0.042629f, 0.011819f, 0.071935f, -0.003980f } } }, // The Night Mare
    { { 0.116122f, 0.115774f, { -0.025370f, -0.112493f, -0.012307f, 0.013396f, -0.013068f, 0.004605f, 0.056666f, -0.009371f } },
      { 0.116585f, 0.116431f, { -0.025370f, -0.112493f, -0.012307f, 0.013396f, -0.122745f, 0.012312f, 0.071621f, -0.063884f } } }, // The Night Mare, higher
    { { 0.112600f, 0.112800f, { -0.042027f, -0.037516f, -0.032241f, 0.044638f, -0.084352f, -0.012499f, 0.046807f, 0.027593f } },
      { 0.111958f, 0.112180f, { -0.042027f, -0.037516f, -0.032241f, 0.044638f, 0.016783f, 0.016266f, 0.066191f, -0.049206f } } }, // The Night Mare, slower
    { { 0.101909f, 0.101762f, { -0.038316f, -0.100164f, -0.113074f, 0.039285f, -0.164938f, 0.020400f, -0.057577f, 0.093527f } },
      { 0.103521f, 0.103443f, { -0.038316f, -0.100164f, -0.113074f, 0.039285f, 0.124574f, 0.058977f, 0.015463f, 0.116494f } } }, // Love song
    { { 0.121232f, 0.133549f, { 0.024378f, -0.143724f, -0.015661f, -0.049191f, 0.111630f, 0.075753f, 0.079495f, -0.066401f } },
      { 0.121333f, 0.131764f, { 0.024378f, -0.143724f, -0.015661f, -0.049191f, -0.019275f, 0.062528f, 0.096395f, 0.025300f } } }, // June bugs
    { { 0.114164f, 0.114743f, { -0.080389f, -0.150901f, -0.171026f, 0.007976f, -0.014932f, 0.000650f, 0.020863f, 0.042794f } },
      { 0.112692f, 0.112971f, { -0.080389f, -0.150901f, -0.171026f, 0.007976f, -0.103707f, 0.053444f, -0.060462f, 0.049082f } } }, // One slow moth
    { { 0.110370f, 0.117396f, { -0.033973f, -0.099332f, -0.155572f, -0.030891f, -0.040739f, 0.008876f, 0.022836f, -0.089752f } },
      { 0.113811f, 0.117600f, { -0.033973f, -0.099332f, -0.155572f, -0.030891f, -0.109935f, 0.041884f, 0.087325f, -0.089566f } } }, // Both wings open
};
const Suspect pedal { "porchlight", &settings, P::lightsOut };

//==============================================================================
/** One insect, 100 beats a second, and nothing else: no fuzz, no Dusk, only the effect, as loud as it goes in. */
pe::KnobValues plain (std::initializer_list<std::pair<int, double>> others = {})
{
    auto k = defaultsFor (pedal.id);
    for (const int zero : { (int) P::court, (int) P::swarm, (int) P::flit, (int) P::lamp, (int) P::sting, (int) P::spread, (int) P::dusk, (int) P::beat, (int) P::order })
        k[(size_t) zero] = 0.0f;
    k[P::wings] = P::wingKnob (100.0);
    k[P::mix] = 1.0f;
    k[P::volume] = 24.0f / 36.0f; // 0 dB
    k[P::notes] = pe::rotaryValue (1, 3);
    for (const auto& [knob, place] : others)
        k[(size_t) knob] = (float) place;
    return k;
}
const float justBelow = pe::rotaryValue (0, 3), justAbove = pe::rotaryValue (2, 3);

/** A steady note on both sides: harmonics = 1 is a pure tone. */
Sound note (double hz, double seconds, double loud = 0.25, int harmonics = 1, double rate = 44100.0)
{
    Sound b (2, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto t = i / rate;
        auto v = 0.0;
        for (int h = 1; h <= harmonics; ++h)
            v += std::sin (juce::MathConstants<double>::twoPi * h * hz * t + 0.7 * h * h) / h;
        for (int ch = 0; ch < 2; ++ch)
            b.setSample (ch, i, (float) (loud * v * juce::jmin (1.0, 300.0 * t)));
    }
    return b;
}

/** Every tone in a piece of a sound, from the lowest up: how high it is, and how loud (dB, a full wave is 0). within: how far under the
    loudest it may be. */
struct Tone { double hz, dB; };
std::vector<Tone> tonesIn (const Sound& b, int ch, double from, double within, double rate = 44100.0)
{
    constexpr int order = 16, size = 1 << order;
    static const juce::dsp::FFT fft (order);
    std::vector<float> bins (2 * (size_t) size, 0.0f);
    for (int i = 0; i < size; ++i)
    {
        const auto turn = juce::MathConstants<double>::twoPi * i / size; // (the window of Blackman and Harris: what leaks out of a tone is 92 dB under it)
        bins[(size_t) i] = b.getSample (ch, (int) (from * rate) + i) * (float) (0.35875 - 0.48829 * std::cos (turn) + 0.14128 * std::cos (2.0 * turn) - 0.01168 * std::cos (3.0 * turn));
    }
    fft.performFrequencyOnlyForwardTransform (bins.data());
    std::vector<double> loud;
    for (int i = 0; i <= size / 2; ++i)
        loud.push_back (dB (bins[(size_t) i] / (0.35875 * 0.5 * size)));
    const auto most = *std::max_element (loud.begin(), loud.end());
    std::vector<Tone> found;
    for (size_t i = 1; i + 1 < loud.size(); ++i)
        if (loud[i] > most - within && loud[i] > loud[i - 1] && loud[i] >= loud[i + 1])
        {
            const auto off = 0.5 * (loud[i - 1] - loud[i + 1]) / (loud[i - 1] - 2.0 * loud[i] + loud[i + 1]);
            found.push_back ({ ((double) i + off) * rate / size, loud[i] - 0.25 * (loud[i - 1] - loud[i + 1]) * off });
        }
    return found;
}
/** How loud a sound is at one pitch. */
double at (const Sound& b, int ch, double hz, double from, double to, double rate = 44100.0)
{
    auto re = 0.0, im = 0.0, all = 0.0;
    for (int i = (int) (from * rate); i < (int) (to * rate); ++i)
    {
        const auto turn = juce::MathConstants<double>::twoPi * hz * i / rate, window = 1.0 - std::cos (juce::MathConstants<double>::twoPi * (i / rate - from) / (to - from));
        re += window * b.getSample (ch, i) * std::cos (turn);
        im += window * b.getSample (ch, i) * std::sin (turn);
        all += window;
    }
    return dB (2.0 * std::hypot (re, im) / all);
}
String whole (double v) { return String (juce::roundToInt (v)); }
String written (const std::vector<Tone>& tones, int decimals = 1)
{
    juce::StringArray all;
    for (const auto& t : tones)
        all.add (String (t.hz, decimals));
    return all.joinIntoString (", ");
}
/** Whether these are all the tones there are. */
bool areJust (const std::vector<Tone>& tones, const std::vector<double>& wanted, double apart = 0.3)
{
    return tones.size() == wanted.size() && std::equal (tones.begin(), tones.end(), wanted.begin(), [&] (const Tone& t, double hz) { return std::abs (t.hz - hz) < apart; });
}

/** Plays it, and looks at the pedal after every 32 samples. */
Sound watch (const Sound& x, const KnobsAt& knobs, const std::function<void (const pe::Pedal&, double seconds)>& look)
{
    auto p = pedal.make();
    return through (*p, x, knobs, 44100.0, 32, [&] (int end) { look (*p, end / 44100.0); });
}
Sound watch (const Sound& x, const pe::KnobValues& k, const std::function<void (const pe::Pedal&, double seconds)>& look) { return watch (x, [&] (int) { return k; }, look); }

//==============================================================================
/** What a ring modulator is: two new notes instead of the one you play. */
void twoNotes()
{
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto x = note (440.0, 2.2, 0.25, 1, rate);
        const auto both = through (pedal, x, plain(), rate);
        const auto l = tonesIn (both, 0, 0.5, 45.0, rate), r = tonesIn (both, 1, 0.5, 45.0, rate);
        check (areJust (l, { 340.0, 540.0 }) && areJust (r, { 340.0, 540.0 }) && std::abs (l[0].dB - l[1].dB) < 0.5,
               "at " + String (rate / 1000.0, 1) + " kHz: 440 Hz through wings at 100 gives " + written (l) + " Hz, and nothing else within 45 dB");
        const auto low = tonesIn (through (pedal, x, plain ({ { P::notes, justBelow } }), rate), 0, 0.5, 45.0, rate), high = tonesIn (through (pedal, x, plain ({ { P::notes, justAbove } }), rate), 1, 0.5, 45.0, rate);
        check (areJust (low, { 340.0 }) && areJust (high, { 540.0 }), "   Below gives just " + written (low) + ", and Above just " + written (high));
        const auto open = through (pedal, x, plain ({ { P::spread, 1.0 } }), rate);
        const auto left = tonesIn (open, 0, 0.5, 45.0, rate), right = tonesIn (open, 1, 0.5, 45.0, rate);
        check (areJust (left, { 340.0 }) && areJust (right, { 540.0 }), "   with Spread at 10 the left has just " + written (left) + ", and the right just " + written (right));
    }
    {
        // how clean the quarter turn is, over the whole guitar: what's left of the note that should be gone
        String text;
        auto worst = -200.0;
        for (const double rate : { 44100.0, 192000.0 })
            for (const double hz : { 82.4, 196.0, 659.3, 2000.0, 8000.0 })
            {
                const auto y = through (pedal, note (hz, 1.7, 0.25, 1, rate), plain ({ { P::notes, justBelow }, { P::wings, P::wingKnob (40.0) } }), rate);
                worst = juce::jmax (worst, at (y, 0, hz + 40.0, 0.5, 1.5, rate) - at (y, 0, hz - 40.0, 0.5, 1.5, rate));
            }
        check (worst < -40.0, "from 82 Hz to 8 kHz the note that's switched off is at least " + whole (-worst) + " dB under the other one");
    }

    // the knob, from a butterfly's slow cousin to a cricket
    String heard;
    auto worst = 0.0;
    for (const double hz : { 3.0, 6.0, 21.0, 60.0, 180.0, 466.0, 1046.0, 2500.0, 5000.0 })
    {
        const auto tones = tonesIn (through (pedal, note (2000.0, 2.2), plain ({ { P::notes, justAbove }, { P::wings, P::wingKnob (hz) } })), 0, 0.5, 45.0);
        const auto beats = tones.size() == 1 ? tones[0].hz - 2000.0 : 0.0;
        worst = juce::jmax (worst, std::abs (beats - hz));
        heard << (heard.isEmpty() ? "" : ", ") << (hz < 30.0 ? String (beats, 1) : whole (beats));
    }
    check (worst < 0.05, "the wings go where the knob says, from 3 Hz to 5 kHz: the note moves up by " + heard + " Hz");

    const auto info = pe::getPedalTypes()[(size_t) pe::findPedalType (pedal.id)].info;
    String texts;
    for (const double hz : { 3.3, 21.3, 466.4, 4999.7 })
        texts << info.knobs[P::wings].format (P::wingKnob (hz)) << ", ";
    for (const float v : { 0.0f, 0.2f, 0.248f, 1.0f })
        texts << info.knobs[P::swarm].format (v) << (v < 1.0f ? ", " : "");
    check (texts == "3.3 Hz, 21 Hz, 466 Hz, 5000 Hz, one, 2.6, 3, 9", "and the knobs say so in short: " + texts);
}

//==============================================================================
/** Courtship and Lamp: wings that follow what you play. */
void following()
{
    auto worst = 0.0, still = 0.0;
    String where;
    for (int fret = 0; fret <= 36; fret += 3)
    {
        const auto hz = 82.407 * std::pow (2.0, fret / 12.0);
        const auto y = through (pedal, note (hz, 2.6, 0.12, 5), plain ({ { P::court, 1.0 }, { P::wings, P::wingKnob (300.0) } }));
        for (const auto& t : tonesIn (y, 0, 1.0, 30.0))
            if (const auto off = std::abs (t.hz / (0.5 * hz) - std::round (t.hz / (0.5 * hz))); off > worst)
            {
                worst = off;
                where = String (t.hz, 1) + " Hz for a note of " + String (hz, 1);
            }
        watch (note (hz, 0.6, 0.12, 5), plain ({ { P::wings, P::wingKnob (300.0) } }), [&] (const pe::Pedal& p, double) { still = juce::jmax (still, std::abs (p.light (P::beating) - 300.0)); });
    }
    check (worst < 0.05, "with Courtship at 10 every new note is a multiple of half the note you play, from 82 to 660 Hz (at most " + String (100.0 * worst, 1) + "% of a step off: " + where + ")");
    check (still < 0.01, "with Courtship at 0 the wings stay where the knob is, whatever you play (within " + String (still, 3) + " Hz)");

    // halfway they only try: for 330 Hz they'd go from 300 to 330
    auto half = 0.0;
    watch (note (330.0, 1.0, 0.12, 5), plain ({ { P::court, 0.5 }, { P::wings, P::wingKnob (300.0) } }), [&] (const pe::Pedal& p, double) { half = p.light (P::beating); });
    check (std::abs (half - std::sqrt (300.0 * 330.0)) < 0.5, "halfway they only try: wings at 300 go to " + String (half, 1) + " Hz for a note of 330");

    // Lamp: how far a tone is moved up, played softly and hard
    const auto movedBy = [] (double loud, double lamp)
    {
        const auto tones = tonesIn (through (pedal, note (1000.0, 2.2, loud), plain ({ { P::notes, justAbove }, { P::lamp, lamp } })), 0, 0.5, 30.0);
        return tones.empty() ? 0.0 : tones[0].hz - 1000.0;
    };
    const auto soft = movedBy (0.02, 0.5), medium = movedBy (0.1, 0.5), hard = movedBy (0.5, 0.5), without = movedBy (0.5, 0.0);
    check (soft > 100.0 && soft < 115.0 && medium > 1.15 * soft && hard > 2.0 * medium && std::abs (without - 100.0) < 0.1,
           "Lamp at 5: wings at 100 Hz go at " + whole (soft) + " for a soft note, " + whole (medium) + " for a louder one and " + whole (hard) + " for a loud one (with Lamp at 0 " + whole (without) + ")");

    // and they sweep down again as a note fades
    std::vector<double> hz;
    auto fading = note (220.0, 3.0, 0.4, 3);
    for (int i = 0; i < fading.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            fading.setSample (ch, i, fading.getSample (ch, i) * (float) std::exp (-2.5 * i / 44100.0));
    watch (fading, plain ({ { P::lamp, 1.0 } }), [&] (const pe::Pedal& p, double) { hz.push_back (p.light (P::beating)); });
    const auto then = [&] (double t) { return hz[(size_t) (t * 44100.0 / 32.0)]; };
    bool falls = true;
    for (double t = 0.4; t < 2.8; t += 0.1)
        falls = falls && then (t + 0.1) < then (t);
    check (falls && then (0.1) > 700.0 && then (2.9) < 130.0, "with Lamp at 10 they go at " + whole (then (0.1)) + " Hz when a note is struck, " + whole (then (1.0)) + " a second later and " + whole (then (2.9)) + " once it has faded");
}

//==============================================================================
/** Up to nine insects, and what they do when the lights go out. */
void swarming()
{
    {
        // each pair of new notes tells how fast one insect beats its wings
        const auto k = plain ({ { P::swarm, 1.0 }, { P::wings, P::wingKnob (330.0) } });
        const auto y = through (pedal, note (2000.0, 2.2), k);
        const auto tones = tonesIn (y, 0, 0.5, 30.0);
        std::vector<double> beats, wanted;
        for (size_t i = 0; i < tones.size() / 2; ++i)
            beats.push_back (0.5 * (tones[tones.size() - 1 - i].hz - tones[i].hz));
        for (int i = 0; i < P::numInsects; ++i)
            wanted.push_back (330.0 * std::pow (2.0, P::octavesApart (i, 1.0)));
        std::sort (wanted.rbegin(), wanted.rend());
        auto off = beats.size() == wanted.size() ? 0.0 : 1.0e9, closest = 1.0e9;
        String text;
        for (size_t i = 0; i < juce::jmin (beats.size(), wanted.size()); ++i)
        {
            off = juce::jmax (off, std::abs (beats[i] - wanted[i]));
            if (i > 0)
                closest = juce::jmin (closest, beats[i - 1] - beats[i]);
            text << (i > 0 ? ", " : "") << whole (beats[i]);
        }
        check (tones.size() == 18 && off < 0.3 && closest > 10.0, "nine insects beat their wings at nine speeds: " + text + " Hz");

        String levels;
        auto most = 0.0;
        for (const double howMany : { 0.25, 0.5, 1.0 })
        {
            const auto d = dB (loudness (through (pedal, chords(), plain ({ { P::swarm, howMany }, { P::wings, P::wingKnob (330.0) } })), 0.2, 2.0), loudness (through (pedal, chords(), plain ({ { P::wings, P::wingKnob (330.0) } })), 0.2, 2.0));
            most = juce::jmax (most, std::abs (d));
            levels << (levels.isEmpty() ? "" : ", ") << String (d, 1);
        }
        check (most < 1.5, "three, five and nine of them are as loud as one (" + levels + " dB)");

        // and Flit: they dart off and come back
        auto least = 1.0e9, highest = 0.0, calm = 0.0;
        watch (note (220.0, 6.0), plain ({ { P::flit, 1.0 } }), [&] (const pe::Pedal& p, double) { least = juce::jmin (least, (double) p.light (P::beating)); highest = juce::jmax (highest, (double) p.light (P::beating)); });
        watch (note (220.0, 6.0), plain(), [&] (const pe::Pedal& p, double) { calm = juce::jmax (calm, std::abs (p.light (P::beating) - 100.0)); });
        check (least < 50.0 && highest > 200.0 && calm < 0.01, "with Flit at 10 an insect at 100 Hz darts about between " + whole (least) + " and " + whole (highest) + ", and with Flit at 0 not at all");
    }

    // Lights out, from the first second to the third
    auto slowest = 1.0e9, fastest = 0.0, back = 0.0;
    const auto k = plain ({ { P::swarm, 1.0 }, { P::wings, 1.0 }, { P::lamp, 1.0 } });
    const auto held = [&] (int s) { auto now = k; now[P::lightsOut] = s >= 44100 && s < 3 * 44100 ? 1.0f : 0.0f; return now; };
    watch (note (220.0, 4.2), held, [&] (const pe::Pedal& p, double t)
    {
        for (int i = 0; i < P::numInsects; ++i)
        {
            const auto hz = (double) p.light (P::beating + i);
            if (t > 2.0 && t < 3.0)
            {
                slowest = juce::jmin (slowest, hz);
                fastest = juce::jmax (fastest, hz);
            }
            if (t > 4.0)
                back = juce::jmax (back, std::abs (std::log2 (hz / (5000.0 * std::pow (2.0, P::octavesApart (i, 1.0) + 3.2 * 1.9 * 0.25)))));
        }
    });
    check (fastest < 7.0 && slowest > 1.5, "Lights out brings nine crickets down to between " + String (slowest, 1) + " and " + String (fastest, 1) + " wingbeats a second within a second");
    check (back < 0.08, "and a second after it they're back (within " + String (1200.0 * back, 0) + " cents)");
    const auto y = through (*pedal.make(), note (1000.0, 4.2), [] (int s) { return plain ({ { P::wings, P::wingKnob (466.0) }, { P::lightsOut, s >= 44100 && s < 4 * 44100 ? 1.0 : 0.0 } }); });
    const auto landed = tonesIn (y, 0, 2.2, 45.0);
    check (areJust (landed, { 997.4, 1002.6 }, 0.35), "in the sound too: what was 534 and 1466 Hz is " + written (landed) + " while they sit there");
}

//==============================================================================
/** The octave fuzz. */
void stinging()
{
    // the wings move every tone up by 100 Hz, so 220 Hz comes out at 320 and its octave at 540
    for (const double amount : { 0.3, 0.5, 0.78, 1.0 })
    {
        const auto y = through (pedal, note (220.0, 1.7), plain ({ { P::sting, amount }, { P::notes, justAbove } }));
        const auto itself = at (y, 0, 320.0, 0.5, 1.5), octave = at (y, 0, 540.0, 0.5, 1.5);
        check (octave > itself + (amount > 0.6 ? 20.0 : 2.0), "Sting at " + String (10.0 * amount, 1) + ": the octave is " + String (octave - itself, 1) + " dB louder than the note itself");
    }

    // A fuzz that leaves an offset makes the wings whine by themselves, at their own pitch. Not this one. (Behind the wings it makes more notes
    // out of the two there are, and with a rich note one of them lands just there. It did on the page, too. So there it's tried with a pure one.)
    auto whine = -200.0, nobody = 0.0, offset = -200.0;
    for (const double goes : { 0.0, 1.0 })
        for (const double amount : { 0.1, 0.5, 1.0 })
            for (const double hz : { 82.4, 196.0, 392.0 })
            {
                const auto k = plain ({ { P::sting, amount }, { P::order, goes }, { P::wings, P::wingKnob (466.0) } });
                const auto y = through (pedal, note (hz, 2.2, 0.16, goes > 0.0 ? 1 : 5), k);
                const auto sound = dB (rmsFrom (y, 0, 0.5, 2.1));
                whine = juce::jmax (whine, at (y, 0, 466.0, 0.5, 2.1) - sound);
                offset = juce::jmax (offset, at (y, 0, 0.0, 0.5, 2.1) - sound);
                nobody = juce::jmax (nobody, (double) through (pedal, silence (0.5), k).getMagnitude (0, 22050));
            }
    check (whine < -40.0, "there's no tone at the wings' own pitch, with the fuzz first or last: it's at least " + whole (-whine) + " dB under the sound");
    check (offset < -60.0, "no offset is left either (" + whole (offset) + " dB)");
    check (nobody <= 0.0, "and nobody hears the wings while nobody plays");

    // the hum of a pickup (-60 dB) isn't made into a buzz
    const auto hum = through (pedal, note (60.0, 2.0, 0.001), plain ({ { P::sting, 1.0 } }));
    check (dB (loudness (hum, 0.5, 2.0)) < -60.0, "it sleeps while there's only hum (" + whole (dB (loudness (hum, 0.5, 2.0))) + " dB)");

    // nothing clicks when the fuzz is moved behind the wings and back under a note
    const auto x = note (220.0, 3.0, 0.2, 3);
    const auto sharpest = [&] (const KnobsAt& knobs)
    {
        const auto y = through (*pedal.make(), x, knobs, 44100.0, 64);
        auto most = 0.0f;
        for (int i = 22050; i < y.getNumSamples(); ++i)
            most = juce::jmax (most, std::abs (y.getSample (0, i) - y.getSample (0, i - 1)));
        return most;
    };
    const auto with = [] (bool goesLast, bool snaps) { return plain ({ { P::sting, 0.5 }, { P::order, goesLast ? 1.0 : 0.0 }, { P::beat, snaps ? 1.0 : 0.0 }, { P::dusk, 0.3 } }); };
    auto usual = 0.0f;
    for (int i = 0; i < 4; ++i)
        usual = juce::jmax (usual, sharpest ([&] (int) { return with (i % 2 != 0, i > 1); }));
    const auto changing = sharpest ([&] (int s) { return with (s / 7000 % 2 != 0, s / 11000 % 2 != 0); });
    check (changing < 1.3f * usual, "no click when the keys are pressed under a note (the sharpest edge is " + String (changing / usual, 2) + " times the usual one)");
}

//==============================================================================
/** Left and right, silence, LFOs, and how much work it is. */
void sides()
{
    const auto x = chords();
    auto leftOnly = x, rightOnly = x;
    leftOnly.clear (1, 0, x.getNumSamples());
    rightOnly.clear (0, 0, x.getNumSamples());
    juce::StringArray strays;
    auto least = 1.0e9;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        auto k = pedal.knobs (i);
        k[P::mix] = 1.0f;
        const auto l = through (pedal, leftOnly, k), r = through (pedal, rightOnly, k);
        if (rmsFrom (l, 1, 0.0, 2.0) > 0.0 || rmsFrom (r, 0, 0.0, 2.0) > 0.0)
            strays.add (pedal.nameOf (i));
        least = juce::jmin (least, dB (rmsFrom (l, 0, 0.2, 2.0), rmsFrom (x, 0, 0.2, 2.0)), dB (rmsFrom (r, 1, 0.2, 2.0), rmsFrom (x, 1, 0.2, 2.0)));
    }
    check (strays.isEmpty() && least > -12.0, "a guitar on one side alone stays there, with nothing at all on the other, and isn't lost (" + String (least, 1) + " dB at the softest)" + (strays.isEmpty() ? String() : " - not in " + strays.joinIntoString (", ")));

    Sound two (2, 97020);
    two.copyFrom (0, 0, note (196.0, 2.2), 0, 0, 97020);
    two.copyFrom (1, 0, note (1400.0, 2.2), 1, 0, 97020);
    const auto y = through (pedal, two, plain());
    const auto l = tonesIn (y, 0, 0.5, 45.0), r = tonesIn (y, 1, 0.5, 45.0);
    check (areJust (l, { 96.0, 296.0 }) && areJust (r, { 1300.0, 1500.0 }), "196 Hz on the left and 1400 on the right through the same wings: " + written (l, 0) + " on the left and " + written (r, 0) + " on the right");

    // after the guitar stops, and with nobody playing
    auto lastSound = 0.0;
    auto loudest = 0.0f;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        const auto fades = through (pedal, andThenNothing (chords (1.0), 4.0), pedal.knobs (i));
        for (int s = fades.getNumSamples(); --s >= 0;)
            if (std::abs (fades.getSample (0, s)) > 0.0f || std::abs (fades.getSample (1, s)) > 0.0f)
            {
                lastSound = juce::jmax (lastSound, s / 44100.0 - 1.0);
                break;
            }
        const auto quiet = through (pedal, silence (2.0), pedal.knobs (i));
        loudest = juce::jmax (loudest, quiet.getMagnitude (0, quiet.getNumSamples()));
    }
    check (lastSound < 2.0, "after the guitar stops it's truly silent within " + String (lastSound, 1) + " s, down to the last bit");
    check (loudest <= 0.0f, "with nobody playing there's nothing at all, in any of the nine sounds");

    // a knob that an LFO moves eight times a second keeps its depth
    const auto swing = [&] (bool isLfo)
    {
        auto p = pedal.make();
        p->setMoving (isLfo ? std::uint64_t (1) << P::wings : 0);
        auto low = 1.0e9, high = 0.0;
        through (*p, note (220.0, 2.0), [] (int s) { return plain ({ { P::wings, 0.5 + 0.1 * std::sin (juce::MathConstants<double>::twoPi * 8.0 * s / 44100.0) } }); }, 44100.0, 64, [&] (int end)
        {
            if (end > 44100)
            {
                low = juce::jmin (low, (double) p->light (P::beating));
                high = juce::jmax (high, (double) p->light (P::beating));
            }
        });
        return std::log2 (high / low) / (0.2 * std::log2 (5000.0 / 3.0));
    };
    const auto lfo = swing (true), hand = swing (false);
    check (lfo > 0.95 && hand < 0.7, "an LFO on Wings has " + whole (100.0 * lfo) + "% of its depth (without knowing about the LFO it would be " + whole (100.0 * hand) + ")");

    // everything at once, on two different sides
    String times;
    auto slowest = 0.0;
    auto guitars = chords (4.0, 48000.0);
    guitars.copyFrom (1, 0, note (196.0, 4.0, 0.2, 5, 48000.0), 1, 0, guitars.getNumSamples());
    for (const double goes : { 0.0, 1.0 })
    {
        const auto k = plain ({ { P::swarm, 1.0 }, { P::flit, 1.0 }, { P::lamp, 1.0 }, { P::court, 0.5 }, { P::sting, 1.0 }, { P::spread, 1.0 }, { P::dusk, 0.5 }, { P::beat, 1.0 }, { P::order, goes } });
        auto best = 1.0e9;
        for (int go = 0; go < 3; ++go)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            through (pedal, guitars, k, 48000.0);
            best = juce::jmin (best, juce::Time::getMillisecondCounterHiRes() - start);
        }
        slowest = juce::jmax (slowest, best / 40.0);
        times << (times.isEmpty() ? "" : " and ") << String (best / 40.0, 1);
    }
    check (slowest < 3.0, "CPU, nine insects with Snap and the fuzz first and last: " + times + "% of one core");
}

//==============================================================================
/** Its panel, for looking at the picture on it. Places are the picture's own: 636 x 248, its corner at 0, 0. */
struct Porch : Panel
{
    Porch() : Panel (porchlighttests::pedal) { sceneHeight = 248; }

    /** Goes on for so many pictures while a note is played (0: nobody plays). */
    void goOn (int pictures, double loud, const std::function<void()>& each = {})
    {
        const auto x = note (330.0, 0.5, loud, 3, 48000.0); // (165 waves, so that it can go round)
        run (pictures, false, [&]
        {
            juce::MidiBuffer midi;
            for (int block = 0; block < 3; ++block)
            {
                Sound b (2, 512);
                for (int i = 0; i < 512; ++i, ++position)
                    for (int ch = 0; ch < 2; ++ch)
                        b.setSample (ch, i, loud > 0.0 ? x.getSample (ch, 480 + position % 24000 % (24000 - 480)) : 0.0f);
                p.processBlock (b, midi);
            }
            if (each)
                each();
        });
    }
    void switchOff (bool isOff) { p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (isOff ? 1.0f : 0.0f); }
    juce::Image look (juce::Rectangle<int> area) { return pedal().createComponentSnapshot (area.translated (pe::livingSceneAt, pe::livingSceneAt), true, 1.0f).convertedToFormat (juce::Image::RGB); }
};
double brightness (const juce::Image& i)
{
    auto sum = 0.0;
    for (int y = 0; y < i.getHeight(); ++y)
        for (int x = 0; x < i.getWidth(); ++x)
            sum += i.getPixelAt (x, y).getPerceivedBrightness();
    return 100.0 * sum / (i.getWidth() * i.getHeight());
}
/** How many points of a picture are of some kind. */
template <typename IsIt>
int pointsIn (const juce::Image& i, IsIt&& isIt)
{
    int n = 0;
    for (int y = 0; y < i.getHeight(); ++y)
        for (int x = 0; x < i.getWidth(); ++x)
            n += isIt (i.getPixelAt (x, y)) ? 1 : 0;
    return n;
}
/** Where they sit when the lamp is out, the first one first. */
const std::array<juce::Rectangle<int>, 9> seats { juce::Rectangle<int> { 418, 113, 48, 48 }, { 377, 146, 40, 40 }, { 582, 76, 40, 40 }, { 404, 176, 40, 40 }, { 510, 176, 40, 40 }, { 586, 132, 40, 40 }, { 450, 46, 40, 40 }, { 371, 104, 40, 40 }, { 562, 182, 40, 40 } };

/** What the picture says is what the pedal does. */
void picture()
{
    Porch porch;
    const juce::Rectangle<int> wall (440, 41, 50, 8); // right under the roof, where nobody flies
    porch.set (plain());
    porch.goOn (20, 0.0);
    const auto quiet = brightness (porch.look (wall));
    porch.goOn (12, 0.12);
    const auto soft = brightness (porch.look (wall));
    porch.goOn (12, 0.4);
    const auto loud = brightness (porch.look (wall));
    porch.param (P::lightsOut).setValueNotifyingHost (1.0f);
    porch.goOn (36, 0.4);
    const auto out = brightness (porch.look (wall));
    check (out < 0.55 * quiet && soft > 1.15 * quiet && loud > 1.1 * soft, "the lamp burns brighter the louder you play: the wall goes from " + whole (quiet) + " to " + whole (soft) + " and " + whole (loud) + " of 100, and to " + whole (out) + " when the lights are out");

    // who sits there, kind by kind, while the pedal is off: then everything is still
    static constexpr double speeds[] { 6.0, 25.0, 60.0, 146.8, 250.0, 466.0, 1046.0, 4500.0 };
    porch.param (P::lightsOut).setValueNotifyingHost (0.0f);
    porch.switchOff (true);
    std::vector<juce::Image> kinds;
    for (const auto hz : speeds)
    {
        porch.set (plain ({ { P::wings, P::wingKnob (hz) } }));
        porch.goOn (kinds.empty() ? 20 : 3, 0.0);
        kinds.push_back (porch.look (seats[0]));
    }
    auto closest = 1.0e9;
    for (size_t a = 0; a < kinds.size(); ++a)
        for (size_t b = 0; b < a; ++b)
            closest = juce::jmin (closest, apart (kinds[a], kinds[b]));
    check (closest > 2.5, "eight kinds of insects, all drawn differently (the two most alike by " + String (closest, 1) + ")");

    // with the lights out a mosquito stays one, though it beats its wings as slowly as a butterfly then
    porch.switchOff (false);
    porch.set (plain ({ { P::wings, P::wingKnob (466.0) } }));
    porch.goOn (24, 0.1);
    porch.param (P::lightsOut).setValueNotifyingHost (1.0f);
    porch.goOn (42, 0.1);
    std::vector<double> unlike (kinds.size(), 1.0e9);
    auto moves = 0.0;
    auto last = porch.look (seats[0]);
    porch.goOn (14, 0.1, [&]
    {
        const auto now = porch.look (seats[0]);
        for (size_t i = 0; i < kinds.size(); ++i)
            unlike[i] = juce::jmin (unlike[i], apart (now, kinds[i]));
        moves += apart (now, std::exchange (last, now)) / 14.0;
    });
    const auto like = (size_t) std::distance (unlike.begin(), std::min_element (unlike.begin(), unlike.end()));
    check (like == 5 && moves > 0.3, "when the lights go out the mosquito sits on the wall, is still a mosquito (" + String (unlike[5], 1) + " from a picture of one, and " + String (unlike[0], 1) + " from a butterfly) and folds its wings (moving by " + String (moves, 1) + ")");
    porch.param (P::lightsOut).setValueNotifyingHost (0.0f);

}

/** More than one of them, and the words. */
void company()
{
    Porch porch;
    porch.set (plain());
    porch.goOn (4, 0.0);
    porch.switchOff (true);
    porch.goOn (16, 0.0);
    const auto taken = [&] (double swarm)
    {
        std::vector<juce::Image> all;
        porch.set (plain ({ { P::wings, P::wingKnob (300.0) }, { P::swarm, swarm } }));
        porch.goOn (45, 0.0);
        for (const auto& seat : seats)
            all.push_back (porch.look (seat));
        return all;
    };
    const auto one = taken (0.0), four = taken (0.375), nine = taken (1.0);
    const auto more = [&] (const std::vector<juce::Image>& now) { int n = 0; for (size_t i = 1; i < seats.size(); ++i) n += apart (now[i], one[i]) > 2.0 ? 1 : 0; return n; };
    check (more (four) == 3 && more (nine) == 8, "four insects are three more than one, and nine are " + String (more (nine)) + " more");

    // the pink one
    porch.switchOff (false);
    const juce::Rectangle<int> air (262, 30, 370, 150);
    const auto isPink = [] (juce::Colour c) { return c.getRed() > 170 && c.getRed() > c.getGreen() + 70 && c.getBlue() > c.getGreen() + 10; };
    const auto pinks = [&] (double courtship)
    {
        porch.set (plain ({ { P::wings, P::wingKnob (466.0) }, { P::court, courtship } }));
        porch.goOn (30, 0.2);
        int most = 0;
        porch.goOn (6, 0.2, [&] { most = juce::jmax (most, pointsIn (porch.look (air), isPink)); });
        return most;
    };
    const auto without = pinks (0.0), with = pinks (1.0);
    check (without == 0 && with > 60, "with Courtship up there's a pink one, your note (" + String (with) + " pink points, and " + String (without) + " without)");

    // the words say who flies and how fast: they stand still while it darts about, and change with the knob
    const juce::Rectangle<int> words (16, 77, 130, 40);
    porch.set (plain ({ { P::wings, P::wingKnob (466.0) }, { P::flit, 1.0 }, { P::lamp, 1.0 } }));
    porch.goOn (45, 0.2); // (until the pink one has gone)
    const auto before = porch.look (words);
    auto trembles = 0.0;
    porch.goOn (30, 0.2, [&] { trembles = juce::jmax (trembles, apart (porch.look (words), before)); });
    porch.set (plain ({ { P::wings, P::wingKnob (21.0) }, { P::flit, 1.0 }, { P::lamp, 1.0 } }));
    porch.goOn (3, 0.2);
    const auto changed = apart (porch.look (words), before);
    check (trembles <= 0.0 && changed > 2.0, "the words stand still while the insect darts about (" + String (trembles, 2) + "), and change with the knob (" + String (changed, 1) + ")");
}

/** And what it mustn't do. */
void calm()
{
    Porch porch;
    // Nobody flies into the pedal's name or the words: nothing is ever further left than this. (Each of the nine comes by there every few seconds.)
    const juce::Rectangle<int> left (8, 6, 218, 146);
    porch.set (plain ({ { P::wings, P::wingKnob (330.0) }, { P::swarm, 1.0 }, { P::flit, 1.0 }, { P::spread, 1.0 } }));
    porch.goOn (4, 0.0);
    const auto clear = porch.look (left);
    auto disturbed = 0;
    porch.goOn (100, 0.4, [&]
    {
        const auto now = porch.look (left);
        int n = 0;
        for (int y = 0; y < now.getHeight(); ++y)
            for (int x = 0; x < now.getWidth(); ++x)
                n += std::abs (now.getPixelAt (x, y).getPerceivedBrightness() - clear.getPixelAt (x, y).getPerceivedBrightness()) > 0.1f ? 1 : 0;
        disturbed = juce::jmax (disturbed, n);
    });
    check (disturbed < 10, "nine insects, as restless as they get, keep clear of the pedal's name and the words (" + String (disturbed) + " points there change at most)");

    // switched off: half a second later nothing moves any more, and they all sit on the wall
    const juce::Rectangle<int> all (3, 3, 630, 242);
    porch.switchOff (true);
    porch.goOn (16, 0.4);
    const auto off = porch.look (all);
    auto moves = 0.0;
    porch.goOn (12, 0.4, [&] { moves = juce::jmax (moves, apart (porch.look (all), off)); });
    check (moves <= 0.0 && brightness (off) > 8.0, "half a second after it's switched off nothing moves at all (" + String (moves, 4) + "), and the picture isn't blank (" + whole (brightness (off)) + " of 100)");

    // the fireflies over a whole round of their shining: always single points, never two side by side
    const juce::Rectangle<int> garden (8, 152, 350, 62);
    const auto empty = porch.look (garden);
    porch.switchOff (false);
    porch.set (plain());
    porch.param (P::lightsOut).setValueNotifyingHost (1.0f);
    porch.goOn (40, 0.0);
    auto nearest = 1.0e9;
    int most = 0, pictures = 0;
    porch.goOn (175, 0.0, [&]
    {
        if (++pictures % 3 != 0)
            return;
        const auto now = porch.look (garden);
        std::vector<juce::Point<int>> lit;
        for (;;)
        {
            auto best = 40;
            juce::Point<int> where;
            for (int y = 0; y < now.getHeight(); ++y)
                for (int x = 0; x < now.getWidth(); ++x)
                    if (const auto more = (int) now.getPixelAt (x, y).getGreen() - (int) empty.getPixelAt (x, y).getGreen(); more > best && std::none_of (lit.begin(), lit.end(), [&] (juce::Point<int> p) { return p.getDistanceFrom ({ x, y }) < 9; }))
                    {
                        best = more;
                        where = { x, y };
                    }
            if (best == 40)
                break;
            for (const auto& p : lit)
                nearest = juce::jmin (nearest, (double) p.getDistanceFrom (where));
            lit.push_back (where);
        }
        most = juce::jmax (most, (int) lit.size());
    });
    check (most >= 2 && most <= 5 && nearest > 45.0, "the fireflies are single points: up to " + String (most) + " at once, never closer together than " + whole (nearest) + " px");
}
} // namespace
} // namespace porchlighttests

constexpr int porchLightTestParts = 11;
/** part: 0 to porchLightTestParts - 1, or -1 for all of them. */
static void porchLightTests (int part)
{
    using namespace porchlighttests;
    std::cout << "Porch Light\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page, 2.0e-6f, 0.02); // (The level: the page's fuzz took 6 ms to go from First to Last at the very start. This one starts where its key is.)
    if (part < 0 || part == 1) engineChecks (pedal, 0.5, 3.0);
    if (part < 0 || part == 2) panelChecks (pedal, 0.5);
    if (part < 0 || part == 3) twoNotes();
    if (part < 0 || part == 4) following();
    if (part < 0 || part == 5) swarming();
    if (part < 0 || part == 6) stinging();
    if (part < 0 || part == 7) sides();
    if (part < 0 || part == 8) picture();
    if (part < 0 || part == 9) company();
    if (part < 0 || part == 10) calm();
}
