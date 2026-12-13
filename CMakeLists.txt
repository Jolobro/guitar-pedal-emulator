cmake_minimum_required(VERSION 3.22)

project(PedalEmulator VERSION 0.1.0)

# JUCE lives in ./JUCE (git submodule)
add_subdirectory(JUCE)

juce_add_plugin(PedalEmulator
    COMPANY_NAME "Jonah Audio"
    BUNDLE_ID "com.jonahaudio.pedalemulator"
    PLUGIN_MANUFACTURER_CODE Jnah
    PLUGIN_CODE Pdem
    FORMATS AU Standalone
    PRODUCT_NAME "Pedal Emulator"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    # Copies the built .component into ~/Library/Audio/Plug-Ins/Components
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_compile_features(PedalEmulator PRIVATE cxx_std_20)

target_sources(PedalEmulator PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/Pedals/PedalRegistry.cpp
    Source/UI/PedalLookAndFeel.cpp
    Source/UI/PedalComponent.cpp
    Source/UI/PedalPanels.cpp
    Source/UI/BoardComponent.cpp)

target_include_directories(PedalEmulator PRIVATE Source)

target_compile_definitions(PedalEmulator PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PedalEmulator
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Headless engine tests (no host needed)
juce_add_console_app(PedalTests PRODUCT_NAME "PedalTests")
target_compile_features(PedalTests PRIVATE cxx_std_20)
get_target_property(pedal_sources PedalEmulator SOURCES)
list(FILTER pedal_sources INCLUDE REGEX "^Source/")
target_sources(PedalTests PRIVATE Tests/EngineTests.cpp ${pedal_sources})
target_include_directories(PedalTests PRIVATE Source)
target_compile_definitions(PedalTests PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JucePlugin_Name="Pedal Emulator")
target_link_libraries(PedalTests
    PRIVATE
        juce::juce_audio_formats
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
