#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/TwelveClocks.h"

#include <BinaryData.h>

#include <array>
#include <cmath>
#include <memory>
#include <utility>
#include <vector>

namespace pe
{
namespace
{
using P = TwelveClocks;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xfff3d796);
        l.enamelBottom = juce::Colour (0xffc99a4b);
        l.edge = juce::Colour (0xff7c5420);
        l.ink = juce::Colour (0xff34120f);
        l.softInk = juce::Colour (0xff643714);
        l.key = juce::Colour (0xfffbedc8);
        l.keyInk = juce::Colour (0xff34120f);
        l.knob = juce::Colour (0xff3b1115);
        l.cap = juce::Colour (0xff672029);
        l.pointer = juce::Colour (0xffffe9b0);
        l.track = juce::Colour (0xff94672a);
        l.arc = juce::Colour (0xffa01c26);
        l.nameInk = juce::Colour (0xfffcefdb);
        l.nameShade = juce::Colour (0xcc2e0c12);
        l.typeface = "Baskerville";
        l.nameSize = 16.5f;
        l.settingSize = 14.0f;
        l.lettering = BinaryData::name_twelveclocks_png;
        l.letteringSize = BinaryData::name_twelveclocks_pngSize;
        return l;
    }();
    return s;
}

//==============================================================================
// Everything is measured on the picture: 636 x 282, its corner at 0, 0.

constexpr int clocks = P::numClocks, sceneHeight = 282;
constexpr float width = (float) livingSceneWidth, height = (float) sceneHeight;
constexpr float beamAt = 70.0f, beamThick = 15.0f; // the middle line of the brass beam
const Pt dialAt (0.5f * width, 171.0f);            // the big clock on the wall
constexpr float dialSize = 90.0f;

float across (int i) { return (float) i / (float) (clocks - 1); } // 0 for the lowest notes, 1 for the highest
float hangsAt (int i) { return width * (0.09f + 0.82f * across (i)); }
float lengthOf (int i) { return 160.0f * (1.0f - 0.62f * std::pow (across (i), 0.8f)); }
float bobOf (int i) { return 13.0f - 3.4f * across (i); }

juce::Colour rgb (juce::uint32 c) { return juce::Colour (0xff000000 | c); }
juce::Colour rgb (juce::uint32 c, float alpha) { return rgb (c).withAlpha (alpha); }
void disc (juce::Graphics& g, Pt at, float r) { g.fillEllipse (Rect (2.0f * r, 2.0f * r).withCentre (at)); }
void ring (juce::Graphics& g, Pt at, float r, float thick) { g.drawEllipse (Rect (2.0f * r, 2.0f * r).withCentre (at), thick); }

//==============================================================================
/** The wallpaper's pattern: a flame of two leaves, over and over, with scrolls between them. */
struct Damask
{
    juce::Path flames, veins, scrolls;
    Damask()
    {
        juce::Path flame, vein, scroll;
        flame.startNewSubPath (0.0f, -25.0f);
        flame.cubicTo (7.0f, -12.0f, 21.0f, -9.0f, 9.0f, 3.0f);
        flame.cubicTo (17.0f, 9.0f, 5.0f, 15.0f, 0.0f, 25.0f);
        flame.cubicTo (-5.0f, 15.0f, -17.0f, 9.0f, -9.0f, 3.0f);
        flame.cubicTo (-21.0f, -9.0f, -7.0f, -12.0f, 0.0f, -25.0f);
        flame.closeSubPath();
        vein.startNewSubPath (0.0f, -16.0f);
        vein.cubicTo (3.0f, -9.5f, 9.0f, -6.5f, 3.6f, 0.0f);
        vein.cubicTo (2.0f, 1.8f, -2.0f, 1.8f, -3.6f, 0.0f);
        vein.cubicTo (-9.0f, -6.5f, -3.0f, -9.5f, 0.0f, -16.0f);
        vein.closeSubPath();
        vein.startNewSubPath (0.0f, 6.0f);
        vein.cubicTo (4.6f, 9.0f, 1.6f, 13.0f, 0.0f, 18.0f);
        vein.cubicTo (-1.6f, 13.0f, -4.6f, 9.0f, 0.0f, 6.0f);
        vein.closeSubPath();
        for (const float side : { -1.0f, 1.0f })
        {
            juce::Path line, stroke;
            line.startNewSubPath (side * 12.5f, 5.0f);
            line.cubicTo (side * 19.0f, 3.0f, side * 25.0f, -4.0f, side * 21.5f, -9.5f);
            line.cubicTo (side * 19.0f, -13.0f, side * 14.5f, -10.5f, side * 16.8f, -7.2f);
            juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (stroke, line);
            scroll.addPath (stroke);
        }

        constexpr float apart = 50.0f, down = 37.5f;
        for (int row = 0; (float) row * down < height + apart; ++row)
            for (int column = -1; (float) column * apart < width + apart; ++column)
            {
                const auto x = ((float) column + (row % 2 != 0 ? 0.5f : 0.0f)) * apart + 18.0f, y = (float) row * down - 4.0f;
                const auto place = juce::AffineTransform::scale (apart / 56.0f).translated (x, y);
                flames.addPath (flame, place);
                veins.addPath (vein, place);
                scrolls.addPath (scroll, place);
            }
    }
};

