// Tech 21 XXL panel (the 1995 original): laid out from the line drawing in its owner's manual, coloured after
// photos of real ones (2026-12-28). Included by PedalPanels.cpp.

/** One of Tech 21's square, round-cornered capitals as pen strokes, `w` wide and 1 tall; `pen` is the stroke's
    width. Slanted strokes run past the top and bottom: the caller cuts them off level. */
static juce::Path squareLetter (juce::juce_wchar letter, float w, float pen)
{
    const auto h = pen * 0.5f, right = w - h, low = 1.0f - h, r = 0.2f;
    juce::Path p;
    auto lines = [&p] (std::initializer_list<Pt> points)
    {
        bool first = true;
        for (auto pt : points)
        {
            if (first)
                p.startNewSubPath (pt);
            else
                p.lineTo (pt);
            first = false;
        }
    };
    switch (letter)
    {
        case 'I': lines ({ { h, 0 }, { h, 1 } }); break;
        case 'L': lines ({ { h, 0 }, { h, low }, { w, low } }); break;
        case 'T': lines ({ { 0, h }, { w, h } }); lines ({ { w * 0.5f, h }, { w * 0.5f, 1 } }); break;
        case 'H': lines ({ { h, 0 }, { h, 1 } }); lines ({ { right, 0 }, { right, 1 } }); lines ({ { h, 0.5f }, { right, 0.5f } }); break;
        case 'E': lines ({ { w, h }, { h, h }, { h, low }, { w, low } }); lines ({ { h, 0.5f }, { w * 0.96f, 0.5f } }); break;
        case 'N': lines ({ { h, 0 }, { h, 1 } }); lines ({ { right, 0 }, { right, 1 } }); lines ({ { h, 0 }, { right, 1 } }); break;
        case 'M': lines ({ { h, 0 }, { h, 1 } }); lines ({ { right, 0 }, { right, 1 } }); lines ({ { h, 0 }, { w * 0.5f, 0.8f }, { right, 0 } }); break;
        case 'V': lines ({ { 0, -0.2f }, { w * 0.5f, 1 } }); lines ({ { w, -0.2f }, { w * 0.5f, 1 } }); break;
        case 'A':
            lines ({ { 0, 1.2f }, { w * 0.5f, 0 } });
            lines ({ { w, 1.2f }, { w * 0.5f, 0 } });
            lines ({ { w * 0.25f, 0.72f }, { w * 0.75f, 0.72f } });
            break;
        case 'W':
            for (auto x : { 0.0f, w * 0.5f })
            {
                lines ({ { x + h * 0.4f, -0.2f }, { x + w * 0.25f, 1 } });
                lines ({ { x + w * 0.5f - h * 0.4f, -0.2f }, { x + w * 0.25f, 1 } });
            }
            break;
        case 'Y': lines ({ { -h * 0.6f, -0.2f }, { w * 0.5f, 0.56f }, { w + h * 0.6f, -0.2f } }); lines ({ { w * 0.5f, 0.5f }, { w * 0.5f, 1 } }); break;
        case 'O': p.addRoundedRectangle (h, h, w - pen, 1.0f - pen, r); break;
        case 'D': p.addRoundedRectangle (h, h, w - pen, 1.0f - pen, r, r, false, true, false, true); break;
        case 'R': lines ({ { w * 0.5f, 0.6f }, { right, 1.1f } }); [[fallthrough]];
        case 'P':
            p.addRoundedRectangle (h, h, w - pen, 0.62f - h, r, r, false, true, false, true);
            lines ({ { h, 0 }, { h, 1 } });
            break;
        case 'U':
            p.startNewSubPath (h, 0);
            p.lineTo (h, low - r);
            p.quadraticTo (h, low, h + r, low);
            p.lineTo (right - r, low);
            p.quadraticTo (right, low, right, low - r);
            p.lineTo (right, 0);
            break;
        case 'C':
            p.startNewSubPath (right, 0.36f);
            p.lineTo (right, h + r);
            p.quadraticTo (right, h, right - r, h);
            p.lineTo (h + r, h);
            p.quadraticTo (h, h, h, h + r);
            p.lineTo (h, low - r);
            p.quadraticTo (h, low, h + r, low);
            p.lineTo (right - r, low);
            p.quadraticTo (right, low, right, low - r);
            p.lineTo (right, 0.64f);
            break;
        case '2':
            p.startNewSubPath (h, 0.36f);
            p.quadraticTo (h, h, h + r, h);
            p.lineTo (right - r, h);
            p.quadraticTo (right, h, right, 0.3f);
            p.quadraticTo (right, 0.5f, right - r, 0.5f);
            p.lineTo (h + r, 0.5f);
            p.quadraticTo (h, 0.5f, h, 0.7f);
            p.lineTo (h, low);
            p.lineTo (w, low);
            break;
        case '1': lines ({ { 0, 0.24f }, { w * 0.35f, h }, { right, h }, { right, 1 } }); break;
        case 'X': lines ({ { -h * 0.2f, -0.2f }, { w + h * 0.2f, 1.2f } }); lines ({ { w + h * 0.2f, -0.2f }, { -h * 0.2f, 1.2f } }); break;
        case 'B':
            p.addRoundedRectangle (h, h, w * 0.95f - pen, 0.5f - h, r, r, false, true, false, true);
            p.addRoundedRectangle (h, 0.5f, w - pen, 0.5f - h, r, r, false, true, false, true);
            break;
        case 'S':
            p.startNewSubPath (right, 0.35f);
            p.quadraticTo (right, h, right - r, h);
            p.lineTo (h + r, h);
            p.quadraticTo (h, h, h, 0.3f);
            p.quadraticTo (h, 0.5f, h + r, 0.5f);
            p.lineTo (right - r, 0.5f);
            p.quadraticTo (right, 0.5f, right, 0.7f);
            p.quadraticTo (right, low, right - r, low);
            p.lineTo (h + r, low);
            p.quadraticTo (h, low, h, 0.65f);
            break;
        case 'G':
            p.startNewSubPath (right, 0.33f);
            p.quadraticTo (right, h, right - r, h);
            p.lineTo (h + r, h);
            p.quadraticTo (h, h, h, h + r);
            p.lineTo (h, low - r);
            p.quadraticTo (h, low, h + r, low);
            p.lineTo (right - r, low);
            p.quadraticTo (right, low, right, low - r);
            p.lineTo (right, 0.55f);
            p.lineTo (w * 0.52f, 0.55f);
            break;
        case '&':
            p.startNewSubPath (w, 1.05f);
            p.lineTo (w * 0.3f, 0.36f);
            p.quadraticTo (w * 0.2f, h, w * 0.45f, h);
            p.quadraticTo (w * 0.75f, h, w * 0.62f, 0.36f);
            p.lineTo (h * 1.3f, 0.62f);
            p.quadraticTo (h * 0.8f, low, w * 0.4f, low);
            p.quadraticTo (w * 0.75f, low, w * 0.88f, 0.5f);
            break;
        case '.': lines ({ { h, 1.0f - pen }, { h, 1 } }); break;
        default: break;
    }
    return p;
}

