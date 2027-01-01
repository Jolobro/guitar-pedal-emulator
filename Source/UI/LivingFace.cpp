#include "LivingFace.h"
#include "BoardComponent.h"
#include "PanelFonts.h"
#include "PluginProcessor.h"

namespace pe
{
namespace
{
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const Pt onAt (262.0f, 417.0f), holdAt (398.0f, 417.0f), onLed (222.0f, 417.0f), holdLed (438.0f, 417.0f);
const juce::Colour ledLit (0xffff5436), ledDark (0xff5b1a12);
constexpr double twinRate = 24000.0;
constexpr int knobHeight = 84, keyHeight = 28;

juce::Colour enamelAt (const LivingStyle& s, float y) { return s.enamelTop.interpolatedWith (s.enamelBottom, juce::jlimit (0.0f, 1.0f, y / (float) livingHeight)); }



} // namespace

juce::Font LivingStyle::font (float height) const { return panelFont (typeface, height, typefaceStyle); }

//==============================================================================
LivingScene::LivingScene (const LivingStyle& s, int height)
    : look (s), behind ([this] (juce::Graphics& g) { drawBehind (g); }), front ([this] (juce::Graphics& g) { drawInFront (g); drawFrame (g); }), moving (*this)
{
    setInterceptsMouseClicks (false, false); // dragging the picture drags the pedal
    setOpaque (true);                        // it fills its whole rectangle, so the panel under it needn't be drawn again every time
    addAndMakeVisible (behind);
    addAndMakeVisible (moving);
    addAndMakeVisible (front);
    setSize (livingSceneWidth, height);
}

void LivingScene::resized()
{
    for (auto* layer : { static_cast<juce::Component*> (&behind), static_cast<juce::Component*> (&moving), static_cast<juce::Component*> (&front) })
        layer->setBounds (getLocalBounds());
}

/** The pedal's name, and the picture's frame over the square corners of what's under it. */
void LivingScene::drawFrame (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    if (look.lettering != nullptr)
    {
        const auto name = juce::ImageCache::getFromMemory (look.lettering, look.letteringSize);
        const auto place = juce::AffineTransform::scale (0.25f).translated (look.letteringAt);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.setColour (look.nameShade); // a soft shadow: the same picture, many times, very thin
        const auto thin = look.nameShade.getFloatAlpha() / 14.0f;
        g.setColour (look.nameShade.withAlpha (thin));
        for (int ring = 1; ring <= 4; ++ring)
            for (int i = 0; i < 10; ++i)
            {
                const auto away = Pt().getPointOnCircumference (1.3f * (float) ring, juce::MathConstants<float>::twoPi * ((float) i + 0.5f * (float) ring) / 10.0f);
                g.drawImageTransformed (name, place.translated (away), true);
            }
        g.setColour (look.nameInk);
        g.drawImageTransformed (name, place, true);
    }
    g.setFont (look.font (12.0f));
    g.setColour (look.nameInk.withMultipliedAlpha (0.85f));
    g.drawText ("Jonah Audio", area.reduced (13.0f, 9.0f).removeFromTop (14.0f), juce::Justification::topRight);

    juce::Path frame, opening;
    opening.addRoundedRectangle (area, 8.0f);
    frame.setUsingNonZeroWinding (false);
    frame.addRectangle (area);
    frame.addPath (opening);
    g.setGradientFill (juce::ColourGradient (enamelAt (look, (float) livingSceneAt), 0.0f, 0.0f, enamelAt (look, (float) livingSceneAt + area.getHeight()), 0.0f, area.getBottom(), false));
    g.fillPath (frame);
    g.setColour (look.edge.darker (0.6f).withAlpha (0.6f));
    g.drawRoundedRectangle (area.reduced (0.7f), 7.6f, 1.4f);
}

//==============================================================================
/** A knob with a ring that shows how far it's turned, its name and its setting. */
struct LivingFace::Knob final : BoardSlider
{
    Knob (juce::RangedAudioParameter& param, const KnobSpec& spec, const LivingStyle& s, bool fromMiddle)
        : BoardSlider (spec.name), style (s), start (fromMiddle ? 0.5f : 0.0f), format (spec.format), attachment (param, *this)
    {
        setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
    }

    Pt middle() const { return { 0.5f * (float) getWidth(), 27.0f }; }
    void resized() override
    {
        BoardSlider::resized();
        getProperties().set ("modRing", juce::String (middle().x) + " " + juce::String (middle().y) + " " + juce::String (radius + 2.0f));
    }
    bool hitTest (int x, int y) override { return middle().getDistanceFrom ({ (float) x, (float) y }) < radius + 6.0f; }

