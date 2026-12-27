#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

namespace
{
constexpr const char* chainTag = "Chain";
constexpr const char* pedalTag = "Pedal";
constexpr const char* splitterTag = "Splitter";
constexpr const char* mixerTag = "Mixer";
constexpr const char* receiveTag = "Receive"; // where the loop of the pedal in this slot ends
constexpr const char* pathAttribute = "path"; // "B" on a pedal on path B
constexpr const char* modulationTag = "Modulation"; // what the LFOs and the envelope follower move
constexpr const char* linkTag = "Link";

/** A rotary's position is saved as a fraction of its range, so boards also record how many positions
    each rotary had (attribute "k4_positions"): a pedal can gain modes without moving saved ones. */
juce::String positionsAttribute (int knob)
{
    return "k" + juce::String (knob + 1) + "_positions";
}

/** Translates between the bypass ids the host sees and the ones in saved boards, where "s1_bypass"
    really is slot 1's (see PedalProcessor::bypassParamId). The same swap works in both directions. */
void swapBypassIds (juce::XmlElement& state)
{
    for (auto* param : state.getChildIterator())
    {
        const auto id = param->getStringAttribute ("id");
        if (id == "s1_bypass")
            param->setAttribute ("id", "s4_bypass");
        else if (id == "s4_bypass")
            param->setAttribute ("id", "s1_bypass");
    }
}

/** Logic sorts the parameters inside a slot's folder by name, so each name carries a two-digit number
    to keep the knobs in order (Bypass is 00). */
juce::String numbered (int number, const juce::String& name)
{
    return juce::String (number).paddedLeft ('0', 2) + " " + name;
}

/** Positions a rotary had in boards saved before the count was recorded. */
int positionsBeforeRecorded (const juce::String& typeId, int current)
{
    return typeId == "jhsmuffuletta" ? 6 : current; // Hizumitas was added as its 7th mode
}

/** Boards also record how many controls each pedal had: a slot keeps its spare controls half way up, so
    ones a pedal has gained since have to be put at their defaults. */
const char* const controlsAttribute = "controls";

/** Controls a pedal had in boards saved before the count was recorded. */
int controlsBeforeRecorded (const juce::String& typeId, int current)
{
    return typeId == "digitechwhammy" ? 5 : current; // then came Drop Tune
}

/** A float parameter whose display name is computed on demand, so a slot's
    automation lane can read "2 Test Drive: Drive" instead of "Slot 2 Knob 1". */
class DynamicNameFloatParameter final : public juce::AudioParameterFloat
{
public:
    DynamicNameFloatParameter (const juce::ParameterID& id, const juce::String& fallbackName,
                               juce::NormalisableRange<float> valueRange, float defaultValue,
                               const juce::AudioParameterFloatAttributes& attributes,
                               std::function<juce::String()> nameFunction)
        : AudioParameterFloat (id, fallbackName, valueRange, defaultValue, attributes),
          nameFn (std::move (nameFunction))
    {
    }

    juce::String getName (int maximumStringLength) const override
    {
        return nameFn().substring (0, maximumStringLength);
    }

private:
    std::function<juce::String()> nameFn;
};

class DynamicNameBoolParameter final : public juce::AudioParameterBool
{
public:
    DynamicNameBoolParameter (const juce::ParameterID& id, const juce::String& fallbackName,
                              bool defaultValue, std::function<juce::String()> nameFunction)
        : AudioParameterBool (id, fallbackName, defaultValue),
          nameFn (std::move (nameFunction))
    {
    }

    juce::String getName (int maximumStringLength) const override
    {
        return nameFn().substring (0, maximumStringLength);
    }

private:
    std::function<juce::String()> nameFn;
};

juce::String formatDb (float value, int)
{
    return juce::String (value, 1) + " dB";
}

juce::String formatPan (float value, int)
{
    const auto amount = juce::roundToInt (std::abs (value) * 100.0f);
    return amount == 0 ? juce::String ("Centre") : juce::String (amount) + (value < 0.0f ? "% left" : "% right");
}

juce::String formatBlend (float value, int)
{
    const auto b = juce::roundToInt (value * 100.0f);
    return b == 0 ? juce::String ("Only A") : b == 100 ? juce::String ("Only B") : b == 50 ? juce::String ("Even")
         : b < 50 ? "A " + juce::String (100 - b) + "%" : "B " + juce::String (b) + "%";
}

/** Marks a block as being processed for as long as it exists (see PedalProcessor::waitForAudio). */
struct BlockInProgress
{
    explicit BlockInProgress (std::atomic<uint32_t>& counter) : blocks (counter) { blocks.fetch_add (1); }
    ~BlockInProgress() { blocks.fetch_add (1); }
    std::atomic<uint32_t>& blocks;
};

/** Notes the block's loudest sample for a meter, and returns it. */
float raisePeak (std::atomic<float>& peak, const juce::AudioBuffer<float>& buffer, int numChannels, int numSamples)
{
    auto level = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        level = juce::jmax (level, buffer.getMagnitude (ch, 0, numSamples));
    if (level > peak.load (std::memory_order_relaxed))
        peak.store (level, std::memory_order_relaxed);
    return level;
}

juce::String nameOfType (int typeIndex)
{
    const auto& types = pe::getPedalTypes();
    return juce::isPositiveAndBelow (typeIndex, (int) types.size()) ? types[(size_t) typeIndex].info.name : juce::String ("pedal");
}

bool typeHasLoop (int typeIndex)
{
    const auto& types = pe::getPedalTypes();
    return juce::isPositiveAndBelow (typeIndex, (int) types.size()) && types[(size_t) typeIndex].info.hasLoop;
}

/** A control's description, or null if that pedal hasn't got that many. */
const pe::KnobSpec* specOf (int typeIndex, int knob)
{
    const auto& types = pe::getPedalTypes();
    if (! juce::isPositiveAndBelow (typeIndex, (int) types.size()) || ! juce::isPositiveAndBelow (knob, (int) types[(size_t) typeIndex].info.knobs.size()))
        return nullptr;
    return &types[(size_t) typeIndex].info.knobs[(size_t) knob];
}

bool hasTwoPositions (const pe::KnobSpec& spec) { return spec.isFootswitch || (spec.isSwitch && ! spec.isThreeWay) || spec.rotaryNames.size() == 2; }

/** What isn't part of any pedal: these belong to the whole board, and a preset changes them with it. */
const juce::StringArray& pluginParamIds()
{
    static const juce::StringArray ids = []
    {
        juce::StringArray all { PedalProcessor::preGainId, PedalProcessor::masterId };
        for (int c = 0; c < PedalProcessor::numLimiterControls; ++c)
            all.add (PedalProcessor::limiterParamId (c));
        for (int i = 0; i < pe::kNumLfos; ++i)
            for (int c = 0; c < PedalProcessor::numLfoControls; ++c)
                all.add (PedalProcessor::lfoParamId (i, c));
        for (int c = 0; c < PedalProcessor::numEnvelopeControls; ++c)
            all.add (PedalProcessor::envelopeParamId (c));
        return all;
    }();
    return ids;
}

/** How a saved board names a source ("lfo1", "envelope") and a control ("s1_k3", "s1_bypass" for slot 1's own, "mix_pan_a"). */
juce::String savedNameOfSource (int source) { return source == pe::kEnvelope ? juce::String ("envelope") : "lfo" + juce::String (source + 1); }
juce::String savedNameOfTarget (int target)
{
    const auto slot = pe::ModTarget::slotOf (target), control = pe::ModTarget::controlOf (target);
    return slot < 0 ? PedalProcessor::splitParamId (control)
         : control == pe::kKnobsPerPedal ? "s" + juce::String (slot + 1) + "_bypass" : PedalProcessor::knobParamId (slot, control);
}
} // namespace

