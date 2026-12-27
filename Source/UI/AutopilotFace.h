#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>

class PedalProcessor;

namespace pe
{
constexpr int autopilotWidth = 560, autopilotHeight = 450;

/** The Autopilot's hand-drawn panel: every control, the VU meter and the flip-open hatch.
    The artwork is baked into the images in Source/Art (made by Tools/AutopilotArt/render.sh);
    positions here must match autopilot.html. Children are named after what they control
    ("Drive", "Curve 2", "Pedal", "Hatch"...). */
std::unique_ptr<juce::Component> makeAutopilotFace (PedalProcessor&, int slot);

/** Whether the hatch of the pedal in this slot is open (kept while the plugin is loaded; not saved). */
void setAutopilotHatchOpen (const PedalProcessor&, int slot, bool open);
bool isAutopilotHatchOpen (const PedalProcessor&, int slot);
} // namespace pe
