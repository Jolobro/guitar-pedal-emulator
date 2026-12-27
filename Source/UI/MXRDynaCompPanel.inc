// MXR Dyna Comp panel, traced from Dunlop's product photo of the M102. Included by PedalPanels.cpp after
// MXRDistortionPanel.inc (uses its mxrLettering) and MXRPhaserPanel.inc's helpers.

/** Red hammered box, two knobs, the MXR badge and the name in wide lower case. */
static PanelDesign mxrDynaComp()
{
    static const juce::Colour ink (0xff1c1214);
    static const Pt light (118, 257);
    PanelDesign d;
    d.width = 236;
    d.height = 440;
    d.at = { { 61, 87 }, { 175, 87 } }; // Output, Sensitivity
    d.bypassAt = { 118, 318 };
    d.ledAt = light;
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::mxr;
    d.knobDiameter = 96.0f;
    d.printKnobLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        hammertone (g, body, 1972, 0.05f);
        const auto nameFont = font ("Helvetica Neue", 14.0f);
        print (g, "OUTPUT", nameFont, ink, { 11, 143, 100, 16 });
        print (g, "SENSITIVITY", nameFont, ink, { 125, 143, 100, 16 });
        const auto jackFont = font ("Helvetica Neue", 12.0f);
        printRotated (g, "OUTPUT", jackFont, ink, Rect (60, 14).withCentre ({ 22, 204 }), -90.0f);
        printRotated (g, "INPUT", jackFont, ink, Rect (50, 14).withCentre ({ 214, 204 }), 90.0f);

        g.setColour (ink);
        g.drawRoundedRectangle (Rect (118, 46).withCentre ({ 118, 204 }), 10.0f, 2.8f);
        mxrLettering (g, "MXR", font ("Helvetica Neue", 40.0f), ink, { 118, 204 }, 94.0f, 22.0f);
        g.setColour (juce::Colour (0xff17171a));
        g.fillEllipse (Rect (30, 30).withCentre (light));
        mxrLettering (g, "dyna comp", font ("Helvetica Neue", 30.0f, false), ink, { 118, 391 }, 172.0f, 26.0f);
    };
    return d;
}
