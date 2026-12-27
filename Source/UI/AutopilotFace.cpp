#include "AutopilotFace.h"
#include "PanelPicture.h"
#include "PedalComponent.h"
#include "PluginProcessor.h"
#include "Pedals/Autopilot.h"

#include <BinaryData.h>

#include <set>

namespace pe
{
namespace
{
using K = Autopilot::Knob;
using Rect = juce::Rectangle<float>;

constexpr float artScale = 3.0f; // the images are 3x the panel
const juce::Colour orangeInk (0xffb83a17), blackInk (0xff10181f);

struct Art
{
    juce::Image base { juce::ImageCache::getFromMemory (BinaryData::autopilot_base_jpg, BinaryData::autopilot_base_jpgSize) };
    juce::Image lit { juce::ImageCache::getFromMemory (BinaryData::autopilot_lit_jpg, BinaryData::autopilot_lit_jpgSize) };
    juce::Image door { juce::ImageCache::getFromMemory (BinaryData::autopilot_door_png, BinaryData::autopilot_door_pngSize) };
    juce::Image knobs { juce::ImageCache::getFromMemory (BinaryData::autopilot_knobs_png, BinaryData::autopilot_knobs_pngSize) };
    juce::Image glyphs { juce::ImageCache::getFromMemory (BinaryData::autopilot_glyphs_png, BinaryData::autopilot_glyphs_pngSize) };
};
using SharedArt = juce::SharedResourcePointer<Art>;

/** Draws the part of a layer that covers `area` (panel coordinates) into `dest`. */
void drawPart (juce::Graphics& g, const juce::Image& layer, juce::Rectangle<int> area, Rect dest)
{
    const auto part = layer.getClippedImage (area * (int) artScale);
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (part, dest);
}

/** The marker-pen numbers, from the glyph sheet: 80 px cells, 64 px type, baseline at 68. */
void drawInk (juce::Graphics& g, const juce::Image& sheet, const juce::String& text, float centreX, float baseline, float size)
{
    static const juce::String chars ("0123456789.-+ dBHzms%Of");
    static constexpr float advances[] { 0.3281f, 0.1377f, 0.4658f, 0.3896f, 0.4004f, 0.4170f, 0.3184f, 0.3535f, 0.3223f, 0.3145f, 0.1260f, 0.3994f,
                                        0.4268f, 0.4004f, 0.4023f, 0.5029f, 0.3584f, 0.7344f, 0.5674f, 0.4023f, 0.7000f, 0.3223f, 0.2861f };
    auto width = 0.0f;
    for (auto c : text)
        if (const auto i = chars.indexOfChar (c); i >= 0)
            width += advances[i] * size + 0.3f;
    const auto s = size / 64.0f;
    auto x = centreX - width * 0.5f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    for (auto c : text)
        if (const auto i = chars.indexOfChar (c); i >= 0)
        {
            g.drawImage (sheet.getClippedImage ({ i * 80, 0, 80, 96 }), Rect (x - 12.0f * s, baseline - 68.0f * s, 80.0f * s, 96.0f * s),
                         juce::RectanglePlacement::stretchToFit, true);
            x += advances[i] * size + 0.3f;
        }
}

//==============================================================================
/** The still part of the drawing. */
void drawBackdrop (juce::Graphics& g, const juce::Image& base)
{
    const juce::Rectangle<int> all (autopilotWidth, autopilotHeight);
    juce::Path shape;
    shape.addRoundedRectangle (all.toFloat().reduced (1.0f), 11.0f);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (shape);
    drawPart (g, base, all, all.toFloat());
}

/** A scribbled ball that turns, with its value written above it. */
struct FaceKnob final : BoardSlider
{
    FaceKnob (juce::RangedAudioParameter& param, const KnobSpec& spec, int knobIndex, juce::Point<int> centreOnPanel, float r, juce::Colour inkColour)
        : BoardSlider (spec.name), index (knobIndex), at (centreOnPanel), radius (r), ink (inkColour), format (spec.format), attachment (param, *this)
    {
        setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true); // (how it's drawn, for the ring round it)
        getProperties().set ("modRing", "40 46 " + juce::String (r + 2.0f));
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
    }

    juce::Rectangle<int> panelBounds() const { return { at.x - 40, at.y - 46, 80, 46 + (int) radius + 6 }; }
    juce::Point<float> middle() const { return { 40.0f, 46.0f }; }
    bool hitTest (int x, int y) override { return middle().getDistanceFrom ({ (float) x, (float) y }) < radius + 6.0f; }

