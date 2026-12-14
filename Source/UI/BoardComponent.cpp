#include "BoardComponent.h"
#include "PedalLookAndFeel.h"
#include "PluginProcessor.h"

namespace pe
{
namespace
{
constexpr int addTileWidth = 110;
constexpr int addTileHeight = 300;

// ---- "Add Pedal" menu folders -------------------------------------------------

/** Effect-type folders, in the order they appear in the menu. */
const juce::StringArray& effectTypeOrder()
{
    static const juce::StringArray order { "Boost & Utility", "Overdrive", "Distortion", "Fuzz",
                                           "Filter", "Modulation", "Pitch", "Delay", "Other" };
    return order;
}

/** Which effect-type folder a pedal goes in. New pedals: add a line here (unlisted ones land in "Other"). */
juce::String effectTypeFor (const juce::String& id)
{
    static const std::map<juce::String, juce::String> types {
        { "cleanboost", "Boost & Utility" },
        { "testdrive", "Boost & Utility" },

        { "hktubefactor", "Overdrive" },
        { "marshallbluesbreaker", "Overdrive" },
        { "bossod3", "Overdrive" },
        { "tkogoxforddrive", "Overdrive" },
        { "lovetonebrownsource", "Overdrive" },
        { "ehxdoublemuff", "Overdrive" },
        { "kloncentaur", "Overdrive" },
        { "tkogeq201", "Overdrive" },

        { "tech21xxl", "Distortion" },
        { "marshallguvnor", "Distortion" },
        { "bixonicexpandora", "Distortion" },
        { "bosshm2", "Distortion" },
        { "fendergodzilla", "Distortion" },

        { "lovetonebigcheese", "Fuzz" },
        { "rogermayeraxisfuzz", "Fuzz" },
        { "rogermayeroctavia", "Fuzz" },
        { "solasoundmk4hybrid", "Fuzz" },
        { "devievershoegazer", "Fuzz" },
        { "zvexfuzzfactory", "Fuzz" },
        { "zvexfuzzfactory7", "Fuzz" },
        { "jhsmuffuletta", "Fuzz" },
        { "ssbsmini", "Fuzz" },

        { "lovetonemeatball", "Filter" },
        { "ehxmicrosynth", "Filter" },

        { "lovetonedoppelganger", "Modulation" },
        { "lovetonewobulator", "Modulation" },
        { "lovetoneringstinger", "Modulation" },
        { "lovetoneflange", "Modulation" },
        { "ehxsmallstone", "Modulation" },
        { "ehxbadstone", "Modulation" },
        { "ehxsmallclone", "Modulation" },
        { "ehxechoflanger", "Modulation" },
        { "eqdrainbowmachine", "Modulation" },

        { "digitechwhammy", "Pitch" },

        { "ibanezde7", "Delay" },
        { "ehxdeluxememoryman", "Delay" },
        { "mtlasmcountto5", "Delay" },
        { "chaseblissmood", "Delay" },
    };
    const auto it = types.find (id);
    return it != types.end() ? it->second : juce::String ("Other");
}

/** The built-in pedals' "maker" text isn't a real brand: they share one folder, listed last. */
juce::String makerFolderFor (const PedalInfo& info)
{
    return (info.maker == "Utility" || info.maker == "Placeholder") ? juce::String ("Utility") : info.maker;
}

/** Remembered across sessions and projects (not saved in presets). */
juce::PropertiesFile& uiSettings()
{
    static juce::PropertiesFile file ([]
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Pedal Emulator";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
        o.folderName = "Pedal Emulator";
        return o;
    }());
    return file;
}

bool sortAddMenuByType() { return uiSettings().getBoolValue ("addMenuByType", false); }
void setSortAddMenuByType (bool byType)
{
    uiSettings().setValue ("addMenuByType", byType);
    uiSettings().saveIfNeeded();
}
} // namespace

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
BoardComponent::BoardComponent (PedalProcessor& p) : processor (p)
{
    addTile.onClick = [this] { showAddMenu(); };
    addTile.setTooltip ("Add a pedal to the end of the chain");
    addAndMakeVisible (addTile);
    rebuild();
}

void BoardComponent::rebuild()
{
    juce::Desktop::getInstance().getAnimator().cancelAllAnimations (false);
    dragging = nullptr;
    pedals.clear();

    const auto chain = processor.getChain();
    for (int i = 0; i < (int) chain.size(); ++i)
    {
        if (processor.getSlotType (chain[(size_t) i]) < 0)
            continue;

        auto* pedal = pedals.add (new PedalComponent (processor, *this, chain[(size_t) i], i));
        addAndMakeVisible (pedal);
    }

    addTile.setEnabled (! processor.isBoardFull());
    addTile.toFront (false);
    layout (nullptr, -1, false);
}

int BoardComponent::getRequiredWidth() const
{
    auto w = sidePad * 2 + addTileWidth;
    for (auto* p : pedals)
        w += p->getWidth() + spacing;
    return w;
}