/** Fills a letter's strokes: x is its left edge, the pen's width is in pixels. */
static void drawSquareLetter (juce::Graphics& g, juce::juce_wchar letter, float x, float baseline, float width, float height, float pen)
{
    auto p = squareLetter (letter, width / height, pen / height);
    p.applyTransform (juce::AffineTransform::scale (height).translated (x, baseline - height));
    juce::Path strokes, band;
    juce::PathStrokeType (pen, juce::PathStrokeType::mitered, juce::PathStrokeType::butt).createStrokedPath (strokes, p);
    band.addRectangle (x - height, baseline - height, width + 2.0f * height, height);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (band);
    g.fillPath (strokes);
}

/** The bold labels: `height` is that of the capitals, `along` where x is in the word (0 its start, 0.5 its middle, 1 its end). */
static void squarePrint (juce::Graphics& g, const juce::String& text, float x, float baseline, float height, float along = 0.5f)
{
    const auto pen = height * 0.24f, gap = height * 0.17f;
    auto widthOf = [height, pen] (juce::juce_wchar c)
    {
        switch (c)
        {
            case 'I': case '.': return pen;
            case 'L': case 'E': return height * 0.72f;
            case 'T': case 'P': return height * 0.8f;
            case 'V': case 'A': case 'X': case '&': return height * 0.94f;
            case 'M': return height * 1.05f;
            case 'W': return height * 1.35f;
            default: return height * 0.86f;
        }
    };
    float total = -gap;
    for (auto c : text)
        total += widthOf (c) + gap;
    x -= total * along;
    for (auto c : text)
    {
        drawSquareLetter (g, c, x, baseline, widthOf (c), height, pen);
        x += widthOf (c) + gap;
    }
}

/** The same round a centre, turned by `degrees`. */
static void squarePrintTurned (juce::Graphics& g, const juce::String& text, Pt centre, float height, float degrees)
{
    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (degrees), centre.x, centre.y));
    squarePrint (g, text, centre.x, centre.y + height * 0.5f, height);
}

/** Engine-turned steel: rows of overlapping spots, each polished in circles, so that each throws the light back in a
    bow tie. `spot` is a spot's radius, `across` and `down` how far apart they are. At two pixels to the panel's one;
    it takes a few ms, so a panel works its own out once and keeps it. */
