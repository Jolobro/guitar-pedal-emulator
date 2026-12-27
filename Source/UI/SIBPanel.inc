// SIB! Varidrive (black single-channel version) and Echodrive (blue), laid out from photos. Included by PedalPanels.cpp.

static const juce::Colour sibWhite (0xfff4f4f4);

/** The hand-lettered name across the top. */
static void sibTitle (juce::Graphics& g, const char* name)
{
    juce::GlyphArrangement ga;
    ga.addFittedText (font ("Comic Sans MS", 46.0f), name, 24, 12, 208, 48, juce::Justification::centred, 1);
    juce::Path p;
    ga.createPath (p);
    p.applyTransform (juce::AffineTransform::shear (-0.14f, 0.0f).translated (5.0f, 0.0f));
    g.setColour (sibWhite);
    g.fillPath (p);
    g.strokePath (p, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Three screws and the triode symbol: envelope, plate, dashed grid, cathode. */
static void sibScrewsAndTriode (juce::Graphics& g)
{
    for (auto p : { Pt (50, 70), Pt (206, 70), Pt (135, 206) })
    {
        g.setColour (juce::Colour (0xff9a9ca2));
        g.fillEllipse (Rect (11, 11).withCentre (p));
        g.setColour (juce::Colour (0xff3a3b40));
        g.drawLine (p.x - 3, p.y, p.x + 3, p.y, 1.3f);
        g.drawLine (p.x, p.y - 3, p.x, p.y + 3, 1.3f);
    }
    g.setColour (sibWhite);
    juce::Path envelope;
    envelope.addCentredArc (135, 136, 30, 26, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
    g.strokePath (envelope, juce::PathStrokeType (3.0f));
    g.fillRect (Rect (133.5f, 100, 3, 20));
    g.fillRect (Rect (122, 119, 26, 3.5f));
    for (float x : { 98.0f, 114.0f, 130.0f, 146.0f, 159.0f })
        g.fillRect (Rect (x, 133, x < 100.0f ? 12.0f : 10.0f, 3.5f));
    g.fillRect (Rect (122, 145, 27, 3.5f));
    g.fillRect (Rect (122, 145, 3.5f, 18));
}

/** The vent holes from y down, the heater glowing underneath. */
static void sibVent (juce::Graphics& g, float y)
{
    auto hole = [&g, y] (Pt p)
    {
        const auto glow = juce::jlimit (0.0f, 1.0f, 1.0f - p.getDistanceFrom ({ 135, y + 32.0f }) / 40.0f);
        g.setColour (juce::Colour (0xff050506).interpolatedWith (juce::Colour (0xffff7a26), 0.75f * glow));
        g.fillEllipse (Rect (8, 8).withCentre (p));
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawEllipse (Rect (8, 8).withCentre (p), 0.8f);
    };
    hole ({ 135, y });
    for (int row = 0; row < 4; ++row)
        for (int col = -1; col <= 1; ++col)
            hole ({ 135.0f + 15.0f * (float) col, y + 15.0f + 14.0f * (float) row });
}

/** Glossy black box: the hand-lettered name, the triode symbol, DRIVE and VOLUME on the left with the GAIN
    toggle between them (on the side of the real one), the EQ down the right, vent holes glowing over the tube. */
static PanelDesign sibVaridrive()
{
    static const juce::Colour white (0xfff4f4f4);
    PanelDesign d;
    d.width = 270;
    d.height = 440;
    d.at = { { 48, 134 }, { 54, 206 }, { 67, 274 },            // Drive, Gain, Volume
             { 222, 134 }, { 212, 204 }, { 203, 274 } };       // Bass, Middle, Treble
    d.bypassAt = { 135, 392 };
    d.ledAt = Pt (232, 70);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::barGrip;
    d.knobDiameter = 46.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchText = juce::Colours::transparentBlack;
    d.switchStyle = PanelDesign::SwitchStyle::batHorizontal;
    d.labelColour = white;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff24262d), 0, body.getY(), juce::Colour (0xff0b0c0f), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), 135, 215, juce::Colours::transparentWhite, 135, 330, true)); // gloss
        g.fillRoundedRectangle (body, 5.0f);

        sibTitle (g, "VARIDRIVE");
        print (g, "TM", font ("Helvetica Neue", 9.0f), white, { 229, 19, 18, 10 });
        print (g, "MADE IN THE USA BY", font ("Helvetica Neue", 8.0f), white, { 62, 65, 90, 11 }, juce::Justification::centredRight);
        print (g, "SIB!", font ("Helvetica Neue", 17.0f), white, { 155, 60, 38, 18 }, juce::Justification::centredLeft);

        sibScrewsAndTriode (g);

        const auto labels = font ("Comic Sans MS", 13.0f);
        print (g, "DRIVE", labels, white, { 13, 91, 70, 16 });
        print (g, "VOLUME", labels, white, { 32, 231, 70, 16 });
        print (g, "BASS", labels, white, { 187, 91, 70, 16 });
        print (g, "MIDDLE", labels, white, { 177, 161, 70, 16 });
        print (g, "TREBLE", labels, white, { 168, 231, 70, 16 });
        print (g, "GAIN", labels, white, { 19, 172, 70, 16 });
        const auto small = font ("Comic Sans MS", 10.5f);
        print (g, "HALF", small, white, { 8, 199, 27, 14 });
        print (g, "FULL", small, white, { 75, 199, 27, 14 });
        print (g, "OUTPUT", font ("Comic Sans MS", 14.0f), white, { 16, 322, 66, 18 });
        print (g, "INPUT", font ("Comic Sans MS", 14.0f), white, { 192, 322, 60, 18 });

        sibVent (g, 283.0f);
    };
    return d;
}