/** Everything that stands still: the wall, the big clock on it, and the beam. lit: as it looks where a glowing pendulum shines on it. */
void drawRoom (juce::Graphics& g, bool lit)
{
    const Rect all (0.0f, 0.0f, width, height);
    const auto darkness = juce::Colours::transparentBlack;

    // the wallpaper, in lamplight that's strongest in the middle, by the beam
    juce::ColourGradient wall (rgb (lit ? 0x8e3a2a : 0x3a1016), 0.0f, 0.0f, rgb (lit ? 0x8a3526 : 0x33100f), 0.0f, height, false);
    wall.addColour (0.5, rgb (lit ? 0xa8452f : 0x541a21));
    g.setGradientFill (wall);
    g.fillRect (all);
    const Damask damask;
    const auto lower = juce::AffineTransform::translation (0.7f, 0.9f);
    g.setColour (juce::Colours::black.withAlpha (lit ? 0.12f : 0.16f));
    g.fillPath (damask.flames, lower);
    g.fillPath (damask.scrolls, lower);
    g.setColour (lit ? rgb (0xffc773, 0.45f) : rgb (0xffc88e, 0.07f));
    g.fillPath (damask.flames);
    g.fillPath (damask.scrolls);
    g.setColour (lit ? rgb (0x8a3324, 0.55f) : rgb (0x2a0a0e, 0.18f));
    g.fillPath (damask.veins);
    if (! lit)
    {
        const Pt lamp (0.5f * width, beamAt);
        g.setGradientFill (juce::ColourGradient (rgb (0xffcf8a, 0.3f), lamp, rgb (0xffcf8a, 0.0f), lamp.translated (0.62f * width, 0.0f), true));
        g.fillRect (all);
    }

    // the big clock, printed faintly on it
    const auto print = lit ? 0.94f : 0.36f;
    g.setColour (lit ? rgb (0x5a1c18, 0.55f) : rgb (0x2a0a0e, 0.36f));
    disc (g, dialAt, 1.06f * dialSize);
    g.setColour (rgb (0xd6a54e, print));
    ring (g, dialAt, 1.06f * dialSize, 2.6f);
    ring (g, dialAt, 0.72f * dialSize, 1.0f);
    for (int minute = 0; minute < 60; ++minute)
    {
        const auto angle = juce::MathConstants<float>::twoPi * (float) minute / 60.0f;
        const bool isHour = minute % 5 == 0;
        g.drawLine ({ dialAt.getPointOnCircumference ((isHour ? 0.985f : 1.0f) * dialSize, angle), dialAt.getPointOnCircumference (1.03f * dialSize, angle) }, isHour ? 1.5f : 0.8f);
    }
    g.setFont (style().font (0.215f * dialSize));
    g.setColour (rgb (0xe9c27a, print));
    static constexpr const char* hours[] { "XII", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX", "X", "XI" };
    for (int hour = 0; hour < 12; ++hour)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::translation (dialAt.x, dialAt.y - 0.86f * dialSize).rotated (juce::MathConstants<float>::twoPi * (float) hour / 12.0f, dialAt.x, dialAt.y));
        g.drawText (hours[hour], Rect (50.0f, 24.0f).withCentre ({}), juce::Justification::centred, false);
    }

    // the beam
    const Rect beam (-4.0f, beamAt - 0.5f * beamThick, width + 8.0f, beamThick);
    if (! lit)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.42f), 0.0f, beam.getBottom(), darkness, 0.0f, beam.getBottom() + 15.0f, false));
        g.fillRect (beam.withY (beam.getBottom()).withHeight (15.0f));
    }
    juce::ColourGradient brass (rgb (lit ? 0xc98d3c : 0x8a5a20), 0.0f, beam.getY(), rgb (lit ? 0xb9782c : 0x5d3712), 0.0f, beam.getBottom(), false);
    brass.addColour (0.10, rgb (lit ? 0xf3cf80 : 0xb9822f));
    brass.addColour (0.24, rgb (lit ? 0xfffbe2 : 0xffedbb));
    brass.addColour (0.40, rgb (lit ? 0xffdf92 : 0xdcab50));
    brass.addColour (0.72, rgb (lit ? 0xefae4e : 0xa06c28));
    brass.addColour (0.90, rgb (lit ? 0xffd27c : 0x7d4d1a));
    g.setGradientFill (brass);
    g.fillRect (beam);
    if (! lit) // darker away from the lamp
    {
        juce::ColourGradient dusk (rgb (0x2b1002, 0.55f), 0.0f, 0.0f, rgb (0x2b1002, 0.55f), width, 0.0f, false);
        dusk.addColour (0.3, rgb (0x2b1002, 0.0f));
        dusk.addColour (0.7, rgb (0x2b1002, 0.0f));
        g.setGradientFill (dusk);
        g.fillRect (beam);
    }
    for (int i = 0; i < clocks; ++i)
    {
        const Pt at (hangsAt (i), beamAt);
        g.setColour (rgb (0x3f240a, 0.55f));
        disc (g, at.translated (0.0f, 0.8f), 5.0f);
        g.setGradientFill (juce::ColourGradient (rgb (0xffe3a0), at.translated (-1.5f, -2.5f), rgb (0x8a5a20), at.translated (2.5f, 4.0f), true));
        disc (g, at, 4.4f);
        g.setColour (rgb (0x3f240a));
        disc (g, at, 2.6f);
    }

    if (! lit) // and the corners in the dark
    {
        const Pt middle (0.5f * width, 0.45f * height);
        juce::ColourGradient corners (darkness, middle, rgb (0x140406, 0.62f), middle.translated (0.62f * width, 0.0f), true);
        corners.addColour (0.55, darkness);
        g.setGradientFill (corners);
        g.fillRect (all);
    }
}

