#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/Heliopause.h"

#include <BinaryData.h>

#include <array>
#include <cmath>
#include <functional>
#include <tuple>
#include <utility>
#include <vector>

namespace pe
{
namespace
{
using P = Heliopause;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xff2f3557);
        l.enamelBottom = juce::Colour (0xff14182f);
        l.edge = juce::Colour (0xff05070f);
        l.ink = juce::Colour (0xfff6f3e6);
        l.softInk = juce::Colour (0xffb9c2e4);
        l.key = juce::Colour (0xff3b4268);
        l.keyInk = juce::Colour (0xfff6f5ff);
        l.knob = juce::Colour (0xffc99a3c);
        l.cap = juce::Colour (0xffedc768);
        l.pointer = juce::Colour (0xff1c1637);
        l.track = juce::Colour (0xff4a5380);
        l.arc = juce::Colour (0xffff6f42);
        l.nameInk = juce::Colour (0xfff6f5ff);
        l.nameShade = juce::Colour (0xcc05050d);
        l.typeface = "Helvetica Neue";
        l.typefaceStyle = juce::Font::bold;
        l.nameSize = 13.5f;
        l.settingSize = 12.5f;
        l.lettering = BinaryData::name_heliopause_png;
        l.letteringSize = BinaryData::name_heliopause_pngSize;
        return l;
    }();
    return s;
}

//==============================================================================
// Everything is measured on the picture: 636 x 248, its corner at 0, 0.

constexpr int sceneHeight = 248;
constexpr float width = (float) livingSceneWidth, height = (float) sceneHeight;
constexpr float pi = juce::MathConstants<float>::pi;
constexpr float photoSide = 196.0f;
const Rect photoAt (421.0f, 33.0f, photoSide, photoSide); // the photograph, without its white edge
const Pt sunAt (47.0f, 138.0f), probeAt (158.0f, 124.0f);

const juce::Colour paper (0xffeef0fa), space (0xff05050d), gold (0xffffe7a8), red (0xffff6a3d);

float between (float a, float b, float t) { return a + (b - a) * t; }
float upTo1 (float v) { return juce::jlimit (0.0f, 1.0f, v); }
juce::Colour rgb (juce::uint32 c, float alpha = 1.0f) { return juce::Colour (0xff000000 | c).withAlpha (alpha); }

/** Throws the same numbers as the listening page did, so that its stars, clouds and craters are all here. */
class Dice
{
public:
    explicit Dice (int s) : seed (s) {}
    float next()
    {
        seed = seed * 16807 % 2147483647;
        return (float) ((double) seed / 2147483647.0);
    }
    /** From a up to b. */
    float from (float a, float b) { return a + (b - a) * next(); }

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
/** What the camera sees at each of the ten places. Painted when it's first needed, one set for all panels. */
class Views
{
public:
    static constexpr int size = 200;
    using Tint = std::array<float, 3>; // red, green and blue, 0 to 255
    /** What one dot of the photograph sees: wide is how much of the view there is to each. */
    const Tint& at (int place, int x, int y, float wide)
    {
        if (place == P::numPlaces - 1 && std::abs (y - homeY) <= 1 && std::abs ((float) (x - homeX)) <= 0.5f * wide)
            x = homeX; // (or it would get lost between two dots)
        auto& view = views[(size_t) place];
        if (view.empty())
        {
            juce::Image image (juce::Image::ARGB, size, size, true);
            {
                juce::Graphics g (image);
                paint (g, place);
            }
            const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
            for (int i = 0; i < size * size; ++i)
            {
                const auto c = pixels.getPixelColour (i % size, i / size);
                view.push_back ({ (float) c.getRed(), (float) c.getGreen(), (float) c.getBlue() });
            }
        }
        return view[(size_t) (y * size + x)];
    }

private:
    static constexpr float middle = 0.5f * (float) size;
    static constexpr int homeX = 113, homeY = 105; // in the last view
    using Stops = std::initializer_list<std::pair<double, juce::uint32>>;

    static void blob (juce::Graphics& g, float x, float y, float a, float b, juce::Colour c, float turn = 0.0f)
    {
        juce::Path p;
        p.addEllipse (-a, -b, 2.0f * a, 2.0f * b);
        g.setColour (c);
        g.fillPath (p, juce::AffineTransform::rotation (turn).translated (x, y));
    }

    /** The light on a ball from the upper left, and the night on its other side. */
    static juce::Image shadeOf (float r)
    {
        juce::ColourGradient shade;
        for (const auto& [place, colour] : { std::pair { 0.0, 0x30ffffffu }, { 0.45, 0x00000000 }, { 0.95, 0xd8000000 }, { 1.0, 0xd8000000 } })
            shade.addColour (place, juce::Colour ((juce::uint32) colour));
        juce::Image image (juce::Image::ARGB, size, size, true);
        juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
        // circles that grow and move from the bright side to the middle
        const Pt first (middle - 0.42f * r, middle - 0.4f * r), last (middle - 0.1f * r, middle - 0.1f * r), way = last - first;
        const auto small = 0.2f * r, grows = 1.05f * r, a = way.getDotProduct (way) - grows * grows;
        for (int i = 0; i < size * size; ++i)
        {
            const auto p = Pt ((float) (i % size) + 0.5f, (float) (i / size) + 0.5f) - first;
            const auto b = p.getDotProduct (way) + small * grows, c = p.getDotProduct (p) - small * small;
            pixels.setPixelColour (i % size, i / size, shade.getColourAtPosition (upTo1 ((b - std::sqrt (juce::jmax (0.0f, b * b - a * c))) / a)));
        }
        return image;
    }

