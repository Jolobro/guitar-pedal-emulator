#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <optional>
#include <vector>

namespace pe
{
/** A hand-laid-out front panel copied from a real pedal: where each control sits, how the
    knobs look and the printed artwork. Pedals without one get the automatic grid layout. */
struct PanelDesign
{
    enum class KnobStyle
    {
        lovetone,    // black knurled skirt, white cap
        chickenHead,
        marshall,    // tall black ribbed knob, coloured pointer line (pointerColours)
        silverSkirt, // scalloped black skirt, brushed silver top (Bixonic)
        chromeCap,   // black fluted cone with a chrome top and a black line (Sola Sound)
        davies,      // small black fluted knob with a white line (Roger Mayer rockets)
        toneLok      // Ibanez Tone-Lok: a knurled silver cap sunk in a round well
    };
    enum class SwitchStyle { bat, slide, slideHorizontal };

    int width = 400, height = 376;
    /** Centre of every control in pixels, indexed like PedalInfo::knobs (footswitches too). */
    std::vector<juce::Point<float>> at;
    juce::Point<float> bypassAt;

    KnobStyle knobStyle = KnobStyle::lovetone;
    float knobDiameter = 42.0f;
    juce::Colour knobRing {}; // printed arc around each knob; transparent = none
    /** Pointer colour per control index (marshall knobs); missing entries are white. */
    std::vector<juce::Colour> pointerColours;

    SwitchStyle switchStyle = SwitchStyle::bat;
    juce::Colour switchText { 0x8cffffff }; // the ON/OFF beside bat switches
    bool switchOnLeft = false; // horizontal slides: "on" is the left position

    /** When set, the whole treadle is the bypass switch (Ibanez Tone-Lok): no round stomp switch. */
    std::optional<juce::Rectangle<float>> treadle;

    /** Enclosure outline in component pixels; empty = rounded rectangle. */
    juce::Path outline;
    bool screws = true;
    /** The bypass LED: shown above the footswitch unless ledAt is set; ledCaption prints "ON". */
    bool showLed = true, ledCaption = true;
    std::optional<juce::Point<float>> ledAt;
    /** False when the art prints the knob names itself (switch names are always printed). */
    bool printKnobLabels = true;
    bool printSwitchLabels = true;
    int jacks = 0; // jacks along the top edge (decoration)
    /** Coloured strip with the top-row knob names printed on it; transparent = no strip. */
    juce::Colour strip {};
    juce::Colour stripText {};
    float stripY = 50.0f, stripHeight = 17.0f;

    juce::Colour labelColour { 0xfff4f0e6 }; // control names printed on the enclosure
    /** Optional: label colour at a point, for panels whose artwork has light and dark areas. */
    std::function<juce::Colour (juce::Point<float>)> inkAt;

    /** Prints the enclosure artwork, including the pedal's name, under the controls. */
    std::function<void (juce::Graphics&, juce::Rectangle<float> body)> art;
};

/** The panel design for a pedal id, or nullptr to use the automatic layout. */
const PanelDesign* findPanelDesign (const juce::String& pedalId);
} // namespace pe
