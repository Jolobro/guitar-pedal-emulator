// Carl Martin Compressor / Limiter, laid out from the user's photo. Included by PedalPanels.cpp.

/** Black box, four small knobs inside rings of dots, the purple blade behind the fat lettering, the
    five lines being squeezed between INPUT and OUTPUT, BUSY and ON lights. */
static PanelDesign carlMartinCompressor()
{
    static const juce::Colour white (0xfff4f4f4), red (0xffff3040);
    PanelDesign d;
    d.width = 350;
    d.height = 440;
    d.at = { { 63, 66 }, { 137, 66 }, { 211, 66 }, { 285, 66 } }; // Thres, Comp, Resp, Gain
    d.bypassAt = { 171, 364 };
    d.ledAt = Pt (171, 296);
    d.ledCaption = false;
    d.lamps = { { { 270, 168 }, 0, false, red, "Busy: glows brighter the more it is compressing" } };
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::davies;
    d.knobDiameter = 48.0f;
    d.printKnobLabels = false;
    d.labelColour = white;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff222226), 0, body.getY(), juce::Colour (0xff121214), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 9.0f);

        juce::Path blade;
        blade.addTriangle (277, 106, 81, 331, 217, 311);
        g.setColour (juce::Colour (0xff4a32b0));
        g.fillPath (blade);

        g.setColour (white);
        for (float x : { 63.0f, 137.0f, 211.0f, 285.0f })
            for (int i = 0; i <= 8; ++i) // over the knob's turn
                g.fillEllipse (Rect (3.6f, 3.6f).withCentre (Pt (x, 66).getPointOnCircumference (33.0f, juce::degreesToRadians (-135.0f + 33.75f * (float) i))));

        const auto labels = panelFont ("Helvetica Neue", "Bold Italic", 15.0f);
        const char* names[] { "THRES", "COMP", "RESP", "GAIN" };
        for (int i = 0; i < 4; ++i)
            print (g, names[i], labels, white, { 27.0f + 74.0f * (float) i, 101, 72, 17 });

        // the fat serif lettering, stretched to its place
        auto fat = [&g] (const char* text, Rect r)
        {
            juce::GlyphArrangement ga;
            ga.addLineOfText (panelFont ("Superclarendon", "Black", 40.0f), text, 0, 0);
            juce::Path p;
            ga.createPath (p);
            p.applyTransform (p.getTransformToScaleToFit (r, false));
            g.fillPath (p);
        };
        g.setColour (white);
        fat ("CARL", { 22, 148, 86, 21 });
        fat ("MARTIN", { 22, 173, 116, 21 });
        fat ("COMPRESSOR", { 22, 199, 306, 24 });
        fat ("LIMITER", { 101, 229, 150, 16 });

        for (int i = 0; i < 3; ++i)
        {
            const auto y = 162.0f + 6.0f * (float) i;
            g.fillRect (Rect (i == 2 ? 145.0f : 115.0f, y - 0.9f, i == 2 ? 50.0f : 80.0f, 1.8f));
            g.fillRect (Rect (285, y - 0.9f, 42, 1.8f));
        }
        print (g, "BUSY", labels, white, { 201, 159, 54, 18 });

        // five lines, squeezed from the input side to the output side
        for (int i = 0; i < 5; ++i)
        {
            juce::Path line;
            const auto wide = 251.0f + 6.6f * (float) i, tight = 258.0f + 4.85f * (float) i;
            line.startNewSubPath (255, wide);
            line.lineTo (190, wide);
            line.lineTo (164, tight);
            line.lineTo (99, tight);
            g.strokePath (line, juce::PathStrokeType (2.6f));
        }
        print (g, "OUTPUT", labels, white, { 18, 258, 74, 17 });
        print (g, "INPUT", labels, white, { 264, 258, 64, 17 });
        print (g, "ON", labels, white, { 151, 309, 40, 17 });
        print (g, "HANDMADE BY EAST SOUND DENMARK", labels, white, { 18, 407, 314, 17 });
    };
    return d;
}
