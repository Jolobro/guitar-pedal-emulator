#include "SkywaveFace.h"
#include "BoardComponent.h"
#include "PanelFonts.h"
#include "PanelPicture.h"
#include "PedalComponent.h"
#include "PluginProcessor.h"
#include "Pedals/Skywave.h"

namespace pe
{
namespace
{
using S = Skywave;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

// the listening page's colours
const juce::Colour deep (0xff0a2630), glass (0xff17323a), ink (0xff10343b), pale (0xffe8f5ef), track (0xff8fb0a6), red (0xffff5b3a), hot (0xffe8a08d),
                   enamelTop (0xffe6f2eb), enamelBottom (0xffcfe2d9), keyShade (0xff9fbdb2), lampLight (0xffffd79a);

const Rect skyArea (12.0f, 12.0f, 636.0f, 177.0f), dialArea (12.0f, 197.0f, 636.0f, 44.0f);
constexpr float ground = 160.0f; // where the land begins
const Pt mastTop (12.0f + 0.80f * 636.0f, 78.0f);

juce::Font lettering (float height) { return panelFont ("Futura", height, juce::Font::plain); }

/** The bare enclosure's colour at a height. */
juce::Colour enamelAt (float y) { return enamelTop.interpolatedWith (enamelBottom, juce::jlimit (0.0f, 1.0f, y / (float) skywaveHeight)); }

//==============================================================================
/** The land under the sky, with everything that's written on the picture. */
void drawLand (juce::Graphics& g)
{
    const auto left = skyArea.getX(), right = skyArea.getRight(), bottom = skyArea.getBottom();
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (skyArea.toNearestInt());
        const auto hill = [&] (juce::Colour c, auto&& heightAt)
        {
            juce::Path p;
            p.startNewSubPath (left, bottom);
            for (float x = 0.0f; x <= skyArea.getWidth() + 4.0f; x += 4.0f)
                p.lineTo (left + x, ground - heightAt (x));
            p.lineTo (right, bottom);
            p.closeSubPath();
            g.setColour (c);
            g.fillPath (p);
        };
        const auto rolling = [] (float h, float length, float start) { return [=] (float x) { return h * (0.55f + 0.45f * std::sin (x / length + start)) + 0.3f * h * std::sin (2.7f * x / length + 3.0f * start); }; };
        hill (juce::Colour (0xff2a6660), rolling (27.0f, 118.0f, 1.2f));
        hill (juce::Colour (0xff124047), rolling (15.0f, 92.0f, 4.1f));
        hill (deep, [] (float x) { return 5.0f * std::sin (x / 150.0f + 0.4f) - 5.0f; });
    }

    // the mast, and the house where somebody is listening
    const auto base = ground + 6.0f;
    juce::Path mast, struts;
    mast.addLineSegment ({ { mastTop.x - 11.5f, base }, { mastTop.x - 1.4f, mastTop.y } }, 1.6f);
    mast.addLineSegment ({ { mastTop.x + 11.5f, base }, { mastTop.x + 1.4f, mastTop.y } }, 1.6f);
    for (int i = 0; i < 8; ++i)
    {
        const auto at = [&] (int k) { const auto u = (float) k / 8.0f; return std::pair { base + (mastTop.y - base) * u, 11.5f - 10.1f * u }; };
        const auto [y1, w1] = at (i);
        const auto [y2, w2] = at (i + 1);
        struts.addLineSegment ({ { mastTop.x - w1, y1 }, { mastTop.x + w2, y2 } }, 0.8f);
        struts.addLineSegment ({ { mastTop.x + w1, y1 }, { mastTop.x - w2, y2 } }, 0.8f);
        struts.addLineSegment ({ { mastTop.x - w2, y2 }, { mastTop.x + w2, y2 } }, 0.8f);
    }
    g.setColour (deep);
    g.fillPath (mast);
    g.fillPath (struts);

    const Pt house (left + 0.21f * skyArea.getWidth(), ground + 5.0f);
    juce::Path roof;
    roof.addTriangle (house.x - 15.0f, house.y - 11.0f, house.x, house.y - 21.0f, house.x + 15.0f, house.y - 11.0f);
    g.fillPath (roof);
    g.fillRect (Rect (house.x - 12.0f, house.y - 12.0f, 24.0f, 14.0f));
    g.drawLine (house.x + 8.0f, house.y - 15.0f, house.x + 8.0f, house.y - 31.0f, 1.0f);
    g.drawLine (house.x + 4.0f, house.y - 27.0f, house.x + 12.0f, house.y - 27.0f, 1.0f);
    g.setColour (lampLight);
    g.fillRect (Rect (house.x - 3.0f, house.y - 8.0f, 6.0f, 5.5f));