    juce::String valueText() const
    {
        const auto v = (float) getValue();
        auto signedText = [] (float x, int places, const char* unit) { return (x > 0.0f ? "+" : "") + juce::String (x, places) + unit; };
        if (index == K::knee)
        {
            const auto amount = juce::roundToInt ((v - 0.5f) * 200.0f);
            return (amount > 0 ? "+" : "") + juce::String (amount);
        }
        if (index == K::boostLevel)
            return "+" + format (v);
        if (index == K::bass || index == K::middle || index == K::treble)
            return std::abs (v - 0.5f) < 0.002f ? juce::String ("0 dB") : signedText ((v - 0.5f) * 24.0f, 1, " dB");
        return format (v);
    }

    void paint (juce::Graphics& g) override
    {
        const auto half = (int) radius + 5; // the scribble wanders outside the circle
        const auto cap = art->knobs.getClippedImage (juce::Rectangle<int> (at.x - half, at.y - half, 2 * half, 2 * half) * (int) artScale);
        const auto angle = juce::degreesToRadians (-135.0f + 270.0f * (float) getValue());
        const auto centre = middle();
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageTransformed (cap, juce::AffineTransform::translation (-(float) half * artScale, -(float) half * artScale)
                                         .scaled (1.0f / artScale).rotated (angle).translated (centre));
        g.setColour (ink);
        const bool big = radius > 15.0f;
        drawInk (g, art->glyphs, valueText(), centre.x, centre.y - radius - (big ? 12.0f : 11.0f), (big ? 12.0f : 10.5f) * 1.45f);
    }

    const int index;
    const juce::Point<int> at;
    const float radius;
    const juce::Colour ink;
    std::function<juce::String (float)> format;
    SharedArt art;
    juce::SliderParameterAttachment attachment;
};

/** One drawn push button. A choice button lights while its value is selected and selects it when
    clicked; a stomp button flips its parameter. Lit = the same patch of the all-lit drawing. */
struct FaceButton final : juce::Component, juce::SettableTooltipClient
{
    /** choice < 0: a stomp button; inverted = lit when the parameter is off (the bypass). */
    FaceButton (juce::RangedAudioParameter& param, const juce::String& name, const juce::String& tip, juce::Rectangle<int> panelArea,
                juce::Rectangle<int> litArea, int choiceIndex, int numChoices, bool isInverted)
        : juce::Component (name), area (panelArea), lamp (litArea), choice (choiceIndex), count (numChoices), inverted (isInverted),
          attachment (param, [this] (float v) { value = v; repaint(); })
    {
        setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }

    bool isLit() const { return choice >= 0 ? rotaryIndex (value, count) == choice : (value >= 0.5f) != inverted; }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (openedModMenu (*this, e))
            return;
        attachment.setValueAsCompleteGesture (choice >= 0 ? rotaryValue (choice, count) : (value >= 0.5f ? 0.0f : 1.0f));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        if (isLit())
            drawPart (g, art->lit, lamp, (lamp - area.getPosition()).toFloat());
        if (isMouseOverOrDragging())
        {
            g.setColour (blackInk.withAlpha (isMouseButtonDown() ? 0.16f : 0.06f));
            g.fillRect (getLocalBounds().toFloat().reduced (2.0f));
        }
    }

    const juce::Rectangle<int> area, lamp;
    const int choice, count;
    const bool inverted;
    float value = 0.0f;
    SharedArt art;
    juce::ParameterAttachment attachment;
};

/** The VU meter's needle and hub, over the dial in the backdrop. */
struct Meter final : juce::Component
{
    Meter() { setInterceptsMouseClicks (false, false); }

    static constexpr int x = 363, y = 21, w = 176, h = 102;

    /** level: 1 = 0 VU. */
    void advance (float level)
    {
        const auto target = juce::jlimit (0.0f, 1.04f, level * 0.70795f); // a real VU scale: 0 VU sits 71% along, +3 at the end
        const auto next = position + (target - position) * 0.45f;         // just smooths the steps between audio blocks
        if (std::abs (next - shown) > 0.001f)
        {
            shown = next;
            repaint();
        }
        position = next;
    }

    void paint (juce::Graphics& g) override
    {
        const juce::Point<float> pivot (451.0f - (float) x, 134.0f - (float) y);
        const auto turn = juce::AffineTransform::rotation (juce::degreesToRadians (-46.0f + 92.0f * shown)).translated (pivot);
        g.setColour (blackInk);
        // three passes of the pen
        constexpr float strokes[3][4] { { -0.7f, 0.5f, 0.3f, -87.2f }, { 0.4f, -0.5f, -0.4f, -88.6f }, { 0.1f, 0.2f, 0.1f, -88.0f } };
        for (const auto& s : strokes)
        {
            juce::Path pen;
            pen.startNewSubPath (s[0], 0.0f);
            pen.lineTo (s[1], -45.0f);
            pen.lineTo (s[2], s[3]);
            g.strokePath (pen, juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), turn);
        }
        const juce::Rectangle<int> hub { 431, 108, 40, 15 };
        drawPart (g, art->knobs, hub, (hub - juce::Point<int> (x, y)).toFloat());
    }

    float position = 0.0f, shown = 0.0f;
    SharedArt art;
};

