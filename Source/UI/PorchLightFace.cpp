#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/PorchLight.h"

#include <BinaryData.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <vector>

namespace pe
{
namespace
{
using P = PorchLight;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xffe9efcf);
        l.enamelBottom = juce::Colour (0xffa9c594);
        l.edge = juce::Colour (0xff5f7f55);
        l.ink = juce::Colour (0xff14332a);
        l.softInk = juce::Colour (0xff35584a);
        l.key = juce::Colour (0xfff6f8e6);
        l.keyInk = juce::Colour (0xff14332a);
        l.knob = juce::Colour (0xff17443a);
        l.cap = juce::Colour (0xff256053);
        l.pointer = juce::Colour (0xfffff3c4);
        l.track = juce::Colour (0xff87a67a);
        l.arc = juce::Colour (0xffd8502c);
        l.nameInk = juce::Colour (0xfff6f3dd);
        l.nameShade = juce::Colour (0xcc0a221d);
        l.typeface = "Avenir Next Condensed";
        l.typefaceStyle = juce::Font::bold;
        l.nameSize = 15.5f;
        l.settingSize = 14.0f;
        l.lettering = BinaryData::name_porchlight_png;
        l.letteringSize = BinaryData::name_porchlight_pngSize;
        return l;
    }();
    return s;
}

//==============================================================================
// Everything is measured on the picture: 636 x 248, its corner at 0, 0.

constexpr int sceneHeight = 248;
constexpr float width = (float) livingSceneWidth, height = (float) sceneHeight;
constexpr float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;
const Pt lampAt (416.6f, 89.3f), moonAt (252.0f, 40.0f);
constexpr float wallLeft = 365.7f, wallTop = 24.8f, wallFoot = 233.8f; // of the porch

float between (float a, float b, float t) { return a + (b - a) * t; }
float upTo1 (float v) { return juce::jlimit (0.0f, 1.0f, v); }
float smooth (float v) { return v * v * (3.0f - 2.0f * v); }
/** Goes some of the way to where it should be, and the very last bit at once: then a picture really comes to rest. */
void ease (float& value, float to, float share)
{
    value += (to - value) * share;
    if (std::abs (to - value) < 0.002f)
        value = to;
}
juce::Colour rgb (juce::uint32 c, float alpha = 1.0f) { return juce::Colour (0xff000000 | c).withAlpha (alpha); }
juce::Colour mixed (juce::uint32 dark, juce::uint32 lit, float t) { return rgb (dark).interpolatedWith (rgb (lit), t); }
void disc (juce::Graphics& g, Pt at, float r) { g.fillEllipse (Rect (2.0f * r, 2.0f * r).withCentre (at)); }

/** The dice of the page that this picture comes from: with them, the trees stand where they stood there. */
class Dice
{
public:
    explicit Dice (int s) : seed (s) {}
    float operator()()
    {
        seed = seed * 16807 % 2147483647;
        return (float) ((double) seed / 2147483647.0);
    }

private:
    juce::int64 seed;
};

/** A round light, from its middle out. */
juce::Image roundLight (std::initializer_list<std::pair<double, juce::uint32>> stops, int size)
{
    juce::Image image (juce::Image::ARGB, size, size, true);
    const auto r = 0.5f * (float) size;
    juce::ColourGradient light (juce::Colour (stops.begin()->second), { r, r }, juce::Colour ((stops.end() - 1)->second), { 2.0f * r, r }, true);
    for (const auto& [place, colour] : stops)
        light.addColour (place, juce::Colour (colour));
    juce::Graphics g (image);
    g.setGradientFill (light);
    g.fillEllipse (Rect ((float) size, (float) size));
    return image;
}

//==============================================================================
/** The sky, the trees and the fence. */
void drawGarden (juce::Graphics& g)
{
    juce::ColourGradient sky (rgb (0x071a24), 0.0f, 0.0f, rgb (0x0d2a22), 0.0f, height, false);
    sky.addColour (0.42, rgb (0x123a3f));
    sky.addColour (0.68, rgb (0x2a5b50));
    g.setGradientFill (sky);
    g.fillAll();

    Dice dice (12);
    for (int i = 0; i < 91; ++i)
    {
        const auto bright = dice(), size = 0.9f + 1.0f * dice(), x = dice() * width, y = dice() * 0.5f * height;
        const Pt at (x, y);
        if (Rect (6.0f, 4.0f, 228.0f, 76.0f).contains (at) || at.getDistanceFrom (moonAt) < 20.0f)
            continue; // not behind the pedal's name, or in front of the moon
        const auto clear = Rect (6.0f, 76.0f, 228.0f, 60.0f).contains (at) ? 0.4f : 1.0f; // (and only faint ones behind the other words)
        g.setColour (rgb (i % 5 == 0 ? 0xffe9c4 : i % 3 == 0 ? 0xcfe6ff : 0xffffff, clear * (0.2f + 0.7f * bright * bright)));
        disc (g, at, 0.55f * size);
    }

    g.drawImage (roundLight ({ { 0.0, 0x66dcefe0 }, { 0.25, 0x52dcefe0 }, { 0.6, 0x1cdcefe0 }, { 1.0, 0x00dcefe0 } }, 256), Rect (116.0f, 116.0f).withCentre (moonAt));
    juce::Path moon; // a round one, with another round one in front of it
    {
        constexpr float r = 12.6f, other = 0.9f * r, apart = 0.515f * r, towards = -0.5f; // (the last: to the upper right)
        const auto wide = std::acos ((r * r + apart * apart - other * other) / (2.0f * r * apart)), narrow = pi - std::acos ((other * other + apart * apart - r * r) / (2.0f * other * apart));
        const auto pointOn = [] (Pt middle, float radius, float a) { return middle + Pt (radius * std::cos (a), radius * std::sin (a)); };
        const auto hidden = pointOn (moonAt, apart, towards);
        for (int i = 0; i <= 60; ++i)
            if (const auto next = pointOn (moonAt, r, towards + between (wide, twoPi - wide, (float) i / 60.0f)); i == 0)
                moon.startNewSubPath (next);
            else
                moon.lineTo (next);
        for (int i = 0; i <= 40; ++i)
            moon.lineTo (pointOn (hidden, other, towards + between (twoPi - narrow, narrow, (float) i / 40.0f)));
        moon.closeSubPath();
    }
    g.setColour (rgb (0xf6f8e2));
    g.fillPath (moon);

    // two rows of round trees, with a little moonlight on top
    const auto trees = [&] (float base, int count, float size, juce::uint32 colour, juce::uint32 edge)
    {
        juce::Path wood;
        for (int i = 0; i < count; ++i)
        {
            const auto x = width * ((float) i + dice()) / (float) count, h = size * (0.55f + 0.6f * dice());
            for (int j = 0; j < 5; ++j)
            {
                const auto u = x + (dice() - 0.5f) * h, v = base - h * (0.2f + 0.6f * dice()), r = h * (0.26f + 0.2f * dice());
                wood.addEllipse (Rect (2.0f * r, 2.0f * r).withCentre ({ u, v }));
            }
        }
        wood.addRectangle (Rect (-4.0f, base - 0.3f * size, width + 8.0f, height));
        g.setColour (rgb (edge));
        g.fillPath (wood);
        g.setColour (rgb (colour));
        g.fillPath (wood, juce::AffineTransform::translation (0.5f, 1.0f));
    };
    trees (207.8f, 16, 45.9f, 0x143c37, 0x24574d);
    trees (220.2f, 11, 36.0f, 0x0f3029, 0x19443a);

    // the fence
    juce::Path rails, pickets;
    for (const float y : { 226.0f, 236.4f })
        rails.addRectangle (0.0f, y, 372.0f, 3.0f);
    for (float x = -4.0f; x < 372.0f; x += 10.54f)
    {
        pickets.startNewSubPath (x, 250.0f);
        pickets.lineTo (x, 222.4f);
        pickets.lineTo (x + 2.9f, 217.8f);
        pickets.lineTo (x + 5.8f, 222.4f);
        pickets.lineTo (x + 5.8f, 250.0f);
        pickets.closeSubPath();
    }
    g.setColour (rgb (0x3b5f52));
    g.fillPath (rails);
    g.setColour (rgb (0x0b2620, 0.5f));
    g.fillPath (pickets, juce::AffineTransform::translation (1.2f, 0.6f));
    g.setColour (rgb (0x54776a));
    g.fillPath (pickets);
}

/** Somebody's guitar. In its own units, with its foot at 0, 0 and its neck up. */
struct Guitar
{
    juce::Path neck, head, body, plate, pickups, bridge, strings, frets, pegs, all;
    Guitar()
    {
        neck.addRectangle (-4.5f, -166.0f, 9.0f, 104.0f);
        head.startNewSubPath (-5.5f, -164.0f);
        head.lineTo (-9.5f, -190.0f);
        head.quadraticTo (-3.0f, -198.0f, 4.0f, -195.0f);
        head.lineTo (5.5f, -164.0f);
        head.closeSubPath();
        body.startNewSubPath (-8.0f, -78.0f);
        body.cubicTo (-34.0f, -92.0f, -38.0f, -62.0f, -25.0f, -48.0f);
        body.cubicTo (-20.0f, -38.0f, -36.0f, -30.0f, -33.0f, -12.0f);
        body.cubicTo (-30.0f, 6.0f, 24.0f, 8.0f, 32.0f, -10.0f);
        body.cubicTo (38.0f, -26.0f, 20.0f, -36.0f, 24.0f, -48.0f);
        body.cubicTo (30.0f, -64.0f, 28.0f, -84.0f, 9.0f, -76.0f);
        body.closeSubPath();
        plate.startNewSubPath (-7.0f, -68.0f);
        plate.cubicTo (-26.0f, -66.0f, -20.0f, -46.0f, -12.0f, -40.0f);
        plate.lineTo (20.0f, -20.0f);
        plate.cubicTo (26.0f, -34.0f, 14.0f, -40.0f, 16.0f, -52.0f);
        plate.lineTo (8.0f, -68.0f);
        plate.closeSubPath();
        pickups.addRoundedRectangle (-9.0f, -56.0f, 18.0f, 6.0f, 2.0f);
        pickups.addRoundedRectangle (-9.0f, -36.0f, 18.0f, 6.0f, 2.0f);
        bridge.addRoundedRectangle (-10.0f, -20.0f, 20.0f, 5.0f, 1.4f);
        for (const float x : { -2.6f, 0.0f, 2.6f })
            strings.addRectangle (x - 0.25f, -186.0f, 0.5f, 168.0f);
        for (float fret = 0.0f; fret < 15.0f; fret += 1.0f)
            frets.addRectangle (-4.5f, -164.0f + 148.0f * (1.0f - std::pow (2.0f, -fret / 12.0f)), 9.0f, 0.9f);
        for (const float y : { -185.0f, -178.0f, -171.0f })
            pegs.addRoundedRectangle (-13.0f, y, 5.0f, 2.6f, 1.2f);
        for (const auto* part : { &neck, &head, &body, &pegs })
            all.addPath (*part);
    }
};

