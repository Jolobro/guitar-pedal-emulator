// Death By Audio Total Sonic Annihilation 2, and the feedback loops it brings to the board: the row, the engine that runs
// pedals inside a loop one sample at a time, the short cut through their oversampling, and how it all looks.
// (Included by EngineTests.cpp; run alone with --tsa2, or one part of it with --tsa2=3.)

#include "Pedals/DBATotalSonicAnnihilation.h"
#include "UI/RoutingTiles.h"

namespace tsa2tests
{
namespace
{
using juce::String;
using boardtests::play;
using boardtests::rowString;
using boardtests::set;
using boardtests::typeOf;
using boardtests::dbOf;
using Sound = juce::AudioBuffer<float>;
const char* const tsa = "dbatsa2";
enum Knob { feedback, phase, activeBoost, gain, limit };

void ready (PedalProcessor& p, double fs = 48000.0, int block = 512, int in = 2)
{
    p.setPlayConfigDetails (in, 2, fs, block);
    p.prepareToPlay (fs, block);
}
/** The slot a pedal is in, and one of its knobs. */
int slotOf (const PedalProcessor& p, const char* id)
{
    for (const auto slot : p.getChain())
        if (pe::getPedalTypes()[(size_t) p.getSlotType (slot)].info.id == id)
            return slot;
    return -1;
}
void turn (PedalProcessor& p, const char* id, int knob, float to) { set (p, PedalProcessor::knobParamId (slotOf (p, id), knob), to); }
void setAll (PedalProcessor& p, float f, float ph, float on, float g, float l)
{
    int k = 0;
    for (const auto v : { f, ph, on, g, l })
        turn (p, tsa, k++, v);
}
void bypass (PedalProcessor& p, const char* id, bool off) { set (p, PedalProcessor::bypassParamId (slotOf (p, id)), off ? 1.0f : 0.0f); }
float silence (int) { return 0.0f; }
float guitar (int i) { return 0.3f * pluck (i); }

float worstApart (const Sound& a, const Sound& b, int from, int to)
{
    auto worst = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = from; i < to; ++i)
            worst = juce::jmax (worst, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
    return worst;
}

/** The strongest frequency in the last 8192 samples, or 0 if they're quiet. */
double howl (const Sound& s, int ch = 0, double fs = 48000.0)
{
    constexpr int order = 13, size = 1 << order;
    const auto from = s.getNumSamples() - size;
    if (rmsOf (s, ch, from, s.getNumSamples()) < 0.002f)
        return 0.0;
    juce::dsp::FFT fft (order);
    std::vector<float> d (2 * size, 0.0f);
    for (int i = 0; i < size; ++i)
        d[(size_t) i] = s.getSample (ch, from + i) * (0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / size));
    fft.performFrequencyOnlyForwardTransform (d.data());
    return (double) (std::max_element (d.begin() + 2, d.begin() + size / 2) - d.begin()) * fs / size;
}

//==============================================================================
void rows()
{
    std::cout << "Loops in the row\n";
    juce::Random random (11);
    int broken = 0, lost = 0, moved = 0;
    for (int n = 0; n < 40000; ++n)
    {
        BoardRow row;
        std::vector<int> bag { 0, 1, 2, 3, 4, 5, 6, 7 };
        for (int left = random.nextInt (9); left > 0; --left)
        {
            const auto at = random.nextInt ((int) bag.size());
            row.items.push_back (bag[(size_t) at]);
            bag.erase (bag.begin() + at);
        }
        uint32_t loops = 0;
        const auto pedals = row.items;
        for (int l = random.nextInt (3); l > 0 && ! pedals.empty(); --l)
            loops |= 1u << pedals[(size_t) random.nextInt ((int) pedals.size())];
        const auto drop = [&] (int item) { row.items.insert (row.items.begin() + random.nextInt ((int) row.items.size() + 1), item); };
        if (random.nextInt (2) == 0) { drop (BoardRow::splitter); drop (BoardRow::mixer); }
        for (int slot = 0; slot < 8; ++slot)
            if ((loops >> slot & 1u) != 0 ? random.nextInt (4) != 0 : random.nextInt (12) == 0) // some missing, some that don't belong
                drop (BoardRow::receiveOf (slot));
        row.onB = (uint32_t) random.nextInt (256);

        row.tidy (loops);
        const auto once = row;
        row.tidy (loops);
        moved += once.items != row.items || once.onB != row.onB;
        const auto back = BoardRow::fromPacked (row.pack());
        lost += back.items != row.items || back.onB != row.onB;

        bool good = row.isSplit() == (row.find (BoardRow::splitter) >= 0) && row.find (BoardRow::splitter) <= row.find (BoardRow::mixer);
        for (int slot = 0; slot < 8; ++slot)
        {
            const auto from = row.find (slot), to = row.find (BoardRow::receiveOf (slot));
            good = good && (to >= 0) == ((loops >> slot & 1u) != 0);
            if (to < 0)
                continue;
            good = good && to > from && row.isBetween (from) == row.isBetween (to);
            for (int other = 0; other < 8; ++other) // on the same stretch of cable, one inside the other or one after the other
                if (const auto f2 = row.find (other), t2 = row.find (BoardRow::receiveOf (other)); t2 >= 0 && row.isInLoop (f2, slot))
                    good = good && t2 < to;
        }
        for (int slot = 0; slot < 8; ++slot)
            if ((row.onB >> slot & 1u) != 0)
                good = good && row.isBetween (row.find (slot));
        broken += ! good;
    }
    check (broken == 0, "40000 jumbled rows all come out possible: every loop closes after it opens, on the same stretch of cable (" + String (broken) + " don't)");
    check (moved == 0, "and putting them right again changes nothing");
    check (lost == 0, "all of them survive being packed into 64 bits (" + String (lost) + " lost)");
    check (BoardRow().pack() == 0 && BoardRow::fromPacked (0).items.empty(), "an empty board is still 0");
}

void editing()
{
    std::cout << "Loops on the board\n";
    PedalProcessor p;
    p.addPedal (typeOf ("cleanboost"));
    p.addPedal (typeOf ("testdrive"));
    p.addPedal (typeOf (tsa), 1);
    check (rowString (p) == "cleanboost dbatsa2 testdrive )", "everything after it goes in the loop: " + rowString (p));
    p.addPedal (typeOf ("noisegate"));
    check (rowString (p) == "cleanboost dbatsa2 testdrive noisegate )", "a pedal added at the end goes in too: " + rowString (p));
    p.movePedal (4, 3);
    check (rowString (p) == "cleanboost dbatsa2 testdrive ) noisegate" && p.getUndoName() == "Move Receive", "the end of the loop can be moved: " + rowString (p));
    p.addPedal (typeOf ("ibanezde7"));
    check (rowString (p) == "cleanboost dbatsa2 testdrive ) noisegate ibanezde7", "then the end of the board is behind it: " + rowString (p));
    p.movePedal (3, 0);
    check (rowString (p) == "cleanboost dbatsa2 ) testdrive noisegate ibanezde7", "it can't go in front of its pedal: " + rowString (p));
    p.undo();
    p.movePedal (1, 5);
    check (rowString (p) == "cleanboost testdrive noisegate ibanezde7 dbatsa2 )", "a pedal moved past it takes it along: " + rowString (p));
    p.undo();
    check (rowString (p) == "cleanboost dbatsa2 testdrive ) noisegate ibanezde7", "undo: " + rowString (p));
    const auto before = rowString (p);
    p.removePedalAt (3);
    check (rowString (p) == "cleanboost testdrive noisegate ibanezde7" && p.getUndoName() == "Remove Total Sonic Annihilation 2", "taking either away takes both: " + rowString (p));
    p.undo();
    check (rowString (p) == before, "and undo brings both back");
    p.replacePedalAt (1, typeOf ("kloncentaur"));
    check (rowString (p) == "cleanboost kloncentaur testdrive noisegate ibanezde7", "swapped for another pedal, the loop goes: " + rowString (p));
    p.replacePedalAt (2, typeOf (tsa));
    check (rowString (p) == "cleanboost kloncentaur dbatsa2 noisegate ibanezde7 )", "swapped in, it loops what follows: " + rowString (p));

    // two is all there's room for
    check (p.whyNoRoom (typeOf (tsa)).isEmpty() && p.addPedal (typeOf (tsa), 3) && rowString (p) == "cleanboost kloncentaur dbatsa2 dbatsa2 noisegate ibanezde7 ) )", "one loop inside another: " + rowString (p));
    const auto full = rowString (p);
    check (! p.addPedal (typeOf (tsa)) && ! p.replacePedalAt (0, typeOf (tsa)) && rowString (p) == full && p.whyNoRoom (typeOf (tsa)).isNotEmpty(), "a third is refused: \"" + p.whyNoRoom (typeOf (tsa)) + "\"");
    check (p.whyNoRoom (typeOf (tsa), p.getChain()[2]).isEmpty() && p.replacePedalAt (2, typeOf (tsa)), "but one can take the place of another");
    p.movePedal (6, 5); // the inner loop's end over a pedal
    check (rowString (p) == "cleanboost kloncentaur dbatsa2 dbatsa2 noisegate ) ibanezde7 )", "the inner loop shortened: " + rowString (p));
    p.movePedal (7, 5); // the outer one's end into the inner
    check (rowString (p) == "cleanboost kloncentaur dbatsa2 dbatsa2 noisegate ) ) ibanezde7", "the outer one can't end inside it: " + rowString (p));

    // with a Splitter
    PedalProcessor q;
    q.addPedal (typeOf (tsa));
    q.addPedal (typeOf ("cleanboost"));
    q.addPedal (typeOf ("testdrive"));
    q.movePedal (3, 2);
    q.addSplitter (1);
    check (rowString (q) == "dbatsa2 [ cleanboost ] ) testdrive", "split inside a loop, the paths join before it ends: " + rowString (q));
    q.movePedal (4, 3);
    check (rowString (q) == "dbatsa2 [ cleanboost ] ) testdrive", "a loop can't end between the Splitter and the Mixer if it began outside: " + rowString (q));
    q.movePedal (1, 0);
    check (rowString (q) == "[ dbatsa2 cleanboost ) ] testdrive", "the Splitter moved in front: the loop is on path A: " + rowString (q));
    q.movePedal (3, 5);
    check (rowString (q) == "[ dbatsa2 cleanboost ) ] testdrive", "and stays on it: " + rowString (q));
    q.addPedal (typeOf ("noisegate"), 2);
    q.setPath (slotOf (q, "noisegate"), 1);
    const auto row = q.getRow();
    check (rowString (q) == "[ dbatsa2 noisegate* cleanboost ) ] testdrive" && ! row.isInAnyLoop (2) && row.isInAnyLoop (3), "a pedal on path B isn't in a loop on path A");
    q.setPath (slotOf (q, tsa), 1);
    check (q.getRow().isInAnyLoop (2) && ! q.getRow().isInAnyLoop (3), "move the loop to path B, and it's the other way round");

    // saving
    juce::MemoryBlock state;
    for (auto* from : { &p, &q })
    {
        from->getStateInformation (state);
        PedalProcessor r;
        r.setStateInformation (state.getData(), (int) state.getSize());
        check (rowString (r) == rowString (*from), "saved and restored: " + rowString (r));
        auto xml = from->createStateXml();
        auto* chain = xml->getChildByName ("Chain");
        while (auto* receive = chain->getChildByName ("Receive"))
            chain->removeChildElement (receive, true);
        r.applyStateXml (*xml);
        check (r.getRow().loopCount() == from->getRow().loopCount(), "without its ends, every loop gets one again: " + rowString (r));
    }
}

//==============================================================================
void routing()
{
    std::cout << "Running pedals in a loop\n";
    // switched off, the loop stays in the signal and nothing else is left of it
    const auto chain = [] (PedalProcessor& p, bool withLoop)
    {
        ready (p);
        if (withLoop)
            p.addPedal (typeOf (tsa));
        for (const char* id : { "fulltoneocd", "ibanezde7", "bossrv6" })
            p.addPedal (typeOf (id));
    };
    PedalProcessor with, without;
    chain (with, true);
    chain (without, false);
    bypass (with, tsa, true);
    play (with, 4800, silence);
    play (without, 4800, silence);
    const auto a = play (with, 48000, guitar), b = play (without, 48000, guitar);
    check (worstApart (a, b, 0, 48000) == 0.0f && rmsOf (a, 0, 0, 48000) > 0.001f, "bypassed, the pedals in it play exactly as they do without it");

    // nothing in it, or nothing switched on
    PedalProcessor alone;
    ready (alone);
    alone.addPedal (typeOf (tsa));
    setAll (alone, 0.9f, 1.0f, 0.0f, 1.0f, 1.0f);
    auto out = play (alone, 24000, guitar);
    double off = 0.0;
    for (int i = 0; i < 24000; ++i)
        off = juce::jmax (off, (double) std::abs (out.getSample (0, i) - guitar (i)));
    check (off < 1e-6, "empty and with the boost off it's a piece of wire");
    setAll (alone, 0.4f, 1.0f, 1.0f, 0.4f, 0.5f);
    PedalProcessor idle;
    ready (idle);
    idle.addPedal (typeOf (tsa));
    idle.addPedal (typeOf ("bosshm2"));
    bypass (idle, "bosshm2", true);
    setAll (idle, 0.4f, 1.0f, 1.0f, 0.4f, 0.5f);
    for (auto* p : { &alone, &idle })
        play (*p, 24000, silence);
    check (worstApart (play (alone, 24000, guitar), play (idle, 24000, guitar), 0, 24000) < 1e-3f, "a loop whose only pedal is switched off sounds like an empty one");

    // the same whatever the host's buffer size
    const auto withBlocks = [] (int block)
    {
        PedalProcessor p;
        ready (p, 48000.0, 512);
        p.addPedal (typeOf (tsa));
        p.addPedal (typeOf ("fulltoneocd"));
        p.addPedal (typeOf ("line6dl4"));
        setAll (p, 0.35f, 1.0f, 1.0f, 0.3f, 0.5f);
        return play (p, 24000, guitar, block);
    };
    const auto reference = withBlocks (512);
    auto apart = 0.0f;
    for (const int block : { 1, 37, 128 })
        apart = juce::jmax (apart, worstApart (withBlocks (block), reference, 0, 12000));
    check (apart < 2e-3f && rmsOf (reference, 0, 0, 12000) > 0.01f, "the same sound with buffers of 1, 37, 128 and 512 samples (" + String (apart, 6) + " apart)");

    const auto nested = [] (int block)
    {
        PedalProcessor p;
        ready (p);
        for (const char* id : { tsa, tsa, "kloncentaur", "bossdd8" })
            p.addPedal (typeOf (id));
        p.movePedal (4, 3); // T T Klon ) DD-8 )
        for (int which = 0; which < 2; ++which)
            for (auto [knob, to] : { std::pair { (int) feedback, 0.4f }, { (int) activeBoost, which == 0 ? 0.0f : 1.0f }, { (int) gain, 0.3f }, { (int) limit, 0.6f } })
                set (p, PedalProcessor::knobParamId (p.getChain()[(size_t) which], knob), to);
        return std::pair { rowString (p), play (p, 24000, guitar, block) };
    };
    const auto [order, twice] = nested (512);
    check (order == "dbatsa2 dbatsa2 kloncentaur ) bossdd8 )" && allFiniteIn (twice) && rmsOf (twice, 0, 0, 24000) > 0.001f && worstApart (nested (50).second, twice, 0, 12000) < 2e-3f,
           "one loop inside another, the same with any buffer: " + order);

    // the feedback does something, more of it the further FEEDBACK is up
    const auto echoes = [] (float amount)
    {
        PedalProcessor p;
        ready (p);
        p.addPedal (typeOf (tsa));
        p.addPedal (typeOf ("bossdd8"));
        setAll (p, amount, 1.0f, 0.0f, 0.0f, 0.0f);
        const auto s = play (p, 96000, [] (int i) { return i < 2400 ? 0.3f * std::sin (0.08f * (float) i) : 0.0f; });
        return rmsOf (s, 0, 72000, 96000);
    };
    const float tail[] { echoes (0.0f), echoes (0.6f), echoes (1.0f) };
    check (tail[1] > 1.3f * tail[0] && tail[2] > 1.5f * tail[1], "a delay's echoes ring on as FEEDBACK goes up (" + String (dbOf (tail[1], tail[0]), 1) + " and " + String (dbOf (tail[2], tail[0]), 1) + " dB more)");

    // left and right stay apart
    PedalProcessor st;
    ready (st);
    st.addPedal (typeOf (tsa));
    st.addPedal (typeOf ("kloncentaur"));
    setAll (st, 0.3f, 1.0f, 0.0f, 0.0f, 0.0f);
    juce::MidiBuffer midi;
    Sound s (2, 512);
    float left = 0.0f, right = 0.0f;
    for (int n = 0; n < 60; ++n)
    {
        for (int i = 0; i < 512; ++i)
            s.setSample (0, i, guitar (n * 512 + i)), s.setSample (1, i, 0.0f);
        st.processBlock (s, midi);
        if (n > 10)
            left = juce::jmax (left, rmsOf (s, 0, 0, 512)), right = juce::jmax (right, rmsOf (s, 1, 0, 512));
    }
    check (left > 0.01f && right < 0.01f * left, "a signal on the left stays there (" + String (dbOf (right, left), 0) + " dB on the right)");

    // on one of two paths, both still arrive together
    PedalProcessor sp;
    ready (sp);
    sp.addSplitter (0);
    sp.addPedal (typeOf (tsa), 1);
    sp.addPedal (typeOf ("cleanboost"), 2);
    set (sp, PedalProcessor::knobParamId (slotOf (sp, "cleanboost"), 0), 0.0f);
    setAll (sp, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f);
    const auto tone = [] (int i) { return 0.2f * std::sin (0.05f * (float) i); };
    const auto both = play (sp, 24000, tone);
    check (rowString (sp) == "[ dbatsa2 cleanboost ) ]" && std::abs (dbOf (rmsOf (both, 0, 12000, 24000), 0.1414f)) < 0.5f, "on one path of a split board: " + rowString (sp));
    // and with the whole split in the loop
    PedalProcessor in;
    ready (in);
    in.addPedal (typeOf (tsa));
    in.addPedal (typeOf ("kloncentaur"));
    in.addPedal (typeOf ("ibanezde7"));
    in.addSplitter (1);
    in.setPath (slotOf (in, "ibanezde7"), 1);
    set (in, "split_mode", 1.0f);
    const auto split = play (in, 48000, guitar);
    check (rowString (in) == "dbatsa2 [ kloncentaur ibanezde7* ] )" && allFiniteIn (split) && rmsOf (split, 0, 24000, 48000) > 0.001f, "and with a split inside the loop: " + rowString (in));
    // a noise gate in the loop still hears the guitar as it came in
    PedalProcessor ng;
    ready (ng);
    ng.addPedal (typeOf (tsa));
    ng.addPedal (typeOf ("fulltoneocd"));
    ng.addPedal (typeOf ("noisegate"));
    setAll (ng, 0.6f, 1.0f, 1.0f, 0.6f, 0.5f);
    play (ng, 48000, guitar);
    const auto gap = play (ng, 48000, silence);
    check (rmsOf (gap, 0, 40000, 48000) < 1e-4f, "a noise gate in the loop stops the howl when the guitar does (" + String (dbOf (rmsOf (gap, 0, 40000, 48000), 1.0f), 0) + " dB)");
}

//==============================================================================
void circuit()
{
    std::cout << "Total Sonic Annihilation 2\n";
    const auto alone = [] (float f, float ph, float g, float l, const std::function<float (int)>& in, double seconds = 1.0)
    { return runPedal (tsa, { f, ph, 1.0f, g, l }, seconds, in); };
    const auto gainAt = [&] (float g, double hz)
    {
        const auto o = alone (0.0f, 0.0f, g, 1.0f, [hz] (int i) { return 0.001f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / 48000.0); }, 0.5);
        return juce::Decibels::gainToDecibels (toneMagnitude (o, 0, hz, 12000, 24000) / 0.001);
    };
    check (gainAt (0.0f, 1000.0) < 0.0 && gainAt (0.5f, 500.0) > 25.0 && gainAt (1.0f, 120.0) > 33.0, "the boost: " + String (gainAt (0.0f, 1000.0), 1) + " dB at the bottom of GAIN, " + String (gainAt (0.5f, 500.0), 1)
           + " half way, " + String (gainAt (1.0f, 120.0), 1) + " at the top");
    check (gainAt (0.2f, 100.0) < gainAt (0.2f, 800.0) - 7.0, "it's lean below 480 Hz (100 Hz is " + String (gainAt (0.2f, 800.0) - gainAt (0.2f, 100.0), 1) + " dB down)");

