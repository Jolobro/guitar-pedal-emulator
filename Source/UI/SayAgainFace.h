#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class PedalProcessor;

namespace pe
{
constexpr int sayAgainWidth = 660, sayAgainHeight = 450;

/** Say Again's panel: a photograph of an empty airport gate (painted by Tools/SayAgain) that's saved with the same recipe as the guitar,
    while you turn the knobs: what Holes, Steps, Stick, Top, Ghost and Blocks do to the sound, they do to the picture. Nothing in it
    moves by itself. The knobs are airplane windows with their shades up as far as they're turned. Children are named after what they
    control. */
std::unique_ptr<juce::Component> makeSayAgainFace (PedalProcessor&, int slot);
void drawSayAgainBackdrop (juce::Graphics&);
} // namespace pe
