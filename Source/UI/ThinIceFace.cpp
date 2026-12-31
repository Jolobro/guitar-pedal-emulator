#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/ThinIce.h"

#include <BinaryData.h>

namespace pe
{
namespace
{
using P = ThinIce;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;
using Pixel = juce::PixelARGB;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xfff1f8fa);
        l.enamelBottom = juce::Colour (0xffc9dde6);
        l.edge = juce::Colour (0xff93b3c1);
        l.ink = juce::Colour (0xff12303f);
        l.softInk = juce::Colour (0xff3c6072);
        l.key = juce::Colour (0xfff6fbfd);
        l.keyInk = juce::Colour (0xff12303f);
        l.knob = juce::Colour (0xff17394c);
        l.cap = juce::Colour (0xff26566f);
        l.pointer = juce::Colour (0xffffffff);
        l.track = juce::Colour (0xff96b6c4);
        l.arc = juce::Colour (0xffe8472d);
        l.nameInk = juce::Colour (0xfff3fafd);
        l.nameShade = juce::Colour (0xcc0b1e2d);
        l.typeface = "Futura";
        l.lettering = BinaryData::name_thinice_png;
        l.letteringSize = BinaryData::name_thinice_pngSize;
        return l;
    }();
    return s;
}

constexpr float twoPi = juce::MathConstants<float>::twoPi;
float between (float a, float b, float t) { return a + (b - a) * t; }
float limit (float v) { return juce::jlimit (0.0f, 1.0f, v); }

//==============================================================================
// The lake lies flat, seen from its near shore

constexpr float width = (float) livingSceneWidth, height = 282.0f, shore = 127.0f; // (shore: the far one, where the sky begins)

struct Spot
{
    Pt at;
    float size; // of things there: 1 at the picture's lower edge
};
/** x: to the side, z: away from you. A step away looks as long as three to the side. */
Spot onLake (float x, float z)
{
    const auto size = 1.0f / (1.0f + 3.4f * juce::jmax (-0.16f, z));
    return { { width * (0.5f + 0.86f * size * x), shore + (height - shore) * size }, size };
}

/** One line of a crack, on the lake. Where along it the crack gets there: 0 is when it starts, 1 when it has grown. */
struct Joint { float x, z, thick, when; };
using Lines = std::vector<std::vector<Joint>>;

/** A few jagged arms from one place, each with twigs. */
Lines makeCrack (juce::Random& r, float x, float z, float size)
{
    Lines lines;
    const std::function<void (Joint, float, float, bool)> grow = [&] (Joint at, float way, float steps, bool isArm)
    {
        std::vector<Joint> line { at };
        const auto start = at;
        const auto count = (int) std::ceil (steps);
        for (int i = 1; i <= count; ++i)
        {
            way += 1.1f * (r.nextFloat() - 0.5f);
            const auto length = 0.03f + 0.05f * r.nextFloat(), left = 1.0f - (float) i / (float) count;
            const auto dx = 1.6f * length * std::cos (way), dz = length * std::sin (way);
            for (int part = 1; part <= 3; ++part) // it never runs quite straight
            {
                const auto off = part < 3 ? 0.16f * (r.nextFloat() - 0.5f) : 0.0f, t = (float) part / 3.0f;
                line.push_back ({ at.x + dx * t - 1.6f * dz * off, at.z + dz * t + dx / 1.6f * off, start.thick * between (0.22f, 1.0f, left + (1.0f - t) / (float) count),
                                  between (start.when, 1.0f, juce::jmin (1.0f, ((float) i - 1.0f + t) / steps)) });
            }
            at = line.back();
            if (at.z < -0.12f)
                break;
            if (isArm && r.nextFloat() < 0.3f)
            {
                const auto side = r.nextBool() ? 1.0f : -1.0f, turn = 0.5f + 0.6f * r.nextFloat(), twig = 2.0f + 5.0f * r.nextFloat(); // (in this order with every compiler)
                grow ({ at.x, at.z, 0.55f * at.thick, at.when }, way + side * turn, twig, false);
            }
        }
        lines.push_back (std::move (line));
    };
    const auto from = twoPi * r.nextFloat();
    const auto arms = 2 + r.nextInt (2);
    for (int i = 0; i < arms; ++i)
        grow ({ x, z, 1.0f, 0.0f }, from + twoPi * (float) i / (float) arms + 0.6f * (r.nextFloat() - 0.5f), 5.0f + 10.0f * size, true);
    return lines;
}

//==============================================================================
/** Every pixel that a line with round ends touches: use (x, y, how much of it is covered, how far along the line that is). All in pixels. */
template <typename Use>
void eachPixelOf (Pt from, Pt to, float thickFrom, float thickTo, int columns, int rows, Use&& use)
{
    const auto d = to - from;
    const auto along = 1.0f / juce::jmax (1.0e-6f, d.x * d.x + d.y * d.y), edge = 0.5f * juce::jmax (thickFrom, thickTo) + 1.0f;
    const auto left = juce::jmax (0, (int) std::floor (juce::jmin (from.x, to.x) - edge)), right = juce::jmin (columns - 1, (int) std::ceil (juce::jmax (from.x, to.x) + edge));
    const auto top = juce::jmax (0, (int) std::floor (juce::jmin (from.y, to.y) - edge)), bottom = juce::jmin (rows - 1, (int) std::ceil (juce::jmax (from.y, to.y) + edge));
    for (int y = top; y <= bottom; ++y)
        for (int x = left; x <= right; ++x)
        {
            const Pt here ((float) x + 0.5f - from.x, (float) y + 0.5f - from.y);
            const auto t = limit ((here.x * d.x + here.y * d.y) * along);
            if (const auto cover = 0.5f * between (thickFrom, thickTo, t) + 0.5f - std::hypot (here.x - t * d.x, here.y - t * d.y); cover > 0.002f)
                use (x, y, juce::jmin (1.0f, cover), t);
        }
}

