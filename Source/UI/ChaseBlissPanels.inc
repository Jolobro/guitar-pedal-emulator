// Chase Bliss panels. Included by PedalPanels.cpp inside its anonymous namespace
// (uses its Pt / Rect / font / print / printRotated helpers).

namespace cbmood
{
/** Photo pixels (the user's 1300 x 1300 product shot of a coral MOOD MK1) to panel pixels:
    the enclosure's top-left corner is at (402, 172), scaled by 0.44. */
inline Pt P (float x, float y) { return { (x - 402.0f) * 0.44f, (y - 172.0f) * 0.44f }; }

/** The wet-channel droplet: point up, round bottom. */
inline juce::Path droplet (Pt c, float h)
{
    juce::Path p;
    const float r = h * 0.32f;
    p.startNewSubPath (c.x, c.y - h * 0.5f);
    p.cubicTo (c.x + r * 0.3f, c.y - h * 0.2f, c.x + r, c.y, c.x + r, c.y + h * 0.5f - r);
    p.addCentredArc (c.x, c.y + h * 0.5f - r, r, r, 0.0f, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi * 1.5f);
    p.cubicTo (c.x - r, c.y, c.x - r * 0.3f, c.y - h * 0.2f, c.x, c.y - h * 0.5f);
    p.closeSubPath();
    return p;
}

/** The micro-looper icon: a circle open at the top. */
inline void loopIcon (juce::Graphics& g, Pt c, float r, juce::Colour col, float thickness)
{
    juce::Path p;
    p.addCentredArc (c.x, c.y, r, r, 0.0f, 0.55f, juce::MathConstants<float>::twoPi - 0.55f, true);
    g.setColour (col);
    g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** A chrome LED bezel with its lens. */
inline void bezel (juce::Graphics& g, Pt c)
{
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillEllipse (Rect (24.0f, 24.0f).withCentre (c.translated (0.0f, 1.5f)));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f2f2), c.x - 8.0f, c.y - 10.0f, juce::Colour (0xff4d4d52), c.x + 8.0f, c.y + 10.0f, false));
    g.fillEllipse (Rect (22.0f, 22.0f).withCentre (c));
    g.setColour (juce::Colour (0xff1e1e22));
    g.fillEllipse (Rect (14.0f, 14.0f).withCentre (c));
}
} // namespace cbmood

//==============================================================================
/** MOOD, copied from the user's photo of a coral MK1 (the model is the MKII; they just like this
    one's colours): coral box, white knurled knobs in two rows of three, the CLOCK scale printed
    round its knob, three chrome toggles bracketed to their channels, the red MOOD band, the dark
    red LED band and the purple footswitch band with the Chase Bliss mark. The plugin's bypass
    footswitch takes the place of the preset toggle between the two stomp switches (the real
    pedal has no master bypass: both channels off = dry). The small TONE knob is the hidden
    option, added in the LED band. */
