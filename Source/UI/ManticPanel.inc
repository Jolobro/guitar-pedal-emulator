// Mantic Flex Pro panel, from Mantic's product photos of the white version (2026-12-20).
// Included by PedalPanels.cpp.

/** Typewriter lettering with Mantic's quirks: crossbar-less As and an N lying on its side. */
static void manticPrint (juce::Graphics& g, const juce::String& text, float height, float spacing, juce::Colour ink, Pt centre)
{
    const auto f = font ("American Typewriter", height, false);
    struct Glyph { juce::Path path; float width; };
    std::vector<Glyph> glyphs;
    float total = 0.0f;
    for (auto ch : text)
    {
        Glyph one { {}, height * 0.3f };
        if (ch != ' ')
        {
            juce::GlyphArrangement ga;
            ga.addLineOfText (f, juce::String::charToString (ch == 'A' ? juce::juce_wchar ('V') : ch), 0.0f, 0.0f);
            ga.createPath (one.path);
            auto b = one.path.getBounds();
            if (ch == 'A') // an upside-down V
                one.path.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::pi, b.getCentreX(), b.getCentreY()));
            else if (ch == 'N')
                one.path.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi, b.getCentreX(), b.getCentreY()));
            b = one.path.getBounds();
            one.path.applyTransform (juce::AffineTransform::translation (-b.getX(), 0.0f));
            one.width = b.getWidth();
        }
        total += one.width + spacing;
        glyphs.push_back (std::move (one));
    }
    auto x = centre.x - 0.5f * (total - spacing);
    g.setColour (ink);
    for (auto& one : glyphs)
    {
        const auto place = juce::AffineTransform::translation (x, centre.y + height * 0.34f);
        g.fillPath (one.path, place);
        g.strokePath (one.path, juce::PathStrokeType (height * 0.022f), place); // between the font's regular and bold
        x += one.width + spacing;
    }
}

/** White box, six bright knobs, the chrome handle with the $ and & toggles tucked behind it. Here
    the toggles sit just below the handle, so they can be reached with a mouse. */
