// Fender panels. Included by PedalPanels.cpp inside its anonymous namespace
// (uses its Pt / Rect / font / print helpers).

//==============================================================================
/** Godzilla Distortion, from Fender's product photo: a black Hammertone-size box (62 x 112 mm)
    wrapped in green kaiju art, chrome-skirted numbered knobs with black F caps (Treble, Bass over
    Level, Gain), the knob names printed sideways, the LED glowing in the beast's open mouth, and
    the Fender script at the foot. The art here is a simplified kaiju face drawn in code, not the
    printed artwork. The internal Mid trimmer sits beside the footswitch as a small trimpot so it
    can be set and automated. Photo pixels scaled by 0.6875 from the enclosure's top-left. */
static PanelDesign fenderGodzilla()
{
    static const juce::Colour black (0xff0a0c0a), green (0xff49b33c), lime (0xff9be86a), deep (0xff123d18), bone (0xffe9eee4);
    static const Pt mouth (109.0f, 214.0f);
    PanelDesign d;
    d.width = 220;
    d.height = 397;
    d.at = {
        { 58, 158 },  // Level
        { 160, 158 }, // Gain
        { 58, 60 },   // Treble
        { 160, 60 },  // Bass
        { 186, 300 }, // Mid trim (internal)
    };
    d.knobStyle = PanelDesign::KnobStyle::fender;
    d.knobStyles = { PanelDesign::KnobStyle::fender, PanelDesign::KnobStyle::fender, PanelDesign::KnobStyle::fender,
                     PanelDesign::KnobStyle::fender, PanelDesign::KnobStyle::trimmer };
    d.knobDiameter = 68.0f;
    d.knobDiameters = { 68.0f, 68.0f, 68.0f, 68.0f, 22.0f };
    d.bypassAt = { 109, 302 };
    d.ledAt = mouth;
    d.ledAmber = true;
    d.ledCaption = false;
    d.screws = false;
    d.jacks = 2;
    d.printKnobLabels = false;
    d.labelColour = bone;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setColour (black);
        g.fillRoundedRectangle (body, 9.0f);
        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip;
            clip.addRoundedRectangle (body, 9.0f);
            g.reduceClipRegion (clip);
        }

        // the "atomic breath" fur: green streaks bursting out from the mouth, thicker toward the edges
        juce::Random rng (1954);
        for (int i = 0; i < 900; ++i)
        {
            const auto a = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            const auto r0 = 30.0f + std::pow (rng.nextFloat(), 0.7f) * 230.0f;
            const auto len = 6.0f + rng.nextFloat() * (10.0f + r0 * 0.12f);
            const auto bend = (rng.nextFloat() - 0.5f) * 0.25f;
            const Pt p0 (mouth.x + std::sin (a) * r0, mouth.y - std::cos (a) * r0 * 1.15f);
            const Pt p1 (p0.x + std::sin (a + bend) * len, p0.y - std::cos (a + bend) * len * 1.15f);
            const auto t = rng.nextFloat();
            g.setColour ((t < 0.55f ? green : t < 0.8f ? lime : deep).withAlpha (0.35f + 0.5f * rng.nextFloat()));
            g.drawLine ({ p0, p1 }, 0.6f + rng.nextFloat() * 1.6f);
        }

        // the head: a dark green mask from the dorsal spines down past the knobs to the jaw,
        // edged in pale grey like the print
        juce::Path head;
        head.startNewSubPath (22.0f, 230.0f);
        head.lineTo (18.0f, 150.0f);
        head.lineTo (12.0f, 104.0f);
        head.lineTo (24.0f, 70.0f);
        head.lineTo (20.0f, 28.0f);
        head.lineTo (52.0f, 16.0f);
        head.lineTo (78.0f, 32.0f);
        head.lineTo (88.0f, 10.0f);  // dorsal spines
        head.lineTo (98.0f, 24.0f);
        head.lineTo (109.0f, 2.0f);
        head.lineTo (120.0f, 24.0f);
        head.lineTo (130.0f, 10.0f);
        head.lineTo (140.0f, 32.0f);
        head.lineTo (166.0f, 16.0f);
        head.lineTo (198.0f, 28.0f);
        head.lineTo (194.0f, 70.0f);
        head.lineTo (206.0f, 104.0f);
        head.lineTo (200.0f, 150.0f);
        head.lineTo (196.0f, 230.0f);
        head.quadraticTo (160.0f, 262.0f, 109.0f, 268.0f);
        head.quadraticTo (58.0f, 262.0f, 22.0f, 230.0f);
        head.closeSubPath();
        g.setGradientFill (juce::ColourGradient (deep.brighter (0.2f), mouth.x, 110.0f, black, mouth.x, 300.0f, true));
        g.fillPath (head);
        g.setColour (juce::Colour (0xffb9c2b6));
        g.strokePath (head, juce::PathStrokeType (1.6f, juce::PathStrokeType::mitered));

        // scales: short bright ridges running down the face either side of the snout
        for (int i = 0; i < 260; ++i)
        {
            const auto x = 26.0f + rng.nextFloat() * 168.0f, y = 30.0f + rng.nextFloat() * 200.0f;
            const auto side = x < mouth.x ? -1.0f : 1.0f;
            g.setColour ((rng.nextBool() ? green : lime).withAlpha (0.25f + 0.35f * rng.nextFloat()));
            g.drawLine (x, y, x + side * (2.0f + rng.nextFloat() * 4.0f), y + 4.0f + rng.nextFloat() * 6.0f, 1.0f);
        }
        // the snout ridge between the knobs
        for (int i = 0; i < 6; ++i)
        {
            const auto y = 70.0f + (float) i * 18.0f;
            g.setColour (lime.withAlpha (0.7f));
            g.drawLine (mouth.x - 9.0f + (float) i, y, mouth.x, y + 9.0f, 1.6f);
            g.drawLine (mouth.x + 9.0f - (float) i, y, mouth.x, y + 9.0f, 1.6f);
        }

        // eyes: pale slanted slits under a heavy brow, between the knob rows
        for (float side : { -1.0f, 1.0f })
        {
            const Pt e (mouth.x + side * 46.0f, 108.0f);
            juce::Path brow;
            brow.startNewSubPath (e.x - side * 20.0f, e.y - 10.0f);
            brow.lineTo (e.x + side * 16.0f, e.y - 3.0f);
            g.setColour (black);
            g.strokePath (brow, juce::PathStrokeType (4.0f));
            juce::Path eye;
            eye.startNewSubPath (e.x - side * 12.0f, e.y - 4.0f);
            eye.quadraticTo (e.x, e.y - 3.0f, e.x + side * 13.0f, e.y + 2.0f);
            eye.quadraticTo (e.x, e.y + 5.0f, e.x - side * 12.0f, e.y - 4.0f);
            eye.closeSubPath();
            g.setColour (bone);
            g.fillPath (eye);
            g.setColour (black);
            g.fillEllipse (e.x - 2.0f, e.y - 2.5f, 4.0f, 4.0f);
        }

        // the open maw round the LED, with two rows of fangs
        {
            const Rect maw (mouth.x - 36.0f, mouth.y - 30.0f, 72.0f, 58.0f);
            g.setColour (juce::Colour (0xff1c0806));
            g.fillEllipse (maw);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0x66ffb000), mouth.x, mouth.y, juce::Colour (0x00ffb000), mouth.x, mouth.y + 30.0f, true));
            g.fillEllipse (maw);
            juce::Path fangs;
            for (int i = 0; i < 7; ++i)
            {
                const auto x = maw.getX() + 8.0f + (float) i * 9.3f;
                const auto len = 9.0f + 5.0f * std::sin ((float) i * 0.45f) + (i == 1 || i == 5 ? 5.0f : 0.0f);
                const auto top = maw.getY() + 3.0f + 0.02f * (x - mouth.x) * (x - mouth.x);
                fangs.addTriangle (x - 3.5f, top, x + 3.5f, top, x, top + len);
                const auto bottom = maw.getBottom() - 3.0f - 0.02f * (x - mouth.x) * (x - mouth.x);
                fangs.addTriangle (x - 3.0f, bottom, x + 3.0f, bottom, x, bottom - len * 0.7f);
            }
            g.setColour (bone);
            g.fillPath (fangs);
            g.setColour (black.withAlpha (0.6f));
            g.strokePath (fangs, juce::PathStrokeType (0.6f));
            g.setColour (juce::Colour (0xffb9c2b6));
            g.drawEllipse (maw, 1.4f);
        }

        // knob names, printed sideways beside each knob
        const auto label = font ("Helvetica Neue", 9.5f);
        printRotated (g, "TREBLE", label, bone, { 2.0f, 96.0f, 50.0f, 11.0f }, -90.0f);
        printRotated (g, "LEVEL", label, bone, { 2.0f, 194.0f, 50.0f, 11.0f }, -90.0f);
        printRotated (g, "BASS", label, bone, { 168.0f, 96.0f, 50.0f, 11.0f }, 90.0f);
        printRotated (g, "GAIN", label, bone, { 168.0f, 194.0f, 50.0f, 11.0f }, 90.0f);
        print (g, "MID (INT.)", font ("Helvetica Neue", 7.0f), bone.withAlpha (0.8f), { 161.0f, 314.0f, 50.0f, 9.0f });

        // the Fender script
        juce::GlyphArrangement ga;
        ga.addFittedText (panelFont ("Brush Script MT", 38.0f, juce::Font::italic), "Fender",
                          50.0f, 340.0f, 120.0f, 42.0f, juce::Justification::centred, 1);
        juce::Path script;
        ga.createPath (script);
        g.setColour (black);
        g.strokePath (script, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (bone);
        g.fillPath (script);
    };
    return d;
}

