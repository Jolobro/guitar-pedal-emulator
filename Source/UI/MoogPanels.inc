// Moogerfooger panels (MF-101S ... MF-109S), traced from the user's picture (2026-12-15). Included by
// PedalPanels.cpp. Coordinates are those of one pedal's crop enlarged 4x (752 x 1152); moogPt()
// turns them into panel pixels.

static Pt moogPt (float x, float y) { return { (x - 8.0f) * 0.4f, (y - 20.0f) * 0.4f }; }
static Rect moogRect (float x0, float y0, float x1, float y1) { return { moogPt (x0, y0), moogPt (x1, y1) }; }
static const juce::Colour moogInk (0xffe4e5e7);

static void moogText (juce::Graphics& g, const juce::String& text, float x, float y, float size = 9.0f, bool bold = false)
{
    print (g, text, font ("Helvetica Neue", size, bold), moogInk, Rect (110.0f, size + 3.0f).withCentre (moogPt (x, y)));
}

/** The eleven ticks round a knob, with names at some of them (positions 0..10). */
static void moogDial (juce::Graphics& g, float x, float y, float radius, const std::vector<std::pair<float, juce::String>>& names)
{
    const auto c = moogPt (x, y);
    g.setColour (moogInk.withAlpha (0.85f));
    auto at = [&] (float v, float r)
    {
        const auto a = juce::degreesToRadians (-135.0f + 27.0f * v);
        return Pt (c.x + std::sin (a) * r, c.y - std::cos (a) * r);
    };
    for (int i = 0; i <= 10; ++i)
        g.drawLine ({ at ((float) i, radius + 1.5f), at ((float) i, radius + 4.5f) }, 0.9f);
    for (const auto& [v, name] : names)
        print (g, name, font ("Helvetica Neue", 7.0f), moogInk, Rect (26.0f, 9.0f).withCentre (at (v, radius + 9.5f)));
}
static const std::vector<std::pair<float, juce::String>> moogTen { { 0, "0" }, { 2, "2" }, { 4, "4" }, { 6, "6" }, { 8, "8" }, { 10, "10" } },
    moogPlusMinus { { 0, "-10" }, { 2, "-6" }, { 4, "-2" }, { 6, "2" }, { 8, "6" }, { 10, "10" } };

/** One cycle or so of a wave, for the selectors and rockers: 0 sine, 1 triangle, 2 square, 3 saw, 4 ramp, 5 random, 6 pulse. */
static void moogWave (juce::Graphics& g, Pt c, int wave, float w = 8.0f, float h = 5.0f)
{
    static const std::vector<std::vector<Pt>> shapes {
        {}, { { -1, 1 }, { -0.5f, -1 }, { 0, 1 }, { 0.5f, -1 }, { 1, 1 } },
        { { -1, 1 }, { -1, -1 }, { 0, -1 }, { 0, 1 }, { 1, 1 }, { 1, -1 } }, { { -1, 1 }, { -1, -1 }, { 1, 1 } },
        { { -1, 1 }, { 1, -1 }, { 1, 1 } }, { { -1, 0.4f }, { -0.5f, 0.4f }, { -0.5f, -1 }, { 0, -1 }, { 0, 1 }, { 0.5f, 1 }, { 0.5f, -0.3f }, { 1, -0.3f } },
        { { -1, 1 }, { -1, -1 }, { -0.6f, -1 }, { -0.6f, 1 }, { 1, 1 }, { 1, -1 } } };
    juce::Path p;
    if (wave == 0)
        for (int i = 0; i <= 24; ++i)
        {
            const auto t = (float) i / 12.0f - 1.0f;
            const Pt q (c.x + t * w * 0.5f, c.y - std::sin (t * juce::MathConstants<float>::pi) * h * 0.5f);
            i == 0 ? p.startNewSubPath (q) : p.lineTo (q);
        }
    else
    {
        bool first = true;
        for (const auto& s : shapes[(size_t) wave])
        {
            const Pt q (c.x + s.x * w * 0.5f, c.y + s.y * h * 0.5f);
            first ? p.startNewSubPath (q) : p.lineTo (q);
            first = false;
        }
    }
    g.setColour (moogInk);
    g.strokePath (p, juce::PathStrokeType (0.9f));
}

