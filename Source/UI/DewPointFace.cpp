#include "DewPointFace.h"
#include "BoardComponent.h"
#include "PanelFonts.h"
#include "PanelPicture.h"
#include "PedalComponent.h"
#include "PluginProcessor.h"
#include "Pedals/DewPoint.h"

#include <BinaryData.h>

#include <map>

namespace pe
{
namespace
{
using D = DewPoint;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const juce::Colour navy (0xff0a3358), aqua (0xff18b4e4), sunny (0xffff9a0a), leaf (0xff4fae12);

// Where things are. These have to match Tools/DewPoint/scene.cpp.
constexpr float shelfTop = 222.0f, lowWater = 196.0f, highWater = 67.0f; // (just under the name)
const Pt sun (506.0f, 26.0f);
constexpr float duckAt = 556.0f, duckSize = 72.0f;

enum class Weight { medium, demi, bold };
juce::Font lettering (float height, Weight w = Weight::demi) { return panelFont ("Avenir Next", w == Weight::medium ? "Medium" : w == Weight::demi ? "Demi Bold" : "Bold", height); }

float smooth (float from, float to, float x)
{
    const auto t = juce::jlimit (0.0f, 1.0f, (x - from) / (to - from));
    return t * t * (3.0f - 2.0f * t);
}
float bump (float x, float at, float wide) { const auto t = (x - at) / wide; return std::exp (-t * t); }
Rect round (Pt centre, float radius) { return Rect (2.0f * radius, 2.0f * radius).withCentre (centre); }
juce::Path bodyShape()
{
    juce::Path p;
    p.addRoundedRectangle (1.0f, 1.0f, (float) dewPointWidth - 2.0f, (float) dewPointHeight - 2.0f, 16.0f);
    return p;
}

//==============================================================================
/** The painted pictures, and the small ones cut out of the sheet at the size they're shown at. */
struct Art
{
    juce::Image base { juce::ImageCache::getFromMemory (BinaryData::dewpoint_base_jpg, BinaryData::dewpoint_base_jpgSize) };
    juce::Image deep { juce::ImageCache::getFromMemory (BinaryData::dewpoint_deep_jpg, BinaryData::dewpoint_deep_jpgSize) };
    juce::Image gloomy { juce::ImageCache::getFromMemory (BinaryData::dewpoint_gloomy_jpg, BinaryData::dewpoint_gloomy_jpgSize) };
    juce::Image sheet { juce::ImageCache::getFromMemory (BinaryData::dewpoint_sprites_png, BinaryData::dewpoint_sprites_pngSize) };

    enum Tile { emptyOrb, aquaOrb, blueOrb, eveningOrb, sunnyOrb, grassOrb, orbShine, duck, bluebird, bluebirdSings, robin, robinSings, bubble, firstMallet, numTiles = firstMallet + D::numMallets };

    static juce::Rectangle<int> placeOf (int tile)
    {
        if (tile <= orbShine) return { 72 * tile, 0, 72, 72 };
        if (tile == duck) return { 0, 72, 88, 88 };
        if (tile <= robinSings) return { 88 + 44 * ((tile - bluebird) % 2), 72 + 44 * ((tile - bluebird) / 2), 44, 44 };
        if (tile == bubble) return { 180, 76, 40, 40 };
        return { 48 * (tile - firstMallet), 162, 48, 48 };
    }

