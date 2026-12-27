#pragma once

#include "BoardItem.h"
#include "ModulationView.h"
#include "PanelPicture.h"
#include "Pedals/Pedal.h"

#include <juce_audio_processors/juce_audio_processors.h>

class PedalProcessor;

namespace pe
{
struct PanelDesign;

/** The round metal stomp switch. Toggled on = pedal bypassed. */
class Footswitch final : public juce::Button
{
public:
    explicit Footswitch (const juce::String& name = "Bypass") : Button (name) { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
    void mouseDown (const juce::MouseEvent& e) override { if (! openedModMenu (*this, e)) Button::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Button::mouseUp (e); }
};

/** A mini toggle switch (bat lever) for on/off pedal controls. */
class ToggleSwitch final : public juce::Button
{
public:
    ToggleSwitch() : Button ("Switch") { setClickingTogglesState (true); }
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
    void mouseDown (const juce::MouseEvent& e) override { if (! openedModMenu (*this, e)) Button::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! e.mods.isPopupMenu()) Button::mouseUp (e); }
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
    current position's name under it. Click the right half for the next position, the left half for the
    previous one (or scroll with the command key held: the wheel alone zooms the board). */
class RotarySwitch final : public juce::Component, public juce::SettableTooltipClient
{
public:
    RotarySwitch (juce::RangedAudioParameter&, std::vector<juce::String> names, juce::Colour textColour);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    juce::String getTooltip() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    int count() const { return (int) names.size(); }

private:
    int position() const { return rotaryIndex (value, count()); }
    void step (int delta);

    std::vector<juce::String> names;
    juce::Colour ink;
    float value = 0.0f;
    float wheelAccumulator = 0.0f;
    juce::ParameterAttachment attachment;
};

/** An expression treadle (Whammy) bound to a 0..1 parameter: drag up to rock it toe down,
    drag down for toe up, scroll with the command key held to nudge, double-click to return it toe up. */
class ExpressionTreadle final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ExpressionTreadle (juce::RangedAudioParameter&, juce::Colour plate, juce::String logo);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    /** Where the mark for a value (0..1) stands on the travel scale of a treadle with these bounds. */
    static float heightAt (float v, juce::Rectangle<float> bounds)
    {
        const auto b = bounds.reduced (1.0f);
        return b.getY() + b.getHeight() * (0.88f - 0.76f * v);
    }

private:
    juce::Colour plate;
    juce::String logo;
    float value = 0.0f, dragStart = 0.0f;
    bool isMenu = false;
    juce::ParameterAttachment attachment;
};

/** A round push button that lights up in its own colour (PanelDesign::LitButton). */
class LitPushButton final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    LitPushButton (juce::RangedAudioParameter&, bool hasHalf, juce::Colour lit, juce::Colour halfLit);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    juce::String getTooltip() override;

private:
    void timerCallback() override;
    void set (float);

    juce::RangedAudioParameter& param;
    const bool hasHalf;
    const juce::Colour lit, halfLit;
    float value = 0.0f, lastOn = 1.0f;
    bool wasHeld = false;
    juce::ParameterAttachment attachment;
};

/** An invisible patch over a light that explains it; dragging it still moves the pedal. */
class LightTip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit LightTip (const juce::String& text) { setTooltip (text); }
    void mouseDown (const juce::MouseEvent& e) override { if (auto* p = getParentComponent()) p->mouseDown (e.getEventRelativeTo (p)); }
    void mouseDrag (const juce::MouseEvent& e) override { if (auto* p = getParentComponent()) p->mouseDrag (e.getEventRelativeTo (p)); }
    void mouseUp (const juce::MouseEvent& e) override { if (auto* p = getParentComponent()) p->mouseUp (e.getEventRelativeTo (p)); }
};

/** Paints a PanelDesign's live layer from the current value of every control of the pedal. */
class LivePanelLayer final : public juce::Component
{
public:
    LivePanelLayer (std::vector<juce::RangedAudioParameter*>, std::function<void (juce::Graphics&, const std::vector<float>&)>);
    void paint (juce::Graphics&) override;

private:
    std::vector<float> values;
    std::function<void (juce::Graphics&, const std::vector<float>&)> draw;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> attachments;
};

