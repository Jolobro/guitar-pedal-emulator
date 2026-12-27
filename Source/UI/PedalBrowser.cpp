#include "PedalBrowser.h"
#include "BoardComponent.h"
#include "PedalLookAndFeel.h"
#include "PluginProcessor.h"
#include "RoutingTiles.h"

#include <BinaryData.h>

namespace pe
{
namespace
{
constexpr const char* favouritesSetting = "favouritePedals"; // ids, separated by commas
constexpr const char* byTypeSetting = "addMenuByType";       // grouped by effect type instead of by maker
constexpr int allId = 1, favouritesId = 2, firstTypeId = 100, firstMakerId = 1000;

const juce::String splitterId = "splitter";

juce::String idOf (int typeIndex) { return typeIndex == splitterEntry ? splitterId : getPedalTypes()[(size_t) typeIndex].info.id; }

/** The Splitter described like a pedal, so it can be listed and searched with them. */
const PedalInfo& infoOf (int typeIndex)
{
    static const PedalInfo splitter { splitterId, "Splitter & Mixer", "Utility", {}, {}, {}, "parallel paths, blend" };
    return typeIndex == splitterEntry ? splitter : getPedalTypes()[(size_t) typeIndex].info;
}

juce::String typeNameOf (int typeIndex) { return typeIndex == splitterEntry ? juce::String ("Boost & Utility") : effectTypeOf (infoOf (typeIndex)); }

juce::StringArray favouriteIds() { return juce::StringArray::fromTokens (uiSettings().getValue (favouritesSetting), ",", {}); }

juce::StringArray allMakers()
{
    juce::StringArray makers;
    for (const auto& t : getPedalTypes())
        makers.addIfNotAlreadyThere (makerOf (t.info));
    makers.sortNatural();
    makers.move (makers.indexOf ("Utility"), -1); // the built-ins last
    return makers;
}

juce::Path star (juce::Rectangle<float> r)
{
    juce::Path p;
    p.addStar (r.getCentre(), 5, r.getWidth() * 0.22f, r.getWidth() * 0.5f, 0.0f);
    return p;
}
} // namespace

//==============================================================================
struct PedalPictures::Studio
{
    PedalProcessor processor;
    BoardComponent board { processor };
    PedalLookAndFeel lookAndFeel;
};

PedalPictures::PedalPictures() = default;
PedalPictures::~PedalPictures() = default;

const juce::Image* PedalPictures::find (int typeIndex) const
{
    const auto it = pictures.find (typeIndex);
    return it != pictures.end() ? &it->second : nullptr;
}

const juce::Image& PedalPictures::draw (int typeIndex)
{
    if (const auto it = pictures.find (typeIndex); it != pictures.end())
        return it->second;
    if (typeIndex >= 0 && infoOf (typeIndex).id == "autopilot")
        if (auto readyMade = juce::ImageFileFormat::loadFrom (BinaryData::autopilot_picture_png, BinaryData::autopilot_picture_pngSize); readyMade.isValid())
            return pictures[typeIndex] = readyMade;
    return pictures[typeIndex] = drawFromPanel (typeIndex);
}

juce::Image PedalPictures::drawFromPanel (int typeIndex)
{
    if (studio == nullptr)
        studio = std::make_unique<Studio>();

    const auto snapshot = [this] (juce::Component& c, juce::Rectangle<int> area)
    {
        c.setLookAndFeel (&studio->lookAndFeel);
        const auto scale = 2.0f * juce::jmin ((float) boxWidth / (float) area.getWidth(), (float) boxHeight / (float) area.getHeight());
        auto image = c.createComponentSnapshot (area, true, scale);
        c.setLookAndFeel (nullptr);
        return image;
    };

    if (typeIndex == splitterEntry)
    {
        juce::Component both;
        both.setSize (RoutingTile::splitterWidth + RoutingTile::mixerWidth + 14, RoutingTile::height);
        SplitterTile splitter (studio->processor, studio->board, 0);
        MixerTile mixer (studio->processor, studio->board, 1);
        splitter.hideButtons();
        mixer.hideButtons();
        both.addAndMakeVisible (splitter);
        both.addAndMakeVisible (mixer);
        mixer.setTopLeftPosition (RoutingTile::splitterWidth + 14, 0);
        return snapshot (both, both.getLocalBounds());
    }

    auto& processor = studio->processor;
    processor.addPedal (typeIndex);
    juce::Image image;
    {
        PedalComponent pedal (processor, studio->board, processor.getChain()[0], 0);
        pedal.hideButtons();
        image = snapshot (pedal, pedal.getLocalBounds());
    }
    processor.removePedalAt (0);
    return image;
}

//==============================================================================
/** The pictures themselves, in two columns under their headings. Draws only what's in view. */
class PedalBrowser::Grid final : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    explicit Grid (PedalBrowser& b) : browser (b) {}

