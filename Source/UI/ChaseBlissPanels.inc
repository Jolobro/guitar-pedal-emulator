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
        // (bigger than on the real pedal, to be readable at this size)
        const auto mode = font ("Avenir Next Condensed", 10.5f, true);
        auto down = [&] (const char* name, float x, float degrees) { printRotated (g, name, mode, white, Rect (34.0f, 12.0f).withCentre (P (x, 699)), degrees); };
        down ("REVERB", 460, -90.0f);
        down ("DELAY", 486, -90.0f);
        down ("SLIP", 512, -90.0f);
        down ("STRETCH", 836, 90.0f);
        down ("TAPE", 810, 90.0f);
        down ("ENV", 784, 90.0f);
        const auto side = font ("Avenir Next", 7.0f, true);
        printRotated (g, "MIDI", side, white, Rect (30.0f, 9.0f).withCentre (P (430, 612)), -90.0f);
        printRotated (g, "EXP/CV", side, white, Rect (36.0f, 9.0f).withCentre (P (866, 620)), 90.0f);

        // routing legend: IN, loop + IN, loop, with the bracket down to the droplet
        print (g, "IN", mode, white, Rect (16.0f, 12.0f).withCentre (P (587, 675)));
        loopIcon (g, P (632, 676), 3.2f, white, 1.1f);
        print (g, "+IN", mode, white, Rect (20.0f, 12.0f).withCentre (P (661, 675)));
        loopIcon (g, P (712, 676), 3.2f, white, 1.1f);
        seg (587, 690, 587, 699);
        seg (712, 690, 712, 699);
        seg (587, 699, 712, 699);
        seg (650, 699, 650, 706);
        g.fillPath (droplet (P (650, 718), 8.5f));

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