//==============================================================================
/** The pendulums' bobs: polished lenses of brass with a ring turned into them, from dark to white-hot. One set for all panels. */
class Bobs
{
public:
    static constexpr float room = 1.6f; // how far the glow reaches, in radii

    /** glow: 0 to 1. scale: how many points of the screen there are to one of the picture. */
    const juce::Image& at (float glow, float scale)
    {
        const auto size = juce::jlimit (1, 4, (int) std::ceil (scale - 0.05f)), step = stepAt (glow);
        auto& picture = pictures[(size_t) ((size - 1) * steps + step)];
        if (picture.isNull())
            picture = paint ((float) step / (steps - 1), juce::roundToInt (bobOf (0) * (float) size), room);
        return picture;
    }

    /** The same as plain numbers, for the ghosts: red, green and blue, 0 to 255, and a 1. `grid` of them across and down, edge to edge. */
    using Colour = std::array<float, 4>;
    static constexpr int grid = 48;
    const Colour* coloursAt (float glow)
    {
        auto& c = colours[(size_t) stepAt (glow)];
        if (c.empty())
        {
            const auto picture = paint ((float) stepAt (glow) / (steps - 1), grid / 2, 1.0f);
            const juce::Image::BitmapData pixels (picture, juce::Image::BitmapData::readOnly);
            for (int i = 0; i < grid * grid; ++i)
            {
                const auto p = pixels.getPixelColour (i % grid, i / grid);
                c.push_back ({ (float) p.getRed(), (float) p.getGreen(), (float) p.getBlue(), 1.0f });
            }
        }
        return c.data();
    }

private:
    static constexpr int steps = 28;
    static int stepAt (float glow) { return juce::jlimit (0, steps - 1, juce::roundToInt (glow * (float) (steps - 1))); }
    /** 1 on a line, and soon nothing beside it. (Not called near: that means something else on Windows.) */
    static float onLine (float away, float thick) { return std::exp (-juce::square (away / thick)); }

    static juce::Image paint (float glow, int radius, float margin)
    {
        juce::ColourGradient metal, hot; // the first from its brightest spot outwards, the second from white-hot to dull
        for (const auto& [place, colour] : { std::pair { 0.0, 0xfff0c2 }, { 0.35, 0xdba94c }, { 0.85, 0x80511c }, { 1.0, 0x5b3710 } })
            metal.addColour (place, rgb ((juce::uint32) colour));
        for (const auto& [place, colour] : { std::pair { 0.0, 0xfffdf2 }, { 0.26, 0xfff3c4 }, { 0.50, 0xffd77c }, { 0.74, 0xffae40 }, { 1.0, 0xd9701c } })
            hot.addColour (place, rgb ((juce::uint32) colour));

        const auto size = 2 * (int) std::ceil (margin * (float) radius);
        juce::Image image (juce::Image::ARGB, size, size, true);
        juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
        for (int i = 0; i < size * size; ++i)
        {
            const auto x = ((float) (i % size) + 0.5f - 0.5f * (float) size) / (float) radius, y = ((float) (i / size) + 0.5f - 0.5f * (float) size) / (float) radius;
            const auto r = std::hypot (x, y);
            if (r >= margin)
                continue;
            const auto below = juce::jmax (0.0f, 0.707f * (x + y)); // towards the lower right: the light comes from the upper left

            auto c = metal.getColourAtPosition (juce::jmin (1.0f, 0.95f * std::hypot (x + 0.27f, y + 0.33f)));
            c = c.interpolatedWith (rgb (0xf6bd68), 0.55f * below * below * juce::jlimit (0.0f, 1.0f, (r - 0.78f) / 0.12f));
            c = c.interpolatedWith (rgb (0x4c2c0c), 0.70f * onLine (r - 0.68f, 0.035f)); // the ring, and its bright edge
            c = c.interpolatedWith (rgb (0xffe9b0), 0.60f * onLine (r - 0.745f, 0.03f) * below);
            c = c.interpolatedWith (juce::Colours::white, 0.75f * onLine (std::hypot (x + 0.33f, y + 0.40f), 0.134f));

            const auto coolness = 0.66f * r * r + 0.78f * (1.0f - glow) * (1.0f - 0.35f * glow) + 0.07f * onLine (r - 0.68f, 0.04f);
            c = c.interpolatedWith (hot.getColourAtPosition (juce::jmin (1.0f, coolness)), juce::jmin (1.0f, 1.25f * glow));

            const auto inside = juce::jlimit (0.0f, 1.0f, (1.0f - r) * (float) radius + 0.5f);
            const auto away = juce::jlimit (0.0f, 1.0f, (room - r) / (room - 1.0f));
            pixels.setPixelColour (i % size, i / size, rgb (0xffd27a).interpolatedWith (c, inside).withAlpha (inside + (1.0f - inside) * 0.72f * glow * away * away * away));
        }
        return image;
    }

