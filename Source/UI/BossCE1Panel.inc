// Boss CE-1 Chorus Ensemble, laid out from a photo: brown-grey cast box, brushed silver plate with orange lettering,
// a lamp under each end of the plate, stomp switches on round steel plates
// (PREAMP in the middle is an addition: the real one has two). Included by PedalPanels.cpp.
// The plate's POWER switch is the plugin's own bypass, so all three stomps stay free. The real one
// picks mono or stereo by which jacks are used; here a small switch sits in the output badge.

static PanelDesign bossCE1()
{
    static const juce::Colour ink (0xff23211e), orange (0xffd4602a);
    static const Rect plate (20, 20, 460, 148), power (432, 46, 30, 62);
    PanelDesign d;
    d.width = 500;
    d.height = 340;
    d.at = { { 112, 88 }, { 50, 88 }, { 214, 88 }, { 300, 88 }, { 376, 88 }, // Level, Input, Intensity, Depth, Rate
             { 110, 268 }, { 390, 268 }, { 112, 38 },                      // Effect, Vibrato, Output
             { 250, 268 } };                                               // Preamp
    d.treadle = power;
    d.bypassAt = power.getCentre();
    d.ledAt = Pt (447, 58);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::bossBig;
    d.knobDiameter = 48.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.printFootswitchLabels = false;
    d.footswitchLeds = false;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchSize = { 44.0f, 28.0f };
    d.switchText = juce::Colours::transparentBlack;
    d.labelColour = ink;
    d.lamps = { { { 84, 192 }, 1, false, juce::Colour (0xffff3a20), "Peak Level: the preamp is close to clipping the chorus" },
                { { 416, 192 }, 0, false, juce::Colour (0xffff3a20), "Blinks at the speed of the chorus or vibrato; steady with the preamp alone, dark when clean" } };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a554a), 0, body.getY(), juce::Colour (0xff35322b), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 16.0f);
        g.setColour (juce::Colours::black.withAlpha (0.18f)); // the sunken foot area
        g.fillRoundedRectangle (Rect (22, 212, 456, 112), 20.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawRoundedRectangle (Rect (22, 212, 456, 112), 20.0f, 1.2f);

        // the plate
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (plate.expanded (2.0f), 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d8d3), plate.getX(), plate.getY(), juce::Colour (0xffb4b3ae), plate.getRight(), plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 8.0f);
        juce::Random brush (7);
        for (float y = plate.getY() + 3.0f; y < plate.getBottom() - 3.0f; y += 1.0f)
        {
            g.setColour ((brush.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f * brush.nextFloat()));
            g.fillRect (plate.getX() + 3.0f, y, plate.getWidth() - 6.0f, 1.0f);
        }

        const auto small = font ("Helvetica Neue", 11.0f);
        // mono / stereo badge
        g.setColour (ink);
        g.fillRoundedRectangle (Rect (54, 26, 122, 24), 12.0f);
        print (g, "mono", small, juce::Colours::white, { 57, 31, 33, 14 });
        print (g, "stereo", small, juce::Colours::white, { 136, 31, 38, 14 });

        print (g, "high", small, ink, { 57, 68, 26, 13 });
        print (g, "low", small, ink, { 22, 68, 24, 13 });
        print (g, "input", small, ink, { 30, 101, 40, 13 });
        print (g, "level control", small, ink, { 72, 116, 80, 13 });
        print (g, "chorus intensity", small, ink, { 164, 45, 100, 13 });
        print (g, "vibrato", small, ink, { 312, 29, 52, 13 });
        print (g, "depth", small, ink, { 275, 45, 50, 13 });
        print (g, "rate", small, ink, { 351, 45, 50, 13 });
        g.setColour (ink); // the bracket that joins the two vibrato knobs
        g.fillRect (300.0f, 35.0f, 14.0f, 1.0f);
        g.fillRect (362.0f, 35.0f, 14.0f, 1.0f);
        g.fillRect (300.0f, 35.0f, 1.0f, 8.0f);
        g.fillRect (375.0f, 35.0f, 1.0f, 8.0f);
        g.fillRect (324.0f, 87.0f, 28.0f, 2.5f);

        // BOSS in outline, then the name
        juce::GlyphArrangement ga;
        ga.addFittedText (widened (panelFont ("Arial Black", 30.0f, juce::Font::plain), 1.15f),
                          "BOSS", 72.0f, 128.0f, 112.0f, 34.0f, juce::Justification::centred, 1);
        juce::Path word;
        ga.createPath (word);
        g.setColour (orange);
        g.strokePath (word, juce::PathStrokeType (1.6f));
        print (g, "Chorus Ensemble", panelFont ("Avenir Next", "Demi Bold", 27.0f), orange, { 188, 128, 230, 34 }, juce::Justification::centredLeft);

        // power switch
        g.setColour (juce::Colour (0xff141311));
        g.fillRoundedRectangle (power, 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff45423c), 0, power.getY() + 26, juce::Colour (0xff1d1b18), 0, power.getBottom() - 4, false));
        g.fillRoundedRectangle (power.withTrimmedTop (24.0f).reduced (4.0f, 4.0f), 2.0f);
        for (float y = 78.0f; y < 100.0f; y += 5.0f)
        {
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRect (438.0f, y, 18.0f, 1.5f);
        }
        print (g, "power", small, ink, { 424, 112, 46, 13 });

        // lamps' chrome bezels
        for (Pt p : { Pt (84, 192), Pt (416, 192) })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f0ee), p.x - 6, p.y - 6, juce::Colour (0xff6d6c69), p.x + 6, p.y + 6, false));
            g.fillEllipse (Rect (20, 20).withCentre (p));
            g.setColour (juce::Colour (0xff2a0d08));
            g.fillEllipse (Rect (13, 13).withCentre (p));
        }
        print (g, "peak level", small, juce::Colour (0xffe8e4da), { 98, 185, 62, 14 }, juce::Justification::centredLeft);

        // the stomp switches' steel plates
        auto stomp = [&] (Pt p, const char* top, const char* bottom)
        {
            const auto r = Rect (92, 92).withCentre (p);
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillEllipse (r.expanded (2.0f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffdddcd8), r.getX(), r.getY(), juce::Colour (0xff9c9b97), r.getRight(), r.getBottom(), false));
            g.fillEllipse (r);
            print (g, top, font ("Helvetica Neue", 11.5f), ink, { p.x - 35, p.y - 41, 70, 14 });
            print (g, bottom, font ("Helvetica Neue", 11.5f), ink, { p.x - 35, p.y + 27, 70, 14 });
        };
        stomp ({ 110, 268 }, "normal", "effect");
        stomp ({ 390, 268 }, "vibrato", "chorus");
        stomp ({ 250, 268 }, "preamp", "only");
    };
    // which of each pair is on: the two stomp switches have no lamps of their own
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < (size_t) ce1::numKnobs)
            return;
        auto mark = [&] (Pt p, bool top, bool waiting = false)
        {
            g.setColour (orange.withAlpha (waiting ? 0.35f : 1.0f));
            g.fillEllipse (Rect (6, 6).withCentre ({ p.x + 30, p.y + (top ? -25.0f : 25.0f) }));
        };
        const bool preampOnly = v[ce1::preamp] >= 0.5f;
        mark ({ 110, 268 }, v[ce1::effect] < 0.5f, preampOnly); // dimmed while Preamp overrides it
        if (preampOnly)
            mark ({ 250, 268 }, true);
        mark ({ 390, 268 }, v[ce1::vibrato] >= 0.5f);
    };
    return d;
}
