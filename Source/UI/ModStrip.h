#pragma once

#include "ModulationView.h"

namespace pe
{
/** The strip under the board: the four LFOs, the envelope follower, and a list of everything they move. While one of them
    is being mapped it says there what to do. */
class ModStrip final : public juce::Component, private ModulationView::Listener
{
public:
    explicit ModStrip (ModulationView&);
    ~ModStrip() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int height = 180;

private:
    class Card;
    class LfoCard;
    class EnvelopeCard;
    class LinkList;

    void mappingChanged() override;
    /** The space over the list for what to do while mapping. */
    int hintHeight() const { return view.getMapping() >= 0 ? 56 : 0; }

    ModulationView& view;
    juce::Component cards; // scrolls sideways in a narrow window
    juce::Viewport viewport, listViewport;
    std::vector<std::unique_ptr<Card>> sources;
    std::unique_ptr<LinkList> list;
    int shownMapping = -1;
};
} // namespace pe
