// Wax & Wane tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --waxandwane, or one part of it with --waxandwane=2).

namespace waxandwanetests
{
namespace
{
using namespace originals;
using P = pe::WaxAndWane;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js   (see Tools/Originals3/reference.js)
const std::vector<originals::Setting> settings {
    { "Wax and wane", { 0.428571433f, 0.314135313f, 0.5f, 0.479999989f, 0.0f, 0.400000006f, 0.0f, 0.349999994f, 1.0f, 0.680555582f, 0.0f } },
    { "Lava", { 0.571428597f, 0.211083218f, 0.839999974f, 0.5f, 0.5f, 0.600000024f, 0.0f, 1.0f, 1.0f, 0.558333337f, 0.0f } },
    { "Inside", { 0.571428597f, 0.146612883f, 0.660000026f, 0.560000002f, 0.620000005f, 0.720000029f, 0.0f, 1.0f, 1.0f, 0.780555546f, 1.0f } },
    { "Light it yourself", { 0.285714298f, 0.282170296f, 0.159999996f, 0.419999987f, 0.0f, 0.660000026f, 1.0f, 0.25f, 1.0f, 0.697222233f, 0.0f } },
    { "Molten", { 0.714285731f, 0.231733218f, 0.5f, 0.519999981f, 0.159999996f, 0.620000005f, 0.0f, 0.600000024f, 1.0f, 0.758333325f, 0.0f } },
    { "Left in the sun", { 0.571428597f, 0.493253499f, 0.419999987f, 0.419999987f, 0.100000001f, 0.119999997f, 0.0f, 0.200000003f, 1.0f, 0.661111116f, 0.5f } },
    { "Boiling over", { 0.714285731f, 0.748397768f, 0.600000024f, 0.519999981f, 0.800000012f, 0.620000005f, 0.0f, 1.0f, 1.0f, 0.661111116f, 0.0f } },
    { "It sings back", { 0.285714298f, 0.268137008f, 0.360000014f, 0.5f, 0.0f, 1.0f, 0.0f, 0.5f, 1.0f, 0.652777791f, 0.0f } },
    { "Come Undone", { 0.428571433f, 0.854060113f, 0.239999995f, 0.5f, 0.0799999982f, 0.620000005f, 0.340000004f, 0.5f, 1.0f, 0.719444454f, 0.0f } },
    { "Come Undone, slower", { 0.428571433f, 0.418400705f, 0.439999998f, 0.460000008f, 0.0599999987f, 0.699999988f, 0.5f, 0.400000006f, 1.0f, 0.711111128f, 0.0f } },
    { "Never shake it", { 1.0f, 0.381750524f, 0.899999976f, 0.5f, 1.0f, 0.74000001f, 0.400000006f, 1.0f, 1.0f, 0.580555558f, 0.0f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.116069f, 0.105836f, { 0.036859f, -0.345191f, -0.081067f, 0.036294f, 0.143165f, -0.005827f, 0.082635f, 0.049817f } },
      { 0.119206f, 0.127230f, { 0.036859f, -0.345191f, -0.081067f, 0.036294f, -0.078663f, -0.032777f, -0.064550f, 0.103182f } } }, // Wax and wane
    { { 0.091292f, 0.094970f, { -0.118147f, -0.319012f, -0.087530f, 0.012864f, -0.123568f, 0.025097f, -0.117678f, -0.061929f } },
      { 0.110081f, 0.098339f, { -0.118147f, -0.319012f, -0.087530f, 0.012864f, -0.022907f, -0.036306f, -0.121950f, 0.046364f } } }, // Lava
    { { 0.120022f, 0.195273f, { -0.060149f, -0.026225f, -0.042753f, -0.207007f, 0.177387f, -0.175169f, -0.177678f, -0.103137f } },
      { 0.128134f, 0.131059f, { -0.060149f, -0.026225f, -0.042753f, -0.207007f, -0.175206f, -0.149706f, -0.116952f, -0.042683f } } }, // Inside
    { { 0.133526f, 0.134695f, { 0.030697f, -0.242291f, -0.013916f, 0.060707f, 0.001390f, -0.014836f, 0.005924f, 0.033548f } },
      { 0.159739f, 0.153962f, { 0.030697f, -0.242291f, -0.013916f, 0.060707f, -0.213255f, -0.029989f, -0.136518f, 0.134016f } } }, // Light it yourself
    { { 0.146906f, 0.136568f, { -0.006331f, -0.250134f, -0.185101f, 0.093282f, -0.243237f, -0.034791f, -0.056002f, 0.114955f } },
      { 0.175058f, 0.194237f, { -0.006331f, -0.250134f, -0.185101f, 0.093282f, -0.082428f, -0.045424f, -0.141445f, 0.244267f } } }, // Molten
    { { 0.118340f, 0.119936f, { -0.170419f, -0.081735f, 0.054390f, -0.052713f, -0.159356f, -0.016848f, 0.032686f, 0.053858f } },
      { 0.101936f, 0.100012f, { -0.170419f, -0.081735f, 0.054390f, -0.052713f, 0.074558f, 0.011537f, 0.085488f, 0.132431f } } }, // Left in the sun
    { { 0.126075f, 0.128081f, { -0.009923f, -0.143162f, 0.097787f, 0.105909f, -0.066124f, 0.017037f, -0.291680f, 0.118085f } },
      { 0.151468f, 0.146090f, { -0.009923f, -0.143162f, 0.097787f, 0.105909f, 0.017803f, -0.025346f, -0.205166f, 0.153165f } } }, // Boiling over
    { { 0.148683f, 0.098605f, { -0.052447f, -0.330805f, -0.151445f, 0.054138f, -0.076425f, 0.032836f, 0.019062f, 0.033946f } },
      { 0.131273f, 0.126719f, { -0.052447f, -0.330805f, -0.151445f, 0.054138f, -0.064852f, -0.010728f, -0.012864f, 0.126992f } } }, // It sings back
    { { 0.103168f, 0.101657f, { -0.004458f, -0.275812f, 0.006328f, 0.080977f, -0.164526f, 0.002461f, 0.088851f, 0.082414f } },
      { 0.142612f, 0.136746f, { -0.004458f, -0.275812f, 0.006328f, 0.080977f, -0.139276f, -0.032507f, -0.095409f, 0.178814f } } }, // Come Undone
    { { 0.130085f, 0.120825f, { -0.068451f, -0.324994f, 0.004619f, -0.087977f, -0.150954f, -0.023721f, -0.002418f, 0.119483f } },
      { 0.134263f, 0.136921f, { -0.068451f, -0.324994f, 0.004619f, -0.087977f, -0.125734f, -0.002886f, -0.002662f, 0.164780f } } }, // Come Undone, slower
    { { 0.087004f, 0.084831f, { -0.001622f, -0.169335f, 0.006475f, 0.014082f, -0.008115f, -0.009446f, -0.114657f, 0.061042f } },
      { 0.101035f, 0.100300f, { -0.001622f, -0.169335f, 0.006475f, 0.014082f, 0.065093f, -0.010680f, -0.119673f, 0.094759f } } }, // Never shake it
};
const Suspect pedal { "waxandwane", &settings, P::shake };

constexpr double tau = juce::MathConstants<double>::twoPi;
String whole (double v) { return String (juce::roundToInt (v)); }

/** The chosen knobs, with everything else as plain as it gets: one lump that stands still, no glow, both lamps in step. */
pe::KnobValues plainWith (std::initializer_list<std::pair<int, float>> set)
{
    auto k = defaultsFor ("waxandwane");
    k[P::rise] = k[P::glow] = k[P::lamps] = 0.0f;
    k[P::height] = 0.5f;
    k[P::volume] = pe::original::MixAndVolume::volumeKnob (0.0f);
    for (const auto& [knob, v] : set)
        k[(size_t) knob] = v;
    return k;
}
Sound tone (double hz, double seconds, double level = 0.02, double rate = 44100.0)
{
    Sound b (2, (int) (seconds * rate));
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            b.setSample (ch, i, (float) (level * std::sin (tau * hz * i / rate)));
    return b;
}
/** How much of a quiet tone gets through, in dB, a while after the wax set off. (Quiet, but enough to keep the lamp awake.) */
double gainAt (const pe::KnobValues& k, double hz, double after = 0.6, int ch = 0)
{
    const auto x = tone (hz, after + 0.06), y = through (pedal, x, k);
    return dB (rmsFrom (y, ch, after - 0.04, after + 0.06), rmsFrom (x, ch, after - 0.04, after + 0.06));
}

/** All the wax in one lump is the classic phaser: as many equal stages on one sweep. */
void classicCircuit()
{
    auto worst = 0.0, shallowest = -200.0;
    String heard;
    for (const int pieces : { 1, 2, 3, 4, 6, 8 })
    {
        const auto k = plainWith ({ { P::wax, P::waxKnob (pieces) } });
        for (int gap = 0; gap < pieces; ++gap)
        {
            // where so many pairs of stages turn the sound round by half a turn, and by one and a half, and so on
            const auto hz = 44100.0 / juce::MathConstants<double>::pi * std::atan (std::tan (juce::MathConstants<double>::pi * P::hzAt (0.5) / 44100.0) * std::tan (juce::MathConstants<double>::pi * (2 * gap + 1) / (4.0 * pieces)));
            auto deepest = 0.0, at = 0.0;
            for (int i = -6; i <= 6; ++i)
                if (const auto g = gainAt (k, hz * std::pow (2.0, i / 120.0), 0.3); g < deepest)
                {
                    deepest = g;
                    at = std::abs (i / 120.0);
                }
            worst = juce::jmax (worst, at);
            shallowest = juce::jmax (shallowest, deepest);
            if (pieces == 4)
                heard << (gap > 0 ? ", " : "") << whole (hz);
        }
    }
    check (worst < 0.01 && shallowest < -30.0, "with the wax in one lump the gaps are where the classic circuit has them, with two to sixteen stages (within " + String (12.0 * worst, 2)
                                                   + " semitones, and at least " + whole (-shallowest) + " dB deep; four pieces: " + heard + " Hz)");

    // as loud as the guitar between the gaps, and the glow makes more of it there
    const auto usual = gainAt (plainWith ({ { P::wax, P::waxKnob (4) } }), P::hzAt (0.5), 0.3), glowing = gainAt (plainWith ({ { P::wax, P::waxKnob (4) }, { P::glow, 0.8f } }), P::hzAt (0.5), 0.3);
    check (usual > 1.0 && usual < 4.0 && glowing > usual + 4.0, "between two gaps it's " + String (usual, 1) + " dB over the guitar, and with Glow at 8 " + String (glowing, 1) + " dB");
}

/** Broken up, each piece has a gap of its own, and they go right through each other. */
void passing()
{
    const auto k = plainWith ({ { P::wax, P::waxKnob (2) }, { P::apart, 0.5f }, { P::rise, 0.8f }, { P::heat, P::heatKnob (20.0) } });
    String said;
    auto firstIsAbove = std::array<bool, 2> {};
    auto shallowest = -200.0, between = 100.0;
    for (const bool later : { false, true })
    {
        const auto after = later ? 6.5 : 3.5;
        auto p = pedal.make();
        through (*p, tone (100.0, after), [&] (int) { return k; });
        const double first = p->light (P::placeAt), second = p->light (P::placeAt + 1);
        firstIsAbove[later ? 1 : 0] = first > second;
        const auto deep = juce::jmax (gainAt (k, P::hzAt (first), after), gainAt (k, P::hzAt (second), after)), open = gainAt (k, P::hzAt (0.5 * (first + second)), after);
        shallowest = juce::jmax (shallowest, deep);
        between = juce::jmin (between, open);
        said << (later ? ", then " : "") << whole (P::hzAt (first)) << " and " << whole (P::hzAt (second)) << " Hz";
    }
    check (firstIsAbove[0] != firstIsAbove[1] && shallowest < -18.0 && between > -4.0, "two loose pieces go through each other, and each keeps its gap: " + said + " (at least " + whole (-shallowest)
                                                                                           + " dB deep, and " + String (between, 1) + " dB halfway between them)");

    // the shine is under the gap, not over it
    const auto lit = plainWith ({ { P::wax, 0.0f }, { P::apart, 0.5f }, { P::glow, 0.8f } });
    const auto under = gainAt (lit, P::hzAt (0.5) * std::pow (2.0, -0.45), 0.3), over = gainAt (lit, P::hzAt (0.5) * std::pow (2.0, 0.45), 0.3);
    check (under > 8.0 && under > over + 8.0, "a piece shines on its underside: " + String (under, 1) + " dB just below its gap, and " + String (over, 1) + " just above");
}

/** What comes out of three ways to listen. */
void threeWays()
{
    const auto in = plainWith ({ { P::wax, 0.0f }, { P::hear, 1.0f }, { P::glow, 0.6f } });
    const auto here = gainAt (in, P::hzAt (0.5)), octave = juce::jmax (gainAt (in, 2.0 * P::hzAt (0.5)), gainAt (in, 0.5 * P::hzAt (0.5)));
    check (here > 0.0 && octave < here - 20.0, "inside it you hear only what the wax took away: " + String (here, 1) + " dB where it is, and " + whole (octave) + " dB an octave off");

    auto through1 = plainWith ({ { P::hear, 0.5f }, { P::wax, P::waxKnob (4) } });
    auto most = 0.0;
    for (const double hz : { 90.0, 294.0, 710.0, 1708.0, 4000.0 })
        most = juce::jmax (most, std::abs (gainAt (through1, hz)));
    check (most < 0.5, "through it nothing is missing (every pitch within " + String (most, 2) + " dB)");

    // a record that was left in the sun
    const auto k = pedal.knobsOf ("Left in the sun");
    const auto y = through (pedal, tone (440.0, 6.0, 0.2), k);
    std::vector<double> cents;
    auto last = 0.0;
    for (int i = 44100; i < y.getNumSamples(); ++i)
        if (const auto a = y.getSample (0, i - 1), b = y.getSample (0, i); a < 0.0f && b >= 0.0f)
        {
            const auto now = (double) i - b / (b - a);
            if (last > 0.0)
                cents.push_back (1200.0 * std::log2 (44100.0 / (now - last) / 440.0));
            last = now;
        }
    std::sort (cents.begin(), cents.end());
    const auto low = cents[cents.size() / 50], high = cents[cents.size() - 1 - cents.size() / 50];
    check (low < -12.0 && low > -40.0 && high > 12.0 && high < 40.0, "Left in the sun bends a note by " + whole (low) + " to +" + whole (high) + " cents, once in " + String (P::roundSeconds (k[P::heat]), 1) + " s like a record at 33");
}

/** The bulb listens to the hand. */
void hand()
{
    const auto travel = [] (float level, float bulb)
    {
        auto k = plainWith ({ { P::bulb, bulb }, { P::rise, 0.3f }, { P::heat, P::heatKnob (6.0) } });
        auto p = pedal.make();
        auto x = chords (1.9);
        x.applyGain (level);
        auto highest = 0.0, went = 0.0, before = 0.0;
        through (*p, x, [&] (int) { return k; }, 44100.0, 512, [&] (int)
        {
            highest = juce::jmax (highest, (double) p->light (P::placeAt));
            const double turn = p->light (P::commonRound);
            went += turn >= before ? turn - before : turn + 1.0 - before;
            before = turn;
        });
        return std::pair { highest, went };
    };
    const auto soft = travel (0.05f, 1.0f), hard = travel (2.0f, 1.0f), always = travel (0.05f, 0.0f), still = travel (2.0f, 0.0f);
    check (hard.first > soft.first + 0.2 && hard.second > 3.0 * soft.second, "with Bulb at 10 the wax gets up to " + whole (P::hzAt (hard.first)) + " Hz when you dig in and to " + whole (P::hzAt (soft.first))
                                                                                 + " when you play softly, and goes " + String (hard.second / soft.second, 1) + " times as fast");
    check (std::abs (always.first - still.first) < 1.0e-6 && std::abs (always.second - still.second) < 1.0e-6, "with Bulb at 0 it doesn't care how you play");
}

/** The same part comes out the same, and nothing is late. */
void takes()
{
    String late;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        Sound x (2, 64);
        x.clear();
        x.setSample (0, 0, 0.1f);
        x.setSample (1, 0, 0.1f);
        if (const auto y = through (pedal, x, pedal.knobs (i)); std::abs (y.getSample (0, 0)) < 1.0e-3f || std::abs (y.getSample (1, 0)) < 1.0e-3f)
            late << " " << pedal.nameOf (i);
    }
    check (late.isEmpty() && pedal.make()->latencySamples() == 0, "nothing is late, not by one sample" + (late.isEmpty() ? String() : " - except in" + late));

