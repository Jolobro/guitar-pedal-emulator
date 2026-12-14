#include "PedalComponent.h"
#include "BoardComponent.h"
#include "PedalLookAndFeel.h"
#include "PedalPanels.h"
#include "PluginProcessor.h"

namespace pe
{
namespace
{
constexpr int knobSize = 50;
constexpr int knobCellW = 62;
constexpr int knobCellH = 76;
constexpr int topPad = 22;
} // namespace

//==============================================================================
static void drawHorizontalSlide (juce::Graphics&, juce::Point<float> centre, int positions, int index, bool hover);

void Footswitch::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    const auto bounds = getLocalBounds().toFloat();
    if ((bool) getProperties().getWithDefault ("treadle", false))
    {
        // the whole treadle is the switch: just a hint of light when hovered or pressed
        if (isMouseOver || isButtonDown)
        {
            g.setColour ((isButtonDown ? juce::Colours::black : juce::Colours::white).withAlpha (isButtonDown ? 0.12f : 0.06f));
            g.fillRoundedRectangle (bounds.reduced (2.0f), 8.0f);
        }
        return;
    }
    const auto r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 2.0f;
    const auto c = bounds.getCentre();

    // hex nut
    juce::Path nut;
    nut.addPolygon (c, 6, r, 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcfd0d3), c.x, c.y - r, juce::Colour (0xff6c6e72), c.x, c.y + r, false));
    g.fillPath (nut);
    g.setColour (juce::Colour (0xff3a3b3e));
    g.strokePath (nut, juce::PathStrokeType (1.0f));

    // domed cap
    const auto capR = r * (isButtonDown ? 0.66f : 0.7f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (isMouseOver ? 0xfff4f5f7 : 0xffe6e7ea), c.x - capR * 0.4f, c.y - capR * 0.6f,
                                             juce::Colour (0xff7d7f84), c.x + capR * 0.5f, c.y + capR, true));
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (juce::Colour (0xff505155));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
}

//==============================================================================
void ToggleSwitch::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    const auto b = getLocalBounds().toFloat();
    const auto c = b.getCentre();
    const bool on = getToggleState();

    if ((bool) getProperties().getWithDefault ("batH", false))
    {
        // a mini toggle lying sideways: the lever leans left or right; the art prints the names
        const bool left = (bool) getProperties().getWithDefault ("onLeft", false) ? on : ! on;
        juce::Path nut;
        nut.addPolygon (c, 6, 9.0f, 0.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd5d6d9), c.x, c.y - 9, juce::Colour (0xff66686c), c.x, c.y + 9, false));
        g.fillPath (nut);
        g.setColour (juce::Colour (0xff3a3b3e));
        g.strokePath (nut, juce::PathStrokeType (1.0f));
        g.setColour (juce::Colour (0xff2a2b2e));
        g.fillEllipse (c.x - 4.5f, c.y - 4.5f, 9.0f, 9.0f);
        const auto tip = juce::Point<float> (c.x + (left ? -15.0f : 15.0f), c.y - 2.0f);
        juce::Path lever;
        lever.startNewSubPath (c);
        lever.lineTo (tip);
        g.setColour (juce::Colour (isMouseOver ? 0xfff2f3f5 : 0xffc9cbcf));
        g.strokePath (lever, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f7), tip.x - 3, tip.y - 3, juce::Colour (0xff7d7f84), tip.x + 4, tip.y + 4, true));
        g.fillEllipse (tip.x - 4.0f, tip.y - 4.0f, 8.0f, 8.0f);
        return;
    }

    if ((bool) getProperties().getWithDefault ("slideH", false))
    {
        const bool left = (bool) getProperties().getWithDefault ("onLeft", false) ? on : ! on;
        drawHorizontalSlide (g, c, 2, left ? 0 : 1, isMouseOver);
        return;
    }
    if ((bool) getProperties().getWithDefault ("slide", false))
    {
        // a miniature slide switch: dark slot, black ribbed actuator, up when on
        const auto slot = juce::Rectangle<float> (12.0f, 30.0f).withCentre (c);
        g.setColour (juce::Colour (0xff141416));
        g.fillRoundedRectangle (slot, 2.0f);
        g.setColour (juce::Colour (0xff8a8c90));
        g.drawRoundedRectangle (slot, 2.0f, 1.0f);
        const auto knob = juce::Rectangle<float> (10.0f, 14.0f).withCentre ({ c.x, c.y + (on ? -7.0f : 7.0f) });
        g.setGradientFill (juce::ColourGradient (juce::Colour (isMouseOver ? 0xff5a5a5e : 0xff3e3e42), knob.getX(), knob.getY(),
                                                 juce::Colour (0xff0a0a0b), knob.getRight(), knob.getBottom(), false));
        g.fillRoundedRectangle (knob, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        for (int i = 1; i < 4; ++i)
            g.drawHorizontalLine ((int) (knob.getY() + knob.getHeight() * (float) i / 4.0f), knob.getX() + 2.0f, knob.getRight() - 2.0f);
        return;
    }

    // threaded bushing and hex nut
    juce::Path nut;
    nut.addPolygon (c, 6, 11.0f, 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd5d6d9), c.x, c.y - 11, juce::Colour (0xff66686c), c.x, c.y + 11, false));
    g.fillPath (nut);
    g.setColour (juce::Colour (0xff3a3b3e));
    g.strokePath (nut, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colour (0xff2a2b2e));
    g.fillEllipse (c.x - 5.5f, c.y - 5.5f, 11.0f, 11.0f);

    // bat lever, pointing up when on
    const auto tip = juce::Point<float> (c.x, c.y + (on ? -20.0f : 20.0f));
    juce::Path lever;
    lever.startNewSubPath (c);
    lever.lineTo (tip);
    g.setColour (juce::Colour (isMouseOver ? 0xfff2f3f5 : 0xffc9cbcf));
    g.strokePath (lever, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f7), tip.x - 3, tip.y - 3, juce::Colour (0xff7d7f84), tip.x + 4, tip.y + 4, true));
    g.fillEllipse (tip.x - 4.5f, tip.y - 4.5f, 9.0f, 9.0f);

    g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
    g.setColour (juce::Colour ((juce::uint32) (juce::int64) getProperties().getWithDefault ("ink", (juce::int64) 0x8cffffff)));
    const auto text = on ? getProperties().getWithDefault ("onText", "ON").toString() : getProperties().getWithDefault ("offText", "OFF").toString();
    g.drawFittedText (text.toUpperCase(), b.withTrimmedLeft (b.getWidth() * 0.5f + 10.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.5f);
}

