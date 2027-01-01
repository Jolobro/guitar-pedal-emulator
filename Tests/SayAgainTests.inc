// Say Again tests. Included by EngineTests.cpp after DeadReckoningTests.inc (run alone with --sayagain).

#include "Pedals/SayAgain.h"

#include <BinaryData.h>

namespace sayagaintests
{
namespace
{
using juce::String;
using D = pe::SayAgain;
using Sound = juce::AudioBuffer<float>;
using dewpointtests::both;
using dewpointtests::dB;
using dewpointtests::melody;
using dewpointtests::pluckInto;
using dewpointtests::progression;
using dewpointtests::rmsFrom;

pe::KnobValues with (std::initializer_list<std::pair<int, float>> changes)
{
    auto k = defaultsFor ("sayagain");
    for (const auto& [knob, v] : changes) k[(size_t) knob] = v;
    return k;
}
using KnobsAt = std::function<pe::KnobValues (double)>;
Sound through (Sound b, const KnobsAt& knobsAt, double rate = 44100.0, int block = 512, const std::function<void (D&, double)>& after = {})
{
    D pedal;
    pedal.prepare (rate, block, b.getNumChannels());
    for (int s = 0; s < b.getNumSamples(); s += block)
    {
        pedal.process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (block, b.getNumSamples() - s)), knobsAt (s / rate));
        if (after) after (pedal, s / rate);
    }
    return b;
}
Sound through (const Sound& b, const pe::KnobValues& k, double rate = 44100.0, int block = 512) { return through (b, [&] (double) { return k; }, rate, block); }
float apartFrom (const Sound& a, const Sound& b, int ch = 0) { auto most = 0.0f; for (int i = 0; i < a.getNumSamples(); ++i) most = juce::jmax (most, std::abs (a.getSample (ch, i) - b.getSample (ch, i))); return most; }

