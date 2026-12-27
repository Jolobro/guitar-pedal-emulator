#include "BoardComponent.h"
#include "PedalLookAndFeel.h"
#include "PluginProcessor.h"
#include "RoutingTiles.h"

namespace pe
{
namespace
{
constexpr int addTileWidth = 110;
constexpr int addTileHeight = 300;
constexpr float pathYA = 15.0f, pathYB = 36.0f; // the two paths' lines above a split board

/** Where in the row the first pedal with a loop stands. */
int firstLoopAt (const BoardRow& row)
{
    for (int i = 0; i < (int) row.items.size(); ++i)
        if (BoardRow::isPedal (row.items[(size_t) i]) && row.find (BoardRow::receiveOf (row.items[(size_t) i])) >= 0)
            return i;
    return -1;
}
} // namespace

static juce::File& settingsFileForTests()
{
    static juce::File file;
    return file;
}

void keepUiSettingsIn (const juce::File& file) { settingsFileForTests() = file; }

juce::PropertiesFile& uiSettings()
{
    static juce::PropertiesFile file = []
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Pedal Emulator";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        o.folderName = "Pedal Emulator";
        return settingsFileForTests() == juce::File() ? juce::PropertiesFile (o) : juce::PropertiesFile (settingsFileForTests(), o);
    }();
    return file;
}

//==============================================================================
void BoardItem::showModulation (ModulationView& view) { modSpots = makeModSpots (*this, view); }

void BoardItem::mouseDown (const juce::MouseEvent& e)
{
    panning = e.mods.isMiddleButtonDown(); // the wheel pressed down moves the board, also from on top of a pedal
    if (panning)
    {
        board.mouseDown (e.getEventRelativeTo (&board));
        return;
    }
    if (e.mods.isPopupMenu())
    {
        board.showMenuFor (*this);
        return;
    }
    beginDragAutoRepeat (25); // keeps a board that's scrolling under a still mouse moving
    board.beginDrag (*this, e.getEventRelativeTo (&board));
}

void BoardItem::mouseDrag (const juce::MouseEvent& e)
{
    const auto onBoard = e.getEventRelativeTo (&board);
    panning ? board.mouseDrag (onBoard) : board.continueDrag (*this, onBoard);
}

void BoardItem::mouseUp (const juce::MouseEvent& e)
{
    const auto onBoard = e.getEventRelativeTo (&board);
    panning ? board.mouseUp (onBoard) : board.endDrag (*this, onBoard);
}

void BoardItem::mouseDoubleClick (const juce::MouseEvent&)
{
    if (board.onZoomIn)
        board.onZoomIn (index);
}

//==============================================================================
void AddPedalTile::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (3.0f);
    const auto colour = ! isEnabled() ? Palette::dimText.withAlpha (0.3f)
                                      : (isMouseOver || isButtonDown ? Palette::accent : Palette::dimText.withAlpha (0.8f));

    g.setColour (juce::Colours::black.withAlpha (isMouseOver ? 0.35f : 0.2f));
    g.fillRoundedRectangle (bounds, 10.0f);

    juce::Path outline;
    outline.addRoundedRectangle (bounds, 10.0f);
    juce::Path dashed;
    const float dashes[] = { 6.0f, 5.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (colour);
    g.fillPath (dashed);

    const auto c = bounds.getCentre();
    g.drawLine (c.x - 14.0f, c.y - 12.0f, c.x + 14.0f, c.y - 12.0f, 2.5f);
    g.drawLine (c.x, c.y - 26.0f, c.x, c.y + 2.0f, 2.5f);

    g.setFont (juce::Font (juce::FontOptions (13.0f)));
    g.drawFittedText (isEnabled() ? "Add Pedal" : "Board Full", bounds.withTop (c.y + 14.0f).withHeight (20.0f).toNearestInt(),
                      juce::Justification::centred, 1);
}

//==============================================================================
void PathTag::setPath (bool b)
{
    onB = b;
    setTooltip (b ? "On path B. Click to move this pedal to path A." : "On path A. Click to move this pedal to path B.");
    repaint();
}