    void paint (juce::Graphics& g) override
    {
        const auto turn = getRotaryParameters();
        const auto angleOf = [&] (float v) { return turn.startAngleRadians + v * (turn.endAngleRadians - turn.startAngleRadians); };
        const auto v = (float) getValue(), angle = angleOf (v);
        const auto at = middle();
        const auto arc = [&] (float from, float to, juce::Colour c)
        {
            juce::Path p;
            p.addCentredArc (at.x, at.y, radius, radius, 0.0f, angleOf (juce::jmin (from, to)), angleOf (juce::jmax (from, to)), true);
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (3.4f));
        };
        arc (0.0f, 1.0f, style.track);
        if (std::abs (v - start) > 0.004f)
            arc (start, v, style.arc);

        const auto round = [&] (float r, Pt middle, juce::Colour c) { g.setColour (c); g.fillEllipse (Rect (2.0f * r, 2.0f * r).withCentre (middle)); };
        const auto body = 0.76f * radius;
        round (body, at.translated (0.0f, 1.8f), juce::Colours::black.withAlpha (0.28f));
        round (body, at, isMouseOverOrDragging() ? style.knob.brighter (0.12f) : style.knob);
        round (0.74f * body, at, style.cap);
        juce::Path pointer;
        pointer.startNewSubPath (at.getPointOnCircumference (0.36f * radius, angle));
        pointer.lineTo (at.getPointOnCircumference (0.64f * radius, angle));
        g.setColour (style.pointer);
        g.strokePath (pointer, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setFont (style.font (style.nameSize));
        g.setColour (style.ink);
        g.drawText (getName(), Rect (0.0f, 52.0f, (float) getWidth(), 17.0f), juce::Justification::centred);
        g.setFont (style.font (style.settingSize));
        g.setColour (style.softInk);
        g.drawFittedText (format (v), Rect (0.0f, 68.0f, (float) getWidth(), 15.0f).toNearestInt(), juce::Justification::centred, 1, 0.8f);
    }

