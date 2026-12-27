// Crowther Hot Cake and Fulltone OCD panels, laid out from product photos (2026-12-16).
// Included by PedalPanels.cpp.

/** Text stretched to fill the band between two curves, like hand lettering bent round a circle.
    u runs -1..1 from x0 to x1; top(u) and bottom(u) are the band's edges. */
static juce::Path bentText (const juce::String& text, const juce::Font& f, float x0, float x1,
                            const std::function<float (float)>& top, const std::function<float (float)>& bottom)
{
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (f, text, 0.0f, 0.0f);
    juce::Path flat, bent;
    glyphs.createPath (flat);
    const auto b = flat.getBounds();
    auto map = [&] (float x, float y)
    {
        const auto s = (x - b.getX()) / b.getWidth(), t = (y - b.getY()) / b.getHeight(), u = 2.0f * s - 1.0f;
        return Pt (x0 + s * (x1 - x0), top (u) + t * (bottom (u) - top (u)));
    };
    juce::PathFlatteningIterator it (flat, {}, 0.1f);
    bool open = false;
    while (it.next())
    {
        if (! open)
            bent.startNewSubPath (map (it.x1, it.y1));
        open = true;
        // long straight edges bend too
        for (int i = 1; i <= 6; ++i)
            bent.lineTo (map (it.x1 + (it.x2 - it.x1) * (float) i / 6.0f, it.y1 + (it.y2 - it.y1) * (float) i / 6.0f));
        if (it.closesSubPath || it.isLastInSubpath())
        {
            bent.closeSubPath();
            open = false;
        }
    }
    bent.setUsingNonZeroWinding (flat.isUsingNonZeroWinding());
    return bent;
}

/** Cream box, three black knobs in a triangle, the two mini toggles either side of Presence. The
    switches and their places are today's Hot Cake; the second one is labelled Bluesberry because that
    is the mode of the 2008 circuit modelled here (the newer pedal's is "Cream"). */
static PanelDesign hotCake()
{
    static const juce::Colour ink (0xff17181c);
    PanelDesign d;
    d.width = 236;
    d.height = 436;
    d.at = { { 57, 117 }, { 117, 54 }, { 178, 117 }, { 50, 48 }, { 182, 48 } }; // Level, Presence, Drive, XLF, Bluesberry
    d.bypassAt = { 118, 309 };
    d.ledAt = Pt (121, 241); // in the O of HOT
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::ehx;
    d.knobDiameter = 70.0f;
    d.switchText = juce::Colours::transparentBlack; // up = on, under its name
    d.switchSize = { 40.0f, 50.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect)
    {
        const auto labels = font ("Helvetica Neue", 13.0f);
        print (g, "XLF", labels, ink, { 20, 6, 60, 14 });
        print (g, "BLUESBERRY", font ("Helvetica Neue", 11.0f), ink, { 140, 7, 70, 14 }, juce::Justification::centredRight);
        print (g, "LEVEL", labels, ink, { 22, 157, 70, 15 });
        print (g, "DRIVE", labels, ink, { 143, 157, 70, 15 });
        print (g, "PRESENCE", font ("Helvetica Neue", 10.0f), ink, { 88, 148, 60, 12 });
        const auto small = font ("Helvetica Neue", 10.5f);
        print (g, "OUTPUT", small, ink, { 8, 208, 56, 13 });
        print (g, "INPUT", small, ink, { 174, 208, 54, 13 });
        g.setColour (ink);
        g.drawArrow ({ 48, 229, 24, 229 }, 1.6f, 7.0f, 7.0f);
        g.drawArrow ({ 213, 229, 189, 229 }, 1.6f, 7.0f, 7.0f);

        const auto hand = font ("Herculanum", 40.0f);
        auto letter = [&g] (const juce::Path& p)
        {
            g.fillPath (p);
            g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); // bolder than the font
        };
        letter (bentText ("HOT", hand, 66, 170, [] (float u) { return 215.0f + 11.0f * u * u; },
                              [] (float u) { return 266.0f + 24.0f * u * u; }));
        letter (bentText ("CAKE", hand, 56, 181, [] (float u) { return 346.0f - 18.0f * u * u; },
                              [] (float u) { return 395.0f - 26.0f * u * u; }));
        print (g, "NZ", small, ink, { 98, 412, 40, 13 });
    };
    return d;
}

