// Panels of the plugin's own utility pedals. Included by PedalPanels.cpp.

/** Noise Gate: a note and its hiss going in on the left, only the note coming out on the right. */
static PanelDesign noiseGate()
{
    static const juce::Colour ink (0xfff2efe6), openGreen (0xff5dff62);
    PanelDesign d;
    d.width = 214;
    d.height = 372;
    d.at = { { 60, 66 }, { 154, 66 }, { 60, 152 }, { 154, 146 } }; // Threshold, Decay, Depth, Listen
    d.bypassAt = { 107, 326 };
    d.ledCaption = false;
    d.footswitchLedRise = 34.0f;
    d.lamps = { { { 107, 26 }, 0, false, openGreen, "Open: lit while the gate lets the sound through" } };
    d.knobStyle = PanelDesign::KnobStyle::davies;
    d.knobDiameter = 50.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchSize = { 60.0f, 26.0f };
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b5665), 0, body.getY(), juce::Colour (0xff22333c), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 8.0f);
        const auto label = [&g] (const char* text, float x, float y) { print (g, text, font ("Helvetica Neue", 12.0f), ink, { x - 46, y - 8, 92, 16 }); };
        label ("THRESHOLD", 60, 102);
        label ("DECAY", 154, 102);
        label ("DEPTH", 60, 188);
        label ("LISTEN TO", 154, 124);
        print (g, "OPEN", font ("Helvetica Neue", 10.5f), ink.withAlpha (0.8f), { 116, 18, 40, 16 }, juce::Justification::centredLeft);

        // the picture: a decaying note in hiss, the gate, the same note without
        const auto wave = [&g] (float x0, float x1, bool hiss)
        {
            juce::Random random (3);
            juce::Path p;
            p.startNewSubPath (x0, 226);
            for (float x = x0; x <= x1; x += 1.5f)
            {
                const auto t = (x - x0) / (x1 - x0);
                const auto note = t < 0.12f ? 0.0f : 17.0f * std::exp (-(t - 0.12f) * 5.5f) * std::sin (x * 1.15f);
                const auto noise = hiss ? 3.4f * (random.nextFloat() * 2.0f - 1.0f) : 0.0f;
                p.lineTo (x, 226 + (hiss || t < 0.72f ? note : 0.0f) + noise);
            }
            g.strokePath (p, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved));
        };
        g.setColour (ink.withAlpha (0.55f));
        wave (16, 94, true);
        g.setColour (openGreen);
        wave (120, 198, false);
        g.setColour (ink);
        for (const auto x : { 103.0f, 111.0f })
            g.fillRoundedRectangle (x - 1.5f, 206, 3.0f, 40, 1.5f);

        print (g, "NOISE GATE", font ("Helvetica Neue", 24.0f), ink, { 10, 252, 194, 28 });
    };
    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        // which of the two it listens to
        const bool guitar = v.size() > 3 && v[3] >= 0.5f;
        print (g, "HERE", font ("Helvetica Neue", 11.0f), ink.withAlpha (guitar ? 0.4f : 1.0f), { 114, 160, 40, 16 });
        print (g, "GUITAR", font ("Helvetica Neue", 11.0f), ink.withAlpha (guitar ? 1.0f : 0.4f), { 154, 160, 50, 16 });
    };
    return d;
}
