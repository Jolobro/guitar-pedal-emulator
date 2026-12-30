#include "PedalLookAndFeel.h"
#include "PanelFonts.h"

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
        g.setColour (juce::Colour ((juce::uint32) (juce::int64) slider.getProperties().getWithDefault ("arcColour", (juce::int64) Palette::accent.getARGB())));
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
    if (style == "marshall" || style == "silverSkirt" || style == "chromeCap" || style == "davies" || style == "toneLok"
        || style == "glossyDome" || style == "whiteScallop" || style == "ehx"
        || style == "bossBig" || style == "bossChecker" || style == "jhs" || style == "jhsBlack" || style == "smoothBlack" || style == "klon" || style == "fender" || style == "fenderAmp" || style == "trimmer" || style == "chaseBliss" || style == "chaseBlissBlack" || style == "bossOrange" || style == "bossSmall" || style == "bossLine"
        || style == "spaceEcho" || style == "ssbsWhite" || style == "moog" || style == "mantic" || style == "barGrip" || style == "mxr" || style == "eae"
        || style == "fairfield" || style == "fairfieldLine" || style == "wideTop" || style == "clearBody" || style == "flatTop" || style == "flatRibbed")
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

int PedalLookAndFeel::getSliderThumbRadius (juce::Slider& slider)
{
    if (slider.getProperties().getWithDefault ("knobStyle", {}).toString().startsWith ("fader"))
        return (int) slider.getProperties().getWithDefault ("faderIndent", 8);
    return LookAndFeel_V4::getSliderThumbRadius (slider);
}

void PedalLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                         float minSliderPos, float maxSliderPos, juce::Slider::SliderStyle style,
                                         juce::Slider& slider)
{
    if (slider.getProperties().getWithDefault ("knobStyle", {}).toString() == "faderAcross")
    {
        // a glossy plastic bead in a slot the art has drawn, a little wider than tall
        const auto colour = juce::Colour ((juce::uint32) (juce::int64) slider.getProperties().getWithDefault ("pointerColour", (juce::int64) 0xfff4f4f0));
        const auto w = (float) (2 * ((int) slider.getProperties().getWithDefault ("faderIndent", 11) - 3));
        const auto bead = juce::Rectangle<float> (w, w * 0.74f).withCentre ({ sliderPos, (float) y + (float) height * 0.5f });
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (bead.translated (0.8f, 1.8f));
        g.setGradientFill (juce::ColourGradient (colour.brighter (slider.isMouseOverOrDragging() ? 0.35f : 0.15f), bead.getCentreX() - w * 0.1f, bead.getY() + bead.getHeight() * 0.25f,
                                                 colour.darker (0.45f), bead.getX(), bead.getBottom() + 2.0f, true));
        g.fillEllipse (bead);
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.fillEllipse (juce::Rectangle<float> (w * 0.2f, w * 0.13f).withCentre ({ bead.getCentreX() - w * 0.06f, bead.getY() + bead.getHeight() * 0.27f }));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (bead, 0.8f);
        return;
    }
    if (slider.getProperties().getWithDefault ("knobStyle", {}).toString() != "fader")
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, width, height, sliderPos, minSliderPos, maxSliderPos, style, slider);
        return;
    }
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const auto cx = bounds.getCentreX();
    const auto indent = 0.5f * (float) slider.getProperties().getWithDefault ("faderCapHeight", 16.0f);
    const auto pill = juce::Colour ((juce::uint32) (juce::int64) slider.getProperties().getWithDefault ("faderCap", (juce::int64) 0));
    const bool drawSlot = (bool) slider.getProperties().getWithDefault ("faderSlot", true);

    // the slot cut in the panel, with the pot's dark track showing through
    if (drawSlot)
    {
        const auto slot = juce::Rectangle<float> (4.0f, bounds.getHeight() + 6.0f).withCentre ({ cx, bounds.getCentreY() });
        g.setColour (juce::Colour (0xff050506));
        g.fillRoundedRectangle (slot, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawLine (slot.getRight() + 0.5f, slot.getY() + 2.0f, slot.getRight() + 0.5f, slot.getBottom() - 2.0f, 0.8f);
    }

    if (! pill.isTransparent())
    {
        // a plain plastic pill (EHX XO Micro Synth): soft shading, a faint highlight
        const auto cap = juce::Rectangle<float> ((float) slider.getWidth() - 2.0f, 2.0f * indent).withCentre ({ cx, sliderPos });
        const auto r = cap.getWidth() * 0.5f;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (cap.translated (0.8f, 2.0f), r);
        g.setGradientFill (juce::ColourGradient (pill.brighter (0.15f), cap.getX(), cap.getY(),
                                                 pill.darker (0.35f), cap.getRight(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, r);
        g.setColour (juce::Colours::white.withAlpha (slider.isMouseOverOrDragging() ? 0.7f : 0.45f));
        g.fillRoundedRectangle (cap.reduced (cap.getWidth() * 0.3f, cap.getHeight() * 0.18f).translated (-cap.getWidth() * 0.12f, -cap.getHeight() * 0.1f), r * 0.4f);
        g.setColour (pill.darker (0.6f).withAlpha (0.8f));
        g.drawRoundedRectangle (cap, r, 0.7f);
        return;
    }

    // the cap: a black moulded block, ridged on top, a white line across its middle
    const auto capW = (float) slider.getWidth() - 2.0f, capH = 2.0f * indent;
    const auto cap = juce::Rectangle<float> (capW, capH).withCentre ({ cx, sliderPos });
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRoundedRectangle (cap.translated (1.0f, 2.5f), 2.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff47484c), cap.getX(), cap.getY(),
                                             juce::Colour (0xff0c0c0d), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 2.5f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    for (int i = 1; i < 4; ++i)
    {
        const auto ry = cap.getY() + cap.getHeight() * (float) i / 8.0f;
        g.drawLine (cap.getX() + 2.0f, ry, cap.getRight() - 2.0f, ry, 0.8f);
        g.drawLine (cap.getX() + 2.0f, cap.getBottom() - (ry - cap.getY()), cap.getRight() - 2.0f, cap.getBottom() - (ry - cap.getY()), 0.8f);
    }
    g.setColour (slider.isMouseOverOrDragging() ? juce::Colour (0xffffffff) : juce::Colour (0xfff0f0ea));
    g.fillRect (juce::Rectangle<float> (capW - 4.0f, 1.8f).withCentre ({ cx, sliderPos }));
    g.setColour (juce::Colour (0xff5a5b60));
    g.drawRoundedRectangle (cap, 2.5f, 0.8f);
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
        // `a` runs clockwise from 12 o'clock, like the pointer's angle, so the flutes must be
        // shifted by -rotation to turn the same way as the pointer (+rotation spun them backwards).
        const auto wave = 0.5f + 0.5f * std::cos ((float) n * (a - rotation));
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
    // shadow on the enclosure (Fairfield knobs draw their own: r is their pointer, not their body)
    g.setColour (juce::Colours::black.withAlpha (style.startsWith ("fairfield") ? 0.0f : 0.45f));
    g.fillEllipse (c.x - r + 1.0f, c.y - r + 3.0f, r * 2.0f, r * 2.0f);

    if (style == "mxr")
    {
        // eight scooped sides sloping up to a glossy top that catches the light, all one moulding
        auto scooped = [&] (float radius)
        {
            juce::Path p;
            for (int i = 0; i < 360; i += 2)
            {
                const auto a = juce::degreesToRadians ((float) i);
                const auto peak = std::abs (std::cos (4.0f * (a - angle - juce::MathConstants<float>::pi / 8.0f)));
                const auto rr = radius * (0.93f + 0.07f * peak);
                const juce::Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
                i == 0 ? p.startNewSubPath (pt) : p.lineTo (pt);
            }
            p.closeSubPath();
            return p;
        };
        const auto body = scooped (r), top = scooped (r * 0.78f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3b3e).brighter (lift), c.x - r * 0.5f, c.y - r, juce::Colour (0xff050506), c.x + r * 0.4f, c.y + r, false));
        g.fillPath (body);
        for (int i = 0; i < 8; ++i) // the edges between the scoops
            line (g, c, angle + juce::MathConstants<float>::pi * (0.125f + 0.25f * (float) i), r * 0.76f, r * 0.97f, 1.0f, juce::Colours::white.withAlpha (0.13f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55565a).brighter (lift), c.x - r * 0.5f, c.y - r * 0.7f, juce::Colour (0xff121214), c.x + r * 0.15f, c.y + r * 0.2f, false));
        g.fillPath (top);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.strokePath (top, juce::PathStrokeType (0.8f));
        line (g, c, angle, r * 0.22f, r * 0.8f, juce::jmax (2.4f, r * 0.11f), pointer);
        return;
    }

    if (style == "jhs" || style == "jhsDot" || style == "jhsBlack")
    {
        // JHS: a round yellow skirt under a seven-lobed yellow cap that turns with the knob, a white
        // line from the middle out across the cap; rotaries also carry a white dot on the skirt.
        // The black version has glossier edges and a dot on every knob
        const bool black = style == "jhsBlack";
        const juce::Colour yellow (black ? 0xff29292b : 0xfff4c20d);
        fillDisc (g, c, r, yellow.brighter (0.15f + lift), yellow.darker (black ? 0.7f : 0.35f));
        g.setColour ((black ? juce::Colours::black : juce::Colour (0xff8a6a00)).withAlpha (0.6f));
        g.drawEllipse (c.x - r + 0.5f, c.y - r + 0.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 1.0f);
        // the cap: seven rounded points with scooped sides between them (the reverse of a fluted edge)
        const auto capR = r * 0.8f;
        juce::Path cap;
        for (int i = 0; i <= 360; ++i)
        {
            const auto a = juce::MathConstants<float>::twoPi * (float) i / 360.0f;
            const auto peak = 0.5f + 0.5f * std::cos (7.0f * (a - angle - juce::MathConstants<float>::pi / 7.0f));
            const auto rr = capR * (0.84f + 0.16f * std::pow (peak, 2.5f));
            const juce::Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
            i == 0 ? cap.startNewSubPath (pt) : cap.lineTo (pt);
        }
        cap.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillPath (cap, juce::AffineTransform::translation (0.0f, 2.0f));
        g.setGradientFill (juce::ColourGradient (yellow.brighter (0.35f + lift), c.x - capR * 0.4f, c.y - capR,
                                                 yellow.darker (0.12f), c.x + capR * 0.3f, c.y + capR, false));
        g.fillPath (cap);
        g.setColour (black ? juce::Colours::white.withAlpha (0.22f) : juce::Colour (0xffb88f00).withAlpha (0.7f));
        g.strokePath (cap, juce::PathStrokeType (0.8f));
        line (g, c, angle, r * 0.08f, capR * 0.72f, juce::jmax (2.2f, r * 0.1f), pointer);
        if (style == "jhsDot" || black)
        {
            const auto dot = c + juce::Point<float> (std::sin (angle), -std::cos (angle)) * (r * 0.9f);
            g.setColour (pointer);
            g.fillEllipse (dot.x - r * 0.07f, dot.y - r * 0.07f, r * 0.14f, r * 0.14f);
        }
        return;
    }

    if (style == "fender" || style == "fenderAmp")
    {
        const bool fromOne = style == "fenderAmp"; // 1 fully down, 10 fully up: no dot for zero
        // Fender Hammertone: a chrome skirt printed 1-10 that turns with the knob (the number at
        // 12 o'clock is the setting), under a black knurled cap with the F moulded in its top
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f6).brighter (lift), c.x - r * 0.5f, c.y - r * 0.8f,
                                                 juce::Colour (0xff7d8086), c.x + r * 0.6f, c.y + r, true));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xff3a3c40));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawEllipse (c.x - r * 0.9f, c.y - r * 0.9f, r * 1.8f, r * 1.8f, 0.6f);
        // number n sits where the knob's own angle for n/10 maps to 12 o'clock (sliders run 225..495 degrees)
        const auto numberFont = panelFont ("Helvetica Neue", juce::jmax (6.0f, r * 0.27f), juce::Font::bold);
        for (int n = fromOne ? 1 : 0; n <= 10; ++n)
        {
            const auto a = angle - juce::degreesToRadians (fromOne ? 225.0f + 30.0f * (float) (n - 1) : 225.0f + 27.0f * (float) n);
            const juce::Point<float> p (c.x + std::sin (a) * r * 0.79f, c.y - std::cos (a) * r * 0.79f);
            g.setColour (juce::Colour (0xff1a1a1c));
            if (n == 0)
            {
                g.fillEllipse (p.x - r * 0.04f, p.y - r * 0.04f, r * 0.08f, r * 0.08f);
                continue;
            }
            juce::GlyphArrangement ga;
            ga.addLineOfText (numberFont, juce::String (n), 0.0f, 0.0f);
            const auto bb = ga.getBoundingBox (0, -1, true);
            juce::Path digits;
            ga.createPath (digits);
            g.fillPath (digits, juce::AffineTransform::translation (-bb.getCentreX(), -bb.getCentreY()).rotated (a).translated (p));
        }
        // the cap
        const auto capR = r * 0.6f;
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillEllipse (c.x - capR, c.y - capR + 2.0f, capR * 2.0f, capR * 2.0f);
        auto knurl = flutedEdge (c, capR, 30, 0.05f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3c40).brighter (lift), c.x, c.y - capR,
                                                 juce::Colour (0xff050506), c.x, c.y + capR, false));
        g.fillPath (knurl);
        fillDisc (g, c, capR * 0.8f, juce::Colour (0xff2a2b2e).brighter (lift), juce::Colour (0xff0c0c0e));
        // the F, turning with the knob (upright at noon)
        juce::GlyphArrangement ga;
        ga.addLineOfText (panelFont ("Georgia", capR * 1.2f, juce::Font::bold | juce::Font::italic), "F", 0.0f, 0.0f);
        const auto bb = ga.getBoundingBox (0, -1, true);
        juce::Path f;
        ga.createPath (f);
        const auto place = juce::AffineTransform::translation (-bb.getCentreX(), -bb.getCentreY())
                               .rotated (angle - juce::degreesToRadians (360.0f)).translated (c);
        g.setColour (juce::Colours::black);
        g.fillPath (f, place.translated (0.6f, 0.8f));
        g.setColour (juce::Colour (0xff55565b).brighter (lift));
        g.fillPath (f, place);
        return;
    }
    if (style == "spaceEcho")
    {
        // TKOG EQ-201: a wide spun-aluminium skirt, a black knurled knob on it, and a polished
        // silver disc in the knob's top; a short white index line on the black knurl
        const juce::Colour rimDark (0xff5d6066);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff7f8fa).brighter (lift), c.x - r * 0.6f, c.y - r * 0.9f,
                                                 rimDark, c.x + r * 0.7f, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        for (float rr = r * 0.62f; rr < r; rr += 1.1f) // the spinning marks
        {
            g.setColour (juce::Colours::white.withAlpha (rr > r * 0.95f ? 0.25f : 0.07f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.5f);
        }
        // two soft glints across the cone
        for (float a : { -0.75f, 2.4f })
        {
            juce::Path glint;
            glint.addPieSegment (c.x - r, c.y - r, r * 2.0f, r * 2.0f, a - 0.22f, a + 0.22f, 0.62f);
            g.setColour (juce::Colours::white.withAlpha (0.22f));
            g.fillPath (glint);
        }
        g.setColour (juce::Colour (0xff3a3c40));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
        // the black knob
        const auto capR = r * 0.6f;
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - capR, c.y - capR + 2.5f, capR * 2.0f, capR * 2.0f);
        auto knurl = flutedEdge (c, capR, 36, 0.05f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff404146).brighter (lift), c.x, c.y - capR,
                                                 juce::Colour (0xff050506), c.x, c.y + capR, false));
        g.fillPath (knurl);
        // the silver top
        const auto topR = capR * 0.74f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfcfd).brighter (lift), c.x - topR * 0.6f, c.y - topR,
                                                 juce::Colour (0xff9a9ea6), c.x + topR * 0.5f, c.y + topR, false));
        g.fillEllipse (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f);
        for (float rr = topR * 0.12f; rr < topR; rr += 1.0f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.05f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.4f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawEllipse (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f, 0.7f);
        line (g, c, angle, topR + 0.5f, capR - 0.5f, juce::jmax (1.8f, r * 0.07f), juce::Colour (0xfff4f4f0));
        return;
    }
    if (style == "trimmer")
    {
        // a small square trimpot: blue body, white rotor with a screwdriver slot and a red index
        const juce::Rectangle<float> box (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colour (0xff2f5fb8).brighter (lift));
        g.fillRoundedRectangle (box, r * 0.18f);
        g.setColour (juce::Colour (0xff173468));
        g.drawRoundedRectangle (box, r * 0.18f, 1.0f);
        fillDisc (g, c, r * 0.72f, juce::Colour (0xfff2f2ee), juce::Colour (0xffb8b8b2));
        line (g, c, angle, -r * 0.6f, r * 0.6f, juce::jmax (1.6f, r * 0.16f), juce::Colour (0xff3a3a3a));
        line (g, c, angle, r * 0.3f, r * 0.62f, juce::jmax (1.2f, r * 0.1f), juce::Colour (0xffd03030));
        return;
    }
    if (style == "klon")
    {
        // Klon Centaur: an oxblood bakelite knob, a stepped collar under a glossy domed cap, and
        // a raised fin of the same plastic as the pointer, running from the cap out past the rim
        const juce::Colour blood (0xff6b2019), deep (0xff2c0906);
        fillDisc (g, c, r, blood.darker (0.25f).brighter (lift), deep);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.0f);
        const auto capR = r * 0.78f;
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - capR, c.y - capR + 1.5f, capR * 2.0f, capR * 2.0f);
        g.setGradientFill (juce::ColourGradient (blood.brighter (0.35f + lift), c.x - capR * 0.45f, c.y - capR * 0.55f,
                                                 deep.brighter (0.1f), c.x + capR * 0.6f, c.y + capR, true));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        // mottled bakelite and a soft gloss
        juce::Random rng (11);
        for (int i = 0; i < 40; ++i)
        {
            const auto a = rng.nextFloat() * juce::MathConstants<float>::twoPi, d = std::sqrt (rng.nextFloat()) * capR * 0.9f;
            g.setColour ((i % 2 == 0 ? juce::Colours::black : blood.brighter (0.6f)).withAlpha (0.08f));
            const auto rr = capR * (0.08f + 0.12f * rng.nextFloat());
            g.fillEllipse (c.x + std::sin (a) * d - rr, c.y - std::cos (a) * d - rr, rr * 2.0f, rr * 2.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.14f + lift));
        g.fillEllipse (c.x - capR * 0.62f, c.y - capR * 0.7f, capR * 0.75f, capR * 0.45f);
        // the fin: dark edge, lit face
        line (g, c, angle, capR * 0.55f, r * 1.12f, juce::jmax (3.2f, r * 0.13f), deep);
        line (g, c, angle, capR * 0.6f, r * 1.08f, juce::jmax (1.6f, r * 0.06f), blood.brighter (0.8f + lift));
        return;
    }
    if (style == "smoothBlack")
    {
        // EHX Nano: a smooth matte black cylinder, a soft bevel round the top, a white line to the edge
        fillDisc (g, c, r, juce::Colour (0xff2e2e31).brighter (lift), juce::Colour (0xff050506));
        fillDisc (g, c, r * 0.86f, juce::Colour (0xff1d1d20).brighter (lift), juce::Colour (0xff101012));
        g.setColour (juce::Colours::white.withAlpha (0.09f));
        g.drawEllipse (c.x - r * 0.86f, c.y - r * 0.86f, r * 1.72f, r * 1.72f, 1.0f);
        g.setColour (juce::Colours::black);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.2f);
        line (g, c, angle, r * 0.25f, r * 0.9f, juce::jmax (2.4f, r * 0.07f), pointer);
        return;
    }
    if (style == "ehx")
    {
        // Electro-Harmonix big box: a black knob with a finely knurled side, a flat matte top and
        // a short white line near the edge; a sliver of the silver shaft collar shows underneath
        g.setColour (juce::Colour (0xffb9bbbe));
        g.drawEllipse (c.x - r + 0.5f, c.y - r + 1.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 1.2f);
        auto side = flutedEdge (c, r * 0.97f, 40, 0.04f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3d41).brighter (lift), c.x - r * 0.3f, c.y - r,
                                                 juce::Colour (0xff050506), c.x + r * 0.3f, c.y + r, false));
        g.fillPath (side);
        fillDisc (g, c, r * 0.8f, juce::Colour (0xff2a2b2f).brighter (lift), juce::Colour (0xff0d0d0f));
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (c.x - r * 0.8f, c.y - r * 0.8f, r * 1.6f, r * 1.6f, 1.0f);
        line (g, c, angle, r * 0.5f, r * 0.76f, juce::jmax (2.0f, r * 0.07f), pointer);
        return;
    }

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
    if (style == "glossyDome")
    {
        // ZVEX Vexter: a big domed black knob with a glossy reflection and a white line
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2f3a44).brighter (lift), c.x, c.y - r,
                                                 juce::Colour (0xff050608), c.x, c.y + r, false));
        g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
        // the reflection: a soft blue-grey band across the dome, and a bright rim on top
        juce::Path band;
        band.addEllipse (c.x - r * 0.82f, c.y - r * 0.25f, r * 1.64f, r * 0.8f);
        g.setColour (juce::Colour (0xff5d7488).withAlpha (0.45f));
        g.fillPath (band);
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.drawEllipse (c.x - r * 0.93f, c.y - r * 0.93f, r * 1.86f, r * 1.86f, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.2f));
        g.fillEllipse (c.x - r * 0.55f, c.y - r * 0.8f, r * 0.7f, r * 0.32f);
        g.setColour (juce::Colours::black);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.5f);
        line (g, c, angle, r * 0.35f, r * 0.9f, juce::jmax (3.0f, r * 0.11f), juce::Colour (0xfff7f7f4));
        return;
    }
    if (style == "chaseBliss")
    {
        // Chase Bliss: a finely knurled silver-white skirt, a flat white cap with a ring groove,
        // and a raised white ridge from the centre out to the edge as the pointer
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (c.x - r, c.y - r + 2.5f, r * 2.0f, r * 2.0f);
        auto skirt = flutedEdge (c, r, 44, 0.025f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f4f2).brighter (lift), c.x - r * 0.5f, c.y - r,
                                                 juce::Colour (0xff9c9ea2), c.x + r * 0.5f, c.y + r, false));
        g.fillPath (skirt);
        g.setColour (juce::Colour (0xff7d7f84));
        g.strokePath (skirt, juce::PathStrokeType (0.6f));
        const auto capR = r * 0.8f;
        fillDisc (g, c, capR, juce::Colour (0xfffdfdfc).brighter (lift), juce::Colour (0xffd9dadc));
        g.setColour (juce::Colour (0xffb5b7bb));
        g.drawEllipse (c.x - capR * 0.72f, c.y - capR * 0.72f, capR * 1.44f, capR * 1.44f, 0.8f);
        line (g, c, angle + 0.06f, r * 0.05f, r * 0.96f, juce::jmax (2.0f, r * 0.08f), juce::Colour (0xffa9abaf));
        line (g, c, angle, r * 0.05f, r * 0.96f, juce::jmax (2.0f, r * 0.08f), juce::Colour (0xffffffff));
        return;
    }
    if (style == "chaseBlissBlack")
    {
        // Chase Bliss black knob: a finely knurled black skirt, a spun black cap with a ring groove,
        // and a flat coloured line from the centre out to the rim
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - r, c.y - r + 2.5f, r * 2.0f, r * 2.0f);
        auto skirt = flutedEdge (c, r, 52, 0.02f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3c3e).brighter (lift), c.x - r * 0.4f, c.y - r,
                                                 juce::Colour (0xff08080a), c.x + r * 0.4f, c.y + r, false));
        g.fillPath (skirt);
        const auto capR = r * 0.84f;
        fillDisc (g, c, capR, juce::Colour (0xff2b2d30).brighter (lift), juce::Colour (0xff131416));
        for (float a : { 0.75f, 3.9f }) // the sheen of the spun metal
        {
            juce::Path sector;
            sector.addPieSegment (c.x - capR * 0.72f, c.y - capR * 0.72f, capR * 1.44f, capR * 1.44f, a - 0.4f, a + 0.4f, 0.0f);
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillPath (sector);
        }
        g.setColour (juce::Colour (0xff050506));
        g.drawEllipse (c.x - capR * 0.76f, c.y - capR * 0.76f, capR * 1.52f, capR * 1.52f, juce::jmax (0.8f, r * 0.05f));
        line (g, c, angle, -r * 0.04f, r * 0.94f, juce::jmax (2.0f, r * 0.15f), pointer);
        return;
    }
    if (style == "fairfield" || style == "fairfieldLine")
    {
        // Fairfield Circuitry: a black bakelite knob, its finely knurled skirt showing below the
        // glossy cap, with a teardrop pointer that reaches past the edge. r is the pointer's reach.
        const auto base = r * 0.72f;
        auto at = [&] (float along, float across) // along the pointer, and to its right
        {
            return juce::Point<float> (c.x + std::sin (angle) * along + std::cos (angle) * across,
                                       c.y - std::cos (angle) * along + std::sin (angle) * across);
        };
        juce::Path fin;
        fin.startNewSubPath (at (r, 0.0f));
        fin.quadraticTo (at (base * 1.08f, base * 0.12f), at (base * 0.84f, base * 0.52f));
        fin.lineTo (at (base * 0.84f, -base * 0.52f));
        fin.quadraticTo (at (base * 1.08f, -base * 0.12f), at (r, 0.0f));
        fin.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillEllipse (c.x - base, c.y - base + 3.0f, base * 2.0f, base * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6a6d).brighter (lift), at (r, 0.0f), juce::Colour (0xff1d1d1f), at (base * 0.7f, 0.0f), false));
        g.fillPath (fin);
        auto skirt = flutedEdge (c, base, 60, 0.02f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3c3f).brighter (lift), c.x, c.y - base, juce::Colour (0xff5c5c60), c.x, c.y + base, false));
        g.fillPath (skirt);
        g.setColour (juce::Colour (0xff0c0c0d));
        g.strokePath (skirt, juce::PathStrokeType (0.9f));
        // the cap, set slightly high because the photos look down on it
        const auto capR = base * 0.87f;
        const auto cap = juce::Point<float> (c.x, c.y - base * 0.06f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff434346).brighter (lift), cap.x - capR * 0.4f, cap.y - capR,
                                                 juce::Colour (0xff111112), cap.x + capR * 0.3f, cap.y + capR, false));
        g.fillEllipse (cap.x - capR, cap.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillEllipse (cap.x - capR * 0.72f, cap.y - capR * 0.84f, capR * 1.2f, capR * 0.62f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (cap.x - capR, cap.y - capR, capR * 2.0f, capR * 2.0f, 0.8f);
        if (style == "fairfieldLine")
            line (g, c, angle, base * 0.62f, r * 0.97f, juce::jmax (1.6f, r * 0.04f), juce::Colour (0xfff0f0ec));
        else // a faint crease, so the small knobs can be read at a glance
            line (g, c, angle, base * 0.9f, r * 0.94f, 1.2f, juce::Colours::white.withAlpha (0.45f));
        return;
    }
    if (style == "barGrip")
    {
        // Fulltone OCD: a round black skirt, and a raised grip bar right across it carrying a white line
        fillDisc (g, c, r, juce::Colour (0xff38383b).brighter (lift), juce::Colour (0xff070708));
        g.setColour (juce::Colours::black);
        g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 1.2f);
        fillDisc (g, c, r * 0.86f, juce::Colour (0xff202023).brighter (lift), juce::Colour (0xff0d0d0f));
        juce::Path bar;
        bar.startNewSubPath (-r * 0.3f, -r * 0.88f);
        bar.quadraticTo (0.0f, -r * 1.0f, r * 0.3f, -r * 0.88f);
        bar.quadraticTo (r * 0.42f, 0.0f, r * 0.3f, r * 0.86f);
        bar.quadraticTo (0.0f, r * 0.96f, -r * 0.3f, r * 0.86f);
        bar.quadraticTo (-r * 0.42f, 0.0f, -r * 0.3f, -r * 0.88f);
        bar.closeSubPath();
        const auto turn = juce::AffineTransform::rotation (angle).translated (c);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillPath (bar, turn.translated (0.0f, 2.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff57575b).brighter (lift), c.x - r * 0.5f, c.y - r * 0.8f,
                                                 juce::Colour (0xff161618), c.x + r * 0.5f, c.y + r * 0.8f, false));
        g.fillPath (bar, turn);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.strokePath (bar, juce::PathStrokeType (0.8f), turn);
        line (g, c, angle, r * 0.12f, r * 0.9f, juce::jmax (2.0f, r * 0.08f), pointer);
        return;
    }
    if (style == "eae")
    {
        // EAE Longsword: a glossy black skirt, a ribbed body, a spun-aluminium top whose light stays put
        // as it turns, and a white line on the body with a dot on the skirt
        fillDisc (g, c, r, juce::Colour (0xff3a3a3e).brighter (lift), juce::Colour (0xff050506));
        g.setColour (juce::Colours::black);
        g.drawEllipse (c.x - r + 0.5f, c.y - r + 0.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 1.0f);
        const auto body = flutedEdge (c, r * 0.86f, 12, 0.06f, angle + juce::MathConstants<float>::pi / 12.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillPath (body, juce::AffineTransform::translation (0.0f, 1.5f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4a4f).brighter (lift), c.x - r * 0.4f, c.y - r * 0.8f,
                                                 juce::Colour (0xff09090a), c.x + r * 0.3f, c.y + r * 0.5f, false));
        g.fillPath (body);
        const auto topR = r * 0.61f;
        line (g, c, angle, topR + r * 0.05f, r * 0.8f, juce::jmax (1.8f, r * 0.065f), juce::Colours::white);
        const auto dot = c.getPointOnCircumference (r * 0.92f, angle);
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (r * 0.1f, r * 0.1f).withCentre (dot));
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.fillEllipse (c.x - topR - 1.0f, c.y - topR - 1.0f, topR * 2.0f + 2.0f, topR * 2.0f + 2.0f);
        g.setColour (juce::Colour (0xffb4b4b6).brighter (lift));
        g.fillEllipse (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f);
        for (int i = 0; i < 4; ++i)
            for (auto [half, alpha] : { std::pair { 0.55f, 0.18f }, std::pair { 0.36f, 0.22f }, std::pair { 0.18f, 0.3f } })
            {
                juce::Path wedge;
                const auto mid = juce::MathConstants<float>::halfPi * (float) i + 0.7f;
                wedge.addPieSegment (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f, mid - half, mid + half, 0.0f);
                g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colour (0xff55565a)).withAlpha (alpha));
                g.fillPath (wedge);
            }
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        for (float q = 0.2f; q < 1.0f; q += 0.16f) // the lathe's rings
            g.drawEllipse (c.x - topR * q, c.y - topR * q, topR * q * 2.0f, topR * q * 2.0f, 0.7f);
        return;
    }
    if (style == "flatRibbed")
    {
        // Hughes & Kettner Tube Factor: a plastic knob (its colour passed as `pointer`) with a ribbed side, a ring round
        // its flat top and a white line that runs over the edge
        const auto side = flutedEdge (c, r, 28, 0.045f, angle);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillPath (side, juce::AffineTransform::translation (0.6f, 2.4f));
        g.setGradientFill (juce::ColourGradient (pointer.brighter (0.3f + lift), c.x - r * 0.4f, c.y - r, pointer.darker (0.8f), c.x + r * 0.3f, c.y + r, false));
        g.fillPath (side);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.strokePath (side, juce::PathStrokeType (0.7f));
        const auto topR = r * 0.8f;
        fillDisc (g, c, topR, pointer.brighter (0.18f + lift), pointer.darker (0.25f));
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.drawEllipse (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f, 1.0f);
        line (g, c, angle, r * 0.42f, r * 0.96f, juce::jmax (2.0f, r * 0.1f), juce::Colour (0xfff7f7f4));
        return;
    }
    if (style == "flatTop")
    {
        // Death By Audio Rooms: a tall black barrel with fine ribs, its flat aluminium top nearly as wide
        auto barrel = flutedEdge (c, r, juce::jlimit (24, 60, juce::roundToInt (r * 1.4f)), 0.035f, angle);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillPath (barrel, juce::AffineTransform::translation (0.6f, 2.4f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3c40).brighter (lift), c.x - r * 0.4f, c.y - r, juce::Colour (0xff060607), c.x + r * 0.3f, c.y + r, false));
        g.fillPath (barrel);
        const auto topR = r * 0.8f;
        brushedDisc (g, c, topR);
        for (int i = 0; i < 4; ++i)
        {
            juce::Path wedge; // the light on spun metal stays put as the knob turns
            const auto mid = juce::MathConstants<float>::halfPi * (float) i + 0.75f;
            wedge.addPieSegment (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f, mid - 0.4f, mid + 0.4f, 0.0f);
            g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colour (0xff77787c)).withAlpha (0.16f));
            g.fillPath (wedge);
        }
        line (g, c, angle, 0.0f, topR * 0.95f, juce::jmax (1.8f, r * 0.06f), juce::Colour (0xff141416));
        return;
    }
    if (style == "wideTop" || style == "clearBody")
    {
        // Death By Audio's knobs: a scalloped rim round a spun-aluminium top whose light stays put as it turns.
        // Black with a white line (Fuzz War), or see-through with a black one (Space Bender)
        const bool clear = style == "clearBody";
        const auto topR = r * (clear ? 0.6f : 0.72f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (c.x - r + 0.6f, c.y - r + 2.2f, r * 2.0f, r * 2.0f);
        if (clear)
            fillDisc (g, c, r, juce::Colour (0xffc3ccc6).brighter (lift), juce::Colour (0xff6f7873));
        else
            fillDisc (g, c, r, juce::Colour (0xff2b2b2e).brighter (lift), juce::Colour (0xff040405));
        const auto body = flutedEdge (c, r * 0.93f, 10, clear ? 0.09f : 0.055f, angle + juce::MathConstants<float>::pi / 10.0f);
        g.setGradientFill (clear ? juce::ColourGradient (juce::Colour (0xffe9efea).brighter (lift), c.x - r * 0.5f, c.y - r * 0.8f, juce::Colour (0xff8b948f), c.x + r * 0.4f, c.y + r * 0.8f, false)
                                 : juce::ColourGradient (juce::Colour (0xff505054).brighter (lift), c.x - r * 0.5f, c.y - r * 0.9f, juce::Colour (0xff0b0b0c), c.x + r * 0.2f, c.y + r * 0.4f, false));
        g.fillPath (body);
        g.setColour ((clear ? juce::Colour (0xff4f5853) : juce::Colours::white).withAlpha (clear ? 0.5f : 0.22f));
        g.strokePath (body, juce::PathStrokeType (0.8f));
        line (g, c, angle, topR - 1.0f, r * 0.97f, juce::jmax (2.0f, r * 0.075f), clear ? juce::Colour (0xff101211) : juce::Colour (0xfffafaf7));
        if (clear)
            line (g, c, angle, topR * 0.72f, topR, juce::jmax (1.6f, r * 0.055f), juce::Colour (0xff101211));
        g.setColour (juce::Colours::black.withAlpha (clear ? 0.35f : 0.8f));
        g.fillEllipse (c.x - topR - 0.8f, c.y - topR - 0.8f, topR * 2.0f + 1.6f, topR * 2.0f + 1.6f);
        g.setColour (juce::Colour (0xffb9b9ba).brighter (lift));
        g.fillEllipse (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f);
        for (int i = 0; i < 4; ++i)
            for (auto [half, alpha] : { std::pair { 0.6f, 0.16f }, std::pair { 0.4f, 0.2f }, std::pair { 0.2f, 0.26f } })
            {
                juce::Path wedge;
                const auto mid = juce::MathConstants<float>::halfPi * (float) i + 0.65f;
                wedge.addPieSegment (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f, mid - half, mid + half, 0.0f);
                g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colour (0xff6a6b6e)).withAlpha (alpha));
                g.fillPath (wedge);
            }
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        for (float q = 0.15f; q < 1.0f; q += 0.13f)
            g.drawEllipse (c.x - topR * q, c.y - topR * q, topR * q * 2.0f, topR * q * 2.0f, 0.7f);
        if (clear) // the line runs on across the aluminium's edge
            line (g, c, angle, topR * 0.72f, topR + 1.0f, juce::jmax (1.6f, r * 0.055f), juce::Colour (0xff101211));
        return;
    }
    if (style == "mantic")
    {
        // Mantic Flex: a glossy knob moulded in one bright colour (passed as `pointer`): a round skirt,
        // a scalloped body, a spun-aluminium top and a white line from the top to the edge
        fillDisc (g, c, r, pointer.brighter (0.12f + lift), pointer.darker (0.45f));
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (c.x - r + 0.4f, c.y - r + 0.4f, r * 2.0f - 0.8f, r * 2.0f - 0.8f, 0.8f);
        const auto body = flutedEdge (c, r * 0.86f, 8, 0.13f, angle + juce::MathConstants<float>::pi / 8.0f);
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillPath (body, juce::AffineTransform::translation (0.0f, 1.8f));
        g.setGradientFill (juce::ColourGradient (pointer.brighter (0.4f + lift), c.x - r * 0.4f, c.y - r * 0.9f,
                                                 pointer.darker (0.12f), c.x + r * 0.2f, c.y + r * 0.6f, false));
        g.fillPath (body);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.strokePath (body, juce::PathStrokeType (0.8f));
        const auto topR = r * 0.5f;
        line (g, c, angle, topR, r * 0.98f, juce::jmax (2.2f, r * 0.11f), juce::Colour (0xfffbfbf6));
        brushedDisc (g, c, topR);
        for (int i = 0; i < 4; ++i)
        {
            juce::Path wedge; // the light on spun metal stays put as the knob turns
            const auto mid = juce::MathConstants<float>::halfPi * (float) i + 0.5f;
            wedge.addPieSegment (c.x - topR, c.y - topR, topR * 2.0f, topR * 2.0f, mid - 0.25f, mid + 0.25f, 0.0f);
            g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colour (0xff2c2d30)).withAlpha (0.25f));
            g.fillPath (wedge);
        }
        return;
    }
    if (style == "moog")
    {
        // Moogerfooger: a fluted black body on a round skirt, a white pointer from the cap to the
        // edge, and a spun-aluminium cap whose light wedges stay put as it turns
        fillDisc (g, c, r, juce::Colour (0xff232325).brighter (lift), juce::Colour (0xff050505));
        const auto body = flutedEdge (c, r * 0.9f, 10, 0.12f, angle + juce::MathConstants<float>::pi / 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff48484c).brighter (lift), c.x - r * 0.4f, c.y - r,
                                                 juce::Colour (0xff0a0a0b), c.x + r * 0.3f, c.y + r * 0.7f, false));
        g.fillPath (body);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (body, juce::PathStrokeType (0.7f));
        const auto capR = r * 0.56f;
        line (g, c, angle, capR, r * 0.98f, juce::jmax (2.0f, r * 0.11f), juce::Colour (0xfff7f7f4));
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.fillEllipse (c.x - capR - 1.0f, c.y - capR - 1.0f, capR * 2.0f + 2.0f, capR * 2.0f + 2.0f);
        g.setColour (juce::Colour (0xff85878b).brighter (lift));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        for (int i = 0; i < 4; ++i)
            for (auto [half, alpha] : { std::pair { 0.42f, 0.28f }, std::pair { 0.26f, 0.35f }, std::pair { 0.12f, 0.45f } })
            {
                const auto mid = juce::MathConstants<float>::halfPi * (float) i + 0.12f;
                juce::Path wedge;
                wedge.addPieSegment (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, mid - half, mid + half, 0.0f);
                g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colour (0xff2c2d30)).withAlpha (i % 2 == 0 ? alpha : alpha * 0.6f));
                g.fillPath (wedge);
            }
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 0.8f);
        return;
    }
    if (style == "ssbsWhite")
    {
        // Smallsound/Bigsound Mini: a white plastic knob with ten rounded flutes round its side, a
        // spun-aluminium cone in its top and a small black index notch on the rim
        auto skirt = flutedEdge (c, r, 10, 0.07f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffdfdfb).brighter (lift), c.x - r * 0.5f, c.y - r,
                                                 juce::Colour (0xffc9cac6), c.x + r * 0.5f, c.y + r, false));
        g.fillPath (skirt);
        g.setColour (juce::Colour (0xff9fa09c));
        g.strokePath (skirt, juce::PathStrokeType (0.8f));
        // the flat white top ring
        fillDisc (g, c, r * 0.86f, juce::Colour (0xfff7f7f4).brighter (lift), juce::Colour (0xffdcdcd8));
        // the spun-aluminium cone: a radial sweep from bright to grey, fine spinning rings, a dark sector
        const auto capR = r * 0.68f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff6f7f9).brighter (lift), c.x - capR * 0.7f, c.y - capR * 0.7f,
                                                 juce::Colour (0xff7c8086), c.x + capR * 0.8f, c.y + capR * 0.8f, false));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        for (float a : { 0.6f, 3.74f })
        {
            juce::Path sector;
            sector.addPieSegment (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, a - 0.35f, a + 0.35f, 0.0f);
            g.setColour (juce::Colours::black.withAlpha (0.12f));
            g.fillPath (sector);
        }
        for (float rr = capR * 0.1f; rr < capR; rr += 1.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.4f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 0.7f);
        line (g, c, angle, r * 0.84f, r * 1.0f, juce::jmax (1.6f, r * 0.06f), juce::Colour (0xff151515));
        return;
    }
    if (style == "whiteScallop")
    {
        // ZVEX hand-painted boxes: white scalloped knob, pinkish shading, black line
        auto knob = flutedEdge (c, r, 9, 0.09f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.brighter (lift), c.x - r * 0.4f, c.y - r,
                                                 juce::Colour (0xffe6cfcf), c.x + r * 0.4f, c.y + r, false));
        g.fillPath (knob);
        g.setColour (juce::Colour (0xffc9a9a9));
        g.strokePath (knob, juce::PathStrokeType (0.8f));
        fillDisc (g, c, r * 0.7f, juce::Colours::white, juce::Colour (0xfff0e6e4));
        line (g, c, angle, r * 0.15f, r * 0.62f, juce::jmax (2.0f, r * 0.08f), juce::Colour (0xff141414));
        return;
    }
    if (style == "bossOrange")
    {
        // HM-2W: a finely knurled black skirt under a big glossy orange cap, black line across the cap
        auto skirt = flutedEdge (c, r, 44, 0.025f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3c).brighter (lift), c.x, c.y - r,
                                                 juce::Colour (0xff050505), c.x, c.y + r, false));
        g.fillPath (skirt);
        const auto capR = r * 0.74f;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (c.x - capR, c.y - capR + 1.2f, capR * 2.0f, capR * 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbb46a).brighter (lift), c.x - capR * 0.5f, c.y - capR,
                                                 juce::Colour (0xffd9761f), c.x + capR * 0.5f, c.y + capR, false));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.25f)); // glossy highlight
        g.fillEllipse (c.x - capR * 0.6f, c.y - capR * 0.85f, capR * 1.0f, capR * 0.55f);
        line (g, c, angle, capR * 0.25f, capR * 0.95f, juce::jmax (2.0f, r * 0.09f), juce::Colour (0xff141414));
        return;
    }
    if (style == "bossSmall" || style == "bossLine")
    {
        auto skirt = flutedEdge (c, r, 18, 0.07f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3c3c3f).brighter (lift), c.x, c.y - r, juce::Colour (0xff060606), c.x, c.y + r, false));
        g.fillPath (skirt);
        const bool plain = style == "bossLine";
        const auto cap = plain ? juce::Colour (0xff29292b) : pointer;
        const auto capR = r * 0.74f;
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillEllipse (c.x - capR, c.y - capR + 1.2f, capR * 2.0f, capR * 2.0f);
        g.setGradientFill (juce::ColourGradient (cap.brighter (0.25f + lift), c.x - capR * 0.5f, c.y - capR, cap.darker (0.45f), c.x + capR * 0.5f, c.y + capR, false));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        line (g, c, angle, plain ? r * 0.2f : capR * 0.3f, plain ? r * 0.95f : capR * 0.97f, juce::jmax (2.0f, r * 0.11f), plain ? pointer : juce::Colour (0xff141414));
        return;
    }
    if (style == "bossBig" || style == "bossChecker")
    {
        // Boss compact knobs: black skirt, big brushed warm-silver cap, the white line on the skirt
        const bool checker = style == "bossChecker";
        auto skirt = checker ? flutedEdge (c, r, 40, 0.03f, angle) : flutedEdge (c, r, 22, 0.07f, angle);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff38383a).brighter (lift), c.x, c.y - r,
                                                 juce::Colour (0xff040404), c.x, c.y + r, false));
        g.fillPath (skirt);
        const auto capR = r * (checker ? 0.66f : 0.6f);
        if (checker)
        {
            // two rows of alternating light and dark squares round the skirt, turning with the knob
            const int n = 28;
            const float rows[] = { capR + (r - capR) * 0.08f, capR + (r - capR) * 0.5f, r * 0.97f };
            for (int row = 0; row < 2; ++row)
                for (int i = 0; i < n; ++i)
                {
                    if ((i + row) % 2 != 0)
                        continue;
                    const auto a0 = angle + juce::MathConstants<float>::twoPi * (float) i / (float) n;
                    const auto a1 = a0 + juce::MathConstants<float>::twoPi / (float) n;
                    juce::Path cell;
                    cell.addCentredArc (c.x, c.y, rows[row + 1], rows[row + 1], 0.0f, a0, a1, true);
                    cell.addCentredArc (c.x, c.y, rows[row], rows[row], 0.0f, a1, a0, false);
                    cell.closeSubPath();
                    g.setColour (juce::Colour (0xff4a4a4c).brighter (lift).withAlpha (row == 0 ? 0.95f : 0.8f));
                    g.fillPath (cell);
                }
        }
        else
        {
            g.setColour (juce::Colours::white.withAlpha (0.1f));
            g.drawEllipse (c.x - r * 0.86f, c.y - r * 0.86f, r * 1.72f, r * 1.72f, 0.7f);
        }
        line (g, c, angle, capR + 1.0f, r * 0.97f, juce::jmax (2.0f, r * 0.08f), juce::Colour (0xfff7f7f2));
        // the cap: a gold-tinted brushed aluminium disc lit from the top left
        const bool tinted = pointer != juce::Colour (0xfff4f4f0);
        g.setGradientFill (juce::ColourGradient ((tinted ? pointer : juce::Colour (0xffd8c7a4)).brighter (lift), c.x - capR * 0.6f, c.y - capR,
                                                 tinted ? pointer.darker (0.8f) : juce::Colour (0xff76664b), c.x + capR * 0.6f, c.y + capR, false));
        g.fillEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f);
        for (float rr = capR * 0.12f; rr < capR; rr += 1.2f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2.0f, rr * 2.0f, 0.5f);
        }
        juce::Path sheen; // the bright wedge of a spun cap
        sheen.addPieSegment (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, -0.9f, -0.2f, 0.0f);
        sheen.addPieSegment (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 2.25f, 2.95f, 0.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.fillPath (sheen);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.drawEllipse (c.x - capR, c.y - capR, capR * 2.0f, capR * 2.0f, 0.9f);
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