/** Cream box, three pointer knobs each with a "more" arrow round it, the HP / LP toggle and LED
    between the top two, the brushed logo. */
static PanelDesign fulltoneOCD()
{
    static const juce::Colour ink (0xff15151a);
    PanelDesign d;
    d.width = 240;
    d.height = 440;
    d.at = { { 58, 88 }, { 182, 88 }, { 120, 170 }, { 120, 41 } }; // Volume, Drive, Tone, HP/LP
    d.bypassAt = { 120, 335 };
    d.ledAt = Pt (120, 96);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::barGrip;
    d.knobDiameter = 70.0f;
    d.switchText = juce::Colours::transparentBlack; // the art prints HP and LP
    d.switchSize = { 40.0f, 50.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect)
    {
        const auto hand = font ("Comic Sans MS", 16.0f);
        print (g, "Volume", hand, ink, { 18, 18, 72, 20 });
        print (g, "Drive", hand, ink, { 154, 18, 64, 20 });
        print (g, "Tone", hand, ink, { 166, 164, 56, 20 });
        print (g, "HP", font ("Comic Sans MS", 12.0f), ink, { 106, 2, 28, 13 });
        print (g, "LP", font ("Comic Sans MS", 12.0f), ink, { 106, 67, 28, 13 });

        // the arrows round the knobs, over the part of the turn they can make
        g.setColour (ink);
        for (auto c : { Pt (58, 88), Pt (182, 88), Pt (120, 170) })
        {
            const auto r = 40.5f, from = juce::degreesToRadians (-135.0f), to = juce::degreesToRadians (128.0f);
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, from, to, true);
            g.strokePath (arc, juce::PathStrokeType (1.8f));
            juce::Path head;
            head.addTriangle (-4.5f, 0.0f, 4.5f, 0.0f, 0.0f, 10.0f);
            const auto tip = c.getPointOnCircumference (r, to - 0.1f);
            g.fillPath (head, juce::AffineTransform::rotation (to - juce::MathConstants<float>::halfPi).translated (tip));
        }

        // the brushed logo
        const auto logo = juce::Drawable::parseSVGPath (
            "M76 224 C50 214 26 236 23 264 C20 292 42 304 62 294 C84 283 94 256 90 238 C88 230 83 226 76 224 Z "
            "M71 236 C77 243 70 268 58 279 C48 287 40 280 42 266 C45 248 60 232 71 236 Z "
            "M141 226 C118 216 96 240 95 266 C94 292 112 302 132 291 C140 286 145 280 147 273 C141 270 137 271 134 274 "
            "C124 284 113 280 114 264 C115 248 126 235 133 240 C136 243 133 248 131 252 C139 255 148 250 150 242 C151 234 148 229 141 226 Z "
            "M152 232 C172 216 206 216 215 236 C224 262 200 294 165 298 C158 299 153 297 154 290 L161 246 C157 246 152 247 149 248 C148 242 149 236 152 232 Z "
            "M180 238 L173 281 C190 277 201 258 196 244 C193 238 187 237 180 238 Z");
        auto p = logo;
        p.setUsingNonZeroWinding (false);
        g.fillPath (p);
        print (g, juce::String::fromUTF8 ("\xc2\xae"), font ("Helvetica Neue", 10.0f), ink, { 208, 291, 14, 12 });
        print (g, "Fulltone", font ("Brush Script MT", 42.0f, false), ink, { 40, 378, 160, 48 });
        print (g, juce::String::fromUTF8 ("\xc2\xae"), font ("Helvetica Neue", 10.0f), ink, { 163, 408, 14, 12 });
    };
    return d;
}
