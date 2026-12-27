// Death By Audio Space Bender and Rooms, traced from Death By Audio's manuals and Thomann's photos (2026-12-26).
// Included by PedalPanels.cpp inside its anonymous namespace, after DBAFuzzPanels.inc.

/** One letter of the Space Bender's name as the middle line of its track: 1 tall, starting at x = 0. Returns its width. */
static float dbaTrackLetter (juce::juce_wchar letter, juce::Path& p)
{
    constexpr float in = 0.19f, r = 0.2f; // the track is this far from the letter's edge; how round its corners are
    const auto top = in, bottom = 1.0f - in;
    const auto arch = [&] (float w) // up, over and down again
    {
        p.startNewSubPath (in, 1.0f);
        p.lineTo (in, top + r);
        p.quadraticTo (in, top, in + r, top);
        p.lineTo (w - in - r, top);
        p.quadraticTo (w - in, top, w - in, top + r);
        p.lineTo (w - in, 1.0f);
    };
    const auto bowls = [&] (float w, bool mirrored) // two bowls and what sticks out of them: an E, or a B when mirrored
    {
        juce::Path q;
        q.startNewSubPath (w, top);
        q.lineTo (in + r, top);
        q.quadraticTo (in, top, in, 0.5f * (top + 0.5f));
        q.quadraticTo (in, 0.5f, in + r * 0.8f, 0.5f);
        q.lineTo (w * 0.92f, 0.5f);
        q.startNewSubPath (in + r * 0.8f, 0.5f);
        q.quadraticTo (in, 0.5f, in, 0.5f * (bottom + 0.5f));
        q.quadraticTo (in, bottom, in + r, bottom);
        q.lineTo (w, bottom);
        if (mirrored)
            q.applyTransform (juce::AffineTransform::scale (-1.0f, 1.0f).translated (w, 0.0f));
        p.addPath (q);
    };
    switch (letter)
    {
        case 'S':
            p.startNewSubPath (0.76f, top);
            p.lineTo (0.42f, top);
            p.quadraticTo (0.27f, top, 0.27f, 0.34f);
            p.quadraticTo (0.27f, 0.5f, 0.42f, 0.5f);
            p.quadraticTo (0.57f, 0.5f, 0.57f, 0.66f);
            p.quadraticTo (0.57f, bottom, 0.4f, bottom);
            p.lineTo (0.0f, bottom);
            return 0.8f;
        case 'P':
        case 'R':
            p.startNewSubPath (in, 1.0f);
            p.lineTo (in, top);
            p.lineTo (0.48f, top);
            p.quadraticTo (0.66f, top, 0.66f, 0.4f);
            p.quadraticTo (0.66f, 0.62f, 0.48f, 0.62f);
            p.lineTo (0.36f, 0.62f);
            if (letter == 'R')
            {
                p.startNewSubPath (0.48f, 0.62f);
                p.quadraticTo (0.66f, 0.62f, 0.66f, 0.8f);
                p.lineTo (0.66f, 1.0f);
            }
            return 0.84f;
        case 'A':
            arch (0.84f);
            p.startNewSubPath (in, 0.66f);
            p.lineTo (0.84f - in, 0.66f);
            return 0.84f;
        case 'N': arch (0.84f); return 0.84f;
        case 'C':
            p.startNewSubPath (0.74f, top);
            p.lineTo (in + r, top);
            p.quadraticTo (in, top, in, top + r);
            p.lineTo (in, bottom - r);
            p.quadraticTo (in, bottom, in + r, bottom);
            p.lineTo (0.74f, bottom);
            return 0.74f;
        case 'E': bowls (0.72f, false); return 0.72f;
        case 'B': bowls (0.76f, true); return 0.76f;
        case 'D':
            p.startNewSubPath (0.0f, top);
            p.lineTo (0.46f, top);
            p.quadraticTo (0.65f, top, 0.65f, top + r);
            p.lineTo (0.65f, bottom - r);
            p.quadraticTo (0.65f, bottom, 0.46f, bottom);
            p.lineTo (in, bottom);
            p.lineTo (in, 0.44f);
            return 0.84f;
        default: return 0.4f;
    }
}

