#pragma once

#include "Modulation.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <vector>

class PedalProcessor;

namespace pe
{
/** The colour of an LFO or the envelope follower, wherever it shows. */
juce::Colour modColour (int source);
/** "+25%" */
juce::String modAmountText (float amount);
/** The round badge that stands for a source: its number, or an E. */
void drawModBadge (juce::Graphics&, int source, juce::Point<float> centre, bool lit = true);

/** What the interface knows about the LFOs and the envelope follower: which of them is being mapped, and where each of
    them is right now. The board and the strip below it share one. (Message thread.) */
class ModulationView final : private juce::Timer
{
public:
    explicit ModulationView (PedalProcessor&);

    struct Listener
    {
        virtual ~Listener() = default;
        /** About 30 times a second, while anything on the board is linked or the strip is open. */
        virtual void modulationMoved() {}
        /** Another source is being mapped (or none), or another control is pointed at. */
        virtual void mappingChanged() {}
    };
    void addListener (Listener* l) { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

    /** The source that a click on a control links it to; -1 = none, and the controls work as always. */
    int getMapping() const { return mapping; }
    void setMapping (int source);
    /** The control to light up on the board, while the mouse is on its line in the list; -1 = none. */
    int getPointedAt() const { return pointedAt; }
    void setPointedAt (int target);
    /** Whether the strip shows, so that the LFOs have to be seen moving even with nothing linked. */
    void setShown (bool);

    /** Where a source is: an LFO -1..1, the envelope 0..1, before its Depth. While Logic isn't running the plugin, the
        LFOs go on by themselves here, so that they can still be set by eye. */
    float getValue (int source) const { return values[(size_t) source]; }
    /** An LFO's position, in cycles. */
    double getPosition (int lfo) const { return positions[(size_t) lfo]; }
    float getDepth (int source) const;
    /** Where a control is now (0..1), with everything that moves it. */
    float getMovedValue (int target) const;

    /** The menu for a control: what moves it, and what could. */
    void showMenu (int target);
    std::function<void (int target)> onMenu; // for tests: called instead of opening it
    /** Called when something was linked from that menu. */
    std::function<void()> onLinkedFromMenu;

    void refreshNow() { timerCallback(); }

    PedalProcessor& processor;

private:
    void timerCallback() override;

    juce::ListenerList<Listener> listeners;
    int mapping = -1, pointedAt = -1, shownVersion = -1;
    bool shown = false;
    std::array<float, (size_t) kNumModSources> values {};
    std::array<double, (size_t) kNumLfos> positions {};
    uint32_t lastBlock = 0;
    double lastTick = 0.0, lastHeard = 0.0; // milliseconds
    std::shared_ptr<int> life { std::make_shared<int> (0) }; // for a menu that's still open when the window closes
};

//==============================================================================
/** Says which control on the board a component is (see ModTarget), so that it can be linked. isExtra: another button for
    the same thing, after the first. */
void setModTarget (juce::Component& control, int target, bool isExtra = false);
int getModTarget (const juce::Component& control);

/** Lays something over every such control in a component that shows what moves it: a ring round a knob, a bar beside a
    fader, a badge on a switch. It lets the mouse through, except while a source is being mapped: then a click links the
    control, and dragging up or down sets how far. */
std::vector<std::unique_ptr<juce::Component>> makeModSpots (juce::Component& root, ModulationView&);

/** For the mouseDown of a control on the board: a right-click opens the menu of what moves it. True if it was one, and
    the control should ignore it. */
bool openedModMenu (juce::Component& control, const juce::MouseEvent&);

/** A knob or fader on the board. The scroll wheel zooms the board, so it only turns the knob with the command key held;
    a right-click opens the menu of what moves it. */
class BoardSlider : public juce::Slider
{
public:
    using juce::Slider::Slider;

    void mouseDown (const juce::MouseEvent& e) override
    {
        isMenu = openedModMenu (*this, e);
        if (! isMenu)
            juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override { if (! isMenu) juce::Slider::mouseDrag (e); }
    void mouseUp (const juce::MouseEvent& e) override { if (! isMenu) juce::Slider::mouseUp (e); }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        if (e.mods.isCommandDown())
            juce::Slider::mouseWheelMove (e, wheel);
        else
            juce::Component::mouseWheelMove (e, wheel); // on to the board
    }

private:
    bool isMenu = false;
};
} // namespace pe
