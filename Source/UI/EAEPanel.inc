// Electronic Audio Experiments Longsword, traced from EAE's product photos (2026-12-25).
// Included by PedalPanels.cpp inside its anonymous namespace.

/** Text as a shape: its capitals fill a band `height` tall centred on `at`, letters `tracking` ems apart,
    leaning by `slant`; with `width` it's also stretched to exactly that. */
static juce::Path letteringPath (const juce::String& text, const juce::String& face, Pt at, float height,
                                 float tracking = 0.0f, float slant = 0.0f, float width = 0.0f)
{
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (font (face, 100.0f).withExtraKerningFactor (tracking), text, 0.0f, 0.0f);
    juce::Path p;
    glyphs.createPath (p);
    const auto b = p.getBounds();
    const auto sy = height / b.getHeight(), sx = width > 0.0f ? width / b.getWidth() : sy;
    p.applyTransform (juce::AffineTransform::translation (-b.getCentreX(), -b.getCentreY())
                          .scaled (sx, sy).sheared (-slant, 0.0f).translated (at));
    return p;
}

/** Black sparkle box (EAE's standard finish), pinkish-white print: six glossy knobs with spun tops, the two
    toggles between them, the engraved sword above the name, the maker's plate between the footswitches.
    The real panel doesn't print the toggles' positions; the chosen one is written under each here. */