    /** A planet in the middle of the picture. stops: its colours from top to bottom. */
    static void ball (juce::Graphics& g, float r, Stops stops, const std::function<void()>& onIt)
    {
        juce::Graphics::ScopedSaveState save (g);
        juce::Path round;
        round.addEllipse (Rect (2.0f * r, 2.0f * r).withCentre ({ middle, middle }));
        g.reduceClipRegion (round);
        juce::ColourGradient down (rgb (stops.begin()->second), 0.0f, middle - r, rgb ((stops.end() - 1)->second), 0.0f, middle + r, false);
        for (const auto& [place, colour] : stops)
            down.addColour (place, rgb (colour));
        g.setGradientFill (down);
        g.fillAll();
        onIt();
        g.setOpacity (1.0f);
        g.drawImageAt (shadeOf (r), 0, 0);
    }

    static void paint (juce::Graphics& g, int place)
    {
        static constexpr int seeds[] { 4982, 4019, 4005, 6956, 5959, 5976, 6940, 4993, 9871, 5963 };
        Dice dice (seeds[place]);
        g.fillAll (space);
        for (int i = 0; i < 46; ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (dice.from (0.2f, 0.9f)));
            const auto x = dice.next() * size, y = dice.next() * size;
            g.fillRect (x, y, 1.3f, 1.3f);
        }
        switch (place)
        {
            case 0:  earth (g, dice); break;
            case 1:  moon (g, dice); break;
            case 2:  mars (g); break;
            case 3:  jupiter (g, dice); break;
            case 4:  saturn (g); break;
            case 5:  uranus (g); break;
            case 6:  neptune (g, dice); break;
            case 7:  pluto (g, dice); break;
            case 8:  heliosphere (g); break;
            default: beyond (g); break;
        }
    }

