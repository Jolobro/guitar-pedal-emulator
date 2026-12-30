#include "GliderFuzzFace.h"
#include "BoardComponent.h"
#include "PanelFonts.h"
#include "PedalComponent.h"
#include "PluginProcessor.h"
#include "Pedals/GliderFuzz.h"

#include <numeric>
#include <tuple>

namespace pe
{
namespace
{
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const juce::Colour ink (0xff120a12), rose (0xffe0457f), blush (0xfff7b9cf), pale (0xffffe8ef); // Glider's colours

juce::Font lettering (float height) { return panelFont ("Arial Rounded MT Bold", height, juce::Font::plain).withExtraKerningFactor (0.02f); }

float smooth (float from, float to, float x)
{
    const auto t = juce::jlimit (0.0f, 1.0f, (x - from) / (to - from));
    return t * t * (3.0f - 2.0f * t);
}

void drawGlow (juce::Graphics& g, Pt centre, float radius, juce::Colour c)
{
    juce::ColourGradient glow (c, centre, c.withAlpha (0.0f), centre.translated (radius, 0.0f), true);
    glow.addColour (0.35, c.withMultipliedAlpha (0.42f));
    glow.addColour (0.65, c.withMultipliedAlpha (0.12f));
    g.setGradientFill (glow);
    g.fillEllipse (Rect (2.0f * radius, 2.0f * radius).withCentre (centre));
}

//==============================================================================
// The picture is light falling on film. That way the wave can glow brighter and dimmer and still looks photographed: a little
// light is crimson, more is pink, too much is nearly white, and there's grain all over it.

constexpr float grains = 1.5f; // to a pixel of the panel
constexpr int filmWidth = (int) (grains * gliderFuzzWidth), filmHeight = (int) (grains * gliderFuzzHeight);
constexpr int waveTop = 72, waveRows = 222; // the part of the film that the wave can light up
constexpr float waveMiddle = 122.0f;        // where it runs, on the panel
constexpr int edge = 3;                     // the enclosure's own, which the wave leaves alone
using Light = std::vector<float>;           // one number for each grain

/** Spreads light out round every point, about this far. (Three box blurs come close to a Gaussian one.) */
void blur (Light& light, int width, int height, int reach)
{
    const auto share = 1.0f / (float) (2 * reach + 1);
    std::vector<float> sums ((size_t) width);
    for (int times = 0; times < 3; ++times)
    {
        auto before = light;
        for (int y = 0; y < height; ++y)
        {
            const auto* from = before.data() + y * width;
            auto* to = light.data() + y * width;
            auto sum = std::accumulate (from, from + reach, 0.0f);
            for (int x = 0; x < width; ++x)
            {
                sum += x + reach < width ? from[x + reach] : 0.0f;
                to[x] = share * sum;
                sum -= x >= reach ? from[x - reach] : 0.0f;
            }
        }
        before = light;
        std::fill (sums.begin(), sums.end(), 0.0f);
        const auto add = [&] (int y, float sign)
        {
            if (juce::isPositiveAndBelow (y, height))
                juce::FloatVectorOperations::addWithMultiply (sums.data(), before.data() + y * width, sign, width);
        };
        for (int y = -reach; y < height; ++y)
        {
            add (y + reach, 1.0f);
            if (y >= 0)
                juce::FloatVectorOperations::copyWithMultiply (light.data() + y * width, sums.data(), share, width);
            add (y - reach, -1.0f);
        }
    }
}

/** What every open window shares: the haze in the picture, the grain, and the colours. */
struct Film
{
    Film() : haze ((size_t) (filmWidth * filmHeight)), grain (haze.size()), still (juce::Image::ARGB, filmWidth, filmHeight, false)
    {
        juce::Random random (7);
        for (auto& g : grain)
            g = 1.0f + 0.30f * (random.nextFloat() + random.nextFloat() - 1.0f);

        // the haze is so soft that every sixth point is enough
        constexpr int step = 6, across = filmWidth / step + 2, down = filmHeight / step + 2;
        Light coarse;
        for (int j = 0; j < down; ++j)
            for (int i = 0; i < across; ++i)
                coarse.push_back (hazeAt ((float) (i * step) / grains, (float) (j * step) / grains));
        for (int y = 0; y < filmHeight; ++y)
            for (int x = 0; x < filmWidth; ++x)
            {
                const auto* corner = coarse.data() + (y / step) * across + x / step;
                const auto u = (float) (x % step) / (float) step, v = (float) (y % step) / (float) step;
                haze[(size_t) (y * filmWidth + x)] = (1.0f - v) * (corner[0] + u * (corner[1] - corner[0])) + v * (corner[across] + u * (corner[across + 1] - corner[across]));
            }

        struct Stop { float place; juce::Colour colour; };
        const Stop stops[] { { 0.0f, juce::Colour (0xff0f080f) }, { 0.12f, ink }, { 0.30f, juce::Colour (0xff3d1128) }, { 0.48f, juce::Colour (0xff86203f) },
                             { 0.64f, juce::Colour (0xffb8325a) }, { 0.79f, rose }, { 0.91f, blush }, { 1.0f, pale } };
        juce::ColourGradient ramp (stops[0].colour, 0.0f, 0.0f, stops[7].colour, 1.0f, 0.0f, false);
        for (const auto& s : stops)
            ramp.addColour (s.place, s.colour);
        for (int i = 0; i < numColours; ++i) // it takes the light slowly at first and never quite burns out
            colours[(size_t) i] = ramp.getColourAtPosition (std::pow (1.0f - std::exp (-1.05f * mostLight * (float) i / (float) numColours), 1.1f)).getPixelARGB();
        develop (still, 0, haze.data());
    }

