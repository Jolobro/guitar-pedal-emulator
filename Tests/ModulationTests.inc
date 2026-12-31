// The limiter, the LFOs and the envelope follower: what they do to the sound, saving, undo, and every pedal with its
// controls moving. (Included by EngineTests.cpp.)

#include <set>

#if JUCE_MAC
 #include <CoreFoundation/CoreFoundation.h>
#endif

namespace modtests
{
namespace
{
using juce::String;
using boardtests::typeOf;
using boardtests::play;
using boardtests::dbOf;
using boardtests::set;
using boardtests::rowString;
using T = pe::ModTarget;
using P = PedalProcessor;

/** A song that plays (or doesn't) at a steady tempo. */
struct Song final : juce::AudioPlayHead
{
    double bpm = 120.0, seconds = 0.0;
    bool playing = false;
    int numerator = 4, denominator = 4;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setTimeSignature (TimeSignature { numerator, denominator });
        p.setTimeInSeconds (seconds);
        p.setPpqPosition (seconds * bpm / 60.0);
        p.setIsPlaying (playing);
        return p;
    }
};

struct Rig
{
    PedalProcessor p;
    Song song;
    explicit Rig (std::initializer_list<const char*> pedals, double fs = 48000.0, int block = 512)
    {
        p.setPlayHead (&song);
        p.setPlayConfigDetails (2, 2, fs, block);
        for (const auto* id : pedals)
            p.addPedal (typeOf (id));
        p.prepareToPlay (fs, block);
    }
    /** Plays while the song moves on. */
    juce::AudioBuffer<float> run (int numSamples, const std::function<float (int)>& in, int block = 512)
    {
        juce::AudioBuffer<float> out (2, numSamples), b (2, block);
        juce::MidiBuffer midi;
        for (int s = 0; s < numSamples; s += block)
        {
            const auto n = juce::jmin (block, numSamples - s);
            b.setSize (2, n, false, false, true);
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < n; ++i)
                    b.setSample (ch, i, in (s + i));
            p.processBlock (b, midi);
            if (song.playing)
                song.seconds += n / p.getSampleRate();
            for (int ch = 0; ch < 2; ++ch)
                out.copyFrom (ch, s, b, ch, 0, n);
        }
        return out;
    }
    /** A steady level through a Clean Boost in the first slot shows where its knob is (0..1), sample by sample. */
    std::vector<float> knob (int numSamples, int block = 512)
    {
        const auto out = run (numSamples, [] (int) { return 0.01f; }, block);
        std::vector<float> v;
        for (int i = 0; i < numSamples; ++i)
            v.push_back (dbOf (out.getSample (0, i), 0.01f) / 20.0f);
        return v;
    }
};

float highest (const std::vector<float>& v, int from = 0) { return *std::max_element (v.begin() + from, v.end()); }
float lowest (const std::vector<float>& v, int from = 0) { return *std::min_element (v.begin() + from, v.end()); }
/** How many times it goes up through a level. */
int crossings (const std::vector<float>& v, float level, int from = 0)
{
    int n = 0;
    for (size_t i = (size_t) from + 1; i < v.size(); ++i)
        n += v[i - 1] < level && v[i] >= level ? 1 : 0;
    return n;
}

//==============================================================================
void limiting()
{
    std::cout << "Limiter\n";
    const auto loud = [] (int i) { return 3.0f * pluck (i); };
    {
        Rig off ({}), never ({});
        set (off.p, "limiter_threshold", -20.0f);
        set (off.p, "limiter_makeup", 12.0f);
        const auto a = off.run (48000, loud);
        float worst = 0.0f;
        for (int i = 0; i < 48000; ++i)
            worst = juce::jmax (worst, std::abs (a.getSample (0, i) - loud (i)));
        check (worst < 1.0e-6f, "switched off it leaves the sound alone (" + String (worst, 9) + ")");
        check (never.p.apvts.getRawParameterValue ("limiter_on")->load() < 0.5f, "and it starts switched off");
    }
    for (const auto threshold : { -3.0f, -12.0f, -30.0f })
    {
        Rig r ({});
        set (r.p, "limiter_on", 1.0f);
        set (r.p, "limiter_threshold", threshold);
        r.p.prepareToPlay (48000.0, 512);
        juce::Random random (3);
        const auto out = r.run (96000, [&] (int i) { return loud (i) + (i % 9000 < 40 ? random.nextFloat() * 8.0f - 4.0f : 0.0f); }); // plucks, and bursts of noise at +12 dB
        const auto peak = juce::Decibels::gainToDecibels (out.getMagnitude (0, 96000));
        check (peak <= threshold + 0.001f && peak > threshold - 0.6f, "at " + String (threshold, 0) + " dB nothing gets past it (loudest " + String (peak, 2) + " dB)");
        check (r.p.takeLimiterReduction() > 6.0f && r.p.takeLimiterReduction() <= 0.0f, "and its meter shows how far it had to turn down");
    }
    {
        // quiet playing goes through as it is; make-up gain then makes it louder
        Rig r ({});
        set (r.p, "limiter_on", 1.0f);
        set (r.p, "limiter_threshold", -6.0f);
        r.p.prepareToPlay (48000.0, 512);
        const auto quiet = [] (int i) { return 0.3f * std::sin (0.02f * (float) i); }; // -10.5 dB
        auto out = r.run (48000, quiet);
        float worst = 0.0f;
        for (int i = 0; i < 48000; ++i)
            worst = juce::jmax (worst, std::abs (out.getSample (0, i) - quiet (i)));
        check (worst < 1.0e-6f, "below the threshold nothing changes, not even by a sample of delay (" + String (worst, 9) + ")");
        set (r.p, "limiter_makeup", 9.0f);
        r.run (9600, quiet);
        out = r.run (48000, quiet);
        check (std::abs (dbOf (rmsOf (out, 0, 0, 48000), 0.3f / std::sqrt (2.0f)) - 9.0f) < 0.05f, "9 dB of make-up gain is 9 dB louder");
        set (r.p, "limiter_threshold", -20.0f);
        r.run (9600, loud);
        check (std::abs (juce::Decibels::gainToDecibels (r.run (48000, loud).getMagnitude (0, 48000)) + 11.0f) < 0.5f, "loud playing then peaks at the threshold plus the make-up");
        set (r.p, P::masterId, 12.0f);
        r.run (9600, loud);
        check (juce::Decibels::gainToDecibels (r.run (48000, loud).getMagnitude (0, 48000)) < -10.99f, "even with the Master Volume all the way up: it comes last");
    }
    {
        // a held low string 12 dB over: turned down, not bent out of shape
        for (const auto hz : { 31.0f, 82.0f, 440.0f }) // (whole cycles in a second, so that the harmonics can be told apart)
        {
            Rig r ({});
            set (r.p, "limiter_on", 1.0f);
            set (r.p, "limiter_threshold", -18.0f);
            r.p.prepareToPlay (48000.0, 512);
            const auto w = juce::MathConstants<float>::twoPi * hz / 48000.0f;
            const auto out = r.run (96000, [w] (int i) { return 0.5f * std::sin (w * (float) i); });
            const auto first = toneMagnitude (out, 0, hz, 48000, 96000);
            double others = 0.0;
            for (int h = 2; h <= 8; ++h)
                others += juce::square (toneMagnitude (out, 0, hz * (float) h, 48000, 96000));
            const auto distortion = 100.0 * std::sqrt (others) / first;
            check (distortion < 0.1, String (hz, 0) + " Hz held 12 dB over it: " + String (distortion, 3) + "% distortion");
        }
    }
    {
        // both sides together, and no click when it's switched
        Rig r ({});
        set (r.p, "limiter_on", 1.0f);
        set (r.p, "limiter_threshold", -20.0f);
        r.p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> b (2, 48000);
        for (int i = 0; i < 48000; ++i)
        {
            b.setSample (0, i, 0.8f * std::sin (0.03f * (float) i));
            b.setSample (1, i, 0.2f * std::sin (0.03f * (float) i));
        }
        juce::MidiBuffer midi;
        r.p.processBlock (b, midi);
        check (std::abs (dbOf (rmsOf (b, 0, 24000, 48000), rmsOf (b, 1, 24000, 48000)) - 12.04f) < 0.01f, "both sides are turned down together");
        const auto steady = [] (int) { return 0.5f; };
        r.run (9600, steady);
        set (r.p, "limiter_on", 0.0f);
        auto out = r.run (9600, steady);
        float step = 0.0f;
        for (int i = 1; i < 9600; ++i)
            step = juce::jmax (step, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));
        check (step < 0.002f && std::abs (out.getSample (0, 9599) - 0.5f) < 1.0e-6f, "switching it off is a short fade, not a click");
    }
}

