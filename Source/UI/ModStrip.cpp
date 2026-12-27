#include "ModStrip.h"
#include "PedalLookAndFeel.h"
#include "PluginProcessor.h"

#include <deque>
#include <utility>

namespace pe
{
namespace
{
const juce::Colour stripColour { 0xff1c1d20 }, cardColour { 0xff26282b }, cardEdge { 0xff3a3c40 }, screenColour { 0xff121315 }, darkInk { 0xff141416 };

juce::Font bold (float size) { return juce::Font (juce::FontOptions (size, juce::Font::bold)); }
juce::Font plain (float size) { return juce::Font (juce::FontOptions (size)); }
} // namespace

//==============================================================================
/** One source: its name, the MAP button, a small screen that shows it moving, and its knobs. */
class ModStrip::Card : public juce::Component, protected ModulationView::Listener
{
public:
    Card (ModulationView& v, int which) : view (v), processor (v.processor), source (which), colour (modColour (which)), screen (*this)
    {
        mapButton.setTooltip ("Map " + modSourceName (source) + ": then click the knobs and switches on the board that it should move");
        mapButton.setColour (juce::TextButton::buttonOnColourId, colour);
        mapButton.setColour (juce::TextButton::textColourOnId, darkInk);
        mapButton.onClick = [this] { view.setMapping (view.getMapping() == source ? -1 : source); };
        addAndMakeVisible (mapButton);
        addAndMakeVisible (screen);
        view.addListener (this);
    }
    ~Card() override { view.removeListener (this); }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (0.5f);
        const bool mapping = view.getMapping() == source;
        g.setColour (mapping ? cardColour.interpolatedWith (colour, 0.12f) : cardColour);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (mapping ? colour : cardEdge);
        g.drawRoundedRectangle (b, 6.0f, mapping ? 1.6f : 1.0f);

        drawModBadge (g, source, { 15.0f, 16.0f });
        g.setColour (Palette::text);
        g.setFont (bold (13.5f));
        g.drawText (source == kEnvelope ? "ENVELOPE" : "LFO", 27, 7, 90, 18, juce::Justification::centredLeft); // (the badge has its number)
        g.setFont (bold (10.5f));
        for (const auto& k : knobs)
            g.drawText (k->name, k->slider.getX() - 8, knobTop, k->slider.getWidth() + 16, 13, juce::Justification::centred);
    }

    void resized() override
    {
        mapButton.setBounds (getWidth() - 43, 6, 37, 20);
        screen.setBounds (7, 31, getWidth() - 14, 52);
        const auto w = (getWidth() - 8) / juce::jmax (1, (int) knobs.size());
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->slider.setBounds (4 + (int) i * w, knobTop + 13, w, getHeight() - knobTop - 16);
    }

    void parentHierarchyChanged() override
    {
        for (auto& k : knobs)
        {
            k->slider.sendLookAndFeelChange(); // (it only makes its value box in the plugin's own style when it's told to)
            for (auto* child : k->slider.getChildren())
                if (auto* value = dynamic_cast<juce::Label*> (child))
                    value->setColour (juce::Label::textColourId, Palette::text);
        }
    }

protected:
    struct Knob
    {
        juce::String name;
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
        std::unique_ptr<juce::SliderParameterAttachment> attachment;
    };

    juce::Slider& addKnob (const juce::String& name, const juce::String& paramId, const juce::String& help)
    {
        knobs.push_back (std::make_unique<Knob>());
        auto& k = *knobs.back();
        auto* param = processor.apvts.getParameter (paramId);
        k.name = name;
        k.slider.getProperties().set ("masterKnob", true);
        k.slider.getProperties().set ("arcColour", (juce::int64) colour.getARGB());
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 70, 15);
        k.slider.setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        k.attachment = std::make_unique<juce::SliderParameterAttachment> (*param, k.slider);
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        k.slider.setTooltip (help);
        addAndMakeVisible (k.slider);
        return k.slider;
    }

    virtual void paintScreen (juce::Graphics&, juce::Rectangle<float>) = 0;
    virtual void screenClicked() {}

    void modulationMoved() override { screen.repaint(); }
    void mappingChanged() override
    {
        mapButton.setToggleState (view.getMapping() == source, juce::dontSendNotification);
        repaint();
    }

    struct Screen final : juce::Component, juce::SettableTooltipClient
    {
        explicit Screen (Card& c) : card (c) {}
        void paint (juce::Graphics& g) override
        {
            const auto b = getLocalBounds().toFloat();
            g.setColour (screenColour);
            g.fillRoundedRectangle (b, 4.0f);
            card.paintScreen (g, b.reduced (6.0f, 5.0f));
        }
        void mouseDown (const juce::MouseEvent&) override { card.screenClicked(); }
        Card& card;
    };

    static constexpr int knobTop = 87;

    ModulationView& view;
    PedalProcessor& processor;
    const int source;
    const juce::Colour colour;
    juce::TextButton mapButton { "MAP" };
    Screen screen;
    std::vector<std::unique_ptr<Knob>> knobs;
};