/** The user's words about Dead Reckoning's Resaves: "I absolutely adore whatever sound that is." So it has to be that sound, exactly. */
void theSound()
{
    const auto x = progression (0.75);
    auto worst = 0.0f;
    for (const double rate : { 44100.0, 48000.0, 96000.0 })
        for (const float q : { 0.15f, 0.5f, 0.72f, 1.0f })
        {
            pe::reckoning::Resaver theirs;
            pe::sayagain::Saver ours;
            theirs.prepare (rate);
            ours.prepare (rate, rate < 60000.0 ? 10 : 11);
            const auto recipe = pe::sayagain::Recipe::from (q, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
            for (int i = 0; i < 100000; ++i)
            {
                auto a = x.getSample (0, i), b = 0.7f * a, c = a, d = b;
                theirs.run (a, b, q), ours.run (c, d, recipe, false);
                worst = juce::jmax (worst, std::abs (a - c), std::abs (b - d));
            }
        }
    check (worst <= 0.0f, "with every ingredient in the middle it's Dead Reckoning's Resaves, to the sample");
}

void engine()
{
    const auto x = progression (0.75);
    check (apartFrom (through (x, with ({ { D::mix, 0.0f } })), x) < 1.0e-6f, "Mix fully left: exactly what went in");

    // nothing to do: what comes out is what went in, one block later
    const auto clean = through (x, with ({ { D::resaves, 0.0f }, { D::room, 0.0f }, { D::pick, 0.0f } }));
    auto off = 0.0f;
    for (int i = 4000; i < x.getNumSamples(); ++i) off = juce::jmax (off, std::abs (clean.getSample (0, i) - x.getSample (0, i - 1024)));
    check (off < 1.0e-3f, "saved only once nothing is lost (" + String (off, 5) + ")");

    for (const auto& [name, k] : { std::pair { "as it comes", with ({}) }, { "everything up", with ({ { D::holes, 0.8f }, { D::steps, 0.8f }, { D::stick, 0.9f }, { D::ghost, 0.5f }, { D::again, 0.8f }, { D::sides, 1.0f }, { D::blocks, 0.0f } }) } })
    {
        const auto whole = through (x, k), single = through (x, k, 44100.0, 1), odd = through (x, k, 44100.0, 77);
        check (juce::jmax (apartFrom (whole, single, 1), apartFrom (whole, odd, 1)) <= 0.0f, String (name) + ": the same in blocks of any size, down to one sample");
    }
    String levels;
    auto most = 0.0;
    const auto usual = both (through (x, with ({})), 0.2, 6.0);
    for (const double rate : { 48000.0, 96000.0, 192000.0 })
    {
        const auto d = dB (both (through (progression (0.75, rate), with ({}), rate), 0.2, 6.0, rate), usual);
        most = juce::jmax (most, std::abs (d));
        levels << " " << String (d, 2);
    }
    check (most < 1.0, "as loud at 48, 96 and 192 kHz as at 44.1 (" + levels.trim() + " dB)");
    const auto on = dB (both (through (x, with ({})), 0.1, 6.0), both (x, 0.1, 6.0));
    check (std::abs (on) < 2.5, "switching it on doesn't make it much louder (" + String (on, 1) + " dB)");

    // not a looper: even the longest echoes die away
    juce::StringArray lasting;
    for (const auto& [name, k] : { std::pair { "echoes", with ({ { D::again, 1.0f }, { D::resaves, 1.0f }, { D::steps, 1.0f } }) }, { "hanging", with ({ { D::stick, 1.0f }, { D::resaves, 1.0f }, { D::again, 0.9f } }) }, { "huge", with ({ { D::blocks, 1.0f }, { D::stick, 1.0f }, { D::holes, 0.0f }, { D::again, 1.0f } }) } })
        if (const auto y = through (progression (0.5, 44100.0, 30.0), k); dB (both (y, 30.0, 34.0)) > -70.0 || ! allFiniteIn (y)) lasting.add (String (name) + " " + String (dB (both (y, 30.0, 34.0)), 0));
    check (lasting.isEmpty(), "it always dies away, with Again, Stick and Steps all the way up too " + lasting.joinIntoString (", "));

    juce::Random random (6);
    auto loudest = 0.0f;
    bool fine = true;
    for (int run = 0; run < 16; ++run)
    {
        auto now = with ({});
        const auto y = through (x, [&] (double) { if (random.nextInt (9) == 0) now[(size_t) random.nextInt (D::numKnobs)] = random.nextInt (4) == 0 ? (float) random.nextInt (2) : random.nextFloat(); return now; }, 44100.0, 256);
        fine = fine && allFiniteIn (y);
        loudest = juce::jmax (loudest, y.getMagnitude (0, y.getNumSamples()));
    }
    check (fine && loudest < 12.0f, "16 takes with knobs jumping about: nothing breaks, peak " + String (loudest, 2));
    const auto five = progression (0.6, 48000.0);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    through (five, with ({ { D::stick, 1.0f }, { D::blocks, 0.0f }, { D::again, 1.0f }, { D::ghost, 0.5f } }), 48000.0);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    check (ms < 600.0, "CPU: 5 s took " + String (juce::roundToInt (ms)) + " ms (" + String (ms / 50.0, 1) + "% of one core)");
}

/** The user wants to write and record with it. */
void forWriting()
{
    // Pick: the note starts when it's played
    const auto x = melody ({ 57, 64, 60, 67 }, 0.5);
    String late, smeared;
    auto weakest = 100.0;
    for (int b = 0; b < D::numBlocks; ++b)
    {
        const auto level = [&] (const Sound& s) { auto sum = 0.0; for (int n = 1; n < 4; ++n) sum += juce::square (rmsFrom (s, 0, 0.1 + 0.5 * n + 0.001, 0.1 + 0.5 * n + 0.006)); return std::sqrt (sum); };
        const auto dry = level (x);
        const auto on = dB (level (through (x, with ({ { D::blocks, pe::rotaryValue (b, 5) } }))), dry), without = dB (level (through (x, with ({ { D::blocks, pe::rotaryValue (b, 5) }, { D::pick, 0.0f } }))), dry);
        weakest = juce::jmin (weakest, on);
        late << " " << juce::roundToInt (on);
        smeared << " " << juce::roundToInt (without);
    }
    check (weakest > -7.0, "a note is there from its first 5 ms, in blocks of every size (" + late.trim() + " dB beside the dry guitar; with Pick at 0" + smeared + ")");

    // the same part, twice, not in step with the blocks: how alike are the two takes?
    const auto alike = [] (const pe::KnobValues& k)
    {
        constexpr int gap = 88200 + 137;
        Sound twice (2, 2 * gap);
        twice.clear();
        for (int take = 0; take < 2; ++take)
            for (int n = 0; n < 4; ++n) pluckInto (twice, (4410 + take * gap + n * 20000) / 44100.0, std::array { 57, 64, 60, 67 }[(size_t) n], 0.44, 0.8f, 44100.0);
        const auto y = through (twice, k);
        // loudness in 30 bands, every 10 ms
        auto same = 0.0, first = 0.0, second = 0.0;
        for (int band = 0; band < 30; ++band)
        {
            pe::dewpoint::Filter f;
            f.set (110.0 * std::exp2 (band / 7.0), 9.0, 44100.0);
            std::vector<double> e ((size_t) (y.getNumSamples() / 441 + 1));
            for (int i = 0; i < y.getNumSamples(); ++i) e[(size_t) (i / 441)] += std::abs (f.bandOf (y.getSample (0, i)));
            for (int i = 0; i < 180; ++i)
            {
                const auto a = std::log (e[(size_t) (10 + i)] + 0.02), b = std::log (e[(size_t) (210 + i)] + 0.02);
                same += juce::square (a - b), first += 1.0, second += std::abs (a);
            }
        }
        return 8.686 * std::sqrt (same / first);
    };
    const auto differs = alike (with ({ { D::room, 0.0f } }));
    check (differs < 1.5, "the same part played twice comes out the same (" + String (differs, 2) + " dB apart, in 30 bands every 10 ms)");

    // Again is in step: a soft tap comes back every eighth, whatever the size of the blocks. (From the fourth on it's too broken to tell when it starts.)
    auto worst = 0;
    for (int b = 0; b < D::numBlocks; ++b)
    {
        constexpr int length = 400, step = 11025;
        std::array<float, (size_t) length> tap {};
        for (int i = 0; i < length; ++i) tap[(size_t) i] = 0.25f * (1.0f - std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) length)) * std::sin (juce::MathConstants<float>::twoPi * 800.0f * (float) i / 44100.0f);
        Sound in (2, 66150);
        in.clear();
        for (int ch = 0; ch < 2; ++ch) in.addFrom (ch, 8000, tap.data(), length);
        const auto y = through (in, with ({ { D::resaves, 0.0f }, { D::room, 0.0f }, { D::pick, 0.0f }, { D::again, 0.8f }, { D::blocks, pe::rotaryValue (b, 5) } }));
        for (int n = 1; n <= 3; ++n)
        {
            const auto beat = 8000 + (256 << b) + n * step;
            auto best = 0.0f;
            int at = -1500;
            for (int off = -1500; off <= 1500; ++off)
            {
                auto sum = 0.0f;
                for (int i = 0; i < length; ++i) sum += tap[(size_t) i] * y.getSample (0, beat + off + i);
                if (sum > best) best = sum, at = off;
            }
            worst = juce::jmax (worst, std::abs (at));
        }
    }
    check (worst <= 10, "the echoes are on the beat in blocks of every size (" + String (worst) + " samples off at most)");
}