void BoardComponent::resized()
{
    layout (dragging, dragging != nullptr ? dropIndexFor (*dragging) : -1, false);
}

void BoardComponent::layout (PedalComponent* draggingPedal, int gapIndex, bool animate)
{
    auto& animator = juce::Desktop::getInstance().getAnimator();

    const auto total = getRequiredWidth() - sidePad * 2;
    auto x = juce::jmax (sidePad, (getWidth() - total) / 2);
    const auto centreY = getHeight() / 2;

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

    for (auto* p : pedals)
    {
        if (p == draggingPedal)
            continue;

        if (index == gapIndex && draggingPedal != nullptr)
            x += draggingPedal->getWidth() + spacing;

        place (*p, p->getWidth(), p->getHeight());
        ++index;
    }

    if (draggingPedal != nullptr && gapIndex >= index)
        x += draggingPedal->getWidth() + spacing;

    place (addTile, addTileWidth, addTileHeight);
}

int BoardComponent::dropIndexFor (const PedalComponent& draggingPedal) const
{
    const auto centre = draggingPedal.getBounds().getCentreX();
    int index = 0;
    for (auto* p : pedals)
        if (p != &draggingPedal && p->getChainIndex() != draggingPedal.getChainIndex()
            && (p->getX() + p->getWidth() / 2) < centre)
            ++index;
    return index;
}

void BoardComponent::beginDrag (PedalComponent& pedal, const juce::MouseEvent& e)
{
    dragging = &pedal;
    dragStarted = false;
    dragOffsetX = e.x - pedal.getX();
}

void BoardComponent::continueDrag (PedalComponent& pedal, const juce::MouseEvent& e)
{
    if (dragging != &pedal)
        return;

    if (! dragStarted)
    {
        if (e.getDistanceFromDragStart() < 4)
            return;

        dragStarted = true;
        pedal.toFront (false);
        pedal.setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    }

    const auto maxX = juce::jmax (0, getWidth() - pedal.getWidth());
    pedal.setTopLeftPosition (juce::jlimit (0, maxX, e.x - dragOffsetX), pedal.getY());
    layout (&pedal, dropIndexFor (pedal), true);
}

void BoardComponent::endDrag (PedalComponent& pedal, const juce::MouseEvent&)
{
    if (dragging != &pedal)
        return;

    pedal.setMouseCursor (juce::MouseCursor::NormalCursor);
    const auto from = pedal.getChainIndex();
    const auto to = dragStarted ? dropIndexFor (pedal) : from;
    dragging = nullptr;
    dragStarted = false;

    if (to != from)
        processor.movePedal (from, to); // the editor rebuilds the board on its next timer tick
    else
        layout (nullptr, -1, true);
}

void BoardComponent::showAddMenu()
{
    // Pedals go into submenus by manufacturer or by effect type; menu ids are type index + 1.
    constexpr int sortByMakerId = 100000, sortByTypeId = 100001;
    const bool byType = sortAddMenuByType();
    const auto& types = getPedalTypes();

    juce::StringArray folders;
    if (byType)
    {
        for (const auto& t : effectTypeOrder())
            folders.add (t);
    }
    else
    {
        for (const auto& t : types)
            folders.addIfNotAlreadyThere (makerFolderFor (t.info));
        folders.sortNatural();
        folders.move (folders.indexOf ("Utility"), -1); // built-ins last
    }

    juce::PopupMenu menu;
    menu.addSectionHeader ("Sort by");
    menu.addItem (sortByMakerId, "Manufacturer", true, ! byType);
    menu.addItem (sortByTypeId, "Effect Type", true, byType);
    menu.addSeparator();

    for (const auto& folder : folders)
    {
        std::vector<int> members;
        for (int i = 0; i < (int) types.size(); ++i)
            if ((byType ? effectTypeFor (types[(size_t) i].info.id) : makerFolderFor (types[(size_t) i].info)) == folder)
                members.push_back (i);
        if (members.empty())
            continue;

        std::sort (members.begin(), members.end(), [&types] (int a, int b)
                   { return types[(size_t) a].info.name.compareNatural (types[(size_t) b].info.name) < 0; });

        juce::PopupMenu sub;
        for (const auto i : members)
        {
            const auto& info = types[(size_t) i].info;
            sub.addItem (i + 1, byType ? info.name + "   (" + info.maker + ")" : info.name);
        }
        menu.addSubMenu (folder, sub);
    }

    juce::Component::SafePointer<BoardComponent> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addTile),
                        [safeThis] (int result)
                        {
                            if (safeThis == nullptr || result <= 0)
                                return;
                            if (result == sortByMakerId || result == sortByTypeId)
                            {
                                // switch the sort and show the menu again, re-sorted
                                setSortAddMenuByType (result == sortByTypeId);
                                safeThis->showAddMenu();
                                return;
                            }
                            safeThis->processor.addPedal (result - 1);
                        });
}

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
}
} // namespace pe
