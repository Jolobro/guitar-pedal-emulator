// Fairfield Circuitry panels. Included by PedalPanels.cpp inside its anonymous namespace (uses its
// Pt / Rect / font / print helpers). From the user's photos (20% More from Fairfield's product
// photo): bare tumbled aluminium boxes, letters punched in by hand one at a time, and black
// bakelite knobs with a teardrop pointer.

//==============================================================================
/** Letters stamped one by one between x0 and x1: each sits a little high, low or crooked. */
static void fairfieldStamp (juce::Graphics& g, const juce::String& text, float x0, float x1, float y, float height, int seed)
{
    juce::Random rng (seed);
    const auto f = font ("Helvetica Neue", height, true);
    const int n = text.length();
    for (int i = 0; i < n; ++i)
    {
        const auto x = n > 1 ? x0 + (x1 - x0) * (float) i / (float) (n - 1) : 0.5f * (x0 + x1);
        const auto dy = (rng.nextFloat() - 0.5f) * height * 0.28f;
        const auto turn = (rng.nextFloat() - 0.5f) * 9.0f;
        const auto letter = text.substring (i, i + 1);
        const Rect box (x - height, y + dy - height * 0.7f, height * 2.0f, height * 1.4f);
        printRotated (g, letter, f, juce::Colours::white.withAlpha (0.35f), box.translated (0.6f, 1.0f), turn); // the punch's lit lower edge
        printRotated (g, letter, f, juce::Colour (0xff1c1c1e), box, turn);
    }
}
static void fairfieldMark (juce::Graphics& g, const juce::String& text, float x, float y, float height = 12.5f)
{
    fairfieldStamp (g, text, x, x, y, height, text.hashCode() + (int) (x * 7.0f + y));
}
/** A word centred on x with the wide spacing of hand stamping. */
static void fairfieldWord (juce::Graphics& g, const juce::String& text, float x, float y, float height = 12.5f, float pitch = 1.08f)
{
    const auto half = 0.5f * height * pitch * (float) (text.length() - 1);
    fairfieldStamp (g, text, x - half, x + half, y, height, text.hashCode());
}

/** A 3.5 mm jack's nut and hole. */
static void fairfieldMiniJack (juce::Graphics& g, Pt c)
{
    juce::Path nut;
    nut.addPolygon (c, 6, 13.0f, 0.3f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe6e7ea), c.x, c.y - 13, juce::Colour (0xff85878c), c.x, c.y + 13, false));
    g.fillPath (nut);
    g.setColour (juce::Colour (0xff4a4b4e));
    g.strokePath (nut, juce::PathStrokeType (0.8f));
    g.setColour (juce::Colour (0xfff1f2f4));
    g.fillEllipse (Rect (17, 17).withCentre (c));
    g.setColour (juce::Colour (0xff0b0b0c));
    g.fillEllipse (Rect (11, 11).withCentre (c));
}

/** Everything the six boxes share; `lettering` prints the legends on top of the metal. */
static PanelDesign fairfieldBox (int width, int height, int seed, std::function<void (juce::Graphics&)> lettering)
{
    PanelDesign d;
    d.width = width;
    d.height = height;
    d.knobStyle = PanelDesign::KnobStyle::fairfield;
    d.knobDiameter = 88.0f;
    d.screws = false;
    d.ledCaption = false;
    d.ledColour = juce::Colour (0xffff3b30);
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchPositionNames = false;
    d.switchText = juce::Colours::transparentBlack; // the art prints the positions
    d.labelColour = juce::Colour (0xff1c1c1e);

    // the tumbled finish: thousands of fine scratches in every direction, made once
    juce::Path light, dark;
    juce::Random rng (seed);
    for (int i = 0; i < width * height / 70; ++i)
    {
        const Pt p (rng.nextFloat() * (float) width, rng.nextFloat() * (float) height);
        const auto a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
        const auto len = 0.8f + 3.2f * rng.nextFloat() * rng.nextFloat();
        (rng.nextFloat() < 0.6f ? light : dark).addLineSegment ({ p, p + Pt (std::cos (a), std::sin (a)) * len }, 0.6f);
    }
    d.art = [light, dark, lettering] (juce::Graphics& g, Rect r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffbfc0c1), r.getX(), r.getY(), juce::Colour (0xffa4a5a6), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 12.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path shape;
            shape.addRoundedRectangle (r, 12.0f);
            g.reduceClipRegion (shape);
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.fillPath (light);
            g.setColour (juce::Colours::black.withAlpha (0.16f));
            g.fillPath (dark);
        }
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawRoundedRectangle (r.reduced (1.2f), 11.0f, 1.4f);
        g.setColour (juce::Colour (0xff6c6d6f));
        g.drawRoundedRectangle (r.reduced (0.4f), 12.0f, 0.8f);
        lettering (g);
    };
    return d;
}

