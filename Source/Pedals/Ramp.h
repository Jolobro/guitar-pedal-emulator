#pragma once

namespace pe
{
/** Changes how long a juce::SmoothedValue takes to get somewhere, without a jump: it goes on from where it is. */
template <typename Ramp>
void setRampLength (Ramp& ramp, double sampleRate, double seconds) noexcept
{
    const auto now = ramp.getCurrentValue(), to = ramp.getTargetValue();
    ramp.reset (sampleRate, seconds);
    ramp.setCurrentAndTargetValue (now);
    ramp.setTargetValue (to);
}
} // namespace pe