//==============================================================================
PedalProcessor::PedalProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PedalEmulatorState", createParameterLayout()),
      presets (*this)
{
    for (auto& t : slotTypes)
        t.store (-1);
    for (auto& u : slotUid)
        u.store (0);

    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
    {
        auto& rt = runtime[(size_t) slot];
        rt.bypass = apvts.getRawParameterValue (bypassParamId (slot));
        for (int k = 0; k < pe::kKnobsPerPedal; ++k)
            rt.knobs[(size_t) k] = apvts.getRawParameterValue (knobParamId (slot, k));
    }

    preGainParam = apvts.getRawParameterValue (preGainId);
    masterParam = apvts.getRawParameterValue (masterId);
    for (int c = 0; c < numSplitControls; ++c)
    {
        splitParams[(size_t) c] = apvts.getRawParameterValue (splitParamId (c));
        splitRanges[(size_t) c] = apvts.getParameter (splitParamId (c));
    }
    for (int c = 0; c < numLimiterControls; ++c)
        limiterParams[(size_t) c] = apvts.getRawParameterValue (limiterParamId (c));
    for (int i = 0; i < pe::kNumLfos; ++i)
    {
        for (int c = 0; c < numLfoControls; ++c)
            lfoParams[(size_t) i][(size_t) c] = apvts.getRawParameterValue (lfoParamId (i, c));
        lfoSynced[(size_t) i] = lfoParams[(size_t) i][lfoSync];
    }
    for (int c = 0; c < numEnvelopeControls; ++c)
        envelopeParams[(size_t) c] = apvts.getRawParameterValue (envelopeParamId (c));
}

PedalProcessor::~PedalProcessor()
{
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout PedalProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    const auto dbAttributes = juce::AudioParameterFloatAttributes().withStringFromValueFunction (formatDb).withLabel ("dB");

    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { preGainId, 1 }, "Pre-Gain",
                                                             juce::NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttributes));
    layout.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { masterId, 1 }, "Master Volume",
                                                             juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f), 0.0f, dbAttributes));

    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
    {
        auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("slot" + juce::String (slot + 1),
                                                                           "Slot " + juce::String (slot + 1), " | ");

        group->addChild (std::make_unique<DynamicNameBoolParameter> (
            juce::ParameterID { bypassParamId (slot), 1 }, "Slot " + juce::String (slot + 1) + " Bypass", false,
            [this, slot] { return getBypassParamName (slot); }));

        for (int k = 0; k < pe::kKnobsPerPedal; ++k)
        {
            auto attributes = juce::AudioParameterFloatAttributes().withStringFromValueFunction (
                [this, slot, k] (float v, int) { return formatKnob (slot, k, v); });

            group->addChild (std::make_unique<DynamicNameFloatParameter> (
                juce::ParameterID { knobParamId (slot, k), k < pe::kOriginalKnobsPerPedal ? 1 : (k < pe::kVersion2KnobsPerPedal ? 2 : (k < pe::kVersion3KnobsPerPedal ? 3 : 4)) },
                "Slot " + juce::String (slot + 1) + " Knob " + juce::String (k + 1),
                juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, attributes,
                [this, slot, k] { return getKnobParamName (slot, k); }));
        }

        layout.add (std::move (group));
    }

    // The Splitter's and the Mixer's controls, in a folder after the slots. Version 5 puts them behind
    // every older parameter in the Audio Unit's list: Logic finds saved automation by position.
    auto group = std::make_unique<juce::AudioProcessorParameterGroup> ("splitmix", "Splitter & Mixer", " | ");
    const auto id = [] (int control) { return juce::ParameterID { splitParamId (control), 5 }; };
    const auto text = [] (auto function) { return juce::AudioParameterFloatAttributes().withStringFromValueFunction (function); };

    group->addChild (std::make_unique<juce::AudioParameterBool> (id (splitMode), "Splitter: Mode", false, juce::AudioParameterBoolAttributes()
                         .withStringFromValueFunction ([] (bool v, int) { return juce::String (v ? "Lows / Highs" : "Full"); })));
    juce::NormalisableRange<float> hertz (60.0f, 6000.0f, 1.0f);
    hertz.setSkewForCentre (600.0f);
    group->addChild (std::make_unique<juce::AudioParameterFloat> (id (splitFrequency), "Splitter: Crossover", hertz, 250.0f,
                                                                  text ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " Hz"; })));
    group->addChild (std::make_unique<juce::AudioParameterFloat> (id (mixBlend), "Mixer: Blend", juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, text (formatBlend)));
    group->addChild (std::make_unique<juce::AudioParameterFloat> (id (mixPanA), "Mixer: Pan A", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f, text (formatPan)));
    group->addChild (std::make_unique<juce::AudioParameterFloat> (id (mixPanB), "Mixer: Pan B", juce::NormalisableRange<float> (-1.0f, 1.0f), 0.0f, text (formatPan)));
    group->addChild (std::make_unique<juce::AudioParameterBool> (id (mixFlipB), "Mixer: Flip B", false, juce::AudioParameterBoolAttributes()
                         .withStringFromValueFunction ([] (bool v, int) { return juce::String (v ? "Flipped" : "Normal"); })));
    layout.add (std::move (group));

    // The limiter, the LFOs and the envelope follower: version 6, behind all of those.
    const auto newId = [] (const juce::String& name) { return juce::ParameterID { name, 6 }; };
    using Range = juce::NormalisableRange<float>;
    const auto skewed = [] (float from, float middle, float to, float step)
    {
        Range r (from, to, step);
        r.setSkewForCentre (middle);
        return r;
    };
    const auto percent = [] (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; };
    const auto milliseconds = [] (float v, int)
    { return v < 9.95f ? juce::String (v, 1) + " ms" : v < 999.5f ? juce::String (juce::roundToInt (v)) + " ms" : juce::String (v * 0.001f, 2) + " s"; };
    const auto addFloat = [&] (const juce::String& paramId, const juce::String& name, const Range& r, float value, auto function)
    { group->addChild (std::make_unique<juce::AudioParameterFloat> (newId (paramId), name, r, value, text (function))); };

    group = std::make_unique<juce::AudioProcessorParameterGroup> ("limiter", "Limiter", " | ");
    group->addChild (std::make_unique<juce::AudioParameterBool> (newId (limiterParamId (limiterOn)), "Limiter: On", false));
    addFloat (limiterParamId (limiterThreshold), "Limiter: Threshold", Range (-40.0f, 0.0f, 0.1f), -6.0f, formatDb);
    addFloat (limiterParamId (limiterMakeUp), "Limiter: Make-Up", Range (0.0f, 24.0f, 0.1f), 0.0f, formatDb);
    layout.add (std::move (group));

    group = std::make_unique<juce::AudioProcessorParameterGroup> ("modulation", "LFOs & Envelope", " | ");
    for (int i = 0; i < pe::kNumLfos; ++i)
    {
        const auto name = pe::modSourceName (i) + ": ";
        addFloat (lfoParamId (i, lfoRate), name + "Rate", Range (0.0f, 1.0f), 0.5f,
                  [this, i] (float v, int) { const auto* synced = lfoSynced[(size_t) i]; return pe::lfo::rateText (v, synced != nullptr && synced->load() > 0.5f); });
        addFloat (lfoParamId (i, lfoDepth), name + "Depth", Range (0.0f, 1.0f), 1.0f, percent);
        group->addChild (std::make_unique<juce::AudioParameterChoice> (newId (lfoParamId (i, lfoShape)), name + "Shape", pe::lfo::shapeNames(), (int) pe::lfo::sine));
        group->addChild (std::make_unique<juce::AudioParameterBool> (newId (lfoParamId (i, lfoSync)), name + "Sync", false));
    }
    addFloat (envelopeParamId (envSensitivity), "Envelope: Sensitivity", Range (0.0f, 40.0f, 0.1f), 12.0f, formatDb);
    addFloat (envelopeParamId (envAttack), "Envelope: Attack", skewed (1.0f, 25.0f, 500.0f, 0.1f), 10.0f, milliseconds);
    addFloat (envelopeParamId (envRelease), "Envelope: Release", skewed (20.0f, 300.0f, 3000.0f, 1.0f), 200.0f, milliseconds);
    addFloat (envelopeParamId (envDepth), "Envelope: Depth", Range (0.0f, 1.0f), 1.0f, percent);
    layout.add (std::move (group));

    return layout;
}

//==============================================================================
// Parameter names and value text