    /** Draws one so many panel pixels wide. */
    void draw (juce::Graphics& g, int tile, Pt centre, float size, float opacity = 1.0f)
    {
        const int pixels = juce::jlimit (4, 1200, juce::roundToInt (size * g.getInternalContext().getPhysicalPixelScaleFactor()));
        auto& image = cut[{ tile, pixels }];
        if (image.isNull())
        {
            if (cut.size() > 300) // zooming leaves a lot of sizes behind
            {
                cut.clear();
                draw (g, tile, centre, size, opacity);
                return;
            }
            image = sheet.getClippedImage (placeOf (tile) * sheetPixels).rescaled (pixels, pixels, juce::Graphics::highResamplingQuality);
        }
        const auto s = size / (float) pixels;
        g.setOpacity (opacity);
        g.drawImageTransformed (image, juce::AffineTransform::scale (s).translated (centre.x - 0.5f * size, centre.y - 0.5f * size));
    }

private:
    static constexpr int sheetPixels = 4;
    std::map<std::pair<int, int>, juce::Image> cut;
};
using SharedArt = juce::SharedResourcePointer<Art>;

/** One of the large pictures, from the top left corner of the panel. */
void drawPicture (juce::Graphics& g, const juce::Image& picture)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImageTransformed (picture, juce::AffineTransform::scale ((float) dewPointWidth / (float) picture.getWidth()));
}

/** Letters with a soft light behind them, as on a pane of glass. */
void drawOnWater (juce::Graphics& g, const juce::String& text, Rect area, juce::Justification where, juce::Colour ink = navy, juce::Colour light = juce::Colours::white)
{
    g.setColour (light.withAlpha (0.30f));
    for (const auto& [dx, dy] : { std::pair { -1.2f, 0.0f }, { 1.2f, 0.0f }, { 0.0f, -1.2f }, { 0.0f, 1.2f }, { -0.8f, -0.8f }, { 0.8f, 0.8f }, { 0.8f, -0.8f }, { -0.8f, 0.8f } })
        g.drawText (text, area.translated (dx, dy), where);
    g.setColour (ink);
    g.drawText (text, area, where);
}

/** A button of coloured gel. */
void drawGel (juce::Graphics& g, Rect r, juce::Colour c, bool lit, float corner)
{
    if (! lit)
        c = c.withMultipliedSaturation (0.30f).interpolatedWith (juce::Colour (0xffa9c3d4), 0.62f);
    g.setColour (navy.withAlpha (0.42f));
    g.fillRoundedRectangle (r.translated (0.0f, 2.2f), corner);
    juce::ColourGradient body (c.darker (0.55f), 0.0f, r.getY(), c.brighter (lit ? 0.55f : 0.25f), 0.0f, r.getBottom(), false);
    body.addColour (0.52, c);
    g.setGradientFill (body);
    g.fillRoundedRectangle (r, corner);
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path shape;
        shape.addRoundedRectangle (r, corner);
        g.reduceClipRegion (shape);
        const Pt low (r.getCentreX(), r.getBottom() + 0.10f * r.getHeight());
        juce::ColourGradient glow (c.brighter (1.6f).withAlpha (lit ? 0.85f : 0.45f), low, c.brighter (1.6f).withAlpha (0.0f), low.translated (0.40f * r.getWidth(), 0.0f), true);
        g.setGradientFill (glow);
        g.addTransform (juce::AffineTransform::scale (1.0f, 0.55f, low.x, low.y));
        g.fillEllipse (round (low, 0.40f * r.getWidth()));
    }
    const auto shine = Rect (r.getX() + 0.35f * corner, r.getY() + 1.6f, r.getWidth() - 0.7f * corner, 0.46f * r.getHeight());
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.86f), 0.0f, shine.getY(), juce::Colours::white.withAlpha (0.12f), 0.0f, shine.getBottom(), false));
    g.fillRoundedRectangle (shine, juce::jmin (corner * 0.8f, 0.5f * shine.getHeight()));
    g.setColour (c.darker (0.9f).withAlpha (0.75f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

//==============================================================================
/** Everything above the shelf: the weather, the water and what floats on it. */
class Scene final : public juce::Component
{
public:
    Scene()
    {
        setInterceptsMouseClicks (false, false); // dragging the landscape drags the pedal
        addChildComponent (deep); // (it's drawn by hand, inside the water. As a child it's looked after while the board zooms.)
        addChildComponent (gloomy);
    }

    struct State
    {
        bool on = true;
        float water = lowWater, mood = 0.0f, loud = 0.0f;
        double clock = 0.0; // stands still while the pedal is off
    };
    State state;

    struct Ring { float x = 0.0f, size = 0.0f, age = 0.0f; };
    struct Glint { Pt at; float age = 0.0f, size = 1.0f; };
    std::vector<Ring> rings;
    std::vector<Glint> glints;
    float flash = 0.0f; // Hello: the sun comes out

    void pass (float seconds)
    {
        for (auto& r : rings) r.age += seconds;
        for (auto& s : glints) s.age += seconds;
        rings.erase (std::remove_if (rings.begin(), rings.end(), [] (const Ring& r) { return r.age > 1.4f; }), rings.end());
        glints.erase (std::remove_if (glints.begin(), glints.end(), [] (const Glint& s) { return s.age > 0.7f; }), glints.end());
        flash = juce::jmax (0.0f, flash - 0.7f * seconds);
    }

    /** Where the surface is at x. */
    float surfaceAt (float x) const
    {
        const auto t = (float) state.clock;
        auto y = (0.9f + 2.4f * state.loud) * (std::sin (0.021f * x + 1.7f * t) + 0.6f * std::sin (0.047f * x - 2.3f * t + 1.0f) + 0.3f * std::sin (0.093f * x + 3.1f * t));
        for (const auto& r : rings)
        {
            const auto away = std::sqrt (juce::square (x - r.x) + 30.0f), front = 105.0f * r.age; // (round where it starts)
            if (away < front + 24.0f)
                y += r.size * std::cos (0.20f * (away - front)) * std::exp (-2.8f * r.age - away / 95.0f) * smooth (front + 24.0f, front - 10.0f, away);
        }
        return state.water + y;
    }

    void resized() override
    {
        deep.setBounds (getLocalBounds());
        gloomy.setBounds (0, 0, getWidth(), 200);
    }

    void paint (juce::Graphics& g) override
    {
        const auto shape = bodyShape();
        g.reduceClipRegion (shape);
        const auto w = (float) getWidth();
        const auto t = (float) state.clock;
        const auto gloom = juce::jlimit (0.0f, 1.0f, -1.12f * state.mood), hope = juce::jmax (0.0f, state.mood);

        if (gloom > 0.004f)
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (gloomy.getBounds());
            g.beginTransparencyLayer (gloom);
            gloomy.paint (g);
            g.endTransparencyLayer();
        }
        if (const auto bow = smooth (0.55f, 1.0f, hope); bow > 0.01f)
            paintRainbow (g, bow);
        if (const auto shine = juce::jmax (0.55f * hope, flash); shine > 0.01f && state.on)
            paintSunshine (g, shine);
        if (gloom > 0.12f && state.on) // rain
        {
            juce::Path streaks;
            for (int i = 0; i < juce::roundToInt (70.0f * gloom); ++i)
            {
                const auto a = std::fmod (0.6180340f * (float) i, 1.0f), b = std::fmod (0.7548777f * (float) i, 1.0f);
                const auto fall = std::fmod (b + t * (1.5f + 0.5f * a), 1.0f);
                const Pt at (std::fmod (a + 1.0f - 0.10f * fall, 1.0f) * (w + 30.0f), fall * (state.water + 14.0f) - 12.0f);
                streaks.startNewSubPath (at);
                streaks.lineTo (at.translated (-1.8f, 11.0f));
            }
            g.setColour (juce::Colour (0xffe4f2fb).withAlpha (0.42f * gloom));
            g.strokePath (streaks, juce::PathStrokeType (1.0f));
        }

        // the water
        juce::Path water, surface;
        surface.preallocateSpace (600);
        Pt last (-5.0f, surfaceAt (-5.0f));
        surface.startNewSubPath (last);
        for (float x = 0.0f; x <= w + 10.0f; x += 5.0f)
        {
            const Pt p (x, surfaceAt (x));
            surface.quadraticTo (last, (last + p) * 0.5f);
            last = p;
        }
        water = surface;
        water.lineTo (w + 4.0f, (float) getHeight());
        water.lineTo (-4.0f, (float) getHeight());
        water.closeSubPath();
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (water);
            deep.paint (g);
            if (gloom > 0.004f)
            {
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff20425e).withAlpha (0.50f * gloom), 0.0f, 180.0f, juce::Colour (0xff20425e).withAlpha (0.0f), 0.0f, shelfTop, false));
                g.fillRect (getLocalBounds());
            }
            // light that has just come through the surface
            const auto y = state.water;
            juce::ColourGradient light (juce::Colour (0xffeaffff).withAlpha (0.62f), 0.0f, y - 2.0f, juce::Colour (0xffb8f6ff).withAlpha (0.0f), 0.0f, y + 26.0f, false);
            light.addColour (0.22, juce::Colour (0xff9deeff).withAlpha (0.30f));
            g.setGradientFill (light);
            g.fillRect (0.0f, y - 8.0f, w, 40.0f);
        }
        g.setColour (juce::Colour (0xff0b6fae).withAlpha (0.35f));
        g.strokePath (surface, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (0.0f, 2.0f));
        g.setColour (juce::Colours::white.withAlpha (0.92f));
        g.strokePath (surface, juce::PathStrokeType (1.7f));

        for (const auto& s : glints)
        {
            const auto life = s.age / 0.7f, r = 13.0f * s.size * std::sin (juce::MathConstants<float>::pi * std::sqrt (life)) + 0.5f;
            const Pt at (s.at.x, surfaceAt (s.at.x) + s.at.y);
            juce::Path star;
            star.addStar (at, 4, 0.10f * r, r, 0.0f);
            juce::ColourGradient halo (juce::Colours::white.withAlpha (0.55f * (1.0f - life)), at, juce::Colours::white.withAlpha (0.0f), at.translated (r, 0.0f), true);
            g.setGradientFill (halo);
            g.fillEllipse (round (at, r));
            g.setColour (juce::Colours::white.withAlpha (1.0f - 0.6f * life));
            g.fillPath (star);
        }
    }

