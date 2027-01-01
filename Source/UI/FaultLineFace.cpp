#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/FaultLine.h"

#include <BinaryData.h>

#include <array>
#include <cmath>
#include <functional>
#include <memory>
#include <tuple>
#include <utility>
#include <vector>

namespace pe
{
namespace
{
using P = FaultLine;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xffe7a548);
        l.enamelBottom = juce::Colour (0xffb9562c);
        l.edge = juce::Colour (0xff73311a);
        l.ink = juce::Colour (0xff2a140c);
        l.softInk = juce::Colour (0xff4f2512);
        l.key = juce::Colour (0xfffbe3b8);
        l.keyInk = juce::Colour (0xff2a140c);
        l.knob = juce::Colour (0xff2a1a16);
        l.cap = juce::Colour (0xff4b2a1e);
        l.pointer = juce::Colour (0xffffe7b4);
        l.track = juce::Colour (0xff8d4422);
        l.arc = juce::Colour (0xfffff3d6);
        l.nameInk = juce::Colour (0xfffdf2da);
        l.nameShade = juce::Colour (0xcc0c2e31);
        l.typeface = "DIN Alternate";
        l.typefaceStyle = juce::Font::bold;
        l.nameSize = 13.8f;
        l.settingSize = 13.0f;
        l.lettering = BinaryData::name_faultline_png;
        l.letteringSize = BinaryData::name_faultline_pngSize;
        return l;
    }();
    return s;
}

//==============================================================================
// Everything is measured on the picture: 636 x 282, its corner at 0, 0.

constexpr int sceneHeight = 282;
constexpr float wide = (float) livingSceneWidth, high = (float) sceneHeight;
constexpr float top = 121.0f;      // where the ground begins, on the left and with nobody playing
constexpr float skyOnly = 46.0f;   // nothing of the ground ever gets higher than this
constexpr float lower = 14.5f;     // how much deeper the right side lies
constexpr float penAt = 604.0f, lineAt = 257.0f; // the seismograph

juce::Colour rgb (juce::uint32 colour, float alpha = 1.0f) { return juce::Colour (0xff000000 | colour).withAlpha (alpha); }
float blend (float a, float b, float t) { return a + (b - a) * t; }
float upTo1 (float v) { return juce::jlimit (0.0f, 1.0f, v); }
float smooth (float v) { v = upTo1 (v); return v * v * (3.0f - 2.0f * v); }

/** Where the fault runs, at a height. */
constexpr float faultAt (float y) { return 0.63f * wide + 0.3f * (y - top); }

// What the ground is made of, from the turf down: how far below its surface each begins
constexpr float soilFrom = 3.6f, groundFrom = 14.5f;
float sandFrom (float soft) { return groundFrom + 28.0f + 24.0f * soft; }
constexpr float limestoneFrom = 17.0f, clayFrom = 36.0f, slateFrom = 57.0f, darkFrom = 72.0f, deepestFrom = 92.0f; // these below the sand

/** No layer is flat: how much deeper one lies here than it would if it were. */
float relief (float x, int layer) { return (4.2f * std::sin (x / 210.0f + 1.3f * (float) layer) + 2.7f * std::sin (x / 83.0f + 2.1f * (float) layer)) * (layer > 0 ? 1.0f : 0.7f); }

//==============================================================================
// Pixels: alpha, red, green and blue in one number, already multiplied by alpha
using Pixel = juce::uint32;
Pixel pixelOf (juce::Colour c) { return c.getPixelARGB().getNativeARGB(); }
/** share: of b, 0 to 256. (It spreads the four bytes out, so that one multiplication does for all of them.) */
inline Pixel mix (Pixel a, Pixel b, juce::uint32 share) noexcept
{
    constexpr juce::uint64 apart = 0x00ff00ff00ff00ffull;
    const auto x = (a | (juce::uint64) a << 24) & apart, y = (b | (juce::uint64) b << 24) & apart;
    const auto mixed = ((x << 8) + (y - x) * share) >> 8 & apart;
    return (Pixel) (mixed | mixed >> 24);
}
/** Lays a colour over what's there already, and nothing where there's nothing. */
inline void tint (Pixel& to, Pixel colour, float share) noexcept { to = mix (to, colour, (juce::uint32) (share * 256.0f) * (to >> 24) / 255u); }

/** A picture to take pixels from. */
struct Texture
{
    Texture() = default;
    Texture (int w, int h, float scale, const std::function<void (juce::Graphics&)>& draw) : width (w), height (h), pixels ((size_t) (w * h))
    {
        juce::Image image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
        {
            juce::Graphics g (image);
            g.addTransform (juce::AffineTransform::scale (scale));
            draw (g);
        }
        const juce::Image::BitmapData data (image, juce::Image::BitmapData::readOnly);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                pixels[(size_t) (y * w + x)] = reinterpret_cast<const juce::PixelARGB*> (data.getPixelPointer (x, y))->getNativeARGB();
    }
    int width = 0, height = 0;
    std::vector<Pixel> pixels;
};

//==============================================================================
/** A line through places that are worked out one by one, every so many units from left to right. */
template <typename HeightAt>
juce::Path across (float every, HeightAt&& heightAt)
{
    juce::Path p;
    p.startNewSubPath (-8.0f, heightAt (-8.0f));
    for (float x = every - 8.0f; x < wide + 8.0f + every; x += every)
        p.lineTo (x, heightAt (x));
    return p;
}

/** An uneven stone with corners. */
juce::Path stone (juce::Random& dice, Pt at, float size, float flat)
{
    juce::Path p;
    const int corners = 5 + dice.nextInt (3);
    const auto turn = juce::MathConstants<float>::twoPi * dice.nextFloat();
    for (int i = 0; i < corners; ++i)
    {
        const auto angle = turn + juce::MathConstants<float>::twoPi * ((float) i + 0.5f * dice.nextFloat()) / (float) corners, r = size * (0.7f + 0.3f * dice.nextFloat());
        const Pt corner (at.x + r * std::sin (angle), at.y + r * flat * std::cos (angle));
        if (i == 0)
            p.startNewSubPath (corner);
        else
            p.lineTo (corner);
    }
    p.closeSubPath();
    return p;
}

/** Everything that the ground is painted with, at one size. */
struct Materials
{
    explicit Materials (float s) : scale (s), width ((int) std::ceil (wide * s))
    {
        const auto picture = [this] (float height, const std::function<void (juce::Graphics&)>& draw) { return Texture (width, (int) std::ceil (height * scale) + 2, scale, draw); };
        grounds[0] = picture (groundHeight, drawRock);
        grounds[1] = picture (groundHeight, drawGravel);
        grounds[2] = picture (groundHeight, drawClay);
        grounds[3] = picture (groundHeight, drawLakeBed);
        soil = picture (soilHeight, [] (juce::Graphics& g) { drawSoil (g, rgb (0x4b2a1e), rgb (0x7b4a33), rgb (0x8a5c40)); });
        wetSoil = picture (soilHeight, [] (juce::Graphics& g) { drawSoil (g, rgb (0x2b4a4d), rgb (0x45686a), rgb (0x5b7d78)); });
        below = picture (belowHeight, drawBelow);

        juce::Random dice (17);
        auto blade = 0.0f;
        for (int i = 0; i < width; ++i)
        {
            const auto x = ((float) i + 0.5f) / scale;
            if (i % juce::jmax (1, juce::roundToInt (1.1f * scale)) == 0)
                blade = 0.9f * dice.nextFloat() * dice.nextFloat() + (dice.nextInt (19) == 0 ? 0.9f : 0.0f);
            turfAt.push_back (relief (x, 0) - blade);
            soilAt.push_back (relief (x, 0) + soilFrom);
            groundAt.push_back (relief (x, 1) + groundFrom);
            sandAt.push_back (relief (x, 2));
        }
    }