juce::String PedalProcessor::getKnobParamName (int slot, int knob) const
{
    const auto prefix = juce::String (slot + 1) + " ";
    const auto type = slotTypes[(size_t) slot].load();
    const auto& types = pe::getPedalTypes();

    if (type < 0 || type >= (int) types.size())
        return prefix + "Empty: " + numbered (knob + 1, "Knob");

    const auto& info = types[(size_t) type].info;
    if (knob < (int) info.knobs.size())
        return prefix + info.name + ": " + numbered (knob + 1, info.knobs[(size_t) knob].name);

    return prefix + info.name + ": " + numbered (knob + 1, "(unused)");
}

juce::String PedalProcessor::getBypassParamName (int slot) const
{
    const auto prefix = juce::String (slot + 1) + " ";
    const auto type = slotTypes[(size_t) slot].load();
    const auto& types = pe::getPedalTypes();

    if (type < 0 || type >= (int) types.size())
        return prefix + "Empty: " + numbered (0, "Bypass");

    return prefix + types[(size_t) type].info.name + ": " + numbered (0, "Bypass");
}

juce::String PedalProcessor::formatKnob (int slot, int knob, float value) const
{
    const auto type = slotTypes[(size_t) slot].load();
    const auto& types = pe::getPedalTypes();

    if (type >= 0 && type < (int) types.size())
    {
        const auto& knobs = types[(size_t) type].info.knobs;
        if (knob < (int) knobs.size() && knobs[(size_t) knob].format)
            return knobs[(size_t) knob].format (value);
    }

    return pe::formatPercent (value);
}

//==============================================================================
// Audio

bool PedalProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    // mono->mono, stereo->stereo, and mono->stereo (common for a guitar track)
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

bool PedalProcessor::canRest (const BoardRow::Plan& row, bool silentInput, int numSamples)
{
    silentSeconds = silentInput ? silentSeconds + numSamples / getSampleRate() : 0.0;
    // (ten seconds, not one: by then a circuit's slowest capacitors have settled, and it wakes up exactly as it would have been)
    if (silentSeconds < 10.0 || lastOutput > 1.0e-6f)
        return false;
    for (int i = 0; i < row.count; ++i)
        if (const auto item = row.items[(size_t) i]; BoardRow::isPedal (item) && pe::canSoundByItself (slotTypes[(size_t) item].load()))
            return false;
    return true;
}

void PedalProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto numChannels = juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels());
    {
        const juce::ScopedLock sl (pedalLock);
        preparedRate = sampleRate;
        preparedBlockSize = samplesPerBlock;
        preparedChannels = numChannels;
        ++preparedFormat;
        for (auto& rt : runtime)
            if (rt.pedal != nullptr)
                getReady (*rt.pedal);
    }

    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
    {
        auto& rt = runtime[(size_t) slot];
        rt.wet.reset (sampleRate, 0.015);
        rt.wet.setCurrentAndTargetValue (rt.bypass->load() > 0.5f ? 0.0f : 1.0f);
        rt.lastUid = slotUid[(size_t) slot].load();
    }

    preGain.reset (sampleRate, 0.02);
    master.reset (sampleRate, 0.02);
    preGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (preGainParam->load()));
    master.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (masterParam->load(), -60.0f));

    for (auto* scratch : { &dryBuffer, &pathBuffer, &keyBuffer })
        scratch->setSize (2, samplesPerBlock);
    paths.prepare (sampleRate, samplesPerBlock);
    limiter.prepare (sampleRate, getLimiterControls());
    modSources.prepare (sampleRate, samplesPerBlock);
    wasSplit = false;
    silentSeconds = 0.0;
    lastOutput = 1.0f;
}

pe::SignalPaths::Controls PedalProcessor::getSplitControls (const std::array<float, numSplitControls>& values) const
{
    const auto value = [&] (int control) { return values[(size_t) control]; };
    pe::SignalPaths::Controls c;
    c.crossover = value (splitMode) > 0.5f;
    c.frequency = value (splitFrequency);
    c.blend = value (mixBlend);
    c.panA = value (mixPanA);
    c.panB = value (mixPanB);
    c.flipB = value (mixFlipB) > 0.5f;
    c.moving = splitMoves.any();
    return c;
}

pe::Limiter::Controls PedalProcessor::getLimiterControls() const
{
    return { limiterParams[limiterOn]->load() > 0.5f, limiterParams[limiterThreshold]->load(), limiterParams[limiterMakeUp]->load() };
}

pe::ModSources::Settings PedalProcessor::getModSettings() const
{
    pe::ModSources::Settings s;
    for (size_t i = 0; i < s.lfos.size(); ++i)
    {
        const auto& p = lfoParams[i];
        s.lfos[i] = { p[lfoRate]->load(), p[lfoDepth]->load(), juce::roundToInt (p[lfoShape]->load()), p[lfoSync]->load() > 0.5f };
    }
    s.envelope = { envelopeParams[envSensitivity]->load(), envelopeParams[envAttack]->load(), envelopeParams[envRelease]->load(), envelopeParams[envDepth]->load() };
    return s;
}

/** Once a block, before anything plays: which pedal is in the slot, whether it's on, and where its knobs are. */
void PedalProcessor::readSlot (int slot, double bpm)
{
    auto& rt = runtime[(size_t) slot];
    rt.playing = nullptr;
    rt.looping = false;
    auto* const pedal = rt.live.load();
    if (pedal == nullptr)
        return;

    for (size_t k = 0; k < rt.resting.size(); ++k)
        rt.resting[k] = rt.knobs[k]->load();
    rt.values = rt.resting;
    rt.bypassed = rt.bypass->load() > 0.5f;
    links.collect (slot, rt.moves);
    const bool switchMoves = (rt.moves.controls >> pe::kKnobsPerPedal & 1u) != 0;
    if (rt.moves.any())
        moveKnobs (slot, 0);
    else
        rt.flipped.store (0, std::memory_order_relaxed);
    const bool bypassed = rt.bypassed != ((rt.flipped.load (std::memory_order_relaxed) >> pe::kKnobsPerPedal & 1u) != 0);
    if (const auto uid = slotUid[(size_t) slot].load(); uid != rt.lastUid)
    {
        rt.lastUid = uid; // another pedal: no fade from what the last one was doing
        rt.wet.setCurrentAndTargetValue (bypassed ? 0.0f : 1.0f);
    }
    rt.wet.setTargetValue (bypassed ? 0.0f : 1.0f);
    if (bypassed && ! rt.wet.isSmoothing() && ! switchMoves)
        return; // fully bypassed: true bypass, skip the DSP (but one that an LFO may switch on at any moment goes on listening)

    pedal->setTempo (bpm);
    pedal->setMoving (rt.moves.controls);
    rt.playing = pedal;
}

/** Puts a pedal's knobs and switches where the LFOs and the envelope have them at this step. */
void PedalProcessor::moveKnobs (int slot, int step)
{
    auto& rt = runtime[(size_t) slot];
    rt.step = step;
    rt.values = rt.resting;
    const auto& now = modSources.at (step);
    const auto twoWay = rt.twoWay.load (std::memory_order_relaxed), withHold = rt.withHold.load (std::memory_order_relaxed),
               were = rt.flipped.load (std::memory_order_relaxed);
    uint64_t flipped = 0;
    for (int i = 0; i < rt.moves.count; ++i)
    {
        const auto& move = rt.moves.list[(size_t) i];
        const auto bit = uint64_t (1) << move.control;
        if ((twoWay & bit) == 0)
            rt.values[(size_t) move.control] += now.push (move.source, move.amount);
        else if (now.flips (move.source, move.amount, (were & bit) != 0))
            flipped |= bit;
    }
    for (auto bits = rt.moves.controls & ~(uint64_t (1) << pe::kKnobsPerPedal); bits != 0; bits &= bits - 1)
    {
        const auto control = std::countr_zero (bits);
        const auto bit = uint64_t (1) << control;
        auto& value = rt.values[(size_t) control];
        if ((twoWay & bit) == 0)
            value = juce::jlimit (0.0f, 1.0f, value);
        else if ((flipped & bit) != 0)
            value = (withHold & bit) != 0 ? (value >= 0.25f ? 0.0f : 0.5f) : (value >= 0.5f ? 0.0f : 1.0f);
    }
    rt.flipped.store (flipped, std::memory_order_relaxed);
    if ((rt.moves.controls >> pe::kKnobsPerPedal & 1u) != 0)
        rt.wet.setTargetValue (rt.bypassed != ((flipped >> pe::kKnobsPerPedal & 1u) != 0) ? 0.0f : 1.0f);
}