    g.setFont (lettering (12.0f));
    g.setColour (pale);
    const auto line = Rect (left + 12.0f, bottom - 18.0f, skyArea.getWidth() - 24.0f, 14.0f);
    g.drawText ("low notes", line, juce::Justification::centredLeft);
    g.drawText ("the dark gaps are notes being canceled", line, juce::Justification::centred);
    g.drawText ("high notes", line, juce::Justification::centredRight);

    juce::GlyphArrangement name;
    name.addLineOfText (lettering (35.0f), "Skywave", left + 14.0f, skyArea.getY() + 36.0f);
    juce::Path letters;
    name.createPath (letters);
    juce::DropShadow (deep.withAlpha (0.8f), 9, {}).drawForPath (g, letters);
    g.setColour (juce::Colour (0xfff3fbf6));
    g.fillPath (letters);
    g.setFont (lettering (11.5f));
    g.setColour (pale.withAlpha (0.8f));
    g.drawText ("Jonah Audio", Rect (left, skyArea.getY() + 9.0f, skyArea.getWidth() - 13.0f, 14.0f), juce::Justification::centredRight);

    // the window's frame, over the lights' square corners
    juce::Path frame, opening;
    opening.addRoundedRectangle (skyArea, 8.0f);
    frame.setUsingNonZeroWinding (false);
    frame.addRectangle (skyArea.expanded (1.0f));
    frame.addPath (opening);
    g.setGradientFill (juce::ColourGradient (enamelAt (skyArea.getY()), 0.0f, skyArea.getY(), enamelAt (bottom), 0.0f, bottom, false));
    g.fillPath (frame);
    g.setColour (deep.withAlpha (0.55f));
    g.strokePath (opening, juce::PathStrokeType (1.6f));
}

//==============================================================================
/** The sky: northern lights as tall and as bright as each note is loud, and the bulb on the mast. */
class Sky final : public juce::Component
{
public:
    Sky()
    {
        setInterceptsMouseClicks (false, false); // dragging the sky drags the pedal
        addAndMakeVisible (land);
        addAndMakeVisible (beacon);
        for (int i = 0; i < bands; ++i)
            hertz[(size_t) i] = 70.0f * std::pow (100.0f, (float) i / (float) (bands - 1)); // 70 Hz to 7 kHz
        const auto ramp = [] (std::array<Light, rampSize>& to, std::initializer_list<std::pair<float, juce::uint32>> stops)
        {
            juce::ColourGradient gradient;
            for (const auto& [place, colour] : stops)
                gradient.addColour (place, juce::Colour (colour));
            for (int i = 0; i < rampSize; ++i)
            {
                const auto c = gradient.getColourAtPosition ((double) i / (rampSize - 1));
                to[(size_t) i] = { c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue(), c.getFloatAlpha() };
            }
        };
        ramp (leftRamp, { { 0.0f, 0x007fb8ff }, { 0.35f, 0x558fd6f0 }, { 0.8f, 0xcc8ff0cd }, { 0.96f, 0xffe9fff4 }, { 1.0f, 0x00e9fff4 } });
        ramp (rightRamp, { { 0.0f, 0x00ff9a8a }, { 0.4f, 0x44ff9a8a }, { 0.85f, 0xaaffc1a8 }, { 0.97f, 0xccfff0e4 }, { 1.0f, 0x00fff0e4 } });
    }

    struct Scene
    {
        S::Look left, right;
        float feedback = 0.0f, mix = 1.0f, strength = 0.8f;
        int sets = 1;
        bool on = true, twoBulbs = false;
    };

