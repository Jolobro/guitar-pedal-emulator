#include "SayAgainFace.h"
#include "BoardComponent.h"
#include "PanelFonts.h"
#include "PedalComponent.h"
#include "PluginProcessor.h"
#include "Pedals/SayAgain.h"

#include <BinaryData.h>

#include <map>

namespace pe
{
namespace
{
using D = SayAgain;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const juce::Colour wallTop (0xfff3f0e9), wallBottom (0xffd9d4c8), ink (0xff23262a), yellow (0xfff7c20a), black (0xff1b1c1e);
const juce::Rectangle<int> pictureArea { 12, 12, 636, 200 };

juce::Font lettering (float height, bool bold = true) { return panelFont ("Helvetica Neue", height, bold ? juce::Font::bold : juce::Font::plain); }
Rect round (Pt c, float r) { return Rect (2.0f * r, 2.0f * r).withCentre (c); }

//==============================================================================
/** Saves a picture the way the pedal saves sound: it cuts it into blocks, finds out how much there is of each frequency in each
    (the cosine transform, as in a JPEG), and throws things away. */
class Photograph
{
public:
    Photograph()
    {
        const auto photo = juce::ImageCache::getFromMemory (BinaryData::sayagain_gate_jpg, BinaryData::sayagain_gate_jpgSize);
        for (int p = 0; p < 3; ++p) planes[(size_t) p].assign ((size_t) (widthOf (p) * heightOf (p)), 0.0f);
        if (photo.getWidth() != width || photo.getHeight() != height) { jassertfalse; return; }
        const juce::Image::BitmapData in (photo, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
            {
                const auto c = in.getPixelColour (x, y);
                const auto r = (float) c.getRed(), g = (float) c.getGreen(), b = (float) c.getBlue();
                planes[0][(size_t) (y * width + x)] = 0.299f * r + 0.587f * g + 0.114f * b - 128.0f;
                const auto i = (size_t) ((y / 2) * (width / 2) + x / 2);
                planes[1][i] += 0.25f * (-0.169f * r - 0.331f * g + 0.5f * b);
                planes[2][i] += 0.25f * (0.5f * r - 0.419f * g - 0.081f * b);
            }
    }

    static constexpr int width = 960, height = 320;

    /** blocks: 0 tiny .. 4 huge; copy: how much of the saved picture shows over the real one. */
    juce::Image save (const sayagain::Recipe& recipe, int blocks, float copy, bool apart)
    {
        juce::Image to (juce::Image::ARGB, width, height, false); // (asking for RGB isn't getting it: on a Mac there's a fourth byte all the same)
        std::array<std::vector<float>, 3> out;
        const auto n = 4 << blocks;
        for (int p = 0; p < 3; ++p)
        {
            out[(size_t) p] = planes[(size_t) p];
            if (copy > 0.001f && ! recipe.doesNothing()) savePlane (out[(size_t) p], p, p == 0 ? n : n / 2, recipe, copy); // (colour has half the pixels, so its blocks are as large)
        }
        const juce::Image::BitmapData pixels (to, juce::Image::BitmapData::writeOnly);
        const auto off = apart && ! recipe.doesNothing() ? juce::roundToInt (8.0f * recipe.lean * copy) : 0; // saved apart: red is a little to the left, blue to the right
        for (int y = 0; y < height; ++y)
            for (int x = 0; x < width; ++x)
            {
                const auto i = (size_t) ((y / 2) * (width / 2) + x / 2);
                const auto u = out[1][i], v = out[2][i];
                const auto lightAt = [&] (int at) { return out[0][(size_t) (y * width + juce::jlimit (0, width - 1, at))] + 128.0f; };
                const auto byte = [] (float f) { return (juce::uint8) juce::jlimit (0, 255, juce::roundToInt (f)); };
                reinterpret_cast<juce::PixelARGB*> (pixels.getPixelPointer (x, y))->setARGB (255, byte (lightAt (x + off) + 1.402f * v), byte (lightAt (x) - 0.344f * u - 0.714f * v), byte (lightAt (x - off) + 1.772f * u));
            }
        return to;
    }

private:
    static constexpr int widthOf (int plane) { return plane == 0 ? width : width / 2; }
    static constexpr int heightOf (int plane) { return plane == 0 ? height : height / 2; }

    /** Row k: the wave with k half-turns in n pixels. */
    const std::vector<float>& wavesOf (int n)
    {
        auto& w = waves[n];
        if (w.empty())
            for (int k = 0; k < n; ++k)
                for (int i = 0; i < n; ++i)
                    w.push_back ((float) (std::sqrt ((k == 0 ? 1.0 : 2.0) / n) * std::cos (juce::MathConstants<double>::pi * k * (i + 0.5) / n)));
        return w;
    }

    /** How much there is of everything in every block; it's worked out once for each size. */
    const std::vector<float>& partsOf (int plane, int n)
    {
        auto& parts = found[{ plane, n }];
        if (! parts.empty()) return parts;
        const auto& w = wavesOf (n);
        const int across = widthOf (plane);
        const auto& in = planes[(size_t) plane];
        std::vector<float> rows ((size_t) (n * n));
        parts.resize (in.size());
        auto* to = parts.data();
        for (int by = 0; by + n <= heightOf (plane); by += n)
            for (int bx = 0; bx + n <= across; bx += n, to += n * n)
            {
                for (int y = 0; y < n; ++y)
                    for (int k = 0; k < n; ++k)
                    {
                        auto sum = 0.0f;
                        for (int x = 0; x < n; ++x) sum += in[(size_t) ((by + y) * across + bx + x)] * w[(size_t) (k * n + x)];
                        rows[(size_t) (y * n + k)] = sum;
                    }
                std::fill (to, to + n * n, 0.0f);
                for (int j = 0; j < n; ++j)
                    for (int y = 0; y < n; ++y)
                        juce::FloatVectorOperations::addWithMultiply (to + j * n, rows.data() + y * n, w[(size_t) (j * n + y)], n);
            }
        return parts;
    }

    void savePlane (std::vector<float>& out, int plane, int n, const sayagain::Recipe& r, float copy)
    {
        const auto& parts = partsOf (plane, n);
        const auto& w = wavesOf (n);
        const int across = widthOf (plane);
        const auto count = (size_t) (n * n);
        std::vector<float> now (count), last (count, 0.0f), rows (count);
        sayagain::Chance chance (404);
        const auto top = std::pow ((float) (r.top / 18000.0), 0.55f) * (float) (2 * n);
        const auto shade = (plane == 0 ? 20.0f : 9.0f) * r.round * (float) n; // every block as a whole comes in a few shades
        const auto faint = (plane == 0 ? 130.0f : 50.0f) * r.least;
        const auto* from = parts.data();
        for (int by = 0; by + n <= heightOf (plane); by += n)
        {
            std::fill (last.begin(), last.end(), 0.0f);
            for (int bx = 0; bx + n <= across; bx += n, from += count)
            {
                auto peak = 0.0f;
                for (size_t i = 1; i < count; ++i) peak = juce::jmax (peak, std::abs (from[i]));
                const auto least = juce::jmax (faint, juce::jmax (0.8f * r.least, r.floor) * peak);
                const bool hangs = bx > 0 && chance.next() < 0.72f * r.hang;
                for (size_t i = 0; i < count; ++i)
                {
                    const auto was = from[i];
                    const auto far = (float) (i % (size_t) n + i / (size_t) n);
                    auto size = std::abs (was);
                    if (i > 0 && (size < least || far > top)) size = 0.0f;
                    if (size > 0.01f && r.round > 0.02f) size = i == 0 ? shade * std::round (size / shade) : std::exp2 (r.round * std::round (std::log2 (size) / r.round));
                    auto v = std::copysign (size, was);
                    if (i > 0 && bx > 0 && chance.next() < 0.5f * r.stick * r.stick) v = last[i];
                    if (hangs) v = last[i];
                    now[i] = v;
                }
                last = now;
                if (r.ghost > 0.0f) // what isn't there any more, on grey
                    for (size_t i = 0; i < count; ++i) now[i] = (1.0f - r.ghost) * now[i] + r.ghost * 2.4f * (from[i] - now[i]);

                // and back into a picture
                std::fill (rows.begin(), rows.end(), 0.0f);
                for (int j = 0; j < n; ++j)
                {
                    const auto* line = now.data() + j * n;
                    if (std::all_of (line, line + n, [] (float v) { return std::abs (v) < 0.02f; })) continue;
                    for (int y = 0; y < n; ++y) juce::FloatVectorOperations::addWithMultiply (rows.data() + y * n, line, w[(size_t) (j * n + y)], n);
                }
                for (int y = 0; y < n; ++y)
                {
                    auto* to = out.data() + (by + y) * across + bx;
                    juce::FloatVectorOperations::multiply (to, 1.0f - copy, n);
                    for (int k = 0; k < n; ++k)
                        if (const auto v = rows[(size_t) (y * n + k)]; std::abs (v) > 0.01f) juce::FloatVectorOperations::addWithMultiply (to, w.data() + k * n, copy * v, n);
                }
            }
        }
    }

    std::array<std::vector<float>, 3> planes; // brightness, and two of colour at half the size
    std::map<int, std::vector<float>> waves;
    std::map<std::pair<int, int>, std::vector<float>> found;
};

class Picture final : public juce::Component
{
public:
    Picture() { setInterceptsMouseClicks (false, false); }
    void show (const juce::Image& i) { image = i; repaint(); }
    void say (const juce::String& text) { if (words != text) { words = text; repaint (0, getHeight() - 30, getWidth(), 30); } }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path opening;
            opening.addRoundedRectangle (area, 9.0f);
            g.reduceClipRegion (opening);
            g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
            if (image.isValid()) g.drawImageTransformed (image, juce::AffineTransform::scale (area.getWidth() / (float) image.getWidth()));