    /** Turns the light on some rows of the film into a picture of them. */
    void develop (juce::Image& print, int firstRow, const float* light) const
    {
        const juce::Image::BitmapData pixels (print, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < print.getHeight(); ++y)
        {
            const auto* row = light + y * filmWidth;
            const auto* specks = grain.data() + (firstRow + y) * filmWidth;
            auto* to = reinterpret_cast<juce::PixelARGB*> (pixels.getLinePointer (y));
            for (int x = 0; x < filmWidth; ++x)
                to[x] = colours[(size_t) juce::jlimit (0, numColours - 1, (int) (row[x] * specks[x] * ((float) numColours / mostLight)))];
        }
    }

    Light haze, grain;
    juce::Image still;

private:
    static float hashed (int x, int y)
    {
        auto h = (juce::uint32) x * 374761393u + (juce::uint32) y * 668265263u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return (float) ((h ^ (h >> 16)) & 0xffffu) / 65535.0f;
    }

    static float smoke (float x, float y)
    {
        auto sum = 0.0f, size = 0.5f;
        for (int octave = 0; octave < 4; ++octave, x *= 2.03f, y *= 2.03f, size *= 0.5f)
        {
            const auto left = std::floor (x), top = std::floor (y);
            const auto u = smooth (0.0f, 1.0f, x - left), v = smooth (0.0f, 1.0f, y - top);
            const auto i = (int) left + 57 * octave, j = (int) top;
            sum += size * juce::jmap (v, juce::jmap (u, hashed (i, j), hashed (i + 1, j)), juce::jmap (u, hashed (i, j + 1), hashed (i + 1, j + 1)));
        }
        return sum;
    }