static juce::Image engineTurnedSteel (int width, int height, float spot, float across, float down, int seed)
{
    juce::Random random (seed);
    std::vector<float> rings (128), tilt (400), shade (400);
    for (auto& v : rings)
        v = random.nextFloat() * 0.07f - 0.035f;
    for (size_t i = 0; i < tilt.size(); ++i)
    {
        tilt[i] = random.nextFloat() * 0.24f - 0.12f;
        shade[i] = random.nextFloat() * 0.06f - 0.03f;
    }

    juce::Image image (juce::Image::RGB, width * 2, height * 2, false, juce::SoftwareImageType());
    juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
    for (int py = 0; py < image.getHeight(); ++py)
        for (int px = 0; px < image.getWidth(); ++px)
        {
            const auto x = ((float) px + 0.5f) * 0.5f, y = ((float) py + 0.5f) * 0.5f;
            // the last spot polished here: the lowest row that reaches it, the rightmost spot in that row
            float dx = 0.0f, dy = 0.0f, radius = 0.0f;
            size_t which = 0;
            bool found = false;
            for (int row = (int) std::floor ((y + spot) / down); row >= -1 && ! found; --row)
            {
                const auto shift = (row & 1) != 0 ? across * 0.5f : 0.0f;
                const auto rightmost = (int) std::floor ((x + spot - shift) / across);
                for (int column = rightmost; column >= rightmost - 1 && ! found; --column)
                {
                    dx = x - ((float) column * across + shift);
                    dy = y - (float) row * down;
                    radius = std::sqrt (dx * dx + dy * dy);
                    found = radius < spot;
                    which = (size_t) ((row + 1) * 16 + column + 2) % tilt.size();
                }
            }
            const auto light = -0.45f + 0.9f * x / (float) width - 0.25f * y / (float) height + tilt[which];
            const auto along = radius > 0.01f ? (dx * std::sin (light) - dy * std::cos (light)) / radius : 0.0f;
            const auto towards = along * along, lit = towards * towards * towards;
            const auto edge = juce::jlimit (0.0f, 1.0f, radius - (spot - 1.2f));
            const auto level = 0.62f + 0.29f * lit - 0.09f * (1.0f - towards) + shade[which]
                               + rings[(size_t) (radius * 2.0f) % rings.size()] * (0.6f + lit) - 0.07f * edge
                               + 0.05f * (0.5f - y / (float) height);
            const auto grey = (juce::uint8) juce::roundToInt (juce::jlimit (0.0f, 1.0f, level) * 255.0f);
            pixels.setPixelColour (px, py, juce::Colour (grey, grey, (juce::uint8) juce::jmin (255, grey + 3)));
        }
    return image;
}

/** Black box with a top of engine-turned steel, four knobs in a row, the brushed blue name with the LED over its tail.
    The real one has no Input control: here it's a red knob by the input jack. */
