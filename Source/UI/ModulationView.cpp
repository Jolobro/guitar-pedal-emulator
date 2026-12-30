#include "ModulationView.h"
#include "BoardComponent.h"
#include "PedalComponent.h"
#include "PedalLookAndFeel.h"
#include "PluginProcessor.h"

namespace pe
{
namespace
{
constexpr const char* targetProperty = "modTarget";
constexpr const char* extraProperty = "modExtra";
constexpr int activeRate = 30, idleRate = 5; // checks a second

const juce::Colour darkInk { 0xff141416 };
} // namespace

juce::Colour modColour (int source)
{
    static const juce::Colour colours[] { juce::Colour (0xff62e08c), juce::Colour (0xff45c8f5), juce::Colour (0xffb0a0ff), juce::Colour (0xffff86b8), juce::Colour (0xffffcb45) };
    return colours[juce::jlimit (0, kNumModSources - 1, source)];
}

juce::String modAmountText (float amount)
{
    const auto percent = juce::roundToInt (amount * 100.0f);
    return (percent > 0 ? "+" : "") + juce::String (percent) + "%";
}

void drawModBadge (juce::Graphics& g, int source, juce::Point<float> centre, bool lit)
{
    const auto r = juce::Rectangle<float> (15.0f, 15.0f).withCentre (centre);
    g.setColour (lit ? modColour (source) : modColour (source).interpolatedWith (darkInk, 0.55f));
    g.fillEllipse (r);
    g.setColour (darkInk);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    g.drawText (source == kEnvelope ? juce::String ("E") : juce::String (source + 1), r, juce::Justification::centred);
}

//==============================================================================
ModulationView::ModulationView (PedalProcessor& p) : processor (p) { startTimerHz (idleRate); }

float ModulationView::getDepth (int source) const
{
    return processor.apvts.getRawParameterValue (source == kEnvelope ? PedalProcessor::envelopeParamId (PedalProcessor::envDepth)
                                                                     : PedalProcessor::lfoParamId (source, PedalProcessor::lfoDepth))->load();
}

float ModulationView::getMovedValue (int target) const
{
    auto value = processor.getTargetParam (target)->getValue();
    for (int s = 0; s < kNumModSources; ++s)
        if (processor.getLinks().has (s, target))
            value += processor.getLinks().get (s, target) * getDepth (s) * getValue (s);
    return juce::jlimit (0.0f, 1.0f, value);
}

void ModulationView::setMapping (int source)
{
    if (std::exchange (mapping, source) == source)
        return;
    listeners.call ([] (Listener& l) { l.mappingChanged(); });
    timerCallback();
}

void ModulationView::setPointedAt (int target)
{
    if (std::exchange (pointedAt, target) != target)
        listeners.call ([] (Listener& l) { l.mappingChanged(); });
}

void ModulationView::setShown (bool isShown)
{
    shown = isShown;
    timerCallback();
}

void ModulationView::timerCallback()
{
    const auto version = processor.getLinks().getVersion();
    const bool changed = std::exchange (shownVersion, version) != version; // (one that was just taken away has to go from the screen too)
    const bool active = shown || mapping >= 0 || ! processor.getLinks().isEmpty();
    const auto interval = 1000 / (active ? activeRate : idleRate);
    if (getTimerInterval() != interval)
        startTimer (interval);
    if (! active && ! changed)
        return;

    const auto now = juce::Time::getMillisecondCounterHiRes();
    const auto seconds = juce::jlimit (0.0, 0.25, (now - std::exchange (lastTick, now)) * 0.001);
    const auto& sources = processor.getModSources();
    if (const auto block = processor.getBlockCount(); std::exchange (lastBlock, block) != block)
        lastHeard = now;
    if (now - lastHeard < 200.0)
    {
        for (int s = 0; s < kNumModSources; ++s)
            values[(size_t) s] = sources.getValue (s);
        for (int i = 0; i < kNumLfos; ++i)
            positions[(size_t) i] = sources.getPosition (i);
    }
    else
    {
        for (int i = 0; i < kNumLfos; ++i)
        {
            const auto value = [&] (int control) { return processor.apvts.getRawParameterValue (PedalProcessor::lfoParamId (i, control))->load(); };
            positions[(size_t) i] += seconds * sources.cyclesPerSecond (value (PedalProcessor::lfoRate), value (PedalProcessor::lfoSync) > 0.5f);
            values[(size_t) i] = lfo::valueAt (juce::roundToInt (value (PedalProcessor::lfoShape)), positions[(size_t) i], i);
        }
        values[(size_t) kEnvelope] *= (float) std::exp (-seconds / 0.15);
    }
    listeners.call ([] (Listener& l) { l.modulationMoved(); });
}

void ModulationView::showMenu (int target)
{
    if (! processor.isOnBoard (target))
        return;
    if (onMenu)
    {
        onMenu (target);
        return;
    }
    juce::PopupMenu menu;
    menu.addSectionHeader (processor.getTargetName (target));
    const juce::String offer (processor.isTwoWay (target) ? "Flip it with " : "Move it with ");
    for (int s = 0; s < kNumModSources; ++s)
    {
        const bool linked = processor.getLinks().has (s, target);
        juce::PopupMenu::Item item (linked ? modSourceName (s) + "   " + modAmountText (processor.getLinks().get (s, target)) : offer + (s == kEnvelope ? juce::String ("the Envelope") : modSourceName (s)));
        item.setID (s + 1);
        item.setTicked (linked);
        item.setColour (modColour (s));
        menu.addItem (item);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withMousePosition(), [this, alive = std::weak_ptr<int> (life), target] (int result)
    {
        if (alive.expired() || result == 0 || ! processor.isOnBoard (target))
            return;
        if (processor.getLinks().has (result - 1, target))
            processor.removeLink (result - 1, target);
        else
        {
            processor.addLink (result - 1, target);
            if (onLinkedFromMenu)
                onLinkedFromMenu();
        }
        timerCallback();
    });
}

//==============================================================================
void setModTarget (juce::Component& control, int target, bool isExtra)
{
    control.getProperties().set (targetProperty, target);
    if (isExtra)
        control.getProperties().set (extraProperty, true);
}

int getModTarget (const juce::Component& control) { return (int) control.getProperties().getWithDefault (targetProperty, -1); }

bool openedModMenu (juce::Component& control, const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return false;
    if (auto* board = control.findParentComponentOfClass<BoardComponent>())
        if (const auto target = getModTarget (control); target >= 0)
            board->getModulation().showMenu (target);
    return true;
}

//==============================================================================
namespace
{
class ModSpot final : public juce::Component, public juce::TooltipClient, private juce::ComponentListener, private ModulationView::Listener
{
public:
    ModSpot (ModulationView& v, juce::Component& c)
        : view (v), processor (v.processor), control (&c), target (getModTarget (c)), isExtra ((bool) c.getProperties().getWithDefault (extraProperty, false)),
          param (v.processor.getTargetParam (target))
    {
        setName ("Mod spot");
        c.addComponentListener (this);
        view.addListener (this);
        follow();
        mappingChanged();
    }