    // the same two seconds twice, with five seconds of silence between them, and a shake in the same place
    constexpr int part = 690 * 128, second = 2420 * 128;
    auto worst = -200.0;
    String which;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        Sound x (2, second + part);
        x.clear();
        const auto take = chords (2.01);
        for (int ch = 0; ch < 2; ++ch)
            for (const int from : { 0, second })
                x.copyFrom (ch, from, take, ch, 0, part);
        const auto k = pedal.knobs (i);
        const auto y = through (*pedal.make(), x, [&] (int s) { auto now = k; const auto t = s % second; now[P::shake] = t >= 345 * 128 && t < 518 * 128 ? 1.0f : 0.0f; return now; }, 44100.0, 128);
        auto off = 0.0, all = 0.0;
        for (int s = 0; s < part; ++s)
        {
            off += juce::square ((double) y.getSample (0, s) - y.getSample (0, second + s));
            all += juce::square ((double) y.getSample (0, s));
        }
        if (const auto d = 10.0 * std::log10 (off / all + 1.0e-15); d > worst)
        {
            worst = d;
            which = pedal.nameOf (i);
        }
    }
    check (worst < -20.0, "after five seconds of silence a second take is the same as the first, shake and all (the one that's most different, " + which + ", by " + whole (worst) + " dB)");
}

