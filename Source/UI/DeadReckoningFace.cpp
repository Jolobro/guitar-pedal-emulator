#include "DeadReckoningFace.h"
#include "BoardComponent.h"
#include "PanelFonts.h"
#include "PedalComponent.h"
#include "PluginProcessor.h"
#include "Pedals/DeadReckoning.h"

#include <BinaryData.h>

namespace pe
{
namespace
{
using D = DeadReckoning;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const juce::Colour grey (0xffd4d0c8), ink (0xff101010), red (0xffd01818);
const juce::Rectangle<int> pictureArea { 12, 12, 636, 248 };

juce::Font arial (float height, bool bold = true) { return panelFont ("Arial", height, bold ? juce::Font::bold : juce::Font::plain); }
juce::Font times (float height) { return panelFont ("Times New Roman", height, juce::Font::bold); }
Rect round (Pt c, float r) { return Rect (2.0f * r, 2.0f * r).withCentre (c); }

/** The edge that every window used to have. */
void drawBevel (juce::Graphics& g, Rect r, bool in)
{
    const auto line = [&] (Rect a, juce::Colour topLeft, juce::Colour bottomRight)
    {
        g.setColour (topLeft);
        g.fillRect (a.withHeight (1.0f)), g.fillRect (a.withWidth (1.0f));
        g.setColour (bottomRight);
        g.fillRect (a.withTop (a.getBottom() - 1.0f)), g.fillRect (a.withLeft (a.getRight() - 1.0f));
    };
    const juce::Colour light (0xffffffff), dark (0xff404040), shade (0xff808080);
    line (r, in ? shade : light, in ? light : dark);
    line (r.reduced (1.0f), in ? dark : grey, in ? grey : shade);
}

/** A door in its frame, standing by itself. open: 0 shut .. 1; glow: how bright it is on the other side, 0 .. 1. */
void drawDoor (juce::Graphics& g, Pt at, float height, float open, juce::Colour paint, float glow)
{
    const auto w = 0.50f * height, h = height, edge = 0.055f * height;
    const Rect way = Rect (w, h).withCentre (at), frame = way.expanded (edge, 0.0f).withTop (way.getY() - edge);
    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillRect (frame.translated (0.04f * h, 0.03f * h));
    g.setColour (juce::Colour (0xfff6f3ea));
    g.fillRect (frame);
    g.setColour (ink.withAlpha (0.75f));
    g.drawRect (frame, juce::jmax (0.8f, 0.014f * h));

    // the other side
    const juce::Colour dark (0xff0b0a10), light (0xffffe9a8);
    g.setGradientFill (juce::ColourGradient (dark.interpolatedWith (light, 0.15f + 0.85f * glow), at.x, way.getBottom() - 0.25f * h, dark.interpolatedWith (light, 0.45f * glow), at.x, way.getY(), false));
    g.fillRect (way);

    // the leaf, hinged on the left: it swings towards us, so its free edge gets taller as it comes round
    const auto turn = 0.44f * juce::MathConstants<float>::pi * open;
    const auto reach = w * std::cos (turn), near = 0.13f * h * std::sin (turn);
    const auto place = [&] (float u, float v) { return Pt (way.getX() + reach * u, way.getY() - near * u + (h + 2.0f * near * u) * v); };
    const auto sheet = [&] (float u0, float v0, float u1, float v1)
    {
        juce::Path p;
        p.startNewSubPath (place (u0, v0));
        p.lineTo (place (u1, v0));
        p.lineTo (place (u1, v1));
        p.lineTo (place (u0, v1));
        p.closeSubPath();
        return p;
    };
    const auto leaf = paint.darker (0.45f * open);
    g.setColour (leaf);
    g.fillPath (sheet (0.0f, 0.0f, 1.0f, 1.0f));
    for (const auto& [v0, v1] : { std::pair { 0.08f, 0.46f }, { 0.55f, 0.92f } })
        for (const float u : { 0.13f, 0.55f })
        {
            const auto panel = sheet (u, v0, u + 0.32f, v1);
            g.setColour (leaf.darker (0.16f));
            g.fillPath (panel);
            g.setColour (ink.withAlpha (0.35f));
            g.strokePath (panel, juce::PathStrokeType (juce::jmax (0.5f, 0.008f * h)));
        }
    g.setColour (ink.withAlpha (0.8f));
    g.strokePath (sheet (0.0f, 0.0f, 1.0f, 1.0f), juce::PathStrokeType (juce::jmax (0.8f, 0.014f * h)));
    g.setColour (juce::Colour (0xffb08a20));
    g.fillEllipse (round (place (0.91f, 0.51f), 0.030f * h));
}

//==============================================================================
class Snapshot final : public juce::Component
{
public:
    Snapshot()
    {
        setInterceptsMouseClicks (false, false);
        for (int p = 0; p < D::numPlaces; ++p)
            for (int s = 0; s < 4; ++s)
            {
                int size = 0;
                const auto name = juce::String ("reckoning_") + juce::StringArray { "field", "hallway", "pool", "mall" }[p] + juce::String (s) + "_jpg";
                if (const auto* data = BinaryData::getNamedResource (name.toRawUTF8(), size)) saves[(size_t) p][(size_t) s] = juce::ImageCache::getFromMemory (data, size);
            }
    }