            // a sign that hangs from the ceiling
            const Rect sign (16.0f, 15.0f, 232.0f, 56.0f);
            g.setColour (black);
            for (const float x : { 44.0f, 220.0f }) g.fillRect (Rect (3.0f, 15.0f).withPosition (x, 0.0f));
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRoundedRectangle (sign.translated (0.0f, 3.0f), 4.0f);
            g.setColour (yellow);
            g.fillRoundedRectangle (sign, 4.0f);
            g.setColour (black);
            juce::Path arrow;
            arrow.addArrow ({ 48.0f, 32.0f, 29.0f, 52.0f }, 4.6f, 17.0f, 11.0f);
            g.fillPath (arrow);
            g.setFont (lettering (38.0f));
            g.drawText ("Say Again", Rect (62.0f, 17.0f, 184.0f, 36.0f), juce::Justification::centredLeft);
            g.setFont (lettering (13.5f));
            g.drawText ("Jonah Audio", Rect (64.0f, 51.0f, 180.0f, 15.0f), juce::Justification::centredLeft);

            g.setFont (lettering (14.5f));
            const auto wide = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), words) + 18.0f;
            const Rect label (area.getRight() - wide - 9.0f, area.getBottom() - 29.0f, wide, 21.0f);
            g.setColour (black.withAlpha (0.82f));
            g.fillRoundedRectangle (label, 3.0f);
            g.setColour (juce::Colours::white);
            g.drawText (words, label, juce::Justification::centred);
        }
        g.setColour (ink.withAlpha (0.6f));
        g.drawRoundedRectangle (area.reduced (0.6f), 9.0f, 1.2f);
    }