static PanelDesign tech21XXL()
{
    static const juce::Colour ink (0xff131316), blue (0xff1d469f), black (0xff19191c);
    PanelDesign d;
    d.width = 300;
    d.height = 380;
    d.at = { { 37.5f, 79 }, { 112.2f, 79 }, { 187.6f, 79 }, { 262.5f, 79 }, { 254, 264 } }; // Level, Tone, Warp, Drive, Input
    d.bypassAt = { 150, 261 };
    d.ledAt = Pt (241.6f, 141.6f);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::mantic;
    d.pointerColours = { black, black, black, black, juce::Colour (0xffc8161d) };
    d.knobDiameter = 60.0f;
    d.printKnobLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2b30), 0.0f, 0.0f, juce::Colour (0xff0c0c0f), 0.0f, body.getBottom(), false));
        g.fillRect (body);
        const auto top = body.reduced (4.0f);
        {
            juce::Path plate;
            plate.addRoundedRectangle (top, 7.0f);
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (plate);
            g.setOpacity (1.0f);
            static const auto steel = engineTurnedSteel (292, 372, 46.0f, 80.0f, 46.0f, 1995);
            g.drawImage (steel, top);
        }
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawRoundedRectangle (top.reduced (0.6f), 6.5f, 1.0f);

        g.setColour (ink);
        squarePrint (g, "LEVEL", 37.5f, 31.0f, 9.0f);
        squarePrint (g, "TONE", 112.2f, 31.0f, 9.0f);
        squarePrint (g, "WARP", 187.6f, 31.0f, 9.0f);
        squarePrint (g, "DRIVE", 262.5f, 31.0f, 9.0f);
        juce::Path middle; // the double arrow at Warp's middle setting
        middle.addTriangle (161.9f, 46.0f, 158.0f, 41.1f, 154.4f, 47.5f);
        middle.addTriangle (163.0f, 45.2f, 159.2f, 40.3f, 166.7f, 38.9f);
        g.fillPath (middle);
        squarePrint (g, "OUT", 13.5f, 225.5f, 9.0f, 0.0f);
        squarePrint (g, "IN", 286.5f, 225.5f, 9.0f, 1.0f);
        squarePrint (g, "D.C.", 13.5f, 271.0f, 7.5f, 0.0f);
        squarePrint (g, "INPUT", 254.0f, 309.0f, 9.0f);

        // the brushed name
        static const juce::Path strokes[] = {
            juce::Drawable::parseSVGPath (
                "M20.8 164.6 24.3 166.3 31.4 169.1 34.4 170.8 40.4 173.1 77.5 183.8 87.6 191.4 96.3 197.5 95.3 199 97.7 200.6 94.7 "
                "205.6 86.4 200.9 78 195.2 74.6 192.2 68.7 189.6 38.5 182.9 31.1 181.4 25.9 179.3 22.8 176.7 22.6 178 18.2 177.4 18 "
                "174.4 17.3 174.3 17.7 171.5 16.2 168.8 9.8 165.7 20 162.2 Z"),
            juce::Drawable::parseSVGPath (
                "M96.7 153.7 96.1 154.2 96.5 154.3 95.8 160 84.5 169.4 74.3 178.6 61.7 187.5 55.1 191.3 54 192.6 43.8 199.3 39.1 206.2 "
                "34.3 211.9 26.2 213.7 26.4 213.3 25.9 213.5 27.6 207 30.8 202.8 36 197.7 39.6 195.2 40.3 194.2 47.2 189.1 51.4 186.7 "
                "65.4 170.7 76.5 165.4 84.2 160.4 85.8 157.7 82.6 156.9 90.4 150.7 93.2 149.1 Z"),
            juce::Drawable::parseSVGPath (
                "M108.8 148.9 112.3 150.7 119.5 153.4 122.4 155.1 128.4 157.4 165.6 168.1 175.6 175.7 184.3 181.8 183.3 183.4 185.7 "
                "184.9 182.7 189.9 174.4 185.2 166.1 179.5 162.6 176.6 156.7 174 126.5 167.2 119.2 165.7 114 163.6 110.8 161 110.6 "
                "162.3 106.3 161.7 106 158.7 105.3 158.6 105.8 155.8 104.2 153.1 97.8 150 108 146.5 Z"),
            juce::Drawable::parseSVGPath (
                "M184.7 138 184.2 138.6 184.5 138.6 183.8 144.3 172.6 153.7 162.4 163 149.8 171.8 143.1 175.6 142 176.9 131.8 183.6 "
                "127.1 190.6 122.4 196.3 114.2 198 114.4 197.6 113.9 197.8 115.6 191.3 118.8 187.1 124 182 127.6 179.5 128.3 178.5 "
                "135.3 173.4 139.4 171 153.4 155.1 164.5 149.7 172.2 144.7 173.8 142 170.6 141.2 178.5 135 181.3 133.4 Z"),
            juce::Drawable::parseSVGPath (
                "M193.9 131.1 196.5 131.7 197 130.4 207 141.7 200.2 142.4 201.9 145.3 199.7 165.5 199.9 170.1 205.3 169.3 203.5 171.9 "
                "209.1 170.7 268.1 150 279.8 148.4 296.7 147.4 286.2 154.6 282.8 158 280.6 155.1 206.4 182.1 198.4 183.2 195.7 183 "
                "195.7 182.5 195.2 183.2 185.6 176.5 192.9 177.1 192.7 175.1 189.1 173.2 191.2 165.5 192.1 157.6 193.3 142 192.3 140.2 "
                "189.2 130.1 Z")
        };
        g.setColour (blue);
        for (const auto& stroke : strokes)
            g.fillPath (stroke, juce::AffineTransform::scale (0.96f, 0.96f, 150.0f, 170.0f)); // clear of the rim
        {
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (-20.0f), 271.0f, 168.0f));
            squarePrint (g, "TM", 271.0f, 168.0f, 5.0f, 0.0f);
        }

        // the red dome the LED sits in
        const auto dome = Rect (15.0f, 15.0f).withCentre ({ 241.6f, 141.6f });
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffa5141a), dome.getX() + 4.0f, dome.getY() + 3.0f, juce::Colour (0xff3d0508), dome.getRight(), dome.getBottom(), true));
        g.fillEllipse (dome);
        g.setColour (juce::Colour (0xff24262a));
        g.drawEllipse (dome, 1.0f);

        // the maker, along the bottom
        g.setColour (ink);
        struct Placed { juce::juce_wchar letter; float x, width; };
        static const Placed maker[] = { { 'T', 15.3f, 23.3f }, { 'E', 46.4f, 20.4f }, { 'C', 75.8f, 21.8f }, { 'H', 106.1f, 22.4f },
                                        { '2', 145.9f, 20.6f }, { '1', 174.8f, 7.0f }, { 'N', 207.4f, 24.2f }, { 'Y', 236.8f, 24.2f }, { 'C', 264.8f, 21.8f } };
        for (const auto& m : maker)
            drawSquareLetter (g, m.letter, m.x, 340.2f, m.width, 14.0f, 3.6f);
        g.fillEllipse (Rect (4.2f, 4.2f).withCentre ({ 194.6f, 333.4f }));
    };
    return d;
}