    struct State
    {
        int place = 0, saves = 0;
        float tilt = 0.0f, lit = 1.0f, gone = 0.0f, sunk = 0.0f;
        juce::String words;
        int wordsAt = 0;
        bool on = true;
    };
    State now;

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        g.reduceClipRegion (getLocalBounds());
        static const Pt ends[] { { 372.0f, 136.0f }, { 327.0f, 118.0f }, { 262.0f, 112.0f }, { 334.0f, 126.0f } }; // where each place gets dark, or ends
        const auto end = ends[now.place];
        const auto& picture = saves[(size_t) now.place][(size_t) now.saves];
        const auto lean = juce::degreesToRadians (5.0f * now.tilt), closer = 1.0f + 0.25f * now.tilt + 1.5f * now.sunk * now.sunk;
        g.setColour (juce::Colours::black);
        g.fillRect (area);
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        if (picture.isValid())
            g.drawImageTransformed (picture, juce::AffineTransform::scale (area.getWidth() / (float) picture.getWidth(), area.getHeight() / (float) picture.getHeight())
                                                 .rotated (lean, area.getCentreX(), area.getCentreY()).scaled (closer, closer, end.x + (area.getCentreX() - end.x) * (1.0f - now.sunk), end.y + (area.getCentreY() - end.y) * (1.0f - now.sunk)));

        if (now.lit < 0.995f)
        {
            g.setColour (juce::Colour (0xff02040a).withAlpha (0.80f * (1.0f - now.lit)));
            g.fillRect (area);
        }
        if (now.sunk > 0.02f) // it gets dark
        {
            juce::ColourGradient dark (juce::Colours::black.withAlpha (0.15f * now.sunk), end, juce::Colours::black.withAlpha (juce::jmin (1.0f, 1.25f * now.sunk)), end.translated (300.0f, 0.0f), true);
            g.setGradientFill (dark);
            g.fillRect (area);
        }

        if (now.gone > 0.002f) // two doors slide together
        {
            const auto s = now.gone * now.gone * (3.0f - 2.0f * now.gone), half = 0.5f * area.getWidth() * s;
            for (const bool left : { true, false })
            {
                const auto leaf = Rect (half, area.getHeight()).withX (left ? 0.0f : area.getWidth() - half);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4c4a46), leaf.getX(), 0.0f, juce::Colour (0xff2c2a28), leaf.getRight(), 0.0f, false));
                g.fillRect (leaf);
                g.setColour (juce::Colours::black.withAlpha (0.5f));
                g.drawRect (leaf, 2.0f);
            }
            if (now.gone >= 0.9f) // light under nobody's door
            {
                g.setColour (juce::Colour (0xffffe9a8).withAlpha (0.8f));
                g.fillRect (Rect (1.4f, area.getHeight()).withCentre (area.getCentre()));
            }
        }

        // what's written on it
        const auto print = [&] (const juce::String& text, juce::Font font, Pt at, float stretch, juce::Colour fill, juce::Colour edge)
        {
            juce::GlyphArrangement letters;
            letters.addLineOfText (font, text, 0.0f, 0.0f);
            juce::Path p;
            letters.createPath (p);
            p.applyTransform (juce::AffineTransform::scale (stretch, 1.0f).translated (at));
            if (const auto over = p.getBounds().getRight() - area.getWidth() + 10.0f; over > 0.0f) p.applyTransform (juce::AffineTransform::translation (-over, 0.0f));
            g.setColour (edge);
            g.strokePath (p, juce::PathStrokeType (2.6f, juce::PathStrokeType::mitered));
            g.setColour (fill);
            g.fillPath (p);
        };
        print ("dead reckoning", times (40.0f), { 12.0f, 35.0f }, 1.0f, juce::Colours::white, juce::Colours::black);
        print ("Jonah Audio", arial (13.5f), { 14.0f, 51.0f }, 1.0f, juce::Colours::white, juce::Colours::black);
        if (now.words.isNotEmpty())
        {
            static const Pt places[] { { 60.0f, 214.0f }, { 292.0f, 92.0f }, { 28.0f, 168.0f }, { 236.0f, 228.0f }, { 318.0f, 192.0f } };
            const auto i = now.wordsAt % 5;
            print (now.words, i % 2 == 0 ? arial (25.0f) : times (29.0f), places[i], i == 1 ? 0.84f : i == 3 ? 1.18f : 1.0f, i == 2 ? red : juce::Colours::white, i == 2 ? juce::Colours::white : juce::Colours::black);
        }
    }

