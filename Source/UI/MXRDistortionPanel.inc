// MXR Distortion panel: one box that turns into the chosen pedal. Colours, lettering and proportions
// are from photos of the three originals (2026-12-24). Included by PedalPanels.cpp.

/** A line of text as a shape of exactly this width and height, for MXR's wide lettering. */
static void mxrLettering (juce::Graphics& g, const juce::String& text, const juce::Font& f, juce::Colour ink, Pt centre, float width, float height)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, text, 0.0f, 0.0f);
    juce::Path p;
    ga.createPath (p);
    const auto b = p.getBounds();
    p.applyTransform (juce::AffineTransform::translation (-b.getCentreX(), -b.getCentreY())
                          .scaled (width / b.getWidth(), height / b.getHeight())
                          .translated (centre));
    g.setColour (ink);
    g.fillPath (p);
}

/** Yellow, mustard or red with the mode, which also names the knobs the way that pedal does and
    fades the ones it doesn't have. */
static PanelDesign mxrDistortion()
{
    static const Pt led (118, 292);
    PanelDesign d;
    d.width = 236;
    d.height = 440;
    d.at = { { 46, 54 }, { 118, 54 }, { 190, 54 }, { 46, 153 }, { 154, 160 } }; // Output, Tone, Distortion, Resonance, Mode
    d.bypassAt = { 118, 342 };
    d.ledAt = led;
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::mxr;
    d.knobDiameter = 62.0f;
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -50.0f;
    d.rotaryStepDeg = 50.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.art = [] (juce::Graphics& g, Rect) // what shows through the hole round the LED
    {
        g.setColour (juce::Colour (0xff17171a));
        g.fillEllipse (Rect (28, 28).withCentre (led));
    };
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < (size_t) mxrdist::numKnobs)
            return;
        const auto m = rotaryIndex (v[mxrdist::mode], mxrdist::numModes);
        const auto paint = juce::Colour (m == mxrdist::distPlus ? 0xffffc21e : m == mxrdist::distII ? 0xffb8923a : 0xffd2121c);
        const auto ink = juce::Colour (m == mxrdist::distIII ? 0xfffaf6f2 : 0xff1c1a16);
        {
            // the enclosure, all but a hole over the bypass LED underneath
            juce::Graphics::ScopedSaveState save (g);
            const Rect body (2, 2, 232, 436);
            juce::Path shape;
            shape.addRoundedRectangle (body, 8.0f);
            shape.addEllipse (Rect (22, 22).withCentre (led));
            shape.setUsingNonZeroWinding (false);
            g.reduceClipRegion (shape);
            g.setGradientFill (juce::ColourGradient (paint.brighter (0.12f), 0, 2, paint.darker (0.18f), 0, 438, false));
            g.fillRect (body);
            juce::Random rng (1974); // powder coat
            for (int i = 0; i < 1400; ++i)
            {
                g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.045f));
                g.fillRect (2.0f + rng.nextFloat() * 232.0f, 2.0f + rng.nextFloat() * 436.0f, 1.4f, 1.4f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawRoundedRectangle (body.reduced (1.2f), 7.0f, 1.0f);
        }
        g.setColour (juce::Colour (0xff17171a));
        g.drawEllipse (Rect (26, 26).withCentre (led), 6.0f);

        const auto small = font ("Helvetica Neue", 12.5f);
        const bool hasTone = m != mxrdist::distPlus, hasResonance = m == mxrdist::distII;
        auto name = [&] (const char* text, float x, float y, bool used) { print (g, text, small, ink.withAlpha (used ? 1.0f : 0.3f), { x - 41.0f, y, 82, 15 }); };
        name ("OUTPUT", 46, 88, true);
        name (m == mxrdist::distII ? "FILTER" : "TONE", 118, 88, hasTone);
        name (m == mxrdist::distII ? "DRIVE" : "DISTORTION", 190, 88, true);
        name ("RESONANCE", 46, 187, hasResonance);

        // the selector's three positions
        const Pt c (154, 160);
        const char* const marks[] { "+", "II", "III" };
        for (int i = 0; i < mxrdist::numModes; ++i)
        {
            const auto p = c.getPointOnCircumference (43.0f, juce::degreesToRadians (-50.0f + 50.0f * (float) i));
            print (g, marks[i], font (i == 0 ? "Helvetica Neue" : "Times New Roman", i == 0 ? 22.0f : 17.0f),
                   ink.withAlpha (i == m ? 1.0f : 0.5f), Rect (26, 18).withCentre (p));
        }

        g.setColour (ink);
        g.drawRoundedRectangle (Rect (118, 46).withCentre ({ 118, 242 }), 10.0f, 2.6f);
        mxrLettering (g, "MXR", font ("Helvetica Neue", 40.0f), ink, { 118, 242 }, 94.0f, 23.0f);

        const auto thin = font ("Helvetica Neue", 30.0f, false);
        mxrLettering (g, "distortion", thin, ink, { 100, 400 }, 138.0f, 21.0f);
        if (m == mxrdist::distPlus)
            mxrLettering (g, "+", thin, ink, { 192, 402 }, 17.0f, 17.0f);
        else
            mxrLettering (g, m == mxrdist::distII ? "II" : "III", font ("Times New Roman", 30.0f), ink,
                          { m == mxrdist::distII ? 188.0f : 192.0f, 400 }, m == mxrdist::distII ? 16.0f : 24.0f, 21.0f);
    };
    return d;
}
