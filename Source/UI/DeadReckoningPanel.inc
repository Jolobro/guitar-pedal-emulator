// The Dead Reckoning panel. Included by PedalPanels.cpp inside its anonymous namespace.
// Everything on it is drawn and laid out by DeadReckoningFace.cpp.
static PanelDesign deadReckoningPanel()
{
    PanelDesign d;
    d.width = deadReckoningWidth;
    d.height = deadReckoningHeight;
    d.outline.addRectangle (1.0f, 1.0f, (float) deadReckoningWidth - 2.0f, (float) deadReckoningHeight - 2.0f);
    d.screws = false;
    d.showLed = false;
    d.art = [] (juce::Graphics& g, Rect) { drawDeadReckoningBackdrop (g); };
    d.face = makeDeadReckoningFace;
    return d;
}