/** The same for the Splitter and the Mixer. */
void PedalProcessor::moveSplit (int step)
{
    splitStep = step;
    const auto& now = modSources.at (step);
    constexpr auto twoWay = uint64_t (1) << splitMode | uint64_t (1) << mixFlipB;
    const auto were = splitFlipped.load (std::memory_order_relaxed);
    std::array<float, numSplitControls> push {};
    uint64_t flipped = 0;
    for (int i = 0; i < splitMoves.count; ++i)
    {
        const auto& move = splitMoves.list[(size_t) i];
        const auto bit = uint64_t (1) << move.control;
        if ((twoWay & bit) == 0)
            push[(size_t) move.control] += now.push (move.source, move.amount);
        else if (now.flips (move.source, move.amount, (were & bit) != 0))
            flipped |= bit;
    }
    auto values = splitRest;
    for (auto bits = splitMoves.controls; bits != 0; bits &= bits - 1)
    {
        const auto c = (size_t) std::countr_zero (bits);
        if ((twoWay >> c & 1u) == 0)
            values[c] = splitRanges[c]->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, splitRanges[c]->convertTo0to1 (values[c]) + push[c]));
        else if ((flipped >> c & 1u) != 0)
            values[c] = values[c] > 0.5f ? 0.0f : 1.0f;
    }
    splitFlipped.store (flipped, std::memory_order_relaxed);
    split = getSplitControls (values);
}

/** Finds the loops that have something in them that's on, and tells every pedal whether it's in one. (Empty, or with
    every pedal in it switched off, a loop is just a cable, and its pedal does better when it can work the whole thing
    out by itself.) */
void PedalProcessor::findLoops (const Block& block)
{
    const auto& row = block.row;
    std::array<bool, (size_t) BoardRow::maxItems> inLoop {};
    for (int i = 0; i < row.count; ++i)
    {
        const auto owner = row.items[(size_t) i];
        if (! BoardRow::isPedal (owner) || runtime[(size_t) owner].playing == nullptr)
            continue;
        const auto end = row.find (BoardRow::receiveOf (owner));
        const auto isInside = [&] (int j) { return ! block.isBetween (i) || block.isOnB (row.items[(size_t) j]) == block.isOnB (owner); };
        for (int j = i + 1; j < end; ++j)
        {
            const auto item = row.items[(size_t) j];
            if (isInside (j) && (BoardRow::isPedal (item) ? runtime[(size_t) item].playing != nullptr : ! BoardRow::isReceive (item)))
                runtime[(size_t) owner].looping = true;
        }
        if (runtime[(size_t) owner].looping)
            for (int j = i + 1; j < end; ++j)
                inLoop[(size_t) j] = inLoop[(size_t) j] || isInside (j);
    }
    for (int i = 0; i < row.count; ++i)
        if (const auto item = row.items[(size_t) i]; BoardRow::isPedal (item) && runtime[(size_t) item].playing != nullptr)
            runtime[(size_t) item].playing->setInLoop (inLoop[(size_t) i]);
}

/** The last item that has to run together with the one at this index, sample by sample, because of a loop that opens
    here and any that open inside it. The index itself: nothing does. */
int PedalProcessor::endOfLoop (const Block& block, int index) const
{
    auto end = index;
    for (int i = index; i <= end; ++i)
        if (const auto item = block.row.items[(size_t) i]; BoardRow::isPedal (item) && runtime[(size_t) item].looping)
            end = juce::jmax (end, block.row.find (BoardRow::receiveOf (item)));
    return end;
}

void PedalProcessor::runItem (const Block& block, int index, int start, int numSamples)
{
    const auto item = block.row.items[(size_t) index];
    if (item == BoardRow::splitter || item == BoardRow::mixer)
    {
        if (block.splitterAt < 0)
            return;
        const auto run = [&] (int from, int length)
        {
            const auto channels = block.a.numChannels;
            std::array<float*, 2> a {}, b {};
            for (size_t ch = 0; ch < (size_t) channels; ++ch)
            {
                a[ch] = block.a.channels[ch] + from;
                b[ch] = block.b.channels[ch] + from;
            }
            if (item == BoardRow::splitter)
                paths.split (a.data(), b.data(), channels, length, split);
            else
                paths.mix (a.data(), b.data(), channels, length, split, block.lateA, block.lateB);
        };
        if (! splitMoves.any())
            run (start, numSamples);
        else
            inSteps (start, numSamples, [&] (int from, int length)
            {
                if (const auto step = from / modSources.samplesPerStep(); step != splitStep)
                    moveSplit (step);
                run (from, length);
            });
    }
    else if (BoardRow::isPedal (item))
    {
        const auto& path = block.pathOf (index, item);
        if (runtime[(size_t) item].looping)
            runSend (item, path, start);
        else
            runSlot (item, path, start, numSamples);
    }
    else if (const auto owner = BoardRow::ownerOf (item); runtime[(size_t) owner].looping)
        runReceive (owner, block.pathOf (index, owner), start);
}

void PedalProcessor::runSlot (int slot, const Path& path, int start, int numSamples)
{
    auto& rt = runtime[(size_t) slot];
    if (rt.playing == nullptr)
        return;
    if (! rt.moves.any())
    {
        playSlot (slot, path, start, numSamples);
        return;
    }
    inSteps (start, numSamples, [&] (int from, int length)
    {
        if (const auto step = from / modSources.samplesPerStep(); step != rt.step)
            moveKnobs (slot, step);
        playSlot (slot, path, from, length);
    });
}

void PedalProcessor::playSlot (int slot, const Path& path, int start, int numSamples)
{
    auto& rt = runtime[(size_t) slot];
    auto* const pedal = rt.playing;
    std::array<float*, 2> channels {};
    for (int ch = 0; ch < path.numChannels; ++ch)
        channels[(size_t) ch] = path.channels[(size_t) ch] + start;

    if (pedal->wantsKey())
    {
        for (int ch = 0; ch < 2; ++ch)
            rt.key[(size_t) ch] = keyBuffer.getReadPointer (ch, start);
        pedal->setKey (rt.key.data(), 2, numSamples);
    }

    // (a fade that ended since the block began, as it can in a loop, leaves the pedal where the fade did: on or off)
    const bool fading = rt.wet.isSmoothing() || rt.wet.getCurrentValue() < 1.0f;
    if (fading)
        for (int ch = 0; ch < path.numChannels; ++ch)
            dryBuffer.copyFrom (ch, start, channels[(size_t) ch], numSamples);

    pedal->process (juce::dsp::AudioBlock<float> (channels.data(), (size_t) path.numChannels, (size_t) numSamples), rt.values);

    if (fading)
        for (int i = 0; i < numSamples; ++i)
        {
            const auto w = rt.wet.getNextValue();
            for (int ch = 0; ch < path.numChannels; ++ch)
            {
                const auto dry = dryBuffer.getSample (ch, start + i);
                auto& out = channels[(size_t) ch][i];
                out = dry + w * (out - dry);
            }
        }
}

/** One sample out to the loop of the pedal in this slot. Switched off, the loop stays in the signal: only what
    the pedal itself does to it, on the way out and on the way back, fades. */
void PedalProcessor::runSend (int slot, const Path& path, int at)
{
    auto& rt = runtime[(size_t) slot];
    if (rt.moves.any())
        if (const auto step = at / modSources.samplesPerStep(); step != rt.step)
            moveKnobs (slot, step);
    rt.wetNow = rt.wet.getNextValue();
    pe::Pedal::Sample dry {}, sample {};
    for (size_t ch = 0; ch < (size_t) path.numChannels; ++ch)
        dry[ch] = sample[ch] = path.channels[ch][at];
    rt.playing->send (sample, path.numChannels, rt.values);
    for (size_t ch = 0; ch < (size_t) path.numChannels; ++ch)
        path.channels[ch][at] = rt.wetNow >= 1.0f ? sample[ch] : dry[ch] + rt.wetNow * (sample[ch] - dry[ch]);
}

