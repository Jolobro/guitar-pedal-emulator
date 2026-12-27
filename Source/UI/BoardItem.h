#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace pe
{
class BoardComponent;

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

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

protected:
    BoardComponent& board;

private:
    const int item, index;
};
} // namespace pe