//==============================================================================
class ModStrip::LfoCard final : public Card
{
public:
    LfoCard (ModulationView& v, int which)
        : Card (v, which),
          shapeAttachment (*v.processor.apvts.getParameter (PedalProcessor::lfoParamId (which, PedalProcessor::lfoShape)), [this] (float s) { shape = juce::roundToInt (s); screen.repaint(); }),
          syncAttachment (*v.processor.apvts.getParameter (PedalProcessor::lfoParamId (which, PedalProcessor::lfoSync)), syncButton)
    {
        const auto id = [which] (int control) { return PedalProcessor::lfoParamId (which, control); };
        auto& rate = addKnob ("RATE", id (PedalProcessor::lfoRate), "Rate: how fast it moves, in cycles a second. With SYNC on, how long one cycle takes in the song's time.");
        addKnob ("DEPTH", id (PedalProcessor::lfoDepth), "Depth: turns everything this LFO moves up or down together. How far it moves each control is set in the list on the right, or on the board with MAP on.");
        syncButton.setClickingTogglesState (true);
        syncButton.setColour (juce::TextButton::buttonOnColourId, colour);
        syncButton.setColour (juce::TextButton::textColourOnId, darkInk);
        syncButton.setTooltip ("Sync: keeps time with the song, and starts over on its beats and bars");
        syncButton.onStateChange = [&rate] { rate.updateText(); };
        addAndMakeVisible (syncButton);
        screen.setTooltip ("Click to choose the LFO's shape");
        screen.setMouseCursor (juce::MouseCursor::PointingHandCursor);
        shapeAttachment.sendInitialUpdate();
    }

    void resized() override
    {
        Card::resized();
        syncButton.setBounds (mapButton.getX() - 41, 6, 39, 20);
    }

private:
    void paintScreen (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto label = r.removeFromBottom (11.0f).expanded (0.0f, 2.0f);
        // one cycle, or four of a random one; as tall as Depth
        const bool isRandom = shape == lfo::randomSteps || shape == lfo::randomGlide;
        const auto cycles = isRandom ? 4.0 : 1.0, position = view.getPosition (source), first = std::floor (position / cycles) * cycles;
        const auto depth = view.getDepth (source), middle = r.getCentreY(), tall = r.getHeight() * 0.5f * (0.12f + 0.88f * depth);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.fillRect (r.getX(), middle - 0.5f, r.getWidth(), 1.0f);
        const auto place = [&] (double at) { return juce::Point<float> (r.getX() + r.getWidth() * (float) ((at - first) / cycles), middle - tall * lfo::valueAt (shape, at, source)); };
        juce::Path wave;
        const int steps = juce::roundToInt (r.getWidth() * 1.5f);
        for (int i = 0; i <= steps; ++i)
        {
            const auto p = place (first + cycles * juce::jmin (0.99999, (double) i / steps));
            i == 0 ? wave.startNewSubPath (p) : wave.lineTo (p);
        }
        g.setColour (colour.withAlpha (0.9f));
        g.strokePath (wave, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (place (position)));

        const auto name = lfo::shapeNames()[shape];
        g.setColour (Palette::text.withAlpha (screen.isMouseOver() ? 1.0f : 0.85f));
        g.setFont (bold (11.5f));
        g.drawText (name, label, juce::Justification::centredLeft);
        const auto x = label.getX() + juce::GlyphArrangement::getStringWidth (bold (11.5f), name) + 5.0f, y = label.getCentreY();
        juce::Path arrow;
        arrow.addTriangle (x, y - 2.0f, x + 8.0f, y - 2.0f, x + 4.0f, y + 2.5f);
        g.fillPath (arrow);
    }