/** Two sides, two lamps. */
void sides()
{
    String strays;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        auto x = chords();
        x.clear (1, 0, x.getNumSamples());
        const auto y = through (pedal, x, pedal.knobs (i));
        if (y.getMagnitude (1, 0, y.getNumSamples()) > 0.0f || rmsFrom (y, 0, 0.2, 2.0) < 0.01)
            strays << " " << pedal.nameOf (i);
    }
    check (strays.isEmpty(), "a guitar on one side alone stays there, with nothing at all on the other" + (strays.isEmpty() ? String() : " - not in" + strays));

    const auto alike = [] (float lampsKnob)
    {
        const auto k = plainWith ({ { P::rise, 0.6f }, { P::heat, P::heatKnob (2.0) }, { P::lamps, lampsKnob } });
        const auto y = through (pedal, chords (4.0), k);
        auto lr = 0.0, ll = 0.0, rr = 0.0;
        for (int s = 0; s < y.getNumSamples(); ++s)
        {
            const double l = y.getSample (0, s), r = y.getSample (1, s);
            lr += l * r;
            ll += l * l;
            rr += r * r;
        }
        return lr / std::sqrt (ll * rr);
    };
    const auto together = alike (0.0f), opposite = alike (1.0f);
    check (together > 0.999999 && opposite < 0.6, "with Lamps at 0 both ears hear the same, and at 10 they're far apart (alike by " + String (opposite, 2) + ")");

    auto p = pedal.make();
    const auto k = plainWith ({ { P::rise, 0.6f }, { P::heat, P::heatKnob (2.0) }, { P::lamps, 1.0f } });
    auto off = 0.0;
    through (*p, chords (3.0), [&] (int) { return k; }, 44100.0, 512, [&] (int) { off = juce::jmax (off, std::abs (p->light (P::placeAt) + p->light (P::placeAt + P::numParts) - 1.0)); });
    check (off < 1.0e-3, "one rises while the other sinks: together they're always as high as the lamp (within " + String (100.0 * off, 2) + "%)");
}

