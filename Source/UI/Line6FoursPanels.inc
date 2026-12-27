// Line 6 MM4, FM4, DM4 and AM4. Included by PedalPanels.cpp inside its anonymous namespace, after Line6Panels.inc.

/** The DL4's face in another colour: model dial, five knobs, a live read-out of what each knob does, one stomp switch.
    The dial lettering of the AM4 and FM4 follows the front panels printed in their manuals. */
struct Line6Face
{
    juce::Colour body, deep, lettering;
    const char* title;
    const char* knobs[5];
    const char* const* names;
    const char* const* sources;
    std::vector<const char*> toggles; // names of the toggle switches after the five knobs
    std::function<std::array<dl4::Reading, 5> (int model, const double* knobs, const std::vector<float>& all)> read;
};

static PanelDesign line6Four (const Line6Face& face)
{
    static const juce::Colour ink (0xff141614), white (0xfff6fff8);
    static constexpr float dialX = 168, dialY = 172, knobY = 166, stompY = 350, ledY = 303;
    static constexpr float knobX[] = { 380, 471, 562, 653, 744 };
    static constexpr float toggleX[] = { 612, 188 };
    PanelDesign d;
    d.width = 800;
    d.height = 430;
    d.at = { { dialX, dialY }, { knobX[0], knobY }, { knobX[1], knobY }, { knobX[2], knobY }, { knobX[3], knobY }, { knobX[4], knobY } };
    for (size_t i = 0; i < face.toggles.size(); ++i)
        d.at.push_back ({ toggleX[i], 334 });
    d.bypassAt = { 400, stompY };
    d.knobStyle = PanelDesign::KnobStyle::barGrip;
    d.knobDiameter = 58.0f;
    d.knobDiameters = { 66.0f };
    d.rotaryAsKnob = true;
    d.rotaryStepDeg = 22.5f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.printFootswitchLabels = false;
    d.footswitchLedRise = stompY - ledY;
    d.ledCaption = false;
    d.labelColour = face.lettering;
    d.switchText = juce::Colours::transparentBlack;
    d.art = [face] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (face.body.brighter (0.18f), 0, body.getY(), face.body.darker (0.22f), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 8.0f);
        auto groove = [&] (const juce::Path& p)
        {
            g.setColour (face.deep.withAlpha (0.65f));
            g.strokePath (p, juce::PathStrokeType (2.0f));
            g.setColour (juce::Colours::white.withAlpha (0.28f));
            g.strokePath (p, juce::PathStrokeType (1.0f), juce::AffineTransform::translation (0.0f, 1.6f));
        };
        juce::Path arch;
        arch.startNewSubPath (56, 58);
        arch.quadraticTo (400, -34, 744, 58);
        arch.closeSubPath();
        groove (arch.createPathWithRoundedCorners (8.0f));
        print (g, "LINE 6", font ("Helvetica Neue", 21.0f), face.lettering, { 330, 16, 140, 24 });
        print (g, face.title, font ("Avenir Next", 12.0f), face.lettering, { 280, 39, 240, 15 });

        const Rect plate (10, 66, 780, 206);
        g.setColour (face.deep);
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
            g.setColour (face.deep);
            g.fillEllipse (Rect (size + 14.0f, size + 14.0f).withCentre (c));
            g.setColour (face.body);
            g.drawEllipse (Rect (size + 11.0f, size + 11.0f).withCentre (c), 3.0f);
        };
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
            print (g, face.knobs[i], font ("Avenir Next", 13.0f), ink, { c.x - 45, 209, 90, 16 });
        }
        well ({ dialX, dialY }, 66.0f);
        print (g, "ON", font ("Avenir Next", 14.0f), face.lettering, { 350, 382, 100, 18 });
        for (size_t i = 0; i < face.toggles.size(); ++i)
            print (g, face.toggles[i], font ("Avenir Next", 11.0f), face.lettering, { toggleX[i] - 50, 286, 100, 14 });
        juce::Path foot;
        foot.startNewSubPath (70, 414);
        foot.quadraticTo (400, 398, 730, 414);
        groove (foot);
    };
    d.live = [face] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < 6 + face.toggles.size())
            return;
        const int at = rotaryIndex (v[0], l6::numModels), m = l6::modelAt (at);
        for (int i = 0; i < l6::numModels; ++i)
        {
            const float a = juce::degreesToRadians (22.5f * (float) i);
            const Pt dot (dialX + 44.0f * std::sin (a), dialY - 44.0f * std::cos (a));
            const bool on = i == at;
            g.setColour (on ? juce::Colour (0xffd01f12) : ink);
            g.fillEllipse (Rect (on ? 5.0f : 3.0f, on ? 5.0f : 3.0f).withCentre (dot));
            const auto f = font ("Avenir Next Condensed", 12.5f);
            const auto colour = on ? juce::Colour (0xffb51509) : ink;
            const juce::String name = juce::String (face.names[l6::modelAt (i)]).toUpperCase();
            if (i == 0 || i == 8)
                print (g, name, f, colour, Rect (150, 15).withCentre ({ dialX, i == 0 ? 79.0f : 263.0f }));
            else if (i < 8)
                print (g, name, f, colour, Rect (115, 15).withPosition (i == 4 ? 220.0f : i == 1 || i == 7 ? 196.0f : 217.0f, dialY - 7.5f + 23.0f * (float) (i - 4)), juce::Justification::centredLeft);
            else
                print (g, name, f, colour, Rect (110, 15).withPosition (i == 12 ? 6.0f : i == 9 || i == 15 ? 30.0f : 9.0f, dialY - 7.5f + 23.0f * (float) (12 - i)), juce::Justification::centredRight);
        }
        g.setColour (ink);
        g.fillRoundedRectangle (Rect (346, 76, 160, 21), 6.0f);
        print (g, juce::String (face.names[m]).toUpperCase(), font ("Avenir Next", 12.5f), white, { 350, 76, 152, 21 });
        print (g, face.sources[m], font ("Avenir Next", 12.0f), ink, { 516, 76, 262, 21 }, juce::Justification::centredLeft);

        const double knobs[5] = { v[1], v[2], v[3], v[4], v[5] };
        const auto readings = face.read (m, knobs, v);
        for (int i = 0; i < 5; ++i)
        {
            const Rect r (knobX[i] - 45.0f, 225, 90, 40);
            g.setColour (face.deep.withMultipliedBrightness (0.32f).withMultipliedSaturation (0.6f));
            g.fillRoundedRectangle (r.reduced (2.0f), 4.0f);
            print (g, readings[(size_t) i].name, font ("Avenir Next", 10.0f), face.body.interpolatedWith (juce::Colours::white, 0.62f), r.withHeight (19.0f).translated (0, 2).reduced (4, 0));
            print (g, readings[(size_t) i].value, font ("Avenir Next", 12.5f), white, r.withTrimmedTop (18.0f).reduced (4, 0).translated (0, -2));
        }
        for (size_t i = 0; i < face.toggles.size(); ++i)
        {
            const bool on = v[6 + i] >= 0.5f, isSync = juce::String (face.toggles[i]) == "SYNC";
            print (g, isSync ? (on ? "TEMPO" : "FREE") : (on ? "ON" : "OFF"), font ("Avenir Next", 11.0f), face.lettering, { toggleX[i] - 50, 356, 100, 14 });
        }
    };
    return d;
}