/** Black crackle paint: fine grains, some catching the light. */
static void cracklePaint (juce::Graphics& g, Rect body, int seed)
{
    juce::Random random (seed);
    for (int i = 0; i < 5200; ++i)
    {
        const auto x = body.getX() + random.nextFloat() * body.getWidth(), y = body.getY() + random.nextFloat() * body.getHeight();
        const auto size = 0.7f + 1.1f * random.nextFloat();
        const bool bright = random.nextInt (5) < 2;
        g.setColour ((bright ? juce::Colours::white : juce::Colours::black).withAlpha ((bright ? 0.11f : 0.4f) * (0.3f + 0.7f * random.nextFloat())));
        g.fillRect (x, y, size, size);
    }
}

/** Black crackle paint and gold print: the handwritten name with the LED over its tail, traced from the manual's drawing. */
static PanelDesign tech21DoubleDrive()
{
    static const juce::Colour gold (0xffd6c57c);
    static constexpr float knobY = 81.5f;
    PanelDesign d;
    d.width = 300;
    d.height = 380;
    d.at = { { 37.0f, knobY }, { 111.5f, knobY }, { 188.0f, knobY }, { 263.0f, knobY } }; // Level, Tone, Drive A/B, Drive A
    d.bypassAt = { 149.5f, 266 };
    d.ledAt = Pt (244, 146.3f);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::jhsBlack;
    d.knobDiameter = 61.0f;
    d.printKnobLabels = false;
    d.labelColour = gold;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        cracklePaint (g, body, 2003);
        const auto label = font ("Chalkboard SE", 14.0f);
        for (auto [name, x] : { std::pair { "LEVEL", 37.0f }, std::pair { "TONE", 111.5f }, std::pair { "DRIVE A/B", 186.0f }, std::pair { "DRIVE A", 260.0f } })
            print (g, name, label, gold, Rect (76, 17).withCentre ({ x, 31.0f }));
        print (g, "OUT", label, gold, { 11, 218, 40, 17 }, juce::Justification::centredLeft);
        print (g, "IN", label, gold, { 249, 218, 40, 17 }, juce::Justification::centredRight);
        print (g, "D.C.", font ("Chalkboard SE", 11.5f), gold, { 11, 264, 40, 14 }, juce::Justification::centredLeft);
        print (g, "Limited Edition", font ("Chalkboard SE", 13.0f), gold, { 178, 344, 110, 17 }, juce::Justification::centredRight);

        static const auto name = juce::Drawable::parseSVGPath (
            "M84 78 L70 272 C130 258 175 232 210 195 C250 150 272 110 267 85 C258 60 230 55 200 55 C155 57 120 78 90 108 "
            "M345 186 C332 170 300 172 272 190 C240 206 234 238 245 260 C262 280 312 280 336 264 C362 244 364 212 345 186 "
            "M417 163 C395 205 380 235 388 258 C395 274 405 275 412 272 C440 254 462 242 475 216 C482 200 485 188 488 178 M472 228 L468 267 "
            "M538 122 C537 160 531 200 522 232 L520 272 L538 272 C572 254 600 246 605 226 C612 205 612 195 605 192 C580 188 548 200 530 222 "
            "M672 100 C655 150 645 200 638 282 M705 217 C730 212 752 200 758 185 C757 174 740 172 728 185 C710 205 694 235 702 265 C706 280 740 280 760 275 "
            "M927 58 C922 130 905 200 893 276 L905 278 L970 245 C1022 215 1062 150 1073 105 C1079 70 1060 55 1015 55 C980 56 945 75 912 95 "
            "M1075 190 C1073 210 1065 250 1058 277 M1070 232 C1085 205 1110 195 1148 178 M1175 200 C1165 225 1160 250 1158 277 M1187 151 L1194 162 "
            "M1242 190 C1240 220 1245 255 1252 272 C1265 250 1270 205 1283 180 "
            "M1312 208 C1345 205 1376 190 1375 172 C1370 160 1345 165 1335 185 C1310 215 1304 250 1312 272 C1320 280 1370 275 1400 272 C1480 265 1560 255 1615 245");
        g.setColour (gold);
        g.strokePath (name, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::scale (0.1566f).translated (15.8f, 131.9f));
        print (g, "TM", font ("Helvetica Neue", 7.0f, false), gold, { 252, 157, 14, 8 });

        struct Placed { juce::juce_wchar letter; float x, width; };
        static const Placed maker[] = { { 'T', 126.2f, 12.2f }, { 'E', 142.3f, 10.7f }, { 'C', 157.5f, 11.4f }, { 'H', 172.7f, 11.6f },
                                        { '2', 193.2f, 10.5f }, { '1', 208.1f, 3.5f }, { 'N', 224.8f, 12.6f }, { 'Y', 241.3f, 12.0f }, { 'C', 254.1f, 11.4f } };
        for (const auto& m : maker)
            drawSquareLetter (g, m.letter, m.x, 195.8f, m.width, 7.9f, 1.7f);
        g.fillEllipse (Rect (2.4f, 2.4f).withCentre ({ 217.8f, 192.0f }));
    };
    return d;
}