/** Never shake a lava lamp. */
void shaking()
{
    auto least = 100.0, most = -100.0;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        const auto k = pedal.knobs (i);
        const auto shaken = through (*pedal.make(), chords (4.0), [&] (int s) { auto now = k; now[P::shake] = s >= 44100 ? 1.0f : 0.0f; return now; });
        const auto d = dB (loudness (shaken, 1.5, 4.0), loudness (through (pedal, chords (4.0), k), 1.5, 4.0));
        least = juce::jmin (least, d);
        most = juce::jmax (most, d);
    }
    check (least > -6.0 && most < 7.0, "shaken, every sound stays about as loud as it was (" + String (least, 1) + " to +" + String (most, 1) + " dB)");

    auto p = pedal.make();
    const auto k = pedal.knobsOf ("Lava");
    auto loose = [&] { auto n = 0; for (int i = 0; i < 2 * P::numDrops; ++i) n += p->light (P::looseAt + i) > 0.01f ? 1 : 0; return n; };
    String counts;
    auto before = -1, last = 0;
    bool falls = true;
    through (*p, chords (8.0), [&] (int s) { auto now = k; now[P::shake] = s >= 44100 && s < 88200 ? 1.0f : 0.0f; return now; }, 44100.0, 441, [&] (int s)
    {
        if (s == 44100)
            before = loose();
        if (s >= 88200 && s % 44100 == 0)
        {
            const auto now = loose();
            falls = falls && (s == 88200 || now <= last);
            last = now;
            counts << (s == 88200 ? "" : ", ") << now;
        }
    });
    check (before == 0 && falls && counts.startsWith ("32,") && last == 0, "shaking makes 16 drops in each lamp, and when you let go they find each other again: " + counts + " of them, second by second");

    // no click from the switch: under a low note, whatever is far above it just then would be one
    const auto low = through (*pedal.make(), tone (110.0, 3.0, 0.2), [&] (int s) { auto now = plainWith ({ { P::rise, 0.4f }, { P::glow, 0.4f } }); now[P::shake] = s >= 44100 && s < 88200 ? 1.0f : 0.0f; return now; }, 44100.0, 100);
    juce::dsp::IIR::Filter<double> first (juce::dsp::IIR::Coefficients<double>::makeHighPass (44100.0, 3000.0, 0.54)), second (juce::dsp::IIR::Coefficients<double>::makeHighPass (44100.0, 3000.0, 1.31));
    auto pressing = 0.0, all = 0.0;
    for (int s = 0; s < low.getNumSamples(); ++s)
    {
        const auto v = std::abs (second.processSample (first.processSample ((double) low.getSample (0, s))));
        if (s > 4410)
            all = juce::jmax (all, v);
        if (std::abs (s - 44100) < 400 || std::abs (s - 88200) < 400)
            pressing = juce::jmax (pressing, v);
    }
    check (pressing < 0.6 * all && dB (all, 0.2) < -40.0, "no click when it's pressed or let go under a low note (above 3 kHz there's " + whole (dB (pressing, 0.2)) + " dB just then, and " + whole (dB (all, 0.2)) + " at most while the drops dart about)");
}

