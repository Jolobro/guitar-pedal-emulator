#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class PedalProcessor;

namespace pe
{
constexpr int dewPointWidth = 660, dewPointHeight = 450;

/** Dew Point's panel, in the style that has been called Frutiger Aero since: seen by someone who's half under water. The
    pictures are painted by Tools/DewPoint; everything that moves is drawn here, and it shows what the pedal is doing. Each
    drop, note and birdsong is seen where it's heard, the knobs are filled up to their settings, the weather is Optimism, and
    the duck is the Tide knob. (The lettering is Avenir, which Adrian Frutiger drew; its name is French for "future".)
    Children are named after what they control ("Glass", "Mallet 1", "Tide", "Pedal"...). */
std::unique_ptr<juce::Component> makeDewPointFace (PedalProcessor&, int slot);

/** The part of the panel that stands still. */
void drawDewPointBackdrop (juce::Graphics&);
} // namespace pe