static void moogWordmark (juce::Graphics& g, float x, float y)
{
    auto p = juce::Drawable::parseSVGPath ("M1 14 V1 M1 5 Q1 1 5 1 H8 Q12 1 12 5 V14 M12 5 Q12 1 16 1 H19 Q23 1 23 5 V14 "
                                           "M68 5 V17 Q68 21 64 21 H57 M31 10 L35 5");
    p.addEllipse (26.5f, 1.0f, 13.0f, 13.0f);
    p.addEllipse (40.5f, 1.0f, 13.0f, 13.0f);
    p.addEllipse (55.0f, 1.0f, 13.0f, 13.0f);
    const auto c = moogPt (x, y);
    p.applyTransform (juce::AffineTransform::translation (c.x - 34.5f, c.y - 10.0f));
    g.setColour (juce::Colour (0xfff2f3f5));
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));
}

/** The outlined column with its white heading. */
static void moogSection (juce::Graphics& g, const juce::String& heading, float x0, float x1, float y0, float y1)
{
    const auto box = moogRect (x0, y0, x1, y1);
    if (heading.isNotEmpty())
    {
        juce::Path tab;
        tab.addRoundedRectangle (box.getX(), box.getY(), box.getWidth(), 16.0f, 4.0f, 4.0f, true, true, false, false);
        g.setColour (juce::Colour (0xffeceef1));
        g.fillPath (tab);
        print (g, heading, font ("Helvetica Neue", 11.5f), juce::Colour (0xff161719), box.withHeight (16.0f));
    }
    g.setColour (juce::Colour (0xffc9cbce));
    g.drawRoundedRectangle (box, 4.0f, 1.1f);
}

/** Wood sides, black steel, rear jacks, screws and the two names. `lettering` prints the rest. */
static PanelDesign moogBox (const juce::String& model, const juce::String& what, float nameY, int seed, std::function<void (juce::Graphics&)> lettering)
{
    PanelDesign d;
    d.width = 293;
    d.height = 450;
    d.knobStyle = PanelDesign::KnobStyle::moog;
    d.knobDiameter = 45.0f;
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -65.0f;
    d.rotaryStepDeg = 26.0f;
    d.screws = false;
    d.ledCaption = false;
    d.ledColour = d.footswitchLedColour = juce::Colour (0xff8cff6a);
    d.footswitchLedRise = 44.0f;
    d.printKnobLabels = d.printSwitchLabels = d.printFootswitchLabels = false;
    d.switchStyle = PanelDesign::SwitchStyle::rocker;
    d.switchSize = { 47.0f, 20.0f };
    d.labelColour = moogInk;

    // wood grain, made once: long wavering streaks
    juce::Path grain;
    juce::Random rng (seed);
    for (int side = 0; side < 2; ++side)
        for (int i = 0; i < 26; ++i)
        {
            const auto x = (side == 0 ? 2.0f : 271.0f) + rng.nextFloat() * 19.0f;
            const auto y = rng.nextFloat() * 380.0f + 8.0f, len = 40.0f + 140.0f * rng.nextFloat(), bend = (rng.nextFloat() - 0.5f) * 5.0f;
            grain.startNewSubPath (x, y);
            grain.cubicTo (x + bend, y + len * 0.3f, x - bend, y + len * 0.7f, x + bend * 0.4f, juce::jmin (446.0f, y + len));
        }
    d.art = [=] (juce::Graphics& g, Rect r)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff27282a), r.getCentreX(), 20.0f, juce::Colour (0xff17181a), r.getCentreX(), r.getBottom(), false));
        g.fillRect (r);
        // the back edge, where the jacks stick out
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff060607), 0.0f, r.getY(), juce::Colour (0xff121314), 0.0f, 22.0f, false));
        g.fillRect (r.withBottom (22.0f));
        for (int i = 0; i < 6; ++i)
        {
            const Pt c (60.0f + 34.6f * (float) i, 13.0f);
            g.setColour (juce::Colour (0xff2e2f32));
            g.fillEllipse (Rect (25.0f, 12.0f).withCentre (c));
            g.setColour (juce::Colour (0xff050505));
            g.fillEllipse (Rect (16.0f, 7.0f).withCentre (c));
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawEllipse (Rect (25.0f, 12.0f).withCentre (c), 0.8f);
        }
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.drawHorizontalLine (22, 21.0f, r.getRight() - 21.0f);

        for (const auto x : { r.getX(), r.getRight() - 20.0f })
        {
            const Rect wood (x, r.getY(), 20.0f, r.getHeight());
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffa4622c), wood.getX(), 0.0f, juce::Colour (0xff7a431a), wood.getRight(), 0.0f, false));
            g.fillRect (wood);
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            g.fillRect (wood.withHeight (12.0f));
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.drawRect (wood, 0.8f);
        }
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::RectangleList<int> sides (juce::Rectangle<int> (2, 2, 20, 446));
            sides.add (271, 2, 20, 446);
            g.reduceClipRegion (sides);
            g.setColour (juce::Colour (0xff4a260c).withAlpha (0.45f));
            g.strokePath (grain, juce::PathStrokeType (0.8f));
        }
        for (const auto y : { 175.0f, 613.0f, 1035.0f })
            for (const auto x : { 78.0f, 660.0f })
            {
                const auto c = moogPt (x, y);
                g.setColour (juce::Colours::black);
                g.fillEllipse (Rect (8.0f, 8.0f).withCentre (c));
                g.setColour (juce::Colours::white.withAlpha (0.22f));
                g.drawEllipse (Rect (8.0f, 8.0f).withCentre (c), 0.7f);
                g.drawLine (c.x - 2.0f, c.y, c.x + 2.0f, c.y, 0.8f);
            }
        print (g, "moogerfooger", font ("Arial Rounded MT Bold", 15.0f, false), juce::Colour (0xfff2f3f5), moogRect (120, nameY - 25, 400, nameY + 25));
        const auto slanted = [] (float h) { return panelFont ("Helvetica Neue", h, juce::Font::bold | juce::Font::italic); };
        print (g, model, slanted (11.0f), moogInk, Rect (90.0f, 13.0f).withCentre (moogPt (530, nameY - 14)));
        print (g, what, slanted (7.5f), moogInk, Rect (90.0f, 10.0f).withCentre (moogPt (530, nameY + 11)));
        lettering (g);
    };
    return d;
}