//==============================================================================
/** Shields Blender, from Fender's product photos (206 x 115 mm, about 3 px per mm): a brushed
    aluminium box with a black vinyl knob bay across the top, a white label strip, a vinyl stomp bay
    and a white name plate. Positions of the knobs and stomp switches are measured off the photos. */
static PanelDesign fenderShieldsBlender()
{
    static const juce::Colour ink (0xff1b1c1f), red (0xffff2440), white (0xfff2f6ff), paper (0xfff4f5f7);
    static auto knobX = [] (int i) { return 82.0f + 65.7f * (float) i; };
    static const std::array<float, 4> stompX { 66.0f, 229.0f, 391.0f, 554.0f };
    static constexpr float knobY = 68.0f, stompY = 240.0f, rise = 38.0f;
    PanelDesign d;
    d.width = 620;
    d.height = 346;
    d.at = {
        { knobX (0), knobY }, { knobX (1), knobY }, // Fuzz Level, Octave Level
        { knobX (2), knobY }, { knobX (3), knobY }, // Sag Trigger, Sag Level
        { knobX (4), knobY }, { knobX (5), knobY }, { knobX (6), knobY }, // Volume, Blend, Tone
        { 0.5f * (knobX (6) + knobX (7)), 31.0f },  // Octave Up button
        { knobX (7), knobY },                       // Sustain
        { stompX[1], stompY }, { stompX[2], stompY }, { stompX[3], stompY },
    };
    d.knobStyle = PanelDesign::KnobStyle::fenderAmp;
    d.knobDiameter = 62.0f;
    d.bypassAt = { stompX[0], stompY };
    d.footswitchLedRise = rise;
    d.ledColour = red;
    d.ledCaption = false;
    d.footswitchLeds = false; // the live layer draws them: Octave is white / red, the others red / dark
    d.printFootswitchLabels = false;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.litButtons = { { 7, white } };
    d.litButtonSize = 15.0f;
    d.lamps = { { { 0.5f * (knobX (2) + knobX (3)), 31.0f }, 0, false, red, "Sag: lights when your playing triggers it" } };
    d.screws = false;
    d.labelColour = ink;
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        auto led = [&g] (float x, juce::Colour c, bool on)
        {
            const auto r = Rect (9.0f, 9.0f).withCentre ({ x, stompY - rise });
            if (on)
            {
                g.setColour (c.withAlpha (0.35f));
                g.fillEllipse (r.expanded (5.0f));
            }
            g.setColour (on ? c : c.darker (2.2f));
            g.fillEllipse (r);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawEllipse (r, 1.0f);
        };
        if (v.size() < 12)
            return;
        led (stompX[1], v[9] >= 0.5f ? white : red, true);
        led (stompX[2], red, v[10] >= 0.5f);
        led (stompX[3], red, v[11] >= 0.5f);
    };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Path clip;
            clip.addRoundedRectangle (body, 5.0f);
            g.reduceClipRegion (clip);
        }
        // brushed aluminium
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9dbde), 0.0f, body.getY(), juce::Colour (0xffa7aaae), 0.0f, body.getBottom(), false));
        g.fillRect (body);
        juce::Random rng (1968);
        for (int i = 0; i < 700; ++i)
        {
            const auto y = body.getY() + rng.nextFloat() * body.getHeight(), x = body.getX() + rng.nextFloat() * body.getWidth();
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f + 0.06f * rng.nextFloat()));
            g.fillRect (x, y, 40.0f + 160.0f * rng.nextFloat(), 0.7f);
        }

        const auto x0 = body.getX() + 9.0f, w = body.getWidth() - 18.0f;
        // black vinyl bays, pebbled
        auto vinyl = [&] (Rect r)
        {
            g.setColour (juce::Colour (0xff131315));
            g.fillRect (r);
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (r.getSmallestIntegerContainer());
            for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 9.0f); ++i)
            {
                const auto x = r.getX() + rng.nextFloat() * r.getWidth(), y = r.getY() + rng.nextFloat() * r.getHeight();
                const auto s1 = 1.4f + 1.8f * rng.nextFloat();
                g.setColour (juce::Colours::white.withAlpha (0.02f + 0.045f * rng.nextFloat()));
                g.drawEllipse (x, y, s1 * 1.4f, s1, 0.6f);
            }
            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.65f), 0.0f, r.getY(), juce::Colours::transparentBlack, 0.0f, r.getY() + 16.0f, false));
            g.fillRect (r);
        };
        const Rect knobBay (x0, 14.0f, w, 92.0f), strip (x0, 108.0f, w, 60.0f), stompBay (x0, 184.0f, w, 90.0f), plate (x0, 288.0f, w, 42.0f);
        vinyl (knobBay);
        vinyl (stompBay);
        for (const auto& r : { strip, plate })
        {
            g.setGradientFill (juce::ColourGradient (paper, 0.0f, r.getY(), juce::Colour (0xffe3e5e9), 0.0f, r.getBottom(), false));
            g.fillRect (r);
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawRect (r, 0.8f);
        }
        // the aluminium rails catch the light along their top edges
        for (float y : { 169.0f, 275.0f, 331.0f })
        {
            g.setColour (juce::Colours::white.withAlpha (0.75f));
            g.fillRect (x0, y, w, 1.2f);
        }

        // label strip: knob names, brackets with the section names, arrows to the stomps and jacks
        const auto big = font ("Helvetica Neue", 11.5f), small = font ("Helvetica Neue", 9.0f);
        auto name = [&] (const char* text, float x) { print (g, text, big, ink, { x - 34.0f, 111.0f, 68.0f, 13.0f }); };
        const char* names[] { "FUZZ", "OCTAVE", "TRIGGER", "SAG", "VOLUME", "BLEND", "TONE", "SUSTAIN" };
        for (int i = 0; i < 8; ++i)
            name (names[i], knobX (i));
        auto arrow = [&] (float x, float y, bool up)
        {
            const auto s = up ? -1.0f : 1.0f;
            juce::Path p;
            p.addRectangle (x - 2.6f, y - 5.0f, 5.2f, 10.0f);
            p.addTriangle (x - 6.0f, y, x + 6.0f, y, x, y + s * 7.0f);
            juce::Path trimmed; // a stub and a head
            trimmed.addRectangle (x - 2.6f, up ? y : y - 5.0f, 5.2f, 5.0f);
            trimmed.addTriangle (x - 6.0f, y, x + 6.0f, y, x, y + s * 7.0f);
            g.setColour (ink);
            g.fillPath (trimmed);
        };
        auto bracket = [&] (float from, float to, const char* text, float textW)
        {
            const auto y = 134.0f, mid = 0.5f * (from + to);
            g.setColour (ink);
            g.fillRect (from, y - 7.0f, 1.0f, 7.5f);
            g.fillRect (to - 1.0f, y - 7.0f, 1.0f, 7.5f);
            g.fillRect (from, y, mid - textW * 0.5f - from, 1.0f);
            g.fillRect (mid + textW * 0.5f, y, to - mid - textW * 0.5f, 1.0f);
            print (g, text, small, ink, { mid - 30.0f, y - 5.0f, 60.0f, 11.0f });
        };
        bracket (knobX (0), knobX (1), "OCTAVE", 42.0f);
        bracket (knobX (2), knobX (3), "SAG", 24.0f);
        bracket (knobX (4), knobX (7), "FUZZ", 30.0f);
        g.setColour (ink);
        for (int i : { 5, 6 })
            g.fillRect (knobX (i), 127.0f, 1.0f, 7.5f);
        // the octave-up button's name breaks the bracket between Tone and Sustain
        {
            const auto x = 0.5f * (knobX (6) + knobX (7));
            g.setColour (juce::Colour (0xffeff0f3));
            g.fillRect (x - 21.0f, 128.0f, 42.0f, 12.0f);
            print (g, "OCTAVE", font ("Helvetica Neue", 8.5f), ink, { x - 22.0f, 129.0f, 44.0f, 11.0f });
            juce::Path up;
            up.addTriangle (x - 4.0f, 119.5f, x + 4.0f, 119.5f, x, 114.0f);
            up.addRectangle (x - 1.8f, 119.5f, 3.6f, 5.0f);
            g.setColour (ink);
            g.fillPath (up);
        }
        const char* stomps[] { "BYPASS", "OCTAVE", "SAG", "EXPAND" };
        for (int i = 0; i < 4; ++i)
        {
            const auto x = stompX[(size_t) i];
            arrow (x, 155.0f, false);
            if (i < 3)
                print (g, stomps[i], big, ink, { x + 10.0f, 149.0f, 62.0f, 13.0f }, juce::Justification::centredLeft);
            else
                print (g, stomps[i], big, ink, { x - 72.0f, 149.0f, 62.0f, 13.0f }, juce::Justification::centredRight);
        }
        arrow (27.0f, 122.0f, true);
        print (g, "AMP", big, ink, { 12.0f, 128.0f, 32.0f, 13.0f });
        arrow (589.0f, 141.0f, true);
        print (g, "GUITAR", font ("Helvetica Neue", 10.5f), ink, { 566.0f, 148.0f, 44.0f, 13.0f });

        // the frosted jewel between the sections
        {
            const Pt c (0.5f * (knobX (3) + knobX (4)), 146.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - 4.0f, c.y - 5.0f, juce::Colour (0xffa9adb3), c.x + 9.0f, c.y + 11.0f, true));
            g.fillEllipse (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f);
            g.setColour (juce::Colour (0xff8b8f95));
            g.drawEllipse (c.x - 13.0f, c.y - 13.0f, 26.0f, 26.0f, 1.2f);
            for (int i = 0; i < 24; ++i)
            {
                const auto a = juce::MathConstants<float>::twoPi * (float) i / 24.0f;
                g.setColour (juce::Colour (0xff8b8f95).withAlpha (0.45f));
                g.drawLine (c.x + std::sin (a) * 6.0f, c.y - std::cos (a) * 6.0f, c.x + std::sin (a) * 11.5f, c.y - std::cos (a) * 11.5f, 0.6f);
            }
        }

        // name plate: the black Fender badge and the wide name
        {
            const Rect badge (22.0f, 292.0f, 76.0f, 34.0f);
            g.setColour (juce::Colour (0xff111113));
            g.fillRoundedRectangle (badge, 6.0f);
            print (g, "Fender", panelFont ("Brush Script MT", 27.0f, juce::Font::italic), juce::Colours::white, badge.withTrimmedBottom (8.0f));
            print (g, "MUSICAL INSTRUMENTS", font ("Helvetica Neue", 5.0f), juce::Colours::white.withAlpha (0.85f), badge.withTrimmedTop (24.0f));
            // Microgramma-like: Helvetica Bold stretched wide
            juce::GlyphArrangement ga;
            ga.addLineOfText (font ("Helvetica Neue", 27.0f), "SHIELDS BLENDER", 0.0f, 0.0f);
            const auto bb = ga.getBoundingBox (0, -1, true);
            juce::Path p;
            ga.createPath (p);
            g.setColour (ink);
            g.fillPath (p, juce::AffineTransform::translation (-bb.getCentreX(), -bb.getCentreY()).scaled (1.52f, 1.0f).translated (326.0f, 309.0f));
        }
    };
    return d;
}