/** Draws a PanelDesign's lamps from what the running pedal reports, about 30 times a second. */
class PanelLamps final : public juce::Component, private juce::Timer
{
public:
    PanelLamps (const PedalProcessor&, int slot, const PanelDesign&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    const PedalProcessor& processor;
    const int slot;
    const PanelDesign& design;
    std::vector<int> shown; // brightness 0..32, or 100 + colour for level lamps
};

/** One pedal on the board: knobs, LED, name, stomp switch and a remove button.
    Dragging its body moves it along the chain. */
class PedalComponent final : public BoardItem
{
public:
    PedalComponent (PedalProcessor&, BoardComponent&, int slot, int index);
    ~PedalComponent() override;

    static int widthFor (int numKnobs, int numFootswitches = 1);
    static int heightFor (int numKnobs);

    int getSlot() const { return slot; }
    /** Just the panel, without the remove button: for pictures. */
    void hideButtons() { removeButton.setVisible (false); }

    void resized() override;
    /** Linear sliders (faders) take their thumb indent from the LookAndFeel, but a Slider with no
        text box doesn't redo its layout when that changes (or when it joins the editor): do it for them. */
    void lookAndFeelChanged() override;
    void parentHierarchyChanged() override { lookAndFeelChanged(); }

private:
    /** A slider that can run the other way round. */
    struct PanelSlider final : BoardSlider
    {
        using BoardSlider::BoardSlider;
        bool backwards = false;
        double proportionOfLengthToValue (double p) override { return juce::Slider::proportionOfLengthToValue (backwards ? 1.0 - p : p); }
        double valueToProportionOfLength (double v) override { const auto p = juce::Slider::valueToProportionOfLength (v); return backwards ? 1.0 - p : p; }
    };

    struct Knob
    {
        PanelSlider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
        std::unique_ptr<ToggleSwitch> toggle; // set instead of the slider for switch controls
        std::unique_ptr<juce::ButtonParameterAttachment> toggleAttachment;
        std::unique_ptr<ThreeWaySwitch> threeWay;
        std::unique_ptr<RotarySwitch> rotary;
        std::unique_ptr<ExpressionTreadle> treadle;
        std::unique_ptr<LitPushButton> lit;
        juce::String label;
        int index = 0; // into PedalInfo::knobs
    };

    /** An extra stomp switch for a pedal control (e.g. Tube Factor's FACTOR). */
    struct ExtraFootswitch
    {
        Footswitch button;
        std::unique_ptr<juce::ButtonParameterAttachment> attachment;
        std::unique_ptr<juce::ParameterAttachment> momentary; // press-and-hold switches instead of attachment
        bool down = false;
        bool held = false;   // hasHold switches: the current press has become a hold
        int pressCount = 0;  // hasHold switches: which press a pending hold timer belongs to
        float value = 0.0f;  // hasHold switches: the parameter's current value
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
    void paintPanel (juce::Graphics&);
    void paintDesign (juce::Graphics&);
    void refreshLed (const ExtraFootswitch&);
    void paintLed (juce::Graphics&, juce::Rectangle<float>, bool on, bool amber, juce::Colour custom = {}) const;

    PedalProcessor& processor;
    const int slot;
    const PedalInfo& info;
    const PanelDesign* design = nullptr;

    std::unique_ptr<PanelPicture> panel;       // under everything: all that stands still
    std::unique_ptr<juce::Component> face;     // PanelDesign::face: replaces every control below
    std::unique_ptr<LivePanelLayer> liveLayer; // under the controls
    std::unique_ptr<PanelLamps> lampLayer;     // over them
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<ExtraFootswitch>> extraFootswitches;
    std::vector<std::pair<std::unique_ptr<LightTip>, juce::Point<float>>> lightTips;
    Footswitch footswitch;
    std::unique_ptr<juce::ButtonParameterAttachment> footswitchAttachment;
    juce::TextButton removeButton { juce::String::fromUTF8 ("\xc3\x97") }; // multiplication sign

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalComponent)
};
} // namespace pe
