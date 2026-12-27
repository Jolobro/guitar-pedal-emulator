// MXR Phaser panel: the orange Phase 100 box with the controls of the Phase 95 and Deep Phase added, looks
// taken from Dunlop's product photos. Included by PedalPanels.cpp (uses its Pt / Rect / font / print helpers).

/** Speed and the phaser selector on top, one block of controls per phaser; the
    blocks that belong to the other phasers fade, and the name at the bottom follows the selector. */
static PanelDesign mxrPhaser()
{
    static const juce::Colour ink (0xff17110c);
    static const Rect box95 (14, 146, 104, 104), box100 (124, 146, 122, 104), boxDeep (252, 146, 104, 104);
    PanelDesign d;
    d.width = 370;
    d.height = 440;
    d.at = { { 100, 74 }, { 280, 211 }, { 264, 88 }, { 185, 220 },   // Speed, Feedback, Mode, Intensity
             { 42, 206 }, { 90, 206 }, { 330, 204 } };              // 45/90, Script, Mode II
    d.bypassAt = { 185, 352 };
    d.ledAt = Pt (185, 314);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::mxr;
    d.knobDiameters = { 62.0f, 42.0f, 54.0f, 42.0f };
    d.rotaryAsKnob = true;
    d.rotaryAngles = { { pe::mxrphase::mode, { -60.0f, 60.0f } }, { pe::mxrphase::intensity, { -66.0f, 44.0f } } };
    d.litButtons = { { pe::mxrphase::stages90, juce::Colour (0xfff4f8ff) }, { pe::mxrphase::script, juce::Colour (0xffffc62e) }, { pe::mxrphase::modeII, juce::Colour (0xffffb020) } };
    d.litButtonSize = 22.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;

    d.art = [] (juce::Graphics& g, Rect body)
    {
        hammertone (g, body, 11, 0.035f);
        const auto labels = font ("Helvetica Neue", 13.0f);
        print (g, "SPEED", labels, ink, { 60, 111, 80, 15 });

        // slow and fast waves either side of the Speed knob, as on the Phase 100
        juce::Path slow, fast;
        for (int i = 0; i <= 40; ++i)
        {
            const auto t = (float) i / 40.0f, s = std::sin (juce::MathConstants<float>::twoPi * t), f = std::sin (4.0f * juce::MathConstants<float>::twoPi * t);
            const Pt a (51.0f + 18.0f * t, 107.0f + 7.0f * s), b (131.0f + 20.0f * t, 107.0f + 7.0f * f);
            i == 0 ? slow.startNewSubPath (a) : slow.lineTo (a);
            i == 0 ? fast.startNewSubPath (b) : fast.lineTo (b);
        }
        g.setColour (ink);
        g.strokePath (slow, juce::PathStrokeType (1.3f));
        g.strokePath (fast, juce::PathStrokeType (1.3f));

        // the badge
        const Rect badge (118, 260, 134, 42);
        g.drawRoundedRectangle (badge, 10.0f, 3.6f);
        print (g, "MXR", widened (panelFont ("Helvetica Neue", 31.0f, juce::Font::bold), 1.42f), ink, badge.translated (0, 1));
    };

    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        using namespace pe::mxrphase;
        if (v.size() < (size_t) numKnobs)
            return;
        const int chosen = pe::rotaryIndex (v[mode], numModes);
        auto shade = [chosen] (int m) { return ink.withAlpha (m == chosen ? 1.0f : 0.46f); };

        // round the selector
        const auto names = font ("Helvetica Neue", 13.0f);
        print (g, "95", names, shade (phase95), { 201, 62, 30, 15 }, juce::Justification::centredRight);
        print (g, "100", names, shade (phase100), { 244, 40, 40, 15 });
        print (g, "DEEP", names, shade (deepPhase), { 297, 62, 44, 15 }, juce::Justification::centredLeft);

        const Rect boxes[] = { box95, box100, boxDeep };
        const char* titles[] = { "PHASE 95", "PHASE 100", "DEEP PHASE" };
        for (int m = 0; m < numModes; ++m)
        {
            if (m == chosen)
            {
                g.setColour (juce::Colours::white.withAlpha (0.16f));
                g.fillRoundedRectangle (boxes[m], 7.0f);
            }
            g.setColour (shade (m));
            g.drawRoundedRectangle (boxes[m], 7.0f, m == chosen ? 1.8f : 1.1f);
            print (g, titles[m], font ("Helvetica Neue", 11.0f), shade (m), boxes[m].withHeight (18.0f).translated (0, 2));
        }

        // Phase 95: 45 / 90 with the stage count in use standing out, and Script
        const auto small = font ("Helvetica Neue", 12.0f);
        const bool four = v[stages90] >= 0.5f;
        auto part = [&] (bool on) { return shade (phase95).withMultipliedAlpha (on ? 1.0f : 0.55f); };
        print (g, "45", small, part (! four), { 20, 176, 17, 14 }, juce::Justification::centredRight);
        print (g, "/", small, shade (phase95), { 37, 176, 8, 14 });
        print (g, "90", small, part (four), { 45, 176, 18, 14 }, juce::Justification::centredLeft);
        print (g, "Script", font ("Snell Roundhand", 18.0f), shade (phase95), { 64, 171, 52, 22 });
        print (g, four ? "4 stages" : "2 stages", font ("Helvetica Neue", 11.0f), shade (phase95), { 16, 226, 52, 13 });
        print (g, v[script] >= 0.5f ? "vintage" : "modern", font ("Helvetica Neue", 11.0f), shade (phase95), { 64, 226, 52, 13 });

        // Phase 100: MXR's four symbols, tall = with feedback, long arrow = wide sweep
        const int position = pe::rotaryIndex (v[intensity], 4);
        const Pt places[] = { { 145, 201 }, { 166, 177 }, { 204, 177 }, { 225, 201 } };
        for (int i = 0; i < 4; ++i)
        {
            const bool tall = i % 2 == 0, wide = i < 2;
            const auto h = tall ? 15.0f : 7.5f, w = 7.5f, gap = wide ? 3.4f : 2.2f, reach = wide ? 14.0f : 5.0f;
            const auto p = places[i];
            g.setColour (shade (phase100).withMultipliedAlpha (i == position ? 1.0f : 0.5f));
            const auto stroke = i == position ? 1.5f : 1.0f;
            for (float side : { -1.0f, 1.0f })
                g.drawEllipse (Rect (w, h).withCentre ({ p.x + side * gap, p.y }), stroke);
            g.drawLine (p.x - reach, p.y, p.x + reach, p.y, stroke);
            for (float side : { -1.0f, 1.0f })
            {
                juce::Path head;
                head.addTriangle (p.x + side * (reach + 2.5f), p.y, p.x + side * (reach - 1.0f), p.y - 2.0f, p.x + side * (reach - 1.0f), p.y + 2.0f);
                g.fillPath (head);
            }
        }

        // Deep Phase
        print (g, "FDBK", small, shade (deepPhase), { 256, 234, 48, 14 });
        print (g, "MODE II", font ("Helvetica Neue", 11.0f), shade (deepPhase), { 304, 175, 50, 14 });
        print (g, v[modeII] >= 0.5f ? "8 stages" : "4 stages", font ("Helvetica Neue", 11.0f), shade (deepPhase), { 304, 224, 50, 13 });

        // the name, in MXR's wide lower case
        static const char* full[] = { "phase 95", "phase 100", "deep phase" };
        print (g, full[chosen], widened (panelFont ("Helvetica Neue", 30.0f, juce::Font::plain), 1.2f), ink, { 60, 388, 250, 38 });
    };
    return d;
}