private:
    std::array<std::array<juce::Image, 4>, D::numPlaces> saves;
};

//==============================================================================
struct DoorKnob final : BoardSlider
{
    DoorKnob (juce::RangedAudioParameter& param, const KnobSpec& spec, juce::Colour c) : BoardSlider (spec.name), paintOf (c), format (spec.format), attachment (param, *this)
    {
        setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
        getProperties().set ("modRing", "39.5 46 35");
    }
    bool hitTest (int x, int y) override { return middle.getDistanceFrom ({ (float) x, (float) y }) < 37.0f; }
    /** The door stands where the knob is, wherever an LFO has it. */
    void set (float o, float w)
    {
        if (std::abs (o - open) < 0.002f && std::abs (w - glow) < 0.02f) return;
        open = o, glow = w;
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto v = (float) getValue();
        const auto turn = [] (float x) { return juce::degreesToRadians (225.0f + 270.0f * x); };
        for (int i = 0; i <= 10; ++i)
        {
            const bool past = (float) i / 10.0f <= v + 0.001f;
            g.setColour (past ? red : juce::Colour (0xff8c8880));
            g.fillEllipse (round (middle.getPointOnCircumference (33.0f, turn (0.1f * (float) i)), past ? 2.1f : 1.5f));
        }
        drawDoor (g, middle.translated (0.0f, 1.0f), 42.0f, open, paintOf, glow);
        g.setColour (ink);
        g.setFont (arial (15.5f));
        g.drawText (getName(), Rect (-8.0f, 76.0f, (float) getWidth() + 16.0f, 16.0f), juce::Justification::centred);
        g.setFont (arial (13.5f, false));
        g.drawText (format (v), Rect (-8.0f, 91.0f, (float) getWidth() + 16.0f, 15.0f), juce::Justification::centred);
    }
    static inline const Pt middle { 39.5f, 46.0f };
    const juce::Colour paintOf;
    float open = 0.5f, glow = 0.2f;
    std::function<juce::String (float)> format;
    juce::SliderParameterAttachment attachment;
};

