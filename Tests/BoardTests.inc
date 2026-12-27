// The board itself: pedals made on demand, undo, the Splitter and Mixer, the noise gate, tails and meters.
// (Included by EngineTests.cpp.)

#include "Pedals/NoiseGate.h"

#include <atomic>
#include <thread>

namespace boardtests
{
namespace
{
using juce::String;

int typeOf (const char* id) { return pe::findPedalType (id); }

/** Runs a mono test signal through the plugin (both sides alike on a stereo board); returns the left/right output. */
juce::AudioBuffer<float> play (PedalProcessor& p, int numSamples, const std::function<float (int)>& input, int block = 512, int channelsOut = 2)
{
    juce::AudioBuffer<float> out (channelsOut, numSamples), b (channelsOut, block);
    juce::MidiBuffer midi;
    for (int s = 0; s < numSamples; s += block)
    {
        const int n = juce::jmin (block, numSamples - s);
        b.setSize (channelsOut, n, false, false, true);
        for (int ch = 0; ch < channelsOut; ++ch)
            for (int i = 0; i < n; ++i)
                b.setSample (ch, i, ch < p.getTotalNumInputChannels() ? input (s + i) : 0.0f);
        p.processBlock (b, midi);
        for (int ch = 0; ch < channelsOut; ++ch)
            out.copyFrom (ch, s, b, ch, 0, n);
    }
    return out;
}

float dbOf (float a, float b) { return juce::Decibels::gainToDecibels (a / juce::jmax (1.0e-9f, b), -200.0f); }

String rowString (const PedalProcessor& p)
{
    juce::StringArray s;
    const auto row = p.getRow();
    for (const auto item : row.items)
        s.add (item == BoardRow::splitter ? String ("[") : item == BoardRow::mixer ? String ("]") : BoardRow::isReceive (item) ? String (")")
               : pe::getPedalTypes()[(size_t) p.getSlotType (item)].info.id + ((row.onB >> item & 1u) != 0 ? "*" : ""));
    return s.joinIntoString (" ");
}

void set (PedalProcessor& p, const String& id, float realValue)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}

void loading()
{
    std::cout << "Pedals are made on demand\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 256);
    p.prepareToPlay (48000.0, 256);
    p.addPedal (typeOf ("kloncentaur"));
    p.addPedal (typeOf ("bosshm2"));
    // a pedal added while playing sounds the same as one there from the start
    const auto in = [] (int i) { return 0.3f * pluck (i); };
    const auto after = play (p, 24000, in, 256);
    PedalProcessor q;
    q.setPlayConfigDetails (2, 2, 48000.0, 256);
    q.addPedal (typeOf ("kloncentaur"));
    q.addPedal (typeOf ("bosshm2"));
    q.prepareToPlay (48000.0, 256);
    const auto before = play (q, 24000, in, 256);
    double worst = 0.0;
    for (int i = 0; i < 24000; ++i)
        worst = juce::jmax (worst, (double) std::abs (after.getSample (0, i) - before.getSample (0, i)));
    check (rmsOf (before, 0, 0, 24000) > 0.001f && worst < 1e-6, "added before or after prepareToPlay, the pedals sound the same (worst difference " + String (worst, 9) + ")");

    // a change of sample rate reaches the pedals on the board and any added later
    p.setPlayConfigDetails (2, 2, 96000.0, 128);
    p.prepareToPlay (96000.0, 128);
    p.addPedal (typeOf ("ibanezde7"));
    const auto fast = play (p, 48000, [] (int i) { return 0.3f * pluck (i, 96000.0); }, 128);
    check (allFiniteIn (fast) && rmsOf (fast, 0, 0, 48000) > 0.001f, "the board follows a change to 96 kHz");

    const auto start = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < 20; ++i)
    {
        PedalProcessor r;
        r.setPlayConfigDetails (2, 2, 48000.0, 512);
        r.prepareToPlay (48000.0, 512);
    }
    const auto ms = (juce::Time::getMillisecondCounterHiRes() - start) / 20.0;
    check (ms < 60.0, "an empty board opens in " + String (ms, 1) + " ms (it took 350 when every slot held every pedal)");
}