    // nothing in the loop: it howls by itself with PHASE up, lower the harder it's driven, and keeps quiet with it down
    const auto low = howl (alone (0.6f, 1.0f, 1.0f, 0.5f, silence)), mid = howl (alone (0.6f, 1.0f, 0.8f, 0.5f, silence));
    check (low > 250.0 && low < 600.0 && mid > low * 1.3, "alone, PHASE up: it howls at " + String (mid, 0) + " Hz, and at " + String (low, 0) + " with GAIN full up");
    check (howl (alone (0.0f, 1.0f, 0.25f, 0.45f, silence)) == 0.0, "not with the knobs low");
    check (howl (alone (0.6f, 0.0f, 1.0f, 0.5f, silence)) == 0.0, "nor with PHASE down");
    // LIMIT is a volume control, and turning it down stops the howl
    const auto loud = rmsOf (alone (0.3f, 1.0f, 0.5f, 0.9f, guitar), 0, 0, 24000), soft = rmsOf (alone (0.3f, 1.0f, 0.5f, 0.4f, guitar), 0, 0, 24000);
    check (dbOf (loud, soft) > 12.0f && howl (alone (0.6f, 1.0f, 1.0f, 0.15f, silence)) == 0.0, "LIMIT turns it down (" + String (dbOf (soft, loud), 1) + " dB) and tames it");

