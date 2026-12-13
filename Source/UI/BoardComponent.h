#pragma once

#include "PedalComponent.h"

namespace pe
{
/** The "+ Add Pedal" tile at the end of the chain. */
class AddPedalTile final : public juce::Button
{
public:
    AddPedalTile() : Button ("Add Pedal") {}
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
};

/** The pedalboard surface: lays pedals out left to right (signal flows left to right)
    and handles drag-to-reorder. Lives inside a Viewport so long chains can scroll. */
class BoardComponent final : public juce::Component
{
public:
    explicit BoardComponent (PedalProcessor&);

    /** Recreates the pedal components from the processor's current chain. */
    void rebuild();

    /** Width needed to show every pedal without scrolling. */
    int getRequiredWidth() const;

    void paint (juce::Graphics&) override;
    void resized() override;

    void beginDrag (PedalComponent&, const juce::MouseEvent& boardEvent);
    void continueDrag (PedalComponent&, const juce::MouseEvent& boardEvent);
    void endDrag (PedalComponent&, const juce::MouseEvent& boardEvent);

private:
    void layout (PedalComponent* dragging, int gapIndex, bool animate);
    int dropIndexFor (const PedalComponent& dragging) const;
    void showAddMenu();

    static constexpr int spacing = 22;
    static constexpr int sidePad = 28;

    PedalProcessor& processor;
    juce::OwnedArray<PedalComponent> pedals;
    AddPedalTile addTile;

    PedalComponent* dragging = nullptr;
    int dragOffsetX = 0;
    bool dragStarted = false;
};
} // namespace pe