/** One pixel of something that shines, and where it goes. */
struct Lit { int at; Pixel light; };

/** A crack as the pixels it lights up, in the order in which it grows. */
struct Glint
{
    std::vector<Lit> pixels;
    std::array<int, 257> until {}; // how many of them are there after so many 256ths of its growth
};

/** Turns cracks into pixels: a bright line, and under it a pale wall that goes down into the ice. */
class Glazier
{
public:
    Glazier (int columns, int rows, float pixelsPerPoint) : w (columns), h (rows), scale (pixelsPerPoint), line ((size_t) (w * h)), wall ((size_t) (w * h)) {}

    Glint make (const Lines& lines, float thickness)
    {
        for (const auto& l : lines)
            for (size_t i = 1; i < l.size(); ++i)
                draw (l[i - 1], l[i], thickness);

        // in the order in which they appear
        Glint g;
        const auto each = [&] (auto&& use)
        {
            for (int y = firstRow; y <= lastRow; ++y)
                for (int x = firstColumn; x <= lastColumn; ++x)
                {
                    const auto i = (size_t) (y * w + x);
                    if (wall[i].cover > 0 && line[i].cover < 255)
                        use (i, wall[i].when, false);
                    if (line[i].cover > 0)
                        use (i, line[i].when, true);
                }
        };
        std::array<int, 257> next {};
        each ([&] (size_t, juce::uint8 when, bool) { ++next[(size_t) when + 1]; });
        for (size_t i = 1; i < next.size(); ++i)
            next[i] += next[i - 1];
        std::copy (next.begin() + 1, next.end(), g.until.begin());
        g.pixels.resize ((size_t) next.back());
        each ([&] (size_t i, juce::uint8 when, bool isLine)
        {
            const auto part = [&] (float share) { return (juce::uint8) juce::roundToInt (share * (float) (isLine ? line[i].cover : wall[i].cover * (255 - line[i].cover) / 255)); };
            g.pixels[(size_t) next[(size_t) when]++] = { (int) i, isLine ? Pixel (part (1.0f), part (1.0f), part (1.0f), part (1.0f)) : Pixel (part (1.0f), part (0.68f), part (0.9f), part (1.0f)) };
        });
        for (int y = firstRow; y <= lastRow; ++y)
            for (auto* layer : { &line, &wall })
                std::fill_n (layer->begin() + y * w + firstColumn, lastColumn - firstColumn + 1, Mark());
        firstRow = h;
        firstColumn = w;
        lastRow = lastColumn = -1;
        return g;
    }

private:
    struct Mark { juce::uint8 cover = 0, when = 0; };

    void draw (const Joint& from, const Joint& to, float thickness)
    {
        const auto a = onLake (from.x, from.z), b = onLake (to.x, to.z);
        const auto p = (a.at - Pt (0.0f, shore)) * scale, q = (b.at - Pt (0.0f, shore)) * scale;
        const auto put = [&] (std::vector<Mark>& layer, int x, int y, float cover, float t)
        {
            auto& m = layer[(size_t) (y * w + x)];
            const auto when = (juce::uint8) juce::roundToInt (255.0f * between (from.when, to.when, t));
            m = { juce::jmax (m.cover, (juce::uint8) juce::roundToInt (255.0f * cover)), m.cover == 0 ? when : juce::jmin (m.when, when) };
            firstRow = juce::jmin (firstRow, y);
            lastRow = juce::jmax (lastRow, y);
            firstColumn = juce::jmin (firstColumn, x);
            lastColumn = juce::jmax (lastColumn, x);
        };
        eachPixelOf (p, q, juce::jmax (0.75f, thickness * from.thick * a.size) * scale, juce::jmax (0.75f, thickness * to.thick * b.size) * scale, w, h,
                     [&] (int x, int y, float cover, float t) { put (line, x, y, cover, t); });

        // the wall hangs from it
        if (std::abs (q.x - p.x) < 0.01f)
            return;
        const auto deep = 10.0f * scale * juce::jmax (a.size, b.size) * from.thick;
        for (int x = juce::jmax (0, juce::roundToInt (juce::jmin (p.x, q.x))); x < juce::jmin (w, juce::roundToInt (juce::jmax (p.x, q.x))); ++x)
        {
            const auto t = limit (((float) x + 0.5f - p.x) / (q.x - p.x)), top = between (p.y, q.y, t);
            for (int y = juce::jmax (0, (int) std::ceil (top - 0.5f)); y < juce::jmin (h, (int) (top + 0.95f * deep)); ++y)
                put (wall, x, y, 0.5f * juce::square (1.0f - limit (((float) y + 0.5f - top) / deep)), t);
        }
    }

    const int w, h;
    const float scale;
    std::vector<Mark> line, wall;
    int firstRow = h, lastRow = -1, firstColumn = w, lastColumn = -1;
};

//==============================================================================
// What stands still

const Pt hut (0.79f * width, shore + 6.0f), stovepipe = hut + Pt (8.6f, -38.0f);
const Rect hutArea (hut.x - 14.6f, hut.y - 20.6f, 29.2f, 20.6f);