    void show (const Scene& s, double seconds)
    {
        juce::Image::BitmapData pixels (lights, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < lights.getHeight(); ++y)
            std::fill_n (reinterpret_cast<juce::PixelARGB*> (pixels.getLinePointer (y)), lights.getWidth(), juce::PixelARGB (0, 0, 0, 0));
        std::array<float, bands> loud {};
        const auto hear = [&] (const S::Look& look)
        {
            for (size_t i = 0; i < loud.size(); ++i)
                loud[i] = s.on ? S::response (hertz[i], look, s.feedback, s.sets, s.mix) : 0.8f;
        };
        const auto drift = (float) seconds;
        if (s.on && s.twoBulbs)
        {
            hear (s.right);
            curtain (pixels, loud, rightRamp, lowest - 11.0f, 2.1f + 0.11f * drift, 0.75f * s.strength, drift);
        }
        hear (s.left);
        curtain (pixels, loud, leftRamp, lowest, 0.13f * drift, s.strength, drift);
        beacon.heat = s.on ? s.left.heat : 0.0f;
        repaint();
    }

    void resized() override
    {
        land.setBounds (getLocalBounds());
        beacon.setBounds (juce::Rectangle<int> (120, 120).withCentre ((mastTop - skyArea.getPosition()).toInt()));
    }

    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImageTransformed (lights, juce::AffineTransform::scale (grain, 1.0f));
    }

private:
    struct Light { float r, g, b, a; };
    static constexpr int rampSize = 256, bands = 159;
    static constexpr float grain = 2.0f;    // the lights are soft: every second pixel across is enough
    static constexpr float lowest = 143.0f; // where the curtain hangs down to

    void curtain (juce::Image::BitmapData& pixels, const std::array<float, bands>& loud, const std::array<Light, rampSize>& ramp, float y, float lift, float strength, float drift) const
    {
        for (int x = 0; x < lights.getWidth(); ++x)
        {
            const auto at = (float) x / (float) (lights.getWidth() - 1) * (float) (bands - 1);
            const auto i = juce::jmin (bands - 2, (int) at);
            const auto m = juce::jmin (1.7f, loud[(size_t) i] + (at - (float) i) * (loud[(size_t) i + 1] - loud[(size_t) i]));
            const auto brightness = juce::jlimit (0.0f, 1.0f, 1.05f * (m - 0.06f)) * strength;
            if (brightness < 0.004f)
                continue;
            const auto ray = std::floor (at);
            const auto shimmer = 0.9f + 0.1f * std::sin (1.7f * ray + 0.9f * drift) * std::sin (0.23f * ray - 0.5f * drift);
            const auto height = 185.0f * (0.12f + 0.5f * std::pow (m / 1.3f, 0.8f)) * shimmer;
            const auto foot = y + 6.0f * std::sin (7.0f * at / (float) bands + lift), head = foot - height;
            for (int py = juce::jmax (0, (int) std::ceil (head)); py < juce::jmin (lights.getHeight(), (int) std::ceil (foot)); ++py)
            {
                const auto& c = ramp[(size_t) juce::jlimit (0, rampSize - 1, (int) (((float) py - head) / height * (float) rampSize))];
                const auto a = c.a * brightness;
                auto& p = *reinterpret_cast<juce::PixelARGB*> (pixels.getPixelPointer (x, py));
                const auto over = [a] (juce::uint8 under, float value) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (255.0f * value * a + (float) under * (1.0f - a))); };
                p.setARGB (over (p.getAlpha(), 1.0f), over (p.getRed(), c.r), over (p.getGreen(), c.g), over (p.getBlue(), c.b));
            }
        }
    }

    struct Beacon final : juce::Component
    {
        Beacon() { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override
        {
            const auto middle = getLocalBounds().toFloat().getCentre();
            const auto r = 8.0f + 52.0f * std::pow (heat, 2.4f);
            juce::ColourGradient glow (juce::Colour (0xfffff6df), middle, lampLight.withAlpha (0.0f), middle.translated (r, 0.0f), true);
            glow.addColour (0.12, juce::Colour (0xccffdca0));
            glow.addColour (0.45, juce::Colour (0x44ffb46a));
            g.setGradientFill (glow);
            g.fillEllipse (Rect (2.0f * r, 2.0f * r).withCentre (middle));
            g.setColour (heat > 0.3f ? juce::Colour (0xfffff6df) : juce::Colour (0xffc98d5a));
            g.fillEllipse (Rect (5.0f, 5.0f).withCentre (middle));
        }
        float heat = 0.0f;
    };

    std::array<float, bands> hertz {};
    std::array<Light, rampSize> leftRamp {}, rightRamp {};
    juce::Image lights { juce::Image::ARGB, (int) (skyArea.getWidth() / grain), (int) skyArea.getHeight(), true };
    PanelPicture land { [] (juce::Graphics& g) { g.addTransform (juce::AffineTransform::translation (-skyArea.getX(), -skyArea.getY())); drawLand (g); } };
    Beacon beacon;
};