//==============================================================================
void shapes()
{
    std::cout << "LFO shapes and rates\n";
    using namespace pe::lfo;
    const auto at = [] (int shape, double position) { return valueAt (shape, position); };
    check (std::abs (at (sine, 0.25) - 1.0f) < 1e-5f && std::abs (at (sine, 0.75) + 1.0f) < 1e-5f && std::abs (at (sine, 0.0)) < 1e-5f, "sine");
    check (std::abs (at (triangle, 0.25) - 1.0f) < 1e-5f && std::abs (at (triangle, 0.75) + 1.0f) < 1e-5f && std::abs (at (triangle, 0.5)) < 1e-5f && std::abs (at (triangle, 0.125) - 0.5f) < 1e-5f, "triangle, in step with the sine");
    check (at (rampUp, 0.01) < -0.9f && at (rampUp, 0.99) > 0.9f && at (rampDown, 0.01) > 0.9f && at (rampDown, 0.99) < -0.9f, "ramps up and down");
    check (at (square, 0.2) > 0.99f && at (square, 0.7) < -0.99f, "square");
    bool held = true, inRange = true, continuous = true;
    float mean = 0.0f, spread = 0.0f;
    for (int c = -50; c < 1000; ++c)
    {
        const auto v = at (randomSteps, c + 0.1);
        held = held && juce::exactlyEqual (v, at (randomSteps, c + 0.9));
        inRange = inRange && std::abs (v) <= 1.0f;
        continuous = continuous && std::abs (at (randomGlide, c + 0.9999) - at (randomGlide, c + 1.0)) < 0.01f && std::abs (at (randomGlide, c + 1e-9) - v) < 1e-4f;
        mean += v / 1050.0f;
        spread += v * v / 1050.0f;
    }
    check (held && inRange && std::abs (mean) < 0.08f && std::abs (spread - 1.0f / 3.0f) < 0.05f, "random steps hold for a cycle and use the whole range evenly");
    check (continuous, "random glide passes through the same values without a jump");
    check (! juce::exactlyEqual (valueAt (randomSteps, 5.0, 0), valueAt (randomSteps, 5.0, 1)), "each LFO rolls its own dice");
    check (std::abs (hertz (0.0f) - 0.05) < 1e-6 && std::abs (hertz (0.5f) - 1.0) < 1e-6 && std::abs (hertz (1.0f) - 20.0) < 1e-4, "0.05 to 20 Hz, 1 Hz in the middle");
    check (rateText (0.5f, false) == "1.00 Hz" && rateText (0.5f, true) == "1/4" && rateText (0.0f, true) == "8 bars" && rateText (1.0f, true) == "1/32", "synced, the same knob goes from 8 bars to a 32nd, a quarter in the middle");
    bool falling = true;
    for (size_t i = 1; i < lengths.size(); ++i)
        falling = falling && lengths[i].beats * (lengths[i].inBars ? 4.0 : 1.0) < lengths[i - 1].beats * (lengths[i - 1].inBars ? 4.0 : 1.0);
    check (falling, "every step of it is faster than the last");
}

void moving()
{
    std::cout << "An LFO on a knob\n";
    {
        Rig r ({ "cleanboost" });
        set (r.p, "s1_k1", 0.5f);
        r.p.addLink (0, T::knob (0, 0));
        r.p.setLinkAmount (0, T::knob (0, 0), 0.3f, false);
        r.knob (9600);
        auto v = r.knob (96000);
        check (std::abs (highest (v) - 0.8f) < 0.01f && std::abs (lowest (v) - 0.2f) < 0.01f, "swings it 30% either way from where it stands: " + String (lowest (v), 3) + " to " + String (highest (v), 3));
        check (crossings (v, 0.5f) == 2, "once a second at 1 Hz");
        check (std::abs (r.p.apvts.getParameter ("s1_k1")->getValue() - 0.5f) < 1e-6f, "and the knob itself hasn't moved");
        float step = 0.0f;
        for (size_t i = 1; i < v.size(); ++i)
            step = juce::jmax (step, std::abs (v[i] - v[i - 1]));
        check (step < 0.0002f, "smoothly (largest step between two samples " + String (step, 6) + ")");

        set (r.p, "lfo1_depth", 0.5f);
        r.knob (9600);
        v = r.knob (96000);
        check (std::abs (highest (v) - 0.65f) < 0.01f && std::abs (lowest (v) - 0.35f) < 0.01f, "Depth at half halves the swing");
        set (r.p, "lfo1_depth", 1.0f);
        set (r.p, "s1_k1", 0.9f);
        r.knob (9600);
        v = r.knob (96000);
        check (std::abs (highest (v) - 1.0f) < 0.005f && std::abs (lowest (v) - 0.6f) < 0.01f, "it stops at the end of the knob's travel");

        set (r.p, "s1_k1", 0.5f);
        r.p.addLink (1, T::knob (0, 0));
        r.p.setLinkAmount (1, T::knob (0, 0), -0.3f, false); // the same LFO upside down: they cancel
        r.knob (9600);
        v = r.knob (96000);
        check (highest (v) - lowest (v) < 0.005f, "two LFOs on one knob add up (these cancel: " + String (highest (v) - lowest (v), 4) + ")");
        r.p.removeLink (0, T::knob (0, 0));
        r.knob (9600);
        v = r.knob (96000);
        check (highest (v) - lowest (v) > 0.58f, "take one off and the other shows");
        r.p.removeLink (1, T::knob (0, 0));
        r.knob (9600);
        v = r.knob (9600);
        check (highest (v) - lowest (v) < 1e-4f && std::abs (v[0] - 0.5f) < 1e-3f && r.p.getLinks().isEmpty(), "take both off and the knob is back where it stands");
    }
    // a fast LFO keeps most of its swing on a circuit's knob
    for (const auto hz : { 2.0, 8.0 })
    {
        const auto swing = [&] (bool byHand)
        {
            Rig r ({ "kloncentaur" });
            const auto output = T::knob (0, 2);
            set (r.p, "s1_k1", 0.0f);
            set (r.p, "s1_k3", 0.5f);
            set (r.p, "lfo1_rate", (float) (std::log (hz / 0.05) / std::log (400.0)));
            if (! byHand)
                r.p.setLinkAmount (0, output, 0.25f, false);
            const auto tone = [] (int i) { return 0.05f * std::sin (0.1309f * (float) i); }; // 1 kHz
            r.run (48000, tone);
            float most = 0.0f, least = 10.0f;
            const auto out = r.run (48000, tone);
            for (int i = 0; i + 96 <= 48000; i += 96)
            {
                const auto level = rmsOf (out, 0, i, i + 96);
                most = juce::jmax (most, level);
                least = juce::jmin (least, level);
            }
            return dbOf (most, least);
        };
        const auto moved = swing (false);
        float still[2] {};
        for (const auto side : { 0, 1 }) // what the ends of that swing sound like standing still
        {
            Rig r ({ "kloncentaur" });
            set (r.p, "s1_k1", 0.0f);
            set (r.p, "s1_k3", side == 0 ? 0.25f : 0.75f);
            const auto tone = [] (int i) { return 0.05f * std::sin (0.1309f * (float) i); };
            r.run (24000, tone);
            still[side] = rmsOf (r.run (24000, tone), 0, 0, 24000);
        }
        const auto whole = dbOf (still[1], still[0]);
        check (moved > whole * 0.85f && moved < whole * 1.1f, "at " + String (hz, 0) + " Hz on the Centaur's Output: " + String (moved, 1) + " dB of the " + String (whole, 1) + " between those two positions");
    }
    {
        // the block size makes no difference
        std::vector<float> first;
        float worst = 0.0f;
        for (const auto block : { 512, 1024, 32, 100, 7 })
        {
            Rig r ({ "cleanboost" }, 48000.0, 1024);
            set (r.p, "s1_k1", 0.5f);
            r.p.setLinkAmount (0, T::knob (0, 0), 0.4f, false);
            const auto v = r.knob (30000, block);
            if (first.empty())
                first = v;
            for (size_t i = 2400; i < v.size(); ++i) // (the boost fades in when it's new)
                worst = juce::jmax (worst, std::abs (v[i] - first[i]));
        }
        check (worst < 0.006f, "the same in blocks of 7 to 1024 samples (at most " + String (worst, 4) + " apart)");
    }
    {
        Rig r ({ "cleanboost" }, 96000.0);
        set (r.p, "s1_k1", 0.5f);
        r.p.setLinkAmount (0, T::knob (0, 0), 0.3f, false);
        const auto v = r.knob (192000);
        check (crossings (v, 0.5f, 100) == 1 + 0 || crossings (v, 0.5f, 100) == 2, "as fast at 96 kHz");
        check (std::abs (highest (v) - 0.8f) < 0.01f, "and as deep");
    }
}