    static void earth (juce::Graphics& g, Dice& dice)
    {
        ball (g, 86.0f, { { 0.0, 0xdfeef7 }, { 0.14, 0x2c77c4 }, { 0.85, 0x1f5fae }, { 1.0, 0xeef6fa } }, [&]
        {
            const auto land = rgb (0x6f9a4c);
            blob (g, 72, 78, 30, 20, land, 0.5f);
            blob (g, 92, 118, 15, 32, land, 0.3f);
            blob (g, 140, 74, 25, 17, land, -0.4f);
            blob (g, 150, 116, 18, 24, land, 0.2f);
            blob (g, 58, 60, 17, 10, land);
            blob (g, 140, 84, 16, 9, rgb (0xc9a765), 0.2f);
            for (int i = 0; i < 20; ++i) // clouds
            {
                const auto x = dice.from (20, 180), y = dice.from (24, 174), a = dice.from (14, 38), b = dice.from (2.5f, 7.5f);
                blob (g, x, y, a, b, rgb (0xffffff, 0.72f), dice.from (-0.35f, 0.35f));
            }
        });
    }
    static void moon (juce::Graphics& g, Dice& dice)
    {
        ball (g, 82.0f, { { 0.0, 0xe8e6e0 }, { 1.0, 0xc9c6bd } }, [&]
        {
            const auto sea = rgb (0x8f8c83);
            blob (g, 74, 76, 26, 20, sea);
            blob (g, 110, 66, 20, 16, sea);
            blob (g, 128, 96, 18, 22, sea);
            blob (g, 80, 114, 22, 14, sea);
            blob (g, 60, 98, 16, 27, sea, 0.15f);
            blob (g, 50, 122, 12, 18, sea, -0.3f);
            for (int i = 0; i < 40; ++i) // craters: a shadow on the side of the sun, and light on the other
            {
                const auto x = dice.from (20, 180), y = dice.from (20, 180), r = dice.from (1.5f, 6.5f);
                juce::Path hole;
                hole.addEllipse (Rect (2.0f * r, 2.0f * r).withCentre ({ x, y }));
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (hole);
                g.setGradientFill (juce::ColourGradient (rgb (0x6f6c65, 0.85f), x - 0.7f * r, y - 0.7f * r, rgb (0xf4f2ea, 0.75f), x + 0.7f * r, y + 0.7f * r, false));
                g.fillRect (Rect (2.0f * r, 2.0f * r).withCentre ({ x, y }));
            }
        });
    }
    static void mars (juce::Graphics& g)
    {
        ball (g, 80.0f, { { 0.0, 0xf0d9c4 }, { 0.1, 0xd98352 }, { 0.6, 0xc65f33 }, { 1.0, 0xa5492a } }, [&]
        {
            // dark land in patches, most of it south of the middle
            juce::Image land (juce::Image::ARGB, size, size, true);
            {
                juce::Image::BitmapData pixels (land, juce::Image::BitmapData::writeOnly);
                for (int i = 0; i < size * size; ++i)
                {
                    const auto x = (float) (i % size), y = (float) (i / size);
                    const auto patchy = 0.5f * std::sin (0.071f * x + 1.9f * std::sin (0.045f * y + 0.6f)) + 0.35f * std::sin (0.13f * y - 0.052f * x + 1.1f) + 0.22f * std::sin (0.21f * x + 0.17f * y) + 0.12f * std::sin (0.47f * x - 0.31f * y);
                    const auto belt = 0.5f - juce::square ((y - 122.0f - 0.16f * (x - middle)) / 38.0f);
                    pixels.setPixelColour (i % size, i / size, rgb (0x6f3424, 0.85f * upTo1 (2.6f * (patchy + belt))));
                }
            }
            g.setOpacity (1.0f);
            g.drawImageAt (land, 0, 0);
            blob (g, middle, 24, 34, 9, rgb (0xfff4ea)); // ice
        });
    }
    static void jupiter (juce::Graphics& g, Dice& dice)
    {
        ball (g, 92.0f, { { 0.0, 0xa98f7a }, { 0.12, 0xd9c3a4 }, { 0.22, 0xefe2c8 }, { 0.32, 0xb5714a }, { 0.4, 0xd9a06f }, { 0.47, 0xf6ead3 }, { 0.55, 0xf3dfbd },
                          { 0.6, 0xa9603c }, { 0.68, 0xd08f60 }, { 0.76, 0xecd9b8 }, { 0.88, 0xb98f70 }, { 1.0, 0x8d7564 } }, [&]
        {
            for (int i = 0; i < 70; ++i)
            {
                const auto x = dice.next() * size, y = dice.from (20, 180), a = dice.from (8, 34), b = dice.from (1, 3);
                const auto colour = dice.next() < 0.5f ? rgb (0xffffff, 0.22f) : rgb (0x7a3f25, 0.22f);
                blob (g, x, y, a, b, colour, dice.from (-0.06f, 0.06f));
            }
            for (int i = 0; i < 9; ++i) // the red storm, drawn out along its band
                blob (g, 88.0f + 9.0f * (float) i, 125.5f + 1.6f * std::sin (0.9f * (float) i), 15.0f - 0.7f * (float) i, 2.5f, rgb (0xb8442a, 0.34f), 0.05f);
        });
    }
    static void saturn (juce::Graphics& g)
    {
        const auto ring = [&g] (bool isInFront)
        {
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation (-0.34f).translated (middle, middle));
            g.reduceClipRegion (juce::Rectangle<int> (-110, isInFront ? 0 : -110, 220, 110));
            for (const auto& [r, thick, colour] : { std::tuple { 92.0f, 9.0f, 0xcdb78fu }, { 80.0f, 13.0f, 0xefdcb2u }, { 66.0f, 9.0f, 0xa08a66u }, { 55.0f, 4.0f, 0x6d5f49u } })
            {
                g.setColour (rgb (colour));
                g.drawEllipse (Rect (2.0f * r, 0.58f * r).withCentre ({}), thick);
            }
        };
        ring (false);
        ball (g, 47.0f, { { 0.0, 0xb99a68 }, { 0.25, 0xecd29a }, { 0.45, 0xf6e6bd }, { 0.62, 0xdcb979 }, { 0.8, 0xeed7a4 }, { 1.0, 0xa98b5c } }, [] {});
        ring (true);
    }
    static void uranus (juce::Graphics& g)
    {
        const auto ring = [&g] (bool isInFront) // it lies on its side, so its thin ring stands upright
        {
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation (1.35f).translated (middle, middle));
            g.reduceClipRegion (juce::Rectangle<int> (-110, isInFront ? 0 : -110, 220, 110));
            g.setColour (rgb (0xe8ffff, 0.4f));
            g.drawEllipse (Rect (194.0f, 44.0f).withCentre ({}), 1.6f);
        };
        ring (false);
        ball (g, 74.0f, { { 0.0, 0xc9f4f2 }, { 0.5, 0x9fe3e4 }, { 1.0, 0x6fc3cb } }, [&] { blob (g, 84, 80, 50, 44, rgb (0xd6fbf6, 0.13f)); });
        ring (true);
    }
    static void neptune (juce::Graphics& g, Dice& dice)
    {
        ball (g, 82.0f, { { 0.0, 0x6f9dff }, { 0.4, 0x2f62e0 }, { 0.7, 0x2450c8 }, { 1.0, 0x1a3a9b } }, [&]
        {
            for (int i = 0; i < 24; ++i)
            {
                const auto x = dice.next() * size, y = dice.from (30, 170), a = dice.from (16, 46), b = dice.from (1.5f, 3.5f);
                blob (g, x, y, a, b, dice.next() < 0.5f ? rgb (0x9fc0ff, 0.27f) : rgb (0x122775, 0.27f), 0.08f);
            }
            for (const auto& [y, thick] : { std::pair { 93.0f, 7.0f }, { 112.0f, 5.0f }, { 139.0f, 8.0f } }) // soft darker bands
                for (int i = 3; --i >= 0;)
                    blob (g, middle, y, 110, thick - 2.0f * (float) i, rgb (0x122a78, 0.13f), 0.08f);
            blob (g, 84, 124, 24, 2.6f, rgb (0xffffff, 0.8f), 0.1f); // and white clouds
            blob (g, 104, 129, 15, 1.8f, rgb (0xffffff, 0.55f), 0.1f);
            blob (g, 128, 74, 18, 2.2f, rgb (0xffffff, 0.63f), -0.06f);
            blob (g, 60, 88, 13, 1.7f, rgb (0xffffff, 0.5f), 0.08f);
            blob (g, 126, 146, 15, 1.9f, rgb (0xffffff, 0.55f), 0.06f);
        });
    }
    static void pluto (juce::Graphics& g, Dice& dice)
    {
        ball (g, 72.0f, { { 0.0, 0x8f6a52 }, { 0.35, 0xc9a583 }, { 0.75, 0xd9bd9c }, { 1.0, 0x7a4d38 } }, [&]
        {
            blob (g, 70, 128, 40, 15, rgb (0x5b2f22), -0.1f);
            juce::Path heart;
            heart.startNewSubPath (112, 150);
            heart.cubicTo (66, 116, 84, 84, 110, 104);
            heart.cubicTo (134, 82, 158, 108, 112, 150);
            g.setColour (rgb (0xfdf3e2));
            g.fillPath (heart);
            for (int i = 0; i < 18; ++i)
            {
                const auto r = dice.from (1.5f, 5.5f), x = dice.from (40, 150), y = dice.from (40, 110);
                blob (g, x, y, r, 0.6f * r, rgb (0x7c573f, 0.53f));
            }
        });
    }
    /** The front of the bubble that the sun blows around itself, where it runs into what's between the stars. Its tail trails off to the left. */
    static void heliosphere (juce::Graphics& g)
    {
        juce::ColourGradient glow;
        for (const auto& [place, colour] : { std::pair { 0.0, 0x00c8502au }, { 0.06, 0xb0d8623a }, { 0.3, 0xd0ff8a4a }, { 0.65, 0xf0ffb45a }, { 1.0, 0xffffe08a } })
            glow.addColour (place, juce::Colour ((juce::uint32) colour));
        juce::Image image (juce::Image::ARGB, size, size, true);
        {
            juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < size; ++y)
                for (int x = 0; x < size; ++x)
                {
                    const auto across = ((float) y - middle) / 80.0f, in = (138.0f - (float) x) / 138.0f - across * across; // how far inside the front
                    const auto wind = 0.05f * std::sin (0.33f * (float) y + 0.02f * (float) x) * upTo1 (4.0f * in);
                    if (in > 0.0f)
                        pixels.setPixelColour (x, y, glow.getColourAtPosition (upTo1 (in + wind)));
                }
        }
        g.setOpacity (1.0f);
        g.drawImageAt (image, 0, 0);
        for (int i = 0; i < 5; ++i) // the waves that it pushes ahead
        {
            juce::Path bow;
            for (float y = -4.0f; y <= (float) size + 4.0f; y += 4.0f)
            {
                const Pt at (150.0f + 10.0f * (float) i - (70.0f - 8.0f * (float) i) * juce::square ((y - middle) / 100.0f), y);
                if (bow.isEmpty())
                    bow.startNewSubPath (at);
                else
                    bow.lineTo (at);
            }
            g.setColour (rgb (0x8fb4ff, 0.85f - 0.16f * (float) i));
            g.strokePath (bow, juce::PathStrokeType (3.4f - 0.4f * (float) i));
        }
    }
    /** Nothing but a few stripes of sunlight in the lens, and in one of them a pale blue dot: home, as Voyager 1 saw it in 1990. */
    static void beyond (juce::Graphics& g)
    {
        {
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation (0.24f).translated (20.0f, -30.0f));
            for (const auto& [x, wide, strong, colour] : { std::tuple { 70.0f, 22.0f, 0.32f, 0xc98a5au }, { 104.0f, 15.0f, 0.4f, 0x8fae7au }, { 128.0f, 24.0f, 0.24f, 0xb0715fu }, { 36.0f, 16.0f, 0.18f, 0x7d8fb8u } })
            {
                juce::ColourGradient stripe (rgb (colour, 0.0f), x - 0.5f * wide, 0.0f, rgb (colour, 0.0f), x + 0.5f * wide, 0.0f, false);
                stripe.addColour (0.5, rgb (colour, strong));
                g.setGradientFill (stripe);
                g.fillRect (x - 0.5f * wide, -40.0f, wide, 330.0f);
            }
        }
        g.setColour (rgb (0xcfe4ff));
        g.fillRect (homeX - 1, homeY - 1, 3, 3);
    }

    std::array<std::vector<Tint>, (size_t) P::numPlaces> views;
};