private:
    juce::Image image;
    juce::String words;
};

//==============================================================================
/** A window of an airplane: the shade is up as far as the knob is turned. */
struct WindowKnob final : BoardSlider
{
    WindowKnob (juce::RangedAudioParameter& param, const KnobSpec& spec, bool isPart) : BoardSlider (spec.name), fromMiddle (isPart), format (spec.format), attachment (param, *this)
    {
        setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
        getProperties().set ("modRing", "28.5 34 30");
    }
    bool hitTest (int x, int y) override { return middle.getDistanceFrom ({ (float) x, (float) y }) < 31.0f; }
    void set (float o) { if (std::abs (o - open) > 0.002f || (juce::exactlyEqual (o, 0.0f) && open > 0.0f)) { open = o; repaint(); } }

    void paint (juce::Graphics& g) override
    {
        const auto v = (float) getValue();
        for (int i = 0; i <= 10; ++i)
        {
            const auto at = 0.1f * (float) i;
            const bool lit = fromMiddle ? (at >= juce::jmin (v, 0.5f) - 0.001f && at <= juce::jmax (v, 0.5f) + 0.001f) : at <= v + 0.001f;
            const auto p = middle.getPointOnCircumference (28.5f, juce::degreesToRadians (225.0f + 270.0f * at));
            g.setColour (lit ? ink : juce::Colour (0xffaaa59a));
            g.fillEllipse (round (p, lit ? 2.0f : 1.4f));
        }
        const auto frame = Rect (34.0f, 43.0f).withCentre (middle), pane = frame.reduced (4.2f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb9b4a8), 0.0f, frame.getY(), juce::Colour (0xfffdfbf6), 0.0f, frame.getBottom(), false));
        g.fillRoundedRectangle (frame, 14.0f);
        g.setColour (ink.withAlpha (0.45f));
        g.drawRoundedRectangle (frame, 14.0f, 1.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            juce::Path opening;
            opening.addRoundedRectangle (pane, 10.5f);
            g.reduceClipRegion (opening);
            juce::ColourGradient sky (juce::Colour (0xff2f74bd), 0.0f, pane.getY(), juce::Colour (0xffffdfae), 0.0f, pane.getBottom(), false);
            sky.addColour (0.55, juce::Colour (0xff8fc4e6));
            g.setGradientFill (sky);
            g.fillRect (pane);
            g.setColour (juce::Colours::white.withAlpha (0.85f)); // above the clouds
            for (const auto& [x, y, w] : { std::array { 0.20f, 0.97f, 20.0f }, { 0.72f, 1.00f, 24.0f }, { 0.45f, 0.90f, 13.0f } })
                g.fillEllipse (Rect (w, 0.45f * w).withCentre ({ pane.getX() + x * pane.getWidth(), pane.getY() + y * pane.getHeight() }));
            const auto edge = pane.getBottom() - pane.getHeight() * (0.06f + 0.90f * open) + 0.06f * pane.getHeight() * (1.0f - open);
            const auto shade = pane.withBottom (open <= 0.0f ? pane.getBottom() : edge);
            g.setColour (juce::Colours::black.withAlpha (0.22f));
            g.fillRect (shade.withTop (shade.getBottom()).withHeight (2.5f));
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd6d0c2), 0.0f, pane.getY(), juce::Colour (0xfff7f3e9), 0.0f, pane.getBottom(), false));
            g.fillRect (shade);
            g.setColour (juce::Colour (0xffa39d8f));
            g.fillRoundedRectangle (Rect (11.0f, 2.2f).withCentre ({ pane.getCentreX(), shade.getBottom() - 3.4f }), 1.1f);
        }
        g.setColour (ink.withAlpha (0.55f));
        g.drawRoundedRectangle (pane, 10.5f, 1.0f);
        if (isMouseOverOrDragging())
        {
            g.setColour (yellow);
            g.drawRoundedRectangle (frame.expanded (0.5f), 14.5f, 1.8f);
        }
        g.setColour (ink);
        g.setFont (lettering (15.0f));
        g.drawText (getName(), Rect (-8.0f, 66.0f, (float) getWidth() + 16.0f, 16.0f), juce::Justification::centred);
        g.setFont (lettering (13.0f, false));
        g.drawText (format (v), Rect (-8.0f, 81.0f, (float) getWidth() + 16.0f, 14.0f), juce::Justification::centred);
    }
    static inline const Pt middle { 28.5f, 34.0f };
    const bool fromMiddle;
    float open = 0.5f;
    std::function<juce::String (float)> format;
    juce::SliderParameterAttachment attachment;
};

