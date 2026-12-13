#include "BoardComponent.h"
#include "PedalLookAndFeel.h"
#include "PluginProcessor.h"

namespace pe
{
namespace
{
constexpr int addTileWidth = 110;
constexpr int addTileHeight = 300;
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
    juce::PopupMenu menu;
    const auto& types = getPedalTypes();
    for (int i = 0; i < (int) types.size(); ++i)
        menu.addItem (i + 1, types[(size_t) i].info.name + "   (" + types[(size_t) i].info.maker + ")");

    juce::Component::SafePointer<BoardComponent> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addTile),
                        [safeThis] (int result)
                        {
                            if (safeThis != nullptr && result > 0)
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