/** A stomp switch's name, between its light and the switch. */
static void moogStompName (juce::Graphics& g, const juce::String& text, float x) { moogText (g, text, x, 899, 8.5f, true); }
static constexpr float moogStompY = 982.0f;

static void moogDriveOutput (juce::Graphics& g, float driveY, float outputY)
{
    moogText (g, "DRIVE", 371, driveY - 105, 8.5f);
    moogText (g, "OUTPUT", 371, outputY - 80, 8.5f);
    moogDial (g, 371, driveY, 15.5f, {});
    moogDial (g, 371, outputY, 15.5f, {});
}

static PanelDesign moogMF101S()
{
    auto d = moogBox ("MF-101S", "LOWPASS FILTER", 152, 101, [] (juce::Graphics& g)
    {
        moogSection (g, "ENVELOPE", 128, 322, 185, 768);
        moogSection (g, "FILTER", 422, 615, 185, 768);
        moogText (g, "AMOUNT", 225, 242);
        moogDial (g, 225, 347, 22.5f, moogPlusMinus);
        moogText (g, "FOLLOW RATE", 225, 440);
        moogDial (g, 225, 512, 15.5f, {});
        moogText (g, "SLOW", 172, 558, 7.0f);
        moogText (g, "FAST", 278, 558, 7.0f);
        moogText (g, "MIX", 225, 583);
        moogDial (g, 225, 687, 22.5f, moogTen);
        moogDriveOutput (g, 347, 503);
        moogText (g, "LEVEL", 371, 579, 7.0f);
        moogText (g, "ENV", 371, 690, 7.0f);
        moogText (g, "CUTOFF", 518, 242);
        moogDial (g, 518, 347, 22.5f, { { 0, "20" }, { 2, "60" }, { 4, "250" }, { 6, "1K" }, { 8, "3K" }, { 10, "12K" } });
        moogText (g, "2-POLE", 475, 470, 7.0f);
        moogText (g, "4-POLE", 561, 470, 7.0f);
        moogText (g, "RESONANCE", 518, 583);
        moogDial (g, 518, 687, 22.5f, moogTen);
        moogWordmark (g, 558, 835);
        moogStompName (g, "ACTIVE", 371);
    });
    // Env Amount, Follow Rate, Mix, Drive, Output, Cutoff, Resonance, Poles
    d.at = { moogPt (225, 347), moogPt (225, 512), moogPt (225, 687), moogPt (371, 347), moogPt (371, 503), moogPt (518, 347), moogPt (518, 687), moogPt (518, 507) };
    d.knobDiameters = { 0, 31, 0, 31, 31, 0, 0, 0 };
    d.rockerColour = juce::Colour (0xffd8401c);
    d.lamps = { { moogPt (371, 614), 0, true }, { moogPt (371, 720), 1 } };
    d.bypassAt = moogPt (371, moogStompY);
    return d;
}