void PathTag::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f);
    const auto colour = onB ? pathColourB : pathColourA;
    g.setColour (colour.withMultipliedBrightness (isButtonDown ? 0.8f : isMouseOver ? 1.2f : 1.0f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
    g.setColour (juce::Colour (0xff141416));
    g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
    g.drawText (onB ? "B" : "A", getLocalBounds(), juce::Justification::centred);
}

//==============================================================================
/** Drawn over the board: the place a pedal from the browser would land, or the pedal it would replace. */
class BoardComponent::Marker final : public juce::Component
{
public:
    explicit Marker (const BoardComponent& b) : board (b) { setInterceptsMouseClicks (false, false); }

    void set (Drop newDrop, int newSwapTarget)
    {
        if (drop == newDrop && swapTarget == newSwapTarget)
            return;
        drop = newDrop;
        swapTarget = newSwapTarget;
        repaint();
    }
    Drop getDrop() const { return drop; }
    int getSwapTarget() const { return swapTarget; }

    void paint (juce::Graphics& g) override
    {
        const auto& row = board.items;
        if (juce::isPositiveAndBelow (swapTarget, row.size()))
            outline (g, row[swapTarget]->getBounds(), "SWAPPING");
        if (drop.index < 0)
            return;
        if (drop.replaces && juce::isPositiveAndBelow (drop.index, row.size()))
        {
            outline (g, row[drop.index]->getBounds(), "SWAP");
            return;
        }
        if (const auto* loop = drop.index < row.size() ? board.emptyLoopBefore (*row[drop.index]) : nullptr)
        {
            outline (g, loop->getBounds(), "IN THE LOOP");
            return;
        }
        const auto x = (float) (drop.index < row.size() ? row[drop.index]->getX() : board.addTile.getX()) - (float) spacing * 0.5f;
        const auto line = juce::Rectangle<float> (x - 2.5f, (float) board.routeHeight() + 10.0f, 5.0f, (float) (getHeight() - board.routeHeight() - board.loopHeight()) - 20.0f);
        g.setColour (Palette::accent.withAlpha (0.3f));
        g.fillRoundedRectangle (line.expanded (5.0f, 4.0f), 7.0f);
        g.setColour (Palette::accent);
        g.fillRoundedRectangle (line, 2.5f);
    }

private:
    static void outline (juce::Graphics& g, juce::Rectangle<int> pedal, const juce::String& text)
    {
        const auto r = pedal.toFloat().expanded (3.0f);
        g.setColour (Palette::accent.withAlpha (0.22f));
        g.fillRoundedRectangle (r, 11.0f);
        g.setColour (Palette::accent);
        g.drawRoundedRectangle (r, 11.0f, 4.0f);
        const auto pill = juce::Rectangle<float> (juce::jmin (112.0f, r.getWidth() - 12.0f), 30.0f).withCentre (r.getCentre());
        g.setColour (juce::Colour (0xf0141416));
        g.fillRoundedRectangle (pill, 15.0f);
        g.setColour (Palette::accent);
        g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
        g.drawFittedText (text, pill.reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centred, 1);
    }

    const BoardComponent& board;
    Drop drop;
    int swapTarget = -1;
};

//==============================================================================
ScrollGesture::Kind ScrollGesture::next (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! wheel.isInertial && (coasting || (e.eventTime - last).inMilliseconds() > 250))
    {
        kind = undecided;
        sum = {};
    }
    last = e.eventTime;
    coasting = wheel.isInertial;
    if (kind == undecided)
    {
        sum += { std::abs (wheel.deltaX), std::abs (wheel.deltaY) };
        if (e.mods.isAltDown() || e.mods.isShiftDown())
            kind = moving;
        else if (! wheel.isSmooth || sum.x + sum.y > 0.005f) // (a few points of travel show which way it's going)
            kind = sum.x > sum.y ? moving : zooming;
    }
    return kind == zooming && wheel.isInertial ? undecided : kind; // zooming stops when the fingers do
}