//==============================================================================
/** The photograph that the probe sends, line by line from top to bottom. Each line is what the sound was for 17 thousandths of a second: as many
    dots across as it had then, in as many shades as it has bits, and as bright as the guitar was. */
class Photograph
{
public:
    static constexpr int rows = 98;              // so that a line is two points high,
    static constexpr int columns = 392;          // and four of these to one of them, for dots that don't come out even
    static constexpr double lineSeconds = 0.0174;
    static constexpr int mostAcross = 104;       // dots, as many as the pedal lets us have

    /** How it's being sent. */
    struct Camera
    {
        int place = 0, across = 100; // dots
        float bits = 8.0f;
        bool operator== (const Camera& o) const { return place == o.place && across == o.across && std::abs (bits - o.bits) < 0.005f; }
    };

    /** The next line, made of camera.across dots. */
    void add (const P::Dot* dots, const Camera& camera, bool isStuck)
    {
        const auto across = (size_t) camera.across;
        int lost = 0;
        for (size_t i = 0; i < across; ++i)
            lost += dots[i].isLost ? 1 : 0;
        if (2 * lost <= camera.across || last.empty())
        {
            last.resize (across);
            for (size_t i = 0; i < across; ++i)
                last[i] = isStuck ? oneOrZero (dots[i].size, camera) : shadeOf (dots[i], camera, (int) i);
        }
        write();
    }
    /** The same with nobody playing. */
    void addQuiet (const Camera& camera)
    {
        last.resize ((size_t) camera.across);
        for (int i = 0; i < camera.across; ++i)
            last[(size_t) i] = shadeOf ({}, camera, i);
        write();
    }

    int getNext() const { return row; }
    void draw (juce::Graphics& g, Rect area) const
    {
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); // the dots stay square
        g.drawImageTransformed (image, juce::AffineTransform::scale (area.getWidth() / (float) columns, area.getHeight() / (float) rows).translated (area.getPosition()));
    }

