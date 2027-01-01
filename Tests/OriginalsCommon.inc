// What the tests of the pedals share that Jonah Audio designed on listening pages: Thin Ice, Murmuration, Twelve Clocks and All Clear on the first,
// Fault Line, Porch Light and Heliopause on the second. Included by EngineTests.cpp before them (uses its helpers). Each page's engine and the
// script that makes the numbers are in Tools/Originals and Tools/Originals2.

#include "Pedals/OriginalParts.h"

namespace originals
{
namespace
{
using juce::String;
using Sound = juce::AudioBuffer<float>;
using KnobsAt = std::function<pe::KnobValues (int sample)>;

/** Plucked chords, half a second each: what the page's numbers were made from. */
Sound chords (double seconds = 2.0, double rate = 44100.0, int channels = 2)
{
    static constexpr double notes[2][5] { { 138.59, 207.65, 277.18, 329.63, 493.88 }, { 103.83, 155.56, 207.65, 246.94, 369.99 } };
    Sound b (channels, (int) (seconds * rate));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const auto t = i / rate, since = std::fmod (t, 0.5);
        auto v = 0.0;
        for (int string = 0; string < 5; ++string)
            for (int h = 1; h <= 6; ++h)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * h * notes[(int) std::floor (t / 0.5) % 2][string] * t) / h * std::exp (-(1.5 + 0.6 * h) * since);
        for (int ch = 0; ch < channels; ++ch)
            b.setSample (ch, i, (float) (0.09 * v * juce::jmin (1.0, since * 300.0)));
    }
    return b;
}
Sound silence (double seconds, double rate = 44100.0, int channels = 2)
{
    Sound b (channels, (int) (seconds * rate));
    b.clear();
    return b;
}
/** The sound, and then nothing for a while. */
Sound andThenNothing (Sound b, double seconds, double rate = 44100.0)
{
    const auto length = b.getNumSamples();
    b.setSize (b.getNumChannels(), length + (int) (seconds * rate), true, true);
    return b;
}

/** One of the sounds that the user kept, as the positions of the pedal's first knobs. */
struct Setting
{
    const char* name;
    std::vector<float> knobs;
};
/** What the page's engine makes of two seconds of chords(): the level of each side, and eight samples in turn from the left and the right. */
struct Take
{
    float left, right;
    std::array<float, 8> samples;
};
struct Page { Take alone, held; }; // held: with the right stomp switch down from heldFrom to heldTo
constexpr int pageLength = 88192, heldFrom = 345 * 128, heldTo = 518 * 128;

/** What's needed to test one of them. */
struct Suspect
{
    String id;
    const std::vector<Setting>* settings;
    int hold; // the right stomp switch
    std::unique_ptr<pe::Pedal> make() const { return pe::getPedalTypes()[(size_t) pe::findPedalType (id)].create(); }
    String nameOf (size_t i) const { return (*settings)[i].name; }
    pe::KnobValues knobs (size_t i) const
    {
        auto k = defaultsFor (id);
        std::copy ((*settings)[i].knobs.begin(), (*settings)[i].knobs.end(), k.begin());
        return k;
    }
    pe::KnobValues knobsOf (const String& name) const
    {
        for (size_t i = 0; i < settings->size(); ++i)
            if (nameOf (i) == name)
                return knobs (i);
        check (false, id + " has a sound called " + name);
        return {};
    }
};

Sound through (pe::Pedal& pedal, Sound b, const KnobsAt& knobsAt, double rate = 44100.0, int block = 512, const std::function<void (int)>& after = {})
{
    pedal.prepare (rate, block, b.getNumChannels());
    for (int s = 0; s < b.getNumSamples(); s += block)
    {
        pedal.process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (block, b.getNumSamples() - s)), knobsAt (s));
        if (after)
            after (s + juce::jmin (block, b.getNumSamples() - s));
    }
    return b;
}
Sound through (const Suspect& p, const Sound& b, const pe::KnobValues& k, double rate = 44100.0, int block = 512)
{
    return through (*p.make(), b, [&] (int) { return k; }, rate, block);
}

double dB (double a, double b = 1.0) { return 20.0 * std::log10 (juce::jmax (1.0e-10, a) / juce::jmax (1.0e-10, b)); }
double rmsFrom (const Sound& b, int ch, double from, double to, double rate = 44100.0) { return rmsOf (b, ch, (int) (from * rate), juce::jmin (b.getNumSamples(), (int) (to * rate))); }
double loudness (const Sound& b, double from, double to, double rate = 44100.0) { return std::hypot (rmsFrom (b, 0, from, to, rate), rmsFrom (b, b.getNumChannels() - 1, from, to, rate)) / std::sqrt (2.0); }