float ScrollGesture::zoomFactor (const juce::MouseWheelDetails& wheel)
{
    // a wheel comes in clicks, whose size says more about the mouse than about the hand
    const auto amount = wheel.isSmooth ? wheel.deltaY : juce::jlimit (0.07f, 0.14f, std::abs (wheel.deltaY)) * (wheel.deltaY > 0.0f ? 1.0f : wheel.deltaY < 0.0f ? -1.0f : 0.0f);
    return std::exp (1.6f * juce::jlimit (-0.4f, 0.4f, amount));
}

juce::Point<float> ScrollGesture::distance (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    const auto scale = wheel.isSmooth ? 512.0f : 400.0f; // (JUCE counts 512 points of a trackpad's scrolling as 1)
    if (e.mods.isShiftDown() && std::abs (wheel.deltaX) < std::abs (wheel.deltaY))
        return { wheel.deltaY * scale, 0.0f }; // shift turns a wheel sideways; the Mac has already done so by itself
    return { wheel.deltaX * scale, wheel.deltaY * scale };
}

//==============================================================================
BoardComponent::BoardComponent (PedalProcessor& p) : processor (p), modulation (p), marker (std::make_unique<Marker> (*this))
{
    addTile.onClick = [this] { if (onBrowse) onBrowse(); };
    addTile.setTooltip ("Choose a pedal to add");
    addAndMakeVisible (addTile);
    addAndMakeVisible (*marker);
    rebuild();
}

BoardComponent::~BoardComponent() = default;

void BoardComponent::beginZoomStep()
{
    for (auto* picture : pictures)
        picture->setHeld (true);
    nextPicture = 0;
    startTimer (180);
}

/** Zooming has stopped: draws the panels at their new size, one at a time so that nothing hangs meanwhile. */
void BoardComponent::timerCallback()
{
    startTimer (15);
    if (nextPicture < pictures.size())
        pictures[nextPicture++]->sharpen();
    else
        stopTimer();
}

void BoardComponent::rebuild()
{
    juce::Desktop::getInstance().getAnimator().cancelAllAnimations (false);
    dragging = nullptr;
    tags.clear();
    loops.clear();
    shownAt.clear();
    pictures.clear();
    items.clear();
    marker->set ({}, -1);

    const auto row = processor.getRow();
    isSplit = row.isSplit();
    for (int i = 0; i < (int) row.items.size(); ++i)
    {
        const auto code = row.items[(size_t) i];
        BoardItem* item = nullptr;
        if (code == BoardRow::splitter)
            item = items.add (new SplitterTile (processor, *this, i));
        else if (code == BoardRow::mixer)
            item = items.add (new MixerTile (processor, *this, i));
        else if (BoardRow::isReceive (code))
            item = items.add (new ReceiveTile (processor, *this, code, i, loopColour (row.find (BoardRow::ownerOf (code)) == firstLoopAt (row) ? 0 : 1)));
        else if (processor.getSlotType (code) >= 0)
            item = items.add (new PedalComponent (processor, *this, code, i));
        if (item == nullptr)
            continue;
        item->showModulation (modulation);
        addAndMakeVisible (item);

        if (BoardRow::isPedal (code) && row.isBetween (i))
        {
            auto tag = std::make_unique<PathTag>();
            const bool onB = (row.onB >> code & 1u) != 0;
            tag->setPath (onB);
            tag->onClick = [this, code, onB] { processor.setPath (code, onB ? 0 : 1); };
            addAndMakeVisible (*tag);
            tags.emplace_back (item, std::move (tag));
        }
    }

    const auto findPictures = [this] (auto&& self, juce::Component& c) -> void
    {
        for (auto* child : c.getChildren())
        {
            if (auto* picture = dynamic_cast<PanelPicture*> (child))
                pictures.push_back (picture);
            self (self, *child);
        }
    };
    for (auto* item : items)
        findPictures (findPictures, *item);
    nextPicture = pictures.size();

    findLoops (row);
    addTile.setEnabled (! processor.isBoardFull());
    addTile.toFront (false);
    marker->toFront (false);
    layout (nullptr, -1, false);
    repaint();
}

BoardItem* BoardComponent::find (int code) const
{
    for (auto* item : items)
        if (item->getItem() == code)
            return item;
    return nullptr;
}