/** A sign that lights up: one position of a selector, the pedal's own switch, or one that works while it's held. */
struct SignButton final : juce::Component, juce::SettableTooltipClient
{
    enum Kind { choice, onOff, hold };
    SignButton (juce::RangedAudioParameter& param, const juce::String& name, juce::String words, const juce::String& tip, Kind k, int index, int howMany)
        : juce::Component (name), text (std::move (words)), kind (k), which (index), count (howMany),
          attachment (param, [this] (float v) { if (const bool n = kind == choice ? rotaryIndex (v, count) == which : kind == onOff ? v < 0.5f : v >= 0.5f; std::exchange (lit, n) != n) repaint(); })
    {
        setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (openedModMenu (*this, e)) return;
        pressed = true;
        attachment.setValueAsCompleteGesture (kind == choice ? rotaryValue (which, count) : kind == onOff ? (lit ? 1.0f : 0.0f) : 1.0f);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (std::exchange (pressed, false) && kind == hold) attachment.setValueAsCompleteGesture (0.0f);
        repaint();
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void paint (juce::Graphics& g) override
    {
        const bool big = kind != choice;
        const auto r = getLocalBounds().toFloat().reduced (1.0f).withTrimmedBottom (2.0f).translated (0.0f, pressed ? 1.5f : 0.0f);
        const auto corner = big ? 7.0f : 4.0f;
        g.setColour (ink.withAlpha (0.35f));
        if (! pressed) g.fillRoundedRectangle (r.translated (0.0f, 2.0f), corner);
        g.setColour (lit ? yellow : isMouseOver() ? black.brighter (0.25f) : black);
        g.fillRoundedRectangle (r, corner);
        g.setColour (lit ? black : juce::Colours::white);
        g.setFont (lettering (big ? 21.0f : 15.5f));
        g.drawText (text, r, juce::Justification::centred);
    }
    const juce::String text;
    const Kind kind;
    const int which, count;
    bool lit = false, pressed = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
struct Row { int knob, x, width; const char* caption; };
constexpr Row rows[] { { D::blocks, 12, 61, "Blocks" }, { D::time, 341, 50, "Again" }, { D::sides, 515, 66, "Sides" } };

class SayAgainFace final : public juce::Component, private juce::Timer
{
public:
    SayAgainFace (PedalProcessor& p, int slotIndex) : processor (p), slot (slotIndex), specs (getPedalTypes()[(size_t) findPedalType ("sayagain")].info.knobs)
    {
        setInterceptsMouseClicks (false, true); // empty panel = drag the pedal
        setSize (sayAgainWidth, sayAgainHeight);
        addAndMakeVisible (picture);
        picture.setBounds (pictureArea);
        for (int k = 0; k <= D::volume; ++k)
        {
            knobs.push_back (std::make_unique<WindowKnob> (paramFor (k), specs[(size_t) k], k >= D::holes && k <= D::top));
            setModTarget (*knobs.back(), ModTarget::knob (slot, k));
            addAndMakeVisible (*knobs.back());
            knobs.back()->setBounds (16 + 57 * k, 221, 57, 98);
        }
        static const std::map<int, juce::StringArray> tips {
            { D::blocks, { "6 ms. Quick and gritty.", "12 ms.", "23 ms, as on Dead Reckoning.", "46 ms. Soft at the edges.", "93 ms. Everything smears, like a dream." } },
            { D::time, { "echoes every eighth note.", "echoes every dotted eighth.", "echoes every quarter note." } },
            { D::sides, { "both sides lose the same things.", "each side is saved by itself, and every frequency leans its own way. Very wide." } } };
        for (const auto& row : rows)
        {
            const auto& spec = specs[(size_t) row.knob];
            const auto count = (int) spec.rotaryNames.size();
            for (int i = 0; i < count; ++i)
            {
                const auto& name = spec.rotaryNames[(size_t) i];
                buttons.push_back (std::make_unique<SignButton> (paramFor (row.knob), spec.name + " " + juce::String (i + 1), name, spec.name + ", " + name + ": " + tips.at (row.knob)[i], SignButton::choice, i, count));
                place (ModTarget::knob (slot, row.knob), { row.x + row.width * i, 342, row.width - 3, 31 }, i < count - 1);
            }
        }
        buttons.push_back (std::make_unique<SignButton> (*processor.apvts.getParameter (PedalProcessor::bypassParamId (slot)), "Pedal", "On", "On: switches the whole pedal in and out.", SignButton::onOff, 0, 2));
        place (ModTarget::onOff (slot), { 150, 388, 130, 48 }, false);
        buttons.push_back (std::make_unique<SignButton> (paramFor (D::resave), "Resave", "Resave (hold)", "Resave: " + specs[D::resave].help, SignButton::hold, 0, 2));
        place (ModTarget::knob (slot, D::resave), { 296, 388, 214, 48 }, false);
        refresh();
        startTimerHz (20);
    }

private:
    juce::RangedAudioParameter& paramFor (int k) const { return *processor.apvts.getParameter (PedalProcessor::knobParamId (slot, k)); }
    void place (int target, juce::Rectangle<int> area, bool isExtra)
    {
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
    bool isOn() const { const auto t = ModTarget::onOff (slot); return (processor.getTargetParam (t)->getValue() < 0.5f) != processor.isFlipped (t); }

    void refresh()
    {
        const bool on = isOn();
        KnobValues k {};
        for (int i = 0; i < D::numKnobs; ++i) k[(size_t) i] = placeOf (i);
        for (size_t i = 0; i < knobs.size(); ++i) knobs[i]->set (on ? k[i] : 0.0f);
        const auto worse = on && isRunning ? processor.getPedalLight (slot, D::damage) : 0.0f;

        // the picture is saved again when something has changed enough to see
        std::array<int, 10> now {};
        if (on)
        {
            for (int i = D::resaves; i <= D::ghost; ++i) now[(size_t) i] = 1 + juce::roundToInt (120.0f * k[(size_t) i]);
            now[6] = juce::roundToInt (60.0f * k[D::mix]);
            now[7] = rotaryIndex (k[D::blocks], D::numBlocks);
            now[8] = juce::roundToInt (40.0f * worse);
            now[9] = k[D::sides] >= 0.5f ? 1 : 0;
        }
        if (! hasShown || now != seen)
        {
            seen = now;
            hasShown = true;
            picture.show (photo->save (D::recipeFor (k, worse), now[7], on ? juce::jlimit (0.0f, 1.0f, 2.0f * k[D::mix]) * juce::jmin (1.0f, 0.5f + 0.5f * k[D::mix]) : 0.0f, now[9] != 0));
        }

        if (! on) { left = -1.0f; picture.say ("gate.jpg"); return; }
        const auto saved = D::timesSaved (k[D::resaves] + (1.0f - k[D::resaves]) * worse);
        auto words = "gate.jpg, saved " + (saved == 1 ? juce::String ("once") : juce::String (saved) + " times");
        if (isRunning && processor.getPedalLight (slot, D::sounding) > 0.003f)
        {
            const auto keeps = processor.getPedalLight (slot, D::keeping);
            left = left < 0.0f ? keeps : left + 0.06f * (keeps - left);
        }
        if (left >= 0.0f)
        {
            if (const auto percent = 100.0f * left; std::abs (percent - (float) leftShown) > 1.2f || percent < 0.7f) leftShown = juce::roundToInt (percent); // (calm enough to read)
            words << ". " << (leftShown < 1 ? juce::String ("Less than 1") : juce::String (leftShown)) << "% of your guitar is left";
        }
        picture.say (words);
    }

    void timerCallback() override
    {
        const auto count = processor.getBlockCount();
        quietFor = std::exchange (lastCount, count) != count ? 0.0 : quietFor + 0.05;
        isRunning = quietFor < 0.4;
        if (getPeer() != nullptr && ! isShowing()) return; // behind another window
        refresh();
    }

    PedalProcessor& processor;
    const int slot;
    const std::vector<KnobSpec>& specs;
    juce::SharedResourcePointer<Photograph> photo;
    Picture picture;
    std::vector<std::unique_ptr<WindowKnob>> knobs;
    std::vector<std::unique_ptr<SignButton>> buttons;
    std::array<int, 10> seen {};
    bool hasShown = false, isRunning = false;
    uint32_t lastCount = 0;
    double quietFor = 1.0;
    float left = -1.0f; // how much of the sound is left, 0 .. 1
    int leftShown = 0;
};
} // namespace

std::unique_ptr<juce::Component> makeSayAgainFace (PedalProcessor& p, int slot) { return std::make_unique<SayAgainFace> (p, slot); }

void drawSayAgainBackdrop (juce::Graphics& g)
{
    const Rect all (0.0f, 0.0f, (float) sayAgainWidth, (float) sayAgainHeight);
    g.setGradientFill (juce::ColourGradient (wallTop, 0.0f, 0.0f, wallBottom, 0.0f, all.getBottom(), false));
    g.fillRect (all);
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.drawRoundedRectangle (all.reduced (2.4f), 16.5f, 1.4f);
    g.setColour (ink);
    g.setFont (lettering (13.5f));
    for (const auto& row : rows) g.drawText (row.caption, Rect ((float) row.x + 2.0f, 325.0f, 120.0f, 15.0f), juce::Justification::centredLeft);
}
} // namespace pe