    ~ModSpot() override
    {
        view.removeListener (this);
        if (control != nullptr)
            control->removeComponentListener (this);
    }

    juce::String getTooltip() override
    {
        const auto source = view.getMapping();
        if (source < 0)
            return {};
        const auto name = processor.getTargetName (target);
        if (! processor.getLinks().has (source, target))
            return name + ". Click to let " + sourceInText (source) + " move it.";
        return name + ", " + modAmountText (processor.getLinks().get (source, target)) + ". Drag up or down to change how "
               + (processor.isTwoWay (target) ? "easily " + sourceInText (source) + " flips it" : "far " + sourceInText (source) + " moves it") + "; double-click to unlink it.";
    }

    bool hitTest (int x, int y) override
    {
        if (view.getMapping() < 0)
            return false; // the control underneath works as always
        const juce::Point<float> p ((float) x, (float) y);
        return style == Style::ring ? centre.getDistanceFrom (p) < radius + 7.0f : area.expanded (4.0f).contains (p);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        dragging = false;
        if (e.mods.isPopupMenu())
        {
            view.showMenu (target);
            return;
        }
        const auto source = view.getMapping();
        if (source < 0)
            return;
        dragging = true;
        needsUndoStep = processor.getLinks().has (source, target);
        if (! needsUndoStep)
            processor.addLink (source, target); // (which makes its own)
        startAmount = processor.getLinks().get (source, target);
        repaint();
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto source = view.getMapping();
        if (! dragging || source < 0 || ! e.mouseWasDraggedSinceMouseDown() || ! processor.getLinks().has (source, target))
            return;
        const auto moved = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 800.0f : 160.0f);
        const auto next = 0.01f * (float) juce::roundToInt (100.0f * juce::jlimit (-1.0f, 1.0f, startAmount + moved));
        if (juce::exactlyEqual (next, processor.getLinks().get (source, target)))
            return;
        processor.setLinkAmount (source, target, next, std::exchange (needsUndoStep, false));
        repaint();
    }

    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (view.getMapping() >= 0)
            processor.removeLink (view.getMapping(), target);
        repaint();
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        if (view.getPointedAt() == target)
            outline (g, juce::Colours::white, 0.16f, 2.5f);
        if (view.getMapping() >= 0)
            paintMapping (g, view.getMapping());
        else
            paintLinks (g);
    }

private:
    enum class Style { ring, barUp, barAcross, badge };