/** The porch, by night or in the light of its lamp. */
void drawPorch (juce::Graphics& g, bool isLit)
{
    const auto paint = [&] (juce::uint32 dark, juce::uint32 lit, float alpha = 1.0f) { g.setColour (rgb (isLit ? lit : dark, alpha)); };
    const auto box = [&] (float x, float y, float w, float h) { g.fillRect (Rect (x, y, w, h)); };
    constexpr float right = width + 4.0f;

    // the wall: boards that overlap, each with a bright upper edge and a shadow under it
    paint (0x12332f, 0xc98a4b);
    box (wallLeft, wallTop, right - wallLeft, wallFoot - wallTop);
    for (float y = wallTop; y < wallFoot; y += 8.06f)
    {
        paint (0x0d2926, 0x8f5a2c);
        box (wallLeft, y, right - wallLeft, 1.5f);
        paint (0x183f39, 0xe2a863);
        box (wallLeft, y + 1.5f, right - wallLeft, 1.1f);
    }

    // what stands in the lamplight throws a shadow, down and away from it
    static const Guitar guitar;
    const auto leaning = juce::AffineTransform::scale (0.657f).rotated (0.13f).translated (467.5f, 232.6f);
    const Rect window (512.1f, 74.4f, 57.0f, 81.8f), frame = window.expanded (5.0f).withTrimmedBottom (-2.4f);
    if (isLit)
    {
        g.setColour (rgb (0x4a2208, 0.34f));
        g.fillPath (guitar.all, leaning.translated (9.0f, 2.0f));
        g.fillRect (frame.translated (3.4f, 2.6f));
    }

    // the window
    paint (0x1d4a43, 0xf6e2b8);
    g.fillRect (frame);
    paint (0x163a35, 0xcfae76);
    box (frame.getX() - 2.0f, frame.getBottom() - 3.4f, frame.getWidth() + 4.0f, 3.4f);
    paint (0x2c4b3b, 0x7d5b34);
    g.fillRect (window);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (window.getSmallestIntegerContainer());
        for (const float side : { -1.0f, 1.0f }) // curtains, drawn back
        {
            const auto edge = side < 0.0f ? window.getX() : window.getRight();
            juce::Path curtain;
            curtain.startNewSubPath (edge, window.getY());
            curtain.lineTo (edge - side * 15.0f, window.getY());
            curtain.quadraticTo (edge - side * 11.0f, window.getCentreY(), edge - side * 2.6f, window.getBottom() - 18.0f);
            curtain.lineTo (edge - side * 5.0f, window.getBottom());
            curtain.lineTo (edge, window.getBottom());
            curtain.closeSubPath();
            paint (0x3a5a41, 0xb98c4d);
            g.fillPath (curtain);
            paint (0x335140, 0xa27a42);
            for (const float x : { 3.6f, 7.4f })
                g.drawLine (edge - side * x, window.getY(), edge - side * (0.55f * x), window.getBottom(), 1.0f);
        }
    }
    paint (0x1d4a43, 0xf6e2b8);
    box (window.getCentreX() - 1.6f, window.getY(), 3.2f, window.getHeight());
    box (window.getX(), window.getY() + 0.48f * window.getHeight(), window.getWidth(), 3.0f);

    // the floor
    paint (0x0a211e, 0x5c3517);
    box (347.0f, wallFoot, right - 347.0f, height);
    paint (0x173c36, 0xb67a3e);
    box (347.0f, wallFoot, right - 347.0f, 5.6f);
    paint (0x0a211e, 0x5c3517);
    for (float x = 353.0f; x < width; x += 28.5f)
        box (x, wallFoot, 1.2f, 5.6f);

    // the guitar
    const auto fill = [&] (const juce::Path& part, juce::uint32 dark, juce::uint32 lit, float alpha = 1.0f) { paint (dark, lit, alpha); g.fillPath (part, leaning); };
    fill (guitar.pegs, 0x3a5450, 0xd8d3c4);
    fill (guitar.head, 0x241c16, 0x6b4020);
    fill (guitar.neck, 0x241c16, 0x4a2a14);
    fill (guitar.frets, 0x38423d, 0xa08a6a, 0.8f);
    fill (guitar.body, 0x1b3d39, 0x3f8c7e);
    g.setColour (rgb (isLit ? 0x6cc3b2 : 0x264f4a));
    g.fillPath (guitar.body, juce::AffineTransform::scale (0.95f, 0.96f).translated (-1.0f, -2.6f).followedBy (leaning));
    fill (guitar.plate, 0x4a6158, 0xfbf2dc);
    fill (guitar.pickups, 0x101816, 0x241a12);
    fill (guitar.bridge, 0x38524b, 0xd8d3c4);
    fill (guitar.strings, 0x5d716b, 0xf0e6cc, 0.55f);

    // the post and the roof
    paint (0x1f4b44, 0xf3dfb6);
    box (351.4f, wallTop, 11.2f, wallFoot - wallTop);
    paint (0x163a35, 0xc8a469);
    box (351.4f, wallTop, 3.4f, wallFoot - wallTop); // (the side that's turned away from the lamp)
    for (const float y : { 41.0f, 216.0f })
    {
        paint (0x26574e, 0xfff0cc);
        box (348.9f, y, 16.2f, 5.0f);
        paint (0x163a35, 0xc8a469);
        box (348.9f, y + 5.0f, 16.2f, 1.2f);
    }
    juce::Path roof;
    roof.startNewSubPath (328.5f, 38.4f);
    roof.lineTo (right, 38.4f);
    roof.lineTo (right, 0.0f);
    roof.lineTo (343.4f, 19.8f);
    roof.closeSubPath();
    paint (0x0a2320, 0x7c4d22);
    g.fillPath (roof);
    paint (0x173c36, 0xc98d4c);
    box (328.5f, 35.3f, right - 328.5f, 3.7f);
}

/** The lamp, and how bright it burns. */
void drawLamp (juce::Graphics& g, float burning)
{
    const auto [x, y] = lampAt;
    g.setColour (rgb (0x0b1f1c));
    g.fillRect (Rect (x - 1.2f, 37.0f, 2.4f, y - 15.0f - 37.0f));
    g.fillRoundedRectangle (Rect (7.0f, 5.0f).withCentre ({ x, y - 18.0f }), 1.6f);
    g.setColour (mixed (0x29453a, 0xfff8dc, upTo1 (1.2f * burning)));
    disc (g, { x, y + 1.9f }, 8.7f);
    juce::Path shade;
    shade.startNewSubPath (x - 21.5f, y - 3.4f);
    shade.quadraticTo (x - 14.5f, y - 17.4f, x, y - 18.4f);
    shade.quadraticTo (x + 14.5f, y - 17.4f, x + 21.5f, y - 3.4f);
    shade.closeSubPath();
    g.setColour (rgb (0x0b1f1c));
    g.fillPath (shade);
    juce::Path shine;
    shine.startNewSubPath (x - 15.0f, y - 8.4f);
    shine.quadraticTo (x - 9.5f, y - 14.4f, x - 2.0f, y - 15.8f);
    g.setColour (mixed (0x2a4c45, 0x5d8a7c, burning));
    g.strokePath (shine, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

//==============================================================================
/** The same night with the lamp on. It has to be worked out point by point, because light adds to what's there. It's kept as three pictures, in
    the dark, as bright as it is while nobody plays and as bright as it gets, and each new one is mixed out of two of them by hand: laying
    one over the other see-through would take ten times as long. */
class Lamplight
{
public:
    static constexpr float quiet = 0.41f; // how bright it burns while nobody plays (the loudest is 1)

    void make (float newScale)
    {
        scale = newScale;
        shown = -1;
        const auto w = (int) std::ceil (area.getWidth() * scale), h = (int) std::ceil (area.getHeight() * scale);
        const auto blank = [w, h] { return juce::Image (juce::Image::ARGB, w, h, true); };
        const auto into = [this] (juce::Image& image, auto&& draw)
        {
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::translation (-area.getX(), -area.getY()).scaled (scale));
            draw (g);
        };
        auto night = blank(), porch = blank();
        into (night, [] (juce::Graphics& g) { drawGarden (g); drawPorch (g, false); });
        into (porch, [] (juce::Graphics& g) { drawPorch (g, true); });
        for (size_t i = 1; i < pictures.size(); ++i)
        {
            const auto burning = i == 1 ? quiet : 1.0f;
            pictures[i] = blank();
            shine (pictures[i], night, porch, burning);
            into (pictures[i], [burning] (juce::Graphics& g) { drawLamp (g, burning); });
        }
        into (night, [] (juce::Graphics& g) { drawLamp (g, 0.0f); });
        pictures[0] = night;
        now = blank();
    }

    void draw (juce::Graphics& g, float burning)
    {
        if (const auto wanted = juce::roundToInt (1000.0f * upTo1 (burning)); std::exchange (shown, wanted) != wanted && wanted > 0)
        {
            const size_t from = burning > quiet ? 1 : 0;
            mix (pictures[from], pictures[from + 1], from == 0 ? burning / quiet : (burning - quiet) / (1.0f - quiet));
        }
        if (shown <= 0)
            return; // it's out: then there's only the night
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); // (just the pixels that are wanted)
        g.drawImageTransformed (now, juce::AffineTransform::scale (1.0f / scale).translated (area.getX(), area.getY()));
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    }

    bool isMadeFor (float wanted) const { return juce::approximatelyEqual (scale, wanted); }

private:
    struct Stop { float place, red, green, blue, strength; };
    static constexpr std::array<Stop, 4> glow { Stop { 0.0f, 255.0f, 247.0f, 216.0f, 1.0f }, { 0.12f, 255.0f, 227.0f, 154.0f, 0.8f }, { 0.4f, 255.0f, 196.0f, 90.0f, 0.267f }, { 1.0f, 255.0f, 184.0f, 74.0f, 0.0f } };

    /** What the lamp does at some distance: how much of the porch's own colours it brings out, and the glow that it adds to the air. */
    struct Shining { float seen = 0.0f, red = 0.0f, green = 0.0f, blue = 0.0f; };
    static Shining shiningAt (float away, float burning)
    {
        Shining s;
        const auto out = (away - 10.0f) / 257.0f;
        s.seen = juce::jmin (1.0f, 1.05f * burning) * upTo1 (out < 0.35f ? 1.0f - 0.706f * out : 0.753f * (1.0f - out) / 0.65f);
        const auto place = upTo1 (away / (86.8f + 142.6f * burning));
        size_t i = 1;
        while (i + 1 < glow.size() && place > glow[i].place)
            ++i;
        const auto& a = glow[i - 1];
        const auto& b = glow[i];
        const auto part = (place - a.place) / (b.place - a.place), air = 0.68f * burning * between (a.strength, b.strength, part);
        s.red = air * between (a.red, b.red, part);
        s.green = air * between (a.green, b.green, part);
        s.blue = air * between (a.blue, b.blue, part);
        return s;
    }

    void shine (juce::Image& picture, const juce::Image& night, const juce::Image& porch, float burning) const
    {
        std::vector<Shining> steps; // four to a unit of distance
        for (int i = 0; i < 4 * 500; ++i)
            steps.push_back (shiningAt (0.25f * (float) i, burning));

        const juce::Image::BitmapData from (night, juce::Image::BitmapData::readOnly), warm (porch, juce::Image::BitmapData::readOnly), to (picture, juce::Image::BitmapData::writeOnly);
        juce::uint32 grain = 5;
        for (int y = 0; y < picture.getHeight(); ++y)
        {
            const auto* dark = reinterpret_cast<const juce::PixelARGB*> (from.getLinePointer (y));
            const auto* lit = reinterpret_cast<const juce::PixelARGB*> (warm.getLinePointer (y));
            auto* out = reinterpret_cast<juce::PixelARGB*> (to.getLinePointer (y));
            const auto down = juce::square (area.getY() + ((float) y + 0.5f) / scale - lampAt.y);
            for (int x = 0; x < picture.getWidth(); ++x)
            {
                const auto away = std::sqrt (juce::square (area.getX() + ((float) x + 0.5f) / scale - lampAt.x) + down);
                const auto& s = steps[(size_t) juce::jmin ((int) steps.size() - 1, (int) (4.0f * away + 0.5f))];
                grain = grain * 1664525u + 1013904223u; // (so that one can't see the steps in it)
                const auto rough = (float) (grain >> 16) / 65536.0f, hidden = 1.0f - s.seen * (float) lit[x].getAlpha() / 255.0f;
                const auto add = [&] (juce::uint8 night1, juce::uint8 porch1, float glow1) { return (juce::uint8) juce::jlimit (0.0f, 255.0f, (float) night1 * hidden + (float) porch1 * s.seen + glow1 + rough); };
                out[x].setARGB (255, add (dark[x].getRed(), lit[x].getRed(), s.red), add (dark[x].getGreen(), lit[x].getGreen(), s.green), add (dark[x].getBlue(), lit[x].getBlue(), s.blue));
            }
        }
    }

    void mix (const juce::Image& a, const juce::Image& b, float share)
    {
        const juce::Image::BitmapData from (a, juce::Image::BitmapData::readOnly), to (b, juce::Image::BitmapData::readOnly), out (now, juce::Image::BitmapData::writeOnly);
        const auto second = (unsigned) juce::roundToInt (256.0f * upTo1 (share)), first = 256u - second;
        for (int y = 0; y < now.getHeight(); ++y)
        {
            const auto *p = from.getLinePointer (y), *q = to.getLinePointer (y);
            auto* r = out.getLinePointer (y);
            for (int i = 0; i < 4 * now.getWidth(); ++i)
                r[i] = (juce::uint8) ((p[i] * first + q[i] * second + 128u) >> 8);
        }
    }

    const Rect area { 148.0f, 0.0f, width - 148.0f, height }; // as far as it reaches
    std::array<juce::Image, 3> pictures;
    juce::Image now;
    int shown = -1; // how bright it is in `now`, in thousandths
    float scale = 0.0f;
};