//==============================================================================
namespace cbbad
{
/** Pixels of the user's photo of a BAD MOOD (1154 wide) to panel pixels: the enclosure's
    top-left corner is at (88, 133) and it's 937 wide. */
constexpr float scale = 220.0f / 937.0f;
inline Pt P (float x, float y) { return { (x - 88.0f) * scale, (y - 133.0f) * scale }; }

/** The wet-channel icon: three stacked waves. */
inline void waves (juce::Graphics& g, Pt c, float w, juce::Colour col, float thickness)
{
    juce::Path p;
    for (int row = -1; row <= 1; ++row)
    {
        const float y = c.y + (float) row * w * 0.3f;
        for (int i = 0; i <= 16; ++i)
        {
            const float t = (float) i / 16.0f, yy = y + w * 0.08f * std::sin (t * 4.0f * juce::MathConstants<float>::pi);
            i == 0 ? p.startNewSubPath (c.x - w * 0.5f, yy) : p.lineTo (c.x + w * (t - 0.5f), yy);
        }
    }
    g.setColour (col);
    g.strokePath (p, juce::PathStrokeType (thickness));
}

/** The micro-looper icon: two arrows chasing each other round a circle. */
inline void cycle (juce::Graphics& g, Pt c, float r, juce::Colour col, float thickness)
{
    g.setColour (col);
    for (float a0 : { 0.35f, 0.35f + juce::MathConstants<float>::pi })
    {
        juce::Path arc;
        const float a1 = a0 + 2.2f;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
        g.strokePath (arc, juce::PathStrokeType (thickness));
        const Pt at (c.x + r * std::sin (a1), c.y - r * std::cos (a1)), along (std::cos (a1), std::sin (a1)), out (std::sin (a1), -std::cos (a1));
        juce::Path head;
        const float h = thickness * 1.7f;
        head.addTriangle (at + out * h, at - out * h, at + along * (h * 1.7f));
        g.fillPath (head);
    }
}

/** The rippling contour lines printed over the face; they break up into dots in patches. */
inline juce::Path ripples (Rect area, float spacing, float sway, bool horizontal, int seed)
{
    juce::Path p;
    juce::Random rng (seed);
    const float len = horizontal ? area.getWidth() : area.getHeight(), across = horizontal ? area.getHeight() : area.getWidth();
    for (float u = 0.0f; u < across; u += spacing)
    {
        bool pen = false;
        for (float v = 0.0f; v < len; v += 1.6f)
        {
            const float breakUp = std::sin (v * 0.031f + u * 0.043f + (float) seed) + 0.6f * std::sin (v * 0.073f - u * 0.027f);
            if (breakUp > 0.75f && rng.nextFloat() < 0.45f)
            {
                pen = false;
                continue;
            }
            const float w = u + sway * (std::sin (v * 0.085f + u * 0.05f) + 0.6f * std::sin (v * 0.21f + u * 0.11f)) + 0.35f * (rng.nextFloat() - 0.5f);
            const Pt pt = horizontal ? Pt (area.getX() + v, area.getY() + w) : Pt (area.getX() + w, area.getY() + v);
            if (pen)
                p.lineTo (pt);
            else
                p.startNewSubPath (pt);
            p.lineTo (pt.translated (horizontal ? 0.7f : 0.0f, horizontal ? 0.0f : 0.7f));
            pen = true;
        }
    }
    return p;
}

/** One letter of the wordmark as strokes in a box. */
inline void letter (juce::Path& p, char ch, float x, float w, float y, float h)
{
    const float pi = juce::MathConstants<float>::pi, b = y + h;
    if (ch == 'A')
    {
        p.startNewSubPath (x, b);
        p.lineTo (x + w * 0.5f, y);
        p.lineTo (x + w, b);
        p.startNewSubPath (x + w * 0.2f, y + h * 0.7f);
        p.lineTo (x + w * 0.8f, y + h * 0.7f);
    }
    else if (ch == 'M')
    {
        p.startNewSubPath (x, b);
        p.lineTo (x, y);
        p.lineTo (x + w * 0.5f, y + h * 0.62f);
        p.lineTo (x + w, y);
        p.lineTo (x + w, b);
    }
    else if (ch == 'O')
        p.addEllipse (x, y, w, h);
    else // B, D: a stem and one or two bowls
    {
        const int bowls = ch == 'B' ? 2 : 1;
        const float r = h * 0.5f / (float) bowls;
        p.startNewSubPath (x, b);
        p.lineTo (x, y);
        for (int i = 0; i < bowls; ++i)
        {
            const float top = y + 2.0f * r * (float) i, rx = juce::jmin (w, r * (bowls == 2 ? 1.2f : 1.05f));
            p.lineTo (x, top);
            p.lineTo (x + w - rx, top);
            p.addCentredArc (x + w - rx, top + r, rx, r, 0.0f, 0.0f, pi);
            p.lineTo (x, top + 2.0f * r);
        }
    }
}
} // namespace cbbad

/** BAD MOOD, copied from the user's photo: red box fading to magenta, contour-line art round a
    yellow sun, black knobs with yellow (channel) and white (shared) pointers, toggles that lean
    towards their printed names. The black small print under each control is the pedal's hidden
    options; here each has its own tiny knob beside its name, so it can be seen and automated.
    The plugin's bypass footswitch stands where the preset toggle is. */
