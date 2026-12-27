// Yamaha SPX90 (Early Reflections 2, ER TYPE = REVERSE). Included by PedalPanels.cpp.

/** The rack unit squeezed into a pedal: charcoal front, the green-yellow LCD showing the program and the
    ER type the user recorded (REVERSE) and the two parameters they swept, five knobs in a row. Plain lettering, no logo. */
static PanelDesign yamahaSPX90()
{
    static const juce::Colour ink (0xffe8e8e4), grey (0xff9a9c9f);
    PanelDesign d;
    d.width = 460;
    d.height = 400;
    d.at = { { 66, 222 }, { 148, 222 }, { 230, 222 }, { 312, 222 }, { 394, 222 } };
    d.bypassAt = { 230, 336 };
    d.knobStyle = PanelDesign::KnobStyle::smoothBlack;
    d.knobDiameter = 46.0f;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3b3e), 0, body.getY(), juce::Colour (0xff222325), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 8.0f);
        g.setColour (juce::Colour (0xff17181a));
        g.fillRect (Rect (body.getX(), 150, body.getWidth(), 2)); // the rack's seam

        print (g, "YAMAHA", font ("Helvetica Neue", 17.0f), ink, { 26, 20, 120, 22 }, juce::Justification::centredLeft);
        print (g, "SPX90", font ("Helvetica Neue", 22.0f), ink, { 300, 18, 134, 26 }, juce::Justification::centredRight);
        print (g, "DIGITAL SOUND PROCESSOR", font ("Helvetica Neue", 10.0f, false), grey, { 250, 42, 184, 14 }, juce::Justification::centredRight);

        // the LCD window and its bezel
        g.setColour (juce::Colour (0xff111213));
        g.fillRoundedRectangle (Rect (60, 62, 340, 74), 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb9c86a), 0, 70, juce::Colour (0xff98aa4c), 0, 128, false));
        g.fillRoundedRectangle (Rect (68, 70, 324, 58), 3.0f);
        print (g, juce::String (juce::CharPointer_UTF8 ("EARLY REFLECTIONS 2  \xc2\xb7  TYPE = REVERSE")), font ("Helvetica Neue", 11.0f), grey, { 26, 170, 408, 16 });
    };
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        const juce::Colour lcd (0xff1e2410);
        const auto mono = font (juce::Font::getDefaultMonospacedFontName(), 17.0f);
        print (g, "ER2  EARLY REF.2", mono, lcd, { 80, 74, 300, 24 }, juce::Justification::centredLeft);
        const auto rs = v.size() > 0 ? spx90::roomSize (v[0]) : 10.0, lv = v.size() > 1 ? spx90::liveness (v[1]) : 5.0;
        print (g, "REV  RS=" + juce::String (rs, 1) + "  LIV=" + juce::String (lv, 1), mono, lcd, { 80, 100, 300, 24 }, juce::Justification::centredLeft);
    };
    return d;
}