static PanelDesign moogMF102S()
{
    auto d = moogBox ("MF-102S", "RING MODULATOR", 152, 102, [] (juce::Graphics& g)
    {
        moogSection (g, "LFO", 128, 322, 185, 768);
        moogSection (g, "MODULATOR", 422, 615, 185, 768);
        moogText (g, "AMOUNT", 225, 242);
        moogDial (g, 225, 347, 22.5f, moogTen);
        moogWave (g, moogPt (190, 468), 2, 16.0f, 5.0f);
        moogWave (g, moogPt (262, 468), 0, 16.0f, 5.0f);
        moogText (g, "RATE", 225, 583);
        moogDial (g, 225, 687, 22.5f, { { 0, "0.1" }, { 2, "0.3" }, { 4, "0.9" }, { 6, "2.7" }, { 8, "8" }, { 10, "25" } });
        moogDriveOutput (g, 347, 503);
        moogText (g, "LEVEL", 371, 579, 7.0f);
        moogText (g, "LFO", 371, 690, 7.0f);
        moogText (g, "MIX", 518, 242);
        moogDial (g, 518, 347, 22.5f, moogTen);
        moogText (g, "LO", 472, 470, 7.0f);
        moogText (g, "HI", 564, 470, 7.0f);
        moogText (g, "FREQUENCY", 518, 583);
        moogDial (g, 518, 687, 22.5f, { { 0, "30" }, { 2, "80" }, { 4, "210" }, { 6, "570" }, { 8, "1.5K" }, { 10, "4K" } });
        moogText (g, "0.6", 449, 757, 6.5f);
        moogText (g, "80", 587, 757, 6.5f);
        moogStompName (g, "LFO SYNC", 225);
        moogStompName (g, "ACTIVE", 518);
        moogWordmark (g, 371, 1085);
    });
    // LFO Amount, LFO Wave, LFO Rate, Drive, Output, Mix, Range, Frequency, LFO Sync
    d.at = { moogPt (225, 347), moogPt (225, 507), moogPt (225, 687), moogPt (371, 347), moogPt (371, 503), moogPt (518, 347), moogPt (518, 507), moogPt (518, 687),
             moogPt (225, moogStompY) };
    d.knobDiameters = { 0, 0, 0, 31, 31, 0, 0, 0, 0 };
    d.rockerColour = juce::Colour (0xff2a6fb4);
    d.lamps = { { moogPt (371, 614), 0, true }, { moogPt (371, 720), 1 } };
    d.bypassAt = moogPt (518, moogStompY);
    return d;
}

