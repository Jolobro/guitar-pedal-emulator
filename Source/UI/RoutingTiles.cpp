#include "RoutingTiles.h"
#include "BoardComponent.h"
#include "PanelFonts.h"
#include "PedalLookAndFeel.h"
#include "PluginProcessor.h"

namespace pe
{
namespace
{
const juce::Colour boxColour { 0xff2b2d33 }, ink { 0xfff2efe6 };

/** A smooth cable from one point to another, level at both ends. */
juce::Path cable (juce::Point<float> from, juce::Point<float> to)
{
    juce::Path p;
    const auto middle = (from.x + to.x) * 0.5f;
    p.startNewSubPath (from);
    p.cubicTo (middle, from.y, middle, to.y, to.x, to.y);
    return p;
}

void drawCable (juce::Graphics& g, const juce::Path& p, juce::Colour c)
{
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.strokePath (p, juce::PathStrokeType (5.0f), juce::AffineTransform::translation (0.0f, 1.5f));
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (3.0f));
}
} // namespace

RoutingTile::RoutingTile (PedalProcessor& p, BoardComponent& b, int itemCode, int indexInRow)
    : BoardItem (b, itemCode, indexInRow), processor (p)
{
    removeButton.setTooltip ("Remove the Splitter and the Mixer");
    removeButton.onClick = [this] { processor.removePedalAt (getIndex()); };
    addAndMakeVisible (removeButton);
}

void RoutingTile::setUp (Dial& dial, int control, juce::Colour pointer, const juce::String& help)
{
    auto* param = processor.apvts.getParameter (PedalProcessor::splitParamId (control));
    dial.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
    dial.slider.getProperties().set ("knobStyle", "davies");
    dial.slider.getProperties().set ("pointerColour", (juce::int64) pointer.getARGB());
    dial.attachment = std::make_unique<juce::SliderParameterAttachment> (*param, dial.slider);
    dial.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    dial.slider.setPopupDisplayEnabled (true, true, nullptr);
    dial.slider.setTooltip (help);
    setModTarget (dial.slider, ModTarget::split (control));
    addAndMakeVisible (dial.slider);
}

void RoutingTile::setUp (ToggleSwitch& toggle, std::unique_ptr<juce::ButtonParameterAttachment>& attachment, int control,
                         const juce::String& off, const juce::String& on, const juce::String& help)
{
    toggle.getProperties().set ("offText", off);
    toggle.getProperties().set ("onText", on);
    toggle.getProperties().set ("slideH", true); // the tile prints the two positions itself
    toggle.setTooltip (help);
    setModTarget (toggle, ModTarget::split (control));
    attachment = std::make_unique<juce::ButtonParameterAttachment> (*processor.apvts.getParameter (PedalProcessor::splitParamId (control)), toggle);
    toggle.onStateChange = [this] { repaint(); };
    addAndMakeVisible (toggle);
}

void RoutingTile::resized() { removeButton.setBounds (getWidth() - 22, 4, 18, 18); }