/** The loops from left to right, what's in them, and which row each one's cable takes underneath. */
void BoardComponent::findLoops (const BoardRow& row)
{
    numLanes = 0;
    for (auto* from : items)
    {
        auto* const to = BoardRow::isPedal (from->getItem()) ? find (BoardRow::receiveOf (from->getItem())) : nullptr;
        if (to == nullptr)
            continue;
        Loop loop;
        loop.from = from;
        loop.to = to;
        loop.colour = loopColour ((int) loops.size());
        for (auto* item : items)
            if (row.isInLoop (item->getIndex(), from->getItem()))
                loop.inside.push_back (item);
        for (const auto& outer : loops) // one that opens before this one closes keeps the lower row
            if (outer.to->getIndex() > from->getIndex())
                loop.lane = juce::jmax (loop.lane, outer.lane + 1);
        numLanes = juce::jmax (numLanes, loop.lane + 1);
        if (loop.inside.empty())
        {
            loop.empty = std::make_unique<EmptyLoopTile> (loop.colour);
            loop.empty->onClick = [this, to] { if (onBrowseFor) onBrowseFor (to->getIndex()); };
            addAndMakeVisible (*loop.empty);
        }
        loops.push_back (std::move (loop));
    }
}

EmptyLoopTile* BoardComponent::emptyLoopBefore (const BoardItem& item) const
{
    for (const auto& loop : loops)
        if (loop.to == &item)
            return loop.empty.get();
    return nullptr;
}

int BoardComponent::getRequiredWidth() const
{
    auto w = sidePad * 2 + addTileWidth;
    for (auto* item : items)
        w += item->getWidth() + spacing + (emptyLoopBefore (*item) != nullptr ? EmptyLoopTile::width + spacing : 0);
    return w;
}

int BoardComponent::getRequiredHeight() const
{
    auto h = addTileHeight;
    for (auto* item : items)
        h = juce::jmax (h, item->getHeight());
    return h + 16 + routeHeight() + loopHeight();
}

juce::Point<int> BoardComponent::getOrigin() const
{
    return { juce::jmax (sidePad, (getWidth() - getRequiredWidth()) / 2 + sidePad), routeHeight() + (getHeight() - routeHeight() - loopHeight()) / 2 };
}

void BoardComponent::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isAnyMouseButtonDown())
        return;
    const auto kind = scrolling.next (e, wheel);
    if (kind == ScrollGesture::zooming && onZoom)
        onZoom (ScrollGesture::zoomFactor (wheel), e.position);
    else if (kind == ScrollGesture::moving && onMove)
        onMove (ScrollGesture::distance (e, wheel));
}

void BoardComponent::mouseMagnify (const juce::MouseEvent& e, float factor)
{
    if (onZoom)
        onZoom (factor, e.position);
}

void BoardComponent::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        return;
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    if (onDragBoard)
        onDragBoard (e, true);
}

void BoardComponent::mouseDrag (const juce::MouseEvent& e)
{
    if (onDragBoard && ! e.mods.isPopupMenu())
        onDragBoard (e, false);
}

void BoardComponent::mouseUp (const juce::MouseEvent&) { setMouseCursor (juce::MouseCursor::NormalCursor); }

void BoardComponent::resized()
{
    marker->setBounds (getLocalBounds());
    layout (dragging, dragging != nullptr ? dropIndexFor (*dragging) : -1, false);
}

void BoardComponent::layout (BoardItem* lifted, int gapIndex, bool animate)
{
    auto& animator = juce::Desktop::getInstance().getAnimator();

    const auto origin = getOrigin();
    auto x = origin.x;
    const auto centreY = origin.y;

    int index = 0;
    auto place = [&] (juce::Component& c, int w, int h)
    {
        const juce::Rectangle<int> target (x, centreY - h / 2, w, h);
        if (animate)
            animator.animateComponent (&c, target, 1.0f, 120, false, 1.0, 1.0);
        else
            c.setBounds (target);
        x += w + spacing;
    };

    for (auto* item : items)
    {
        if (item == lifted)
            continue;

        const bool gapHere = index == gapIndex && lifted != nullptr;
        if (gapHere)
            x += lifted->getWidth() + spacing;
        if (auto* empty = emptyLoopBefore (*item))
        {
            empty->setVisible (! gapHere); // what's being dragged is about to fill it
            if (! gapHere)
                place (*empty, EmptyLoopTile::width, EmptyLoopTile::height);
        }

        place (*item, item->getWidth(), item->getHeight());
        ++index;
    }

    if (lifted != nullptr && gapIndex >= index)
        x += lifted->getWidth() + spacing;

    place (addTile, addTileWidth, addTileHeight);
    placeTags();
}