static PanelDesign fairfieldAccountant()
{
    auto d = fairfieldBox (170, 420, 1, [] (juce::Graphics& g)
    {
        fairfieldStamp (g, "VOL", 24, 52, 26, 13, 11);
        for (auto [t, y] : { std::pair { "1", 126.0f }, std::pair { "2", 152.0f }, std::pair { "0", 178.0f } })
            fairfieldMark (g, t, 14, y);
        for (auto [t, y] : { std::pair { "2", 126.0f }, std::pair { "1", 152.0f }, std::pair { "0", 178.0f } })
            fairfieldMark (g, t, 157, y);
        fairfieldStamp (g, "RATIO", 14, 62, 211, 12.5f, 12);
        fairfieldStamp (g, "PAD", 120, 148, 211, 12.5f, 13);
        // the real one has no LED: that's a Phillips screw between the switches
        const Pt c (84, 176);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8d8e90), c.x, c.y - 10, juce::Colour (0xff3c3d3f), c.x, c.y + 10, false));
        g.fillEllipse (Rect (20, 20).withCentre (c));
        g.setColour (juce::Colour (0xff141415));
        g.drawEllipse (Rect (20, 20).withCentre (c), 1.0f);
        g.drawLine (c.x - 5, c.y - 3, c.x + 5, c.y + 3, 2.2f);
        g.drawLine (c.x - 3, c.y + 5, c.x + 3, c.y - 5, 2.2f);
        fairfieldStamp (g, "FAIRFIELD", 20, 114, 296, 12.5f, 14);
        fairfieldStamp (g, "CIRCUITRY", 20, 114, 319, 12.5f, 15);
        const juce::String serial ("CMP001");
        const float ys[] = { 298, 318, 331, 347, 364, 381 };
        for (int i = 0; i < 6; ++i)
            fairfieldMark (g, serial.substring (i, i + 1), 150, ys[i]);
    });
    d.at = { { 82, 66 }, { 40, 152 }, { 130, 152 } }; // Vol, Ratio, Pad
    d.knobDiameter = 114.0f;
    d.bypassAt = { 86, 372 };
    d.showLed = false;
    return d;
}

static PanelDesign fairfieldRogerThat()
{
    auto d = fairfieldBox (440, 346, 2, [] (juce::Graphics& g)
    {
        fairfieldWord (g, "SHIFT", 66, 115);
        fairfieldWord (g, "DRIVE", 171, 115, 12.5f, 1.0f);
        fairfieldWord (g, "WET", 276, 115, 12.5f, 1.3f);
        fairfieldWord (g, "DRY", 379, 115, 12.5f, 1.15f);
        fairfieldMark (g, "2", 37, 160);
        fairfieldMark (g, "1", 37, 190);
        fairfieldMark (g, "R", 96, 178);
        fairfieldMark (g, "F", 240, 178);
        fairfieldMark (g, "1", 303, 160);
        fairfieldMark (g, "0", 303, 190);
        fairfieldWord (g, "TUNE", 171, 291, 12.5f, 1.15f);
        fairfieldMark (g, "T", 35, 282);
        fairfieldMiniJack (g, { 66, 282 });
        fairfieldStamp (g, "FAIRFIELD", 17, 98, 330, 12.5f, 21);
        fairfieldStamp (g, "CIRCUITRY", 123, 216, 330, 12.5f, 22);
        fairfieldStamp (g, "RF0000", 360, 424, 329, 12.5f, 23);
    });
    // Shift, Drive, Wet, Dry, Range, Tune, Filter
    d.at = { { 66, 66 }, { 171, 66 }, { 276, 66 }, { 379, 66 }, { 66, 175 }, { 171, 222 }, { 274, 175 } };
    d.knobStyles = std::vector<PanelDesign::KnobStyle> (7, PanelDesign::KnobStyle::fairfield);
    d.knobStyles[5] = PanelDesign::KnobStyle::fairfieldLine;
    d.knobDiameters = { 0, 0, 0, 0, 0, 122.0f, 0 };
    d.bypassAt = { 378, 282 };
    d.ledAt = Pt (376, 178);
    return d;
}

