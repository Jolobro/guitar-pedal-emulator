#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class PedalProcessor;

namespace pe
{
constexpr int gliderFuzzWidth = 264, gliderFuzzHeight = 408;

/** Glider Fuzz's panel, in the colours of the Glider plug-in: a hazy photograph with a wave of light across it, and three
    knobs. The wave is a plucked note with the pedal's own code run over it, so it shows what the knobs do; it lights up with
    the sound. The clean note glows out of focus behind it, and comes into focus when the pedal is off.
    Children are named after what they control ("Fuzz", "Tone", "Level", "Pedal"). */
std::unique_ptr<juce::Component> makeGliderFuzzFace (PedalProcessor&, int slot);

/** The part of the panel that stands still. */
void drawGliderFuzzBackdrop (juce::Graphics&);
} // namespace pe