static PanelDesign chaseBlissMood()
{
    using namespace cbmood;
    static const juce::Colour coral (0xfff6a68e), coralShade (0xffee8f74), red (0xffde4c49), darkRed (0xffc31b1e),
        purple (0xff3a2950), white (0xfffff8f5);
    PanelDesign d;
    d.width = 220;
    d.height = 415;
    d.at = {
        P (485, 243), // Time
        P (648, 243), // Mix
        P (810, 243), // Length
        P (485, 452), // Modify (wet)
        P (648, 450), // Clock
        P (810, 452), // Modify (loop)
        P (485, 610), // Wet mode
        P (648, 608), // Routing
        P (810, 610), // Loop mode
        P (497, 1033), // Wet footswitch
        P (800, 1033), // Loop footswitch
        P (724, 905),  // Tone (hidden option)
    };
    d.knobDiameters = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 17 };
    d.bypassAt = P (648, 1033);
    d.ledAt = P (648, 900);
    d.footswitchLedRise = (1033.0f - 900.0f) * 0.44f;
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::chaseBliss;
    d.knobDiameter = 46.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchPositionNames = false;
    d.labelColour = white;
    d.inkAt = [] (Pt) { return juce::Colours::transparentBlack; }; // the art prints every name
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (coral, 0.0f, 0.0f, coralShade, body.getRight(), body.getBottom() * 0.6f, false));
        g.fillRoundedRectangle (body, 11.0f);

        // the three bands across the bottom
        const float bx = 4.0f, bw = body.getWidth() - 8.0f;
        g.setColour (red);
        g.fillRect (Rect (bx, P (0, 737).y, bw, P (0, 858).y - P (0, 737).y));
        g.setColour (darkRed);
        g.fillRect (Rect (bx, P (0, 858).y, bw, P (0, 980).y - P (0, 858).y));
        g.setColour (purple);
        g.fillRect (Rect (bx, P (0, 980).y, bw, P (0, 1097).y - P (0, 980).y));

        const auto label = font ("Avenir Next", 8.6f, true), small = font ("Avenir Next", 5.6f, true);
        // knob names
        for (auto [name, x, y] : { std::tuple { "TIME", 485.0f, 333.0f }, std::tuple { "MIX", 648.0f, 333.0f }, std::tuple { "LENGTH", 810.0f, 333.0f },
                                   std::tuple { "(RAMP)", 648.0f, 356.0f }, std::tuple { "MODIFY", 485.0f, 527.0f }, std::tuple { "CLOCK", 648.0f, 527.0f },
                                   std::tuple { "MODIFY", 810.0f, 527.0f } })
            print (g, name, label, white, Rect (70.0f, 11.0f).withCentre (P (x, y)));

        // the CLOCK scale, one mark per step of the knob's 270 degree travel
        {
            const auto c = P (648, 450);
            const char* marks[] = { "2k", "3k", "4k", "6k", "8k", "12k", "16k", "24k", "32k", "48k", "64k" };
            for (int i = 0; i < 11; ++i)
            {
                const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
                const Pt at (c.x + 32.0f * std::sin (a), c.y - 32.0f * std::cos (a));
                print (g, marks[i], small, white, Rect (18.0f, 7.0f).withCentre (at));
            }
        }

        // brackets tying TIME / MODIFY to the wet toggle and LENGTH / MODIFY to the looper toggle
        g.setColour (white);
        const float t = 0.9f;
        auto seg = [&] (float x0, float y0, float x1, float y1) { const auto a = P (x0, y0), b = P (x1, y1); g.drawLine (a.x, a.y, b.x, b.y, t); };
        seg (540, 258, 548, 258);
        seg (548, 258, 548, 612);
        seg (548, 612, 527, 612);
        seg (756, 258, 748, 258);
        seg (748, 258, 748, 612);
        seg (748, 612, 769, 612);

        // toggle legends: wet modes and looper modes run up / down the panel beside their toggles
        printRotated (g, "REVERB", small, white, Rect (40.0f, 7.0f).withCentre (P (468, 692)), -90.0f);
        printRotated (g, "DELAY", small, white, Rect (40.0f, 7.0f).withCentre (P (490, 692)), -90.0f);
        printRotated (g, "SLIP", small, white, Rect (40.0f, 7.0f).withCentre (P (512, 692)), -90.0f);
        printRotated (g, "STRETCH", small, white, Rect (40.0f, 7.0f).withCentre (P (826, 696)), 90.0f);
        printRotated (g, "TAPE", small, white, Rect (40.0f, 7.0f).withCentre (P (805, 696)), 90.0f);
        printRotated (g, "ENV", small, white, Rect (40.0f, 7.0f).withCentre (P (784, 696)), 90.0f);
        const auto side = font ("Avenir Next", 7.0f, true);
        printRotated (g, "MIDI", side, white, Rect (30.0f, 9.0f).withCentre (P (430, 612)), -90.0f);
        printRotated (g, "EXP/CV", side, white, Rect (36.0f, 9.0f).withCentre (P (866, 620)), 90.0f);

        // routing legend: IN, loop + IN, loop, with the bracket down to the droplet
        print (g, "IN", small, white, Rect (14.0f, 7.0f).withCentre (P (591, 676)));
        loopIcon (g, P (640, 676), 2.2f, white, 0.8f);
        print (g, "+IN", small, white, Rect (14.0f, 7.0f).withCentre (P (662, 676)));
        loopIcon (g, P (710, 676), 2.2f, white, 0.8f);
        seg (591, 684, 591, 692);
        seg (710, 684, 710, 692);
        seg (591, 692, 710, 692);
        seg (652, 692, 652, 700);
        g.fillPath (droplet (P (652, 712), 6.5f));

        // the MOOD wordmark: thin geometric capitals drawn as strokes
        {
            juce::Path w;
            const auto tl = P (462, 760), br = P (838, 833);
            const float h = br.y - tl.y;
            // M: the left stem, a V whose point stops short of the baseline, the right stem
            const auto m0 = P (464, 760).x, m1 = P (530, 760).x;
            w.startNewSubPath (m0, br.y);
            w.lineTo (m0, tl.y);
            w.lineTo ((m0 + m1) * 0.5f, tl.y + h * 0.78f);
            w.lineTo (m1, tl.y);
            w.lineTo (m1, br.y);
            const float oR = h * 0.5f;
            w.addEllipse (Rect (oR * 2.0f, oR * 2.0f).withCentre ({ P (600, 0).x, tl.y + oR }));
            w.addEllipse (Rect (oR * 2.0f, oR * 2.0f).withCentre ({ P (705, 0).x, tl.y + oR }));
            const auto d0 = P (771, 0).x;
            w.startNewSubPath (d0, tl.y);
            w.lineTo (d0, br.y);
            w.lineTo (d0 + h * 0.18f, br.y);
            w.addCentredArc (d0 + h * 0.18f, tl.y + oR, oR * 0.95f, oR, 0.0f, juce::MathConstants<float>::pi, 0.0f);
            w.lineTo (d0, tl.y);
            g.setColour (white);
            g.strokePath (w, juce::PathStrokeType (1.4f));
            print (g, "TM", font ("Avenir Next", 4.0f, true), white, Rect (8.0f, 5.0f).withCentre (P (848, 763)));
        }
        printRotated (g, "OUT", side, white, Rect (24.0f, 9.0f).withCentre (P (430, 815)), -90.0f);
        printRotated (g, "IN", side, white, Rect (24.0f, 9.0f).withCentre (P (866, 815)), 90.0f);

        // LED bezels and their channel icons
        for (auto x : { 500.0f, 648.0f, 800.0f })
            cbmood::bezel (g, P (x, 900));
        g.setColour (white);
        g.fillPath (droplet (P (493, 942), 5.5f));
        loopIcon (g, P (800, 942), 2.4f, white, 0.9f);
        print (g, "TONE", font ("Avenir Next", 4.6f, true), white.withAlpha (0.8f), Rect (24.0f, 6.0f).withCentre (P (724, 940)));

        // the Chase Bliss mark: two blocks and a quarter disc
        {
            const auto c = P (648, 1066);
            g.setColour (white);
            g.fillRect (Rect (c.x - 5.0f, c.y - 5.0f, 4.0f, 10.0f));
            g.fillRect (Rect (c.x - 1.0f, c.y + 1.0f, 6.0f, 4.0f));
            juce::Path q;
            q.addPieSegment (c.x - 4.0f, c.y - 9.0f, 10.0f, 10.0f, juce::MathConstants<float>::halfPi, juce::MathConstants<float>::pi, 0.0f);
            g.fillPath (q);
        }
    };
    return d;
}