//==============================================================================
/** A piece of an insect: its shape, and its colour by moonlight and right under the lamp. An insect looks to the right, and its middle is at 0, 0. */
struct Piece
{
    juce::Path shape;
    juce::uint32 dark = 0, lit = 0;
    float alpha = 1.0f;
};

/** One of its wings, on its right side (the one on the left is the same). Its shape goes from the shoulder out along the x-axis. */
struct Wing
{
    juce::Path shape;
    std::vector<Piece> marks;      // veins, edges
    Pt shoulder;
    float flying = 0.5f * pi;      // which way it points in flight, in radians: 0 is ahead, pi is straight back
    float swing = 0.3f;            // how far to and fro it goes
    float folded = pi;             // and which way it points when it's folded
    juce::uint32 dark = 0, lit = 0;
    float alpha = 1.0f;
};

struct Kind
{
    const char *one, *many;        // what it's called
    std::vector<Piece> under {}, over {}; // what's under the wings (legs, the hind part), and what's over them
    std::vector<Wing> wings {};    // the hind ones first
    bool claps = false;            // its wings go up and down, so from above they get narrower, and don't swing to and fro
    float size = 1.0f;
};

//==============================================================================
// Shapes, both sides at once

void addOval (juce::Path& p, float x, float y, float halfLong, float halfWide) { p.addEllipse (x - halfLong, y - halfWide, 2.0f * halfLong, 2.0f * halfWide); }
juce::Path oval (float x, float y, float halfLong, float halfWide) { juce::Path p; addOval (p, x, y, halfLong, halfWide); return p; }

void addLine (juce::Path& p, const std::vector<Pt>& points, float thick)
{
    juce::Path line, stroke;
    line.startNewSubPath (points.front());
    for (size_t i = 1; i < points.size(); ++i)
        line.lineTo (points[i]);
    juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (stroke, line, {}, 4.0f);
    p.addPath (stroke);
}
/** A smooth line through its points, on both sides of the body. */
void addPair (juce::Path& p, const std::vector<Pt>& points, float thick, bool isBent = false)
{
    for (const float side : { 1.0f, -1.0f })
    {
        juce::Path line, stroke;
        line.startNewSubPath (points[0].x, side * points[0].y);
        if (points.size() == 3 && ! isBent)
            line.quadraticTo (points[1].x, side * points[1].y, points[2].x, side * points[2].y);
        else
            for (size_t i = 1; i < points.size(); ++i)
                line.lineTo (points[i].x, side * points[i].y);
        juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (stroke, line, {}, 4.0f);
        p.addPath (stroke);
    }
}
/** Short hairs all round an oval, between two places along it. */
void addFur (juce::Path& p, float x, float y, float halfLong, float halfWide, float from, float to, float hair, int seed)
{
    juce::Random dice (seed);
    for (float a = 0.0f; a < twoPi; a += 0.13f)
    {
        const auto c = std::cos (a), s = std::sin (a);
        const Pt foot (x + halfLong * c, y + halfWide * s);
        if (foot.x < from || foot.x > to)
            continue;
        const auto out = hair * (0.6f + 0.8f * dice.nextFloat()), lean = a + 0.5f * (dice.nextFloat() - 0.5f);
        p.addTriangle (foot.x - 1.1f * s, foot.y + 1.1f * c, foot.x + 1.1f * s, foot.y - 1.1f * c, foot.x + out * std::cos (lean), foot.y + out * std::sin (lean));
    }
}
/** What of an oval lies between two places along it, as a band that bends round the body. */
juce::Path band (float x, float halfLong, float halfWide, float from, float to, float bend)
{
    juce::Path p;
    const auto edge = [&] (float at, bool isBack)
    {
        for (int i = 0; i <= 12; ++i)
        {
            const auto s = (isBack ? 1.0f : -1.0f) * (1.0f - (float) i / 6.0f);
            const auto u = at - bend * s * s, half = halfWide * std::sqrt (juce::jmax (0.0f, 1.0f - juce::square ((juce::jlimit (x - halfLong, x + halfLong, u) - x) / halfLong)));
            const Pt next (u, half * s);
            if (i == 0 && ! isBack)
                p.startNewSubPath (next);
            else
                p.lineTo (next);
        }
    };
    edge (from, false);
    edge (to, true);
    p.closeSubPath();
    return p;
}

/** A wing like a leaf: long, and wide on both sides of its middle line (ahead is negative). */
juce::Path leaf (float length, float ahead, float behind)
{
    juce::Path p;
    p.startNewSubPath (0.0f, -0.5f);
    p.cubicTo (0.35f * length, -1.05f * ahead, 0.86f * length, -1.15f * ahead, length, -0.1f * ahead);
    p.cubicTo (1.02f * length, 0.7f * behind, 0.5f * length, 1.35f * behind, 0.0f, 0.5f);
    p.closeSubPath();
    return p;
}
juce::Path veinsOf (float length, float ahead, float behind, float thick)
{
    juce::Path p;
    for (const auto& [spread, out] : { std::pair { -0.62f, 0.90f }, { -0.1f, 0.95f }, { 0.4f, 0.84f }, { 0.75f, 0.62f } })
    {
        juce::Path line, stroke;
        line.startNewSubPath (0.04f * length, 0.0f);
        line.quadraticTo (0.45f * length, 0.9f * spread * (spread < 0.0f ? ahead : behind), out * length, 0.72f * spread * (spread < 0.0f ? ahead : behind));
        juce::PathStrokeType (thick).createStrokedPath (stroke, line, {}, 4.0f);
        p.addPath (stroke);
    }
    return p;
}
juce::Path rimOf (const juce::Path& shape, float thick)
{
    juce::Path stroke;
    juce::PathStrokeType (thick, juce::PathStrokeType::curved).createStrokedPath (stroke, shape, {}, 4.0f);
    return stroke;
}