void highRates()
{
    std::cout << "Circuit pedals at high sample rates\n";
    for (const char* id : { "bosshm2", "rogermayeroctavia", "bossbd2", "bossod3", "ssbsmini", "devievershoegazer" })
    {
        const auto k = defaultsFor (id);
        const auto level = [&] (double fs)
        {
            const auto o = runPedal (id, k, 1.0, [fs] (int i) { return 0.25f * pluck (i, fs); }, fs);
            return allFiniteIn (o) ? rmsOf (o, 0, (int) (0.1 * fs), (int) fs) : 0.0f;
        };
        const auto at48 = level (48000.0), at96 = level (96000.0), at192 = level (192000.0);
        check (at48 > 0.0f && std::abs (dbOf (at96, at48)) < 0.7f && std::abs (dbOf (at192, at48)) < 0.7f,
               pe::getPedalTypes()[(size_t) typeOf (id)].info.name + ": as loud at 96 and 192 kHz as at 48 (" + String (dbOf (at96, at48), 2) + ", " + String (dbOf (at192, at48), 2) + " dB)");
    }
}

void undo()
{
    std::cout << "Undo and redo\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    check (! p.canUndo() && ! p.canRedo(), "nothing to undo on a new board");
    p.addPedal (typeOf ("cleanboost"));
    p.addPedal (typeOf ("kloncentaur"));
    p.addPedal (typeOf ("ibanezde7"));
    const auto klonSlot = p.getChain()[1];
    const auto klonKnob = PedalProcessor::knobParamId (klonSlot, 0), boostKnob = PedalProcessor::knobParamId (p.getChain()[0], 0);
    set (p, klonKnob, 0.77f);
    set (p, PedalProcessor::bypassParamId (klonSlot), 1.0f);

    p.removePedalAt (1);
    check (rowString (p) == "cleanboost ibanezde7" && p.getUndoName() == "Remove Centaur", "removed: " + rowString (p) + " (\"" + p.getUndoName() + "\")");
    set (p, boostKnob, 0.31f); // a knob on a pedal that stays
    p.addPedal (typeOf ("testdrive")); // takes the slot the Klon left
    p.undo();
    p.undo();
    check (rowString (p) == "cleanboost kloncentaur ibanezde7", "undo puts it back in its place: " + rowString (p));
    check (std::abs (p.apvts.getParameter (klonKnob)->getValue() - 0.77f) < 1e-4f && p.apvts.getParameter (PedalProcessor::bypassParamId (klonSlot))->getValue() > 0.5f,
           "with the settings it left with");
    check (std::abs (p.apvts.getParameter (boostKnob)->getValue() - 0.31f) < 1e-4f, "a pedal that stayed keeps the knob turned meanwhile");
    p.redo();
    check (rowString (p) == "cleanboost ibanezde7" && p.canRedo(), "redo takes it off again");
    p.redo();
    check (rowString (p) == "cleanboost testdrive ibanezde7" || rowString (p) == "cleanboost ibanezde7 testdrive", "and redoes the next step: " + rowString (p));
    check (! p.canRedo(), "then there's nothing left to redo");

    set (p, PedalProcessor::masterId, -9.0f);
    p.presets.setCurrentPresetName ("My board");
    const auto full = rowString (p);
    p.resetBoard();
    check (p.getRow().items.empty() && p.apvts.getParameter (PedalProcessor::masterId)->getCurrentValueAsText() == "0.0 dB", "Init empties the board");
    p.undo();
    check (rowString (p) == full && p.apvts.getParameter (PedalProcessor::masterId)->getCurrentValueAsText() == "-9.0 dB" && p.presets.getCurrentPresetName() == "My board",
           "undoing Init brings back the pedals, the master volume and the preset's name");
    check (renderRms (p) > 0.0f, "and it plays");

    p.movePedal (0, 2);
    p.undo();
    check (rowString (p) == full, "undoing a move");

    const int drive = p.getRow().find (p.getChain()[1]);
    const auto was = rowString (p);
    p.replacePedalAt (drive, typeOf ("fulltoneocd"));
    check (rowString (p).contains ("fulltoneocd") && p.getRow().items.size() == 3, "swap: " + rowString (p) + " (\"" + p.getUndoName() + "\")");
    p.undo();
    check (rowString (p) == was, "undoing a swap");

    juce::MemoryBlock state;
    p.getStateInformation (state);
    p.setStateInformation (state.getData(), (int) state.getSize());
    check (! p.canUndo() && ! p.canRedo(), "opening a project starts with nothing to undo");
    for (int i = 0; i < 130; ++i)
        p.movePedal (0, 1);
    int steps = 0;
    while (p.canUndo()) { p.undo(); ++steps; }
    check (steps == 100, "it remembers the last " + String (steps) + " steps");
}