/** Black crackle paint, yellow print on the slant, five knobs in a row over PRESENCE. The OUTPUT level slide works; the ones
    for the XLR output, which there is none of here, are printed fainter. */
static PanelDesign tech21BassDriver()
{
    static const juce::Colour yellow (0xfff0df55), black (0xff1c1d1f);
    static constexpr float knobY = 63.0f;
    PanelDesign d;
    d.width = 400;
    d.height = 312;
    d.at = { { 53, knobY }, { 126.3f, knobY }, { 199.7f, knobY }, { 273, knobY }, { 346.4f, knobY }, { 236.7f, 126.5f }, { 138.6f, 135.6f } }; // Level, Blend, Treble, Bass, Drive, Presence, Output
    d.bypassAt = { 356, 266 };
    d.ledAt = Pt (298, 167);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::bossLine;
    d.pointerColours = { yellow, yellow, yellow, yellow, yellow, yellow };
    d.knobDiameter = 45.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchOnLeft = true; // LINE
    d.switchSize = { 40.0f, 26.0f };
    d.switchText = juce::Colours::transparentBlack;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = yellow;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        cracklePaint (g, body, 1994);
        constexpr float slant = -30.0f;
        juce::Path flow; // from the input to the output, round PRESENCE
        flow.startNewSubPath (382, 96);
        flow.lineTo (250, 172);
        flow.quadraticTo (237, 179, 228, 170);
        flow.lineTo (176, 103);
        flow.quadraticTo (170, 96, 160, 96);
        flow.lineTo (54, 96);
        g.setColour (yellow);
        g.strokePath (flow, juce::PathStrokeType (1.7f));

        squarePrintTurned (g, "LEVEL", { 30, 26 }, 9.0f, slant);
        squarePrintTurned (g, "BLEND", { 103, 26 }, 9.0f, slant);
        squarePrintTurned (g, "TREBLE", { 177, 26 }, 9.0f, slant);
        squarePrintTurned (g, "BASS", { 251, 26 }, 9.0f, slant);
        squarePrintTurned (g, "DRIVE", { 324, 26 }, 9.0f, slant);
        squarePrintTurned (g, "PRESENCE", { 274, 147 }, 8.5f, slant);
        squarePrintTurned (g, "INPUT", { 372, 121 }, 8.5f, slant);
        squarePrintTurned (g, "OUTPUT", { 36, 119 }, 8.5f, slant);
        squarePrintTurned (g, "ACTIVE", { 316, 183 }, 7.0f, slant);
        squarePrintTurned (g, "PARALLEL", { 355, 199 }, 8.0f, slant);
        squarePrintTurned (g, "OUTPUT", { 364, 208 }, 8.0f, slant);
        squarePrintTurned (g, "LINE", { 126, 118 }, 7.0f, slant);
        squarePrintTurned (g, "INST", { 151, 117 }, 7.0f, slant);
        squarePrintTurned (g, "OUTPUT", { 172, 137 }, 6.6f, slant);

        g.setColour (yellow.withAlpha (0.45f));
        squarePrintTurned (g, "LINE", { 126, 162 }, 6.5f, slant);
        squarePrintTurned (g, "INST", { 150, 161 }, 6.5f, slant);
        squarePrintTurned (g, "XLR", { 169, 179 }, 6.5f, slant);
        squarePrintTurned (g, "PHANTOM", { 82, 148 }, 6.5f, slant);
        squarePrintTurned (g, "& GROUND", { 89, 155 }, 6.5f, slant);
        squarePrintTurned (g, "CONNECT", { 96, 162 }, 6.5f, slant);
        squarePrintTurned (g, "XLR", { 28, 214 }, 7.5f, slant);
        squarePrintTurned (g, "OUTPUT", { 37, 224 }, 7.5f, slant);
        for (auto x : { 58.5f, 138.6f })
        {
            const auto slot = Rect (28, 12).withCentre ({ x, 180 });
            g.setColour (juce::Colours::black.withAlpha (0.8f));
            g.fillRect (slot);
            g.setColour (juce::Colour (0xff3a3b3d));
            g.fillRect (slot.withWidth (15).reduced (1.0f).translated (12.0f, 0.0f));
        }

        g.setColour (yellow);
        struct Placed { juce::juce_wchar letter; float x, width, height; };
        static const Placed name[] = { { 'S', 69, 33, 36 }, { 'A', 104, 34, 28 }, { 'N', 140.5f, 30, 28 }, { 'S', 174, 28, 28 },
                                       { 'A', 203, 44, 36 }, { 'M', 249, 34, 28 }, { 'P', 286.5f, 27, 28 } };
        for (const auto& m : name)
            drawSquareLetter (g, m.letter, m.x, 250.5f, m.width, m.height, m.height > 30.0f ? 8.6f : 7.2f);
        squarePrint (g, "TM", 306.0f, 219.0f, 5.0f);
        auto at = 69.0f; // BASS DRIVER DI fills the same width
        for (auto c : juce::String ("BASS DRIVER DI"))
        {
            const auto w = c == ' ' ? 7.8f : c == 'I' ? 4.4f : 17.3f;
            drawSquareLetter (g, c, at, 275.5f, w, 18.0f, 4.4f);
            at += w + 3.55f;
        }
        static const Placed maker[] = { { 'T', 69, 21, 14 }, { 'E', 97, 19, 14 }, { 'C', 123, 20, 14 }, { 'H', 150, 20, 14 },
                                        { '2', 185, 19, 14 }, { '1', 210, 7, 14 }, { 'N', 239, 22, 14 }, { 'Y', 266, 21, 14 }, { 'C', 292, 20, 14 } };
        for (const auto& m : maker)
            drawSquareLetter (g, m.letter, m.x, 296.5f, m.width, m.height, 2.6f);
        g.fillEllipse (Rect (4, 4).withCentre ({ 228, 290 }));
    };
    return d;
}

