#pragma once

#include "Pedals/Pedal.h"

namespace pe
{
/** Stands for the Splitter (with its Mixer) wherever a pedal type index is expected in the browser. */
constexpr int splitterEntry = -2;

/** Effect types, in the order the browser lists them. */
const juce::StringArray& effectTypes();
/** Which effect type a pedal belongs to. */
juce::String effectTypeOf (const PedalInfo&);
/** Who made it. The built-in pedals' "maker" text isn't a real brand: they share "Utility". */
juce::String makerOf (const PedalInfo&);

/** Whether a pedal answers to what was typed: every word has to be somewhere in its name, maker, effect
    type or note. Hyphens and spaces don't matter ("hm2", "dl 4"). */
bool matchesSearch (const PedalInfo&, const juce::String& typed);
} // namespace pe