    /** How much light there is at a point of the panel before the wave adds its own. */
    static float hazeAt (float x, float y)
    {
        const auto bump = [] (float at, float centre, float width) { const auto t = (at - centre) / width; return std::exp (-t * t); };
        const auto drift = smoke (x / 95.0f + 3.1f, y / 80.0f + 7.7f);
        const auto cloud = smooth (0.18f, 0.80f, smoke (x / 130.0f + y / 210.0f + 1.7f * drift, y / 66.0f - x / 300.0f + 1.5f * drift));
        const auto lamp = bump (x, 236.0f, 150.0f) * bump (y, -8.0f, 130.0f); // out of the picture, top right
        const auto air = bump (y, 128.0f, 74.0f);
        const auto shade = 1.0f - 0.80f * smooth (164.0f, 232.0f, y + 9.0f * std::cos (x / 52.0f));
        const auto floor = 0.34f * cloud * smooth (190.0f, 420.0f, y + 0.35f * x); // a little comes back at the bottom right
        const auto corners = 1.0f - 0.35f * std::pow (std::abs (x / (0.5f * (float) gliderFuzzWidth) - 1.0f), 3.0f);
        return corners * (shade * (0.13f + lamp * (0.45f + 0.75f * cloud) + air * (0.10f + 0.62f * cloud * cloud)) + floor);
    }

    static constexpr int numColours = 2048;
    static constexpr float mostLight = 5.0f;
    std::array<juce::PixelARGB, (size_t) numColours> colours;
};

//==============================================================================
/** The wave of light: a plucked note, with the pedal's own code run over it. */
class Wave final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    Wave (PedalProcessor& p, int slotIndex) : processor (p), slot (slotIndex), print (juce::Image::ARGB, filmWidth, waveRows, false)
    {
        setTooltip ("The bright wave is what the fuzz makes of a plucked note. The faint one behind it is the note itself.");
        fuzz.prepare (rate, before + across, 1);

        std::vector<float> note;
        for (int i = 0; i < across; ++i)
            note.push_back (plucked (i) * noonHeight / loudest);
        const auto line = drawn (note);
        cleanBlurred = spread (line, { { 3, 1.0f }, { 12, 0.5f } });
        cleanSharp = spread (line, { { 1, 2.6f }, { 6, 0.8f } });

        for (size_t k = 0; k < shown.size(); ++k)
            shown[k] = knob (k);
        on = isOn() ? 1.0f : 0.0f;
        expose();
        develop();
        startTimerHz (30);
    }

    void paint (juce::Graphics& g) override
    {
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImageTransformed (print, juce::AffineTransform::scale (1.0f / grains).translated (-(float) edge, 0.0f));
    }

    // dragging it moves the pedal, like the rest of the panel
    void mouseDown (const juce::MouseEvent& e) override { if (auto* p = findParentComponentOfClass<PedalComponent>()) p->mouseDown (e.getEventRelativeTo (p)); }
    void mouseDrag (const juce::MouseEvent& e) override { if (auto* p = findParentComponentOfClass<PedalComponent>()) p->mouseDrag (e.getEventRelativeTo (p)); }
    void mouseUp (const juce::MouseEvent& e) override { if (auto* p = findParentComponentOfClass<PedalComponent>()) p->mouseUp (e.getEventRelativeTo (p)); }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (auto* p = findParentComponentOfClass<PedalComponent>()) p->mouseDoubleClick (e.getEventRelativeTo (p)); }

private:
    /** Where a knob is, wherever an LFO has it. */
    float knob (size_t k) const
    {
        const auto target = ModTarget::knob (slot, (int) k);
        if (auto* board = findParentComponentOfClass<BoardComponent>())
            return board->getModulation().getMovedValue (target);
        return processor.getTargetParam (target)->getValue(); // (posing for its picture in the browser)
    }
    bool isOn() const
    {
        const auto target = ModTarget::onOff (slot);
        return (processor.getTargetParam (target)->getValue() < 0.5f) != processor.isFlipped (target);
    }

    /** The note: loud at the left edge, forty decibels down at the right. */
    static float plucked (int i)
    {
        const auto t = (float) i / (float) across;
        return loudest * std::pow (10.0f, -2.0f * juce::jmax (0.0f, t)) * std::sin (juce::MathConstants<float>::twoPi * (float) i / (float) period);
    }

