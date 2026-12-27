#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace pe
{
class BoardComponent;
class ModulationView;

/** Anything standing on the board: a pedal, the Splitter or the Mixer. Dragging its body moves it along
    the row; a right-click opens its menu. */
class BoardItem : public juce::Component
{
public:
    BoardItem (BoardComponent& b, int itemCode, int indexInRow) : board (b), item (itemCode), index (indexInRow) {}

    /** What it is: a slot number, BoardRow::splitter or BoardRow::mixer. */
    int getItem() const { return item; }
    /** Its place in the row. */
    int getIndex() const { return index; }
    /** Once its controls are there: shows on them what the LFOs and the envelope follower move. */
    void showModulation (ModulationView&);

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

protected:
    BoardComponent& board;

private:
    const int item, index;
    bool panning = false;
    std::vector<std::unique_ptr<juce::Component>> modSpots; // over its controls
};
} // namespace pe