    void screenClicked() override
    {
        juce::PopupMenu menu;
        for (int s = 0; s < lfo::numShapes; ++s)
            menu.addItem (s + 1, lfo::shapeNames()[s], true, s == shape);
        juce::Component::SafePointer<LfoCard> safe (this);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (screen), [safe] (int result)
        {
            if (safe != nullptr && result > 0)
                safe->shapeAttachment.setValueAsCompleteGesture ((float) (result - 1));
        });
    }

    int shape = 0;
    juce::TextButton syncButton { "SYNC" };
    juce::ParameterAttachment shapeAttachment;
    juce::ButtonParameterAttachment syncAttachment;
};

//==============================================================================
class ModStrip::EnvelopeCard final : public Card
{
public:
    explicit EnvelopeCard (ModulationView& v) : Card (v, kEnvelope)
    {
        using P = PedalProcessor;
        addKnob ("SENS", P::envelopeParamId (P::envSensitivity), "Sensitivity: turn it up until your hardest playing reaches the top of the screen. It listens to the guitar as it comes into the first pedal.");
        addKnob ("ATTACK", P::envelopeParamId (P::envAttack), "Attack: how quickly it rises when you hit a note");
        addKnob ("RELEASE", P::envelopeParamId (P::envRelease), "Release: how quickly it falls again as the note dies away");
        addKnob ("DEPTH", P::envelopeParamId (P::envDepth), "Depth: turns everything the envelope moves up or down together");
        screen.setTooltip ("How hard you're playing, as the envelope follower hears it");
    }

private:
    void modulationMoved() override
    {
        history.push_back (view.getValue (kEnvelope));
        while (history.size() > 90) // three seconds
            history.pop_front();
        Card::modulationMoved();
    }

    void paintScreen (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto depth = view.getDepth (kEnvelope);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.fillRect (r.getX(), r.getBottom() - 1.0f, r.getWidth(), 1.0f);
        g.fillRect (r.getX(), r.getY(), r.getWidth(), 1.0f);
        if (history.size() < 2)
            return;
        juce::Path line;
        auto p = r.getBottomRight();
        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto back = (float) (history.size() - 1 - i) / 89.0f;
            p = { r.getRight() - 4.0f - (r.getWidth() - 4.0f) * back, r.getBottom() - 1.0f - (r.getHeight() - 2.0f) * history[i] * depth };
            i == 0 ? line.startNewSubPath (p) : line.lineTo (p);
        }
        auto under = line;
        under.lineTo (p.x, r.getBottom());
        under.lineTo (r.getRight() - 4.0f - (r.getWidth() - 4.0f) * (float) (history.size() - 1) / 89.0f, r.getBottom());
        under.closeSubPath();
        g.setColour (colour.withAlpha (0.2f));
        g.fillPath (under);
        g.setColour (colour.withAlpha (0.9f));
        g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (p));
    }

    std::deque<float> history;
};

//==============================================================================
/** Everything that's linked, a line each: drag the amount to change it, click the cross to unlink it. */
class ModStrip::LinkList final : public juce::Component, public juce::TooltipClient, private ModulationView::Listener
{
public:
    explicit LinkList (ModulationView& v) : view (v), processor (v.processor)
    {
        setName ("Links");
        view.addListener (this);
        refresh();
    }
    ~LinkList() override { view.removeListener (this); }

    static constexpr int lineHeight = 23;

    void setVisibleHeight (int h)
    {
        visibleHeight = h;
        fit();
    }

    juce::String getTooltip() override
    {
        const auto p = getMouseXYRelative();
        const auto i = lineAt (p.y);
        if (i < 0)
            return {};
        const auto what = processor.getTargetName (links[(size_t) i].target);
        if (crossArea (i).contains (p))
            return "Unlink " + modSourceName (links[(size_t) i].source) + " from " + what;
        if (amountArea (i).contains (p))
            return processor.isTwoWay (links[(size_t) i].target) ? "How easily it flips the switch: drag to change. Below zero it flips it the rest of the time."
                                                                 : "How far it moves the control, as a share of its whole travel: drag to change. Below zero it goes the other way.";
        return modSourceName (links[(size_t) i].source) + " moves " + what;
    }