    /** What the pedal makes of it with its knobs like this, as heights on the panel. */
    std::vector<float> fuzzed()
    {
        juce::AudioBuffer<float> played (1, before + across);
        for (int i = 0; i < played.getNumSamples(); ++i)
            played.setSample (0, i, plucked (i - before));
        KnobValues knobs {};
        std::copy (shown.begin(), shown.end(), knobs.begin());
        fuzz.reset();
        fuzz.process (juce::dsp::AudioBlock<float> (played), knobs);

        // it comes out a little late, more so with Tone down: find out how much, so that the wave stays where it is
        auto real = 0.0f, imaginary = 0.0f;
        for (int i = before - period; i < before; ++i)
        {
            const auto angle = juce::MathConstants<float>::twoPi * (float) (i - before) / (float) period;
            real += played.getSample (0, i) * std::sin (angle);
            imaginary -= played.getSample (0, i) * std::cos (angle);
        }
        const auto late = juce::jlimit (0, period - 1, juce::roundToInt (std::atan2 (imaginary, real) / juce::MathConstants<float>::twoPi * (float) period));

        // Level's four-fold range would go off the picture: the height follows the knob instead
        const auto height = noonHeight / 0.11f / juce::jmax (0.02f, 2.0f * shown[GliderFuzz::level]);
        std::vector<float> heights;
        for (int i = 0; i < across; ++i)
            heights.push_back (height * played.getSample (0, juce::jmin (before + i + late, played.getNumSamples() - 1)));
        return heights;
    }

    /** A thin line of light through these heights, spread evenly over the width. It's drawn the way a moving light would
        draw it: the steeper it is, the less of it there is. */
    static Light drawn (const std::vector<float>& heights)
    {
        Light light ((size_t) (filmWidth * waveRows));
        const auto point = [&] (size_t i) { return Pt ((float) filmWidth * (float) i / (float) (heights.size() - 1), grains * (waveMiddle - heights[i]) - (float) waveTop); };
        for (size_t i = 0; i + 1 < heights.size(); ++i)
        {
            const auto a = point (i), b = point (i + 1);
            const auto length = a.getDistanceFrom (b);
            const int steps = juce::jmax (1, (int) std::ceil (length * 3.0f));
            const auto amount = std::pow (length, 0.55f) * std::pow (b.x - a.x, 0.45f) / (float) steps;
            for (int s = 0; s < steps; ++s)
            {
                const auto p = a + (b - a) * (((float) s + 0.5f) / (float) steps);
                const int x = (int) std::floor (p.x), y = (int) std::floor (p.y);
                const auto u = p.x - (float) x, v = p.y - (float) y;
                for (auto [i2, j2, share] : { std::tuple { x, y, (1 - u) * (1 - v) }, { x + 1, y, u * (1 - v) }, { x, y + 1, (1 - u) * v }, { x + 1, y + 1, u * v } })
                    if (juce::isPositiveAndBelow (i2, filmWidth) && juce::isPositiveAndBelow (j2, waveRows))
                        light[(size_t) (j2 * filmWidth + i2)] += amount * share;
            }
        }
        return light;
    }

    /** The line out of focus. Several blurs at once make a sharp line with a glow round it: how far each goes, and how bright it is. */
    static Light spread (const Light& line, std::initializer_list<std::pair<int, float>> glows)
    {
        Light all (line.size());
        for (const auto& [reach, strength] : glows)
        {
            auto glow = line;
            blur (glow, filmWidth, waveRows, reach);
            const auto width = std::sqrt (juce::MathConstants<float>::twoPi * (float) (reach * (reach + 1))); // (so that a straight line is `strength` bright)
            for (int y = 0; y < waveRows; ++y)
            {
                const auto share = smooth (0.0f, 24.0f, (float) juce::jmin (y, waveRows - 1 - y)); // nothing where this part of the film ends
                for (int x = 0; x < filmWidth; ++x)
                    all[(size_t) (y * filmWidth + x)] += share * width * strength * glow[(size_t) (y * filmWidth + x)];
            }
        }
        return all;
    }

    void expose() { wave = spread (drawn (fuzzed()), { { 1, 2.3f }, { 5, 0.75f }, { 18, 0.55f } }); }

