#include "LevelMeter.h"
#include "PedalLookAndFeel.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace pe
{
namespace
{
const juce::Colour quiet { 0xff3f8f6a }, good { 0xff55d46a }, hot { 0xfff0a020 }, over { 0xffff3b24 };
}

LevelMeter::LevelMeter (std::function<float()> peakSource, bool isInput) : takePeak (std::move (peakSource)), input (isInput)
{
    startTimerHz (30);
}

juce::Rectangle<float> LevelMeter::bar() const
{
    return getLocalBounds().toFloat().withTrimmedRight (8.0f).removeFromRight (10.0f).withTrimmedTop (14.0f);
}

float LevelMeter::yFor (float db) const
{
    const auto b = bar().withTrimmedTop (8.0f); // the light sits above the bar
    return juce::jmap (juce::jlimit (bottom, top, db), bottom, top, b.getBottom(), b.getY());
}

void LevelMeter::advance (float seconds)
{
    const auto now = juce::Decibels::gainToDecibels (takePeak(), silence);
    const auto wasShown = shown, wasPeak = peakLine, wasLoudest = loudest;
    shown = now > shown ? now : juce::jmax (now, shown - 26.0f * seconds); // up at once, down like a VU meter's needle
    peakAge += seconds;
    if (now >= peakLine || peakAge > 1.5f)
    {
        peakLine = juce::jmax (now, shown);
        peakAge = 0.0f;
    }
    loudest = juce::jmax (loudest, now);
    if (const auto next = getMark ? getMark() : 200.0f; std::abs (std::exchange (mark, next) - next) > 0.05f)
        repaint();
    if (std::abs (yFor (shown) - yFor (wasShown)) > 0.2f || std::abs (yFor (peakLine) - yFor (wasPeak)) > 0.2f || (loudest >= 0.0f) != (wasLoudest >= 0.0f))
        repaint();
}

void LevelMeter::mouseDown (const juce::MouseEvent&)
{
    loudest = peakLine = shown = silence;
    repaint();
}

juce::String LevelMeter::getTooltip()
{
    const auto peak = loudest <= -100.0f ? juce::String ("nothing yet") : juce::String (loudest, 1) + " dB";
    if (input)
        return "Level going into the first pedal (loudest: " + peak + "). The bracket is where hard strums on a real guitar land: "
               "set Pre-Gain so yours reach it and the pedals distort like the real ones. Click to reset.";
    return "Level coming out of the board (loudest: " + peak + "). The light at the top means it went over 0 dB, where it can clip. Click to reset.";
}

void LevelMeter::paint (juce::Graphics& g)
{
    const auto b = bar();
    const auto track = b.withTrimmedTop (8.0f);

    g.setColour (Palette::text);
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.drawText (input ? "IN" : "OUT", b.withY (0.0f).withHeight (12.0f).withSizeKeepingCentre (26.0f, 12.0f), juce::Justification::centred);

    // the light
    const bool lit = loudest >= 0.0f;
    g.setColour (lit ? (input ? hot : over) : juce::Colour (0xff3a2320));
    g.fillRoundedRectangle (b.withHeight (5.0f), 1.5f);

    g.setColour (juce::Colour (0xff0e0f10));
    g.fillRoundedRectangle (track.expanded (1.0f), 2.0f);

    // lit up to the level, coloured by zone; the rest stays faintly visible as a scale
    const auto zone = [&] (float from, float to, juce::Colour c)
    {
        const auto area = juce::Rectangle<float>::leftTopRightBottom (track.getX(), yFor (to), track.getRight(), yFor (from));
        g.setColour (c.withAlpha (0.2f));
        g.fillRect (area);
        const auto level = yFor (shown);
        if (level < area.getBottom())
        {
            g.setColour (c);
            g.fillRect (area.withTop (juce::jmax (level, area.getY())));
        }
    };
    if (input)
    {
        zone (bottom, guitarLow, quiet);
        zone (guitarLow, guitarHigh, good);
        zone (guitarHigh, top, hot);
    }
    else
    {
        zone (bottom, -6.0f, good);
        zone (-6.0f, 0.0f, hot);
        zone (0.0f, top, over);
    }
    if (peakLine > bottom)
    {
        g.setColour (juce::Colours::white.withAlpha (0.85f));
        g.fillRect (track.getX(), yFor (peakLine) - 0.75f, track.getWidth(), 1.5f);
    }
    if (mark < 100.0f)
    {
        const auto x = track.getX() - 1.5f, y = yFor (mark);
        juce::Path pointer;
        pointer.addTriangle (x, y, x - 6.0f, y - 4.0f, x - 6.0f, y + 4.0f);
        g.setColour (Palette::accent);
        g.fillPath (pointer);
        g.fillRect (track.getX(), y - 0.75f, track.getWidth(), 1.5f);
    }

    if (input)
    {
        // the bracket: where a real guitar plays
        const auto x = track.getX() - 4.0f, high = yFor (guitarHigh), low = yFor (guitarLow);
        juce::Path bracket;
        bracket.startNewSubPath (x, high);
        bracket.lineTo (x - 4.0f, high);
        bracket.lineTo (x - 4.0f, low);
        bracket.lineTo (x, low);
        g.setColour (good);
        g.strokePath (bracket, juce::PathStrokeType (1.5f));
        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        g.drawText ("GUITAR", juce::Rectangle<float> (0.0f, (high + low) * 0.5f - 7.0f, x - 7.0f, 14.0f), juce::Justification::centredRight);
    }
}

//==============================================================================
ReductionMeter::ReductionMeter (std::function<float()> source) : takeReduction (std::move (source)) { startTimerHz (30); }

void ReductionMeter::advance (float seconds)
{
    const auto now = juce::jmax (0.0f, takeReduction());
    const auto next = now > shown ? now : juce::jmax (now, shown - 40.0f * seconds);
    most = juce::jmax (most, now);
    if (std::abs (std::exchange (shown, next) - next) > 0.05f)
        repaint();
}

void ReductionMeter::mouseDown (const juce::MouseEvent&)
{
    shown = most = 0.0f;
    repaint();
}

juce::String ReductionMeter::getTooltip()
{
    return "How far the limiter is turning the sound down (most: " + (most < 0.05f ? juce::String ("not at all") : juce::String (most, 1) + " dB") + "). Click to reset.";
}

void ReductionMeter::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    g.setColour (Palette::text);
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.drawText ("GR", b.withHeight (12.0f), juce::Justification::centred);

    const auto track = b.withTrimmedTop (14.0f).withSizeKeepingCentre (8.0f, b.getHeight() - 14.0f);
    g.setColour (juce::Colour (0xff0e0f10));
    g.fillRoundedRectangle (track.expanded (1.0f), 2.0f);
    g.setColour (Palette::accent.withAlpha (0.16f));
    g.fillRect (track);
    g.setColour (Palette::accent);
    g.fillRect (track.withHeight (track.getHeight() * juce::jlimit (0.0f, 1.0f, shown / bottom)));
    g.setColour (juce::Colours::black.withAlpha (0.55f)); // every 6 dB
    for (int i = 1; i < 3; ++i)
        g.fillRect (track.getX(), track.getY() + track.getHeight() * (float) i / 3.0f - 0.5f, track.getWidth(), 1.0f);
}
} // namespace pe
