// Death By Audio Fuzz War and Absolute Destruction, traced from the photos in Death By Audio's manuals (2026-12-26).
// Included by PedalPanels.cpp inside its anonymous namespace, after DBAPanel.inc.

/** Adds a closed shape. */
static void dbaShape (juce::Path& p, std::initializer_list<Pt> points)
{
    bool first = true;
    for (auto q : points)
    {
        if (first) p.startNewSubPath (q); else p.lineTo (q);
        first = false;
    }
    p.closeSubPath();
}

/** From a photo's pixels to the panel's. */
static juce::Path dbaTraced (juce::Path p, Pt corner, float scale)
{
    p.applyTransform (juce::AffineTransform::translation (-corner.x, -corner.y).scaled (scale));
    return p;
}

/** Letters without their holes, as a stencil leaves them. */
static juce::Path dbaSolid (const juce::Path& p)
{
    std::vector<juce::Path> parts;
    for (juce::Path::Iterator i (p); i.next();)
    {
        using I = juce::Path::Iterator;
        if (i.elementType == I::startNewSubPath)
        {
            parts.emplace_back();
            parts.back().startNewSubPath (i.x1, i.y1);
        }
        else if (parts.empty()) continue;
        else if (i.elementType == I::lineTo) parts.back().lineTo (i.x1, i.y1);
        else if (i.elementType == I::quadraticTo) parts.back().quadraticTo (i.x1, i.y1, i.x2, i.y2);
        else if (i.elementType == I::cubicTo) parts.back().cubicTo (i.x1, i.y1, i.x2, i.y2, i.x3, i.y3);
        else if (i.elementType == I::closePath) parts.back().closeSubPath();
    }
    juce::Path out;
    for (size_t a = 0; a < parts.size(); ++a)
    {
        bool inside = false;
        for (size_t b = 0; b < parts.size(); ++b)
            inside = inside || (a != b && parts[b].getBounds().expanded (-0.01f).contains (parts[a].getBounds()));
        if (! inside)
            out.addPath (parts[a]);
    }
    return out;
}

/** Paint sprayed through a stencil: the shape, a soft edge, and the specks that fell beside it. */
struct DbaSpray
{
    juce::Path shape, specks;

    DbaSpray (const juce::Path& p, int seed, float reach = 5.0f, float every = 1.6f) : shape (p)
    {
        juce::Random random (seed);
        for (juce::PathFlatteningIterator i (p); i.next();)
        {
            const Pt a (i.x1, i.y1), b (i.x2, i.y2);
            const auto length = a.getDistanceFrom (b);
            for (auto along = random.nextFloat() * every; along < length; along += every * (0.4f + 1.2f * random.nextFloat()))
            {
                const auto away = reach * std::pow (random.nextFloat(), 2.4f), angle = random.nextFloat() * juce::MathConstants<float>::twoPi;
                const auto r = 0.25f + 0.35f * random.nextFloat();
                specks.addEllipse (Rect (2.0f * r, 2.0f * r).withCentre ((a + (b - a) * (along / length)).getPointOnCircumference (away, angle)));
            }
        }
    }

    void paint (juce::Graphics& g, juce::Colour c) const
    {
        for (auto [width, alpha] : { std::pair { 3.4f, 0.10f }, { 2.0f, 0.18f }, { 0.9f, 0.35f } })
        {
            g.setColour (c.withMultipliedAlpha (alpha));
            g.strokePath (shape, juce::PathStrokeType (width, juce::PathStrokeType::curved));
        }
        g.setColour (c);
        g.fillPath (shape);
        g.setColour (c.withMultipliedAlpha (0.75f));
        g.fillPath (specks);
    }
};

/** Bare brushed aluminium, white and black paint sprayed through stencils: a triangle over FUZZ, a wedge under VOLUME, a
    sun behind TONE, an explosion round the stomp switch. The VERSION toggle in the black isn't on the real one. */