    void mouseMove (const juce::MouseEvent& e) override { hover (lineAt (e.y)); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = -1;
        const auto i = lineAt (e.y);
        if (i < 0)
            return;
        const auto link = links[(size_t) i];
        if (crossArea (i).contains (e.getPosition()))
        {
            processor.removeLink (link.source, link.target);
            view.refreshNow();
        }
        else if (amountArea (i).contains (e.getPosition()))
        {
            dragged = i;
            startAmount = link.amount;
            needsUndoStep = true;
        }
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (dragged < 0 || dragged >= (int) links.size() || ! e.mouseWasDraggedSinceMouseDown())
            return;
        auto& link = links[(size_t) dragged];
        const auto moved = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 800.0f : 160.0f);
        const auto next = 0.01f * (float) juce::roundToInt (100.0f * juce::jlimit (-1.0f, 1.0f, startAmount + moved));
        if (juce::exactlyEqual (next, link.amount) || ! processor.getLinks().has (link.source, link.target))
            return;
        processor.setLinkAmount (link.source, link.target, next, std::exchange (needsUndoStep, false));
        link.amount = next;
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { dragged = -1; }

    void paint (juce::Graphics& g) override
    {
        if (links.empty())
        {
            g.setColour (Palette::dimText);
            g.setFont (plain (13.0f));
            g.drawFittedText ("Nothing is linked yet. Click MAP on an LFO or the envelope, then a knob or switch on the board. Or right-click any control.",
                              getLocalBounds().withHeight (visibleHeight).reduced (10, 4), juce::Justification::centred, 5, 1.0f);
            return;
        }
        for (int i = 0; i < (int) links.size(); ++i)
        {
            const auto& link = links[(size_t) i];
            const auto line = lineArea (i);
            const auto c = modColour (link.source);
            if (i == hovered || i == dragged)
            {
                g.setColour (juce::Colours::white.withAlpha (0.07f));
                g.fillRoundedRectangle (line.toFloat(), 4.0f);
            }
            drawModBadge (g, link.source, { 12.0f, (float) line.getCentreY() });
            // the control first: if there isn't room for all of it, that's the part to keep
            juce::AttributedString text;
            text.setWordWrap (juce::AttributedString::none);
            text.setJustification (juce::Justification::centredLeft);
            text.append (names[i].fromFirstOccurrenceOf (": ", false, false), plain (13.0f), Palette::text);
            text.append ("   " + names[i].upToFirstOccurrenceOf (": ", false, false), plain (12.0f), Palette::dimText);
            const auto textArea = line.withTrimmedLeft (25).withRight (amountArea (i).getX() - 5);
            {
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (textArea);
                text.draw (g, textArea.toFloat().withWidth (600.0f));
            }
            const auto amount = amountArea (i).toFloat().reduced (0.0f, 3.0f);
            g.setColour (screenColour);
            g.fillRoundedRectangle (amount, 3.5f);
            g.setColour (c.withAlpha (0.28f));
            const auto middle = amount.getCentreX(), way = amount.getWidth() * 0.5f * link.amount;
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (middle, middle + way), amount.getY() + 1.0f, juce::jmax (middle, middle + way), amount.getBottom() - 1.0f));
            g.setColour (c);
            g.setFont (bold (12.0f));
            g.drawText (modAmountText (link.amount), amount, juce::Justification::centred);
            const auto x = crossArea (i).toFloat().withSizeKeepingCentre (7.0f, 7.0f);
            g.setColour (crossArea (i).contains (getMouseXYRelative()) && i == hovered ? Palette::text : Palette::dimText);
            g.drawLine ({ x.getTopLeft(), x.getBottomRight() }, 1.6f);
            g.drawLine ({ x.getTopRight(), x.getBottomLeft() }, 1.6f);
        }
    }

private:
    juce::Rectangle<int> lineArea (int i) const { return { 0, i * lineHeight, getWidth(), lineHeight }; }
    juce::Rectangle<int> crossArea (int i) const { return lineArea (i).removeFromRight (22); }
    juce::Rectangle<int> amountArea (int i) const { return lineArea (i).withTrimmedRight (22).removeFromRight (56); }
    int lineAt (int y) const { return y >= 0 && y / lineHeight < (int) links.size() ? y / lineHeight : -1; }

    void hover (int i)
    {
        hovered = i;
        view.setPointedAt (i >= 0 ? links[(size_t) i].target : -1);
        repaint();
    }

    void modulationMoved() override
    {
        if (dragged < 0) // (nothing moves away from under the mouse)
            refresh();
    }

    void refresh()
    {
        auto now = processor.getLinks().all();
        juce::StringArray nowNames;
        for (const auto& link : now)
            nowNames.add (processor.getTargetName (link.target));
        if (now == links && nowNames == names)
            return;
        links = std::move (now);
        names = std::move (nowNames);
        if (hovered >= (int) links.size())
            hover (-1);
        fit();
        repaint();
    }

    void fit() { setSize (getWidth(), juce::jmax (visibleHeight, (int) links.size() * lineHeight)); }

    ModulationView& view;
    PedalProcessor& processor;
    std::vector<ModLink> links;
    juce::StringArray names;
    int hovered = -1, dragged = -1, visibleHeight = 100;
    float startAmount = 0.0f;
    bool needsUndoStep = false;
};

