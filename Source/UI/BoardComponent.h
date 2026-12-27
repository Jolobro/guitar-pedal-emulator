#pragma once

#include "BoardItem.h"
#include "PedalCatalog.h"
#include "PedalComponent.h"

#include <map>

struct BoardRow;

namespace pe
{
class EmptyLoopTile;

/** Interface preferences (zoom, favourites, how the browser is sorted), remembered across sessions and
    projects; not saved in presets. One shared file object, so nothing overwrites another part's settings. */
juce::PropertiesFile& uiSettings();
/** For tests: keeps the preferences in this file instead. Only works before anything has read them. */
void keepUiSettingsIn (const juce::File&);

/** The "+ Add Pedal" tile at the end of the board: opens the browser. */
class AddPedalTile final : public juce::Button
{
public:
    AddPedalTile() : Button ("Add Pedal") {}
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
};

/** Over a pedal between the Splitter and the Mixer: says which path it's on, and a click moves it to the other. */
class PathTag final : public juce::Button
{
public:
    PathTag() : Button ("Path") {}
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;
    void setPath (bool b);
    bool isOnB() const { return onB; }

private:
    bool onB = false;
};

/** The pedalboard surface: lays everything out left to right, the way the signal flows, with the two paths
    of a split board drawn above and the cables of feedback loops below. Lives inside a Viewport so long boards can scroll. */
class BoardComponent final : public juce::Component
{
public:
    explicit BoardComponent (PedalProcessor&);
    ~BoardComponent() override;

    /** Recreates everything on the board from the processor's current row. */
    void rebuild();

    /** Width needed to show the whole board without scrolling. */
    int getRequiredWidth() const;
    /** Height needed to show the tallest pedal whole. */
    int getRequiredHeight() const;

    std::function<void()> onBrowse;                  // the "+ Add Pedal" tile was clicked
    std::function<void (int index)> onBrowseFor;     // an empty loop was clicked: a pedal is wanted at this place
    std::function<void (int index)> onSwapRequested; // "Swap for another pedal..." was chosen
    std::function<void (int index)> onZoomIn;        // this item was double-clicked, to see it closer

    void paint (juce::Graphics&) override;
    void resized() override;
    void childBoundsChanged (juce::Component*) override;

    // ---- things on the board (called by BoardItem)
    void beginDrag (BoardItem&, const juce::MouseEvent& boardEvent);
    void continueDrag (BoardItem&, const juce::MouseEvent& boardEvent);
    void endDrag (BoardItem&, const juce::MouseEvent& boardEvent);
    void showMenuFor (BoardItem&);

    // ---- a pedal coming in from the browser
    struct Drop
    {
        int index = -1;        // a place in the row; -1 = it can't go here
        bool replaces = false; // it takes the place of the pedal there, instead of going in front of it
        bool operator== (const Drop&) const = default;
    };
    /** Where a pedal (or splitterEntry) let go at this point would land. */
    Drop findDrop (int typeIndex, juce::Point<int> where) const;
    void showDrop (Drop);
    bool dropPedal (int typeIndex, Drop);
    /** Lights up the pedal the browser is choosing a replacement for; -1 = none. */
    void showSwapTarget (int index);
    /** Scrolls the board when a drag nears the edge of what's in view. */
    void scrollNear (juce::Point<int> where);

    const juce::OwnedArray<BoardItem>& getItems() const { return items; }

private:
    class Marker;

    void layout (BoardItem* dragging, int gapIndex, bool animate);
    int dropIndexFor (const BoardItem& dragging) const;
    /** A feedback loop as it's drawn: from its pedal to its RECEIVE, in which row of cables below (0 = the lowest). */
    struct Loop
    {
        BoardItem* from = nullptr;
        BoardItem* to = nullptr;
        std::vector<BoardItem*> inside;
        int lane = 0;
        juce::Colour colour;
        std::unique_ptr<EmptyLoopTile> empty; // stands in it while there's nothing inside
    };

    int routeHeight() const { return isSplit ? 50 : 0; }
    int loopHeight() const { return numLanes * laneHeight; }
    float laneY (int lane) const { return (float) getHeight() - ((float) lane + 0.5f) * (float) laneHeight; }
    BoardItem* find (int item) const;
    EmptyLoopTile* emptyLoopBefore (const BoardItem&) const;
    void findLoops (const BoardRow&);
    void placeTags();
    void paintRoute (juce::Graphics&) const;
    void paintMats (juce::Graphics&) const;
    void paintLoops (juce::Graphics&) const;

    static constexpr int spacing = 22;
    static constexpr int sidePad = 28;
    static constexpr int laneHeight = 32;

    PedalProcessor& processor;
    juce::OwnedArray<BoardItem> items;
    std::vector<std::pair<BoardItem*, std::unique_ptr<PathTag>>> tags;
    std::vector<Loop> loops;
    int numLanes = 0;
    AddPedalTile addTile;
    std::unique_ptr<Marker> marker; // over everything: where a pedal would land
    bool isSplit = false;
    std::map<int, juce::Rectangle<int>> shownAt; // by index in the row: where each item was last drawn

    BoardItem* dragging = nullptr;
    int dragOffsetX = 0;
    bool dragStarted = false;
};
} // namespace pe