void drawSky (juce::Graphics& g)
{
    juce::ColourGradient dusk (juce::Colour (0xff132b44), 0.0f, 0.0f, juce::Colour (0xfff6c3a2), 0.0f, shore, false);
    dusk.addColour (0.5, juce::Colour (0xff35587a));
    dusk.addColour (0.8, juce::Colour (0xffb98a98));
    g.setGradientFill (dusk);
    g.fillRect (Rect (0.0f, 0.0f, width, shore + 1.0f));

    juce::Random r (5);
    for (int i = 0; i < 64; ++i)
    {
        const Pt at { width * r.nextFloat(), 0.52f * shore * r.nextFloat() };
        const auto bright = 0.15f + 0.5f * r.nextFloat();
        if ((at.x < 176.0f && at.y < 58.0f) || (at.x > 540.0f && at.y < 30.0f)) // (the names go there)
            continue;
        g.setColour (juce::Colours::white.withAlpha (bright));
        const auto size = bright > 0.58f ? 1.5f : 1.0f;
        g.fillEllipse (Rect (size, size).withCentre (at));
    }
}

/** Two ranges of mountains with snow on them, and the woods at their feet. */
void drawLand (juce::Graphics& g)
{
    const auto range = [&g] (float tall, float length, float start, juce::Colour rock, juce::Colour snow, float haze)
    {
        const auto top = [=] (float x) { const auto u = x / length + start; return shore - tall * (0.42f + 0.34f * std::sin (u) + 0.2f * std::sin (2.3f * (u - start) + 2.0f * start) + 0.08f * std::sin (7.1f * (u - start) + start)); };
        const auto edge = [=] (float x) { return juce::jmin (shore, top (x) + tall * (0.1f + 0.09f * std::sin (x / 6.7f) + 0.06f * std::sin (x / 2.74f))); };
        static constexpr float step = 4.44f;
        juce::Path body, cap;
        body.startNewSubPath (0.0f, shore);
        cap.startNewSubPath (0.0f, top (0.0f));
        for (float x = 0.0f; x <= width + step; x += step)
        {
            body.lineTo (x, top (x));
            cap.lineTo (x, top (x));
        }
        body.lineTo (width + step, shore);
        body.closeSubPath();
        for (float x = width + step; x >= 0.0f; x -= step)
            cap.lineTo (x, edge (x));
        cap.closeSubPath();
        g.setColour (rock);
        g.fillPath (body);
        g.setColour (snow);
        g.fillPath (cap);
        const juce::Colour dusk (0xffc9a0a6);
        g.setGradientFill (juce::ColourGradient (dusk.withAlpha (0.0f), 0.0f, shore - 0.75f * tall, dusk.withAlpha (haze), 0.0f, shore, false));
        g.fillPath (body);
    };
    range (0.36f * shore, 141.0f, 0.6f, juce::Colour (0xff6f87a0), juce::Colour (0xffd9e6ee), 0.45f);
    range (0.2f * shore, 89.0f, 3.3f, juce::Colour (0xff3d5d77), juce::Colour (0xffa9c3d3), 0.08f);

    juce::Random r (8);
    juce::Path firs;
    for (float x = -3.0f; x < width + 6.0f; x += 3.6f + 4.4f * r.nextFloat())
    {
        const auto tall = 6.0f + 12.5f * r.nextFloat() * (0.55f + 0.45f * std::sin (x / 66.0f)), half = 2.1f + 0.1f * tall;
        firs.startNewSubPath (x, shore - tall);
        for (const float side : { 1.0f, -1.0f }) // down one side and up the other, in three tiers
            for (int tier = 0; tier < 3; ++tier)
            {
                const auto k = side > 0.0f ? tier : 2 - tier;
                const auto low = shore + 1.0f - tall * (0.62f - 0.31f * (float) k), wide = half * (0.5f + 0.25f * (float) k);
                if (side > 0.0f)
                {
                    firs.lineTo (x + wide, low);
                    if (k < 2)
                        firs.lineTo (x + 0.55f * wide, low - 0.04f * tall);
                }
                else
                {
                    if (k < 2)
                        firs.lineTo (x - 0.55f * wide, low - 0.04f * tall);
                    firs.lineTo (x - wide, low);
                }
            }
        firs.closeSubPath();
    }
    g.setColour (juce::Colour (0xff123247));
    g.fillPath (firs);
    g.fillRect (Rect (0.0f, shore - 1.5f, width, 3.0f));
}