//==============================================================================
namespace
{
void drawToggle (juce::Graphics& g, juce::Point<float> c, float leverDy, bool hover)
{
    juce::Path nut;
    nut.addPolygon (c, 6, 11.0f, 0.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd5d6d9), c.x, c.y - 11, juce::Colour (0xff66686c), c.x, c.y + 11, false));
    g.fillPath (nut);
    g.setColour (juce::Colour (0xff3a3b3e));
    g.strokePath (nut, juce::PathStrokeType (1.0f));
    g.setColour (juce::Colour (0xff2a2b2e));
    g.fillEllipse (c.x - 5.5f, c.y - 5.5f, 11.0f, 11.0f);

    const auto tip = juce::Point<float> (c.x, c.y + leverDy);
    juce::Path lever;
    lever.startNewSubPath (c);
    lever.lineTo (tip);
    g.setColour (juce::Colour (hover ? 0xfff2f3f5 : 0xffc9cbcf));
    g.strokePath (lever, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f7), tip.x - 3, tip.y - 3, juce::Colour (0xff7d7f84), tip.x + 4, tip.y + 4, true));
    g.fillEllipse (tip.x - 4.5f, tip.y - 4.5f, 9.0f, 9.0f);
}
} // namespace

/** A miniature horizontal slide switch: n positions, the actuator at `index` (0 = left). */
static void drawHorizontalSlide (juce::Graphics& g, juce::Point<float> c, int n, int index, bool hover)
{
    const auto slotW = n == 3 ? 40.0f : 30.0f;
    const auto slot = juce::Rectangle<float> (slotW, 13.0f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRoundedRectangle (slot.translated (0.0f, 1.5f).expanded (1.0f), 2.0f);
    g.setColour (juce::Colour (0xff141416));
    g.fillRoundedRectangle (slot, 2.0f);
    const auto knobW = slotW / (float) n + 2.0f;
    const auto x = slot.getX() + 1.0f + (slot.getWidth() - 2.0f - knobW) * (float) index / (float) juce::jmax (1, n - 1);
    const auto knob = juce::Rectangle<float> (x, slot.getY() + 1.0f, knobW, slot.getHeight() - 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (hover ? 0xff5a5a5e : 0xff3e3e42), knob.getX(), knob.getY(),
                                             juce::Colour (0xff0a0a0b), knob.getRight(), knob.getBottom(), false));
    g.fillRoundedRectangle (knob, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    for (int i = 1; i < 4; ++i)
        g.drawVerticalLine ((int) (knob.getX() + knob.getWidth() * (float) i / 4.0f), knob.getY() + 2.0f, knob.getBottom() - 2.0f);
}

ThreeWaySwitch::ThreeWaySwitch (juce::RangedAudioParameter& param, std::array<juce::String, 3> newNames)
    : names (std::move (newNames)),
      attachment (param, [this] (float v) { value = v; repaint(); })
{
    attachment.sendInitialUpdate();
}

void ThreeWaySwitch::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    if ((bool) getProperties().getWithDefault ("slideH", false))
    {
        drawHorizontalSlide (g, b.getCentre(), 3, position(), isMouseOver());
        return;
    }
    const bool leverOnly = (bool) getProperties().getWithDefault ("leverOnly", false);
    const auto c = leverOnly ? b.getCentre() : juce::Point<float> (b.getX() + 20.0f, b.getCentreY());
    const auto pos = position();
    // top = 2 (lever up), centre = 1 (lever pointing at you, drawn short), bottom = 0
    drawToggle (g, c, pos == 2 ? -20.0f : (pos == 0 ? 20.0f : -3.0f), isMouseOver());
    if (leverOnly)
        return;

    g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
    const auto text = b.withTrimmedLeft (34.0f);
    const float ys[] = { c.y + 14.0f, c.y, c.y - 14.0f }; // bottom, middle, top
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (juce::Colours::white.withAlpha (i == pos ? 0.95f : 0.35f));
        g.drawFittedText (names[(size_t) i].toUpperCase(), text.withHeight (12.0f).withCentre ({ text.getCentreX(), ys[i] }).toNearestInt(),
                          juce::Justification::centredLeft, 1, 0.7f);
    }
}

void ThreeWaySwitch::mouseDown (const juce::MouseEvent& e)
{
    const auto up = (bool) getProperties().getWithDefault ("slideH", false) ? e.position.x > (float) getWidth() * 0.5f
                                                                           : e.position.y < (float) getHeight() * 0.5f;
    const auto next = juce::jlimit (0, 2, position() + (up ? 1 : -1));
    attachment.setValueAsCompleteGesture ((float) next * 0.5f);
}

//==============================================================================
RotarySwitch::RotarySwitch (juce::RangedAudioParameter& param, std::vector<juce::String> newNames, juce::Colour textColour)
    : names (std::move (newNames)), ink (textColour),
      attachment (param, [this] (float v) { value = v; repaint(); })
{
    attachment.sendInitialUpdate();
}

