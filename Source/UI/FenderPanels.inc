// Fender panels. Included by PedalPanels.cpp inside its anonymous namespace
// (uses its Pt / Rect / font / print helpers).

//==============================================================================
/** Godzilla Distortion, from Fender's product photo: a black Hammertone-size box (62 x 112 mm)
    wrapped in green kaiju art, chrome-skirted numbered knobs with black F caps (Treble, Bass over
    Level, Gain), the knob names printed sideways, the LED glowing in the beast's open mouth, and
    the Fender script at the foot. The art here is a simplified kaiju face drawn in code, not the
    printed artwork. The internal Mid trimmer sits beside the footswitch as a small trimpot so it
    can be set and automated. Photo pixels scaled by 0.6875 from the enclosure's top-left. */
static PanelDesign fenderGodzilla()
{
    static const juce::Colour black (0xff0a0c0a), green (0xff49b33c), lime (0xff9be86a), deep (0xff123d18), bone (0xffe9eee4);
    static const Pt mouth (109.0f, 214.0f);
    PanelDesign d;
    d.width = 220;
    d.height = 397;
    d.at = {
        { 58, 158 },  // Level
        { 160, 158 }, // Gain
        { 58, 60 },   // Treble
        { 160, 60 },  // Bass
        { 186, 300 }, // Mid trim (internal)
    };
    d.knobStyle = PanelDesign::KnobStyle::fender;
    d.knobStyles = { PanelDesign::KnobStyle::fender, PanelDesign::KnobStyle::fender, PanelDesign::KnobStyle::fender,
                     PanelDesign::KnobStyle::fender, PanelDesign::KnobStyle::trimmer };
    d.knobDiameter = 68.0f;
    d.knobDiameters = { 68.0f, 68.0f, 68.0f, 68.0f, 22.0f };
    d.bypassAt = { 109, 302 };
    d.ledAt = mouth;
    d.ledAmber = true;
    d.ledCaption = false;
    d.screws = false;
    d.jacks = 2;
    d.printKnobLabels = false;
    d.labelColour = bone;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setColour (black);
        g.fillRoundedRectangle (body, 9.0f);
        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip;
            clip.addRoundedRectangle (body, 9.0f);
            g.reduceClipRegion (clip);
        }

        // the "atomic breath" fur: green streaks bursting out from the mouth, thicker toward the edges
        juce::Random rng (1954);
        for (int i = 0; i < 900; ++i)
        {
            const auto a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            const auto r0 = 30.0f + std::pow (rng.nextFloat(), 0.7f) * 230.0f;
            const auto len = 6.0f + rng.nextFloat() * (10.0f + r0 * 0.12f);
            const auto bend = (rng.nextFloat() - 0.5f) * 0.25f;
            const Pt p0 (mouth.x + std::sin (a) * r0, mouth.y - std::cos (a) * r0 * 1.15f);
            const Pt p1 (p0.x + std::sin (a + bend) * len, p0.y - std::cos (a + bend) * len * 1.15f);
            const auto t = rng.nextFloat();
            g.setColour ((t < 0.55f ? green : t < 0.8f ? lime : deep).withAlpha (0.35f + 0.5f * rng.nextFloat()));
            g.drawLine ({ p0, p1 }, 0.6f + rng.nextFloat() * 1.6f);
        }

        // the head: a dark green mask from the dorsal spines down past the knobs to the jaw,
        // edged in pale grey like the print
        juce::Path head;
        head.startNewSubPath (22.0f, 230.0f);
        head.lineTo (18.0f, 150.0f);
        head.lineTo (12.0f, 104.0f);
        head.lineTo (24.0f, 70.0f);
        head.lineTo (20.0f, 28.0f);
        head.lineTo (52.0f, 16.0f);
        head.lineTo (78.0f, 32.0f);
        head.lineTo (88.0f, 10.0f);  // dorsal spines
        head.lineTo (98.0f, 24.0f);
        head.lineTo (109.0f, 2.0f);
        head.lineTo (120.0f, 24.0f);
        head.lineTo (130.0f, 10.0f);
        head.lineTo (140.0f, 32.0f);
        head.lineTo (166.0f, 16.0f);
        head.lineTo (198.0f, 28.0f);
        head.lineTo (194.0f, 70.0f);
        head.lineTo (206.0f, 104.0f);
        head.lineTo (200.0f, 150.0f);
        head.lineTo (196.0f, 230.0f);
        head.quadraticTo (160.0f, 262.0f, 109.0f, 268.0f);
        head.quadraticTo (58.0f, 262.0f, 22.0f, 230.0f);
        head.closeSubPath();
        g.setGradientFill (juce::ColourGradient (deep.brighter (0.2f), mouth.x, 110.0f, black, mouth.x, 300.0f, true));
        g.fillPath (head);
        g.setColour (juce::Colour (0xffb9c2b6));
        g.strokePath (head, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered));

        // scales: short bright ridges running down the face either side of the snout
        for (int i = 0; i < 260; ++i)
        {
            const auto x = 26.0f + rng.nextFloat() * 168.0f, y = 30.0f + rng.nextFloat() * 200.0f;
            const auto side = x < mouth.x ? -1.0f : 1.0f;
            g.setColour ((rng.nextBool() ? green : lime).withAlpha (0.25f + 0.35f * rng.nextFloat()));
            g.drawLine (x, y, x + side * (2.0f + rng.nextFloat() * 4.0f), y + 4.0f + rng.nextFloat() * 6.0f, 1.0f);
        }
        // the snout ridge between the knobs
        for (int i = 0; i < 6; ++i)
        {
            const auto y = 70.0f + (float) i * 18.0f;
            g.setColour (lime.withAlpha (0.7f));
            g.drawLine (mouth.x - 9.0f + (float) i, y, mouth.x, y + 9.0f, 1.6f);
            g.drawLine (mouth.x + 9.0f - (float) i, y, mouth.x, y + 9.0f, 1.6f);
        }

        // eyes: pale slanted slits under a heavy brow, between the knob rows
        for (float side : { -1.0f, 1.0f })
        {
            const Pt e (mouth.x + side * 46.0f, 108.0f);
            juce::Path brow;
            brow.startNewSubPath (e.x - side * 20.0f, e.y - 10.0f);
            brow.lineTo (e.x + side * 16.0f, e.y - 3.0f);
            g.setColour (black);
            g.strokePath (brow, juce::PathStrokeType (4.0f));
            juce::Path eye;
            eye.startNewSubPath (e.x - side * 12.0f, e.y - 4.0f);
            eye.quadraticTo (e.x, e.y - 3.0f, e.x + side * 13.0f, e.y + 2.0f);
            eye.quadraticTo (e.x, e.y + 5.0f, e.x - side * 12.0f, e.y - 4.0f);
            eye.closeSubPath();
            g.setColour (bone);
            g.fillPath (eye);
            g.setColour (black);
            g.fillEllipse (e.x - 2.0f, e.y - 2.5f, 4.0f, 4.0f);
        }

        // the open maw round the LED, with two rows of fangs
        {
            const Rect maw (mouth.x - 36.0f, mouth.y - 30.0f, 72.0f, 58.0f);
            g.setColour (juce::Colour (0xff1c0806));
            g.fillEllipse (maw);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x66ffb000), mouth.x, mouth.y, juce::Colour (0x00ffb000), mouth.x, mouth.y + 30.0f, true));
            g.fillEllipse (maw);
            juce::Path fangs;
            for (int i = 0; i < 7; ++i)
            {
                const auto x = maw.getX() + 8.0f + (float) i * 9.3f;
                const auto len = 9.0f + 5.0f * std::sin ((float) i * 0.45f) + (i == 1 || i == 5 ? 5.0f : 0.0f);
                const auto top = maw.getY() + 3.0f + 0.02f * (x - mouth.x) * (x - mouth.x);
                fangs.addTriangle (x - 3.5f, top, x + 3.5f, top, x, top + len);
                const auto bottom = maw.getBottom() - 3.0f - 0.02f * (x - mouth.x) * (x - mouth.x);
                fangs.addTriangle (x - 3.0f, bottom, x + 3.0f, bottom, x, bottom - len * 0.7f);
            }
            g.setColour (bone);
            g.fillPath (fangs);
            g.setColour (black.withAlpha (0.6f));
            g.strokePath (fangs, juce::PathStrokeType (0.6f));
            g.setColour (juce::Colour (0xffb9c2b6));
            g.drawEllipse (maw, 1.4f);
        }

        // knob names, printed sideways beside each knob
        const auto label = font ("Helvetica Neue", 9.5f);
        printRotated (g, "TREBLE", label, bone, { 2.0f, 96.0f, 50.0f, 11.0f }, -90.0f);
        printRotated (g, "LEVEL", label, bone, { 2.0f, 194.0f, 50.0f, 11.0f }, -90.0f);
        printRotated (g, "BASS", label, bone, { 168.0f, 96.0f, 50.0f, 11.0f }, 90.0f);
        printRotated (g, "GAIN", label, bone, { 168.0f, 194.0f, 50.0f, 11.0f }, 90.0f);
        print (g, "MID (INT.)", font ("Helvetica Neue", 7.0f), bone.withAlpha (0.8f), { 161.0f, 314.0f, 50.0f, 9.0f });

        // the Fender script
        juce::GlyphArrangement ga;
        ga.addFittedText (juce::Font (juce::FontOptions ("Brush Script MT", 38.0f, juce::Font::italic)), "Fender",
                          50.0f, 340.0f, 120.0f, 42.0f, juce::Justification::centred, 1);
        juce::Path script;
        ga.createPath (script);
        g.setColour (black);
        g.strokePath (script, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (bone);
        g.fillPath (script);
    };
    return d;
}