private:
    void paintSunshine (juce::Graphics& g, float strength) const
    {
        const auto radius = 70.0f + 110.0f * strength;
        juce::ColourGradient glow (juce::Colour (0xfffffbe0).withAlpha (juce::jmin (1.0f, 1.1f * strength)), sun, juce::Colour (0xfffff0b0).withAlpha (0.0f), sun.translated (radius, 0.0f), true);
        glow.addColour (0.28, juce::Colour (0xfffff3b8).withAlpha (0.42f * strength));
        g.setGradientFill (glow);
        g.fillEllipse (round (sun, radius));
        // what a lens makes of it
        struct Ghost { float along, radius; juce::uint32 colour; float alpha; };
        static constexpr Ghost ghosts[] { { 0.42f, 7.0f, 0xffc8ff9a, 0.34f }, { 0.66f, 15.0f, 0xff9ae8ff, 0.24f }, { 0.86f, 5.0f, 0xffffffff, 0.36f }, { 1.22f, 24.0f, 0xffffd59a, 0.20f }, { 1.55f, 10.0f, 0xffb9a8ff, 0.28f } };
        const Pt towards (318.0f - sun.x, 106.0f - sun.y);
        for (const auto& ghost : ghosts)
        {
            const auto at = sun + towards * ghost.along;
            juce::ColourGradient disc (juce::Colour (ghost.colour).withAlpha (0.25f * ghost.alpha * strength), at, juce::Colour (ghost.colour).withAlpha (ghost.alpha * strength), at.translated (ghost.radius, 0.0f), true);
            g.setGradientFill (disc);
            g.fillEllipse (round (at, ghost.radius));
        }
    }

    static void paintRainbow (juce::Graphics& g, float strength)
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path open; // it stands behind the hills
        open.startNewSubPath (0.0f, 0.0f);
        for (float x = 0.0f; x <= (float) dewPointWidth; x += 6.0f)
            open.lineTo (x, 163.0f - 47.0f * bump (x, 158.0f, 150.0f) - 27.0f * bump (x, 598.0f, 104.0f) + 2.4f * std::sin (0.034f * x));
        open.lineTo ((float) dewPointWidth, 0.0f);
        open.closeSubPath();
        g.reduceClipRegion (open);
        const Pt centre (352.0f, 236.0f);
        constexpr juce::uint32 colours[] { 0xffff5a5a, 0xffffa640, 0xfffff05a, 0xff6ae86a, 0xff4ab4ff, 0xffa07aff };
        const auto bow = [&] (float radius, float width, float alpha, bool isUpsideDown)
        {
            for (int i = 0; i < 6; ++i)
            {
                g.setColour (juce::Colour (colours[isUpsideDown ? 5 - i : i]).withAlpha (alpha * strength));
                g.drawEllipse (round (centre, radius - width * (float) i), width + 0.4f);
            }
        };
        bow (196.0f, 3.6f, 0.36f, false);
        bow (226.0f, 3.0f, 0.16f * smooth (0.6f, 1.0f, strength), true); // a second one, at the very top
    }

    SharedArt art;
    PanelPicture deep { [this] (juce::Graphics& g) { drawPicture (g, art->deep); } }, gloomy { [this] (juce::Graphics& g) { drawPicture (g, art->gloomy); } };
};

//==============================================================================
/** Bubbles on their way up, behind the controls. */
class Fizz final : public juce::Component
{
public:
    Fizz() { setInterceptsMouseClicks (false, false); }

    struct Bubble { Pt at; float radius = 4.0f, wobble = 0.0f, age = 0.0f; };

    void add (float x, float y, float radius)
    {
        if (bubbles.size() < 70)
            bubbles.push_back ({ { juce::jlimit (8.0f, (float) dewPointWidth - 8.0f, x), y }, radius, chance.nextFloat() * 6.28f, 0.0f });
    }
    /** Returns where bubbles have reached the surface. */
    template <typename SurfaceAt, typename Popped>
    void rise (float seconds, SurfaceAt&& surfaceAt, Popped&& popped)
    {
        for (auto& b : bubbles)
        {
            repaint (areaOf (b));
            b.age += seconds;
            b.at.y -= seconds * (62.0f + 7.5f * b.radius) * smooth (-0.1f, 0.5f, b.age);
            repaint (areaOf (b));
        }
        bubbles.erase (std::remove_if (bubbles.begin(), bubbles.end(), [&] (const Bubble& b)
        {
            const bool isUp = b.at.y < surfaceAt (b.at.x) + b.radius;
            if (isUp)
                popped (b);
            return isUp;
        }), bubbles.end());
    }
    void clear()
    {
        for (const auto& b : bubbles)
            repaint (areaOf (b));
        bubbles.clear();
    }

    void paint (juce::Graphics& g) override
    {
        for (const auto& b : bubbles)
            if (g.getClipBounds().intersects (areaOf (b)))
                art->draw (g, Art::bubble, placeOf (b), 2.27f * b.radius * smooth (-0.05f, 0.12f, b.age), 0.92f);
    }

private:
    static Pt placeOf (const Bubble& b) { return b.at.translated (2.2f * std::sin (b.wobble + 5.0f * b.age), 0.0f); }
    static juce::Rectangle<int> areaOf (const Bubble& b) { return round (placeOf (b), 1.2f * b.radius + 2.0f).getSmallestIntegerContainer(); }

    std::vector<Bubble> bubbles;
    juce::Random chance { 9 };
    SharedArt art;
};

//==============================================================================
/** The birds: one on the name, one on the duck. */
class Birds final : public juce::Component
{
public:
    Birds() { setInterceptsMouseClicks (false, false); }

    struct Bird { bool isThere = false; Pt feet; float size = 1.0f, singing = 0.0f; };
    std::array<Bird, 2> birds;
    struct Note { Pt at; float age = 0.0f; bool isLeft = false; };
    std::vector<Note> notes;

    void sing (int which)
    {
        birds[(size_t) which].singing = 1.0f;
        if (birds[(size_t) which].isThere && notes.size() < 12)
            notes.push_back ({ birds[(size_t) which].feet.translated (which == 0 ? 17.0f : -15.0f, -24.0f), 0.0f, which == 1 });
        repaint();
    }
    void pass (float seconds)
    {
        const bool moves = birds[0].singing > 0.0f || birds[1].singing > 0.0f || ! notes.empty();
        for (auto& b : birds)
            b.singing = juce::jmax (0.0f, b.singing - 7.0f * seconds);
        for (auto& n : notes)
            n.age += seconds;
        notes.erase (std::remove_if (notes.begin(), notes.end(), [] (const Note& n) { return n.age > 1.1f; }), notes.end());
        if (moves)
            repaint();
    }
    void place (int which, bool isThere, Pt feet, float size)
    {
        auto& b = birds[(size_t) which];
        if (b.isThere == isThere && b.feet == feet && juce::exactlyEqual (b.size, size))
            return;
        repaint (areaOf (b));
        b.isThere = isThere;
        b.feet = feet;
        b.size = size;
        repaint (areaOf (b));
    }
    void calm()
    {
        if (birds[0].singing > 0.0f || birds[1].singing > 0.0f || ! notes.empty())
            repaint();
        notes.clear();
        for (auto& b : birds)
            b.singing = 0.0f;
    }