/** ... and back from it. */
void PedalProcessor::runReceive (int slot, const Path& path, int at)
{
    auto& rt = runtime[(size_t) slot];
    pe::Pedal::Sample dry {}, sample {};
    for (size_t ch = 0; ch < (size_t) path.numChannels; ++ch)
        dry[ch] = sample[ch] = path.channels[ch][at];
    rt.playing->receive (sample, path.numChannels, rt.values);
    for (size_t ch = 0; ch < (size_t) path.numChannels; ++ch)
        path.channels[ch][at] = rt.wetNow >= 1.0f ? sample[ch] : dry[ch] + rt.wetNow * (sample[ch] - dry[ch]);
}

void PedalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const BlockInProgress mark (blocks);

    const auto numSamples = buffer.getNumSamples();
    const auto numIn = getTotalNumInputChannels();
    const auto numOut = getTotalNumOutputChannels();

    pe::ModSources::Clock clock;
    if (auto* playHead = getPlayHead())
        if (const auto position = playHead->getPosition())
        {
            clock.bpm = position->getBpm().orFallback (120.0);
            if (const auto signature = position->getTimeSignature(); signature.hasValue() && signature->numerator > 0 && signature->denominator > 0)
                clock.beatsPerBar = 4.0 * signature->numerator / signature->denominator;
            const auto beat = position->getPpqPosition();
            const auto seconds = position->getTimeInSeconds();
            clock.beat = beat.orFallback (0.0);
            clock.seconds = seconds.orFallback (clock.beat * 60.0 / juce::jmax (1.0, clock.bpm));
            clock.playing = position->getIsPlaying() && (beat.hasValue() || seconds.hasValue());
        }
    const auto bpm = clock.bpm;

    if (numSamples == 0)
        return;

    // Mono in, stereo out: both sides carry the guitar from the start. A pedal that makes stereo can then stand
    // anywhere and be switched on at any time, and those after it have had both sides to work on all along.
    // (While the sides are the same, the pedals that model each one by itself only do one: see SharedSides.)
    for (auto ch = numIn; ch < numOut; ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);

    for (auto* scratch : { &dryBuffer, &pathBuffer, &keyBuffer })
        if (scratch->getNumSamples() < numSamples || scratch->getNumChannels() < 2)
            scratch->setSize (2, numSamples, false, false, true);

    Block block;
    auto& a = block.a;
    auto& b = block.b;
    a.numChannels = b.numChannels = juce::jmin (2, buffer.getNumChannels(), numOut);
    a.channels = { buffer.getWritePointer (0), buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr };
    b.channels = { pathBuffer.getWritePointer (0), pathBuffer.getWritePointer (1) };

    // Pre-gain
    preGain.setTargetValue (juce::Decibels::decibelsToGain (preGainParam->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const auto g = preGain.getNextValue();
        for (int ch = 0; ch < a.numChannels; ++ch)
            a.channels[(size_t) ch][i] *= g;
    }
    const auto loudestIn = raisePeak (inputPeak, buffer, a.numChannels, numSamples);

    // the LFOs, and the envelope follower, which listens to the guitar as it comes into the first pedal
    modSources.run (a.channels.data(), a.numChannels, numSamples, getModSettings(), clock);

    auto& row = block.row;
    row = BoardRow::unpack (packedRow.load());
    if (canRest (row, loudestIn <= 0.0f, numSamples))
    {
        buffer.clear();
        return;
    }

    for (size_t c = 0; c < splitRest.size(); ++c)
        splitRest[c] = splitParams[c]->load();
    links.collect (pe::kMaxSlots, splitMoves);
    if (splitMoves.any())
        moveSplit (0);
    else
        split = getSplitControls (splitRest);
    block.splitterAt = row.find (BoardRow::splitter);
    block.mixerAt = row.find (BoardRow::mixer);
    if (block.splitterAt < 0 || block.mixerAt < 0)
        block.splitterAt = block.mixerAt = -1;

    bool wantsKey = false;
    for (int i = 0; i < row.count; ++i)
        if (const auto item = row.items[(size_t) i]; BoardRow::isPedal (item))
        {
            readSlot (item, bpm);
            if (const auto* const pedal = runtime[(size_t) item].playing)
                wantsKey = wantsKey || pedal->wantsKey();
        }

    // what a noise gate may listen to: the guitar as it comes into the first pedal
    if (wantsKey)
        for (int ch = 0; ch < 2; ++ch)
            keyBuffer.copyFrom (ch, 0, a.channels[(size_t) juce::jmin (ch, a.numChannels - 1)], numSamples);

    findLoops (block);

    // how late each path is by the time it reaches the Mixer
    for (int i = block.splitterAt + 1; i < block.mixerAt; ++i)
        if (const auto item = row.items[(size_t) i]; BoardRow::isPedal (item))
            if (const auto& rt = runtime[(size_t) item]; rt.playing != nullptr && rt.bypass->load() <= 0.5f)
                (block.isOnB (item) ? block.lateB : block.lateA) += rt.playing->latencySamples();

    // The board, from left to right
    if (block.splitterAt >= 0 && ! wasSplit)
        paths.reset();
    wasSplit = block.splitterAt >= 0;
    for (int i = 0; i < row.count; ++i)
    {
        const auto end = endOfLoop (block, i);
        if (end == i)
        {
            runItem (block, i, 0, numSamples);
            continue;
        }
        for (int n = 0; n < numSamples; ++n)
            for (int j = i; j <= end; ++j)
                runItem (block, j, n, 1);
        i = end;
    }

    // Master volume (-60 dB = silence)
    master.setTargetValue (juce::Decibels::decibelsToGain (masterParam->load(), -60.0f));
    for (int i = 0; i < numSamples; ++i)
    {
        const auto g = master.getNextValue();
        for (int ch = 0; ch < a.numChannels; ++ch)
            a.channels[(size_t) ch][i] *= g;
    }
    limiter.process (a.channels.data(), a.numChannels, numSamples, getLimiterControls());
    lastOutput = raisePeak (outputPeak, buffer, a.numChannels, numSamples);
}

//==============================================================================
// Board editing

float PedalProcessor::getPedalLight (int slot, int index) const
{
    const auto& rt = runtime[(size_t) slot];
    if (rt.bypass != nullptr && rt.bypass->load() > 0.5f)
        return 0.0f;
    const juce::ScopedLock sl (pedalLock);
    return rt.pedal != nullptr ? rt.pedal->light (index) : 0.0f;
}

std::vector<int> PedalProcessor::getChain() const
{
    std::vector<int> slots;
    for (const auto item : getRow().items)
        if (BoardRow::isPedal (item))
            slots.push_back (item);
    return slots;
}

uint32_t PedalProcessor::getLoopSlots() const
{
    uint32_t slots = 0;
    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
        if (typeHasLoop (getSlotType (slot)))
            slots |= 1u << slot;
    return slots;
}

void PedalProcessor::storeRow (BoardRow row)
{
    row.tidy (getLoopSlots());
    packedRow.store (row.pack());
}

void PedalProcessor::publishRow (BoardRow row)
{
    storeRow (std::move (row));
    boardChanged();
}

juce::String PedalProcessor::getItemName (int item) const
{
    if (item == BoardRow::splitter) return "Splitter";
    if (item == BoardRow::mixer) return "Mixer";
    if (BoardRow::isReceive (item)) return "Receive";
    return nameOfType (getSlotType (item));
}

void PedalProcessor::boardChanged()
{
    ++chainVersion;
    triggerAsyncUpdate(); // tell the host the parameter names changed
}

void PedalProcessor::handleAsyncUpdate()
{
    if (undoIsStale.exchange (false))
        forgetUndo();
    updateHostDisplay (ChangeDetails().withParameterInfoChanged (true));
}

//==============================================================================
// What the LFOs and the envelope follower move