void splitting()
{
    std::cout << "Splitter and Mixer\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    const auto tone = [] (int i) { return 0.2f * (float) (std::sin (0.013 * i) + std::sin (0.21 * i)); }; // 100 Hz and 1.6 kHz
    const auto dry = play (p, 48000, tone);
    const auto dryRms = rmsOf (dry, 0, 24000, 48000);

    check (p.addSplitter (0) && rowString (p) == "[ ]", "Splitter and Mixer come together: " + rowString (p));
    check (! p.addSplitter (0), "there can be only one");
    auto out = play (p, 48000, tone);
    double worst = 0.0;
    for (int i = 0; i < 48000; ++i)
        worst = juce::jmax (worst, (double) std::abs (out.getSample (0, i) - dry.getSample (0, i)));
    check (worst < 1e-6, "with nothing on either path the sound is untouched (" + String (worst, 9) + ")");

    set (p, "split_mode", 1.0f);
    out = play (p, 48000, tone);
    check (std::abs (dbOf (rmsOf (out, 0, 24000, 48000), dryRms)) < 0.1f, "lows on A and highs on B add up to the same level (" + String (dbOf (rmsOf (out, 0, 24000, 48000), dryRms), 2) + " dB)");
    const auto toneDb = [&] (const juce::AudioBuffer<float>& b, double radPerSample)
    { return juce::Decibels::gainToDecibels (toneMagnitude (b, 0, radPerSample * 48000.0 / juce::MathConstants<double>::twoPi, 24000, 48000) / 0.2, -200.0); };
    set (p, "mix_blend", 0.0f);
    out = play (p, 48000, tone);
    check (std::abs (toneDb (out, 0.013)) < 1.0 && toneDb (out, 0.21) < -40.0, "only A: 100 Hz " + String (toneDb (out, 0.013), 1) + " dB, 1.6 kHz " + String (toneDb (out, 0.21), 1) + " dB");
    set (p, "mix_blend", 1.0f);
    out = play (p, 48000, tone);
    check (toneDb (out, 0.013) < -20.0 && std::abs (toneDb (out, 0.21)) < 1.0, "only B: 100 Hz " + String (toneDb (out, 0.013), 1) + " dB, 1.6 kHz " + String (toneDb (out, 0.21), 1) + " dB");
    set (p, "split_mode", 0.0f);
    set (p, "mix_blend", 0.5f);

    // pedals on their own paths
    p.addPedal (typeOf ("cleanboost"), 1);
    const auto slot = p.getChain()[0];
    set (p, PedalProcessor::knobParamId (slot, 0), 1.0f); // +20 dB
    play (p, 9600, tone);
    set (p, "mix_blend", 0.0f);
    check (std::abs (dbOf (rmsOf (play (p, 48000, tone), 0, 24000, 48000), dryRms) - 20.0f) < 0.1f, "a boost on path A is on A");
    set (p, "mix_blend", 1.0f);
    check (std::abs (dbOf (rmsOf (play (p, 48000, tone), 0, 24000, 48000), dryRms)) < 0.1f, "and not on B");
    p.setPath (slot, 1);
    check (rowString (p) == "[ cleanboost* ]" && std::abs (dbOf (rmsOf (play (p, 48000, tone), 0, 24000, 48000), dryRms) - 20.0f) < 0.1f, "moved to path B: " + rowString (p));
    p.undo();
    check (rowString (p) == "[ cleanboost ]", "undo moves it back to A");
    p.redo();

    // an upside-down path cancels its twin; panning puts them on their own sides
    set (p, PedalProcessor::knobParamId (slot, 0), 0.0f);
    set (p, "mix_blend", 0.5f);
    set (p, "mix_flip_b", 1.0f);
    check (dbOf (rmsOf (play (p, 48000, tone), 0, 24000, 48000), dryRms) < -100.0f, "Flip B turns path B upside down");
    set (p, "mix_flip_b", 0.0f);
    set (p, "mix_pan_a", -1.0f);
    set (p, "mix_pan_b", 1.0f);
    set (p, PedalProcessor::knobParamId (slot, 0), 1.0f);
    out = play (p, 48000, tone);
    check (std::abs (dbOf (rmsOf (out, 1, 24000, 48000), rmsOf (out, 0, 24000, 48000)) - 20.0f) < 0.1f, "A panned left and B right");

    {
        // the same on a mono track: panning makes it stereo
        PedalProcessor m;
        m.setPlayConfigDetails (1, 2, 48000.0, 512);
        m.prepareToPlay (48000.0, 512);
        m.addSplitter (0);
        m.addPedal (typeOf ("cleanboost"), 1);
        set (m, PedalProcessor::knobParamId (0, 0), 1.0f);
        set (m, "mix_pan_a", -1.0f);
        set (m, "mix_pan_b", 1.0f);
        const auto o = play (m, 48000, tone);
        check (std::abs (dbOf (rmsOf (o, 0, 24000, 48000), rmsOf (o, 1, 24000, 48000)) - 20.0f) < 0.1f, "mono track: panned paths come out in stereo");
        // a ping-pong delay on one path only
        m.addPedal (typeOf ("ibanezde7"), 2);
        const auto delay = m.getChain()[1];
        set (m, PedalProcessor::knobParamId (delay, 6), 1.0f);
        set (m, "mix_pan_a", 0.0f);
        set (m, "mix_pan_b", 0.0f);
        check (allFiniteIn (play (m, 48000, tone)), "mono track: a stereo delay on one path");
    }

    // the row keeps itself possible
    PedalProcessor r;
    r.addPedal (typeOf ("cleanboost"));
    r.addPedal (typeOf ("testdrive"));
    r.addSplitter (1);
    check (rowString (r) == "cleanboost [ testdrive ]", "split from the second pedal on: " + rowString (r));
    r.setPath (r.getChain()[1], 1);
    r.movePedal (1, 9);
    check (rowString (r) == "cleanboost testdrive [ ]", "the Splitter can't pass the Mixer, and a pedal outside isn't on path B: " + rowString (r));
    r.movePedal (3, 0);
    check (rowString (r) == "cleanboost testdrive [ ]", "nor the Mixer the Splitter: " + rowString (r));
    r.removePedalAt (3);
    check (rowString (r) == "cleanboost testdrive" && r.getUndoName() == "Remove Splitter", "removing either removes both");
    r.undo();
    check (rowString (r) == "cleanboost testdrive [ ]", "and undo brings both back");
    while (r.addPedal (typeOf ("cleanboost"))) {}
    check (r.getChain().size() == (size_t) pe::kMaxSlots && r.isSplit(), "a split board still holds " + String (pe::kMaxSlots) + " pedals");
}