    void paint (juce::Graphics& g) override
    {
        for (int i = 0; i < 2; ++i)
            if (const auto& b = birds[(size_t) i]; b.isThere)
                art->draw (g, (i == 0 ? Art::bluebird : Art::robin) + (b.singing > 0.25f ? 1 : 0), b.feet.translated (0.0f, (-14.6f - 2.5f * b.singing) * b.size), 44.0f * b.size);
        for (const auto& n : notes) // what they sing
        {
            const auto fade = 1.0f - n.age / 1.1f;
            const auto at = n.at.translated ((n.isLeft ? -1.0f : 1.0f) * (16.0f * n.age + 3.0f * std::sin (6.0f * n.age)), -17.0f * n.age);
            juce::Path quaver;
            quaver.addEllipse (Rect (5.0f, 3.8f).withCentre (at));
            quaver.addRectangle (at.x + 1.6f, at.y - 10.0f, 1.0f, 10.0f);
            quaver.addQuadrilateral (at.x + 2.6f, at.y - 10.0f, at.x + 6.0f, at.y - 6.6f, at.x + 5.6f, at.y - 3.4f, at.x + 2.6f, at.y - 6.6f);
            g.setColour (navy.withAlpha (0.45f * fade));
            g.fillPath (quaver, juce::AffineTransform::translation (0.6f, 0.9f));
            g.setColour (juce::Colours::white.withAlpha (fade));
            g.fillPath (quaver);
        }
    }

private:
    static juce::Rectangle<int> areaOf (const Bird& b) { return Rect (50.0f * b.size, 50.0f * b.size).withCentre (b.feet.translated (0.0f, -16.0f * b.size)).getSmallestIntegerContainer(); }
    SharedArt art;
};

//==============================================================================
/** A knob: a ball of glass, filled up to its setting. */
struct OrbKnob final : BoardSlider
{
    OrbKnob (juce::RangedAudioParameter& param, const KnobSpec& spec, bool isLarge, int liquidTile, juce::Colour colourOfRing, bool fromMiddle)
        : BoardSlider (spec.name), radius (isLarge ? 27.0f : 19.5f), tile (liquidTile), ring (colourOfRing), start (fromMiddle ? 0.5f : 0.0f), format (spec.format), attachment (param, *this)
    {
        setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
        level = (float) getValue();
    }

    static constexpr int height = 100, middleY = 36;
    Pt middle() const { return { 0.5f * (float) getWidth(), (float) middleY }; }
    float ringRadius() const { return radius + (radius > 22.0f ? 4.6f : 4.0f); }
    void resized() override
    {
        BoardSlider::resized();
        getProperties().set ("modRing", juce::String (middle().x) + " " + juce::String (middle().y) + " " + juce::String (ringRadius() + 1.0f));
    }
    bool hitTest (int x, int y) override { return middle().getDistanceFrom ({ (float) x, (float) y }) < radius + 7.0f; }

    /** The liquid goes where the knob is, wherever an LFO has it, and takes a moment to calm down. */
    void slosh (float target, float seconds)
    {
        const auto moved = target - level;
        const bool isStill = std::abs (moved) < 0.0008f && std::abs (tilt) < 0.004f && std::abs (tilting) < 0.03f;
        if (isStill)
        {
            if (! juce::exactlyEqual (level, target) || ! juce::exactlyEqual (tilt, 0.0f))
            {
                level = target;
                tilt = tilting = 0.0f;
                repaint();
            }
            return;
        }
        level += moved * juce::jmin (1.0f, 14.0f * seconds);
        tilting += juce::jlimit (-0.5f, 0.5f, moved) * 260.0f * seconds;
        for (int i = 0; i < 4; ++i) // (a spring: about two and a half swings a second)
        {
            tilting += (-250.0f * tilt - 7.0f * tilting) * 0.25f * seconds;
            tilt = juce::jlimit (-0.42f, 0.42f, tilt + tilting * 0.25f * seconds);
        }
        repaint();
    }
    void settle (float target)
    {
        if (juce::exactlyEqual (level, target) && juce::exactlyEqual (tilt, 0.0f))
            return;
        level = target;
        tilt = tilting = 0.0f;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto turn = getRotaryParameters();
        const auto angleOf = [&] (float v) { return turn.startAngleRadians + v * (turn.endAngleRadians - turn.startAngleRadians); };
        const auto v = (float) getValue();
        const auto at = middle();
        const auto arc = [&] (float from, float to, juce::Colour c, float width)
        {
            juce::Path p;
            p.addCentredArc (at.x, at.y, ringRadius(), ringRadius(), 0.0f, angleOf (juce::jmin (from, to)), angleOf (juce::jmax (from, to)), true);
            g.setColour (c);
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        arc (0.0f, 1.0f, juce::Colours::white.withAlpha (0.75f), 4.4f);
        arc (0.0f, 1.0f, navy.withAlpha (0.20f), 2.8f);
        if (std::abs (v - start) > 0.004f)
            arc (start, v, ring, 3.2f);

        const auto size = 72.0f * radius / 27.0f, inner = 0.93f * radius;
        art->draw (g, Art::emptyOrb, at, size);
        if (level > 0.004f)
        {
            const auto full = juce::jlimit (0.0f, 1.0f, level), down = inner * (1.0f - 2.0f * (0.035f + 0.95f * full));
            const auto half = std::sqrt (juce::jmax (0.0f, inner * inner - down * down));
            const auto tilted = juce::AffineTransform::rotation (tilt).translated (at);
            const auto lid = Rect (2.0f * half, 0.30f * half + 0.6f).withCentre ({ 0.0f, down });
            {
                juce::Graphics::ScopedSaveState save (g);
                juce::Path liquid;
                liquid.addRectangle (-1.5f * radius, down, 3.0f * radius, 3.0f * radius);
                liquid.addEllipse (lid);
                liquid.setUsingNonZeroWinding (true);
                g.reduceClipRegion (liquid, tilted);
                art->draw (g, tile, at, size);
            }
            if (full < 0.985f) // the surface, seen a little from above
            {
                juce::Path top;
                top.addEllipse (lid);
                g.setColour (ring.brighter (0.9f).withAlpha (0.72f));
                g.fillPath (top, tilted);
                g.setColour (juce::Colours::white.withAlpha (0.75f));
                g.strokePath (top, juce::PathStrokeType (0.8f), tilted);
            }
        }
        art->draw (g, Art::orbShine, at, size);
        if (isMouseOverOrDragging())
        {
            g.setColour (juce::Colours::white.withAlpha (0.13f));
            g.fillEllipse (round (at, radius));
        }
        const auto dot = at.getPointOnCircumference (ringRadius(), angleOf (v));
        g.setColour (navy.withAlpha (0.85f));
        g.fillEllipse (round (dot, 3.9f));
        g.setColour (juce::Colours::white);
        g.fillEllipse (round (dot, 2.6f));

        g.setColour (navy);
        g.setFont (lettering (radius > 22.0f ? 17.5f : 16.0f));
        g.drawText (getName(), Rect (-10.0f, 68.0f, (float) getWidth() + 20.0f, 17.0f), juce::Justification::centred);
        g.setFont (lettering (14.0f, Weight::medium));
        g.setColour (navy.withAlpha (0.86f));
        g.drawText (format (v), Rect (-10.0f, 83.0f, (float) getWidth() + 20.0f, 15.0f), juce::Justification::centred);
    }

    const float radius;
    const int tile;
    const juce::Colour ring;
    const float start;
    float level = 0.0f, tilt = 0.0f, tilting = 0.0f;
    std::function<juce::String (float)> format;
    SharedArt art;
    juce::SliderParameterAttachment attachment;
};

//==============================================================================
/** Tide is a rubber duck: drag it up, and the water comes with it. */
struct Duck final : BoardSlider
{
    Duck (juce::RangedAudioParameter& param, const KnobSpec& spec) : BoardSlider (spec.name), format (spec.format), attachment (param, *this)
    {
        getProperties().set ("knobStyle", "fader"); // (which gives the slider the room at its ends that it's told to)
        getProperties().set ("faderIndent", indent);
        setSliderStyle (juce::Slider::LinearVertical);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        setSliderSnapsToMousePosition (false);
        setMouseDragSensitivity (juce::roundToInt (lowWater - highWater)); // it stays under the mouse
        setDoubleClickReturnValue (true, spec.defaultValue);
        setTooltip (spec.name + ": " + spec.help);
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        setBounds (juce::roundToInt (duckAt) - 116, juce::roundToInt (highWater) - indent, 160, juce::roundToInt (lowWater - highWater) + 2 * indent);
    }