static PanelDesign manticFlexPro()
{
    static const juce::Colour ink (0xff1a181c);
    static constexpr float row1 = 139.0f, row2 = 234.0f, left = 60.0f, middle = 155.0f, right = 250.0f;
    static constexpr float lampY = 306.0f, stompY = 355.0f;
    PanelDesign d;
    d.width = 310;
    d.height = 416;
    d.at = { { left, row1 }, { middle, row1 }, { right, row1 }, { left, row2 }, { middle, row2 }, { right, row2 }, // Level, Focus, Pump, Mix, Filter, Rate
             { 107, 75 }, { 203, 75 }, { right, stompY } }; // $, &, LFO
    d.bypassAt = { left, stompY };
    d.ledAt = Pt (left, lampY);
    d.ledCaption = false;
    d.footswitchLedRise = stompY - lampY;
    d.footswitchLedColour = juce::Colour (0xffeef4ff);
    d.printFootswitchLabels = false;
    d.lamps = { { { middle, lampY }, 0, false, juce::Colour (0xff54f06a) }, { { right, lampY }, 1, false, juce::Colour (0xffeef4ff) } };
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::mantic;
    d.knobDiameter = 58.0f;
    d.pointerColours = { juce::Colour (0xff1246c4), juce::Colour (0xff1f8660), juce::Colour (0xffff6a14),
                         juce::Colour (0xfff2c81e), juce::Colour (0xffd81a20), juce::Colour (0xff6d1496) };
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -75.0f;
    d.rotaryStepDeg = 30.0f;
    d.switchText = juce::Colours::transparentBlack;
    d.live = [] (juce::Graphics& g, const std::vector<float>& v) // the toggles' positions, larger than a switch prints them
    {
        const auto f = font ("Helvetica Neue", 11.5f);
        print (g, v[6] >= 0.5f ? "LONG" : "SHORT", f, ink, { 119, 69, 48, 13 }, juce::Justification::centredLeft);
        print (g, v[7] >= 0.5f ? "SLOW" : "FAST", f, ink, { 215, 69, 48, 13 }, juce::Justification::centredLeft);
    };
    d.switchSize = { 40.0f, 46.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // jack names along the top
        manticPrint (g, "OUT", 13.0f, 1.0f, ink, { 62, 18 });
        manticPrint (g, "EXP", 13.0f, 1.0f, ink, { 123, 18 });
        manticPrint (g, "9VDC", 11.0f, 0.8f, ink, { 187, 18 });
        manticPrint (g, "IN", 13.0f, 1.0f, ink, { 245, 18 });

        // corner screws
        for (auto c : { Pt (body.getX() + 15, body.getY() + 15), Pt (body.getRight() - 15, body.getY() + 15),
                        Pt (body.getX() + 15, body.getBottom() - 15), Pt (body.getRight() - 15, body.getBottom() - 15) })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe9eaec), c.x - 4, c.y - 7, juce::Colour (0xff8b8d92), c.x + 4, c.y + 8, false));
            g.fillEllipse (Rect (17, 17).withCentre (c));
            g.setColour (juce::Colour (0xff55565a));
            g.drawEllipse (Rect (17, 17).withCentre (c), 0.8f);
            g.drawLine (c.x - 4, c.y - 4, c.x + 4, c.y + 4, 2.0f);
            g.drawLine (c.x - 4, c.y + 4, c.x + 4, c.y - 4, 2.0f);
        }

        // the chrome handle
        const Rect bar (12, 33, 286, 19);
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillRoundedRectangle (bar.translated (1, 5), 9.5f);
        juce::ColourGradient chrome (juce::Colour (0xffd9dbe0), 0, bar.getY(), juce::Colour (0xffa9abb2), 0, bar.getBottom(), false);
        chrome.addColour (0.22, juce::Colour (0xfff9fafc));
        chrome.addColour (0.36, juce::Colour (0xff2a2b30));
        chrome.addColour (0.48, juce::Colour (0xff6c6e75));
        chrome.addColour (0.62, juce::Colour (0xffffffff));
        chrome.addColour (0.85, juce::Colour (0xffc9cbd1));
        g.setGradientFill (chrome);
        g.fillRoundedRectangle (bar, 9.5f);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (bar, 9.5f, 0.8f);

        manticPrint (g, "$", 20.0f, 0, ink, { 80, 76 });
        manticPrint (g, "&", 18.0f, 0, ink, { 176, 76 });

        // printed scales: eleven long and ten short marks round the pots, six round FILTER
        g.setColour (ink);
        auto mark = [&g] (Pt c, float deg, float from, float to)
        {
            const auto a = juce::degreesToRadians (deg);
            g.drawLine ({ c.getPointOnCircumference (from, a), c.getPointOnCircumference (to, a) }, 1.1f);
        };
        for (auto c : { Pt (left, row1), Pt (middle, row1), Pt (right, row1), Pt (left, row2), Pt (right, row2) })
            for (int i = 0; i <= 20; ++i)
                mark (c, -135.0f + 13.5f * (float) i, 31.0f, i % 2 == 0 ? 37.0f : 34.0f);
        for (int i = 0; i < 6; ++i)
            mark ({ middle, row2 }, -75.0f + 30.0f * (float) i, 31.0f, 37.0f);

        for (auto [name, x, y] : { std::tuple { "LVL", left, row1 }, std::tuple { "FOCUS", middle, row1 }, std::tuple { "PUMP", right, row1 },
                                   std::tuple { "MIX", left, row2 }, std::tuple { "FILTER", middle, row2 }, std::tuple { "RATE", right, row2 } })
            manticPrint (g, name, 14.0f, 1.8f, ink, { x, y + 43.0f });

        // metal wells round the three lamps
        for (auto x : { left, middle, right })
        {
            const auto well = Rect (26, 26).withCentre ({ x, lampY });
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4e2de), well.getX(), well.getY(), juce::Colour (0xff7a7671), well.getRight(), well.getBottom(), false));
            g.fillEllipse (well);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xff6a6661), well.getX(), well.getY(), juce::Colour (0xffc9c5bf), well.getRight(), well.getBottom(), false));
            g.fillEllipse (well.reduced (3.5f));
            g.setColour (juce::Colour (0xff2c2a28));
            g.fillEllipse (well.reduced (7.0f));
        }

        manticPrint (g, "MANTIC", 32.0f, 2.2f, ink, { middle, 353 });
        manticPrint (g, "FLEX", 20.0f, 3.0f, ink, { middle, 387 });
        manticPrint (g, "BYPASS", 11.5f, 0.8f, ink, { left, 391 });
        manticPrint (g, "LFO", 11.5f, 0.8f, ink, { right, 391 });
    };
    return d;
}