    // every corner of it, alone and with a pedal in the loop
    juce::StringArray bad;
    float top = 0.0f;
    for (int corner = 0; corner < 64; ++corner)
    {
        const pe::KnobValues k { corner & 1 ? 1.0f : 0.0f, corner & 2 ? 1.0f : 0.0f, corner & 4 ? 1.0f : 0.0f, corner & 8 ? 1.0f : 0.0f, corner & 16 ? 1.0f : 0.0f };
        Sound o;
        if (corner < 32)
            o = runPedal (tsa, k, 0.3, [] (int i) { return 2.0f * pluck (i); });
        else
        {
            PedalProcessor p;
            ready (p);
            p.addPedal (typeOf (tsa));
            p.addPedal (typeOf ("cleanboost")); // +20 dB and no limits of its own
            turn (p, "cleanboost", 0, 1.0f);
            setAll (p, k[0], k[1], k[2], k[3], k[4]);
            o = play (p, 14400, [] (int i) { return 2.0f * pluck (i); });
        }
        if (! allFiniteIn (o))
            bad.add (String (corner));
        top = juce::jmax (top, o.getMagnitude (0, o.getNumSamples()));
    }
    check (bad.isEmpty() && top < 25.0f, "every extreme of every control, alone and round a +20 dB boost, stays finite (peak " + String (top, 1) + " V)" + (bad.isEmpty() ? "" : ", bad: " + bad.joinIntoString (",")));