void timing()
{
    std::cout << "LFOs and the song\n";
    const auto quarter = 0.5f; // the Rate knob
    // how far the places where it goes up (or down) through the middle are from every nth sample, at most; -1 = there are none
    const auto offBeat = [] (const std::vector<float>& v, int every, int first, bool up)
    {
        int worst = -1;
        for (size_t i = 1; i < v.size(); ++i)
            if (up ? v[i - 1] < 0.5f && v[i] >= 0.5f : v[i - 1] > 0.5f && v[i] <= 0.5f)
                worst = juce::jmax (worst, ((int) i - first + every) % every);
        return worst;
    };
    {
        Rig r ({ "cleanboost" });
        set (r.p, "s1_k1", 0.5f);
        set (r.p, "lfo1_sync", 1.0f);
        set (r.p, "lfo1_rate", quarter);
        set (r.p, "lfo1_shape", (float) pe::lfo::square);
        r.p.setLinkAmount (0, T::knob (0, 0), 0.4f, false);
        check (r.p.apvts.getParameter ("lfo1_rate")->getCurrentValueAsText() == "1/4", "Logic shows the note length: " + r.p.apvts.getParameter ("lfo1_rate")->getCurrentValueAsText());
        r.song.bpm = 100.0;
        r.song.seconds = 60.0 * 4 / 100.0; // the start of bar 2
        r.song.playing = true;
        auto v = r.knob (28800 * 4); // four beats
        const auto up = offBeat (v, 28800, 0, true), down = offBeat (v, 28800, 14400, false);
        check (crossings (v, 0.5f, 2400) == 3 && v[2000] > 0.6f && up >= 0 && up < 250, "in time with the song: up on every beat (at most " + String (up) + " samples late)");
        check (down >= 0 && down < 250, "and down half a beat later (" + String (down) + ")");
        r.song.playing = false;
        v = r.knob (57600);
        check (crossings (v, 0.5f) >= 1, "it keeps going at that tempo when the song stops");

        // 3 bars into a waltz, a whole-bar LFO starts over on the bar line
        r.song.numerator = 3;
        r.song.bpm = 180.0;
        set (r.p, "lfo1_rate", 3.0f / 16.0f); // 1 bar
        check (r.p.apvts.getParameter ("lfo1_rate")->getCurrentValueAsText() == "1 bar", "bars");
        r.song.seconds = 3.0; // 3 bars of 3 beats at 180
        r.song.playing = true;
        v = r.knob (48000 * 3 + 9600);
        const auto late = offBeat (v, 48000, 0, true);
        check (crossings (v, 0.5f, 9600) == 3 && late >= 0 && late < 250, "in 3/4 a bar is three beats (at most " + String (late) + " samples late)");
    }
    {
        // two takes from the same place sound the same, also with an LFO that runs by itself and a random one
        std::vector<float> takes[2];
        for (auto& take : takes)
        {
            Rig r ({ "cleanboost" });
            set (r.p, "s1_k1", 0.5f);
            set (r.p, "lfo1_rate", 0.71f);
            set (r.p, "lfo2_shape", (float) pe::lfo::randomSteps);
            set (r.p, "lfo2_rate", 0.8f);
            r.p.setLinkAmount (0, T::knob (0, 0), 0.2f, false);
            r.p.setLinkAmount (1, T::knob (0, 0), 0.2f, false);
            r.knob (&take == takes ? 5000 : 31234); // stopped for a while first
            r.song.seconds = 17.0;
            r.song.playing = true;
            take = r.knob (96000);
        }
        float worst = 0.0f;
        for (size_t i = 4800; i < takes[0].size(); ++i)
            worst = juce::jmax (worst, std::abs (takes[0][i] - takes[1][i]));
        check (worst < 1e-3f, "two takes from the same place in the song move alike (" + String (worst, 6) + " apart)");
        check (highest (takes[0]) - lowest (takes[0]) > 0.4f, "(and they do move)");
    }
}

void following()
{
    std::cout << "Envelope follower\n";
    {
        Rig r ({ "cleanboost" });
        set (r.p, "s1_k1", 0.2f);
        const auto target = T::knob (0, 0);
        r.p.addLink (pe::kEnvelope, target);
        check (juce::exactlyEqual (r.p.getLinks().get (pe::kEnvelope, target), 0.5f), "starts at 50% of the knob's travel");
        // the knob, read off a tiny marker added to a loud or quiet low E
        const auto knobAt = [&] (float level, int samples)
        {
            const auto w = juce::MathConstants<float>::twoPi * 82.4f / 48000.0f;
            const auto out = r.run (samples, [&] (int i) { return level * std::sin (w * (float) i); });
            return dbOf (rmsOf (out, 0, samples - 5825, samples), level / std::sqrt (2.0f)) / 20.0f; // (ten cycles)
        };
        const auto quiet = knobAt (0.0005f, 96000), half = knobAt (0.125f, 48000), full = knobAt (0.7f, 48000);
        check (std::abs (quiet - 0.2f) < 0.005f, "nothing played: the knob where it stands (" + String (quiet, 3) + ")");
        check (std::abs (half - 0.45f) < 0.03f, "at -18 dB with 12 dB of Sensitivity: half of the way (" + String (half, 3) + ")");
        check (std::abs (full - 0.7f) < 0.015f, "a hard strum: all the way (" + String (full, 3) + ")");
        r.p.setLinkAmount (pe::kEnvelope, target, -0.2f, false);
        const auto less = knobAt (0.7f, 48000);
        check (std::abs (less) < 0.015f, "a negative amount turns it down instead (" + String (less, 3) + ")");
    }
    {
        // how fast, and how steady
        pe::ModSources m;
        m.prepare (48000.0, 512);
        pe::ModSources::Settings s;
        s.envelope = { 0.0f, 10.0f, 200.0f, 1.0f };
        std::vector<float> track;
        juce::AudioBuffer<float> b (1, 512);
        const auto w = juce::MathConstants<float>::twoPi * 82.4f / 48000.0f;
        for (int block = 0; block < 280; ++block) // a note for a second and a half, then nothing
        {
            for (int i = 0; i < 512; ++i)
                b.setSample (0, i, block < 140 ? 0.5f * std::sin (w * (float) (block * 512 + i)) : 0.0f);
            m.run (b.getArrayOfReadPointers(), 1, 512, s, {});
            for (int step = 0; step < 16; ++step)
                track.push_back (m.at (step).value[pe::kEnvelope]);
        }
        const auto time = [&] (int from, float level, bool up)
        {
            for (int i = from; i < (int) track.size(); ++i)
                if (up ? track[(size_t) i] >= level : track[(size_t) i] <= level)
                    return (float) (i - from) * 32.0f / 48.0f;
            return -1.0f;
        };
        const auto attack = time (0, 0.5f * 0.63f, true), release = time (140 * 16, 0.5f * 0.37f, false);
        check (attack > 6.0f && attack < 17.0f, "a 10 ms Attack takes " + String (attack, 0) + " ms on a low E");
        check (release > 180.0f && release < 260.0f, "a 200 ms Release takes " + String (release, 0) + " ms");
        float most = 0.0f, least = 1.0f;
        for (int i = 100 * 16; i < 140 * 16; ++i)
        {
            most = juce::jmax (most, track[(size_t) i]);
            least = juce::jmin (least, track[(size_t) i]);
        }
        check (most - least < 0.002f, "it doesn't buzz along with a low string (" + String (most - least, 5) + " of ripple)");
    }
}

void flipping()
{
    std::cout << "LFOs on switches\n";
    {
        // the pedal's own on/off switch: +20 dB while it's on
        Rig r ({ "cleanboost" });
        set (r.p, "s1_k1", 1.0f);
        const auto target = T::onOff (0);
        r.p.addLink (0, target);
        check (juce::exactlyEqual (r.p.getLinks().get (0, target), 1.0f) && r.p.isTwoWay (target), "a switch starts at 100%");
        const auto share = [&]
        {
            r.knob (48000);
            const auto v = r.knob (96000);
            return (float) std::count_if (v.begin(), v.end(), [] (float x) { return x > 0.5f; }) / 96000.0f;
        };
        auto v = share();
        check (std::abs (v - 0.5f) < 0.01f, "a sine at 100% switches the pedal off for half of every cycle (on for " + String (100.0f * v, 1) + "%)");
        r.p.setLinkAmount (0, target, 0.5f, false);
        v = share();
        check (std::abs (v - 2.0f / 3.0f) < 0.01f, "at 50% for a third of it");
        set (r.p, P::bypassParamId (0), 1.0f);
        v = share();
        check (std::abs (v - 1.0f / 3.0f) < 0.01f, "one that's off is switched on for that long instead");
        r.p.setLinkAmount (0, target, -1.0f, false);
        r.p.setLinkAmount (1, target, 1.0f, false);
        v = share();
        check (v > 0.98f, "one LFO for each half: always on");
        r.p.removeLink (1, target);
        set (r.p, "lfo1_depth", 0.0f);
        v = share();
        check (v < 0.001f, "Depth at zero leaves the switch alone");
        set (r.p, "lfo1_depth", 1.0f);
        const auto k = r.knob (96000);
        float step = 0.0f;
        for (size_t i = 1; i < k.size(); ++i)
            step = juce::jmax (step, std::abs (k[i] - k[i - 1]));
        check (step < 0.02f, "without a click");
    }
    {
        // loud playing switches a pedal on, once per note
        Rig r ({ "cleanboost" });
        set (r.p, "s1_k1", 1.0f);
        set (r.p, P::bypassParamId (0), 1.0f);
        r.p.addLink (pe::kEnvelope, T::onOff (0));
        int flips = 0;
        bool was = false;
        for (int block = 0; block < 48000 * 4 / 64; ++block)
        {
            r.run (64, [&] (int i) { const auto n = block * 64 + i; return n % 96000 < 90000 ? 2.0f * std::exp (-(float) (n % 96000) / 20000.0f) * pluck (n % 24000) : 0.0f; }, 64);
            const auto now = r.p.isFlipped (T::onOff (0));
            flips += now && ! was ? 1 : 0;
            was = now;
        }
        check (flips >= 2 && flips <= 8, "the envelope switches it on for loud notes, without chattering (" + String (flips) + " times)");
        r.p.setLinkAmount (pe::kEnvelope, T::onOff (0), -0.5f, false);
        r.run (96000, [] (int) { return 0.0f; });
        check (r.p.isFlipped (T::onOff (0)), "with a negative amount while it's quiet");
    }
    {
        // selectors and switches on a panel
        Rig r ({ "line6dl4", "bossdd8", "testdrive" });
        const auto& dl4 = pe::getPedalTypes()[(size_t) typeOf ("line6dl4")].info;
        int selector = -1, hold = -1;
        for (int k = 0; k < (int) dl4.knobs.size(); ++k)
        {
            if (selector < 0 && dl4.knobs[(size_t) k].rotaryNames.size() > 2) selector = k;
            if (hold < 0 && dl4.knobs[(size_t) k].isFootswitch) hold = k;
        }
        check (selector >= 0 && ! r.p.isTwoWay (T::knob (0, selector)) && hold >= 0 && r.p.isTwoWay (T::knob (0, hold)), "a selector is moved through its positions, a stomp switch is flipped");
        r.p.addLink (0, T::knob (0, selector));
        r.p.addLink (1, T::knob (0, hold));
        check (allFiniteIn (r.run (96000, [] (int i) { return 0.3f * pluck (i); })), "(and the DL4 survives it)");
    }
}