    void develop()
    {
        const auto bright = on * (0.62f + 0.95f * sound), behind = 0.55f * on, sharp = 0.42f * (1.0f - on);
        const auto* haze = film->haze.data() + waveTop * filmWidth;
        for (size_t i = 0; i < light.size(); ++i)
            light[i] = haze[i] + bright * wave[i] + behind * cleanBlurred[i] + sharp * cleanSharp[i];
        film->develop (print, waveTop, light.data());
        repaint();
    }

    void timerCallback() override
    {
        bool moved = false;
        for (size_t k = 0; k < shown.size(); ++k)
            if (const auto now = knob (k); std::abs (now - shown[k]) > 0.002f)
            {
                shown[k] = now;
                moved = true;
            }
        const auto towards = [] (float from, float to, float share) { const auto next = from + share * (to - from); return std::abs (next - to) < 0.01f ? to : next; };
        const auto nextOn = towards (on, isOn() ? 1.0f : 0.0f, 0.35f), nextSound = towards (sound, processor.getPedalLight (slot, 0), 0.6f);
        if (moved)
            expose();
        if (moved || ! juce::exactlyEqual (nextOn, on) || std::abs (nextSound - sound) > 0.004f)
        {
            on = nextOn;
            sound = nextSound;
            develop();
        }
    }

    static constexpr double rate = 96000.0;
    static constexpr int period = 128, before = 4 * period, across = 5 * period; // five waves of the note, once the pedal has settled
    static constexpr float loudest = 0.35f, noonHeight = 27.0f;

    PedalProcessor& processor;
    const int slot;
    juce::SharedResourcePointer<Film> film;
    GliderFuzz fuzz;
    Light wave, cleanBlurred, cleanSharp, light = Light ((size_t) (filmWidth * waveRows));
    juce::Image print;
    std::array<float, 3> shown {}; // where the knobs are in the picture
    float on = 1.0f, sound = 0.0f;
};

//==============================================================================
/** A dark lens with a ring of light that shows how far it's turned, its name above and its setting below. */
struct FaceKnob final : BoardSlider
{
    FaceKnob (juce::RangedAudioParameter& param, const KnobSpec& spec) : BoardSlider (spec.name), format (spec.format), attachment (param, *this)
    {
        setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        getProperties().set ("modRing", juce::String (middle.x) + " " + juce::String (middle.y) + " " + juce::String (radius + 2.0f));
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
    }

    bool hitTest (int x, int y) override { return middle.getDistanceFrom ({ (float) x, (float) y }) < radius + 7.0f; }

