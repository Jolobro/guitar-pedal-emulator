// EBS ValveDrive DI, laid out from the user's photo. Included by PedalPanels.cpp.

/** Black box with a chrome tube cage on top, five small black knobs in a row, the brushed "Valve Drive"
    with its blue underline, the blue EBS badge between two footswitches and the blue strip along the
    front. The pad switch, on the back of the real one, sits under the strip. */
static PanelDesign ebsValveDrive()
{
    static const juce::Colour blue (0xff2f6fc4), white (0xfff2f2f2);
    PanelDesign d;
    d.width = 350;
    d.height = 440;
    d.at = { { 43, 158 }, { 109, 158 }, { 175, 158 }, { 241, 158 }, { 307, 158 }, // Volume, Treble, Middle, Bass, Gain
             { 72, 318 }, { 175, 415 } };                                       // Vintage, Pad
    d.bypassAt = { 278, 318 };
    d.ledCaption = false;
    d.footswitchLedColour = juce::Colour (0xffffc928);
    d.footswitchLedOffColour = juce::Colour (0xffff2a20); // red = modern, yellow = vintage
    d.footswitchLedRise = 42.0f;
    d.ledAt = Pt (278, 276);
    d.knobStyle = PanelDesign::KnobStyle::davies;
    d.knobDiameter = 48.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.printFootswitchLabels = false;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchText = juce::Colours::transparentBlack;
    d.labelColour = white;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2b2c31), 0, body.getY(), juce::Colour (0xff141518), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 7.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); // the bend between the sloped top and the front
        g.drawLine (body.getX() + 3.0f, 208.0f, body.getRight() - 3.0f, 208.0f, 1.2f);

        // the chrome plate and its bolts
        auto chrome = [&g] (Rect r, float corner)
        {
            juce::ColourGradient sheen (juce::Colour (0xfff4f5f7), 0, r.getY(), juce::Colour (0xff8d9096), 0, r.getBottom(), false);
            sheen.addColour (0.45, juce::Colour (0xffc9cbd0));
            sheen.addColour (0.55, juce::Colour (0xffa9acb2));
            g.setGradientFill (sheen);
            g.fillRoundedRectangle (r, corner);
            g.setColour (juce::Colours::black.withAlpha (0.5f));
            g.drawRoundedRectangle (r, corner, 1.0f);
        };
        chrome ({ 34, 26, 282, 88 }, 3.0f);
        for (auto p : { Pt (50, 44), Pt (50, 96), Pt (300, 44), Pt (300, 96) })
        {
            g.setColour (juce::Colour (0xff55585e));
            g.fillEllipse (Rect (13, 13).withCentre (p));
            g.setColour (juce::Colour (0xffd9dbdf));
            g.fillEllipse (Rect (10, 10).withCentre (p));
            g.setColour (juce::Colour (0xff303236));
            g.drawLine (p.x - 3.0f, p.y - 3.0f, p.x + 3.0f, p.y + 3.0f, 1.4f);
        }

        // the cage: a polished lid over a slotted face, the heater glowing behind the slots
        const Rect face (70, 56, 210, 58);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (face.translated (0, 4));
        chrome ({ 66, 10, 218, 50 }, 4.0f);
        chrome (face, 2.0f);
        for (float x : { 84.0f, 181.0f })
            for (int i = 0; i < 5; ++i)
            {
                const Rect slot (x, 65.0f + 9.0f * (float) i, 85.0f, 5.0f);
                g.setColour (juce::Colour (0xff120a08));
                g.fillRoundedRectangle (slot, 2.5f);
                const auto near = 1.0f - 0.22f * std::abs ((float) i - 2.0f);
                const auto inner = x < 150.0f ? slot.getRight() : slot.getX();
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffff7a26).withAlpha (0.9f * near), inner, slot.getCentreY(),
                                                         juce::Colour (0x00ff5010), inner + (x < 150.0f ? -52.0f : 52.0f), slot.getCentreY(), true));
                g.fillRoundedRectangle (slot, 2.5f);
            }

        const auto labels = font ("Futura", 11.5f, false);
        const char* names[] { "VOLUME", "TREBLE", "MIDDLE", "BASS", "GAIN" };
        for (int i = 0; i < 5; ++i)
            print (g, names[i], labels, white, { 10.0f + 66.0f * (float) i, 188, 66, 14 });

        // the brushed name over its two blue strokes, and DI in outline
        {
            juce::GlyphArrangement ga;
            ga.addFittedText (font ("Brush Script MT", 46.0f, false), "Valve Drive", 62, 208, 196, 52, juce::Justification::centred, 1);
            juce::Path p;
            ga.createPath (p);
            p.applyTransform (juce::AffineTransform::rotation (-0.06f, 160, 236));
            g.setColour (blue);
            juce::Path stroke;
            stroke.addTriangle (70, 264, 252, 247, 252, 250);
            g.fillPath (stroke);
            g.setColour (white);
            g.fillPath (p);

            juce::GlyphArrangement di;
            di.addFittedText (font ("Times New Roman", 25.0f), "DI", 252, 228, 34, 28, juce::Justification::centred, 1);
            juce::Path o;
            di.createPath (o);
            g.strokePath (o, juce::PathStrokeType (1.0f));
        }

        // the badge: a blue square, a white stepped wave and the letters
        {
            const Rect badge (146, 282, 58, 58);
            g.setColour (blue);
            g.fillRect (badge);
            juce::Path steps;
            steps.startNewSubPath (146, 311);
            for (int i = 0; i < 4; ++i)
            {
                const auto x = 146.0f + 14.5f * (float) i, y = 303.0f - 3.0f * (float) i;
                steps.lineTo (x, y);
                steps.lineTo (x + 14.5f, y - 3.0f);
                steps.lineTo (x + 14.5f, y + 2.0f);
            }
            steps.lineTo (204, 302);
            steps.closeSubPath();
            g.setColour (white);
            g.fillPath (steps);
            print (g, "EBS", font ("Marker Felt", 27.0f), white, { 146, 309, 58, 28 });
        }

        const auto names2 = font ("Futura", 12.5f, false);
        print (g, "VINTAGE", names2, white, { 27, 350, 90, 15 });
        print (g, "BYPASS", names2, white, { 233, 350, 90, 15 });

        g.setColour (blue);
        g.fillRect (Rect (body.getX(), 372, body.getWidth(), 18));
        print (g, juce::String::fromUTF8 ("Professional Dual Mode Tube Preamplifier  \xe2\x80\xa2  Designed and Developed by EBS Sweden AB"),
               font ("Futura", 8.6f, false), white, { body.getX() + 5, 372, body.getWidth() - 10, 18 });

        const auto padFont = font ("Futura", 11.0f, false);
        print (g, "PAD   0 dB", padFont, white, { 74, 408, 68, 14 }, juce::Justification::centredRight);
        print (g, "-10 dB", padFont, white, { 208, 408, 60, 14 }, juce::Justification::centredLeft);
    };
    return d;
}