    struct Cell { int type; juce::Rectangle<int> bounds; };
    struct Heading { juce::String text; int y; };

    void setContents (const std::vector<std::pair<juce::String, std::vector<int>>>& groups)
    {
        cells.clear();
        headings.clear();
        hovered = pressed = -1;
        auto y = 2;
        for (const auto& [name, types] : groups)
        {
            if (types.empty())
                continue;
            if (name.isNotEmpty())
            {
                headings.push_back ({ name, y });
                y += headingHeight;
            }
            for (size_t i = 0; i < types.size(); ++i)
                cells.push_back ({ types[i], { margin + (int) (i % 2) * (cellWidth + gap), y + (int) (i / 2) * (cellHeight + gap), cellWidth, cellHeight } });
            y += (int) ((types.size() + 1) / 2) * (cellHeight + gap) + 6;
        }
        setSize (margin * 2 + cellWidth * 2 + gap, juce::jmax (60, y));
        repaint();
        startTimerHz (60); // draws the pictures still missing
    }

    const std::vector<Cell>& getCells() const { return cells; }

    void paint (juce::Graphics& g) override
    {
        const auto clip = g.getClipBounds();
        for (const auto& h : headings)
            if (clip.intersects (juce::Rectangle<int> (0, h.y, getWidth(), headingHeight)))
            {
                g.setColour (Palette::dimText);
                g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
                g.drawText (h.text.toUpperCase(), margin + 2, h.y, getWidth() - 2 * margin, headingHeight - 4, juce::Justification::bottomLeft);
            }
        if (cells.empty())
        {
            g.setColour (Palette::dimText);
            g.setFont (juce::Font (juce::FontOptions (14.0f)));
            g.drawFittedText (browser.filter.getSelectedId() == favouritesId && browser.search.isEmpty()
                                  ? "No favourites yet. Click the star on a pedal to keep it here." : "No pedal matches that.",
                              getLocalBounds().reduced (24, 10), juce::Justification::centred, 2);
        }
        for (int i = 0; i < (int) cells.size(); ++i)
            if (clip.intersects (cells[(size_t) i].bounds))
                paintCell (g, cells[(size_t) i], i == hovered);
    }

    juce::String getTooltip() override
    {
        if (hovered < 0)
            return {};
        const auto type = cells[(size_t) hovered].type;
        if (starArea (cells[(size_t) hovered].bounds).contains (getMouseXYRelative()))
            return isFavourite (type) ? "Take it off your favourites" : "Add it to your favourites";
        const auto& info = infoOf (type);
        if (type == splitterEntry)
            return "Splitter & Mixer: runs two chains side by side and blends them. Drag it to where the signal should split.";
        const auto what = info.name + " (" + makerOf (info) + "), " + effectTypeOf (info) + (info.menuNote.isNotEmpty() ? ", " + info.menuNote : juce::String());
        if (info.hasLoop && ! browser.isSwapping())
            return what + ". Double-click to run the whole board through its loop, or drag it to where the loop should start.";
        return browser.isSwapping() ? what + ". Click to swap it in." : what + ". Drag it onto the board, or double-click to add it at the end.";
    }