void aligned()
{
    std::cout << "Both paths arrive together\n";
    // Clean on A against a circuit pedal on B: the plugin must hold A back by exactly the pedal's oversampling delay
    for (const char* id : { "kloncentaur", "ssbsmini", "hktubefactor" })
    {
        auto pedal = pe::getPedalTypes()[(size_t) typeOf (id)].create();
        pedal->prepare (48000.0, 512, 2);
        const auto late = pedal->latencySamples();

        PedalProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        p.addSplitter (0);
        p.addPedal (typeOf (id), 1);
        p.setPath (p.getChain()[0], 1);
        set (p, "mix_blend", 0.0f); // listen to A alone
        play (p, 9600, [] (int) { return 0.0f; });
        const auto click = play (p, 512, [] (int i) { return i == 100 ? 1.0f : 0.0f; });
        int at = 0;
        for (int i = 0; i < 512; ++i)
            if (std::abs (click.getSample (0, i)) > std::abs (click.getSample (0, at))) at = i;
        check (late > 0 && at == 100 + late && std::abs (click.getSample (0, at) - 1.0f) < 1e-4f,
               pe::getPedalTypes()[(size_t) typeOf (id)].info.name + ": the clean path waits " + String (at - 100) + " samples for it (it's " + String (late) + " late)");
        set (p, PedalProcessor::bypassParamId (p.getChain()[0]), 1.0f);
        play (p, 9600, [] (int) { return 0.0f; });
        const auto bypassed = play (p, 512, [] (int i) { return i == 100 ? 1.0f : 0.0f; });
        check (std::abs (bypassed.getSample (0, 100) - 1.0f) < 1e-4f, "  and doesn't wait when it's bypassed");
    }
}

