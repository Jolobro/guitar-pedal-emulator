// Front panels for the Small Stone, Small Clone, Bad Stone and Echoflanger, from the user's
// photos (2026-12-13). Included by PedalPanels.cpp, inside namespace pe, after its helpers.

//==============================================================================
namespace ehxpanels
{
inline void screw (juce::Graphics& g, Pt c)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd2d3d6), c.x - 3, c.y - 3, juce::Colour (0xff6a6c70), c.x + 3, c.y + 3, false));
    g.fillEllipse (c.x - 3.5f, c.y - 3.5f, 7.0f, 7.0f);
    g.setColour (juce::Colour (0xff3a3b3e));
    g.drawLine (c.x - 2.5f, c.y, c.x + 2.5f, c.y, 1.0f);
    g.drawLine (c.x, c.y - 2.5f, c.x, c.y + 2.5f, 1.0f);
}

/** Fills `text` (as a path) stretched to exactly fill `box`. */
inline void fillWord (juce::Graphics& g, const juce::String& text, const juce::Font& f, Rect box, juce::Colour fill,
                      juce::Colour outline = {}, float outlineWidth = 0.0f)
{
    auto p = textPath (text, f, 0.0f, 0.0f);
    const auto b = p.getBounds();
    p.applyTransform (juce::AffineTransform::fromTargetPoints (b.getTopLeft(), box.getTopLeft(), b.getTopRight(), box.getTopRight(),
                                                               b.getBottomLeft(), box.getBottomLeft()));
    if (! outline.isTransparent())
    {
        g.setColour (outline);
        g.strokePath (p, juce::PathStrokeType (outlineWidth, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (fill);
    g.fillPath (p);
}

/** Fine random speckle, for the hammered and worn finishes. */
inline void speckle (juce::Graphics& g, Rect area, int seed, int count, float alpha)
{
    juce::Random rng (seed);
    for (int i = 0; i < count; ++i)
    {
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (alpha * (0.4f + 0.6f * rng.nextFloat())));
        const auto s = 0.8f + 1.4f * rng.nextFloat();
        g.fillRect (area.getX() + rng.nextFloat() * area.getWidth(), area.getY() + rng.nextFloat() * area.getHeight(), s, s);
    }
}

/** The reissue "classic" EHX box shared by the Small Stone and Small Clone: a black control plate
    on top (jack legends, the slide switch, Rate with its tick scale, STATUS LED), a coloured
    name plate in a black frame round the footswitch, and the black ELECTRO-HARMONIX plate at the foot.
    Layout from the Small Stone photo; 250 x 376. */
inline PanelDesign classicBox (const juce::String& switchName, std::function<void (juce::Graphics&)> namePlate)
{
    PanelDesign d;
    d.width = 250;
    d.height = 376;
    d.at = { { 126, 70 }, { 59, 78 } }; // Rate, then the switch (Color / Depth)
    d.bypassAt = { 126, 272 };
    d.ledAt = Pt (190, 72);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::ehx;
    d.knobDiameter = 50.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slide;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = juce::Colour (0xffececec);
    d.art = [switchName, namePlate] (juce::Graphics& g, Rect body)
    {
        static const juce::Colour plate (0xff19191b), legend (0xffefefef);
        speckle (g, body, 4800, 700, 0.05f);

        // control plate
        const Rect top (7, 4, 236, 124);
        g.setColour (plate);
        g.fillRoundedRectangle (top, 6.0f);
        speckle (g, top.reduced (3.0f), 11, 120, 0.06f);
        const auto label = font ("Helvetica Neue", 10.5f);
        print (g, "OUTPUT", label, legend, { 22, 8, 60, 12 });
        print (g, "9V", label, legend, { 110, 8, 32, 12 });
        print (g, "INPUT", label, legend, { 182, 8, 56, 12 });
        print (g, switchName, label, legend, { 24, 43, 52, 12 });
        print (g, "RATE", label, legend, { 96, 112, 60, 12 });
        print (g, "STATUS", font ("Helvetica Neue", 9.0f), legend, { 186, 94, 52, 11 });
        // the Rate scale: dashes round the knob
        for (int i = 0; i < 11; ++i)
        {
            const auto a = juce::degreesToRadians (-140.0f + 28.0f * (float) i);
            const Pt dir (std::sin (a), -std::cos (a));
            g.setColour (legend.withAlpha (0.9f));
            g.drawLine (juce::Line<float> (Pt (126, 70) + dir * 33.0f, Pt (126, 70) + dir * 38.0f), 1.4f);
        }
        screw (g, { 59, 33 });  // the slide switch's screws
        screw (g, { 59, 121 });
        screw (g, { 15, 91 });
        screw (g, { 236, 91 });

        // name plate in its black frame
        const Rect frame (7, 138, 236, 168);
        g.setColour (plate);
        g.fillRoundedRectangle (frame, 6.0f);
        namePlate (g);
        screw (g, { 15, 290 });
        screw (g, { 236, 290 });

        // maker's plate
        const Rect foot (7, 316, 236, 56);
        g.setColour (plate);
        g.fillRoundedRectangle (foot, 5.0f);
        const auto logo = juce::Font (juce::FontOptions ("Helvetica Neue", 15.0f, juce::Font::plain));
        print (g, "ELECTRO", logo, legend, { 20, 332, 96, 16 }, juce::Justification::centredRight);
        print (g, "HARMONIX", logo, legend, { 136, 332, 100, 16 }, juce::Justification::centredLeft);
        g.setColour (legend); // the boxed EH mark between the words
        g.drawRect (Rect (119, 333, 14, 14), 1.2f);
        print (g, "EH", font ("Helvetica Neue", 7.0f), legend, { 119, 333, 14, 14 });
        print (g, "MADE IN USA", font ("Helvetica Neue", 6.0f, false), legend.withAlpha (0.8f), { 96, 353, 60, 8 });
    };
    return d;
}
} // namespace ehxpanels

//==============================================================================
/** Small Stone EH4800 (the NYC reissue of the 70s box): red name plate, white block letters. */
static PanelDesign smallStone()
{
    return ehxpanels::classicBox ("COLOR", [] (juce::Graphics& g)
    {
        static const juce::Colour red (0xffd7262b);
        const Rect plate (17, 150, 216, 144);
        g.setGradientFill (juce::ColourGradient (red.brighter (0.08f), 0, plate.getY(), red.darker (0.12f), 0, plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 4.0f);
        const auto heavy = font ("Arial Black", 40.0f);
        ehxpanels::fillWord (g, "SMALL", heavy, { 30, 172, 190, 28 }, juce::Colours::white, juce::Colour (0xff5a0d10), 2.0f);
        ehxpanels::fillWord (g, "STONE", heavy, { 30, 205, 190, 28 }, juce::Colours::white, juce::Colour (0xff5a0d10), 2.0f);
        ehxpanels::fillWord (g, "EH4800 PHASE SHIFTER", font ("Helvetica Neue", 20.0f, false), { 38, 237, 174, 8 }, juce::Colours::white);
    });
}

/** Small Clone EH4600 (reissue): purple name plate, lavender letters set to the left. */
static PanelDesign smallClone()
{
    auto d = ehxpanels::classicBox ("DEPTH", [] (juce::Graphics& g)
    {
        static const juce::Colour purple (0xff5b2c8f), lavender (0xffd9d7f4);
        const Rect plate (17, 150, 216, 144);
        g.setGradientFill (juce::ColourGradient (purple.brighter (0.1f), 0, plate.getY(), purple.darker (0.15f), 0, plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 4.0f);
        const auto heavy = font ("Arial Black", 40.0f);
        ehxpanels::fillWord (g, "SMALL", heavy, { 28, 162, 164, 28 }, lavender, juce::Colour (0xff2a1046), 2.0f);
        ehxpanels::fillWord (g, "CLONE", heavy, { 28, 195, 172, 28 }, lavender, juce::Colour (0xff2a1046), 2.0f);
        ehxpanels::fillWord (g, "EH 4600 FULL-CHORUS", font ("Helvetica Neue", 20.0f, false), { 30, 228, 168, 9 }, lavender);
    });
    d.bypassAt = { 80, 268 };
    return d;
}

//==============================================================================
/** Bad Stone (Nano reissue), from the user's photo: hammered silver, big smooth black knobs,
    the Auto/Manual mini toggle, orange "bad stone", black lower half with the footswitch and an amber LED.
    Photo pixels scaled by 0.2234 from the enclosure's corner. */
static PanelDesign badStone()
{
    static const juce::Colour ink (0xff141414), orange (0xffe2621d);
    PanelDesign d;
    d.width = 228;
    d.height = 440;
    d.at = { { 51, 64 }, { 115, 132 }, { 179, 64 }, { 112, 194 } }; // Rate, Feedback, Manual Shift, Auto/Manual
    d.bypassAt = { 113, 298 };
    d.ledAt = Pt (166, 298);
    d.ledCaption = false;
    d.ledAmber = true;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::smoothBlack;
    d.knobDiameter = 58.0f;
    d.switchStyle = PanelDesign::SwitchStyle::batHorizontal;
    d.switchOnLeft = true; // Auto (the "on" position) is on the left
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        ehxpanels::speckle (g, body, 1975, 2600, 0.09f); // hammered finish

        // the printed border round the upper half, open at the foot for AMP / INPUT
        juce::Path border;
        border.startNewSubPath (12, 208);
        border.lineTo (12, 24);
        border.quadraticTo (12, 13, 23, 13);
        border.lineTo (205, 13);
        border.quadraticTo (216, 13, 216, 24);
        border.lineTo (216, 208);
        g.setColour (ink);
        g.strokePath (border, juce::PathStrokeType (2.2f));

        const auto label = juce::Font (juce::FontOptions ("Avenir Next", 12.5f, juce::Font::bold));
        print (g, "RATE", label, ink, { 16, 102, 70, 14 });
        print (g, "MANUAL", label, ink, { 140, 101, 80, 14 });
        print (g, "SHIFT", label, ink, { 140, 113, 80, 14 });
        print (g, "FEEDBACK", label, ink, { 70, 168, 90, 14 });
        print (g, "AUTO", label, ink, { 52, 187, 40, 14 }, juce::Justification::centredRight);
        print (g, "MANUAL", label, ink, { 132, 187, 60, 14 }, juce::Justification::centredLeft);
        // 9V and the centre-negative symbol
        print (g, "9V", font ("Avenir Next", 10.0f), ink, { 92, 22, 18, 12 }, juce::Justification::centredRight);
        g.setColour (ink);
        g.drawEllipse (Rect (113, 23, 10, 10), 1.3f);
        g.fillRect (Rect (115.5f, 27.4f, 5.0f, 1.3f));
        print (g, "+", font ("Avenir Next", 10.0f), ink, { 123, 21, 8, 12 });

        printRotated (g, "AMP", font ("Avenir Next", 9.0f), ink, { 1, 216, 30, 11 }, -90.0f);
        printRotated (g, "INPUT", font ("Avenir Next", 9.0f), ink, { 196, 216, 36, 11 }, -90.0f);
        ehxpanels::fillWord (g, "bad stone", juce::Font (juce::FontOptions ("Arial Rounded MT Bold", 40.0f, juce::Font::plain)),
                             { 25, 210, 180, 27 }, orange);

        // black lower half
        juce::Path black;
        black.addRoundedRectangle (12.0f, 241.0f, 204.0f, 184.0f, 6.0f, 6.0f, false, false, true, true);
        g.setColour (juce::Colour (0xff141415));
        g.fillPath (black);
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (black);
            ehxpanels::speckle (g, { 12, 241, 204, 184 }, 77, 500, 0.05f);
        }
        print (g, "phase shifter", juce::Font (juce::FontOptions ("Avenir Next", 20.0f, juce::Font::plain)), juce::Colour (0xffd9d9d9),
               { 30, 243, 168, 22 });
        print (g, "electro-harmonix", juce::Font (juce::FontOptions ("Baskerville", 25.0f, juce::Font::plain)), juce::Colour (0xffcfcfcf),
               { 18, 362, 192, 30 });
    };
    return d;
}

//==============================================================================
/** Echoflanger EH-1311 (1977), from the user's photo, with the reissue's Chorus + Flange added to
    the Mode list. Drawn in the photo's (cropped) pixels, scaled by 0.41: X = (x + 20) * 0.41,
    Y = (y - 15) * 0.41. Knurled black knobs in printed rings, a chrome-capped Tune, the black
    stripes wrapping round the "echoflanger" pill. */
static PanelDesign echoflanger()
{
    static const juce::Colour ink (0xff17171a);
    static constexpr float s = 0.41f, ox = 20.0f, oy = -15.0f;
    static const auto P = [] (float x, float y) { return Pt ((x + ox) * s, (y + oy) * s); };
    static const Pt fb (612, 185), rate (838, 185), width (838, 400), tune (838, 617), mode (612, 617);
    static constexpr float ringR = 75.0f;
    static const float modeFirst = -35.0f, modeStep = -23.0f;

    using KS = PanelDesign::KnobStyle;
    PanelDesign d;
    d.width = 412;
    d.height = 318;
    d.at = { P (fb.x, fb.y), P (rate.x, rate.y), P (width.x, width.y), P (tune.x, tune.y), P (mode.x, mode.y), P (835, 88) };
    d.bypassAt = P (160, 620);
    d.ledAt = P (165, 95);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = KS::ehx;
    d.knobStyles = { KS::ehx, KS::ehx, KS::ehx, KS::chromeCap, KS::ehx, KS::ehx };
    d.knobDiameter = 44.0f;
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = modeFirst;
    d.rotaryStepDeg = modeStep;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal; // Blend: off left, on right
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // worn stainless: faint horizontal grain
        juce::Random rng (1311);
        for (float y = body.getY(); y < body.getBottom(); y += 1.0f)
        {
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.015f + 0.03f * rng.nextFloat()));
            g.drawHorizontalLine ((int) y, body.getX(), body.getRight());
        }

        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::translation (ox, oy).scaled (s));
        g.setColour (ink);

        // the stripes: each a band wrapping round the left end of the title pill like a "C"
        const Pt cc (90, 397);
        const float half = 11.0f;
        for (int i = 0; i < 6; ++i)
        {
            const auto R = 103.0f + 38.5f * (float) i;
            const auto topEnd = 455.0f + 10.0f * (float) i, botEnd = 390.0f - 10.0f * (float) i - (i == 5 ? 5.0f : 0.0f);
            juce::Path band;
            band.startNewSubPath (topEnd, cc.y - R - half);
            band.lineTo (cc.x, cc.y - R - half);
            band.addCentredArc (cc.x, cc.y, R + half, R + half, 0.0f, 0.0f, -juce::MathConstants<float>::pi);
            band.lineTo (botEnd, cc.y + R + half);
            band.lineTo (botEnd, cc.y + R - half);
            band.lineTo (cc.x, cc.y + R - half);
            band.addCentredArc (cc.x, cc.y, R - half, R - half, 0.0f, -juce::MathConstants<float>::pi, 0.0f);
            band.lineTo (topEnd, cc.y - R + half);
            band.closeSubPath();
            g.fillPath (band);
        }

        // the title pill
        g.drawRoundedRectangle (Rect (25, 325, 693, 145), 72.0f, 10.0f);
        ehxpanels::fillWord (g, "echoflanger", font ("Futura", 60.0f), { 70, 362, 610, 66 }, ink);

        // printed rings with ticks, and the bracketed names under them
        const auto label = font ("Helvetica Neue", 21.0f);
        auto ring = [&] (Pt c, const char* name)
        {
            g.drawEllipse (c.x - ringR, c.y - ringR, ringR * 2.0f, ringR * 2.0f, 3.0f);
            for (int k = -3; k <= 3; ++k)
            {
                const auto a = juce::degreesToRadians (45.0f * (float) k);
                const Pt dir (std::sin (a), -std::cos (a));
                g.drawLine (juce::Line<float> (c + dir * (ringR - 9.0f), c + dir * (ringR + 9.0f)), 3.0f);
            }
            g.drawLine (c.x, c.y + ringR, c.x, c.y + ringR + 32.0f, 3.0f);
            g.drawLine (c.x, c.y + ringR + 32.0f, c.x + 110.0f, c.y + ringR + 32.0f, 3.0f);
            print (g, name, label, ink, { c.x + 8.0f, c.y + ringR + 6.0f, 110.0f, 24.0f }, juce::Justification::centredLeft);
        };
        ring (fb, "FEEDBACK");
        ring (rate, "RATE");
        ring (width, "WIDTH");
        ring (tune, "TUNE");
        ring (mode, "MODE");

        // the Mode list, each name underlined and led to its spot on the ring
        const char* modes[] = { "FILTER MATRIX", "FLANGE", "CHORUS + FLANGE", "CHORUS", "SLAP BACK" };
        for (int i = 0; i < 5; ++i)
        {
            const auto y = 505.0f + 44.0f * (float) i;
            print (g, modes[i], font ("Helvetica Neue", 19.0f), ink, { 398, y - 10.0f, 170, 22 }, juce::Justification::centredLeft);
            const auto a = juce::degreesToRadians (modeFirst + modeStep * (float) i);
            const auto onRing = mode + Pt (std::sin (a), -std::cos (a)) * ringR;
            g.drawLine (398.0f, y + 13.0f, 512.0f, y + 13.0f, 2.2f);
            g.drawLine (512.0f, y + 13.0f, onRing.x, onRing.y, 2.2f);
        }

        // the top edge: power switch, jacks and Blend slide seen from above, and their legends
        auto jack = [&] (float x)
        {
            const Pt c (x, 32);
            juce::Path nut;
            nut.addPolygon (c, 6, 22.0f, 0.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4e5e7), c.x, c.y - 20, juce::Colour (0xff6c6e72), c.x, c.y + 20, false));
            g.fillPath (nut);
            g.setColour (juce::Colour (0xff121213));
            g.fillEllipse (c.x - 12.0f, c.y - 12.0f, 24.0f, 24.0f);
        };
        for (auto x : { 360.0f, 515.0f, 668.0f })
            jack (x);
        g.setColour (ink);
        g.fillRoundedRectangle (Rect (150, 22, 50, 20), 3.0f);
        const auto small = font ("Helvetica Neue", 21.0f);
        print (g, "POWER", small, ink, { 78, 52, 100, 24 });
        print (g, "EFFECT OUT", small, ink, { 230, 52, 130, 24 });
        print (g, "DIRECT OUT", small, ink, { 405, 52, 130, 24 });
        print (g, "INPUT", small, ink, { 560, 52, 100, 24 });
        print (g, "BLEND ON", small, ink, { 770, 52, 130, 24 });

        // maker's marks
        ehxpanels::fillWord (g, "electro-harmonix", juce::Font (juce::FontOptions ("Baskerville", 40.0f, juce::Font::plain)),
                             { 22, 728, 300, 34 }, ink);
        print (g, juce::String (juce::CharPointer_UTF8 ("MADE IN NEW YORK CITY \xc2\xb7 U.S.A.")), font ("Helvetica Neue", 19.0f), ink, { 398, 738, 290, 24 },
               juce::Justification::centredLeft);
    };
    return d;
}
