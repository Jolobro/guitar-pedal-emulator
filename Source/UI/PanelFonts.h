#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace pe
{
/** The panels' lettering: use these instead of a juce::Font for anything with a typeface name.
    On the Mac they are exactly that. Windows lacks most of these typefaces, so there each one gets the
    nearest that comes with Windows, sized to be as tall and as wide, so everything still fits.
    A typeface that's new to the panels needs a line in PanelFonts.cpp, unless Windows has it too. */
juce::Font panelFont (const juce::String& typeface, float height, int styleFlags);
juce::Font panelFont (const juce::String& typeface, const juce::String& style, float height);

/** This much wider than it would have been (Font::withHorizontalScale would undo the fitting). */
juce::Font widened (const juce::Font&, float times);

/** Text for tooltips and messages, written for the Mac and Logic: on Windows it talks about "your DAW"
    and the Recycle Bin instead. */
juce::String localWords (const juce::String&);
} // namespace pe
