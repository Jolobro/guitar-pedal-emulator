#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

namespace
{
constexpr const char* chainTag = "Chain";
constexpr const char* pedalTag = "Pedal";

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
    for (auto& g : slotGeneration)
        g.store (0);

    const auto& types = pe::getPedalTypes();
    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
    {
        for (const auto& type : types)
            pedals[(size_t) slot].push_back (type.create());

        auto& rt = runtime[(size_t) slot];
        rt.bypass = apvts.getRawParameterValue (bypassParamId (slot));
        for (int k = 0; k < pe::kKnobsPerPedal; ++k)
            rt.knobs[(size_t) k] = apvts.getRawParameterValue (knobParamId (slot, k));
    }

    preGainParam = apvts.getRawParameterValue (preGainId);
    masterParam = apvts.getRawParameterValue (masterId);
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
                juce::ParameterID { knobParamId (slot, k), k < pe::kOriginalKnobsPerPedal ? 1 : 2 },
                "Slot " + juce::String (slot + 1) + " Knob " + juce::String (k + 1),
                juce::NormalisableRange<float> (0.0f, 1.0f), 0.5f, attributes,
                [this, slot, k] { return getKnobParamName (slot, k); }));
        }

        layout.add (std::move (group));
    }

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
        return prefix + "Empty: Knob " + juce::String (knob + 1);

    const auto& info = types[(size_t) type].info;
    if (knob < (int) info.knobs.size())
        return prefix + info.name + ": " + info.knobs[(size_t) knob].name;

    return prefix + info.name + ": (unused " + juce::String (knob + 1) + ")";
}

juce::String PedalProcessor::getBypassParamName (int slot) const
{
    const auto prefix = juce::String (slot + 1) + " ";
    const auto type = slotTypes[(size_t) slot].load();
    const auto& types = pe::getPedalTypes();

    if (type < 0 || type >= (int) types.size())
        return prefix + "Empty: Bypass";

    return prefix + types[(size_t) type].info.name + ": Bypass";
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

void PedalProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto numChannels = juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels());

    for (int slot = 0; slot < pe::kMaxSlots; ++slot)
    {
        for (auto& pedal : pedals[(size_t) slot])
        {
            pedal->prepare (sampleRate, samplesPerBlock, numChannels);
            pedal->reset();
        }

        auto& rt = runtime[(size_t) slot];
        rt.wet.reset (sampleRate, 0.015);
        rt.wet.setCurrentAndTargetValue (rt.bypass->load() > 0.5f ? 0.0f : 1.0f);
        rt.lastGeneration = slotGeneration[(size_t) slot].load();
    }

    preGain.reset (sampleRate, 0.02);
    master.reset (sampleRate, 0.02);
    preGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (preGainParam->load()));
    master.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (masterParam->load(), -60.0f));

    dryBuffer.setSize (numChannels, samplesPerBlock);
}

void PedalProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    const auto numIn = getTotalNumInputChannels();
    const auto numOut = getTotalNumOutputChannels();

    // Mono in, stereo out: process the mono signal, then copy it to the right channel at the end
    // (or earlier, at the first pedal that makes stereo from mono: a ping-pong delay).
    const bool monoToStereo = numIn == 1 && numOut == 2;
    auto numChannels = juce::jmin (buffer.getNumChannels(), monoToStereo ? 1 : numOut);
    bool splitToStereo = false;

    double bpm = 120.0;
    if (auto* playHead = getPlayHead())
        if (const auto position = playHead->getPosition())
            if (const auto hostBpm = position->getBpm())
                bpm = *hostBpm;

    for (auto ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numSamples == 0)
        return;

    if (dryBuffer.getNumSamples() < numSamples || dryBuffer.getNumChannels() < numChannels)
        dryBuffer.setSize (juce::jmax (numChannels, dryBuffer.getNumChannels()), numSamples, false, false, true);

    auto block = juce::dsp::AudioBlock<float> (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);

    // Pre-gain
    preGain.setTargetValue (juce::Decibels::decibelsToGain (preGainParam->load()));
    for (int i = 0; i < numSamples; ++i)
    {
        const auto g = preGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }

    // Pedals, in chain order
    const auto& types = pe::getPedalTypes();
    int order[pe::kMaxSlots];
    const auto count = unpackChain (packedChain.load(), order);

    for (int c = 0; c < count; ++c)
    {
        const auto slot = order[c];
        const auto type = slotTypes[(size_t) slot].load();
        if (type < 0 || type >= (int) types.size())
            continue;

        auto& rt = runtime[(size_t) slot];
        auto& pedal = *pedals[(size_t) slot][(size_t) type];
        const bool bypassed = rt.bypass->load() > 0.5f;

        const auto generation = slotGeneration[(size_t) slot].load();
        if (generation != rt.lastGeneration)
        {
            rt.lastGeneration = generation;
            pedal.reset();
            rt.wet.setCurrentAndTargetValue (bypassed ? 0.0f : 1.0f);
        }

        rt.wet.setTargetValue (bypassed ? 0.0f : 1.0f);

        if (! rt.wet.isSmoothing() && bypassed)
            continue; // fully bypassed: true bypass, skip the DSP

        pe::KnobValues knobs;
        for (size_t k = 0; k < knobs.size(); ++k)
            knobs[k] = rt.knobs[k]->load();

        if (monoToStereo && ! splitToStereo && pedal.needsStereo (knobs))
        {
            buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
            splitToStereo = true;
            numChannels = 2;
            block = juce::dsp::AudioBlock<float> (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
        }
        pedal.setTempo (bpm);

        const bool fading = rt.wet.isSmoothing();
        if (fading)
            for (int ch = 0; ch < numChannels; ++ch)
                dryBuffer.copyFrom (ch, 0, buffer, ch, 0, numSamples);

        pedal.process (block, knobs);

        if (fading)
        {
            for (int i = 0; i < numSamples; ++i)
            {
                const auto w = rt.wet.getNextValue();
                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const auto dry = dryBuffer.getReadPointer (ch)[i];
                    auto& out = buffer.getWritePointer (ch)[i];
                    out = dry + w * (out - dry);
                }
            }
        }
    }

    // Master volume (-60 dB = silence)
    master.setTargetValue (juce::Decibels::decibelsToGain (masterParam->load(), -60.0f));
    for (int i = 0; i < numSamples; ++i)
    {
        const auto g = master.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }

    if (monoToStereo && ! splitToStereo)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
}

//==============================================================================
// Board editing

uint64_t PedalProcessor::packChain (const std::vector<int>& chain)
{
    // low 4 bits: count, then 4 bits per slot index
    const auto count = juce::jmin ((int) chain.size(), pe::kMaxSlots);
    auto packed = (uint64_t) count;
    for (int i = 0; i < count; ++i)
        packed |= ((uint64_t) chain[(size_t) i] & 0xF) << (4 + 4 * i);
    return packed;
}

int PedalProcessor::unpackChain (uint64_t packed, int* slotsOut)
{
    const auto count = juce::jmin ((int) (packed & 0xF), pe::kMaxSlots);
    for (int i = 0; i < count; ++i)
        slotsOut[i] = (int) ((packed >> (4 + 4 * i)) & 0xF);
    return count;
}

std::vector<int> PedalProcessor::getChain() const
{
    int slots[pe::kMaxSlots];
    const auto count = unpackChain (packedChain.load(), slots);
    return { slots, slots + count };
}

void PedalProcessor::publishChain (const std::vector<int>& chain)
{
    packedChain.store (packChain (chain));
    boardChanged();
}

void PedalProcessor::boardChanged()
{
    ++chainVersion;
    triggerAsyncUpdate(); // tell the host the parameter names changed
}

void PedalProcessor::handleAsyncUpdate()
{
    updateHostDisplay (ChangeDetails().withParameterInfoChanged (true));
}

void PedalProcessor::setSlotDefaults (int slot, int typeIndex)
{
    const auto& knobs = pe::getPedalTypes()[(size_t) typeIndex].info.knobs;

    for (int k = 0; k < pe::kKnobsPerPedal; ++k)
    {
        auto* param = apvts.getParameter (knobParamId (slot, k));
        const auto value = k < (int) knobs.size() ? knobs[(size_t) k].defaultValue : 0.5f;
        param->setValueNotifyingHost (param->convertTo0to1 (value));
    }

    apvts.getParameter (bypassParamId (slot))->setValueNotifyingHost (0.0f);
}