/** The SansAmp as it was from 1989 to 1992, before "Classic" was printed on it: black with yellow print, eight tiny switches in a
    blue block over their names (the ones that are on are printed brighter), the logo running out into a loudspeaker. The
    INPUT switch is on the side of the real one. */
static PanelDesign tech21SansAmp()
{
    static const juce::Colour yellow (0xfff5e35c), black (0xff1c1d1f);
    static constexpr float left = 47.0f, right = 253.0f, upper = 63.0f, lower = 133.0f, middle = 150.0f, pitch = 14.4f, row = 13.0f, tableTop = 118.0f,
                           tableLeft = 93.0f, tableWidth = 114.0f, inputY = 262.0f;
    PanelDesign d;
    d.width = 300;
    d.height = 386;
    d.at = { { left, upper }, { left, lower }, { right, upper }, { right, lower }, { 243, inputY } }; // Presence Drive, Amplifier Drive, Output, High, Input
    for (int i = 0; i < 8; ++i)
        d.at.push_back ({ middle + 3.0f + pitch * ((float) i - 3.5f), 94 });
    d.bypassAt = { middle, 257 };
    d.ledAt = Pt (middle, 20);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::bossLine;
    d.pointerColours = { yellow, yellow, yellow, yellow };
    d.knobDiameter = 46.0f;
    d.switchStyle = PanelDesign::SwitchStyle::dip;
    d.switchSize = { pitch, 30.0f };
    d.switchPositionNames = false;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = yellow;
    d.live = [] (juce::Graphics& g, const std::vector<float>& values)
    {
        auto at = [&values] (size_t i) { return i < values.size() ? values[i] : 0.0f; };
        const char* names[] = { "1. Mid-Boost I", "2. Mid-Boost II", "3. Low Drive", "4. Clean Amp", "5. Bright Switch", "6. Vintage Tubes", "7. Speaker Edge", "8. Close Miking" };
        const auto table = font ("Helvetica Neue", 10.5f);
        for (int i = 0; i < 8; ++i)
            print (g, names[i], table, yellow.withAlpha (at ((size_t) i + 5) >= 0.5f ? 1.0f : 0.5f), Rect (tableLeft + 7.0f, tableTop + row * (float) i, tableWidth - 10.0f, row),
                   juce::Justification::centredLeft);
        const auto position = juce::roundToInt (2.0f * at (4));
        const char* inputs[] = { "Bass", "Normal", "Lead" };
        for (int i = 0; i < 3; ++i)
            print (g, inputs[i], font ("Avenir Next Condensed", 12.5f), yellow.withAlpha (i == position ? 1.0f : 0.5f), Rect (38, 13).withPosition (257, inputY + 8.0f - 14.5f * (float) i),
                   juce::Justification::centredLeft);
    };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        cracklePaint (g, body, 1989);
        const auto label = font ("Avenir Next Condensed", 14.0f);
        print (g, "Presence", label, yellow, Rect (70, 14).withCentre ({ left, 16 }));
        print (g, "Drive", label, yellow, Rect (70, 14).withCentre ({ left, 28 }));
        print (g, "Output", label, yellow, Rect (70, 14).withCentre ({ right, 28 }));
        print (g, "Amplifier", label, yellow, Rect (70, 14).withCentre ({ left, 166 }));
        print (g, "Drive", label, yellow, Rect (70, 14).withCentre ({ left, 178 }));
        print (g, "High", label, yellow, Rect (70, 14).withCentre ({ right, 166 }));
        print (g, "Out", label, yellow, { 12, 206, 40, 15 }, juce::Justification::centredLeft);
        print (g, "In", label, yellow, { 248, 206, 40, 15 }, juce::Justification::centredRight);
        print (g, "Character", label, yellow, Rect (80, 14).withCentre ({ middle, 55 }));

        const auto block = Rect (pitch * 8.0f + 14.0f, 44).withCentre ({ middle, 91 });
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (block.translated (0.0f, 2.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffc3d9e8), 0.0f, block.getY(), juce::Colour (0xff9dbbd0), 0.0f, block.getBottom(), false));
        g.fillRect (block);
        const juce::Colour print1 (0xff1c2a34);
        for (int i = 0; i < 8; ++i)
            print (g, juce::String (i + 1), font ("Helvetica Neue", 9.0f), print1, Rect (12, 10).withCentre ({ middle + 3.0f + pitch * ((float) i - 3.5f), 75.5f }));
        print (g, "O", font ("Helvetica Neue", 7.0f), print1, Rect (8, 7).withCentre ({ block.getX() + 5.0f, 84 }));
        print (g, "N", font ("Helvetica Neue", 7.0f), print1, Rect (8, 7).withCentre ({ block.getX() + 5.0f, 90.5f }));

        g.setColour (yellow); // the table
        g.drawRect (Rect (tableLeft, tableTop, tableWidth, row * 8.0f + 1.0f), 1.3f);
        for (int i = 1; i < 8; ++i)
            g.fillRect (tableLeft, tableTop + row * (float) i, tableWidth, 1.0f);

        // the logo: the letters between two lines that turn into the outermost ring
        constexpr float top = 297.5f, bottom = 366.5f, centreY = 0.5f * (top + bottom), ringX = 236.0f;
        auto ring = [&g] (float from, float radius, float thickness)
        {
            juce::Path p;
            p.startNewSubPath (from, centreY - radius);
            p.lineTo (ringX, centreY - radius);
            p.addCentredArc (ringX, centreY, radius, radius, 0.0f, 0.0f, juce::MathConstants<float>::pi);
            p.lineTo (from, centreY + radius);
            g.strokePath (p, juce::PathStrokeType (thickness));
        };
        ring (44.0f, 34.0f, 1.9f);
        for (float radius = 3.6f; radius < 31.0f; radius += 5.0f)
            ring (232.5f, radius, 2.2f);
        const auto condensed = font ("DIN Condensed", 60.0f);
        auto letters = [&g, &condensed] (const char* text, float x0, float x1, float y0, float y1, float bolder)
        {
            juce::GlyphArrangement glyphs;
            glyphs.addLineOfText (condensed, text, 0.0f, 0.0f);
            juce::Path p;
            glyphs.createPath (p);
            const auto b = p.getBounds();
            p.applyTransform (juce::AffineTransform::translation (-b.getCentreX(), -b.getCentreY()).scaled ((x1 - x0 - bolder) / b.getWidth(), (y1 - y0 - bolder) / b.getHeight())
                                  .translated (0.5f * (x0 + x1), 0.5f * (y0 + y1)));
            g.fillPath (p);
            g.strokePath (p, juce::PathStrokeType (bolder));
        };
        letters ("S", 25.5f, 56.0f, 296.5f, 367.5f, 2.6f);
        letters ("ANS", 56.5f, 136.5f, 308.0f, 358.0f, 1.9f);
        letters ("A", 135.0f, 170.0f, 296.5f, 367.5f, 2.6f);
        letters ("MP", 170.5f, 228.5f, 308.0f, 358.0f, 1.9f);
        print (g, "by Tech 21, NYC", panelFont ("Times New Roman", 13.0f, juce::Font::bold | juce::Font::italic), yellow, { 160, 368, 104, 13 }, juce::Justification::centredRight);
        g.drawRoundedRectangle (Rect (17, 9).withCentre ({ 274, 297 }), 4.0f, 0.9f);
        print (g, "TM", font ("Helvetica Neue", 7.5f), yellow, Rect (16, 9).withCentre ({ 274, 297.5f }));
    };
    return d;
}