/** When nobody plays, and what the knobs say. */
void resting()
{
    auto lastSound = 0.0;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        const auto y = through (pedal, andThenNothing (chords (1.0), 5.0), pedal.knobs (i));
        for (int s = y.getNumSamples(); --s >= 44100;)
            if (! juce::exactlyEqual (y.getSample (0, s), 0.0f) || ! juce::exactlyEqual (y.getSample (1, s), 0.0f))
            {
                lastSound = juce::jmax (lastSound, s / 44100.0 - 1.0);
                break;
            }
    }
    check (lastSound < 4.0, "after the guitar stops it's truly silent within " + String (lastSound, 1) + " s, down to the last bit, in every sound");

    // Glow all the way up sings, but only while somebody plays
    const auto singing = pedal.knobsOf ("It sings back");
    const auto y = through (pedal, andThenNothing (chords (2.0), 3.0), singing);
    check (dB (loudness (y, 3.0, 3.4)) < -60.0, "the whistle stops with the guitar (" + whole (dB (loudness (y, 3.0, 3.4))) + " dB a second after it)");

    const auto info = pe::getPedalTypes()[(size_t) pe::findPedalType ("waxandwane")].info;
    const auto says = [&] (int knob, double v) { return info.knobs[(size_t) knob].format ((float) v); };
    const auto texts = says (P::wax, P::waxKnob (4)) + ", " + says (P::wax, 0.5) + ", " + says (P::heat, 0.0) + ", " + says (P::heat, P::heatKnob (5.0)) + ", " + says (P::heat, 1.0) + ", " + says (P::heat, P::heatKnob (60.0 / 87.0 / 3.0)) + ", "
                     + says (P::rise, 0.0) + ", " + says (P::height, 0.48) + ", " + says (P::height, 1.0) + ", " + says (P::apart, 0.0) + ", " + says (P::apart, 0.3) + ", " + says (P::apart, 0.8) + ", " + says (P::bulb, 0.0) + ", "
                     + says (P::lamps, 0.0) + ", " + says (P::lamps, 1.0) + ", " + says (P::hear, 0.5);
    check (texts == "four, 4.5, 30 s, 5.0 s, 100 ms, 230 ms, still, 645 Hz, 7.8 kHz, one lump, 3.0, 8.0 loose, always on, in step, opposite, Through it", "the knobs say so in short: " + texts);

    // an LFO gets all of its depth
    const auto swing = [] (bool known)
    {
        auto p = pedal.make();
        p->prepare (44100.0, 64, 2);
        p->setMoving (known ? 1ull << P::height : 0ull);
        auto k = plainWith ({});
        auto x = chords (2.0);
        auto lowest = 1.0, highest = 0.0;
        for (int s = 0; s + 64 <= x.getNumSamples(); s += 64)
        {
            k[P::height] = (float) (0.5 + 0.2 * std::sin (tau * 6.0 * s / 44100.0));
            p->process (juce::dsp::AudioBlock<float> (x).getSubBlock ((size_t) s, 64), k);
            if (s > 44100)
            {
                lowest = juce::jmin (lowest, (double) p->light (P::placeAt));
                highest = juce::jmax (highest, (double) p->light (P::placeAt));
            }
        }
        return (highest - lowest) / 0.4;
    };
    const auto lfo = swing (true), byHand = swing (false);
    check (lfo > 0.95 && byHand < 0.85, "an LFO on Height has " + whole (100.0 * lfo) + "% of its depth (without knowing about it, it would be " + whole (100.0 * byHand) + "%)");
}