    static juce::String sourceInText (int source) { return source == kEnvelope ? juce::String ("the envelope") : modSourceName (source); }

    // ---- where the control is
    void componentMovedOrResized (juce::Component&, bool, bool) override { follow(); }
    void componentBeingDeleted (juce::Component&) override { control = nullptr; }

    void follow()
    {
        if (control == nullptr)
            return;
        constexpr int margin = 16;
        setBounds (control->getBounds().expanded (margin));
        area = control->getLocalBounds().toFloat().translated ((float) margin, (float) margin);
        centre = area.getCentre();
        radius = juce::jmin (area.getWidth(), area.getHeight()) * 0.5f;
        if (const auto own = control->getProperties()["modRing"].toString(); own.isNotEmpty()) // "x y radius" within the control
        {
            const auto parts = juce::StringArray::fromTokens (own, false);
            centre = area.getTopLeft().translated (parts[0].getFloatValue(), parts[1].getFloatValue());
            radius = parts[2].getFloatValue();
        }
        const auto* slider = dynamic_cast<const juce::Slider*> (control.getComponent());
        style = slider != nullptr ? (slider->isRotary() ? Style::ring : slider->isVertical() ? Style::barUp : Style::barAcross)
                                  : dynamic_cast<const ExpressionTreadle*> (control.getComponent()) != nullptr ? Style::barUp : Style::badge;
    }

    /** The angle of a knob at a value (0..1). */
    float angleAt (float value) const
    {
        const auto r = static_cast<const juce::Slider*> (control.getComponent())->getRotaryParameters();
        return r.startAngleRadians + value * (r.endAngleRadians - r.startAngleRadians);
    }
    /** Where a fader's cap is at a value, along its way. */
    float placeAt (float value) const
    {
        if (const auto* slider = dynamic_cast<const juce::Slider*> (control.getComponent()))
            return slider->getPositionOfValue (param->convertFrom0to1 (value)) + (style == Style::barUp ? area.getY() : area.getX());
        return ExpressionTreadle::heightAt (value, area);
    }