void routing()
{
    std::cout << "LFOs on the Splitter and the Mixer\n";
    Rig r ({});
    r.p.addSplitter (0);
    const auto pan = T::split (P::mixPanA), panB = T::split (P::mixPanB);
    check (r.p.isOnBoard (pan) && r.p.getTargetName (pan) == "Mixer: Pan A", "can be linked: " + r.p.getTargetName (pan));
    for (const auto target : { pan, panB })
        r.p.setLinkAmount (0, target, 0.5f, false); // the whole way from left to right
    const auto steady = [] (int) { return 0.1f; };
    r.run (48000, steady);
    const auto out = r.run (96000, steady);
    float left[2] { 1.0f, 0.0f }, right[2] { 1.0f, 0.0f };
    for (int i = 0; i < 96000; ++i)
    {
        left[0] = juce::jmin (left[0], out.getSample (0, i));
        left[1] = juce::jmax (left[1], out.getSample (0, i));
        right[0] = juce::jmin (right[0], out.getSample (1, i));
        right[1] = juce::jmax (right[1], out.getSample (1, i));
    }
    check (left[0] < 0.002f && right[0] < 0.002f && std::abs (left[1] - 0.1f) < 0.002f && std::abs (right[1] - 0.1f) < 0.002f, "an auto-pan goes all the way to both sides");
    r.p.addLink (1, T::split (P::splitMode));
    r.p.addLink (2, T::split (P::splitFrequency));
    r.p.addLink (3, T::split (P::mixBlend));
    r.p.addLink (pe::kEnvelope, T::split (P::mixFlipB));
    check (allFiniteIn (r.run (96000, [] (int i) { return 0.5f * pluck (i); })), "everything on both at once");
    r.p.removePedalAt (0);
    check (r.p.getLinks().isEmpty(), "they go when the Splitter does");
    r.p.undo();
    check (r.p.getLinks().all().size() == 6, "and come back with it");

    // In a feedback loop everything runs a sample at a time: a square LFO there has to sound like its two positions do
    const auto loop = [] (float boost, float amount)
    {
        auto rig = std::make_unique<Rig> (std::initializer_list<const char*> { "dbatsa2" });
        rig->p.addPedal (typeOf ("cleanboost"));
        set (rig->p, P::knobParamId (1, 0), boost);
        set (rig->p, "lfo1_shape", (float) pe::lfo::square);
        if (amount > 0.0f)
            rig->p.setLinkAmount (0, T::knob (1, 0), amount, false);
        return rig;
    };
    const auto in = [] (int i) { return 0.03f * std::sin (0.0655f * (float) i); };
    const auto moved = loop (0.4f, 0.3f), low = loop (0.1f, 0.0f), high = loop (0.7f, 0.0f);
    check (moved->p.getRow().isInAnyLoop (moved->p.getRow().find (1)), "a boost in a feedback loop: " + rowString (moved->p));
    const auto m = moved->run (96000, in), l = low->run (96000, in), h = high->run (96000, in); // up for the first half of each second, down for the second
    const auto up = dbOf (rmsOf (m, 0, 60000, 71000), rmsOf (h, 0, 60000, 71000)), down = dbOf (rmsOf (m, 0, 84000, 95000), rmsOf (l, 0, 84000, 95000));
    const auto between = dbOf (rmsOf (h, 0, 60000, 71000), rmsOf (l, 0, 60000, 71000));
    check (allFiniteIn (m) && std::abs (up) < 0.5f && std::abs (down) < 0.5f && std::abs (between) > 1.5f,
           "its LFO moves it there just as outside (" + String (up, 2) + " and " + String (down, 2) + " dB off the two positions, which are " + String (between, 1) + " dB apart)");
    const auto& tsa = pe::getPedalTypes()[(size_t) typeOf ("dbatsa2")].info;
    auto& inside = *moved;
    for (int k = 0; k < (int) tsa.knobs.size(); ++k)
        inside.p.addLink (k % pe::kNumModSources, T::knob (0, k));
    inside.p.addLink (1, T::onOff (0));
    inside.p.addLink (3, T::onOff (1));
    const auto wild = inside.run (96000, [] (int i) { return 0.3f * pluck (i); });
    bool finite = true;
    for (int i = 0; i < 96000; ++i)
        finite = finite && std::isfinite (wild.getSample (0, i)) && std::isfinite (wild.getSample (1, i));
    check (finite, "and everything on the loop's own pedal can move as well");
}

void linkingWhilePlaying()
{
    std::cout << "Linking while it plays\n";
    PedalProcessor p;
    Song song;
    song.playing = true;
    p.setPlayHead (&song);
    p.setPlayConfigDetails (2, 2, 48000.0, 128);
    p.prepareToPlay (48000.0, 128);
    std::atomic<bool> stop { false }, broken { false };
    std::atomic<int> played { 0 };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> b (2, 128);
        juce::MidiBuffer midi;
        while (! stop)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 128; ++i)
                    b.setSample (ch, i, 0.3f * std::sin (0.05f * (float) (played * 128 + i)));
            p.processBlock (b, midi);
            for (int i = 0; i < 128; ++i)
                if (! std::isfinite (b.getSample (0, i)))
                    broken = true;
            ++played;
        }
    });
    juce::Random random (11);
    const char* const ids[] { "cleanboost", "kloncentaur", "noisegate", "ibanezde7", "bossce2", "bosshm2", "line6dl4", "testdrive", "dunlopcrybaby", "dbatsa2" };
    int edits = 0;
    const auto end = juce::Time::getMillisecondCounter() + 3000;
    for (; juce::Time::getMillisecondCounter() < end; ++edits)
    {
        const auto size = juce::jmax (1, (int) p.getRow().items.size());
        const auto source = random.nextInt (pe::kNumModSources), target = random.nextInt (T::count);
        switch (random.nextInt (24))
        {
            case 0: p.addPedal (typeOf (ids[random.nextInt (10)]), random.nextInt (size + 1)); break;
            case 1: p.removePedalAt (random.nextInt (size)); break;
            case 2: p.movePedal (random.nextInt (size), random.nextInt (size)); break;
            case 3: p.replacePedalAt (random.nextInt (size), typeOf (ids[random.nextInt (10)])); break;
            case 4: p.addSplitter (random.nextInt (size)); break;
            case 5: case 6: p.undo(); break;
            case 7: p.redo(); break;
            case 8: if (const auto xml = p.createStateXml(); xml != nullptr && random.nextInt (8) == 0) p.applyStateXml (*xml); break;
            case 9: case 10: if (const auto all = p.getLinks().all(); ! all.empty()) p.removeLink (all.front().source, all.front().target); break;
            case 11: case 12: if (const auto all = p.getLinks().all(); ! all.empty()) p.setLinkAmount (all.back().source, all.back().target, random.nextFloat() * 2.0f - 1.0f, false); break;
            default: p.addLink (source, target); p.isFlipped (target); break;
        }
    }
    stop = true;
    audio.join();
    bool allThere = true;
    for (const auto& link : p.getLinks().all())
        allThere = allThere && p.isOnBoard (link.target);
    check (! broken && played > 100 && edits > 100, String (edits) + " edits during " + String (played.load()) + " blocks, no crash and no bad samples");
    check (allThere, "and no link was left on a pedal that's gone");
}

