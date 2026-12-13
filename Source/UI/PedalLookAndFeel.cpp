#include "PedalLookAndFeel.h"

namespace pe
{
PedalLookAndFeel::PedalLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, Palette::background);
    setColour (juce::ComboBox::backgroundColourId, Palette::control);
    setColour (juce::ComboBox::outlineColourId, Palette::controlEdge);
    setColour (juce::ComboBox::textColourId, Palette::text);
    setColour (juce::ComboBox::arrowColourId, Palette::dimText);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff2a2b2e));
    setColour (juce::PopupMenu::textColourId, Palette::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::accent.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::TextButton::buttonColourId, Palette::control);
    setColour (juce::TextButton::textColourOffId, Palette::text);
    setColour (juce::TextButton::textColourOnId, Palette::text);
    setColour (juce::Slider::textBoxTextColourId, Palette::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xee111111));
    setColour (juce::BubbleComponent::outlineColourId, Palette::controlEdge);
    setColour (juce::TooltipWindow::textColourId, Palette::text);
    setColour (juce::AlertWindow::backgroundColourId, juce::Colour (0xff26272a));
    setColour (juce::AlertWindow::textColourId, Palette::text);
    setColour (juce::TextEditor::backgroundColourId, Palette::control);
    setColour (juce::TextEditor::textColourId, Palette::text);
    setColour (juce::TextEditor::outlineColourId, Palette::controlEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, Palette::accent);
}

void PedalLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float startAngle, float endAngle, juce::Slider& slider)
{
    const bool isMaster = (bool) slider.getProperties().getWithDefault ("masterKnob", false);

    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (2.0f);
    const auto size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto centre = bounds.getCentre();
    const auto radius = size * 0.5f;
    const auto angle = startAngle + sliderPos * (endAngle - startAngle);

    if (isMaster)
    {
        // Value arc around a silver knob
        const auto arcRadius = radius - 2.0f;
        juce::Path track, value;
        track.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, endAngle, true);
        value.addCentredArc (centre.x, centre.y, arcRadius, arcRadius, 0.0f, startAngle, angle, true);
        g.setColour (juce::Colour (0xff0b0b0c));
        g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (Palette::accent);
        g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const auto knobR = radius - 8.0f;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (centre.x - knobR, centre.y - knobR + 2.0f, knobR * 2.0f, knobR * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd8d9dc), centre.x, centre.y - knobR,
                                                 juce::Colour (0xff76787d), centre.x, centre.y + knobR, false));
        g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);
        g.setColour (juce::Colour (0xff4a4b4f));
        g.drawEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

        juce::Path pointer;
        pointer.addRoundedRectangle (-1.5f, -knobR + 3.0f, 3.0f, knobR * 0.45f, 1.5f);
        g.setColour (juce::Colour (0xff1a1a1a));
        g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
        return;
    }

    const auto style = slider.getProperties().getWithDefault ("knobStyle", {}).toString();
    if (style == "chicken")
    {
        drawChickenHead (g, centre, radius * 0.64f, angle, slider.isMouseOverOrDragging());
        return;
    }
    if (style == "marshall" || style == "silverSkirt" || style == "chromeCap" || style == "davies" || style == "toneLok")
    {
        const auto pointer = juce::Colour ((juce::uint32) (juce::int64) slider.getProperties().getWithDefault ("pointerColour", (juce::int64) 0xfff4f4f0));
        drawPanelKnob (g, style, centre, radius, angle, pointer, slider.isMouseOverOrDragging());
        return;
    }
    if (style == "lovetone")
    {
        const auto ring = juce::Colour ((juce::uint32) (juce::int64) slider.getProperties().getWithDefault ("knobRing", 0));
        drawLovetoneKnob (g, centre, ring.isTransparent() ? radius : radius - 4.0f, angle, ring, startAngle, endAngle);
        return;
    }

    // Pedal knob: black skirted knob with a white pointer line
    const auto skirtR = radius;
    const auto capR = radius * 0.72f;

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (centre.x - skirtR, centre.y - skirtR + 2.5f, skirtR * 2.0f, skirtR * 2.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3c), centre.x, centre.y - skirtR,
                                             juce::Colour (0xff070707), centre.x, centre.y + skirtR, false));
    g.fillEllipse (centre.x - skirtR, centre.y - skirtR, skirtR * 2.0f, skirtR * 2.0f);

    // knurled edge
    g.setColour (juce::Colour (0xff000000).withAlpha (0.6f));
    for (int i = 0; i < 36; ++i)
    {
        const auto a = (float) i * juce::MathConstants<float>::twoPi / 36.0f;
        g.drawLine (centre.x + std::sin (a) * capR, centre.y - std::cos (a) * capR,
                    centre.x + std::sin (a) * skirtR * 0.98f, centre.y - std::cos (a) * skirtR * 0.98f, 1.0f);
    }

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff505053), centre.x, centre.y - capR,
                                             juce::Colour (0xff151516), centre.x, centre.y + capR, false));
    g.fillEllipse (centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.2f, -skirtR + 1.5f, 2.4f, skirtR * 0.55f, 1.2f);
    g.setColour (juce::Colour (0xfff4f4f0));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre));
}

void PedalLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                                             bool isMouseOverButton, bool isButtonDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    auto colour = backgroundColour;
    if (isButtonDown)
        colour = colour.brighter (0.25f);
    else if (isMouseOverButton)
        colour = colour.brighter (0.1f);

    g.setColour (colour);
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (Palette::controlEdge);
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);
}

void PedalLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box)
{
    const auto bounds = juce::Rectangle<int> (0, 0, width, height).toFloat().reduced (0.5f);
    g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle (bounds, 4.0f);
    g.setColour (box.findColour (juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

    juce::Path arrow;
    const auto ax = (float) width - 16.0f;
    const auto ay = (float) height * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId));
    g.fillPath (arrow);
}

juce::Font PedalLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return juce::Font (juce::FontOptions (14.0f));
}

juce::Font PedalLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return juce::Font (juce::FontOptions (juce::jmin (14.0f, (float) buttonHeight * 0.6f)));
}

juce::Label* PedalLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (juce::Font (juce::FontOptions (12.0f)));
    label->setColour (juce::Label::textColourId, Palette::dimText);
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return label;
}
namespace
{
/** A knob edge with `n` rounded flutes (scallops) of depth `depth` (fraction of r). */
juce::Path flutedEdge (juce::Point<float> c, float r, int n, float depth, float rotation = 0.0f)
{
    juce::Path p;
    constexpr int steps = 360;
    for (int i = 0; i <= steps; ++i)
    {
        const auto a = juce::MathConstants<float>::twoPi * (float) i / (float) steps;
        const auto wave = 0.5f + 0.5f * std::cos ((float) n * (a + rotation));
        const auto rr = r * (1.0f - depth * std::pow (wave, 6.0f));
        const juce::Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0)
            p.startNewSubPath (pt);
        else
            p.lineTo (pt);
    }
    p.closeSubPath();
    return p;
}

void fillDisc (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour top, juce::Colour bottom)
{
    g.setGradientFill (juce::ColourGradient (top, c.x, c.y - r, bottom, c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
}

/** Brushed-metal disc: concentric fine rings over a soft vertical gradient. */
void brushedDisc (juce::Graphics& g, juce::Point<float> c, float r)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f5), c.x - r * 0.5f, c.y - r,
                                             juce::Colour (0xff8d9095), c.x + r * 0.5f, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    for (float rr = r * 0.15f; rr < r; rr += 1.3f)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.5f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.8f);
}

void line (juce::Graphics& g, juce::Point<float> c, float angle, float from, float to, float width, juce::Colour colour)
{
    juce::Path p;
    p.addRoundedRectangle (-width * 0.5f, -to, width, to - from, width * 0.5f);
    g.setColour (colour);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c));
}
} // namespace