//==============================================================================
Kind butterfly()
{
    Kind k { "a butterfly", "butterflies" };
    k.claps = true;

    // (a butterfly's wings are drawn as they lie when they're open, not along an axis of their own)
    Wing hind, fore;
    hind.shape.startNewSubPath (0.6f, 0.0f);
    hind.shape.cubicTo (-1.6f, 7.0f, -0.6f, 14.0f, -3.6f, 18.6f);
    hind.shape.cubicTo (-7.6f, 22.6f, -16.4f, 19.0f, -18.0f, 12.6f);
    hind.shape.cubicTo (-18.8f, 7.6f, -9.6f, 3.4f, -4.0f, 0.0f);
    hind.shape.closeSubPath();
    fore.shape.startNewSubPath (4.6f, 0.0f);
    fore.shape.cubicTo (9.6f, 6.6f, 15.6f, 15.6f, 15.8f, 24.4f);
    fore.shape.cubicTo (15.6f, 28.4f, 10.6f, 28.6f, 6.6f, 26.0f);
    fore.shape.cubicTo (2.6f, 23.6f, -0.6f, 21.0f, -2.6f, 17.6f);
    fore.shape.cubicTo (-3.4f, 12.0f, -1.2f, 5.0f, -1.2f, 0.0f);
    fore.shape.closeSubPath();

    Piece tips { {}, 0x3f5049, 0x8a7156 }, veins { {}, 0x62746c, 0xd9bf8e }, hindVeins { {}, 0x5a6c64, 0xe0c08a };
    tips.shape.startNewSubPath (14.2f, 17.0f);
    tips.shape.cubicTo (15.2f, 20.0f, 15.8f, 22.0f, 15.8f, 24.4f);
    tips.shape.cubicTo (15.6f, 28.4f, 10.6f, 28.6f, 6.6f, 26.0f);
    tips.shape.cubicTo (4.6f, 24.8f, 3.0f, 23.7f, 1.6f, 22.4f);
    tips.shape.cubicTo (6.0f, 23.0f, 11.0f, 21.6f, 14.2f, 17.0f);
    tips.shape.closeSubPath();
    for (const auto& [x, y] : { std::pair { 11.2f, 20.4f }, { 7.0f, 21.8f }, { 2.8f, 21.0f }, { -0.8f, 18.0f } })
        addLine (veins.shape, { { 2.0f, 3.0f }, { 0.5f * x + 1.4f, 0.55f * y }, { x, y } }, 0.5f);
    for (const auto& [x, y] : { std::pair { -3.6f, 17.4f }, { -8.4f, 19.4f }, { -13.4f, 18.0f }, { -17.0f, 13.4f } })
        addLine (hindVeins.shape, { { -1.6f, 3.0f }, { 0.52f * x - 0.4f, 0.5f * y + 0.6f }, { x, y } }, 0.5f);
    hind.marks = { hindVeins, { rimOf (hind.shape, 0.8f), 0x52645c, 0xb98d5c } };
    fore.marks = { veins, tips, { rimOf (fore.shape, 0.8f), 0x52645c, 0xa98258 } };
    hind.shoulder = fore.shoulder = { 0.0f, 1.1f };
    hind.dark = 0x788a81;
    hind.lit = 0xffe6b8;
    fore.dark = 0x93a299;
    fore.lit = 0xfff6e0;
    k.wings = { hind, fore };

    Piece body { oval (-5.6f, 0.0f, 7.0f, 1.5f), 0x1b2724, 0x4a3626 }, feelers { {}, 0x1b2724, 0x4a3626 };
    addOval (body.shape, 2.2f, 0.0f, 3.9f, 2.1f);
    addOval (body.shape, 6.9f, 0.0f, 1.7f, 1.6f);
    addPair (feelers.shape, { { 7.8f, 0.7f }, { 12.0f, 1.6f }, { 16.0f, 5.6f } }, 0.7f);
    Piece back { oval (-5.0f, 0.0f, 5.4f, 0.55f), 0x3a4b46, 0x9a7a55 };
    addOval (back.shape, 2.4f, 0.0f, 2.6f, 0.8f);
    k.over = { feelers, body, back };
    return k;
}

Kind dragonfly()
{
    Kind k { "a dragonfly", "dragonflies" };
    const auto wing = [] (float length, float wide, float flying)
    {
        Wing w;
        w.shape.startNewSubPath (0.0f, -0.7f);
        w.shape.cubicTo (0.3f * length, -2.2f, 0.7f * length, -2.9f, 0.93f * length, -2.5f);
        w.shape.cubicTo (1.01f * length, -2.0f, 1.02f * length, 0.6f, 0.95f * length, 1.7f);
        w.shape.cubicTo (0.7f * length, 1.2f * wide, 0.25f * length, 1.3f * wide, 0.06f * length, 0.55f * wide);
        w.shape.lineTo (0.0f, 0.8f);
        w.shape.closeSubPath();
        Piece veins { {}, 0xb9dcd2, 0xffffff, 0.75f }, mark { {}, 0x1d4a46, 0x1b6f64, 0.9f };
        addLine (veins.shape, { { 0.5f, 0.0f }, { 0.5f * length, -1.0f }, { 0.97f * length, -0.5f } }, 0.34f);
        addLine (veins.shape, { { 0.5f, 0.2f }, { 0.4f * length, 0.55f * wide }, { 0.86f * length, 0.5f * wide } }, 0.3f);
        for (const float at : { 0.2f, 0.36f, 0.52f, 0.68f, 0.82f })
            addLine (veins.shape, { { at * length, -2.3f }, { (at - 0.03f) * length, 0.8f * wide } }, 0.26f);
        veins.shape.addPath (rimOf (w.shape, 0.55f));
        mark.shape.addRoundedRectangle (0.78f * length, -2.7f, 0.1f * length, 1.3f, 0.5f); // (every dragonfly has one on each wing)
        w.marks = { veins, mark };
        w.flying = flying;
        w.swing = 0.3f;
        w.folded = flying + 0.22f; // it can't fold them: they droop a little
        w.dark = 0x8cb8ad;
        w.lit = 0xd8fff0;
        w.alpha = 0.55f;
        return w;
    };
    auto hind = wing (29.5f, 4.9f, 1.78f), fore = wing (31.0f, 3.9f, 1.27f);
    hind.shoulder = { 3.0f, 1.6f };
    fore.shoulder = { 7.0f, 1.6f };
    k.wings = { hind, fore };

    Piece tail { {}, 0x1f6b66, 0x2fb3a0 }, rings { {}, 0x0c2b2a, 0x0f4a44 }, chest { oval (6.0f, 0.0f, 7.0f, 4.2f), 0x1b5a57, 0x3cc7ae }, stripes { {}, 0x2f7d76, 0x9af0d6 }, head { oval (13.6f, 0.0f, 2.8f, 4.0f), 0x1f6560, 0x34b8a2 };
    tail.shape.startNewSubPath (1.0f, -1.9f);
    tail.shape.cubicTo (-6.0f, -1.5f, -18.0f, -1.1f, -27.0f, -1.6f);
    tail.shape.cubicTo (-31.0f, -2.1f, -34.0f, -1.4f, -35.0f, 0.0f);
    tail.shape.cubicTo (-34.0f, 1.4f, -31.0f, 2.1f, -27.0f, 1.6f);
    tail.shape.cubicTo (-18.0f, 1.1f, -6.0f, 1.5f, 1.0f, 1.9f);
    tail.shape.closeSubPath();
    for (const float x : { -4.0f, -9.0f, -14.0f, -19.0f, -24.0f, -29.0f })
        rings.shape.addRectangle (x, -1.7f, 1.0f, 3.4f);
    addPair (stripes.shape, { { 1.0f, 1.6f }, { 6.0f, 2.6f }, { 10.6f, 1.9f } }, 0.9f);
    k.under = { tail, rings };
    k.over = { chest, stripes, head };
    k.size = 0.94f;
    return k;
}

Kind moth()
{
    Kind k { "a moth", "moths" };
    Wing hind, fore;
    hind.shape.startNewSubPath (0.0f, -1.6f);
    hind.shape.cubicTo (6.0f, -5.4f, 14.0f, -6.0f, 17.0f, -2.4f);
    hind.shape.cubicTo (18.6f, 2.6f, 14.0f, 8.0f, 9.0f, 7.8f);
    hind.shape.cubicTo (5.0f, 7.0f, 2.0f, 4.0f, 0.0f, 2.0f);
    hind.shape.closeSubPath();
    fore.shape.startNewSubPath (0.0f, -1.2f);
    fore.shape.cubicTo (7.0f, -3.4f, 17.0f, -4.6f, 23.4f, -3.0f);
    fore.shape.cubicTo (25.6f, -2.0f, 24.8f, 0.6f, 23.6f, 3.0f);
    fore.shape.cubicTo (21.4f, 7.4f, 18.6f, 10.6f, 15.4f, 11.0f);
    fore.shape.cubicTo (9.0f, 9.6f, 3.6f, 5.6f, 0.0f, 2.4f);
    fore.shape.closeSubPath();
    Piece shade { {}, 0x3a3229, 0x6b4526 }, gleam { {}, 0x7a6e5d, 0xf2dcae }, hindShade { {}, 0x332d25, 0x74502c };
    addLine (shade.shape, { { 8.6f, -3.0f }, { 9.8f, 0.4f }, { 8.8f, 3.0f }, { 9.8f, 7.4f } }, 1.3f); // wavy lines, as if bark had grown on it
    addLine (shade.shape, { { 20.0f, -3.4f }, { 18.6f, 0.0f }, { 19.0f, 3.4f }, { 16.0f, 8.0f } }, 1.5f);
    addLine (gleam.shape, { { 10.4f, -3.2f }, { 11.6f, 0.4f }, { 10.6f, 3.2f }, { 11.4f, 8.0f } }, 0.7f);
    addLine (gleam.shape, { { 21.6f, -3.2f }, { 20.2f, 0.2f }, { 20.6f, 3.6f }, { 17.4f, 8.8f } }, 0.7f);
    addLine (hindShade.shape, { { 13.6f, -3.6f }, { 14.2f, 0.6f }, { 9.6f, 5.6f } }, 1.1f);
    fore.marks = { shade, gleam };
    hind.marks = { hindShade };
    fore.shoulder = { 4.6f, 1.4f };
    hind.shoulder = { 0.4f, 1.6f };
    fore.flying = 1.36f;
    hind.flying = 2.16f;
    fore.swing = hind.swing = 0.28f;
    fore.folded = 2.62f;
    hind.folded = 2.80f;
    fore.dark = 0x5f5547;
    fore.lit = 0xb98a58;
    hind.dark = 0x50483c;
    hind.lit = 0x9a6c3f;
    fore.alpha = hind.alpha = 0.95f;
    k.wings = { hind, fore };

    Piece body { oval (-6.6f, 0.0f, 10.0f, 3.3f), 0x2e2820, 0x5e3d21 }, rings { {}, 0x4a4136, 0x8a6138 }, head { oval (9.9f, 0.0f, 2.3f, 2.5f), 0x2e2820, 0x5e3d21 }, feelers { {}, 0x6f6454, 0x7c5430 };
    addFur (body.shape, -6.6f, 0.0f, 9.7f, 3.0f, -20.0f, 4.0f, 1.3f, 4);
    addOval (body.shape, 3.4f, 0.0f, 6.0f, 4.1f);
    addFur (body.shape, 3.4f, 0.0f, 5.8f, 3.9f, -20.0f, 20.0f, 1.3f, 7);
    for (const float x : { -4.0f, -7.0f, -10.0f, -13.0f })
        rings.shape.addPath (band (-6.6f, 10.0f, 3.3f, x, x + 0.9f, 0.8f));
    for (const float y : { -1.7f, 1.7f })
        addLine (rings.shape, { { 0.2f, 0.8f * y }, { 6.6f, y } }, 0.9f);
    for (const float side : { 1.0f, -1.0f }) // feathers
    {
        const Pt from (11.0f, side * 1.1f), to (19.6f, side * 9.0f);
        addLine (feelers.shape, { from, { 15.6f, side * 3.6f }, to }, 0.8f);
        for (float t = 0.16f; t < 0.98f; t += 0.11f)
        {
            const Pt on (between (from.x, to.x, t) + 1.2f * std::sin (pi * t), between (from.y, to.y, t) - side * 0.9f * std::sin (pi * t));
            const auto hair = 2.7f * std::sin (pi * (0.2f + 0.75f * t));
            addLine (feelers.shape, { on, on.translated (0.9f * hair, -side * 0.35f * hair) }, 0.42f);
            addLine (feelers.shape, { on, on.translated (-0.15f * hair, side * 0.95f * hair) }, 0.42f);
        }
    }
    k.over = { feelers, head, body, rings };
    return k;
}

