#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

class PedalProcessor;

/**
    Saves whole boards (pedals, order and every knob) as files in
    ~/Library/Application Support/Pedal Emulator/Presets.

    Logic's own preset menu (top of the plugin window) also works, because it uses
    the same plugin state; these files are for sharing boards between projects
    from inside the plugin.
*/
class PresetManager
{
public:
    explicit PresetManager (PedalProcessor& processorToUse) : processor (processorToUse) {}

    static juce::File getPresetDirectory();
    static constexpr const char* fileExtension = ".pedalboard";

    juce::StringArray getPresetNames() const;
    bool savePreset (const juce::String& name);
    bool loadPreset (const juce::String& name);
    bool deletePreset (const juce::String& name);

    /** Name of the preset last loaded or saved, empty if none. Saved with the plugin state. */
    juce::String getCurrentPresetName() const;
    void setCurrentPresetName (const juce::String& name);

private:
    juce::File fileFor (const juce::String& name) const;

    PedalProcessor& processor;
};