//==============================================================================
/** A knob with a ring that shows how far it's turned, its name and its setting. */
struct FaceKnob final : BoardSlider
{
    FaceKnob (juce::RangedAudioParameter& param, const KnobSpec& spec, bool isLarge, float hotFrom, bool fromMiddle)
        : BoardSlider (spec.name), radius (isLarge ? 24.0f : 19.0f), hotAt (hotFrom), start (fromMiddle ? 0.5f : 0.0f), format (spec.format), attachment (param, *this)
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
        arc (0.0f, 1.0f, track);
        if (hotAt < 1.0f)
            arc (hotAt, 1.0f, hot);
        if (std::abs (v - start) > 0.004f)
            arc (start, v, red);

        const auto cap = radius * 0.76f;
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillEllipse (Rect (2.0f * cap, 2.0f * cap).withCentre (at.translated (0.0f, 1.8f)));
        g.setColour (isMouseOverOrDragging() ? glass.brighter (0.12f) : glass);
        g.fillEllipse (Rect (2.0f * cap, 2.0f * cap).withCentre (at));
        g.setColour (juce::Colour (0xff23474f));
        g.fillEllipse (Rect (1.48f * cap, 1.48f * cap).withCentre (at));
        juce::Path pointer;
        pointer.startNewSubPath (at.getPointOnCircumference (0.36f * radius, angle));
        pointer.lineTo (at.getPointOnCircumference (0.64f * radius, angle));
        g.setColour (juce::Colours::white);
        g.strokePath (pointer, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        g.setFont (lettering (14.5f));
        g.setColour (ink);
        g.drawText (getName(), Rect (0.0f, 53.0f, (float) getWidth(), 16.0f), juce::Justification::centred);
        g.setFont (lettering (12.5f));
        g.setColour (juce::Colour (0xff2d5a61));
        g.drawText (format (v), Rect (0.0f, 68.0f, (float) getWidth(), 14.0f), juce::Justification::centred);
    }

    static constexpr int height = 84;
    const float radius, hotAt, start;
    std::function<juce::String (float)> format;
    juce::SliderParameterAttachment attachment;
};

/** The tuning dial: a needle over a scale behind glass, lit from behind by the bulb. */
struct Dial final : BoardSlider
{
    Dial (juce::RangedAudioParameter& param, const KnobSpec& spec) : BoardSlider (spec.name), format (spec.format), attachment (param, *this)
    {
        setSliderStyle (juce::Slider::LinearHorizontal);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
    }

    void setHeat (float h)
    {
        if (std::abs (h - heat) < 0.004f)
            return;
        heat = h;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        juce::Path shape;
        shape.addRoundedRectangle (area, 8.0f);
        const auto shine = 0.10f + 0.90f * std::pow (heat, 2.2f);
        const auto lit = [shine] (juce::uint32 dark, juce::uint32 bright) { return juce::Colour (dark).interpolatedWith (juce::Colour (bright), shine); };
        juce::ColourGradient light (lit (0xff2b2723, 0xfff6c98a), { area.getCentreX(), area.getBottom() + 8.0f }, lit (0xff1a2a2f, 0xff7d4226), { area.getCentreX() + 0.56f * area.getWidth(), area.getBottom() + 8.0f }, true);
        light.addColour (0.42, lit (0xff232a2a, 0xffd98a48));
        g.setGradientFill (light);
        g.fillPath (shape);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.strokePath (shape, juce::PathStrokeType (1.8f));

        const juce::Colour print (0xfffff3dc);
        for (int i = 0; i <= 40; ++i)
        {
            const auto x = getPositionOfValue ((double) i / 40.0);
            const bool tall = i % 5 == 0;
            g.setColour (print.withAlpha (tall ? 0.95f : 0.55f));
            g.fillRect (Rect (i == 20 ? 2.4f : 1.2f, tall ? 17.0f : 10.0f).withCentre ({ x, 31.0f - (tall ? 1.0f : -2.5f) }));
        }
        g.setFont (lettering (13.5f));
        for (auto [colour, down] : { std::pair { deep.withAlpha (0.75f), 1.0f }, { print, 0.0f } })
        {
            g.setColour (colour);
            const auto line = area.reduced (13.0f, 0.0f).withTop (4.0f + down).withHeight (15.0f);
            g.drawText (getName(), line, juce::Justification::centredLeft);
            g.drawText (format ((float) getValue()), line, juce::Justification::centredRight);
        }
        g.setColour (red);
        g.fillRoundedRectangle (Rect (3.0f, area.getHeight() - 6.0f).withCentre ({ getPositionOfValue (getValue()), area.getCentreY() }), 1.5f);
    }