static PanelDesign moogMF103S()
{
    auto d = moogBox ("MF-103S", "12-STAGE PHASER", 152, 103, [] (juce::Graphics& g)
    {
        moogSection (g, "LFO", 128, 322, 185, 768);
        moogSection (g, "PHASER", 422, 615, 185, 768);
        moogText (g, "AMOUNT", 225, 242);
        moogDial (g, 225, 347, 22.5f, { { 0, "0" }, { 2, "2" }, { 4, "4" }, { 6, "STUN" }, { 8, "8" }, { 10, "KILL" } });
        moogText (g, "LO", 172, 470, 7.0f);
        moogText (g, "HI", 278, 470, 7.0f);
        moogText (g, ".01-2.5", 186, 544, 6.5f);
        moogText (g, "1-250", 266, 544, 6.5f);
        moogText (g, "RATE", 225, 583);
        moogDial (g, 225, 687, 22.5f, { { 0, "1" }, { 2, "3" }, { 4, "9" }, { 6, "27" }, { 8, "83" }, { 10, "250" } });
        moogDriveOutput (g, 347, 503);
        moogText (g, "LEVEL", 371, 579, 7.0f);
        moogText (g, "LFO", 371, 690, 7.0f);
        moogText (g, "SWEEP", 518, 242);
        moogDial (g, 518, 347, 22.5f, moogTen);
        moogText (g, "6-STAGE", 470, 470, 7.0f);
        moogText (g, "12-STAGE", 566, 470, 7.0f);
        moogText (g, "RESONANCE", 518, 583);
        moogDial (g, 518, 687, 22.5f, moogTen);
        moogStompName (g, "LFO SYNC", 225);
        moogStompName (g, "ACTIVE", 518);
        moogWordmark (g, 371, 1085);
    });
    // LFO Amount, LFO Range, LFO Rate, Drive, Output, Sweep, Stages, Resonance, LFO Sync
    d.at = { moogPt (225, 347), moogPt (225, 507), moogPt (225, 687), moogPt (371, 347), moogPt (371, 503), moogPt (518, 347), moogPt (518, 507), moogPt (518, 687),
             moogPt (225, moogStompY) };
    d.knobDiameters = { 0, 0, 0, 31, 31, 0, 0, 0, 0 };
    d.rockerColour = juce::Colour (0xffb01e2c);
    d.lamps = { { moogPt (371, 614), 0, true }, { moogPt (371, 720), 1 } };
    d.bypassAt = moogPt (518, moogStompY);
    return d;
}

/** The LFO column the two delay pedals share: waveform selector, RATE with its lamp, AMOUNT. */
static void moogDelayLfo (juce::Graphics& g)
{
    moogSection (g, "LFO", 422, 615, 174, 766);
    const auto c = moogPt (518, 308);
    for (int i = 0; i < 6; ++i)
    {
        const auto a = juce::degreesToRadians (-65.0f + 26.0f * (float) i);
        moogWave (g, { c.x + std::sin (a) * 29.0f, c.y - std::cos (a) * 29.0f }, i, 7.5f, 4.5f);
    }
    moogText (g, "RATE", 522, 398);
    g.setColour (moogInk);
    const auto l = moogPt (462, 398);
    g.drawLine (l.x, l.y, l.x + 9.0f, l.y, 0.9f);
    moogDial (g, 518, 497, 21.0f, { { 0, ".05" }, { 2, ".2" }, { 4, ".8" }, { 6, "3" }, { 8, "12" }, { 10, "50" } });
    moogText (g, "AMOUNT", 518, 588);
    moogDial (g, 518, 687, 21.0f, moogTen);
}

static PanelDesign moogMF104S()
{
    auto d = moogBox ("MF-104S", "ANALOG DELAY", 141, 104, [] (juce::Graphics& g)
    {
        moogSection (g, "DELAY", 128, 322, 174, 766);
        moogText (g, "TIME", 230, 237);
        g.setColour (moogInk);
        const auto l = moogPt (168, 237);
        g.drawLine (l.x, l.y, l.x + 12.0f, l.y, 0.9f);
        moogDial (g, 225, 347, 22.5f, { { 0, "40" }, { 2, "63" }, { 4, "100" }, { 6, "160" }, { 8, "250" }, { 10, "400" } });
        moogText (g, "SHORT", 175, 470, 7.0f);
        moogText (g, "LONG", 277, 470, 7.0f);
        moogText (g, "FEEDBACK", 225, 577);
        moogDial (g, 225, 687, 22.5f, moogTen);
        moogDriveOutput (g, 303, 462);
        moogText (g, "MIX", 371, 552, 8.5f);
        moogDial (g, 371, 624, 15.5f, {});
        moogText (g, "LEVEL", 371, 692, 7.0f);
        moogDelayLfo (g);
        moogStompName (g, "TIME SYNC", 195);
        moogStompName (g, "ACTIVE", 371);
        moogStompName (g, "LFO SYNC", 547);
        moogWordmark (g, 371, 1085);
    });
    // Time, Range, Feedback, Drive, Output, Mix, LFO Wave, LFO Rate, LFO Amount, Time Sync, LFO Sync
    d.at = { moogPt (225, 347), moogPt (225, 507), moogPt (225, 687), moogPt (371, 303), moogPt (371, 462), moogPt (371, 624), moogPt (518, 308), moogPt (518, 497),
             moogPt (518, 687), moogPt (195, moogStompY), moogPt (547, moogStompY) };
    d.knobDiameters = { 0, 0, 0, 31, 31, 31, 42, 42, 42, 0, 0 };
    d.rockerColour = juce::Colour (0xffb9bbc0);
    d.lamps = { { moogPt (371, 722), 0, true }, { moogPt (156, 237), 1 }, { moogPt (450, 398), 2 } };
    d.bypassAt = moogPt (371, moogStompY);
    return d;
}

