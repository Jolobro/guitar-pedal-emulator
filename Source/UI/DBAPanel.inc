// Death By Audio Total Sonic Annihilation 2, after the drawing in Death By Audio's manual and Bonedo's photos (2026-12-26).
// Included by PedalPanels.cpp inside its anonymous namespace.

constexpr float dbaStem = 0.37f; // a bar of these letters (out here because Microsoft's compiler takes no local as a default)

/** The round, heavy lettering of the name. Every letter is put together from circles and bars: x-height 1, sitting on
    y = 0, starting at x = 0. Returns how wide it is. */
static float dbaLetter (juce::juce_wchar letter, juce::Path& p)
{
    constexpr float stem = dbaStem, round = 1.02f, wide = 0.88f, tall = 1.33f; // a bar, a bowl, an arch, an ascender
    const auto bar = [&p] (float x, float top, float w = dbaStem) { p.addRectangle (x, -top, w, top); };
    const auto circle = [&p] (float cx, float cy, float r) { p.addEllipse (cx - r, -cy - r, 2.0f * r, 2.0f * r); };
    const auto arch = [&] (float top) // two legs under half a circle, a slit between them
    {
        p.startNewSubPath (0.0f, 0.0f);
        p.lineTo (0.0f, -top);
        p.lineTo (top > 1.0f ? stem : 0.0f, -top);
        p.lineTo (top > 1.0f ? stem : 0.0f, top > 1.0f ? -0.985f : -0.56f);
        if (top > 1.0f)
            p.quadraticTo (wide, -1.08f, wide, -0.52f);
        else
        {
            p.cubicTo (0.0f, -0.84f, 0.2f, -1.0f, 0.44f, -1.0f);
            p.cubicTo (0.7f, -1.0f, wide, -0.84f, wide, -0.54f);
        }
        p.lineTo (wide, 0.0f);
        p.lineTo (wide - stem, 0.0f);
        p.lineTo (wide - stem, -0.5f);
        p.cubicTo (wide - stem, -0.64f, stem, -0.64f, stem, -0.5f);
        p.lineTo (stem, 0.0f);
        p.closeSubPath();
    };
    p.setUsingNonZeroWinding (false);
    switch (letter)
    {
        case 'o': circle (0.51f, 0.5f, 0.51f); circle (0.51f, 0.5f, 0.14f); return round;
        case 'a': // a bowl whose lower right corner is filled out to a stem, with a slit up into the eye
            p.startNewSubPath (0.6f, 0.0f);
            p.lineTo (0.6f, -0.385f);
            p.cubicTo (0.7f, -0.44f, 0.68f, -0.64f, 0.51f, -0.64f);
            p.cubicTo (0.32f, -0.64f, 0.32f, -0.36f, 0.51f, -0.36f);
            p.lineTo (0.585f, -0.375f);
            p.lineTo (0.585f, 0.0f);
            p.cubicTo (0.24f, 0.06f, 0.0f, -0.2f, 0.0f, -0.5f);
            p.cubicTo (0.0f, -0.8f, 0.22f, -1.01f, 0.51f, -1.01f);
            p.cubicTo (0.8f, -1.01f, round, -0.8f, round, -0.5f);
            p.lineTo (round, 0.0f);
            p.closeSubPath();
            return round;
        case 'n': arch (1.0f); return wide;
        case 'h': arch (tall); return wide;
        case 'l': bar (0.0f, tall); return stem;
        case 'i': bar (0.0f, 0.97f); circle (stem * 0.5f, 1.22f, 0.185f); return stem;
        case 't':
            p.startNewSubPath (0.0f, -tall);
            p.lineTo (stem, -tall);
            p.lineTo (stem, -0.97f);
            p.lineTo (0.54f, -0.97f);
            p.lineTo (0.54f, -0.58f);
            p.lineTo (stem, -0.58f);
            p.quadraticTo (stem, -0.38f, 0.54f, -0.38f);
            p.lineTo (0.54f, 0.0f);
            p.cubicTo (0.2f, 0.0f, 0.0f, -0.2f, 0.0f, -0.5f);
            p.closeSubPath();
            return 0.54f;
        case 's': // one stroke, leaning like a bolt
            p.startNewSubPath (0.72f, -0.98f);
            p.lineTo (0.72f, -0.6f);
            p.cubicTo (0.56f, -0.62f, 0.56f, -0.5f, 0.55f, -0.4f);
            p.cubicTo (0.53f, -0.12f, 0.3f, 0.01f, 0.0f, 0.02f);
            p.lineTo (0.0f, -0.37f);
            p.cubicTo (0.15f, -0.38f, 0.16f, -0.46f, 0.17f, -0.58f);
            p.cubicTo (0.2f, -0.86f, 0.42f, -0.97f, 0.72f, -0.98f);
            p.closeSubPath();
            return 0.74f;
        case 'c':
            p.startNewSubPath (0.66f, -0.44f);
            p.cubicTo (0.6f, -0.34f, 0.37f, -0.32f, 0.37f, -0.5f);
            p.cubicTo (0.37f, -0.68f, 0.6f, -0.68f, 0.65f, -0.57f);
            p.lineTo (1.01f, -0.6f);
            p.cubicTo (0.96f, -0.84f, 0.76f, -1.01f, 0.51f, -1.01f);
            p.cubicTo (0.22f, -1.01f, 0.0f, -0.79f, 0.0f, -0.5f);
            p.cubicTo (0.0f, -0.21f, 0.22f, 0.01f, 0.51f, 0.01f);
            p.cubicTo (0.78f, 0.01f, 0.99f, -0.19f, 1.02f, -0.46f);
            p.closeSubPath();
            return round;
        default: return 0.4f;
    }
}