Kind bumblebee()
{
    Kind k { "a bumblebee", "bumblebees" };
    Wing hind, fore;
    fore.shape = leaf (19.0f, 3.4f, 4.4f);
    hind.shape = leaf (13.0f, 2.6f, 3.4f);
    for (auto* w : { &fore, &hind })
    {
        const bool isFore = w == &fore;
        Piece veins { veinsOf (isFore ? 19.0f : 13.0f, isFore ? 3.4f : 2.6f, isFore ? 4.4f : 3.4f, 0.4f), 0x3d554e, 0xa8926a, 0.8f };
        veins.shape.addPath (rimOf (w->shape, 0.45f));
        w->marks = { veins };
        w->dark = 0x86a59b;
        w->lit = 0xffffff;
        w->alpha = 0.62f;
        w->swing = 0.36f;
    }
    fore.shoulder = { 6.0f, 3.6f };
    hind.shoulder = { 3.2f, 4.0f };
    fore.flying = 1.5f;
    hind.flying = 1.95f;
    fore.folded = 2.78f;
    hind.folded = 2.62f;
    k.wings = { hind, fore };

    constexpr float x = -6.0f, halfLong = 12.4f, halfWide = 8.9f;
    Piece legs { {}, 0x0e1513, 0x2a1c12 }, coat { oval (x, 0.0f, halfLong, halfWide), 0x141c19, 0x21180f }, yellow { {}, 0x8f7a2c, 0xffcb36 }, white { {}, 0x93998f, 0xfff9ea };
    addPair (legs.shape, { { 8.0f, 5.0f }, { 11.0f, 10.0f }, { 14.0f, 11.6f } }, 1.3f, true);
    addPair (legs.shape, { { 4.0f, 6.0f }, { 3.0f, 12.0f }, { 0.0f, 14.4f } }, 1.3f, true);
    addPair (legs.shape, { { -1.0f, 7.0f }, { -6.0f, 12.6f }, { -12.0f, 13.6f } }, 1.6f, true);
    for (const auto& [from, to] : { std::pair { -14.4f, -11.8f }, { -7.6f, -0.2f }, { 4.4f, 30.0f } })
        addFur (coat.shape, x, 0.0f, halfLong - 0.5f, halfWide - 0.5f, from, to, 1.7f, 3);
    for (const auto& [from, to] : { std::pair { -10.6f, -6.2f }, { 1.0f, 5.4f } })
    {
        yellow.shape.addPath (band (x, halfLong, halfWide, from, to, 1.4f));
        addFur (yellow.shape, x, 0.0f, halfLong - 0.5f, halfWide - 0.5f, from - 1.3f, to - 1.3f, 1.7f, 5);
    }
    white.shape = band (x, halfLong, halfWide, -18.3f, -13.6f, 1.2f);
    addFur (white.shape, x, 0.0f, halfLong - 0.5f, halfWide - 0.5f, -30.0f, -14.4f, 1.7f, 6);
    k.under = { legs, coat, yellow, white };

    Piece chest { oval (6.4f, 0.0f, 6.0f, 7.0f), 0x141c19, 0x21180f }, collar { band (6.4f, 6.0f, 7.0f, 7.6f, 11.0f, 1.0f), 0x8f7a2c, 0xffcb36 }, head { oval (13.8f, 0.0f, 3.1f, 3.9f), 0x141c19, 0x21180f }, feelers { {}, 0x0e1513, 0x2a1c12 };
    for (const auto& [from, to] : { std::pair { -30.0f, 6.6f }, { 10.2f, 30.0f } })
        addFur (chest.shape, 6.4f, 0.0f, 5.6f, 6.6f, from, to, 1.6f, 8);
    addFur (collar.shape, 6.4f, 0.0f, 5.6f, 6.6f, 6.6f, 10.2f, 1.6f, 9);
    addPair (feelers.shape, { { 16.0f, 1.3f }, { 19.0f, 2.6f }, { 21.6f, 6.4f } }, 0.9f, true);
    k.over = { feelers, head, chest, collar };
    k.size = 0.96f;
    return k;
}

Kind housefly()
{
    Kind k { "a housefly", "houseflies" };
    Wing w;
    w.shape = leaf (19.0f, 3.2f, 5.6f);
    Piece veins { veinsOf (19.0f, 3.2f, 5.6f, 0.42f), 0x4b6a63, 0x8fb3b0, 0.85f };
    veins.shape.addPath (rimOf (w.shape, 0.45f));
    w.marks = { veins };
    w.shoulder = { 4.4f, 3.2f };
    w.flying = 2.02f;
    w.swing = 0.34f;
    w.folded = 2.72f;
    w.dark = 0x7d9f97;
    w.lit = 0xeaf6ff;
    w.alpha = 0.6f;
    k.wings = { w };

    Piece legs { {}, 0x050c0b, 0x23201c }, tail { oval (-6.4f, 0.0f, 9.0f, 6.3f), 0x123f3c, 0x14806f }, sheen { {}, 0x23635b, 0x3fd0a4 }, rings { {}, 0x0b2a2a, 0x0c5750 }, glint { {}, 0x4c9486, 0xc4ffe2 };
    addPair (legs.shape, { { 6.6f, 3.6f }, { 10.0f, 9.4f }, { 15.0f, 12.0f } }, 0.95f, true);
    addPair (legs.shape, { { 3.6f, 4.4f }, { 2.6f, 11.4f }, { -1.0f, 15.0f } }, 0.95f, true);
    addPair (legs.shape, { { 1.0f, 4.0f }, { -5.0f, 10.4f }, { -12.6f, 14.0f } }, 0.95f, true);
    sheen.shape = oval (-6.2f, -1.2f, 7.4f, 4.0f);
    for (const float x : { -3.2f, -7.0f, -10.8f })
        rings.shape.addPath (band (-6.4f, 9.0f, 6.3f, x, x + 0.9f, 1.0f));
    addLine (glint.shape, { { -11.6f, -2.6f }, { -6.4f, -3.5f }, { -1.6f, -2.9f } }, 1.1f);
    k.under = { legs, tail, sheen, rings, glint };

    Piece chest { oval (4.8f, 0.0f, 6.3f, 5.5f), 0x163c46, 0x1d6f8c }, shine { oval (4.8f, -1.3f, 4.6f, 3.0f), 0x26596a, 0x46aecb }, stripes { {}, 0x0c2730, 0x0f4459 }, head { oval (12.0f, 0.0f, 2.8f, 4.0f), 0x14343c, 0x1f5d72 }, light { {}, 0x5a97a6, 0xd2f6ff };
    for (const float y : { -2.4f, 0.0f, 2.4f })
        addLine (stripes.shape, { { 0.6f, y }, { 8.6f, 0.8f * y } }, 0.75f);
    addLine (light.shape, { { 2.4f, -3.7f }, { 6.6f, -3.6f } }, 0.9f);
    k.over = { head, chest, shine, stripes, light };
    k.size = 1.06f;
    return k;
}

Kind mosquito()
{
    Kind k { "a mosquito", "mosquitoes" };
    Wing w;
    w.shape = leaf (21.0f, 2.3f, 2.9f);
    Piece veins { veinsOf (21.0f, 2.3f, 2.9f, 0.36f), 0x5d7c74, 0xb9a98a, 0.9f };
    veins.shape.addPath (rimOf (w.shape, 0.42f));
    w.marks = { veins };
    w.shoulder = { 3.6f, 2.0f };
    w.flying = 1.72f;
    w.swing = 0.34f;
    w.folded = 2.98f;
    w.dark = 0x8fb0a7;
    w.lit = 0xf3f7ff;
    w.alpha = 0.6f;
    k.wings = { w };

    Piece legs { {}, 0x050c0b, 0x3a2617 }, knees { {}, 0x86a098, 0xf3e6c8 }, tail { {}, 0x07100e, 0x53371f }, bands { {}, 0x7d978f, 0xf0dfba };
    addPair (legs.shape, { { 5.0f, 2.0f }, { 11.4f, 9.6f }, { 19.0f, 12.4f }, { 24.0f, 15.6f } }, 0.78f);
    addPair (legs.shape, { { 2.6f, 2.6f }, { 2.8f, 13.4f }, { -2.4f, 20.6f }, { -3.6f, 26.4f } }, 0.78f);
    addPair (legs.shape, { { 0.6f, 2.2f }, { -6.6f, 11.6f }, { -17.0f, 15.6f }, { -25.0f, 23.0f } }, 0.78f);
    addPair (knees.shape, { { 10.7f, 8.8f }, { 12.3f, 9.9f } }, 1.0f);
    addPair (knees.shape, { { 2.8f, 12.4f }, { 2.2f, 14.3f } }, 1.0f);
    addPair (knees.shape, { { -5.9f, 10.7f }, { -7.7f, 12.0f } }, 1.0f);
    tail.shape.startNewSubPath (1.0f, -2.0f);
    tail.shape.cubicTo (-5.0f, -2.5f, -14.0f, -2.1f, -20.6f, 0.0f);
    tail.shape.cubicTo (-14.0f, 2.1f, -5.0f, 2.5f, 1.0f, 2.0f);
    tail.shape.closeSubPath();
    for (const auto& [x, half] : { std::pair { -3.0f, 2.1f }, { -6.4f, 2.0f }, { -9.8f, 1.7f }, { -13.2f, 1.3f } })
        bands.shape.addRectangle (x, -half, 1.1f, 2.0f * half);
    k.under = { legs, knees, tail, bands };

    Piece chest { oval (4.4f, 0.0f, 5.2f, 3.9f), 0x0a1512, 0x6b4727 }, back { {}, 0x4a6a62, 0xc59b63 }, head { oval (10.9f, 0.0f, 2.2f, 2.2f), 0x07100e, 0x53371f }, feelers { {}, 0x07100e, 0x4a301c };
    addLine (back.shape, { { 1.4f, -1.5f }, { 6.8f, -1.4f } }, 0.75f);
    addLine (back.shape, { { 1.4f, 1.5f }, { 6.8f, 1.4f } }, 0.75f);
    addLine (feelers.shape, { { 12.6f, 0.0f }, { 23.0f, 0.0f } }, 0.95f);
    addPair (feelers.shape, { { 12.2f, 0.8f }, { 16.0f, 2.0f }, { 20.2f, 5.0f } }, 0.5f);
    for (const float t : { 0.35f, 0.5f, 0.65f, 0.8f })
        addPair (feelers.shape, { { between (12.2f, 20.2f, t), 0.5f + 4.2f * t * t + 0.8f * t }, { between (12.2f, 20.2f, t) + 1.2f, 2.8f + 4.2f * t * t + 0.8f * t } }, 0.34f);
    k.over = { feelers, head, chest, back };
    return k;
}

