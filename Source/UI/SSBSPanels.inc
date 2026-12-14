// Smallsound/Bigsound panels. Included by PedalPanels.cpp inside its anonymous namespace (uses its
// Pt / Rect / font / print / printRotated helpers).

//==============================================================================
/** Mini, from the user's photo: a matte charcoal 1590B with stacked black-and-white op-art
    triangles. The top triangle carries GAIN and VOLUME up its sides with a halftone triangle
    under the small BIAS knob; the big white MINI triangle has BASS and TREBLE along its sides, a
    halftone centre with the red LED, and "MINI" across its base; the bottom triangle (SMALLSOUND /
    BIGSOUND up its sides) holds the footswitch. Five white fluted knobs with spun-aluminium tops:
    big Gain and Volume at the top corners, a small Bias at the apex, small Bass and Treble. */
static PanelDesign ssbsMini()
{
    static const juce::Colour body (0xff2b2b2d), black (0xff0b0b0c), white (0xfff2f2ee);

    auto triangle = [] (Pt apex, Pt left, Pt right)
    {
        juce::Path p;
        p.addTriangle (apex, left, right);
        return p;
    };
    // a halftone fill: a dot grid clipped to the shape
    auto halftone = [] (juce::Graphics& g, const juce::Path& p, juce::Colour ground, juce::Colour dot, float pitch, float radius)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (p);
        g.setColour (ground);
        g.fillPath (p);
        g.setColour (dot);
        const auto b = p.getBounds();
        int row = 0;
        for (float y = b.getY(); y < b.getBottom() + pitch; y += pitch * 0.87f, ++row)
            for (float x = b.getX() + ((row & 1) != 0 ? pitch * 0.5f : 0.0f); x < b.getRight() + pitch; x += pitch)
                g.fillEllipse (x - radius, y - radius, radius * 2.0f, radius * 2.0f);
    };

    PanelDesign d;
    d.width = 220;
    d.height = 416;
    d.at = {
        { 49, 44 },   // Gain
        { 172, 44 },  // Volume
        { 114, 108 }, // Bias
        { 54, 180 },  // Bass
        { 172, 180 }, // Treble
    };
    d.knobStyle = PanelDesign::KnobStyle::ssbsWhite;
    d.knobDiameter = 54.0f;
    d.knobDiameters = { 76.0f, 76.0f, 54.0f, 54.0f, 54.0f };
    d.bypassAt = { 113, 360 };
    d.ledAt = Pt (113, 184);
    d.ledCaption = false;
    d.screws = false;
    d.jacks = 0;
    d.printKnobLabels = false;
    d.art = [=] (juce::Graphics& g, Rect r)
    {
        g.setColour (body);
        g.fillRoundedRectangle (r, 10.0f);
        // a soft matte powder-coat grain
        juce::Random rng (2016);
        for (int i = 0; i < 900; ++i)
        {
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.025f + 0.025f * rng.nextFloat()));
            g.fillRect (r.getX() + rng.nextFloat() * r.getWidth(), r.getY() + rng.nextFloat() * r.getHeight(), 1.0f, 1.0f);
        }

        const auto thin = juce::PathStrokeType (1.0f), hair = juce::PathStrokeType (0.7f);

        // ---- top triangle: GAIN / VOLUME, halftone under Bias ----
        const auto t1 = triangle ({ 114, 6 }, { 8, 154 }, { 220 - 8, 154 });
        g.setColour (black);
        g.fillPath (t1);
        g.setColour (white);
        g.strokePath (t1, thin);
        const auto t2 = triangle ({ 114, 26 }, { 25, 150 }, { 220 - 25, 150 });
        g.setColour (white.withAlpha (0.8f));
        g.strokePath (t2, hair);
        const auto t3 = triangle ({ 114, 52 }, { 52, 150 }, { 176, 150 });
        halftone (g, t3, black, white.withAlpha (0.75f), 3.2f, 0.8f);
        g.setColour (white);
        g.strokePath (t3, hair);

        const auto edge = font ("Futura", 12.0f, false).withExtraKerningFactor (0.4f);
        printRotated (g, "GAIN", edge, white, { 0.0f, 106.0f, 78.0f, 14.0f }, -54.6f);
        printRotated (g, "VOLUME", edge, white, { 140.0f, 106.0f, 92.0f, 14.0f }, 54.6f);

        // ---- the MINI triangle ----
        const auto t4 = triangle ({ 114, 86 }, { 8, 286 }, { 220 - 8, 286 });
        g.setColour (white);
        g.fillPath (t4);
        g.setColour (black);
        g.strokePath (triangle ({ 114, 100 }, { 26, 280 }, { 220 - 26, 280 }), hair);
        const auto t5 = triangle ({ 114, 148 }, { 58, 258 }, { 170, 258 });
        halftone (g, t5, white, black, 2.6f, 0.95f);
        g.setColour (black);
        g.strokePath (t5, thin);
        const auto label = font ("Futura", 11.5f, false).withExtraKerningFactor (0.35f);
        printRotated (g, "BI", label, black, { 84.0f, 143.0f, 24.0f, 13.0f }, -63.0f);
        printRotated (g, "AS", label, black, { 121.0f, 143.0f, 24.0f, 13.0f }, 63.0f);
        printRotated (g, "BASS", label, black, { -6.0f, 232.0f, 80.0f, 13.0f }, -63.0f);
        printRotated (g, "TREBLE", label, black, { 146.0f, 232.0f, 86.0f, 13.0f }, 63.0f);
        print (g, "MINI", juce::Font (juce::FontOptions ("Futura", 23.0f, juce::Font::bold)).withExtraKerningFactor (0.12f),
               black, { 60.0f, 259.0f, 108.0f, 24.0f });

        // ---- bottom triangle: SMALLSOUND / BIGSOUND, the footswitch inside ----
        const auto t6 = triangle ({ 114, 284 }, { 14, 412 }, { 220 - 14, 412 });
        g.setColour (black);
        g.fillPath (t6);
        g.setColour (white);
        g.strokePath (t6, thin);
        // the band of diagonal hatching on the right flank
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (triangle ({ 114, 296 }, { 30, 404 }, { 198, 404 }));
            g.setColour (juce::Colour (0xff3a3a3c));
            for (float x = 40.0f; x < 260.0f; x += 5.0f)
                g.drawLine (x, 280.0f, x - 60.0f, 416.0f, 1.6f);
        }
        const auto t7 = triangle ({ 114, 306 }, { 40, 404 }, { 188, 404 });
        halftone (g, t7, juce::Colour (0xff6e6e70), white.withAlpha (0.85f), 2.8f, 0.9f);
        g.setColour (white);
        g.strokePath (t7, thin);
        const auto t8 = triangle ({ 114, 330 }, { 64, 398 }, { 164, 398 });
        halftone (g, t8, juce::Colour (0xffbdbdbb), white, 2.4f, 0.85f);
        g.setColour (white);
        g.strokePath (t8, hair);
        const auto brand = font ("Futura", 10.5f, false);
        printRotated (g, "SMALLSOUND", brand, white, { -2.0f, 338.0f, 84.0f, 13.0f }, -52.0f);
        printRotated (g, "BIGSOUND", brand, white, { 152.0f, 338.0f, 72.0f, 13.0f }, 52.0f);
    };
    return d;
}