private:
    using Shade = juce::PixelARGB;
    static Shade pixel (float r, float g, float b) { return { 255, (juce::uint8) r, (juce::uint8) g, (juce::uint8) b }; }
    static float levelsOf (const Camera& c) { return juce::jmax (1.0f, std::round (std::exp2 (juce::jmin (8.0f, c.bits))) - 1.0f); }

    Shade shadeOf (const P::Dot& dot, const Camera& camera, int x)
    {
        if (dot.isWrong)
            return dice.nextFloat() < 0.5f ? pixel (255, 255, 255) : dice.nextFloat() < 0.5f ? pixel (0, 0, 0) : pixel (255, 106, 61);
        const auto wide = (float) Views::size / (float) camera.across;
        const auto& seen = views->at (camera.place, juce::jmin (Views::size - 1, (int) (((float) x + 0.5f) * wide)), (row * Views::size + Views::size / 2) / rows, wide);
        const auto levels = levelsOf (camera);
        const auto sent = [&] (float v) { return std::round (upTo1 ((v * (1.0f + 0.85f * dot.size) + 34.0f * dot.size) / 255.0f) * levels) / levels * 255.0f; };
        return pixel (sent (seen[0]), sent (seen[1]), sent (seen[2]));
    }
    static Shade oneOrZero (float size, const Camera& camera)
    {
        const auto levels = levelsOf (camera), v = 0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, 3.0f * size);
        const auto sent = std::round (v * levels) / levels * 255.0f;
        return pixel (sent, sent, sent);
    }
    void write()
    {
        const juce::Image::BitmapData pixels (image, 0, row, columns, 1, juce::Image::BitmapData::writeOnly);
        auto* const to = reinterpret_cast<Shade*> (pixels.getLinePointer (0));
        const auto across = (int) last.size();
        for (int i = 0; i < across; ++i)
            std::fill (to + i * columns / across, to + (i + 1) * columns / across, last[(size_t) i]);
        row = (row + 1) % rows;
    }

    juce::SharedResourcePointer<Views> views;
    juce::Image image { juce::Image::ARGB, columns, rows, true };
    std::vector<Shade> last;
    int row = 0;
    juce::Random dice { 19 };
};

//==============================================================================
/** The probe, in the page's own measures: its middle is at 0, 0 and its dish is 132 wide. */
class Probe
{
public:
    Probe()
    {
        const auto bar = [] (juce::Path& to, Pt a, Pt b, float thick)
        {
            juce::Path line, stroked;
            line.startNewSubPath (a);
            line.lineTo (b);
            juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (stroked, line);
            to.addPath (stroked);
        };
        // the long boom, with its zigzag
        for (const float o : { -4.0f, 4.0f })
            bar (bars, { -20.0f, 34.0f + o }, { -196.0f, 128.0f + 0.7f * o }, 1.6f);
        for (int i = 0; i < 15; ++i)
        {
            const auto at = [i] (int step, float o) { const auto t = (float) (i + step) / 15.0f; return Pt (between (-20.0f, -196.0f, t), between (34.0f, 128.0f, t) + o); };
            bar (struts, at (0, i % 2 != 0 ? 4.0f : -4.0f), at (1, i % 2 != 0 ? -4.0f : 4.0f), 1.0f);
        }
        bar (bars, { 24.0f, 40.0f }, { 70.0f, 120.0f }, 1.6f); // two thin aerials
        bar (bars, { 24.0f, 40.0f }, { 118.0f, 118.0f }, 1.6f);
        bar (arms, { 14.0f, 32.0f }, { 96.0f, 74.0f }, 5.0f); // the camera's arm, and the power packs'
        bar (arms, { -8.0f, 42.0f }, { -44.0f, 100.0f }, 4.0f);
        for (int i = 0; i < 3; ++i)
        {
            const auto place = juce::AffineTransform::rotation (0.44f).translated (-42.0f - 9.0f * (float) i, 98.0f + 19.0f * (float) i);
            juce::Path pack, fins;
            pack.addRectangle (-9.0f, -9.0f, 18.0f, 17.0f);
            for (float x = -7.0f; x < 8.0f; x += 4.0f)
                fins.addRectangle (x, -9.0f, 1.6f, 17.0f);
            packs.addPath (pack, place);
            packFins.addPath (fins, place);
        }
        body.startNewSubPath (-36, 22);
        for (const auto& p : { Pt (-24, 12), Pt (26, 12), Pt (38, 22), Pt (38, 44), Pt (26, 54), Pt (-24, 54), Pt (-36, 44) })
            body.lineTo (p);
        body.closeSubPath();

        // The dish is a bowl, seen from a little above its edge: each rib runs from the bottom of it up to the edge
        const auto inBowl = [] (float turn, float out) { return Pt (66.0f * out * std::cos (turn), 25.0f * out * std::sin (turn) + 15.0f * (1.0f - out * out)); };
        for (int i = 0; i < 14; ++i)
        {
            juce::Path rib, stroked;
            const auto turn = 2.0f * pi * ((float) i + 0.5f) / 14.0f;
            rib.startNewSubPath (inBowl (turn, 0.06f));
            for (float out = 0.2f; out < 1.01f; out += 0.1f)
                rib.lineTo (inBowl (turn, out));
            juce::PathStrokeType (0.9f).createStrokedPath (stroked, rib);
            ribs.addPath (stroked);
        }
        for (const float turn : { 0.5f * pi, 1.17f * pi, 1.83f * pi })
            bar (tripod, inBowl (turn, 0.55f), { 0.0f, -41.0f }, 1.8f);
    }

    /** loud: 0 to 1, how brightly the dish is lit by what it sends. lamp: 0 to 1, the red one. */
    void draw (juce::Graphics& g, Pt at, float scale, float turn, float loud, float lamp) const
    {
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::rotation (turn).scaled (scale).translated (at));
        const auto fill = [&g] (const juce::Path& p, juce::uint32 c, float alpha = 1.0f) { g.setColour (rgb (c, alpha)); g.fillPath (p); };
        const auto box = [&g] (float x, float y, float w, float h, juce::uint32 c) { g.setColour (rgb (c)); g.fillRect (x, y, w, h); };
        fill (bars, 0xaeb6d6);
        fill (struts, 0x8890b4);
        box (-206, 122, 14, 12, 0xdfe4f5);
        box (-128, 84, 9, 10, 0xdfe4f5);
        fill (arms, 0x8890b4);
        box (84, 62, 34, 22, 0x2b3052);
        box (114, 65, 15, 8, 0xc9d1ee);
        box (114, 76, 11, 6, 0xc9d1ee);
        fill (packs, 0x3a3f63);
        fill (packFins, 0x5b628f);