    static constexpr float radius = 23.0f;
    const LivingStyle& style;
    const float start;
    std::function<juce::String (float)> format;
    juce::SliderParameterAttachment attachment;
};

/** One position of a selector: a flat key that's dark while it's in. */
struct LivingFace::Key final : juce::Component, juce::SettableTooltipClient
{
    Key (juce::RangedAudioParameter& param, const KnobSpec& spec, const LivingStyle& s, int which)
        : juce::Component (spec.name + " " + juce::String (which + 1)), style (s), text (spec.rotaryNames[(size_t) which]), choice (which), count ((int) spec.rotaryNames.size()),
          attachment (param, [this] (float v) { if (const bool now = rotaryIndex (v, count) == choice; std::exchange (lit, now) != now) repaint(); })
    {
        setTooltip (spec.name + ", " + text + ": " + spec.help);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (! openedModMenu (*this, e))
            attachment.setValueAsCompleteGesture (rotaryValue (choice, count));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { repaint(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().withTrimmedBottom (2.0f);
        const bool down = lit || isMouseButtonDown();
        if (! down)
        {
            g.setColour (style.edge);
            g.fillRoundedRectangle (area.translated (0.0f, 2.0f), 5.0f);
        }
        const auto top = down ? area.translated (0.0f, 1.0f) : area;
        g.setColour (lit ? style.knob : style.key);
        g.fillRoundedRectangle (top, 5.0f);
        if (! lit && isMouseOver())
        {
            g.setColour (style.keyInk.withAlpha (0.4f));
            g.drawRoundedRectangle (top.reduced (0.6f), 4.6f, 1.2f);
        }
        g.setColour (lit ? style.pointer : style.keyInk);
        g.setFont (style.font (13.0f));
        g.drawText (text, top, juce::Justification::centred);
    }

    const LivingStyle& style;
    const juce::String text;
    const int choice, count;
    bool lit = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
LivingFace::LivingFace (PedalProcessor& p, int slotIndex, const juce::String& pedalId, const LivingStyle& s, Layout l, std::unique_ptr<LivingScene> picture)
    : processor (p), slot (slotIndex), info (getPedalTypes()[(size_t) findPedalType (pedalId)].info), style (s), layout (std::move (l)), scene (std::move (picture)),
      bypass (*p.apvts.getParameter (PedalProcessor::bypassParamId (slotIndex)), footswitch),
      holdAttachment (paramFor (layout.hold), [this] (float v) { holdSwitch.setToggleState (v >= 0.5f, juce::dontSendNotification); refreshLeds(); }),
      twin (getPedalTypes()[(size_t) findPedalType (pedalId)].create())
{
    setInterceptsMouseClicks (false, true); // empty panel = drag the pedal
    setSize (livingWidth, livingHeight);
    addAndMakeVisible (*scene);
    scene->setTopLeftPosition (livingSceneAt, livingSceneAt);

    const auto row = scene->getBottom() + 6;
    const auto width = (float) livingSceneWidth / (float) layout.knobs.size();
    for (size_t i = 0; i < layout.knobs.size(); ++i)
    {
        const auto k = layout.knobs[i];
        knobs.push_back (std::make_unique<Knob> (paramFor (k), info.knobs[(size_t) k], style, std::find (layout.fromMiddle.begin(), layout.fromMiddle.end(), k) != layout.fromMiddle.end()));
        setModTarget (*knobs.back(), ModTarget::knob (slot, k));
        addAndMakeVisible (*knobs.back());
        const auto left = juce::roundToInt ((float) livingSceneAt + width * (float) i), right = juce::roundToInt ((float) livingSceneAt + width * (float) (i + 1));
        knobs.back()->setBounds (left, row, right - left, knobHeight);
    }
    for (const auto& group : layout.keys)
    {
        auto x = group.x + group.captionWidth;
        for (int i = 0; i < (int) group.widths.size(); ++i)
        {
            keys.push_back (std::make_unique<Key> (paramFor (group.knob), info.knobs[(size_t) group.knob], style, i));
            setModTarget (*keys.back(), ModTarget::knob (slot, group.knob), i < (int) group.widths.size() - 1); // (one badge for the row, at its end)
            addAndMakeVisible (*keys.back());
            keys.back()->setBounds (x, row + knobHeight + 2, group.widths[(size_t) i], keyHeight);
            x += group.widths[(size_t) i] + 3;
        }
    }

    footswitch.setName ("Pedal");
    footswitch.setTooltip ("On: switches the whole pedal in and out.");
    footswitch.onStateChange = [this] { refreshLeds(); };
    setModTarget (footswitch, ModTarget::onOff (slot));
    addAndMakeVisible (footswitch);
    footswitch.setBounds (juce::Rectangle<int> (48, 48).withCentre (onAt.toInt()));

    const auto& held = info.knobs[(size_t) layout.hold];
    holdSwitch.setName (held.name);
    holdSwitch.setTooltip (held.name + ": " + held.help);
    holdSwitch.setClickingTogglesState (false);
    holdSwitch.onStateChange = [this]
    {
        if (const bool down = holdSwitch.isDown(); std::exchange (isHeld, down) != down)
            holdAttachment.setValueAsCompleteGesture (down ? 1.0f : 0.0f);
        refreshLeds();
    };
    holdAttachment.sendInitialUpdate();
    setModTarget (holdSwitch, ModTarget::knob (slot, layout.hold));
    addAndMakeVisible (holdSwitch);
    holdSwitch.setBounds (juce::Rectangle<int> (48, 48).withCentre (holdAt.toInt()));

    twin->prepare (twinRate, 1024, 2);
    for (int frame = juce::roundToInt (30.0 * layout.pose); --frame >= 0;)
    {
        advance (1.0 / 30.0);
        show (1.0 / 30.0);
    }
    startTimerHz (30);
}

LivingFace::~LivingFace() = default;

void LivingFace::paint (juce::Graphics& g)
{
    const auto led = [&g] (Pt at, bool on)
    {
        if (on)
        {
            juce::ColourGradient glow (ledLit.withAlpha (0.6f), at, ledLit.withAlpha (0.0f), at.translated (13.0f, 0.0f), true);
            g.setGradientFill (glow);
            g.fillEllipse (Rect (26.0f, 26.0f).withCentre (at));
        }
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillEllipse (Rect (12.5f, 12.5f).withCentre (at));
        g.setColour (on ? ledLit : ledDark);
        g.fillEllipse (Rect (9.0f, 9.0f).withCentre (at));
    };
    led (onLed, ! footswitch.getToggleState());
    led (holdLed, holdSwitch.getToggleState());

    g.setColour (style.ink);
    g.setFont (style.font (style.nameSize));
    for (const auto& group : layout.keys)
        g.drawText (info.knobs[(size_t) group.knob].name, group.x, scene->getBottom() + 6 + knobHeight + 2, group.captionWidth - 7, keyHeight - 2, juce::Justification::centredRight);
}

void LivingFace::refreshLeds()
{
    for (const auto at : { onLed, holdLed })
        repaint (Rect (30.0f, 30.0f).withCentre (at).toNearestInt());
}

juce::RangedAudioParameter& LivingFace::paramFor (int knob) const { return *processor.apvts.getParameter (PedalProcessor::knobParamId (slot, knob)); }

/** Where a control is, wherever an LFO has it. */
float LivingFace::placeOf (int knob) const
{
    const auto target = ModTarget::knob (slot, knob);
    if (auto* parent = findParentComponentOfClass<BoardComponent>())
        return parent->getModulation().getMovedValue (target);
    return processor.getTargetParam (target)->getValue(); // (posing for its picture in the browser)
}

bool LivingFace::isOn() const
{
    const auto target = ModTarget::onOff (slot);
    return (processor.getTargetParam (target)->getValue() < 0.5f) != processor.isFlipped (target);
}

/** Lets the twin play on: a note now and then on a guitar that isn't there. */
void LivingFace::advance (double seconds)
{
    KnobValues k {};
    for (int i = 0; i < (int) info.knobs.size(); ++i)
        k[(size_t) i] = placeOf (i);
    static constexpr std::array<float, 8> tune { 330.0f, 415.0f, 494.0f, 370.0f, 247.0f, 554.0f, 415.0f, 330.0f };
    madeUp.setSize (2, juce::jlimit (1, 24000, juce::roundToInt (seconds * twinRate)), false, false, true);
    for (int i = 0; i < madeUp.getNumSamples(); ++i)
    {
        sinceNote += 1.0 / twinRate;
        if (sinceNote > 1.15)
        {
            sinceNote = 0.0;
            note = (note + 1) % (int) tune.size();
        }
        const auto turn = juce::MathConstants<double>::twoPi * tune[(size_t) note] * sinceNote;
        const auto v = 0.34 * juce::jmin (1.0, 400.0 * sinceNote) * std::exp (-2.4 * sinceNote) * (std::sin (turn) + 0.5 * std::sin (2.0 * turn) + 0.3 * std::sin (3.0 * turn));
        madeUp.setSample (0, i, (float) v);
        madeUp.setSample (1, i, (float) v);
    }
    twin->process (juce::dsp::AudioBlock<float> (madeUp), k);
}

void LivingFace::show (double seconds)
{
    LivingScene::Moment now;
    now.on = isOn();
    now.isTwin = ! isRunning;
    now.seconds = seconds;
    now.knob = [this] (int k) { return placeOf (k); };
    if (! now.on)
        now.light = [] (int) { return 0.0f; };
    else if (isRunning)
        now.light = [this] (int i) { return processor.getPedalLight (slot, i); };
    else
        now.light = [this] (int i) { return twin->light (i); };
    scene->move (now);
    scene->repaint();
}

void LivingFace::timerCallback()
{
    const auto seconds = 1.0 / 30.0;
    const auto count = processor.getBlockCount();
    quietFor = std::exchange (lastCount, count) != count ? 0.0 : quietFor + seconds;
    isRunning = quietFor < 0.4;
    if (getPeer() != nullptr && ! isShowing())
        return; // behind another window
    if (! isRunning && isOn())
        advance (seconds);
    show (seconds);
}

//==============================================================================
void drawLivingBackdrop (juce::Graphics& g, const LivingStyle& s, const juce::String& holdName)
{
    const Rect body (0.0f, 0.0f, (float) livingWidth, (float) livingHeight);
    g.setGradientFill (juce::ColourGradient (s.enamelTop, 0.0f, 0.0f, s.enamelBottom, 0.0f, body.getBottom(), false));
    g.fillRect (body);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawRoundedRectangle (body.reduced (2.4f), 12.5f, 1.4f);
    g.setColour (s.edge);
    g.drawRoundedRectangle (body.reduced (1.0f), 14.0f, 1.4f);
    g.setColour (s.ink);
    g.setFont (s.font (16.5f));
    g.drawText ("On", Rect (150.0f, onAt.y - 9.0f, 60.0f, 18.0f), juce::Justification::centredRight);
    g.drawText (holdName + " (hold)", Rect (452.0f, holdAt.y - 9.0f, 180.0f, 18.0f), juce::Justification::centredLeft);
}
} // namespace pe