void keeping()
{
    std::cout << "Saving, undoing and moving links\n";
    Rig r ({ "kloncentaur", "bosshm2", "cleanboost" });
    auto& p = r.p;
    const auto gain = T::knob (0, 0), color = T::knob (1, 1);
    p.addLink (0, gain);
    check (p.getUndoName() == "LFO 1 on Centaur: Gain", "undo: \"" + p.getUndoName() + "\"");
    p.setLinkAmount (0, gain, -0.4f, true);
    p.addLink (pe::kEnvelope, color);
    p.addLink (2, T::onOff (0));
    p.addLink (3, T::onOff (3)); // nothing there
    p.addLink (3, T::knob (0, 30)); // a control the Centaur hasn't got
    const auto links = p.getLinks().all();
    check (links.size() == 3, "three links; none on an empty slot or a control that isn't there");
    p.undo();
    p.undo();
    check (p.getLinks().all().size() == 1 && std::abs (p.getLinks().get (0, gain) + 0.4f) < 1e-6f, "undone one at a time");
    p.undo();
    check (std::abs (p.getLinks().get (0, gain) - 0.25f) < 1e-6f, "an amount goes back to what it was");
    p.redo(); p.redo(); p.redo();
    check (p.getLinks().all() == links, "and all redone");

    p.movePedal (0, 2);
    check (p.getLinks().all() == links, "links move along with their pedal: " + rowString (p));
    const auto at = p.getRow().find (0);
    p.removePedalAt (at);
    check (p.getLinks().all().size() == 1, "and go with it when it's taken off");
    p.undo();
    check (p.getLinks().all() == links, "undo brings the pedal back with them");
    p.replacePedalAt (p.getRow().find (0), typeOf ("fulltoneocd"));
    check (p.getLinks().all().size() == 1, "a pedal swapped in starts without any");
    p.undo();

    set (p, "lfo2_rate", 0.9f);
    set (p, "lfo2_shape", 4.0f);
    set (p, "lfo2_sync", 1.0f);
    set (p, "env_attack", 40.0f);
    set (p, "limiter_on", 1.0f);
    set (p, "limiter_threshold", -13.0f);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    PedalProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    check (q.getLinks().all() == links, "saved and opened again");
    const auto same = [&] (const char* id) { return std::abs (q.apvts.getRawParameterValue (id)->load() - p.apvts.getRawParameterValue (id)->load()) < 1e-3f; };
    check (same ("lfo2_rate") && same ("lfo2_shape") && same ("lfo2_sync") && same ("env_attack") && same ("limiter_on") && same ("limiter_threshold"), "with the LFOs, the envelope and the limiter");
    check (q.apvts.getParameter ("lfo2_shape")->getCurrentValueAsText() == "Square" && q.apvts.getParameter ("lfo2_rate")->getCurrentValueAsText() == "1/16", "as Logic shows them: " + q.apvts.getParameter ("lfo2_shape")->getCurrentValueAsText() + ", " + q.apvts.getParameter ("lfo2_rate")->getCurrentValueAsText());

    // a board from before all this: it has none of it, whatever the last board had
    auto old = p.createStateXml();
    old->removeChildElement (old->getChildByName ("Modulation"), true);
    for (auto* e = old->getFirstChildElement(); e != nullptr;)
    {
        auto* next = e->getNextElement();
        const auto id = e->getStringAttribute ("id");
        if (id.startsWith ("lfo") || id.startsWith ("env_") || id.startsWith ("limiter_"))
            old->removeChildElement (e, true);
        e = next;
    }
    q.rememberForUndo ("Load an old one");
    q.applyStateXml (*old);
    check (rowString (q) == rowString (p) && q.getLinks().isEmpty() && q.apvts.getRawParameterValue ("limiter_on")->load() < 0.5f && std::abs (q.apvts.getRawParameterValue ("lfo2_rate")->load() - 0.5f) < 1e-3f,
           "an older board opens with nothing moving and the limiter off");
    q.undo();
    check (q.getLinks().all() == links && q.apvts.getRawParameterValue ("limiter_on")->load() > 0.5f && std::abs (q.apvts.getRawParameterValue ("limiter_threshold")->load() + 13.0f) < 0.05f, "undoing that brings back the links, the LFOs and the limiter");
    // damaged
    auto bad = p.createStateXml();
    auto* element = bad->getChildByName ("Modulation");
    element->createNewChildElement ("Link")->setAttribute ("source", "lfo9");
    auto* wild = element->createNewChildElement ("Link");
    wild->setAttribute ("source", "lfo1");
    wild->setAttribute ("moves", "s7_k3");
    wild->setAttribute ("amount", 1.0e9);
    q.applyStateXml (*bad);
    check (q.getLinks().all() == links, "links that make no sense are left out");
    q.resetBoard();
    check (q.getLinks().isEmpty(), "Init clears them");
}

/** Every pedal with all its controls moving at once: it keeps sounding, and keeps up. */
void everyPedal (int part, int parts)
{
    std::cout << "Every pedal with its controls moving (" << part + 1 << " of " << parts << ")\n";
    juce::StringArray broken, silent, slow;
    const auto& types = pe::getPedalTypes();
    for (int t = part; t < (int) types.size(); t += parts)
    {
        const auto& info = types[(size_t) t].info;
        const auto measure = [&] (bool knobsMove)
        {
            Rig r ({ info.id.toRawUTF8() });
            set (r.p, "lfo2_rate", 0.7f);
            set (r.p, "lfo3_rate", 0.62f);
            set (r.p, "lfo3_shape", (float) pe::lfo::randomSteps);
            set (r.p, "lfo4_rate", 0.55f);
            set (r.p, "lfo4_shape", (float) pe::lfo::square);
            if (knobsMove)
                for (int k = 0; k < (int) info.knobs.size(); ++k)
                    if (! r.p.isTwoWay (T::knob (0, k)) && info.knobs[(size_t) k].rotaryNames.empty())
                        r.p.setLinkAmount (k % pe::kNumModSources, T::knob (0, k), 0.35f, false);
            const auto in = [] (int i) { return 0.4f * pluck (i); };
            r.run (9600, in);
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const auto out = r.run (72000, in);
            const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
            if (! allFiniteIn (out)) broken.add (info.id);
            else if (rmsOf (out, 0, 0, 72000) < 1.0e-5f) silent.add (info.id);
            return ms / 15.0; // % of a core
        };
        const auto still = measure (false), moved = measure (true);
        if (moved > 35.0 && moved > 2.5 * still)
            slow.add (info.id + " " + String (still, 0) + " -> " + String (moved, 0) + "%");
        if (juce::SystemStats::getEnvironmentVariable ("MODTESTS_LIST", {}).isNotEmpty())
            std::cout << "    " << info.id << ": " << String (still, 1) << "% still, " << String (moved, 1) << "% moving\n";
        {
            // and every switch, selector and stomp as well
            Rig r ({ info.id.toRawUTF8() });
            for (int k = 0; k < (int) info.knobs.size(); ++k)
                r.p.addLink (k % pe::kNumModSources, T::knob (0, k));
            r.p.addLink (1, T::onOff (0));
            set (r.p, "lfo1_rate", 0.75f);
            set (r.p, "lfo2_rate", 0.66f);
            if (! allFiniteIn (r.run (72000, [] (int i) { return 0.4f * pluck (i); })))
                broken.add (info.id + " (switches)");
        }
    }
    check (broken.isEmpty(), "none blows up " + broken.joinIntoString (", "));
    check (silent.isEmpty(), "none goes silent " + silent.joinIntoString (", "));
    check (slow.isEmpty(), "CPU: none gets much heavier " + slow.joinIntoString (", "));
}

//==============================================================================
// The window

using boardui::mouseAt;
using boardui::collect;

juce::MouseWheelDetails wheel (float dx, float dy, bool smooth = true, bool inertial = false)
{
    juce::MouseWheelDetails w;
    w.deltaX = dx;
    w.deltaY = dy;
    w.isReversed = false;
    w.isSmooth = smooth;
    w.isInertial = inertial;
    return w;
}

/** A scroll wheel event some milliseconds into the test, over a point of a component. */
juce::MouseEvent scrollAt (juce::Component& c, juce::Point<float> p, int milliseconds, juce::ModifierKeys mods = {})
{
    const auto when = juce::Time (juce::int64 (1'800'000'000'000) + milliseconds);
    return { juce::Desktop::getInstance().getMainMouseSource(), p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, when, p, when, 0, false };
}

std::vector<juce::Component*> controlsOn (juce::Component& c)
{
    std::vector<juce::Component*> all, found;
    collect (c, all);
    std::copy_if (all.begin(), all.end(), std::back_inserter (found), [] (auto* x) { return pe::getModTarget (*x) >= 0; });
    return found;
}