bool PedalProcessor::isOnBoard (int target) const
{
    if (pe::ModTarget::isSplit (target))
        return isSplit();
    const auto slot = pe::ModTarget::slotOf (target), control = pe::ModTarget::controlOf (target);
    return slot >= 0 && getSlotType (slot) >= 0 && (control == pe::kKnobsPerPedal || specOf (getSlotType (slot), control) != nullptr);
}

bool PedalProcessor::isTwoWay (int target) const
{
    const auto control = pe::ModTarget::controlOf (target);
    if (pe::ModTarget::isSplit (target))
        return control == splitMode || control == mixFlipB;
    if (control == pe::kKnobsPerPedal)
        return true;
    const auto* spec = specOf (getSlotType (pe::ModTarget::slotOf (target)), control);
    return spec != nullptr && hasTwoPositions (*spec);
}

bool PedalProcessor::isFlipped (int target) const
{
    const auto slot = pe::ModTarget::slotOf (target);
    return ((slot < 0 ? splitFlipped : runtime[(size_t) slot].flipped).load (std::memory_order_relaxed) >> pe::ModTarget::controlOf (target) & 1u) != 0;
}

juce::String PedalProcessor::getTargetName (int target) const
{
    const auto slot = pe::ModTarget::slotOf (target), control = pe::ModTarget::controlOf (target);
    if (slot < 0)
        return getTargetParam (target)->getName (100);
    const auto* spec = specOf (getSlotType (slot), control);
    return nameOfType (getSlotType (slot)) + ": " + (spec != nullptr ? spec->name : juce::String ("On / Off"));
}

juce::RangedAudioParameter* PedalProcessor::getTargetParam (int target) const
{
    const auto slot = pe::ModTarget::slotOf (target), control = pe::ModTarget::controlOf (target);
    return apvts.getParameter (slot < 0 ? splitParamId (control) : control == pe::kKnobsPerPedal ? bypassParamId (slot) : knobParamId (slot, control));
}

void PedalProcessor::addLink (int source, int target)
{
    if (! isOnBoard (target) || links.has (source, target))
        return;
    const auto slot = pe::ModTarget::slotOf (target);
    const auto* spec = slot < 0 ? nullptr : specOf (getSlotType (slot), pe::ModTarget::controlOf (target));
    const bool stepped = spec != nullptr && (spec->isThreeWay || ! spec->rotaryNames.empty()); // far enough to reach the next position
    const auto amount = isTwoWay (target) ? (source == pe::kEnvelope ? 0.5f : 1.0f) : stepped || source == pe::kEnvelope ? 0.5f : 0.25f;
    rememberForUndo (pe::modSourceName (source) + " on " + getTargetName (target));
    setLinkAmount (source, target, amount, false);
}