static PanelDesign fairfieldShallowWater()
{
    auto d = fairfieldBox (440, 346, 3, [] (juce::Graphics& g)
    {
        fairfieldWord (g, "RATE", 61, 106);
        fairfieldWord (g, "LPG", 175, 106, 12.5f, 1.2f);
        fairfieldWord (g, "DAMP", 61, 216);
        fairfieldWord (g, "MIX", 175, 216, 12.5f, 1.2f);
        fairfieldWord (g, "DEPTH", 61, 327, 12.5f, 1.0f);
        fairfieldWord (g, "VOLUME", 175, 327, 12.5f, 1.0f);
        fairfieldStamp (g, "FAIRFIELD", 216, 298, 19, 12.5f, 31);
        fairfieldStamp (g, "CIRCUITRY", 316, 398, 19, 12.5f, 32);
        fairfieldStamp (g, "KFM10265", 338, 420, 327, 12.5f, 33);
    });
    // Rate, LPG, Damp, Mix, Depth, Volume
    d.at = { { 61, 58 }, { 175, 58 }, { 61, 168 }, { 175, 168 }, { 61, 279 }, { 175, 279 } };
    d.knobDiameter = 84.0f;
    d.bypassAt = { 381, 280 };
    d.ledAt = Pt (309, 206);
    return d;
}

static PanelDesign fairfieldMeetMaude()
{
    auto d = fairfieldBox (440, 346, 4, [] (juce::Graphics& g)
    {
        fairfieldWord (g, "VOLUME", 58, 99, 12.5f, 1.05f);
        fairfieldWord (g, "FEED", 165, 99);
        fairfieldWord (g, "TONE", 58, 205);
        fairfieldWord (g, "MIX", 165, 205, 12.5f, 1.25f);
        fairfieldMark (g, "2", 256, 17);
        fairfieldMark (g, "M", 230, 52);
        fairfieldMark (g, "1", 281, 52);
        fairfieldMark (g, "0", 256, 87);
        fairfieldMark (g, "1", 256, 124);
        fairfieldMark (g, "C", 226, 160);
        fairfieldMark (g, "0", 256, 195);
        fairfieldWord (g, "TIME", 361, 176, 12.5f, 1.1f);
        fairfieldStamp (g, "FAIRFIELD", 20, 96, 329, 12.5f, 41);
        fairfieldStamp (g, "CIRCUITRY", 122, 216, 329, 12.5f, 42);
        fairfieldStamp (g, "AD3299", 356, 422, 328, 12.5f, 43);
    });
    // Volume, Feed, Modulation, Time, Tone, Mix, Compression
    d.at = { { 58, 52 }, { 165, 52 }, { 256, 52 }, { 361, 106 }, { 58, 159 }, { 165, 159 }, { 256, 159 } };
    d.knobStyles = std::vector<PanelDesign::KnobStyle> (7, PanelDesign::KnobStyle::fairfield);
    d.knobStyles[3] = PanelDesign::KnobStyle::fairfieldLine;
    d.knobDiameter = 84.0f;
    d.knobDiameters = { 0, 0, 0, 122.0f, 0, 0, 0 };
    d.bypassAt = { 361, 280 };
    d.ledAt = Pt (166, 288);
    return d;
}

static PanelDesign fairfieldBarbershop()
{
    auto d = fairfieldBox (222, 416, 5, [] (juce::Graphics& g)
    {
        fairfieldWord (g, "TONE", 112, 12, 11.5f, 0.95f);
        fairfieldWord (g, "VOL", 53, 140);
        fairfieldWord (g, "SAG", 170, 140, 12.5f, 1.1f);
        fairfieldWord (g, "DRIVE", 112, 231, 12.5f, 0.95f);
        fairfieldStamp (g, "OD4", 47, 71, 354, 12.5f, 51);
        fairfieldStamp (g, "603", 152, 175, 354, 12.5f, 52);
        fairfieldStamp (g, "FAIRFIELD", 19, 101, 399, 12.0f, 53);
        fairfieldStamp (g, "CIRCUITRY", 123, 203, 399, 12.0f, 54);
    });
    d.at = { { 53, 92 }, { 170, 92 }, { 112, 182 }, { 112, 35 } }; // Vol, Sag, Drive, Tone
    d.switchLeversHorizontal = true;
    d.bypassAt = { 112, 352 };
    d.ledAt = Pt (112, 264);
    return d;
}