static juce::Path dbaTrackWord (const juce::String& word, Rect area)
{
    juce::Path all;
    auto x = 0.0f;
    for (auto letter : word)
    {
        juce::Path one;
        const auto w = dbaTrackLetter (letter, one);
        all.addPath (one, juce::AffineTransform::translation (x, 0.0f));
        x += w + 0.03f;
    }
    all.applyTransform (juce::AffineTransform::scale (area.getWidth() / (x - 0.03f), area.getHeight()).translated (area.getX(), area.getY()));
    return all;
}

/** Black box, pale print: three big white rocker switches in a ladder, two clear knobs, the name in double tracks, and bars
    bending at the edge. The real one's GAIN trimmer is inside; here it's the little one by the lamp. */
static PanelDesign spaceBender()
{
    static const juce::Colour ink (0xffc2cac4), black (0xff1b1c22);
    PanelDesign d;
    d.width = 236;
    d.height = 440;
    d.at = { { 68.5f, 110.5f },   // Delay Time
             { 68.5f, 179.5f },   // Modulator
             { 68.5f, 249.5f },   // Intensity
             { 169.7f, 105.5f },  // Speed
             { 169.7f, 228 },     // Depth
             { 23, 363 } };       // Gain
    d.bypassAt = { 118, 363 };
    d.ledAt = Pt (61, 363);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyles = { PanelDesign::KnobStyle::clearBody, PanelDesign::KnobStyle::clearBody, PanelDesign::KnobStyle::clearBody, PanelDesign::KnobStyle::clearBody, PanelDesign::KnobStyle::clearBody, PanelDesign::KnobStyle::trimmer };
    d.knobDiameters = { 0.0f, 0.0f, 0.0f, 73.0f, 73.0f, 21.0f };
    d.switchStyle = PanelDesign::SwitchStyle::rocker;
    d.rockerColour = juce::Colour (0xffe3e6e0);
    d.switchSize = { 62.0f, 37.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        static const juce::String narrow = "DIN Condensed";
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff25262d), 0.0f, 0.0f, juce::Colour (0xff15161a), body.getWidth(), body.getHeight(), false));
        g.fillRect (body);
        juce::Random random (5);
        for (int i = 0; i < 700; ++i) // a powder coat's grain
        {
            g.setColour ((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.03f + 0.03f * random.nextFloat()));
            g.fillRect (random.nextFloat() * body.getWidth(), random.nextFloat() * body.getHeight(), 1.4f, 1.0f);
        }

        // the jacks' plate
        g.setColour (ink);
        juce::Path plate;
        plate.addRoundedRectangle (13.0f, 15.5f, 212.0f, 28.5f, 9.0f, 9.0f, true, true, false, false);
        g.strokePath (plate, juce::PathStrokeType (2.0f));
        const auto big = font (narrow, 21.0f);
        print (g, "OUTPUT", big, ink, { 34, 20, 50, 23 });
        print (g, "9V", big, ink, { 106, 20, 26, 23 });
        print (g, "INPUT", big, ink, { 160, 20, 45, 23 });
        for (int i = 0; i < 8; ++i)
        {
            const auto x = 72.0f + 4.9f * (float) i, bend = 1.8f * (float) (7 - i) / 7.0f;
            juce::Path bar;
            bar.startNewSubPath (x - bend, 48.5f);
            bar.quadraticTo (x + bend, 53.5f, x + bend * 0.6f, 59.0f);
            g.strokePath (bar, juce::PathStrokeType (1.2f + 0.22f * (float) i));
        }

        // the ladder of switches
        g.drawRect (Rect (13.7f, 63.5f, 95.0f, 209.0f), 2.0f);
        g.fillRect (14.0f, 133.6f, 94.5f, 2.0f);
        g.fillRect (14.0f, 203.0f, 94.5f, 2.0f);
        for (auto [name, left, right, y] : { std::tuple { "DELAY TIME", "x1", "x10", 99.0f }, { "MODULATOR", "LFO", "ENV", 169.0f }, { "INTENSITY", "LO", "HI", 238.0f } })
        {
            printRotated (g, name, font (narrow, 16.0f), ink, Rect (68, 16).withCentre ({ 25.0f, y }), -90.0f);
            print (g, left, font (narrow, 20.0f), ink, Rect (34, 21).withCentre ({ 49.0f, y - 20.0f }));
            print (g, right, font (narrow, 20.0f), ink, Rect (34, 21).withCentre ({ 88.5f, y - 20.0f }));
        }

        // SPEED's scale: long arcs where it's fast and the delays are short, ticks at the slow end
        const auto arc = [&g] (Pt c, float r, float from, float to, float width)
        {
            juce::Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.0f, juce::degreesToRadians (from), juce::degreesToRadians (to), true);
            g.strokePath (p, juce::PathStrokeType (width));
        };
        for (auto [from, to] : { std::pair { -143.0f, -72.0f }, { -66.0f, -7.0f }, { -1.0f, 36.0f }, { 42.0f, 66.0f }, { 72.0f, 88.0f }, { 94.0f, 105.0f }, { 110.0f, 117.0f }, { 122.0f, 127.0f }, { 132.0f, 135.5f }, { 140.0f, 142.5f } })
            arc ({ 169.7f, 105.5f }, 45.5f, from, to, 7.5f);
        // DEPTH's: 1 to 12
        for (int i = 0; i < 12; ++i)
        {
            const auto deg = -143.0f + 26.0f * (float) i;
            printRotated (g, juce::String (i + 1), font (narrow, 14.5f), ink, Rect (18, 15).withCentre (Pt (169.7f, 228.5f).getPointOnCircumference (46.0f, juce::degreesToRadians (deg))), deg);
            if (i < 11)
                arc ({ 169.7f, 228.0f }, 45.5f, deg + (i > 8 ? 9.5f : 7.5f), deg + 26.0f - (i > 7 ? 9.5f : 7.5f), 6.0f);
        }
        print (g, "SPEED", font (narrow, 20.0f), ink, Rect (60, 20).withCentre ({ 170.0f, 155.0f }));
        print (g, "DEPTH", font (narrow, 20.0f), ink, Rect (60, 20).withCentre ({ 170.0f, 277.5f }));

        // the name: two bars side by side all the way round, outlined in the first word and solid in the second
        static const auto space = dbaTrackWord ("SPACE", { 14.0f, 287.0f, 95.0f, 29.0f }), bender = dbaTrackWord ("BENDER", { 114.5f, 287.0f, 111.0f, 29.0f });
        const auto along = [&g] (const juce::Path& p, float width, juce::Colour c)
        {
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved));
        };
        for (auto [width, light] : { std::pair { 9.6f, true }, { 7.6f, false }, { 3.4f, true }, { 1.4f, false } })
            along (space, width, light ? ink : black);
        along (bender, 8.4f, ink);
        along (bender, 1.5f, black);

        // the lamp, the trimmer's name, the bending bars, the maker
        g.setColour (juce::Colour (0xff050506));
        g.fillEllipse (Rect (33.0f, 33.0f).withCentre ({ 61, 363 }));
        g.setColour (juce::Colour (0xffd9ddd8));
        g.drawEllipse (Rect (24.0f, 24.0f).withCentre ({ 61, 363 }), 1.6f);
        g.setColour (juce::Colour (0xff4a120c));
        g.fillEllipse (Rect (19.0f, 19.0f).withCentre ({ 61, 363 }));
        print (g, "GAIN", font (narrow, 13.0f), ink, Rect (30, 14).withCentre ({ 23, 382 }));
        for (int i = 0; i < 8; ++i)
        {
            const auto t = (float) i / 7.0f, x = 166.0f + 7.1f * (float) i, half = 2.5f - 1.0f * t, bend = 7.0f * t * t;
            juce::Path bar;
            bar.startNewSubPath (x - half + bend, 324.0f);
            bar.lineTo (x + half + bend, 324.0f);
            bar.quadraticTo (x + half - bend, 359.5f, x + half + bend, 395.0f);
            bar.lineTo (x - half + bend, 395.0f);
            bar.quadraticTo (x - half - bend, 359.5f, x - half + bend, 324.0f);
            bar.closeSubPath();
            g.setColour (ink);
            g.fillPath (bar);
        }
        static const auto maker = letteringPath ("DEATH BY AUDIO", "Impact", { 118.5f, 416.5f }, 17.0f, 0.28f, 0.0f, 209.0f);
        g.strokePath (maker, juce::PathStrokeType (1.3f));
    };
    return d;
}

