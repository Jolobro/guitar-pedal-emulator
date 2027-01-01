// Heliopause tests. Included by EngineTests.cpp after OriginalsCommon.inc (run alone with --heliopause, or one part of it with --heliopause=2).

namespace heliopausetests
{
namespace
{
using namespace originals;
using P = pe::Heliopause;

// Every sound that the user kept, as knob positions, and what the listening page's engine makes of them.
// Both made by: jsc reference.js -- helio   (see Tools/Originals2/reference.js)
const std::vector<originals::Setting> settings {
    { "Saturn, 1980", { 0.432328433f, 0.664539814f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.75f, 1.0f, 0.683333337f, 0.0f, 1.0f } },
    { "In lock", { 0.546731114f, 0.445178151f, 1.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.699999988f, 1.0f, 0.677777767f, 0.0f, 1.0f } },
    { "Only the differences", { 0.495738655f, 0.255687714f, 0.0f, 0.219999999f, 0.0f, 0.5f, 0.25f, 0.419999987f, 1.0f, 0.791666687f, 1.0f, 1.0f } },
    { "Losing the signal", { 0.386515528f, 0.532184064f, 0.0f, 0.5f, 0.620000005f, 0.5f, 0.0f, 0.800000012f, 1.0f, 0.652777791f, 0.0f, 1.0f } },
    { "One bit", { 0.45010066f, 0.0f, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f, 0.600000024f, 1.0f, 0.600000024f, 0.0f, 1.0f } },
    { "Past the edge", { 0.803541362f, 0.213885739f, 0.0f, 0.200000003f, 0.0f, 0.5f, 0.5f, 0.550000012f, 0.620000005f, 0.602777779f, 0.0f, 1.0f } },
};
const std::vector<originals::Page> page { // left alone, then with the switch held for half a second
    { { 0.120735f, 0.120700f, { -0.000467f, -0.359435f, -0.100838f, -0.058605f, -0.036678f, 0.031255f, 0.037323f, -0.012723f } },
      { 0.111209f, 0.111009f, { -0.000467f, -0.359435f, -0.100838f, -0.058605f, 0.089887f, -0.121212f, 0.037323f, -0.012723f } } }, // Saturn, 1980
    { { 0.117725f, 0.118105f, { -0.003205f, -0.393814f, -0.092170f, -0.049873f, -0.036422f, 0.029169f, 0.043677f, -0.001226f } },
      { 0.108860f, 0.108363f, { -0.003205f, -0.393814f, -0.092170f, -0.049873f, 0.101249f, -0.163746f, 0.043677f, -0.001226f } } }, // In lock
    { { 0.184380f, 0.184045f, { 0.008295f, -0.591931f, -0.169675f, 0.005372f, 0.010580f, 0.033593f, 0.071510f, -0.081750f } },
      { 0.171981f, 0.171477f, { 0.008295f, -0.591931f, -0.169675f, 0.005372f, 0.161166f, -0.236916f, 0.051268f, -0.077876f } } }, // Only the differences
    { { 0.127782f, 0.124002f, { 0.040695f, -0.326820f, -0.137178f, -0.051370f, 0.107444f, 0.017615f, 0.168091f, 0.083010f } },
      { 0.109152f, 0.111507f, { 0.040695f, -0.326820f, -0.137178f, -0.051370f, 0.078113f, -0.174966f, 0.043870f, -0.016379f } } }, // Losing the signal
    { { 0.120245f, 0.120294f, { 0.000092f, -0.143100f, -0.148832f, -0.130950f, -0.125897f, 0.001299f, 0.114666f, 0.000000f } },
      { 0.115233f, 0.115204f, { 0.000092f, -0.143100f, -0.148832f, -0.130950f, 0.132555f, -0.131628f, 0.114666f, 0.000000f } } }, // One bit
    { { 0.148395f, 0.149677f, { 0.058180f, -0.421822f, -0.140874f, -0.028425f, -0.044863f, 0.070205f, 0.035647f, 0.044596f } },
      { 0.137230f, 0.137551f, { 0.058180f, -0.421822f, -0.140874f, -0.028425f, 0.017242f, -0.064239f, 0.035647f, -0.031428f } } }, // Past the edge
};
const Suspect pedal { "heliopause", &settings, P::stuck };

//==============================================================================
constexpr double turn = juce::MathConstants<double>::twoPi;
String whole (double v) { return String (juce::roundToInt (v)); }

/** Nothing but what one transmitter sends, as loud as it went in and with the biggest dish: so many bits a second, and so many for each dot. */
pe::KnobValues bare (double budget, double bits, std::initializer_list<std::pair<int, float>> others = {})
{
    auto k = defaultsFor (pedal.id);
    k[P::distance] = P::distanceKnob (budget);
    k[P::shades] = P::shadesKnob (bits);
    for (const int zero : { (int) P::lock, (int) P::noise, (int) P::lines, (int) P::reply, (int) P::send, (int) P::link, (int) P::stuck })
        k[(size_t) zero] = 0.0f;
    k[P::dish] = k[P::mix] = 1.0f;
    k[P::volume] = 24.0f / 36.0f; // 0 dB
    for (const auto& [knob, place] : others)
        k[(size_t) knob] = place;
    return k;
}
/** Where Line is for so many dots, at so many in a second. */
float lineFor (int dots, double perSecond) { return (float) (std::log (dots / perSecond / 0.011) / std::log (62.0)); }

using Wave = std::function<double (double seconds)>;
Sound wave (const Wave& left, double seconds, double rate = 44100.0, const Wave& right = {})
{
    Sound b (2, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        b.setSample (0, i, (float) left (i / rate));
        b.setSample (1, i, right ? (float) right (i / rate) : b.getSample (0, i));
    }
    return b;
}
/** A steady note with a few overtones. */
Wave note (double hz) { return [hz] (double t) { auto v = 0.0; for (int h = 1; h <= 5; ++h) v += std::sin (turn * h * hz * t + 0.7 * h * h) / h; return 0.16 * v * juce::jmin (1.0, 300.0 * t); }; }
/** One chord that's struck once and rings for a long time, and never comes back to where it was. */
double ringing (double t)
{
    auto v = 0.0;
    for (const double hz : { 98.3, 147.1, 196.7, 247.9, 331.3 })
        for (int h = 1; h <= 4; ++h)
            v += std::sin (turn * h * hz * t + h) / h;
    return 0.1 * v * std::exp (-0.25 * t) * juce::jmin (1.0, 800.0 * t);
}

/** Plays it, and keeps every dot that the panel gets to see. (When there are fewer than 6000 in a second that's all of them.) */
struct Sent { Sound sound; std::vector<P::Dot> dots; };
Sent send (const Sound& x, const KnobsAt& knobs, double rate = 44100.0, int block = 64)
{
    Sent s;
    auto p = pedal.make();
    pe::original::Stream<1024>::Reader reader;
    const auto read = [&] { reader.read ([&] (int i) { return p->light (i); }, P::dots, false, [&] (float v) { s.dots.push_back (P::Dot::unpacked (v)); }); };
    read();
    s.sound = through (*p, x, knobs, rate, block, [&] (int) { read(); });
    return s;
}
Sent send (const Sound& x, const pe::KnobValues& k, double rate = 44100.0) { return send (x, [&] (int) { return k; }, rate); }

/** Which tones there are in a second and a half of sound at 44.1 kHz. */
class Spectrum
{
public:
    explicit Spectrum (const std::function<double (int)>& sample)
    {
        constexpr int order = 16, size = 1 << order;
        std::vector<float> data (2 * (size_t) size);
        auto energy = 0.0;
        for (int i = 0; i < size; ++i)
        {
            const auto a = turn * i / size, window = 0.35875 - 0.48829 * std::cos (a) + 0.14128 * std::cos (2.0 * a) - 0.01168 * std::cos (3.0 * a);
            data[(size_t) i] = (float) (sample (i) * window);
            energy += window * window;
        }
        juce::dsp::FFT (order).performFrequencyOnlyForwardTransform (data.data());
        for (int i = 0; i < size / 2; ++i)
            power.push_back (4.0 * juce::square ((double) data[(size_t) i]) / (size * energy));
        step = 44100.0 / size;
    }
    /** One side from the first second on, or half the sum of both. */
    static Spectrum ofSide (const Sound& b, int ch) { return Spectrum ([&] (int i) { return (double) b.getSample (ch, 44100 + i); }); }
    static Spectrum ofSum (const Sound& b) { return Spectrum ([&] (int i) { return 0.5 * ((double) b.getSample (0, 44100 + i) + b.getSample (1, 44100 + i)); }); }