void BoardComponent::childBoundsChanged (juce::Component* child)
{
    auto* item = dynamic_cast<BoardItem*> (child);
    if ((! isSplit && loops.empty()) || item == nullptr)
        return;
    placeTags(); // the paths and the loops follow the pedals as they slide
    repaint (0, 0, getWidth(), routeHeight());
    repaint (0, getHeight() - loopHeight(), getWidth(), loopHeight());
    // and just what's drawn round this one: the cables down to it, the mat under it, where it was and is
    for (const auto& r : { std::exchange (shownAt[item->getIndex()], item->getBounds()), item->getBounds() })
    {
        repaint (r.getCentreX() - 5, routeHeight(), 10, juce::jmax (0, r.getY() + 6 - routeHeight()));
        if (! loops.empty())
            repaint (r.getX() - spacing, routeHeight(), r.getWidth() + 2 * spacing, getHeight() - routeHeight());
    }
}

void BoardComponent::placeTags()
{
    for (auto& [item, tag] : tags)
        tag->setBounds (juce::Rectangle<float> (34.0f, 21.0f).withCentre ({ (float) item->getBounds().getCentreX(), tag->isOnB() ? pathYB : pathYA }).toNearestInt());
}

//==============================================================================
// Dragging along the row

int BoardComponent::dropIndexFor (const BoardItem& lifted) const
{
    const auto centre = lifted.getBounds().getCentreX();
    int index = 0, splitterAt = -1, mixerAt = -1, place = 0;
    for (auto* item : items)
    {
        if (item == &lifted)
            continue;
        if (item->getItem() == BoardRow::splitter) splitterAt = place;
        if (item->getItem() == BoardRow::mixer) mixerAt = place;
        if (item->getBounds().getCentreX() < centre)
            index = place + 1;
        ++place;
    }
    if (lifted.getItem() == BoardRow::splitter && mixerAt >= 0) // the Splitter stays left of the Mixer
        index = juce::jmin (index, mixerAt);
    if (lifted.getItem() == BoardRow::mixer)
        index = juce::jmax (index, splitterAt + 1);
    if (BoardRow::isReceive (lifted.getItem())) // and a RECEIVE right of its pedal
        if (const auto* owner = find (BoardRow::ownerOf (lifted.getItem())))
            index = juce::jmax (index, owner->getIndex() + 1);
    return index;
}

void BoardComponent::scrollNear (juce::Point<int> where)
{
    if (auto* viewport = findParentComponentOfClass<juce::Viewport>())
    {
        const auto inView = viewport->getLocalPoint (this, where);
        viewport->autoScroll (inView.x, inView.y, 50, 14);
    }
}

void BoardComponent::beginDrag (BoardItem& item, const juce::MouseEvent& e)
{
    dragging = &item;
    dragStarted = false;
    dragOffsetX = e.x - item.getX();
}

