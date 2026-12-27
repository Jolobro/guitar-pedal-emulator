#pragma once

#include "BoardItem.h"
#include "ModulationView.h"
#include "PanelPicture.h"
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

/** Tells scrolling that zooms the board (up and down) from scrolling that moves it (sideways, or any way with the option
    key held). On a trackpad no movement is quite straight, so one gesture does one or the other from beginning to end. */
class ScrollGesture
{
public:
    enum Kind { undecided, zooming, moving };
    Kind next (const juce::MouseEvent&, const juce::MouseWheelDetails&);
    /** How many times larger one event of a zooming gesture makes the board. */
    static float zoomFactor (const juce::MouseWheelDetails&);
    /** How far one event of a moving gesture moves it, in points on the screen. */
    static juce::Point<float> distance (const juce::MouseEvent&, const juce::MouseWheelDetails&);

private:
    juce::Time last;
    juce::Point<float> sum;
    Kind kind = undecided;
    bool coasting = false; // the last event came after the fingers had left the trackpad
};

/** The pedalboard surface: lays everything out left to right, the way the signal flows, with the two paths
    of a split board drawn above and the cables of feedback loops below. Lives inside a Viewport so long boards can scroll. */
class BoardComponent final : public juce::Component, private juce::Timer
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
    /** Where the row begins and how high its middle is: what's on the board keeps its distance from here when the board
        is made larger or smaller around it. */
    juce::Point<int> getOrigin() const;
    ModulationView& getModulation() { return modulation; }

    std::function<void()> onBrowse;                  // the "+ Add Pedal" tile was clicked
    std::function<void (int index)> onBrowseFor;     // an empty loop was clicked: a pedal is wanted at this place
    std::function<void (int index)> onSwapRequested; // "Swap for another pedal..." was chosen
    std::function<void (int index)> onZoomIn;        // this item was double-clicked, to see it closer
    std::function<void (float factor, juce::Point<float> where)> onZoom; // scrolled or pinched: this many times larger, with this point on the board staying put
    std::function<void (juce::Point<float> by)> onMove;                  // scrolled sideways: by this much on the screen
    std::function<void (const juce::MouseEvent&, bool starting)> onDragBoard; // the board itself is being dragged along

    void paint (juce::Graphics&) override;
    void resized() override;
    void childBoundsChanged (juce::Component*) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void mouseMagnify (const juce::MouseEvent&, float) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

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
    /** Call before every change of the board's size on the screen while it's being zoomed: the pedals' panels are only
        stretched until it has stopped for a moment, because drawing them all again takes too long to look smooth. */
    void beginZoomStep();
    /** Scrolls the board when a drag nears the edge of what's in view. */
    void scrollNear (juce::Point<int> where);

    const juce::OwnedArray<BoardItem>& getItems() const { return items; }

private:
    class Marker;

    void timerCallback() override;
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
    ModulationView modulation;
    ScrollGesture scrolling;
    juce::OwnedArray<BoardItem> items;
    std::vector<PanelPicture*> pictures; // the items' panels
    size_t nextPicture = 0;              // the first one that's still to be drawn again after zooming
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