void zoomingTheBoard()
{
    std::cout << "Zooming the board by scrolling\n";
    PedalProcessor p;
    for (const char* id : { "kloncentaur", "line6dl4", "bosshm2", "afterglow", "bossce2" })
        p.addPedal (typeOf (id));
    auto editor = std::make_unique<PedalEditor> (p);
    auto& ed = *editor;
    ed.setZoom (1.0);
    ed.setFitBoard (false);
    ed.setSize (1040, 520);
    auto& board = ed.getBoard();
    const auto onWindow = [&] (int item, juce::Point<float> at) { return ed.getLocalPoint (board.getItems()[item], at); };
    auto& dl4 = *board.getItems()[1];
    int now = 1000;

    // up a little at a time, over a point on the DL4
    ed.getViewport().setViewPosition (300, 0);
    const juce::Point<float> spot (200.0f, 150.0f);
    const auto before = onWindow (1, spot);
    for (int i = 0; i < 10; ++i)
        dl4.mouseWheelMove (scrollAt (dl4, spot, now += 16), wheel (0.0f, 0.04f));
    check (std::abs (ed.getBoardScale() - std::exp (1.6 * 0.4)) < 0.01, "scrolling up over a pedal makes the board larger (" + String (ed.getBoardScale(), 2) + "x)");
    check (onWindow (1, spot).getDistanceFrom (before) < 2.5f, "and the spot under the mouse stays under it (" + String (onWindow (1, spot).getDistanceFrom (before), 1) + " px off)");
    check (ed.getWidth() == 1040 && ed.getHeight() == 520, "the window stays as it was");
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 16), wheel (0.0f, 0.2f, true, true));
    check (std::abs (ed.getBoardScale() - std::exp (1.6 * 0.4)) < 0.01, "it stops when the fingers do, without coasting on");

    // out again: it stops at life-size on the way, and once all of it shows
    bool lifeSize = false;
    for (int i = 0; i < 80; ++i)
    {
        dl4.mouseWheelMove (scrollAt (dl4, spot, now += 16), wheel (0.0f, -0.04f));
        lifeSize = lifeSize || juce::exactlyEqual (ed.getBoardScale(), 1.0);
    }
    bool all = true;
    for (auto* item : board.getItems())
        all = all && ed.getLocalBounds().withTrimmedTop (84).contains (ed.getLocalArea (item, item->getLocalBounds()));
    check (lifeSize && all && ed.getBoardScale() < 0.8, "scrolling down goes past exactly 100% until the whole board shows (" + String (ed.getBoardScale(), 2) + "x)");
    for (int i = 0; i < 80; ++i)
        dl4.mouseWheelMove (scrollAt (dl4, spot, now += 16), wheel (0.0f, 0.04f));
    check (std::abs (ed.getBoardScale() - 3.0) < 0.01, "and up goes as far as three times life-size");

    // a wheel with clicks
    ed.setFitBoard (false);
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 1000), wheel (0.0f, 0.004f, false));
    const auto click = ed.getBoardScale();
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 1000), wheel (0.0f, -0.23f, false));
    check (click > 1.08 && click < 1.2 && ed.getBoardScale() >= 0.9 && ed.getBoardScale() <= 1.0, "one click of a mouse wheel is a step of about a tenth (" + String (click, 2) + "x)");

    // sideways: moves, and goes on moving when the fingers drift
    ed.setFitBoard (false);
    ed.getViewport().setViewPosition (200, 0);
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 1000), wheel (-0.05f, 0.01f));
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 16), wheel (-0.05f, 0.06f));
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 16), wheel (-0.05f, 0.0f, true, true));
    check (juce::exactlyEqual (ed.getBoardScale(), 1.0) && std::abs (ed.getViewport().getViewPositionX() - 277) <= 2, "scrolling sideways moves the board instead (to " + String (ed.getViewport().getViewPositionX()) + ")");
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 40), wheel (0.002f, 0.05f));
    check (ed.getBoardScale() > 1.05, "the next movement of the fingers can zoom again right away");
    ed.setFitBoard (false);
    ed.getViewport().setViewPosition (200, 0);
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 1000, juce::ModifierKeys::altModifier), wheel (0.0f, -0.1f));
    check (juce::exactlyEqual (ed.getBoardScale(), 1.0), "with the option key held it only moves");
    dl4.mouseMagnify (scrollAt (dl4, spot, now += 1000), 1.5f);
    check (std::abs (ed.getBoardScale() - 1.5) < 0.01, "pinching zooms too");

    // dragging the board itself
    ed.setFitBoard (false);
    ed.getViewport().setViewPosition (200, 0);
    const juce::Point<float> gap (juce::Point<int> (board.getItems()[0]->getRight() + 8, 200).toFloat());
    board.mouseDown (mouseAt (board, gap, gap));
    board.mouseDrag (mouseAt (board, gap.translated (-120.0f, 0.0f), gap));
    check (ed.getViewport().getViewPositionX() == 320, "dragging the board moves it along (" + String (ed.getViewport().getViewPositionX()) + ")");
    board.mouseUp (mouseAt (board, gap, gap));

    // Fit
    ed.setFitBoard (true);
    const auto fitted = ed.getBoardScale();
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 1000), wheel (0.0f, -0.04f));
    check (fitted < 1.0 && ed.getBoardScale() >= fitted - 1e-6 - 0.2 && ed.getBoardScale() <= fitted + 1e-6, "zooming out from Fit");
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 16), wheel (0.0f, 0.2f));
    check (! ed.isFitting() && ed.getBoardScale() > fitted, "zooming in leaves Fit");
    board.onZoomIn (3);
    check (juce::exactlyEqual (ed.getBoardScale(), 1.0), "double-clicking a pedal goes back to life-size");

    // the button that shows the zoom
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 1000), wheel (0.0f, 0.1f));
    std::vector<juce::TextButton*> buttons;
    collect (ed, buttons);
    const auto percent = std::find_if (buttons.begin(), buttons.end(), [] (auto* b) { return b->isVisible() && b->getButtonText() == "117%"; });
    check (percent != buttons.end(), "the zoom shows in a corner of the board");
    if (percent != buttons.end())
        (*percent)->onClick();
    check (juce::exactlyEqual (ed.getBoardScale(), 1.0), "a click on it goes back to 100%");

    // closed and opened again
    dl4.mouseWheelMove (scrollAt (dl4, spot, now += 1000), wheel (0.0f, 0.2f));
    const auto scale = ed.getBoardScale();
    const auto position = ed.getViewport().getViewPosition();
    editor.reset();
    PedalEditor again (p);
    check (std::abs (again.getBoardScale() - scale) < 1e-6 && again.getViewport().getViewPosition().getDistanceFrom (position) <= 1, "the same view when the window is opened again");
}

/** On every panel: each control can be mapped, the scroll wheel never turns it, and neither does a right-click. */
void everyControl()
{
    std::cout << "Every control on every pedal\n";
    juce::StringArray unmapped, turned, menuless;
    int controlCount = 0;
    std::set<int> seen;
    for (int t = 0; t < (int) pe::getPedalTypes().size(); ++t)
    {
        const auto& info = pe::getPedalTypes()[(size_t) t].info;
        PedalProcessor p;
        p.addPedal (t);
        pe::BoardComponent board (p);
        board.setSize (1200, 700);
        float zoomed = 1.0f;
        board.onZoom = [&] (float factor, juce::Point<float>) { zoomed *= factor; };
        int asked = -1;
        board.getModulation().onMenu = [&] (int target) { asked = target; };

        std::set<int> targets;
        const auto valueOf = [&] (int target) { return p.getTargetParam (target)->getValue(); };
        int now = 1000;
        for (auto* control : controlsOn (board))
        {
            const auto target = pe::getModTarget (*control);
            targets.insert (target);
            ++controlCount;
            const auto was = valueOf (target);
            const auto middle = control->getLocalBounds().toFloat().getCentre();
            zoomed = 1.0f;
            for (int i = 0; i < 4; ++i)
                control->mouseWheelMove (scrollAt (*control, middle, now += 16), wheel (0.0f, 0.1f));
            if (std::abs (valueOf (target) - was) > 1e-6f || zoomed < 1.5f)
                turned.add (info.id + " " + p.getTargetName (target));
            asked = -1;
            const auto right = mouseAt (*control, middle, middle, 1, juce::ModifierKeys::rightButtonModifier);
            control->mouseDown (right);
            control->mouseDrag (mouseAt (*control, middle.translated (0.0f, -30.0f), middle, 1, juce::ModifierKeys::rightButtonModifier));
            control->mouseUp (right);
            if (std::abs (valueOf (target) - was) > 1e-6f || asked != target)
                menuless.add (info.id + " " + p.getTargetName (target));
        }
        for (int k = 0; k < (int) info.knobs.size(); ++k)
            if (targets.count (T::knob (0, k)) == 0 && ! info.knobs[(size_t) k].isText)
                unmapped.add (info.id + ": " + info.knobs[(size_t) k].name);
        if (targets.count (T::onOff (0)) == 0)
            unmapped.add (info.id + ": on/off");
    }
    check (unmapped.isEmpty(), "all " + String (controlCount) + " of them can be mapped " + unmapped.joinIntoString (", "));
    check (turned.isEmpty(), "scrolling over any of them zooms the board and leaves it alone " + turned.joinIntoString (", "));
    check (menuless.isEmpty(), "a right-click asks what should move it and leaves it alone " + menuless.joinIntoString (", "));
}

/** The panels are kept as pictures: once its switches and lights have changed, a pedal has to look like one that has just
    been drawn, at life-size and after zooming. */