void drawIce (juce::Graphics& g)
{
    juce::ColourGradient ice (juce::Colour (0xffd5e4ea), 0.0f, shore, juce::Colour (0xff0d2b3f), 0.0f, height, false);
    ice.addColour (0.08, juce::Colour (0xff94bccb));
    ice.addColour (0.32, juce::Colour (0xff3f7c98));
    ice.addColour (0.7, juce::Colour (0xff174660));
    g.setGradientFill (ice);
    g.fillRect (Rect (0.0f, shore + 1.0f, width, height - shore));

    {
        // the last of the sun
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (0, (int) shore + 1, (int) width, (int) (height - shore));
        g.addTransform (juce::AffineTransform::scale (1.0f, 0.34f, 0.0f, shore));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0x99ffc79e), 0.6f * width, shore, juce::Colour (0x00ffc79e), 1.02f * width, shore, true));
        g.fillRect (Rect (0.0f, shore, width, 3.0f * height));
    }

    // where the wind has polished it
    juce::Random r (21);
    for (int i = 0; i < 130; ++i)
    {
        const auto x = 3.0f * r.nextFloat() - 1.5f;
        const auto s = onLake (x, 1.6f * std::pow (r.nextFloat(), 0.6f));
        const auto length = (30.0f + 180.0f * r.nextFloat()) * s.size, thick = 0.75f + 1.5f * s.size * r.nextFloat();
        g.setColour (juce::Colours::white.withAlpha (0.05f + 0.1f * r.nextFloat()));
        g.fillEllipse (s.at.x, s.at.y, length, thick);
    }

    // cracks from other winters
    const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
    juce::Image image (juce::Image::ARGB, juce::roundToInt (width * scale), juce::roundToInt ((height - shore) * scale), true);
    Glazier glazier (image.getWidth(), image.getHeight(), scale);
    juce::Random dice (11);
    for (const auto& [x, z] : { std::pair { -0.75f, 0.25f }, { 0.7f, 0.5f }, { 0.1f, 1.1f } })
    {
        const auto glint = glazier.make (makeCrack (dice, x, z, 0.5f), 1.5f);
        juce::Image::BitmapData pixels (image, juce::Image::BitmapData::readWrite);
        for (const auto& lit : glint.pixels)
            reinterpret_cast<Pixel*> (pixels.getPixelPointer (lit.at % image.getWidth(), lit.at / image.getWidth()))->blend (lit.light);
    }
    g.setOpacity (0.28f);
    g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scale).translated (0.0f, shore));
    g.setOpacity (1.0f);
}

/** The fishing hut, with somebody in. */
void drawHut (juce::Graphics& g)
{
    const juce::Colour wood (0xff3a1d1c), dark (0xff241214), snow (0xfff2f7fa), warm (0xffffc97a);
    const auto at = [] (float x, float y) { return hut + Pt (x, y) * 0.86f; };
    const auto box = [&] (float x, float y, float across, float down) { return Rect (at (x, y), at (x + across, y + down)); };
    const auto shape = [&] (std::initializer_list<Pt> corners)
    {
        juce::Path p;
        p.startNewSubPath (at (corners.begin()->x, corners.begin()->y));
        for (const auto& c : corners)
            p.lineTo (at (c.x, c.y));
        p.closeSubPath();
        return p;
    };
    const auto glow = [&g, warm] (Pt middle, float across, float down, float strength)
    {
        juce::Graphics::ScopedSaveState save (g);
        g.addTransform (juce::AffineTransform::scale (1.0f, down / across, middle.x, middle.y));
        g.setGradientFill (juce::ColourGradient (warm.withAlpha (strength), middle, warm.withAlpha (0.0f), middle.translated (across, 0.0f), true));
        g.fillEllipse (Rect (2.0f * across, 2.0f * across).withCentre (middle));
    };

    glow (at (-5.0f, 6.0f), 34.0f, 9.0f, 0.75f); // what falls out of the window
    g.setColour (dark);
    g.fillRect (box (8.4f, -42.0f, 3.2f, 14.0f)); // the stovepipe
    g.fillRect (box (7.6f, -43.4f, 4.8f, 1.8f));
    g.setColour (wood);
    g.fillRect (box (-17.0f, -24.0f, 34.0f, 24.0f));
    g.fillPath (shape ({ { -17, -23 }, { 0, -34 }, { 17, -23 } }));
    g.setColour (dark.withAlpha (0.5f));
    for (float y = -28.0f; y < -1.0f; y += 4.0f) // the gaps between its logs
    {
        const auto half = juce::jmin (17.0f, (y + 34.0f) * 17.0f / 11.0f);
        g.fillRect (box (-half, y, 2.0f * half, 0.7f));
    }
    g.setColour (snow);
    g.fillPath (shape ({ { -22.5f, -21.5f }, { 0, -39 }, { 22.5f, -21.5f }, { 21, -20 }, { 18, -20.6f }, { 0, -34 }, { -18, -20.6f }, { -21, -20 } }));

    g.setColour (dark);
    g.fillRect (box (-12.0f, -18.0f, 11.5f, 11.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffeab0), at (-8.0f, -12.0f), juce::Colour (0xffffbf5e), at (-1.0f, -7.0f), true));
    g.fillRect (box (-11.0f, -17.0f, 9.5f, 9.0f));
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (box (-11.0f, -17.0f, 9.5f, 9.0f).getSmallestIntegerContainer());
        juce::Path somebody;
        somebody.addEllipse (Rect (2.7f, 3.0f).withCentre (at (-4.6f, -12.9f)));
        somebody.addRoundedRectangle (box (-7.0f, -11.1f, 4.9f, 3.1f), 1.3f);
        g.setColour (juce::Colour (0xff6b3820));
        g.fillPath (somebody);
    }
    g.setColour (dark);
    g.fillRect (box (-6.75f, -17.0f, 0.8f, 9.0f));
    g.fillRect (box (-11.0f, -13.2f, 9.5f, 0.8f));
    g.fillRect (box (3.4f, -16.6f, 9.2f, 16.6f));
    g.setColour (juce::Colour (0xff5c302c));
    g.fillRect (box (4.2f, -15.8f, 7.6f, 15.8f));
    g.setColour (snow);
    g.fillEllipse (Rect (1.3f, 1.3f).withCentre (at (10.4f, -8.0f)));
    for (const auto& [x, across, high] : { std::tuple { -18.0f, 13.0f, 3.4f }, { 12.0f, 9.0f, 2.8f }, { -7.0f, 11.0f, 1.6f } }) // blown against its walls
        g.fillEllipse (box (x, -0.5f * high, across, high));
    glow (at (-6.0f, -12.5f), 27.0f, 27.0f, 0.42f);
}

