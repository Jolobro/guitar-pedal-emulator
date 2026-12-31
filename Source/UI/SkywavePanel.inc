// The Skywave panel. Included by PedalPanels.cpp inside its anonymous namespace.
// Everything on it is drawn and laid out by SkywaveFace.cpp.
static PanelDesign skywavePanel()
{
    PanelDesign d;
    d.width = skywaveWidth;
    d.height = skywaveHeight;
    d.outline.addRoundedRectangle (1.0f, 1.0f, (float) skywaveWidth - 2.0f, (float) skywaveHeight - 2.0f, 14.0f);
    d.screws = false;
    d.showLed = false;
    d.art = [] (juce::Graphics& g, Rect) { drawSkywaveBackdrop (g); };
    d.face = makeSkywaveFace;
    return d;
}
