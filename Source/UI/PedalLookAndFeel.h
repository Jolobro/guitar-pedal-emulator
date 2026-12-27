#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace pe
{
namespace Palette
{
const juce::Colour background { 0xff17181a };
const juce::Colour topBar { 0xff232427 };
const juce::Colour topBarEdge { 0xff0d0d0e };
const juce::Colour rail { 0xff3a3c40 };
const juce::Colour railHighlight { 0xff55585e };
const juce::Colour text { 0xffe6e6e6 };
const juce::Colour dimText { 0xff9a9ca1 };
const juce::Colour accent { 0xfff0a020 };
const juce::Colour control { 0xff2f3034 };
const juce::Colour controlEdge { 0xff46484d };
} // namespace Palette

/** Draws knobs, buttons and menus in a Pedalboard-like style.
    Sliders with the property "masterKnob" = true get the larger silver knob, with an arc in "arcColour" (ARGB); "knobStyle" =
    "chicken" or "lovetone" picks those knobs, with "knobRing" (ARGB) for a printed scale. */
class PedalLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PedalLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float rotaryStartAngle, float rotaryEndAngle, juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool isMouseOverButton, bool isButtonDown) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    /** Sliders with knobStyle "fader": a slide pot's slot and cap (vertical linear sliders). */
    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos, float minSliderPos,
                           float maxSliderPos, juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override;
    /** A fader's travel starts and ends "faderIndent" px (half its cap) inside its component;
        "faderCap" (ARGB, 0 = black moulded cap) and "faderSlot" (false = the art draws it). */

    /** A black chicken-head pointer knob (rotary selectors, and every knob on some pedals).
        radius is the round base; the pointer reaches about 1.45x further. */
    /** The knobs copied from real pedals: "marshall", "silverSkirt", "chromeCap", "davies". */
    static void drawPanelKnob (juce::Graphics&, const juce::String& style, juce::Point<float> centre, float radius,
                               float angle, juce::Colour pointer, bool highlighted);
    static void drawChickenHead (juce::Graphics&, juce::Point<float> centre, float radius, float angle, bool highlighted);

    /** Lovetone's black knob with a white cap and pointer line; ring = printed scale arc (or transparent). */
    static void drawLovetoneKnob (juce::Graphics&, juce::Point<float> centre, float radius, float angle,
                                  juce::Colour ring, float startAngle, float endAngle);
};
} // namespace pe