    float heat = 0.0f;
    std::function<juce::String (float)> format;
    juce::SliderParameterAttachment attachment;
};

//==============================================================================
/** One position of a selector: a flat key that's dark while it's in. */
struct Key final : juce::Component, juce::SettableTooltipClient
{
    Key (juce::RangedAudioParameter& param, const juce::String& name, juce::String words, const juce::String& tip, int which, int howMany)
        : juce::Component (name), text (std::move (words)), choice (which), count (howMany),
          attachment (param, [this] (float v) { if (const bool now = rotaryIndex (v, count) == choice; std::exchange (lit, now) != now) repaint(); })
    {
        setTooltip (tip);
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
            g.setColour (keyShade);
            g.fillRoundedRectangle (area.translated (0.0f, 2.0f), 5.0f);
        }
        const auto top = down ? area.translated (0.0f, 1.0f) : area;
        g.setColour (lit ? ink : juce::Colour (0xfff6fbf8).withMultipliedBrightness (isMouseOver() ? 1.0f : 0.97f));
        g.fillRoundedRectangle (top, 5.0f);
        if (! lit && isMouseOver())
        {
            g.setColour (ink.withAlpha (0.35f));
            g.drawRoundedRectangle (top.reduced (0.6f), 4.6f, 1.2f);
        }
        g.setColour (lit ? juce::Colours::white : ink);
        auto words = top;
        if (! icon.isEmpty())
        {
            const auto where = words.removeFromTop (18.0f).withTrimmedTop (5.0f);
            g.strokePath (icon, juce::PathStrokeType (1.7f), juce::AffineTransform::translation (where.getCentreX() - 22.0f, where.getY() - 1.0f));
        }
        g.setFont (lettering (12.5f));
        g.drawText (text, words.withSizeKeepingCentre (words.getWidth(), 13.0f), juce::Justification::centred);
    }

    const juce::String text;
    juce::Path icon; // 44 x 16
    const int choice, count;
    bool lit = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
