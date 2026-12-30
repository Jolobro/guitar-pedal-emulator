// The Glider Fuzz panel. Included by PedalPanels.cpp inside its anonymous namespace.
// Everything on it is drawn and laid out by GliderFuzzFace.cpp.
static PanelDesign gliderFuzzPanel()
{
    PanelDesign d;
    d.width = gliderFuzzWidth;
    d.height = gliderFuzzHeight;
    d.outline.addRoundedRectangle (1.0f, 1.0f, (float) gliderFuzzWidth - 2.0f, (float) gliderFuzzHeight - 2.0f, 11.0f);
    d.screws = false;
    d.showLed = false;
    d.art = [] (juce::Graphics& g, Rect) { drawGliderFuzzBackdrop (g); };
    d.face = makeGliderFuzzFace;
    return d;
}