/** A word in it, `size` = the x-height, stretched to `width` if that's given. */
static juce::Path dbaWord (const juce::String& word, Pt baseline, float size, float width = 0.0f)
{
    juce::Path all;
    auto x = 0.0f;
    for (auto letter : word)
    {
        juce::Path one;
        const auto w = dbaLetter (letter, one);
        all.addPath (one, juce::AffineTransform::translation (x, 0.0f));
        x += w + 0.165f;
    }
    all.setUsingNonZeroWinding (false);
    return [&] { all.applyTransform (juce::AffineTransform::scale (width > 0.0f ? width / (x - 0.165f) : size, size).translated (baseline)); return all; }();
}

/** White box, grey print: the big fluted FEEDBACK knob in its cog of a scale, the ACTIVE BOOST's toggles and little knobs
    in their frame, a burst of rays and splinters round the stomp switch, the jacks' names down the side. */
static PanelDesign totalSonicAnnihilation()
{
    static const juce::Colour grey (0xff939598), white (0xfff6f6f4);
    static const juce::String face = "Helvetica Neue";
    PanelDesign d;
    d.width = 236;
    d.height = 438;
    d.at = { { 163, 80 },     // Feedback
             { 141, 185 },    // Phase
             { 194, 185 },    // Active Boost
             { 141, 239 },    // Gain
             { 194, 239 } };  // Limit
    d.bypassAt = { 175, 333 };
    d.ledAt = Pt (114, 332);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyles = { PanelDesign::KnobStyle::moog, PanelDesign::KnobStyle::davies, PanelDesign::KnobStyle::davies, PanelDesign::KnobStyle::davies, PanelDesign::KnobStyle::davies };
    d.knobDiameters = { 96.0f, 0.0f, 0.0f, 27.0f, 27.0f };
    d.switchText = juce::Colours::transparentBlack;
    d.switchSleeve = juce::Colour (0xfffbfbfa);
    d.switchSize = { 40.0f, 50.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = juce::Colour (0xff77797d);
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setColour (white);
        g.fillRect (body);
        const auto poly = [] (juce::Path& p, std::initializer_list<Pt> points)
        {
            bool first = true;
            for (auto q : points)
            {
                if (first) p.startNewSubPath (q); else p.lineTo (q);
                first = false;
            }
            p.closeSubPath();
        };

        // the burst: everything flies out from behind the stomp switch, up and to the left
        static const auto [burst, cuts] = [&poly]
        {
            juce::Path in, out;
            // stripes across the top left corner, past the jacks' names
            poly (in, { { 8, 43 }, { 12, 43 }, { 23, 70 }, { 15.5f, 70 }, { 8, 53 } });
            poly (in, { { 24, 43 }, { 32, 43 }, { 70, 148 }, { 66, 152 }, { 40.5f, 84 }, { 41, 74 }, { 35, 70 } });
            poly (in, { { 33, 109 }, { 38.5f, 106 }, { 60.5f, 158 }, { 57, 162 } });
            poly (in, { { 25, 115 }, { 32, 129 }, { 25, 121 } });
            poly (in, { { 36, 137 }, { 55, 175 }, { 61, 188 }, { 55, 192 }, { 45.5f, 174 }, { 37.5f, 159 } });
            poly (in, { { 38.5f, 172 }, { 51.5f, 195 }, { 45.5f, 200 }, { 35, 181 } });
            poly (in, { { 25, 182 }, { 43, 209 }, { 27.5f, 195 }, { 25, 192 } });
            poly (in, { { 66, 110 }, { 75, 110 }, { 82.5f, 136 }, { 76.5f, 142 } });
            // the big splinter, and how it breaks up towards the switch
            poly (in, { { 86, 132 }, { 113, 189 }, { 113, 273 }, { 226, 273 }, { 226, 290 }, { 215, 318 }, { 200, 330 }, { 155, 330 }, { 92, 270 },
                        { 82, 258 }, { 64, 239 }, { 73, 244 }, { 66, 230 }, { 61, 225 }, { 44.5f, 200 }, { 61, 188 }, { 66, 184 }, { 62, 173 }, { 51.5f, 167 } });
            poly (out, { { 90, 191 }, { 104, 200 }, { 106, 235 }, { 94.5f, 209 }, { 94, 203 } });
            poly (out, { { 75, 229 }, { 84, 239 }, { 92, 253.5f }, { 88, 251 } });
            poly (out, { { 97, 252 }, { 105, 260.5f }, { 97.5f, 256.5f } });
            poly (out, { { 92.5f, 270 }, { 137.5f, 316.5f }, { 124, 284 }, { 160, 322 }, { 135, 330 }, { 94.5f, 302 } });
            poly (out, { { 129, 274.5f }, { 152, 274.5f }, { 159, 290 } });
            poly (out, { { 167, 274.5f }, { 196, 274.5f }, { 175.5f, 299 }, { 172.5f, 297 } });
            poly (out, { { 159, 290 }, { 172.5f, 297 }, { 173.5f, 301 }, { 169, 307 }, { 166, 306 } });
            poly (out, { { 202, 274.5f }, { 210, 274.5f }, { 206.5f, 281.5f } });
            poly (out, { { 206.5f, 281.5f }, { 219, 302 }, { 222.5f, 307.5f }, { 207, 315.5f }, { 193.5f, 308.5f } });
            poly (out, { { 207, 315.5f }, { 219, 321.5f }, { 201, 324 }, { 198.5f, 319.5f } });
            // lower right: slabs behind the switch
            poly (in, { { 98, 365 }, { 154, 352 }, { 200, 342 }, { 227.5f, 336 }, { 227.5f, 361 }, { 204, 364 }, { 204, 380 }, { 164, 380 }, { 163, 376 },
                        { 136, 376 }, { 142, 367.5f }, { 99, 368 } });
            poly (in, { { 201, 325 }, { 227.5f, 321 }, { 227.5f, 331 }, { 204, 332 } });
            for (int i = 0; i < 4; ++i)
            {
                const auto y = 333.5f + 2.6f * (float) i;
                poly (in, { { 206, y }, { 227.5f, y - 3.2f }, { 227.5f, y - 2.0f }, { 206.5f, y + 1.2f } });
                poly (out, { { 190, 367.0f + 3.4f * (float) i }, { 204, 366.0f + 3.4f * (float) i }, { 204, 367.2f + 3.4f * (float) i }, { 190, 368.8f + 3.4f * (float) i } });
            }
            // rays from the left edge in to the lamp
            const Pt lamp (114, 332);
            for (auto [x1, y1, x2, y2] : { std::tuple { 25.0f, 236.5f, 33.0f, 235.5f }, { 38.5f, 235.0f, 46.5f, 234.0f }, { 54.0f, 233.0f, 58.5f, 232.5f }, { 65.5f, 246.0f, 72.0f, 252.0f },
                                           { 32.0f, 255.0f, 32.5f, 262.0f }, { 33.0f, 271.5f, 33.0f, 280.5f }, { 33.0f, 286.0f, 33.5f, 294.0f }, { 33.5f, 302.0f, 33.5f, 306.5f } })
                poly (in, { { x1, y1 }, { x2, y2 }, lamp.translated (4, -8), lamp.translated (-6, 2) });
            poly (in, { { 25, 249 }, { 34, 256.5f }, { 25, 256.5f } });
            poly (in, { { 25, 310 }, { 36, 315.5f }, { 25, 315.5f } });
            // and finer ones all the way round it
            for (int i = 0; i < 25; ++i)
            {
                const auto a = juce::degreesToRadians (188.0f + 7.0f * (float) i), half = juce::degreesToRadians (1.9f - 0.03f * (float) i);
                const auto reach = i < 14 ? 40.0f - 0.4f * (float) i : 34.0f - 0.9f * (float) (i - 14);
                if (i < 13 || i > 17)
                    poly (in, { lamp, lamp.getPointOnCircumference (reach, a - half), lamp.getPointOnCircumference (reach, a + half) });
            }
            for (int i = 0; i < 13; ++i)
            {
                const auto a = juce::degreesToRadians (-6.0f + 7.5f * (float) i), half = juce::degreesToRadians (1.6f);
                poly (in, { lamp, lamp.getPointOnCircumference (38.0f, a - half), lamp.getPointOnCircumference (38.0f, a + half) });
            }
            return std::pair { in, out };
        }();
        g.setColour (grey);
        g.fillPath (burst);
        g.setColour (white);
        g.fillPath (cuts);
        g.fillRect (Rect (8.0f, 319.0f, 82.0f, 60.0f)); // room for the name
        g.fillEllipse (Rect (35.0f, 35.0f).withCentre ({ 114, 332 }));
        g.setColour (grey);
        g.drawEllipse (Rect (35.0f, 35.0f).withCentre ({ 114, 332 }), 2.0f);

        // the supply: a block of lines and the polarity sign
        for (int i = 0; i < 7; ++i)
            g.fillRect (8.0f + 2.6f * (float) i, 7.0f, 1.6f, 34.0f);
        print (g, "9V", font (face, 12.0f), grey, { 40, 5, 32, 14 });
        g.fillRect (47.0f, 28.8f, 20.0f, 1.6f);
        for (float x : { 41.0f, 56.0f, 71.0f })
        {
            const auto ring = Rect (9.6f, 9.6f).withCentre ({ x, 29.6f });
            g.setColour (white);
            g.fillEllipse (ring);
            g.setColour (grey);
            g.drawEllipse (ring, 1.5f);
            if (x == 56.0f)
                g.fillEllipse (ring.reduced (2.6f));
            else
                g.fillRect (Rect (4.4f, 1.3f).withCentre ({ x, 29.6f }));
            if (x > 60.0f)
                g.fillRect (Rect (1.3f, 4.4f).withCentre ({ x, 29.6f }));
        }

        // the jacks, down the left side
        for (auto [name, note, y] : { std::tuple { "INPUT", "", 89.0f }, { "OUTPUT", "(power)", 152.0f }, { "SEND", "(to fx)", 216.0f }, { "RECEIVE", "(from fx)", 283.0f } })
        {
            const auto length = (float) juce::String (name).length() * 7.6f + 8.0f;
            g.setColour (white);
            g.fillRect (Rect (6.0f, y - length * 0.5f, 13.0f, length));
            if (juce::String (note).isNotEmpty())
                g.fillRoundedRectangle (Rect (6.0f, y - length * 0.5f, 26.0f, length), 4.0f);
            printRotated (g, name, font (face, 12.5f), grey, Rect (80, 14).withCentre ({ 12.5f, y }), 90.0f);
            printRotated (g, note, font (face, 10.5f), grey, Rect (70, 12).withCentre ({ 25.0f, y }), 90.0f);
        }
        juce::Path arrow;
        arrow.addTriangle (22, 82, 22, 96, 32, 89);
        g.setColour (grey);
        g.fillPath (arrow);

        // round the big knob: the scale up to 80, and past it a cog that has lost count
        const Pt knob (163, 80);
        g.fillEllipse (Rect (105, 105).withCentre (knob));
        juce::Path cog;
        const float teeth[] { -31, 0, 6, 25, 31, 41, 45, 75, 81, 95, 101, 112, 116, 146 };
        cog.startNewSubPath (knob.getPointOnCircumference (50.0f, juce::degreesToRadians (teeth[0])));
        for (int i = 0; i + 1 < (int) std::size (teeth); i += 1)
            for (auto deg = teeth[i]; deg <= teeth[i + 1]; deg += 1.0f)
                cog.lineTo (knob.getPointOnCircumference (i % 2 == 0 ? 64.5f : 61.0f, juce::degreesToRadians (deg)));
        cog.lineTo (knob.getPointOnCircumference (50.0f, juce::degreesToRadians (146.0f)));
        cog.closeSubPath();
        g.fillPath (cog);
        juce::Path arc;
        arc.addCentredArc (knob.x, knob.y, 71.5f, 71.5f, 0.0f, juce::degreesToRadians (-125.0f), juce::degreesToRadians (-37.0f), true);
        g.strokePath (arc, juce::PathStrokeType (2.6f));
        const auto end = juce::degreesToRadians (-29.0f);
        juce::Path head;
        head.addTriangle (knob.getPointOnCircumference (71.5f, end), knob.getPointOnCircumference (76.0f, end - 0.12f), knob.getPointOnCircumference (66.5f, end - 0.12f));
        g.fillPath (head);
        const auto round = [&g, &knob] (const juce::String& text, float radius, float deg, float size, bool bold)
        {
            const auto at = knob.getPointOnCircumference (radius, juce::degreesToRadians (deg));
            printRotated (g, text, font (face, size, bold), grey, Rect (24, 14).withCentre (at), deg);
        };
        for (auto [text, deg] : { std::pair { "0", -146.0f }, { "10", -126.0f }, { "20", -99.0f }, { "40", -73.0f }, { "80", -47.0f } })
            round (text, 60.5f, deg, 12.0f, true);
        const juce::String word ("FEEDBACK");
        for (int i = 0; i < word.length(); ++i)
            round (word.substring (i, i + 1), 82.0f, -104.5f + 6.2f * (float) i, 12.0f, true);

        // the active boost's frame: a peak over PHASE, a keyhole round ON
        juce::Path frame;
        const Rect box (113, 161, 111, 113);
        frame.startNewSubPath (box.getX(), box.getY() + 5.0f);
        frame.quadraticTo (box.getX(), box.getY(), box.getX() + 5.0f, box.getY());
        frame.lineTo (124, 161);
        frame.quadraticTo (127, 161, 129, 158);
        frame.lineTo (138.5f, 146);
        frame.quadraticTo (141, 143.5f, 143.5f, 146);
        frame.lineTo (153, 158);
        frame.quadraticTo (155, 161, 158, 161);
        frame.lineTo (185, 161);
        frame.addCentredArc (194, 184, 25.0f, 25.0f, 0.0f, juce::degreesToRadians (-22.0f), juce::degreesToRadians (-338.0f));
        frame.lineTo (203, 161);
        frame.lineTo (box.getRight() - 5.0f, box.getY());
        frame.quadraticTo (box.getRight(), box.getY(), box.getRight(), box.getY() + 5.0f);
        frame.lineTo (box.getRight(), box.getBottom() - 5.0f);
        frame.quadraticTo (box.getRight(), box.getBottom(), box.getRight() - 5.0f, box.getBottom());
        frame.lineTo (box.getX() + 5.0f, box.getBottom());
        frame.quadraticTo (box.getX(), box.getBottom(), box.getX(), box.getBottom() - 5.0f);
        frame.closeSubPath();
        g.setColour (white);
        g.fillRoundedRectangle (box, 5.0f);
        juce::Path peak;
        peak.addTriangle (126, 162, 141, 143, 156, 162);
        g.fillPath (peak);
        g.setColour (grey);
        g.strokePath (frame, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved));
        g.fillRect (Rect (101.0f, 185.0f, 11.5f, 88.0f));
        printRotated (g, "ACTIVE BOOST", font (face, 11.0f), white, Rect (88, 13).withCentre ({ 107.0f, 229.0f }), -90.0f);

        const auto label = [&g] (const juce::String& text, Pt at, float size = 12.0f) { print (g, text, font (face, size), juce::Colour (0xff77797d), Rect (60, 14).withCentre (at)); };
        label (juce::String::fromUTF8 ("\xc3\x98"), { 141, 155 }, 10.5f);
        label ("ON", { 194, 151 });
        label ("PHASE", { 141, 214 });
        label ("GAIN", { 141, 264 });
        label ("LIMIT", { 194, 264 });
        for (float x : { 141.0f, 194.0f })
            for (int i = 0; i < 11; ++i)
            {
                const auto a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
                g.setColour (grey);
                g.drawLine ({ Pt (x, 239).getPointOnCircumference (14.0f, a), Pt (x, 239).getPointOnCircumference (i % 5 == 0 ? 17.5f : 16.5f, a) }, 1.6f);
            }

        // the name
        static const auto name = []
        {
            juce::Path p;
            p.addPath (dbaWord ("total", { 11, 345 }, 18.0f, 73.0f));
            p.addPath (dbaWord ("sonic", { 10.5f, 374 }, 18.0f, 81.0f));
            p.addPath (dbaWord ("annihilation", { 11, 404 }, 18.0f, 190.0f));
            p.setUsingNonZeroWinding (false);
            return p;
        }();
        g.setColour (white);
        g.fillRect (Rect (8.0f, 380.5f, 222.0f, 52.0f));
        g.fillRect (Rect (204.5f, 366.0f, 26.0f, 40.0f));
        g.setColour (grey);
        g.fillPath (name);
        static const auto two = letteringPath ("2", "Impact", { 218, 387.5f }, 32.0f, 0.0f, 0.0f, 18.5f);
        g.strokePath (two, juce::PathStrokeType (1.5f));
        static const auto maker = letteringPath ("DEATH BY AUDIO", "Impact", { 119, 420.5f }, 18.0f, 0.3f, 0.0f, 216.0f);
        g.strokePath (maker, juce::PathStrokeType (1.2f));
    };
    return d;
}