void RotarySwitch::paint (juce::Graphics& g)
{
    const auto panelKnob = getProperties()["panelKnob"].toString();
    if (panelKnob.isNotEmpty())
    {
        // the panel's own knob; the art prints the positions round it
        const auto kb = getLocalBounds().toFloat().reduced (2.0f);
        const auto deg = (float) getProperties()["firstDeg"] + (float) getProperties()["stepDeg"] * (float) position();
        PedalLookAndFeel::drawPanelKnob (g, panelKnob, kb.getCentre(), juce::jmin (kb.getWidth(), kb.getHeight()) * 0.5f,
                                         juce::degreesToRadians (deg), juce::Colour (0xfff4f4f0), isMouseOver());
        return;
    }
    const auto b = getLocalBounds().toFloat();
    const auto knobArea = b.getHeight() - 12.0f; // the position name sits under the knob
    const auto r = juce::jmin (b.getWidth(), knobArea) * 0.5f / 1.85f;
    const auto c = juce::Point<float> (b.getCentreX(), b.getY() + knobArea * 0.5f + 1.0f);
    const auto n = juce::jmax (2, count());
    const auto pos = position();

    // positions spread over 120 degrees (fewer positions) up to 210 degrees, centred on 12 o'clock
    const auto span = juce::degreesToRadians (juce::jmin (210.0f, 60.0f * (float) (n - 1)));
    auto angleFor = [&] (int i) { return -span * 0.5f + span * (float) i / (float) (n - 1); };

    // printed tick marks
    for (int i = 0; i < n; ++i)
    {
        const auto a = angleFor (i);
        const auto dir = juce::Point<float> (std::sin (a), -std::cos (a));
        g.setColour (ink.withAlpha (i == pos ? 0.95f : 0.45f));
        g.drawLine (juce::Line<float> (c + dir * (r * 1.62f), c + dir * (r * 1.85f)), i == pos ? 2.2f : 1.4f);
    }

    PedalLookAndFeel::drawChickenHead (g, c, r, angleFor (pos), isMouseOver());

    // current position name
    if (pos < count())
    {
        g.setFont (juce::Font (juce::FontOptions (9.0f, juce::Font::bold)));
        g.setColour (ink.withAlpha (0.92f));
        g.drawFittedText (names[(size_t) pos].toUpperCase(), b.withTop (b.getBottom() - 12.0f).toNearestInt(),
                          juce::Justification::centred, 1, 0.8f);
    }
}

void RotarySwitch::step (int delta)
{
    const auto next = juce::jlimit (0, juce::jmax (0, count() - 1), position() + delta);
    if (next != position())
        attachment.setValueAsCompleteGesture (rotaryValue (next, count()));
}

void RotarySwitch::mouseDown (const juce::MouseEvent& e)
{
    step (e.position.x >= (float) getWidth() * 0.5f ? 1 : -1);
}

void RotarySwitch::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    wheelAccumulator += wheel.deltaY;
    if (std::abs (wheelAccumulator) >= 0.12f)
    {
        step (wheelAccumulator > 0.0f ? 1 : -1);
        wheelAccumulator = 0.0f;
    }
}

//==============================================================================
ExpressionTreadle::ExpressionTreadle (juce::RangedAudioParameter& param, juce::Colour plateColour, juce::String logoText)
    : plate (plateColour), logo (std::move (logoText)),
      attachment (param, [this] (float v) { value = v; repaint(); })
{
    attachment.sendInitialUpdate();
}

void ExpressionTreadle::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const auto v = juce::jlimit (0.0f, 1.0f, value);

    // the rubber-topped treadle; the end pressed down falls into shadow, the raised end catches light
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (b.translated (0.0f, 3.0f), 9.0f);
    const auto lit = juce::Colour (0xff2c2c2f), dim = juce::Colour (0xff0b0b0c);
    g.setGradientFill (juce::ColourGradient (v > 0.5f ? dim.interpolatedWith (lit, 1.0f - v) : lit, b.getCentreX(), b.getY(),
                                             v > 0.5f ? lit : dim.interpolatedWith (lit, v), b.getCentreX(), b.getBottom(), false));
    g.fillRoundedRectangle (b, 9.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawRoundedRectangle (b.reduced (1.5f), 8.0f, 1.2f);

    // the inset plate with the logo printed down it
    if (! plate.isTransparent())
    {
        const auto p = b.reduced (b.getWidth() * 0.28f, b.getHeight() * 0.13f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (p.expanded (2.0f), 4.0f);
        g.setGradientFill (juce::ColourGradient (plate.brighter (0.15f), p.getX(), p.getY(), plate.darker (0.25f), p.getRight(), p.getBottom(), false));
        g.fillRoundedRectangle (p, 3.0f);
        if (logo.isNotEmpty())
        {
            // blocky outline letters reading bottom to top, as on the Whammy's plate
            juce::GlyphArrangement ga;
            ga.addFittedText (juce::Font (juce::FontOptions ("Arial Black", p.getWidth() * 0.86f, juce::Font::bold)), logo.toUpperCase(),
                              0.0f, 0.0f, p.getHeight() * 0.92f, p.getWidth() * 0.9f, juce::Justification::centred, 1);
            juce::Path path;
            ga.createPath (path);
            path.applyTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi)
                                     .translated (p.getCentreX() - p.getWidth() * 0.45f, p.getBottom() - p.getHeight() * 0.04f));
            g.setColour (juce::Colour (0xffe9eaec));
            g.strokePath (path, juce::PathStrokeType (2.2f));
            g.setColour (plate.darker (0.1f));
            g.fillPath (path);
        }
    }

    // where the foot is: a small travel scale up the left edge, toe at the top
    const auto scale = juce::Rectangle<float> (b.getX() + 7.0f, b.getY() + b.getHeight() * 0.12f, 4.0f, b.getHeight() * 0.76f);
    g.setColour (juce::Colours::white.withAlpha (isMouseOverOrDragging() ? 0.22f : 0.12f));
    g.fillRoundedRectangle (scale, 2.0f);
    const auto y = scale.getBottom() - v * scale.getHeight();
    g.setColour (juce::Colour (0xffff4a3a).withAlpha (0.9f));
    g.fillRoundedRectangle (juce::Rectangle<float> (8.0f, 4.0f).withCentre ({ scale.getCentreX(), y }), 2.0f);
}

void ExpressionTreadle::mouseDown (const juce::MouseEvent&)
{
    dragStart = value;
    attachment.beginGesture();
}

void ExpressionTreadle::mouseDrag (const juce::MouseEvent& e)
{
    const auto travel = juce::jmax (40.0f, (float) getHeight() * 0.7f);
    attachment.setValueAsPartOfGesture (juce::jlimit (0.0f, 1.0f, dragStart - (float) e.getDistanceFromDragStartY() / travel));
}

