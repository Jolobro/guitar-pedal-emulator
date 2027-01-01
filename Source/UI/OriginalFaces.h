#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class PedalProcessor;

namespace pe
{
// The living panels (see LivingFace.h) of the pedals that were designed on listening pages (Tools/Originals, Originals2 and Originals3). Each has a
// function that makes its controls and its picture, and one that draws the rest of the enclosure.
std::unique_ptr<juce::Component> makeThinIceFace (PedalProcessor&, int slot);
void drawThinIceBackdrop (juce::Graphics&);
std::unique_ptr<juce::Component> makeMurmurationFace (PedalProcessor&, int slot);
void drawMurmurationBackdrop (juce::Graphics&);
std::unique_ptr<juce::Component> makeTwelveClocksFace (PedalProcessor&, int slot);
void drawTwelveClocksBackdrop (juce::Graphics&);
std::unique_ptr<juce::Component> makeAllClearFace (PedalProcessor&, int slot);
void drawAllClearBackdrop (juce::Graphics&);
std::unique_ptr<juce::Component> makeFaultLineFace (PedalProcessor&, int slot);
void drawFaultLineBackdrop (juce::Graphics&);
std::unique_ptr<juce::Component> makePorchLightFace (PedalProcessor&, int slot);
void drawPorchLightBackdrop (juce::Graphics&);
std::unique_ptr<juce::Component> makeHeliopauseFace (PedalProcessor&, int slot);
void drawHeliopauseBackdrop (juce::Graphics&);
std::unique_ptr<juce::Component> makeWaxAndWaneFace (PedalProcessor&, int slot);
void drawWaxAndWaneBackdrop (juce::Graphics&);
} // namespace pe
