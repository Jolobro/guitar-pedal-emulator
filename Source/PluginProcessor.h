#pragma once

#include "BoardRow.h"
#include "Limiter.h"
#include "Modulation.h"
#include "Pedals/Pedal.h"
#include "PresetManager.h"
#include "SignalPaths.h"

#include <atomic>
#include <limits>

/**
    The pedalboard engine.

    Design notes
    - The board has kMaxSlots fixed "slots". Each slot owns its own host parameters
      (bypass + kKnobsPerPedal knobs), so Logic always sees the same parameter list
      and automation is never lost.
    - The order is a separate list of slot indices (BoardRow). Reordering pedals only
      permutes that list, so a pedal's automation moves with the pedal. The Splitter and the
      Mixer are in that list too, but take no slot: their controls are parameters of their own.
      So is the RECEIVE of a pedal with a loop, which marks where its loop ends.
    - Pedals work on whole blocks, except in a feedback loop (Total Sonic Annihilation): what comes
      out of a loop has to go back in at once, so everything in it runs one sample at a time.
    - A pedal's DSP exists only while the pedal is on the board. The order is one atomic and each
      slot's DSP another, so the UI can change the board while audio is running without the audio
      thread ever waiting; the UI waits for the block in progress before it deletes anything.
    - The LFOs and the envelope follower move controls on their way to the pedals: the parameters don't
      change. A pedal they move something on runs in steps of 32 samples, with its controls moved a
      little at each; the others don't notice.
    - Undo here covers what Logic's own Undo can't: adding, removing, swapping, moving, presets and what the
      LFOs move. Knob moves are parameters, so those stay with Logic.
*/
class PedalProcessor final : public juce::AudioProcessor,
                             private juce::AsyncUpdater
{
    // Board layout state. Declared first so it exists before the parameters
    // (whose names and value text read it) are constructed.
    std::array<std::atomic<int>, pe::kMaxSlots> slotTypes;    // pedal type index, -1 = empty
    std::array<std::atomic<uint32_t>, pe::kMaxSlots> slotUid; // which pedal is in the slot: new for every one put there
    std::atomic<uint64_t> packedRow { 0 };                    // BoardRow::pack()
    std::atomic<int> chainVersion { 0 };
    std::array<std::atomic<float>*, pe::kNumLfos> lfoSynced {}; // each LFO's Sync switch: its Rate reads as Hz or as a note length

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
    /** Endless. Logic stops running a plugin this long after its track goes quiet, so with 0 it could cut
        off echoes and loops. It's the same whatever is on the board, because a host may only ask once, when
        the plugin opens. (Apple's delay and Valhalla's reverbs answer the same way: a long time, always.)
        A board that has nothing left to say saves the work itself: see canRest().
        (JUCE only tells a VST3 host "endless" for infinity: the largest number would come out as no tail at all.) */
    double getTailLengthSeconds() const override
    {
        return wrapperType == wrapperType_VST3 ? std::numeric_limits<double>::infinity() : std::numeric_limits<double>::max();
    }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    // Board editing (message thread)

    // Places are counted along the row: Splitter, Mixer and RECEIVEs included.

    /** Adds a pedal of the given type at the end of the board (or at insertIndex). A loop that reaches to the end
        takes it in. One with a loop of its own gets everything after it in that loop.
        Returns false if there's no room: see whyNoRoom(). */
    bool addPedal (int typeIndex, int insertIndex = -1);
    /** What to tell the user about why a pedal of this type can't go on the board, in the place of the one in
        replacingSlot if there is one; empty if it can. */
    juce::String whyNoRoom (int typeIndex, int replacingSlot = -1) const;
    /** Puts another pedal in the place of the one at this index. */
    bool replacePedalAt (int index, int typeIndex);
    /** Takes a pedal off the board. For the Splitter or the Mixer, both go: neither works alone. A RECEIVE goes
        with its pedal, and the pedal with its RECEIVE. */
    void removePedalAt (int index);
    void movePedal (int fromIndex, int toIndex);

    /** Removes every pedal and resets all knobs to their defaults. */
    void resetBoard();

    /** Splits the board in two from this place on, with the Mixer at the end. False if it's split already. */
    bool addSplitter (int insertIndex = 0);
    bool isSplit() const { return getRow().isSplit(); }
    /** Puts a pedal between the Splitter and the Mixer on path A (0) or B (1). */
    void setPath (int slot, int path);

    /** Undo and redo for the changes above and for loading presets. A pedal that comes back has the knob
        settings it left with; pedals that stayed keep theirs. */
    bool canUndo() const { return ! undoIsStale && ! undoSteps.empty(); }
    bool canRedo() const { return ! undoIsStale && ! redoSteps.empty(); }
    juce::String getUndoName() const { return canUndo() ? undoSteps.back().action : juce::String(); }
    juce::String getRedoName() const { return canRedo() ? redoSteps.back().action : juce::String(); }
    void undo() { stepBack (undoSteps, redoSteps); }
    void redo() { stepBack (redoSteps, undoSteps); }
    /** Call just before changing the board: this is what Undo comes back to. */
    void rememberForUndo (const juce::String& action);

    /** Everything on the board in signal-flow order. */
    BoardRow getRow() const { return BoardRow::fromPacked (packedRow.load()); }
    /** Just the pedals' slots, in that order. */
    std::vector<int> getChain() const;
    int getSlotType (int slot) const { return slotTypes[(size_t) slot].load(); }
    /** The name of what an item of the row is, for menus and undo. */
    juce::String getItemName (int item) const;
    /** A panel light of the pedal in a slot (see Pedal::light); dark while it's bypassed. Message thread. */
    float getPedalLight (int slot, int index) const;
    bool isBoardFull() const { return getRow().pedalCount() >= pe::kMaxSlots; }

    /** Bumped whenever the board layout changes (add/remove/move/preset load). */
    int getChainVersion() const { return chainVersion.load(); }

    /** The loudest sample since the last call: going into the first pedal, and coming out of the board. */
    float takeInputPeak() { return inputPeak.exchange (0.0f, std::memory_order_relaxed); }
    float takeOutputPeak() { return outputPeak.exchange (0.0f, std::memory_order_relaxed); }
    /** How far the limiter turned the sound down at most since the last call (dB). */
    float takeLimiterReduction() { return limiter.takeReduction(); }

    //==============================================================================
    // What the LFOs and the envelope follower move (message thread; see ModTarget for the numbers)

    const pe::ModLinks& getLinks() const { return links; }
    const pe::ModSources& getModSources() const { return modSources; }
    /** Counts up while audio is running. */
    uint32_t getBlockCount() const { return blocks.load(); }
    /** Whether that control is on the board now. */
    bool isOnBoard (int target) const;
    /** Whether it has only two positions, so that it's flipped instead of moved. */
    bool isTwoWay (int target) const;
    /** Whether something is flipping it at the moment. */
    bool isFlipped (int target) const;
    /** "Centaur: Gain", "Mixer: Blend"... */
    juce::String getTargetName (int target) const;
    juce::RangedAudioParameter* getTargetParam (int target) const;
    /** Lets a source move a control, as far as usually suits one of its kind. */
    void addLink (int source, int target);
    void removeLink (int source, int target);
    /** Changes how far (-1..1). A drag asks for one undo step, when it begins. */
    void setLinkAmount (int source, int target, float amount, bool rememberForUndoFirst);

    std::unique_ptr<juce::XmlElement> createStateXml();
    /** Replaces the whole board. Doesn't make an undo step: see rememberForUndo(). */
    void applyStateXml (const juce::XmlElement& xml);

    static juce::String knobParamId (int slot, int knob) { return "s" + juce::String (slot + 1) + "_k" + juce::String (knob + 1); }
    /** Slots 1 and 4 use each other's bypass id. Logic lists the slot folders in the order it first meets
        them in the Audio Unit's parameter list, which JUCE sorts by a hash of the ids, and "s4_bypass"
        comes first of all. Swapping the two puts Slot 1 on top without moving any other parameter (Logic
        finds saved automation by position). Saved boards keep the plain ids: see swapBypassIds(). */
    static juce::String bypassParamId (int slot)
    {
        const auto idSlot = slot == 0 ? 3 : (slot == 3 ? 0 : slot);
        return "s" + juce::String (idSlot + 1) + "_bypass";
    }
    static constexpr const char* preGainId = "pregain";
    static constexpr const char* masterId = "master";

    /** The Splitter's and the Mixer's controls. Like the slots' knobs they always exist, on the board or
        not, so automation is never lost. */
    enum SplitControl { splitMode, splitFrequency, mixBlend, mixPanA, mixPanB, mixFlipB, numSplitControls };
    static juce::String splitParamId (int control)
    {
        static const char* const ids[] { "split_mode", "split_freq", "mix_blend", "mix_pan_a", "mix_pan_b", "mix_flip_b" };
        return ids[control];
    }

    /** The limiter, the LFOs and the envelope follower. */
    enum LimiterControl { limiterOn, limiterThreshold, limiterMakeUp, numLimiterControls };
    static juce::String limiterParamId (int control)
    {
        static const char* const ids[] { "limiter_on", "limiter_threshold", "limiter_makeup" };
        return ids[control];
    }
    enum LfoControl { lfoRate, lfoDepth, lfoShape, lfoSync, numLfoControls };
    static juce::String lfoParamId (int lfo, int control)
    {
        static const char* const ids[] { "_rate", "_depth", "_shape", "_sync" };
        return "lfo" + juce::String (lfo + 1) + ids[control];
    }
    enum EnvelopeControl { envSensitivity, envAttack, envRelease, envDepth, numEnvelopeControls };
    static juce::String envelopeParamId (int control)
    {
        static const char* const ids[] { "env_sensitivity", "env_attack", "env_release", "env_depth" };
        return ids[control];
    }

    /** How the board was last looked at in this plugin's window, for when it's opened again: nothing that's saved. */
    struct BoardView
    {
        bool zoomed = false; // by scrolling: then the rest counts
        double scale = 1.0;
        juce::Point<int> position;
    };
    BoardView boardView;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    juce::String getKnobParamName (int slot, int knob) const;
    juce::String getBypassParamName (int slot) const;
    juce::String formatKnob (int slot, int knob, float value) const;

    /** Puts the row right and hands it to the audio thread, or also tells everyone that the board changed. */
    void storeRow (BoardRow row);
    void publishRow (BoardRow row);
    uint32_t getLoopSlots() const;
    void setSlotDefaults (int slot, int typeIndex);
    void setSplitDefaults();
    void moveParameter (const juce::String& id, float realValue);
    void boardChanged();
    void handleAsyncUpdate() override;

    // ---- the pedals themselves
    struct FreshPedal
    {
        std::unique_ptr<pe::Pedal> pedal;
        int format = 0; // which prepareToPlay() it's ready for
    };
    /** Makes a pedal, ready to play. */
    FreshPedal makePedal (int typeIndex);
    /** Puts a pedal in a slot (an empty one clears it) and deletes the one that was there. */
    void seatPedal (int slot, int typeIndex, FreshPedal fresh, uint32_t uid);
    void getReady (pe::Pedal& pedal) const;
    /** Returns once no block that started before now is still running. */
    bool waitForAudio() const;

    // ---- audio thread
    /** The signal at some point on the board: the main line, or one of the two paths. */
    struct Path
    {
        std::array<float*, 2> channels {};
        int numChannels = 0; // as many as the plugin's output has, all the way through
    };
    /** Everything about one block that stays the same all the way through it. */
    struct Block
    {
        BoardRow::Plan row;
        Path a, b;
        int splitterAt = -1, mixerAt = -1;
        int lateA = 0, lateB = 0; // samples of delay on each path between the Splitter and the Mixer

        bool isBetween (int index) const noexcept { return index > splitterAt && index < mixerAt; }
        bool isOnB (int slot) const noexcept { return (row.onB >> slot & 1u) != 0; }
        const Path& pathOf (int index, int slot) const noexcept { return isBetween (index) && isOnB (slot) ? b : a; }
    };
    void readSlot (int slot, double bpm);
    void moveKnobs (int slot, int step);
    void moveSplit (int step);
    void findLoops (const Block&);
    int endOfLoop (const Block&, int index) const;
    void runItem (const Block&, int index, int start, int numSamples);
    void runSlot (int slot, const Path&, int start, int numSamples);
    void playSlot (int slot, const Path&, int start, int numSamples);
    void runSend (int slot, const Path&, int at);
    void runReceive (int slot, const Path&, int at);
    pe::SignalPaths::Controls getSplitControls (const std::array<float, numSplitControls>& values) const;
    pe::ModSources::Settings getModSettings() const;
    pe::Limiter::Controls getLimiterControls() const;
    /** Calls run (from, numSamples) for each part of a stretch in which the LFOs stand still. */
    template <typename Run>
    void inSteps (int start, int numSamples, Run&& run) const
    {
        const auto size = modSources.samplesPerStep();
        for (int from = start, end = start + numSamples; from < end;)
        {
            const auto length = juce::jmin (end, (from / size + 1) * size) - from;
            run (from, length);
            from += length;
        }
    }
    /** After ten seconds of nothing in and nothing out, a board whose pedals can't sound by themselves
        stops working until something comes in again. */
    bool canRest (const BoardRow::Plan&, bool silentInput, int numSamples);

    struct SlotRuntime
    {
        std::unique_ptr<pe::Pedal> pedal;         // the slot's pedal, or none; guarded by pedalLock
        std::atomic<pe::Pedal*> live { nullptr }; // the same one, for the audio thread
        uint32_t lastUid = 0;
        juce::SmoothedValue<float> wet;           // bypass crossfade
        std::array<std::atomic<float>*, pe::kKnobsPerPedal> knobs {};
        std::atomic<float>* bypass = nullptr;
        std::atomic<uint64_t> twoWay { 0 }, withHold { 0 }; // one bit per control: has two positions; is on at a half (KnobSpec::hasHold)
        std::atomic<uint64_t> flipped { 0 };                // those that something is flipping, the on/off switch among them

        // the block in progress, for the audio thread
        pe::Pedal* playing = nullptr; // the pedal, unless it's switched off (and has faded out)
        pe::KnobValues values {};     // where its knobs are now, and
        pe::KnobValues resting {};    // where they stand without anything moving them
        bool bypassed = false;        // likewise
        pe::ModLinks::Moves moves;    // what moves them
        int step = 0;                 // the step they were last moved at
        bool looping = false;         // it has a loop and something in it is on: it runs by send() and receive()
        float wetNow = 1.0f;          // for this sample, while looping
        std::array<const float*, 2> key {};
    };

    std::array<SlotRuntime, pe::kMaxSlots> runtime;
    std::vector<std::unique_ptr<pe::Pedal>> undeletable; // see seatPedal()
    juce::CriticalSection pedalLock;                      // who owns which pedal; never taken by the audio thread
    std::atomic<uint32_t> blocks { 0 };                   // odd while a block is being processed
    double preparedRate = 0.0;                            // 0 until the first prepareToPlay()
    int preparedBlockSize = 0, preparedChannels = 0, preparedFormat = 0;

    std::atomic<float>* preGainParam = nullptr;
    std::atomic<float>* masterParam = nullptr;
    std::array<std::atomic<float>*, numSplitControls> splitParams {};
    std::array<std::atomic<float>*, numLimiterControls> limiterParams {};
    std::array<std::array<std::atomic<float>*, numLfoControls>, pe::kNumLfos> lfoParams {};
    std::array<std::atomic<float>*, numEnvelopeControls> envelopeParams {};
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> preGain, master;
    pe::Limiter limiter;
    pe::ModSources modSources;
    pe::ModLinks links;
    juce::AudioBuffer<float> dryBuffer, pathBuffer, keyBuffer;
    pe::SignalPaths paths;
    pe::SignalPaths::Controls split;                  // the Splitter's and the Mixer's controls now, and
    std::array<float, numSplitControls> splitRest {}; // where they stand without anything moving them
    std::array<juce::RangedAudioParameter*, numSplitControls> splitRanges {};
    pe::ModLinks::Moves splitMoves;
    int splitStep = 0;
    std::atomic<uint64_t> splitFlipped { 0 };
    bool wasSplit = false;
    double silentSeconds = 0.0; // how long nothing has come in
    float lastOutput = 1.0f;    // the loudest sample of the last block played
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };

    // ---- undo (message thread)
    /** The board at one moment, and what was done to it next. */
    struct BoardStep
    {
        juce::String action;
        uint64_t row = 0;
        std::array<int, pe::kMaxSlots> types {};
        std::array<uint32_t, pe::kMaxSlots> uids {};
        std::array<std::array<float, pe::kKnobsPerPedal>, pe::kMaxSlots> knobs {};
        std::array<bool, pe::kMaxSlots> bypassed {};
        std::array<float, numSplitControls> split {};
        std::vector<pe::ModLink> links;
        uint32_t splitUid = 0, boardUid = 0;
        std::vector<float> plugin; // everything that belongs to no pedal: Pre-Gain, Master, limiter, LFOs, envelope
        juce::String presetName;
    };
    BoardStep currentStep (const juce::String& action) const;
    void stepBack (std::vector<BoardStep>& from, std::vector<BoardStep>& to);
    void forgetUndo();

    std::vector<BoardStep> undoSteps, redoSteps;
    std::atomic<bool> undoIsStale { false }; // the host replaced the board from another thread
    uint32_t lastUid = 0;      // the last number given to a pedal, a split or a whole board
    uint32_t splitUid = 0;     // which split is on the board: new each time one is added
    uint32_t boardUid = 0;     // which board this is: new when a preset or Init replaces everything
    static constexpr size_t maxUndoSteps = 100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalProcessor)
};