//==============================================================================
/** Frost on a window grows like this: a stem with branches, and those with branches of their own, always at 60 degrees. draw (from, to, thickness) */
template <typename Draw>
void growFrost (juce::Random& r, Pt at, float way, float length, float thick, int generation, Draw&& draw)
{
    const auto end = [] (Pt from, float direction, float reach) { return from.getPointOnCircumference (reach, direction + 0.5f * juce::MathConstants<float>::pi); };
    const auto bend = generation == 0 ? 0.05f * (r.nextFloat() - 0.5f) : 0.0f;
    auto side = 1.0f;
    for (auto gone = 0.0f; gone < length;)
    {
        const auto step = juce::jmin (length - gone + 0.1f, (generation == 0 ? 3.4f : 2.3f) * (0.6f + 0.8f * r.nextFloat()));
        const auto next = end (at, way, step);
        draw (at, next, thick * (1.0f - 0.6f * gone / length));
        at = next;
        way += bend;
        gone += step;
        const auto left = length - gone;
        if (generation == 0)
            for (const float to : { -1.0f, 1.0f })
                growFrost (r, at, way + to * juce::MathConstants<float>::pi / 3.0f, juce::jmin (0.42f * left, 0.16f * length + 5.0f) * (0.25f + 0.9f * r.nextFloat()), 0.72f * thick, 1, draw);
        else if (left > 0.8f)
        {
            draw (at, end (at, way + side * juce::MathConstants<float>::pi / 3.0f, juce::jmin (4.2f, 0.5f * left) * (0.5f + 0.7f * r.nextFloat())), 0.8f * thick);
            side = -side;
        }
    }
}

//==============================================================================
/** The lake at dusk. Every pick sends rings over the ice, the white high notes in front and the blue low notes behind; stones skip
    away towards the far shore, cracks shoot through it and heal, and frost creeps in when it's frozen.

    All that moves is light, worked out pixel by pixel on one sheet over the still picture: JUCE takes several milliseconds for each large picture
    that it has to draw half transparent, and here there'd be a dozen. */
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), (int) height) {}

    void move (const Moment& now) override
    {
        const auto seconds = (float) now.seconds;
        chirp = now.knob (P::chirp);
        frozen = now.light (P::ice);
        loud += (now.light (P::loudness) - loud) * 0.5f;
        frost = juce::jlimit (0.0f, 1.0f, frost + (frozen > 0.5f ? seconds / 0.9f : -seconds / 0.6f));
        awake = juce::jlimit (0.0f, 1.0f, awake + (now.on ? seconds : -seconds) / 0.4f); // switched off, the lake soon lies still, and nobody heats the hut

        const auto run = seconds * (1.0f - 0.97f * frozen); // frozen, it all stands still...
        for (auto& r : rings)
            r.age += r.isTap ? seconds : run;
        for (auto& c : cracks)
            c.age += c.age < grown ? seconds : run; // ...but ice can still crack
        std::erase_if (rings, [this] (const Ring& r) { return r.age >= r.life || awake <= 0.0f; });
        std::erase_if (cracks, [this] (const Crack& c) { return c.age >= healed || awake <= 0.0f; });
        stone.time += seconds;
        smoke += run;
        ++sinceZoom;

        events.read (now.light, P::firstEvent, now.isTwin, [&] (float kind, float size, float side) { happen (juce::roundToInt (kind), size, side, now); });
    }

