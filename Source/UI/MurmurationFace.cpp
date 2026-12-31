#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/Murmuration.h"

#include <BinaryData.h>

#include <algorithm>
#include <numeric>

namespace pe
{
namespace
{
using P = Murmuration;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xfff9d3a6);
        l.enamelBottom = juce::Colour (0xffe8a17c);
        l.edge = juce::Colour (0xffb56a56);
        l.ink = juce::Colour (0xff371533);
        l.softInk = juce::Colour (0xff6d3350);
        l.key = juce::Colour (0xfffff0de);
        l.keyInk = juce::Colour (0xff371533);
        l.knob = juce::Colour (0xff43203f);
        l.cap = juce::Colour (0xff65345a);
        l.pointer = juce::Colour (0xffffe3a8);
        l.track = juce::Colour (0xffbf7a62);
        l.arc = juce::Colour (0xffa3143c);
        l.nameInk = juce::Colour (0xfffff3e4);
        l.nameShade = juce::Colour (0xcc29142a);
        l.typeface = "Avenir Next";
        l.typefaceStyle = juce::Font::bold;
        l.nameSize = 14.0f;
        l.settingSize = 12.5f;
        l.lettering = BinaryData::name_murmuration_png;
        l.letteringSize = BinaryData::name_murmuration_pngSize;
        return l;
    }();
    return s;
}

//==============================================================================
constexpr int pictureHeight = 282;
constexpr float wide = (float) livingSceneWidth, high = (float) pictureHeight, horizon = 224.0f;
const Pt sunAt (0.68f * wide, horizon - 11.0f);
constexpr float sunSize = 15.0f;

const juce::Colour darkReed (0xff200f22), paleReed (0xff3a1c38), starlingInk (0xff220d22), singerInk (0xfffff3cf), hawkInk (0xff8c1230), trailInk (0xff2a1128);

float blend (float a, float b, float t) { return a + (b - a) * t; }
float smooth (float t) { t = juce::jlimit (0.0f, 1.0f, t); return t * t * (3.0f - 2.0f * t); }