bool PedalProcessor::addPedal (int typeIndex, int insertIndex)
{
    if (typeIndex < 0 || typeIndex >= (int) pe::getPedalTypes().size())
        return false;

    auto chain = getChain();
    if ((int) chain.size() >= pe::kMaxSlots)
        return false;

    int freeSlot = -1;
    for (int s = 0; s < pe::kMaxSlots && freeSlot < 0; ++s)
        if (slotTypes[(size_t) s].load() < 0)
            freeSlot = s;

    if (freeSlot < 0)
        return false;

    setSlotDefaults (freeSlot, typeIndex);
    slotTypes[(size_t) freeSlot].store (typeIndex);
    ++slotGeneration[(size_t) freeSlot];

    if (insertIndex < 0 || insertIndex > (int) chain.size())
        insertIndex = (int) chain.size();

    chain.insert (chain.begin() + insertIndex, freeSlot);
    publishChain (chain);
    return true;
}

void PedalProcessor::removePedalAt (int chainIndex)
{
    auto chain = getChain();
    if (! juce::isPositiveAndBelow (chainIndex, (int) chain.size()))
        return;

    const auto slot = chain[(size_t) chainIndex];
    chain.erase (chain.begin() + chainIndex);
    publishChain (chain); // stop processing it before the slot is emptied
    slotTypes[(size_t) slot].store (-1);
    boardChanged();
}

void PedalProcessor::movePedal (int fromChainIndex, int toChainIndex)
{
    auto chain = getChain();
    if (! juce::isPositiveAndBelow (fromChainIndex, (int) chain.size()))
        return;

    toChainIndex = juce::jlimit (0, (int) chain.size() - 1, toChainIndex);
    if (fromChainIndex == toChainIndex)
        return;

    const auto slot = chain[(size_t) fromChainIndex];
    chain.erase (chain.begin() + fromChainIndex);
    chain.insert (chain.begin() + toChainIndex, slot);
    publishChain (chain);
}

void PedalProcessor::resetBoard()
{
    publishChain ({});

    for (auto& t : slotTypes)
        t.store (-1);

    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());

    presets.setCurrentPresetName ({});
    boardChanged();
}

//==============================================================================
// State

std::unique_ptr<juce::XmlElement> PedalProcessor::createStateXml()
{
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr)
        return {};

    // Never keep a stale chain element (we always write a fresh one).
    while (auto* old = xml->getChildByName (chainTag))
        xml->removeChildElement (old, true);

    auto* chainXml = xml->createNewChildElement (chainTag);
    const auto& types = pe::getPedalTypes();

    for (const auto slot : getChain())
    {
        const auto type = slotTypes[(size_t) slot].load();
        if (type < 0 || type >= (int) types.size())
            continue;

        auto* pedalXml = chainXml->createNewChildElement (pedalTag);
        pedalXml->setAttribute ("slot", slot);
        pedalXml->setAttribute ("type", types[(size_t) type].info.id);
    }

    return xml;
}

void PedalProcessor::applyStateXml (const juce::XmlElement& source)
{
    if (! source.hasTagName (apvts.state.getType()))
        return;

    juce::XmlElement xml (source);
    std::vector<std::pair<int, int>> loaded; // slot, type

    if (auto* chainXml = xml.getChildByName (chainTag))
    {
        for (auto* pedalXml : chainXml->getChildWithTagNameIterator (pedalTag))
        {
            const auto slot = pedalXml->getIntAttribute ("slot", -1);
            const auto type = pe::findPedalType (pedalXml->getStringAttribute ("type"));

            const bool slotAlreadyUsed = std::any_of (loaded.begin(), loaded.end(), [slot] (auto& p) { return p.first == slot; });
            if (juce::isPositiveAndBelow (slot, pe::kMaxSlots) && type >= 0 && ! slotAlreadyUsed)
                loaded.emplace_back (slot, type);
        }

        xml.removeChildElement (chainXml, true);
    }

    // Empty the board first so the audio thread never sees a half-loaded chain.
    packedChain.store (0);
    for (auto& t : slotTypes)
        t.store (-1);

    apvts.replaceState (juce::ValueTree::fromXml (xml));

    std::vector<int> chain;
    for (const auto& [slot, type] : loaded)
    {
        slotTypes[(size_t) slot].store (type);
        ++slotGeneration[(size_t) slot];
        chain.push_back (slot);
    }

    publishChain (chain);
}

void PedalProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = createStateXml())
        copyXmlToBinary (*xml, destData);
}

void PedalProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        applyStateXml (*xml);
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