void PedalProcessor::removeLink (int source, int target)
{
    if (! links.has (source, target))
        return;
    rememberForUndo ("Take " + pe::modSourceName (source) + " off " + getTargetName (target));
    links.remove (source, target);
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

void PedalProcessor::setLinkAmount (int source, int target, float amount, bool rememberForUndoFirst)
{
    if (rememberForUndoFirst)
        rememberForUndo (pe::modSourceName (source) + " amount on " + getTargetName (target));
    links.set (source, target, amount);
    updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}

//==============================================================================
// The pedals themselves

void PedalProcessor::getReady (pe::Pedal& pedal) const
{
    if (preparedRate <= 0.0)
        return; // the first prepareToPlay() will do it
    pedal.prepare (preparedRate, preparedBlockSize, preparedChannels);
    pedal.reset();
}

PedalProcessor::FreshPedal PedalProcessor::makePedal (int typeIndex)
{
    FreshPedal fresh;
    const auto& types = pe::getPedalTypes();
    if (juce::isPositiveAndBelow (typeIndex, (int) types.size()))
    {
        fresh.pedal = types[(size_t) typeIndex].create();
        const juce::ScopedLock sl (pedalLock);
        getReady (*fresh.pedal);
        fresh.format = preparedFormat;
    }
    return fresh;
}

void PedalProcessor::seatPedal (int slot, int typeIndex, FreshPedal fresh, uint32_t uid)
{
    auto& rt = runtime[(size_t) slot];
    std::unique_ptr<pe::Pedal> old;
    {
        const juce::ScopedLock sl (pedalLock);
        if (fresh.pedal != nullptr && fresh.format != preparedFormat)
            getReady (*fresh.pedal); // the sample rate or block size changed meanwhile
        links.removeSlot (slot); // what moved the old one's knobs means nothing to the new one
        old = std::exchange (rt.pedal, std::move (fresh.pedal));
        uint64_t twoWay = uint64_t (1) << pe::kKnobsPerPedal, withHold = 0;
        for (int k = 0; k < pe::kKnobsPerPedal; ++k)
            if (const auto* spec = specOf (typeIndex, k))
            {
                twoWay |= (uint64_t) (hasTwoPositions (*spec) ? 1 : 0) << k;
                withHold |= (uint64_t) (spec->hasHold ? 1 : 0) << k;
            }
        rt.twoWay.store (twoWay);
        rt.withHold.store (withHold);
        rt.live.store (rt.pedal.get());
        slotUid[(size_t) slot].store (uid);
        slotTypes[(size_t) slot].store (typeIndex);
    }

    // the audio thread may be in the middle of a block with the old one
    if (old != nullptr && ! waitForAudio())
        undeletable.push_back (std::move (old)); // a block stuck for seconds: leave it the pedal
}

bool PedalProcessor::waitForAudio() const
{
    const auto now = blocks.load();
    if ((now & 1u) == 0)
        return true; // between blocks: the next one sees the board as it is now
    for (int i = 0; i < 3000; ++i)
    {
        if (blocks.load() != now)
            return true;
        juce::Thread::sleep (1);
    }
    return false;
}

void PedalProcessor::moveParameter (const juce::String& id, float realValue)
{
    auto* param = apvts.getParameter (id);
    const auto value = param->convertTo0to1 (realValue);
    if (! juce::exactlyEqual (param->getValue(), value))
        param->setValueNotifyingHost (value);
}

void PedalProcessor::setSlotDefaults (int slot, int typeIndex)
{
    const auto& knobs = pe::getPedalTypes()[(size_t) typeIndex].info.knobs;
    for (int k = 0; k < pe::kKnobsPerPedal; ++k)
        moveParameter (knobParamId (slot, k), k < (int) knobs.size() ? knobs[(size_t) k].defaultValue : 0.5f);
    moveParameter (bypassParamId (slot), 0.0f);
}

void PedalProcessor::setSplitDefaults()
{
    for (int c = 0; c < numSplitControls; ++c)
    {
        auto* param = apvts.getParameter (splitParamId (c));
        moveParameter (splitParamId (c), param->convertFrom0to1 (param->getDefaultValue()));
    }
    links.removeSlot (pe::kMaxSlots);
}

//==============================================================================
// Changing the board

juce::String PedalProcessor::whyNoRoom (int typeIndex, int replacingSlot) const
{
    const auto row = getRow();
    if (replacingSlot < 0 && row.pedalCount() >= pe::kMaxSlots)
        return "Board full. Drag onto a pedal to swap it.";
    if (typeHasLoop (typeIndex) && row.loopCount() >= BoardRow::maxLoops && (replacingSlot < 0 || ! typeHasLoop (getSlotType (replacingSlot))))
        return "Only " + juce::String (BoardRow::maxLoops) + " feedback loops fit on a board.";
    return {};
}

bool PedalProcessor::addPedal (int typeIndex, int insertIndex)
{
    if (! juce::isPositiveAndBelow (typeIndex, (int) pe::getPedalTypes().size()) || whyNoRoom (typeIndex).isNotEmpty())
        return false;

    int freeSlot = -1;
    for (int s = 0; s < pe::kMaxSlots && freeSlot < 0; ++s)
        if (slotTypes[(size_t) s].load() < 0)
            freeSlot = s;
    if (freeSlot < 0)
        return false;

    rememberForUndo ("Add " + nameOfType (typeIndex));
    auto row = getRow();
    if (insertIndex < 0 || insertIndex > (int) row.items.size())
        insertIndex = row.endOfBoard();

    setSlotDefaults (freeSlot, typeIndex);
    seatPedal (freeSlot, typeIndex, makePedal (typeIndex), ++lastUid);
    row.items.insert (row.items.begin() + insertIndex, freeSlot);
    publishRow (row);
    return true;
}

bool PedalProcessor::replacePedalAt (int index, int typeIndex)
{
    const auto row = getRow();
    if (! juce::isPositiveAndBelow (typeIndex, (int) pe::getPedalTypes().size())
        || ! juce::isPositiveAndBelow (index, (int) row.items.size()) || ! BoardRow::isPedal (row.items[(size_t) index]))
        return false;

    const auto slot = row.items[(size_t) index];
    if (whyNoRoom (typeIndex, slot).isNotEmpty())
        return false;
    rememberForUndo ("Swap " + nameOfType (getSlotType (slot)) + " for " + nameOfType (typeIndex));
    auto fresh = makePedal (typeIndex);

    // out of the signal while the slot's knobs move from one pedal's settings to the other's
    auto without = row;
    without.items.erase (without.items.begin() + index);
    storeRow (without);
    setSlotDefaults (slot, typeIndex);
    seatPedal (slot, typeIndex, std::move (fresh), ++lastUid);
    publishRow (row);
    return true;
}

void PedalProcessor::removePedalAt (int index)
{
    auto row = getRow();
    if (! juce::isPositiveAndBelow (index, (int) row.items.size()))
        return;

    auto item = row.items[(size_t) index];
    if (BoardRow::isReceive (item)) // the pedal goes, and takes it along
        index = row.find (item = BoardRow::ownerOf (item));
    rememberForUndo ("Remove " + (item == BoardRow::mixer ? juce::String ("Splitter") : getItemName (item)));
    row.items.erase (row.items.begin() + index);
    publishRow (row); // stop processing it before it goes (tidying takes the Splitter's other half, or the pedal's RECEIVE)
    if (BoardRow::isPedal (item))
        seatPedal (item, -1, {}, 0);
    else
    {
        splitUid = 0;
        links.removeSlot (pe::kMaxSlots);
    }
    boardChanged();
}

void PedalProcessor::movePedal (int fromIndex, int toIndex)
{
    const auto before = getRow();
    if (! juce::isPositiveAndBelow (fromIndex, (int) before.items.size()))
        return;

    auto row = before;
    const auto item = row.items[(size_t) fromIndex];
    row.items.erase (row.items.begin() + fromIndex);
    toIndex = juce::jlimit (0, (int) row.items.size(), toIndex);
    if (item == BoardRow::splitter) // the Splitter stays to the left of the Mixer
        toIndex = juce::jmin (toIndex, row.find (BoardRow::mixer));
    else if (item == BoardRow::mixer)
        toIndex = juce::jmax (toIndex, row.find (BoardRow::splitter) + 1);
    row.items.insert (row.items.begin() + toIndex, item);
    row.tidy (getLoopSlots());
    if (row.items == before.items)
        return;

    rememberForUndo ("Move " + getItemName (item));
    publishRow (row);
}

bool PedalProcessor::addSplitter (int insertIndex)
{
    auto row = getRow();
    if (row.isSplit())
        return false;

    rememberForUndo ("Add Splitter");
    setSplitDefaults();
    splitUid = ++lastUid;
    insertIndex = juce::jlimit (0, (int) row.items.size(), insertIndex);
    // inside a loop, the two paths come together again before the loop ends
    auto end = (int) row.items.size();
    for (int i = insertIndex; i < end; ++i)
        if (const auto item = row.items[(size_t) i]; BoardRow::isReceive (item) && row.find (BoardRow::ownerOf (item)) < insertIndex)
            end = i;
    row.items.insert (row.items.begin() + end, BoardRow::mixer);
    row.items.insert (row.items.begin() + insertIndex, BoardRow::splitter);
    publishRow (row);
    return true;
}

void PedalProcessor::setPath (int slot, int path)
{
    auto row = getRow();
    if (! BoardRow::isPedal (slot) || ! row.isBetween (row.find (slot)))
        return;
    const auto bit = 1u << slot;
    const auto next = path == 1 ? row.onB | bit : row.onB & ~bit;
    if (next == row.onB)
        return;
    rememberForUndo (nameOfType (getSlotType (slot)) + " to path " + (path == 1 ? "B" : "A"));
    row.onB = next;
    publishRow (row);
}

void PedalProcessor::resetBoard()
{
    rememberForUndo ("Clear the board");
    packedRow.store (0);
    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
        if (getSlotType (slot) >= 0)
            seatPedal (slot, -1, {}, 0);

    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    links.clear();
    splitUid = 0;
    boardUid = ++lastUid;
    presets.setCurrentPresetName ({});
    boardChanged();
}

//==============================================================================
// Undo

PedalProcessor::BoardStep PedalProcessor::currentStep (const juce::String& action) const
{
    BoardStep step;
    step.action = action;
    step.row = packedRow.load();
    for (size_t slot = 0; slot < (size_t) pe::kMaxSlots; ++slot)
    {
        step.types[slot] = slotTypes[slot].load();
        step.uids[slot] = slotUid[slot].load();
        step.bypassed[slot] = runtime[slot].bypass->load() > 0.5f;
        for (size_t k = 0; k < (size_t) pe::kKnobsPerPedal; ++k)
            step.knobs[slot][k] = runtime[slot].knobs[k]->load();
    }
    for (size_t c = 0; c < (size_t) numSplitControls; ++c)
        step.split[c] = splitParams[c]->load();
    step.links = links.all();
    step.splitUid = splitUid;
    step.boardUid = boardUid;
    for (const auto& id : pluginParamIds())
        step.plugin.push_back (apvts.getRawParameterValue (id)->load());
    step.presetName = presets.getCurrentPresetName();
    return step;
}

void PedalProcessor::forgetUndo()
{
    undoSteps.clear();
    redoSteps.clear();
}

void PedalProcessor::rememberForUndo (const juce::String& action)
{
    if (undoIsStale.exchange (false))
        forgetUndo();
    undoSteps.push_back (currentStep (action));
    if (undoSteps.size() > maxUndoSteps)
        undoSteps.erase (undoSteps.begin());
    redoSteps.clear();
}

void PedalProcessor::stepBack (std::vector<BoardStep>& from, std::vector<BoardStep>& to)
{
    if (undoIsStale.exchange (false))
        forgetUndo();
    if (from.empty())
        return;
    const auto target = std::move (from.back());
    from.pop_back();
    to.push_back (currentStep (target.action));

    // Slots that held another pedal then, or none. The others keep their pedal and its settings now.
    std::array<FreshPedal, pe::kMaxSlots> fresh;
    std::vector<int> changed;
    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
        if (target.uids[(size_t) slot] != slotUid[(size_t) slot].load())
        {
            changed.push_back (slot);
            fresh[(size_t) slot] = makePedal (target.types[(size_t) slot]);
        }

    if (! changed.empty())
    {
        auto meanwhile = getRow(); // leave them out while their knobs move
        for (const auto slot : changed)
            meanwhile.items.erase (std::remove (meanwhile.items.begin(), meanwhile.items.end(), slot), meanwhile.items.end());
        storeRow (meanwhile);
    }
    for (const auto slot : changed)
    {
        const auto s = (size_t) slot;
        if (target.types[s] >= 0)
        {
            for (int k = 0; k < pe::kKnobsPerPedal; ++k)
                moveParameter (knobParamId (slot, k), target.knobs[s][(size_t) k]);
            moveParameter (bypassParamId (slot), target.bypassed[s] ? 1.0f : 0.0f);
        }
        seatPedal (slot, target.types[s], std::move (fresh[s]), target.uids[s]);
    }
    if (target.splitUid != splitUid)
    {
        if (target.splitUid != 0)
            for (int c = 0; c < numSplitControls; ++c)
                moveParameter (splitParamId (c), target.split[(size_t) c]);
        splitUid = target.splitUid;
    }
    if (target.boardUid != boardUid)
    {
        for (int i = 0; i < pluginParamIds().size(); ++i)
            moveParameter (pluginParamIds()[i], target.plugin[(size_t) i]);
        presets.setCurrentPresetName (target.presetName);
        boardUid = target.boardUid;
    }
    if (links.all() != target.links)
        links.replaceAll (target.links);
    publishRow (BoardRow::fromPacked (target.row));
}

//==============================================================================
// State

std::unique_ptr<juce::XmlElement> PedalProcessor::createStateXml()
{
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr)
        return {};

    swapBypassIds (*xml);

    // Never keep a stale chain element (we always write a fresh one).
    for (const auto* tag : { chainTag, modulationTag })
        while (auto* old = xml->getChildByName (tag))
            xml->removeChildElement (old, true);

    auto* chainXml = xml->createNewChildElement (chainTag);
    const auto& types = pe::getPedalTypes();

    const auto row = getRow();
    for (const auto slot : row.items)
    {
        if (BoardRow::isReceive (slot))
        {
            chainXml->createNewChildElement (receiveTag)->setAttribute ("slot", BoardRow::ownerOf (slot));
            continue;
        }
        if (! BoardRow::isPedal (slot))
        {
            chainXml->createNewChildElement (slot == BoardRow::splitter ? splitterTag : mixerTag);
            continue;
        }
        const auto type = slotTypes[(size_t) slot].load();
        if (type < 0 || type >= (int) types.size())
            continue;

        auto* pedalXml = chainXml->createNewChildElement (pedalTag);
        pedalXml->setAttribute ("slot", slot);
        pedalXml->setAttribute ("type", types[(size_t) type].info.id);
        if ((row.onB >> slot & 1u) != 0)
            pedalXml->setAttribute (pathAttribute, "B");

        const auto& knobs = types[(size_t) type].info.knobs;
        pedalXml->setAttribute (controlsAttribute, (int) knobs.size());
        for (int k = 0; k < (int) knobs.size(); ++k)
            if (! knobs[(size_t) k].rotaryNames.empty())
                pedalXml->setAttribute (positionsAttribute (k), (int) knobs[(size_t) k].rotaryNames.size());
    }

    if (const auto all = links.all(); ! all.empty())
    {
        auto* linksXml = xml->createNewChildElement (modulationTag);
        for (const auto& link : all)
        {
            auto* linkXml = linksXml->createNewChildElement (linkTag);
            linkXml->setAttribute ("source", savedNameOfSource (link.source));
            linkXml->setAttribute ("moves", savedNameOfTarget (link.target));
            linkXml->setAttribute ("amount", link.amount);
        }
    }
    return xml;
}