    static constexpr float soilHeight = 30.0f, groundHeight = 76.0f, belowHeight = 186.0f; // of the pictures
    static constexpr float soilTop = -4.0f, groundTop = 5.0f, belowTop = -9.0f;             // how far below the surface (or the sand's) their first line is
    const float scale;
    const int width;
    std::array<Texture, 4> grounds; // rock, gravel, clay and an old lake bed
    Texture soil, wetSoil, below;
    std::vector<float> turfAt, soilAt, groundAt, sandAt; // for each column, how far below the surface each begins (the sand's from where it would be if it were flat)

private:
    static void drawSoil (juce::Graphics& g, juce::Colour earth, juce::Colour crumbs, juce::Colour roots)
    {
        g.fillAll (earth);
        juce::Random dice (5);
        for (int i = 0; i < 330; ++i)
        {
            g.setColour (crumbs.withAlpha (0.35f + 0.6f * dice.nextFloat()));
            g.fillPath (stone (dice, { wide * dice.nextFloat(), soilHeight * dice.nextFloat() }, 0.6f + 1.2f * dice.nextFloat() * dice.nextFloat(), 0.7f));
        }
        g.setColour (roots.withAlpha (0.5f));
        for (int i = 0; i < 46; ++i)
        {
            const auto x = wide * dice.nextFloat(), y = soilFrom - soilTop + relief (x, 0), lean = 7.0f * (dice.nextFloat() - 0.5f);
            juce::Path root;
            root.startNewSubPath (x, y - 1.0f);
            root.quadraticTo (x + 0.1f * lean, y + 3.0f, x + lean, y + 3.5f + 4.5f * dice.nextFloat());
            g.strokePath (root, juce::PathStrokeType (0.6f));
        }
    }

    /** Stiff rock, broken into blocks. */
    static void drawRock (juce::Graphics& g)
    {
        const auto base = rgb (0x8f8a80);
        g.fillAll (base);
        juce::Random dice (31);
        constexpr int blocks = 27, courses = 6;
        std::array<std::array<Pt, blocks + 1>, courses + 1> corners;
        for (int j = 0; j <= courses; ++j)
            for (int i = 0; i <= blocks; ++i)
            {
                const auto x = ((float) i - 0.5f + 0.62f * (dice.nextFloat() - 0.5f) + (j % 2 != 0 ? 0.5f : 0.0f)) * wide / (float) (blocks - 1);
                corners[(size_t) j][(size_t) i] = { x, ((float) j + 0.55f * (dice.nextFloat() - 0.5f)) * groundHeight / (float) courses + relief (x, 1) };
            }
        for (size_t j = 0; j < courses; ++j)
            for (size_t i = 0; i < blocks; ++i)
            {
                juce::Path block;
                block.startNewSubPath (corners[j][i]);
                block.lineTo (corners[j][i + 1]);
                block.lineTo (corners[j + 1][i + 1]);
                block.lineTo (corners[j + 1][i]);
                block.closeSubPath();
                const auto shade = dice.nextFloat() - 0.5f;
                g.setColour (shade > 0.0f ? juce::Colours::white.withAlpha (0.20f * shade) : juce::Colours::black.withAlpha (-0.22f * shade));
                g.fillPath (block);
                g.setColour (rgb (0x4f4a45, 0.5f));
                g.strokePath (block, juce::PathStrokeType (0.55f));
                if (dice.nextInt (3) == 0) // a crack across it
                {
                    g.setColour (rgb (0x4f4a45, 0.4f));
                    const auto between = [&] (Pt a, Pt b) { return a + (b - a) * (0.3f + 0.4f * dice.nextFloat()); };
                    g.drawLine ({ between (corners[j][i], corners[j][i + 1]), between (corners[j + 1][i], corners[j + 1][i + 1]) }, 0.45f);
                }
            }
    }

    static void drawGravel (juce::Graphics& g)
    {
        g.fillAll (rgb (0xaa8d67));
        juce::Random dice (12);
        for (int j = 0; j < 10; ++j)
            for (int i = 0; i < 62; ++i)
            {
                const auto x = ((float) i + dice.nextFloat()) * wide / 62.0f, y = ((float) j + dice.nextFloat()) * groundHeight / 10.0f + relief (x, 1);
                const auto kind = dice.nextFloat();
                g.setColour (kind < 0.55f ? rgb (0x6d5740, 0.5f) : kind < 0.8f ? rgb (0x8f7350, 0.9f) : rgb (0xcdb48c, 0.6f));
                g.fillPath (stone (dice, { x, y }, 1.2f + 3.2f * dice.nextFloat() * dice.nextFloat(), 0.68f));
            }
    }