void saving()
{
    std::cout << "Saving a split board\n";
    PedalProcessor p;
    p.addPedal (typeOf ("cleanboost"));
    p.addPedal (typeOf ("bosshm2"));
    p.addPedal (typeOf ("ibanezde7"));
    p.addSplitter (1);
    p.movePedal (4, 3); // the delay stays behind the Mixer
    p.setPath (p.getChain()[1], 1);
    set (p, "split_freq", 777.0f);
    set (p, "mix_pan_b", 0.4f);
    const auto text = rowString (p);
    check (text == "cleanboost [ bosshm2* ] ibanezde7", "board: " + text);
    juce::MemoryBlock state;
    p.getStateInformation (state);
    PedalProcessor q;
    q.setStateInformation (state.getData(), (int) state.getSize());
    check (rowString (q) == text, "restored: " + rowString (q));
    check (std::abs (q.apvts.getRawParameterValue ("split_freq")->load() - 777.0f) < 1.5f && std::abs (q.apvts.getRawParameterValue ("mix_pan_b")->load() - 0.4f) < 0.01f, "with the Splitter's and Mixer's knobs");

    // a board saved before there was a Splitter
    auto xml = p.createStateXml();
    auto* chain = xml->getChildByName ("Chain");
    for (const char* tag : { "Splitter", "Mixer" })
        chain->removeChildElement (chain->getChildByName (tag), true);
    for (auto* pedal : chain->getChildIterator())
        pedal->removeAttribute ("path");
    for (int c = 0; c < PedalProcessor::numSplitControls; ++c)
        xml->removeChildElement (xml->getChildByAttribute ("id", PedalProcessor::splitParamId (c)), true);
    q.applyStateXml (*xml);
    check (rowString (q) == "cleanboost bosshm2 ibanezde7" && std::abs (q.apvts.getRawParameterValue ("split_freq")->load() - 250.0f) < 1.5f,
           "an older board loads as one line, with those knobs back at their defaults: " + rowString (q));
    // damaged: half a split
    chain->createNewChildElement ("Mixer");
    q.applyStateXml (*xml);
    check (rowString (q) == "cleanboost bosshm2 ibanezde7", "half a split is ignored");
}

