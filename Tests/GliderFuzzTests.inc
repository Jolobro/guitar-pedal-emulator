// Glider Fuzz tests. Included by EngineTests.cpp (uses its helpers; run alone with --gliderfuzz).

namespace gliderfuzztests
{
namespace
{
using juce::String;
using Samples = std::vector<double>;
using K = pe::GliderFuzz::Knob;

//==============================================================================
// The sound to match, written out from its formula alone. Nothing in this part comes from the pedal:
//
//     y = 0.11 * LP3500 (tanh (6 * LP5000 (tanh (30 * HP100 (x)))))
//
// with the filters that Web Audio makes and each tanh at four times the rate. The listening page it comes from, played by
// Chrome, gives the same to within -100 dB (checked on 2026-12-30 with two guitar recordings).

/** A Web Audio BiquadFilterNode at its default Q, which it takes to be one decibel. */
void webFilter (Samples& x, bool keepsHighs, double hz, double rate)
{
    const auto w = juce::MathConstants<double>::twoPi * hz / rate, c = std::cos (w), alpha = std::sin (w) / (2.0 * std::pow (10.0, 1.0 / 20.0));
    const auto a0 = 1.0 + alpha, b1 = (keepsHighs ? -1.0 - c : 1.0 - c) / a0, b0 = 0.5 * std::abs (b1), a1 = -2.0 * c / a0, a2 = (1.0 - alpha) / a0;
    double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
    for (auto& v : x)
    {
        const auto y = b0 * v + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2;
        x2 = std::exchange (x1, v);
        y2 = std::exchange (y1, y);
        v = y;
    }
}

double bessel (double x) // I0, for the Kaiser window
{
    double sum = 1.0, term = 1.0;
    for (int i = 1; i < 40; ++i)
        sum += term *= juce::square (0.5 * x / i);
    return sum;
}

/** A Web Audio WaveShaperNode with a tanh in it: between two long symmetrical filters, which leaves no delay. */
void webShaper (Samples& x, double drive)
{
    constexpr int reach = 192; // in quarters of a sample
    static const auto h = []
    {
        Samples taps;
        for (int i = -reach; i <= reach; ++i)
        {
            const auto t = juce::MathConstants<double>::twoPi * 0.47 / 4.0 * i;
            taps.push_back ((i == 0 ? 1.0 : std::sin (t) / t) * bessel (8.0 * std::sqrt (1.0 - juce::square ((double) i / reach))));
        }
        const auto sum = std::accumulate (taps.begin(), taps.end(), 0.0);
        for (auto& t : taps)
            t /= sum;
        return taps;
    }();
    const int n = (int) x.size();
    Samples fine;
    for (int i = 0; i < 4 * n; ++i)
    {
        double sum = 0.0;
        for (int j = juce::jmax (0, (i - reach + 3) / 4); j < n && 4 * j <= i + reach; ++j)
            sum += x[(size_t) j] * h[(size_t) (reach + i - 4 * j)];
        fine.push_back (std::tanh (drive * 4.0 * sum));
    }
    for (int i = 0; i < n; ++i)
    {
        double sum = 0.0;
        for (int k = juce::jmax (0, 4 * i - reach); k <= juce::jmin (4 * n - 1, 4 * i + reach); ++k)
            sum += fine[(size_t) k] * h[(size_t) (reach + k - 4 * i)];
        x[(size_t) i] = sum;
    }
}

Samples page (Samples x, double rate, double fuzz = 30.0, double tone = 3500.0, double level = 0.11)
{
    webFilter (x, true, 100.0, rate);
    webShaper (x, fuzz);
    webFilter (x, false, 5000.0, rate);
    webShaper (x, 6.0);
    webFilter (x, false, tone, rate);
    for (auto& v : x)
        v *= level;
    return x;
}

//==============================================================================
double rms (const Samples& x, size_t from = 0) { double sum = 0.0; for (auto i = from; i < x.size(); ++i) sum += x[i] * x[i]; return std::sqrt (sum / (double) (x.size() - from)); }
double dB (double a, double b) { return 20.0 * std::log10 (juce::jmax (1.0e-12, a) / juce::jmax (1.0e-12, b)); }

/** Strummed chords with the page's peaks, -7.5 dBFS. */
Samples strums (double seconds, double rate)
{
    static constexpr double chords[2][5] = { { 82.41, 123.47, 164.81, 207.65, 246.94 }, { 110.0, 164.81, 220.0, 277.18, 329.63 } };
    Samples x;
    auto peak = 0.0;
    for (int i = 0; i < (int) (seconds * rate); ++i)
    {
        const auto t = i / rate, since = std::fmod (t, 0.45);
        auto v = 0.0;
        for (int string = 0; string < 5; ++string)
            for (int h = 1; h <= 12; ++h)
                v += std::sin (juce::MathConstants<double>::twoPi * h * chords[(int) (t / 0.45) % 2][string] * (1.0 + 0.0004 * string) * t) / h * std::exp (-(1.5 + 0.6 * h) * since);
        x.push_back (v * juce::jmin (1.0, since * 300.0));
        peak = juce::jmax (peak, std::abs (x.back()));
    }
    for (auto& v : x)
        v *= juce::Decibels::decibelsToGain (-7.5) / peak;
    return x;
}

/** The pedal on one channel. knobsAt may turn the knobs from block to block. */
Samples through (pe::GliderFuzz& pedal, const Samples& x, const std::function<pe::KnobValues (int)>& knobsAt, double rate, int block = 512)
{
    pedal.prepare (rate, block, 1);
    juce::AudioBuffer<float> b (1, (int) x.size());
    for (int i = 0; i < b.getNumSamples(); ++i)
        b.setSample (0, i, (float) x[(size_t) i]);
    for (int s = 0; s < b.getNumSamples(); s += block)
        pedal.process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (block, b.getNumSamples() - s)), knobsAt (s));
    return { b.getReadPointer (0), b.getReadPointer (0) + b.getNumSamples() };
}
Samples through (const Samples& x, const pe::KnobValues& k, double rate, int block = 512)
{
    pe::GliderFuzz pedal;
    return through (pedal, x, [&] (int) { return k; }, rate, block);
}