Kind midge()
{
    Kind k { "a midge", "midges" };
    Wing w;
    w.shape = leaf (15.0f, 2.3f, 2.9f);
    Piece veins { veinsOf (15.0f, 2.3f, 2.9f, 0.36f), 0x5d7c74, 0xa9b886, 0.9f };
    veins.shape.addPath (rimOf (w.shape, 0.4f));
    w.marks = { veins };
    w.shoulder = { 3.0f, 1.9f };
    w.flying = 1.7f;
    w.swing = 0.36f;
    w.folded = 2.92f;
    w.dark = 0x93b5a8;
    w.lit = 0xf3fff4;
    w.alpha = 0.58f;
    k.wings = { w };

    Piece legs { {}, 0x07110d, 0x4d4a24 }, tail { {}, 0x3c5736, 0x8f9a48 }, rings { {}, 0x14241a, 0x5b652c };
    addPair (legs.shape, { { 5.0f, 1.8f }, { 12.0f, 7.4f }, { 20.0f, 7.0f }, { 25.0f, 9.6f } }, 0.62f); // it holds its front legs up like feelers
    addPair (legs.shape, { { 2.6f, 2.2f }, { 3.6f, 10.4f }, { -1.0f, 15.6f } }, 0.62f, true);
    addPair (legs.shape, { { 0.6f, 2.0f }, { -5.0f, 9.0f }, { -12.6f, 13.6f } }, 0.62f, true);
    tail.shape.startNewSubPath (1.0f, -1.9f);
    tail.shape.cubicTo (-5.0f, -2.1f, -13.0f, -1.6f, -17.0f, 0.0f);
    tail.shape.cubicTo (-13.0f, 1.6f, -5.0f, 2.1f, 1.0f, 1.9f);
    tail.shape.closeSubPath();
    for (const float x : { -3.0f, -6.0f, -9.0f, -12.0f })
        rings.shape.addRectangle (x, -1.8f, 0.9f, 3.6f);
    k.under = { legs, tail, rings };

    Piece chest { oval (3.8f, 0.0f, 4.6f, 3.9f), 0x4a6742, 0xb0b85c }, back { {}, 0x22382a, 0x6a7030 }, head { oval (9.2f, 0.0f, 1.9f, 2.0f), 0x31492f, 0x8f9a48 }, feelers { {}, 0x7d9784, 0xe6e0b0 };
    for (const float y : { -1.9f, 0.0f, 1.9f })
        addLine (back.shape, { { 0.8f, y }, { 6.0f, 0.8f * y } }, 0.8f);
    for (const float side : { 1.0f, -1.0f }) // two great plumes: with these he hears her wings
    {
        const Pt from (10.2f, side * 0.9f), to (20.0f, side * 6.6f);
        addLine (feelers.shape, { from, to }, 0.5f);
        for (float t = 0.12f; t < 0.92f; t += 0.1f)
        {
            const Pt on (between (from.x, to.x, t), between (from.y, to.y, t));
            const auto hair = 4.6f * std::sin (pi * (0.25f + 0.62f * t));
            addLine (feelers.shape, { on, on.translated (0.95f * hair, -side * 0.18f * hair) }, 0.3f);
            addLine (feelers.shape, { on, on.translated (0.3f * hair, side * 0.95f * hair) }, 0.3f);
        }
    }
    k.over = { feelers, head, chest, back };
    k.size = 0.98f;
    return k;
}

Kind cricket()
{
    Kind k { "a cricket", "crickets" };
    Wing w; // its wings lie on its back, and it rubs one against the other
    w.shape = leaf (27.0f, 3.4f, 3.6f);
    Piece veins { veinsOf (27.0f, 3.4f, 3.6f, 0.5f), 0x3e5a34, 0x93ba55, 0.9f };
    w.marks = { veins };
    w.shoulder = { 8.0f, 2.0f };
    w.flying = 2.98f;
    w.swing = 0.09f;
    w.folded = 3.07f;
    w.dark = 0x5a7a45;
    w.lit = 0xcfe58e;
    w.alpha = 0.92f;
    k.wings = { w };

    Piece legs { {}, 0x2c5230, 0x5e9c40 }, thighs { {}, 0x36633a, 0x7cbc50 }, tail { oval (-5.0f, 0.0f, 15.0f, 5.4f), 0x2c5230, 0x6fae4a }, tips { {}, 0x24452a, 0x4c8236 };
    addPair (legs.shape, { { 7.0f, 4.0f }, { 12.0f, 10.0f }, { 17.4f, 11.6f } }, 1.2f, true);
    addPair (legs.shape, { { 2.0f, 4.6f }, { 1.6f, 12.0f }, { -2.4f, 15.6f } }, 1.2f, true);
    addPair (legs.shape, { { -15.6f, 15.0f }, { -27.0f, 8.8f }, { -31.0f, 9.6f } }, 1.3f, true);
    for (const float side : { 1.0f, -1.0f })
    {
        juce::Path thigh;
        thigh.startNewSubPath (-3.0f, side * 3.4f);
        thigh.cubicTo (-5.0f, side * 9.0f, -11.0f, side * 14.0f, -16.4f, side * 15.6f);
        thigh.cubicTo (-13.0f, side * 9.8f, -10.0f, side * 5.4f, -6.0f, side * 3.0f);
        thigh.closeSubPath();
        thighs.shape.addPath (thigh);
    }
    addPair (tips.shape, { { -19.0f, 1.2f }, { -25.0f, 3.0f } }, 0.9f);
    k.under = { legs, thighs, tail, tips };

    Piece chest { {}, 0x3a6a3c, 0x86c456 }, saddle { band (9.6f, 4.8f, 5.2f, 6.4f, 7.6f, 0.4f), 0x24452a, 0x4c8236 }, head { oval (15.4f, 0.0f, 3.9f, 4.4f), 0x427544, 0x95cf62 }, feelers { {}, 0x4a7450, 0x5d8a3c };
    chest.shape.addRoundedRectangle (5.0f, -5.1f, 8.6f, 10.2f, 3.4f);
    addPair (feelers.shape, { { 18.6f, 1.6f }, { 28.0f, 4.6f }, { 40.0f, 15.0f } }, 0.55f);
    k.over = { feelers, head, chest, saddle };
    k.size = 0.9f;
    return k;
}

/** All of them, from the slowest wings to the fastest. */
const std::array<Kind, (size_t) P::numKinds>& kinds()
{
    static const std::array<Kind, (size_t) P::numKinds> all { butterfly(), dragonfly(), moth(), bumblebee(), housefly(), mosquito(), midge(), cricket() };
    return all;
}

//==============================================================================
/** How an insect is just now. */
struct Pose
{
    Pt at;
    float size = 1.0f, heading = 0.0f; // the second in radians: 0 flies to the right
    float beat = 0.0f, blur = 0.0f;    // where its wings are (0 to 1, once round is one beat), and how much of a beat one picture of them shows
    float settled = 0.0f, open = 0.0f; // 0 to 1: it sits on the wall; how far it opens its wings there
    float light = 0.0f, alpha = 1.0f;
    bool isPink = false;               // the one that stands for the note you play
};

void drawInsect (juce::Graphics& g, const Kind& kind, const Pose& pose)
{
    const auto place = juce::AffineTransform::scale (pose.size * kind.size).rotated (pose.heading).translated (pose.at);
    const auto colourOf = [&] (juce::uint32 dark, juce::uint32 lit, float alpha)
    {
        auto c = mixed (dark, lit, pose.light);
        if (pose.isPink)
            c = rgb (0xb5304f).interpolatedWith (rgb (0xffc4cf), upTo1 (0.12f + 1.0f * c.getPerceivedBrightness()));
        return c.withAlpha (alpha * pose.alpha);
    };
    const auto draw = [&] (const std::vector<Piece>& pieces)
    {
        for (const auto& piece : pieces)
        {
            g.setColour (colourOf (piece.dark, piece.lit, piece.alpha));
            g.fillPath (piece.shape, place);
        }
    };

    draw (kind.under);
    // Slow wings are where they are. Fast ones are everywhere at once, as on a photograph with several exposures.
    const auto looks = pose.blur < 0.06f ? 1 : pose.blur < 0.4f ? 3 : 5;
    for (const auto& wing : kind.wings)
        for (int look = 0; look < looks; ++look)
        {
            const auto beat = std::sin (twoPi * (pose.beat - juce::jmin (1.0f, pose.blur) * (float) look / (float) looks));
            const auto alpha = 1.0f - std::pow (1.0f - juce::jmin (0.985f, wing.alpha), 1.0f / (float) looks);
            for (const float side : { 1.0f, -1.0f })
            {
                juce::AffineTransform turned;
                if (kind.claps) // seen from above, a wing that's going up gets narrower
                {
                    const auto up = between (0.52f + 0.78f * beat, 1.28f - 0.95f * pose.open, pose.settled);
                    turned = juce::AffineTransform::scale (1.0f, std::cos (up));
                }
                else
                    turned = juce::AffineTransform::rotation (between (wing.flying + wing.swing * beat, between (wing.folded, wing.flying, 0.45f * pose.open), pose.settled));
                const auto where = turned.translated (wing.shoulder).scaled (1.0f, side).followedBy (place);
                g.setColour (colourOf (wing.dark, wing.lit, alpha));
                g.fillPath (wing.shape, where);
                if (look % 2 == 0)
                    for (const auto& mark : wing.marks)
                    {
                        g.setColour (colourOf (mark.dark, mark.lit, mark.alpha * (looks == 1 ? 1.0f : looks == 3 ? 0.6f : 0.42f)));
                        g.fillPath (mark.shape, where);
                    }
            }
        }
    draw (kind.over);
}

/** Insects whose wings are too fast to see, as pictures of their own, each in a few brightnesses. Nine of them drawn line by line would take
    too long. */
