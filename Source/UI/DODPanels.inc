// DOD panels: the Overdrive Preamp 250, Envelope Filter 440 and Gonkulator, all in DOD's one enclosure with its
// broken frame and striped footswitch box. Traced from photos of the reissues, and of a gray 1979 pedal for the 250's
// second paint job (2026-12-25). Included by PedalPanels.cpp after MXRDistortionPanel.inc (uses its mxrLettering).

namespace dodPanel
{
constexpr int width = 236, height = 426;
static const Pt led (58, 334), stomp (118, 334);

/** The stencil DOD logo, 76 x 32 at full size, its top left corner at `at`. */
static void logo (juce::Graphics& g, juce::Colour ink, Pt at, float logoWidth)
{
    juce::Path p;
    auto letterD = [&p] (float x, float leftTop, float shoulder)
    {
        // the stem and foot, then the bowl
        p.startNewSubPath (x + 132, 48);
        p.lineTo (x + 132, 262);
        p.cubicTo (x + 134, 300, x + 160, 312, x + 200, 312);
        p.quadraticTo (x + 245, 310, x + 286, 286);
        p.quadraticTo (x + 235, 362, x + 135, 362);
        p.cubicTo (x + 95, 362, x + 73, 350, x + 73, 325);
        p.lineTo (x + 73, shoulder);
        if (leftTop > 100.0f)
            p.quadraticTo (x + 118, 190, x + 92, 86); // the second D leans against the O
        else
            p.lineTo (x + 73, 114);
        p.closeSubPath();
        p.startNewSubPath (x + 188, 90);
        p.cubicTo (x + 240, 66, x + 298, 112, x + 298, 172);
        p.quadraticTo (x + 294, 232, x + 232, 250);
        p.cubicTo (x + 236, 200, x + 222, 165, x + 188, 146);
        p.closeSubPath();
    };
    letterD (0, 0, 114);
    letterD (535, 200, 262);

    p.startNewSubPath (388, 80); // the O: a crescent at the lower left, a cap at the upper right
    p.quadraticTo (362, 118, 362, 166);
    p.cubicTo (364, 245, 420, 306, 498, 306);
    p.quadraticTo (560, 304, 605, 264);
    p.cubicTo (560, 330, 500, 358, 432, 358);
    p.cubicTo (370, 356, 330, 318, 310, 268);
    p.quadraticTo (348, 205, 342, 128);
    p.closeSubPath();
    p.startNewSubPath (422, 132);
    p.cubicTo (440, 92, 474, 75, 510, 75);
    p.cubicTo (560, 76, 597, 118, 597, 165);
    p.quadraticTo (594, 228, 540, 248);
    p.cubicTo (538, 180, 494, 134, 422, 132);
    p.closeSubPath();

    const auto scale = logoWidth / 760.0f;
    p.applyTransform (juce::AffineTransform::translation (-73.0f, -48.0f).scaled (scale).translated (at));
    g.setColour (ink);
    g.fillPath (p);
}

struct Label { const char* text; float x; float gap; };

/** Paint, frame and stripes. Leaves a hole where the bypass LED shines through, so it can be drawn over it. */
static void enclosure (juce::Graphics& g, juce::Colour paint, juce::Colour ink, const std::vector<Label>& topLabels)
{
    const Rect body (2, 2, width - 4.0f, height - 4.0f);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path shape;
        shape.addRoundedRectangle (body, 9.0f);
        shape.addEllipse (Rect (13, 13).withCentre (led));
        shape.setUsingNonZeroWinding (false);
        g.reduceClipRegion (shape);
        g.setGradientFill (juce::ColourGradient (paint.brighter (0.14f), 0, 2, paint.darker (0.16f), 0, body.getBottom(), false));
        g.fillRect (body);
        juce::Random rng (250); // metallic flake
        for (int i = 0; i < 1800; ++i)
        {
            g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f));
            g.fillRect (2.0f + rng.nextFloat() * body.getWidth(), 2.0f + rng.nextFloat() * body.getHeight(), 1.3f, 1.3f);
        }
        for (const auto y : { 16.0f, 409.0f }) // where the lid meets the ends
        {
            g.setColour (juce::Colours::black.withAlpha (0.28f));
            g.fillRect (2.0f, y, body.getWidth(), 1.2f);
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.fillRect (2.0f, y + 1.2f, body.getWidth(), 1.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawRoundedRectangle (body.reduced (1.0f), 8.0f, 1.0f);

        // the stripes
        const Rect box (14, 295, 208, 101);
        g.setColour (ink);
        g.drawRoundedRectangle (box, 5.0f, 6.0f);
        for (int i = 0; i < 17; ++i)
            g.fillRect (box.getX() + 208.0f * (float) (i + 1) / 18.0f - 2.9f, box.getY(), 5.8f, box.getHeight());
    }

    // the frame, with gaps for the names on it
    {
        juce::Graphics::ScopedSaveState save (g);
        const Rect frame (14, 31, 208, 253);
        for (const auto& l : topLabels)
            g.excludeClipRegion (Rect (l.gap, 16.0f).withCentre ({ l.x, 31.0f }).toNearestInt());
        g.excludeClipRegion ({ 6, 218, 16, 36 });
        g.excludeClipRegion ({ 214, 222, 16, 28 });
        juce::Path line;
        line.addRoundedRectangle (frame.getX(), frame.getY(), frame.getWidth(), frame.getHeight(), 5.0f, 5.0f, true, true, false, false);
        g.setColour (ink);
        g.strokePath (line, juce::PathStrokeType (6.0f));
    }
    const auto small = font ("Helvetica Neue", 12.5f);
    for (const auto& l : topLabels)
        print (g, l.text, small, ink, Rect (l.gap, 15).withCentre ({ l.x, 31.0f }));
    printRotated (g, "OUT", font ("Helvetica Neue", 11.0f), ink, Rect (34, 13).withCentre ({ 14, 236 }), 90.0f);
    printRotated (g, "IN", font ("Helvetica Neue", 11.0f), ink, Rect (28, 13).withCentre ({ 222, 236 }), -90.0f);

    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f1f3), led.x, led.y - 10, juce::Colour (0xff6d6f74), led.x, led.y + 10, false));
    g.drawEllipse (Rect (16, 16).withCentre (led), 3.4f); // the LED's chrome bezel
}