//==============================================================================
/** The user kept every sound as it was on the listening page. closeness: how far a sample may be from the page's (its engine rounds a
    little differently, and what flies or splinters by chance can drift apart). */
void sameAsThePage (const Suspect& p, const std::vector<Page>& page, float closeness = 2.0e-4f, double closeLevel = 0.01)
{
    auto x = chords();
    x.setSize (2, pageLength, true);
    for (size_t i = 0; i < p.settings->size(); ++i)
        for (const bool holds : { false, true })
        {
            const auto k = p.knobs (i);
            const auto y = through (*p.make(), x, [&] (int s) { auto now = k; now[(size_t) p.hold] = holds && s >= heldFrom && s < heldTo ? 1.0f : 0.0f; return now; }, 44100.0, 128);
            const auto& wanted = holds ? page[i].held : page[i].alone;
            auto apart = 0.0f;
            for (int n = 0; n < 8; ++n)
                apart = juce::jmax (apart, std::abs (y.getSample (n % 2, 12000 + 10501 * n) - wanted.samples[(size_t) n]));
            const auto level = juce::jmax (std::abs (dB (rmsOf (y, 0, 0, pageLength), wanted.left)), std::abs (dB (rmsOf (y, 1, 0, pageLength), wanted.right)));
            check (apart <= closeness && level <= closeLevel, p.nameOf (i) + (holds ? ", with the switch held," : "") + " is the page's sound (" + String (apart, 6) + " apart, level " + String (level, 4) + " dB)");
        }
    const auto start = defaultsFor (p.id), first = p.knobs (0);
    check (std::equal (p.settings->front().knobs.begin(), p.settings->front().knobs.end(), start.begin(), [] (float a, float b) { return std::abs (a - b) < 1.0e-5f; }) && first[(size_t) p.hold] <= 0.0f,
           "a new one starts as " + p.nameOf (0));
}

