// Dunlop Cry Baby panel. Included by PedalPanels.cpp inside its anonymous namespace
// (uses its Pt / Rect / font / print helpers).

/** The Cry Baby's black cast shell and ribbed rubber treadle, with a control strip beside it for
    what the real one doesn't have: the circuit selector, Q and Volume. */
static PanelDesign dunlopWah()
{
    static const juce::Colour white (0xfff2f2f2), grey (0xffa9aaae), red (0xffd8262c);
    PanelDesign d;
    d.width = 376;
    d.height = 426;
    d.at = { { 95, 210 }, { 267, 112 }, { 230, 262 }, { 304, 262 } }; // treadle, circuit, Q, volume
    d.expressionControl = 0;
    d.expressionArea = { 22.0f, 14.0f, 146.0f, 398.0f };
    d.expressionRibs = true;
    d.bypassAt = { 267, 370 };
    d.ledAt = Pt (267, 330);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::smoothBlack;
    d.knobDiameters = { 0.0f, 46.0f, 40.0f, 40.0f };
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -135.0f;
    d.rotaryStepDeg = 45.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;

    d.art = [] (juce::Graphics& g, Rect)
    {
        // the treadle's well
        g.setColour (juce::Colour (0xff080809));
        g.fillRoundedRectangle ({ 14.0f, 6.0f, 162.0f, 414.0f }, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawRoundedRectangle ({ 14.5f, 6.5f, 161.0f, 413.0f }, 14.0f, 1.0f);

        print (g, "CIRCUIT", font ("Arial", 11.0f, true), grey, { 197.0f, 24.0f, 140.0f, 14.0f });
        const Pt c (267.0f, 112.0f);
        for (int i = 0; i < pe::wah::numTypes; ++i)
        {
            const auto a = juce::degreesToRadians (-135.0f + 45.0f * (float) i);
            const Pt dir (std::sin (a), -std::cos (a));
            g.setColour (grey);
            g.drawLine ({ c + dir * 27.0f, c + dir * 32.0f }, 1.4f);
        }

        // the name plate
        print (g, "Cry Baby", font ("Snell Roundhand", 34.0f, true), white, { 193.0f, 178.0f, 148.0f, 38.0f });
        print (g, "DUNLOP", font ("Arial Black", 9.0f, true), red, { 193.0f, 214.0f, 148.0f, 12.0f });

        print (g, "Q", font ("Arial", 11.0f, true), white, { 200.0f, 292.0f, 60.0f, 14.0f });
        print (g, "VOLUME", font ("Arial", 11.0f, true), white, { 274.0f, 292.0f, 60.0f, 14.0f });
        for (float x : { 230.0f, 304.0f }) // noon: as the real circuit comes
        {
            g.setColour (grey);
            g.fillEllipse (Rect (3.6f, 3.6f).withCentre ({ x, 236.0f }));
        }
    };

    // the circuit names round the selector, the chosen one lit
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < 2)
            return;
        static const char* names[] = { "CRY BABY", "CLYDE", "V846", "V847", "BOOMERANG", "COLORSOUND", "BASS" };
        static const Rect places[] = { { 188, 139, 60, 13 }, { 190, 105, 44, 13 }, { 208, 72, 38, 13 }, { 247, 62, 40, 13 },
                                       { 285, 72, 66, 13 }, { 302, 105, 68, 13 }, { 288, 139, 40, 13 } };
        const int chosen = pe::rotaryIndex (v[1], pe::wah::numTypes);
        for (int i = 0; i < pe::wah::numTypes; ++i)
            print (g, names[i], font ("Arial", 9.5f, true), i == chosen ? juce::Colour (0xffff5a4a) : white, places[i]);
    };
    return d;
}