    // a passive loop round a pedal that doesn't amplify never runs away, not even up where a sample's delay counts
    auto ringing = 0.0f;
    for (const float f : { 0.3f, 0.5f, 0.8f, 1.0f })
        for (const bool flipped : { false, true })
        {
            PedalProcessor p;
            ready (p);
            p.addPedal (typeOf (tsa));
            p.addPedal (typeOf ("cleanboost"));
            turn (p, "cleanboost", 0, 0.0f); // 0 dB
            if (flipped)
            {
                p.addSplitter (2); // turns the signal over
                set (p, "mix_blend", 1.0f);
                set (p, "mix_flip_b", 1.0f);
            }
            setAll (p, f, 1.0f, 0.0f, 0.0f, 0.0f);
            const auto o = play (p, 48000, [] (int i) { return i < 4800 ? guitar (i) : 0.0f; });
            ringing = juce::jmax (ringing, rmsOf (o, 0, 40000, 48000));
        }
    check (ringing < 1e-4f, "with the boost off and a pedal in the loop that doesn't amplify, upright or flipped, it never howls (" + String (dbOf (ringing, 1.0f), 0) + " dB left)");
}

/** What keeps the loop from whistling at the very top, where the circuit doesn't. */
void watchdog()
{
    std::cout << "No whistling where the circuit doesn't\n";
    const auto feed = [] (pe::tsa2::Watchdog& w, double hz, double level, double seconds)
    {
        auto lowest = 1.0, last = 1.0;
        for (int i = 0; i < (int) (seconds * 48000.0); ++i)
        {
            const auto x = level * std::sin (juce::MathConstants<double>::twoPi * hz * i / 48000.0);
            last = w.process ({ x, x });
            lowest = juce::jmin (lowest, last);
        }
        return std::pair { lowest, last };
    };
    pe::tsa2::Watchdog w;
    w.prepare (48000.0);
    check (feed (w, 300.0, 0.5, 0.5).first == 1.0 && feed (w, 4000.0, 0.5, 0.5).first == 1.0, "howls at 300 Hz and 4 kHz are none of its business");
    w.reset();
    check (feed (w, 10000.0, 0.5, 0.004).second < 0.5, "a whistle at 10 kHz turns the feedback down within milliseconds");
    const auto after = feed (w, 200.0, 0.1, 0.5).second;
    check (after < 0.8, "it stays down for a while once the whistle is gone (" + String (juce::Decibels::gainToDecibels (after), 1) + " dB)");
    w.reset();
    const auto stubborn = feed (w, 10000.0, 0.5, 1.6);
    check (stubborn.first < 0.021 && stubborn.second == 1.0, "one that goes on regardless isn't the loop's doing: the feedback comes back");

    // the case it's for: nothing but a clean pedal in the loop, PHASE down, everything well up
    juce::StringArray whistling;
    for (const char* id : { "cleanboost", "bossdd8", "bossrv6", "mxrphaser", "bossce2" })
        for (const float f : { 0.5f, 0.7f, 0.9f })
        {
            PedalProcessor p;
            ready (p);
            p.addPedal (typeOf (tsa));
            p.addPedal (typeOf (id));
            setAll (p, f, 0.0f, 1.0f, 0.5f, 0.55f);
            const auto hz = howl (play (p, 48000 * 4, [] (int i) { return i < 4800 ? guitar (i) : 0.0f; }));
            if (hz > 7000.0)
                whistling.add (String (id) + " at " + String (hz, 0));
        }
    check (whistling.isEmpty(), "clean pedals with PHASE down and everything up: no whistle " + whistling.joinIntoString (", "));
}