/** A button from an old dialog box: one position of the selector, the pedal's own switch, or one that works while it's held. */
struct DialogButton final : juce::Component, juce::SettableTooltipClient
{
    enum Kind { choice, onOff, hold };
    DialogButton (juce::RangedAudioParameter& param, const juce::String& name, juce::String words, const juce::String& tip, Kind k, int index)
        : juce::Component (name), text (std::move (words)), kind (k), which (index),
          attachment (param, [this] (float v) { if (const bool n = kind == choice ? rotaryIndex (v, D::numPlaces) == which : kind == onOff ? v < 0.5f : v >= 0.5f; std::exchange (lit, n) != n) repaint(); })
    {
        setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (openedModMenu (*this, e)) return;
        pressed = true;
        attachment.setValueAsCompleteGesture (kind == choice ? rotaryValue (which, D::numPlaces) : kind == onOff ? (lit ? 1.0f : 0.0f) : 1.0f);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (std::exchange (pressed, false) && kind == hold) attachment.setValueAsCompleteGesture (0.0f);
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (lit && kind == choice ? juce::Colour (0xffece9e2) : grey);
        g.fillRect (r);
        drawBevel (g, r, lit);
        auto words = r.translated (lit ? 1.0f : 0.0f, lit ? 1.0f : 0.0f);
        if (kind == onOff)
        {
            const auto light = round ({ words.getX() + 17.0f, words.getCentreY() }, 5.0f);
            g.setColour (lit ? juce::Colour (0xff20c820) : juce::Colour (0xff405040));
            g.fillEllipse (light);
            g.setColour (ink);
            g.drawEllipse (light, 1.0f);
            words.removeFromLeft (16.0f);
        }
        g.setColour (kind == hold && lit ? red : ink);
        g.setFont (arial (kind == choice ? 15.0f : 16.0f));
        g.drawText (text, words, juce::Justification::centred);
    }
    const juce::String text;
    const Kind kind;
    const int which;
    bool lit = false, pressed = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
class DeadReckoningFace final : public juce::Component, private juce::Timer
{
public:
    DeadReckoningFace (PedalProcessor& p, int slotIndex) : processor (p), slot (slotIndex), specs (getPedalTypes()[(size_t) findPedalType ("deadreckoning")].info.knobs)
    {
        setInterceptsMouseClicks (false, true); // empty panel = drag the pedal
        setSize (deadReckoningWidth, deadReckoningHeight);
        addAndMakeVisible (picture);
        picture.setBounds (pictureArea);
        static const juce::uint32 colours[] { 0xfff2efe6, 0xff7fa8c0, 0xffb03028, 0xff8a5a30, 0xff5aa0a0, 0xffe8c84a, 0xff8a78a8, 0xff9a9a94 };
        for (int k = 0; k <= D::volume; ++k)
        {
            knobs.push_back (std::make_unique<DoorKnob> (paramFor (k), specs[(size_t) k], juce::Colour (colours[k])));
            setModTarget (*knobs.back(), ModTarget::knob (slot, k));
            addAndMakeVisible (*knobs.back());
            knobs.back()->setBounds (14 + 79 * k, 264, 79, 108);
        }
        static constexpr const char* tips[] { "a hill, a door, and one far echo.", "too many doors. The walls flutter.", "tiles and water. Everything rings.", "after closing time. There's still music somewhere." };
        for (int i = 0; i < D::numPlaces; ++i)
        {
            const auto& name = specs[D::place].rotaryNames[(size_t) i];
            add (paramFor (D::place), ModTarget::knob (slot, D::place), "Place " + juce::String (i + 1), name, "Place, " + name + ": " + tips[i], DialogButton::choice, i, { 14 + 73 * i, 390, 70, 42 }, i < D::numPlaces - 1);
        }
        add (*processor.apvts.getParameter (PedalProcessor::bypassParamId (slot)), ModTarget::onOff (slot), "Pedal", "On", "On: switches the whole pedal in and out.", DialogButton::onOff, 0, { 326, 390, 82, 42 });
        add (paramFor (D::leave), ModTarget::knob (slot, D::leave), "Leave", "Leave (hold)", "Leave: " + specs[D::leave].help, DialogButton::hold, 0, { 414, 390, 118, 42 });
        add (paramFor (D::turn), ModTarget::knob (slot, D::turn), "Turn", "Turn (hold)", "Turn: " + specs[D::turn].help, DialogButton::hold, 0, { 538, 390, 108, 42 });
        refresh (0.0f);
        startTimerHz (30);
    }

private:
    juce::RangedAudioParameter& paramFor (int k) const { return *processor.apvts.getParameter (PedalProcessor::knobParamId (slot, k)); }
    void add (juce::RangedAudioParameter& param, int target, const juce::String& name, const juce::String& words, const juce::String& tip, DialogButton::Kind kind, int index, juce::Rectangle<int> area, bool isExtra = false)
    {
        buttons.push_back (std::make_unique<DialogButton> (param, name, words, tip, kind, index));
        setModTarget (*buttons.back(), target, isExtra);
        addAndMakeVisible (*buttons.back());
        buttons.back()->setBounds (area);
    }
    float placeOf (int knob) const
    {
        const auto target = ModTarget::knob (slot, knob);
        if (auto* parent = findParentComponentOfClass<BoardComponent>()) return parent->getModulation().getMovedValue (target);
        return processor.getTargetParam (target)->getValue(); // (posing for its picture in the browser)
    }
    bool isHeld (int knob) const { const auto t = ModTarget::knob (slot, knob); return (processor.getTargetParam (t)->getValue() >= 0.5f) != processor.isFlipped (t); }
    bool isOn() const { const auto t = ModTarget::onOff (slot); return (processor.getTargetParam (t)->getValue() < 0.5f) != processor.isFlipped (t); }

    void say (const juce::String& words, float seconds)
    {
        picture.now.words = words;
        ++picture.now.wordsAt;
        wordsLeft = seconds;
    }