//==============================================================================
std::set<std::pair<const PedalProcessor*, int>>& openHatches()
{
    static std::set<std::pair<const PedalProcessor*, int>> open; // message thread only
    return open;
}

/** The hatch door: click it to flip it up, click the lip along the top to close it again.
    Dragging it moves the pedal, like the rest of the panel. */
struct Door final : juce::Component, juce::SettableTooltipClient
{
    explicit Door (std::function<void()> onClick) : juce::Component ("Hatch"), clicked (std::move (onClick))
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    bool hitTest (int, int y) override { return ! isOpen || y < 22; }

    void paint (juce::Graphics& g) override
    {
        // folds up towards its hinge along the top edge, down to a thin lip
        const auto s = 1.0f - 0.94f * lift;
        drawPart (g, art->door, area, Rect (0.0f, 2.0f - 2.0f * s, (float) getWidth(), (float) getHeight() * s));
        if (lift <= 0.0f && isMouseOver())
        {
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (3.0f), 6.0f);
        }
    }

    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void mouseDown (const juce::MouseEvent& e) override { if (auto* p = findParentComponentOfClass<PedalComponent>()) p->mouseDown (e.getEventRelativeTo (p)); }
    void mouseDrag (const juce::MouseEvent& e) override { if (auto* p = findParentComponentOfClass<PedalComponent>()) p->mouseDrag (e.getEventRelativeTo (p)); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mouseWasDraggedSinceMouseDown())
            clicked();
        if (auto* p = findParentComponentOfClass<PedalComponent>())
            p->mouseUp (e.getEventRelativeTo (p)); // last: a finished drag can rebuild the board
    }

    static inline const juce::Rectangle<int> area { 12, 230, 536, 112 };
    std::function<void()> clicked;
    bool isOpen = false;
    float lift = 0.0f; // 0 closed .. 1 open
    SharedArt art;
};

//==============================================================================
class AutopilotFace final : public juce::Component, private juce::Timer
{
public:
    AutopilotFace (PedalProcessor& p, int slotIndex)
        : processor (p), slot (slotIndex), info (getPedalTypes()[(size_t) findPedalType ("autopilot")].info), door ([this] { toggleHatch(); })
    {
        setInterceptsMouseClicks (false, true); // empty panel = drag the pedal
        inside.setInterceptsMouseClicks (false, true);
        setSize (autopilotWidth, autopilotHeight);
        addAndMakeVisible (backdrop);
        backdrop.setBounds (getLocalBounds());
        addAndMakeVisible (meter);
        meter.setBounds (Meter::x, Meter::y, Meter::w, Meter::h);

        for (int i = 0; i < 4; ++i)
            addKnob (*this, std::array { K::drive, K::filter, K::level, K::handling }[(size_t) i], { 58 + 82 * i, 75 }, 21.0f, orangeInk);
        for (int i = 0; i < 3; ++i)
            addKnob (*this, std::array { K::bass, K::middle, K::treble }[(size_t) i], { 340 + 82 * i, 182 }, 15.0f, orangeInk);
        addKnob (*this, K::boostLevel, { 177, 391 }, 16.0f, orangeInk);
        addKnob (*this, K::depth, { 383, 391 }, 16.0f, orangeInk);
        addChoices (*this, K::curve, 4, { 24, 162, 59, 53 }, 65);

        addStomp (K::boost, 14, 118);
        addStomp (-1, 226, 108);
        addStomp (K::special, 428, 118);

        addChildComponent (inside);
        inside.setBounds (Door::area);
        addKnob (inside, K::knee, { 52, 289 }, 14.0f, blackInk);
        addChoices (inside, K::stages, 4, { 96, 271, 22, 34 }, 25);
        addChoices (inside, K::slope, 2, { 214, 271, 27, 34 }, 30);
        addChoices (inside, K::specialType, 3, { 291, 271, 50, 34 }, 53);
        addKnob (inside, K::gate, { 472, 289 }, 14.0f, blackInk);
        addKnob (inside, K::speed, { 517, 289 }, 14.0f, blackInk);

        addAndMakeVisible (door);
        door.setBounds (Door::area);
        progress = isAutopilotHatchOpen (processor, slot) ? 1.0f : 0.0f;
        showHatch();
        startTimerHz (60);
    }

private:
    juce::RangedAudioParameter& paramFor (int knob) const { return *processor.apvts.getParameter (PedalProcessor::knobParamId (slot, knob)); }