static PanelDesign eaeLongsword()
{
    static const juce::Colour ink (0xffd6cbcd), black (0xff0d0d0f);
    static const juce::String din = "DIN Alternate", narrow = "DIN Condensed";

    PanelDesign d;
    d.width = 352;
    d.height = 440;
    d.at = {
        { 58, 72 },   // Volume
        { 174, 72 },  // Mid
        { 290, 72 },  // Drive
        { 58, 190 },  // Low
        { 174, 190 }, // High
        { 290, 190 }, // Boost
        { 116, 129 }, // Shift
        { 232, 129 }, // Diode
        { 58, 377 },  // Boost On
    };
    d.bypassAt = { 290, 377 };
    d.knobStyle = PanelDesign::KnobStyle::eae;
    d.knobDiameter = 70.0f;
    d.switchText = juce::Colours::transparentBlack;
    d.switchPositionNames = false;
    d.switchSize = { 44.0f, 54.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.printFootswitchLabels = false;
    d.screws = false;
    d.labelColour = ink;
    d.ledAt = Pt (290, 283);
    d.ledCaption = false;
    d.ledColour = juce::Colour (0xffdfeaff);          // the lenses are clear; no photo shows them lit
    d.footswitchLedColour = juce::Colour (0xffdfeaff);
    d.footswitchLedRise = 377.0f - 283.0f;

    d.art = [] (juce::Graphics& g, Rect r)
    {
        g.setColour (black);
        g.fillRect (r);
        // the sparkle in the powder coat
        juce::Random rng (2015);
        for (int i = 0; i < 1500; ++i)
        {
            const auto bright = rng.nextFloat();
            g.setColour (juce::Colour::fromHSV (rng.nextFloat(), 0.12f, 1.0f, 0.06f + 0.42f * bright * bright * bright));
            const auto s = 0.7f + 0.5f * rng.nextFloat();
            g.fillRect (r.getX() + rng.nextFloat() * r.getWidth(), r.getY() + rng.nextFloat() * r.getHeight(), s, s);
        }

        g.setColour (ink);
        auto label = [&g] (const juce::String& text, Pt at, float height = 9.6f, float slant = 0.2f, float tracking = 0.05f)
        { g.fillPath (letteringPath (text, din, at, height, tracking, slant)); };

        // the jacks and the supply
        label ("OUT", { 58, 20 }, 8.8f, 0.0f);
        label ("IN", { 290, 20 }, 8.8f, 0.0f);
        g.drawLine (160, 15, 188, 15, 1.2f);
        for (float x : { 158.0f, 174.0f, 190.0f })
        {
            g.setColour (black);
            g.fillEllipse (x - 4.5f, 10.5f, 9, 9);
            g.setColour (ink);
            g.drawEllipse (x - 4.5f, 10.5f, 9, 9, 1.1f);
        }
        g.fillEllipse (171.5f, 12.5f, 5, 5);
        g.drawLine (155.8f, 15, 160.2f, 15, 1.1f);
        g.drawLine (158, 12.8f, 158, 17.2f, 1.1f);
        g.drawLine (187.8f, 15, 192.2f, 15, 1.1f);
        label ("9V DC ONLY", { 174, 26 }, 6.4f, 0.0f, 0.0f);

        label ("VOLUME", { 58, 124 });
        label ("MID", { 174, 124 });
        label ("DRIVE", { 290, 124 });
        label ("LOW", { 58, 242 });
        label ("HIGH", { 174, 242 });
        label ("BOOST", { 290, 242 });
        label ("SHIFT", { 116, 163 }, 9.0f);
        // the diode symbol
        g.drawLine (214, 163, 250, 163, 1.3f);
        juce::Path arrow;
        arrow.addTriangle (227, 157, 227, 169, 237, 163);
        g.setColour (black);
        g.fillPath (arrow);
        g.setColour (ink);
        g.strokePath (arrow, juce::PathStrokeType (1.3f));
        g.drawLine (237.5f, 157, 237.5f, 169, 1.4f);

        // the sword: outline, then the print's gaps for the edges, fullers and grip
        {
            juce::Graphics::ScopedSaveState save (g);
            // drawn in the photo's pixels: pommel tip at 85, point at 867, centre line at 172
            const auto s = 236.0f / 782.0f;
            g.addTransform (juce::AffineTransform::translation (-85.0f, -172.0f).scaled (s).translated (57.0f, 261.0f));
            juce::Path pommel, grip, guard, blade;
            pommel.startNewSubPath (85, 172);
            pommel.cubicTo (96, 142, 128, 136, 140, 156);
            pommel.lineTo (140, 186);
            pommel.cubicTo (128, 204, 96, 202, 85, 172);
            pommel.closeSubPath();
            grip.startNewSubPath (138, 157);
            grip.quadraticTo (200, 163, 272, 153);
            grip.lineTo (272, 189);
            grip.quadraticTo (200, 181, 138, 185);
            grip.closeSubPath();
            guard.startNewSubPath (270, 78);
            guard.quadraticTo (279, 68, 288, 78);
            guard.lineTo (286, 262);
            guard.quadraticTo (278, 274, 270, 262);
            guard.closeSubPath();
            blade.startNewSubPath (287, 140);
            blade.lineTo (640, 150);
            blade.lineTo (838, 159);
            blade.quadraticTo (862, 163, 867, 173);
            blade.quadraticTo (862, 184, 838, 188);
            blade.lineTo (640, 191);
            blade.lineTo (287, 199);
            blade.closeSubPath();
            const juce::PathStrokeType edge (4.6f, juce::PathStrokeType::curved);
            g.setColour (black);
            for (const auto* p : { &pommel, &grip, &blade, &guard })
                g.fillPath (*p);
            g.setColour (ink);
            g.strokePath (grip, edge);
            g.strokePath (pommel, edge);
            g.drawEllipse (103, 160, 24, 24, 4.0f);
            g.fillEllipse (111, 168, 8, 8);
            g.strokePath (blade, edge);
            // the lit faces of the blade, with ragged edges like the etching
            juce::Random rough (7);
            auto streak = [&] (float x0, float x1, float y0, float y1, float h0, float h1)
            {
                juce::Path p;
                const int n = 26;
                for (int side = 0; side < 2; ++side)
                    for (int i = 0; i <= n; ++i)
                    {
                        const auto u = (float) (side == 0 ? i : n - i) / (float) n, half = 0.5f * (h0 + u * (h1 - h0));
                        const Pt at (x0 + u * (x1 - x0), y0 + u * (y1 - y0) + (side == 0 ? -half : half) + 1.6f * (rough.nextFloat() - 0.5f));
                        if (side == 0 && i == 0) p.startNewSubPath (at); else p.lineTo (at);
                    }
                p.closeSubPath();
                g.fillPath (p);
            };
            streak (296, 660, 153, 159, 11, 7);
            streak (296, 640, 171, 171, 10, 3);
            streak (296, 660, 187, 183, 11, 7);
            streak (655, 815, 171, 173, 22, 15);
            g.setColour (black);
            g.fillPath (guard);
            g.setColour (ink);
            g.strokePath (guard, edge);
            g.fillRect (276.0f, 84.0f, 5.0f, 176.0f);
        }

        // rims round the LED lenses
        for (float x : { 58.0f, 290.0f })
        {
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb9babd), x - 6, 276, juce::Colour (0xff3c3d40), x + 6, 291, false));
            g.fillEllipse (x - 9.0f, 274.0f, 18, 18);
            g.setColour (juce::Colour (0xff17181a));
            g.fillEllipse (x - 7.0f, 276.0f, 14, 14);
        }

        g.setColour (ink);
        const auto name = letteringPath ("LONGSWORD", din, { 174, 321 }, 32.5f, 0.16f, 0.0f, 286.0f);
        g.fillPath (name);
        g.strokePath (name, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved)); // heavier than the font

        // the maker's plate: a frame with notched corners
        const Rect plate (112, 357, 124, 38);
        g.fillRect (plate);
        juce::Path inside;
        const auto in = plate.reduced (3.5f);
        const auto notch = 4.0f;
        inside.startNewSubPath (in.getX() + notch, in.getY());
        inside.lineTo (in.getRight() - notch, in.getY());
        inside.quadraticTo (in.getRight() - notch, in.getY() + notch, in.getRight(), in.getY() + notch);
        inside.lineTo (in.getRight(), in.getBottom() - notch);
        inside.quadraticTo (in.getRight() - notch, in.getBottom() - notch, in.getRight() - notch, in.getBottom());
        inside.lineTo (in.getX() + notch, in.getBottom());
        inside.quadraticTo (in.getX() + notch, in.getBottom() - notch, in.getX(), in.getBottom() - notch);
        inside.lineTo (in.getX(), in.getY() + notch);
        inside.quadraticTo (in.getX() + notch, in.getY() + notch, in.getX() + notch, in.getY());
        inside.closeSubPath();
        g.setColour (black);
        g.fillPath (inside);
        g.setColour (ink);
        g.fillPath (letteringPath ("MFG. BY", "Copperplate", { 174, 365.5f }, 5.4f, 0.1f, 0.0f, 66.0f));
        g.fillPath (letteringPath ("ELECTRONIC AUDIO", narrow, { 174, 375.6f }, 8.6f, 0.02f, 0.0f, 84.0f));
        g.fillPath (letteringPath ("EXPERIMENTS", narrow, { 174, 386.2f }, 8.6f, 0.02f, 0.0f, 62.0f));

        // their folded-square mark
        const Pt tl (161, 405), tr (186, 404), br (190, 431), bl (165, 432), a (170, 418), b (178, 414);
        for (auto [p, q] : { std::pair { tl, tr }, { tr, br }, { br, bl }, { bl, tl }, { tl, b }, { b, br }, { tr, a }, { a, bl }, { tl, a }, { a, br }, { tr, b }, { b, bl } })
            g.drawLine ({ p, q }, 1.0f);

        label ("BOOST", { 58, 421 }, 9.4f, 0.0f, 0.14f);
        label ("ENGAGE", { 290, 421 }, 9.4f, 0.0f, 0.14f);
    };
    // which position each toggle is in
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < 8)
            return;
        const auto f = font (din, 12.0f);
        print (g, v[6] >= 0.5f ? "1 kHz" : "300 Hz", f, juce::Colours::white, { 92, 172, 48, 14 });
        print (g, v[7] > 0.75f ? "MOSFET" : v[7] < 0.25f ? "SILICON" : "NONE", f, juce::Colours::white, { 208, 172, 48, 14 });
    };
    return d;
}