class SkywaveFace final : public juce::Component, private juce::Timer
{
public:
    SkywaveFace (PedalProcessor& p, int slotIndex)
        : processor (p), slot (slotIndex), specs (getPedalTypes()[(size_t) findPedalType ("skywave")].info.knobs),
          bypass (*p.apvts.getParameter (PedalProcessor::bypassParamId (slotIndex)), footswitch),
          surgeAttachment (paramFor (S::surge), [this] (float v) { surgeSwitch.setToggleState (v >= 0.5f, juce::dontSendNotification); refreshLeds(); })
    {
        setInterceptsMouseClicks (false, true); // empty panel = drag the pedal
        setSize (skywaveWidth, skywaveHeight);
        addAndMakeVisible (sky);
        sky.setBounds (skyArea.toNearestInt());

        dial = std::make_unique<Dial> (paramFor (S::tuning), specs[S::tuning]);
        setModTarget (*dial, ModTarget::knob (slot, S::tuning));
        addAndMakeVisible (*dial);
        dial->setBounds (dialArea.toNearestInt());

        int x = 12;
        for (const int k : { (int) S::speed, (int) S::depth, (int) S::mix, (int) S::volume, (int) S::bend, (int) S::howl, (int) S::tear, (int) S::noise, (int) S::fuzz, (int) S::spread })
        {
            const bool large = k <= S::volume;
            knobs.push_back (std::make_unique<FaceKnob> (paramFor (k), specs[(size_t) k], large, k == S::speed ? S::topSpeedAt : 1.0f, k == S::bend));
            setModTarget (*knobs.back(), ModTarget::knob (slot, k));
            addAndMakeVisible (*knobs.back());
            const auto width = large ? 72 : 58;
            knobs.back()->setBounds (x, 247, width, FaceKnob::height);
            x += width;
        }

        static constexpr const char* moveTips[] { "the original pulse: up fast, down slow.", "dark until you play. A firm pick or strum lights the bulb, then it dies away at the rate set by Speed. Light touches leave it alone.",
                                                  "hard on, hard off.", "sends the message beside it. Speed sets how fast.", "a bad contact: flickers, gaps and flares, never the same twice." };
        static constexpr const char* moveIcons[] { "M0 13C5 13 6 2 11 2S18 13 24 13 29 2 34 2 41 13 44 13", "M0 14H4V2C7 11 12 13 20 14V2C24 11 30 13 44 14", "M0 13H6V3H17V13H28V3H39V13H44",
                                                   "M1 8H4M9 8H12M17 8H20M25 8H33M38 8H44", "M0 8C3 2 6 2 8 8V14H12V5H14V14H19V3H21V14H24C28 2 33 2 36 8S41 14 44 10" };
        for (int i = 0; i < S::numMoves; ++i)
        {
            const auto& name = specs[S::bulb].rotaryNames[(size_t) i];
            addChoice (S::bulb, i, S::numMoves, name, "Bulb, " + name + ": " + moveTips[i], { 12 + 60 * i, 338, 57, 38 }).icon = juce::DrawableComposite::parseSVGPath (moveIcons[i]);
        }
        for (int i = 0; i < (int) S::stageCounts.size(); ++i)
        {
            const auto& name = specs[S::stages].rotaryNames[(size_t) i];
            addChoice (S::stages, i, (int) S::stageCounts.size(), name, "Stages, " + name + ": " + specs[S::stages].help, { 328 + 37 * i, 338, 34, 38 });
        }

        const auto tip = juce::String ("Message: what the bulb sends in Morse code. Letters, numbers and spaces work; anything else is skipped.");
        editor.setName ("Message");
        editor.setTooltip (tip);
        editor.setFont (lettering (16.0f));
        juce::String keys;
        for (juce::juce_wchar c = 32; c < 127; ++c)
            keys << juce::String::charToString (c);
        editor.setInputRestrictions (S::messageLength, keys);
        editor.setJustification (juce::Justification::centred);
        editor.setSelectAllWhenFocused (true);
        editor.setColour (juce::TextEditor::backgroundColourId, juce::Colours::white);
        editor.setColour (juce::TextEditor::textColourId, ink);
        editor.setColour (juce::TextEditor::highlightColourId, track.withAlpha (0.6f));
        editor.setColour (juce::TextEditor::highlightedTextColourId, ink);
        editor.setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff7fa79c));
        editor.setColour (juce::TextEditor::focusedOutlineColourId, red);
        editor.setColour (juce::CaretComponent::caretColourId, ink);
        editor.onTextChange = [this] { send (editor.getText()); };
        editor.onReturnKey = editor.onEscapeKey = [this] { editor.giveAwayKeyboardFocus(); }; // the keys are Logic's again
        editor.onFocusLost = [this] { readMessage(); };
        addAndMakeVisible (editor);
        editor.setBounds (486, 352, 162, 24);
        for (int part = 0; part < S::messageParts; ++part)
            messageAttachments.push_back (std::make_unique<juce::ParameterAttachment> (paramFor (S::message + part), [this] (float) { readMessage(); }));
        readMessage();

        footswitch.setName ("Pedal");
        footswitch.setTooltip ("On: switches the whole pedal in and out.");
        footswitch.onStateChange = [this] { refreshLeds(); };
        setModTarget (footswitch, ModTarget::onOff (slot));
        addAndMakeVisible (footswitch);
        footswitch.setBounds (juce::Rectangle<int> (48, 48).withCentre ({ 262, 414 }));

        surgeSwitch.setName ("Surge");
        surgeSwitch.setTooltip ("Surge: " + specs[S::surge].help);
        surgeSwitch.setClickingTogglesState (false);
        surgeSwitch.onStateChange = [this]
        {
            if (const bool down = surgeSwitch.isDown(); std::exchange (surgeHeld, down) != down)
                surgeAttachment.setValueAsCompleteGesture (down ? 1.0f : 0.0f);
            refreshLeds();
        };
        surgeAttachment.sendInitialUpdate();
        setModTarget (surgeSwitch, ModTarget::knob (slot, S::surge));
        addAndMakeVisible (surgeSwitch);
        surgeSwitch.setBounds (juce::Rectangle<int> (48, 48).withCentre ({ 398, 414 }));

        twin.prepare (twinRate, 1024, 2);
        advance (0.34); // to where the light is on its way up
        refresh();
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        const auto led = [&g] (Pt at, bool on)
        {
            if (on)
            {
                juce::ColourGradient glow (red.withAlpha (0.6f), at, red.withAlpha (0.0f), at.translated (13.0f, 0.0f), true);
                g.setGradientFill (glow);
                g.fillEllipse (Rect (26.0f, 26.0f).withCentre (at));
            }
            g.setColour (on ? red : juce::Colour (0xff7a2c20));
            g.fillEllipse (Rect (9.0f, 9.0f).withCentre (at));
        };
        led (onLed, ! footswitch.getToggleState());
        led (surgeLed, surgeSwitch.getToggleState());
    }