static PanelDesign chaseBlissBadMood()
{
    using namespace cbbad;
    static const juce::Colour red (0xffcb3640), magenta (0xffb92c7c), ripple (0xffcb3d97), yellow (0xfff0bb5e), ink (0xff1a0d10), white (0xfffffaf6);
    using KS = PanelDesign::KnobStyle;
    PanelDesign d;
    d.width = 220;
    d.height = 413;
    d.at = {
        P (251, 298), // Time
        P (553, 298), // Mix
        P (855, 298), // Length
        P (251, 662), // Modify (wet)
        P (553, 662), // Clock
        P (855, 662), // Modify (loop)
        P (260, 958), // Wet mode
        P (557, 958), // Routing
        P (854, 958), // Loop mode
        P (276, 1725), // Wet footswitch
        P (837, 1725), // Loop footswitch
        P (318, 480), // Cross
        P (694, 480), // Balance
        P (934, 480), // Fade
        P (296, 842), // EQ
        P (613, 842), // Glue
        P (940, 842), // Blend
        P (320, 1128), // Sync
        P (644, 1150), // Spread
        P (950, 1128), // Input Mod
    };
    d.knobDiameters.assign (20, 0.0f);
    for (size_t i = 11; i < 20; ++i)
        d.knobDiameters[i] = 14.0f;
    d.bypassAt = P (555, 1655);
    d.ledAt = P (555, 1498);
    d.footswitchLedRise = (1725.0f - 1498.0f) * scale;
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = KS::chaseBlissBlack;
    d.knobDiameter = 49.0f;
    d.pointerColours.assign (20, white);
    for (size_t i : { 0u, 2u, 3u, 5u })
        d.pointerColours[i] = yellow;
    d.switchLeversHorizontal = true;
    d.rotaryAsKnob = true; // Sync, Spread, Input Mod: left, up, right (and down-right)
    d.rotaryFirstDeg = -60.0f;
    d.rotaryStepDeg = 60.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchPositionNames = false;
    d.labelColour = white;
    d.inkAt = [] (Pt) { return juce::Colours::transparentBlack; }; // the art prints every name
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (red.brighter (0.12f), 0.0f, 0.0f, red.darker (0.22f), body.getRight(), body.getBottom(), false));
        g.fillRoundedRectangle (body, 11.0f);

        // the printed face: red at the top, magenta at the bottom, ripples over it
        const Rect face = Rect (P (127, 172), P (987, 1852));
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path clip;
            clip.addRoundedRectangle (face, 7.0f);
            g.reduceClipRegion (clip);
            juce::ColourGradient fade (red.withAlpha (0.0f), 0.0f, P (0, 900).y, magenta, 0.0f, P (0, 1720).y, false);
            g.setGradientFill (fade);
            g.fillRect (face);
            static const juce::Path lines = ripples (Rect (P (127, 172), P (987, 1690)), 4.6f, 1.9f, false, 3);
            g.setColour (ripple.withAlpha (0.85f));
            g.strokePath (lines, juce::PathStrokeType (0.8f));
        }

        // the sun behind the name
        {
            const auto c = P (555, 1430);
            const float r = 258.0f * scale;
            juce::Graphics::ScopedSaveState save (g);
            juce::Path sun;
            sun.addEllipse (Rect (2.0f * r, 2.0f * r).withCentre (c));
            g.reduceClipRegion (sun);
            g.setColour (juce::Colour (0xffb62a2f));
            g.fillPath (sun);
            static const juce::Path rays = ripples (Rect (2.0f * r, 2.0f * r + 8.0f).withCentre (c), 3.1f, 1.5f, true, 11);
            g.setColour (yellow);
            g.strokePath (rays, juce::PathStrokeType (1.25f));
        }

        const auto label = font ("Avenir Next", 9.0f, true), small = font ("Avenir Next", 6.2f, true), mode = font ("Avenir Next Condensed", 10.5f, true),
                   option = font ("Avenir Next Condensed", 9.0f, true); // the switch legends: bigger than on the real pedal, to be readable
        auto at = [&] (const char* text, const juce::Font& f, juce::Colour c, float x, float y, float w = 60.0f)
        { print (g, text, f, c, Rect (w, 10.0f).withCentre (P (x, y))); };
        at ("TIME", label, yellow, 252, 447);
        at ("MIX", label, white, 556, 447);
        at ("LENGTH", label, yellow, 859, 447);
        at ("MODIFY", label, yellow, 252, 806);
        at ("CLOCK", label, white, 556, 806);
        at ("MODIFY", label, yellow, 858, 806);
        at ("CROSS", small, ink, 252, 481);
        at ("BALANCE (RAMP)", small, ink, 557, 481, 64.0f);
        at ("FADE", small, ink, 844, 481);
        cycle (g, P (893, 481), 2.0f, ink, 0.7f);
        at ("EQ", small, ink, 252, 842);
        at ("GLUE", small, ink, 557, 842);
        at ("BLEND", small, ink, 841, 842);
        cycle (g, P (899, 842), 2.0f, ink, 0.7f);

        // the CLOCK scale, turned to face its knob on the top steps like the print
        {
            const auto c = P (553, 662);
            const char* marks[] = { "2k", "3k", "4k", "6k", "8k", "12k", "16k", "24k", "32k", "48k", "64k" };
            for (int i = 0; i < 11; ++i)
            {
                const float deg = -135.0f + 27.0f * (float) i, a = juce::degreesToRadians (deg);
                const Pt p (c.x + 31.5f * std::sin (a), c.y - 31.0f * std::cos (a));
                printRotated (g, marks[i], font ("Avenir Next", 5.8f, true), white, Rect (16.0f, 7.0f).withCentre (p), deg < 0.0f ? deg + 90.0f : deg - 90.0f);
            }
        }

        // toggles: each lever leans towards its mode
        auto beside = [&] (const char* text, const juce::Font& f, juce::Colour c, float x, float y)
        { print (g, text, f, c, Rect (60.0f, 13.0f).withCentre (P (x, y))); };
        beside ("SOUP", mode, yellow, 166, 1068);
        beside ("RELAY", mode, yellow, 262, 1068);
        beside ("FLIP", mode, yellow, 350, 1068);
        beside ("SYNC", option, ink, 256, 1126);
        beside ("BURST", mode, yellow, 751, 1068);
        beside ("RADIO", mode, yellow, 853, 1068);
        beside ("MASK", mode, yellow, 949, 1068);
        beside ("INPUT MOD", option, ink, 838, 1126);
        beside ("IN", mode, white, 462, 1068);
        cycle (g, P (526, 1068), 2.9f, white, 1.0f);
        beside ("+IN", mode, white, 573, 1068);
        cycle (g, P (648, 1068), 2.9f, white, 1.0f);
        g.setColour (white);
        auto seg = [&] (float x0, float y0, float x1, float y1) { g.drawLine ({ P (x0, y0), P (x1, y1) }, 0.9f); };
        seg (462, 1091, 462, 1108);
        seg (648, 1091, 648, 1108);
        seg (462, 1108, 528, 1108);
        seg (582, 1108, 648, 1108);
        waves (g, P (555, 1108), 9.5f, white, 0.9f);
        beside ("SPREAD", option, ink, 550, 1148);

        // the wordmark: BAD in white, MOOD in black
        {
            const float y = P (0, 1271).y, h = 74.0f * scale;
            juce::Path bad, mood;
            auto put = [&] (juce::Path& p, char ch, float x0, float x1) { letter (p, ch, P (x0, 0).x, (x1 - x0) * scale, y, h); };
            put (bad, 'B', 176, 244);
            put (bad, 'A', 278, 362);
            put (bad, 'D', 396, 469);
            put (mood, 'M', 521, 600);
            put (mood, 'O', 637, 714);
            put (mood, 'O', 752, 829);
            put (mood, 'D', 869, 942);
            const juce::PathStrokeType stroke (3.9f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
            g.setColour (white);
            g.strokePath (bad, stroke);
            g.setColour (juce::Colour (0xff0d0809));
            g.strokePath (mood, stroke);
        }

        for (auto x : { 278.0f, 555.0f, 836.0f })
            cbmood::bezel (g, P (x, 1498));

        // channel badges beside the stomp switches
        g.setColour (yellow);
        for (auto c : { P (173, 1593), P (934, 1589) })
            g.fillEllipse (Rect (15.0f, 15.0f).withCentre (c));
        waves (g, P (173, 1593), 10.0f, ink, 1.0f);
        cycle (g, P (934, 1589), 4.0f, ink, 1.2f);

        // the Chase Bliss mark
        {
            const auto c = P (556, 1818);
            g.setColour (yellow);
            juce::Path m;
            m.addRectangle (-6.4f, -5.0f, 4.6f, 4.6f);
            m.applyTransform (juce::AffineTransform::rotation (-0.3f).translated (c.x, c.y));
            m.addTriangle (c.x - 6.5f, c.y + 6.0f, c.x - 6.5f, c.y + 0.5f, c.x - 0.5f, c.y + 6.0f);
            m.addPieSegment (c.x - 0.5f, c.y - 6.5f, 14.0f, 12.5f, -juce::MathConstants<float>::pi, 0.0f, 0.35f);
            g.fillPath (m);
        }
    };
    return d;
}