    void refresh (float seconds)
    {
        auto& s = picture.now;
        const bool on = isOn(), leaving = on && isHeld (D::leave), turning = on && isHeld (D::turn);
        const auto light = [this] (int i) { return processor.getPedalLight (slot, i); };
        s.on = on;
        s.place = rotaryIndex (placeOf (D::place), D::numPlaces);
        s.saves = juce::jlimit (0, 3, (int) (3.7f * placeOf (D::resaves)));
        s.tilt = placeOf (D::wrong);
        if (! on) // nobody's looking: always the same
        {
            s.lit = 1.0f, s.gone = s.sunk = 0.0f;
            seen.fill (0.0f);
            s.words = {}, s.wordsAt = 0, wordsLeft = 0.0f;
            for (auto& k : knobs) k->set (0.0f, 0.2f);
            if (std::exchange (wasOn, false) || seconds > 0.0f) picture.repaint();
            return;
        }
        wasOn = true;
        s.lit = isRunning ? light (D::flicker) : 1.0f;
        s.gone = juce::jlimit (0.0f, 1.0f, s.gone + (leaving ? 9.0f : -6.0f) * seconds);
        s.sunk += ((turning ? 1.0f : 0.0f) - s.sunk) * juce::jmin (1.0f, seconds * (turning ? 0.75f : 14.0f));
        if (s.sunk < 0.01f && ! turning) s.sunk = 0.0f;

        bool cameBack = false;
        for (size_t i = 0; i < seen.size(); ++i)
        {
            const auto open = isRunning ? light (D::memories + (int) i) : 0.0f;
            cameBack = cameBack || (seen[i] <= 0.0f && open > 0.0f);
            seen[i] = isRunning ? open : juce::jmax (0.0f, seen[i] - 3.0f * seconds);
        }
        const bool wasHeld = std::exchange (isHeldNow, leaving || turning);
        if (isHeldNow && ! wasHeld) say (leaving ? "nobody noticed" : "don't turn around", 60.0f);
        else if (! isHeldNow && wasHeld) wordsLeft = 0.0f;
        else if (cameBack && ! isHeldNow && wordsLeft <= 0.0f)
        {
            const auto ago = juce::roundToInt (light (D::ago));
            const juce::StringArray lines { "this was " + juce::String (ago) + " seconds ago", "do you remember this?", "you were here", "you played this " + juce::String (ago) + " seconds ago", "who is playing?", "you have been here before" };
            say (lines[chance.nextInt (lines.size())], 3.4f);
        }
        wordsLeft -= seconds;
        if (wordsLeft <= 0.0f && s.words.isNotEmpty() && ! isHeldNow) s.words = {};

        const auto loud = isRunning ? juce::jmin (1.0f, 5.0f * light (D::sounding)) : 0.0f;
        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i]->set (knobs[i]->open + (placeOf ((int) i) - knobs[i]->open) * (seconds > 0.0f ? 0.5f : 1.0f), 0.25f + 0.75f * loud);
        picture.repaint();
    }

    void timerCallback() override
    {
        const auto count = processor.getBlockCount();
        quietFor = std::exchange (lastCount, count) != count ? 0.0 : quietFor + 1.0 / 30.0;
        isRunning = quietFor < 0.4;
        if (getPeer() != nullptr && ! isShowing()) return; // behind another window
        refresh (1.0f / 30.0f);
    }

    PedalProcessor& processor;
    const int slot;
    const std::vector<KnobSpec>& specs;
    Snapshot picture;
    std::vector<std::unique_ptr<DoorKnob>> knobs;
    std::vector<std::unique_ptr<DialogButton>> buttons;
    std::array<float, reckoning::Memory::voices> seen {}; // how much there was of each memory
    juce::Random chance { 17 };
    uint32_t lastCount = 0;
    double quietFor = 1.0;
    bool isRunning = false, isHeldNow = false, wasOn = true;
    float wordsLeft = 0.0f;
};
} // namespace

std::unique_ptr<juce::Component> makeDeadReckoningFace (PedalProcessor& p, int slot) { return std::make_unique<DeadReckoningFace> (p, slot); }

void drawDeadReckoningBackdrop (juce::Graphics& g)
{
    const Rect all (0.0f, 0.0f, (float) deadReckoningWidth, (float) deadReckoningHeight);
    g.setColour (grey);
    g.fillRect (all);
    drawBevel (g, all.reduced (1.5f), false);
    drawBevel (g, pictureArea.toFloat().expanded (2.0f), true);
    g.setColour (juce::Colour (0xff808080));
    g.fillRect (Rect (14.0f, 379.0f, 632.0f, 1.0f));
    g.setColour (juce::Colours::white);
    g.fillRect (Rect (14.0f, 380.0f, 632.0f, 1.0f));
}
} // namespace pe