void tails()
{
    std::cout << "Tails and resting\n";
    PedalProcessor p;
    check (p.getTailLengthSeconds() > 3600.0, "the host is told to keep it running, whatever is on the board");
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    const auto note = [] (int i) { return 0.3f * pluck (i); };
    const auto nothing = [] (int) { return 0.0f; };
    const auto milliseconds = [&] (int samples, const std::function<float (int)>& in)
    {
        const auto start = juce::Time::getMillisecondCounterHiRes();
        play (p, samples, in);
        return juce::Time::getMillisecondCounterHiRes() - start;
    };

    // two drives: they rest once everything is quiet, and wake as if they never had
    p.addPedal (typeOf ("fulltoneocd")); // (not the HM-2: its trapped charge drifts for many seconds, resting or not)
    p.addPedal (typeOf ("kloncentaur"));
    const auto playing = milliseconds (48000, note);
    play (p, 48000 * 19, nothing);
    const auto resting = milliseconds (48000, nothing);
    check (resting < playing * 0.1, "an OCD and a Klon rest while the track is silent (" + String (playing, 1) + " ms a second playing, " + String (resting, 2) + " resting)");
    const auto woken = play (p, 24000, note);
    auto ocd = pe::getPedalTypes()[(size_t) typeOf ("fulltoneocd")].create();
    auto klon = pe::getPedalTypes()[(size_t) typeOf ("kloncentaur")].create();
    juce::AudioBuffer<float> b (2, 48000 * 21 + 24000);
    for (int i = 0; i < b.getNumSamples(); ++i)
        for (int ch = 0; ch < 2; ++ch)
            b.setSample (ch, i, i < 48000 ? note (i) : i >= 48000 * 21 ? note (i - 48000 * 21) : 0.0f);
    int slot = 0;
    for (auto* pedal : { ocd.get(), klon.get() }) // the same, never resting
    {
        pedal->prepare (48000.0, 512, 2);
        const auto k = defaultsFor (slot++ == 0 ? "fulltoneocd" : "kloncentaur");
        for (int s = 0; s < b.getNumSamples(); s += 512)
            pedal->process (juce::dsp::AudioBlock<float> (b).getSubBlock ((size_t) s, (size_t) juce::jmin (512, b.getNumSamples() - s)), k);
    }
    double off = 0.0, all = 0.0;
    for (int i = 0; i < 24000; ++i)
    {
        const double awake = b.getSample (0, 48000 * 21 + i), d = woken.getSample (0, i) - awake;
        off += d * d;
        all += awake * awake;
    }
    check (10.0 * std::log10 (off / all) < -100.0, "and play on as if they hadn't (" + String (10.0 * std::log10 (off / all), 0) + " dB apart)");

    // a delay never rests: through a long silence the board gives exactly what the pedal gives by itself
    for (const char* id : { "ehxdeluxememoryman", "line6dl4" })
    {
        PedalProcessor q;
        q.setPlayConfigDetails (2, 2, 48000.0, 512);
        q.prepareToPlay (48000.0, 512);
        q.addPedal (typeOf (id));
        const auto once = [&] (int i) { return i < 12000 ? note (i) : 0.0f; };
        const auto board = play (q, 48000 * 13, once);
        const auto alone = runPedal (id, defaultsFor (id), 13.0, once);
        float worst = 0.0f;
        for (int i = 0; i < 48000 * 13; ++i)
            worst = juce::jmax (worst, std::abs (board.getSample (0, i) - alone.getSample (0, i)));
        check (worst < 1.0e-6f && rmsOf (board, 0, 24000, 48000) > 1.0e-4f, pe::getPedalTypes()[(size_t) typeOf (id)].info.name + ": 13 s of echoes, none cut short (" + String (worst, 9) + " apart)");
    }

    // every pedal that may rest really has gone quiet by then
    juce::StringArray missing;
    for (int t = 0; t < (int) pe::getPedalTypes().size(); ++t)
    {
        const auto& info = pe::getPedalTypes()[(size_t) t].info;
        if (pe::canSoundByItself (t))
            continue;
        const auto k = defaultsFor (info.id);
        const auto o = runPedal (info.id, k, 2.5, [] (int i) { return i < 24000 ? 0.3f * pluck (i) : 0.0f; });
        const auto was = rmsOf (o, 0, 0, 24000), later = rmsOf (o, 0, 96000, 120000);
        const auto idle = runPedal (info.id, k, 2.5, [] (int) { return 0.0f; }); // its own noise doesn't count (and keeps it awake)
        if (dbOf (later, was) > -50.0f && dbOf (later, rmsOf (idle, 0, 96000, 120000)) > 6.0f)
            missing.add (info.id + " " + String (dbOf (later, was), 0) + " dB");
    }
    check (missing.isEmpty(), "no pedal that may rest still sounds 1.5 s after the playing stops " + missing.joinIntoString (", "));
}