void keptPictures()
{
    std::cout << "Panels kept as pictures\n";
    juce::StringArray stale, dark;
    const auto apart = [] (const juce::Image& a, const juce::Image& b)
    {
        if (a.getBounds() != b.getBounds())
            return 1.0e9;
        const juce::Image::BitmapData x (a, juce::Image::BitmapData::readOnly), y (b, juce::Image::BitmapData::readOnly);
        int most = 0;
        for (int row = 0; row < a.getHeight(); ++row)
            for (int i = 0; i < a.getWidth() * x.pixelStride; ++i)
                most = juce::jmax (most, std::abs ((int) x.getLinePointer (row)[i] - (int) y.getLinePointer (row)[i]));
        return (double) most;
    };
    for (int t = 0; t < (int) pe::getPedalTypes().size(); ++t)
    {
        const auto& info = pe::getPedalTypes()[(size_t) t].info;
        PedalProcessor p;
        p.addPedal (t);
        pe::PedalLookAndFeel look;
        const auto shoot = [&look] (pe::BoardComponent& board, float scale)
        {
            board.setLookAndFeel (&look);
            board.setSize (1000, 700);
            auto& item = *board.getItems()[0];
            auto image = item.createComponentSnapshot (item.getLocalBounds(), true, scale);
            board.setLookAndFeel (nullptr);
            return image;
        };
        pe::BoardComponent kept (p);
        const auto before = shoot (kept, 1.0f);
        for (int k = 0; k < (int) info.knobs.size(); ++k)
            if (p.isTwoWay (T::knob (0, k)))
            {
                auto* param = p.getTargetParam (T::knob (0, k));
                param->setValueNotifyingHost (param->getValue() >= 0.25f ? 0.0f : info.knobs[(size_t) k].hasHold ? 0.5f : 1.0f);
            }
        set (p, P::bypassParamId (0), 1.0f);
        const auto after = shoot (kept, 1.0f);
        const auto differs = [&]
        {
            pe::BoardComponent fresh (p);
            // (a light that wasn't drawn again is off by a hundred or more; the edge of a part that was, by a few)
            return apart (shoot (kept, 1.0f), shoot (fresh, 1.0f)) > 24.0 || apart (shoot (kept, 1.4f), shoot (fresh, 1.4f)) > 24.0;
        };
        bool same = ! differs();
        for (int tries = 0; ! same && tries < 25; ++tries) // lamps that follow the sound only change when their timer gets round to it
        {
            juce::Thread::sleep (20);
            juce::Timer::callPendingTimersSynchronously();
            same = ! differs();
        }
        if (! same)
            stale.add (info.id);
        if (apart (before, after) < 20.0)
            dark.add (info.id);
    }
    check (stale.isEmpty(), "every light that changes is drawn again " + stale.joinIntoString (", "));
    check (dark.size() <= 2, "(and switching a pedal off does show, " + String (dark.size()) + " apart: " + dark.joinIntoString (", ") + ")");
}

void mapping()
{
    std::cout << "Mapping on the board\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.addPedal (typeOf ("kloncentaur"));
    p.addPedal (typeOf ("autopilot"));
    p.addSplitter (1);
    PedalEditor ed (p);
    ed.setZoom (1.0);
    ed.setSize (1400, 620);
    check (! ed.isStripOpen(), "the strip starts closed");
    ed.setStripOpen (true);
    check (ed.getStrip() != nullptr && ed.getHeight() == 620 + pe::ModStrip::height && ed.getStrip()->getBottom() == ed.getHeight(), "opened, it goes under the board and the window grows by its height (" + String (ed.getHeight()) + ")");

    auto& board = ed.getBoard();
    auto& view = board.getModulation();
    std::vector<juce::Component*> all;
    collect (static_cast<juce::Component&> (board), all);
    const auto spotOf = [&] (int target) -> juce::Component*
    {
        all.clear();
        collect (static_cast<juce::Component&> (board), all);
        juce::Component* control = nullptr;
        for (auto* c : all)
            if (pe::getModTarget (*c) == target)
                control = c;
        for (auto* c : all)
            if (control != nullptr && c->getName() == "Mod spot" && c->getParentComponent() == control->getParentComponent() && c->getBounds().getCentre().getDistanceFrom (control->getBounds().getCentre()) <= 1)
                return c;
        return nullptr;
    };
    const auto gain = T::knob (0, 0);
    auto* spot = spotOf (gain);
    check (spot != nullptr && ! spot->isVisible(), "nothing shows on a knob that nothing moves");
    const auto middle = spot->getLocalBounds().toFloat().getCentre();
    // what a click in the middle of a control lands on
    const auto clicked = [&] (juce::Component& s) { return s.getParentComponent()->getComponentAt (s.getBounds().getCentre()); };
    p.addLink (3, gain);
    view.refreshNow();
    check (spot->isVisible() && pe::getModTarget (*clicked (*spot)) == gain, "a linked knob shows its ring and can still be turned by hand");
    p.undo();
    ed.refreshNow();
    spot = spotOf (gain);

    view.setMapping (0);
    check (spot->isVisible() && clicked (*spot) == spot, "MAP on: it lights up and takes the click");
    const auto stood = p.getTargetParam (gain)->getValue();
    spot->mouseDown (mouseAt (*spot, middle, middle));
    check (juce::exactlyEqual (p.getLinks().get (0, gain), 0.25f), "a click links LFO 1 to it");
    spot->mouseDrag (mouseAt (*spot, middle.translated (0.0f, -40.0f), middle));
    check (std::abs (p.getLinks().get (0, gain) - 0.5f) < 1e-6f, "dragging up sends it further (" + String (p.getLinks().get (0, gain), 2) + ")");
    spot->mouseDrag (mouseAt (*spot, middle.translated (0.0f, 80.0f), middle));
    check (std::abs (p.getLinks().get (0, gain) + 0.25f) < 1e-6f, "and down past zero the other way");
    spot->mouseUp (mouseAt (*spot, middle, middle));
    check (juce::exactlyEqual (p.getTargetParam (gain)->getValue(), stood), "the knob itself stays where it was");
    p.undo();
    check (p.getLinks().isEmpty(), "one undo takes the link and the drag back together");
    p.redo();
    ed.refreshNow();
    spot = spotOf (gain);
    check (p.getLinks().has (0, gain) && spot != nullptr, "and redo");
    spot->mouseDoubleClick (mouseAt (*spot, middle, middle, 2));
    check (p.getLinks().isEmpty(), "a double-click unlinks it");

    // the Autopilot's row of Curve buttons counts as one control; so do switches and the Mixer's knobs
    view.setMapping (pe::kEnvelope);
    for (const auto target : { T::knob (1, 0), T::onOff (0), T::split (P::mixBlend) })
    {
        auto* s = spotOf (target);
        check (s != nullptr && s->isVisible(), "can be mapped: " + p.getTargetName (target));
        if (s != nullptr)
            s->mouseDown (mouseAt (*s, middle, middle));
    }
    check (p.getLinks().all().size() == 3, "three links for the envelope");
    view.setMapping (-1);

    // the list
    std::vector<juce::Component*> parts;
    collect (static_cast<juce::Component&> (*ed.getStrip()), parts);
    const auto found = std::find_if (parts.begin(), parts.end(), [] (auto* c) { return c->getName() == "Links"; });
    check (found != parts.end(), "the strip lists them");
    auto& list = **found;
    view.refreshNow();
    const juce::Point<float> amount ((float) list.getWidth() - 50.0f, 11.0f), cross ((float) list.getWidth() - 11.0f, 11.0f);
    const auto first = p.getLinks().all().front();
    list.mouseDown (mouseAt (list, amount, amount));
    list.mouseDrag (mouseAt (list, amount.translated (16.0f, 0.0f), amount));
    list.mouseUp (mouseAt (list, amount, amount));
    check (std::abs (p.getLinks().get (first.source, first.target) - first.amount - 0.1f) < 1e-5f, "dragging an amount there changes it (" + String (p.getLinks().get (first.source, first.target), 2) + ")");
    p.undo();
    check (juce::exactlyEqual (p.getLinks().get (first.source, first.target), first.amount), "with one undo step");
    ed.refreshNow();
    view.refreshNow();
    list.mouseDown (mouseAt (list, cross, cross));
    check (p.getLinks().all().size() == 2 && ! p.getLinks().has (first.source, first.target), "its cross unlinks it");

    // seen moving with Logic stopped
    const auto was = view.getPosition (0);
    juce::Thread::sleep (240);
    view.refreshNow();
    juce::Thread::sleep (60);
    view.refreshNow();
    check (view.getPosition (0) > was, "the LFOs can be seen running while Logic isn't");

    // closing it
    view.setMapping (2);
    ed.setStripOpen (false);
    check (ed.getHeight() == 620 && view.getMapping() < 0, "closed, the window is as it was and mapping stops");
    ed.setStripOpen (true);
    ed.setZoom (1.5);
    ed.setStripOpen (false);
    ed.setZoom (1.0);
    check (ed.getHeight() == 620, "also after a change of zoom in between (" + String (ed.getHeight()) + ")");
}

