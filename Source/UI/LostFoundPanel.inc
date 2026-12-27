// Chase Bliss Lost + Found panel. Included by PedalPanels.cpp inside its anonymous namespace
// (uses its Pt / Rect / font / print helpers).

namespace lostfoundart
{
/** Photo pixels (the user's 923 x 2000 screenshot of the product shot) to panel pixels: the
    enclosure's top-left corner is at (127, 428), scaled by 0.355. */
constexpr float scale = 0.355f;
inline Pt P (float x, float y) { return { 2.0f + (x - 127.0f) * scale, 2.0f + (y - 428.0f) * scale }; }

/** A closed blob whose edge runs between two radii: stars, flowers and pillow squares. */
inline juce::Path blob (Pt c, float r, int lobes, float depth, float turn)
{
    juce::Path p;
    for (int i = 0; i < 72; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 72.0f;
        const float rr = r * (1.0f - depth * 0.5f + depth * 0.5f * std::cos ((float) lobes * a));
        const Pt q (c.x + rr * std::sin (a + turn), c.y - rr * std::cos (a + turn));
        if (i == 0)
            p.startNewSubPath (q);
        else
            p.lineTo (q);
    }
    p.closeSubPath();
    return p;
}

/** A regular polygon with `sides` corners, r to the corners, turned by `deg`. */
inline juce::Path polygon (Pt c, float r, int sides, float deg)
{
    juce::Path p;
    p.addPolygon (c, sides, r, juce::degreesToRadians (deg));
    return p;
}

/** The hex nut and chrome ring every toggle and stomp switch sits in is drawn by the controls; this
    is the dark LED bezel. */
inline void bezel (juce::Graphics& g, Pt c)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5a5a5c), c.x - 6.0f, c.y - 10.0f, juce::Colour (0xff0a0a0b), c.x + 6.0f, c.y + 10.0f, false));
    g.fillEllipse (Rect (24.0f, 24.0f).withCentre (c));
    g.setColour (juce::Colour (0xff101011));
    g.fillEllipse (Rect (17.0f, 17.0f).withCentre (c));
}
} // namespace lostfoundart

//==============================================================================
/** Lost + Found, copied from the user's product photo: black box, three knobs over three knobs, the
    left channel in salmon and the right in green, three left-middle-right toggles, cut-paper confetti
    round the LOST + FOUND letters. The plugin's bypass takes the place of the preset toggle between
    the stomp switches. The hidden options and the Swap / Sync dip switches (on the top edge of the
    real pedal) are the small knobs beside their printed names. */
