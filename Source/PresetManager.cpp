#include "PresetManager.h"
#include "PluginProcessor.h"

namespace
{
const juce::Identifier presetNameProperty { "presetName" };
}

juce::File PresetManager::getPresetDirectory()
{
    auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    folder = folder.getChildFile ("Application Support"); // (on Windows it's AppData\Roaming already)
   #endif
    return folder.getChildFile ("Pedal Emulator")
        .getChildFile ("Presets");
}

juce::File PresetManager::fileFor (const juce::String& name) const
{
    return getPresetDirectory().getChildFile (juce::File::createLegalFileName (name.trim()) + fileExtension);
}

juce::StringArray PresetManager::getPresetNames() const
{
    juce::StringArray names;
    for (const auto& file : getPresetDirectory().findChildFiles (juce::File::findFiles, false, juce::String ("*") + fileExtension))
        names.add (file.getFileNameWithoutExtension());

    names.sortNatural();
    return names;
}

bool PresetManager::savePreset (const juce::String& name)
{
    if (name.trim().isEmpty())
        return false;

    const auto file = fileFor (name);
    if (! file.getParentDirectory().createDirectory())
        return false;

    setCurrentPresetName (file.getFileNameWithoutExtension());

    auto xml = processor.createStateXml();
    return xml != nullptr && xml->writeTo (file);
}

bool PresetManager::loadPreset (const juce::String& name)
{
    const auto file = fileFor (name);
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName (processor.apvts.state.getType()))
        return false;

    processor.rememberForUndo ("Load " + file.getFileNameWithoutExtension());
    processor.applyStateXml (*xml);
    setCurrentPresetName (file.getFileNameWithoutExtension());
    return true;
}

bool PresetManager::deletePreset (const juce::String& name)
{
    const auto file = fileFor (name);
    if (! file.existsAsFile() || ! file.moveToTrash())
        return false;

    if (getCurrentPresetName() == file.getFileNameWithoutExtension())
        setCurrentPresetName ({});

    return true;
}

juce::String PresetManager::getCurrentPresetName() const
{
    return processor.apvts.state.getProperty (presetNameProperty).toString();
}

void PresetManager::setCurrentPresetName (const juce::String& name)
{
    processor.apvts.state.setProperty (presetNameProperty, name, nullptr);
}