/** The blue Echodrive, the original analog one and Noel Gallagher's: RECORD LEVEL (ECHODRIVE on the red one) and
    pointing hands at the jacks. Where the blue one has its PEDAL jack, a switch picks the blue or red version's echo. */
static PanelDesign sibEchodrive()
{
    PanelDesign d;
    d.width = 270;
    d.height = 440;
    d.at = { { 48, 128 }, { 62, 270 },               // Mix, Volume
             { 222, 128 }, { 213, 198 }, { 204, 280 }, // Delay, Record Level, Repeat
             { 28, 204 } };                          // Echo Type
    d.bypassAt = { 135, 392 };
    d.ledAt = Pt (232, 70);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::barGrip;
    d.knobDiameter = 44.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchPositionNames = false;
    d.labelColour = sibWhite;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b5186), 0, body.getY(), juce::Colour (0xff17335c), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), 135, 215, juce::Colours::transparentWhite, 135, 330, true)); // gloss
        g.fillRoundedRectangle (body, 5.0f);

        sibTitle (g, "ECHODRIVE");
        print (g, "TM", font ("Helvetica Neue", 9.0f), sibWhite, { 231, 19, 18, 10 });
        print (g, "BY SIB!", font ("Helvetica Neue", 14.0f), sibWhite, { 62, 62, 56, 16 }, juce::Justification::centredLeft);
        print (g, "MADE IN USA", font ("Helvetica Neue", 9.0f), sibWhite, { 118, 65, 78, 11 }, juce::Justification::centredLeft);
        sibScrewsAndTriode (g);

        const auto labels = font ("Helvetica Neue", 12.5f);
        print (g, "POWER", font ("Helvetica Neue", 10.0f), sibWhite, { 207, 79, 50, 12 });
        print (g, "MIX", labels, sibWhite, { 13, 152, 70, 15 });
        print (g, "VOLUME", labels, sibWhite, { 27, 294, 70, 15 });
        print (g, "DELAY", labels, sibWhite, { 187, 152, 70, 15 });
        print (g, "RECORD", labels, sibWhite, { 178, 222, 70, 14 });
        print (g, "LEVEL", labels, sibWhite, { 178, 235, 70, 14 });
        print (g, "REPEAT", labels, sibWhite, { 169, 304, 70, 15 });

        print (g, juce::String::fromUTF8 ("\xe2\x98\x9c"), panelFont ("Apple Symbols", 30.0f, juce::Font::plain), sibWhite, { 10, 326, 30, 26 });
        print (g, "OUTPUT", labels, sibWhite, { 41, 331, 54, 16 }, juce::Justification::centredLeft);
        print (g, "INPUT", labels, sibWhite, { 180, 331, 46, 16 }, juce::Justification::centredRight);
        print (g, juce::String::fromUTF8 ("\xe2\x98\x9e"), panelFont ("Apple Symbols", 30.0f, juce::Font::plain), sibWhite, { 229, 326, 30, 26 });
        sibVent (g, 283.0f);
    };
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < (size_t) echodrive::numKnobs)
            return;
        const auto type = echodrive::echoOf (v[echodrive::echoType]);
        const char* names[] { "ANALOG", "SHORT", "LONG" }; // bottom to top, like the lever
        for (int i = 0; i < 3; ++i)
            print (g, names[i], font ("Helvetica Neue", 11.5f), sibWhite.withAlpha (i == (int) type ? 1.0f : 0.45f),
                   { 47, 213.0f - 16.0f * (float) i, 58, 14 }, juce::Justification::centredLeft);
        print (g, juce::String (juce::roundToInt (1000.0 * echodrive::delayFor (v[echodrive::delay], type))) + " ms",
               font ("Helvetica Neue", 12.0f), sibWhite, { 105, 219, 60, 15 });
    };
    return d;
}