static PanelDesign base()
{
    PanelDesign d;
    d.width = width;
    d.height = height;
    d.bypassAt = stomp;
    d.ledAt = led;
    d.ledColour = juce::Colour (0xff35a6ff);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::silverSkirt;
    d.knobDiameter = 86.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchText = juce::Colours::transparentBlack; // the switches' names are in the art
    return d;
}
} // namespace dodPanel

/** Yellow or gray with its Version switch. */
static PanelDesign dodOverdrive250()
{
    auto d = dodPanel::base();
    d.at = { { 57, 88 }, { 179, 88 }, { 194, 172 } }; // Gain, Level, Version
    d.art = [] (juce::Graphics& g, Rect) // what shows round the LED
    {
        g.setColour (juce::Colour (0xff17171a));
        g.fillEllipse (Rect (16, 16).withCentre (dodPanel::led));
    };
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        const bool isYellow = v.size() <= (size_t) dod250::version || dod250::versionOf (v[dod250::version]) == dod250::yellow;
        const auto ink = juce::Colour (isYellow ? 0xff17160f : 0xffdcd63c);
        dodPanel::enclosure (g, juce::Colour (isYellow ? 0xffecc32b : 0xff474a4f), ink, { { "GAIN", 57, 46 }, { "LEVEL", 179, 52 } });
        dodPanel::logo (g, ink, { 30, 156 }, 88.0f);
        const auto small = font ("Helvetica Neue", 11.5f);
        print (g, "YELLOW", small, ink.withAlpha (isYellow ? 1.0f : 0.5f), { 124, 147, 56, 14 }, juce::Justification::centredRight);
        print (g, "GRAY", small, ink.withAlpha (isYellow ? 0.5f : 1.0f), { 124, 183, 56, 14 }, juce::Justification::centredRight);
        mxrLettering (g, "OVERDRIVE", font ("Helvetica Neue", 30.0f, false), ink, { 118, 220 }, 176.0f, 22.0f);
        mxrLettering (g, "PREAMP 250", font ("Helvetica Neue", 30.0f), ink, { 118, 255 }, 176.0f, 21.0f);
    };
    return d;
}

static PanelDesign dodEnvelopeFilter440()
{
    auto d = dodPanel::base();
    d.at = { { 57, 88 }, { 118, 172 }, { 179, 88 } }; // Level, Voice, Range
    d.live = [] (juce::Graphics& g, const std::vector<float>&)
    {
        const auto ink = juce::Colour (0xfff6faf6);
        dodPanel::enclosure (g, juce::Colour (0xff2c9a62), ink, { { "LEVEL", 57, 52 }, { "VOICE", 118, 52 }, { "RANGE", 179, 54 } });
        g.setColour (ink);
        g.drawArrow ({ 118, 143, 118, 131 }, 2.2f, 9.0f, 7.0f);
        g.drawArrow ({ 118, 201, 118, 213 }, 2.2f, 9.0f, 7.0f);
        dodPanel::logo (g, ink, { 30, 190 }, 74.0f);
        mxrLettering (g, "ENVELOPE", font ("Helvetica Neue", 24.0f, false), ink, { 71, 250 }, 82.0f, 14.5f);
        mxrLettering (g, "FILTER 440", font ("Helvetica Neue", 24.0f), ink, { 162, 250 }, 90.0f, 14.5f);
    };
    return d;
}

static PanelDesign dodGonkulator()
{
    auto d = dodPanel::base();
    d.at = { { 46, 78 }, { 118, 78 }, { 190, 78 }, { 46, 169 }, { 118, 169 } }; // Gain, Dist, Output, Freq, Ring
    d.knobDiameter = 68.0f;
    d.live = [] (juce::Graphics& g, const std::vector<float>&)
    {
        const auto ink = juce::Colour (0xffcdf08a);
        dodPanel::enclosure (g, juce::Colour (0xff22257c), ink, { { "GAIN", 46, 42 }, { "DIST", 118, 40 }, { "OUTPUT", 186, 62 } });
        const auto small = font ("Helvetica Neue", 12.5f);
        print (g, "FREQ", small, ink, { 16, 118, 60, 15 });
        print (g, "RING", small, ink, { 88, 118, 60, 15 });
        dodPanel::logo (g, ink, { 156, 182 }, 54.0f);
        mxrLettering (g, "GONKULATOR", font ("Helvetica Neue", 30.0f), ink, { 119, 229 }, 178.0f, 20.0f);
        mxrLettering (g, "RINGMOD", font ("Helvetica Neue", 30.0f, false), ink, { 149, 257 }, 118.0f, 20.0f);
    };
    return d;
}
