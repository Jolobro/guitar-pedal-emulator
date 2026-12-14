// EarthQuaker Devices panels. Included by PedalPanels.cpp inside its anonymous namespace
// (uses its Pt / Rect / font / print helpers).

//==============================================================================
/** Rainbow Machine V2, from the user's photo: hot pink box, white top panel with pink
    double-ringed white knobs, the rainbow arcs behind the second row, the script title, and
    two footswitches (Magic left, Activate right). Photo pixels scaled by 0.3243 from the
    enclosure's top-left corner. */
static PanelDesign rainbowMachine()
{
    static const juce::Colour pink (0xffe8559c), deep (0xffc93a80), white (0xfffdfbfc);
    static const Pt magicLed (58, 288);
    PanelDesign d;
    d.width = 300;
    d.height = 373;
    d.at = {
        { 63, 68 },   // Primary
        { 150, 68 },  // Pitch
        { 237, 68 },  // Secondary
        { 63, 145 },  // Magic
        { 150, 145 }, // Tone
        { 237, 145 }, // Tracking
        { 58, 324 },  // Magic footswitch
    };
    d.bypassAt = { 242, 324 };
    d.ledAt = Pt (242, 288);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::whiteScallop;
    d.knobDiameter = 36.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = white;
    // the board prints a footswitch's name over its LED; the art prints "Magic" under the switch instead
    d.inkAt = [] (Pt p) { return p.getDistanceFrom (magicLed) < 4.0f ? juce::Colours::transparentBlack : white; };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setColour (pink);
        g.fillRoundedRectangle (body, 10.0f);

        // the white top panel, with the rainbow arcs printed over its lower half
        const Rect panel (14.5f, 11.5f, 271.0f, 209.0f);
        g.setColour (white);
        g.fillRoundedRectangle (panel, 9.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (panel.withTrimmedTop (90.0f).toNearestInt());
            const Pt c (150.0f, 233.0f);
            const float edges[] = { 119, 108, 97, 84, 72, 60, 48, 33 };
            for (int i = 0; i < 8; ++i)
            {
                g.setColour (i % 2 == 0 ? pink : white);
                g.fillEllipse (Rect (edges[i] * 2.0f, edges[i] * 2.0f).withCentre (c));
            }
            g.setColour (white);
            g.fillEllipse (Rect (44.0f, 44.0f).withCentre (c));
        }

        // double pink rings round every knob, filled white where they sit on the arcs
        for (auto k : { Pt (63, 68), Pt (150, 68), Pt (237, 68), Pt (63, 145), Pt (150, 145), Pt (237, 145) })
        {
            g.setColour (white);
            g.fillEllipse (Rect (51.0f, 51.0f).withCentre (k));
            g.setColour (pink);
            g.drawEllipse (Rect (47.0f, 47.0f).withCentre (k), 2.4f);
            g.drawEllipse (Rect (41.0f, 41.0f).withCentre (k.translated (0.0f, 1.0f)), 1.8f);
        }

        // top row names in pink; second row in white outlined in pink, on the arcs
        const auto rounded = font ("Arial Rounded MT Bold", 14.0f);
        for (auto [name, x] : { std::pair { "Primary", 63.0f }, std::pair { "Pitch", 150.0f }, std::pair { "Secondary", 237.0f } })
            print (g, name, rounded, pink, { x - 45.0f, 98.0f, 90.0f, 16.0f });
        for (auto [name, x] : { std::pair { "Magic", 61.0f }, std::pair { "Tone", 150.0f }, std::pair { "Tracking", 238.0f } })
        {
            juce::GlyphArrangement ga;
            ga.addFittedText (rounded, name, x - 45.0f, 187.0f, 90.0f, 16.0f, juce::Justification::centred, 1);
            juce::Path p;
            ga.createPath (p);
            g.setColour (deep);
            g.strokePath (p, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (white);
            g.fillPath (p);
        }

        // the jack arrows and the 9V centre-negative symbol along the top
        juce::Path up, down;
        up.addTriangle (63.0f, 17.5f, 59.0f, 24.5f, 67.0f, 24.5f);
        down.addTriangle (237.0f, 24.5f, 233.0f, 17.5f, 241.0f, 17.5f);
        g.setColour (pink);
        g.fillPath (up);
        g.fillPath (down);
        g.drawEllipse (Rect (5.0f, 5.0f).withCentre ({ 142.0f, 19.0f }), 0.8f);
        g.drawEllipse (Rect (5.0f, 5.0f).withCentre ({ 158.0f, 19.0f }), 0.8f);
        g.drawEllipse (Rect (5.0f, 5.0f).withCentre ({ 150.0f, 19.0f }), 0.8f);
        g.drawLine (144.5f, 19.0f, 147.5f, 19.0f, 0.8f);
        g.drawLine (152.5f, 19.0f, 155.5f, 19.0f, 0.8f);
        print (g, "9V", font ("Arial Rounded MT Bold", 8.0f), pink, { 140.0f, 22.5f, 20.0f, 9.0f });

        // EXP jack label up the left edge
        printRotated (g, "EXP", font ("Arial Rounded MT Bold", 8.5f), white, { -6.0f, 199.0f, 30.0f, 10.0f }, -90.0f);

        // the title: outlined script, then the maker
        {
            const auto script = font ("Luminari", 34.0f, false);
            juce::GlyphArrangement ga;
            ga.addFittedText (script, "Rainbow Machine", 22.0f, 206.0f, 252.0f, 40.0f, juce::Justification::centred, 1);
            juce::Path p;
            ga.createPath (p);
            g.setColour (deep);
            g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (white);
            g.fillPath (p);
            print (g, "TM", font ("Arial", 5.0f), white, { 272.0f, 214.0f, 10.0f, 6.0f });
        }
        {
            juce::AttributedString maker;
            maker.append ("EarthQuaker", font ("Avenir Next", 13.0f, true), white);
            maker.append ("Devices", font ("Avenir Next", 13.0f, false), white);
            maker.setJustification (juce::Justification::centred);
            maker.draw (g, { 40.0f, 244.0f, 220.0f, 16.0f });
        }

        // footswitch names under the switches
        const auto small = font ("Arial Rounded MT Bold", 11.0f);
        print (g, "Magic", small, white, { 18.0f, 352.0f, 80.0f, 14.0f });
        print (g, "Activate", small, white, { 202.0f, 352.0f, 80.0f, 14.0f });
    };
    return d;
}