/** Frequencies from a separate calculation of the whole loop, pedal and all, in steps of 1.3 microseconds. */
void pitch()
{
    std::cout << "What a loop howls at\n";
    struct Case { const char* id; float f, ph, on; double truth; };
    for (const auto& c : { Case { "fulltoneocd", 0.3f, 1.0f, 0.0f, 2490.0 }, { "fulltoneocd", 0.6f, 1.0f, 0.0f, 1359.0 }, { "fulltoneocd", 0.9f, 1.0f, 0.0f, 533.0 }, { "fulltoneocd", 0.6f, 1.0f, 1.0f, 1822.0 },
                           { "jhspackrat", 0.3f, 1.0f, 0.0f, 2126.0 }, { "jhspackrat", 0.9f, 1.0f, 1.0f, 1224.0 }, { "kloncentaur", 0.9f, 1.0f, 0.0f, 697.0 }, { "kloncentaur", 0.3f, 0.0f, 1.0f, 0.0 },
                           { "dod250", 0.6f, 1.0f, 0.0f, 1646.0 }, { "mxrphaser", 0.6f, 1.0f, 0.0f, 0.0 }, { "jhsmuffuletta", 0.6f, 1.0f, 1.0f, 919.0 } })
    {
        PedalProcessor p;
        ready (p);
        p.addPedal (typeOf (tsa));
        p.addPedal (typeOf (c.id));
        setAll (p, c.f, c.ph, c.on, 0.3f, 0.5f);
        const auto hz = howl (play (p, 38400, silence));
        const auto semitones = hz > 0.0 && c.truth > 0.0 ? 12.0 * std::log2 (hz / c.truth) : 0.0;
        check ((hz > 0.0) == (c.truth > 0.0) && std::abs (semitones) < 5.0,
               pe::getPedalTypes()[(size_t) typeOf (c.id)].info.name + (c.on > 0.5f ? ", boost on" : "") + ", FEEDBACK " + String (c.f * 10.0f, 0) + ": "
                   + (c.truth > 0.0 ? String (hz, 0) + " Hz, the circuit itself at " + String (c.truth, 0) : String (hz > 0.0 ? "howls" : "quiet") + ", as the circuit is"));
    }
}