    void add (juce::Component& parent, std::unique_ptr<juce::Component> control, juce::Rectangle<int> panelArea)
    {
        parent.addAndMakeVisible (*control);
        control->setBounds (&parent == this ? panelArea : panelArea - Door::area.getPosition());
        controls.push_back (std::move (control));
    }

    void addKnob (juce::Component& parent, int knob, juce::Point<int> centre, float radius, juce::Colour ink)
    {
        auto k = std::make_unique<FaceKnob> (paramFor (knob), info.knobs[(size_t) knob], knob, centre, radius, ink);
        const auto bounds = k->panelBounds();
        setModTarget (*k, ModTarget::knob (slot, knob));
        add (parent, std::move (k), bounds);
    }

    void addChoices (juce::Component& parent, int knob, int count, juce::Rectangle<int> first, int step)
    {
        const auto& spec = info.knobs[(size_t) knob];
        for (int i = 0; i < count; ++i)
        {
            const auto area = first.translated (step * i, 0);
            auto button = std::make_unique<FaceButton> (paramFor (knob), spec.name + " " + juce::String (i + 1),
                                                        spec.name + ", " + spec.format (rotaryValue (i, count)) + ": " + spec.help, area, area, i, count, false);
            setModTarget (*button, ModTarget::knob (slot, knob), i < count - 1); // (one badge for the row, at its end)
            add (parent, std::move (button), area);
        }
    }

    /** knob -1 = the pedal's own on/off. */
    void addStomp (int knob, int x, int width)
    {
        const juce::Rectangle<int> area (x, 349, width, 82), lamp (x + 14, 363, width - 28, 24);
        auto button = knob < 0 ? std::make_unique<FaceButton> (*processor.apvts.getParameter (PedalProcessor::bypassParamId (slot)), "Pedal",
                                                               "Pedal: switches the whole pedal in and out.", area, lamp, -1, 0, true)
                               : std::make_unique<FaceButton> (paramFor (knob), info.knobs[(size_t) knob].name,
                                                               info.knobs[(size_t) knob].name + ": " + info.knobs[(size_t) knob].help, area, lamp, -1, 0, false);
        setModTarget (*button, knob < 0 ? ModTarget::onOff (slot) : ModTarget::knob (slot, knob));
        add (*this, std::move (button), area);
    }

    void toggleHatch()
    {
        setAutopilotHatchOpen (processor, slot, ! isAutopilotHatchOpen (processor, slot));
        showHatch();
    }

    void showHatch()
    {
        door.isOpen = isAutopilotHatchOpen (processor, slot);
        door.setTooltip (door.isOpen ? "Close the hatch" : "Lift the hatch: Knee, Stages, Slope, Special Type, Gate and Speed");
        door.lift = progress * progress * (3.0f - 2.0f * progress);
        inside.setVisible (progress > 0.0f);
        door.repaint();
    }

    void timerCallback() override
    {
        meter.advance (processor.getPedalLight (slot, 0));
        const auto target = isAutopilotHatchOpen (processor, slot) ? 1.0f : 0.0f;
        if (! juce::exactlyEqual (progress, target))
        {
            progress = target > progress ? juce::jmin (target, progress + 0.05f) : juce::jmax (target, progress - 0.05f); // a third of a second
            showHatch();
        }
    }

    PedalProcessor& processor;
    const int slot;
    const PedalInfo& info;
    SharedArt art;
    PanelPicture backdrop { [this] (juce::Graphics& g) { drawBackdrop (g, art->base); } }; // so the needle is cheap to redraw
    Meter meter;
    juce::Component inside; // the hatch's controls
    Door door;
    std::vector<std::unique_ptr<juce::Component>> controls;
    float progress = 0.0f;
};
} // namespace

std::unique_ptr<juce::Component> makeAutopilotFace (PedalProcessor& p, int slot) { return std::make_unique<AutopilotFace> (p, slot); }

void setAutopilotHatchOpen (const PedalProcessor& p, int slot, bool open)
{
    if (open) openHatches().insert ({ &p, slot });
    else openHatches().erase ({ &p, slot });
}

bool isAutopilotHatchOpen (const PedalProcessor& p, int slot) { return openHatches().count ({ &p, slot }) > 0; }
} // namespace pe