void PedalLookAndFeel::drawPanelKnob (juce::Graphics& g, const juce::String& style, juce::Point<float> c, float r,
                                      float angle, juce::Colour pointer, bool highlighted)
{
    const auto lift = highlighted ? 0.06f : 0.0f;
    // shadow on the enclosure
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - r + 1.0f, c.y - r + 3.0f, r * 2.0f, r * 2.0f);

    if (style == "marshall")
    {
        // tall black knob: ribbed side seen as a fluted rim, flat top, coloured line across the top
        auto rim = flutedEdge (c, r, 24, 0.07f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3b3e).brighter (lift), c.x, c.y - r,
                                                 juce::Colour (0xff050505), c.x, c.y + r, false));
        g.fillPath (rim);
        fillDisc (g, c, r * 0.8f, juce::Colour (0xff2c2c2f).brighter (lift), juce::Colour (0xff111112));
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawEllipse (c.x - r * 0.8f, c.y - r * 0.8f, r * 1.6f, r * 1.6f, 0.8f);
        line (g, c, angle, r * 0.05f, r * 0.97f, juce::jmax (2.4f, r * 0.13f), pointer);
        return;
    }
    if (style == "silverSkirt")
    {
        // Bixonic: black skirt with wide scallops, brushed silver top, white line on the skirt
        auto skirt = flutedEdge (c, r, 8, 0.14f, angle + juce::MathConstants<float>::pi / 8.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff36363a).brighter (lift), c.x, c.y - r,
                                                 juce::Colour (0xff040404), c.x, c.y + r, false));
        g.fillPath (skirt);
        line (g, c, angle, r * 0.66f, r * 0.98f, juce::jmax (2.2f, r * 0.1f), juce::Colour (0xfff7f7f2));
        brushedDisc (g, c, r * 0.62f);
        return;
    }
    if (style == "chromeCap")
    {
        // Sola Sound: black fluted cone, chrome top with a black pointer line
        auto cone = flutedEdge (c, r, 18, 0.08f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3d).brighter (lift), c.x, c.y - r,
                                                 juce::Colour (0xff050505), c.x, c.y + r, false));
        g.fillPath (cone);
        g.setColour (juce::Colour (0xffd9b84a).withAlpha (0.7f)); // the thin brass ring under the cap
        g.drawEllipse (c.x - r * 0.72f, c.y - r * 0.72f, r * 1.44f, r * 1.44f, 1.0f);
        brushedDisc (g, c, r * 0.68f);
        line (g, c, angle, r * 0.05f, r * 0.6f, juce::jmax (1.8f, r * 0.08f), juce::Colour (0xff141414));
        return;
    }
    if (style == "toneLok")
    {
        // Ibanez Tone-Lok: a shallow well in the panel, a knurled silver cap, a dark pointer line
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55585d), c.x, c.y - r, juce::Colour (0xffc9ccd0), c.x, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        const auto capR = r * 0.84f;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - capR, c.y - capR + 2.0f, capR * 2.0f, capR * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f2).brighter (lift), c.x - capR * 0.5f, c.y - capR,
                                                 juce::Colour (0xff8c9095), c.x + capR * 0.5f, c.y + capR, false));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        for (int i = 0; i < 48; ++i)
        {
            const auto a = (float) i * juce::MathConstants<float>::twoPi / 48.0f;
            g.drawLine (c.x + std::sin (a) * capR * 0.9f, c.y - std::cos (a) * capR * 0.9f,
                        c.x + std::sin (a) * capR, c.y - std::cos (a) * capR, 0.8f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawEllipse (c.x - capR * 0.88f, c.y - capR * 0.88f, capR * 1.76f, capR * 1.76f, 0.8f);
        line (g, c, angle, 0.0f, capR * 0.85f, juce::jmax (2.0f, r * 0.09f), juce::Colour (0xff2a2b2e));
        return;
    }
    // davies: small black fluted knob, white line
    auto knob = flutedEdge (c, r, 16, 0.1f, angle);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff404044).brighter (lift), c.x - r * 0.4f, c.y - r,
                                             juce::Colour (0xff060606), c.x + r * 0.4f, c.y + r, false));
    g.fillPath (knob);
    fillDisc (g, c, r * 0.72f, juce::Colour (0xff303034).brighter (lift), juce::Colour (0xff0c0c0d));
    line (g, c, angle, r * 0.3f, r * 0.92f, juce::jmax (2.0f, r * 0.1f), pointer);
}