private:
    struct Ring { float x, z, age, strength, life, reach; bool isTap; };
    struct Crack { Lines lines; float age, size; Glint glint; };
    static constexpr float grown = 0.22f, healed = 8.0f; // seconds

    void happen (int kind, float size, float side, const Moment& now)
    {
        const bool isTap = frozen > 0.5f; // on solid ice: what's played then doesn't get onto the lake
        if (kind == P::pick)
            rings.push_back ({ -0.12f + 0.24f * dice.nextFloat(), 0.16f + 0.1f * dice.nextFloat(), 0.0f, 0.45f + 0.55f * size, isTap ? 0.6f : 2.6f, 1.0f, isTap });
        else if (kind == P::touch)
        {
            const Pt from (0.05f + 0.62f * side, std::abs (side) <= 0.0f ? 0.1f : stone.from.y + 0.13f + 0.1f * size);
            rings.push_back ({ from.x, from.y, 0.0f, 0.5f + 0.5f * size, isTap ? 0.4f : 1.5f, 0.6f, isTap });
            stone = { from, { 0.05f + 0.62f * now.light (P::touchSide), from.y + 0.13f + 0.08f * size }, 0.0f, now.light (P::untilTouch) };
        }
        else
            cracks.push_back ({ makeCrack (dice, 0.72f * side, 0.1f + 0.6f * dice.nextFloat(), size), 0.0f, size, {} });
        if (rings.size() > 26)
            rings.erase (rings.begin());
        if (cracks.size() > 12)
            cracks.erase (cracks.begin());
    }

    void drawBehind (juce::Graphics& g) override
    {
        drawSky (g);
        drawLand (g);
        drawIce (g);
        drawHut (g);
    }

    void drawInFront (juce::Graphics& g) override
    {
        const auto say = [&g] (const juce::String& words, juce::Colour colour, bool isLeft)
        {
            const auto font = style().font (13.5f);
            juce::GlyphArrangement line;
            line.addLineOfText (font, words, isLeft ? 32.0f : width - 32.0f - juce::GlyphArrangement::getStringWidth (font, words), height - 11.0f);
            juce::Path letters, ring;
            line.createPath (letters);
            ring.addEllipse (Rect (13.0f, 5.6f).withCentre ({ isLeft ? 20.0f : width - 20.0f, height - 15.6f }));
            juce::Path all (letters);
            all.addPath (ring);
            for (int i = 0; i < 2; ++i)
                juce::DropShadow (juce::Colour (0xe60b2536), 7, {}).drawForPath (g, all);
            g.setColour (colour);
            g.fillPath (letters);
            g.strokePath (ring, juce::PathStrokeType (1.6f));
        };
        say ("high notes run ahead", juce::Colour (0xfff3fafd), true);
        say ("low notes follow", juce::Colour (0xff8fd0ff), false);
    }

    //==============================================================================
    void drawMoving (juce::Graphics& g) override
    {
        const auto wanted = juce::jmin (4.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); // (from any closer it needn't get sharper)
        if (image.isNull() || (! juce::approximatelyEqual (wanted, scale) && sinceZoom > 5))
            makeSheet (wanted);
        if (! juce::approximatelyEqual (std::exchange (shownAt, wanted), wanted))
            sinceZoom = 0; // while it's being zoomed the old sheet is stretched
        drawGlow();
        drawSmoke();
        drawCracks();
        drawRings();
        drawStone();
        if (frost > 0.0f)
            drawFrost();
        {
            juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < h; ++y)
                std::memcpy (pixels.getLinePointer (y), light.data() + y * w, (size_t) w * sizeof (Pixel));
        }
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scale));
    }

    void makeSheet (float newScale)
    {
        scale = newScale;
        w = juce::roundToInt (width * scale);
        h = juce::roundToInt (height * scale);
        lakeRow = juce::roundToInt (shore * scale);
        image = juce::Image (juce::Image::ARGB, w, h, true);
        light.assign ((size_t) (w * h), Pixel (0, 0, 0, 0));
        glazier = std::make_unique<Glazier> (w, h - lakeRow, scale);
        for (auto& c : cracks)
            c.glint = {};
        rime.clear();

        // the light under the ice, at its brightest
        glow.resize (light.size());
        grain.resize ((size_t) (4 * (w + 512)));
        juce::Random r (3);
        for (size_t x = 0; x < grain.size(); x += 4)
            std::fill_n (grain.begin() + (std::ptrdiff_t) x, 4, (juce::uint8) r.nextInt (256));
        const Pt middle (0.5f * width, shore + 0.6f * (height - shore));
        const juce::Colour inner (0xccd8f8ff), outer (0x669fe0f5);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const Pt here (((float) x + 0.5f) / scale, ((float) y + 0.5f) / scale);
                const auto off = middle.getDistanceFrom (here) / (0.5f * width);
                const auto c = off < 0.4f ? inner.interpolatedWith (outer, off / 0.4f) : outer.withMultipliedAlpha (juce::jmax (0.0f, 1.0f - (off - 0.4f) / 0.6f));
                const bool isLand = here.y < shore + 1.0f || hutArea.contains (here);
                glow[(size_t) (y * w + x)] = c.withMultipliedAlpha (isLand ? 0.4f : 1.0f).getPixelARGB();
            }
    }

    void drawGlow()
    {
        const auto much = (int) (256.0f * limit (2.6f * loud));
        const auto* from = reinterpret_cast<const juce::uint8*> (glow.data());
        auto* to = reinterpret_cast<juce::uint8*> (light.data());
        const auto row = 4 * w;
        for (int y = 0; y < h; ++y, from += row, to += row)
        {
            const auto* speck = grain.data() + 4 * (y * 197 % 512);
            for (int i = 0; i < row; ++i)
                to[i] = (juce::uint8) ((from[i] * much + speck[i]) >> 8);
        }
    }

    void drawCracks()
    {
        auto* to = light.data() + lakeRow * w;
        for (auto& c : cracks)
        {
            if (c.glint.pixels.empty())
                c.glint = glazier->make (c.lines, 1.0f + 1.6f * c.size);
            const auto strength = 0.75f * std::pow (limit (1.0f - c.age / healed), 1.6f) + 0.25f * limit (1.0f - c.age);
            const auto alpha = (juce::uint32) (256.0f * strength * awake);
            const auto until = c.glint.until[(size_t) juce::roundToInt (255.0f * juce::jlimit (0.05f, 1.0f, c.age / grown))];
            for (int i = 0; i < until; ++i)
                to[c.glint.pixels[(size_t) i].at].blend (c.glint.pixels[(size_t) i].light, juce::BlendMode::sourceOver, alpha);
        }
    }

    void drawRings()
    {
        for (const auto& r : rings)
        {
            const auto fade = std::pow (limit (1.0f - r.age / r.life), 1.4f) * r.strength * awake;
            if (fade < 0.03f)
                continue;
            const auto middle = onLake (r.x, r.z);
            const int count = r.reach < 1.0f ? 4 : 7;
            for (int i = 0; i < count; ++i) // white: high notes, way ahead. Blue: low notes
            {
                const auto low = (float) i / (float) (count - 1);
                const auto radius = 0.7f * r.reach * std::pow (0.16f, 0.96f * low * chirp) * r.age + 0.004f;
                const auto front = onLake (r.x, r.z - radius / 3.1f).at.y, back = onLake (r.x, r.z + radius / 3.1f).at.y;
                const Pixel colour (255, (juce::uint8) between (255.0f, 64.0f, low), (juce::uint8) between (255.0f, 178.0f, low), 255);
                drawRing ({ middle.at.x, 0.5f * (front + back) }, 0.86f * width * radius * middle.size, 0.5f * (front - back), juce::jmax (0.7f, (3.0f - 1.2f * low) * middle.size), colour, fade * (0.95f - 0.3f * low));
            }
        }
    }

    /** A ring that lies on the ice, so that its line is thinner where it runs across the picture than where it runs away from you. */
    void drawRing (Pt middle, float across, float along, float thick, Pixel colour, float strength)
    {
        across *= scale;
        along *= scale;
        const auto x0 = juce::roundToInt (middle.x * scale);
        const auto y0 = middle.y * scale, side = 0.5f * thick * scale, flat = juce::jmax (0.4f, 0.62f * side), edge = side + 1.0f;
        const auto perX = 1.0f / (across * across), perY = 1.0f / (along * along);
        const auto first = juce::jmax (lakeRow + 1, (int) std::floor (y0 - along - edge)), last = juce::jmin (h - 1, (int) std::ceil (y0 + along + edge));
        for (int y = first; y <= last; ++y)
        {
            const auto down = (float) y + 0.5f - y0;
            const auto outside = 1.0f - juce::square (down / (along + edge));
            if (outside <= 0.0f)
                continue;
            const auto inside = across > edge && along > edge ? 1.0f - juce::square (down / (along - edge)) : -1.0f;
            const auto from = inside > 0.0f ? (int) ((across - edge) * std::sqrt (inside)) : 0;
            const auto to = juce::jmin ((int) std::ceil ((across + edge) * std::sqrt (outside)), juce::jmax (x0, w - x0));
            const auto count = juce::jmin (to - from, (int) cover.size());
            const auto slopeY = down * perY, partY = down * slopeY, steepY = slopeY * slopeY;
            for (int i = 0; i < count; ++i)
            {
                const auto x = (float) (from + i) + 0.5f, slopeX = x * perX, steepX = slopeX * slopeX, steep = steepX + steepY;
                const auto size = std::sqrt (x * slopeX + partY); // 1 on the line
                const auto off = std::abs (size - 1.0f) * size / std::sqrt (steep), half = flat + (side - flat) * steepX / steep;
                cover[(size_t) i] = 256.0f * strength * juce::jlimit (0.0f, 1.0f, half + 0.5f - off);
            }
            auto* row = light.data() + y * w;
            for (int i = 0; i < count; ++i)
                if (const auto alpha = (juce::uint32) cover[(size_t) i]; alpha > 0)
                {
                    if (const auto right = x0 + from + i; right >= 0 && right < w)
                        row[right].blend (colour, juce::BlendMode::sourceOver, alpha);
                    if (const auto left = x0 - 1 - from - i; left >= 0 && left < w)
                        row[left].blend (colour, juce::BlendMode::sourceOver, alpha);
                }
        }
    }

    /** The stone hops on to where it will touch the ice next. */
    void drawStone()
    {
        const auto t = stone.time / juce::jmax (0.001f, stone.gap);
        if (t >= 1.0f || awake < 1.0f)
            return;
        const auto at = onLake (between (stone.from.x, stone.to.x, t), between (stone.from.y, stone.to.y, t));
        const auto high = 4.0f * t * (1.0f - t) * 95.0f * stone.gap * at.size;
        blob (at.at, 4.4f * at.size, 1.5f * at.size, Pixel (255, 9, 34, 52), 0.45f / (1.0f + 0.1f * high), 1.2f);
        blob (at.at.translated (0.0f, -high - 1.0f * at.size), 3.4f * at.size, 1.9f * at.size, Pixel (255, 26, 33, 41), 1.0f, 3.0f * scale);
        blob (at.at.translated (-0.5f * at.size, -high - 1.7f * at.size), 2.0f * at.size, 0.7f * at.size, Pixel (255, 176, 196, 208), 0.8f * limit (3.0f * at.size - 1.3f), 1.5f); // the sky's light on it, seen from nearby
    }

    /** From the stovepipe, a puff every half a second. */
    void drawSmoke()
    {
        static constexpr float every = 0.5f, life = 4.0f;
        for (int i = 0; i < (int) (life / every); ++i)
        {
            const auto age = std::fmod (smoke, every) + every * (float) i, number = std::floor (smoke / every) - (float) i;
            const auto sway = 1.6f * std::sin (0.9f * age + 1.7f * number);
            blob (stovepipe + Pt (2.6f * age + 0.7f * age * age + sway * juce::jmin (1.0f, 0.5f * age), -6.0f * std::pow (age, 0.85f)), 1.3f + 1.5f * age, 1.1f + 1.15f * age,
                  Pixel (255, 232, 226, 232), 0.55f * awake * juce::jmin (1.0f, 3.0f * age) * juce::square (1.0f - age / life), 1.0f);
        }
    }

    /** A soft spot. edge: 1 fades all the way from its middle, more has a harder rim. */
    void blob (Pt middle, float across, float along, Pixel colour, float strength, float edge)
    {
        middle *= scale;
        across *= scale;
        along *= scale;
        const auto left = juce::jmax (0, (int) (middle.x - across)), right = juce::jmin (w - 1, (int) (middle.x + across) + 1);
        const auto top = juce::jmax (0, (int) (middle.y - along)), bottom = juce::jmin (h - 1, (int) (middle.y + along) + 1);
        for (int y = top; y <= bottom; ++y)
            for (int x = left; x <= right; ++x)
                if (const auto off = std::hypot (((float) x + 0.5f - middle.x) / across, ((float) y + 0.5f - middle.y) / along); off < 1.0f)
                {
                    const auto solid = juce::jmin (1.0f, (1.0f - off) * edge);
                    light[(size_t) (y * w + x)].blend (colour, juce::BlendMode::sourceOver, (juce::uint32) (256.0f * strength * solid * (edge > 1.5f ? 1.0f : solid * (2.0f - solid))));
                }
    }

    //==============================================================================
    /** Frost, as on a window: a haze settles, and ferns creep in from the edges. */
    void drawFrost()
    {
        if (rime.empty())
            makeFrost();
        const auto grownTo = (int) (320.0f * frost), settled = (int) (256.0f * frost * frost * (3.0f - 2.0f * frost));
        for (size_t i = 0; i < light.size(); ++i)
        {
            const auto& r = rime[i];
            const auto fern = r.fern * juce::jlimit (0, 256, 4 * (grownTo - r.when)) / 256, all = fern + (256 - fern) * (r.haze * settled / 256) / 256;
            if (all > 0)
                light[i].blend (Pixel (255, 237, 251, 255), juce::BlendMode::sourceOver, (juce::uint32) all);
        }
    }

    void makeFrost()
    {
        // the ferns, from the left, the right and below
        std::vector<float> lines (light.size(), 0.0f);
        juce::Random r (12);
        static constexpr auto pi = juce::MathConstants<float>::pi;
        static constexpr int perSide = 13;
        for (int i = 0; i < 3 * perSide; ++i)
        {
            const auto side = i % 3;
            const auto along = ((float) (i / 3) + r.nextFloat()) / (float) perSide, lean = 1.5f * (r.nextFloat() - 0.5f), strong = 0.35f + 0.5f * r.nextFloat();
            const auto from = side == 2 ? Pt (width * along, height + 2.0f) : Pt (side == 0 ? -2.0f : width + 2.0f, height * between (0.3f, 1.05f, along));
            growFrost (r, from, (side == 0 ? 0.0f : side == 1 ? pi : -0.5f * pi) + lean, (side == 2 ? 44.0f : 84.0f) * (0.45f + r.nextFloat()), 1.15f, 0, [&] (Pt a, Pt b, float thick)
            {
                eachPixelOf (a * scale, b * scale, thick * scale, thick * scale, w, h, [&] (int x, int y, float much, float)
                {
                    auto& l = lines[(size_t) (y * w + x)];
                    l = juce::jmax (l, much * strong);
                });
            });
        }

        rime.resize (light.size());
        const Pt middle (0.5f * width, 0.6f * height);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const Pt here (((float) x + 0.5f) / scale, ((float) y + 0.5f) / scale);
                const auto wordsAway = juce::jmax ((height - 34.0f - here.y) / 16.0f, (juce::jmin (here.x, width - here.x) - 134.0f) / 24.0f);
                const auto clear = between (0.3f, 1.0f, limit (wordsAway)); // (the captions stay legible)
                const auto haze = 0.74f * limit ((middle.getDistanceFrom (here) - 56.0f) / 376.0f) * between (0.6f, 1.0f, clear);
                // the ferns grow faster in some places than in others
                const auto inwards = juce::jmin (here.x, width - here.x, 1.5f * (height - here.y)) + 9.0f * std::sin (0.11f * here.x + 0.05f * here.y) * std::sin (0.13f * here.y - 0.04f * here.x);
                const auto part = [] (float v) { return (juce::uint8) juce::roundToInt (255.0f * limit (v)); };
                rime[(size_t) (y * w + x)] = { part (clear * lines[(size_t) (y * w + x)]), part (haze), part (0.95f * inwards / 255.0f) };
            }
    }

    //==============================================================================
    /** On its way from one touch to the next, for so many seconds. (x and y: across the lake and away from you) */
    struct Stone { Pt from { 0.05f, 0.1f }, to; float time = 1.0f, gap = 0.0f; };
    struct Rime { juce::uint8 fern, haze, when; }; // how thick each is at one pixel, and how late the ferns get there

    juce::Random dice { 77 };
    P::Events::Reader events;
    std::vector<Ring> rings;
    std::vector<Crack> cracks;
    Stone stone;
    float chirp = 0.8f, frozen = 0.0f, loud = 0.0f, frost = 0.0f, awake = 0.0f;
    float smoke = 20.0f; // for how many seconds the stove has been burning

    // the sheet of light, as sharp as the screen
    juce::Image image;
    std::vector<Pixel> light, glow;
    std::vector<Rime> rime;
    std::vector<juce::uint8> grain; // keeps the glow from falling into bands
    std::array<float, 4096> cover {};
    std::unique_ptr<Glazier> glazier;
    float scale = 1.0f, shownAt = 0.0f;
    int w = 0, h = 0, lakeRow = 0, sinceZoom = 100;
};
} // namespace

std::unique_ptr<juce::Component> makeThinIceFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::chirp, P::stone, P::lake, P::decay, P::melt, P::crack, P::snow, P::mix, P::volume };
    l.fromMiddle = { P::melt };
    l.hold = P::freeze;
    l.pose = 1.9;
    return std::make_unique<LivingFace> (p, slot, "thinice", style(), std::move (l), std::make_unique<Scene>());
}

void drawThinIceBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Freeze"); }
} // namespace pe