    std::array<juce::Image, 4 * (size_t) steps> pictures; // drawn when they're first needed: one to four points of the screen to one of the picture
    std::array<std::vector<Colour>, (size_t) steps> colours;
};

//==============================================================================
/** Works out everything soft, point by point: the pendulums' shadows, the light of the glowing ones, which brings out the gold in the
    wallpaper, and the ghosts of those that swing too fast to be seen. One for all panels: they're drawn one after the other. */
class SoftLight
{
public:
    using Layer = std::vector<float>; // a number for every unit of the picture
    Layer shade = Layer (points), light = Layer (points), bloom = Layer (points);

    /** Starts a new picture. fineness: how many points there are to a unit, 2 on a sharp screen, else 1. */
    void clear (int newFineness)
    {
        for (auto* layer : { &shade, &light, &bloom })
            std::fill (layer->begin(), layer->end(), 0.0f);
        touched.fill (false);
        if (std::exchange (haunted, false))
            std::fill (ghosts.begin(), ghosts.end(), Bobs::Colour {});
        fine = newFineness;
    }

    /** A soft round spot. */
    void spot (Layer& layer, Pt at, float reach, float strength)
    {
        for (int y = juce::jmax (0, (int) (at.y - reach)); y < juce::jmin (rows, (int) (at.y + reach) + 1); ++y)
        {
            const auto dy = juce::square ((float) y + 0.5f - at.y), half = std::sqrt (juce::jmax (0.0f, reach * reach - dy)), scale = 1.0f / (reach * reach);
            auto* row = layer.data() + y * columns;
            touched[(size_t) y] = true;
            for (int x = juce::jmax (0, (int) (at.x - half)), end = juce::jmin (columns, (int) (at.x + half)); x < end; ++x)
            {
                const auto q = 1.0f - (juce::square ((float) x + 0.5f - at.x) + dy) * scale;
                row[x] += strength * q * q * q;
            }
        }
    }

    /** A soft line downwards that comes up out of nothing at its top. */
    void streak (Layer& layer, Pt from, Pt to, float half, float strength)
    {
        const auto slope = (to.x - from.x) / (to.y - from.y);
        for (int y = juce::jmax (0, (int) from.y); y < juce::jmin (rows, (int) to.y); ++y)
        {
            const auto below = (float) y + 0.5f - from.y, middle = from.x + below * slope, here = strength * juce::jmin (1.0f, below / 14.0f);
            auto* row = layer.data() + y * columns;
            touched[(size_t) y] = true;
            for (int x = juce::jmax (0, (int) (middle - half)); x < juce::jmin (columns, (int) (middle + half) + 1); ++x)
            {
                const auto q = juce::jmax (0.0f, 1.0f - juce::square (((float) x + 0.5f - middle) / half));
                row[x] += here * q * q;
            }
        }
    }

    /** The whole face of the big clock. */
    void dial (Layer& layer, float strength)
    {
        const auto reach = 1.12f * dialSize;
        for (int y = (int) (dialAt.y - reach); y < juce::jmin (rows, (int) (dialAt.y + reach) + 1); ++y)
        {
            touched[(size_t) y] = true;
            for (int x = (int) (dialAt.x - reach); x <= (int) (dialAt.x + reach); ++x)
                layer[(size_t) (y * columns + x)] += strength * juce::jlimit (0.0f, 1.0f, 6.0f * (1.0f - (juce::square ((float) x + 0.5f - dialAt.x) + juce::square ((float) y + 0.5f - dialAt.y)) / (reach * reach)));
        }
    }

