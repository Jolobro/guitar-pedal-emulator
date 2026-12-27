#pragma once

#include "PedalCatalog.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <map>

namespace pe
{
/** Small pictures of every pedal, drawn from the real panels the first time they're needed and shared by
    every open plugin window. */
class PedalPictures
{
public:
    PedalPictures();
    ~PedalPictures();

    /** The picture of a pedal type (or splitterEntry), or null if it hasn't been drawn yet. */
    const juce::Image* find (int typeIndex) const;
    /** Draws it now, which takes a few milliseconds. The Autopilot comes ready-made (Source/Art/autopilot_picture.png):
        its panel is made of large images that would all have to be unpacked, some 70 MB, for one small picture. */
    const juce::Image& draw (int typeIndex);
    /** Draws a picture from the panel itself, ready-made or not. `PedalTests --autopilot-picture` uses it to
        remake the file when the Autopilot's artwork changes. */
    juce::Image drawFromPanel (int typeIndex);

    /** Pictures fit in this box; they're drawn at twice the size for sharp screens. */
    static constexpr int boxWidth = 146, boxHeight = 112;

private:
    struct Studio;
    std::unique_ptr<Studio> studio; // a hidden board the pedals pose on
    std::map<int, juce::Image> pictures;
};

/** The panel beside the board to pick pedals from: drag a picture onto the board, or onto a pedal to swap
    it, or double-click it to add it at the end. */
class PedalBrowser final : public juce::Component
{
public:
    PedalBrowser();
    ~PedalBrowser() override;

    std::function<void (int typeIndex)> onPick;                                // double-clicked, or a single click while swapping
    std::function<void (int typeIndex, const juce::MouseEvent&)> onDrag;       // its picture is being dragged
    std::function<void (int typeIndex, const juce::MouseEvent&)> onDragEnd;    // and was let go
    std::function<void()> onClose;
    std::function<void()> onSwapCancelled;

    /** While choosing a replacement for a pedal, one click picks it. An empty name goes back to adding. */
    void setSwapping (const juce::String& pedalName);
    /** The same for anything else that takes one click, with what to say about it. */
    void setChoosing (const juce::String& what);
    bool isSwapping() const { return swapping.isNotEmpty(); }
    /** Says something at the top of the panel for a few seconds. */
    void showNote (const juce::String&);
    /** The Splitter is offered only while the board isn't split already. */
    void setSplitterAvailable (bool);

    /** Pedal types listed now, in order (a favourite is listed twice when nothing is filtered). */
    std::vector<int> getListed() const;
    void setSearch (const juce::String&);
    void setFavourite (int typeIndex, bool);
    static bool isFavourite (int typeIndex);

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int width = 344;

private:
    class Grid;
    void refresh();
    void fillFilter();

    juce::Label title, swapLabel;
    juce::TextButton closeButton { juce::String::fromUTF8 ("\xc3\x97") }, cancelButton { "Cancel" };
    juce::TextEditor search;
    juce::ComboBox filter, grouping;
    juce::Viewport viewport;
    std::unique_ptr<Grid> grid;
    juce::String swapping;
    bool splitterAvailable = true;
};
} // namespace pe
