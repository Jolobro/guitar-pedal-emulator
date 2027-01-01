// The panels of Jonah Audio's own pedals that have a moving picture on a LivingFace. Included by PedalPanels.cpp inside its anonymous namespace.
// Everything on them is drawn and laid out by LivingFace.cpp and by each pedal's own ...Face.cpp.
static PanelDesign livingPanel (std::unique_ptr<juce::Component> (*makeFace) (PedalProcessor&, int), void (*drawBackdrop) (juce::Graphics&))
{
    PanelDesign d;
    d.width = livingWidth;
    d.height = livingHeight;
    d.outline.addRoundedRectangle (1.0f, 1.0f, (float) livingWidth - 2.0f, (float) livingHeight - 2.0f, 14.0f);
    d.screws = false;
    d.showLed = false;
    d.art = [drawBackdrop] (juce::Graphics& g, Rect) { drawBackdrop (g); };
    d.face = makeFace;
    return d;
}
static PanelDesign thinIcePanel() { return livingPanel (makeThinIceFace, drawThinIceBackdrop); }
static PanelDesign murmurationPanel() { return livingPanel (makeMurmurationFace, drawMurmurationBackdrop); }
static PanelDesign twelveClocksPanel() { return livingPanel (makeTwelveClocksFace, drawTwelveClocksBackdrop); }
static PanelDesign allClearPanel() { return livingPanel (makeAllClearFace, drawAllClearBackdrop); }
static PanelDesign faultLinePanel() { return livingPanel (makeFaultLineFace, drawFaultLineBackdrop); }
static PanelDesign porchLightPanel() { return livingPanel (makePorchLightFace, drawPorchLightBackdrop); }
static PanelDesign heliopausePanel() { return livingPanel (makeHeliopauseFace, drawHeliopauseBackdrop); }
static PanelDesign waxAndWanePanel() { return livingPanel (makeWaxAndWaneFace, drawWaxAndWaneBackdrop); }