/** Across, up, and away from you. */
struct Vec
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
    Vec operator+ (Vec o) const { return { x + o.x, y + o.y, z + o.z }; }
    Vec operator- (Vec o) const { return { x - o.x, y - o.y, z - o.z }; }
    Vec operator* (float s) const { return { x * s, y * s, z * s }; }
    float length() const { return std::sqrt (x * x + y * y + z * z); }
};
Vec cross (Vec a, Vec b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
float dot (Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Vec unit (Vec v) { return v * (1.0f / juce::jmax (1.0e-6f, v.length())); }

//==============================================================================
/** A closed shape that runs smoothly past a row of points; one that's there twice is a corner. */
juce::Path shapeThrough (const std::vector<Pt>& points)
{
    juce::Path p;
    p.startNewSubPath ((points.back() + points.front()) * 0.5f);
    for (size_t i = 0; i < points.size(); ++i)
        p.quadraticTo (points[i], (points[i] + points[(i + 1) % points.size()]) * 0.5f);
    p.closeSubPath();
    return p;
}

/** A bird as it looks from above: the outlines of one wing and of half its body. x is forward and y out to the side, as shares of
    half its wingspan. */
struct Build
{
    std::vector<Pt> wing, body;
};
const Build& starling()
{
    static const Build b { { { 0.20f, 0.04f }, { 0.33f, 0.20f }, { 0.36f, 0.44f }, { 0.14f, 0.74f }, { -0.14f, 1.02f }, { -0.14f, 1.02f }, { -0.10f, 0.68f }, { -0.17f, 0.42f }, { -0.27f, 0.22f }, { -0.22f, 0.04f } },
                           { { 0.57f, 0.0f }, { 0.57f, 0.0f }, { 0.44f, 0.045f }, { 0.37f, 0.105f }, { 0.25f, 0.105f }, { 0.10f, 0.15f }, { -0.14f, 0.12f }, { -0.30f, 0.055f }, { -0.60f, 0.10f }, { -0.60f, 0.10f }, { -0.56f, 0.0f } } };
    return b;
}
const Build& hawkOnTheWing()
{
    static const Build b { { { 0.20f, 0.04f }, { 0.31f, 0.22f }, { 0.38f, 0.45f }, { 0.31f, 0.68f }, { 0.21f, 0.88f },
                             { 0.13f, 1.10f }, { 0.07f, 0.80f }, { 0.00f, 1.12f }, { -0.04f, 0.75f }, { -0.12f, 1.05f }, { -0.14f, 0.68f }, { -0.24f, 0.93f }, { -0.23f, 0.60f }, { -0.35f, 0.74f }, // its fingers
                             { -0.29f, 0.48f }, { -0.33f, 0.28f }, { -0.25f, 0.04f } },
                           { { 0.48f, 0.0f }, { 0.48f, 0.0f }, { 0.43f, 0.05f }, { 0.36f, 0.105f }, { 0.25f, 0.105f }, { 0.08f, 0.15f }, { -0.16f, 0.12f }, { -0.34f, 0.08f }, { -0.60f, 0.12f }, { -0.75f, 0.15f }, { -0.80f, 0.0f } } };
    return b;
}

/** How a bird holds itself. */
struct Pose
{
    Vec way { 1.0f, 0.0f, 0.0f }; // where it's going (length 1)
    float bank = 0.0f;            // how far it leans over, in radians
    float lift = 0.0f, curl = 0.0f; // how far its wings are up, and how much further their outer halves

    /** It turns to fly this way, and leans into the turn. */
    void turn (Vec to, float seconds, float lean, float most)
    {
        // Nobody climbs or dives right at us: seen exactly from its edge, a bird is only a line.
        to = unit (to);
        to = unit ({ to.x, to.y * (0.75f - 0.6f * to.z * to.z), to.z });
        const auto turning = seconds > 0.0f ? dot (to - way, unit (cross ({ 0.0f, 1.0f, 0.0f }, way))) / seconds : 0.0f;
        bank += (juce::jlimit (-most, most, lean * turning) * (1.0f - 0.5f * to.z * to.z) - bank) * (1.0f - std::exp (-seconds / 0.14f));
        way = seconds > 0.0f ? unit (way + (to - way) * (1.0f - std::exp (-seconds / 0.07f))) : to;
    }
};

/** Draws one, piece by piece (as a single shape, a wing in front of the body would cut a hole in it). size: half its wingspan. */
void drawFlying (juce::Graphics& g, const Build& b, const Pose& pose, Pt at, float size)
{
    // we stand on the ground and look up a little
    static constexpr float upCos = 0.87f, upSin = 0.5f;
    const auto seen = [] (Vec v) { return Pt (v.x, v.z * upSin - v.y * upCos); };
    const auto flat = unit (cross ({ 0.0f, 1.0f, 0.0f }, pose.way)), top = cross (pose.way, flat);
    const auto side = flat * std::cos (pose.bank) + top * std::sin (pose.bank), over = top * std::cos (pose.bank) - flat * std::sin (pose.bank);

    std::vector<Pt> outline;
    static constexpr float elbow = 0.45f; // the wing bends there
    const Pt inner (std::cos (pose.lift), std::sin (pose.lift)), outer (std::cos (pose.lift + pose.curl), std::sin (pose.lift + pose.curl));
    for (const float which : { -1.0f, 1.0f })
    {
        outline.clear();
        for (const auto& w : b.wing)
        {
            const auto arm = inner * juce::jmin (elbow, w.y) + outer * juce::jmax (0.0f, w.y - elbow);
            const auto thickness = (w.x > 0.0f ? -0.06f : 0.06f) * (1.1f - w.y); // so that a wing seen from its edge doesn't vanish
            outline.push_back (at + (seen (pose.way * w.x + side * (which * arm.x) + over * arm.y) + Pt (0.0f, thickness)) * size);
        }
        g.fillPath (shapeThrough (outline));
    }

    // the body never gets thinner than it is, however it's turned
    const auto along = seen (pose.way);
    const auto across = Pt (-along.y, along.x) / juce::jmax (0.001f, along.getDistanceFromOrigin());
    outline.clear();
    for (const auto& w : b.body)
        outline.push_back (at + (along * w.x + across * w.y) * size);
    for (auto w = b.body.rbegin(); w != b.body.rend(); ++w)
        outline.push_back (at + (along * w->x - across * w->y) * size);
    g.fillPath (shapeThrough (outline));
    g.fillEllipse (Rect (0.27f * size, 0.27f * size).withCentre (at + along * (0.08f * size)));
}

/** One that's asleep on a reed. facing: -1 or 1. */
void drawSitting (juce::Graphics& g, Pt feet, float facing, float size)
{
    std::vector<Pt> outline;
    for (const auto& w : { Pt (0.50f, -0.88f), Pt (0.50f, -0.88f), Pt (0.30f, -0.80f), Pt (0.27f, -0.66f), Pt (0.31f, -0.40f), Pt (0.10f, -0.06f), Pt (-0.06f, 0.00f), Pt (-0.20f, 0.40f), Pt (-0.20f, 0.40f),
                           Pt (-0.32f, 0.36f), Pt (-0.32f, 0.36f), Pt (-0.24f, -0.10f), Pt (-0.27f, -0.42f), Pt (-0.12f, -0.72f), Pt (-0.08f, -0.98f), Pt (0.12f, -1.10f), Pt (0.28f, -1.00f) })
        outline.push_back (feet + Pt (w.x * facing, w.y) * size);
    g.fillPath (shapeThrough (outline));
}

//==============================================================================
/** The reeds. They're the same every time, because the birds sleep in them. */
struct Reed
{
    Pt foot, tip;
    float thick = 1.0f;
    bool hasHead = false;
    Pt bend() const { return { foot.x + 0.2f * (tip.x - foot.x), foot.y + 0.6f * (tip.y - foot.y) }; }
    /** A place on it: 0 at the water, 1 at its tip. */
    Pt at (float t) const { const auto a = foot + (bend() - foot) * t, b = bend() + (tip - bend()) * t; return a + (b - a) * t; }
    void draw (juce::Graphics& g) const
    {
        const auto line = [&g] (Pt a, Pt over, Pt b, float width)
        {
            juce::Path p;
            p.startNewSubPath (a);
            p.quadraticTo (over, b);
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        line (foot, bend(), tip, thick);
        if (hasHead)
            line (at (0.83f), at (0.885f), at (0.94f), 3.5f);
    }
};

struct Marsh
{
    std::vector<Reed> behind, front;
    std::vector<juce::Path> leaves; // in front, too
    std::array<Pt, (size_t) P::flockSize> perches;

    Marsh()
    {
        juce::Random r (9);
        const auto grow = [&r] (std::vector<Reed>& to, float from, float until, int howMany, float tall, float heads)
        {
            for (int i = 0; i < howMany; ++i)
            {
                Reed reed;
                const auto x = blend (from, until, ((float) i + r.nextFloat()) / (float) howMany), h = tall * (0.45f + 0.55f * r.nextFloat());
                reed.foot = { x, high + 2.0f };
                reed.tip = { x + 15.0f * (r.nextFloat() - 0.5f), high - h };
                reed.thick = 0.9f + 0.9f * r.nextFloat();
                reed.hasHead = r.nextFloat() < heads;
                to.push_back (reed);
            }
        };
        grow (behind, -4.0f, 146.0f, 32, 100.0f, 0.34f);
        grow (behind, 512.0f, wide + 4.0f, 28, 92.0f, 0.34f);
        grow (front, -6.0f, 112.0f, 26, 84.0f, 0.34f);
        grow (front, 552.0f, wide + 6.0f, 20, 78.0f, 0.34f);
        grow (front, 0.0f, wide, 50, 24.0f, 0.14f);

        // long leaves that have bent over
        for (int i = 0; i < 40; ++i)
        {
            const bool left = i % 2 == 0;
            const auto x = left ? blend (-8.0f, 128.0f, r.nextFloat()) : blend (532.0f, wide + 8.0f, r.nextFloat()), h = 26.0f + 40.0f * r.nextFloat(), way = r.nextBool() ? 1.0f : -1.0f;
            const Pt foot (x, high + 2.0f), top (x + way * (5.0f + 8.0f * r.nextFloat()), high - h), end (top.x + way * (7.0f + 13.0f * r.nextFloat()), high - h * (0.55f + 0.3f * r.nextFloat()));
            juce::Path p;
            p.startNewSubPath (foot.translated (-1.1f, 0.0f));
            p.quadraticTo (top.translated (-0.4f * way, -1.6f), end);
            p.quadraticTo (top.translated (-1.4f * way, 1.6f), foot.translated (1.1f, 0.0f));
            p.closeSubPath();
            leaves.push_back (p);
        }

        // whoever comes first gets the highest seat, and nobody sits on somebody else
        std::vector<Pt> seats;
        for (const auto& reed : behind)
        {
            seats.push_back (reed.at (reed.hasHead ? 0.99f : 0.86f + 0.12f * r.nextFloat()));
            seats.push_back (reed.at (0.6f + 0.15f * r.nextFloat()));
        }
        std::sort (seats.begin(), seats.end(), [] (Pt a, Pt b) { return a.y < b.y; });
        size_t taken = 0;
        for (const auto seat : seats)
            if (taken < perches.size() && std::none_of (perches.begin(), perches.begin() + (std::ptrdiff_t) taken, [seat] (Pt other) { return seat.getDistanceFrom (other) < 6.5f; }))
                perches[taken++] = seat;
        for (; taken < perches.size(); ++taken)
            perches[taken] = seats[taken];
    }
};
const Marsh& marsh()
{
    static const Marsh m;
    return m;
}

const juce::ColourGradient& dusk()
{
    static const juce::ColourGradient sky = []
    {
        juce::ColourGradient s (juce::Colour (0xff38203a), 0.0f, 0.0f, juce::Colour (0xffffd98c), 0.0f, horizon, false);
        s.addColour (0.34, juce::Colour (0xff7c3454));
        s.addColour (0.66, juce::Colour (0xffdd6552));
        s.addColour (0.88, juce::Colour (0xffffae62));
        return s;
    }();
    return sky;
}

void drawSky (juce::Graphics& g)
{
    g.setGradientFill (dusk());
    g.fillRect (0.0f, 0.0f, wide, horizon + 1.0f);

    // the sun, and how it lights up the sky around it
    const auto reach = 190.0f;
    juce::ColourGradient glow (juce::Colour (0xfffff6c8), sunAt, juce::Colour (0x00ff8a4a), sunAt.translated (reach, 0.0f), true);
    glow.addColour (0.16, juce::Colour (0xccffe79e));
    glow.addColour (0.45, juce::Colour (0x55ffb45f));
    g.setGradientFill (glow);
    g.fillRect (Rect (2.0f * reach, 2.0f * reach).withCentre (sunAt).withBottom (horizon + 1.0f));
    g.setColour (juce::Colour (0xfffff4c4));
    g.fillEllipse (Rect (2.0f * sunSize, 2.0f * sunSize).withCentre (sunAt));

    // long thin clouds: some catch the light, and the dark ones still have some of it along their lower edge
    juce::Random r (14);
    for (int i = 0; i < 30; ++i)
    {
        const auto y = horizon * (0.31f + 0.63f * r.nextFloat()), w = wide * (0.12f + 0.38f * r.nextFloat()), x = r.nextFloat() * wide, thick = 0.8f + 2.0f * r.nextFloat(), strength = 0.16f + 0.24f * r.nextFloat();
        const auto wisp = [&] (Pt middle, float width, float height, juce::Colour colour)
        {
            const Pt left = middle.translated (-0.5f * width, 0.3f * height), right = middle.translated (0.5f * width, 0.0f);
            juce::ColourGradient fade (colour.withAlpha (0.0f), middle.x - 0.5f * width, 0.0f, colour.withAlpha (0.0f), middle.x + 0.5f * width, 0.0f, false);
            fade.addColour (0.3, colour);
            fade.addColour (0.7, colour);
            g.setGradientFill (fade);
            g.fillPath (shapeThrough ({ left, left, middle.translated (-0.25f * width, -height), middle.translated (0.15f * width, -height), right, right, middle.translated (0.3f * width, height), middle.translated (-0.1f * width, height) }));
        };
        const bool isLit = r.nextFloat() < 0.5f;
        wisp ({ x, y }, w, thick, juce::Colour (isLit ? 0xffffd6a0 : 0xff5b2747).withAlpha (strength));
        if (! isLit)
            wisp ({ x + 0.04f * w, y + 0.9f * thick }, 0.8f * w, 0.45f * thick, juce::Colour (0xffffc48a).withAlpha (0.9f * strength));
    }
}

void drawWater (juce::Graphics& g)
{
    // the far shore, with a few trees on it
    juce::Path shore;
    juce::Random r (5);
    shore.startNewSubPath (0.0f, horizon + 2.0f);
    for (float x = 0.0f; x <= wide + 3.0f; x += 3.0f)
        shore.lineTo (x, horizon - 3.4f - 2.4f * std::sin (x / 65.0f) - 1.6f * std::sin (x / 20.5f) - 1.3f * r.nextFloat() * smooth (0.5f + 1.5f * std::sin (x / 47.0f + 2.0f)));
    shore.lineTo (wide, horizon + 2.0f);
    shore.closeSubPath();
    g.setColour (juce::Colour (0xff4b2140));
    g.fillPath (shore);

    juce::ColourGradient deep (juce::Colour (0xfff0905c), 0.0f, horizon, juce::Colour (0xff2d1630), 0.0f, high, false);
    deep.addColour (0.25, juce::Colour (0xffa8475a));
    g.setGradientFill (deep);
    g.fillRect (0.0f, horizon + 0.5f, wide, high - horizon);

    // ripples, longer and further apart the nearer they are
    for (int i = 0; i < 90; ++i)
    {
        const auto t = r.nextFloat(), y = horizon + 2.5f + t * t * (high - horizon - 6.0f), w = (14.0f + 60.0f * r.nextFloat()) * (0.3f + t);
        g.setColour ((r.nextBool() ? juce::Colour (0xffffb27a) : juce::Colour (0xff3a1838)).withAlpha (0.10f + 0.12f * r.nextFloat()));
        g.fillEllipse (Rect (w, 0.7f + 0.9f * t).withCentre ({ wide * r.nextFloat(), y }));
    }

    // the sun lies on the water
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (Rect (0.0f, horizon + 0.5f, wide, high - horizon).toNearestInt());
    g.addTransform (juce::AffineTransform::scale (1.0f, 0.62f, sunAt.x, horizon));
    juce::ColourGradient shine (juce::Colour (0x99ffcf86), { sunAt.x, horizon }, juce::Colour (0x00ffb45f), { sunAt.x + 78.0f, horizon }, true);
    shine.addColour (0.4, juce::Colour (0x44ffb972));
    g.setGradientFill (shine);
    g.fillEllipse (Rect (156.0f, 156.0f).withCentre ({ sunAt.x, horizon }));
}

/** The sun's glitter: short lines of light that come and go. alive: 0 when the water is still, up to 1. */
void drawGlitter (juce::Graphics& g, double clock, float alive)
{
    juce::Random r (6);
    g.setColour (juce::Colour (0xffffe7a6));
    for (int i = 0; i < 44; ++i)
    {
        const auto t = r.nextFloat(), y = horizon + 1.6f + t * t * 0.86f * (high - horizon), w = (5.0f + 42.0f * r.nextFloat()) * (0.4f + t), aside = (r.nextFloat() - 0.5f) * 18.0f * (1.0f + 2.0f * t);
        const auto swell = 0.5f + 0.5f * alive * std::sin ((float) clock * (0.9f + 1.5f * r.nextFloat()) + 6.28f * r.nextFloat());
        g.setOpacity (0.62f * (1.0f - t) * (0.25f + 0.75f * swell));
        g.fillRect (Rect (w * (0.55f + 0.45f * swell), 0.8f + 0.8f * t).withCentre ({ sunAt.x + aside, y }));
    }
}

//==============================================================================
/** The faint trails that the birds leave in the sky, so that one sees how the flock swirls. They fade by themselves. */
class Trails
{
public:
    /** keep: how much of them is still there after this moment. */
    void fade (float keep)
    {
        for (auto& v : ink)
            v = v > faintest ? v * keep : 0.0f;
    }

    void add (Pt from, Pt to, float strength)
    {
        const auto length = from.getDistanceFrom (to);
        const auto steps = juce::jlimit (1, 200, (int) std::ceil (2.0f * length));
        for (int i = 0; i < steps; ++i)
        {
            const auto at = from + (to - from) * (((float) i + 0.5f) / (float) steps) - Pt (0.5f, 0.5f);
            const auto x = (int) std::floor (at.x), y = (int) std::floor (at.y);
            if (x < 0 || y < 0 || x >= width - 1 || y >= height - 1)
                continue;
            const auto fx = at.x - (float) x, fy = at.y - (float) y, amount = strength * length / (float) steps;
            auto* cell = ink.data() + y * width + x;
            cell[0] += amount * (1.0f - fx) * (1.0f - fy);
            cell[1] += amount * fx * (1.0f - fy);
            cell[width] += amount * (1.0f - fx) * fy;
            cell[width + 1] += amount * fx * fy;
        }
    }

    void draw (juce::Graphics& g, juce::Colour colour)
    {
        juce::Rectangle<int> area; // where there are any
        for (int y = 0; y < height; ++y)
        {
            const auto *row = ink.data() + y * width, *first = std::find_if (row, row + width, [] (float v) { return v > faintest; });
            if (first == row + width)
                continue;
            const auto* last = row + width - 1;
            while (*last <= faintest)
                --last;
            area = area.getUnion ({ (int) (first - row), y, (int) (last - first) + 1, 1 });
        }
        if (area.isEmpty())
            return;
        area = area.expanded (1).getIntersection ({ width, height });

        std::array<juce::PixelARGB, 256> shades;
        for (size_t i = 0; i < shades.size(); ++i)
            shades[i] = colour.withAlpha (0.62f * (float) i / 255.0f).getPixelARGB();
        {
            const juce::Image::BitmapData pixels (image, area.getX(), area.getY(), area.getWidth(), area.getHeight(), juce::Image::BitmapData::writeOnly);
            for (int y = 0; y < area.getHeight(); ++y)
            {
                const auto* v = ink.data() + (area.getY() + y) * width + area.getX();
                auto* to = reinterpret_cast<juce::PixelARGB*> (pixels.getLinePointer (y));
                for (int x = 0; x < area.getWidth(); ++x)
                    to[x] = shades[(size_t) juce::jmin (255, (int) (255.0f * v[x]))];
            }
        }
        g.setOpacity (1.0f);
        g.drawImageAt (image.getClippedImage (area), area.getX(), area.getY());
    }

private:
    static constexpr int width = livingSceneWidth, height = (int) horizon + 8; // in the picture's own pixels: they're soft anyway
    static constexpr float faintest = 0.004f;
    std::vector<float> ink = std::vector<float> ((size_t) (width * height), 0.0f);
    juce::Image image { juce::Image::ARGB, width, height, true };
};

//==============================================================================
/** The starlings that are in the engine, over a marsh at sunset. With the pedal off they sleep in the reeds: half a second after it's
    switched off, nothing moves any more. */
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), pictureHeight)
    {
        juce::Random r (4);
        for (auto& b : flock)
        {
            b.beat = juce::MathConstants<float>::twoPi * r.nextFloat();
            b.pace = 2.4f + 0.9f * r.nextFloat();
            b.lazy = juce::MathConstants<float>::twoPi * r.nextFloat();
            b.lazier = 0.9f + 0.8f * r.nextFloat();
            b.landing = 0.25f + 0.2f * r.nextFloat();
            b.rising = 0.9f + 0.8f * r.nextFloat();
            b.facing = r.nextBool() ? 1.0f : -1.0f;
        }
        addAndMakeVisible (caption);
        caption.setBounds (juce::Rectangle<int> (360, 20).withCentre ({ livingSceneWidth / 2, pictureHeight - 16 }));
    }

    void move (const Moment& now) override
    {
        const auto t = (float) now.seconds;
        std::array<P::Look, (size_t) P::flockSize> looks;
        if (now.on)
        {
            if (juce::exactlyEqual (now.light (P::hawkPlace), 0.0f))
                return; // it was only just switched on
            for (int i = 0; i < P::flockSize; ++i)
                looks[(size_t) i] = P::lookFrom (now.light, i);
            const auto follow = [&] (float& value, int knob) { value += (now.knob (knob) - value) * (fresh ? 1.0f : shareIn (0.15f, t)); };
            follow (farOff, P::distance);
            follow (spread, P::scatter);
            follow (flutter, P::flutter);
            aim (looks, t);
        }
        clock += now.seconds;
        alive += ((now.on ? 1.0f : 0.0f) - alive) * (fresh ? 1.0f : shareIn (0.07f, t));

        const auto howMany = (float) P::birdCount (now.knob (P::birds));
        if (fresh)
            numThere = howMany;
        const auto few = std::pow ((float) P::flockSize / juce::jmax (1.0f, std::exchange (numThere, 0.0f)), 0.25f); // when there are only a few, they're drawn larger
        const auto nowFrom = ! now.on ? asleep : now.isTwin ? twin : live;
        const bool changed = std::exchange (source, nowFrom) != nowFrom && ! fresh;
        sinceChange = changed ? 0.0f : sinceChange + t;
        for (size_t i = 0; i < flock.size(); ++i)
        {
            auto& b = flock[i];
            const auto& l = looks[i];
            const auto lastDrift = b.drift;
            b.last = b.at;
            const auto wanted = now.on ? spotOf ({ l.x, l.y, l.z }) : Spot { marsh().perches[i], 1.0f };
            if (changed) // from wherever it is, it flies there
            {
                b.start = b.at - wanted.at;
                b.aside = {};
            }
            const auto onItsWay = sinceChange / (now.on ? b.rising : b.landing);
            b.drift = b.start * (1.0f - smooth (onItsWay));
            b.at = wanted.at + b.drift + b.aside;
            b.nearness = wanted.nearness;
            b.size = juce::jmin (26.0f, 7.4f * few * b.nearness);
            b.there += ((now.on ? l.isThere : juce::jlimit (0.0f, 1.0f, howMany - (float) i)) - b.there) * (fresh ? 1.0f : shareIn (0.08f, t));
            b.sings = l.sings;
            b.isSitting = ! now.on && onItsWay >= 1.0f;

            const auto drifting = changed || fresh ? Pt() : (b.drift - lastDrift) / (210.0f * juce::jmax (0.001f, t));
            b.pose.turn ({ l.vx + drifting.x + 0.001f, l.vy - drifting.y, l.vz }, fresh ? 0.0f : t, 0.55f, 1.0f);

            // it flaps for a while and then glides for a moment, unless it's afraid or in a hurry
            const auto fright = juce::jmin (1.0f, 1.6f * l.isAfraid), hurry = juce::jmin (1.0f, 0.02f * b.drift.getDistanceFromOrigin());
            b.lazy += t * b.lazier;
            b.beat += juce::MathConstants<float>::twoPi * t * (b.pace + 2.6f * juce::jmax (fright, 0.5f * hurry));
            const auto effort = juce::jmax (0.2f + 0.8f * smooth (0.45f + flutter + 1.1f * std::sin (b.lazy)), fright, hurry);
            b.pose.lift = 0.16f + 0.85f * effort * std::sin (b.beat);
            b.pose.curl = -0.12f + 0.5f * effort * std::sin (b.beat - 1.0f);
        }
        moveHawk (now, t, changed);
        if (now.on)
            makeRoom (t);

        auto travelled = 0.0f, numSinging = 0.0f;
        for (const auto& b : flock)
        {
            const auto step = b.at.getDistanceFrom (b.last);
            if (now.on && ! fresh && step < 60.0f)
                trails.add (b.last, b.at, 0.5f * few * b.there * b.nearness);
            travelled += b.there * step;
            numThere += b.there;
            numSinging += b.there * b.sings;
        }
        // they're about as long at any speed
        trails.fade (std::exp (-t / (now.on ? juce::jlimit (0.12f, 0.9f, 42.0f * t * numThere / juce::jmax (0.01f, travelled)) : 0.07f)));
        if (const bool some = numSinging > 0.02f * numThere; std::exchange (someSing, some) != some)
            caption.refresh (caption.getLocalBounds());
        fresh = false;
    }

private:
    struct Spot
    {
        Pt at;
        float nearness; // how large something is there
    };
    struct Bird
    {
        Pt at, last;         // where it is on the picture, and where it was a moment ago
        Pt start, drift;     // how far it was from where it should be when that changed, and how far it still is
        Pt aside;            // what it does to make room for the others
        Pose pose;
        float nearness = 1.0f, size = 8.0f, there = 0.0f, sings = 0.0f;
        float beat = 0.0f, pace = 3.0f, lazy = 0.0f, lazier = 1.0f; // its wings
        float landing = 0.4f, rising = 1.0f; // how long it takes to get to its reed and back up, in seconds
        float facing = 1.0f;
        bool isSitting = false;
    };
    struct Hunter
    {
        Pt at { wide + 80.0f, -50.0f }, start;
        float sinceChange = 100.0f;
        Vec place;
        Pose pose;
        float size = 23.0f, beat = 0.0f, lazy = 0.0f;
        bool isHunting = false;
    };
    enum Source { asleep, twin, live };
    static constexpr float usualDistance = 2.98f, acrossScale = 626.0f, upScale = 400.0f; // the camera
    static constexpr float top = 22.0f, bottom = horizon - 16.0f;                          // the part of the picture they fly in

    static float shareIn (float seconds, float t) { return 1.0f - std::exp (-t / seconds); }

    /** Squeezes what's far out together, so that it stays within the room there is. */
    static float fold (float at, float room) { return at / std::sqrt (1.0f + juce::square (at / room)); }

    /** Points the camera at the flock. It sees them wander over the marsh, and when they burst apart it steps back to have them all in view. */
    void aim (const std::array<P::Look, (size_t) P::flockSize>& looks, float t)
    {
        middle = {};
        for (const auto& l : looks)
            middle = middle + Vec { l.x, l.y, l.z } * (1.0f / (float) P::flockSize);
        auto apart = 0.0f;
        for (const auto& l : looks)
            apart += (Vec { l.x, l.y, l.z } - middle).length() / (float) P::flockSize;
        const auto wanted = juce::jmax (0.0f, apart - 0.3f);
        scattered += (wanted - scattered) * (fresh ? 1.0f : shareIn (wanted > scattered ? 0.15f : 0.7f, t));

        distance = usualDistance + 2.4f * scattered;
        depth = fold (0.72f * middle.z, 0.5f * distance); // (an alarm can drive them all right past us)
        const auto zoom = 0.72f * acrossScale / (distance + depth);
        centre = { 326.0f + fold (zoom * middle.x, 176.0f), 118.0f + 24.0f * farOff - fold (upScale / acrossScale * zoom * middle.y, 56.0f - 24.0f * farOff) };
    }

    /** Where a place in the sky is on the picture. */
    Spot spotOf (Vec v) const
    {
        const auto loose = juce::jmin (1.0f, scattered), smaller = 1.0f / (1.0f + 0.45f * farOff);
        const auto closer = blend (0.95f + 1.05f * spread, 1.0f, loose) * smaller, deeper = blend (2.2f, 0.7f, loose);
        const auto rel = v - middle;
        const auto away = juce::jmax (0.45f * distance, distance + depth + deeper * rel.z);
        const auto x = centre.x + fold (acrossScale * closer * rel.x / away, rel.x < 0.0f ? centre.x - 20.0f : wide - 20.0f - centre.x);
        const auto y = centre.y - fold (upScale * closer * rel.y / away, rel.y > 0.0f ? centre.y - top : bottom - centre.y);
        return { { x, clearOfName (x, y) }, smaller * juce::jlimit (0.55f, 1.9f, distance / away) };
    }
    /** The pedal's name is up on the left: there the sky is a bit lower. */
    static float clearOfName (float x, float y) { return y + (bottom - y) * 0.34f * smooth ((312.0f - x) / 80.0f); }

    /** No bird is drawn on top of another if there's room beside it. */
    void makeRoom (float t)
    {
        static constexpr int steps = 4; // small ones, or a tight flock would tremble
        const auto strength = 10.0f * t / (float) steps, back = shareIn (0.35f, t / (float) steps);
        for (int step = 0; step < steps; ++step)
        {
            std::array<Pt, (size_t) P::flockSize> push {};
            for (size_t i = 0; i < flock.size(); ++i)
                for (size_t j = i + 1; j < flock.size() && flock[i].there > 0.1f; ++j)
                {
                    const auto between = flock[i].at - flock[j].at;
                    const auto room = 0.95f * (flock[i].size + flock[j].size), d = between.getDistanceFromOrigin();
                    if (d < room && d > 0.001f && flock[j].there > 0.1f)
                    {
                        const auto by = between * ((room - d) / d);
                        push[i] += by;
                        push[j] -= by;
                    }
                }
            for (size_t i = 0; i < flock.size(); ++i)
            {
                const auto by = push[i] * strength - flock[i].aside * back;
                flock[i].aside += by;
                flock[i].at += by;
            }
        }
    }

    /** It comes from beyond the edge of the picture, and goes back there. */
    void moveHawk (const Moment& now, float t, bool changed)
    {
        const bool hunts = now.light (P::hunting) > 0.5f;
        const Vec place { now.light (P::hawkPlace), now.light (P::hawkPlace + 1), now.light (P::hawkPlace + 2) };
        const auto wanted = hunts ? spotOf (place) : Spot { Hunter().at, 1.0f };
        const auto last = hawk.at;
        hawk.sinceChange += t;
        if (std::exchange (hawk.isHunting, hunts) != hunts || changed)
        {
            hawk.start = hawk.at - wanted.at;
            hawk.sinceChange = 0.0f;
        }
        hawk.at = wanted.at + hawk.start * (1.0f - smooth (hawk.sinceChange / (now.on ? 1.0f : 0.4f)));
        hawk.size += (23.0f * wanted.nearness - hawk.size) * shareIn (0.15f, t);
        const auto moved = (hawk.at - last) / juce::jmax (0.001f, t);
        hawk.pose.turn ({ moved.x - 0.01f, -moved.y, hunts ? 150.0f * (place.z - hawk.place.z) / juce::jmax (0.001f, t) : 0.0f }, t, 0.3f, 0.9f);
        hawk.place = place;
        hawk.beat += juce::MathConstants<float>::twoPi * 1.9f * t;
        hawk.lazy += 1.7f * t;
        const auto effort = 0.15f + 0.85f * smooth (0.5f + 1.2f * std::sin (hawk.lazy)); // a few strong beats, then it glides
        hawk.pose.lift = 0.14f + 0.55f * effort * std::sin (hawk.beat);
        hawk.pose.curl = 0.08f + 0.35f * effort * std::sin (hawk.beat - 0.9f);
    }

    //==============================================================================
    void drawBehind (juce::Graphics& g) override
    {
        drawSky (g);
        drawWater (g);
        g.setColour (paleReed);
        for (const auto& reed : marsh().behind)
            reed.draw (g);
    }

    void drawInFront (juce::Graphics& g) override
    {
        g.setColour (darkReed);
        for (const auto& leaf : marsh().leaves)
            g.fillPath (leaf);
        for (const auto& reed : marsh().front)
            reed.draw (g);
    }

    void drawCaption (juce::Graphics& g) const
    {
        const auto line = caption.getLocalBounds().toFloat().reduced (0.0f, 2.0f);
        const juce::String words (someSing ? "every bird is one echo, and the white ones sing an octave up" : "every bird is one echo");
        g.setFont (style().font (13.0f));
        g.setColour (style().nameShade);
        for (const auto away : { Pt (0.0f, 1.0f), Pt (-1.0f, 0.0f), Pt (1.0f, 0.0f), Pt (0.0f, -1.0f) })
            g.drawText (words, line + away, juce::Justification::centred);
        g.setColour (style().nameInk);
        g.drawText (words, line, juce::Justification::centred);
    }

    void drawMoving (juce::Graphics& g) override
    {
        drawGlitter (g, clock, alive);
        trails.draw (g, trailInk);

        std::array<int, (size_t) P::flockSize> order;
        std::iota (order.begin(), order.end(), 0);
        std::sort (order.begin(), order.end(), [this] (int a, int b) { return flock[(size_t) a].nearness < flock[(size_t) b].nearness; }); // the far ones first
        for (const auto i : order)
        {
            const auto& b = flock[(size_t) i];
            if (b.there < 0.02f)
                continue;
            const auto draw = [&] (Pt at)
            {
                if (b.isSitting)
                    drawSitting (g, at, b.facing, juce::jmin (11.0f, b.size));
                else
                    drawFlying (g, starling(), b.pose, at, b.size);
            };
            if (b.sings > 0.3f) // a white one would get lost against the brightest part of the sky
            {
                g.setColour (starlingInk.withAlpha (0.4f * b.sings * b.there));
                draw (b.at.translated (0.5f, 1.1f));
            }
            const auto haze = juce::jlimit (0.0f, 0.5f, 0.58f - 0.55f * b.nearness); // the far ones are paler
            g.setColour (starlingInk.interpolatedWith (singerInk, b.sings).interpolatedWith (dusk().getColourAtPosition (juce::jlimit (0.0f, 1.0f, b.at.y / horizon)), haze).withAlpha (b.there));
            draw (b.at);
        }
        if (hawk.at.x < wide + hawk.size && hawk.at.y > -hawk.size)
        {
            g.setColour (hawkInk);
            drawFlying (g, hawkOnTheWing(), hawk.pose, hawk.at, hawk.size);
        }
    }

    std::array<Bird, (size_t) P::flockSize> flock;
    float numThere = 0.0f; // how many of them one sees
    Hunter hawk;
    Trails trails;
    float farOff = 0.0f, spread = 0.5f, flutter = 0.3f; // Distance, Scatter and Flutter
    Vec middle;             // of the flock
    float scattered = 0.0f; // how much further apart they are than usual
    float distance = usualDistance, depth = 0.0f; // from the camera to the roost, and from there to the flock
    Pt centre;              // where the middle is on the picture
    Source source = asleep;
    float sinceChange = 100.0f; // of the source, in seconds
    bool fresh = true, someSing = false;
    double clock = 0.0;
    float alive = 1.0f; // the water
    PanelPicture caption { [this] (juce::Graphics& g) { drawCaption (g); } };
};
} // namespace

std::unique_ptr<juce::Component> makeMurmurationFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::birds, P::distance, P::scatter, P::wind, P::flutter, P::startle, P::song, P::back, P::mix, P::volume };
    l.hold = P::hawk;
    l.pose = 1.0;
    return std::make_unique<LivingFace> (p, slot, "murmuration", style(), std::move (l), std::make_unique<Scene>());
}

void drawMurmurationBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Hawk"); }
} // namespace pe