    // a slider without a text box doesn't notice a new LookAndFeel by itself, which decides about the room at its ends
    void lookAndFeelChanged() override { BoardSlider::lookAndFeelChanged(); resized(); }
    void parentHierarchyChanged() override { BoardSlider::parentHierarchyChanged(); resized(); }

    /** Where the water stands at a setting, on the panel. */
    static float waterAt (float v) { return lowWater + (highWater - lowWater) * v; }

    /** water: where the surface is, on the panel; lean: how steep it is there. */
    void float_ (float water, float lean)
    {
        if (std::abs (water - floats) < 0.05f && std::abs (lean - leans) < 0.002f)
            return;
        repaint();
        floats = water;
        leans = lean;
    }

    Pt middle() const { return { duckAt - (float) getX(), floats - (float) getY() - 0.16f * duckSize }; }
    bool hitTest (int x, int y) override { return middle().getDistanceFrom ({ (float) x, (float) y }) < 0.42f * duckSize; }

    void paint (juce::Graphics& g) override
    {
        const auto at = middle();
        const auto surface = floats - (float) getY();
        juce::Graphics::ScopedSaveState save (g);
        {
            juce::Graphics::ScopedSaveState above (g);
            g.addTransform (juce::AffineTransform::rotation (leans, at.x, surface));
            for (const bool isUnder : { true, false })
            {
                juce::Graphics::ScopedSaveState part (g);
                g.reduceClipRegion (isUnder ? Rect (0.0f, surface, (float) getWidth(), 60.0f).toNearestInt() : Rect (0.0f, surface - 90.0f, (float) getWidth(), 90.0f).toNearestInt());
                art->draw (g, Art::duck, at, duckSize, isUnder ? 0.40f : 1.0f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.8f)); // the ring it makes in the water
            g.drawEllipse (Rect (46.0f, 5.0f).withCentre ({ at.x + 1.0f, surface + 0.8f }), 1.1f);
        }
        g.setFont (lettering (15.5f));
        const auto label = Rect (0.0f, surface + 3.5f, at.x - 32.0f, 17.0f);
        drawOnWater (g, getName() + "  " + format ((float) getValue()), label, juce::Justification::centredRight);
    }

    static constexpr int indent = 52;
    float floats = lowWater, leans = 0.0f;
    std::function<juce::String (float)> format;
    SharedArt art;
    juce::SliderParameterAttachment attachment;
};

//==============================================================================
/** One position of a selector: an icon on the dock, or a glass key. */
struct Choice final : juce::Component, juce::SettableTooltipClient
{
    Choice (juce::RangedAudioParameter& param, const juce::String& name, juce::String words, const juce::String& tip, int which, int howMany, int iconTile)
        : juce::Component (name), text (std::move (words)), choice (which), count (howMany), icon (iconTile),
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

    /** A note has been struck on it. */
    void hop() { if (lit) { height = 1.0f; repaint(); } }
    void pass (float seconds)
    {
        if (height <= 0.0f)
            return;
        height = juce::jmax (0.0f, height - 5.0f * seconds);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat();
        if (icon < 0)
        {
            const auto key = area.withTrimmedBottom (3.0f).reduced (1.0f, 0.0f).translated (0.0f, isMouseButtonDown() ? 1.0f : 0.0f);
            drawGel (g, key, aqua, lit, 8.0f);
            g.setFont (lettering (15.5f));
            g.setColour (lit ? navy : navy.withAlpha (isMouseOver() ? 1.0f : 0.80f));
            g.drawText (text, key.translated (0.0f, 0.5f), juce::Justification::centred);
            return;
        }
        if (lit || isMouseOver())
        {
            const auto plate = area.reduced (1.5f, 0.5f);
            juce::ColourGradient glass (juce::Colours::white.withAlpha (lit ? 0.92f : 0.45f), 0.0f, plate.getY(), juce::Colour (0xffbdefff).withAlpha (lit ? 0.75f : 0.25f), 0.0f, plate.getBottom(), false);
            g.setGradientFill (glass);
            g.fillRoundedRectangle (plate, 9.0f);
            g.setColour (lit ? aqua : juce::Colours::white.withAlpha (0.8f));
            g.drawRoundedRectangle (plate, 9.0f, lit ? 1.6f : 1.0f);
        }
        const auto up = 4.0f * std::sin (juce::MathConstants<float>::pi * height);
        art->draw (g, icon, { area.getCentreX(), 19.0f - up }, lit ? 41.0f : 37.0f, lit || isMouseOver() ? 1.0f : 0.80f);
        g.setFont (lettering (13.0f, lit ? Weight::bold : Weight::demi));
        g.setColour (navy.withAlpha (lit ? 1.0f : 0.84f));
        g.drawText (text, area.withTop (area.getBottom() - 15.0f).expanded (6.0f, 0.0f), juce::Justification::centred);
    }

    const juce::String text;
    const int choice, count, icon;
    bool lit = false;
    float height = 0.0f;
    SharedArt art;
    juce::ParameterAttachment attachment;
};

//==============================================================================
/** A stomp switch: a capsule of gel that lights up. */
struct Capsule final : juce::Component, juce::SettableTooltipClient
{
    enum Kind { onOff, momentary };
    enum Sign { power, wave, hourglass };