/** How much work the worst of it is. */
void work()
{
    auto slowest = 0.0;
    String times;
    const auto longer = chords (4.0, 48000.0);
    for (size_t i = 0; i < settings.size(); ++i)
    {
        auto k = pedal.knobs (i);
        k[P::wax] = 1.0f;
        k[P::shake] = 1.0f;
        auto best = 1.0e9;
        for (int go = 0; go < 2; ++go)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            through (pedal, longer, k, 48000.0);
            best = juce::jmin (best, juce::Time::getMillisecondCounterHiRes() - start);
        }
        slowest = juce::jmax (slowest, best / 40.0);
        times << (i > 0 ? ", " : "") << String (best / 40.0, 1);
    }
    check (slowest < 8.0, "CPU with eight pieces and the switch held all the time: " + times + "% of one core");
}

//==============================================================================
/** Part of a picture of the scene, counted in the scene's own coordinates. (The pictures are twice life-size, and start 2 in.) */
template <typename Look>
void eachPoint (const juce::Image& picture, juce::Rectangle<int> area, Look&& look)
{
    const auto from = (area.translated (-2, -2) * 2).getIntersection (picture.getBounds());
    for (int y = from.getY(); y < from.getBottom(); ++y)
        for (int x = from.getX(); x < from.getRight(); ++x)
            look (picture.getPixelAt (x, y), 0.5 * y + 2.0);
}
/** How high the wax is in the right lamp: the middle of what's green there, from the top of the picture. */
double waxIn (const juce::Image& picture)
{
    auto sum = 0.0, points = 0.0;
    eachPoint (picture, { 503, 28, 20, 100 }, [&] (juce::Colour c, double y) { if (c.getGreen() > c.getBlue() + 24) { sum += y; points += 1.0; } });
    return points > 40.0 ? sum / points : 0.0;
}
/** How much of the moon is lit. */
int moonIn (const juce::Image& picture)
{
    auto points = 0;
    eachPoint (picture, { 390, 65, 26, 26 }, [&] (juce::Colour c, double) { points += c.getRed() > 235 && c.getGreen() > 220 && c.getBlue() > 180 ? 1 : 0; });
    return points;
}
double brightnessOf (const juce::Image& picture, juce::Rectangle<int> area)
{
    auto sum = 0.0, points = 0.0;
    eachPoint (picture, area, [&] (juce::Colour c, double) { sum += 0.3 * c.getRed() + 0.6 * c.getGreen() + 0.1 * c.getBlue(); points += 1.0; });
    return sum / points;
}