    void paint (juce::Graphics& g) override
    {
        const auto turn = getRotaryParameters();
        const auto angle = turn.startAngleRadians + (float) getValue() * (turn.endAngleRadians - turn.startAngleRadians);
        const bool active = isMouseOverOrDragging();
        juce::ColourGradient lens (ink.withAlpha (0.92f), middle, ink.withAlpha (0.50f), middle.translated (radius, 0.0f), true);
        g.setGradientFill (lens);
        g.fillEllipse (Rect (2.0f * radius, 2.0f * radius).withCentre (middle));

        const auto arc = [&] (float to, float thickness, juce::Colour c)
        {
            juce::Path path;
            path.addCentredArc (middle.x, middle.y, radius, radius, 0.0f, turn.startAngleRadians, to, true);
            g.setColour (c);
            g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        arc (turn.endAngleRadians, 3.0f, blush.withAlpha (0.22f));
        if (getValue() > 0.003)
        {
            for (auto [wider, alpha] : { std::pair { 12.0f, 0.08f }, { 7.5f, 0.15f } })
                arc (angle, wider, rose.withAlpha (active ? 1.6f * alpha : alpha));
            arc (angle, 3.0f, active ? pale : blush);
        }
        g.setColour (pale);
        g.drawLine ({ middle.getPointOnCircumference (radius * 0.40f, angle), middle.getPointOnCircumference (radius * 0.76f, angle) }, 3.0f);

        g.setFont (lettering (13.5f));
        g.setColour (blush);
        g.drawText (getName().toLowerCase(), Rect (0.0f, 0.0f, (float) width, 16.0f), juce::Justification::centred);
        g.setColour (pale);
        g.drawText (format ((float) getValue()).replace ("Off", "off"), Rect (0.0f, (float) height - 17.0f, (float) width, 16.0f), juce::Justification::centred);
    }

    static constexpr int width = 82, height = 100;
    static constexpr float radius = 24.0f;
    const Pt middle { 0.5f * (float) width, 49.0f };
    std::function<juce::String (float)> format;
    juce::SliderParameterAttachment attachment;
};

//==============================================================================
class GliderFuzzFace final : public juce::Component
{
public:
    GliderFuzzFace (PedalProcessor& p, int slot)
        : wave (p, slot), bypass (*p.apvts.getParameter (PedalProcessor::bypassParamId (slot)), footswitch)
    {
        setInterceptsMouseClicks (false, true); // empty panel = drag the pedal
        setSize (gliderFuzzWidth, gliderFuzzHeight);
        addAndMakeVisible (wave);
        wave.setBounds (edge, juce::roundToInt ((float) waveTop / grains), gliderFuzzWidth - 2 * edge, juce::roundToInt ((float) waveRows / grains));

        const auto& specs = getPedalTypes()[(size_t) findPedalType ("gliderfuzz")].info.knobs;
        for (int k = 0; k < (int) specs.size(); ++k)
        {
            knobs.push_back (std::make_unique<FaceKnob> (*p.apvts.getParameter (PedalProcessor::knobParamId (slot, k)), specs[(size_t) k]));
            setModTarget (*knobs.back(), ModTarget::knob (slot, k));
            addAndMakeVisible (*knobs.back());
            knobs.back()->setBounds (juce::Rectangle<int> (FaceKnob::width, FaceKnob::height).withCentre ({ gliderFuzzWidth / 2 + 80 * (k - 1), 252 }));
        }

        footswitch.setName ("Pedal");
        footswitch.setTooltip ("On: switches the whole pedal in and out.");
        footswitch.onStateChange = [this] { repaint (Rect (60.0f, 60.0f).withCentre (led).toNearestInt()); };
        setModTarget (footswitch, ModTarget::onOff (slot));
        addAndMakeVisible (footswitch);
        footswitch.setBounds (juce::Rectangle<int> (50, 50).withCentre ({ gliderFuzzWidth / 2, 360 }));
    }

    void paint (juce::Graphics& g) override
    {
        const bool isOn = ! footswitch.getToggleState();
        if (isOn)
            drawGlow (g, led, 20.0f, rose.withAlpha (0.9f));
        g.setColour (isOn ? pale : blush.withAlpha (0.28f));
        g.fillEllipse (Rect (7.0f, 7.0f).withCentre (led));
    }

private:
    static inline const Pt led { 0.5f * (float) gliderFuzzWidth, 322.0f };

    Wave wave;
    std::vector<std::unique_ptr<FaceKnob>> knobs;
    Footswitch footswitch;
    juce::ButtonParameterAttachment bypass;
};
} // namespace

std::unique_ptr<juce::Component> makeGliderFuzzFace (PedalProcessor& p, int slot) { return std::make_unique<GliderFuzzFace> (p, slot); }

void drawGliderFuzzBackdrop (juce::Graphics& g)
{
    const juce::SharedResourcePointer<Film> film;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (film->still, juce::AffineTransform::scale (1.0f / grains));

    juce::GlyphArrangement name;
    name.addLineOfText (lettering (26.0f), "glider fuzz", 18.0f, 39.0f);
    juce::Path letters;
    name.createPath (letters);
    juce::DropShadow (rose.withAlpha (0.55f), 9, {}).drawForPath (g, letters);
    g.setColour (pale);
    g.fillPath (letters);

    g.setFont (lettering (10.5f));
    g.setColour (blush.withAlpha (0.7f));
    g.drawText ("jonah audio", Rect (0.0f, 388.0f, (float) gliderFuzzWidth, 12.0f), juce::Justification::centred);
}
} // namespace pe