private:
    juce::RangedAudioParameter& paramFor (int knob) const { return *processor.apvts.getParameter (PedalProcessor::knobParamId (slot, knob)); }

    Key& addChoice (int knob, int which, int howMany, const juce::String& words, const juce::String& tip, juce::Rectangle<int> area)
    {
        choices.push_back (std::make_unique<Key> (paramFor (knob), specs[(size_t) knob].name + " " + juce::String (which + 1), words, tip, which, howMany));
        auto& key = *choices.back();
        setModTarget (key, ModTarget::knob (slot, knob), which < howMany - 1); // (one badge for the row, at its end)
        addAndMakeVisible (key);
        key.setBounds (area);
        return key;
    }

    void refreshLeds()
    {
        for (const auto at : { onLed, surgeLed })
            repaint (Rect (30.0f, 30.0f).withCentre (at).toNearestInt());
    }

    // ---- the message
    KnobValues standing() const
    {
        KnobValues k {};
        for (int i = 0; i < S::numKnobs; ++i)
            k[(size_t) i] = paramFor (i).getValue();
        return k;
    }

    static void turn (juce::RangedAudioParameter& param, float to)
    {
        if (juce::exactlyEqual (param.getValue(), to))
            return;
        param.beginChangeGesture();
        param.setValueNotifyingHost (to);
        param.endChangeGesture();
    }

    void send (const juce::String& text)
    {
        const auto k = S::withMessage ({}, text);
        for (int part = S::message; part < S::noise; ++part)
            turn (paramFor (part), k[(size_t) part]);
    }

    void readMessage()
    {
        if (const auto text = S::messageIn (standing()); ! editor.hasKeyboardFocus (true) && editor.getText() != text)
            editor.setText (text, false);
    }

    // ---- the picture
    /** Where a control is, wherever an LFO has it. */
    float placeOf (int knob) const
    {
        const auto target = ModTarget::knob (slot, knob);
        if (auto* parent = findParentComponentOfClass<BoardComponent>())
            return parent->getModulation().getMovedValue (target);
        return processor.getTargetParam (target)->getValue(); // (posing for its picture in the browser)
    }
    bool isOn() const
    {
        const auto target = ModTarget::onOff (slot);
        return (processor.getTargetParam (target)->getValue() < 0.5f) != processor.isFlipped (target);
    }

    /** While Logic isn't running the plugin, the bulb goes on by itself here, so that it can still be set by eye. */
    void advance (double seconds)
    {
        KnobValues k {};
        for (int i = 0; i < S::numKnobs; ++i)
            k[(size_t) i] = placeOf (i);
        juce::AudioBuffer<float> silence (2, juce::jlimit (1, 24000, juce::roundToInt (seconds * twinRate)));
        silence.clear();
        if (rotaryIndex (k[S::bulb], S::numMoves) == S::strum && std::fmod (clock, 1.5) < seconds) // a strum now and then
            for (int i = 0; i < juce::jmin (200, silence.getNumSamples()); ++i)
                for (int ch = 0; ch < 2; ++ch)
                    silence.setSample (ch, i, 0.5f);
        twin.process (juce::dsp::AudioBlock<float> (silence), k);
    }

    void refresh()
    {
        const auto look = [this] (int first) { return isRunning ? S::lookFrom ([this] (int i) { return processor.getPedalLight (slot, i); }, first) : S::lookFrom ([this] (int i) { return twin.light (i); }, first); };
        Sky::Scene scene;
        scene.on = isOn();
        scene.left = look (S::leftLook);
        scene.right = look (S::rightLook);
        scene.feedback = isRunning ? processor.getPedalLight (slot, S::howling) : twin.light (S::howling);
        scene.mix = placeOf (S::mix);
        scene.sets = S::stageCounts[(size_t) rotaryIndex (placeOf (S::stages), (int) S::stageCounts.size())];
        scene.twoBulbs = placeOf (S::spread) > 0.02f;
        const auto playing = isRunning ? juce::jmin (1.0f, 6.0f * processor.getPedalLight (slot, S::sounding)) : 0.6f;
        level += 0.3f * (playing - level);
        scene.strength = 0.5f + 0.5f * level;
        if (isRunning && scene.on && scene.left.corners[0] <= 0.0f)
            return; // it was only just switched on
        sky.show (scene, clock);
        dial->setHeat (scene.on ? scene.left.heat : 0.0f);

        editor.setAlpha (rotaryIndex (placeOf (S::bulb), S::numMoves) == S::morse ? 1.0f : 0.55f);
    }

    void timerCallback() override
    {
        const auto seconds = 1.0 / 30.0;
        clock += seconds;
        const auto count = processor.getBlockCount();
        quietFor = std::exchange (lastCount, count) != count ? 0.0 : quietFor + seconds;
        isRunning = quietFor < 0.4;
        if (getPeer() != nullptr && ! isShowing())
            return; // behind another window
        if (! isRunning)
            advance (seconds);
        refresh();
    }

    static inline const Pt onLed { 222.0f, 414.0f }, surgeLed { 438.0f, 414.0f };
    static constexpr double twinRate = 24000.0;

    PedalProcessor& processor;
    const int slot;
    const std::vector<KnobSpec>& specs;
    Sky sky;
    std::unique_ptr<Dial> dial;
    std::vector<std::unique_ptr<FaceKnob>> knobs;
    std::vector<std::unique_ptr<Key>> choices;
    juce::TextEditor editor;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> messageAttachments;
    Footswitch footswitch, surgeSwitch;
    juce::ButtonParameterAttachment bypass;
    juce::ParameterAttachment surgeAttachment;
    bool surgeHeld = false;

    Skywave twin;
    uint32_t lastCount = 0;
    double clock = 0.0, quietFor = 1.0;
    bool isRunning = false;
    float level = 0.6f;
};
} // namespace