    void mouseMove (const juce::MouseEvent& e) override { hover (indexAt (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        beginDragAutoRepeat (25); // so the board scrolls while a pedal is held at its edge
        pressed = indexAt (e.getPosition());
        dragging = false;
        if (pressed >= 0 && starArea (cells[(size_t) pressed].bounds).contains (e.getPosition()))
        {
            const auto type = cells[(size_t) pressed].type;
            pressed = -1;
            browser.setFavourite (type, ! isFavourite (type));
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (pressed < 0 || (! dragging && e.getDistanceFromDragStart() < 6))
            return;
        dragging = true;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        if (browser.onDrag)
            browser.onDrag (cells[(size_t) pressed].type, e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (pressed < 0)
            return;
        const auto type = cells[(size_t) pressed].type;
        const auto wasDragging = std::exchange (dragging, false);
        const auto still = indexAt (e.getPosition()) == pressed;
        pressed = -1;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        if (wasDragging)
        {
            if (browser.onDragEnd)
                browser.onDragEnd (type, e);
        }
        else if (still && browser.isSwapping() && type != splitterEntry && browser.onPick)
            browser.onPick (type);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const auto i = indexAt (e.getPosition());
        if (i >= 0 && ! browser.isSwapping() && ! starArea (cells[(size_t) i].bounds).contains (e.getPosition()) && browser.onPick)
            browser.onPick (cells[(size_t) i].type);
    }

    static constexpr int cellWidth = 156, cellHeight = 158, gap = 8, margin = 6, headingHeight = 28;

private:
    static juce::Rectangle<int> starArea (juce::Rectangle<int> cell) { return cell.removeFromTop (28).removeFromRight (28); }

    int indexAt (juce::Point<int> p) const
    {
        for (int i = 0; i < (int) cells.size(); ++i)
            if (cells[(size_t) i].bounds.contains (p))
                return i;
        return -1;
    }

    void hover (int i)
    {
        if (i == hovered)
            return;
        for (const auto old : { hovered, i })
            if (old >= 0)
                repaint (cells[(size_t) old].bounds);
        hovered = i;
    }

    void paintCell (juce::Graphics& g, const Cell& cell, bool isHovered) const
    {
        const auto r = cell.bounds.toFloat().reduced (0.5f);
        const bool unavailable = cell.type == splitterEntry && ! browser.splitterAvailable;
        g.setColour (isHovered ? juce::Colour (0xff36383d) : juce::Colour (0xff26282b));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (isHovered ? Palette::accent.withAlpha (0.8f) : juce::Colour (0xff3a3c40));
        g.drawRoundedRectangle (r, 6.0f, 1.0f);

        auto area = cell.bounds.reduced (5);
        const auto box = area.removeFromTop (PedalPictures::boxHeight);
        g.setOpacity (unavailable ? 0.35f : 1.0f);
        if (const auto* picture = pictures->find (cell.type))
            g.drawImage (*picture, box.toFloat(), juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize);
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (box.withSizeKeepingCentre (60, 96).toFloat(), 5.0f);
        }

        const auto& info = infoOf (cell.type);
        g.setColour (Palette::text.withAlpha (unavailable ? 0.4f : 1.0f));
        g.setFont (juce::Font (juce::FontOptions (13.0f, juce::Font::bold)));
        g.drawFittedText (info.name, area.removeFromTop (19), juce::Justification::centred, 1, 0.75f);
        g.setColour (Palette::dimText.withAlpha (unavailable ? 0.4f : 1.0f));
        g.setFont (juce::Font (juce::FontOptions (11.5f)));
        const auto under = unavailable ? juce::String ("already on the board") : browser.grouping.getSelectedId() == 2 ? makerOf (info) : typeNameOf (cell.type);
        g.drawFittedText (info.menuNote.isNotEmpty() && cell.type != splitterEntry ? under + ", " + info.menuNote : under, area, juce::Justification::centredTop, 1, 0.75f);

        const bool favourite = isFavourite (cell.type);
        if (favourite || isHovered)
        {
            const auto shape = star (starArea (cell.bounds).toFloat().withSizeKeepingCentre (17.0f, 17.0f));
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillEllipse (starArea (cell.bounds).toFloat().withSizeKeepingCentre (23.0f, 23.0f));
            g.setColour (favourite ? Palette::accent : Palette::text.withAlpha (0.8f));
            if (favourite)
                g.fillPath (shape);
            else
                g.strokePath (shape, juce::PathStrokeType (1.3f));
        }
    }

    /** Draws missing pictures a few at a time, those in view first, without holding up the window. */
    void timerCallback() override
    {
        if (! isShowing())
            return;
        const auto view = browser.viewport.getViewArea();
        const auto start = juce::Time::getMillisecondCounterHiRes();
        for (const bool inView : { true, false })
            for (const auto& cell : cells)
            {
                if (pictures->find (cell.type) != nullptr || cell.bounds.intersects (view) != inView)
                    continue;
                pictures->draw (cell.type);
                repaint (cell.bounds);
                if (juce::Time::getMillisecondCounterHiRes() - start > 10.0)
                    return;
            }
        stopTimer(); // every one is there
    }

    PedalBrowser& browser;
    juce::SharedResourcePointer<PedalPictures> pictures;
    std::vector<Cell> cells;
    std::vector<Heading> headings;
    int hovered = -1, pressed = -1;
    bool dragging = false;
};

//==============================================================================
PedalBrowser::PedalBrowser() : grid (std::make_unique<Grid> (*this))
{
    title.setText ("PEDALS", juce::dontSendNotification);
    title.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
    title.setColour (juce::Label::textColourId, Palette::text);
    addAndMakeVisible (title);
    swapLabel.setFont (juce::Font (juce::FontOptions (13.5f, juce::Font::bold)));
    swapLabel.setColour (juce::Label::textColourId, Palette::accent);
    swapLabel.setMinimumHorizontalScale (0.7f);
    addChildComponent (swapLabel);

    closeButton.setTooltip ("Close the browser");
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
    cancelButton.onClick = [this] { if (onSwapCancelled) onSwapCancelled(); };
    addChildComponent (cancelButton);

    search.setTextToShowWhenEmpty ("Search " + juce::String ((int) getPedalTypes().size()) + " pedals", Palette::dimText);
    search.setFont (juce::Font (juce::FontOptions (15.0f)));
    search.setIndents (8, 5);
    search.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff141517));
    search.setColour (juce::TextEditor::outlineColourId, Palette::controlEdge);
    search.setColour (juce::TextEditor::focusedOutlineColourId, Palette::accent);
    search.setColour (juce::TextEditor::textColourId, Palette::text);
    search.onTextChange = [this] { refresh(); viewport.setViewPosition (0, 0); };
    search.onEscapeKey = [this] { search.clear(); refresh(); unfocusAllComponents(); };
    search.onReturnKey = [this]
    {
        const auto listed = getListed();
        unfocusAllComponents(); // hands the keyboard back to Logic
        if (! search.isEmpty() && ! listed.empty() && onPick)
            onPick (listed.front());
    };
    addAndMakeVisible (search);

    fillFilter();
    filter.setTooltip ("Which pedals to show");
    filter.onChange = [this] { refresh(); viewport.setViewPosition (0, 0); };
    addAndMakeVisible (filter);
    grouping.addItem ("By maker", 1);
    grouping.addItem ("By effect", 2);
    grouping.setSelectedId (uiSettings().getBoolValue (byTypeSetting, false) ? 2 : 1, juce::dontSendNotification);
    grouping.setTooltip ("How the pedals are grouped");
    grouping.onChange = [this]
    {
        uiSettings().setValue (byTypeSetting, grouping.getSelectedId() == 2);
        uiSettings().saveIfNeeded();
        refresh();
    };
    addAndMakeVisible (grouping);

    viewport.setViewedComponent (grid.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (9);
    addAndMakeVisible (viewport);
    refresh();
}

PedalBrowser::~PedalBrowser() = default;

void PedalBrowser::fillFilter()
{
    filter.addItem ("All pedals", allId);
    filter.addItem ("Favourites", favouritesId);
    filter.addSectionHeading ("Effect");
    for (int i = 0; i < effectTypes().size(); ++i)
        if (std::any_of (getPedalTypes().begin(), getPedalTypes().end(), [i] (const auto& t) { return effectTypeOf (t.info) == effectTypes()[i]; }))
            filter.addItem (effectTypes()[i], firstTypeId + i);
    filter.addSectionHeading ("Maker");
    const auto makers = allMakers();
    for (int i = 0; i < makers.size(); ++i)
        filter.addItem (makers[i], firstMakerId + i);
    filter.setSelectedId (allId, juce::dontSendNotification);
}

void PedalBrowser::refresh()
{
    const auto chosen = filter.getSelectedId();
    const auto typed = search.getText().trim();
    const auto makers = allMakers();
    const bool byType = grouping.getSelectedId() == 2;

    std::vector<int> shown;
    const auto consider = [&] (int type)
    {
        const bool inFilter = chosen == allId || (chosen == favouritesId && isFavourite (type))
                              || (chosen >= firstMakerId && makerOf (infoOf (type)) == makers[chosen - firstMakerId])
                              || (chosen >= firstTypeId && chosen < firstMakerId && typeNameOf (type) == effectTypes()[chosen - firstTypeId]);
        if (inFilter && (typed.isEmpty() || matchesSearch (infoOf (type), typed)))
            shown.push_back (type);
    };
    for (int i = 0; i < (int) getPedalTypes().size(); ++i)
        consider (i);
    consider (splitterEntry);
    std::sort (shown.begin(), shown.end(), [] (int a, int b) { return infoOf (a).name.compareNatural (infoOf (b).name) < 0; });

    std::vector<std::pair<juce::String, std::vector<int>>> groups;
    if (typed.isNotEmpty())
    {
        // one list, names that start with what was typed first
        std::stable_partition (shown.begin(), shown.end(), [&] (int t) { return infoOf (t).name.startsWithIgnoreCase (typed); });
        groups.push_back ({ shown.empty() ? juce::String() : juce::String ((int) shown.size()) + (shown.size() == 1 ? " match" : " matches"), shown });
    }
    else
    {
        if (chosen == allId)
        {
            std::vector<int> favourites;
            std::copy_if (shown.begin(), shown.end(), std::back_inserter (favourites), isFavourite);
            groups.push_back ({ "Favourites", favourites });
        }
        for (const auto& name : byType ? effectTypes() : makers)
        {
            std::vector<int> members;
            std::copy_if (shown.begin(), shown.end(), std::back_inserter (members), [&] (int t) { return (byType ? typeNameOf (t) : makerOf (infoOf (t))) == name; });
            groups.push_back ({ name, members });
        }
    }
    grid->setContents (groups);
}

std::vector<int> PedalBrowser::getListed() const
{
    std::vector<int> types;
    for (const auto& cell : grid->getCells())
        types.push_back (cell.type);
    return types;
}

void PedalBrowser::setSearch (const juce::String& text)
{
    search.setText (text, false);
    refresh();
}

bool PedalBrowser::isFavourite (int typeIndex) { return favouriteIds().contains (idOf (typeIndex)); }

void PedalBrowser::setFavourite (int typeIndex, bool shouldBe)
{
    auto ids = favouriteIds();
    ids.removeString (idOf (typeIndex));
    if (shouldBe)
        ids.add (idOf (typeIndex));
    ids.removeEmptyStrings();
    uiSettings().setValue (favouritesSetting, ids.joinIntoString (","));
    uiSettings().saveIfNeeded();
    const auto scroll = viewport.getViewPosition();
    refresh();
    viewport.setViewPosition (scroll);
}

void PedalBrowser::setSwapping (const juce::String& pedalName)
{
    setChoosing (pedalName.isEmpty() ? juce::String() : "Click a pedal to replace " + pedalName);
}

void PedalBrowser::setChoosing (const juce::String& what)
{
    swapping = what;
    swapLabel.setText (what, juce::dontSendNotification);
    swapLabel.setVisible (isSwapping());
    cancelButton.setVisible (isSwapping());
    title.setVisible (! isSwapping());
    closeButton.setVisible (! isSwapping());
    resized();
    repaint();
}

void PedalBrowser::showNote (const juce::String& text)
{
    if (isSwapping())
        return;
    swapLabel.setText (text, juce::dontSendNotification);
    swapLabel.setVisible (true);
    title.setVisible (false);
    juce::Component::SafePointer<PedalBrowser> safeThis (this);
    juce::Timer::callAfterDelay (5000, [safeThis]
    {
        if (safeThis != nullptr && ! safeThis->isSwapping())
        {
            safeThis->swapLabel.setVisible (false);
            safeThis->title.setVisible (true);
        }
    });
}

void PedalBrowser::setSplitterAvailable (bool available)
{
    if (std::exchange (splitterAvailable, available) != available)
        grid->repaint();
}

void PedalBrowser::resized()
{
    auto area = getLocalBounds().withTrimmedLeft (1).reduced (8, 0);
    auto header = area.removeFromTop (36);
    closeButton.setBounds (header.removeFromRight (24).withSizeKeepingCentre (22, 22));
    cancelButton.setBounds (getLocalBounds().removeFromTop (36).withTrimmedRight (8).removeFromRight (62).withSizeKeepingCentre (62, 24));
    title.setBounds (header);
    swapLabel.setBounds (header.withTrimmedRight (isSwapping() ? 40 : 0));
    search.setBounds (area.removeFromTop (30));
    area.removeFromTop (6);
    auto row = area.removeFromTop (26);
    grouping.setBounds (row.removeFromRight (108));
    row.removeFromRight (6);
    filter.setBounds (row);
    area.removeFromTop (6);
    viewport.setBounds (area.expanded (6, 0).withTrimmedRight (-1));
}

void PedalBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1c1d20));
    g.setColour (juce::Colours::black);
    g.drawVerticalLine (0, 0.0f, (float) getHeight());
    if (isSwapping())
    {
        g.setColour (Palette::accent.withAlpha (0.14f));
        g.fillRect (getLocalBounds().removeFromTop (36).withTrimmedLeft (1));
    }
}
} // namespace pe