/** What any of them has to put up with. rateDrift: how much louder or softer (dB) it may get at another sample rate; cpu: percent of one core at 48 kHz. */
void engineChecks (const Suspect& p, double rateDrift, double cpu, float loudest = 4.0f)
{
    const auto x = chords();
    for (size_t i = 0; i < p.settings->size(); ++i)
    {
        const auto k = p.knobs (i);
        const KnobsAt knobs = [&] (int s) { auto now = k; now[(size_t) p.hold] = s >= 46200 && s < 69300 ? 1.0f : 0.0f; return now; }; // (a multiple of all three sizes)
        const auto whole = through (*p.make(), x, knobs, 44100.0, 1), odd = through (*p.make(), x, knobs, 44100.0, 77), even = through (*p.make(), x, knobs, 44100.0, 100);
        auto apart = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int s = 0; s < x.getNumSamples(); ++s)
                apart = juce::jmax (apart, std::abs (whole.getSample (ch, s) - odd.getSample (ch, s)), std::abs (whole.getSample (ch, s) - even.getSample (ch, s)));
        check (apart <= 0.0f, p.nameOf (i) + " is the same in blocks of any size, down to one sample" + (apart > 0.0f ? " - not: " + String (apart, 7) : String()));

        String levels;
        auto most = 0.0;
        const auto usual = loudness (through (p, x, k), 0.2, 2.0);
        for (const double rate : { 48000.0, 96000.0, 192000.0 })
        {
            const auto d = dB (loudness (through (p, chords (2.0, rate), k, rate), 0.2, 2.0, rate), usual);
            most = juce::jmax (most, std::abs (d));
            levels << " " << String (d, 2);
        }
        check (most < rateDrift, p.nameOf (i) + " at 48, 96 and 192 kHz: as loud as at 44.1 (" + levels.trim() + " dB)");
    }

    // a guitar on one side only: the dry sound stays there. And one output instead of two.
    auto k = p.knobs (0);
    const auto info = pe::getPedalTypes()[(size_t) pe::findPedalType (p.id)].info;
    const auto indexOf = [&] (const char* name) { for (size_t i = 0; i < info.knobs.size(); ++i) if (info.knobs[i].name == name) return i; return (size_t) 0; };
    k[indexOf ("Mix")] = 0.0f;
    auto leftOnly = x;
    leftOnly.clear (1, 0, x.getNumSamples());
    const auto dry = through (p, leftOnly, k);
    check (rmsFrom (dry, 0, 0.2, 2.0) > 0.01 && rmsFrom (dry, 1, 0.2, 2.0) < 1.0e-6, "with Mix fully left the two sides of a stereo signal stay apart");
    for (size_t i = 0; i < p.settings->size(); ++i)
    {
        const auto two = through (p, x, p.knobs (i)), one = through (p, chords (2.0, 44100.0, 1), p.knobs (i));
        Sound sum (1, x.getNumSamples());
        for (int s = 0; s < x.getNumSamples(); ++s)
            sum.setSample (0, s, 0.5f * (two.getSample (0, s) + two.getSample (1, s)));
        auto apart = 0.0f;
        for (int s = 0; s < x.getNumSamples(); ++s)
            apart = juce::jmax (apart, std::abs (sum.getSample (0, s) - one.getSample (0, s)));
        if (apart > 1.0e-5f)
            check (false, p.nameOf (i) + " in mono: not the sum of both sides (" + String (apart, 6) + ")");
    }

    // silence stays silent, and the pedal comes to rest
    for (size_t i = 0; i < p.settings->size(); ++i)
        if (const auto quiet = through (p, silence (2.0), p.knobs (i)); quiet.getMagnitude (0, quiet.getNumSamples()) > 1.0e-5f)
            check (false, p.nameOf (i) + " makes a sound with nobody playing (" + String (dB (quiet.getMagnitude (0, quiet.getNumSamples())), 0) + " dB)");

    juce::Random random (11);
    auto peak = 0.0f;
    bool fine = true;
    for (int run = 0; run < 24; ++run)
    {
        auto now = p.knobs ((size_t) run % p.settings->size());
        const auto y = through (*p.make(), x, [&] (int) // the knobs jump about while it plays
        {
            if (random.nextInt (9) == 0)
                now[(size_t) random.nextInt ((int) info.knobs.size())] = random.nextInt (4) == 0 ? (float) random.nextInt (2) : random.nextFloat();
            now[indexOf ("Volume")] = 24.0f / 36.0f;
            return now;
        }, 44100.0, 256);
        fine = fine && allFiniteIn (y);
        peak = juce::jmax (peak, y.getMagnitude (0, y.getNumSamples()));
    }
    check (fine && peak < loudest, "24 takes with knobs jumping about: nothing breaks, peak " + String (peak, 2));

    // reset() starts it over: a bounce repeats
    {
        auto pedal = p.make();
        const auto last = p.knobs (p.settings->size() - 1);
        const auto first = through (*pedal, x, [&] (int) { return last; });
        pedal->reset();
        auto again = x;
        for (int s = 0; s < x.getNumSamples(); s += 512)
            pedal->process (juce::dsp::AudioBlock<float> (again).getSubBlock ((size_t) s, (size_t) juce::jmin (512, x.getNumSamples() - s)), last);
        auto apart = 0.0f;
        for (int s = 0; s < x.getNumSamples(); ++s)
            apart = juce::jmax (apart, std::abs (again.getSample (0, s) - first.getSample (0, s)), std::abs (again.getSample (1, s) - first.getSample (1, s)));
        check (apart <= 0.0f, "after a reset the same playing makes the same sound");
    }

    String times;
    auto slowest = 0.0;
    const auto longer = chords (4.0, 48000.0);
    for (size_t i = 0; i < p.settings->size(); ++i)
    {
        auto best = 1.0e9;
        for (int go = 0; go < 2; ++go)
        {
            const auto start = juce::Time::getMillisecondCounterHiRes();
            through (p, longer, p.knobs (i), 48000.0);
            best = juce::jmin (best, juce::Time::getMillisecondCounterHiRes() - start);
        }
        slowest = juce::jmax (slowest, best / 40.0);
        times << (i > 0 ? ", " : "") << p.nameOf (i) << " " << String (best / 40.0, 1);
    }
    check (slowest < cpu, "CPU, in percent of one core: " + times);
}

//==============================================================================
/** A board with just this pedal on it, for looking at its panel. */
struct Panel
{
    explicit Panel (const Suspect& s) : suspect (s)
    {
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        p.addPedal (pe::findPedalType (s.id));
        board = std::make_unique<pe::BoardComponent> (p);
        board->setLookAndFeel (&look);
        board->setSize (1100, 520);
        boardui::collect (pedal(), parts);
    }
    ~Panel() { board->setLookAndFeel (nullptr); }