    Capsule (juce::RangedAudioParameter& param, const juce::String& name, juce::String words, const juce::String& tip, juce::Colour c, Kind k, Sign s)
        : juce::Component (name), text (std::move (words)), colour (c), kind (k), sign (s),
          attachment (param, [this] (float v) { if (const bool now = (v >= 0.5f) != (kind == onOff); std::exchange (lit, now) != now) repaint(); })
    {
        setTooltip (tip);
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        attachment.sendInitialUpdate();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (openedModMenu (*this, e))
            return;
        pressed = true;
        attachment.setValueAsCompleteGesture (kind == onOff ? (lit ? 1.0f : 0.0f) : 1.0f); // (the board's switch says "bypassed")
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (std::exchange (pressed, false) && kind == momentary)
            attachment.setValueAsCompleteGesture (0.0f);
        repaint();
    }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f, 2.0f).withTrimmedBottom (2.5f);
        if (lit)
        {
            for (const auto& [grow, alpha] : { std::pair { 2.0f, 0.22f }, { 1.0f, 0.30f } })
            {
                g.setColour (colour.brighter (0.8f).withAlpha (alpha));
                g.fillRoundedRectangle (r.expanded (grow), 0.5f * r.getHeight() + grow);
            }
        }
        r = r.translated (0.0f, pressed ? 1.2f : 0.0f);
        const bool bright = lit || kind == momentary;
        drawGel (g, r, isMouseOver() ? colour.brighter (0.12f) : colour, bright, 0.5f * r.getHeight());

        g.setFont (lettering (18.0f, Weight::bold));
        const auto width = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text), whole = width + 26.0f;
        const auto left = r.getCentreX() - 0.5f * whole;
        const auto ink = bright ? juce::Colours::white : navy.withAlpha (0.75f);
        const auto symbol = signAt ({ left + 8.0f, r.getCentreY() });
        const auto words = Rect (left + 24.0f, r.getY(), width + 8.0f, r.getHeight());
        if (bright)
        {
            g.setColour (colour.darker (1.4f).withAlpha (0.65f));
            g.fillPath (symbol, juce::AffineTransform::translation (0.0f, 1.2f));
            g.drawText (text, words.translated (0.0f, 1.2f), juce::Justification::centredLeft);
        }
        g.setColour (ink);
        g.fillPath (symbol);
        g.drawText (text, words, juce::Justification::centredLeft);
    }