        // the body, wrapped in foil, with the golden record
        juce::ColourGradient foil (rgb (0x8f6a24), -34, 10, rgb (0x5f4417), 34, 56, false);
        foil.addColour (0.35, rgb (0xf0c763));
        foil.addColour (0.6, rgb (0xb98a33));
        g.setGradientFill (foil);
        g.fillPath (body);
        g.setColour (juce::Colours::black.withAlpha (0.2f));
        for (const float x : { -24.0f, -4.0f, 12.0f, 26.0f })
            g.fillRect (x - 0.5f, 12.0f, 1.0f, 42.0f);
        const Rect record = Rect (14.0f, 17.0f).withCentre ({ 3.5f, 33.5f }); // (its grooves are too fine to see, but they catch the light)
        juce::ColourGradient metal (rgb (0xa9781f), record.getTopLeft(), rgb (0xb98a33), record.getBottomRight(), false);
        metal.addColour (0.42, rgb (0xe9bd58));
        metal.addColour (0.55, rgb (0xfff0bd));
        metal.addColour (0.68, rgb (0xdba945));
        g.setGradientFill (metal);
        g.fillEllipse (record);
        g.setColour (rgb (0x7d5616, 0.45f));
        g.drawEllipse (record, 0.7f);
        if (lamp > 0.0f)
        {
            g.setColour (rgb (0x5b1a12).interpolatedWith (rgb (0xff5436), lamp));
            g.fillRoundedRectangle (-32.0f, 27.0f, 5.0f, 12.0f, 1.5f);
        }

        // the dish
        g.addTransform (juce::AffineTransform::rotation (0.62f).translated (8.0f, -16.0f));
        g.setColour (rgb (0x6f789f));
        g.fillEllipse (-66.0f, -22.0f, 132.0f, 54.0f);
        const Rect edge (-66.0f, -25.0f, 132.0f, 50.0f);
        g.setGradientFill (juce::ColourGradient (rgb (0x8d98c4), -62.0f, 6.0f, rgb (0xffffff), 56.0f, -6.0f, false));
        g.fillEllipse (edge);
        if (loud > 0.01f)
        {
            g.setGradientFill (juce::ColourGradient (rgb (0xffdf92, 0.9f * loud), 0.0f, 4.0f, rgb (0xffdf92, 0.0f), 62.0f, 4.0f, true));
            g.fillEllipse (edge);
        }
        fill (ribs, 0x6f789f, 0.5f);
        g.setColour (juce::Colours::white);
        g.drawEllipse (edge, 1.6f);
        fill (tripod, 0x747da4);
        g.setColour (rgb (0xeef0fa).interpolatedWith (rgb (0xffe7a8), loud));
        g.fillEllipse (-11.0f, -46.0f, 22.0f, 9.0f);
    }

    /** Where its signal leaves it. */
    static Pt feed (Pt at, float scale, float turn) { return at + Pt (36.0f, -52.0f).rotatedAboutOrigin (turn) * scale; }

private:
    juce::Path bars, struts, arms, packs, packFins, body, ribs, tripod;
};

//==============================================================================
/** Deep space, with the sun behind on the left: the smaller, the further out the probe is. The probe sends a stream of dots to the right, and they
    make up a photograph of where it is. */
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), sceneHeight) {}

    void move (const Moment& m) override
    {
        const auto seconds = (float) m.seconds;
        const auto shareIn = [seconds] (float soon) { return 1.0f - std::exp (-seconds / soon); };
        // Switched off, it all comes to rest within half a second, and then looks like a panel that was never on
        power = upTo1 (power + (m.on ? 4.0f : -2.6f) * seconds);
        awake = power * power * (3.0f - 2.0f * power);
        time += m.seconds;
        distance = m.knob (P::distance);

        // the caption goes by the knobs, but with Lock the number of dots follows the note
        const auto budget = P::budgetOf (distance);
        camera.bits = (float) P::bitsOf (m.knob (P::shades));
        camera.place = P::placeAt (budget);
        auto perSecond = juce::jlimit (180.0, 44100.0, budget / (double) camera.bits);
        if (m.on)
            if (const auto now = (double) m.light (P::dotRate); now > 0.0 && (! m.isTwin || now < 23000.0)) // (the twin can't send more than it has samples)
                perSecond = now;
        camera.across = juce::jlimit (2, Photograph::mostAcross, original::nearest (juce::jmin (P::Dot::mostShown, perSecond) * Photograph::lineSeconds));
        // With Lock it follows every wobble of the note, which nobody could read: so it's said in round numbers, and only once it stays there
        const bool follows = m.on && m.knob (P::lock) >= 0.004f;
        dotsLately = follows && std::abs (std::log2 (perSecond / juce::jmax (1.0, dotsLately))) < 0.3 ? dotsLately + (perSecond - dotsLately) * (double) shareIn (0.6f) : perSecond;
        const auto unit = ! follows ? 1.0 : perSecond > 1000.0 ? 100.0 : 10.0;
        if (! follows || std::abs (dotsLately - dotsSaid) > 0.75 * unit)
            dotsSaid = unit * original::nearest (dotsLately / unit);
        isStuck = m.on && m.light (P::goesRound) > 0.5f;

        // the dots of the last moment, cut into lines
        if (m.on)
        {
            dots.read (m.light, P::dots, m.isTwin, [this] (float v) { pending.push_back (P::Dot::unpacked (v)); });
            if (! std::exchange (wasOn, true))
                pending.clear(); // (they're from before)
            auto sum = 0.0f;
            int wrong = 0;
            for (const auto& dot : pending)
            {
                sum += std::abs (dot.size);
                wrong += dot.isWrong ? 1 : 0;
            }
            const auto count = (float) juce::jmax ((size_t) 1, pending.size());
            const auto loudNow = upTo1 (5.0f * m.light (P::fullScale) * sum / count);
            loud += (loudNow - loud) * shareIn (loudNow > loud ? 0.02f : 0.2f);
            badness += (upTo1 (7.0f * (float) wrong / count) - badness) * shareIn (0.1f);

            if (! isPrimed)
                finish (Photograph::rows); // (so that it never begins with an empty frame)
            size_t used = 0;
            for (int lines = 0; lines < 8 && pending.size() - used >= (size_t) camera.across; ++lines, used += (size_t) camera.across)
                photo.add (pending.data() + used, camera, isStuck);
            pending.erase (pending.begin(), pending.begin() + (std::ptrdiff_t) used);
            if (pending.size() > 6 * (size_t) camera.across)
                pending.clear();
            unfinished = Photograph::rows;
        }
        else
        {
            // nothing new arrives: what there is gets finished, as a clean picture without a guitar in it
            wasOn = false;
            if (! (finishedAs == camera))
                unfinished = Photograph::rows;
            finish (juce::jmin (unfinished, 8));
            loud *= std::exp (-seconds / 0.08f);
            badness = 0.0f;
        }

        // its signal, as thick with dots as the sound is
        for (auto& b : stream)
            b.along += flight * seconds;
        stream.erase (std::remove_if (stream.begin(), stream.end(), [] (const Flying& b) { return b.along >= 1.0f; }), stream.end());
        if (m.on)
        {
            const auto each = 1.6f * juce::jlimit (1.0f, 20.0f, 2.1f * (float) std::log2 (budget / 900.0)) * (0.35f + 0.9f * juce::jmin (1.0f, 4.0f * m.light (P::fullScale))); // second
            for (owed += seconds * each; owed > 1.0f; owed -= 1.0f)
                stream.push_back ({ flight * (owed - 1.0f) / each, 2.0f * pi * dice.nextFloat(), dice.nextFloat() < 0.6f * badness });
        }
        if (power <= 0.0f)
            stream.clear();
    }