    // ---- what moves it
    void modulationMoved() override { update(); }
    void mappingChanged() override
    {
        setMouseCursor (view.getMapping() >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        update();
        repaint();
    }

    /** Shows or hides it, and repaints if anything that shows has changed. */
    void update()
    {
        std::array<float, (size_t) kNumModSources * 2 + 3> next {};
        bool linked = false;
        for (int s = 0; s < kNumModSources; ++s)
            if (processor.getLinks().has (s, target))
            {
                linked = true;
                next[(size_t) s * 2] = 2.0f + processor.getLinks().get (s, target);
                next[(size_t) s * 2 + 1] = view.getDepth (s);
            }
        setVisible (view.getMapping() >= 0 || view.getPointedAt() == target || (linked && ! isExtra));
        if (linked)
        {
            const auto rest = param->getValue();
            next[(size_t) kNumModSources * 2] = rest;
            next[(size_t) kNumModSources * 2 + 1] = style == Style::badge ? (isBusy() ? 1.0f : 0.0f) : view.getMovedValue (target);
        }
        next.back() = (float) view.getMapping();
        const auto differs = [&] { for (size_t i = 0; i < next.size(); ++i) if (std::abs (next[i] - seen[i]) > 0.004f) return true; return false; };
        if (! isVisible() || ! differs())
            return;
        seen = next;
        repaint();
    }

    /** For a switch or a selector: whether something has it in another position than where it stands. */
    bool isBusy() const
    {
        if (processor.isTwoWay (target))
            return processor.isFlipped (target);
        const auto* selector = dynamic_cast<const RotarySwitch*> (control.getComponent());
        const auto positions = selector != nullptr ? selector->count() : 3;
        return rotaryIndex (view.getMovedValue (target), positions) != rotaryIndex (param->getValue(), positions);
    }

    // ---- how it looks
    void outline (juce::Graphics& g, juce::Colour c, float fill, float line) const
    {
        juce::Path p;
        if (style == Style::ring)
            p.addEllipse (juce::Rectangle<float> (radius * 2.0f + 9.0f, radius * 2.0f + 9.0f).withCentre (centre));
        else
            p.addRoundedRectangle (area.expanded (3.0f), 6.0f);
        g.setColour (c.withAlpha (fill));
        g.fillPath (p);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.strokePath (p, juce::PathStrokeType (line + 2.0f));
        g.setColour (c);
        g.strokePath (p, juce::PathStrokeType (line));
    }

    /** The way a source has the control go, from end to end, and how to draw it: the nth one out from the control. */
    void paintWay (juce::Graphics& g, int source, int nth) const
    {
        const auto rest = param->getValue(), swing = processor.getLinks().get (source, target) * view.getDepth (source);
        const auto clip = [] (float v) { return juce::jlimit (0.0f, 1.0f, v); };
        const auto from = clip (source == kEnvelope ? juce::jmin (rest, rest + swing) : rest - std::abs (swing));
        const auto to = clip (source == kEnvelope ? juce::jmax (rest, rest + swing) : rest + std::abs (swing));
        juce::Path way;
        const auto out = 1.5f + 4.2f * (float) nth;
        if (style == Style::ring)
            way.addCentredArc (centre.x, centre.y, radius + out, radius + out, 0.0f, angleAt (from), angleAt (juce::jmax (to, from + 0.004f)), true);
        else if (style == Style::barUp)
        {
            way.startNewSubPath (area.getRight() + out, placeAt (from));
            way.lineTo (area.getRight() + out, placeAt (to) - 0.1f);
        }
        else
        {
            way.startNewSubPath (placeAt (from), area.getBottom() + out);
            way.lineTo (placeAt (to) + 0.1f, area.getBottom() + out);
        }
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.strokePath (way, juce::PathStrokeType (5.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (modColour (source));
        g.strokePath (way, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (nth > 0)
            return;
        // where it is now
        const auto now = view.getMovedValue (target);
        const auto dot = style == Style::ring ? centre.getPointOnCircumference (radius + out, angleAt (now))
                       : style == Style::barUp ? juce::Point<float> (area.getRight() + out, placeAt (now)) : juce::Point<float> (placeAt (now), area.getBottom() + out);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (dot));
        g.setColour (juce::Colours::white);
        g.fillEllipse (juce::Rectangle<float> (6.2f, 6.2f).withCentre (dot));
    }

    void paintBadge (juce::Graphics& g, int source, int nth, bool lit) const
    {
        // at the control's corner, but not over the edge of the pedal
        auto corner = area.getTopRight().translated (-1.0f, 1.0f);
        if (const auto* parent = getParentComponent())
            corner = { juce::jmin (corner.x, (float) (parent->getWidth() - getX()) - 13.0f), juce::jmax (corner.y, 13.0f - (float) getY()) };
        const auto at = corner.translated (-12.0f * (float) nth, 0.0f);
        g.setColour (juce::Colours::black.withAlpha (0.75f));
        g.fillEllipse (juce::Rectangle<float> (18.2f, 18.2f).withCentre (at));
        drawModBadge (g, source, at, lit);
    }

    void paintLinks (juce::Graphics& g) const
    {
        if (isExtra)
            return;
        std::vector<int> sources;
        for (int s = 0; s < kNumModSources; ++s)
            if (processor.getLinks().has (s, target))
                sources.push_back (s);
        const bool busy = style == Style::badge && ! sources.empty() && isBusy();
        for (int nth = (int) sources.size(); --nth >= 0;)
            if (style == Style::badge)
                paintBadge (g, sources[(size_t) nth], nth, busy);
            else
                paintWay (g, sources[(size_t) nth], nth);
    }

    void paintMapping (juce::Graphics& g, int source) const
    {
        const auto c = modColour (source);
        const bool linked = processor.getLinks().has (source, target);
        outline (g, linked ? c : c.withMultipliedAlpha (0.75f), (linked ? 0.3f : 0.12f) + (isMouseOver() ? 0.14f : 0.0f), linked ? 2.4f : 1.4f);
        if (! linked || isExtra)
            return;
        if (style != Style::badge)
            paintWay (g, source, 0);
        const auto pill = juce::Rectangle<float> (46.0f, 18.0f).withCentre (centre);
        g.setColour (juce::Colour (0xf0141416));
        g.fillRoundedRectangle (pill, 9.0f);
        g.setColour (c);
        g.drawRoundedRectangle (pill, 9.0f, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold)));
        g.drawText (modAmountText (processor.getLinks().get (source, target)), pill, juce::Justification::centred);
    }

    ModulationView& view;
    PedalProcessor& processor;
    juce::Component::SafePointer<juce::Component> control;
    const int target;
    const bool isExtra;
    juce::RangedAudioParameter* const param;
    Style style = Style::badge;
    juce::Rectangle<float> area; // the control, in here
    juce::Point<float> centre;
    float radius = 10.0f, startAmount = 0.0f;
    bool dragging = false, needsUndoStep = false;
    std::array<float, (size_t) kNumModSources * 2 + 3> seen {};
};

void findControls (juce::Component& c, std::vector<juce::Component*>& found)
{
    for (auto* child : c.getChildren())
    {
        if (getModTarget (*child) >= 0)
            found.push_back (child);
        findControls (*child, found);
    }
}
} // namespace

std::vector<std::unique_ptr<juce::Component>> makeModSpots (juce::Component& root, ModulationView& view)
{
    std::vector<juce::Component*> controls;
    findControls (root, controls);
    std::vector<std::unique_ptr<juce::Component>> spots;
    for (auto* control : controls)
    {
        spots.push_back (std::make_unique<ModSpot> (view, *control));
        control->getParentComponent()->addChildComponent (*spots.back());
    }
    return spots;
}
} // namespace pe