class Portraits
{
public:
    void draw (juce::Graphics& g, int kind, const Pose& pose)
    {
        constexpr int brightnesses = 9;
        const auto light = juce::roundToInt (pose.light * (float) (brightnesses - 1));
        const auto fine = 1.7f * juce::jmin (4.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); // points to a unit
        auto it = std::find_if (all.begin(), all.end(), [&] (const Portrait& p) { return p.kind == kind && p.light == light && juce::approximatelyEqual (p.fine, fine); });
        if (it == all.end())
        {
            if (all.size() >= 40)
                all.erase (all.begin());
            const auto half = (int) std::ceil (reach * fine);
            all.push_back ({ kind, light, fine, juce::Image (juce::Image::ARGB, 2 * half, 2 * half, true) });
            it = std::prev (all.end());
            juce::Graphics into (it->image);
            Pose posing;
            posing.at = { (float) half, (float) half };
            posing.size = fine;
            posing.blur = 1.0f;
            posing.light = (float) light / (float) (brightnesses - 1);
            drawInsect (into, kinds()[(size_t) kind], posing);
        }
        const auto half = -0.5f * (float) it->image.getWidth();
        g.setOpacity (pose.alpha);
        g.drawImageTransformed (it->image, juce::AffineTransform::translation (half, half).scaled (pose.size / fine).rotated (pose.heading).translated (pose.at));
    }

private:
    static constexpr float reach = 41.0f; // in units: nothing of an insect is further from its middle
    struct Portrait { int kind, light; float fine; juce::Image image; };
    std::vector<Portrait> all;
};

//==============================================================================
/** A summer night on the porch. The louder you play, the brighter the lamp burns. Each insect that flies round it is the kind that beats its
    wings as fast as the sound does, and it's where you hear it. When the lights go out they sit down on the wall. */
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), sceneHeight)
    {
        for (size_t i = 0; i < flock.size(); ++i)
        {
            flock[i].round = 2.4f * (float) i + 5.3f;
            flock[i].bob = 2.4f * (float) i + 0.4f; // (the golden angle: then no two of them go up and down together)
        }
    }

    void move (const Moment& m) override
    {
        const auto t = (float) m.seconds;
        time += m.seconds;
        const auto shareIn = [t] (float seconds) { return 1.0f - std::exp (-t / seconds); };
        const auto wave = [this] (double speed, double from) { return (float) std::sin (speed * time + from); };

        // Switched off, all of it comes to rest within half a second, and always in the same place
        awake = juce::jlimit (0.0f, 1.0f, awake + (m.on ? t / 0.7f : -t / 0.4f));
        const auto lively = smooth (awake), dark = m.light (P::darkness);
        settled = 1.0f - lively * (1.0f - smooth (upTo1 (dark)));
        const auto burns = (0.42f + 0.58f * upTo1 (1.5f * m.light (P::brightness))) * (0.97f + 0.03f * wave (31.0, 0.0)) * (1.0f - dark) * lively;
        ease (burning, burns, awake > 0.0f ? shareIn (0.039f) : 1.0f);

        const auto howMany = (float) P::insectCount (m.knob (P::swarm)), flit = m.knob (P::flit);
        ease (company, howMany > 1.05f ? 1.0f : 0.0f, shareIn (0.3f));
        ease (usualSize, howMany < 1.5f ? 1.34f : howMany < 4.5f ? 1.05f : 0.88f, shareIn (0.3f));
        for (int i = 0; i < P::numInsects; ++i)
        {
            auto& b = flock[(size_t) i];
            const auto light = [&] (int first) { return m.light (first + i); };
            ease (b.there, upTo1 (howMany - (float) i), shareIn (0.12f));
            ease (b.dart, light (P::darting) * flit, shareIn (0.03f));

            // who it is: whoever beats their wings that fast, darting aside. In the dark they stay who they were.
            const auto own = P::wingHz (m.knob (P::wings)) * std::pow (2.0, P::octavesApart (i, m.knob (P::swarm)));
            b.hz = m.on ? light (P::beating) : (float) own;
            if (! m.on)
                b.kind = P::kindAt (own);
            else if (const auto calm = (double) b.hz * std::pow (2.0, -2.1 * light (P::darting) * flit * flit); dark < 0.01f && (b.kind < 0 || P::kindAt (1.03 * calm) == P::kindAt (calm / 1.03)))
                b.kind = P::kindAt (calm);
            b.beat = std::fmod (b.beat + b.hz * t, 1.0f);

            // Round the lamp it goes, as fast as it does in the sound and where it is there, if one's eyes can follow
            const auto way = i % 2 == 0 ? 1.0f : -1.0f, heard = (0.5f + 0.16f * (float) i) * (1.0f + 3.0f * flit);
            auto step = way * between (0.75f * (1.0f + 1.3f * flit), juce::jmin (2.4f, heard), company) * t;
            if (const auto there = light (P::circling); ! juce::approximatelyEqual (std::exchange (b.heardAt, there), there) && heard < 2.4f && company > 0.5f)
                step += juce::jlimit (-1.2f * t, 1.2f * t, 0.1f * turnBetween (b.round, there));
            b.round += step * (1.0f - settled);
            b.bob += (1.17f + 0.045f * (float) (i * 5 % 9)) * step * (1.0f - settled);

            const auto wide = between (64.5f, 48.4f + 14.9f * (float) (i % 4), company);
            b.depth = std::cos (b.round) * (1.0f - settled);
            Pt flying (lampAt.x + 1.65f * wide * std::sin (b.round) + 7.4f * wave (2.3, 1.9 * i) + 43.0f * b.dart - 9.0f * (1.0f - company),
                       lampAt.y + 12.0f + 0.72f * wide * std::sin (b.bob) + 3.7f * wave (3.1, i) - 37.0f * b.dart);
            flying = keptInside (flying);
            const auto before = std::exchange (b.at, settled < 1.0f ? flying + (spots[(size_t) i] - flying) * settled : spots[(size_t) i]);
            const auto gone = b.at - before;
            if (gone.getDistanceFromOrigin() > 8.0f * t)
                b.heading += turnBetween (b.heading, std::atan2 (gone.y, gone.x)) * shareIn (0.13f);
            b.size = usualSize * (1.0f + 0.24f * b.depth);

            b.trail.erase (std::remove_if (b.trail.begin(), b.trail.end(), [this] (const Trace& p) { return time - p.when > trailSeconds; }), b.trail.end());
            if (settled < 0.6f && b.there > 0.05f)
                b.trail.push_back ({ b.at, time });
            else if (awake <= 0.0f)
                b.trail.clear();
        }

        // Courting: the pink one is the note you play, and the two circle each other
        const auto courting = m.knob (P::court), played = m.light (P::played);
        if (played > 0.0f && std::abs (played / juce::jmax (1.0f, note) - 1.0f) > 0.01f)
            note = played;
        ease (pair, courting > 0.02f && played > 0.0f && settled < 0.5f ? 1.0f : 0.0f, awake > 0.0f ? shareIn (0.2f) : 1.0f);
        pairTurn = std::fmod (pairTurn + 2.4f * (1.4f - 0.4f * courting) * t, twoPi);
        const auto pairApart = between (74.0f, 56.0f, courting);
        mateAt = keptInside (flock[0].at - Pt (pairApart * std::cos (pairTurn), 0.66f * pairApart * std::sin (pairTurn)));
        findWords (m, dark);
    }