static PanelDesign line6MM4()
{
    return line6Four ({ juce::Colour (0xff2f6fc4), juce::Colour (0xff17407c), juce::Colours::white, "MM4 MODULATION MODELER", { "SPEED", "DEPTH", "TWEAK", "TWEEZ", "MIX" },
                        mm4::names, mm4::sources, { "SYNC" }, [] (int m, const double* k, const std::vector<float>& v) { return mm4::readings (m, k, v[6] >= 0.5f); } });
}
static PanelDesign line6FM4()
{
    return line6Four ({ juce::Colour (0xff7650b8), juce::Colour (0xff412874), juce::Colours::white, "FM4 FILTER MODELER", { "FREQ", "Q", "SPEED", "MODE", "MIX" },
                        fm4::names, fm4::sources, { "SYNC" }, [] (int m, const double* k, const std::vector<float>& v) { return fm4::readings (m, k, v[6] >= 0.5f); } });
}
static PanelDesign line6DM4()
{
    return line6Four ({ juce::Colour (0xffd2a640), juce::Colour (0xff7c5c17), juce::Colour (0xff17130a), "DM4 DISTORTION MODELER", { "DRIVE", "BASS", "MID", "TREBLE", "VOLUME" },
                        dm4::names, dm4::sources, {}, [] (int m, const double* k, const std::vector<float>&) { return dm4::readings (m, k); } });
}
static PanelDesign line6AM4()
{
    return line6Four ({ juce::Colour (0xffb23434), juce::Colour (0xff651616), juce::Colours::white, "AM4 AMP MODELER", { "DRIVE", "BASS", "MID", "TREBLE", "VOLUME" },
                        am4::names, am4::sources, { "GATE", "CAB" }, [] (int m, const double* k, const std::vector<float>&) { return am4::readings (m, k); } });
}