static PanelDesign moogMF105S()
{
    static constexpr float sliderX[] { 156, 218, 280, 341, 402, 463, 525, 586 };
    auto d = moogBox ("MF-105S", "MuRF", 141, 105, [] (juce::Graphics& g)
    {
        // ANIMATION: a tab round MIX that widens into the sequencer's box
        {
            const auto tab = moogRect (281, 166, 462, 206);
            juce::Path head;
            head.addRoundedRectangle (tab.getX(), tab.getY(), tab.getWidth(), tab.getHeight(), 4.0f, 4.0f, true, true, false, false);
            g.setColour (juce::Colour (0xffeceef1));
            g.fillPath (head);
            print (g, "ANIMATION", font ("Helvetica Neue", 11.5f), juce::Colour (0xff161719), tab);
            const auto left = moogPt (102, 366), right = moogPt (643, 586), inner = moogPt (281, 206), far = moogPt (462, 206);
            juce::Path p;
            p.startNewSubPath (inner);
            p.lineTo (inner.x, left.y);
            p.lineTo (left);
            p.lineTo (left.x, right.y);
            p.lineTo (right);
            p.lineTo (right.x, left.y);
            p.lineTo (far.x, left.y);
            p.lineTo (far);
            g.setColour (juce::Colour (0xffc9cbce));
            g.strokePath (p.createPathWithRoundedCorners (5.0f), juce::PathStrokeType (1.1f));
        }
        moogText (g, "DRIVE", 190, 232, 8.5f);
        moogText (g, "MIX", 370, 224, 8.0f);
        moogText (g, "OUTPUT", 552, 232, 8.5f);
        moogDial (g, 190, 317, 18.0f, {});
        moogDial (g, 552, 317, 18.0f, {});
        moogDial (g, 370, 317, 18.0f, { { 0, "0" }, { 2, "2" }, { 4, "4" }, { 6, "6" }, { 8, "8" }, { 10, "10" } });
        moogText (g, "LFO", 283, 381, 6.5f);
        moogText (g, "OFF", 226, 404, 6.5f);
        moogText (g, "ON", 336, 404, 6.5f);
        moogText (g, "FREQ", 462, 381, 6.5f);
        moogText (g, "BASS", 402, 404, 6.5f);
        moogText (g, "MIDS", 523, 404, 6.5f);
        moogDial (g, 190, 500, 18.0f, moogTen);
        moogDial (g, 552, 500, 18.0f, moogTen);
        {
            const auto c = moogPt (370, 500);
            for (int i = 0; i < 12; ++i)
            {
                const auto a = juce::degreesToRadians (-148.5f + 27.0f * (float) i);
                print (g, juce::String (i + 1), font ("Helvetica Neue", 7.0f), moogInk, Rect (14.0f, 9.0f).withCentre ({ c.x + std::sin (a) * 25.0f, c.y - std::cos (a) * 25.0f }));
            }
        }
        moogText (g, "ENVELOPE", 190, 573, 8.0f);
        moogText (g, "PATTERN", 370, 573, 8.0f);
        moogText (g, "RATE", 552, 573, 8.0f);

        // FILTERS
        const auto box = moogRect (102, 590, 643, 790);
        juce::Path side;
        side.addRoundedRectangle (box.getX(), box.getY(), 14.0f, box.getHeight(), 4.0f, 4.0f, true, false, true, false);
        g.setColour (juce::Colour (0xffeceef1));
        g.fillPath (side);
        for (int i = 0; i < 7; ++i)
            print (g, juce::String ("FILTERS").substring (i, i + 1), font ("Helvetica Neue", 10.0f), juce::Colour (0xff161719),
                   { box.getX(), box.getY() + 3.0f + 10.6f * (float) i, 14.0f, 10.6f });
        g.setColour (juce::Colour (0xffc9cbce));
        g.drawRoundedRectangle (box, 4.0f, 1.1f);
        const char* bass[] { "110", "160", "240", "350", "525", "775", "1.2K", "1.8K" };
        const char* mids[] { "200", "300", "450", "675", "1K", "1.5K", "2.2K", "3.4K" };
        for (int i = 0; i < 8; ++i)
        {
            moogText (g, bass[i], sliderX[i], 604, 6.5f);
            moogText (g, mids[i], sliderX[i], 621, 6.5f);
        }
        moogStompName (g, "RESET", 195);
        moogStompName (g, "ACTIVE", 371);
        moogStompName (g, "SYNC", 547);
        moogWordmark (g, 371, 1085);
    });
    // Drive, Mix, Output, LFO, Freq, Envelope, Pattern, Rate, Filter 1-8, Reset, Sync
    d.at = { moogPt (190, 317), moogPt (370, 317), moogPt (552, 317), moogPt (283, 404), moogPt (462, 404), moogPt (190, 500), moogPt (370, 500), moogPt (552, 500) };
    for (const auto x : sliderX)
        d.at.push_back (moogPt (x, 706));
    d.at.push_back (moogPt (195, moogStompY));
    d.at.push_back (moogPt (547, moogStompY));
    d.knobDiameters = { 36, 36, 36, 0, 0, 36, 36, 36, 18, 18, 18, 18, 18, 18, 18, 18, 0, 0 };
    d.knobStyles.assign (18, PanelDesign::KnobStyle::moog);
    std::fill (d.knobStyles.begin() + 8, d.knobStyles.begin() + 16, PanelDesign::KnobStyle::fader);
    d.faderTravel = 40.0f;
    d.faderCapHeight = 16.0f;
    d.faderCap = juce::Colour (0xffb9bbbf);
    d.rotaryFirstDeg = -148.5f;
    d.rotaryStepDeg = 27.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchSize = { 34.0f, 18.0f };
    d.lamps = { { moogPt (122, 234), 0, true }, { moogPt (476, 440), 1 } };
    d.bypassAt = moogPt (371, moogStompY);
    return d;
}