/** Black glitter, grey-blue print: FREQ, DEPTH and the giant TIME over DRY and FX, the mode selector's rays, the ALT controls
    on their plate, mountains of triangles round the stomp switch. What FREQ and DEPTH do in the chosen mode is written under
    their names (on the real one it's on the card in the box). */
static PanelDesign roomsPanel()
{
    static const juce::Colour ink (0xff8fa4a9), pale (0xffeef3f4), black (0xff111013);
    static const Pt selector (67.0f, 229.0f), stomp (62.0f, 385.0f);
    PanelDesign d;
    d.width = 320;
    d.height = 450;
    d.at = { selector,            // Mode
             { 47, 69.5f },       // Freq
             { 138, 69.5f },      // Depth
             { 246, 114 },        // Time
             { 47, 160 },         // Dry
             { 138, 160 },        // FX
             { 251, 384 },        // Alt
             { 181.5f, 214.5f },  // Alt Freq
             { 231, 214.5f },     // Alt Depth
             { 280.5f, 214.5f } }; // Alt Time
    d.bypassAt = stomp;
    d.ledAt = stomp.translated (0.0f, -43.0f);
    d.ledCaption = false;
    d.screws = false;
    using KS = PanelDesign::KnobStyle;
    d.knobStyles = { KS::flatTop, KS::flatTop, KS::flatTop, KS::flatTop, KS::flatTop, KS::flatTop, KS::flatTop, KS::davies, KS::davies, KS::davies };
    d.knobDiameters = { 43.0f, 45.0f, 45.0f, 96.0f, 45.0f, 45.0f, 0.0f, 25.0f, 25.0f, 25.0f };
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = 244.0f;
    d.rotaryStepDeg = -30.4f; // 1 to 6 run the other way round
    d.footswitchLedRise = 142.5f; // on the ALT controls' plate
    d.footswitchLeds = false;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.printFootswitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        static const juce::String heavy = "Arial Black", wide = "Arial Rounded MT Bold";
        g.fillAll (black);
        juce::Random random (77);
        for (int i = 0; i < 900; ++i) // glitter
        {
            const auto hue = random.nextFloat();
            g.setColour (juce::Colour::fromHSV (hue, 0.25f, 1.0f, 0.06f + 0.4f * std::pow (random.nextFloat(), 5.0f)));
            const auto r = 0.5f + 0.7f * random.nextFloat();
            g.fillRect (random.nextFloat() * body.getWidth(), random.nextFloat() * body.getHeight(), r, r);
        }

        // the jacks' tabs
        const auto tab = [&g] (float x0, float x1, const juce::String& text, bool first, bool last)
        {
            juce::Path p;
            p.addRoundedRectangle (x0, 9.0f, x1 - x0, 18.0f, 4.0f, 4.0f, first, last, false, false);
            g.setColour (pale.withMultipliedAlpha (0.9f));
            g.fillPath (p);
            print (g, text, font (heavy, 14.0f, false), black, { x0, 9.0f, x1 - x0, 18.0f });
        };
        tab (11, 87, "OUT L", true, false);
        tab (91, 160, "OUT R", false, false);
        tab (164, 233, "IN L", false, false);
        tab (237, 309, "IN R", false, true);
        g.setColour (pale.withMultipliedAlpha (0.9f));
        g.drawRect (Rect (237.0f, 26.0f, 72.0f, 18.5f), 1.6f);
        print (g, "mono", font ("Helvetica Neue", 12.5f), pale, { 237, 27, 72, 16 });

        const auto arc = [&g] (Pt c, float r, float from, float to, float width)
        {
            juce::Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.0f, juce::degreesToRadians (from), juce::degreesToRadians (to), true);
            g.strokePath (p, juce::PathStrokeType (width));
        };
        const auto tick = [&g] (Pt c, float deg, float from, float to, float width)
        {
            const auto a = juce::degreesToRadians (deg);
            g.drawLine ({ c.getPointOnCircumference (from, a), c.getPointOnCircumference (to, a) }, width);
        };
        g.setColour (ink);
        // FREQ: an arrow either way
        const Pt freq (47, 69.5f), depth (138, 69.5f), time (246, 114), dry (47, 160), fx (138, 160);
        arc (freq, 32.0f, -128.0f, 128.0f, 2.8f);
        for (float side : { -1.0f, 1.0f })
        {
            const auto a = juce::degreesToRadians (side * 146.0f), b = juce::degreesToRadians (side * 126.0f);
            juce::Path head;
            head.addTriangle (freq.getPointOnCircumference (32.0f, a), freq.getPointOnCircumference (37.5f, b), freq.getPointOnCircumference (26.5f, b));
            g.fillPath (head);
        }
        // DEPTH: even marks. DRY and FX: closer and closer
        for (int i = -10; i <= 10; ++i)
            tick (depth, 14.4f * (float) i, i % 5 == 0 ? 26.5f : 28.5f, i % 5 == 0 ? 36.0f : 33.0f, 4.0f);
        for (const auto c : { dry, fx })
        {
            for (int i = 0; i < 8; ++i)
                tick (c, -147.0f + 13.6f * (float) i, i == 7 ? 26.0f : 27.5f, i == 7 ? 36.0f : 32.0f, 4.2f);
            for (int i = 0; i < 26; ++i)
                tick (c, -38.0f + 7.4f * (float) i, 27.5f, 32.0f, 3.0f - 0.05f * (float) i);
        }
        // TIME: from slivers to a slab
        for (auto [from, to] : { std::pair { -152.0f, -150.0f }, { -142.0f, -137.5f }, { -129.0f, -121.5f }, { -112.5f, -102.5f }, { -93.0f, -80.0f }, { -73.0f, -53.0f }, { -46.0f, -31.0f }, { -24.0f, 1.0f }, { 8.0f, 62.0f }, { 69.0f, 151.0f } })
            arc (time, 57.0f, from, to, 11.5f);

        // the names of the knobs: outlined, and solid for the volumes
        static const auto outlined = []
        {
            juce::Path p;
            p.addPath (letteringPath ("FREQ", "Arial Black", { 47, 108.5f }, 11.5f, 0.02f, 0.0f, 49.0f));
            p.addPath (letteringPath ("DEPTH", "Arial Black", { 138, 108.0f }, 10.8f, 0.02f, 0.0f, 62.0f));
            p.addPath (letteringPath ("TIME", "Arial Black", { 246, 180.0f }, 11.5f, 0.02f, 0.0f, 48.0f));
            return p;
        }();
        g.setColour (pale);
        g.strokePath (outlined, juce::PathStrokeType (1.0f));
        print (g, "DRY", font (heavy, 16.0f, false), pale, Rect (50, 17).withCentre ({ 47, 198 }));
        print (g, "FX", font (heavy, 16.0f, false), pale, Rect (50, 17).withCentre ({ 138, 198 }));

        // the mode selector's rays
        g.setColour (ink);
        const float reach[] { 33.0f, 62.0f, 50.0f, 60.0f, 48.0f, 46.0f };
        for (int i = 0; i < 6; ++i)
        {
            const auto deg = 244.0f - 30.4f * (float) i;
            tick (selector, deg, 23.0f, reach[i], 3.4f);
            print (g, juce::String (i + 1), font (heavy, 14.5f, false), ink, Rect (16, 16).withCentre (selector.getPointOnCircumference (reach[i] + 8.5f, juce::degreesToRadians (deg))));
        }

        // the ALT controls' plate, and the ALT switch's
        juce::Path plate, alt;
        dbaShape (plate, { { 173, 195 }, { 308, 195 }, { 308, 256 }, { 139, 256 }, { 139, 231 } });
        dbaShape (alt, { { 233, 309 }, { 308, 309 }, { 308, 440 }, { 208, 440 }, { 208, 335 } });
        for (const auto* p : { &plate, &alt })
        {
            g.setColour (ink);
            g.fillPath (*p);
            g.setColour (pale);
            g.strokePath (*p, juce::PathStrokeType (2.0f));
        }
        for (auto [letter, x] : { std::pair { "F", 181.5f }, { "D", 231.0f }, { "T", 280.5f } })
            print (g, letter, font (heavy, 15.5f, false), black, Rect (24, 16).withCentre ({ x, 242.0f }));
        g.setColour (juce::Colour (0xff3a1016));
        g.fillEllipse (Rect (13.0f, 13.0f).withCentre ({ 155.0f, 241.5f }));

        // the name
        static const auto name = letteringPath ("ROOMS", "Arial Black", { 221.5f, 273.5f }, 20.5f, 0.03f, 0.0f, 173.0f);
        g.setColour (ink);
        g.fillPath (name);
        print (g, "stereo reverberator", font ("Arial Black", 13.5f, false), ink, { 148, 285, 160, 17 }, juce::Justification::centredRight);

        // the modes and their signs
        const char* const modes[] { "ROOM", "DIGIT", "PEAK", "GATE", "WAVE", "GONG" };
        for (int i = 0; i < 6; ++i)
        {
            const auto y = 316.5f + 18.4f * (float) i;
            const auto listed = font (heavy, 12.5f, false);
            print (g, juce::String (i + 1), listed, ink, Rect (12, 14).withCentre ({ 129.5f, y }));
            print (g, modes[i], listed, ink, { 157, y - 7.0f, 48, 14 }, juce::Justification::centredLeft);
            const auto box = Rect (15.5f, 14.0f).withCentre ({ 145.5f, y });
            g.setColour (ink);
            g.drawRoundedRectangle (box, 2.5f, 1.6f);
            const auto c = box.getCentre();
            juce::Path sign;
            switch (i)
            {
                case 0: // the back wall of a room
                    sign.addRectangle (Rect (4.5f, 4.0f).withCentre (c));
                    for (float sx : { -1.0f, 1.0f })
                        for (float sy : { -1.0f, 1.0f })
                        {
                            sign.startNewSubPath (c.x + sx * 2.3f, c.y + sy * 2.0f);
                            sign.lineTo (c.x + sx * 6.5f, c.y + sy * 5.8f);
                        }
                    break;
                case 1: // out to the corners
                    for (float sx : { -1.0f, 1.0f })
                        for (float sy : { -1.0f, 1.0f })
                        {
                            sign.startNewSubPath (c.x + sx * 1.4f, c.y + sy * 1.4f);
                            sign.lineTo (c.x + sx * 4.6f, c.y + sy * 4.0f);
                            sign.startNewSubPath (c.x + sx * 1.8f, c.y + sy * 4.2f);
                            sign.lineTo (c.x + sx * 4.8f, c.y + sy * 4.2f);
                            sign.lineTo (c.x + sx * 4.8f, c.y + sy * 1.4f);
                        }
                    break;
                case 2: // a band let through
                    sign.startNewSubPath (c.x - 5.5f, c.y + 4.5f);
                    sign.lineTo (c.x - 3.4f, c.y + 4.5f);
                    sign.lineTo (c.x - 2.2f, c.y - 3.6f);
                    sign.lineTo (c.x + 2.2f, c.y - 3.6f);
                    sign.lineTo (c.x + 3.4f, c.y + 4.5f);
                    sign.lineTo (c.x + 5.5f, c.y + 4.5f);
                    break;
                case 3: // a gate
                    sign.addEllipse (Rect (4.4f, 4.4f).withCentre (c));
                    sign.addCentredArc (c.x, c.y, 5.2f, 5.0f, 0.0f, 0.35f, juce::MathConstants<float>::pi - 0.35f, true);
                    sign.addCentredArc (c.x, c.y, 5.2f, 5.0f, 0.0f, juce::MathConstants<float>::pi + 0.35f, juce::MathConstants<float>::twoPi - 0.35f, true);
                    break;
                case 4: // waves
                    for (float dy : { -3.9f, -1.3f, 1.3f, 3.9f })
                    {
                        sign.startNewSubPath (c.x - 6.2f, c.y + dy);
                        sign.cubicTo (c.x - 2.0f, c.y + dy - 2.8f, c.x + 2.0f, c.y + dy + 2.8f, c.x + 6.2f, c.y + dy);
                    }
                    break;
                default: // a crash
                    sign.addStar (c, 8, 2.6f, 6.4f, 0.0f);
                    break;
            }
            g.strokePath (sign, juce::PathStrokeType (1.2f));
        }

        // more and more, or less and less
        for (int i = 0; i < 5; ++i)
        {
            const auto y = 317.0f + 6.4f * (float) i, w = 4.0f + 5.6f * (float) i;
            g.setColour (pale);
            g.drawRect (Rect (w, 3.4f).withCentre ({ 240.0f, y }), 1.0f);
            g.setColour (black);
            g.fillRect (Rect (4.0f + 5.6f * (float) (4 - i), 3.6f).withCentre ({ 272.0f, y }));
        }
        print (g, "ALT", font (heavy, 17.0f, false), black, Rect (60, 18).withCentre ({ 251.0f, 424.0f }));

        // the mountains
        enum { gap, bare, solid, snow, bright };
        static constexpr std::array<std::array<int, 8>, 7> rows { { { gap, gap, gap, gap, gap, bare, gap, gap },
                                                                    { gap, gap, bright, gap, gap, bare, gap, gap },
                                                                    { gap, solid, bare, gap, gap, bare, snow, bare },
                                                                    { solid, solid, solid, snow, snow, snow, solid, gap },
                                                                    { gap, solid, snow, gap, gap, solid, solid, snow },
                                                                    { solid, solid, solid, gap, gap, solid, snow, gap },
                                                                    { gap, gap, solid, solid, solid, snow, snow, snow } } };
        for (size_t r = 0; r < rows.size(); ++r)
            for (size_t c = 0; c < rows[r].size(); ++c)
            {
                const auto kind = rows[r][c];
                if (kind == gap)
                    continue;
                const auto x = 13.0f + 13.9f * (float) c + (r % 2 == 0 ? 0.0f : 6.95f), y = 289.0f + 19.4f * (float) r;
                juce::Path t;
                t.addTriangle (x, y - 18.0f, x + 6.9f, y, x - 6.9f, y);
                g.setColour (kind == solid || kind == bare ? ink : pale);
                if (kind == solid || kind == snow)
                    g.fillPath (t);
                else
                    g.strokePath (t, juce::PathStrokeType (1.1f));
            }
        g.setColour (black);
        g.fillEllipse (Rect (52.0f, 52.0f).withCentre (stomp));
        g.fillEllipse (Rect (15.0f, 15.0f).withCentre (stomp.translated (0.0f, -43.0f)));

        static const auto maker = letteringPath ("DEATH BY AUDIO", "Impact", { 107.5f, 430.5f }, 16.0f, 0.22f, 0.0f, 190.0f);
        g.setColour (ink);
        g.strokePath (maker, juce::PathStrokeType (1.2f));
    };
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < (size_t) rooms::numKnobs)
            return;
        const auto mode = rotaryIndex (v[rooms::mode], rooms::numModes);
        const auto& means = rooms::knobMeanings()[(size_t) mode];
        const auto f = font ("Helvetica Neue", 11.0f);
        for (auto [text, x] : { std::pair { means[0], 47.0f }, { means[1], 138.0f } })
            print (g, text, f, juce::Colour (0xffc9d8dc), Rect (84, 13).withCentre ({ x, 121.5f }));
        // the chosen mode, in the list and at the selector
        g.setColour (juce::Colour (0xffeef3f4));
        const auto y = 316.5f + 18.4f * (float) mode;
        juce::Path mark;
        mark.addTriangle (117.0f, y - 4.0f, 117.0f, y + 4.0f, 123.0f, y);
        g.fillPath (mark);
        // the ALT lamp
        const bool on = v[rooms::alt] >= 0.5f;
        const Pt lamp (155.0f, 241.5f);
        if (on)
        {
            g.setColour (juce::Colour (0xffff3b4e).withAlpha (0.35f));
            g.fillEllipse (Rect (19.0f, 19.0f).withCentre (lamp));
        }
        g.setColour (juce::Colour (on ? 0xffff4a5c : 0xff5a1a22));
        g.fillEllipse (Rect (9.0f, 9.0f).withCentre (lamp));
    };
    return d;
}