//==============================================================================
/** Every pedal in the loop, at settings that ought to break it: finite, bounded, and not too much work. */
void everyPedal (int part, int parts)
{
    std::cout << "Every pedal in the loop (" << part + 1 << " of " << parts << ")\n";
    juce::StringArray bad, slow, which;
    int howling = 0, count = 0;
    for (int t = part; t < (int) pe::getPedalTypes().size(); t += parts)
    {
        const auto& info = pe::getPedalTypes()[(size_t) t].info;
        if (info.hasLoop)
            continue;
        ++count;
        juce::Random random (t);
        for (int round = 0; round < 3; ++round)
        {
            PedalProcessor p;
            ready (p);
            p.addPedal (typeOf (tsa));
            p.addPedal (t);
            const auto slot = p.getChain()[1];
            if (round == 1) // wild
                setAll (p, 1.0f, 1.0f, 1.0f, 1.0f, 0.8f);
            if (round == 2) // passive, and the pedal's own knobs anywhere
            {
                setAll (p, 0.8f, 1.0f, 0.0f, 0.0f, 0.0f);
                for (int k = 0; k < (int) info.knobs.size(); ++k)
                    set (p, PedalProcessor::knobParamId (slot, k), random.nextFloat());
            }
            const auto start = juce::Time::getMillisecondCounterHiRes();
            const auto o = play (p, 24000, [] (int i) { return i < 14400 ? 0.4f * pluck (i) : 0.0f; });
            const auto load = (juce::Time::getMillisecondCounterHiRes() - start) / 5.0; // per cent of real time
            if (! allFiniteIn (o))
                bad.add (info.id + " (" + String (round) + ")");
            if (round == 0 && load > 45.0)
                slow.add (info.id + " " + String (load, 0) + "%");
            if (round == 0 && howl (o) > 0.0)
            {
                ++howling;
                which.add (info.id);
            }
        }
    }
    check (bad.isEmpty(), String (count) + " pedals, three settings each: all finite " + bad.joinIntoString (", "));
    check (slow.isEmpty(), "none takes more than 45% of real time " + slow.joinIntoString (", "));
    std::cout << "        (" << howling << " of them howl at the knobs' starting positions: " << which.joinIntoString (" ") << ")\n";
}