static PanelDesign moogMF107S()
{
    auto d = moogBox ("MF-107S", "FREQBOX", 152, 107, [] (juce::Graphics& g)
    {
        moogSection (g, "VCO", 128, 322, 185, 768);
        moogSection (g, "", 422, 615, 185, 768);
        moogText (g, "FREQ.", 225, 242);
        moogDial (g, 225, 347, 22.5f, moogTen);
        moogText (g, "SYNC", 225, 450);
        moogText (g, "OFF", 176, 472, 7.0f);
        moogText (g, "ON", 276, 472, 7.0f);
        moogText (g, "WAVEFORM", 225, 579);
        moogDial (g, 225, 687, 22.5f, {});
        moogWave (g, moogPt (155, 745), 1, 11.0f, 5.5f);
        moogWave (g, moogPt (148, 626), 3, 9.0f, 6.0f);
        moogWave (g, moogPt (302, 626), 2, 10.0f, 6.0f);
        moogWave (g, moogPt (295, 745), 6, 11.0f, 5.5f);
        moogDriveOutput (g, 303, 462);
        moogText (g, "LEVEL", 371, 579, 7.0f);
        moogText (g, "ENV", 371, 690, 7.0f);
        moogText (g, "ENV. AMOUNT", 518, 206, 8.5f);
        moogDial (g, 518, 305, 21.0f, moogPlusMinus);
        moogText (g, "FM AMOUNT", 518, 396, 8.5f);
        moogDial (g, 518, 495, 21.0f, moogTen);
        moogText (g, "MIX", 518, 588, 8.5f);
        moogDial (g, 518, 687, 21.0f, moogTen);
        moogWordmark (g, 558, 835);
        moogStompName (g, "ACTIVE", 371);
    });
    // Freq, Sync, Waveform, Drive, Output, Env Amount, FM Amount, Mix
    d.at = { moogPt (225, 347), moogPt (225, 507), moogPt (225, 687), moogPt (371, 303), moogPt (371, 462), moogPt (518, 305), moogPt (518, 495), moogPt (518, 687) };
    d.knobDiameters = { 0, 0, 0, 31, 31, 42, 42, 42 };
    d.rockerColour = juce::Colour (0xffd3a012);
    d.lamps = { { moogPt (371, 614), 0, true }, { moogPt (371, 720), 1 } };
    d.bypassAt = moogPt (371, moogStompY);
    return d;
}

