// The King Of Gear panels (besides the Oxford Drive). Included by PedalPanels.cpp inside its
// anonymous namespace (uses its Pt / Rect / font / print helpers).

//==============================================================================
/** EQ-201 Preamp, from TKOG's product photo: a cream 1590B box with a green top half carrying
    four spun-chrome-skirted black knobs (Bass, Treble over Gain, Volume), OUTPUT / +9-18V DC /
    INPUT along the top edge, "EQ-201 PREAMP" in bold green, a green BYPASS LED beside a small
    soft-touch footswitch and the "tkog" script in the corner. The two internal options (input
    buffer DIP switch, 9 V or 18 V adapter) sit below the name as small toggles so they can be
    set and automated. */
static PanelDesign tkogEQ201()
{
    static const juce::Colour cream (0xffece7d2), green (0xff568a3d), deepGreen (0xff3b6d2c), ink (0xfff3efdd);
    PanelDesign d;
    d.width = 220;
    d.height = 440;
    d.at = {
        { 58, 176 },  // Gain
        { 162, 176 }, // Volume
        { 162, 84 },  // Treble
        { 58, 84 },   // Bass
        { 52, 338 },  // Buffer (internal DIP switch)
        { 168, 338 }, // Supply (9 V / 18 V adapter)
    };
    d.knobStyle = PanelDesign::KnobStyle::spaceEcho;
    d.knobDiameter = 66.0f;
    d.bypassAt = { 110, 396 };
    d.ledAt = Pt (176, 380);
    d.ledCaption = false;
    d.ledColour = juce::Colour (0xff4cf06a);
    d.screws = false;
    d.jacks = 2;
    d.printKnobLabels = false;
    d.labelColour = deepGreen;
    d.switchText = deepGreen;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setColour (cream);
        g.fillRoundedRectangle (body, 9.0f);
        // a faint powder-coat speckle
        juce::Random rng (201);
        for (int i = 0; i < 700; ++i)
        {
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.03f + 0.03f * rng.nextFloat()));
            g.fillRect (body.getX() + rng.nextFloat() * body.getWidth(), body.getY() + rng.nextFloat() * body.getHeight(), 1.0f, 1.0f);
        }

        // the green printed field over the top half
        const Rect field (body.getX() + 9.0f, body.getY() + 9.0f, body.getWidth() - 18.0f, 216.0f);
        g.setColour (green);
        g.fillRoundedRectangle (field, 12.0f);
        g.setColour (deepGreen.withAlpha (0.5f));
        g.drawRoundedRectangle (field, 12.0f, 0.8f);

        // the top-edge legends: OUTPUT, the power polarity symbol and +9-18V DC, INPUT
        const auto small = font ("Helvetica Neue", 7.5f);
        print (g, "OUTPUT", small, ink, { 28.0f, 37.0f, 52.0f, 9.0f });
        print (g, "INPUT", small, ink, { 140.0f, 37.0f, 52.0f, 9.0f });
        print (g, "+9-18V DC", font ("Helvetica Neue", 6.5f), ink, { 80.0f, 14.0f, 60.0f, 8.0f });
        {
            const Pt p (110.0f, 27.0f);
            g.setColour (ink);
            g.drawEllipse (p.x - 3.0f, p.y - 3.0f, 6.0f, 6.0f, 0.8f);
            g.fillEllipse (p.x - 1.0f, p.y - 1.0f, 2.0f, 2.0f);
            g.drawLine (p.x - 9.0f, p.y, p.x - 4.0f, p.y, 0.8f);
            g.drawLine (p.x + 4.0f, p.y, p.x + 9.0f, p.y, 0.8f);
            g.fillEllipse (p.x - 11.5f, p.y - 1.5f, 3.0f, 3.0f);
            g.drawEllipse (p.x + 8.5f, p.y - 1.5f, 3.0f, 3.0f, 0.7f);
        }

        // knob names, in cream on the green
        const auto label = font ("Helvetica Neue", 9.5f);
        print (g, "BASS", label, ink, { 18.0f, 121.0f, 80.0f, 12.0f });
        print (g, "TREBLE", label, ink, { 122.0f, 121.0f, 80.0f, 12.0f });
        print (g, "GAIN", label, ink, { 18.0f, 212.0f, 80.0f, 12.0f });
        print (g, "VOLUME", label, ink, { 122.0f, 212.0f, 80.0f, 12.0f });

        // EQ-201 / PREAMP in heavy green type
        const auto title = juce::Font (juce::FontOptions ("Avenir Next Condensed", 33.0f, juce::Font::bold));
        print (g, "EQ-201", title, deepGreen, { 20.0f, 232.0f, 180.0f, 34.0f });
        print (g, "PREAMP", title, deepGreen, { 20.0f, 262.0f, 180.0f, 34.0f });

        // BYPASS under the LED
        print (g, "BYPASS", font ("Helvetica Neue", 8.0f), deepGreen, { 150.0f, 390.0f, 52.0f, 10.0f });

        // the tkog script
        juce::GlyphArrangement ga;
        ga.addFittedText (juce::Font (juce::FontOptions ("Snell Roundhand", 26.0f, juce::Font::bold)), "tkog",
                          14.0f, 384.0f, 70.0f, 34.0f, juce::Justification::centred, 1);
        juce::Path script;
        ga.createPath (script);
        g.setColour (deepGreen);
        g.fillPath (script);
    };
    return d;
}