void PedalProcessor::applyStateXml (const juce::XmlElement& source)
{
    if (! source.hasTagName (apvts.state.getType()))
        return;

    juce::XmlElement xml (source);
    swapBypassIds (xml);
    std::vector<std::pair<int, int>> loaded; // slot, type
    BoardRow row;

    if (auto* chainXml = xml.getChildByName (chainTag))
    {
        for (auto* pedalXml : chainXml->getChildIterator())
        {
            const auto half = pedalXml->hasTagName (splitterTag) ? BoardRow::splitter : pedalXml->hasTagName (mixerTag) ? BoardRow::mixer : -1;
            if (half >= 0 && row.find (half) < 0)
                row.items.push_back (half);
            const auto slot = pedalXml->getIntAttribute ("slot", -1);
            if (pedalXml->hasTagName (receiveTag) && BoardRow::isPedal (slot) && row.find (BoardRow::receiveOf (slot)) < 0)
                row.items.push_back (BoardRow::receiveOf (slot));
            if (! pedalXml->hasTagName (pedalTag))
                continue;
            const auto type = pe::findPedalType (pedalXml->getStringAttribute ("type"));

            const bool slotAlreadyUsed = std::any_of (loaded.begin(), loaded.end(), [slot] (auto& p) { return p.first == slot; });
            if (juce::isPositiveAndBelow (slot, pe::kMaxSlots) && type >= 0 && ! slotAlreadyUsed)
            {
                loaded.emplace_back (slot, type);
                row.items.push_back (slot);
                if (pedalXml->getStringAttribute (pathAttribute) == "B")
                    row.onB |= 1u << slot;

                const auto& info = pe::getPedalTypes()[(size_t) type].info;
                const auto numControls = (int) info.knobs.size();
                const auto numSaved = pedalXml->getIntAttribute (controlsAttribute, controlsBeforeRecorded (info.id, numControls));
                for (int k = juce::jmax (0, numSaved); k < numControls; ++k)
                {
                    auto* param = xml.getChildByAttribute ("id", knobParamId (slot, k));
                    if (param == nullptr)
                    {
                        param = xml.createNewChildElement ("PARAM");
                        param->setAttribute ("id", knobParamId (slot, k));
                    }
                    param->setAttribute ("value", info.knobs[(size_t) k].defaultValue);
                }

                // keep each rotary on the position it was saved at if the pedal has gained some since
                for (int k = 0; k < juce::jmin (numSaved, numControls); ++k)
                {
                    const auto now = (int) info.knobs[(size_t) k].rotaryNames.size();
                    const auto then = pedalXml->getIntAttribute (positionsAttribute (k), positionsBeforeRecorded (info.id, now));
                    if (now > 1 && then != now)
                        if (auto* param = xml.getChildByAttribute ("id", knobParamId (slot, k)))
                            param->setAttribute ("value", pe::rotaryValue (juce::jmin (now - 1, pe::rotaryIndex ((float) param->getDoubleAttribute ("value"), then)), now));
                }
            }
        }

        xml.removeChildElement (chainXml, true);
    }

    // A board from before there was a Splitter, a limiter or an LFO says nothing about its controls: they go to their defaults.
    auto newer = pluginParamIds();
    for (int c = 0; c < numSplitControls; ++c)
        newer.add (splitParamId (c));
    for (const auto& id : newer)
        if (auto* param = apvts.getParameter (id); xml.getChildByAttribute ("id", id) == nullptr)
        {
            auto* child = xml.createNewChildElement ("PARAM");
            child->setAttribute ("id", id);
            child->setAttribute ("value", param->convertFrom0to1 (param->getDefaultValue()));
        }

    std::vector<pe::ModLink> loadedLinks;
    if (auto* linksXml = xml.getChildByName (modulationTag))
    {
        for (const auto* linkXml : linksXml->getChildWithTagNameIterator (linkTag))
            for (int from = 0; from < pe::kNumModSources; ++from)
                for (int target = 0; target < pe::ModTarget::count; ++target)
                    if (linkXml->getStringAttribute ("source") == savedNameOfSource (from) && linkXml->getStringAttribute ("moves") == savedNameOfTarget (target))
                        loadedLinks.push_back ({ from, target, (float) linkXml->getDoubleAttribute ("amount") });
        xml.removeChildElement (linksXml, true);
    }

    // Make the new pedals first, then empty the board so the audio thread never sees half of each.
    std::array<FreshPedal, pe::kMaxSlots> fresh;
    std::array<int, pe::kMaxSlots> types;
    types.fill (-1);
    for (const auto& [slot, type] : loaded)
    {
        types[(size_t) slot] = type;
        fresh[(size_t) slot] = makePedal (type);
    }
    packedRow.store (0);
    apvts.replaceState (juce::ValueTree::fromXml (xml));
    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
        if (types[(size_t) slot] >= 0 || getSlotType (slot) >= 0)
            seatPedal (slot, types[(size_t) slot], std::move (fresh[(size_t) slot]), types[(size_t) slot] >= 0 ? ++lastUid : 0);

    row.tidy (getLoopSlots());
    splitUid = row.isSplit() ? ++lastUid : 0;
    boardUid = ++lastUid;
    publishRow (row);
    links.clear();
    for (const auto& link : loadedLinks)
        if (isOnBoard (link.target) && std::isfinite (link.amount))
            links.set (link.source, link.target, link.amount);
}

void PedalProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createStateXml())
        copyXmlToBinary (*xml, destData);
}

void PedalProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        applyStateXml (*xml);
        // Logic opened a project or one of its own presets: earlier steps belong to another board
        if (juce::MessageManager::existsAndIsCurrentThread())
            forgetUndo();
        else
            undoIsStale = true; // (until the message thread gets to it)
    }
}

juce::AudioProcessorEditor* PedalProcessor::createEditor()
{
    return new PedalEditor (*this);
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PedalProcessor();
}