    juce::Component& pedal() { return *board->getItems()[0]; }
    juce::Component* part (const String& name) const
    {
        const auto it = std::find_if (parts.begin(), parts.end(), [&] (auto* c) { return c->getName() == name; });
        return it != parts.end() ? *it : nullptr;
    }
    juce::RangedAudioParameter& param (int k) { return *p.apvts.getParameter (PedalProcessor::knobParamId (0, k)); }
    void set (const pe::KnobValues& k)
    {
        for (int i = 0; i < (int) pe::getPedalTypes()[(size_t) pe::findPedalType (suspect.id)].info.knobs.size(); ++i)
            param (i).setValueNotifyingHost (k[(size_t) i]);
    }
    void play (double seconds)
    {
        juce::MidiBuffer midi;
        for (int blocks = juce::jmax (1, (int) (seconds * 48000.0 / 512.0)); blocks > 0; --blocks)
        {
            Sound b (2, 512);
            for (int i = 0; i < 512; ++i, ++position)
                for (int ch = 0; ch < 2; ++ch)
                    b.setSample (ch, i, played.getSample (ch, position % played.getNumSamples()));
            p.processBlock (b, midi);
        }
    }
    /** Goes on for some pictures, 30 a second. */
    void run (int pictures, bool playing, const std::function<void()>& each = {})
    {
        for (int i = 0; i < pictures; ++i)
        {
            if (playing)
                play (1.0 / 30.0);
            juce::Thread::sleep (35);
            juce::Timer::callPendingTimersSynchronously();
            if (each)
                each();
        }
    }
    juce::Image picture (float scale = 1.0f) { return pedal().createComponentSnapshot (pedal().getLocalBounds(), true, scale).convertedToFormat (juce::Image::RGB); }
    juce::Rectangle<int> scene() const { return { pe::livingSceneAt + 2, pe::livingSceneAt + 2, pe::livingSceneWidth - 4, sceneHeight - 4 }; }
    juce::Image scenePicture (float scale = 1.0f) { return pedal().createComponentSnapshot (scene(), true, scale).convertedToFormat (juce::Image::RGB); }

    const Suspect& suspect;
    int sceneHeight = 240;
    PedalProcessor p;
    pe::PedalLookAndFeel look;
    std::unique_ptr<pe::BoardComponent> board;
    std::vector<juce::Component*> parts;
    const Sound played = chords (2.0, 48000.0);
    int position = 0;
};

/** How different two pictures are, on average, of 255. */
double apart (const juce::Image& a, const juce::Image& b)
{
    auto sum = 0;
    for (int y = 0; y < a.getHeight(); y += 2)
        for (int x = 0; x < a.getWidth(); x += 2)
            sum += std::abs ((int) a.getPixelAt (x, y).getGreen() - (int) b.getPixelAt (x, y).getGreen());
    return 4.0 * sum / juce::jmax (1, a.getWidth() * a.getHeight());
}