    /** Thin lines that follow the layer. */
    static void streaks (juce::Graphics& g, juce::Random& dice, int layer, float from, float to, int count, float shortest, float longest, float thick)
    {
        for (int i = 0; i < count; ++i)
        {
            const auto x = (wide + 40.0f) * dice.nextFloat() - 20.0f, y = blend (from, to, dice.nextFloat()), length = blend (shortest, longest, dice.nextFloat());
            juce::Path line;
            line.startNewSubPath (x, y + relief (x, layer));
            line.quadraticTo (x + 0.5f * length, y + relief (x + 0.5f * length, layer) + 1.2f * (dice.nextFloat() - 0.5f), x + length, y + relief (x + length, layer));
            g.strokePath (line, juce::PathStrokeType (thick * (0.7f + 0.6f * dice.nextFloat()), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    static void drawClay (juce::Graphics& g)
    {
        g.fillAll (rgb (0xc48f4e));
        juce::Random dice (77);
        g.setColour (rgb (0x9b6a33, 0.55f));
        streaks (g, dice, 1, -6.0f, groundHeight, 120, 10.0f, 46.0f, 1.0f);
        g.setColour (rgb (0xe0b377, 0.5f));
        streaks (g, dice, 1, -6.0f, groundHeight, 70, 10.0f, 38.0f, 0.9f);
        for (int i = 0; i < 70; ++i)
        {
            const auto x = wide * dice.nextFloat();
            g.setColour (rgb (0x8a5d30, 0.5f));
            g.fillPath (stone (dice, { x, groundHeight * dice.nextFloat() }, 1.0f + 1.8f * dice.nextFloat(), 0.6f));
        }
    }

    /** Mud that settled year after year, with shells in it. */
    static void drawLakeBed (juce::Graphics& g)
    {
        g.fillAll (rgb (0x3f7d79));
        juce::Random dice (40);
        for (float y = -8.0f; y < groundHeight + 8.0f; y += 2.6f + 3.4f * dice.nextFloat())
        {
            const auto year = across (8.0f, [y] (float x) { return y + relief (x, 1) + 0.7f * std::sin (x / 19.0f + 0.9f * y); });
            g.setColour (dice.nextBool() ? rgb (0x2c6265, 0.35f + 0.35f * dice.nextFloat()) : rgb (0x6fa79a, 0.2f + 0.3f * dice.nextFloat()));
            g.strokePath (year, juce::PathStrokeType (0.6f + 1.3f * dice.nextFloat()));
        }
        for (int i = 0; i < 34; ++i)
        {
            const auto size = 1.6f + 1.5f * dice.nextFloat();
            const auto place = juce::AffineTransform::rotation (2.6f * (dice.nextFloat() - 0.5f)).translated (wide * ((float) i + dice.nextFloat()) / 34.0f, 6.0f + (groundHeight - 10.0f) * dice.nextFloat());
            juce::Path shell, ribs;
            shell.startNewSubPath (0.0f, size);
            shell.quadraticTo (-1.5f * size, -0.1f * size, -0.7f * size, -0.8f * size);
            shell.quadraticTo (0.0f, -1.3f * size, 0.7f * size, -0.8f * size);
            shell.quadraticTo (1.5f * size, -0.1f * size, 0.0f, size);
            for (const float way : { -0.55f, 0.0f, 0.55f })
            {
                ribs.startNewSubPath (0.0f, 0.8f * size);
                ribs.lineTo (way * size, -0.75f * size);
            }
            g.setColour (rgb (0xe9dcb8, 0.55f));
            g.fillPath (shell, place);
            g.setColour (rgb (0x2c6265, 0.5f));
            g.strokePath (ribs, juce::PathStrokeType (0.35f), place);
        }
    }

    /** Sand, limestone, red clay, slate and dark rock. */
    static void drawBelow (juce::Graphics& g)
    {
        g.addTransform (juce::AffineTransform::translation (0.0f, -belowTop));
        juce::Random dice (23);
        const auto band = [&] (float from, int layer, juce::Colour colour)
        {
            const auto edge = across (4.0f, [=] (float x) { return from + relief (x, layer); });
            auto all = edge;
            all.lineTo (wide + 12.0f, belowHeight);
            all.lineTo (-8.0f, belowHeight);
            all.closeSubPath();
            g.setColour (colour);
            g.fillPath (all);
            return edge;
        };
        const auto rim = [&] (const juce::Path& edge, float light) // light falls on its edge, and under that it's a little darker
        {
            for (int i = 1; i <= 6; ++i)
            {
                g.setColour (juce::Colours::black.withAlpha (0.017f));
                g.strokePath (edge, juce::PathStrokeType (1.1f * (float) i), juce::AffineTransform::translation (0.0f, 0.55f * (float) i));
            }
            g.setColour (juce::Colours::white.withAlpha (light));
            g.strokePath (edge, juce::PathStrokeType (0.8f), juce::AffineTransform::translation (0.0f, 0.4f));
        };
        const auto stones = [&] (float from, float to, int count, float smallest, float largest, juce::Colour colour, float flat)
        {
            for (int i = 0; i < count; ++i)
            {
                g.setColour (colour.withMultipliedAlpha (0.45f + 0.55f * dice.nextFloat()));
                g.fillPath (stone (dice, { wide * ((float) i + dice.nextFloat()) / (float) count, blend (from, to, dice.nextFloat()) }, blend (smallest, largest, dice.nextFloat() * dice.nextFloat()), flat));
            }
        };

        band (-60.0f, 2, rgb (0xe6ac4c)); // (the sand's own edge is cut out of it later)
        g.setColour (rgb (0xd1963c, 0.55f));
        streaks (g, dice, 2, 1.0f, limestoneFrom, 60, 20.0f, 70.0f, 0.8f);
        stones (-10.0f, limestoneFrom + 8.0f, 430, 0.35f, 0.95f, rgb (0xb97d2b), 0.8f);

        rim (band (limestoneFrom, 3, rgb (0xefdfb4)), 0.4f);
        {
            // three rows of blocks between the layer's upper and lower edge
            const auto row = [] (float x, float part) { return blend (limestoneFrom + relief (x, 3), clayFrom + relief (x, 4), part); };
            g.setColour (rgb (0x8d743f, 0.42f));
            for (int j = 0; j < 3; ++j)
            {
                if (j < 2)
                    g.strokePath (across (6.0f, [&] (float x) { return row (x, (float) (j + 1) / 3.0f); }), juce::PathStrokeType (0.75f));
                for (float x = (float) j * 11.0f - 20.0f; x < wide + 20.0f; x += 24.0f + 13.0f * dice.nextFloat())
                    g.drawLine (x, row (x, (float) j / 3.0f) + 0.4f, x - 0.7f, row (x, (float) (j + 1) / 3.0f), 0.75f);
            }
        }

        rim (band (clayFrom, 4, rgb (0xb04a2d)), 0.16f);
        g.setColour (rgb (0x7e2f1c, 0.8f));
        streaks (g, dice, 4, clayFrom + 4.0f, slateFrom - 1.0f, 120, 3.0f, 11.0f, 0.9f);
        g.setColour (rgb (0xcf6a44, 0.5f));
        streaks (g, dice, 4, clayFrom + 3.0f, slateFrom - 1.0f, 60, 3.0f, 10.0f, 0.7f);

        rim (band (slateFrom, 5, rgb (0x744653)), 0.14f);
        g.setColour (rgb (0x4f2c39, 0.8f));
        streaks (g, dice, 5, slateFrom + 3.0f, darkFrom - 1.0f, 110, 8.0f, 30.0f, 0.8f);
        g.setColour (rgb (0x93606d, 0.5f));
        streaks (g, dice, 5, slateFrom + 2.0f, darkFrom - 1.0f, 50, 6.0f, 22.0f, 0.6f);

        rim (band (darkFrom, 6, rgb (0x443a50)), 0.10f);
        stones (darkFrom + 4.0f, deepestFrom, 90, 1.0f, 4.2f, rgb (0x5b5069), 0.6f);

        rim (band (deepestFrom, 7, rgb (0x1f1a28)), 0.07f);
        stones (deepestFrom + 5.0f, belowHeight, 190, 1.0f, 5.0f, rgb (0x312a3e), 0.6f);
    }
};

/** One set for all panels, at the last few sizes. */
class AllMaterials
{
public:
    bool has (float scale) const { return std::any_of (sets.begin(), sets.end(), [scale] (const auto& m) { return m != nullptr && juce::approximatelyEqual (m->scale, scale); }); }
    const Materials& at (float scale)
    {
        for (const auto& m : sets)
            if (m != nullptr && juce::approximatelyEqual (m->scale, scale))
                return *m;
        next = (next + 1) % sets.size();
        sets[next] = std::make_unique<Materials> (scale);
        return *sets[next];
    }

private:
    std::array<std::unique_ptr<Materials>, 3> sets;
    size_t next = 0;
};

//==============================================================================
/** Who lives there: what each is made of, in flat colours, standing at 0, 0. */
struct Building
{
    struct Part { juce::Path shape; juce::Colour colour; };
    std::vector<Part> parts;

    void add (juce::Colour c, const juce::Path& p) { parts.push_back ({ p, c }); }
    void add (juce::Colour c, Rect r) { juce::Path p; p.addRectangle (r); add (c, p); }
    void add (juce::Colour c, std::initializer_list<Pt> corners)
    {
        juce::Path p;
        p.startNewSubPath (*corners.begin());
        for (const auto at : corners)
            p.lineTo (at);
        p.closeSubPath();
        add (c, p);
    }

    static Building house (juce::uint32 wall, juce::uint32 roof)
    {
        Building b;
        b.add (rgb (roof).darker (0.25f), Rect (9.0f, -52.0f, 6.0f, 14.0f));
        b.add (rgb (wall), Rect (-19.0f, -25.0f, 38.0f, 40.0f));
        b.add (juce::Colours::black.withAlpha (0.1f), Rect (6.0f, -25.0f, 13.0f, 40.0f));
        b.add (rgb (roof), { { -24.0f, -24.0f }, { -9.0f, -42.0f }, { 12.0f, -42.0f }, { 24.0f, -24.0f } });
        b.add (rgb (0xffcf6b), Rect (-13.0f, -19.0f, 8.0f, 9.5f));
        b.add (rgb (wall).darker (0.35f), Rect (-9.6f, -19.0f, 1.2f, 9.5f));
        b.add (rgb (0x6b3b2a), Rect (5.0f, -16.0f, 8.0f, 30.0f));
        return b;
    }
    static Building church()
    {
        Building b;
        const auto stoneWall = rgb (0xf7ead0), slates = rgb (0x5a3145);
        const auto lancet = [&b] (float x, float bottom, float w, float h) // tall and narrow, with a pointed top
        {
            juce::Path p;
            p.startNewSubPath (x - 0.5f * w, bottom);
            p.lineTo (x - 0.5f * w, bottom - h + w);
            p.quadraticTo (x - 0.4f * w, bottom - h + 0.3f * w, x, bottom - h);
            p.quadraticTo (x + 0.4f * w, bottom - h + 0.3f * w, x + 0.5f * w, bottom - h + w);
            p.lineTo (x + 0.5f * w, bottom);
            p.closeSubPath();
            b.add (rgb (0xffcf6b), p);
        };
        b.add (slates, Rect (-5.6f, -87.0f, 1.2f, 12.0f));
        b.add (slates, Rect (-8.0f, -84.0f, 6.0f, 1.2f));
        b.add (stoneWall, Rect (0.0f, -25.0f, 33.0f, 40.0f));
        b.add (slates, { { -1.0f, -24.0f }, { 7.0f, -39.0f }, { 31.0f, -39.0f }, { 37.0f, -24.0f } });
        b.add (stoneWall, Rect (-14.0f, -45.0f, 18.0f, 60.0f));
        b.add (juce::Colours::black.withAlpha (0.08f), Rect (-1.0f, -45.0f, 5.0f, 60.0f));
        b.add (slates, { { -17.0f, -44.0f }, { -5.0f, -78.0f }, { 7.0f, -44.0f } });
        b.add (juce::Colours::white.withAlpha (0.1f), { { -17.0f, -44.0f }, { -5.0f, -78.0f }, { -6.0f, -44.0f } });
        lancet (-5.5f, -23.0f, 3.4f, 15.0f);
        for (const float x : { 11.0f, 18.5f, 26.0f })
            lancet (x, -5.0f, 3.2f, 14.0f);
        return b;
    }
    static Building tree (juce::uint32 leaves)
    {
        Building b;
        b.add (rgb (0x4b2f22), Rect (-2.4f, -24.0f, 4.8f, 38.0f));
        const auto crown = [] (float size, Pt by)
        {
            juce::Path p;
            for (const auto& [x, y, r] : { std::tuple { 0.0f, -40.0f, 16.0f }, { -10.5f, -30.0f, 12.0f }, { 10.5f, -29.0f, 12.0f } })
                p.addEllipse (Rect (2.0f * size * r, 2.0f * size * r).withCentre (Pt (x, y) + by));
            return p;
        };
        b.add (rgb (leaves).darker (0.3f), crown (1.0f, {}));
        b.add (rgb (leaves), crown (0.86f, { -1.8f, -1.9f }));
        return b;
    }
};

struct Place { float x; int what; };
constexpr float villageSize = 0.6f; // (they're drawn at a handier size than they have)
/** Eleven of them, seven on the left. (The church stands where its spire can't get into the pedal's name.) */
constexpr std::array<Place, 11> places { Place { 29.0f, 0 },  Place { 76.0f, 4 },  Place { 122.0f, 1 }, Place { 166.0f, 3 }, Place { 226.0f, 7 }, Place { 282.0f, 2 },
                                         Place { 330.0f, 5 }, Place { 468.0f, 0 }, Place { 512.0f, 3 }, Place { 553.0f, 1 }, Place { 600.0f, 4 } };
const std::vector<Building>& buildings()
{
    static const std::vector<Building> all { Building::house (0xf7ead0, 0xb2442c), Building::house (0xdfe3d6, 0x3d5a63), Building::house (0xe9c79a, 0x5a3145),
                                             Building::tree (0x3f6d3a), Building::tree (0x567f3b), Building::tree (0x2f5f4a), Building::tree (0x4a7540), Building::church() };
    return all;
}

/** A round light, from its middle out. */
juce::Image roundLight (std::initializer_list<std::pair<double, juce::uint32>> stops, int size = 128)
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
/** A slice through the ground. What moves is what the pedal does: every strum slips the fault and sends its two waves through the layers, and
    they swing as loud as the sound is. Long shaking turns the ground to liquid, and whoever lives there tilts and sinks. Strain bends the layers
    while the fault stays where it is, and letting go lets them snap. A seismograph writes the sound down. */
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), sceneHeight)
    {
        for (size_t i = 0; i < glow.size(); ++i) // from its middle outwards
        {
            const auto r = (float) i / (float) (glow.size() - 1);
            const auto colour = rgb (0xfff3cf).interpolatedWith (rgb (0xffc061), smooth (r / 0.26f)).interpolatedWith (rgb (0xff6a2a), upTo1 ((r - 0.2f) / 0.42f));
            glow[i] = { pixelOf (colour), 0.95f * std::pow (1.0f - smooth (r), 1.7f), std::exp (-juce::square (r / 0.13f)) };
        }
    }

    void move (const Moment& m) override
    {
        const auto seconds = juce::jmax (0.001f, (float) m.seconds);
        const auto fading = [seconds] (float time) { return std::exp (-seconds / time); };
        // Switched off, it all comes to rest within half a second, and then looks like a panel that was never on
        power = juce::jlimit (0.0f, 1.0f, power + (m.on ? 4.0f : -3.0f) * seconds);
        clock += m.seconds;
        soft = m.knob (P::ground);
        focus.y = blend (162.0f, 228.0f, blend (0.1f, 0.85f, m.knob (P::depth)));
        focus.x = faultAt (focus.y);

        // the seismograph: its pen goes by the clock, and stays a moment behind what it has heard, which comes in lumps
        const auto before = written;
        traceReader.read (m.light, P::traceAt, m.isTwin, [this] (float v)
        {
            const auto size = std::abs (v);
            swellNow = juce::jmax (size, swellNow * swellFades);
            heard[(size_t) (written % kept)] = size;
            swell[(size_t) (written % kept)] = swellNow;
            ++written;
        });
        lump = juce::jmax ((double) (written - before), 0.985 * lump);
        const auto behind = (double) written - 1.15 * lump - pen;
        pen += std::abs (behind) > 90.0 ? behind : m.seconds / P::traceSeconds + 0.12 * behind;
        pen = juce::jlimit (0.0, (double) written, pen); // (it can't write what it hasn't heard)

        newsReader.read (m.light, P::newsAt, m.isTwin, [this] (float kind, float size, float side)
        {
            if (kind < 0.5f)
            {
                slip = juce::jmin (9.6f, slip + 5.4f * size);
                heat = juce::jmin (1.0f, heat + size);
                waves.push_back ({ 0.0f, size, focus });
            }
            else if (kind < 1.5f)
                flashes.push_back ({ 0.0f, juce::jlimit (0.25f, 1.0f, 1.6f * size), { focus.x + 153.0f * side, blend (168.0f, 226.0f, dice.nextFloat()) } });
            else
                letGo();
        });
        const auto strain = m.light (P::tension);
        bent = strain > 0.0f ? bent + (strain - bent) * (1.0f - fading (0.075f)) : bent * fading (0.167f);
        gone *= fading (1.25f);
        slip *= fading (0.333f);
        heat *= fading (0.385f);
        wet += (m.light (P::liquid) - wet) * (1.0f - fading (0.2f));

        const auto older = [seconds] (auto& all, float life)
        {
            for (auto& one : all)
                one.age += seconds;
            all.erase (std::remove_if (all.begin(), all.end(), [life] (const auto& one) { return one.age > life; }), all.end());
        };
        older (waves, waveLife);
        older (flashes, flashLife);
        older (dust, dustLife);
        for (auto& d : dust)
        {
            d.at += d.speed * seconds;
            if (d.kind > 0)
                d.speed.y += 190.0f * seconds;
            else
                d.speed *= fading (0.8f);
        }
        if (waves.size() > 14)
            waves.erase (waves.begin(), waves.end() - 14);
        if (flashes.size() > 12)
            flashes.erase (flashes.begin(), flashes.end() - 12);
        if (power <= 0.0f)
        {
            waves.clear();
            flashes.clear();
            dust.clear();
            bent = gone = slip = heat = wet = swellNow = 0.0f;
            heard.fill (0.0f);
            swell.fill (0.0f);
        }
        calm = smooth (power);
        isStale = true;
    }

private:
    //==============================================================================
    void drawBehind (juce::Graphics& g) override
    {
        juce::ColourGradient sky (rgb (0x0f5257), 0.0f, 0.0f, rgb (0xf2dfa8), 0.0f, 142.0f, false);
        sky.addColour (0.45, rgb (0x2f8a86));
        sky.addColour (0.8, rgb (0xa9cba7));
        g.setGradientFill (sky);
        g.fillAll();
        const Pt sun (497.0f, 62.0f);
        g.setOpacity (1.0f);
        g.drawImage (roundLight ({ { 0.0, 0xfffff6d6 }, { 0.18, 0x88ffeebf }, { 0.5, 0x2cffeebf }, { 1.0, 0x00ffeebf } }, 512), Rect (300.0f, 300.0f).withCentre (sun));
        g.setColour (rgb (0xfff9e3));
        g.fillEllipse (Rect (36.0f, 36.0f).withCentre (sun));

        // clouds with flat bottoms
        juce::Random chances (8);
        for (const auto& [x, y, length, size] : { std::tuple { 268.0f, 62.0f, 92.0f, 1.0f }, { 348.0f, 86.0f, 120.0f, 0.8f }, { 70.0f, 78.0f, 84.0f, 0.75f }, { 590.0f, 92.0f, 96.0f, 0.7f }, { 408.0f, 44.0f, 66.0f, 0.7f }, { 196.0f, 94.0f, 74.0f, 0.5f } })
        {
            juce::Path cloud;
            cloud.addRoundedRectangle (x - 0.5f * length, y - 4.0f * size, length, 4.0f * size, 2.0f * size);
            for (float u = -0.38f * length; u < 0.38f * length; u += 9.0f * size)
            {
                const auto r = size * (6.0f + 8.0f * chances.nextFloat()) * (1.0f - 1.9f * std::abs (u) / length);
                cloud.addPieSegment (Rect (2.3f * r + 8.0f * size, 2.0f * r).withCentre ({ x + u, y - 2.0f * size }), -0.5f * juce::MathConstants<float>::pi, 0.5f * juce::MathConstants<float>::pi, 0.0f);
            }
            g.setColour (juce::Colours::white.withAlpha (0.17f + 0.07f * chances.nextFloat()));
            g.fillPath (cloud);
        }

        const auto hills = [&g] (float height, juce::uint32 colour, juce::uint32 haze, float shift, float length)
        {
            auto p = across (4.0f, [=] (float x) { return top + 14.0f - height * (0.55f + 0.3f * std::sin (x / length + shift) + 0.15f * std::sin (2.7f * x / length + 3.0f * shift)); });
            p.lineTo (wide + 12.0f, high);
            p.lineTo (-8.0f, high);
            p.closeSubPath();
            g.setGradientFill (juce::ColourGradient (rgb (colour), 0.0f, top + 14.0f - 0.8f * height, rgb (haze), 0.0f, top + 22.0f, false));
            g.fillPath (p);
        };
        hills (36.0f, 0x6fa79a, 0x8fbca3, 0.4f, 170.0f);
        hills (22.0f, 0x4c8577, 0x5f9582, 2.2f, 120.0f);
    }

    void drawInFront (juce::Graphics& g) override
    {
        g.setFont (style().font (13.0f));
        g.setColour (rgb (0xfff3d6, 0.85f));
        g.drawText ("seismograph", Rect (13.0f, lineAt - 9.0f, 90.0f, 18.0f), juce::Justification::centredLeft);
    }

    void drawMoving (juce::Graphics& g) override
    {
        for (size_t i = 0; i < places.size(); ++i)
            drawBuilding (g, i);

        // the ground, with everything in it, has just the pixels that the screen has
        const auto wanted = g.getInternalContext().getPhysicalPixelScaleFactor(), size = sizeFor (wanted);
        if (! juce::exactlyEqual (std::exchange (scale, size), size) || isStale)
            paintGround();
        isStale = false;
        g.setImageResamplingQuality (juce::approximatelyEqual (size, wanted) ? juce::Graphics::lowResamplingQuality : juce::Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImageTransformed (layer.getClippedImage (layer.getBounds().withTrimmedTop (highest)), juce::AffineTransform::translation (0.0f, (float) (first + highest)).scaled (1.0f / scale));

        drawCracks (g);
        for (const auto& d : dust)
        {
            const auto left = upTo1 (1.0f - d.age / dustLife);
            if (d.kind == 0)
            {
                const auto r = d.size * (1.0f + 1.6f * d.age);
                g.setOpacity (0.4f * calm * left * upTo1 (9.0f * d.age));
                g.drawImage (puff, Rect (2.0f * r, 2.0f * r).withCentre (d.at));
                continue;
            }
            g.setColour (rgb (d.kind == 1 ? 0x4b2a1e : d.kind == 2 ? 0x7f9c3f : 0x8a6a4a, calm * upTo1 (3.0f * left)));
            juce::Path bit;
            bit.addPolygon (d.at, 4, d.size, 9.0f * d.age * (d.speed.x > 0.0f ? 1.0f : -1.0f) + d.size);
            g.fillPath (bit);
        }
        drawSeismograph (g);
    }

    //==============================================================================
    /** How many pixels to a unit the ground is painted with. New materials take a while to make, so as long as the board is being zoomed the
        old picture is stretched. */
    float sizeFor (float wanted)
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (! juce::approximatelyEqual (std::exchange (lastWanted, wanted), wanted))
            wantedSince = now;
        const auto size = juce::jmin (finest, wanted);
        return scale > 0.0f && now - wantedSince < 200 && ! materials->has (size) ? scale : size;
    }
    static bool isRight (float x, float y) { return x > faultAt (y); }

    /** How loud it was, some seconds ago. */
    float swellAgo (float ago) const
    {
        const auto at = pen - (double) ago / P::traceSeconds;
        if (at < 1.0 || at < (double) (written - kept + 2))
            return 0.0f;
        const auto i = (juce::int64) at;
        return blend (swell[(size_t) (i % kept)], swell[(size_t) ((i + 1) % kept)], (float) (at - (double) i));
    }

    /** How much lower than usual a place in the ground is. */
    float shiftAt (float x, float y, bool right) const
    {
        const auto away = std::hypot (x - focus.x, y - focus.y), late = away / (1.5f * wide);
        const auto swings = juce::jmin (12.0f, 37.0f * swellAgo (late)) * std::exp (-away / (1.1f * wide)) * std::sin ((float) std::fmod (34.0 * clock, juce::MathConstants<double>::twoPi) - 34.0f * late);
        // strain bends it, but at the fault it stays where it is; once that has gone, all of it has moved
        const auto bends = 26.4f * bent * (1.0f - std::exp (-std::abs (x - faultAt (y)) / (0.16f * wide)));
        const auto apart = 36.0f * std::tanh ((bends + gone + slip) / 36.0f);
        return calm * (swings + (right ? apart : -apart)) + (right ? lower : 0.0f);
    }
    /** Liquid ground ripples, and deeper down a little later: by so many radians. */
    float rippleAt (float x, float later) const { return 4.2f * wet * calm * std::sin (x / 38.0f + (float) std::fmod (3.1 * clock, juce::MathConstants<double>::twoPi) + later); }
    float surfaceAt (float x) const { return top + relief (x, 0) + shiftAt (x, top, isRight (x, top)) + rippleAt (x, 0.0f); }

    void letGo()
    {
        gone += 26.4f * bent;
        bent = 0.0f;
        heat = 1.0f;
        for (int i = 0; i < 4; ++i)
        {
            const auto y = blend (168.0f, 226.0f, 0.1f + 0.27f * (float) i);
            waves.push_back ({ -0.07f * (float) i, 1.0f, { faultAt (y), y } });
        }
        for (int i = 0; i < 70; ++i)
        {
            const bool isDust = i < 20;
            const Pt from (faultAt (top) + (isDust ? 40.0f : 18.0f) * (dice.nextFloat() - 0.5f), top + 10.0f * dice.nextFloat());
            const Pt speed ((isDust ? 60.0f : 150.0f) * (dice.nextFloat() - 0.5f), isDust ? -6.0f - 22.0f * dice.nextFloat() : -30.0f - 110.0f * dice.nextFloat());
            dust.push_back ({ 0.0f, from, speed, isDust ? 7.0f + 8.0f * dice.nextFloat() : 0.8f + 1.5f * dice.nextFloat(), isDust ? 0 : 1 + dice.nextInt (3) });
        }
    }

    //==============================================================================
    /** Works the ground out pixel by pixel, column by column: each place takes its colour from as much higher up as it has sunk. */
    void paintGround()
    {
        const auto& m = materials->at (scale);
        first = (int) (skyOnly * scale);
        down = highest = (int) std::ceil (high * scale) - first;
        columns = m.width;
        if (layer.getWidth() != columns || layer.getHeight() != down)
            layer = juce::Image (juce::Image::ARGB, columns, down, true);
        mixGround (m);

        // how far down some heights have got, every few units across, for both sides
        const auto place = [&] (float x, size_t node, bool right) { const auto y = top + nodes[node]; return (y + shiftAt (x, y, right)) * scale - (float) first; };
        for (size_t n = 0; n < grid[0].size(); ++n)
            for (size_t node = 0; node < nodes.size(); ++node)
            {
                const auto x = between * (float) n;
                if (x < faultAt (high) + 2.0f * between)
                    grid[0][n][node] = place (x, node, false);
                if (x > faultAt (skyOnly) - 2.0f * between)
                    grid[1][n][node] = place (x, node, true);
            }

        const juce::Image::BitmapData data (layer, juce::Image::BitmapData::writeOnly);
        pixels = reinterpret_cast<Pixel*> (data.data);
        stride = data.lineStride / (int) sizeof (Pixel);
        for (int c = 0; c < columns; ++c)
        {
            const auto x = ((float) c + 0.5f) / scale;
            const auto cut = juce::jlimit (0, down, (int) ((top + (x - faultAt (top)) / 0.3f) * scale) - first); // above it the right side, below it the left one
            paintColumn (m, c, x, true, 0, cut);
            paintColumn (m, c, x, false, cut, down);
        }
        shade();
        drawFault();
        for (const auto& w : waves)
            drawWave (w);
        for (const auto& f : flashes)
            drawFlash (f);
        shine (focus, 21.0f + 27.0f * heat * calm, (0.66f + 0.34f * heat) * blend (0.6f, 1.0f, calm), 1.0f);
        pixels = nullptr;
    }

    /** What the Ground knob chooses: a mixture of the two it's between. */
    void mixGround (const Materials& m)
    {
        if (mixed.pixels.size() == m.grounds[0].pixels.size() && std::abs (soft - mixedFor) < 0.002f)
            return;
        mixedFor = soft;
        mixed.width = m.width;
        mixed.height = m.grounds[0].height;
        mixed.pixels.resize (m.grounds[0].pixels.size());
        static constexpr std::array<float, 4> softness { 0.0f, 0.25f, 0.5f, 1.0f };
        size_t i = 0;
        while (i < 2 && soft > softness[i + 1])
            ++i;
        const auto share = (juce::uint32) (256.0f * upTo1 ((soft - softness[i]) / (softness[i + 1] - softness[i])));
        const auto *a = m.grounds[i].pixels.data(), *b = m.grounds[i + 1].pixels.data();
        auto* to = mixed.pixels.data();
        for (size_t n = 0, count = mixed.pixels.size(); n < count; ++n)
            to[n] = mix (a[n], b[n], share);
    }

    void paintColumn (const Materials& m, int c, float x, bool right, int from, int to)
    {
        if (from >= to)
            return;
        // where the heights are in this column
        std::array<float, nodes.size()> at;
        {
            const auto& side = grid[right ? 1 : 0];
            const auto n = juce::jmin ((int) (x / between), (int) side.size() - 2);
            const auto f = x / between - (float) n;
            for (size_t i = 0; i < at.size(); ++i)
                at[i] = blend (side[(size_t) n][i], side[(size_t) n + 1][i], f);
        }
        const auto toRow = [&] (float deep) // from how far below the surface it belongs
        {
            size_t i = 0;
            while (i + 2 < nodes.size() && deep > nodes[i + 1])
                ++i;
            return at[i] + (deep - nodes[i]) * (at[i + 1] - at[i]) / (nodes[i + 1] - nodes[i]);
        };
        const auto index = (size_t) c;
        const auto sand = sandFrom (soft);
        std::array<float, 4> edges { toRow (m.turfAt[index]), toRow (m.soilAt[index]), toRow (m.groundAt[index]), toRow (sand + m.sandAt[index]) };
        if (wet > 0.001f)
        {
            edges[0] += rippleAt (x, 0.0f) * m.scale;
            edges[1] += rippleAt (x, 0.35f) * m.scale;
            edges[2] += rippleAt (x, 1.2f) * m.scale;
        }

        auto* const column = pixels + c;
        std::array<int, 4> lines; // that the edges go through
        for (size_t i = 0; i < 4; ++i)
            lines[i] = juce::jlimit (from - 1, to, (int) std::floor (edges[i]));
        for (int row = from; row < juce::jmin (to, lines[0]); ++row)
            column[row * stride] = 0;
        if (lines[0] < to)
            highest = juce::jmin (highest, juce::jmax (from, lines[0]));

        /** Takes a stretch of the column from a picture whose first line belongs so far below the surface. */
        const auto take = [&] (const Texture& t, float firstLine, int begin, int end)
        {
            begin = juce::jmax (begin, from);
            end = juce::jmin (end, to);
            const auto* source = t.pixels.data() + c;
            while (begin < end)
            {
                // between two of the heights it goes evenly
                size_t i = 0;
                while (i + 2 < nodes.size() && (float) begin >= at[i + 1])
                    ++i;
                const auto stop = i + 2 < nodes.size() ? juce::jlimit (begin + 1, end, (int) std::ceil (at[i + 1])) : end;
                const auto step = (nodes[i + 1] - nodes[i]) * m.scale / (at[i + 1] - at[i]);
                const auto start = (nodes[i] - firstLine) * m.scale + ((float) begin - at[i]) * step;
                const auto fixedStep = juce::jmax (1, (int) (65536.0f * step)), last = (t.height - 2) << 16;
                auto line = (int) (65536.0f * start);
                auto* p = column + begin * stride;
                for (; begin < stop && line < 0; ++begin, p += stride, line += fixedStep) // (above the picture, there's only its first line)
                    *p = source[0];
                for (; begin < stop && line < last; ++begin, p += stride, line += fixedStep)
                {
                    const auto* s = source + (line >> 16) * t.width;
                    *p = mix (s[0], s[t.width], (juce::uint32) (line >> 8) & 255u);
                }
                for (; begin < stop; ++begin, p += stride)
                    *p = source[(t.height - 1) * t.width];
            }
        };
        take (m.soil, Materials::soilTop, lines[1], lines[2] + 1);
        if (wet > 0.01f)
        {
            // (both, and then as much of the wet one as there is)
            const auto share = (juce::uint32) (256.0f * upTo1 (wet * calm));
            const auto begin = juce::jmax (from, lines[1]), end = juce::jmin (to, lines[2] + 1);
            std::array<Pixel, 256> dry;
            const auto count = juce::jlimit (0, (int) dry.size(), end - begin);
            for (int i = 0; i < count; ++i)
                dry[(size_t) i] = column[(begin + i) * stride];
            take (m.wetSoil, Materials::soilTop, begin, begin + count);
            for (int i = 0; i < count; ++i)
                column[(begin + i) * stride] = mix (dry[(size_t) i], column[(begin + i) * stride], share);
        }
        /** From an edge down it's another picture. The pixel that the edge goes through gets a part of both. */
        const auto change = [&] (size_t edge, const Texture& t, float firstLine, int end)
        {
            const auto row = juce::jmax (from, lines[edge]);
            if (row >= to)
                return;
            const auto above = column[row * stride];
            take (t, firstLine, row, end);
            if (row == lines[edge])
                column[row * stride] = mix (above, column[row * stride], (juce::uint32) (256.0f * upTo1 ((float) row + 1.0f - edges[edge])));
        };
        change (2, mixed, Materials::groundTop, lines[3] + 1);
        change (3, m.below, sand + Materials::belowTop, to);

        // the turf: lit from above, and darker at its roots
        for (int row = juce::jmax (from, lines[0]); row <= juce::jmin (to - 1, lines[1]); ++row)
        {
            const auto deep = ((float) row + 0.5f - edges[0]) / juce::jmax (1.0f, edges[1] - edges[0]);
            auto p = mix (turfLit, turfDark, (juce::uint32) (256.0f * upTo1 (deep)));
            if (wet > 0.01f)
                p = mix (p, turfWet, (juce::uint32) (110.0f * upTo1 (wet * calm)));
            if (row == lines[1])
                p = mix (p, column[row * stride], (juce::uint32) (256.0f * upTo1 ((float) row + 1.0f - edges[1])));
            if (row == lines[0])
                p = mix (0, p, (juce::uint32) (256.0f * upTo1 ((float) row + 1.0f - edges[0])));
            column[row * stride] = p;
        }
    }

    /** The deeper, the darker. That also makes room for the seismograph. */
    void shade()
    {
        const auto dark = pixelOf (rgb (0x1c1725));
        for (int row = juce::jmax (0, (int) (218.0f * scale) - first); row < down; ++row)
        {
            const auto share = (juce::uint32) (205.0f * smooth (((float) (row + first) / scale - 218.0f) / 26.0f));
            auto* p = pixels + row * stride;
            for (int c = 0; c < columns; ++c)
                p[c] = mix (p[c], dark, share);
        }
    }

    /** The fault, hot where it slips. */
    void drawFault()
    {
        const auto line = pixelOf (rgb (0x17111c)), hot = pixelOf (rgb (0xffa14a));
        const auto upper = top + shiftAt (faultAt (top), top, true) - 1.0f; // (up to here the left side's edge stands free)
        const auto glows = calm * upTo1 (heat + 0.6f * bent);
        for (int row = 0; row < down; ++row)
        {
            const auto y = ((float) (row + first) + 0.5f) / scale, x = faultAt (y) * scale;
            auto* p = pixels + row * stride;
            if (const auto c = (int) x; c > 0 && c + 1 < columns) // the two sides share the pixel that it goes through
                p[c] = mix (p[c + 1], p[c - 1], (juce::uint32) (256.0f * (x - (float) c)));
            const auto along = std::abs (y - focus.y); // (where it glows there's nothing dark)
            const auto there = smooth ((y - upper) / 4.0f) * smooth ((along - 5.0f) / 22.0f), heated = juce::jmax (glows * std::exp (-along / 38.0f), 0.8f * smooth (1.0f - along / 26.0f));
            const auto reach = 7.0f * scale, half = 0.95f * scale, hotHalf = (0.5f + 0.8f * glows) * scale;
            for (int c = juce::jmax (0, (int) (x - reach)); c < juce::jmin (columns, (int) (x + reach) + 1); ++c)
            {
                const auto away = std::abs ((float) c + 0.5f - x) * 0.958f; // (it leans)
                tint (p[c], line, there * 0.26f * juce::square (upTo1 (1.0f - away / reach)));
                tint (p[c], line, there * upTo1 (half + 0.5f - away));
                if (heated > 0.01f)
                    tint (p[c], hot, heated * upTo1 (hotHalf + 0.5f - away));
            }
        }
    }

    struct Wave { float age, strength; Pt at; };
    struct Flash { float age, strength; Pt at; };
    struct Crumb { float age; Pt at, speed; float size; int kind; }; // 0 is dust, the others are bits of earth
    static constexpr float waveLife = 1.15f, flashLife = 0.7f, dustLife = 1.1f;

    static constexpr float ux = 0.2873f, uy = 0.9578f; // the way the fault runs
    enum class Lobes { along, between };
    /** A ring of light in the ground. ahead and behind: how soft it is at its outer and its inner edge. A fault that slips sends its waves out
        in four directions: the strong one along the fault and straight away from it, the fast one in between. */
    void ring (Pt at, float r, float ahead, float behind, Pixel colour, float strength, Lobes lobes)
    {
        const auto cx = at.x * scale, cy = at.y * scale - (float) first, outer = (r + ahead) * scale, inner = juce::jmax (0.0f, (r - behind) * scale), middle = r * scale;
        const auto outwards = 1.0f / juce::jmax (0.7f, ahead * scale), inwards = 1.0f / juce::jmax (0.7f, behind * scale);
        for (int row = juce::jmax (0, (int) (cy - outer)); row < juce::jmin (down, (int) (cy + outer) + 1); ++row)
        {
            const auto dy = (float) row + 0.5f - cy, widest = std::sqrt (juce::jmax (0.0f, outer * outer - dy * dy)), hole = std::sqrt (juce::jmax (0.0f, inner * inner - dy * dy));
            auto* p = pixels + row * stride;
            const auto stretch = [&] (float from, float to)
            {
                for (int c = juce::jmax (0, (int) from); c < juce::jmin (columns, (int) to + 1); ++c)
                {
                    const auto dx = (float) c + 0.5f - cx, square = dx * dx + dy * dy, away = std::sqrt (square) - middle;
                    auto share = 1.0f - (away > 0.0f ? away * outwards : -away * inwards);
                    if (share <= 0.0f)
                        continue;
                    const auto twice = juce::square ((juce::square (dx * ux + dy * uy) - juce::square (dx * uy - dy * ux)) / juce::jmax (1.0f, square)); // the cosine of twice the angle, squared
                    tint (p[c], colour, strength * share * juce::square (lobes == Lobes::along ? twice : 1.0f - twice));
                }
            };
            if (hole > 1.0f)
            {
                stretch (cx - widest, cx - hole);
                stretch (cx + hole, cx + widest);
            }
            else
                stretch (cx - widest, cx + widest);
        }
    }
    /** The fast wave, thin and far ahead, and the slow, strong one. */
    void drawWave (const Wave& w)
    {
        if (w.age < 0.0f)
            return;
        const auto fades = calm * w.strength * std::pow (1.0f - w.age / waveLife, 1.5f);
        const auto fast = 604.0f * w.age, strong = 350.0f * w.age;
        ring (w.at, fast, 0.8f, 1.1f, pixelOf (rgb (0xfff6da)), 0.95f * fades * smooth (fast / 90.0f), Lobes::between);
        ring (w.at, strong, 1.6f, 10.0f, pixelOf (rgb (0xffb347)), 0.9f * fades * smooth ((strong - 20.0f) / 70.0f), Lobes::along);
    }
    void drawFlash (const Flash& f)
    {
        const auto fades = calm * (1.0f - f.age / flashLife), r = 11.0f + 22.0f * f.strength;
        shine (f.at, r, fades * f.strength, fades * fades);
        if (const auto thin = 1.0f - f.age / 0.3f; thin > 0.0f) // (it starts where the glow ends)
            ring (f.at, r + 130.0f * f.age, 0.6f, 0.7f, pixelOf (rgb (0xfff0c4)), 0.8f * calm * thin * thin, Lobes::between);
    }
    /** Light from a crack: it's drawn out along the fault, and brightest in its middle. always: how much of the middle is there however
        weak the rest is. */
    void shine (Pt at, float r, float strength, float always)
    {
        constexpr float longer = 1.55f, along = 1.0f / (longer * longer);
        const auto cx = at.x * scale, cy = at.y * scale - (float) first, reach = r * scale, each = (float) (glow.size() - 1) / reach;
        // how far it goes along each row: where (x ux + y uy)^2 / longer^2 + (x uy - y ux)^2 is r^2
        constexpr float a = ux * ux * along + uy * uy, b = ux * uy * (along - 1.0f), d = uy * uy * along + ux * ux;
        for (int row = juce::jmax (0, (int) (cy - longer * reach)); row < juce::jmin (down, (int) (cy + longer * reach) + 1); ++row)
        {
            const auto dy = (float) row + 0.5f - cy, middle = -b * dy / a, room = middle * middle - (d * dy * dy - reach * reach) / a;
            if (room <= 0.0f)
                continue;
            const auto half = std::sqrt (room);
            auto* p = pixels + row * stride;
            for (int c = juce::jmax (0, (int) (cx + middle - half)); c < juce::jmin (columns, (int) (cx + middle + half) + 1); ++c)
            {
                const auto dx = (float) c + 0.5f - cx;
                const auto& light = glow[juce::jmin (glow.size() - 1, (size_t) (std::sqrt (juce::jmax (0.0f, a * dx * dx + 2.0f * b * dx * dy + d * dy * dy)) * each))];
                tint (p[c], light.colour, juce::jmax (always * light.middle, strength * light.share));
            }
        }
    }

    //==============================================================================
    void drawBuilding (juce::Graphics& g, size_t which)
    {
        const auto& place = places[which];
        const auto n = (float) which, y = surfaceAt (place.x), slope = (surfaceAt (place.x + 7.0f) - surfaceAt (place.x - 7.0f)) / 14.0f;
        const auto liquid = wet * calm;
        const auto lean = 0.42f * liquid * std::sin (2.4f * n) + std::atan (slope), sunk = villageSize * liquid * (12.0f + 9.0f * std::sin (1.7f * n));
        const auto at = juce::AffineTransform::scale (villageSize).rotated (lean).translated (place.x, y + 1.4f + sunk);
        for (const auto& part : buildings()[(size_t) place.what].parts)
        {
            g.setColour (part.colour);
            g.fillPath (part.shape, at);
        }
    }

    /** White cracks that open along the fault while it's under strain. */
    void drawCracks (juce::Graphics& g)
    {
        const auto open = calm * bent;
        if (open < 0.02f)
            return;
        juce::Random always (3);
        juce::Path cracks;
        constexpr int count = 18;
        for (int i = 0; i < count; ++i)
        {
            const auto y = blend (147.0f, 238.0f, ((float) i + always.nextFloat()) / (float) count), side = i % 2 != 0 ? 1.0f : -1.0f;
            const auto grown = blend (14.0f, 36.0f, always.nextFloat()) * smooth (1.7f * open - 0.7f * always.nextFloat());
            // they leave the fault at an angle, up on the left and down on the right, go in zigzags and get thinner
            const auto lean = (side > 0.0f ? 112.0f : 292.0f) + 26.0f * (always.nextFloat() - 0.5f);
            constexpr std::array<float, 5> parts { 0.18f, 0.25f, 0.22f, 0.2f, 0.15f }, thick { 1.1f, 0.95f, 0.75f, 0.55f, 0.3f };
            std::array<Pt, parts.size()> back;
            Pt at (faultAt (y), y);
            juce::Path one;
            one.startNewSubPath (at);
            for (size_t n = 0; n < parts.size(); ++n)
            {
                back[n] = at.translated (0.0f, thick[n]);
                at = at.getPointOnCircumference (parts[n] * grown, juce::degreesToRadians (lean + (n % 2 != 0 ? 1.0f : -1.0f) * blend (12.0f, 40.0f, always.nextFloat())));
                one.lineTo (at);
            }
            for (auto n = parts.size(); n-- > 0;)
                one.lineTo (back[n]);
            one.closeSubPath();
            if (grown > 1.0f && std::abs (y - focus.y) > 9.0f)
                cracks.addPath (one);
        }
        g.setColour (rgb (0xfff3d6, 0.95f * upTo1 (1.6f * open)));
        g.fillPath (cracks);
    }

    /** The last four seconds. */
    void drawSeismograph (juce::Graphics& g)
    {
        static constexpr int together = 4; // of the numbers it gets, for each stroke
        constexpr float from = 100.0f, each = (penAt - from) / (float) (4.1 / P::traceSeconds);
        const auto strokeAt = [this] (juce::int64 which, int count) // up, then down, then up...
        {
            auto most = 0.0f;
            for (int i = 0; i < count; ++i)
                if (const auto n = which * together + i; n >= 0 && n < written && n > written - kept)
                    most = juce::jmax (most, heard[(size_t) (n % kept)]);
            const auto chance = (float) ((juce::uint32) which * 2654435761u >> 20) / 4096.0f;
            return lineAt - (which % 2 != 0 ? 1.0f : -1.0f) * 18.0f * calm * std::tanh (3.2f * most * (0.35f + 0.65f * chance * chance + (chance > 0.93f ? 0.35f : 0.0f)));
        };
        g.setColour (rgb (0xfff3d6, calm > 0.0f ? 0.35f : 1.0f));
        g.fillRect (Rect (from, lineAt - 0.45f, penAt - from, 0.9f));

        const auto last = (juce::int64) std::floor (pen / together);
        const auto into = (float) (pen / together - (double) last);
        const auto tip = Pt (penAt, blend (strokeAt (last - 1, together), strokeAt (last, juce::jlimit (1, together, (int) (into * together) + 1)), into));
        if (calm > 0.0f)
        {
            juce::Path line;
            line.startNewSubPath (tip);
            auto before = tip;
            for (auto which = last - 1;; --which)
            {
                const Pt at (penAt - (float) (pen - (double) ((which + 1) * together)) * each, strokeAt (which, together));
                if (at.x < from)
                {
                    line.lineTo (from, blend (at.y, before.y, (from - at.x) / juce::jmax (0.01f, before.x - at.x)));
                    break;
                }
                line.lineTo (at);
                before = at;
            }
            g.setColour (rgb (0xfff3d6));
            g.strokePath (line, juce::PathStrokeType (0.95f, juce::PathStrokeType::beveled));
        }

        // the pen, on an arm that turns somewhere off to the right
        const Pt pivot (wide + 34.0f, lineAt);
        const auto way = (pivot - tip) / pivot.getDistanceFrom (tip), sideways = Pt (-way.y, way.x);
        juce::Path arm;
        arm.startNewSubPath (tip);
        arm.lineTo (tip + way * 9.0f + sideways * 3.2f);
        arm.lineTo (tip + way * 14.0f + sideways * 1.3f);
        arm.lineTo (pivot + sideways * 1.3f);
        arm.lineTo (pivot - sideways * 1.3f);
        arm.lineTo (tip + way * 14.0f - sideways * 1.3f);
        arm.lineTo (tip + way * 9.0f - sideways * 3.2f);
        arm.closeSubPath();
        g.setColour (rgb (0xff7a3d));
        g.fillPath (arm);
    }

    //==============================================================================
    static constexpr int kept = 2048;
    static constexpr float between = 6.0f; // from one place across that's worked out to the next
    static constexpr std::array<float, 5> nodes { 0.0f, 32.0f, 68.0f, 108.0f, 170.0f }; // and how far below the surface

    P::Trace::Reader traceReader;
    P::Happened::Reader newsReader;
    std::array<float, (size_t) kept> heard {}, swell {}; // the seismograph's numbers, and how loud it was then
    const float swellFades = (float) std::exp (-P::traceSeconds / 0.1);
    float swellNow = 0.0f;
    juce::int64 written = 0;
    double lump = 0.0, pen = 0.0, clock = 0.0;

    float power = 0.0f, calm = 0.0f;        // 0 to 1: the pedal is on; the second starts and ends softly
    float soft = 0.25f;
    Pt focus { faultAt (172.0f), 172.0f };  // where it slips
    float slip = 0.0f, bent = 0.0f, gone = 0.0f, heat = 0.0f, wet = 0.0f;
    std::vector<Wave> waves;
    std::vector<Flash> flashes;
    std::vector<Crumb> dust;
    juce::Random dice { 31 };

    juce::SharedResourcePointer<AllMaterials> materials;
    juce::Image layer;                      // the ground as it is at this moment
    bool isStale = true;
    static constexpr float finest = 4.0f;   // pixels to a unit: at 200% on a sharp screen
    float scale = 0.0f, lastWanted = 0.0f;
    juce::uint32 wantedSince = 0;
    Texture mixed;                          // the ground that the knob chooses
    float mixedFor = -1.0f;
    std::array<std::vector<std::array<float, nodes.size()>>, 2> grid { std::vector<std::array<float, nodes.size()>> ((size_t) (wide / between) + 2), std::vector<std::array<float, nodes.size()>> ((size_t) (wide / between) + 2) };
    Pixel* pixels = nullptr;                // (while it's being painted)
    int stride = 0, columns = 0, down = 0;
    int first = 0, highest = 0;             // how many rows of the sky are left out, and then how many more have no ground in them

    struct Light { Pixel colour; float share, middle; };
    std::array<Light, 256> glow;
    const Pixel turfLit = pixelOf (rgb (0x9dbb4e)), turfDark = pixelOf (rgb (0x64802f)), turfWet = pixelOf (rgb (0x4f8a6a));
    const juce::Image puff = roundLight ({ { 0.0, 0xffe9d3ae }, { 0.45, 0xaae3c79b }, { 1.0, 0x00e3c79b } }, 64);
};
} // namespace

std::unique_ptr<juce::Component> makeFaultLineFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::magnitude, P::ground, P::depth, P::stick, P::distance, P::after, P::liquefy, P::mix, P::volume };
    l.hold = P::strain;
    l.pose = 1.6;
    return std::make_unique<LivingFace> (p, slot, "faultline", style(), std::move (l), std::make_unique<Scene>());
}

void drawFaultLineBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Strain"); }
} // namespace pe