void ExpressionTreadle::mouseUp (const juce::MouseEvent&)
{
    attachment.endGesture();
}

void ExpressionTreadle::mouseDoubleClick (const juce::MouseEvent&)
{
    attachment.setValueAsCompleteGesture (0.0f);
}

void ExpressionTreadle::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    attachment.setValueAsCompleteGesture (juce::jlimit (0.0f, 1.0f, value + wheel.deltaY * 0.25f));
}

//==============================================================================
LivePanelLayer::LivePanelLayer (std::vector<juce::RangedAudioParameter*> params,
                                std::function<void (juce::Graphics&, const std::vector<float>&)> drawFn)
    : values (params.size(), 0.0f), draw (std::move (drawFn))
{
    for (size_t i = 0; i < params.size(); ++i)
    {
        if (params[i] == nullptr)
            continue;
        attachments.push_back (std::make_unique<juce::ParameterAttachment> (*params[i], [this, i] (float v)
                                                                            {
                                                                                values[i] = v;
                                                                                repaint();
                                                                            }));
        attachments.back()->sendInitialUpdate();
    }
}

void LivePanelLayer::paint (juce::Graphics& g)
{
    if (draw)
        draw (g, values);
}

//==============================================================================
PedalComponent::PedalComponent (PedalProcessor& p, BoardComponent& b, int slotIndex, int indexInChain)
    : processor (p), board (b), slot (slotIndex), chainIndex (indexInChain),
      info (getPedalTypes()[(size_t) p.getSlotType (slotIndex)].info),
      design (findPanelDesign (info.id))
{
    const auto ink = design != nullptr ? design->labelColour : info.textColour;
    if (design != nullptr && design->live)
    {
        std::vector<juce::RangedAudioParameter*> params;
        for (int k = 0; k < (int) info.knobs.size() && k < kKnobsPerPedal; ++k)
            params.push_back (processor.apvts.getParameter (PedalProcessor::knobParamId (slot, k)));
        liveLayer = std::make_unique<LivePanelLayer> (std::move (params), design->live);
        liveLayer->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*liveLayer);
    }
    for (int k = 0; k < (int) info.knobs.size() && k < kKnobsPerPedal; ++k)
    {
        auto knob = std::make_unique<Knob>();
        knob->label = info.knobs[(size_t) k].name;
        knob->index = k;
        if (design != nullptr && design->expressionControl == k)
        {
            knob->treadle = std::make_unique<ExpressionTreadle> (*processor.apvts.getParameter (PedalProcessor::knobParamId (slot, k)),
                                                                 design->expressionPlate, design->expressionLogo);
            knob->treadle->setTooltip (knob->label);
            addAndMakeVisible (*knob->treadle);
            knobs.push_back (std::move (knob));
            continue;
        }

        auto* param = processor.apvts.getParameter (PedalProcessor::knobParamId (slot, k));
        if (info.knobs[(size_t) k].isFootswitch)
        {
            auto fs = std::make_unique<ExtraFootswitch>();
            fs->label = knob->label;
            fs->index = k;
            fs->button.setName (knob->label);
            fs->button.setTooltip (knob->label);
            if (info.knobs[(size_t) k].hasHold)
            {
                // tap toggles off (0) / on (0.5); a hold sets 1 (freeze, overdub) until released
                auto* raw = fs.get();
                raw->button.setClickingTogglesState (false);
                raw->momentary = std::make_unique<juce::ParameterAttachment> (*param, [this, raw] (float v)
                                                                              {
                                                                                  raw->value = v;
                                                                                  raw->button.setToggleState (v >= 0.25f, juce::dontSendNotification);
                                                                                  repaint();
                                                                              });
                raw->momentary->sendInitialUpdate();
                raw->button.onStateChange = [this, raw]
                {
                    const bool isDown = raw->button.isDown();
                    if (isDown != raw->down)
                    {
                        raw->down = isDown;
                        if (isDown)
                        {
                            raw->held = false;
                            const int press = ++raw->pressCount;
                            juce::Component::SafePointer<PedalComponent> safe (this);
                            juce::Timer::callAfterDelay (400, [safe, raw, press]
                            {
                                if (safe == nullptr || raw->pressCount != press || ! raw->down)
                                    return;
                                raw->held = true;
                                raw->momentary->setValueAsCompleteGesture (1.0f);
                            });
                        }
                        else if (raw->held)
                            raw->momentary->setValueAsCompleteGesture (0.5f);
                        else
                            raw->momentary->setValueAsCompleteGesture (raw->value >= 0.25f ? 0.0f : 0.5f);
                    }
                    repaint();
                };
            }
            else if (info.knobs[(size_t) k].isMomentary)
            {
                // on while the mouse holds it down; host automation still shows on the LED
                auto* raw = fs.get();
                raw->button.setClickingTogglesState (false);
                raw->momentary = std::make_unique<juce::ParameterAttachment> (*param, [this, raw] (float v)
                                                                              { raw->button.setToggleState (v >= 0.5f, juce::dontSendNotification); repaint(); });
                raw->momentary->sendInitialUpdate();
                raw->button.onStateChange = [this, raw]
                {
                    const bool isDown = raw->button.isDown();
                    if (isDown != raw->down)
                    {
                        raw->down = isDown;
                        raw->momentary->setValueAsCompleteGesture (isDown ? 1.0f : 0.0f);
                    }
                    repaint();
                };
            }
            else
            {
                fs->attachment = std::make_unique<juce::ButtonParameterAttachment> (*param, fs->button);
                fs->button.onStateChange = [this] { repaint(); };
            }
            addAndMakeVisible (fs->button);
            extraFootswitches.push_back (std::move (fs));
            continue;
        }
        if (! info.knobs[(size_t) k].rotaryNames.empty())
        {
            knob->rotary = std::make_unique<RotarySwitch> (*param, info.knobs[(size_t) k].rotaryNames, ink);
            knob->rotary->setTooltip (knob->label);
            if (design != nullptr && design->rotaryAsKnob)
            {
                // drawn as the panel's own knob, pointing at the positions the art prints
                using KS = PanelDesign::KnobStyle;
                const auto style = design->styleOf ((size_t) k);
                knob->rotary->getProperties().set ("panelKnob", style == KS::jhs ? "jhsDot"
                                                                : style == KS::ehx ? "ehx"
                                                                : style == KS::smoothBlack ? "smoothBlack"
                                                                : style == KS::chromeCap ? "chromeCap"
                                                                                         : "davies");
                knob->rotary->getProperties().set ("firstDeg", design->rotaryFirstDeg);
                knob->rotary->getProperties().set ("stepDeg", design->rotaryStepDeg);
            }
            addAndMakeVisible (*knob->rotary);
            knobs.push_back (std::move (knob));
            continue;
        }
        if (info.knobs[(size_t) k].isSwitch && info.knobs[(size_t) k].isThreeWay)
        {
            knob->threeWay = std::make_unique<ThreeWaySwitch> (*param, info.knobs[(size_t) k].positionNames);
            knob->threeWay->setTooltip (knob->label);
            if (design != nullptr && design->switchStyle == PanelDesign::SwitchStyle::slideHorizontal)
                knob->threeWay->getProperties().set ("slideH", true);
            if (design != nullptr && ! design->switchPositionNames)
                knob->threeWay->getProperties().set ("leverOnly", true);
            addAndMakeVisible (*knob->threeWay);
            knobs.push_back (std::move (knob));
            continue;
        }
        if (info.knobs[(size_t) k].isSwitch)
        {
            knob->toggle = std::make_unique<ToggleSwitch>();
            knob->toggle->setTooltip (knob->label);
            if (const auto& names = info.knobs[(size_t) k].positionNames; names[0].isNotEmpty())
            {
                knob->toggle->getProperties().set ("offText", names[0]);
                knob->toggle->getProperties().set ("onText", names[2]);
            }
            if (design != nullptr)
            {
                knob->toggle->getProperties().set ("slide", design->switchStyle == PanelDesign::SwitchStyle::slide);
                knob->toggle->getProperties().set ("slideH", design->switchStyle == PanelDesign::SwitchStyle::slideHorizontal);
                knob->toggle->getProperties().set ("batH", design->switchStyle == PanelDesign::SwitchStyle::batHorizontal);
                knob->toggle->getProperties().set ("onLeft", design->switchOnLeft);
                knob->toggle->getProperties().set ("ink", (juce::int64) design->switchText.getARGB());
            }
            knob->toggleAttachment = std::make_unique<juce::ButtonParameterAttachment> (*param, *knob->toggle);
            addAndMakeVisible (*knob->toggle);
            knobs.push_back (std::move (knob));
            continue;
        }
        knob->attachment = std::make_unique<juce::SliderParameterAttachment> (*param, knob->slider);
        knob->slider.setDoubleClickReturnValue (true, info.knobs[(size_t) k].defaultValue);
        knob->slider.setPopupDisplayEnabled (true, true, nullptr);
        knob->slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        knob->slider.setTooltip (knob->label);
        if (design != nullptr)
        {
            using KS = PanelDesign::KnobStyle;
            const char* styleName = "lovetone";
            switch (design->styleOf ((size_t) k))
            {
                case KS::chickenHead: styleName = "chicken"; break;
                case KS::marshall: styleName = "marshall"; break;
                case KS::silverSkirt: styleName = "silverSkirt"; break;
                case KS::chromeCap: styleName = "chromeCap"; break;
                case KS::davies: styleName = "davies"; break;
                case KS::toneLok: styleName = "toneLok"; break;
                case KS::glossyDome: styleName = "glossyDome"; break;
                case KS::whiteScallop: styleName = "whiteScallop"; break;
                case KS::ehx: styleName = "ehx"; break;
                case KS::bossBig: styleName = "bossBig"; break;
                case KS::bossChecker: styleName = "bossChecker"; break;
                case KS::jhs: styleName = "jhs"; break;
                case KS::smoothBlack: styleName = "smoothBlack"; break;
                case KS::klon: styleName = "klon"; break;
                case KS::fender: styleName = "fender"; break;
                case KS::trimmer: styleName = "trimmer"; break;
                case KS::chaseBliss: styleName = "chaseBliss"; break;
                case KS::bossOrange: styleName = "bossOrange"; break;
                case KS::fader: styleName = "fader"; break;
                case KS::spaceEcho: styleName = "spaceEcho"; break;
                case KS::ssbsWhite: styleName = "ssbsWhite"; break;
                case KS::lovetone: break;
            }
            knob->slider.getProperties().set ("knobStyle", styleName);
            if (design->styleOf ((size_t) k) == KS::fader)
            {
                knob->slider.setSliderStyle (juce::Slider::LinearVertical);
                // travel starts half a cap (+4 px for its shadow) inside the component
                knob->slider.getProperties().set ("faderIndent", juce::roundToInt (design->faderCapHeight * 0.5f) + 4);
                knob->slider.getProperties().set ("faderCapHeight", design->faderCapHeight);
                knob->slider.getProperties().set ("faderCap", (juce::int64) design->faderCap.getARGB());
                knob->slider.getProperties().set ("faderSlot", design->faderSlot);
                knob->slider.setVelocityBasedMode (false);
            }
            knob->slider.getProperties().set ("knobRing", (juce::int64) design->knobRing.getARGB());
            const auto pointer = (size_t) k < design->pointerColours.size() ? design->pointerColours[(size_t) k] : juce::Colour (0xfff4f4f0);
            knob->slider.getProperties().set ("pointerColour", (juce::int64) pointer.getARGB());
        }
        addAndMakeVisible (knob->slider);

        knobs.push_back (std::move (knob));
    }

    footswitchAttachment = std::make_unique<juce::ButtonParameterAttachment> (
        *processor.apvts.getParameter (PedalProcessor::bypassParamId (slot)), footswitch);
    footswitch.onStateChange = [this] { repaint (ledBounds().expanded (12.0f).toNearestInt()); };
    addAndMakeVisible (footswitch);

    removeButton.setTooltip ("Remove pedal");
    removeButton.onClick = [this] { processor.removePedalAt (chainIndex); };
    addAndMakeVisible (removeButton);

    if (design != nullptr)
        setSize (design->width, design->height);
    else
        setSize (widthFor ((int) knobs.size(), 1 + (int) extraFootswitches.size()), heightFor ((int) knobs.size()));
}