static PanelDesign fairfield20More()
{
    auto d = fairfieldBox (324, 416, 6, [] (juce::Graphics& g)
    {
        fairfieldWord (g, "VOLUME", 54, 103, 12.5f, 1.0f);
        fairfieldWord (g, "BLEND", 162, 103, 12.5f, 1.0f);
        fairfieldWord (g, "INPUT", 270, 103, 12.5f, 0.95f);
        fairfieldWord (g, "LPG", 54, 207, 12.5f, 1.0f);
        fairfieldWord (g, "FEED", 162, 207, 12.5f, 1.0f);
        fairfieldWord (g, "SLEW", 270, 207, 12.5f, 1.0f);
        fairfieldMark (g, "L", 55, 231, 12.0f);
        fairfieldMark (g, "E", 32, 264, 12.0f);
        fairfieldMark (g, "F", 55, 298, 12.0f);
        fairfieldMark (g, "1", 109, 231, 12.0f);
        fairfieldMark (g, "U", 86, 264, 12.0f);
        fairfieldMark (g, "0", 109, 298, 12.0f);
        fairfieldMark (g, "1", 163, 231, 12.0f);
        fairfieldMark (g, "D", 140, 264, 12.0f);
        fairfieldMark (g, "0", 185, 264, 12.0f);
        fairfieldMark (g, "2", 163, 298, 12.0f);
        fairfieldMiniJack (g, { 270, 262 });
        fairfieldMark (g, "S", 272, 289, 12.0f);
        fairfieldStamp (g, "FAIRFIELD", 15, 93, 399, 12.0f, 61);
        fairfieldStamp (g, "CIRCUITRY", 117, 195, 399, 12.0f, 62);
        fairfieldStamp (g, "SL0000", 254, 307, 398, 12.0f, 63);
    });
    // Volume, Blend, Input, LPG, Feed, Slew, Envelope, Octave Up, Octave Down
    d.at = { { 54, 56 }, { 162, 56 }, { 270, 56 }, { 54, 160 }, { 162, 160 }, { 270, 160 }, { 55, 264 }, { 109, 264 }, { 163, 264 } };
    d.knobDiameter = 84.0f;
    d.bypassAt = { 163, 348 };
    d.ledAt = Pt (218, 264);
    return d;
}

static PanelDesign fairfieldRandysRevenge()
{
    auto d = fairfieldBox (440, 346, 7, [] (juce::Graphics& g)
    {
        fairfieldWord (g, "VOLUME", 67, 114, 12.5f, 1.1f);
        fairfieldWord (g, "MIX", 67, 220, 12.5f, 1.2f);
        fairfieldWord (g, "LPF", 67, 326, 12.5f, 1.1f);
        fairfieldWord (g, "FREQ", 221, 211, 12.5f, 1.2f);
        fairfieldStamp (g, "FAIRFIELD", 204, 290, 29, 12.5f, 71);
        fairfieldStamp (g, "CIRCUITRY", 308, 394, 29, 12.5f, 72);
        fairfieldStamp (g, "SQ", 330, 344, 87, 12.5f, 73);
        fairfieldStamp (g, "SI", 406, 418, 87, 12.5f, 74);
        fairfieldStamp (g, "HI", 330, 344, 145, 12.5f, 75);
        fairfieldStamp (g, "LO", 408, 423, 145, 12.5f, 76);
        fairfieldStamp (g, "RM3613", 358, 424, 329, 12.5f, 77);
    });
    // Volume, Mix, LPF, Freq, Wave, Range
    d.at = { { 67, 65 }, { 67, 171 }, { 67, 277 }, { 221, 143 }, { 375, 87 }, { 375, 145 } };
    d.knobStyles = std::vector<PanelDesign::KnobStyle> (6, PanelDesign::KnobStyle::fairfield);
    d.knobStyles[3] = PanelDesign::KnobStyle::fairfieldLine;
    d.knobDiameter = 84.0f;
    d.knobDiameters = { 0, 0, 0, 122.0f, 0, 0 };
    d.switchStyle = PanelDesign::SwitchStyle::batHorizontal; // on = to the right: SI, LO
    d.bypassAt = { 381, 282 };
    d.ledAt = Pt (264, 284);
    return d;
}