private:
    /** Writes some lines of it without a guitar in them. */
    void finish (int lines)
    {
        finishedAs = camera;
        for (; lines > 0; --lines, --unfinished)
            photo.addQuiet (camera);
        isPrimed = true;
    }

    void drawBehind (juce::Graphics& g) override
    {
        juce::ColourGradient sky (rgb (0x04040b), 0.0f, 0.0f, rgb (0x141a4a), width, height, false);
        sky.addColour (0.55, rgb (0x0a0c24));
        g.setGradientFill (sky);
        g.fillAll();

        // the Milky Way
        Dice chance (40);
        {
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::scale (1.0f, 0.34f).rotated (-0.42f).translated (0.12f * width, 0.98f * height));
            const std::array<juce::Image, 3> mist { roundLight ({ { 0.0, 0x558fa4ff }, { 0.5, 0x228fa4ff }, { 1.0, 0x008fa4ff } }, 128), roundLight ({ { 0.0, 0x55ffc9a0 }, { 0.5, 0x22ffc9a0 }, { 1.0, 0x00ffc9a0 } }, 128),
                                                    roundLight ({ { 0.0, 0x55c9d4ff }, { 0.5, 0x22c9d4ff }, { 1.0, 0x00c9d4ff } }, 128) };
            for (int i = 0; i < 70; ++i)
            {
                const auto x = 1.1f * width * chance.next(), y = chance.from (-130.0f, 130.0f), r = chance.from (60.0f, 210.0f);
                g.setOpacity (chance.from (0.1f, 0.26f));
                g.drawImage (mist[(size_t) (i % 3)], Rect (2.0f * r, 2.0f * r).withCentre ({ x, y }));
            }
        }
        const auto star = [&g] (Pt at, float size, juce::Colour c)
        {
            static const Rect name (4.0f, 4.0f, 222.0f, 50.0f), caption (282.0f, 176.0f, 130.0f, 58.0f); // nothing gets in the way of what's written
            if (! name.contains (at) && ! caption.contains (at) && at.getDistanceFrom (sunAt) > 46.0f)
            {
                g.setColour (c);
                g.fillEllipse (Rect (size, size).withCentre (at));
            }
        };
        for (int i = 0; i < 320; ++i) // most of them are in the Milky Way, and too faint to count
        {
            const auto along = chance.from (-0.1f, 1.15f) * width, aside = 46.0f * (chance.next() + chance.next() + chance.next() - 1.5f);
            const auto at = Pt (along, aside).rotatedAboutOrigin (-0.42f) + Pt (0.12f * width, 0.98f * height);
            const auto bright = chance.next(), size = chance.from (0.5f, 1.0f);
            star (at, size, rgb (chance.next() < 0.3f ? 0xffe2c4 : 0xdfe6ff, 0.08f + 0.5f * bright * bright));
        }
        std::vector<Pt> bigger;
        for (int i = 0; i < 60; ++i)
        {
            const auto bright = chance.next(), warm = chance.next(), size = 0.8f + 1.4f * std::pow (chance.next(), 4.0f), x = chance.next() * width, y = chance.next() * height;
            const Pt at (x, y);
            if (std::any_of (bigger.begin(), bigger.end(), [at] (Pt other) { return other.getDistanceFrom (at) < 34.0f; }))
                continue; // they're lone stars
            bigger.push_back (at);
            star (at, size, rgb (warm < 0.15f ? 0xffd9b0 : 0xffffff, upTo1 (0.15f + 0.85f * bright * bright * bright + 0.5f * (size - 0.8f))));
        }

        // the photograph's white edge
        const auto edge = photoAt.expanded (5.0f);
        for (int i = 7; i > 0; --i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.09f));
            g.fillRoundedRectangle (edge.expanded ((float) i).translated (0.0f, 1.5f), (float) i);
        }
        g.setColour (paper);
        g.fillRect (edge);
        g.setColour (space);
        g.fillRect (photoAt);
    }

    void drawMoving (juce::Graphics& g) override
    {
        const auto away = std::pow (distance, 0.7f);
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f);
        const auto sunSize = between (150.0f, 22.0f, away);
        g.drawImage (sun, Rect (2.0f * sunSize, 2.0f * sunSize).withCentre (sunAt));

        photo.draw (g, photoAt);
        const auto line = photoAt.getY() + photoSide * (float) photo.getNext() / (float) Photograph::rows;
        if (power > 0.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.2f * power));
            g.fillRect (photoAt.withY (line).withHeight (juce::jmin (8.0f, photoAt.getBottom() - line)));
            g.setColour (juce::Colours::white.withAlpha (0.85f * power));
            g.fillRect (photoAt.withY (line).withHeight (juce::jmin (1.5f, photoAt.getBottom() - line)));
        }

        // it drifts a little, and at rest it's always in the same place
        const auto t = (float) std::fmod (time, 3600.0);
        const auto at = probeAt + Pt (6.0f * std::sin (0.31f * t), 6.0f * std::sin (0.23f * t + 1.0f)) * awake;
        const auto scale = between (0.74f, 0.47f, distance), turn = -0.12f + 0.05f * std::sin (0.17f * t) * awake;
        const auto from = Probe::feed (at, scale, turn);
        const Pt to (photoAt.getX() - 9.0f, between (photoAt.getCentreY(), juce::jmin (line, photoAt.getBottom() - 30.0f), 0.6f));
        for (const auto& b : stream)
        {
            const auto u = b.along, size = between (2.0f, 4.6f, u);
            const Pt p (between (from.x, to.x, u), between (from.y, to.y, u) - 26.0f * std::sin (pi * u) + 3.0f * std::sin (b.phase + 9.0f * u));
            g.setColour ((b.isWrong ? red : gold).withAlpha (power * upTo1 (8.0f * juce::jmin (u, 1.0f - u))));
            g.fillRect (Rect (size, size).withCentre (p));
        }
        probe.draw (g, at, scale, turn, loud * awake, isStuck ? 0.5f + 0.5f * std::sin (22.0f * t) : 0.0f);

        drawCaption (g);
    }

    void drawCaption (juce::Graphics& g)
    {
        static constexpr const char* names[] { "Earth", "Moon", "Mars", "Jupiter", "Saturn", "Uranus", "Neptune", "Pluto", "Heliopause", "Past the edge" };
        auto count = juce::String (juce::roundToInt (dotsSaid));
        if (count.length() > 3)
            count = count.dropLastCharacters (3) + "," + count.getLastCharacters (3);
        const auto line = [&g] (const juce::String& text, float y, float size, float alpha)
        {
            g.setFont (style().font (size));
            g.setColour (paper.withAlpha (alpha));
            g.drawText (text, Rect (230.0f, y, photoAt.getX() - 244.0f, size + 4.0f), juce::Justification::centredRight, false);
        };
        line (isStuck ? "Stuck" : names[camera.place], 178.0f, 16.0f, 1.0f);
        line (count + " dots a second", 198.0f, 13.0f, 0.85f);
        line (camera.bits < 1.05f ? juce::String ("one bit each") : juce::String (camera.bits, 1) + " bits each", 214.0f, 13.0f, 0.85f);
    }

    void drawInFront (juce::Graphics& g) override
    {
        g.setColour (space.withAlpha (0.75f)); // the marks that a space camera has in every picture
        for (int i = 1; i < 5; ++i)
            for (int j = 1; j < 5; ++j)
                for (const auto& [wide, high] : { std::pair { 5.0f, 1.0f }, { 1.0f, 5.0f } })
                    g.fillRect (Rect (wide, high).withCentre (photoAt.getPosition() + Pt (photoSide * (float) i / 5.0f, photoSide * (float) j / 5.0f)));
    }

    //==============================================================================
    struct Flying { float along, phase; bool isWrong; }; // a dot on its way: 0 to 1
    static constexpr float flight = 0.85f;               // how much of its way it gets in a second

    double time = 0.0, dotsLately = 0.0, dotsSaid = 0.0;
    float power = 0.0f, awake = 0.0f, distance = 0.4f, loud = 0.0f, badness = 0.0f, owed = 0.0f;
    bool isStuck = false, wasOn = false, isPrimed = false;
    original::Stream<1024>::Reader dots;
    std::vector<P::Dot> pending;
    Photograph photo;
    Photograph::Camera camera, finishedAs;
    int unfinished = Photograph::rows;
    std::vector<Flying> stream;
    juce::Random dice { 7 };
    Probe probe;
    const juce::Image sun = roundLight ({ { 0.0, 0xfffffdf2 }, { 0.07, 0xfcfff8d8 }, { 0.14, 0xc8ffeab0 }, { 0.24, 0x78ffdf96 }, { 0.38, 0x42ffd984 }, { 0.58, 0x1effd484 }, { 0.8, 0x09ffd084 }, { 1.0, 0x00ffd084 } }, 256);
};
} // namespace

std::unique_ptr<juce::Component> makeHeliopauseFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::distance, P::shades, P::lock, P::noise, P::lines, P::line, P::reply, P::dish, P::mix, P::volume };
    l.keys = { { P::send, 60, 66, { 72, 84 } }, { P::link, 340, 98, { 44, 44 } } };
    l.hold = P::stuck;
    l.pose = 1.8;
    return std::make_unique<LivingFace> (p, slot, "heliopause", style(), std::move (l), std::make_unique<Scene>());
}

void drawHeliopauseBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Stuck"); }
} // namespace pe
