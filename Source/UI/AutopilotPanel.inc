// The Autopilot panel. Included by PedalPanels.cpp inside its anonymous namespace.
// Everything on it is drawn and laid out by AutopilotFace.cpp.
static PanelDesign autopilotPanel()
{
    PanelDesign d;
    d.width = autopilotWidth;
    d.height = autopilotHeight;
    d.outline.addRoundedRectangle (1.0f, 1.0f, (float) autopilotWidth - 2.0f, (float) autopilotHeight - 2.0f, 11.0f);
    d.screws = false;
    d.showLed = false;
    d.face = makeAutopilotFace;
    return d;
}