std::unique_ptr<juce::Component> makeSkywaveFace (PedalProcessor& p, int slot) { return std::make_unique<SkywaveFace> (p, slot); }

void drawSkywaveBackdrop (juce::Graphics& g)
{
    const Rect body (0.0f, 0.0f, (float) skywaveWidth, (float) skywaveHeight);
    g.setGradientFill (juce::ColourGradient (enamelTop, 0.0f, 0.0f, enamelBottom, 0.0f, body.getBottom(), false));
    g.fillRect (body);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawRoundedRectangle (body.reduced (2.4f), 12.5f, 1.4f);
    g.setColour (keyShade);
    g.drawRoundedRectangle (body.reduced (1.0f), 14.0f, 1.4f);

    // the sky before the lights
    juce::ColourGradient night (juce::Colour (0xff09252e), 0.0f, skyArea.getY(), juce::Colour (0xfff0b196), 0.0f, ground, false);
    night.addColour (0.55, juce::Colour (0xff12434a));
    night.addColour (0.84, juce::Colour (0xff3f7f78));
    g.setGradientFill (night);
    g.fillRect (skyArea.withBottom (ground));
    juce::Random random (3);
    for (int i = 0; i < 120; ++i)
    {
        g.setColour (juce::Colours::white.withAlpha (0.15f + 0.6f * random.nextFloat()));
        const auto size = random.nextFloat() < 0.1f ? 1.5f : 0.9f;
        const auto x = skyArea.getX() + random.nextFloat() * skyArea.getWidth(), y = skyArea.getY() + random.nextFloat() * 0.6f * (ground - skyArea.getY());
        g.fillRect (Rect (size, size).withCentre ({ x, y }));
    }

    g.setColour (ink);
    g.setFont (lettering (12.5f));
    g.drawText ("Message", Rect (486.0f, 336.0f, 162.0f, 14.0f), juce::Justification::centred);
    g.setFont (lettering (16.0f));
    g.drawText ("On", Rect (150.0f, 405.0f, 60.0f, 18.0f), juce::Justification::centredRight);
    g.drawText ("Surge (hold)", Rect (452.0f, 405.0f, 130.0f, 18.0f), juce::Justification::centredLeft);
}
} // namespace pe
