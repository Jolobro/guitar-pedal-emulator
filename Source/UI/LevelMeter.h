#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace pe
{
/** An upright level meter with a peak line and a warning light at the top.

    The input one also marks how hard a real guitar plays into a pedal. The circuit models take a full-scale
    signal as 1 volt, and hard strums from real pickups peak at roughly 0.12 V (a mild single coil) to
    0.85 V (a hot humbucker): about -18 to -2 dB. */
class LevelMeter final : public juce::Component, public juce::TooltipClient, private juce::Timer
{
public:
    /** takePeak returns the loudest sample since it was last called. */
    LevelMeter (std::function<float()> takePeak, bool isInput);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; // puts out the light and forgets the loudest peak
    juce::String getTooltip() override;

    /** Reads the level once and moves the bar, as its timer does 30 times a second. */
    void advance (float seconds);
    float getShownDb() const { return shown; }

    static constexpr float guitarLow = -18.0f, guitarHigh = -2.0f;

private:
    static constexpr float bottom = -48.0f, top = 6.0f;
    static constexpr float silence = -120.0f;

    void timerCallback() override { advance (1.0f / 30.0f); }
    juce::Rectangle<float> bar() const;
    float yFor (float db) const;

    std::function<float()> takePeak;
    const bool input;
    float shown = silence, peakLine = silence, loudest = silence, peakAge = 0.0f;
};
} // namespace pe