    /** How strong a tone is, in dB (0: a sine wave up to 1). */
    double tone (double hz) const { return dB (std::sqrt (sum (juce::roundToInt (hz / step) - 4, juce::roundToInt (hz / step) + 4))); }
    /** The strongest tone that isn't on a multiple of `grid`, up to 20 kHz. */
    double strangest (double grid) const
    {
        auto most = -200.0;
        for (int i = 60; i * step < 20000.0; ++i)
            if (const auto off = std::abs (i * step - grid * std::round (i * step / grid)); off > 9.0 * step)
                most = juce::jmax (most, dB (std::sqrt (sum (i - 4, i + 4))));
        return most;
    }
    /** Everything up to 6 kHz that isn't within 5 cents (and 3 Hz) of a multiple of `grid`, against everything there is there, in dB. */
    double besides (double grid) const
    {
        auto off = 0.0, all = 0.0;
        for (int i = 30; i * step < 6000.0; ++i)
        {
            all += power[(size_t) i];
            if (std::abs (i * step - grid * std::round (i * step / grid)) > 3.0 + 0.0029 * i * step)
                off += power[(size_t) i];
        }
        return 10.0 * std::log10 (juce::jmax (1.0e-20, off) / juce::jmax (1.0e-20, all));
    }

private:
    double sum (int from, int to) const
    {
        auto s = 0.0;
        for (int i = juce::jmax (0, from); i <= juce::jmin ((int) power.size() - 1, to); ++i)
            s += power[(size_t) i];
        return s;
    }
    std::vector<double> power;
    double step = 1.0;
};

/** How alike two pieces of a sound are: 1 is the same, 0 is nothing to do with each other. */
double alike (const Sound& b, int ch, int a, int c, int length)
{
    auto ac = 0.0, aa = 0.0, cc = 0.0;
    for (int i = 0; i < length; ++i)
    {
        const auto x = (double) b.getSample (ch, a + i), y = (double) b.getSample (ch, c + i);
        ac += x * y;
        aa += x * x;
        cc += y * y;
    }
    return ac / std::sqrt (juce::jmax (1.0e-20, aa * cc));
}

//==============================================================================
/** What the bits are spent on. */
void dotsAndShades()
{
    // 1000 Hz, measured 5600 times a second: the false notes are at 5600 - 1000 and 5600 + 1000
    const auto thousand = wave ([] (double t) { return 0.3 * std::sin (turn * 1000.0 * t); }, 2.6);
    {
        const auto s = Spectrum::ofSide (through (pedal, thousand, bare (5600.0 * 8.0, 8.0)), 0);
        const auto guitar = s.tone (1000.0), low = s.tone (4600.0), high = s.tone (6600.0), strange = s.strangest (200.0);
        check (low > guitar - 16.0 && low < guitar - 10.0 && high > guitar - 20.0 && high < guitar - 13.0 && strange < guitar - 40.0,
               "1000 Hz in 5600 dots a second gives false notes at 4600 and 6600 Hz (" + String (low - guitar, 1) + " and " + String (high - guitar, 1) + " dB), and nothing that the dots don't explain is louder than " + whole (strange - guitar) + " dB");
    }
    {
        const auto y = through (pedal, thousand, bare (5600.0 * 10.0, 10.0, { { P::link, 1.0f } }));
        const auto left = Spectrum::ofSide (y, 0), right = Spectrum::ofSide (y, 1), both = Spectrum::ofSum (y);
        const auto gone = juce::jmin (left.tone (4600.0) - both.tone (4600.0), left.tone (6600.0) - both.tone (6600.0));
        check (gone > 40.0 && std::abs (left.tone (4600.0) - right.tone (4600.0)) < 0.5 && std::abs (both.tone (1000.0) - left.tone (1000.0)) < 0.1,
               "with two transmitters each side has them as loud, but in the sum of both they're " + whole (gone) + " dB softer, and the guitar isn't (" + String (both.tone (1000.0) - left.tone (1000.0), 2) + " dB)");
    }

    // dots times bits
    {
        String counted;
        auto off = 0.0;
        for (const double rate : { 44100.0, 96000.0 })
            for (const auto& [budget, bits] : { std::pair { 44800.0, 8.0 }, { 21600.0, 5.0 }, { 8000.0, 2.6 }, { 4200.0, 2.6 }, { 1500.0, 1.0 }, { 4000.0, 11.0 } })
            {
                const auto dots = (double) send (wave (ringing, 4.0, rate), bare (budget, bits), rate).dots.size() / 4.0;
                off = juce::jmax (off, std::abs (dots * bits / budget - 1.0));
                if (rate < 50000.0)
                    counted << (counted.isEmpty() ? "" : ", ") << whole (dots) << " x " << String (bits, 1) << " = " << whole (dots * bits);
            }
        check (off < 0.002, "dots a second times bits is what Distance says: " + counted + " (within " + String (100.0 * off, 2) + "%, at 96 kHz too)");

        // and further in, where there are more of them than the panel gets: by the false note of a 1000 Hz tone
        bool isThere = true;
        for (const auto& [budget, bits] : { std::pair { 115200.0, 8.0 }, { 90000.0, 5.0 }, { 60000.0, 6.0 } })
        {
            const auto s = Spectrum::ofSide (through (pedal, thousand, bare (budget, bits)), 0);
            isThere = isThere && s.tone (budget / bits - 1000.0) > s.tone (1000.0) - 32.0 && s.tone (budget / bits - 1000.0) > s.tone (budget / bits - 1037.0) + 30.0;
        }
        check (isThere, "also at 14400, 18000 and 10000 dots a second: the false notes are where they have to be");
        const auto least = (double) send (wave (ringing, 2.0), bare (1200.0, 12.0)).dots.size() / 2.0;
        check (std::abs (least - 180.0) <= 1.0, "there are never fewer than 180 dots a second (" + whole (least) + ")");
    }

    // shades
    {
        // up and down, twice a second; and at the end two jumps, because the highest steps are kept for those
        const auto slow = wave ([] (double t) { const auto p = 2.0 * t - std::floor (2.0 * t); return t < 4.0 ? 0.5 * (4.0 * std::abs (p - 0.5) - 1.0) : t < 4.1 ? 0.7 : -0.95; }, 4.2);
        String counted;
        bool fine = true;
        for (const double bits : { 1.0, 2.0, 3.0, 4.0, 5.0 })
        {
            std::vector<float> levels;
            const auto sent = send (slow, bare (2500.0 * bits, bits)).dots;
            for (const auto& dot : sent)
                if (std::none_of (levels.begin(), levels.end(), [&] (float v) { return std::abs (v - dot.size) < 1.0e-4f; }))
                    levels.push_back (dot.size);
            fine = fine && levels.size() == (size_t) (1 << (int) bits) + 1;
            counted << (counted.isEmpty() ? "" : ", ") << (int) levels.size();
        }
        check (fine, "a slow ramp comes out in " + counted + " steps with 1, 2, 3, 4 and 5 bits for each dot");
    }

    // what the panel is told is what one hears: each dot, times full scale
    {
        auto p = pedal.make();
        pe::original::Stream<1024>::Reader reader;
        const auto k = bare (1000.0 * 6.0, 6.0); // 44 samples to a dot
        auto off = 0.0, most = 0.0;
        P::Dot newest;
        Sound heard = wave (ringing, 2.0);
        p->prepare (44100.0, 1, 2);
        int since = 0;
        for (int i = 0; i < heard.getNumSamples(); ++i)
        {
            p->process (juce::dsp::AudioBlock<float> (heard).getSubBlock ((size_t) i, 1), k);
            ++since;
            reader.read ([&] (int l) { return p->light (l); }, P::dots, false, [&] (float v) { newest = P::Dot::unpacked (v); since = 0; });
            if (since == 30 && i > 4410)
            {
                off = juce::jmax (off, std::abs (newest.size * 1.12 * p->light (P::fullScale) - (double) heard.getSample (0, i)));
                most = juce::jmax (most, (double) std::abs (heard.getSample (0, i)));
            }
        }
        check (off < 0.02 * most && most > 0.1, "the dots in the picture are the ones one hears (within " + String (100.0 * off / most, 1) + "%)");
    }
}

//==============================================================================
void inLock()
{
    String with, without;
    auto worst = -200.0, loosest = 0.0; // with Lock, and without
    for (const double hz : { 110.0, 146.83, 185.0, 220.0, 277.18, 329.63, 440.0 })
    {
        const auto x = wave (note (hz), 2.6);
        const auto strange = [&] (float lock) { return Spectrum::ofSide (through (pedal, x, bare (43200.0, 10.0, { { P::lock, lock } })), 0).besides (hz); }; // (many shades: coarse ones make a noise of their own)
        const auto locked = strange (1.0f), loose = strange (0.0f);
        worst = juce::jmax (worst, locked);
        loosest = juce::jmin (loosest, loose);
        with << (with.isEmpty() ? "" : ", ") << whole (locked);
        without << (without.isEmpty() ? "" : ", ") << whole (loose);
    }
    check (worst < -40.0 && loosest > -25.0, "Lock at 10: for notes from 110 to 440 Hz, what doesn't belong to the note is at " + with + " dB; at 0 it's " + without);

    // the dots go by the note, and not too far from what Distance and Shades say
    String counted;
    bool fine = true;
    for (const double hz : { 110.0, 220.0, 440.0 })
    {
        const auto x = wave (note (hz), 3.0);
        const auto sent = send (x, bare (21600.0, 5.0, { { P::lock, 1.0f } })).dots.size(), early = send (wave (note (hz), 1.0), bare (21600.0, 5.0, { { P::lock, 1.0f } })).dots.size();
        const auto each = (double) (sent - early) / 2.0 / hz;
        fine = fine && std::abs (each - std::round (each)) < 0.02 && std::abs (each * hz / 4320.0 - 1.0) < 0.06;
        counted << (counted.isEmpty() ? "" : ", ") << String (each, 2);
    }
    check (fine, "there's a whole number of dots to each wave of 110, 220 and 440 Hz: " + counted);

    // at another sample rate the ear hears the same
    const auto high = (double) send (wave (note (220.0), 3.0, 96000.0), bare (21600.0, 5.0, { { P::lock, 1.0f } }), 96000.0).dots.size(), usual = (double) send (wave (note (220.0), 3.0), bare (21600.0, 5.0, { { P::lock, 1.0f } })).dots.size();
    check (std::abs (high / usual - 1.0) < 0.002, "and as many at 96 kHz as at 44.1 (" + whole (high / 3.0) + " and " + whole (usual / 3.0) + " a second)");
}

//==============================================================================
/** Static, Dropouts, and what a wrong bit does to Differences. */
void mistakes()
{
    const auto x = wave (ringing, 6.0);
    const auto wrongOnes = [] (const std::vector<P::Dot>& dots) { return (int) std::count_if (dots.begin(), dots.end(), [] (const P::Dot& d) { return d.isWrong; }); };
    {
        String counted;
        int before = -1;
        bool grows = true;
        for (const float noise : { 0.0f, 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
        {
            const auto wrong = wrongOnes (send (x, bare (30000.0, 6.0, { { P::noise, noise } })).dots);
            grows = grows && (before < 0 ? wrong == 0 : wrong > before);
            before = wrong;
            counted << (counted.isEmpty() ? "" : ", ") << wrong;
        }
        check (grows && before > 500, "of 30000 dots, " + counted + " have a wrong bit with Static at 0, 2, 4, 6, 8 and 10");
    }

    // A line of 200 dots, and eight samples to a dot, so that a line that's repeated falls on the same samples
    static constexpr double perSecond = 44100.0 / 8.0;
    static constexpr int lineDots = 200;
    const auto line = lineFor (lineDots, perSecond);
    const auto with = [&] (std::initializer_list<std::pair<int, float>> others) { auto k = bare (perSecond * 6.0, 6.0, others); k[P::line] = line; return k; };
    int start = -1; // where one of the lines begins
    {
        const auto s = send (x, with ({ { P::lines, 0.7f } }), 44100.0);
        int lost = 0, changes = 0;
        bool isEven = true, isSame = true;
        auto other = 1.0f; // the least that a line that isn't lost differs from the one before
        auto apart = 0.0f;
        const auto soundOf = [&] (int dot, int i) { return s.sound.getSample (0, 8 * (dot + 1) + i); };
        for (int d = lineDots + 1; d < (int) s.dots.size() - 2; ++d)
        {
            if (s.dots[(size_t) d].isLost != s.dots[(size_t) d - 1].isLost)
            {
                if (start < 0)
                    start = d;
                isEven = isEven && (d - start) % lineDots == 0;
                ++changes;
            }
            if (s.dots[(size_t) d].isLost)
            {
                ++lost;
                for (int i = 4; i < 7; ++i) // (the antenna has settled by then)
                    apart = juce::jmax (apart, std::abs (soundOf (d, i) - soundOf (d - lineDots, i)));
            }
        }
        isSame = apart < 2.0e-3f;
        for (int from = start; from + lineDots < (int) s.dots.size() - 2; from += lineDots)
            if (! s.dots[(size_t) from].isLost)
            {
                auto most = 0.0f;
                for (int d = from; d < from + lineDots; ++d)
                    most = juce::jmax (most, std::abs (soundOf (d, 4) - soundOf (d - lineDots, 4)));
                other = juce::jmin (other, most);
            }
        check (changes > 20 && isEven && lost % lineDots == 0, "Dropouts at 7: " + String (lost / lineDots) + " of " + String ((int) s.dots.size() / lineDots) + " lines get lost, always whole ones, as long as Line says");
        check (isSame && other > 0.02f, "and a lost line is the one before it over again (at most " + String (apart, 5) + " off; any other line differs by " + String (other, 2) + " or more)");
    }
    {
        const auto strums = chords (20.0);
        const auto s = send (strums, with ({ { P::lines, 1.0f } }));
        int late = 0, lost = 0;
        for (const auto& d : s.dots)
            lost += d.isLost ? 1 : 0;
        for (int strum = 1; strum < 40; ++strum)
        {
            auto d = (size_t) (strum * 0.5 * perSecond) + 1;
            const auto soonest = d;
            while (d < s.dots.size() && s.dots[d].isLost)
                ++d;
            bool isWhole = d - soonest < 80; // (the ear takes up to 13 ms to hear it)
            for (int i = 0; i < lineDots - 80; ++i)
                isWhole = isWhole && ! s.dots[d + (size_t) i].isLost;
            late += isWhole ? 0 : 1;
        }
        check (late == 0 && lost > (int) s.dots.size() / 2, "with Dropouts at 10 " + whole (100.0 * lost / (double) s.dots.size()) + "% gets lost, but never the first line of a strum (" + String (late) + " of 39)");
    }

    // One wrong bit, against the same playing without any
    for (const bool differences : { false, true })
    {
        const auto send1 = differences ? 1.0f : 0.0f;
        const auto clean = send (x, with ({ { P::send, send1 } })).dots, noisy = send (x, with ({ { P::send, send1 }, { P::noise, 0.45f } })).dots;
        int wrong = 0, spoilt = 0, before = 0, untouched = 0, notCopies = 0;
        auto jump = 0.0, soon = 0.0;
        for (int from = start; from + lineDots <= (int) juce::jmin (clean.size(), noisy.size()); from += lineDots)
        {
            int first = -1;
            for (int d = from; d < from + lineDots; ++d)
            {
                const auto apart = std::abs (clean[(size_t) d].size - noisy[(size_t) d].size);
                if (noisy[(size_t) d].isWrong)
                {
                    ++wrong;
                    first = first < 0 ? d : first;
                    jump += apart;
                    soon += d + 4 < from + lineDots ? std::abs (clean[(size_t) d + 4].size - noisy[(size_t) d + 4].size) : 0.0f;
                }
                else if (apart > 1.0e-5f)
                    ++(first < 0 ? before : spoilt);
            }
            if (first < 0)
                ++untouched;
        }
        notCopies = before;
        if (! differences)
            check (wrong > 100 && spoilt == 0 && notCopies == 0, "every dot by itself: " + String (wrong) + " wrong bits spoil " + String (wrong) + " dots and no others");
        else
            check (wrong > 100 && untouched > 10 && spoilt > 0 && notCopies == 0 && soon < 0.35 * jump,
                   "with Differences a wrong bit is soon put right: four dots later " + whole (100.0 * soon / jump) + "% of it is left, and at the end of its line nothing (" + String (untouched) + " lines without one are untouched)");
    }
}

//==============================================================================
/** What Earth sends back, and the line that goes round. */
void roundTrips()
{
    String times;
    auto off = 0.0;
    bool softer = true;
    for (const double rate : { 44100.0, 96000.0 })
        for (const auto& [budget, bits] : { std::pair { 115200.0, 8.0 }, { 44800.0, 7.0 }, { 8000.0, 4.0 } })
        {
            const auto k = bare (budget, bits, { { P::reply, 0.6f } });
            const auto wait = 0.055 + 0.86 * std::pow ((double) k[P::distance], 1.25);
            const auto y = through (pedal, wave ([] (double t) { return t < 0.03 ? 0.4 * std::sin (turn * 500.0 * t) : 0.0; }, 0.1 + 4.5 * wait, rate), k, rate);
            auto before = 1.0;
            for (int trip = 1; trip <= 4; ++trip)
            {
                const auto due = trip * wait;
                auto came = 0.0;
                for (int i = (int) ((due - 0.02) * rate); i < (int) ((due + 0.03) * rate); ++i)
                    if (std::abs (y.getSample (0, i)) > 0.02f * (float) std::pow (0.5, trip - 1))
                    {
                        came = i / rate;
                        break;
                    }
                off = juce::jmax (off, std::abs (came - due));
                const auto level = rmsFrom (y, 0, due, due + 0.03, rate);
                softer = softer && level < 0.75 * before && level > 0.0;
                before = level;
            }
            if (rate < 50000.0)
                times << (times.isEmpty() ? "" : ", ") << whole (1000.0 * wait);
        }
    check (off < 0.004 && softer, "the replies from Jupiter, Saturn and Pluto take " + times + " ms, trip after trip (within " + String (1000.0 * off, 1) + " ms), each softer than the last, at 96 kHz too");

    // and then it's quiet: nothing at all
    String ends;
    bool quiet = true;
    for (size_t i = 0; i < settings.size(); ++i)
    {
        auto k = pedal.knobs (i);
        if (i == 0)
            k[P::reply] = 1.0f; // (as long as it gets)
        const auto y = through (pedal, andThenNothing (chords (1.0), i == 0 ? 60.0 : 12.0), k);
        int last = y.getNumSamples() - 1;
        while (last > 0 && std::abs (y.getSample (0, last)) + std::abs (y.getSample (1, last)) <= 0.0f)
            --last;
        quiet = quiet && last < y.getNumSamples() - 4410;
        ends << (ends.isEmpty() ? "" : ", ") << String (last / 44100.0 - 1.0, 1);
    }
    check (quiet, "when the guitar stops everything ends in silence: after " + ends + " s there's nothing at all (the first with Reply at 10)");

    // Stuck
    const auto x = wave (ringing, 7.0);
    String lengths, later;
    bool same = true, worn = true, right = true, letsGo = true;
    for (const double rate : { 44100.0, 192000.0 })
        for (const float line : { 0.25f, 0.5f, 1.0f })
        {
            if (rate > 50000.0 && line < 1.0f)
                continue; // (there it's about the longest one, with the most dots there can be)
            const auto k = rate > 50000.0 ? bare (705600.0, 1.5, { { P::line, line } }) : bare (44800.0, 7.0, { { P::line, line } });
            const int press = (int) (1.5 * rate), release = (int) ((line < 1.0f ? 5.5 : 4.9) * rate);
            const auto input = rate > 50000.0 ? wave (ringing, 7.0, rate) : x;
            const auto y = through (*pedal.make(), input, [&] (int s) { auto now = k; now[P::stuck] = s >= press && s < release ? 1.0f : 0.0f; return now; }, rate, 64);
            const int length = (int) std::lround (P::lineSeconds (line) * rate);
            const int began = press + (int) (0.002 * rate), piece = length - (int) (0.004 * rate);

            // the length that fits best: each time round against the next
            auto best = 0.0;
            int fits = 0;
            for (int l = length - (int) (0.02 * length) - 3; l <= length + (int) (0.02 * length) + 3; l += rate > 50000.0 ? 7 : 1)
                if (const auto v = alike (y, 0, began, began + l, piece); v > best)
                {
                    best = v;
                    fits = l;
                }
            right = right && std::abs (fits - length) <= (int) (0.0006 * rate);
            const auto first = alike (y, 0, began, press - length + (began - press), piece);
            same = same && first > 0.95;
            lengths << (lengths.isEmpty() ? "" : ", ") << whole (1000.0 * fits / rate) << " ms (" << String (first, 3) << " alike)";
            if (line < 0.6f)
            {
                // (so many dots are hardly ever a whole number of samples, so each time round is looked for where it has to be by then)
                const auto perSecond = 44800.0 / 7.0, exact = std::round (P::lineSeconds (line) * perSecond) / perSecond * rate;
                const auto after = [&] (int rounds)
                {
                    auto most = 0.0;
                    for (int at = (int) std::floor (rounds * exact) - 1; at <= (int) std::floor (rounds * exact) + 2; ++at)
                        most = juce::jmax (most, alike (y, 0, began, began + at, piece));
                    return most;
                };
                const auto once = after (1), soon = after (10), old = after (40);
                worn = worn && once > 0.95 && soon < once - 0.02 && old < soon - 0.02;
                later << (later.isEmpty() ? "" : "; ") << String (once, 3) << ", " << String (soon, 3) << " and " << String (old, 3);
            }
            // and afterwards it's just as if nothing had happened
            const auto never = through (pedal, input, k, rate, 64);
            auto apart = 0.0f;
            for (int i = release + (int) (0.01 * rate); i < y.getNumSamples(); ++i)
                apart = juce::jmax (apart, std::abs (y.getSample (0, i) - never.getSample (0, i)));
            letsGo = letsGo && apart < 1.0e-6f && never.getMagnitude (release, 4410) > 0.02f;
        }
    check (right && same, "Stuck goes round with the line just before it, as long as Line says: " + lengths + "; the last at 192 kHz");
    check (worn, "every time a little more of it is gone: after 1, 10 and 40 times round it's " + later + " alike (Line at 31 and at 87 ms)");
    check (letsGo, "and when it's let go it goes on as if nothing had happened");
}

//==============================================================================
/** Left and right, and everything switched about. */
void bothSides()
{
    // a guitar on one side
    {
        auto leftOnly = chords (3.0);
        leftOnly.clear (1, 0, leftOnly.getNumSamples());
        String names;
        auto loudest = -200.0;
        for (const float transmitters : { 0.0f, 1.0f })
            for (size_t i = 0; i < settings.size(); ++i)
            {
                auto k = pedal.knobs (i);
                k[P::mix] = 1.0f;
                k[P::reply] = k[P::noise] = 0.0f;
                k[P::link] = transmitters;
                const auto y = through (pedal, leftOnly, k);
                loudest = juce::jmax (loudest, dB (rmsFrom (y, 1, 0.1, 3.0), rmsFrom (y, 0, 0.1, 3.0)));
            }
        check (loudest < -100.0, "a guitar on the left alone stays on the left, in all six sounds, with one transmitter and with two (right against left: " + whole (loudest) + " dB)");
        auto k = pedal.knobs (5);
        k[P::mix] = 1.0f;
        const auto y = through (pedal, leftOnly, k);
        check (dB (rmsFrom (y, 1, 0.1, 3.0), rmsFrom (y, 0, 0.1, 3.0)) > -25.0, "only the reply is for both (" + whole (dB (rmsFrom (y, 1, 0.1, 3.0), rmsFrom (y, 0, 0.1, 3.0))) + " dB in Past the edge)");
    }

    // With one transmitter both sides have the same clock and lose the same lines: turned upside down on the right, it comes out upside down
    {
        auto mirrored = chords (4.0);
        mirrored.applyGain (1, 0, mirrored.getNumSamples(), -1.0f);
        const auto apart = [&] (float transmitters)
        {
            auto k = bare (30000.0, 6.0, { { P::lines, 0.7f }, { P::link, transmitters } });
            const auto y = through (pedal, mirrored, k);
            auto sum = 0.0;
            for (int i = 0; i < y.getNumSamples(); ++i)
                sum += juce::square ((double) y.getSample (0, i) + y.getSample (1, i));
            return dB (std::sqrt (sum / y.getNumSamples()), rmsFrom (y, 0, 0.0, 4.0));
        };
        const auto one = apart (0.0f), two = apart (1.0f);
        check (one < -100.0 && two > -20.0, "one transmitter gives both sides the same dots and the same gaps (" + whole (one) + " dB apart), two give each its own (" + whole (two) + ")");
    }
    // each side goes round with its own line
    {
        const auto x = wave (note (196.0), 3.0, 44100.0, note (311.13));
        bool own = true;
        for (const float transmitters : { 0.0f, 1.0f })
        {
            const auto y = through (*pedal.make(), x, [&] (int s) { return bare (44800.0, 7.0, { { P::link, transmitters }, { P::stuck, s >= 44100 ? 1.0f : 0.0f } }); }, 44100.0, 64);
            const auto left = Spectrum::ofSide (y, 0), right = Spectrum::ofSide (y, 1);
            own = own && left.tone (196.0) > left.tone (311.13) + 20.0 && right.tone (311.13) > right.tone (196.0) + 20.0;
        }
        check (own, "Stuck goes round with the left guitar's line on the left and the right one's on the right");
    }

    // nothing makes a spike, whatever is switched and however often
    {
        const auto x = chords (4.0);
        const auto loud = x.getMagnitude (0, x.getNumSamples());
        juce::Random dice (5);
        auto most = 0.0f, mostStuck = 0.0f;
        for (int run = 0; run < 24; ++run)
        {
            auto k = pedal.knobs ((size_t) run % settings.size());
            k[P::mix] = 1.0f;
            k[P::volume] = 24.0f / 36.0f;
            k[P::reply] = 0.0f;
            const int every = 1 + dice.nextInt (400);
            const auto y = through (*pedal.make(), x, [&, next = 0] (int s) mutable
            {
                if (s >= next)
                {
                    next = s + 1 + dice.nextInt (2 * every);
                    static constexpr int switches[] { P::link, P::link, P::send, P::distance, P::shades, P::line, P::lock, P::stuck };
                    const auto which = (size_t) switches[dice.nextInt (run < 6 ? 2 : run < 18 ? 7 : 8)];
                    k[which] = which == P::distance || which == P::shades || which == P::line ? dice.nextFloat() : k[which] > 0.5f ? 0.0f : 1.0f;
                }
                return k;
            }, run % 2 == 0 ? 44100.0 : 96000.0, 16);
            (run < 18 ? most : mostStuck) = juce::jmax (run < 18 ? most : mostStuck, y.getMagnitude (0, y.getNumSamples()));
        }
        check (most < 1.75f * loud && most > loud && mostStuck < 1.05f, "switching Transmitters and everything else thousands of times while playing never makes a spike (at most " + String (most / loud, 2)
                                                                           + " times as high as the guitar; with Stuck, whose line gets broken, " + String (mostStuck, 2) + " of full scale)");
    }

    // a knob that an LFO moves eight times a second keeps its depth
    {
        const auto swing = [] (bool isLfo)
        {
            auto p = pedal.make();
            p->setMoving (isLfo ? std::uint64_t (1) << P::distance : 0);
            auto low = 1.0e9f, high = 0.0f;
            through (*p, chords (2.0), [] (int s) { return bare (30000.0, 6.0, { { P::distance, 0.5f + 0.1f * (float) std::sin (turn * 8.0 * s / 44100.0) } }); }, 44100.0, 64, [&] (int end)
            {
                if (end > 44100)
                {
                    low = juce::jmin (low, p->light (P::dotRate));
                    high = juce::jmax (high, p->light (P::dotRate));
                }
            });
            return std::log (high / low) / std::log (P::budgetOf (0.4) / P::budgetOf (0.6));
        };
        const auto lfo = swing (true), hand = swing (false);
        check (lfo > 0.93 && hand < 0.7, "an LFO on Distance moves the dots all the way (" + whole (100.0 * lfo) + "% of it; without knowing about the LFO it would be " + whole (100.0 * hand) + ")");
    }
    check (P().latencySamples() == 1, "the host is told of the one sample that rounding off the dots takes");
}

//==============================================================================
// The photograph is made of the sound. (Places are the picture's own, at its real size.)

/** A panel that's watched while something plays. */
struct Watched
{
    Watched() { panel.sceneHeight = 248; }
    /** Goes on for some pictures (54 fill the whole photograph), and then looks at the scene, at twice its size. */
    juce::Image after (int pictures, const Wave& w)
    {
        panel.run (pictures, false, [&]
        {
            juce::MidiBuffer midi;
            for (int block = 0; block < 3; ++block)
            {
                Sound b (2, 512);
                for (int i = 0; i < 512; ++i, ++panel.position)
                    for (int ch = 0; ch < 2; ++ch)
                        b.setSample (ch, i, (float) w (panel.position / 48000.0));
                panel.p.processBlock (b, midi);
            }
        });
        return panel.pedal().createComponentSnapshot ({ pe::livingSceneAt, pe::livingSceneAt, pe::livingSceneWidth, 248 }, true, 2.0f).convertedToFormat (juce::Image::RGB);
    }
    juce::Image after (const pe::KnobValues& k, int pictures, const Wave& w)
    {
        panel.set (k);
        return after (pictures, w);
    }
    Panel panel { pedal };
};
const Wave strumming = [] (double t) { return 1.6 * ringing (std::fmod (t, 0.8)); }, nobody = [] (double) { return 0.0; };

/** A point of the photograph: so many points across, and a line from 0 to 97. */
juce::Colour photo (const juce::Image& i, double across, int line) { return i.getPixelAt (juce::roundToInt (2.0 * (421.0 + across)), 2 * 33 + 4 * line + 2); }
bool isAlike (juce::Colour a, juce::Colour b) { return std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue()) < 6; }
/** How many points of it, two apart, are something. */
int countIn (const juce::Image& i, const std::function<bool (juce::Colour)>& isIt)
{
    int n = 0;
    for (int line = 0; line < 98; ++line)
        for (double x = 1.0; x < 196.0; x += 2.0)
            n += isIt (photo (i, x, line)) ? 1 : 0;
    return n;
}
int redSpecks (const juce::Image& i) { return countIn (i, [] (juce::Colour c) { return c.getRed() > 245 && std::abs (c.getGreen() - 106) < 8 && std::abs (c.getBlue() - 61) < 8; }); }
int colourful (const juce::Image& i) { return countIn (i, [] (juce::Colour c) { return juce::jmax (c.getRed(), c.getGreen(), c.getBlue()) - juce::jmin (c.getRed(), c.getGreen(), c.getBlue()) > 12; }); }
/** How much each line differs from the one above, on average. */
double stripes (const juce::Image& i)
{
    auto sum = 0.0;
    for (int line = 1; line < 98; ++line)
        for (double x = 1.0; x < 196.0; x += 2.0)
            sum += std::abs ((int) photo (i, x, line).getGreen() - (int) photo (i, x, line - 1).getGreen()) / (97.0 * 98.0);
    return sum;
}
/** How many lines are the one above over again. */
int repeats (const juce::Image& i)
{
    int n = 0;
    for (int line = 1; line < 98; ++line)
    {
        bool isSame = true;
        for (double x = 1.0; x < 196.0 && isSame; x += 1.0)
            isSame = isAlike (photo (i, x, line), photo (i, x, line - 1));
        n += isSame ? 1 : 0;
    }
    return n;
}
/** Which points of an area are as bright as writing. */
std::vector<bool> writing (const juce::Image& i, juce::Rectangle<int> area)
{
    std::vector<bool> lit;
    for (int y = 2 * area.getY(); y < 2 * area.getBottom(); ++y)
        for (int x = 2 * area.getX(); x < 2 * area.getRight(); ++x)
            lit.push_back (i.getPixelAt (x, y).getPerceivedBrightness() > 0.7f);
    return lit;
}

void whatIsSeen()
{
    Watched w;
    String counted;
    bool fine = true;
    for (const auto& [budget, bits, dots] : { std::tuple { 20000.0, 10.0, 35 }, { 9000.0, 10.0, 16 }, { 40000.0, 10.0, 70 } })
    {
        const auto i = w.after (bare (budget, bits), 54, strumming);
        int edges = 0;
        for (int n = 1; n < 196 * 2; ++n) // where the colour changes in many lines, one dot ends and the next begins
        {
            int changes = 0;
            for (int line = 0; line < 98; line += 3)
                changes += isAlike (photo (i, 0.5 * n, line), photo (i, 0.5 * n - 0.5, line)) ? 0 : 1;
            edges += changes > 8 ? 1 : 0;
        }
        fine = fine && std::abs (edges + 1 - dots) <= 1;
        counted << (counted.isEmpty() ? "" : ", ") << edges + 1;
    }
    check (fine, "with 2000, 900 and 4000 dots a second the photograph is " + counted + " dots wide");

    const auto middleOf = [] (const juce::Image& i) // its colour in the middle
    {
        std::array<double, 3> sum {};
        for (int line = 30; line < 68; ++line)
            for (int x = 60; x < 136; ++x)
            {
                const auto c = photo (i, x, line);
                sum[0] += c.getRed() / 2888.0;
                sum[1] += c.getGreen() / 2888.0;
                sum[2] += c.getBlue() / 2888.0;
            }
        return sum;
    };
    const auto mars = middleOf (w.after (bare (200000.0, 8.0), 54, strumming)), neptune = middleOf (w.after (bare (20000.0, 5.0), 54, strumming));
    check (mars[0] > 1.8 * mars[2] && neptune[2] > 1.8 * neptune[0], "Mars is red (" + whole (mars[0]) + ", " + whole (mars[1]) + ", " + whole (mars[2]) + ") and Neptune is blue (" + whole (neptune[0]) + ", " + whole (neptune[1]) + ", " + whole (neptune[2]) + ")");
}

void whatGoesWrong()
{
    Watched w;
    const auto quiet = w.after (bare (44800.0, 7.6), 54, nobody), loud = w.after (54, strumming);
    check (stripes (loud) > 2.5 * stripes (quiet), "every line is as bright as the guitar was then (they differ by " + String (stripes (loud), 1) + " while it plays, by " + String (stripes (quiet), 1) + " in silence)");
    const auto noisy = w.after (bare (44800.0, 7.6, { { P::noise, 0.7f } }), 54, strumming), gappy = w.after (bare (44800.0, 7.6, { { P::lines, 0.8f } }), 54, strumming);
    check (redSpecks (loud) == 0 && redSpecks (noisy) > 20 && repeats (loud) < 8 && repeats (gappy) > repeats (loud) + 20,
           "Static puts specks in it (" + String (redSpecks (noisy)) + " red ones, and " + String (redSpecks (loud)) + " without), and lines that are lost repeat the last one (" + String (repeats (gappy)) + ", and " + String (repeats (loud)) + " without Dropouts)");
}

void heldAndOff()
{
    Watched w;
    const auto playing = w.after (bare (44800.0, 7.6), 54, strumming), stuck = w.after (bare (44800.0, 7.6, { { P::stuck, 1.0f } }), 54, strumming);
    check (colourful (playing) > 1500 && colourful (stuck) < 100, "held on Stuck, the picture turns into ones and zeros (" + String (colourful (stuck)) + " coloured points left of " + String (colourful (playing)) + ")");

    // a note with some vibrato: the dots follow it, but one can still read how many there are
    const juce::Rectangle<int> caption (285, 176, 124, 57), name (8, 8, 210, 44);
    const Wave vibrato = [] (double t) { const auto p = turn * 220.0 * t + 0.5 * std::sin (turn * 5.0 * t); return 0.3 * std::sin (p) + 0.15 * std::sin (2.0 * p); };
    auto before = writing (w.after (bare (21600.0, 5.0, { { P::lock, 1.0f } }), 30, vibrato), caption);
    int changes = 0;
    for (int i = 0; i < 20; ++i)
    {
        auto now = writing (w.after (2, vibrato), caption);
        changes += now != before ? 1 : 0;
        before = std::move (now);
    }
    check (changes <= 1 && std::count (before.begin(), before.end(), true) > 500, "with Lock the caption stays still while a note is held, vibrato and all (it changed " + String (changes) + " times in 20 looks)");

    // switched off: a clean picture, and nothing moves
    w.after (bare (44800.0, 7.6, { { P::noise, 0.7f }, { P::stuck, 1.0f } }), 20, strumming);
    w.panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    const auto off = w.after (15, strumming), later = w.after (6, strumming);
    int moved = 0;
    for (int y = 0; y < off.getHeight(); ++y)
        for (int x = 0; x < off.getWidth(); ++x)
            moved += off.getPixelAt (x, y) != later.getPixelAt (x, y) ? 1 : 0;
    check (moved == 0 && redSpecks (off) == 0 && colourful (off) > 1500 && stripes (off) < 0.5 * stripes (playing), "half a second after it's switched off the photograph is finished, clean and in colour, and nothing moves (" + String (moved) + " points)");
    check (writing (playing, name) == writing (stuck, name) && writing (playing, name) == writing (off, name), "nothing ever gets in the way of the pedal's name");
}
} // namespace
} // namespace heliopausetests

constexpr int heliopauseTestParts = 11;
/** part: 0 to heliopauseTestParts - 1, or -1 for all of them. */
static void heliopauseTests (int part)
{
    using namespace heliopausetests;
    std::cout << "Heliopause\n";
    if (part < 0 || part == 0) sameAsThePage (pedal, page, 5.0e-6f, 0.001);
    if (part < 0 || part == 1) engineChecks (pedal, 0.5, 3.0);
    if (part < 0 || part == 2) panelChecks (pedal, 1.0);
    if (part < 0 || part == 3) dotsAndShades();
    if (part < 0 || part == 4) inLock();
    if (part < 0 || part == 5) mistakes();
    if (part < 0 || part == 6) roundTrips();
    if (part < 0 || part == 7) bothSides();
    if (part < 0 || part == 8) whatIsSeen();
    if (part < 0 || part == 9) whatGoesWrong();
    if (part < 0 || part == 10) heldAndOff();
}
