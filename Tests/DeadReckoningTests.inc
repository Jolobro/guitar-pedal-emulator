// Dead Reckoning tests. Included by EngineTests.cpp after DewPointTests.inc, whose plucked strings they use (run alone with --deadreckoning).

#include "Pedals/DeadReckoning.h"

namespace reckoningtests
{
namespace
{
using juce::String;
using D = pe::DeadReckoning;
using Sound = juce::AudioBuffer<float>;
using dewpointtests::both;
using dewpointtests::dB;
using dewpointtests::melody;
using dewpointtests::progression;

pe::KnobValues with (std::initializer_list<std::pair<int, float>> changes)
{
    auto k = defaultsFor ("deadreckoning");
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

void engine()
{
    const auto x = progression (0.75);
    const auto dry = through (x, with ({ { D::mix, 0.0f } }));
    auto touched = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i) touched = juce::jmax (touched, std::abs (dry.getSample (0, i) - x.getSample (0, i)));
    check (touched < 1.0e-6f, "Mix fully left: exactly what went in");

    const auto k = with ({ { D::remember, 0.9f }, { D::lights_, 0.6f }, { D::resaves, 0.6f } });
    const auto whole = through (x, k), single = through (x, k, 44100.0, 1), odd = through (x, k, 44100.0, 77);
    auto apart = 0.0f;
    for (int i = 0; i < x.getNumSamples(); ++i) apart = juce::jmax (apart, std::abs (whole.getSample (1, i) - single.getSample (1, i)), std::abs (whole.getSample (1, i) - odd.getSample (1, i)));
    check (apart <= 0.0f, "the same in blocks of any size, down to one sample");

    const auto quiet = with ({ { D::remember, 0.0f } });
    const auto usual = both (through (x, quiet), 0.2, 6.0);
    String levels;
    auto most = 0.0;
    for (const double rate : { 48000.0, 96000.0, 192000.0 })
    {
        const auto d = dB (both (through (progression (0.75, rate), quiet, rate), 0.2, 6.0, rate), usual);
        most = juce::jmax (most, std::abs (d));
        levels << " " << String (d, 2);
    }
    check (most < 1.0, "as loud at 48, 96 and 192 kHz as at 44.1 (" + levels.trim() + " dB)");
    const auto on = dB (both (through (x, with ({})), 0.1, 6.0), both (x, 0.1, 6.0));
    check (std::abs (on) < 3.0, "switching it on doesn't make it much louder (" + String (on, 1) + " dB)");

    // it goes on for a while without you, and then it stops
    const auto left = through (progression (0.75, 44100.0, 32.0), with ({ { D::lights_, 1.0f } }));
    check (dB (both (left, 9.0, 17.0)) > -50.0 && dB (both (left, 34.0, 37.0)) < -75.0, "it goes on remembering after you stop (" + String (dB (both (left, 9.0, 17.0)), 1) + " dB), then forgets (" + String (dB (both (left, 34.0, 37.0)), 1) + ")");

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
    check (fine && loudest < 9.0f, "16 takes with knobs jumping about: nothing breaks, peak " + String (loudest, 2));
    const auto five = progression (0.6, 48000.0);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    through (five, with ({ { D::remember, 1.0f }, { D::resaves, 1.0f }, { D::place, 1.0f } }), 48000.0);
    const auto ms = juce::Time::getMillisecondCounterHiRes() - start;
    check (ms < 600.0, "CPU: 5 s took " + String (juce::roundToInt (ms)) + " ms (" + String (ms / 50.0, 1) + "% of one core)");
}

void memories()
{
    // one note, then a silence: what comes back is that note, an octave down at half speed
    auto once = melody ({ 69, 69, 69, 69 }, 0.8, 8.0);
    bool cameBack = false;
    const auto k = with ({ { D::remember, 0.6f }, { D::slow, 1.0f }, { D::wrong, 0.0f }, { D::distance, 0.0f }, { D::resaves, 0.0f }, { D::lights_, 0.0f }, { D::mix, 1.0f } });
    const auto y = through (once, [&] (double) { return k; }, 44100.0, 512, [&] (D& p, double) { for (int i = 0; i < 5; ++i) cameBack = cameBack || p.light (D::memories + i) > 0.5f; });
    const auto low = toneMagnitude (y, 0, 220.0, 5 * 44100, 10 * 44100, 44100.0), beside = toneMagnitude (y, 0, 261.6, 5 * 44100, 10 * 44100, 44100.0);
    check (cameBack && low > 1.0e-4 && low > 20.0 * beside, "what you played comes back an octave down with Slow all the way up (" + String (dB (low, beside), 0) + " dB over another note)");
    const auto none = through (once, with ({ { D::remember, 0.0f }, { D::lights_, 0.0f } }));
    check (dB (both (none, 8.0, 11.0)) < -80.0, "with Remember at 0 nothing does");

    // Wrong
    const auto pitch = [&] (float wrong)
    {
        const auto z = through (melody ({ 69 }, 1.0), with ({ { D::remember, 0.0f }, { D::wrong, wrong }, { D::mix, 1.0f }, { D::resaves, 0.0f }, { D::distance, 0.0f } }));
        auto best = 0.0, at = 0.0;
        for (double hz = 400.0; hz < 450.0; hz += 0.5) if (const auto m = toneMagnitude (z, 0, hz, 9000, 21000, 44100.0); m > best) best = m, at = hz;
        return 1200.0 * std::log2 (at / 440.0);
    };
    const auto right = pitch (0.0f), wrong = pitch (1.0f);
    check (std::abs (right) < 8.0 && wrong < -60.0 && wrong > -145.0, "Wrong takes the other room from " + String (juce::roundToInt (right)) + " to " + String (juce::roundToInt (wrong)) + " cents");
}

void holds()
{
    const auto x = progression (0.75);
    const auto k = with ({ { D::remember, 0.0f }, { D::lights_, 0.0f } });
    const auto free = through (x, k);
    const auto turned = through (x, [&] (double t) { auto n = k; n[D::turn] = t >= 2.0 && t < 3.5 ? 1.0f : 0.0f; return n; });
    auto before = 0.0f, during = 0.0f, after = 0.0f, step = 0.0f, usual = 0.0f;
    for (int i = 1; i < x.getNumSamples(); ++i)
    {
        const auto t = i / 44100.0;
        const auto d = std::abs (free.getSample (0, i) - turned.getSample (0, i));
        if (t < 1.98) before = juce::jmax (before, d);
        else if (t > 2.1 && t < 3.5) during = juce::jmax (during, d);
        else if (t > 3.6) after = juce::jmax (after, d);
        step = juce::jmax (step, std::abs (turned.getSample (0, i) - turned.getSample (0, i - 1)));
        usual = juce::jmax (usual, std::abs (free.getSample (0, i) - free.getSample (0, i - 1)));
    }
    check (before <= 0.0f && during > 0.05f && after <= 0.0f && step < 1.3f * usual, "Turn sinks while it's held, and lets go without a trace (" + String (after, 6) + ") or a click (" + String (step, 3) + ", " + String (usual, 3) + " without)");

    const auto gone = [&] (double t) { auto n = with ({ { D::lights_, 0.0f }, { D::resaves, 0.0f } }); n[D::leave] = t >= 3.0 ? 1.0f : 0.0f; return n; };
    auto heard = 0.0;
    int doors = 0;
    const auto y = through (x, gone, 44100.0, 512, [&] (D& p, double t) { if (t > 3.6) for (int i = 0; i < 5; ++i) if (p.light (D::memories + i) > 0.5f) heard += 1.0, doors |= 1 << i; });
    check (heard > 20.0 && doors != 0 && dB (both (y, 3.6, 6.0), both (x, 3.6, 6.0)) < 3.0, "Leave: the memories crowd in, no louder than the guitar was (" + String (dB (both (y, 3.6, 6.0), both (x, 3.6, 6.0)), 1) + " dB)");
}

void panel()
{
    PedalProcessor p;
    p.addPedal (pe::findPedalType ("deadreckoning"));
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
    const auto& specs = pe::getPedalTypes()[(size_t) pe::findPedalType ("deadreckoning")].info.knobs;
    int right = 0;
    for (int k = 0; k <= D::volume; ++k)
        if (auto* s = dynamic_cast<juce::Slider*> (part (specs[(size_t) k].name))) { s->setValue (0.3, juce::sendNotificationSync); right += std::abs (param (k)->getValue() - 0.3f) < 1.0e-4f ? 1 : 0; }
    for (int i = 4; --i >= 0;) { press ("Place " + String (i + 1), true), press ("Place " + String (i + 1), false); right += pe::rotaryIndex (param (D::place)->getValue(), 4) == i ? 1 : 0; }
    for (const auto& [name, k] : { std::pair { "Leave", (int) D::leave }, { "Turn", (int) D::turn } }) { press (name, true); const auto down = param (k)->getValue(); press (name, false); right += down > 0.5f && param (k)->getValue() < 0.5f ? 1 : 0; }
    press ("Pedal", true), press ("Pedal", false);
    right += p.apvts.getParameter (PedalProcessor::bypassParamId (0))->getValue() > 0.5f ? 1 : 0;
    check (right == 15, "every door and button does what it says (" + String (right) + " of 15)");
    board.setLookAndFeel (nullptr);
}
} // namespace
} // namespace reckoningtests

static void deadReckoningTests()
{
    using namespace reckoningtests;
    std::cout << "Dead Reckoning\n";
    engine(), memories(), holds(), panel();
}