int PedalComponent::heightFor (int numKnobs)
{
    return numKnobs > 3 ? 376 : 300;
}

PedalComponent::~PedalComponent() = default;

namespace
{
/** Controls per row: one row up to 3, then two rows (big Lovetone-style boxes get wide). */
int perRowFor (int n)
{
    if (n <= 3) return juce::jmax (1, n);
    if (n == 4) return 2;
    if (n <= 6) return 3;
    return (n + 1) / 2;
}
} // namespace

int PedalComponent::widthFor (int numKnobs, int numFootswitches)
{
    return juce::jmax (132, juce::jmax (perRowFor (numKnobs) * knobCellW + 34, numFootswitches * 92));
}

int PedalComponent::knobsPerRow() const
{
    return perRowFor ((int) knobs.size());
}

juce::Rectangle<int> PedalComponent::knobArea (int index) const
{
    const auto perRow = knobsPerRow();
    const auto row = index / perRow;
    const auto col = index % perRow;
    const auto inThisRow = juce::jmin (perRow, (int) knobs.size() - row * perRow);
    const auto rowWidth = inThisRow * knobCellW;
    const auto x0 = (getWidth() - rowWidth) / 2;
    return { x0 + col * knobCellW, topPad + row * knobCellH, knobCellW, knobCellH };
}