    /** A pendulum that one can see through. */
    void ghost (Pt from, Pt at, float r, float glow, float alpha)
    {
        haunted = true;
        ghosts.resize (points * (size_t) (fine * fine));
        const auto scale = (float) fine;
        from *= scale;
        at *= scale;
        r *= scale;
        const auto wide = columns * fine, down = rows * fine;
        const auto lay = [all = ghosts.data(), wide, alpha] (int x, int y, const Bobs::Colour& colour, float covered)
        {
            auto& under = all[y * wide + x];
            const auto share = alpha * covered;
            for (size_t i = 0; i < 4; ++i)
                under[i] += (colour[i] - under[i]) * share;
        };

        const Bobs::Colour rod { 214.0f, 163.0f, 78.0f, 1.0f };
        const auto slope = (at.x - from.x) / (at.y - from.y), upright = 1.0f / std::sqrt (1.0f + slope * slope), half = 0.9f * scale + 0.5f;
        for (int y = (int) from.y; y < juce::jmin (down, (int) at.y); ++y)
        {
            const auto middle = from.x + ((float) y + 0.5f - from.y) * slope;
            for (int x = juce::jmax (0, (int) (middle - half)); x < juce::jmin (wide, (int) (middle + half) + 1); ++x)
                lay (x, y, rod, juce::jlimit (0.0f, 1.0f, half - std::abs ((float) x + 0.5f - middle) * upright));
        }

        const auto* colours = bobs->coloursAt (glow);
        const auto edge = r + 0.5f;
        const auto cellAt = [r] (float away) { return juce::jlimit (0, Bobs::grid - 1, (int) ((0.5f + 0.485f * away / r) * (float) Bobs::grid)); };
        for (int y = juce::jmax (0, (int) (at.y - edge)); y < juce::jmin (down, (int) (at.y + edge) + 1); ++y)
        {
            const auto dy = (float) y + 0.5f - at.y, across = std::sqrt (juce::jmax (0.0f, edge * edge - dy * dy));
            const auto* row = colours + cellAt (dy) * Bobs::grid;
            for (int x = juce::jmax (0, (int) (at.x - across)); x < juce::jmin (wide, (int) (at.x + across) + 1); ++x)
            {
                const auto dx = (float) x + 0.5f - at.x;
                lay (x, y, row[cellAt (dx)], juce::jlimit (0.0f, 1.0f, edge - std::sqrt (dx * dx + dy * dy)));
            }
        }
    }

    /** Writes the shadows and the light, as a picture to lay over the room: first the shadow, over it the room as it looks in this
        light, and over that the glow in the air. (The layers are used up by it.) */
    void writeWall (juce::Image& image)
    {
        auto& room = litRoom[(size_t) fine - 1];
        if (room.red.empty())
            room = LitRoom (fine);
        for (size_t i = 0; i < points; ++i)
        {
            const auto lit = 1.25f * light[i] / (1.0f + 1.25f * light[i]), shadow = juce::jmin (0.55f, shade[i]) * (1.0f - 0.8f * lit) * (1.0f - lit);
            const auto glow = juce::jmin (1.0f, bloom[i] / (1.0f + 0.55f * bloom[i]));
            shade[i] = (lit + shadow) * (1.0f - glow) + glow; // how much is hidden of what's behind it all
            light[i] = lit * (1.0f - glow);
            bloom[i] = glow;
        }
        const auto pixels = open (image);
        const auto wide = columns * fine; // (kept here, and not looked up for every point)
        std::array<float, 2 * (size_t) columns> hidden, lit, glow;
        for (int y = 0; y < rows * fine; ++y)
        {
            auto* to = pixels->getLinePointer (y);
            const auto row = y / fine, next = juce::jlimit (0, rows - 1, fine == 1 ? row : y % 2 == 0 ? row - 1 : row + 1);
            if (! touched[(size_t) row] && ! touched[(size_t) next])
            {
                std::fill_n (to, 4 * wide, (juce::uint8) 0);
                continue;
            }
            stretch (shade, row, next, hidden.data());
            stretch (light, row, next, lit.data());
            stretch (bloom, row, next, glow.data());
            const auto at = y * wide;
            const auto *red = room.red.data() + at, *green = room.green.data() + at, *blue = room.blue.data() + at;
            for (int x = 0; x < wide; ++x)
            {
                const auto l = lit[(size_t) x], h = glow[(size_t) x];
                put (to + 4 * x, 255.0f * hidden[(size_t) x], (float) red[x] * l + 255.0f * h, (float) green[x] * l + (160.0f + 85.0f * h) * h, (float) blue[x] * l + (70.0f + 130.0f * h) * h);
            }
        }
    }

    /** Writes the ghosts, if there are any. */
    bool writeGhosts (juce::Image& image)
    {
        if (haunted)
        {
            const auto pixels = open (image);
            const auto wide = columns * fine;
            for (int y = 0; y < rows * fine; ++y)
            {
                const auto* from = ghosts.data() + y * wide;
                auto* to = pixels->getLinePointer (y);
                for (int x = 0; x < wide; ++x)
                    put (to + 4 * x, 255.0f * from[x][3], from[x][0], from[x][1], from[x][2]);
            }
        }
        return haunted;
    }

private:
    static constexpr int columns = livingSceneWidth, rows = sceneHeight;
    static constexpr size_t points = (size_t) (columns * rows);