/** The picture tells the truth: the wax is where the gap is. */
void whatIsSeen()
{
    std::array<double, 3> at {};
    for (size_t i = 0; i < at.size(); ++i)
    {
        Panel panel (pedal);
        panel.set (plainWith ({ { P::wax, 0.0f }, { P::apart, 0.5f }, { P::height, 0.35f + 0.25f * (float) i } }));
        panel.run (20, true);
        at[i] = waxIn (panel.scenePicture (2.0f));
    }
    check (at[2] > 0.0 && std::abs (at[0] - at[1] - 27.0) < 3.0 && std::abs (at[1] - at[2] - 27.0) < 3.0, "the wax hangs where its gap is: for every quarter of the lamp (" + whole (P::hzAt (0.35)) + ", " + whole (P::hzAt (0.6)) + " and "
                                                                                                                  + whole (P::hzAt (0.85)) + " Hz) it's " + String (at[0] - at[1], 1) + " and " + String (at[1] - at[2], 1) + " px higher");

    // up and down once, with the moon
    Panel panel (pedal);
    panel.set (plainWith ({ { P::wax, 0.0f }, { P::apart, 0.3f }, { P::rise, 0.7f }, { P::heat, P::heatKnob (4.0) } }));
    std::vector<std::pair<double, int>> seen;
    panel.run (12, true);
    panel.run (110, true, [&] { const auto picture = panel.scenePicture (2.0f); seen.push_back ({ waxIn (picture), moonIn (picture) }); });
    const auto [lowest, highest] = std::minmax_element (seen.begin(), seen.end());
    const auto full = std::max_element (seen.begin(), seen.end(), [] (auto& a, auto& b) { return a.second < b.second; }), dark = std::min_element (seen.begin(), seen.end(), [] (auto& a, auto& b) { return a.second < b.second; });
    check (full->second > 1300 && dark->second < 120 && highest->first - lowest->first > 50.0 && full->first < lowest->first + 8.0 && dark->first > highest->first - 8.0,
           "the moon is full when the wax is at the top, and new when it's at the foot (" + String (full->second) + " points of her are lit, and " + String (dark->second) + ")");
}

