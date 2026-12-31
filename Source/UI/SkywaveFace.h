#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class PedalProcessor;

namespace pe
{
constexpr int skywaveWidth = 660, skywaveHeight = 450;

/** Skywave's panel, after the listening page it was designed on: a night sky whose northern lights are what the pedal lets
    through (low notes on the left, high ones on the right; the dark gaps are notes being cancelled), a radio mast with the
    pedal's own bulb on top, and a tuning dial that bulb lights up.
    Children are named after what they control ("Speed", "Bulb 1", "Pedal"...). */
std::unique_ptr<juce::Component> makeSkywaveFace (PedalProcessor&, int slot);

/** The part of the panel that stands still. */
void drawSkywaveBackdrop (juce::Graphics&);
} // namespace pe
