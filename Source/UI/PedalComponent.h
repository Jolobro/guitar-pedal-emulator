#pragma once

#include "Pedals/Pedal.h"

#include <juce_audio_processors/juce_audio_processors.h>

class PedalProcessor;

namespace pe
{
class BoardComponent;
struct PanelDesign;

/** The round metal stomp switch. Toggled on = pedal bypassed. */
class Footswitch final : public juce::Button
{
public:
    explicit Footswitch (const juce::String& name = "Bypass") : Button (name) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
};

/** A mini toggle switch (bat lever) for on/off pedal controls. */
class ToggleSwitch final : public juce::Button
{
public:
    ToggleSwitch() : Button ("Switch") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
};

/** A three-position mini toggle (lever down / centre / up) bound to a 0..1 parameter:
    down = 0, centre = 0.5, up = 1. Click the top half to move up, the bottom half to move down. */
class ThreeWaySwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ThreeWaySwitch (juce::RangedAudioParameter&, std::array<juce::String, 3> names);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    int position() const { return value < 0.25f ? 0 : (value < 0.75f ? 1 : 2); }

    std::array<juce::String, 3> names;
    float value = 0.0f;
    juce::ParameterAttachment attachment;
};

/** A Lovetone-style rotary selector: a pointer knob with a tick for each position and the
    current position's name under it. Click the right half (or scroll up) for the next
    position, the left half (or scroll down) for the previous one. */
class RotarySwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    RotarySwitch (juce::RangedAudioParameter&, std::vector<juce::String> names, juce::Colour textColour);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

private:
    int count() const { return (int) names.size(); }
    int position() const { return rotaryIndex (value, count()); }
    void step (int delta);

    std::vector<juce::String> names;
    juce::Colour ink;
    float value = 0.0f;
    float wheelAccumulator = 0.0f;
    juce::ParameterAttachment attachment;
};

/** One pedal on the board: knobs, LED, name, stomp switch and a remove button.
    Dragging its body moves it along the chain. */
class PedalComponent final : public juce::Component
{
public:
    PedalComponent (PedalProcessor&, BoardComponent&, int slot, int chainIndex);
    ~PedalComponent() override;

    static int widthFor (int numKnobs, int numFootswitches = 1);
    static int heightFor (int numKnobs);

    int getChainIndex() const { return chainIndex; }
    int getSlot() const { return slot; }

    void paint (juce::Graphics&) override;
    void resized() override;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        std::unique_ptr<ToggleSwitch> toggle; // set instead of the slider for switch controls
        std::unique_ptr<juce::ButtonParameterAttachment> toggleAttachment;
        std::unique_ptr<ThreeWaySwitch> threeWay;
        std::unique_ptr<RotarySwitch> rotary;
        juce::String label;
        int index = 0; // into PedalInfo::knobs
    };

    /** An extra stomp switch for a pedal control (e.g. Tube Factor's FACTOR). */
    struct ExtraFootswitch
    {
        Footswitch button;
        std::unique_ptr<juce::ButtonParameterAttachment> attachment;
        juce::String label;
        int index = 0; // into PedalInfo::knobs
    };

    int knobsPerRow() const;
    float footswitchCentreX (int index) const; // 0 = bypass, then the extras
    juce::Rectangle<float> extraLedBounds (int index) const;
    juce::Rectangle<int> knobArea (int index) const;
    juce::Rectangle<float> ledBounds() const;
    juce::Rectangle<float> nameBounds() const;

    // Hand-laid-out panels (PanelDesign)
    juce::Point<float> designCentre (int knobIndex) const;
    juce::Rectangle<float> designLed (juce::Point<float> footswitchCentre) const;
    void layoutDesign();
    void paintDesign (juce::Graphics&);
    void paintLed (juce::Graphics&, juce::Rectangle<float>, bool on, bool amber) const;

    PedalProcessor& processor;
    BoardComponent& board;
    const int slot, chainIndex;
    const PedalInfo& info;
    const PanelDesign* design = nullptr;

    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<ExtraFootswitch>> extraFootswitches;
    Footswitch footswitch;
    std::unique_ptr<juce::ButtonParameterAttachment> footswitchAttachment;
    juce::TextButton removeButton { juce::String::fromUTF8 ("\xc3\x97") }; // multiplication sign

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalComponent)
};
} // namespace pe