static PanelDesign fuzzWar()
{
    static const juce::Colour black (0xff121213), white (0xfff3f6f8);
    PanelDesign d;
    d.width = 336;
    d.height = 406;
    d.at = { { 170, 50.5f },     // Volume
             { 83.5f, 118 },     // Fuzz
             { 253.5f, 117.5f }, // Tone
             { 52, 299 } };      // Version
    d.bypassAt = { 169, 311 };
    d.ledAt = Pt (240, 312);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::wideTop;
    d.knobStyles = { PanelDesign::KnobStyle::moog, PanelDesign::KnobStyle::wideTop, PanelDesign::KnobStyle::wideTop };
    d.knobDiameters = { 57.0f, 94.0f, 94.0f };
    d.switchText = juce::Colour (0xffe9ecee);
    d.switchSize = { 84.0f, 50.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = juce::Colour (0xff101011);
    d.art = [] (juce::Graphics& g, Rect body)
    {
        constexpr float s = 0.3111f;
        const Pt corner (17.0f, 38.0f);
        // the bare box, brushed from top to bottom
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe2e3e3), 0.0f, 0.0f, juce::Colour (0xffc9cacb), body.getWidth(), body.getHeight(), false));
        g.fillRect (body);
        juce::Random random (11);
        for (float x = 0.0f; x < body.getRight(); x += 1.3f)
        {
            g.setColour ((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.015f + 0.05f * random.nextFloat()));
            g.fillRect (x, 0.0f, 0.4f + random.nextFloat(), body.getBottom());
        }

        // white: the big field, cut by the sun's rays, and the maker's plate
        static const DbaSpray field = [&]
        {
            juce::Path p;
            dbaShape (p, { { 70, 88 }, { 785, 88 }, { 800, 208 }, { 770, 206 }, { 700, 244 }, { 655, 320 }, { 640, 420 }, { 660, 500 }, { 700, 548 }, { 768, 578 }, { 800, 560 },
                           { 880, 560 }, { 930, 602 }, { 960, 646 }, { 1048, 618 }, { 1046, 704 }, { 58, 704 }, { 55, 102 } });
            dbaShape (p, { { 848, 92 }, { 985, 92 }, { 918, 196 }, { 862, 188 } });
            dbaShape (p, { { 1056, 112 }, { 1056, 246 }, { 1008, 214 }, { 975, 202 } });
            return DbaSpray (dbaTraced (p, corner, s), 1, 3.0f, 2.5f);
        }();
        static const DbaSpray plate = [&]
        {
            juce::Path p;
            dbaShape (p, { { 160, 1186 }, { 450, 1186 }, { 462, 1179 }, { 660, 1179 }, { 674, 1190 }, { 912, 1192 }, { 905, 1300 }, { 176, 1300 } });
            return DbaSpray (dbaTraced (p, corner, s), 2, 3.0f, 2.5f);
        }();
        field.paint (g, white);
        plate.paint (g, white);

        // black: the triangle, the wedge, the sun
        static const DbaSpray marks = [&]
        {
            juce::Path p;
            dbaShape (p, { { 290, 98 }, { 366, 231 }, { 205, 231 } });
            dbaShape (p, { { 508, 345 }, { 613, 312 }, { 613, 347 } });
            const Pt sun (832, 416);
            auto wedge = [&] (float from, float to, float outer, float outer2)
            {
                auto edge = [&] (float r, float deg) { return sun.getPointOnCircumference (r, juce::degreesToRadians (deg)); };
                dbaShape (p, { edge (150, from), edge (outer, from), edge (0.5f * (outer + outer2) + 4.0f, 0.5f * (from + to)), edge (outer2, to), edge (150, to) });
            };
            wedge (-28, -7, 210, 222);
            wedge (5, 25, 226, 236);
            wedge (31, 51, 246, 268);
            wedge (61, 88, 262, 238);
            wedge (95, 119, 240, 262);
            wedge (126, 147, 262, 262);
            wedge (-51, -35, 196, 198);
            wedge (-79, -61, 186, 190);
            wedge (-104, -88, 180, 184);
            dbaShape (p, { { 675, 458 }, { 690, 500 }, { 668, 484 } });
            return DbaSpray (dbaTraced (p, corner, s), 3);
        }();
        // the metal shows round the sun's left side
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.3f), 205.0f, 90.0f, juce::Colours::transparentBlack, 216.0f, 160.0f, true));
        g.fillEllipse (Rect (121.0f, 121.0f).withCentre ({ 253.5f, 117.5f }));
        marks.paint (g, black);

        // the lower half: everything black but the explosion and its rays
        static const DbaSpray blast = [&]
        {
            juce::Path p;
            dbaShape (p, { { 48, 846 }, { 496, 848 }, { 510, 928 }, { 453, 915 }, { 459, 958 }, { 336, 943 }, { 401, 1040 }, { 311, 1117 }, { 482, 1132 }, { 443, 1166 }, { 158, 1168 }, { 171, 1301 }, { 44, 1304 } });
            dbaShape (p, { { 540, 849 }, { 757, 850 }, { 630, 946 }, { 636, 917 }, { 609, 926 }, { 599, 902 }, { 582, 912 }, { 571, 898 }, { 562, 914 }, { 553, 904 } });
            dbaShape (p, { { 841, 848 }, { 1074, 848 }, { 1074, 905 }, { 948, 939 }, { 957, 892 }, { 858, 937 }, { 852, 950 }, { 747, 957 } });
            dbaShape (p, { { 1074, 949 }, { 1077, 1303 }, { 938, 1297 }, { 952, 1166 }, { 706, 1162 }, { 690, 1131 }, { 721, 1092 }, { 801, 1127 }, { 808, 1108 }, { 938, 1126 }, { 914, 1072 }, { 972, 1061 },
                           { 871, 1021 }, { 940, 985 } });
            return DbaSpray (dbaTraced (p, corner, s), 4, 7.0f, 1.2f);
        }();
        blast.paint (g, black);

        // the words, cut from card: some letters have bridges
        static const DbaSpray words = []
        {
            juce::Path p;
            p.addPath (letteringPath ("FUZZ", "Arial", { 90.5f, 230.5f }, 30.5f, 0.12f, 0.0f, 156.0f));
            p.addPath (letteringPath ("WAR", "Arial", { 260.0f, 230.5f }, 30.5f, 0.08f, 0.0f, 132.0f));
            p.addPath (letteringPath ("FUZZ", "Impact", { 84.5f, 189.0f }, 20.0f, 0.13f, 0.0f, 59.0f));
            p.addPath (letteringPath ("TONE", "Impact", { 252.5f, 189.0f }, 20.0f, 0.13f, 0.0f, 66.0f));
            return DbaSpray (p, 5, 2.2f, 1.8f);
        }();
        words.paint (g, black);
        static const DbaSpray maker (dbaSolid (letteringPath ("DEATH BY AUDIO", "Impact", { 167.5f, 373.0f }, 24.0f, 0.08f, 0.0f, 223.0f)), 6, 2.0f, 1.8f);
        maker.paint (g, black);
        g.setColour (juce::Colour (0xffd6d7d8));
        for (auto [x, y, w, h, deg] : { std::tuple { 262.5f, 233.0f, 1.8f, 34.0f, 22.0f }, { 303.0f, 230.0f, 1.8f, 33.0f, 0.0f } }) // A, R
        {
            juce::Path bridge;
            bridge.addRectangle (Rect (w, h).withCentre ({ x, y }));
            g.fillPath (bridge, juce::AffineTransform::rotation (juce::degreesToRadians (deg), x, y));
        }
        g.setColour (white);
        for (auto [x, y, h] : { std::tuple { 243.7f, 181.5f, 7.0f }, { 243.7f, 196.5f, 7.0f }, { 65.6f, 373.0f, 13.0f }, { 260.3f, 373.0f, 13.0f }, { 242.8f, 373.0f, 13.0f }, { 105.2f, 380.5f, 8.0f }, { 205.5f, 380.5f, 8.0f }, { 151.0f, 368.5f, 5.5f }, { 151.0f, 378.5f, 5.5f } })
            g.fillRect (Rect (1.5f, h).withCentre ({ x, y }));

        print (g, "VERSION", font ("Helvetica Neue", 10.5f), juce::Colour (0xffd9dcde), { 17, 256, 70, 13 });
        // the lamp's chrome bezel
        const Rect bezel = Rect (24.0f, 24.0f).withCentre ({ 240, 312 });
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f1f2), bezel.getX(), bezel.getY(), juce::Colour (0xff77797c), bezel.getRight(), bezel.getBottom(), false));
        g.fillEllipse (bezel);
        g.setColour (juce::Colour (0xff3c0a0c));
        g.fillEllipse (bezel.reduced (4.5f));
    };
    return d;
}