//==============================================================================
/** The largest jump from one sample to the next, against the largest there was before the change. */
void switching()
{
    std::cout << "Switching while it plays\n";
    const auto tone = [] (int i) { return 0.25f * std::sin (0.03f * (float) i); };
    const auto jump = [] (const Sound& s, int from, int to)
    {
        auto worst = 0.0f;
        for (int i = juce::jmax (1, from); i < to; ++i)
            worst = juce::jmax (worst, std::abs (s.getSample (0, i) - s.getSample (0, i - 1)));
        return worst;
    };
    struct Change { const char* what; std::function<void (PedalProcessor&)> make; };
    for (const auto& change : { Change { "the footswitch, off", [] (PedalProcessor& p) { bypass (p, tsa, true); } },
                                Change { "the footswitch, off and on again", [] (PedalProcessor& p) { bypass (p, tsa, true); play (p, 9600, [] (int i) { return 0.25f * std::sin (0.03f * (float) (i + 24000)); }); bypass (p, tsa, false); } },
                                Change { "the boost, off", [] (PedalProcessor& p) { turn (p, tsa, activeBoost, 0.0f); } },
                                Change { "the boost, off and on again", [] (PedalProcessor& p) { turn (p, tsa, activeBoost, 0.0f); play (p, 9600, [] (int i) { return 0.25f * std::sin (0.03f * (float) (i + 24000)); }); turn (p, tsa, activeBoost, 1.0f); } },
                                Change { "the only pedal in the loop, off", [] (PedalProcessor& p) { bypass (p, "kloncentaur", true); } },
                                Change { "that pedal, off and on again", [] (PedalProcessor& p) { bypass (p, "kloncentaur", true); play (p, 9600, [] (int i) { return 0.25f * std::sin (0.03f * (float) (i + 24000)); }); bypass (p, "kloncentaur", false); } } })
    {
        PedalProcessor p;
        ready (p);
        p.addPedal (typeOf (tsa));
        p.addPedal (typeOf ("kloncentaur"));
        setAll (p, 0.2f, 1.0f, 1.0f, 0.15f, 0.6f);
        const auto before = play (p, 24000, tone);
        change.make (p);
        const auto after = play (p, 9600, [&, again = String (change.what).contains ("again")] (int i) { return tone ((again ? 33600 : 24000) + i); }, 64);
        const auto usual = juce::jmax (jump (before, 12000, 24000), jump (after, 7200, 9600));
        check (allFiniteIn (after) && jump (after, 1, 7200) < 3.0f * usual + 0.01f, String (change.what) + ": no click (" + String (jump (after, 1, 7200), 3) + " at most from one sample to the next, usually " + String (usual, 3) + ")");
    }

    // the short cut through a pedal's oversampling, on its own
    for (const char* id : { "fulltoneocd", "hktubefactor", "twindeck" })
    {
        const auto type = (size_t) typeOf (id);
        auto best = pe::getPedalTypes()[type].create(), quick = pe::getPedalTypes()[type].create();
        const auto k = defaultsFor (id);
        Sound x (2, 24000), y (2, 24000);
        for (auto* pedal : { best.get(), quick.get() })
            pedal->prepare (48000.0, 512, 2);
        const auto usualDelay = best->latencySamples();
        float worst = 0.0f;
        for (int i = 0; i < 24000; ++i)
            for (int ch = 0; ch < 2; ++ch)
                x.setSample (ch, i, 0.1f * std::sin (0.04f * (float) i)), y.setSample (ch, i, x.getSample (ch, i));
        for (int s = 0; s < 24000; s += 100)
        {
            quick->setInLoop (s >= 12000);
            best->process (juce::dsp::AudioBlock<float> (x).getSubBlock ((size_t) s, 100), k);
            quick->process (juce::dsp::AudioBlock<float> (y).getSubBlock ((size_t) s, 100), k);
        }
        for (int i = 11900; i < 12900; ++i)
            worst = juce::jmax (worst, std::abs (y.getSample (0, i) - y.getSample (0, i - 1)));
        check (worstApart (x, y, 0, 12000) == 0.0f, pe::getPedalTypes()[type].info.name + ": outside a loop nothing about it has changed");
        check (quick->latencySamples() == 1 && usualDelay >= 3 && std::abs (dbOf (rmsOf (y, 0, 18000, 24000), rmsOf (x, 0, 18000, 24000))) < 0.5f && worst < 1.5f * jump (x, 12000, 24000) + 0.002f,
               "  in one it's " + String (quick->latencySamples()) + " sample late instead of " + String (usualDelay) + ", just as loud, and it goes over without a click");
    }

    // it wakes up by itself, and a board with it on never rests
    PedalProcessor p;
    ready (p);
    p.addPedal (typeOf (tsa));
    setAll (p, 0.5f, 1.0f, 1.0f, 0.0f, 0.6f);
    play (p, 48000 * 12, silence);
    turn (p, tsa, gain, 1.0f);
    check (howl (play (p, 48000, silence)) > 0.0, "twelve seconds of silence don't stop it from howling when GAIN goes up");
}

