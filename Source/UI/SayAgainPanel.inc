// The Say Again panel. Included by PedalPanels.cpp inside its anonymous namespace.
// Everything on it is drawn and laid out by SayAgainFace.cpp.
static PanelDesign sayAgainPanel()
{
    PanelDesign d;
    d.width = sayAgainWidth;
    d.height = sayAgainHeight;
    d.outline.addRoundedRectangle (1.0f, 1.0f, (float) sayAgainWidth - 2.0f, (float) sayAgainHeight - 2.0f, 18.0f);
    d.screws = false;
    d.showLed = false;
    d.art = [] (juce::Graphics& g, Rect) { drawSayAgainBackdrop (g); };
    d.face = makeSayAgainFace;
    return d;
}