/** EBS MultiDrive (Black Label): textured black box, a row of blue squares with the LED among them, two
    chrome-capped knobs either side of the MODE toggle, the title between arrows, and the staggered blue
    bars behind the logo and footswitch. ACTIVE / PASSIVE, on the side of the real one, is at the bottom. */
static PanelDesign ebsMultiDrive()
{
    static const juce::Colour blue (0xff2f7fd0), white (0xfff2f2f2), black (0xff1a1b1e);
    PanelDesign d;
    d.width = 250;
    d.height = 430;
    d.at = { { 57, 88 }, { 193, 88 }, { 125, 92 }, { 125, 405 } }; // Drive, Volume, Mode, Input
    d.bypassAt = { 125, 283 };
    d.ledAt = Pt (125, 20);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::chromeCap;
    d.knobDiameter = 60.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchPositionNames = false;
    d.switchStyle = PanelDesign::SwitchStyle::batHorizontal;
    d.switchText = juce::Colours::transparentBlack;
    d.labelColour = white;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setColour (black);
        g.fillRoundedRectangle (body, 14.0f);
        juce::Random rng (77); // the crinkle finish
        for (int i = 0; i < 1500; ++i)
        {
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f + 0.05f * rng.nextFloat()));
            g.fillRect (body.getX() + 4 + rng.nextFloat() * (body.getWidth() - 8), body.getY() + 4 + rng.nextFloat() * (body.getHeight() - 8), 1.3f, 1.3f);
        }

        g.setColour (blue);
        for (float x : { 58.0f, 80.0f, 102.0f, 138.0f, 160.0f, 182.0f })
            g.fillRect (Rect (x, 14, 10, 12));

        const auto labels = font ("Futura", 13.0f, false);
        print (g, "DRIVE", labels, white, { 22, 33, 70, 15 });
        print (g, "VOLUME", labels, white, { 158, 33, 70, 15 });
        print (g, "MODE", labels, white, { 95, 37, 60, 15 });
        const auto small = font ("Futura", 10.0f, false);
        print (g, "TUBESIM", small, white, { 95, 53, 60, 12 });
        print (g, "STD", small, white, { 88, 86, 22, 12 });
        print (g, "FLAT", small, white, { 95, 118, 60, 12 });

        g.setColour (white); // 12 o'clock and end marks
        for (float x : { 57.0f, 193.0f })
        {
            g.drawLine (x, 49, x, 55, 1.3f);
            for (float s : { -1.0f, 1.0f })
                g.drawLine (x + s * 23.0f, 117, x + s * 27.5f, 123, 1.3f);
        }

        { // small capitals, as printed
            juce::AttributedString title;
            title.setJustification (juce::Justification::centred);
            title.append ("M", font ("Futura", 33.0f), white);
            title.append ("ULTI", font ("Futura", 26.0f), white);
            title.append ("D", font ("Futura", 33.0f), white);
            title.append ("RIVE", font ("Futura", 26.0f), white);
            title.setWordWrap (juce::AttributedString::none);
            title.draw (g, { 25, 126, 200, 38 });
        }
        print (g, "Universal Overdrive Pedal", font ("Futura", 11.5f, false), white, { 28, 161, 194, 14 });
        for (float s : { -1.0f, 1.0f }) // the double-headed arrows at each end
        {
            juce::Path arrow;
            arrow.addTriangle (0, 0, -9, 9, 0, 18);
            arrow.addTriangle (3, 3, 8, 9, 3, 15);
            g.fillPath (arrow, juce::AffineTransform::scale (-s, 1.0f).translated (125.0f + s * 107.0f, 140.0f));
        }

        // the bars: two columns of slanted blocks, half a step apart
        g.setColour (blue);
        for (int row = 0; row < 8; ++row)
        {
            const auto y = 182.0f + 20.0f * (float) row;
            for (int col = 0; col < 4; ++col)
            {
                const auto x = 45.0f + 40.0f * (float) col, yy = y + (col % 2 == 0 ? 0.0f : 10.0f);
                juce::Path bar;
                bar.addQuadrilateral (x, yy + 4, x + 40, yy, x + 40, yy + 10, x, yy + 14);
                g.fillPath (bar);
            }
        }

        // the badge: black field, white steps, brushed letters
        g.setColour (black);
        g.fillRect (Rect (78, 182, 94, 66));
        g.setColour (white);
        for (int i = 0; i < 4; ++i)
        {
            juce::Path step;
            const auto x = 81.0f + 22.0f * (float) i, y = 199.0f - 4.0f * (float) i;
            step.addQuadrilateral (x, y, x + 22, y - 3, x + 22, y + 5, x, y + 8);
            g.fillPath (step);
        }
        print (g, "EBS", font ("Marker Felt", 38.0f), white, { 78, 205, 94, 40 });

        g.setColour (black);
        g.fillRect (Rect (72, 348, 106, 18));
        print (g, "TRUE BYPASS", font ("Futura", 12.0f, false), white, { 72, 352, 106, 16 });

        print (g, "PASSIVE", font ("Futura", 10.5f, false), white, { 38, 398, 56, 14 }, juce::Justification::centredRight);
        print (g, "ACTIVE", font ("Futura", 10.5f, false), white, { 156, 398, 56, 14 }, juce::Justification::centredLeft);
    };
    return d;
}