//==============================================================================
ModStrip::ModStrip (ModulationView& v) : view (v), list (std::make_unique<LinkList> (v))
{
    for (int i = 0; i < kNumLfos; ++i)
        sources.push_back (std::make_unique<LfoCard> (view, i));
    sources.push_back (std::make_unique<EnvelopeCard> (view));
    for (auto& card : sources)
        cards.addAndMakeVisible (*card);
    viewport.setViewedComponent (&cards, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (7);
    addAndMakeVisible (viewport);
    listViewport.setViewedComponent (list.get(), false);
    listViewport.setScrollBarsShown (true, false);
    listViewport.setScrollBarThickness (7);
    addAndMakeVisible (listViewport);
    view.addListener (this);
}

ModStrip::~ModStrip() { view.removeListener (this); }

void ModStrip::mappingChanged()
{
    if (view.getMapping() == std::exchange (shownMapping, view.getMapping()))
        return;
    resized();
    repaint();
}

void ModStrip::resized()
{
    auto area = getLocalBounds().withTrimmedTop (1).reduced (6);
    auto right = area.removeFromRight (juce::jlimit (200, 330, getWidth() / 4));
    area.removeFromRight (6);
    listViewport.setBounds (right.reduced (3, 4).withTrimmedTop (22 + hintHeight()));
    list->setSize (listViewport.getWidth() - (list->getHeight() > listViewport.getHeight() ? 8 : 0), list->getHeight());
    list->setVisibleHeight (listViewport.getHeight());

    // the envelope has twice as many knobs
    constexpr int gap = 6, narrowest = 136, envelopeWider = 44;
    const auto room = area.getWidth() - gap * kNumLfos - envelopeWider;
    const auto w = juce::jmax (narrowest, room / kNumModSources);
    const auto total = w * kNumModSources + gap * kNumLfos + envelopeWider;
    const bool scrolls = total > area.getWidth();
    viewport.setBounds (area);
    cards.setSize (scrolls ? total : area.getWidth(), area.getHeight() - (scrolls ? 9 : 0));
    auto row = cards.getLocalBounds();
    for (int i = 0; i < kNumLfos; ++i)
    {
        sources[(size_t) i]->setBounds (row.removeFromLeft (w));
        row.removeFromLeft (gap);
    }
    sources.back()->setBounds (row);
}

void ModStrip::paint (juce::Graphics& g)
{
    g.fillAll (stripColour);
    g.setColour (juce::Colours::black);
    g.fillRect (0, 0, getWidth(), 1);
    const auto box = listViewport.getBounds().withTop (7).withBottom (getHeight() - 6).expanded (3, 0).toFloat().reduced (0.5f);
    g.setColour (cardColour);
    g.fillRoundedRectangle (box, 6.0f);
    g.setColour (cardEdge);
    g.drawRoundedRectangle (box, 6.0f, 1.0f);
    g.setColour (Palette::dimText);
    g.setFont (bold (12.0f));
    g.drawText ("WHAT THEY MOVE", box.withHeight (26.0f).withTrimmedLeft (10.0f), juce::Justification::centredLeft);

    if (const auto source = view.getMapping(); source >= 0)
    {
        const auto hint = box.withTrimmedTop (25.0f).withHeight ((float) hintHeight() - 3.0f).reduced (5.0f, 0.0f);
        g.setColour (modColour (source).withAlpha (0.16f));
        g.fillRoundedRectangle (hint, 5.0f);
        g.setColour (Palette::text);
        g.setFont (plain (13.0f));
        g.drawFittedText ("Click what " + (source == kEnvelope ? juce::String ("the envelope") : modSourceName (source)) + " should move, and drag up or down to set how far. Click MAP again when you're done.",
                          hint.reduced (7.0f, 2.0f).toNearestInt(), juce::Justification::centredLeft, 3, 0.8f);
    }
}
} // namespace pe
