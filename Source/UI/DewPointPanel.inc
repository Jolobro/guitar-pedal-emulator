// The Dew Point panel. Included by PedalPanels.cpp inside its anonymous namespace.
// Everything on it is drawn and laid out by DewPointFace.cpp.
static PanelDesign dewPointPanel()
{
    PanelDesign d;
    d.width = dewPointWidth;
    d.height = dewPointHeight;
    d.outline.addRoundedRectangle (1.0f, 1.0f, (float) dewPointWidth - 2.0f, (float) dewPointHeight - 2.0f, 16.0f);
    d.screws = false;
    d.showLed = false;
    d.art = [] (juce::Graphics& g, Rect) { drawDewPointBackdrop (g); };
    d.face = makeDewPointFace;
    return d;
}