static PanelDesign moogMF108S()
{
    auto d = moogBox ("MF-108S", "CLUSTERFLUX", 141, 108, [] (juce::Graphics& g)
    {
        moogSection (g, "DELAY", 128, 322, 174, 766);
        moogText (g, "TIME", 225, 235);
        moogDial (g, 225, 347, 22.5f, moogTen);
        moogText (g, "RANGE", 225, 450);
        moogText (g, "FLANGE", 172, 472, 7.0f);
        moogText (g, "CHORUS", 278, 472, 7.0f);
        moogText (g, "FEEDBACK", 225, 577);
        const auto infinity = juce::String::fromUTF8 ("\xe2\x88\x9e");
        moogDial (g, 225, 691, 22.5f, { { 0, "-" + infinity }, { 5, "0" }, { 10, "+" + infinity } });
        moogDriveOutput (g, 303, 462);
        moogText (g, "MIX", 371, 552, 8.5f);
        moogDial (g, 371, 624, 15.5f, {});
        moogText (g, "LEVEL", 371, 692, 7.0f);
        moogDelayLfo (g);
        moogStompName (g, "LFO SYNC", 225);
        moogStompName (g, "ACTIVE", 518);
        moogWordmark (g, 371, 1085);
    });
    // Time, Range, Feedback, Drive, Output, Mix, LFO Wave, LFO Rate, LFO Amount, LFO Sync
    d.at = { moogPt (225, 347), moogPt (225, 507), moogPt (225, 691), moogPt (371, 303), moogPt (371, 462), moogPt (371, 624), moogPt (518, 308), moogPt (518, 497),
             moogPt (518, 687), moogPt (225, moogStompY) };
    d.knobDiameters = { 0, 0, 0, 31, 31, 31, 42, 42, 42, 0 };
    d.rockerColour = juce::Colour (0xffc81f28);
    d.lamps = { { moogPt (371, 722), 0, true }, { moogPt (450, 398), 1 } };
    d.bypassAt = moogPt (518, moogStompY);
    return d;
}

static PanelDesign moogMF109S()
{
    auto d = moogBox ("MF-109S", "SATURATOR", 152, 109, [] (juce::Graphics& g)
    {
        moogSection (g, "ENVELOPE", 128, 322, 185, 768);
        moogSection (g, "NOISE", 422, 615, 185, 768);
        moogText (g, "AMOUNT", 225, 242);
        moogDial (g, 225, 347, 22.5f, moogPlusMinus);
        moogText (g, "FOLLOW RATE", 225, 440);
        moogDial (g, 225, 512, 15.5f, {});
        moogText (g, "SLOW", 172, 556, 7.0f);
        moogText (g, "FAST", 278, 556, 7.0f);
        moogText (g, "SENSITIVITY", 225, 583);
        moogDial (g, 225, 687, 22.5f, moogPlusMinus);
        moogDriveOutput (g, 347, 503);
        moogText (g, "LEVEL", 371, 579, 7.0f);
        moogText (g, "ENV", 371, 690, 7.0f);
        moogText (g, "TONE", 518, 242);
        moogDial (g, 518, 347, 22.5f, moogTen);
        moogText (g, "WHITE", 475, 470, 7.0f);
        moogText (g, "RED", 564, 470, 7.0f);
        moogText (g, "ENV. AMOUNT", 518, 583);
        moogDial (g, 518, 687, 22.5f, moogPlusMinus);
        moogWordmark (g, 558, 835);
        moogStompName (g, "ACTIVE", 371);
    });
    // Env Amount, Follow Rate, Sensitivity, Drive, Output, Tone, Noise Colour, Noise Env Amount
    d.at = { moogPt (225, 347), moogPt (225, 512), moogPt (225, 687), moogPt (371, 347), moogPt (371, 503), moogPt (518, 347), moogPt (518, 507), moogPt (518, 687) };
    d.knobDiameters = { 0, 31, 0, 31, 31, 0, 0, 0 };
    d.rockerColour = juce::Colour (0xffc67a1a);
    d.lamps = { { moogPt (371, 614), 0, true }, { moogPt (371, 720), 1 } };
    d.bypassAt = moogPt (371, moogStompY);
    return d;
}