void meters()
{
    std::cout << "Meters\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.addPedal (typeOf ("cleanboost"));
    set (p, PedalProcessor::preGainId, 6.0f);
    set (p, PedalProcessor::masterId, -12.0f);
    play (p, 9600, [] (int i) { return 0.25f * std::sin (0.05f * (float) i); });
    p.takeInputPeak();
    p.takeOutputPeak();
    play (p, 9600, [] (int i) { return 0.25f * std::sin (0.05f * (float) i); });
    const auto in = juce::Decibels::gainToDecibels (p.takeInputPeak()), out = juce::Decibels::gainToDecibels (p.takeOutputPeak());
    check (std::abs (in + 6.04f) < 0.1f, "input: after Pre-Gain, before the first pedal (" + String (in, 2) + " dB)");
    check (std::abs (out + 13.04f) < 0.15f, "output: after the Master Volume (" + String (out, 2) + " dB)"); // the boost starts at +5 dB
    check (p.takeInputPeak() == 0.0f, "reading a meter clears it");
}

void gate()
{
    std::cout << "Noise Gate\n";
    using K = pe::NoiseGate::Knob;
    const auto noise = [] (int i) { return 0.0008f * std::sin (0.0079f * (float) i) + 0.0004f * std::sin (1.7f * (float) i * (float) i); }; // hum and hiss near -60 dB
    const auto phrase = [&] (int i) { return noise (i) + (i % 48000 < 24000 ? 0.3f * pluck (i % 48000) : 0.0f); };                         // half a second of note, half of nothing

    auto k = defaultsFor ("noisegate");
    k[K::listen] = 0.0f;
    k[K::threshold] = 0.5f; // -50 dB
    k[K::decay] = 0.2f;
    const auto dry = [&] { juce::AudioBuffer<float> b (2, 96000); for (int i = 0; i < 96000; ++i) for (int ch = 0; ch < 2; ++ch) b.setSample (ch, i, phrase (i)); return b; }();
    const auto out = runPedal ("noisegate", k, 2.0, phrase);
    check (std::abs (dbOf (rmsOf (out, 0, 48480, 52800), rmsOf (dry, 0, 48480, 52800))) < 0.1f, "a note comes through untouched");
    check (dbOf (rmsOf (out, 0, 90000, 95000), rmsOf (dry, 0, 90000, 95000)) < -60.0f, "the noise after it doesn't (" + String (dbOf (rmsOf (out, 0, 90000, 95000), rmsOf (dry, 0, 90000, 95000)), 0) + " dB)");
    float lost = 0.0f;
    for (int i = 48000; i < 48000 + 960; ++i)
        lost = juce::jmax (lost, std::abs (dry.getSample (0, i) - out.getSample (0, i)));
    check (lost < 0.12f, "the start of the note survives (worst sample off by " + String (lost, 3) + ")");

    // Behind a fuzz, listening to the guitar: silent between notes, though the fuzz's noise is nearly as loud as its notes
    const auto behindFuzz = [&] (bool listenToGuitar, bool withGate)
    {
        PedalProcessor p;
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        p.addPedal (typeOf ("bosshm2"));
        set (p, PedalProcessor::knobParamId (0, 3), 1.0f); // Distortion
        if (withGate)
        {
            p.addPedal (typeOf ("noisegate"));
            const auto slot = p.getChain()[1];
            set (p, PedalProcessor::knobParamId (slot, K::threshold), 0.5f);
            set (p, PedalProcessor::knobParamId (slot, K::decay), 0.2f);
            set (p, PedalProcessor::knobParamId (slot, K::listen), listenToGuitar ? 1.0f : 0.0f);
        }
        const auto o = play (p, 96000, phrase);
        return std::pair { rmsOf (o, 0, 50000, 60000), rmsOf (o, 0, 90000, 95000) };
    };
    const auto [noteRaw, gapRaw] = behindFuzz (false, false);
    const auto [noteOwn, gapOwn] = behindFuzz (false, true);
    const auto [noteKeyed, gapKeyed] = behindFuzz (true, true);
    check (dbOf (gapRaw, noteRaw) > -20.0f, "an HM-2 at full Distortion: the noise is only " + String (-dbOf (gapRaw, noteRaw), 0) + " dB below the note");
    check (dbOf (gapOwn, noteOwn) > -20.0f, "a gate that hears only the fuzz never closes at that setting (" + String (dbOf (gapOwn, noteOwn), 0) + " dB)");
    check (dbOf (gapKeyed, noteKeyed) < -70.0f && std::abs (dbOf (noteKeyed, noteRaw)) < 0.5f, "one that listens to the guitar silences it (" + String (dbOf (gapKeyed, noteKeyed), 0) + " dB) and leaves the note alone");

    // a dying note fades instead of being chopped or chattering, down to a bass's low E
    k[K::decay] = 0.5f;
    for (const auto hz : { 41.2f, 82.4f, 330.0f })
    {
        const auto w = juce::MathConstants<float>::twoPi * hz / 48000.0f;
        const auto faded = runPedal ("noisegate", k, 6.0, [w] (int i) { return 0.2f * std::exp (-(float) i / 24000.0f) * std::sin (w * (float) i); });
        int reopenings = 0;
        float previous = 1e9f;
        for (int s = 9600; s < 288000 - 4660; s += 4660) // four cycles of the low E at a time
        {
            const auto now = dbOf (rmsOf (faded, 0, s, s + 4660), 1.0f);
            if (now > previous + 0.5f && now > -110.0f) ++reopenings;
            previous = now;
        }
        check (reopenings == 0, "a dying " + String (hz, 0) + " Hz note only ever gets quieter");
    }

    pe::NoiseGate g;
    g.prepare (48000.0, 64, 2);
    juce::AudioBuffer<float> silent (2, 48000);
    silent.clear();
    g.process (juce::dsp::AudioBlock<float> (silent), k);
    check (g.light (0) < 0.01f, "its light goes out when it closes");
}