void ingredients()
{
    const auto x = progression (0.75);
    const auto keeps = [&] (std::initializer_list<std::pair<int, float>> c) { auto sum = 0.0; int n = 0; through (x, [&] (double) { return with (c); }, 44100.0, 512, [&] (D& p, double t) { if (t > 0.5) sum += p.light (D::keeping), ++n; }); return 100.0 * sum / n; };
    const auto none = keeps ({ { D::holes, 0.0f }, { D::top, 1.0f } }), some = keeps ({}), few = keeps ({ { D::holes, 1.0f } });
    check (none > 90.0 && some < 0.6 * none && few < 0.3 * some, "Holes: " + String (juce::roundToInt (none)) + "% of the sound is left, " + String (juce::roundToInt (some)) + "% in the middle, " + String (few, 1) + "% at the end");

    // Stick: a note that's been stopped hangs on
    auto cut = melody ({ 64 }, 0.5, 1.5);
    const auto after = [&] (float stick) { return dB (both (through (cut, with ({ { D::stick, stick }, { D::room, 0.0f } })), 0.75, 1.1)); };
    check (after (1.0f) > after (0.5f) + 15.0 && after (1.0f) > -50.0, "Stick all the way up: a stopped note hangs in the air (" + String (juce::roundToInt (after (1.0f))) + " dB, " + String (juce::roundToInt (after (0.5f))) + " as it comes)");

    // Ghost: what was kept and what was thrown away are different things
    const auto kept = through (x, with ({ { D::pick, 0.0f } })), ghost = through (x, with ({ { D::pick, 0.0f }, { D::ghost, 1.0f } }));
    auto ab = 0.0, aa = 0.0, bb = 0.0;
    for (int i = 0; i < x.getNumSamples(); ++i) ab += kept.getSample (0, i) * ghost.getSample (0, i), aa += juce::square (kept.getSample (0, i)), bb += juce::square (ghost.getSample (0, i));
    check (std::abs (ab) / std::sqrt (aa * bb) < 0.5 && dB (std::sqrt (bb / aa)) > -12.0, "Ghost plays something else than the copy (" + String (ab / std::sqrt (aa * bb), 2) + " alike), loud enough to hear (" + String (dB (std::sqrt (bb / aa)), 1) + " dB)");

    // Sides
    const auto wide = [&] (float sides)
    {
        const auto y = through (x, with ({ { D::sides, sides }, { D::room, 0.0f } }));
        auto lr = 0.0, ll = 0.0, rr = 0.0, mono = 0.0;
        for (int i = 0; i < y.getNumSamples(); ++i) { const double l = y.getSample (0, i), r = y.getSample (1, i); lr += l * r, ll += l * l, rr += r * r, mono += juce::square (0.5 * (l + r)); }
        return std::array { lr / std::sqrt (ll * rr), dB (std::sqrt (ll), std::sqrt (rr)), 10.0 * std::log10 (mono) };
    };
    const auto same = wide (0.0f), apart = wide (1.0f);
    check (same[0] > 0.99999 && apart[0] < 0.65 && std::abs (apart[1]) < 2.0 && std::abs (apart[2] - same[2]) < 1.0,
           "Sides: Same is the same on both sides, Apart is wide (" + String (apart[0], 2) + " alike, " + String (apart[1], 1) + " dB louder on the left) and in mono nothing is lost (" + String (apart[2] - same[2], 1) + " dB)");

    // Again: every repeat is saved once more, and there's less and less of it
    {
        constexpr std::array notes { 45, 52, 57, 61, 64 };
        Sound chord (2, 44100 * 5);
        chord.clear();
        for (const auto n : notes) pluckInto (chord, 0.1, n, 0.45, 0.5f, 44100.0);
        const auto y = through (chord, with ({ { D::again, 1.0f }, { D::room, 0.0f }, { D::pick, 0.0f }, { D::time, 1.0f } })); // a beat: 0.5 s
        std::vector<std::vector<double>> repeats;
        for (int k = 0; k < 8; ++k)
        {
            std::vector<double> tones;
            for (const auto n : notes)
                for (int h = 1; h <= 6; ++h)
                {
                    const auto w = juce::MathConstants<double>::twoPi * h * juce::MidiMessage::getMidiNoteInHertz (n) / 44100.0;
                    auto c = 0.0, d = 0.0;
                    for (int i = 0; i < 15000; ++i) { const auto v = y.getSample (0, 5700 + k * 22050 + i) * std::sin (juce::MathConstants<double>::pi * i / 15000.0); c += v * std::cos (w * i), d += v * std::sin (w * i); }
                    tones.push_back (dB (std::hypot (c, d), 1.0));
                }
            repeats.push_back (tones);
        }
        // a tone is still there if it has faded about as little as those that have lasted best
        const auto left = [&] (int k)
        {
            std::vector<double> faded;
            for (size_t i = 0; i < repeats[0].size(); ++i) faded.push_back (repeats[(size_t) k][i] - repeats[0][i]);
            std::sort (faded.begin(), faded.end());
            const auto best = faded[faded.size() - 3];
            return 100.0 * (double) std::count_if (faded.begin(), faded.end(), [best] (double f) { return f > best - 12.0; }) / (double) faded.size();
        };
        String all;
        for (int k = 1; k < 8; ++k) all << " " << juce::roundToInt (left (k));
        check (left (1) < 95.0 && 0.5 * (left (3) + left (4)) < left (1) && 0.5 * (left (6) + left (7)) < 0.6 * left (1), "Again: each repeat is worse than the last (" + all.trim() + "% of the chord's tones are left)");
    }

    const auto held = through (x, [&] (double t) { return with ({ { D::resave, t >= 2.0 && t < 3.5 ? 1.0f : 0.0f }, { D::room, 0.0f } }); }), free = through (x, with ({ { D::room, 0.0f } }));
    auto before = 0.0f;
    auto late = 0.0;
    for (int i = 0; i < 88000; ++i) before = juce::jmax (before, std::abs (held.getSample (0, i) - free.getSample (0, i)));
    for (int i = (int) (4.5 * 44100); i < x.getNumSamples(); ++i) late += juce::square (held.getSample (0, i) - free.getSample (0, i));
    check (before <= 0.0f && dB (std::sqrt (late / x.getNumSamples()), both (free, 4.5, 6.0)) < -20.0, "Resave falls apart while it's held, and is back after (" + String (juce::roundToInt (dB (std::sqrt (late / x.getNumSamples()), both (free, 4.5, 6.0)))) + " dB)");
}