/** x that many samples later, fractions too. */
Samples delayed (const Samples& x, double by)
{
    constexpr int reach = 24;
    const auto whole = (int) std::floor (by);
    std::array<double, 2 * reach> taps {};
    for (int k = 0; k < 2 * reach; ++k)
    {
        const auto t = (double) (k - reach + 1) - (by - whole), w = juce::MathConstants<double>::pi * t; // from the point asked for
        taps[(size_t) k] = (std::abs (t) < 1.0e-9 ? 1.0 : std::sin (w) / w) * (std::abs (t) < reach ? 0.5 + 0.5 * std::cos (w / reach) : 0.0);
    }
    Samples y (x.size());
    for (int i = 0; i < (int) x.size(); ++i)
        for (int k = 0; k < 2 * reach; ++k)
            if (const int from = i - whole - (k - reach + 1); juce::isPositiveAndBelow (from, (int) x.size()))
                y[(size_t) i] += taps[(size_t) k] * x[(size_t) from];
    return y;
}

struct Difference
{
    double late, level, octave, rest; // samples; dB; dB, the worst octave from 63 Hz to 16 kHz; dB, what's left when one is taken from the other
    String text() const { return "level " + String (level, 3) + " dB, no octave more than " + String (octave, 3) + " dB off, " + String (juce::roundToInt (rest)) + " dB left over, " + String (late, 2) + " samples late"; }
};
Difference compare (const Samples& wanted, const Samples& got, double rate, double expectedLate)
{
    const auto left = [&] (double late)
    {
        const auto w = delayed (wanted, late);
        double sum = 0.0;
        for (size_t i = 2000; i < w.size(); ++i)
            sum += juce::square (got[i] - w[i]);
        return sum;
    };
    auto a = expectedLate - 1.5, b = expectedLate + 1.5;
    for (int i = 0; i < 14; ++i) // closing in on the delay with the least left over
        if (const auto early = a + (b - a) / 3.0, later = b - (b - a) / 3.0; left (early) < left (later))
            b = later;
        else
            a = early;
    const auto late = 0.5 * (a + b);
    const auto w = delayed (wanted, late);

    constexpr int order = 15, size = 1 << order;
    const auto spectrum = [&] (const Samples& x)
    {
        std::vector<float> s ((size_t) (2 * size));
        for (int i = 0; i < size && 2000 + i < (int) x.size(); ++i)
            s[(size_t) i] = (float) (x[(size_t) (2000 + i)] * (0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * i / size)));
        juce::dsp::FFT (order).performFrequencyOnlyForwardTransform (s.data());
        return s;
    };
    const auto p = spectrum (w), q = spectrum (got);
    auto worst = 0.0;
    for (auto hz = 63.0; hz < 8500.0; hz *= 2.0)
    {
        double e = 0.0, f = 0.0;
        for (int i = (int) (hz / rate * size); i < (int) (2.0 * hz / rate * size); ++i)
            e += juce::square ((double) p[(size_t) i]), f += juce::square ((double) q[(size_t) i]);
        worst = juce::jmax (worst, std::abs (10.0 * std::log10 (f / e)));
    }
    return { late, dB (rms (got, 2000), rms (w, 2000)), worst, 10.0 * std::log10 (left (late) / (juce::square (rms (w, 2000)) * (double) (w.size() - 2000))) };
}