private:
    juce::Path signAt (Pt at) const
    {
        juce::Path p, lines;
        const juce::PathStrokeType pen (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        switch (sign)
        {
            case power:
                lines.addCentredArc (at.x, at.y + 0.5f, 6.4f, 6.4f, 0.0f, 0.62f, juce::MathConstants<float>::twoPi - 0.62f, true);
                lines.startNewSubPath (at.x, at.y - 7.6f);
                lines.lineTo (at.x, at.y - 0.4f);
                break;
            case wave: // the sun
                for (int i = 0; i < 8; ++i)
                {
                    lines.startNewSubPath (at.getPointOnCircumference (6.4f, 0.7854f * (float) i));
                    lines.lineTo (at.getPointOnCircumference (8.4f, 0.7854f * (float) i));
                }
                pen.createStrokedPath (p, lines);
                p.addEllipse (round (at, 3.9f));
                return p;
            case hourglass:
                p.addTriangle (at.x - 6.0f, at.y - 7.6f, at.x + 6.0f, at.y - 7.6f, at.x, at.y + 0.6f);
                p.addTriangle (at.x - 6.0f, at.y + 7.6f, at.x + 6.0f, at.y + 7.6f, at.x, at.y - 0.6f);
                return p;
        }
        pen.createStrokedPath (p, lines);
        return p;
    }

    const juce::String text;
    const juce::Colour colour;
    const Kind kind;
    const Sign sign;
    bool lit = false, pressed = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
/** What happens to a window whose program has stopped responding: it goes pale. */
struct Veil final : juce::Component
{
    Veil() { setInterceptsMouseClicks (false, false); }

    void set (float strength, double clock)
    {
        if (juce::exactlyEqual (strength, alpha) && strength <= 0.0f)
            return;
        alpha = strength;
        turn = (float) std::fmod (clock * 1.1, 1.0);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (alpha <= 0.0f)
            return;
        g.setColour (juce::Colours::white.withAlpha (0.56f * alpha));
        g.fillPath (bodyShape());
        // the ring that goes round while you wait
        const Pt at (330.0f, 118.0f);
        constexpr int parts = 40;
        for (int i = 0; i < parts; ++i)
        {
            const auto t = (float) i / (float) parts;
            juce::Path p;
            const auto from = juce::MathConstants<float>::twoPi * (turn + t);
            p.addCentredArc (at.x, at.y, 21.0f, 21.0f, 0.0f, from, from + 0.20f, true);
            g.setColour (juce::Colour (0xff8ff0ff).interpolatedWith (juce::Colour (0xff0878c8), t).withAlpha (alpha * (0.12f + 0.88f * t)));
            g.strokePath (p, juce::PathStrokeType (7.0f));
        }
        g.setColour (juce::Colours::white.withAlpha (0.75f * alpha));
        g.drawEllipse (round (at.translated (0.0f, -0.6f), 22.6f), 1.2f);
    }

    float alpha = 0.0f, turn = 0.0f;
};

//==============================================================================
class DewPointFace final : public juce::Component, private juce::Timer
{
public:
    DewPointFace (PedalProcessor& p, int slotIndex)
        : processor (p), slot (slotIndex), specs (getPedalTypes()[(size_t) findPedalType ("dewpoint")].info.knobs)
    {
        setInterceptsMouseClicks (false, true); // empty panel = drag the pedal
        setSize (dewPointWidth, dewPointHeight);
        addAndMakeVisible (scene);
        scene.setBounds (0, 0, dewPointWidth, (int) shelfTop);
        addAndMakeVisible (title);
        title.setBounds (0, 0, 470, 96);
        addAndMakeVisible (fizz);
        fizz.setBounds (getLocalBounds());

        struct Place { int knob; float x; int tile; juce::Colour ring; };
        for (const auto& k : { Place { D::glass, 56.0f, Art::aquaOrb, juce::Colour (0xff0fb2cc) }, { D::dew, 134.0f, Art::blueOrb, juce::Colour (0xff1677e8) },
                               { D::sky, 212.0f, Art::eveningOrb, juce::Colour (0xff7078ea) }, { D::optimism, 292.0f, Art::sunnyOrb, sunny },
                               { D::gloss, 368.0f, Art::grassOrb, leaf }, { D::ripple, 430.0f, Art::grassOrb, leaf }, { D::birds, 491.0f, Art::grassOrb, leaf },
                               { D::mix, 550.0f, Art::grassOrb, leaf }, { D::volume, 609.0f, Art::grassOrb, leaf } })
        {
            const bool large = k.knob <= D::optimism;
            knobs.push_back (std::make_unique<OrbKnob> (paramFor (k.knob), specs[(size_t) k.knob], large, k.tile, k.ring, k.knob == D::optimism));
            knobAt.push_back (k.knob);
            auto& knob = *knobs.back();
            setModTarget (knob, ModTarget::knob (slot, k.knob));
            addAndMakeVisible (knob);
            const int width = large ? 78 : 60;
            knob.setBounds (juce::roundToInt (k.x) - width / 2, 262 - OrbKnob::middleY, width, OrbKnob::height);
        }

        static constexpr const char* malletTips[] { "a digital bell, the sort that every computer made in 2007.", "steel tongues on a wooden box, played with the thumbs.", "wooden bars and a soft mallet.",
                                                    "a comb of small steel teeth.", "a short, bright synthesiser pluck." };
        for (int i = 0; i < D::numMallets; ++i)
        {
            const auto& name = specs[D::mallet].rotaryNames[(size_t) i];
            addChoice (D::mallet, i, D::numMallets, name, "Mallet, " + name + ": " + malletTips[i], { 20 + 63 * i, 334, 62, 53 }, Art::firstMallet + i);
        }
        static constexpr const char* dripTips[] { "the drops fall whenever they like.", "drops on every eighth note at most, in step with the song.", "drops on sixteenth notes.", "drops on eighth-note triplets." };
        for (int i = 0; i < D::numDrippings; ++i)
        {
            const auto& name = specs[D::drip].rotaryNames[(size_t) i];
            addChoice (D::drip, i, D::numDrippings, name, "Drip, " + name + ": " + dripTips[i], { 394 + 61 * i, 344, 58, 35 }, -1);
        }

        const auto addStomp = [this] (juce::RangedAudioParameter& param, int target, const juce::String& name, const juce::String& words, const juce::String& tip, juce::Colour c, Capsule::Kind kind, Capsule::Sign sign, juce::Rectangle<int> area)
        {
            stomps.push_back (std::make_unique<Capsule> (param, name, words, tip, c, kind, sign));
            setModTarget (*stomps.back(), target);
            addAndMakeVisible (*stomps.back());
            stomps.back()->setBounds (area);
        };
        addStomp (*processor.apvts.getParameter (PedalProcessor::bypassParamId (slot)), ModTarget::onOff (slot), "Pedal", "On", "On: switches the whole pedal in and out.", juce::Colour (0xff46a80e), Capsule::onOff, Capsule::power, { 66, 399, 150, 46 });
        addStomp (paramFor (D::hello), ModTarget::knob (slot, D::hello), "Hello", "Hello", "Hello: " + specs[D::hello].help, juce::Colour (0xff0f86dc), Capsule::momentary, Capsule::wave, { 234, 399, 162, 46 });
        addStomp (paramFor (D::hang), ModTarget::knob (slot, D::hang), "Hang", "Hang (hold)", "Hang: " + specs[D::hang].help, juce::Colour (0xffe0481c), Capsule::momentary, Capsule::hourglass, { 414, 399, 184, 46 });

        duck = std::make_unique<Duck> (paramFor (D::tide), specs[D::tide]);
        setModTarget (*duck, ModTarget::knob (slot, D::tide));
        addAndMakeVisible (*duck);
        addAndMakeVisible (birds);
        birds.setBounds (0, 0, dewPointWidth, (int) shelfTop);
        addAndMakeVisible (veil);
        veil.setBounds (getLocalBounds());

        for (int i = 0; i < 70; ++i) // so that there's something in the water from the start
            idle (1.0f / 30.0f);
        refresh (0.0f);
        startTimerHz (30);
    }

private:
    juce::RangedAudioParameter& paramFor (int knob) const { return *processor.apvts.getParameter (PedalProcessor::knobParamId (slot, knob)); }

    void addChoice (int knob, int which, int howMany, const juce::String& words, const juce::String& tip, juce::Rectangle<int> area, int icon)
    {
        choices.push_back (std::make_unique<Choice> (paramFor (knob), specs[(size_t) knob].name + " " + juce::String (which + 1), words, tip, which, howMany, icon));
        auto& choice = *choices.back();
        setModTarget (choice, ModTarget::knob (slot, knob), which < howMany - 1); // (one badge for the row, at its end)
        addAndMakeVisible (choice);
        choice.setBounds (area);
    }

    /** Where a control is, wherever an LFO has it. */
    float placeOf (int knob) const
    {
        const auto target = ModTarget::knob (slot, knob);
        if (auto* parent = findParentComponentOfClass<BoardComponent>())
            return parent->getModulation().getMovedValue (target);
        return processor.getTargetParam (target)->getValue(); // (posing for its picture in the browser)
    }
    bool isHeld (int knob) const
    {
        const auto target = ModTarget::knob (slot, knob);
        return (processor.getTargetParam (target)->getValue() >= 0.5f) != processor.isFlipped (target);
    }
    bool isOn() const
    {
        const auto target = ModTarget::onOff (slot);
        return (processor.getTargetParam (target)->getValue() < 0.5f) != processor.isFlipped (target);
    }

    static float acrossFrom (float pan) { return 330.0f + 300.0f * pan; }

    void happen (const D::Event& e)
    {
        const auto x = acrossFrom (e.pan) + 14.0f * (chance.nextFloat() - 0.5f);
        switch (e.what)
        {
            case D::glassNote:
                scene.glints.push_back ({ { x, -3.0f - 22.0f * chance.nextFloat() }, 0.0f, juce::jlimit (0.7f, 1.25f, 1.1f - 0.22f * std::log2 (e.hz / 900.0f)) });
                for (auto& c : choices)
                    if (c->icon >= 0)
                        c->hop();
                break;
            case D::waterDrop: // it hits the surface, and its bubble comes up
                scene.rings.push_back ({ x, juce::jlimit (2.0f, 5.5f, 3400.0f / e.hz), 0.0f });
                fizz.add (x, 395.0f + 45.0f * chance.nextFloat(), juce::jlimit (2.6f, 10.0f, 5600.0f / e.hz));
                break;
            case D::deepBubble:
                fizz.add (x, 446.0f, juce::jlimit (8.0f, 17.0f, 3000.0f / e.hz));
                break;
            case D::leftBird:
                birds.sing (0);
                break;
            case D::rightBird:
                birds.sing (1);
                break;
            case D::greetings:
                scene.flash = 1.0f;
                for (int i = 0; i < 26; ++i)
                    fizz.add (40.0f + 580.0f * chance.nextFloat(), 360.0f + 90.0f * chance.nextFloat(), 3.0f + 8.0f * chance.nextFloat() * chance.nextFloat());
                break;
            case D::nothingYet:
                break;
        }
    }

    /** While Logic isn't running the plugin, a bubble comes up now and then. */
    void idle (float seconds)
    {
        if (chance.nextFloat() < 1.6f * seconds)
            fizz.add (30.0f + 600.0f * chance.nextFloat(), 446.0f, 2.6f + 7.0f * chance.nextFloat() * chance.nextFloat());
        fizz.rise (seconds, [this] (float x) { return scene.surfaceAt (x); }, [] (const Fizz::Bubble&) {});
    }

    void refresh (float seconds)
    {
        const bool on = isOn();
        auto& s = scene.state;
        const auto water = Duck::waterAt (placeOf (D::tide)), mood = D::moodOf (placeOf (D::optimism));
        const auto name = juce::String ("Dew Point") + (on && (isHeld (D::hang) || stuckness > 0.5f) ? " (Not Responding)" : "");
        if (std::exchange (titleNow, name) != name)
            title.refresh (title.getLocalBounds());
        const bool changed = s.on != on || std::abs (s.water - water) > 0.05f || std::abs (s.mood - mood) > 0.003f;
        s.on = on;
        s.water = water;
        s.mood = mood;
        if (! on) // everything stands still, always in the same way
        {
            const bool wasMoving = s.clock > 0.0 || s.loud > 0.0f || ! scene.rings.empty() || ! scene.glints.empty() || scene.flash > 0.0f;
            s.clock = 0.0;
            s.loud = scene.flash = 0.0f;
            scene.rings.clear();
            scene.glints.clear();
            fizz.clear();
            birds.calm();
            for (size_t i = 0; i < knobs.size(); ++i)
                knobs[i]->settle (placeOf (knobAt[i]));
            for (auto& c : choices)
                c->pass (10.0f);
            veil.set (0.0f, 0.0);
            if (wasMoving || changed)
                scene.repaint();
        }
        else
        {
            for (size_t i = 0; i < knobs.size(); ++i)
                knobs[i]->slosh (placeOf (knobAt[i]), seconds);
            for (auto& c : choices)
                c->pass (seconds);
            birds.pass (seconds);
            const bool hangs = isHeld (D::hang) || stuckness > 0.5f;
            veil.set (juce::jlimit (0.0f, 1.0f, veil.alpha + (hangs ? 6.0f : -4.0f) * juce::jmax (0.02f, seconds)), clock);
            if (seconds > 0.0f || changed)
                scene.repaint();
        }

        const auto lift = scene.surfaceAt (duckAt), lean = (scene.surfaceAt (duckAt + 14.0f) - scene.surfaceAt (duckAt - 14.0f)) / 28.0f;
        duck->float_ (lift, 0.9f * lean);
        const auto song = placeOf (D::birds);
        birds.place (0, song >= 0.05f, { 124.0f, 35.0f }, 0.92f);
        birds.place (1, song >= 0.4f, Pt (duckAt - 0.095f * duckSize, lift - 0.475f * duckSize), 0.74f);
    }

    void timerCallback() override
    {
        const auto seconds = 1.0f / 30.0f;
        const auto count = processor.getBlockCount();
        quietFor = std::exchange (lastCount, count) != count ? 0.0 : quietFor + seconds;
        const bool isRunning = quietFor < 0.4, on = isOn();
        if (getPeer() != nullptr && ! isShowing())
        {
            seen = -1;
            return; // behind another window
        }

        const auto light = [this] (int i) { return processor.getPedalLight (slot, i); };
        if (! on)
        {
            seen = -1;
            stuckness = 0.0f;
            refresh (seconds);
            return;
        }
        stuckness = isRunning ? light (D::stuckness) : 0.0f;
        const bool isFrozen = stuckness > 0.5f && stuckness < 1.5f;
        if (const int number = juce::roundToInt (light (D::eventNumber)); seen < 0 || ! isRunning)
            seen = number;
        else if (! isFrozen) // (what happens while it hangs is seen when it comes back, all at once)
        {
            if ((number - seen + D::countTo) % D::countTo > D::eventsKept)
                seen = (number - D::eventsKept + D::countTo) % D::countTo;
            for (; seen != number; seen = (seen + 1) % D::countTo)
                happen (D::eventFrom (light, seen));
        }

        if (isFrozen)
        {
            clock += seconds;
            refresh (0.0f); // only the ring goes round
            veil.set (juce::jmin (1.0f, veil.alpha + 6.0f * seconds), clock);
            return;
        }
        clock += seconds;
        auto& s = scene.state;
        s.clock += seconds;
        const auto playing = isRunning ? juce::jmin (1.0f, 5.0f * light (D::sounding)) : 0.0f;
        s.loud += (playing > s.loud ? 0.35f : 0.06f) * (playing - s.loud);
        scene.pass (seconds);
        if (isRunning)
            fizz.rise (seconds, [this] (float x) { return scene.surfaceAt (x); }, [this] (const Fizz::Bubble& b) { if (b.radius > 6.0f) scene.rings.push_back ({ b.at.x, 0.22f * b.radius, 0.0f }); });
        else
            idle (seconds);
        if (s.mood < -0.15f && chance.nextFloat() < -0.5f * s.mood)
            scene.rings.push_back ({ 660.0f * chance.nextFloat(), 1.3f, 0.0f });
        refresh (seconds);
    }

    void drawTitle (juce::Graphics& g) const
    {
        const auto isHanging = titleNow.containsChar ('(');
        juce::GlyphArrangement name;
        name.addLineOfText (lettering (47.0f), "Dew Point", 18.0f, 63.0f);
        if (isHanging)
            name.addLineOfText (lettering (23.0f), "(Not Responding)", 24.0f + name.getBoundingBox (0, -1, true).getWidth(), 62.0f);
        juce::Path letters;
        name.createPath (letters);
        juce::DropShadow (juce::Colour (0xff03305f).withAlpha (0.85f), 9, { 0, 2 }).drawForPath (g, letters);
        const auto area = letters.getBounds();
        juce::ColourGradient shine (juce::Colours::white, 0.0f, area.getY(), juce::Colour (0xffc4ecff), 0.0f, area.getBottom(), false);
        shine.addColour (0.50, juce::Colour (0xfff6fdff));
        shine.addColour (0.52, juce::Colour (0xffd3f1ff));
        g.setGradientFill (shine);
        g.fillPath (letters);
        g.setFont (lettering (14.5f));
        drawOnWater (g, "Jonah Audio", { 21.0f, 71.0f, 120.0f, 16.0f }, juce::Justification::centredLeft, juce::Colours::white, juce::Colour (0xff03305f));
    }

    PedalProcessor& processor;
    const int slot;
    const std::vector<KnobSpec>& specs;
    Scene scene;
    juce::String titleNow { "Dew Point" };
    PanelPicture title { [this] (juce::Graphics& g) { drawTitle (g); } };
    Fizz fizz;
    std::vector<std::unique_ptr<OrbKnob>> knobs;
    std::vector<int> knobAt; // which knob each of them is
    std::vector<std::unique_ptr<Choice>> choices;
    std::vector<std::unique_ptr<Capsule>> stomps;
    std::unique_ptr<Duck> duck;
    Birds birds;
    Veil veil;

    juce::Random chance { 4 };
    uint32_t lastCount = 0;
    int seen = -1;
    double clock = 0.0, quietFor = 1.0;
    float stuckness = 0.0f;
};
} // namespace

std::unique_ptr<juce::Component> makeDewPointFace (PedalProcessor& p, int slot) { return std::make_unique<DewPointFace> (p, slot); }

void drawDewPointBackdrop (juce::Graphics& g)
{
    SharedArt art;
    drawPicture (g, art->base);

    // a line across the shelf, and the tray that the icons stand on
    for (const auto& [y, c] : { std::pair { 329.0f, navy.withAlpha (0.16f) }, { 330.0f, juce::Colours::white.withAlpha (0.65f) } })
    {
        g.setColour (c);
        g.fillRect (Rect (26.0f, y, 608.0f, 1.0f));
    }
    g.setColour (navy);
    g.setFont (lettering (16.0f));
    g.drawText ("Drip", Rect (344.0f, 352.0f, 44.0f, 18.0f), juce::Justification::centredRight);
}
} // namespace pe