void panel()
{
    PedalProcessor p;
    p.addPedal (pe::findPedalType ("sayagain"));
    pe::PedalLookAndFeel look;
    pe::BoardComponent board (p);
    board.setLookAndFeel (&look);
    board.setSize (1100, 520);
    auto& pedal = *board.getItems()[0];
    std::vector<juce::Component*> parts;
    boardui::collect (pedal, parts);
    const auto part = [&] (const String& name) { const auto it = std::find_if (parts.begin(), parts.end(), [&] (auto* c) { return c->getName() == name; }); return it != parts.end() ? *it : nullptr; };
    const auto param = [&] (int k) { return p.apvts.getParameter (PedalProcessor::knobParamId (0, k)); };
    const auto press = [&] (const String& name, bool down) { if (auto* c = part (name)) { const auto e = boardui::mouseAt (*c, { 9.0f, 9.0f }, { 9.0f, 9.0f }); down ? c->mouseDown (e) : c->mouseUp (e); } };
    const auto& specs = pe::getPedalTypes()[(size_t) pe::findPedalType ("sayagain")].info.knobs;
    int right = 0;
    for (int k = 0; k <= D::volume; ++k)
        if (auto* s = dynamic_cast<juce::Slider*> (part (specs[(size_t) k].name))) { s->setValue (0.3, juce::sendNotificationSync); right += std::abs (param (k)->getValue() - 0.3f) < 1.0e-4f ? 1 : 0; }
    for (const int k : { (int) D::blocks, (int) D::time, (int) D::sides })
        for (int n = (int) specs[(size_t) k].rotaryNames.size(), i = n; --i >= 0;) { const auto name = specs[(size_t) k].name + " " + String (i + 1); press (name, true), press (name, false); right += pe::rotaryIndex (param (k)->getValue(), n) == i ? 1 : 0; }
    press ("Resave", true);
    const auto down = param (D::resave)->getValue();
    press ("Resave", false);
    right += down > 0.5f && param (D::resave)->getValue() < 0.5f ? 1 : 0;
    check (right == 22, "every window and sign does what it says (" + String (right) + " of 22)");

    // the picture is damaged along with the sound, and holds still
    const auto fresh = defaultsFor ("sayagain");
    for (int i = 0; i < D::numKnobs; ++i) param (i)->setValueNotifyingHost (fresh[(size_t) i]);
    const auto tick = [] { juce::Thread::sleep (55); juce::Timer::callPendingTimersSynchronously(); };
    const auto see = [&] { tick(), tick(); return pedal.createComponentSnapshot ({ 280, 20, 340, 150 }, true, 1.0f).convertedToFormat (juce::Image::RGB); };
    const auto apart = [] (const juce::Image& a, const juce::Image& b) { auto sum = 0; for (int y = 0; y < a.getHeight(); ++y) for (int x = 0; x < a.getWidth(); ++x) { const auto c = a.getPixelAt (x, y), d = b.getPixelAt (x, y); sum += std::abs ((int) c.getRed() - (int) d.getRed()) + std::abs ((int) c.getGreen() - (int) d.getGreen()) + std::abs ((int) c.getBlue() - (int) d.getBlue()); } return (double) sum / (3 * a.getWidth() * a.getHeight()); };
    const auto usual = see();

    // saved once it's the photograph itself: the same colours, and nothing shines through
    param (D::resaves)->setValueNotifyingHost (0.0f);
    const auto once = see();
    param (D::resaves)->setValueNotifyingHost (fresh[D::resaves]);
    const auto photo = juce::ImageFileFormat::loadFrom (BinaryData::sayagain_gate_jpg, BinaryData::sayagain_gate_jpgSize);
    const auto average = [] (const juce::Image& i, juce::Rectangle<int> r)
    {
        std::array<double, 3> sum {};
        for (int y = r.getY(); y < r.getBottom(); ++y)
            for (int x = r.getX(); x < r.getRight(); ++x) { const auto c = i.getPixelAt (x, y); sum[0] += c.getRed(), sum[1] += c.getGreen(), sum[2] += c.getBlue(); }
        for (auto& v : sum) v /= r.getWidth() * r.getHeight();
        return sum;
    };
    auto wrong = 0.0;
    for (int y = 0; y + 12 <= once.getHeight(); y += 12)
        for (int x = 0; x + 12 <= once.getWidth(); x += 12)
        {
            const auto scale = 960.0 / 636.0; // the panel's pixels to the photograph's
            const auto a = average (once, { x, y, 12, 12 });
            const auto b = average (photo, juce::Rectangle<double> ((280 + x - 12) * scale, (20 + y - 12) * scale, 12 * scale, 12 * scale).toNearestInt());
            for (size_t c = 0; c < 3; ++c) wrong = juce::jmax (wrong, std::abs (a[c] - b[c]));
        }
    check (wrong < 20.0, "saved once, the picture is the photograph (no square of it is further off than " + String (juce::roundToInt (wrong)) + " of 255 in red, green or blue)");

    juce::StringArray blind;
    const auto moves = apart (usual, see());
    for (const auto& [k, v] : { std::pair { (int) D::resaves, 0.0f }, { (int) D::holes, 1.0f }, { (int) D::steps, 1.0f }, { (int) D::stick, 1.0f }, { (int) D::top, 0.0f }, { (int) D::ghost, 1.0f }, { (int) D::blocks, 1.0f }, { (int) D::sides, 1.0f } })
    {
        param (k)->setValueNotifyingHost (v);
        if (const auto d = apart (usual, see()); d < 1.0) blind.add (specs[(size_t) k].name + " " + String (d, 2));
        param (k)->setValueNotifyingHost (fresh[(size_t) k]);
    }
    auto busy = 0.0; // an LFO on a knob has it saved again all the time
    for (int i = 0; i < 20; ++i)
    {
        param (D::blocks)->setValueNotifyingHost (pe::rotaryValue (i / 4, 5));
        param (D::resaves)->setValueNotifyingHost (0.05f + 0.2f * (float) (i % 4));
        juce::Thread::sleep (52);
        const auto start = juce::Time::getMillisecondCounterHiRes();
        juce::Timer::callPendingTimersSynchronously();
        busy += (juce::Time::getMillisecondCounterHiRes() - start) / 20.0;
    }
    check (busy < 30.0, "saving the picture takes " + String (busy, 1) + " ms");
    check (blind.isEmpty() && moves <= 0.0, "the picture shows what each ingredient does, and stands still otherwise " + blind.joinIntoString (", "));
    board.setLookAndFeel (nullptr);
}
} // namespace
} // namespace sayagaintests

static void sayAgainTests()
{
    using namespace sayagaintests;
    std::cout << "Say Again\n";
    theSound(), engine(), forWriting(), ingredients(), panel();
}