private:
    struct Trace { Pt at; double when; };
    struct Flyer
    {
        float there = 0.0f;             // how much of it one sees
        int kind = -1;
        float hz = 1.0f, beat = 0.0f;   // its wings
        float round = 0.0f, bob = 0.0f; // how far round the lamp it is, and how far up or down, in radians
        float heardAt = 0.0f, dart = 0.0f;
        float depth = 0.0f;             // 1 is in front of the lamp, -1 behind it
        Pt at;
        float size = 1.0f, heading = 0.0f;
        std::vector<Trace> trail;
    };
    static constexpr double trailSeconds = 0.45;
    /** Where each of them sits when the lamp is out. */
    static constexpr std::array<std::pair<float, float>, (size_t) P::numInsects> places { { { 442.0f, 137.0f }, { 397.0f, 166.0f }, { 602.0f, 96.0f }, { 424.0f, 196.0f }, { 530.0f, 196.0f }, { 606.0f, 152.0f }, { 470.0f, 66.0f }, { 391.0f, 124.0f }, { 582.0f, 202.0f } } };
    struct Spots
    {
        Pt operator[] (size_t i) const { return { places[i].first, places[i].second }; }
    };
    static constexpr Spots spots {};

    /** Where it may fly: it turns away softly before it gets into the words on the left, or out of the picture. */
    static Pt keptInside (Pt p)
    {
        const auto keptAfter = [] (float v, float wall, float room) { return v < wall + room ? wall + room * std::exp ((v - wall - room) / room) : v; };
        return { -keptAfter (-keptAfter (p.x, 257.0f, 26.0f), -616.0f, 30.0f), keptAfter (p.y, 15.0f, 24.0f) };
    }
    /** The shorter way round from one direction to another. */
    static float turnBetween (float from, float to) { return std::remainder (to - from, twoPi); }

    //==============================================================================
    /** Who's flying, and how fast. It goes by the knobs, or by the note that has tuned the first one's wings, but not by their darting: then one couldn't read it. */
    void findWords (const Moment& m, float dark)
    {
        const auto knob = P::wingHz (m.knob (P::wings));
        const auto swarm = (double) m.knob (P::swarm), howMany = P::insectCount (swarm);
        const auto tuned = m.knob (P::court) > 0.02f ? (double) m.light (P::meant) : 0.0; // (0 while it's off, or hasn't played yet)
        const auto meant = tuned > 0.0 ? tuned : knob;
        if (std::abs (meant / shownHz - 1.0) > (juce::approximatelyEqual (meant, knob) ? 0.0 : 0.01))
            shownHz = juce::jmax (1.0, meant);

        words.clear();
        const bool isOut = dark > 0.5f;
        if (howMany < 1.5)
        {
            words.add (juce::String (kinds()[(size_t) (isOut && flock[0].kind >= 0 ? flock[0].kind : P::kindAt (shownHz))].one) + (isOut ? " on the wall, " + P::hzText (m.light (P::beating)) : ", " + P::hzText (shownHz)));
            return;
        }
        std::array<int, (size_t) P::numKinds> counts {};
        auto slowest = 1.0e9, fastest = 0.0;
        for (int i = 0; i < P::numInsects && (double) i + 0.5 < howMany; ++i)
        {
            const auto hz = isOut ? (double) m.light (P::beating + i) : knob * std::pow (2.0, P::octavesApart (i, swarm));
            slowest = juce::jmin (slowest, hz);
            fastest = juce::jmax (fastest, hz);
            ++counts[(size_t) (isOut && flock[(size_t) i].kind >= 0 ? flock[(size_t) i].kind : P::kindAt (hz))];
        }
        juce::StringArray who;
        for (size_t i = counts.size(); i-- > 0;)
            if (counts[i] > 0)
                who.add (counts[i] == 1 ? juce::String (kinds()[i].one) : juce::String (counts[i]) + " " + kinds()[i].many);
        if (who.size() > 2)
        {
            words.add (who[0] + ", " + who[1]);
            who.removeRange (0, 2);
            words.add ("and " + who.joinIntoString (" and "));
        }
        else
            words.add (who.joinIntoString (" and "));
        words.add ((isOut ? "on the wall, " : "") + P::hzText (slowest).upToLastOccurrenceOf (" Hz", false, false) + " to " + P::hzText (fastest));
    }

    void drawWords (juce::Graphics& g) const
    {
        g.setFont (style().font (15.0f));
        g.setColour (style().nameInk.withAlpha (0.92f));
        auto line = Rect (20.0f, 77.0f, 230.0f, 18.0f);
        for (const auto& text : words)
        {
            g.drawText (text, line, juce::Justification::centredLeft, false);
            line.translate (0.0f, 17.0f);
        }
        if (pair > 0.02f)
        {
            g.setColour (rgb (0xffa9b8, 0.95f * pair));
            g.drawText ("your note, " + P::hzText (note), line, juce::Justification::centredLeft, false);
        }
    }

    //==============================================================================
    void drawBehind (juce::Graphics& g) override
    {
        // (This is called once for every size. From any closer than four times life-size the lamplight needn't get sharper.)
        if (const auto scale = juce::jmin (4.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); ! lamplight.isMadeFor (scale))
            lamplight.make (scale);
        drawGarden (g);
        drawPorch (g, false);
        drawLamp (g, 0.0f);
    }

    void drawMoving (juce::Graphics& g) override
    {
        lamplight.draw (g, burning);
        drawFireflies (g);

        std::array<size_t, (size_t) P::numInsects> order {};
        for (size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::sort (order.begin(), order.end(), [this] (size_t a, size_t b) { return flock[a].depth < flock[b].depth; });
        for (const auto i : order)
            drawTrail (g, flock[i]);
        bool isLampDrawn = false;
        for (const auto i : order)
        {
            if (flock[i].depth >= 0.0f && ! std::exchange (isLampDrawn, true))
                drawLampAgain (g);
            drawFlyer (g, i);
        }
        if (! isLampDrawn)
            drawLampAgain (g);
        drawWords (g);
    }

    /** Over those that fly behind it. */
    void drawLampAgain (juce::Graphics& g) const
    {
        drawLamp (g, burning);
        if (burning > 0.01f)
        {
            g.setOpacity (upTo1 (burning));
            g.drawImage (glare, Rect (54.0f, 54.0f).withCentre (lampAt.translated (0.0f, 2.0f)));
        }
    }

    float lightAt (Pt at) const { return upTo1 (1.5f * burning / (1.0f + juce::square (at.getDistanceFrom (lampAt) / 170.0f))); }

    void drawFlyer (juce::Graphics& g, size_t i)
    {
        const auto& b = flock[i];
        if (b.there < 0.02f || b.kind < 0)
            return;
        Pose pose;
        pose.at = b.at;
        pose.size = b.size;
        const auto sits = -0.5f * pi + 0.5f * ((float) (i % 3) - 1.0f) + (i == 0 ? 0.3f : 0.0f);
        pose.heading = settled < 1.0f ? b.heading + turnBetween (b.heading, sits) * settled : sits;
        const bool isSlow = b.hz < 20.0f;
        pose.blur = (isSlow ? b.hz / 30.0f : 1.0f) * (1.0f - settled);
        pose.beat = isSlow || settled > 0.0f ? b.beat : (float) std::fmod (0.4 * time + 0.17 * (double) i, 1.0); // (too fast to see: then they only shimmer)
        pose.settled = settled;
        pose.open = between (0.3f, 0.5f - 0.5f * std::cos (twoPi * b.beat), smooth (awake));
        pose.light = lightAt (b.at);
        pose.alpha = upTo1 (b.there);

        if (i == 0 && pair > 0.02f) // the two of them on their dotted way round each other
        {
            const auto apart = b.at - mateAt;
            const auto half = 0.5f * apart.getDistanceFromOrigin();
            juce::Path dots;
            for (int dot = 0; dot < 26; ++dot)
            {
                const auto a = twoPi * (float) dot / 26.0f;
                dots.addEllipse (Rect (2.1f, 2.1f).withCentre ({ half * std::cos (a), 0.66f * half * std::sin (a) }));
            }
            g.setColour (rgb (0xffa3b4, 0.85f * pair));
            g.fillPath (dots, juce::AffineTransform::rotation (std::atan2 (apart.y, apart.x)).translated (b.at - apart * 0.5f));
            auto mate = pose;
            mate.at = mateAt;
            mate.size = 0.84f * b.size;
            mate.heading = pairTurn + 0.5f * pi;
            mate.blur = note / 30.0f;
            mate.alpha = pair;
            mate.isPink = true;
            drawInsect (g, kinds()[(size_t) b.kind], mate);
        }
        if (company > 0.5f && ! isSlow && settled < 0.02f)
            portraits.draw (g, b.kind, pose);
        else
            drawInsect (g, kinds()[(size_t) b.kind], pose);
    }

    /** Where it has just been. */
    void drawTrail (juce::Graphics& g, const Flyer& b) const
    {
        for (size_t i = 1; i < b.trail.size(); ++i)
        {
            const auto from = b.trail[i - 1].at, to = b.trail[i].at;
            const auto fresh = 1.0f - (float) ((time - b.trail[i].when) / trailSeconds);
            if (from.getDistanceFrom (to) > 60.0f || fresh <= 0.0f)
                continue;
            g.setColour (rgb (0xffe9a8, 0.34f * fresh * b.there * (1.0f - settled)));
            juce::Path line;
            line.startNewSubPath (from);
            line.lineTo (to);
            g.strokePath (line, juce::PathStrokeType (0.5f + 1.0f * fresh, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
    }

    /** Single points, here and there. Each has a piece of the garden for itself, and doesn't shine while its neighbours do. */
    void drawFireflies (juce::Graphics& g) const
    {
        static constexpr std::array<float, 9> heights { 181.0f, 206.0f, 163.0f, 197.0f, 190.0f, 168.0f, 205.0f, 177.0f, 171.0f };
        for (size_t i = 0; i < heights.size(); ++i)
        {
            const auto n = (double) i;
            const auto shines = (float) std::sin (1.1 * time + juce::MathConstants<double>::pi * (double) (i % 2) + 0.35 * (double) (i % 3));
            if (shines <= 0.05f)
                continue;
            const auto x = 26.0f + 39.0f * (float) i + 8.0f * (float) std::sin (0.7 * time + 1.7 * n), y = heights[i] + 6.0f * (float) std::sin (0.9 * time + 3.1 * n);
            g.setOpacity (shines * shines * smooth (awake));
            g.drawImage (spark, Rect (16.0f, 16.0f).withCentre ({ x, y }));
        }
    }

    /** The grass and the flowers in front of everything. */
    void drawInFront (juce::Graphics& g) override
    {
        Dice dice (4);
        const auto grow = [&] (int blades, float tallest)
        {
            for (int i = 0; i < blades; ++i)
            {
                const auto x = dice() * width, tall = tallest * (0.3f + 0.7f * dice()) * (0.72f + 0.28f * std::sin (x / 31.0f)), lean = (dice() - 0.5f) * 11.0f, thick = 1.0f + 1.1f * dice();
                juce::Path blade;
                blade.startNewSubPath (x - thick, height + 2.0f);
                blade.quadraticTo (x - 0.5f * thick + 0.2f * lean, height - 0.55f * tall, x + lean, height - tall);
                blade.quadraticTo (x + thick + 0.2f * lean, height - 0.5f * tall, x + thick, height + 2.0f);
                blade.closeSubPath();
                g.setColour (rgb (i % 3 == 0 ? 0x17402f : i % 3 == 1 ? 0x0b241d : 0x113327));
                g.fillPath (blade);
            }
        };
        grow (120, 25.0f);
        constexpr int flowers = 23;
        for (int i = 0; i < flowers; ++i)
        {
            const auto x = 10.0f + 16.4f * (float) i + 11.0f * (dice() - 0.5f), tall = 10.0f + 9.0f * (float) (i * 2 % 3) + 8.0f * dice(), r = 1.5f + 0.9f * dice(), turn = dice(), sway = 7.0f * (dice() - 0.5f);
            const Pt top (x + sway, height - tall);
            juce::Path stem, petals;
            stem.startNewSubPath (x, height + 2.0f);
            stem.quadraticTo (x - 0.2f * sway, height - 0.6f * tall, top.x, top.y);
            g.setColour (rgb (0x1a4632));
            g.strokePath (stem, juce::PathStrokeType (1.2f));
            for (int j = 0; j < 5; ++j)
                petals.addEllipse (Rect (2.0f * r, 2.0f * r).withCentre (top.getPointOnCircumference (1.2f * r, twoPi * ((float) j + turn) / 5.0f)));
            static constexpr std::array<juce::uint32, 3> colours { 0xb7a9cc, 0xcb8496, 0xcfc59b };
            g.setColour (rgb (colours[(size_t) (i % 3)]));
            g.fillPath (petals);
            g.setColour (rgb (0xe0bd58));
            disc (g, top, 0.6f * r);
        }
        grow (110, 15.0f);
    }

    std::array<Flyer, (size_t) P::numInsects> flock;
    Lamplight lamplight;
    Portraits portraits;
    double time = 0.0, shownHz = 1.0;
    float awake = 1.0f, settled = 0.0f;        // 0 to 1: the pedal is on; they sit on the wall
    float burning = 0.4f;                      // the lamp, 0 to 1
    float company = 0.0f, usualSize = 1.34f;   // 0 to 1: there's more than one of them; how big they are
    float note = 0.0f, pair = 0.0f, pairTurn = 0.0f; // the pink one
    Pt mateAt;
    juce::StringArray words;
    const juce::Image spark = roundLight ({ { 0.0, 0xfff6ffc4 }, { 0.1, 0xf0eeffa0 }, { 0.22, 0xa0dcf87c }, { 0.45, 0x42cdf06a }, { 1.0, 0x00cdf06a } }, 64),
                      glare = roundLight ({ { 0.0, 0xfffffbe8 }, { 0.24, 0xe6fff3c8 }, { 0.42, 0x66ffe7a0 }, { 1.0, 0x00ffd878 } }, 128);
};
} // namespace

std::unique_ptr<juce::Component> makePorchLightFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::wings, P::court, P::swarm, P::flit, P::lamp, P::sting, P::spread, P::dusk, P::mix, P::volume };
    l.keys = { { P::notes, 18, 74, { 46, 42, 48 } }, { P::beat, 246, 70, { 56, 46 } }, { P::order, 440, 74, { 46, 44 } } };
    l.hold = P::lightsOut;
    l.pose = 1.4;
    return std::make_unique<LivingFace> (p, slot, "porchlight", style(), std::move (l), std::make_unique<Scene>());
}

void drawPorchLightBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Lights out"); }
} // namespace pe
