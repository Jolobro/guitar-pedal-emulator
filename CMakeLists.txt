cmake_minimum_required(VERSION 3.22)

# Windows: build Microsoft's C++ runtime in, so nobody has to install it. (Must come before project().)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(PedalEmulator VERSION 0.1.0)

# An Audio Unit on the Mac, a VST3 on Windows, which has no Audio Units.
if(APPLE)
    set(PLUGIN_FORMATS AU Standalone)
    set(INSTALL_PLUGIN TRUE)  # copies the built .component into ~/Library/Audio/Plug-Ins/Components
else()
    set(PLUGIN_FORMATS VST3 Standalone)
    set(INSTALL_PLUGIN FALSE) # the VST3 folder there needs administrator rights
endif()

if(MSVC)
    # M_PI; the sources are UTF-8; the files with many pedals in them make very large object files
    add_compile_definitions(_USE_MATH_DEFINES)
    add_compile_options(/utf-8 /bigobj)
endif()

# JUCE lives in ./JUCE (git submodule)
add_subdirectory(JUCE)

juce_add_plugin(PedalEmulator
    COMPANY_NAME "Jonah Audio"
    BUNDLE_ID "com.jonahaudio.pedalemulator"
    PLUGIN_MANUFACTURER_CODE Jnah
    PLUGIN_CODE Pdem
    FORMATS ${PLUGIN_FORMATS}
    PRODUCT_NAME "Pedal Emulator"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD ${INSTALL_PLUGIN})

target_compile_features(PedalEmulator PRIVATE cxx_std_20)

target_sources(PedalEmulator PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PresetManager.cpp
    Source/Pedals/PedalRegistry.cpp
    Source/UI/PedalLookAndFeel.cpp
    Source/UI/PedalComponent.cpp
    Source/UI/PedalPanels.cpp
    Source/UI/AutopilotFace.cpp
    Source/UI/DeadReckoningFace.cpp
    Source/UI/DewPointFace.cpp
    Source/UI/SayAgainFace.cpp
    Source/UI/GliderFuzzFace.cpp
    Source/UI/SkywaveFace.cpp
    Source/UI/LivingFace.cpp
    Source/UI/ThinIceFace.cpp
    Source/UI/MurmurationFace.cpp
    Source/UI/TwelveClocksFace.cpp
    Source/UI/AllClearFace.cpp
    Source/UI/FaultLineFace.cpp
    Source/UI/PorchLightFace.cpp
    Source/UI/HeliopauseFace.cpp
    Source/UI/WaxAndWaneFace.cpp
    Source/UI/BoardComponent.cpp
    Source/UI/LevelMeter.cpp
    Source/UI/ModStrip.cpp
    Source/UI/ModulationView.cpp
    Source/UI/PanelFonts.cpp
    Source/UI/PedalBrowser.cpp
    Source/UI/PedalCatalog.cpp
    Source/UI/RoutingTiles.cpp)

target_include_directories(PedalEmulator PRIVATE Source)

# Panel artwork (The Autopilot's drawing, remade by Tools/AutopilotArt/render.sh; Dew Point's pictures, by Tools/DewPoint/render.sh; the names of
# Jonah Audio's own pedals, by names.sh in Tools/Originals, Originals2 and Originals3)
juce_add_binary_data(PanelArt SOURCES
    Source/Art/autopilot_base.jpg
    Source/Art/autopilot_lit.jpg
    Source/Art/autopilot_door.png
    Source/Art/autopilot_knobs.png
    Source/Art/autopilot_glyphs.png
    Source/Art/autopilot_picture.png
    Source/Art/reckoning_field0.jpg
    Source/Art/reckoning_field1.jpg
    Source/Art/reckoning_field2.jpg
    Source/Art/reckoning_field3.jpg
    Source/Art/reckoning_hallway0.jpg
    Source/Art/reckoning_hallway1.jpg
    Source/Art/reckoning_hallway2.jpg
    Source/Art/reckoning_hallway3.jpg
    Source/Art/reckoning_pool0.jpg
    Source/Art/reckoning_pool1.jpg
    Source/Art/reckoning_pool2.jpg
    Source/Art/reckoning_pool3.jpg
    Source/Art/reckoning_mall0.jpg
    Source/Art/reckoning_mall1.jpg
    Source/Art/reckoning_mall2.jpg
    Source/Art/reckoning_mall3.jpg
    Source/Art/sayagain_gate.jpg
    Source/Art/dewpoint_base.jpg
    Source/Art/dewpoint_deep.jpg
    Source/Art/dewpoint_gloomy.jpg
    Source/Art/dewpoint_sprites.png
    Source/Art/name_thinice.png
    Source/Art/name_murmuration.png
    Source/Art/name_twelveclocks.png
    Source/Art/name_allclear.png
    Source/Art/name_faultline.png
    Source/Art/name_porchlight.png
    Source/Art/name_heliopause.png
    Source/Art/name_waxandwane.png)

target_compile_definitions(PedalEmulator PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PedalEmulator
    PRIVATE
        PanelArt
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
if(NOT MSVC) # there it mostly makes the build slower
    target_link_libraries(PedalEmulator PUBLIC juce::juce_recommended_lto_flags)
endif()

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
        PanelArt
        juce::juce_audio_formats
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
if(MSVC) # the tests keep whole pedals and plugins on the stack, which is 8 MB on the Mac but 1 MB there
    target_link_options(PedalTests PRIVATE /STACK:8388608)
endif()

# "ctest --test-dir build -C Release -j 10" runs everything, in parts side by side
enable_testing()
set(TEST_PARTS 20)
math(EXPR last_part "${TEST_PARTS} - 1")
foreach(part RANGE ${last_part})
    add_test(NAME part${part} COMMAND PedalTests --part=${part}/${TEST_PARTS})
endforeach()
