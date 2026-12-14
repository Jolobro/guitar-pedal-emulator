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
        toneLok,     // Ibanez Tone-Lok: a knurled silver cap sunk in a round well
        glossyDome,  // ZVEX Vexter: big glossy black dome, white line
        whiteScallop, // ZVEX hand-painted: white scalloped knob, black line
        ehx,          // Electro-Harmonix big box: black knurled knob, flat top, short white line
        bossBig,      // Boss compact: fluted black skirt, brushed warm-silver cap, white line on the skirt
        bossChecker,  // Boss compact small knob: black skirt with a checkered knurl, brushed cap
        jhs,          // JHS: yellow seven-lobed cap on a round yellow skirt, white line (a dot too on rotaries)
        smoothBlack   // EHX Nano: smooth matte black knob, soft bevel, white line to the edge
    };
    enum class SwitchStyle { bat, slide, slideHorizontal, batHorizontal /* mini toggle lying sideways */ };

    int width = 400, height = 376;
    /** Centre of every control in pixels, indexed like PedalInfo::knobs (footswitches too). */
    std::vector<juce::Point<float>> at;
    juce::Point<float> bypassAt;

    KnobStyle knobStyle = KnobStyle::lovetone;
    float knobDiameter = 42.0f;
    /** Optional per-control overrides, indexed like `at`; missing or zero entries use the defaults above. */
    std::vector<float> knobDiameters;
    std::vector<KnobStyle> knobStyles;
    float diameterOf (size_t i) const { return i < knobDiameters.size() && knobDiameters[i] > 0.0f ? knobDiameters[i] : knobDiameter; }
    KnobStyle styleOf (size_t i) const { return i < knobStyles.size() ? knobStyles[i] : knobStyle; }
    juce::Colour knobRing {}; // printed arc around each knob; transparent = none
    /** Pointer colour per control index (marshall knobs); missing entries are white. */
    std::vector<juce::Colour> pointerColours;

    /** Rotary selectors drawn as this panel's own knob, with no tick marks or caption (the art
        prints the positions): position i points rotaryFirstDeg + i * rotaryStepDeg clockwise from 12 o'clock. */
    bool rotaryAsKnob = false;
    float rotaryFirstDeg = 0.0f, rotaryStepDeg = 36.0f;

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
    bool ledAmber = false; // a yellow-amber bypass LED instead of red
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