    /** The room in the light of the clocks, 0 to 255. */
    struct LitRoom
    {
        LitRoom() = default;
        explicit LitRoom (int scale)
        {
            juce::Image image (juce::Image::ARGB, columns * scale, rows * scale, true);
            {
                juce::Graphics g (image);
                g.addTransform (juce::AffineTransform::scale ((float) scale));
                drawRoom (g, true);
            }
            const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readOnly);
            for (int i = 0; i < image.getWidth() * image.getHeight(); ++i)
            {
                const auto p = pixels.getPixelColour (i % image.getWidth(), i / image.getWidth());
                red.push_back (p.getRed());
                green.push_back (p.getGreen());
                blue.push_back (p.getBlue());
            }
        }
        std::vector<juce::uint8> red, green, blue;
    };

    std::unique_ptr<juce::Image::BitmapData> open (juce::Image& image) const
    {
        if (image.getWidth() != columns * fine)
            image = juce::Image (juce::Image::ARGB, columns * fine, rows * fine, true);
        return std::make_unique<juce::Image::BitmapData> (image, juce::Image::BitmapData::writeOnly);
    }
    static void put (juce::uint8* to, float a, float r, float g, float b)
    {
        to[juce::PixelARGB::indexA] = (juce::uint8) a;
        to[juce::PixelARGB::indexR] = (juce::uint8) juce::jmin (a, r);
        to[juce::PixelARGB::indexG] = (juce::uint8) juce::jmin (a, g);
        to[juce::PixelARGB::indexB] = (juce::uint8) juce::jmin (a, b);
    }

    /** One line of a layer, as fine as the picture. */
    void stretch (const Layer& layer, int row, int next, float* to) const
    {
        const auto *a = layer.data() + row * columns, *b = layer.data() + next * columns;
        if (fine == 1)
        {
            std::copy_n (a, columns, to);
            return;
        }
        std::array<float, (size_t) columns + 2> line;
        for (size_t x = 0; x < (size_t) columns; ++x)
            line[x + 1] = 0.75f * a[x] + 0.25f * b[x];
        line.front() = line[1];
        line.back() = line[(size_t) columns];
        for (size_t x = 0; x < (size_t) columns; ++x)
        {
            to[2 * x] = 0.75f * line[x + 1] + 0.25f * line[x];
            to[2 * x + 1] = 0.75f * line[x + 1] + 0.25f * line[x + 2];
        }
    }

    int fine = 1;
    std::array<bool, (size_t) rows> touched {}; // which lines have anything on them
    std::vector<Bobs::Colour> ghosts;           // the last number: how much they hide of what's behind them
    bool haunted = false;
    std::array<LitRoom, 2> litRoom;
    juce::SharedResourcePointer<Bobs> bobs;
};

//==============================================================================
/** Twelve pendulums hanging from one beam, long ones for low notes on the left, short ones for high notes on the right. Each lights up
    when it lets its slice of the sound through, and shines on the wall behind it. The hands of the big clock stop when time does. */
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), sceneHeight)
    {
        constexpr float s = dialSize;
        minuteHand.startNewSubPath (-1.7f, 0.16f * s);
        minuteHand.lineTo (-1.0f, -0.60f * s);
        minuteHand.lineTo (0.0f, -0.70f * s);
        minuteHand.lineTo (1.0f, -0.60f * s);
        minuteHand.lineTo (1.7f, 0.16f * s);
        minuteHand.closeSubPath();
        hourHand.startNewSubPath (-2.4f, 0.12f * s);
        hourHand.lineTo (-1.8f, -0.28f * s);
        hourHand.cubicTo (-6.0f, -0.36f * s, -4.0f, -0.42f * s, 0.0f, -0.50f * s);
        hourHand.cubicTo (4.0f, -0.42f * s, 6.0f, -0.36f * s, 1.8f, -0.28f * s);
        hourHand.lineTo (2.4f, 0.12f * s);
        hourHand.closeSubPath();
        for (auto* hand : { &minuteHand, &hourHand })
            hand->addEllipse (Rect (9.0f, 9.0f).withCentre ({}));
    }

    void move (const Moment& now) override
    {
        const auto t = juce::jmax (0.001f, (float) now.seconds);
        const auto shareIn = [t] (float seconds) { return 1.0f - std::exp (-t / seconds); };
        const auto hz = (float) P::speedHz (now.knob (P::speed)), meet = (float) P::meetSeconds (now.knob (P::meet)), depth = now.knob (P::depth);
        const auto strike = P::strikeOf (now.knob (P::strike));
        const auto gateAt = [depth, strike] (float turn) { return 1.0f - depth + depth * (float) P::gateAt (original::twoPi * wrapped (turn), strike); };

        // switched off, everything comes to rest within half a second, always in the same place
        awake = juce::jlimit (0.0f, 1.0f, awake + (now.on ? t / 0.2f : -t / 0.45f));
        lively = awake * awake * (3.0f - 2.0f * awake);
        frozen = now.light (P::stillness);
        if (now.on)
            handAt = std::fmod (handAt + 0.55f * t * (1.0f - frozen), 12.0f * juce::MathConstants<float>::twoPi); // twelve hours

        // a quiet guitar lights them too: like an eye, it gets used to the dark
        auto loudest = 0.0f;
        for (int i = 0; i < clocks; ++i)
            loudest = juce::jmax (loudest, loudnessOf (now, i));
        usual += (loudest - usual) * shareIn (loudest > usual ? 0.25f : 6.0f);
        const auto eye = juce::jlimit (1.0f, 2.2f, 0.75f / juce::jmax (0.01f, usual));

        const bool isNew = ! now.on || ! wasOn || now.isTwin != wasTwin; // then it has ticked before, but not just now
        wasOn = now.on;
        wasTwin = now.isTwin;
        for (int i = 0; i < clocks; ++i)
        {
            auto& c = pendulums[(size_t) i];
            // It swings by itself, as fast as its knobs say, and keeps to where the sound is. (That's told in steps, once a block.)
            const auto own = hz + (float) i / meet, before = c.turn;
            c.turn += (own + c.drift) * t;
            if (now.on)
            {
                const auto apart = now.light (P::swing + i) - c.turn, off = apart - std::round (apart);
                const bool jumped = std::abs (off) > 0.12f;
                c.turn += off * (jumped ? 0.8f : 0.3f);
                c.drift = jumped ? 0.0f : juce::jlimit (-4.0f, 4.0f, c.drift + 0.06f * off / t);
            }
            const auto turned = c.turn - before;
            c.turn = wrapped (c.turn);
            c.swing = 0.3f * (0.3f + 0.7f * depth) * (0.75f + 0.5f * across (i)) * lively;
            c.fast = juce::jlimit (0.0f, 1.0f, (own - 7.0f) / 7.0f) * lively;

            // the gate, at its widest since the last picture: a strike between two of them counts too
            auto widest = now.light (P::open + i), usually = 0.0f;
            constexpr int looks = 5;
            for (int k = 0; k < looks; ++k)
            {
                const auto gate = gateAt (c.turn - turned * (float) k / (float) looks);
                widest = juce::jmax (widest, gate);
                usually += gate / (float) looks;
            }
            const auto loud = eye * loudnessOf (now, i), heard = glowOf (loud * (widest + (usually - widest) * c.fast));
            c.glow += (heard - c.glow) * shareIn (heard > c.glow ? 0.012f : 0.058f);
            for (int k = 0; k < numGhosts; ++k)
                c.ghosts[(size_t) k] += (glowOf (loud * gateAt (ghostAt (c, k))) - c.ghosts[(size_t) k]) * shareIn (0.05f);

            c.flash *= std::exp (-5.0f * t);
            const auto ticks = (int) now.light (P::ticks + i);
            if (std::exchange (c.ticks, ticks) != ticks && ! isNew)
                c.flash = 1.0f;
        }
        isStale = true;
    }