void PedalLookAndFeel::drawChickenHead (juce::Graphics& g, juce::Point<float> c, float r, float angle, bool highlighted)
{
    const auto t = juce::AffineTransform::rotation (angle).translated (c);

    // round base under the head
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - r, c.y - r + 2.5f, r * 2.0f, r * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c2c2f), c.x, c.y - r, juce::Colour (0xff050505), c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

    // the head: wide rounded back tapering to a long pointer (drawn pointing up, then rotated)
    juce::Path head;
    head.startNewSubPath (-0.15f * r, -1.42f * r);
    head.lineTo (-0.6f * r, 0.2f * r);
    head.cubicTo (-0.68f * r, 1.08f * r, 0.68f * r, 1.08f * r, 0.6f * r, 0.2f * r);
    head.lineTo (0.15f * r, -1.42f * r);
    head.quadraticTo (0.0f, -1.56f * r, -0.15f * r, -1.42f * r);
    head.closeSubPath();

    juce::Path shadow (head);
    shadow.applyTransform (t.translated (1.5f, 3.0f));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillPath (shadow);

    head.applyTransform (t);
    g.setGradientFill (juce::ColourGradient (juce::Colour (highlighted ? 0xff55555a : 0xff434347), c.x - r * 0.6f, c.y - r * 1.2f,
                                             juce::Colour (0xff060606), c.x + r * 0.6f, c.y + r, false));
    g.fillPath (head);
    g.setColour (juce::Colour (0xff6a6a70).withAlpha (0.7f));
    g.strokePath (head, juce::PathStrokeType (0.9f));

    // raised centre and the white line along the pointer
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3e), c.x - r * 0.3f, c.y - r * 0.4f,
                                             juce::Colour (0xff0c0c0d), c.x + r * 0.3f, c.y + r * 0.4f, false));
    g.fillEllipse (c.x - r * 0.4f, c.y - r * 0.4f, r * 0.8f, r * 0.8f);
    juce::Path line;
    line.addRoundedRectangle (-0.07f * r, -1.34f * r, 0.14f * r, 1.05f * r, 0.07f * r);
    g.setColour (juce::Colour (0xfff0f0ea));
    g.fillPath (line, t);
}

void PedalLookAndFeel::drawLovetoneKnob (juce::Graphics& g, juce::Point<float> c, float r, float angle,
                                         juce::Colour ring, float startAngle, float endAngle)
{
    if (! ring.isTransparent())
    {
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r + 3.5f, r + 3.5f, 0.0f, startAngle, endAngle, true);
        g.setColour (ring);
        g.strokePath (arc, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    }

    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (c.x - r, c.y - r + 2.5f, r * 2.0f, r * 2.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff35353a), c.x, c.y - r, juce::Colour (0xff050505), c.x, c.y + r, false));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);

    // knurled skirt
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    for (int i = 0; i < 32; ++i)
    {
        const auto a = (float) i * juce::MathConstants<float>::twoPi / 32.0f;
        g.drawLine (c.x + std::sin (a) * r * 0.62f, c.y - std::cos (a) * r * 0.62f,
                    c.x + std::sin (a) * r * 0.97f, c.y - std::cos (a) * r * 0.97f, 1.0f);
    }

    // white pointer line on the skirt, then the white cap
    juce::Path pointer;
    pointer.addRoundedRectangle (-1.3f, -r + 1.0f, 2.6f, r * 0.5f, 1.3f);
    g.setColour (juce::Colour (0xfff4f4f0));
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (c));

    const auto capR = r * 0.52f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffffff), c.x - capR * 0.4f, c.y - capR * 0.6f,
                                             juce::Colour (0xffa9a9a4), c.x + capR * 0.5f, c.y + capR, true));
    g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 0.8f);
}

} // namespace pe
