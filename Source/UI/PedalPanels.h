#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <map>
#include <optional>
#include <vector>

class PedalProcessor;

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
        bossBig,      // Boss compact: fluted black skirt, brushed cap (warm silver unless pointerColours tints it), white line on the skirt
        bossChecker,  // Boss compact small knob: black skirt with a checkered knurl, brushed cap
        jhs,          // JHS: yellow seven-lobed cap on a round yellow skirt, white line (a dot too on rotaries)
        jhsBlack,     // the same in black (PackRat, Bonsai), always with the dot
        smoothBlack,  // EHX Nano: smooth matte black knob, soft bevel, white line to the edge
        klon,         // Klon Centaur: oxblood bakelite knob, domed cap, a raised fin as the pointer
        chaseBliss,   // Chase Bliss: finely knurled silver-white skirt, white cap with a ring groove, a white ridge line
        chaseBlissBlack, // Chase Bliss: black knurled skirt, black spun cap, a coloured line from the centre to the edge (pointerColours)
        bossSmall,    // Boss compact, four in a row: black fluted skirt, smooth cap in its pointerColours colour
        bossLine,     // the same all in black, its line in its pointerColours colour
        bossOrange,   // Boss Waza Craft HM-2W: black knurled skirt, orange cap with a black line
        fender,       // Fender Hammertone: chrome skirt printed 1-10 (it turns), black knurled cap with an F
        fenderAmp,    // the same with its skirt printed 1-10 end to end, as on Fender amps (Shields Blender)
        trimmer,      // a small square trimpot with a slotted white rotor (internal trims)
        fader,        // a vertical slide pot: black cap with a white line, in a slot (EHX Micro Synth)
        spaceEcho,    // TKOG EQ-201 (Space Echo style): spun-chrome skirt, black knurled knob, silver top
        fairfield,    // Fairfield Circuitry: black bakelite, knurled skirt, a teardrop pointer past the edge
        fairfieldLine, // the same with a white line on the pointer (its big knobs)
        barGrip,      // a black round knob with a raised grip bar across it and a white line (Fulltone OCD)
        moog,         // Moogerfooger: black fluted skirt with a white pointer, spun-aluminium cap
        mantic,       // Mantic Flex: scalloped glossy knob in its pointerColours colour, aluminium top, white line
        ssbsWhite,    // Smallsound/Bigsound Mini: white fluted knob, spun-aluminium cone top, black rim notch
        mxr,          // MXR: glossy black knob with eight scooped sides, a white line on its flat top
        eae,          // Electronic Audio Experiments: glossy black ribbed knob, spun-aluminium top, a white line and dot on its side
        wideTop,      // Death By Audio Fuzz War: a glossy black scalloped rim round a wide spun-aluminium top, white line
        clearBody,    // Death By Audio Space Bender: a see-through scalloped body, spun-aluminium top, black line
        flatRibbed,   // Hughes & Kettner Tube Factor: a ribbed knob in its pointerColours colour (dark), flat top, white line near the edge
        flatTop,      // Death By Audio Rooms: a black ribbed barrel, flat aluminium top with a black line from its middle
        faderAcross   // a horizontal slide pot: a glossy bead in its pointerColours colour (the art draws the slot)
    };
    enum class SwitchStyle { bat, slide, slideHorizontal, batHorizontal /* mini toggle lying sideways */, rocker /* wide paddle in rockerColour, right = on */,
                             dip /* one of a block of tiny sliders, up = on; the art draws the block */ };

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
    /** Fader controls: how far the cap travels (px), centred on the control's point; the cap is
        diameterOf() wide. 0 at the bottom, 1 at the top. */
    float faderTravel = 100.0f;
    /** The fader cap's height; faderCap transparent = a black moulded cap with a white line,
        otherwise a plain rounded pill in that colour. faderSlot false: the art draws the slots. */
    float faderCapHeight = 16.0f;
    juce::Colour faderCap {};
    bool faderSlot = true;
    /** Horizontal faders (faderAcross) that go up to the left instead of to the right, by control index. */
    std::vector<int> backwards;
    /** Pointer colour per control index (marshall knobs); missing entries are white. */
    std::vector<juce::Colour> pointerColours;

    /** Rotary selectors drawn as this panel's own knob, with no tick marks or caption (the art
        prints the positions): position i points rotaryFirstDeg + i * rotaryStepDeg clockwise from 12 o'clock.
        A negative step = positions printed counter-clockwise. */
    bool rotaryAsKnob = false;
    float rotaryFirstDeg = 0.0f, rotaryStepDeg = 36.0f;
    /** Index of a selector drawn as a row of push buttons with a light each (DC-2), buttonGap apart. */
    int buttonRowControl = -1;
    float buttonGap = 46.0f;
    bool buttonRowStomps = false; // as stomp switches instead (the art or `live` draws their lights)
    /** Optional per-control { first, step } degrees, for panels whose selectors differ. */
    std::map<int, std::pair<float, float>> rotaryAngles;

    SwitchStyle switchStyle = SwitchStyle::bat;
    juce::Colour switchText { 0x8cffffff }; // the ON/OFF beside bat switches
    juce::Colour switchSleeve {};           // a plastic sleeve over the lever of two-way bat switches; transparent = bare metal
    /** False when the art prints three-way switches' positions itself: the switch then draws only
        its lever, centred on its point. */
    bool switchPositionNames = true;
    /** Three-way toggles whose lever moves left / middle / right (value 0 / 0.5 / 1) instead of up and down. */
    bool switchLeversHorizontal = false;
    juce::Colour rockerColour { 0xffb02020 };
    /** Clickable (and drawn) area of two-way switches. */
    juce::Point<float> switchSize { 56.0f, 50.0f };
    bool switchOnLeft = false; // horizontal slides: "on" is the left position

    /** When set, the whole treadle is the bypass switch (Ibanez Tone-Lok): no round stomp switch. */
    std::optional<juce::Rectangle<float>> treadle;

    /** Index of a control drawn as a rocking expression treadle filling expressionArea (Whammy):
        drag up for toe down, double-click for toe up. -1 = none. */
    int expressionControl = -1;
    juce::Rectangle<float> expressionArea;
    juce::Colour expressionPlate {}; // the inset plate down the treadle; transparent = none
    juce::String expressionLogo;     // printed down the plate
    bool expressionRibs = false;     // ribbed rubber across the whole treadle (Cry Baby)

    /** Optional: drawn over the art and under the controls from every control's current 0..1 value
        (LEDs that follow a selector, say); repainted whenever a control moves. */
    std::function<void (juce::Graphics&, const std::vector<float>& values)> live;

    /** Enclosure outline in component pixels; empty = rounded rectangle. */
    juce::Path outline;
    bool screws = true;
    /** The bypass LED: shown above the footswitch unless ledAt is set; ledCaption prints "ON". */
    bool showLed = true, ledCaption = true;
    bool ledAmber = false; // a yellow-amber bypass LED instead of red
    juce::Colour ledColour {}; // any other lit colour for the bypass LED (transparent = red / amber above)
    std::optional<juce::Point<float>> ledAt;
    /** How far above each extra footswitch its LED sits. */
    float footswitchLedRise = 36.0f;
    bool footswitchLeds = true; // false when lamps stand in for them
    juce::Colour footswitchLedColour {}; // their lit colour; transparent = amber
    juce::Colour footswitchLedOffColour {}; // two-colour LEDs: lit in this colour when off (transparent = dark)
    bool printFootswitchLabels = true;   // false when the art prints the extra footswitches' names

    /** Lamps that follow the sound: `index` is what Pedal::light() is asked for. A level lamp
        takes volts and goes off / green / yellow / red; the others glow `lit` (red) with a 0..1 value. */
    struct Lamp { juce::Point<float> at; int index = 0; bool isLevel = false; juce::Colour lit { 0xffff4022 }; juce::String tip {}; /* shown on hover */ };
    std::vector<Lamp> lamps;
    /** Switches drawn as round light-up push buttons: a click turns them off / on; a three-way one
        also changes between half (halfLit) and full (lit) when held down. */
    struct LitButton { int index = 0; juce::Colour lit { 0xff5dff62 }, halfLit { 0xffffb020 }; };
    std::vector<LitButton> litButtons;
    float litButtonSize = 24.0f;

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

    /** When set, this component fills the panel and holds every control and light itself (The
        Autopilot): only size, outline and shadow are used from the rest of the design. */
    std::function<std::unique_ptr<juce::Component> (PedalProcessor&, int slot)> face;
};

/** The panel design for a pedal id, or nullptr to use the automatic layout. */
const PanelDesign* findPanelDesign (const juce::String& pedalId);
} // namespace pe