/** Grey box, black print: the red volume knob in its dial with the arrow to the output, two slide pots with red and black
    bars between them trading places, the name with one red letter, and black drips running down into the ground. */
static PanelDesign absoluteDestruction()
{
    static const juce::Colour grey (0xffb0acaa), black (0xff0b0b0c), red (0xffc9202c);
    PanelDesign d;
    d.width = 236;
    d.height = 444;
    d.at = { { 117.5f, 80 },      // Volume
             { 118.4f, 169.5f },  // Overload
             { 118.4f, 216.5f } }; // Gain
    d.bypassAt = { 119, 324 };
    d.ledAt = Pt (190, 323.5f);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyles = { PanelDesign::KnobStyle::mantic, PanelDesign::KnobStyle::faderAcross, PanelDesign::KnobStyle::faderAcross };
    d.knobDiameters = { 60.0f, 19.0f, 19.0f };
    d.pointerColours = { juce::Colour (0xffd3202b), juce::Colour (0xffe8262f), juce::Colour (0xfff6f5f1) };
    d.faderTravel = 156.0f;
    d.backwards = { 1 }; // further left = more
    d.printKnobLabels = false;
    d.labelColour = black;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb9b5b3), 0.0f, 0.0f, juce::Colour (0xffa39f9d), body.getWidth(), body.getHeight(), false));
        g.fillRect (body);

        // the black field at the top, and everything that runs down from it
        static const juce::Path ink = []
        {
            juce::Path p;
            dbaShape (p, { { 57, 612 }, { 72, 612 }, { 72, 1300 }, { 78, 1555 }, { 101, 1550 }, { 92, 1400 }, { 87, 1100 }, { 88, 612 }, { 104, 612 }, { 104, 1180 }, { 122, 1528 }, { 132, 1528 }, { 128, 1200 }, { 128, 1020 },
                           { 159, 1020 }, { 160, 1300 }, { 166, 1585 }, { 230, 1587 }, { 230, 1448 }, { 286, 1446 }, { 285, 1552 }, { 299, 1550 }, { 302, 1400 }, { 298, 1238 }, { 318, 1238 }, { 320, 1400 }, { 326, 1526 },
                           { 344, 1530 }, { 347, 1210 }, { 366, 1210 }, { 365, 1440 }, { 374, 1518 }, { 393, 1514 }, { 390, 1216 }, { 406, 1216 }, { 409, 1420 }, { 419, 1576 }, { 450, 1574 }, { 448, 1380 }, { 474, 1380 },
                           { 480, 1596 }, { 508, 1594 }, { 498, 1400 }, { 512, 1400 }, { 532, 1586 }, { 582, 1586 }, { 578, 1220 }, { 610, 1220 }, { 620, 1450 }, { 634, 1586 }, { 670, 1584 }, { 660, 1460 }, { 683, 1458 },
                           { 692, 1594 }, { 718, 1596 }, { 712, 1390 }, { 708, 1218 }, { 726, 1218 }, { 732, 1420 }, { 742, 1600 }, { 766, 1600 }, { 762, 1372 }, { 792, 1372 }, { 798, 1530 }, { 816, 1530 }, { 824, 1250 },
                           { 867, 1246 }, { 864, 1670 }, { 852, 1696 }, { 708, 1696 }, { 706, 1652 }, { 662, 1622 }, { 596, 1620 }, { 582, 1628 }, { 520, 1630 }, { 456, 1618 }, { 312, 1620 }, { 304, 1632 }, { 288, 1622 }, { 252, 1620 },
                           { 238, 1632 }, { 202, 1636 }, { 200, 1696 }, { 70, 1696 }, { 54, 1674 }, { 54, 1300 } });
            p = dbaTraced (p, { 16.0f, 82.0f }, 0.2631f);
            p.addRoundedRectangle (11.0f, 15.8f, 216.0f, 124.4f, 5.0f, 5.0f, true, true, false, false);
            return p;
        }();
        g.setColour (black);
        g.fillPath (ink);

        // the dial
        const Pt knob (117.5f, 80);
        g.setColour (grey);
        g.drawEllipse (Rect (103.0f, 103.0f).withCentre (knob), 1.5f);
        for (int i = -15; i <= 15; ++i)
        {
            const auto a = juce::degreesToRadians (10.0f * (float) i);
            const bool big = i % 5 == 0;
            g.drawLine ({ knob.getPointOnCircumference (big ? 36.0f : 36.5f, a), knob.getPointOnCircumference (big ? 43.5f : 38.8f, a) }, big ? 2.2f : 1.9f);
        }
        juce::Path arrow; // the way out
        dbaShape (arrow, { { 270, 364 }, { 225, 364 }, { 231, 240 }, { 263, 240 }, { 220, 162 }, { 158, 238 }, { 195, 238 }, { 179, 411 }, { 276, 411 } });
        g.fillPath (dbaTraced (arrow, { 16.0f, 82.0f }, 0.2631f));
        const auto heavy = font ("Arial Black", 14.5f, false);
        print (g, "IN", heavy, grey, { 172, 20, 28, 18 });

        // the slide pots
        g.setColour (black);
        for (float y : { 169.5f, 216.5f })
        {
            g.fillRoundedRectangle (Rect (180.0f, 15.0f).withCentre ({ 118.4f, y }), 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawLine (31.0f, y + 7.9f, 206.0f, y + 7.9f, 0.7f);
            g.setColour (black);
        }
        g.setColour (red);
        g.fillPath (letteringPath ("OVERLOAD", "Arial Black", { 159.0f, 150.0f }, 11.0f, 0.0f, 0.0f, 95.0f));
        g.fillRect (Rect (38.0f, 147.0f, 70.0f, 6.0f));
        juce::Path head;
        head.addTriangle (29.0f, 150.0f, 40.0f, 144.0f, 40.0f, 156.0f);
        g.fillPath (head);
        for (int i = 0; i < 24; ++i)
        {
            const auto x = 36.4f + 6.85f * (float) i, t = (float) i / 23.0f;
            const auto up = 20.5f * juce::jlimit (0.1f, 1.0f, 1.32f - 2.3f * t), down = 20.5f * juce::jlimit (0.16f, 1.0f, 0.12f + 1.1f * t);
            g.setColour (red);
            g.fillRect (x, 181.0f, 2.9f, up);
            g.setColour (black);
            g.fillRect (x + 4.0f, 204.0f - down, 2.4f, down);
        }
        g.fillPath (letteringPath ("GAIN", "Arial Black", { 49.0f, 236.0f }, 10.8f, 0.0f, 0.0f, 43.5f));
        g.fillRect (Rect (74.0f, 233.4f, 20.0f, 5.2f));
        head.clear();
        head.addTriangle (101.5f, 236.0f, 92.5f, 230.4f, 92.5f, 241.6f);
        g.fillPath (head);

        // the name
        static const auto name = []
        {
            juce::Path p;
            p.addPath (letteringPath ("ABSOLUTE", "Impact", { 167.0f, 247.3f }, 23.0f, 0.02f, 0.0f, 112.0f));
            p.addPath (letteringPath ("DE", "Impact", { 80.8f, 273.6f }, 23.0f, 0.02f, 0.0f, 26.0f));
            p.addPath (letteringPath ("TRUCTION", "Impact", { 166.8f, 273.6f }, 23.0f, 0.02f, 0.0f, 112.5f));
            return p;
        }();
        g.fillPath (name);
        static const auto ess = letteringPath ("S", "Impact", { 103.0f, 272.0f }, 24.0f, 0.0f, 0.0f, 13.5f);
        g.setColour (red);
        g.fillPath (ess);
        g.setColour (black);
        static const auto maker = letteringPath ("death by audio", "Impact", { 115.8f, 417.5f }, 17.5f, 0.03f, 0.0f, 125.0f);
        g.fillPath (maker);

        // the lamp's chrome bezel
        const auto bezel = Rect (35.0f, 35.0f).withCentre ({ 190, 323.5f });
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f4), bezel.getX(), bezel.getY(), juce::Colour (0xff6d6f73), bezel.getRight(), bezel.getBottom(), false));
        g.fillEllipse (bezel);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff7a1016), 188.0f, 320.0f, juce::Colour (0xff24070a), 200.0f, 335.0f, true));
        g.fillEllipse (bezel.reduced (5.5f));
    };
    return d;
}