//==============================================================================
void onScreen()
{
    std::cout << "Loops on screen\n";
    PedalProcessor p;
    PedalEditor ed (p);
    ed.setZoom (1.0);
    ed.setSize (1200, 620);
    auto& board = ed.getBoard();
    const auto refresh = [&] { ed.refreshNow(); };
    const auto tiles = [&] { std::vector<pe::EmptyLoopTile*> t; boardui::collect (ed, t); return t; };
    const auto drop = [&] (const char* id, juce::Point<int> at) { return board.dropPedal (typeOf (id), board.findDrop (typeOf (id), at)); };

    p.addPedal (typeOf (tsa));
    refresh();
    auto& items = board.getItems();
    check (items.size() == 2 && dynamic_cast<pe::ReceiveTile*> (items[1]) != nullptr && tiles().size() == 1, "the pedal, a place for others, and its RECEIVE");
    const auto slot = board.getLocalArea (tiles()[0]->getParentComponent(), tiles()[0]->getBounds());
    check (items[0]->getRight() < slot.getX() && slot.getRight() < items[1]->getX(), "in that order");
    check (board.getRequiredWidth() >= items[1]->getRight() - items[0]->getX() + 100 && board.getRequiredHeight() >= items[0]->getHeight() + 32, "the board makes room for the cable below");
    drop ("cleanboost", slot.getCentre());
    refresh();
    check (rowString (p) == "dbatsa2 cleanboost )" && tiles().empty(), "a pedal dropped there is in the loop: " + rowString (p));
    drop ("testdrive", { items[2]->getRight() + 8, items[2]->getBounds().getCentreY() });
    refresh();
    check (rowString (p) == "dbatsa2 cleanboost ) testdrive", "one dropped behind the RECEIVE isn't: " + rowString (p));

    // dragging the RECEIVE
    const auto drag = [&] (int index, int toX)
    {
        auto* item = items[index];
        const auto down = item->getLocalBounds().getCentre().toFloat();
        item->mouseDown (boardui::mouseAt (*item, down, down));
        const auto at = juce::Point<float> ((float) toX, (float) item->getBounds().getCentreY());
        item->mouseDrag (boardui::mouseAt (*item, item->getLocalPoint (&board, at), down));
        item->mouseUp (boardui::mouseAt (*item, item->getLocalPoint (&board, at), down));
        refresh();
    };
    drag (2, items[3]->getRight() + 30);
    check (rowString (p) == "dbatsa2 cleanboost testdrive )", "its RECEIVE dragged to the end takes in the rest: " + rowString (p));
    drag (3, items[0]->getX());
    check (rowString (p) == "dbatsa2 ) cleanboost testdrive" && tiles().size() == 1, "dragged to its pedal it lets everything out: " + rowString (p));

    // the empty loop's own way in
    tiles()[0]->onClick();
    check (ed.isBrowserOpen() && ed.getBrowser()->isSwapping(), "a click on the empty loop opens the browser to choose for it");
    ed.getBrowser()->onPick (typeOf ("kloncentaur"));
    refresh();
    check (rowString (p) == "dbatsa2 kloncentaur ) cleanboost testdrive" && ! ed.getBrowser()->isSwapping(), "and what's picked goes in: " + rowString (p));
    ed.getBrowser()->onPick (typeOf (tsa));
    refresh();
    check (rowString (p) == "dbatsa2 dbatsa2 kloncentaur ) cleanboost testdrive )", "picked by itself it goes in front, round the whole board: " + rowString (p));
    ed.getBrowser()->onPick (typeOf (tsa));
    refresh();
    check (p.getChain().size() == 5, "a third isn't added");

    // drawn without trouble at any size, split or not
    p.addSplitter (1);
    refresh();
    for (const bool fit : { false, true })
    {
        ed.setFitBoard (fit);
        const auto shot = ed.createComponentSnapshot (ed.getLocalBounds());
        check (shot.isValid(), String ("two loops and a split, ") + (fit ? "fitted: " : "full size: ") + rowString (p));
    }
}
} // namespace

/** For listening: PedalTests --tsa2-render out.wav pedalId feedback phase boost gain limit (0..10), over the test phrase and
    two seconds after it. A pedalId of "-" leaves the loop empty. */
static int render (int argc, char** argv)
{
    PedalProcessor p;
    ready (p);
    p.addPedal (typeOf (tsa));
    if (String (argv[3]) != "-")
        p.addPedal (pe::findPedalType (argv[3]));
    const auto at = [&] (int i, float usual) { return i < argc ? (float) std::atof (argv[i]) / 10.0f : usual; };
    setAll (p, at (4, 0.3f), at (5, 1.0f), at (6, 1.0f), at (7, 0.25f), at (8, 0.45f));
    const auto s = play (p, 48000 * 5, [] (int i) { return i < 48000 * 3 ? guitar (i) : 0.0f; });
    juce::File out (argv[2]);
    out.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::FileOutputStream> (out);
    auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions{}.withSampleRate (48000.0).withNumChannels (2).withBitsPerSample (24));
    return writer != nullptr && writer->writeFromAudioSampleBuffer (s, 0, s.getNumSamples()) ? 0 : 3;
}
} // namespace tsa2tests

/** Independent parts, to run side by side. */
constexpr int tsa2TestParts = 12;
static void tsa2Tests (int part)
{
    using namespace tsa2tests;
    switch (part)
    {
        case 0: rows(); editing(); break;
        case 1: routing(); break;
        case 2: circuit(); break;
        case 3: pitch(); watchdog(); break;
        case 4: switching(); break;
        case 5: onScreen(); break;
        default: everyPedal (part - 6, tsa2TestParts - 6); break;
    }
}