void BoardComponent::continueDrag (BoardItem& item, const juce::MouseEvent& e)
{
    if (dragging != &item)
        return;

    if (! dragStarted)
    {
        if (e.getDistanceFromDragStart() < 4)
            return;

        dragStarted = true;
        item.toFront (false);
        item.setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    scrollNear (e.getPosition());
    const auto maxX = juce::jmax (0, getWidth() - item.getWidth());
    item.setTopLeftPosition (juce::jlimit (0, maxX, e.x - dragOffsetX), item.getY());
    layout (&item, dropIndexFor (item), true);
}

void BoardComponent::endDrag (BoardItem& item, const juce::MouseEvent&)
{
    if (dragging != &item)
        return;

    item.setMouseCursor (juce::MouseCursor::NormalCursor);
    const auto from = item.getIndex();
    const auto to = dragStarted ? dropIndexFor (item) : from;
    dragging = nullptr;
    dragStarted = false;

    if (to != from)
        processor.movePedal (from, to); // the editor rebuilds the board on its next timer tick
    else
        layout (nullptr, -1, true);
}

void BoardComponent::showMenuFor (BoardItem& item)
{
    enum { swap = 1, remove, toA, toB, splitHere, loopAll, loopNone };
    const auto code = item.getItem(), index = item.getIndex();
    const auto row = processor.getRow();
    // a pedal with a loop, or that loop's RECEIVE
    const auto owner = BoardRow::isReceive (code) ? BoardRow::ownerOf (code) : row.find (BoardRow::receiveOf (code)) >= 0 ? code : -1;
    juce::PopupMenu menu;
    const auto addLoopItems = [&]
    {
        auto all = row;
        all.items.erase (all.items.begin() + all.find (BoardRow::receiveOf (owner)));
        all.tidy (1u << owner); // (a RECEIVE that's missing comes back as far along as it can be)
        const auto at = row.find (BoardRow::receiveOf (owner));
        menu.addItem (loopAll, "Put everything after it in the loop", at != all.find (BoardRow::receiveOf (owner)));
        menu.addItem (loopNone, "Take everything out of the loop", at != row.find (owner) + 1);
    };
    if (BoardRow::isPedal (code))
    {
        const auto name = getPedalTypes()[(size_t) processor.getSlotType (code)].info.name;
        menu.addSectionHeader (name);
        menu.addItem (swap, "Swap for another pedal...");
        if (row.isBetween (index))
            menu.addItem ((row.onB >> code & 1u) != 0 ? toA : toB, (row.onB >> code & 1u) != 0 ? "Move to path A" : "Move to path B");
        else if (! row.isSplit())
            menu.addItem (splitHere, "Split the signal from here");
        if (owner >= 0)
        {
            menu.addSeparator();
            addLoopItems();
        }
        menu.addSeparator();
        menu.addItem (remove, "Remove");
    }
    else if (owner >= 0)
    {
        menu.addSectionHeader ("Feedback loop");
        addLoopItems();
        menu.addSeparator();
        menu.addItem (remove, "Remove the " + processor.getItemName (owner));
    }
    else
        menu.addItem (remove, "Remove the Splitter and the Mixer");

    juce::Component::SafePointer<BoardComponent> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [safeThis, code, index, owner] (int result)
    {
        if (safeThis == nullptr || result == 0 || safeThis->processor.getRow().find (code) != index)
            return; // (or the board has changed since)
        auto& p = safeThis->processor;
        const auto now = p.getRow();
        switch (result)
        {
            case swap: if (safeThis->onSwapRequested) safeThis->onSwapRequested (index); break;
            case remove: p.removePedalAt (index); break;
            case toA: p.setPath (code, 0); break;
            case toB: p.setPath (code, 1); break;
            case splitHere: p.addSplitter (index); break;
            case loopAll: p.movePedal (now.find (BoardRow::receiveOf (owner)), (int) now.items.size()); break;
            case loopNone: p.movePedal (now.find (BoardRow::receiveOf (owner)), now.find (owner) + 1); break;
            default: break;
        }
    });
}

//==============================================================================
// A pedal from the browser

BoardComponent::Drop BoardComponent::findDrop (int typeIndex, juce::Point<int> where) const
{
    const bool isSplitter = typeIndex == splitterEntry, full = processor.isBoardFull();
    if (! getLocalBounds().contains (where) || (isSplitter && isSplit))
        return {};
    const auto fits = [&] (int replacing) { return processor.whyNoRoom (typeIndex, replacing).isEmpty(); };

    Drop drop { items.size(), false };
    for (auto* item : items)
    {
        const auto b = item->getBounds();
        if (where.x > b.getRight() + spacing / 2)
            continue;
        // over the middle of a pedal: swap it. Near its edges, or between two: go in there.
        const auto edge = full ? 0 : juce::jmin (70, b.getWidth() / 4);
        if (! isSplitter && BoardRow::isPedal (item->getItem()) && where.x >= b.getX() + edge && where.x < b.getRight() - edge)
            return fits (item->getItem()) ? Drop { item->getIndex(), true } : Drop();
        drop.index = item->getIndex() + (where.x < b.getCentreX() ? 0 : 1);
        break;
    }
    if (! isSplitter && ! fits (-1))
        return {};
    return drop;
}