//==============================================================================
void sound()
{
    const auto k = defaultsFor ("gliderfuzz");
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto x = strums (rate > 100000.0 ? 0.3 : 0.9, rate);
        pe::GliderFuzz pedal;
        const auto y = through (pedal, x, [&] (int) { return k; }, rate);
        const auto d = compare (page (x, rate), y, rate, pedal.latencySamples());
        check (std::abs (d.level) < 0.005 && d.octave < 0.05 && d.rest < -45.0, "at " + String (rate / 1000.0, 1) + " kHz it's the page's sound: " + d.text());
        check (std::abs (d.late - pedal.latencySamples()) <= 0.5, "  and says how late it is (" + String (pedal.latencySamples()) + ")");
        if (rate > 48000.0)
            continue;
        const auto louder = dB (rms (y), rms (x));
        check (std::abs (louder) < 6.0, "  about as loud as the clean guitar (" + String (louder, 1) + " dB)");
    }
}

void knobs()
{
    const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType ("gliderfuzz")].info;
    const auto text = [&] (int k, float v) { return info.knobs[(size_t) k].format (v); };
    check (text (K::fuzz, 0.5f) == "30x" && text (K::tone, 0.5f) == "3.5 kHz" && text (K::level, 0.5f) == "0.0 dB", "all three at noon: " + text (K::fuzz, 0.5f) + ", " + text (K::tone, 0.5f) + ", " + text (K::level, 0.5f));
    for (const auto& knob : info.knobs)
        check (juce::exactlyEqual (knob.defaultValue, 0.5f), knob.name + " starts at noon");

    const auto with = [] (float f, float t, float l) { auto k = defaultsFor ("gliderfuzz"); k[K::fuzz] = f; k[K::tone] = t; k[K::level] = l; return k; };
    const auto x = strums (0.9, 48000.0);
    struct Ends { pe::KnobValues k; double fuzz, tone, level; const char* what; };
    for (const auto& e : { Ends { with (0.0f, 0.0f, 0.25f), 1.0, 800.0, 0.11 * 0.25, "Fuzz 1x, Tone 800 Hz, Level -12 dB" }, { with (1.0f, 1.0f, 1.0f), 300.0, 12000.0, 0.11 * 4.0, "Fuzz 300x, Tone 12 kHz, Level +12 dB" } })
    {
        const auto d = compare (page (x, 48000.0, e.fuzz, e.tone, e.level), through (x, e.k, 48000.0), 48000.0, 9.0);
        check (std::abs (d.level) < 0.01 && d.octave < 0.05 && d.rest < -25.0, String (e.what) + ": the formula with those numbers, " + d.text());
    }
    check (rms (through (x, with (0.5f, 0.5f, 0.0f), 48000.0)) < 1.0e-9, "Level fully left is silent");

    // turning one while a note sounds: nowhere a larger step than the note has at one of the two ends
    Samples note;
    for (int i = 0; i < 28800; ++i)
        note.push_back (0.2 * std::sin (0.02 * i));
    const auto largest = [] (const Samples& s) { auto most = 0.0; for (size_t i = 2400; i < s.size(); ++i) most = juce::jmax (most, std::abs (s[i] - s[i - 1])); return most; };
    for (int k = 0; k < 3; ++k)
    {
        auto low = defaultsFor ("gliderfuzz"), high = low;
        low[(size_t) k] = 0.0f;
        high[(size_t) k] = 1.0f;
        const auto usual = juce::jmax (largest (through (note, low, 48000.0)), largest (through (note, high, 48000.0)));
        pe::GliderFuzz pedal;
        const auto turned = largest (through (pedal, note, [&] (int s) { return s / 4800 % 2 == 0 ? low : high; }, 48000.0));
        pedal.setMoving (1u << k); // the same for an LFO, which it follows more closely
        const auto moved = largest (through (pedal, note, [&] (int s) { pedal.setMoving (1u << k); return s / 4800 % 2 == 0 ? low : high; }, 48000.0));
        check (turned < 1.05 * usual && moved < 1.05 * usual, info.knobs[(size_t) k].name + " turned from end to end and back: no click (" + String (turned / usual, 2) + ", and " + String (moved / usual, 2) + " with an LFO)");
    }
}