private:
    static constexpr int numGhosts = 7; // as on a photograph with many exposures
    struct Pendulum
    {
        float turn = 0.0f, drift = 0.0f; // how far round its swing is, 0 to 1 (0 at the tick), and how much faster it goes than its knobs say
        float swing = 0.0f;              // how far to the side it goes, in radians
        float fast = 0.0f;               // 0 to 1, too fast to be seen: then it's only its ghosts
        float glow = 0.0f, flash = 0.0f; // 0 to 1; the second jumps to 1 at the tick and dies away
        std::array<float, (size_t) numGhosts> ghosts {}; // how they glow
        int ticks = 0;
    };

    static float wrapped (float turn) { return turn - std::floor (turn); }
    static float loudnessOf (const Moment& now, int i) { return std::sqrt (9.0f * now.light (P::loud + i)); }
    static float glowOf (float loudness) { return 1.0f - std::exp (-1.6f * std::pow (loudness, 1.2f)); } // very loud ones still differ from loud ones
    static float ghostAt (const Pendulum& c, int ghost) { return wrapped (c.turn + (float) ghost / (float) numGhosts); }
    static Pt placeOf (int i, const Pendulum& c, float turn, float further = 0.0f)
    {
        const auto lean = c.swing * std::sin (juce::MathConstants<float>::twoPi * turn);
        return Pt (hangsAt (i), beamAt).getPointOnCircumference (lengthOf (i) + further, juce::MathConstants<float>::pi - lean);
    }

    void paintSoftLight()
    {
        auto& s = *soft;
        s.clear (fineness);
        for (int i = 0; i < clocks; ++i)
        {
            const auto& c = pendulums[(size_t) i];
            const auto r = bobOf (i), solid = 1.0f - c.fast;
            const Pt from (hangsAt (i), beamAt), at = placeOf (i, c, c.turn);
            if (solid > 0.01f)
            {
                s.streak (s.shade, from.translated (5.5f, 8.0f), at.translated (7.0f, 6.0f), 3.6f, 0.30f * solid);
                s.spot (s.shade, at.translated (7.0f, 7.0f), 1.65f * r, 0.62f * solid);
            }
            if (solid * c.glow > 0.01f)
            {
                s.spot (s.light, at, r * (4.0f + 4.0f * c.glow), 1.15f * solid * c.glow);
                s.spot (s.bloom, at, r * (1.7f + 1.2f * c.glow), 0.95f * solid * c.glow);
                s.spot (s.bloom, at, r * (2.6f + 3.2f * c.glow), 0.36f * solid * c.glow);
            }
            for (int k = 0; k < numGhosts && c.fast > 0.01f; ++k)
            {
                const auto glow = c.ghosts[(size_t) k];
                const auto there = placeOf (i, c, ghostAt (c, k));
                s.ghost (from, there, r, glow, c.fast * (0.24f + 0.5f * glow));
                s.spot (s.light, there, r * (4.0f + 3.2f * glow), 0.5f * c.fast * glow);
                s.spot (s.bloom, there, r * (1.7f + 1.4f * glow), 0.5f * c.fast * glow);
            }
        }
        if (frozen > 0.01f) // while time stands still the big clock shines
            s.dial (s.light, 0.7f * frozen);
        s.writeWall (wall);
        isHaunted = s.writeGhosts (air);
    }

    void drawBehind (juce::Graphics& g) override { drawRoom (g, false); }

    void drawMoving (juce::Graphics& g) override
    {
        const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        if (const auto wanted = scale > 1.4f ? 2 : 1; std::exchange (fineness, wanted) != wanted || isStale)
            paintSoftLight();
        isStale = false;
        const auto lay = [&] (const juce::Image& picture)
        {
            static constexpr int above = 48; // nothing shines that far up, and it takes time to draw nothing, too
            g.setOpacity (1.0f);
            g.drawImageTransformed (picture.getClippedImage (picture.getBounds().withTrimmedTop (above * fineness)), juce::AffineTransform::scale (1.0f / (float) fineness).translated (0.0f, (float) above));
        };
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        lay (wall);
        g.setColour (rgb (0xd6a54e).interpolatedWith (rgb (0xfff3d6), frozen).withAlpha (0.5f + 0.45f * frozen));
        const auto point = [&] (const juce::Path& hand, float angle, float rest)
        {
            const auto turns = (angle - rest) / juce::MathConstants<float>::twoPi;
            g.fillPath (hand, juce::AffineTransform::rotation (rest + juce::MathConstants<float>::twoPi * (turns - std::round (turns)) * lively).translated (dialAt));
        };
        point (minuteHand, handAt, juce::degreesToRadians (60.0f)); // at rest it's ten past ten, as in a clock shop's window
        point (hourHand, handAt / 12.0f + 4.1f, juce::degreesToRadians (305.0f));
        if (isHaunted)
            lay (air);

        for (int i = clocks; --i >= 0;)
        {
            const auto& c = pendulums[(size_t) i];
            const auto r = bobOf (i), solid = 1.0f - c.fast;
            if (solid < 0.01f)
                continue;
            const Pt from (hangsAt (i), beamAt), at = placeOf (i, c, c.turn), end = placeOf (i, c, c.turn, r + 4.5f);
            const Pt left (-0.4f, 0.0f);
            g.setColour (rgb (0xa9762f, solid));
            g.drawLine ({ from, end }, 2.3f);
            disc (g, end, 1.9f);
            g.setColour (rgb (0xffe3a0, solid * (0.75f + 0.25f * c.glow)));
            g.drawLine ({ from + left, end + left }, 0.9f);
            disc (g, end.translated (-0.5f, -0.6f), 0.8f);

            const auto& bob = bobs->at (c.glow, scale);
            const auto half = Bobs::room * r;
            g.setOpacity (solid);
            g.drawImageTransformed (bob, juce::AffineTransform::scale (2.0f * half / (float) bob.getWidth()).translated (at.x - half, at.y - half));
            if (const auto alpha = solid * lively * c.flash * juce::jmin (0.8f, 0.12f + c.glow); alpha > 0.02f)
            {
                g.setColour (rgb (0xffe9b0, alpha));
                ring (g, at, r * (1.25f + 1.5f * (1.0f - c.flash)), 1.3f);
            }
        }
    }

    void drawInFront (juce::Graphics& g) override
    {
        for (int i = 0; i < clocks; ++i) // the pins that they hang from
        {
            const Pt at (hangsAt (i), beamAt);
            g.setGradientFill (juce::ColourGradient (rgb (0xfff3cd), at.translated (-0.8f, -1.0f), rgb (0x9a6a26), at.translated (1.6f, 2.0f), true));
            disc (g, at, 2.1f);
        }
        g.setFont (style().font (13.5f));
        g.setColour (rgb (0xfcefdb, 0.82f));
        const auto line = Rect (0.0f, height - 22.0f, width, 15.0f).reduced (14.0f, 0.0f);
        g.drawText ("low notes", line, juce::Justification::centredLeft);
        g.drawText ("high notes", line, juce::Justification::centredRight);
    }

    std::array<Pendulum, (size_t) clocks> pendulums {};
    float awake = 1.0f, lively = 1.0f;      // 0 to 1: the pedal is on; the second starts and ends softly
    float usual = 0.5f;                     // how loud the loudest slice usually is
    float frozen = 0.0f, handAt = 1.2f;     // 0 to 1: time stands still; the minute hand, in radians
    bool wasOn = false, wasTwin = false;
    juce::Path minuteHand, hourHand;

    juce::SharedResourcePointer<Bobs> bobs;
    juce::SharedResourcePointer<SoftLight> soft;
    juce::Image wall, air;                  // what it made of the last moment
    int fineness = 1;
    bool isStale = true, isHaunted = false;
};
} // namespace

std::unique_ptr<juce::Component> makeTwelveClocksFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::speed, P::meet, P::depth, P::strike, P::pull, P::knock, P::spread, P::mix, P::volume };
    l.fromMiddle = { P::strike };
    l.hold = P::stopTime;
    l.pose = 1.8;
    return std::make_unique<LivingFace> (p, slot, "twelveclocks", style(), std::move (l), std::make_unique<Scene>());
}

void drawTwelveClocksBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Stop time"); }
} // namespace pe