float PedalComponent::footswitchCentreX (int index) const
{
    const auto n = 1 + (int) extraFootswitches.size();
    if (n == 1)
        return (float) getWidth() * 0.5f;
    // bypass on the left, extras to the right, evenly spread
    return (float) getWidth() * (0.5f + (float) index) / (float) n;
}

juce::Rectangle<float> PedalComponent::extraLedBounds (int index) const
{
    return { footswitchCentreX (index) - 5.0f, (float) getHeight() - 46.0f - 30.0f - 18.0f, 10.0f, 10.0f };
}

juce::Rectangle<float> PedalComponent::ledBounds() const
{
    if (design != nullptr)
        return design->ledAt ? juce::Rectangle<float> (9.0f, 9.0f).withCentre (*design->ledAt) : designLed (design->bypassAt);
    if (! extraFootswitches.empty())
        return extraLedBounds (0);

    const auto rows = knobs.empty() ? 0 : ((int) knobs.size() + knobsPerRow() - 1) / knobsPerRow();
    const auto y = (float) (topPad + rows * knobCellH + 6);
    return { (float) getWidth() * 0.5f - 5.0f, y, 10.0f, 10.0f };
}

juce::Rectangle<float> PedalComponent::nameBounds() const
{
    if (! extraFootswitches.empty())
    {
        const auto rows = knobs.empty() ? 0 : ((int) knobs.size() + knobsPerRow() - 1) / knobsPerRow();
        const auto top = (float) (topPad + rows * knobCellH + 4);
        return { 10.0f, top, (float) getWidth() - 20.0f, ledBounds().getY() - 16.0f - top };
    }
    const auto top = ledBounds().getBottom() + 8.0f;
    return { 10.0f, top, (float) getWidth() - 20.0f, (float) footswitch.getY() - top - 6.0f };
}

void PedalComponent::lookAndFeelChanged()
{
    for (auto& k : knobs)
        if (! k->slider.isRotary())
            k->slider.resized();
}

void PedalComponent::resized()
{
    if (design != nullptr)
    {
        layoutDesign();
        return;
    }
    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const auto cell = knobArea (i);
        const auto square = cell.withSizeKeepingCentre (knobSize, knobSize).withY (cell.getY());
        if (auto& t = knobs[(size_t) i]->toggle)
            t->setBounds (square.expanded (6, 0));
        else if (auto& w = knobs[(size_t) i]->threeWay)
            w->setBounds (square.expanded (6, 0));
        else if (auto& rs = knobs[(size_t) i]->rotary)
            rs->setBounds (square.expanded (6, 0));
        else
            knobs[(size_t) i]->slider.setBounds (square);
    }

    footswitch.setBounds (juce::Rectangle<int> (60, 60).withCentre ({ juce::roundToInt (footswitchCentreX (0)), getHeight() - 46 }));
    for (int i = 0; i < (int) extraFootswitches.size(); ++i)
        extraFootswitches[(size_t) i]->button.setBounds (
            juce::Rectangle<int> (60, 60).withCentre ({ juce::roundToInt (footswitchCentreX (i + 1)), getHeight() - 46 }));
    removeButton.setBounds (getWidth() - 22, 4, 18, 18);
}