void BoardComponent::showDrop (Drop drop) { marker->set (drop, marker->getSwapTarget()); }
void BoardComponent::showSwapTarget (int index) { marker->set (marker->getDrop(), index); }

bool BoardComponent::dropPedal (int typeIndex, Drop drop)
{
    showDrop ({});
    if (drop.index < 0)
        return false;
    if (typeIndex == splitterEntry)
        return processor.addSplitter (drop.index);
    return drop.replaces ? processor.replacePedalAt (drop.index, typeIndex) : processor.addPedal (typeIndex, drop.index);
}

//==============================================================================
void BoardComponent::paint (juce::Graphics& g)
{
    g.fillAll (Palette::background);

    // Aluminium rails, like a pedalboard frame seen from above
    const auto railH = 16;
    const auto gap = 30;
    for (auto y = 18; y < getHeight() - 10; y += railH + gap)
    {
        const auto rail = juce::Rectangle<int> (0, y, getWidth(), railH).toFloat();
        g.setGradientFill (juce::ColourGradient (Palette::railHighlight, 0.0f, rail.getY(),
                                                 Palette::rail.darker (0.4f), 0.0f, rail.getBottom(), false));
        g.fillRect (rail);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawHorizontalLine ((int) rail.getBottom(), 0.0f, (float) getWidth());
    }
    paintMats (g);
    if (isSplit)
        paintRoute (g);
    paintLoops (g);
}

/** Under the pedals in a loop, a mat in the loop's colour: one for each run of them (on a split board, pedals on the
    other path can stand in between). */
void BoardComponent::paintMats (juce::Graphics& g) const
{
    for (const auto& loop : loops)
    {
        auto tallest = 0;
        for (const auto* item : loop.inside)
            tallest = juce::jmax (tallest, item->getHeight());
        juce::Rectangle<float> mat;
        const auto lay = [&]
        {
            if (mat.isEmpty())
                return;
            // a loop inside another shows as a smaller mat on the mat
            const auto r = mat.withSizeKeepingCentre (mat.getWidth() + (float) spacing - 6.0f, (float) tallest + 18.0f - 8.0f * (float) loop.lane);
            g.setColour (loop.colour.withAlpha (0.2f));
            g.fillRoundedRectangle (r, 11.0f);
            g.setColour (loop.colour.withAlpha (0.55f));
            g.drawRoundedRectangle (r, 11.0f, 1.2f);
            mat = {};
        };
        for (const auto* item : items)
        {
            if (item == dragging)
                continue;
            if (std::find (loop.inside.begin(), loop.inside.end(), item) == loop.inside.end())
                lay();
            else
                mat = mat.isEmpty() ? item->getBounds().toFloat() : mat.getUnion (item->getBounds().toFloat());
        }
        lay();
    }
}