void engine()
{
    const auto k = defaultsFor ("gliderfuzz");
    const auto x = strums (0.5, 48000.0);
    const auto whole = through (x, k, 48000.0), single = through (x, k, 48000.0, 1);
    auto apart = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
        apart = juce::jmax (apart, std::abs (whole[i] - single[i]));
    check (apart < 1.0e-5, "one sample at a time, as in a feedback loop, it sounds the same (" + String (apart, 8) + " apart)");

    pe::GliderFuzz inLoop;
    const auto quick = through (inLoop, x, [&] (int) { inLoop.setInLoop (true); return k; }, 48000.0);
    check (inLoop.latencySamples() == 2 && std::abs (dB (rms (quick, 4800), rms (whole, 4800))) < 0.3,
           "in a loop it's " + String (inLoop.latencySamples()) + " samples late and just as loud (" + String (dB (rms (quick, 4800), rms (whole, 4800)), 2) + " dB)");

    // the light for the wave on the panel
    pe::GliderFuzz lit;
    auto rested = through (lit, Samples (4800, 0.0), [&] (int) { return k; }, 48000.0);
    const auto dark = lit.light (0);
    auto quiet = k;
    quiet[K::level] = 0.1f;
    through (lit, x, [&] (int) { return quiet; }, 48000.0);
    const auto bright = lit.light (0);
    auto ending = x;
    ending.resize (x.size() + 48000, 0.0);
    through (lit, ending, [&] (int) { return k; }, 48000.0);
    check (rms (rested) < 1.0e-9 && dark < 0.001f && bright > 0.6f && lit.light (0) < 0.01f,
           "its light follows the playing, whatever Level is (" + String (dark, 3) + " before, " + String (bright, 2) + " during, " + String (lit.light (0), 3) + " a second after)");

    const auto start = juce::Time::getMillisecondCounterHiRes();
    runPedal ("gliderfuzz", k, 10.0, [] (int i) { return pluck (i); });
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    check (ms < 600.0, "CPU: 10 s of stereo took " + String (juce::roundToInt (ms)) + " ms (" + String (ms / 100.0, 1) + "% of one core)");
}