void PedalComponent::paint (juce::Graphics& g)
{
    if (design != nullptr)
    {
        paintDesign (g);
        return;
    }
    auto body = getLocalBounds().toFloat().reduced (2.0f);

    // drop shadow
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 14, { 0, 6 }).drawForRectangle (g, body.toNearestInt());

    // enclosure
    g.setGradientFill (juce::ColourGradient (info.colour.brighter (0.18f), body.getX(), body.getY(),
                                             info.colour.darker (0.25f), body.getX(), body.getBottom(), false));
    g.fillRoundedRectangle (body, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (body.reduced (1.0f), 9.0f, 1.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (body, 10.0f, 1.5f);

    // corner screws
    for (auto pt : { body.getTopLeft() + juce::Point<float> (9, 9), body.getTopRight() + juce::Point<float> (-9, 9),
                     body.getBottomLeft() + juce::Point<float> (9, -9), body.getBottomRight() + juce::Point<float> (-9, -9) })
    {
        g.setColour (juce::Colour (0xff9a9ca0));
        g.fillEllipse (pt.x - 3.5f, pt.y - 3.5f, 7.0f, 7.0f);
        g.setColour (juce::Colour (0xff3c3d40));
        g.drawLine (pt.x - 2.5f, pt.y - 2.5f, pt.x + 2.5f, pt.y + 2.5f, 1.0f);
    }

    // knob labels
    g.setColour (info.textColour);
    g.setFont (juce::Font (juce::FontOptions (11.5f, juce::Font::bold)));
    for (int i = 0; i < (int) knobs.size(); ++i)
    {
        const auto cell = knobArea (i);
        g.drawFittedText (knobs[(size_t) i]->label.toUpperCase(), cell.withTop (cell.getY() + knobSize + 2).withHeight (16),
                          juce::Justification::centred, 1);
    }

    // status LED
    const bool active = ! footswitch.getToggleState();
    const auto led = ledBounds();
    if (active)
    {
        g.setColour (juce::Colour (0xffff2a1a).withAlpha (0.35f));
        g.fillEllipse (led.expanded (5.0f));
    }
    g.setColour (active ? juce::Colour (0xffff3b24) : juce::Colour (0xff4a1410));
    g.fillEllipse (led);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (led, 1.0f);

    // extra footswitches: amber LED, and a label over each stomp switch
    if (! extraFootswitches.empty())
    {
        g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
        g.setColour (info.textColour.withAlpha (0.85f));
        g.drawText ("ON", led.withSizeKeepingCentre (70.0f, 12.0f).translated (0.0f, -13.0f), juce::Justification::centred);
        for (int i = 0; i < (int) extraFootswitches.size(); ++i)
        {
            const auto& fs = *extraFootswitches[(size_t) i];
            const auto r = extraLedBounds (i + 1);
            const bool on = fs.button.getToggleState();
            if (on)
            {
                g.setColour (juce::Colour (0xffffb020).withAlpha (0.35f));
                g.fillEllipse (r.expanded (5.0f));
            }
            g.setColour (on ? juce::Colour (0xffffb52e) : juce::Colour (0xff4a3410));
            g.fillEllipse (r);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawEllipse (r, 1.0f);
            g.setColour (info.textColour.withAlpha (0.85f));
            g.drawText (fs.label.toUpperCase(), r.withSizeKeepingCentre (70.0f, 12.0f).translated (0.0f, -13.0f), juce::Justification::centred);
        }
    }

    // name plate
    auto nameArea = nameBounds();
    g.setColour (info.textColour);
    g.setFont (juce::Font (juce::FontOptions (21.0f, juce::Font::bold)));
    g.drawFittedText (info.name.toUpperCase(), nameArea.withTrimmedBottom (18.0f).toNearestInt(), juce::Justification::centred, 2);
    g.setFont (juce::Font (juce::FontOptions (11.0f)));
    g.setColour (info.textColour.withAlpha (0.7f));
    g.drawFittedText (info.maker, nameArea.removeFromBottom (18.0f).toNearestInt(), juce::Justification::centred, 1);
}

//==============================================================================
juce::Point<float> PedalComponent::designCentre (int knobIndex) const
{
    if (knobIndex >= 0 && knobIndex < (int) design->at.size())
        return design->at[(size_t) knobIndex];
    return { (float) getWidth() * 0.5f, (float) getHeight() * 0.5f };
}

juce::Rectangle<float> PedalComponent::designLed (juce::Point<float> footswitchCentre) const
{
    return juce::Rectangle<float> (9.0f, 9.0f).withCentre (footswitchCentre.translated (0.0f, -design->footswitchLedRise));
}

void PedalComponent::layoutDesign()
{
    if (liveLayer != nullptr)
        liveLayer->setBounds (getLocalBounds());
    for (auto& k : knobs)
    {
        const auto c = designCentre (k->index);
        if (k->treadle != nullptr)
            k->treadle->setBounds (design->expressionArea.toNearestInt());
        else if (k->toggle != nullptr)
            k->toggle->setBounds (juce::Rectangle<float> (56.0f, 50.0f).withCentre (c).toNearestInt());
        else if (k->threeWay != nullptr)
            k->threeWay->setBounds (juce::Rectangle<float> (70.0f, 50.0f).withCentre (c).toNearestInt());
        else if (k->rotary != nullptr && design->rotaryAsKnob)
        {
            const auto d = design->diameterOf ((size_t) k->index);
            k->rotary->setBounds (juce::Rectangle<float> (d, d).withCentre (c).toNearestInt());
        }
        else if (k->rotary != nullptr)
            k->rotary->setBounds (juce::Rectangle<float> (68.0f, 70.0f).withCentre (c.translated (0.0f, 5.0f)).toNearestInt());
        else if (design->styleOf ((size_t) k->index) == PanelDesign::KnobStyle::fader)
        {
            // the slider's own thumb indent (half the cap) above and below the travel
            const auto w = design->diameterOf ((size_t) k->index);
            k->slider.setBounds (juce::Rectangle<float> (w, design->faderTravel + 2.0f * (float) (juce::roundToInt (design->faderCapHeight * 0.5f) + 4))
                                     .withCentre (c).toNearestInt());
        }
        else
        {
            const auto d = design->diameterOf ((size_t) k->index) + (design->knobRing.isTransparent() ? 0.0f : 8.0f);
            k->slider.setBounds (juce::Rectangle<float> (d, d).withCentre (c).toNearestInt());
        }
    }

    if (design->treadle)
    {
        footswitch.getProperties().set ("treadle", true);
        footswitch.setBounds (design->treadle->toNearestInt());
    }
    else
        footswitch.setBounds (juce::Rectangle<float> (50.0f, 50.0f).withCentre (design->bypassAt).toNearestInt());
    for (auto& fs : extraFootswitches)
        fs->button.setBounds (juce::Rectangle<float> (50.0f, 50.0f).withCentre (designCentre (fs->index)).toNearestInt());
    removeButton.setBounds (getWidth() - 22, 4, 18, 18);
}

void PedalComponent::paintLed (juce::Graphics& g, juce::Rectangle<float> r, bool on, bool amber) const
{
    const auto lit = amber ? juce::Colour (0xffffb52e) : juce::Colour (0xffff3b24);
    if (on)
    {
        g.setColour (lit.withAlpha (0.35f));
        g.fillEllipse (r.expanded (5.0f));
    }
    g.setColour (on ? lit : (amber ? juce::Colour (0xff4a3410) : juce::Colour (0xff4a1410)));
    g.fillEllipse (r);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (r, 1.0f);
}

void PedalComponent::paintDesign (juce::Graphics& g)
{
    auto body = getLocalBounds().toFloat().reduced (2.0f);
    juce::Path shape;
    if (design->outline.isEmpty())
        shape.addRoundedRectangle (body, 8.0f);
    else
        shape = design->outline;

    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 14, { 0, 6 }).drawForPath (g, shape);
    g.setGradientFill (juce::ColourGradient (info.colour.brighter (0.12f), body.getX(), body.getY(),
                                             info.colour.darker (0.18f), body.getX(), body.getBottom(), false));
    g.fillPath (shape);

    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (shape);
        if (design->art)
            design->art (g, body);
    }

    {
        juce::Path inner (shape);
        inner.applyTransform (juce::AffineTransform::scale (1.0f - 2.0f / body.getWidth(), 1.0f - 2.0f / body.getHeight(),
                                                            body.getCentreX(), body.getCentreY()));
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.strokePath (inner, juce::PathStrokeType (1.0f));
    }
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (shape, juce::PathStrokeType (1.5f));

    // jacks along the top edge
    for (int i = 0; i < design->jacks; ++i)
    {
        const auto x = body.getX() + body.getWidth() * (0.5f + (float) i) / (float) design->jacks;
        const juce::Point<float> c (x, body.getY() + 24.0f);
        juce::Path nut;
        nut.addPolygon (c, 6, 11.0f, 0.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffcfd0d3), c.x, c.y - 11, juce::Colour (0xff5c5e62), c.x, c.y + 11, false));
        g.fillPath (nut);
        g.setColour (juce::Colour (0xff121213));
        g.fillEllipse (c.x - 7.0f, c.y - 7.0f, 14.0f, 14.0f);
        g.setColour (juce::Colour (0xff2c2c2e));
        g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
    }

    // label strip
    const bool hasStrip = ! design->strip.isTransparent();
    if (hasStrip)
    {
        g.setColour (design->strip);
        g.fillRect (body.getX(), design->stripY, body.getWidth(), design->stripHeight);
    }

    // control names
    g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::bold)));
    for (auto& k : knobs)
    {
        const auto c = designCentre (k->index);
        const auto text = k->label.toUpperCase();
        juce::Rectangle<float> r;
        auto colour = design->inkAt ? design->inkAt (c) : design->labelColour;
        if (k->treadle != nullptr)
            continue;
        if ((k->rotary != nullptr || k->toggle != nullptr || k->threeWay != nullptr) && ! design->printSwitchLabels)
            continue;
        if (k->rotary != nullptr)
            r = { c.x - 45.0f, c.y - 43.0f, 90.0f, 12.0f };
        else if (k->toggle != nullptr || k->threeWay != nullptr)
            r = { c.x - 45.0f, c.y - 38.0f, 90.0f, 12.0f };
        else if (! design->printKnobLabels)
            continue;
        else if (hasStrip && c.y < design->stripY + design->stripHeight + 60.0f)
        {
            r = { c.x - 30.0f, design->stripY, 60.0f, design->stripHeight };
            colour = design->stripText;
        }
        else
            r = { c.x - 40.0f, c.y + design->diameterOf ((size_t) k->index) * 0.5f + 5.0f, 80.0f, 12.0f };
        g.setColour (colour);
        g.drawFittedText (text, r.toNearestInt(), juce::Justification::centred, 1, 0.75f);
    }

    // LEDs and footswitch names
    auto inkAt = [this] (juce::Point<float> p) { return design->inkAt ? design->inkAt (p) : design->labelColour; };
    if (design->showLed)
    {
        if (design->ledColour.isTransparent())
            paintLed (g, ledBounds(), ! footswitch.getToggleState(), design->ledAmber);
        else
        {
            const auto r = ledBounds();
            const auto lit = design->ledColour;
            if (! footswitch.getToggleState())
            {
                g.setColour (lit.withAlpha (0.35f));
                g.fillEllipse (r.expanded (5.0f));
            }
            g.setColour (! footswitch.getToggleState() ? lit : lit.darker (2.2f));
            g.fillEllipse (r);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawEllipse (r, 1.0f);
        }
        if (design->ledCaption)
        {
            g.setColour (inkAt (ledBounds().getCentre()));
            g.drawText ("ON", ledBounds().withSizeKeepingCentre (70.0f, 12.0f).translated (0.0f, -13.0f), juce::Justification::centred);
        }
    }
    for (auto& fs : extraFootswitches)
    {
        const auto led = designLed (designCentre (fs->index));
        paintLed (g, led, fs->button.getToggleState(), true);
        g.setColour (inkAt (led.getCentre()));
        g.drawText (fs->label.toUpperCase(), led.withSizeKeepingCentre (90.0f, 12.0f).translated (0.0f, -13.0f), juce::Justification::centred);
    }

    // small screws in the corners
    if (design->screws)
    for (auto pt : { body.getBottomLeft() + juce::Point<float> (8, -8), body.getBottomRight() + juce::Point<float> (-8, -8) })
    {
        g.setColour (juce::Colour (0xff9a9ca0));
        g.fillEllipse (pt.x - 3.0f, pt.y - 3.0f, 6.0f, 6.0f);
        g.setColour (juce::Colour (0xff3c3d40));
        g.drawLine (pt.x - 2.0f, pt.y - 2.0f, pt.x + 2.0f, pt.y + 2.0f, 1.0f);
    }
}

void PedalComponent::mouseDown (const juce::MouseEvent& e)
{
    board.beginDrag (*this, e.getEventRelativeTo (&board));
}

void PedalComponent::mouseDrag (const juce::MouseEvent& e)
{
    board.continueDrag (*this, e.getEventRelativeTo (&board));
}

void PedalComponent::mouseUp (const juce::MouseEvent& e)
{
    board.endDrag (*this, e.getEventRelativeTo (&board));
}
} // namespace pe
