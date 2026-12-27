#pragma once

#include "BoardItem.h"
#include "PedalComponent.h"

namespace pe
{
/** The colours of the two paths between the Splitter and the Mixer. */
const juce::Colour pathColourA { 0xfff0a020 }, pathColourB { 0xff4db2ff };

/** The colour of a feedback loop's cable: the first on the board, the second. */
inline juce::Colour loopColour (int which) { return juce::Colour (which == 0 ? 0xfff0288f : 0xffa06af0); }

/** What the Splitter and the Mixer share: a dark box, their knobs and a remove button (which takes both away). */
class RoutingTile : public BoardItem
{
public:
    RoutingTile (PedalProcessor&, BoardComponent&, int item, int index);

    void resized() override;
    /** Without the remove button: for pictures. */
    void hideButtons() { removeButton.setVisible (false); }

    static constexpr int splitterWidth = 142, mixerWidth = 190, height = 300;

protected:
    struct Dial
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };
    void setUp (Dial&, int control, juce::Colour pointer, const juce::String& help);
    void setUp (ToggleSwitch&, std::unique_ptr<juce::ButtonParameterAttachment>&, int control, const juce::String& off, const juce::String& on, const juce::String& help);
    void paintBox (juce::Graphics&, const juce::String& name) const;
    static void label (juce::Graphics&, const juce::String&, juce::Point<float> centre, juce::Colour, float size = 11.5f, float width = 90.0f);

    PedalProcessor& processor;

private:
    juce::TextButton removeButton { juce::String::fromUTF8 ("\xc3\x97") };
};

/** Makes two paths of the signal: all of it on both, or the lows on A and the highs on B. */
class SplitterTile final : public RoutingTile
{
public:
    SplitterTile (PedalProcessor&, BoardComponent&, int index);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    bool isCrossover() const { return mode.getToggleState(); }

    Dial frequency;
    ToggleSwitch mode;
    std::unique_ptr<juce::ButtonParameterAttachment> modeAttachment;
};

/** Where a feedback loop ends: the RECEIVE jack of a pedal with a loop. Everything between that pedal and this is in the
    loop; dragging it along the row takes more in, or lets some out. */
class ReceiveTile final : public BoardItem, public juce::SettableTooltipClient
{
public:
    ReceiveTile (PedalProcessor&, BoardComponent&, int item, int index, juce::Colour cable);
    void paint (juce::Graphics&) override;

    static constexpr int width = 62, height = 300;

private:
    const juce::Colour colour;
};

/** Stands in a loop with nothing in it, to show where pedals go. A click opens the browser for it. */
class EmptyLoopTile final : public juce::Button
{
public:
    explicit EmptyLoopTile (juce::Colour);
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

    static constexpr int width = 116, height = 300;

private:
    const juce::Colour colour;
};

/** Blends the two paths back into one. */
class MixerTile final : public RoutingTile
{
public:
    MixerTile (PedalProcessor&, BoardComponent&, int index);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    Dial blend, panA, panB;
    ToggleSwitch flip;
    std::unique_ptr<juce::ButtonParameterAttachment> flipAttachment;
};
} // namespace pe
