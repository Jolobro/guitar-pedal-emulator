#pragma once

#include "Pedals/Pedal.h"
#include "PresetManager.h"

#include <atomic>

/**
    The pedalboard engine.

    Design notes
    - The board has kMaxSlots fixed "slots". Each slot owns its own host parameters
      (bypass + kKnobsPerPedal knobs), so Logic always sees the same parameter list
      and automation is never lost.
    - The chain order is a separate list of slot indices. Reordering pedals only
      permutes that list, so a pedal's automation moves with the pedal.
    - Chain order and slot types are atomics, so the UI can change the board while
      audio is running without locks.
*/
class PedalProcessor final : public juce::AudioProcessor,
                             private juce::AsyncUpdater
{
    // Board layout state. Declared first so it exists before the parameters
    // (whose names and value text read it) are constructed.
    std::array<std::atomic<int>, pe::kMaxSlots> slotTypes;           // pedal type index, -1 = empty
    std::array<std::atomic<uint32_t>, pe::kMaxSlots> slotGeneration; // bumped when a slot gets a new pedal
    std::atomic<uint64_t> packedChain { 0 };
    std::atomic<int> chainVersion { 0 };

public:
    PedalProcessor();
    ~PedalProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Board editing (message thread)

    /** Adds a pedal of the given type at the end of the chain (or at insertIndex).
        Returns false if the board is full. */
    bool addPedal (int typeIndex, int insertIndex = -1);
    void removePedalAt (int chainIndex);
    void movePedal (int fromChainIndex, int toChainIndex);

    /** Removes every pedal and resets all knobs to their defaults. */
    void resetBoard();

    /** Slot indices in signal-flow order. */
    std::vector<int> getChain() const;
    int getSlotType (int slot) const { return slotTypes[(size_t) slot].load(); }
    bool isBoardFull() const { return getChain().size() >= (size_t) pe::kMaxSlots; }

    /** Bumped whenever the board layout changes (add/remove/move/preset load). */
    int getChainVersion() const { return chainVersion.load(); }

    std::unique_ptr<juce::XmlElement> createStateXml();
    void applyStateXml (const juce::XmlElement& xml);

    static juce::String knobParamId (int slot, int knob) { return "s" + juce::String (slot + 1) + "_k" + juce::String (knob + 1); }
    static juce::String bypassParamId (int slot) { return "s" + juce::String (slot + 1) + "_bypass"; }
    static constexpr const char* preGainId = "pregain";
    static constexpr const char* masterId = "master";

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::String getKnobParamName (int slot, int knob) const;
    juce::String getBypassParamName (int slot) const;
    juce::String formatKnob (int slot, int knob, float value) const;

    void publishChain (const std::vector<int>& chain);
    void setSlotDefaults (int slot, int typeIndex);
    void boardChanged();
    void handleAsyncUpdate() override;

    static uint64_t packChain (const std::vector<int>& chain);
    static int unpackChain (uint64_t packed, int* slotsOut);

    struct SlotRuntime
    {
        uint32_t lastGeneration = 0;
        juce::SmoothedValue<float> wet; // bypass crossfade
        std::array<std::atomic<float>*, pe::kKnobsPerPedal> knobs {};
        std::atomic<float>* bypass = nullptr;
    };

    std::array<std::vector<std::unique_ptr<pe::Pedal>>, pe::kMaxSlots> pedals; // [slot][type]
    std::array<SlotRuntime, pe::kMaxSlots> runtime;

    std::atomic<float>* preGainParam = nullptr;
    std::atomic<float>* masterParam = nullptr;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> preGain, master;
    juce::AudioBuffer<float> dryBuffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalProcessor)
};