void panel()
{
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.addPedal (pe::findPedalType ("gliderfuzz"));
    pe::PedalLookAndFeel look;
    pe::BoardComponent board (p);
    board.setLookAndFeel (&look);
    board.setSize (700, 520);
    auto& pedal = *board.getItems()[0];
    std::vector<juce::Component*> parts;
    boardui::collect (pedal, parts);
    const auto part = [&] (const char* name) { const auto it = std::find_if (parts.begin(), parts.end(), [&] (auto* c) { return c->getName() == name; }); return it != parts.end() ? *it : nullptr; };

    // the wave's part of the panel, once it has stopped changing; its light all told, and how much of it is elsewhere than in another picture
    const auto wave = [&] { return pedal.createComponentSnapshot ({ 10, 60, 244, 124 }, true, 1.0f).convertedToFormat (juce::Image::RGB); };
    const auto apart = [] (const juce::Image& a, const juce::Image& b)
    {
        auto sum = 0;
        for (int y = 0; y < a.getHeight(); ++y)
            for (int x = 0; x < a.getWidth(); ++x)
                sum += std::abs ((int) a.getPixelAt (x, y).getGreen() - (int) b.getPixelAt (x, y).getGreen());
        return (double) sum / (a.getWidth() * a.getHeight());
    };
    const auto tick = [] { juce::Thread::sleep (17); juce::Timer::callPendingTimersSynchronously(); };
    const auto settled = [&]
    {
        auto last = wave();
        for (int same = 0, i = 0; same < 3 && i < 90; ++i)
        {
            tick();
            auto now = wave();
            same = apart (now, last) < 1.0e-6 ? same + 1 : 0;
            last = std::move (now);
        }
        return last;
    };
    const auto light = [] (const juce::Image& a) { auto sum = 0.0; for (int y = 0; y < a.getHeight(); ++y) for (int x = 0; x < a.getWidth(); ++x) sum += a.getPixelAt (x, y).getPerceivedBrightness(); return sum / (a.getWidth() * a.getHeight()); };

    const auto resting = settled();
    const char* names[] { "Fuzz", "Tone", "Level" };
    for (int k = 0; k < 3; ++k)
    {
        auto* slider = dynamic_cast<juce::Slider*> (part (names[k]));
        auto* param = p.apvts.getParameter (PedalProcessor::knobParamId (0, k));
        String changes;
        bool all = slider != nullptr;
        for (const double v : { 0.1, 0.25, 0.9 })
        {
            if (slider != nullptr)
                slider->setValue (v, juce::sendNotificationSync);
            const auto much = apart (settled(), resting);
            all = all && std::abs (param->getValue() - (float) v) < 1.0e-4f && much > 1.5;
            changes << " " << String (much, 1);
        }
        if (slider != nullptr)
            slider->setValue (0.5, juce::sendNotificationSync);
        check (all && apart (settled(), resting) < 0.05, String (names[k]) + " on the panel turns the knob and changes the wave (by" + changes + "), and back");
    }

    auto* stomp = dynamic_cast<juce::Button*> (part ("Pedal"));
    check (stomp != nullptr, "the stomp switch is there");
    if (stomp != nullptr)
        stomp->setToggleState (true, juce::sendNotificationSync);
    const auto off = settled();
    check (p.apvts.getParameter (PedalProcessor::bypassParamId (0))->getValue() > 0.5f && light (off) < 0.85 * light (resting), "switched off, the wave fades to the clean note (light " + String (light (resting), 3) + " to " + String (light (off), 3) + ")");
    if (stomp != nullptr)
        stomp->setToggleState (false, juce::sendNotificationSync);
    settled();

    const auto played = strums (1.0, 48000.0);
    juce::MidiBuffer midi;
    int position = 0;
    const auto play = [&]
    {
        juce::AudioBuffer<float> b (2, 512);
        for (int i = 0; i < 512; ++i, ++position)
            for (int ch = 0; ch < 2; ++ch)
                b.setSample (ch, i, (float) played[(size_t) position % played.size()]);
        p.processBlock (b, midi);
    };
    for (int i = 0; i < 20; ++i)
    {
        play();
        play();
        tick();
    }
    const auto playing = wave();
    check (light (playing) > 1.15 * light (resting), "it lights up while the guitar plays (" + String (light (resting), 3) + " to " + String (light (playing), 3) + ")");

    // an LFO on Tone: the wave moves, the knob doesn't
    p.setLinkAmount (0, pe::ModTarget::knob (0, K::tone), 0.5f, false);
    p.apvts.getParameter (PedalProcessor::lfoParamId (0, PedalProcessor::lfoRate))->setValueNotifyingHost (0.6f);
    auto most = 0.0;
    auto last = wave();
    for (int i = 0; i < 60; ++i)
    {
        play();
        play();
        tick();
        if (i % 6 == 5)
        {
            auto now = wave();
            most = juce::jmax (most, apart (now, last));
            last = std::move (now);
        }
    }
    check (most > 2.0 && juce::exactlyEqual (p.apvts.getParameter (PedalProcessor::knobParamId (0, K::tone))->getValue(), 0.5f), "an LFO on Tone moves the wave while the knob stays put (by " + String (most, 1) + ")");
    board.setLookAndFeel (nullptr);
}
} // namespace
} // namespace gliderfuzztests

static void gliderFuzzTests()
{
    std::cout << "Glider Fuzz\n";
    gliderfuzztests::sound();
    gliderfuzztests::knobs();
    gliderfuzztests::engine();
    gliderfuzztests::panel();
}