static PanelDesign chaseBlissLostFound()
{
    using namespace lostfoundart;
    static const juce::Colour salmon (0xffd8766c), green (0xff8cb84c), blue (0xff5fc0d8), cream (0xffebe3cf), grey (0xffa5a5a3);
    PanelDesign d;
    d.width = 242;
    d.height = 449;
    d.at = {
        P (243, 543), P (458, 543), P (675, 543),    // L Time, Mix, R Time
        P (243, 803), P (458, 803), P (675, 803),    // L Modify, Blend, R Modify
        P (249, 1016), P (461, 1016), P (673, 1016), // effect toggles and routing
        P (261, 1563), P (662, 1563),                // footswitches
        P (305, 672), P (396, 680), P (614, 672),    // L Alt, Spill, R Alt
        P (324, 930), P (393, 926), P (603, 932),    // L EQ, Glue, R EQ
        P (532, 1133),                               // Spread
        P (350, 478), P (566, 478),                  // Swap, Sync
    };
    d.knobDiameter = 52.0f;
    d.knobDiameters = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 17, 17, 17, 17, 17, 17, 18, 18, 18 };
    d.knobStyle = PanelDesign::KnobStyle::chaseBlissBlack;
    d.pointerColours = { salmon, cream, green, salmon, cream, green, cream, cream, cream, cream, cream,
                         salmon, cream, green, salmon, cream, green, cream, cream, cream };
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -60.0f;
    d.rotaryStepDeg = 40.0f;
    d.bypassAt = P (461, 1535);
    d.ledAt = P (461, 1402);
    d.footswitchLedRise = (1563.0f - 1402.0f) * scale;
    d.ledCaption = false;
    d.screws = false;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.switchPositionNames = false;
    d.switchLeversHorizontal = true;
    d.labelColour = cream;
    d.inkAt = [] (Pt) { return juce::Colours::transparentBlack; }; // the art prints every name
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff30302f), 0.0f, 0.0f, juce::Colour (0xff121211), body.getRight() * 0.4f, body.getBottom(), false));
        g.fillRoundedRectangle (body, 9.0f);

        const auto label = font ("Avenir Next", 9.4f), sub = font ("Avenir Next", 6.6f), tiny = font ("Avenir Next", 5.8f);
        auto word = [&] (const char* text, const juce::Font& f, juce::Colour c, float x, float y)
        { print (g, text, f, c, Rect (64.0f, 12.0f).withCentre (P (x, y))); };

        for (auto [x, c] : { std::pair { 245.0f, salmon }, std::pair { 678.0f, green } })
        {
            word ("TIME", label, c, x, 649);
            word ("ALT", sub, grey, x, 674);
            word ("MODIFY", label, c, x, 906);
            word ("EQ", sub, grey, x, 932);
            word ("A", sub, c, x - 79.0f, 870);
            word ("B", sub, c, x + 76.0f, 870);
            // the two crescents round MODIFY: they swell away from noon
            const auto centre = P (x - 2.0f, 803);
            for (float side : { -1.0f, 1.0f })
            {
                juce::Path arc;
                const float r0 = 79.0f * scale, a0 = juce::degreesToRadians (10.0f), a1 = juce::degreesToRadians (118.0f);
                for (int i = 0; i <= 24; ++i)
                {
                    const float a = a0 + (a1 - a0) * (float) i / 24.0f;
                    const Pt q (centre.x + side * r0 * std::sin (a), centre.y - r0 * std::cos (a));
                    if (i == 0) arc.startNewSubPath (q); else arc.lineTo (q);
                }
                for (int i = 24; i >= 0; --i)
                {
                    const float a = a0 + (a1 - a0) * (float) i / 24.0f, r = r0 + 0.8f + 6.2f * (float) i / 24.0f;
                    arc.lineTo (centre.x + side * r * std::sin (a), centre.y - r * std::cos (a));
                }
                arc.closeSubPath();
                g.setColour (c);
                g.fillPath (arc);
            }
        }
        word ("MIX", label, cream, 461, 649);
        word ("(RAMP)", font ("Avenir Next", 7.0f), cream, 461, 674);
        word ("SPILL", sub, grey, 461, 696);
        word ("BLEND", label, cream, 461, 902);
        word ("GLUE", sub, grey, 461, 928);
        word ("SWAP", tiny, grey, 350, 520);
        word ("SYNC", tiny, grey, 566, 520);

        // confetti
        struct Piece { float x, y, size; int shape; float turn; juce::Colour c; }; // shape: 0 disc, 1 square, 2 hexagon, 3 pentagon, 4 star, 5 flower, 6 capsule
        for (const auto& p : { Piece { 349, 965, 20, 2, 10, blue }, Piece { 573, 1042, 20, 6, -20, green }, Piece { 340, 1119, 20, 0, 0, salmon },
                               Piece { 565, 1125, 18, 0, 0, blue }, Piece { 273, 1168, 26, 1, 18, green }, Piece { 397, 1164, 37, 1, 22, blue },
                               Piece { 501, 1184, 33, 4, 45, green }, Piece { 594, 1174, 36, 1, -15, salmon }, Piece { 717, 1171, 22, 5, 0, green },
                               Piece { 659, 1215, 32, 1, 5, green }, Piece { 238, 1232, 28, 4, 5, salmon }, Piece { 659, 1272, 18, 0, 0, blue },
                               Piece { 725, 1285, 28, 1, 15, salmon }, Piece { 188, 1302, 23, 3, 10, green }, Piece { 265, 1345, 38, 1, 12, blue },
                               Piece { 403, 1382, 33, 2, 20, blue }, Piece { 335, 1416, 29, 0, 0, salmon }, Piece { 526, 1390, 40, 1, -12, green },
                               Piece { 589, 1377, 31, 1, 35, salmon }, Piece { 697, 1373, 25, 3, 20, green }, Piece { 390, 1469, 42, 1, 32, green },
                               Piece { 562, 1449, 33, 1, 12, blue }, Piece { 370, 1547, 21, 5, 0, salmon }, Piece { 563, 1590, 29, 1, 40, green } })
        {
            const auto c = P (p.x, p.y);
            const float r = p.size * scale, turn = juce::degreesToRadians (p.turn);
            g.setColour (p.c);
            switch (p.shape)
            {
                case 0: g.fillEllipse (Rect (r * 2.0f, r * 2.0f).withCentre (c)); break;
                case 1: g.fillPath (polygon (c, r, 4, p.turn + 45.0f)); break;
                case 2: g.fillPath (polygon (c, r, 6, p.turn)); break;
                case 3: g.fillPath (polygon (c, r, 5, p.turn)); break;
                case 4: g.fillPath (blob (c, r, 4, 0.42f, turn)); break;
                case 5: g.fillPath (blob (c, r, 8, 0.14f, turn)); break;
                default:
                {
                    juce::Path capsule;
                    capsule.addRoundedRectangle (Rect (r * 1.8f, r * 2.4f).withCentre (c), r * 0.9f);
                    capsule.applyTransform (juce::AffineTransform::rotation (turn, c.x, c.y));
                    g.fillPath (capsule);
                }
            }
        }

        // toggle legends, over the confetti
        for (auto [text, x] : { std::pair { "1", 214.0f }, std::pair { "2", 250.0f }, std::pair { "3", 289.0f } })
            word (text, label, salmon, x, 1103);
        for (auto [text, x] : { std::pair { "4", 629.0f }, std::pair { "5", 672.0f }, std::pair { "6", 712.0f } })
            word (text, label, green, x, 1103);
        auto route = [&] (float x, int dir)
        {
            const auto c = P (x, 1101);
            const auto f = font ("Avenir Next", 7.6f);
            print (g, "L", f, cream, Rect (8.0f, 10.0f).withCentre (c.translated (-5.2f, 0.0f)));
            print (g, "R", f, cream, Rect (8.0f, 10.0f).withCentre (c.translated (5.2f, 0.0f)));
            g.setColour (cream);
            if (dir == 0)
            {
                g.fillRect (Rect (4.2f, 1.2f).withCentre (c));
                g.fillRect (Rect (1.2f, 4.2f).withCentre (c));
                return;
            }
            juce::Path arrow;
            const float s = 1.8f * (float) dir;
            arrow.addTriangle (c.x - s, c.y - 2.0f, c.x - s, c.y + 2.0f, c.x + s, c.y);
            g.fillPath (arrow);
        };
        route (403, 1);
        route (463, 0);
        route (523, -1);
        word ("SPREAD", sub, grey, 461, 1125);

        // LOST + FOUND: black letters on cream cut-outs
        struct Letter { const char* text; float x, y; int shape; float turn; };
        const auto face = font ("Avenir Next", 19.0f);
        for (const auto& l : { Letter { "L", 316, 1243, 1, 8 }, Letter { "O", 388, 1241, 5, 0 }, Letter { "S", 461, 1246, 1, -4 }, Letter { "T", 535, 1243, 1, 45 },
                               Letter { "+", 606, 1244, 0, 0 }, Letter { "F", 332, 1318, 4, 45 }, Letter { "O", 400, 1315, 1, -28 }, Letter { "U", 475, 1318, 0, 0 },
                               Letter { "N", 545, 1316, 1, 14 }, Letter { "D", 612, 1311, 1, -6 } })
        {
            const auto c = P (l.x, l.y);
            const float r = 34.0f * scale;
            g.setColour (cream);
            if (l.shape == 0)
                g.fillEllipse (Rect (r * 1.75f, r * 1.75f).withCentre (c));
            else if (l.shape == 5)
                g.fillPath (blob (c, r * 1.08f, 8, 0.12f, 0.0f));
            else if (l.shape == 4)
                g.fillPath (blob (c, r * 1.25f, 4, 0.3f, juce::degreesToRadians (l.turn)));
            else
                g.fillPath (polygon (c, r * 1.25f, 4, l.turn + 45.0f));
            print (g, l.text, face, juce::Colour (0xff1a1a19), Rect (24.0f, 18.0f).withCentre (c));
        }

        for (float x : { 263.0f, 461.0f, 660.0f })
            lostfoundart::bezel (g, P (x, 1402));

        // channel badges
        for (auto [text, x, c] : { std::tuple { "L", 197.0f, salmon }, std::tuple { "R", 728.0f, green } })
        {
            const auto at = P (x, 1472);
            g.setColour (c);
            g.fillEllipse (Rect (15.6f, 15.6f).withCentre (at));
            print (g, text, label, juce::Colour (0xff1a1a19), Rect (14.0f, 12.0f).withCentre (at));
        }

        // the Chase Bliss mark
        {
            const auto c = P (461, 1625);
            g.setColour (cream);
            g.fillRect (Rect (c.x - 8.0f, c.y - 0.5f, 7.5f, 7.0f));
            juce::Path wedge;
            wedge.addTriangle (c.x - 8.0f, c.y - 6.0f, c.x - 0.5f, c.y - 8.5f, c.x - 2.0f, c.y - 1.5f);
            g.fillPath (wedge);
            for (float y : { -8.0f, 0.2f })
            {
                juce::Path q;
                q.addPieSegment (c.x + 0.5f, y < 0.0f ? c.y - 8.0f : c.y - 8.0f, 15.0f, 15.0f, juce::MathConstants<float>::pi * (y < 0.0f ? 1.5f : 1.0f),
                                 juce::MathConstants<float>::pi * (y < 0.0f ? 2.0f : 1.5f), 0.45f);
                g.fillPath (q);
            }
        }
    };
    return d;
}
