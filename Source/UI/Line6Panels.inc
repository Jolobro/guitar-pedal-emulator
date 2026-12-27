// Line 6 DL4. Included by PedalPanels.cpp inside its anonymous namespace.

/** Laid out from the user's photo: green casting with an arched top, a brushed plate with the model dial and five
    knobs, four stomp switches along the bottom. Added: ON in the middle, Bank, Sync, and a read-out of what
    each knob does on the chosen model. Plain lettering, no logo artwork. */
static PanelDesign line6DL4()
{
    static const juce::Colour green (0xff36a862), deep (0xff1c6b3c), ink (0xff141614), white (0xfff6fff8), red (0xffff3b2a);
    static constexpr float dialX = 168, dialY = 172, knobY = 166, ledY = 306, stompY = 352;
    static constexpr float knobX[] = { 380, 471, 562, 653, 744 }, stompX[] = { 84, 292, 508, 716 };
    PanelDesign d;
    d.width = 800;
    d.height = 450;
    d.at = { { dialX, dialY }, { 194, 330 }, { knobX[0], knobY }, { knobX[1], knobY }, { knobX[2], knobY }, { knobX[3], knobY }, { knobX[4], knobY },
             { 612, 334 }, { stompX[0], stompY }, { stompX[1], stompY }, { stompX[2], stompY }, { stompX[3], stompY } };
    d.bypassAt = { 400, stompY };
    d.knobStyle = PanelDesign::KnobStyle::barGrip;
    d.knobDiameter = 58.0f;
    d.knobDiameters = { 66.0f };
    d.rotaryAsKnob = true;
    d.rotaryStepDeg = 22.5f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.printFootswitchLabels = false;
    d.footswitchLeds = false;
    d.footswitchLedRise = stompY - ledY;
    d.ledCaption = false;
    d.labelColour = white;
    d.switchText = juce::Colours::transparentBlack;
    for (int i = 0; i < 4; ++i)
        d.lamps.push_back ({ { stompX[i], ledY }, i, false, red, {} });
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (green.brighter (0.18f), 0, body.getY(), green.darker (0.22f), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 8.0f);
        auto groove = [&] (const juce::Path& p)
        {
            g.setColour (deep.withAlpha (0.65f));
            g.strokePath (p, juce::PathStrokeType (2.0f));
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.strokePath (p, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0.0f, 1.6f));
        };
        juce::Path arch;
        arch.startNewSubPath (56, 58);
        arch.quadraticTo (400, -34, 744, 58);
        arch.closeSubPath();
        groove (arch.createPathWithRoundedCorners (8.0f));
        print (g, "LINE 6", font ("Helvetica Neue", 21.0f), white, { 330, 16, 140, 24 });
        print (g, "DL4 DELAY MODELER", font ("Avenir Next", 12.0f), white, { 300, 39, 200, 15 });

        // the brushed plate
        const Rect plate (10, 66, 780, 206);
        g.setColour (deep);
        g.fillRoundedRectangle (plate.expanded (4.0f), 12.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffdfe2df), 0, plate.getY(), juce::Colour (0xffb9bebb), 0, plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 9.0f);
        juce::Random grain (6);
        for (float y = plate.getY() + 3.0f; y < plate.getBottom() - 3.0f; y += 1.0f)
        {
            g.setColour ((grain.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f * grain.nextFloat()));
            g.fillRect (Rect (plate.getX() + 4.0f, y, plate.getWidth() - 8.0f, 1.0f));
        }
        auto well = [&] (Pt c, float size)
        {
            g.setColour (deep);
            g.fillEllipse (Rect (size + 14.0f, size + 14.0f).withCentre (c));
            g.setColour (green);
            g.drawEllipse (Rect (size + 11.0f, size + 11.0f).withCentre (c), 3.0f);
        };
        static const char* const names[] = { "DELAY TIME", "REPEATS", "TWEAK", "TWEEZ", "MIX" };
        for (int i = 0; i < 5; ++i)
        {
            const Pt c (knobX[i], knobY);
            well (c, 58.0f);
            g.setColour (ink);
            for (int t = 0; t <= 10; ++t)
            {
                const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) t);
                g.fillEllipse (Rect (2.6f, 2.6f).withCentre (c.translated (41.0f * std::sin (a), -41.0f * std::cos (a))));
            }
            print (g, names[i], font ("Avenir Next", 13.0f), ink, { c.x - 45, 209, 90, 16 });
        }
        well ({ dialX, dialY }, 66.0f);

        static const char* const letters[] = { "A", "B", "C", "TAP TEMPO" };
        static const char* const jobs[] = { "RECORD / OVERDUB", "PLAY / STOP", "PLAY ONCE", "1/2 SPEED / REVERSE" };
        for (int i = 0; i < 4; ++i)
        {
            print (g, letters[i], font ("Avenir Next", 14.0f), white, { stompX[i] - 75, 384, 150, 18 });
            print (g, jobs[i], font ("Avenir Next", 11.0f), white, { stompX[i] - 75, 402, 150, 15 });
        }
        print (g, "ON", font ("Avenir Next", 14.0f), white, { 350, 384, 100, 18 });
        print (g, "MODELS", font ("Avenir Next", 11.0f), white, { 144, 286, 100, 14 });
        print (g, "SYNC", font ("Avenir Next", 11.0f), white, { 562, 286, 100, 14 });
        juce::Path foot;
        foot.startNewSubPath (70, 432);
        foot.quadraticTo (400, 416, 730, 432);
        groove (foot);
    };
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        using P = Line6DL4;
        if (v.size() < (size_t) P::numControls)
            return;
        const int bank = dl4::bankIndex (v[P::bank]), at = rotaryIndex (v[P::model], dl4::numPositions), m = dl4::modelAt (bank, at);
        const bool synced = v[P::sync] >= 0.5f;

        // the names round the dial, from 12 o'clock: down the right, the looper at the bottom, up the left
        for (int i = 0; i < dl4::numPositions; ++i)
        {
            const float a = juce::degreesToRadians (22.5f * (float) i);
            const Pt dot (dialX + 44.0f * std::sin (a), dialY - 44.0f * std::cos (a));
            const bool on = i == at;
            g.setColour (on ? juce::Colour (0xffd01f12) : ink);
            g.fillEllipse (Rect (on ? 5.0f : 3.0f, on ? 5.0f : 3.0f).withCentre (dot));
            const auto f = font ("Avenir Next Condensed", 12.5f);
            const auto colour = on ? juce::Colour (0xffb51509) : ink;
            const juce::String name = juce::String (dl4::modelName (dl4::modelAt (bank, i))).toUpperCase();
            if (i == 0 || i == 8)
                print (g, name, f, colour, Rect (150, 15).withCentre ({ dialX, i == 0 ? 79.0f : 263.0f }));
            else if (i < 8)
                print (g, name, f, colour, Rect (110, 15).withPosition (i == 4 ? 220.0f : i == 1 || i == 7 ? 196.0f : 217.0f, dialY - 7.5f + 23.0f * (float) (i - 4)), juce::Justification::centredLeft);
            else
                print (g, name, f, colour, Rect (110, 15).withPosition (i == 12 ? 6.0f : i == 9 || i == 15 ? 30.0f : 9.0f, dialY - 7.5f + 23.0f * (float) (12 - i)), juce::Justification::centredRight);
        }

        // which model, and what it imitates
        g.setColour (ink);
        g.fillRoundedRectangle (Rect (346, 76, 160, 21), 6.0f);
        print (g, juce::String (dl4::modelName (m)).toUpperCase(), font ("Avenir Next", 12.5f), white, { 350, 76, 152, 21 });
        print (g, dl4::modelSource (m), font ("Avenir Next", 12.0f), ink, { 516, 76, 262, 21 }, juce::Justification::centredLeft);

        // what every knob does on it
        const dl4::Reading readings[] = { dl4::timeReading (m, v[P::time], synced), dl4::repeatsReading (m, v[P::repeats]), dl4::tweakReading (m, v[P::tweak], synced),
                                          dl4::tweezReading (m, v[P::tweez]), dl4::mixReading (m, v[P::mix]) };
        for (int i = 0; i < 5; ++i)
        {
            const Rect r (knobX[i] - 45.0f, 225, 90, 40);
            g.setColour (juce::Colour (0xff1d2b22));
            g.fillRoundedRectangle (r.reduced (2.0f), 4.0f);
            print (g, readings[i].name, font ("Avenir Next", 10.0f), juce::Colour (0xffa9d8b8), r.withHeight (19.0f).translated (0, 2).reduced (4, 0));
            print (g, readings[i].value, font ("Avenir Next", 12.5f), white, r.withTrimmedTop (18.0f).reduced (4, 0).translated (0, -2));
        }
        print (g, bank == dl4::mk2Bank ? "MKII" : "DL4", font ("Avenir Next", 11.0f), white, { 144, 356, 100, 14 });
        print (g, synced ? "TEMPO" : "FREE", font ("Avenir Next", 11.0f), white, { 562, 356, 100, 14 });
    };
    return d;
}