void RoutingTile::label (juce::Graphics& g, const juce::String& text, juce::Point<float> centre, juce::Colour c, float size, float width)
{
    g.setColour (c);
    g.setFont (juce::Font (juce::FontOptions (size, juce::Font::bold)));
    g.drawFittedText (text, juce::Rectangle<float> (width, size + 5.0f).withCentre (centre).toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

void RoutingTile::paintBox (juce::Graphics& g, const juce::String& name) const
{
    const auto body = getLocalBounds().toFloat().reduced (2.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 14, { 0, 6 }).drawForRectangle (g, body.toNearestInt());
    g.setGradientFill (juce::ColourGradient (boxColour.brighter (0.18f), body.getX(), body.getY(), boxColour.darker (0.25f), body.getX(), body.getBottom(), false));
    g.fillRoundedRectangle (body, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (body.reduced (1.0f), 9.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (body, 10.0f, 1.5f);
    for (auto pt : { body.getTopLeft() + juce::Point<float> (9, 9), body.getBottomLeft() + juce::Point<float> (9, -9), body.getBottomRight() + juce::Point<float> (-9, -9) })
    {
        g.setColour (juce::Colour (0xff9a9ca0));
        g.fillEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f);
        g.setColour (juce::Colour (0xff3c3d40));
        g.drawLine (pt.x - 2.5f, pt.y - 2.5f, pt.x + 2.5f, pt.y + 2.5f, 1.0f);
    }
    g.setColour (ink);
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText (name, getLocalBounds().removeFromBottom (46).withTrimmedBottom (18), juce::Justification::centred);
}

//==============================================================================
SplitterTile::SplitterTile (PedalProcessor& p, BoardComponent& b, int indexInRow) : RoutingTile (p, b, BoardRow::splitter, indexInRow)
{
    setUp (frequency, PedalProcessor::splitFrequency, juce::Colour (0xfff4f4f0), "Crossover: with LOWS / HIGHS, everything below this goes to path A and everything above it to path B.");
    setUp (mode, modeAttachment, PedalProcessor::splitMode, "FULL", "LOWS / HIGHS",
           "Mode: FULL sends the whole signal down both paths. LOWS / HIGHS sends the lows to A and the highs to B, to keep a bass clean at the bottom while its top is distorted, say.");
    setSize (splitterWidth, height);
}

void SplitterTile::resized()
{
    RoutingTile::resized();
    frequency.slider.setBounds (juce::Rectangle<int> (52, 52).withCentre ({ getWidth() / 2, 52 }));
    mode.setBounds (juce::Rectangle<int> (60, 26).withCentre ({ getWidth() / 2, 122 }));
}

void SplitterTile::paint (juce::Graphics& g)
{
    paintBox (g, "SPLITTER");
    const auto cx = (float) getWidth() * 0.5f;
    const bool crossover = isCrossover();
    frequency.slider.setAlpha (crossover ? 1.0f : 0.45f);
    label (g, "CROSSOVER", { cx, 90 }, ink.withAlpha (crossover ? 1.0f : 0.45f));
    label (g, "FULL", { cx - 44.0f, 122 }, ink.withAlpha (crossover ? 0.45f : 1.0f), 11.0f, 36.0f);
    label (g, "L / H", { cx + 44.0f, 122 }, ink.withAlpha (crossover ? 1.0f : 0.45f), 11.0f, 36.0f);

    // one cable in, two out
    const juce::Point<float> in (12, 198), fork (54, 198), a ((float) getWidth() - 12.0f, 168), b ((float) getWidth() - 12.0f, 228);
    drawCable (g, cable (fork, b), pathColourB);
    drawCable (g, cable (fork, a), pathColourA);
    juce::Path line;
    line.startNewSubPath (in);
    line.lineTo (fork);
    drawCable (g, line, juce::Colour (0xffd9d9d4));
    label (g, crossover ? "A  LOWS" : "A", { crossover ? 84.0f : 104.0f, 154 }, pathColourA, 13.0f, 80.0f);
    label (g, crossover ? "B  HIGHS" : "B", { crossover ? 84.0f : 104.0f, 243 }, pathColourB, 13.0f, 80.0f);
}

//==============================================================================
MixerTile::MixerTile (PedalProcessor& p, BoardComponent& b, int indexInRow) : RoutingTile (p, b, BoardRow::mixer, indexInRow)
{
    setUp (blend, PedalProcessor::mixBlend, juce::Colour (0xfff4f4f0), "Blend: how much of each path you hear, from only A on the left to only B on the right.");
    setUp (panA, PedalProcessor::mixPanA, pathColourA, "Pan A: moves path A to the left or right.");
    setUp (panB, PedalProcessor::mixPanB, pathColourB, "Pan B: moves path B to the left or right.");
    setUp (flip, flipAttachment, PedalProcessor::mixFlipB, "OFF", "ON",
           "Flip B: turns path B upside down. Some pedals invert the signal; if the blend sounds thin or hollow, try it.");
    setSize (mixerWidth, height);
}

void MixerTile::resized()
{
    RoutingTile::resized();
    const auto cx = getWidth() / 2;
    blend.slider.setBounds (juce::Rectangle<int> (62, 62).withCentre ({ cx, 56 }));
    panA.slider.setBounds (juce::Rectangle<int> (38, 38).withCentre ({ 38, 138 }));
    panB.slider.setBounds (juce::Rectangle<int> (38, 38).withCentre ({ getWidth() - 38, 138 }));
    flip.setBounds (juce::Rectangle<int> (50, 26).withCentre ({ cx, 138 }));
}

void MixerTile::paint (juce::Graphics& g)
{
    paintBox (g, "MIXER");
    const auto w = (float) getWidth(), cx = w * 0.5f;

    // the knob's scale: A's side and B's side
    const juce::Point<float> c (cx, 56);
    for (const bool right : { false, true })
    {
        juce::Path arc;
        const auto from = juce::degreesToRadians (right ? 4.0f : -135.0f), to = juce::degreesToRadians (right ? 135.0f : -4.0f);
        arc.addCentredArc (c.x, c.y, 37.0f, 37.0f, 0.0f, from, to, true);
        g.setColour (right ? pathColourB : pathColourA);
        g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    label (g, "A", { cx - 40.0f, 88 }, pathColourA, 14.0f, 20.0f);
    label (g, "B", { cx + 40.0f, 88 }, pathColourB, 14.0f, 20.0f);
    label (g, "BLEND", { cx, 99 }, ink);
    label (g, "PAN A", { 38, 168 }, pathColourA);
    label (g, "PAN B", { w - 38.0f, 168 }, pathColourB);
    label (g, "FLIP B", { cx, 168 }, flip.getToggleState() ? pathColourB : ink.withAlpha (0.7f));

    // two cables in, one out
    const juce::Point<float> a (12, 194), b (12, 236), join (w - 62.0f, 215), out (w - 12.0f, 215);
    drawCable (g, cable (b, join), pathColourB);
    drawCable (g, cable (a, join), pathColourA);
    juce::Path line;
    line.startNewSubPath (join);
    line.lineTo (out);
    drawCable (g, line, juce::Colour (0xffd9d9d4));
}

//==============================================================================
ReceiveTile::ReceiveTile (PedalProcessor& p, BoardComponent& b, int itemCode, int indexInRow, juce::Colour cableColour)
    : BoardItem (b, itemCode, indexInRow), colour (cableColour)
{
    setTooltip ("RECEIVE: the end of the " + p.getItemName (BoardRow::ownerOf (itemCode)) + "'s loop. Every pedal between the two is fed back into itself. "
                "Drag this to put more pedals in the loop or fewer, or drag pedals in and out.");
    setSize (width, height);
}

void ReceiveTile::paint (juce::Graphics& g)
{
    // a slice of the pedal's own white box, with the jack its loop comes back to
    const juce::Colour print (0xff939598);
    const auto body = getLocalBounds().toFloat().reduced (2.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 14, { 0, 6 }).drawForRectangle (g, body.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffafaf8), 0.0f, body.getY(), juce::Colour (0xffdcdcd9), 0.0f, body.getBottom(), false));
    g.fillRoundedRectangle (body, 8.0f);

    const juce::Point<float> jack (body.getCentreX(), 214.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path shape;
        shape.addRoundedRectangle (body.reduced (4.0f), 5.0f);
        g.reduceClipRegion (shape);
        juce::Path burst;
        for (int i = 0; i < 15; ++i) // rays into the jack, thinner towards the top
        {
            const auto a = juce::degreesToRadians (-104.0f + 14.0f * (float) i), half = juce::degreesToRadians (3.6f);
            if (a > juce::degreesToRadians (-30.0f) && a < juce::degreesToRadians (32.0f)) // (the name is there)
                continue;
            burst.addTriangle (jack, jack.getPointOnCircumference (150.0f, a - half), jack.getPointOnCircumference (150.0f, a + half));
        }
        g.setColour (print.withAlpha (0.75f));
        g.fillPath (burst);
        g.setColour (juce::Colour (0xffefefec));
        g.fillEllipse (juce::Rectangle<float> (46.0f, 46.0f).withCentre (jack));
    }
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (body, 8.0f, 1.5f);

    // the plug, and its cable off to the pedal
    const auto disc = [&g] (juce::Point<float> c, float r, juce::Colour light, juce::Colour dark)
    {
        g.setGradientFill (juce::ColourGradient (light, c.x - r * 0.5f, c.y - r, dark, c.x + r * 0.5f, c.y + r, false));
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    };
    juce::Path hex;
    hex.addPolygon (jack, 6, 19.0f, 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9dadd), 0.0f, jack.y - 19.0f, juce::Colour (0xff77797d), 0.0f, jack.y + 19.0f, false));
    g.fillPath (hex);
    g.setColour (juce::Colour (0xff3a3b3e));
    g.strokePath (hex, juce::PathStrokeType (1.0f));
    juce::Path line;
    line.startNewSubPath (jack);
    line.lineTo (jack.x, body.getBottom());
    drawCable (g, line, colour);
    disc (jack, 11.5f, colour.brighter (0.5f), colour.darker (0.5f));
    disc (jack, 6.0f, colour.brighter (0.2f), colour.darker (0.9f));

    // the name reads down the side, as on the pedal
    const auto down = [&g] (const juce::String& text, float size, juce::Point<float> centre, juce::Colour c)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi, centre.x, centre.y));
        g.setColour (c);
        g.setFont (panelFont ("Helvetica Neue", size, juce::Font::bold));
        g.drawText (text, juce::Rectangle<float> (170.0f, 24.0f).withCentre (centre), juce::Justification::centred);
    };
    down ("RECEIVE", 21.0f, { body.getCentreX() + 6.0f, 88.0f }, juce::Colour (0xff5b5d61));
    down ("(from fx)", 13.0f, { body.getCentreX() - 14.0f, 88.0f }, juce::Colour (0xff77797d));
}