void limiterControls()
{
    std::cout << "The limiter in the window\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    PedalEditor ed (p);
    std::vector<juce::Button*> buttons;
    collect (ed, buttons);
    const auto limiter = std::find_if (buttons.begin(), buttons.end(), [] (auto* b) { return b->getName() == "LIMITER"; });
    check (limiter != buttons.end() && ! (*limiter)->getToggleState(), "its button is there, and off");
    set (p, P::limiterParamId (P::limiterOn), 1.0f);
    check ((*limiter)->getToggleState(), "and follows Logic's automation");
    set (p, P::limiterParamId (P::limiterThreshold), -20.0f);
    std::vector<pe::ReductionMeter*> meters;
    collect (ed, meters);
    renderRms (p, 0.5f);
    meters[0]->advance (0.033f);
    check (meters[0]->getShownDb() > 10.0f, "the GR meter shows how far it turns down (" + String (meters[0]->getShownDb(), 1) + " dB)");
    // nothing overlaps in the bar, down to the narrowest window
    juce::StringArray clashes;
    for (const auto width : { 746, 800, 900, 1040, 1500 })
    {
        ed.setZoom (1.0);
        ed.setSize (width, 520);
        auto* bar = (*limiter)->getParentComponent();
        for (auto* a : bar->getChildren())
            for (auto* b : bar->getChildren())
                if (a < b && a->isVisible() && b->isVisible() && a->getBottom() <= 84 && b->getBottom() <= 84 && a->getBounds().getIntersection (b->getBounds()).getHeight() > 3
                    && a->getBounds().getIntersection (b->getBounds()).getWidth() > 0)
                    clashes.add (String (width) + ": " + a->getBounds().toString() + " / " + b->getBounds().toString());
        for (auto* a : bar->getChildren())
            if (a->isVisible() && a->getBottom() <= 84 && (a->getX() < 0 || a->getWidth() < 20))
                clashes.add (String (width) + ": " + a->getBounds().toString());
    }
    check (clashes.isEmpty(), "nothing in the top bar overlaps, from 746 to 1500 px " + clashes.joinIntoString ("; "));
}

/** The same through a real window, there for a second and all but invisible: whether the wheel, a pinch, clicks and drags
    end up at the right place. (By hand, with --window-events: it needs a screen, and has to lie on top on it.) */
void throughAWindow()
{
    std::cout << "Real window events\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    for (const char* id : { "kloncentaur", "line6dl4", "bosshm2" })
        p.addPedal (typeOf (id));
    PedalEditor ed (p);
    ed.setZoom (1.25); // (the whole interface larger: positions have to survive two scales)
    ed.setFitBoard (false);
    ed.addToDesktop (juce::ComponentPeer::windowIsTemporary | juce::ComponentPeer::windowIgnoresKeyPresses);
    ed.setAlpha (0.02f);
    ed.setAlwaysOnTop (true);
    ed.setTopLeftPosition (60, 60);
    ed.setVisible (true);
   #if JUCE_MAC
    CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.3, false); // it takes the system a moment to put it there
   #endif
    auto* peer = ed.getPeer();
    check (peer != nullptr, "a window");
    if (peer == nullptr)
        return;
    auto& board = ed.getBoard();
    auto& view = board.getModulation();
    const auto mouse = juce::MouseInputSource::InputSourceType::mouse;
    auto time = juce::Time::currentTimeMillis();
    const auto send = [&] (juce::Point<float> at, juce::ModifierKeys mods = {}) { peer->handleMouseEvent (mouse, at, mods, 0.0f, 0.0f, time += 20); };
    const auto roll = [&] (juce::Point<float> at, juce::MouseWheelDetails w) { send (at); peer->handleMouseWheel (mouse, at, time += 16, w); };
    const auto controlFor = [&] (int target) -> juce::Component&
    {
        for (auto* c : controlsOn (board))
            if (pe::getModTarget (*c) == target)
                return *c;
        return board;
    };
    const auto placeOf = [&] (int target) { auto& c = controlFor (target); return ed.getLocalPoint (&c, c.getLocalBounds().toFloat().getCentre()); };
    const auto gain = T::knob (0, 0), treble = T::knob (0, 1);
    const auto value = [&] (int target) { return p.getTargetParam (target)->getValue(); };

    const auto at = placeOf (gain);
    const auto was = value (gain);
    for (int i = 0; i < 6; ++i)
        roll (at, wheel (0.0f, 0.05f));
    check (std::abs (ed.getBoardScale() - std::exp (1.6 * 0.3)) < 0.01 && juce::exactlyEqual (value (gain), was), "scrolling with the mouse on a knob zooms (" + String (ed.getBoardScale(), 2) + "x) and doesn't turn it");
    check (placeOf (gain).getDistanceFrom (at) < 4.0f, "and the knob stays under the mouse (" + String (placeOf (gain).getDistanceFrom (at), 1) + " px off)");
    peer->handleMagnifyGesture (mouse, at, time += 500, 0.8f);
    check (ed.getBoardScale() < 1.4, "a pinch zooms out again (" + String (ed.getBoardScale(), 2) + "x)");
    ed.setFitBoard (false);
    ed.getViewport().setViewPosition (0, 0);

    // turning a knob still works as always
    auto k = placeOf (gain);
    send (k);
    send (k, juce::ModifierKeys::leftButtonModifier);
    for (int i = 1; i <= 10; ++i)
        send (k.translated (0.0f, -4.0f * (float) i), juce::ModifierKeys::leftButtonModifier);
    send (k.translated (0.0f, -40.0f));
    check (value (gain) > was + 0.05f, "dragging a knob turns it (" + String (was, 2) + " to " + String (value (gain), 2) + ")");

    int asked = -1;
    view.onMenu = [&] (int target) { asked = target; };
    const auto turned = value (treble);
    k = placeOf (treble);
    send (k);
    send (k, juce::ModifierKeys::rightButtonModifier);
    send (k);
    check (asked == treble && juce::exactlyEqual (value (treble), turned), "a right-click on another opens its menu");

    // a pedal by its body
    auto& first = *board.getItems()[0];
    k = ed.getLocalPoint (&first, juce::Point<float> (30.0f, (float) first.getHeight() - 16.0f));
    send (k);
    send (k, juce::ModifierKeys::leftButtonModifier);
    for (int i = 1; i <= 30; ++i) // (past the middle of the DL4, which is wide)
        send (k.translated (30.0f * (float) i, 0.0f), juce::ModifierKeys::leftButtonModifier);
    send (k.translated (900.0f, 0.0f));
    check (rowString (p) != "kloncentaur line6dl4 bosshm2" && p.getUndoName() == "Move Centaur", "dragging a pedal by its body moves it: " + rowString (p));
    p.undo();
    ed.refreshNow();
    ed.getViewport().setViewPosition (0, 0);

    // mapping
    ed.setStripOpen (true);
    std::vector<juce::TextButton*> buttons;
    collect (ed, buttons);
    const auto map = std::find_if (buttons.begin(), buttons.end(), [] (auto* b) { return b->getButtonText() == "MAP"; });
    (*map)->onClick();
    check (view.getMapping() == 0, "MAP on the first LFO");
    k = placeOf (treble);
    send (k);
    send (k, juce::ModifierKeys::leftButtonModifier);
    for (int i = 1; i <= 10; ++i)
        send (k.translated (0.0f, -4.0f * (float) i), juce::ModifierKeys::leftButtonModifier);
    send (k.translated (0.0f, -40.0f));
    const auto amount = p.getLinks().get (0, treble);
    check (p.getLinks().has (0, treble) && amount > 0.3f && juce::exactlyEqual (value (treble), turned), "a click and a drag on a knob link it (" + pe::modAmountText (amount) + ") and don't turn it");
    ed.setFitBoard (true); // (the third pedal is off to the right otherwise)
    k = placeOf (T::onOff (2));
    send (k);
    send (k, juce::ModifierKeys::leftButtonModifier);
    send (k);
    check (p.getLinks().has (0, T::onOff (2)) && value (T::onOff (2)) < 0.5f, "a click on a stomp switch links it without stepping on it");
    const auto scale = ed.getBoardScale();
    roll (placeOf (treble), wheel (0.0f, 0.1f));
    check (ed.getBoardScale() > scale, "and the board still zooms");
    (*map)->onClick();
    ed.setFitBoard (false);
    ed.getViewport().setViewPosition (0, 0);
    k = placeOf (treble);
    send (k);
    send (k, juce::ModifierKeys::leftButtonModifier);
    for (int i = 1; i <= 10; ++i)
        send (k.translated (0.0f, -4.0f * (float) i), juce::ModifierKeys::leftButtonModifier);
    send (k.translated (0.0f, -40.0f));
    check (value (treble) > turned + 0.03f, "with MAP off the linked knob turns by hand again");
    view.onMenu = nullptr;
    ed.removeFromDesktop();
}
} // namespace
} // namespace modtests

/** Independent parts, to run side by side. */
constexpr int modulationTestParts = 12;
static void modulationTests (int part)
{
    using namespace modtests;
    switch (part)
    {
        case 0: limiting(); shapes(); linkingWhilePlaying(); break;
        case 1: moving(); timing(); following(); break;
        case 2: flipping(); routing(); keeping(); break;
        case 3: zoomingTheBoard(); mapping(); limiterControls(); everyControl(); break;
        case 4: keptPictures(); break;
        default: everyPedal (part - 5, modulationTestParts - 5); break;
    }
}