/** Every control turns what it says, and the picture moves with the sound. leastMovement: how different two pictures a tenth of a second apart have to be. */
void panelChecks (const Suspect& s, double leastMovement)
{
    Panel panel (s);
    const auto& info = pe::getPedalTypes()[(size_t) pe::findPedalType (s.id)].info;
    juce::StringArray wrong;
    for (int k = 0; k < (int) info.knobs.size(); ++k)
    {
        const auto& spec = info.knobs[(size_t) k];
        auto& param = panel.param (k);
        if (! spec.rotaryNames.empty())
        {
            for (int i = (int) spec.rotaryNames.size(); --i >= 0;)
                if (auto* key = panel.part (spec.name + " " + String (i + 1)); key != nullptr)
                {
                    const auto e = boardui::mouseAt (*key, { 6.0f, 6.0f }, { 6.0f, 6.0f });
                    key->mouseDown (e);
                    key->mouseUp (e);
                    if (pe::rotaryIndex (param.getValue(), (int) spec.rotaryNames.size()) != i)
                        wrong.add (spec.name + " " + String (i + 1));
                }
                else
                    wrong.add ("no " + spec.name + " " + String (i + 1));
        }
        else if (auto* slider = dynamic_cast<juce::Slider*> (panel.part (spec.name)))
        {
            slider->setValue (0.3, juce::sendNotificationSync);
            if (std::abs (param.getValue() - 0.3f) > 1.0e-4f)
                wrong.add (spec.name);
        }
        else if (! spec.isFootswitch)
            wrong.add ("no " + spec.name);
    }
    check (wrong.isEmpty(), "every knob and key turns what it says" + (wrong.isEmpty() ? String() : " - not " + wrong.joinIntoString (", ")));

    auto* hold = dynamic_cast<juce::Button*> (panel.part (info.knobs[(size_t) s.hold].name));
    if (check (hold != nullptr && dynamic_cast<juce::Button*> (panel.part ("Pedal")) != nullptr, "both stomp switches are there"); hold != nullptr)
    {
        hold->setState (juce::Button::buttonDown);
        const auto down = panel.param (s.hold).getValue();
        hold->setState (juce::Button::buttonNormal);
        check (down > 0.5f && panel.param (s.hold).getValue() < 0.5f, info.knobs[(size_t) s.hold].name + " is on only while it's held");
    }

    panel.set (defaultsFor (s.id));
    // on a sharp screen, life-size and zoomed to where nothing falls on whole pixels
    for (const float zoom : { 1.0f, 1.13f })
    {
        panel.run (4, true);
        panel.scenePicture (2.0f * zoom); // (the still parts are drawn once, at every new size)
        auto thinking = 0.0, drawing = 0.0, slowest = 0.0;
        constexpr int looks = 20;
        for (int i = 0; i < looks; ++i)
        {
            panel.play (1.0 / 30.0);
            juce::Thread::sleep (35);
            const auto a = juce::Time::getMillisecondCounterHiRes();
            juce::Timer::callPendingTimersSynchronously();
            const auto worked = juce::Time::getMillisecondCounterHiRes() - a;
            // The best of a few: after each pause the processor takes a while to get up to speed, and other things run too.
            auto drawn = 1.0e9;
            for (int go = 0; go < 4; ++go)
            {
                const auto b = juce::Time::getMillisecondCounterHiRes();
                panel.scenePicture (2.0f * zoom);
                drawn = juce::jmin (drawn, juce::Time::getMillisecondCounterHiRes() - b);
            }
            thinking += worked / looks;
            drawing += drawn / looks;
            slowest = juce::jmax (slowest, worked + drawn);
        }
        check (thinking + drawing < 12.0, "one picture at " + String (juce::roundToInt (100.0f * zoom)) + "% takes " + String (thinking, 1) + " ms to work out and " + String (drawing, 1) + " to draw (real time; the slowest " + String (slowest, 1) + ")");
    }

    const auto movement = [&] (bool playing)
    {
        auto sum = 0.0;
        auto last = panel.scenePicture();
        panel.run (3, playing);
        for (int i = 0; i < 6; ++i)
        {
            auto now = panel.scenePicture();
            sum += apart (now, last) / 6.0;
            last = std::move (now);
            panel.run (3, playing);
        }
        return sum;
    };
    const auto live = movement (true);
    panel.run (14, false); // (until it notices that nothing is playing)
    const auto idle = movement (false);
    panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
    panel.run (60, true); // (what's still moving dies away)
    const auto off = movement (true);
    check (live > leastMovement && idle > leastMovement, "the picture moves with the sound (by " + String (live, 2) + ", and " + String (idle, 2) + " by itself while nothing plays; " + String (off, 2) + " with the pedal off)");
}

/** PedalTests --living ID OUT.png SOUND SECONDS [hold|off] [SCALE]: the panel while it plays one of its sounds (a number, from 0), with the right stomp
    switch held, or switched off. */
int livingPicture (const Suspect& s, const juce::StringArray& args)
{
    Panel panel (s);
    const auto sound = (size_t) juce::jlimit (0, (int) s.settings->size() - 1, args[1].getIntValue());
    const auto frames = juce::jmax (1, juce::roundToInt (30.0 * args[2].getDoubleValue()));
    auto k = s.knobs (sound);
    panel.set (k);
    panel.run (frames, true);
    if (args[3] == "hold")
    {
        k[(size_t) s.hold] = 1.0f;
        panel.set (k);
        panel.run (24, true);
    }
    if (args[3] == "off")
    {
        panel.p.apvts.getParameter (PedalProcessor::bypassParamId (0))->setValueNotifyingHost (1.0f);
        panel.run (30, true);
    }
    const auto scale = args[args.size() - 1].getFloatValue();
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (args[0]));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    std::cout << s.nameOf (sound) << " after " << args[2] << " s -> " << out.getFullPathName() << "\n";
    return juce::PNGImageFormat().writeImageToStream (panel.pedal().createComponentSnapshot (panel.pedal().getLocalBounds(), true, args.size() > 3 && scale >= 0.5f ? scale : 2.0f), stream) ? 0 : 5;
}
} // namespace
} // namespace originals