//==============================================================================
EmptyLoopTile::EmptyLoopTile (juce::Colour c) : Button ("Add to the loop"), colour (c)
{
    setTooltip ("The loop is empty. Drag pedals in here, or click to choose one.");
}

void EmptyLoopTile::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    const auto bounds = getLocalBounds().toFloat().reduced (3.0f);
    const auto lit = isMouseOver || isButtonDown;
    g.setColour (colour.withAlpha (lit ? 0.22f : 0.1f));
    g.fillRoundedRectangle (bounds, 10.0f);
    juce::Path outline, dashed;
    outline.addRoundedRectangle (bounds, 10.0f);
    const float dashes[] = { 6.0f, 5.0f };
    juce::PathStrokeType (1.5f).createDashedStroke (dashed, outline, dashes, 2);
    g.setColour (colour.brighter (lit ? 0.5f : 0.15f));
    g.fillPath (dashed);

    // round and back in again
    const auto c = bounds.getCentre().translated (0.0f, -22.0f);
    juce::Path arc, arrow;
    arc.addCentredArc (c.x, c.y, 17.0f, 17.0f, 0.0f, juce::degreesToRadians (-150.0f), juce::degreesToRadians (110.0f), true);
    g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    arrow.addTriangle (c.getPointOnCircumference (18.0f, juce::degreesToRadians (148.0f)), c.getPointOnCircumference (25.5f, juce::degreesToRadians (106.0f)),
                       c.getPointOnCircumference (8.5f, juce::degreesToRadians (106.0f)));
    g.fillPath (arrow);

    g.setColour (juce::Colour (0xffe6e6e6).withAlpha (lit ? 1.0f : 0.85f));
    g.setFont (juce::Font (juce::FontOptions (14.0f, juce::Font::bold)));
    g.drawText ("LOOP", bounds.withTop (c.y + 28.0f).withHeight (18.0f), juce::Justification::centred);
    g.setFont (juce::Font (juce::FontOptions (12.5f)));
    g.drawFittedText ("Drop pedals\nin here", bounds.withTop (c.y + 48.0f).withHeight (34.0f).toNearestInt(), juce::Justification::centred, 2);
}
} // namespace pe