/** The light follows the hand, and with the pedal off the room comes to rest. */
void lightsOut()
{
    const juce::Rectangle<int> wall (150, 100, 60, 40), name (8, 8, 206, 36);
    const auto letters = [&] (const juce::Image& picture) { auto points = 0; eachPoint (picture, name, [&] (juce::Colour c, double) { points += c.getRed() > 240 && c.getGreen() > 225 ? 1 : 0; }); return points; };
    Panel panel (pedal);
    auto k = pedal.knobsOf ("Light it yourself");
    panel.set (k);
    panel.run (10, true);
    auto least = 1.0e9, most = 0.0;
    panel.run (36, true, [&] { const auto b = brightnessOf (panel.scenePicture (2.0f), wall); least = juce::jmin (least, b); most = juce::jmax (most, b); });
    check (most > 1.15 * least, "the room gets brighter with every strum (the wall goes from " + whole (least) + " to " + whole (most) + " of 255)");

    const auto playing = panel.scenePicture (2.0f);
    k[P::shake] = 1.0f;
    panel.set (k);
    panel.run (20, true);
    const auto shaken = panel.scenePicture (2.0f);
    k[P::shake] = 0.0f;
    panel.set (k);
    panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    panel.run (15, true);
    const auto off = panel.scenePicture (2.0f);
    panel.run (8, true);
    const auto later = panel.scenePicture (2.0f);
    const juce::Rectangle<int> all (4, 4, 628, 240);
    check (apart (off, later) <= 0.0 && brightnessOf (off, all) < 0.75 * brightnessOf (playing, all) && brightnessOf (off, all) > 15.0,
           "half a second after it's switched off the lamps are out and nothing moves, and the picture isn't blank (" + whole (brightnessOf (off, all)) + " of 255, and " + whole (brightnessOf (playing, all)) + " when it's on)");
    check (letters (playing) > 2000 && std::abs (letters (playing) - letters (shaken)) < 40 && std::abs (letters (playing) - letters (off)) < 120, "nothing ever gets in the way of the pedal's name (" + String (letters (playing)) + ", " + String (letters (shaken)) + " and "
                                                                                                                                                         + String (letters (off)) + " light points)");
}
} // namespace
} // namespace waxandwanetests

constexpr int waxAndWaneTestParts = 13;
/** part: 0 to waxAndWaneTestParts - 1, or -1 for all of them. */
static void waxAndWaneTests (int part)
{
    using namespace waxandwanetests;
    std::cout << "Wax & Wane\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page, 5.0e-6f, 0.001);
    if (part < 0 || part == 1) engineChecks (pedal, 0.5, 3.0);
    if (part < 0 || part == 2) panelChecks (pedal, 0.4);
    if (part < 0 || part == 3) classicCircuit();
    if (part < 0 || part == 4) passing();
    if (part < 0 || part == 5) threeWays();
    if (part < 0 || part == 6) hand();
    if (part < 0 || part == 7) takes();
    if (part < 0 || part == 8) sides();
    if (part < 0 || part == 9) shaking();
    if (part < 0 || part == 10) { resting(); work(); }
    if (part < 0 || part == 11) whatIsSeen();
    if (part < 0 || part == 12) lightsOut();
}