/** The way back: from each RECEIVE down, under the pedals and up into the pedal whose loop it is. */
void BoardComponent::paintLoops (juce::Graphics& g) const
{
    if (loops.empty())
        return;
    g.setColour (juce::Colour (0xe0141517));
    g.fillRect (0, getHeight() - loopHeight(), getWidth(), loopHeight());

    for (const auto& loop : loops)
    {
        const auto from = loop.to->getBounds().toFloat(), to = loop.from->getBounds().toFloat();
        const auto x1 = to.getCentreX(), x2 = juce::jmax (x1 + 40.0f, from.getCentreX()), y = laneY (loop.lane);
        juce::Path p;
        p.startNewSubPath (x2, from.getBottom() - 4.0f);
        p.lineTo (x2, y - 9.0f);
        p.quadraticTo (x2, y, x2 - 9.0f, y);
        p.lineTo (x1 + 9.0f, y);
        p.quadraticTo (x1, y, x1, y - 9.0f);
        p.lineTo (x1, to.getBottom() + 5.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (6.0f), juce::AffineTransform::translation (0.0f, 1.5f));
        g.setColour (loop.colour);
        g.strokePath (p, juce::PathStrokeType (3.5f));

        juce::Path arrows;
        arrows.addTriangle (x1 - 7.0f, to.getBottom() + 10.0f, x1 + 7.0f, to.getBottom() + 10.0f, x1, to.getBottom());
        const auto pill = juce::Rectangle<float> (86.0f, 19.0f).withCentre ({ (x1 + x2) * 0.5f, y });
        for (auto x = x1 + 60.0f; x < x2 - 30.0f; x += 120.0f)
            if (! pill.expanded (14.0f, 0.0f).contains (x, y))
                arrows.addTriangle (x + 6.0f, y - 7.0f, x + 6.0f, y + 7.0f, x - 6.0f, y);
        g.fillPath (arrows);
        if (x2 - x1 > 140.0f)
        {
            g.fillRoundedRectangle (pill, 9.5f);
            g.setColour (juce::Colours::white);
            g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
            g.drawText ("FEEDBACK", pill, juce::Justification::centred);
        }
    }
}

/** The two paths above the pedals: out of the Splitter, down into each pedal, together again at the Mixer. */
void BoardComponent::paintRoute (juce::Graphics& g) const
{
    const auto* splitter = find (BoardRow::splitter);
    const auto* mixer = find (BoardRow::mixer);
    if (splitter == nullptr || mixer == nullptr)
        return;

    g.setColour (juce::Colour (0xe0141517));
    g.fillRect (0, 0, getWidth(), routeHeight());

    const auto from = splitter->getBounds().toFloat(), to = mixer->getBounds().toFloat();
    const auto x1 = from.getCentreX(), x2 = juce::jmax (x1 + 80.0f, to.getCentreX());
    constexpr float middle = (pathYA + pathYB) * 0.5f;
    const auto stroke = [&g] (const juce::Path& p, juce::Colour c)
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (5.0f), juce::AffineTransform::translation (0.0f, 1.0f));
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (3.0f));
    };
    const auto drop = [&] (float x, float y, float bottom, juce::Colour c)
    {
        juce::Path p;
        p.startNewSubPath (x, y);
        p.lineTo (x, bottom);
        stroke (p, c);
    };

    const juce::Colour whole (0xffd9d9d4);
    drop (x1, middle, from.getY() + 3.0f, whole);
    drop (x2, middle, to.getY() + 3.0f, whole);
    for (const bool b : { true, false })
    {
        const auto y = b ? pathYB : pathYA;
        const auto colour = b ? pathColourB : pathColourA;
        for (auto& [item, tag] : tags)
            if (tag->isOnB() == b && item != dragging)
            {
                drop ((float) item->getBounds().getCentreX(), y, (float) item->getY() + 3.0f, colour);
                for (const auto& loop : loops) // the signal goes on from where its loop ends, on the same path
                    if (loop.from == item && loop.to != dragging)
                        drop ((float) loop.to->getBounds().getCentreX(), y, (float) loop.to->getY() + 3.0f, colour);
            }
        juce::Path p;
        p.startNewSubPath (x1, middle);
        p.cubicTo (x1 + 16.0f, middle, x1 + 10.0f, y, x1 + 30.0f, y);
        p.lineTo (x2 - 30.0f, y);
        p.cubicTo (x2 - 10.0f, y, x2 - 16.0f, middle, x2, middle);
        stroke (p, colour);
        g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
        g.setColour (juce::Colour (0xff141517));
        g.fillRect (juce::Rectangle<float> (14.0f, 15.0f).withCentre ({ x1 + 42.0f, y }));
        g.setColour (colour);
        g.drawText (b ? "B" : "A", juce::Rectangle<float> (16.0f, 16.0f).withCentre ({ x1 + 42.0f, y }), juce::Justification::centred);
    }
}
} // namespace pe