void editingWhilePlaying()
{
    std::cout << "Editing the board while it plays\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 64);
    p.prepareToPlay (48000.0, 64);
    std::atomic<bool> stop { false }, broken { false };
    std::atomic<int> blocks { 0 };
    std::thread audio ([&]
    {
        juce::AudioBuffer<float> b (2, 64);
        juce::MidiBuffer midi;
        for (int n = 0; ! stop; ++n)
        {
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 64; ++i)
                    b.setSample (ch, i, 0.2f * std::sin (0.05f * (float) (n * 64 + i)));
            p.processBlock (b, midi);
            for (int i = 0; i < 64; ++i)
                if (! std::isfinite (b.getSample (0, i)))
                    broken = true;
            ++blocks;
        }
    });
    juce::Random random (7);
    const char* const ids[] { "cleanboost", "kloncentaur", "noisegate", "ibanezde7", "bossce2", "bosshm2", "bossrv6", "testdrive", "dunlopcrybaby", "bossdd8" };
    int edits = 0;
    const auto end = juce::Time::getMillisecondCounter() + 4000;
    for (; juce::Time::getMillisecondCounter() < end; ++edits)
    {
        const auto size = juce::jmax (1, (int) p.getRow().items.size());
        switch (random.nextInt (9))
        {
            case 0: case 1: p.addPedal (typeOf (ids[random.nextInt (10)]), random.nextInt (size + 1)); break;
            case 2: p.removePedalAt (random.nextInt (size)); break;
            case 3: p.movePedal (random.nextInt (size), random.nextInt (size)); break;
            case 4: p.replacePedalAt (random.nextInt (size), typeOf (ids[random.nextInt (10)])); break;
            case 5: p.undo(); break;
            case 6: p.redo(); break;
            case 7: if (! p.addSplitter (random.nextInt (size))) p.setPath (random.nextInt (pe::kMaxSlots), random.nextInt (2)); break;
            default: if (random.nextInt (20) == 0) p.resetBoard(); else p.getPedalLight (random.nextInt (pe::kMaxSlots), 0); break;
        }
    }
    stop = true;
    audio.join();
    check (! broken && blocks > 100 && edits > 100, String (edits) + " edits during " + String (blocks.load()) + " blocks, no crash and no bad samples");
}
} // namespace
} // namespace boardtests

/** Independent parts, to run side by side. */
static void boardTests (int part)
{
    using namespace boardtests;
    switch (part)
    {
        case 0: loading(); undo(); break;
        case 1: splitting(); saving(); break;
        case 2: aligned(); meters(); gate(); break;
        case 3: editingWhilePlaying(); highRates(); break;
        default: tails(); break;
    }
}
constexpr int boardTestParts = 5;
