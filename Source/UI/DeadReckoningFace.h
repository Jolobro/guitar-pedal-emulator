#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class PedalProcessor;

namespace pe
{
constexpr int deadReckoningWidth = 660, deadReckoningHeight = 450;

/** Dead Reckoning's panel: a snapshot of an empty place (painted by Tools/DeadReckoning), saved as often as Resaves says, crooked by
    Wrong, and lit by its lights. The knobs are doors, open as far as they're turned, and shut while the pedal is off. When a memory comes
    back, a caption may say how long ago it was. Children are named after what they control. */
std::unique_ptr<juce::Component> makeDeadReckoningFace (PedalProcessor&, int slot);
void drawDeadReckoningBackdrop (juce::Graphics&);
} // namespace pe
