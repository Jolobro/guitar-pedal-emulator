// Front panels for the Small Stone, Small Clone, Bad Stone and Echoflanger, from the user's
// photos (2026-12-13), and the Double Muff (2026-12-14), which shares the Bad Stone's Nano box. Included by PedalPanels.cpp, inside namespace pe, after its helpers.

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
/** Double Muff (Nano), from the user's photo: hammered silver, a black plate with a thin white
    border, MUFF 1 / MUFF 2 smooth black knobs, the SINGLE/DOUBLE mini toggle, the red field with
    "DOUBLE MUFF" in white block letters, red LED, and the EH nano badge at the foot.
    Photo pixels: X = (x - 452) * 0.3276, Y = (y - 190) * 0.3276. */
static PanelDesign doubleMuff()
{
    static const juce::Colour black (0xff141414), white (0xfff2f2f0), red (0xffe23a2a);
    PanelDesign d;
    d.width = 228;
    d.height = 414;
    d.at = { { 58, 92 }, { 165, 94 }, { 111, 171 } }; // Muff 1, Muff 2, Single/Double
    d.bypassAt = { 111, 292 };
    d.ledAt = Pt (56, 290);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::smoothBlack;
    d.knobDiameter = 70.0f;
    d.switchStyle = PanelDesign::SwitchStyle::batHorizontal;
    d.switchOnLeft = false; // Double (the "on" position) is on the right
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = white;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        ehxpanels::speckle (g, body, 2010, 2600, 0.09f); // hammered finish

        // black plate, its thin white border
        g.setColour (black);
        g.fillRoundedRectangle (7.0f, 8.0f, 214.0f, 332.0f, 9.0f);
        g.setColour (white);
        g.drawRoundedRectangle (12.0f, 13.0f, 204.0f, 322.0f, 6.0f, 1.4f);

        // red field: its top steps up under DOUBLE, outlined in white
        juce::Path field;
        field.startNewSubPath (19, 197);
        field.lineTo (86, 197);
        field.lineTo (86, 188);
        field.lineTo (201, 188);
        field.lineTo (201, 329);
        field.lineTo (19, 329);
        field.closeSubPath();
        g.setColour (red);
        g.fillPath (field);
        g.setColour (white);
        g.strokePath (field, juce::PathStrokeType (1.3f));

        // AMP / INPUT sit in gaps in the white border
        g.setColour (black);
        g.fillRect (Rect (9, 194, 7, 30));
        g.fillRect (Rect (212, 192, 7, 38));
        printRotated (g, "AMP", font ("Avenir Next", 8.5f), white, { -1, 203, 26, 11 }, -90.0f);
        printRotated (g, "INPUT", font ("Avenir Next", 8.5f), white, { 197, 205, 30, 11 }, -90.0f);

        // DOUBLE, then MUFF with its black block shadow down and to the left
        const auto block = juce::Font (juce::FontOptions ("Arial Black", 40.0f, juce::Font::plain));
        ehxpanels::fillWord (g, "DOUBLE", block, { 95, 191, 97, 14 }, white, black, 2.4f);
        for (float t = 1.0f; t <= 6.0f; t += 1.0f) // extruded block shadow
            ehxpanels::fillWord (g, "MUFF", block, { 32 - t, 206 + 1.1f * t, 168, 52 }, black, black, 2.0f);
        ehxpanels::fillWord (g, "MUFF", block, { 32, 206, 168, 52 }, white, black, 2.0f);

        const auto label = juce::Font (juce::FontOptions ("Avenir Next", 12.5f, juce::Font::bold));
        print (g, "MUFF 1", label, white, { 27, 47, 70, 14 });
        print (g, "MUFF 2", label, white, { 127, 47, 70, 14 });
        print (g, "SINGLE", label, white, { 30, 165, 60, 14 }, juce::Justification::centredRight);
        print (g, "DOUBLE", label, white, { 132, 165, 70, 14 }, juce::Justification::centredLeft);
        // 9V and the centre-negative symbol
        print (g, "9V", font ("Avenir Next", 10.0f), white, { 89, 27, 18, 12 }, juce::Justification::centredRight);
        g.setColour (white);
        g.drawEllipse (Rect (109, 28, 10, 10), 1.3f);
        g.fillRect (Rect (111.5f, 32.4f, 5.0f, 1.3f));
        print (g, "+", font ("Avenir Next", 10.0f), white, { 119, 26, 8, 12 });

        // EH nano badge and MADE IN NYC, USA on the bare metal
        g.setColour (black);
        g.fillRect (Rect (45, 366, 121, 25));
        g.setColour (white);
        g.fillRect (Rect (47.5f, 368.5f, 30, 20));
        ehxpanels::fillWord (g, "EH", juce::Font (juce::FontOptions ("Arial Black", 20.0f, juce::Font::plain)), { 50, 371, 25, 15 }, black);
        ehxpanels::fillWord (g, "nano", juce::Font (juce::FontOptions ("Arial Rounded MT Bold", 24.0f, juce::Font::plain)), { 84, 369, 76, 17 }, white);
        print (g, "MADE IN NYC, USA", font ("Avenir Next", 9.5f), black, { 44, 395, 130, 12 });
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

//==============================================================================
/** Micro Synthesizer, the XO reissue, from the user's photo (2026-12-14): a white-rimmed black
    box. Ten slide pots with white pill caps sit in white-ruled sections (TRIGGER | VOICE MIX |
    ATTACK DELAY | FILTER SWEEP), each with its name printed sideways and a ladder of white lines
    behind it. Purple stripe blocks frame the outlined MICRO / solid SYNTH logo, with the
    electro-harmonix script and the LED above the centre footswitch. Photo pixels scaled by 0.6.
    The internal GAIN TRIM sits bottom left as a trimpot so it can be set and automated. */
static PanelDesign microSynth()
{
    static const juce::Colour black (0xff0c0c0d), white (0xfff2f2ef), purple (0xff5b3fae), lilac (0xff8466d8);
    static const std::array<float, 10> xs { 51.6f, 88.8f, 127.8f, 166.8f, 205.8f, 244.2f, 283.2f, 322.8f, 361.8f, 400.2f };
    constexpr float faderY = 123.3f, travel = 99.0f;
    PanelDesign d;
    d.width = 450;
    d.height = 377;
    for (auto x : xs)
        d.at.push_back ({ x, faderY });
    d.at.push_back ({ 40, 351 }); // Gain Trim (internal)
    d.bypassAt = { 225.6f, 312.0f };
    d.ledAt = Pt (227, 243);
    d.ledCaption = false;
    d.screws = false;
    d.jacks = 0;
    d.knobStyle = PanelDesign::KnobStyle::fader;
    d.knobDiameter = 13.0f;
    d.faderTravel = travel;
    d.faderCapHeight = 22.0f;
    d.faderCap = juce::Colour (0xfff4f4f1);
    d.faderSlot = false;
    d.knobStyles = std::vector<PanelDesign::KnobStyle> (10, PanelDesign::KnobStyle::fader);
    d.knobStyles.push_back (PanelDesign::KnobStyle::trimmer);
    d.knobDiameters = std::vector<float> (10, 13.0f);
    d.knobDiameters.push_back (18.0f);
    d.printKnobLabels = false;
    d.labelColour = white;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // white enclosure rim round a black panel
        g.setColour (juce::Colour (0xffe4e4e1));
        g.fillRoundedRectangle (body, 9.0f);
        const auto panel = body.reduced (6.0f);
        g.setColour (black);
        g.fillRoundedRectangle (panel, 6.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (panel.toNearestInt());

        // power legend: 9V, then the centre-negative polarity mark
        print (g, "9V", font ("Helvetica Neue", 7.5f), white, { 206, 20, 16, 10 }, juce::Justification::centredRight);
        g.setColour (white);
        g.drawEllipse (Rect (224, 21, 8, 8), 0.9f);
        g.fillEllipse (Rect (226.5f, 23.5f, 3, 3));
        print (g, "+", font ("Helvetica Neue", 8.0f), white, { 231, 19, 8, 11 });

        // the ruled sections
        const struct { float x0, x1; const char* title; } sections[] = {
            { 10.8f, 61.8f, "" }, { 64.2f, 217.2f, "VOICE MIX" }, { 219.6f, 255.0f, "" }, { 258.0f, 439.8f, "FILTER SWEEP" } };
        constexpr float top = 37.0f, bottom = 193.0f;
        for (const auto& s : sections)
        {
            juce::Path box;
            box.startNewSubPath (s.x0, bottom);
            box.lineTo (s.x0, top);
            box.lineTo (s.x1, top);
            box.lineTo (s.x1, bottom);
            g.setColour (white);
            g.strokePath (box.createPathWithRoundedCorners (5.0f), juce::PathStrokeType (1.3f));
            for (int i = 0; i <= 10; ++i)
            {
                const auto y = 73.8f + 9.9f * (float) i;
                g.drawLine (s.x0 + 2.0f, y, s.x1 - 2.0f, y, 1.0f);
            }
            if (*s.title != 0)
                print (g, s.title, font ("Helvetica Neue", 8.5f), white, { s.x0, 43, s.x1 - s.x0, 12 });
        }
        g.drawLine (panel.getX(), bottom, panel.getRight(), bottom, 1.3f);

        // slots, then each name printed sideways on a black patch cut out of the ladder
        const char* names[] = { "TRIGGER", "SUB OCTAVE", "GUITAR", "OCTAVE", "SQUARE WAVE", "ATTACK DELAY",
                                "RESONANCE", "START FREQ", "STOP FREQ", "RATE" };
        const auto nameFont = font ("Helvetica Neue", 7.4f);
        for (size_t i = 0; i < xs.size(); ++i)
        {
            const auto x = xs[i];
            const Rect slot (x - 3.6f, 63.0f, 7.2f, 121.0f);
            g.setColour (juce::Colour (0xff000000));
            g.fillRoundedRectangle (slot.expanded (1.6f), 3.0f);
            g.setColour (juce::Colour (0xff3a3a3d));
            g.drawRoundedRectangle (slot.expanded (1.6f), 3.0f, 0.8f);
            g.setColour (juce::Colour (0xff17171a));
            g.fillRoundedRectangle (slot.reduced (2.2f, 2.0f), 1.5f);

            const auto w = juce::GlyphArrangement::getStringWidth (nameFont, names[i]) + 6.0f;
            const Rect label (x - 14.4f - w * 0.5f, 117.0f, w, 10.0f); // laid flat, then turned
            {
                juce::Graphics::ScopedSaveState turn (g);
                g.addTransform (juce::AffineTransform::rotation (-juce::MathConstants<float>::halfPi, label.getCentreX(), label.getCentreY()));
                g.setColour (black);
                g.fillRect (label);
                print (g, names[i], nameFont, white, label);
            }
        }
        // the 0 / 5 / 10 scale right of RATE
        const auto nums = font ("Helvetica Neue", 7.5f);
        for (auto [n, y] : { std::pair { "10", 73.8f }, std::pair { "5", 123.3f }, std::pair { "0", 172.8f } })
        {
            const Rect r (419.0f, y - 5.0f, 15.0f, 10.0f);
            g.setColour (black);
            g.fillRect (r);
            print (g, n, nums, white, r);
        }

        // purple stripe blocks: thick-to-thin above the logo, thin-to-thick below it
        auto stripes = [&] (float x0, float x1, int cells, float y0, bool thickFirst)
        {
            static const float t[] = { 7.5f, 5.6f, 4.2f, 3.1f, 2.2f, 1.4f };
            constexpr float gap = 2.3f, cellGap = 3.0f;
            const auto cw = (x1 - x0 - cellGap * (float) (cells - 1)) / (float) cells;
            float y = y0;
            for (int k = 0; k < 6; ++k)
            {
                const auto h = t[thickFirst ? k : 5 - k];
                g.setGradientFill (juce::ColourGradient (lilac, x0, y, purple, x0, y + h, false));
                for (int c = 0; c < cells; ++c)
                    g.fillRect (Rect (x0 + (float) c * (cw + cellGap), y, cw, h));
                y += h + gap;
            }
        };
        stripes (31.0f, 222.0f, 5, 207.0f, true);
        stripes (31.0f, 417.0f, 10, 290.0f, false);

        // electro-harmonix script and the city line
        ehxpanels::fillWord (g, "electro-harmonix", juce::Font (juce::FontOptions ("Baskerville", 30.0f, juce::Font::plain)),
                             { 231, 210, 182, 19 }, white);
        print (g, "NEW YORK CITY, USA", font ("Helvetica Neue", 9.5f, false), white, { 237, 238, 170, 12 });

        // MICRO outlined, SYNTH solid
        const auto logo = font ("Helvetica Neue", 40.0f);
        ehxpanels::fillWord (g, "MICRO", logo, { 30, 256, 184, 31 }, black, white, 2.2f);
        ehxpanels::fillWord (g, "SYNTH", logo, { 218, 256, 199, 31 }, white);

        // jack legends down the sides
        printRotated (g, "OUTPUT", font ("Helvetica Neue", 7.0f), white, { -10, 223, 46, 10 }, -90.0f);
        printRotated (g, "INPUT", font ("Helvetica Neue", 7.0f), white, { 414, 223, 46, 10 }, 90.0f);

        print (g, "GAIN TRIM", font ("Helvetica Neue", 7.0f), white.withAlpha (0.85f), { 54, 343, 70, 9 }, juce::Justification::centredLeft);
        print (g, "(INTERNAL)", font ("Helvetica Neue", 6.0f, false), white.withAlpha (0.6f), { 54, 352, 70, 8 }, juce::Justification::centredLeft);
    };
    return d;
}
