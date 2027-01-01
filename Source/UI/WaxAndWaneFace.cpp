#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/WaxAndWane.h"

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
using P = WaxAndWane;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xfff3ddb0);
        l.enamelBottom = juce::Colour (0xffdcb679);
        l.edge = juce::Colour (0xff9c7440);
        l.ink = juce::Colour (0xff3b1710);
        l.softInk = juce::Colour (0xff6b3a22);
        l.key = juce::Colour (0xfffff3d6);
        l.keyInk = juce::Colour (0xff3b1710);
        l.knob = juce::Colour (0xff5b2515);
        l.cap = juce::Colour (0xff743319);
        l.pointer = juce::Colour (0xffffe7b8);
        l.track = juce::Colour (0xffc79c60);
        l.arc = juce::Colour (0xffc9401a);
        l.nameInk = juce::Colour (0xfffff0d2);
        l.nameShade = juce::Colour (0xcc2a0f10);
        l.typeface = "Avenir Next Condensed";
        l.typefaceStyle = juce::Font::bold;
        l.nameSize = 15.5f;
        l.settingSize = 14.0f;
        l.lettering = BinaryData::name_waxandwane_png;
        l.letteringSize = BinaryData::name_waxandwane_pngSize;
        return l;
    }();
    return s;
}

//==============================================================================
// Everything is measured on the picture: 636 x 248, its corner at 0, 0.

constexpr int sceneHeight = 248;
constexpr float width = (float) livingSceneWidth, height = (float) sceneHeight;
constexpr float pi = juce::MathConstants<float>::pi, twoPi = juce::MathConstants<float>::twoPi;

constexpr float board = 207.0f, tall = 198.0f;               // the top of the sideboard, and how tall a lamp is
constexpr std::array<float, 2> lampX { 251.0f, 513.0f };     // the left ear's and the right ear's
const Rect window (330.0f, 50.0f, 104.0f, 106.0f);
const Pt moonAt (403.0f, 78.0f), catAt (378.0f, board);
constexpr float moonSize = 12.0f, catTall = 76.0f;

// A lamp's outline from its foot up: how high, and how wide (half of it), as shares of its height
using Outline = std::vector<Pt>;
const Outline lampFoot { { 0.158f, 0.0f }, { 0.158f, 0.025f }, { 0.076f, 0.185f }, { 0.076f, 0.205f }, { 0.122f, 0.3f } },
              lampGlass { { 0.112f, 0.285f }, { 0.121f, 0.36f }, { 0.1f, 0.6f }, { 0.062f, 0.92f } },
              lampCap { { 0.067f, 0.912f }, { 0.043f, 1.0f } };
constexpr float glassFoot = 0.285f, glassTop = 0.92f, glassHalf = 0.125f;

/** One lamp is warm and one is cool: the liquid at the foot, halfway and at the top, the wax where it's lit most, where it's lit and where it isn't, and
    the light it throws on the cat. */
struct Colours { juce::uint32 foot, middle, top, bright, wax, shade, rim; };
constexpr std::array<Colours, 2> lampColours { Colours { 0xff7a1c, 0xb01a4a, 0x4b0f45, 0xffe27a, 0xff5a1e, 0xb81a2e, 0xff9a52 },
                                               Colours { 0x1fb7a8, 0x175a9c, 0x1d1f63, 0xeaffb0, 0x58dc9a, 0x1b8b8c, 0x6fe3d0 } };

float between (float a, float b, float t) { return a + (b - a) * t; }
float upTo1 (float v) { return juce::jlimit (0.0f, 1.0f, v); }
/** Goes some of the way to where it should be, and the very last bit at once: then a picture really comes to rest. */
void ease (float& value, float to, float share)
{
    value += (to - value) * juce::jmin (1.0f, share);
    if (std::abs (to - value) < 0.002f)
        value = to;
}
/** Goes there at an even speed, so that it has arrived after a known time. */
void step (float& value, float to, float most) { value = value < to ? juce::jmin (to, value + most) : juce::jmax (to, value - most); }
juce::Colour rgb (juce::uint32 c, float alpha = 1.0f) { return juce::Colour (0xff000000 | c).withAlpha (alpha); }
std::array<float, 3> parts (juce::uint32 c) { return { (float) (c >> 16 & 255), (float) (c >> 8 & 255), (float) (c & 255) }; }
void disc (juce::Graphics& g, Pt at, float r) { g.fillEllipse (Rect (2.0f * r, 2.0f * r).withCentre (at)); }

/** The dice of the page that this picture comes from. */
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

/** Part of a lamp that stands at x. */
juce::Path partOfLamp (const Outline& outline, float x)
{
    juce::Path p;
    for (size_t i = 0; i < outline.size(); ++i)
        if (const Pt at (x - outline[i].x * tall, board - outline[i].y * tall); i == 0)
            p.startNewSubPath (at);
        else
            p.lineTo (at);
    for (size_t i = outline.size(); i-- > 0;)
        p.lineTo (x + outline[i].x * tall, board - outline[i].y * tall);
    p.closeSubPath();
    return p;
}

//==============================================================================
/** The wall with its stripes, which every living room had: along it, round a corner, up, and round another one. */
void drawWall (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (rgb (0x431a18), 0.0f, 0.0f, rgb (0x5c251e), 0.0f, board, false));
    g.fillRect (0.0f, 0.0f, width, board);
    static constexpr std::array<juce::uint32, 4> colours { 0x7d2b1d, 0xa8431f, 0xc9782a, 0xd9a24a };
    for (size_t i = 0; i < colours.size(); ++i)
    {
        const auto d = 11.5f * (float) i, y = 156.0f - d, x = 588.0f - d, up = 88.0f - d, bend = 30.0f + 11.5f * (float) (3 - i), other = 10.0f + d;
        juce::Path p;
        p.startNewSubPath (-20.0f, y);
        p.lineTo (x - bend, y);
        p.quadraticTo (x, y, x, y - bend);
        p.lineTo (x, up + other);
        p.quadraticTo (x, up, x + other, up);
        p.lineTo (width + 20.0f, up);
        g.setColour (rgb (colours[i], 0.66f));
        g.strokePath (p, juce::PathStrokeType (10.0f));
    }
}

constexpr float frame = 4.5f; // of the window

/** The window, the night behind it, and the curtains. The moon and the bars come later: she's alive. */
void drawWindow (juce::Graphics& g)
{
    const auto& w = window;
    g.setColour (rgb (0x2a0f10));
    g.fillRect (w.expanded (2.0f * frame));
    g.setColour (rgb (0xe9cfa0));
    g.fillRect (w.expanded (frame));
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (w.toNearestInt());
        juce::ColourGradient sky (rgb (0x151a4e), 0.0f, w.getY(), rgb (0x8a5a93), 0.0f, w.getBottom(), false);
        sky.addColour (0.65, rgb (0x3a3585));
        g.setGradientFill (sky);
        g.fillRect (w);
        Dice dice (21);
        for (int i = 0; i < 34; ++i)
        {
            const auto faint = dice(), x = w.getX() + dice() * w.getWidth(), y = w.getY() + dice() * 0.72f * w.getHeight(), r = 0.35f + 0.4f * dice();
            if (Pt (x, y).getDistanceFrom (moonAt) < moonSize + 3.0f)
                continue;
            g.setColour (rgb (0xfff6df, 0.25f + 0.6f * faint));
            disc (g, { x, y }, r);
        }
        juce::Path hills;
        hills.startNewSubPath (w.getBottomLeft());
        for (int i = 0; i <= 40; ++i)
            hills.lineTo (w.getX() + w.getWidth() * (float) i / 40.0f, w.getY() + w.getHeight() * (0.86f - 0.05f * std::sin ((float) i * 0.33f + 1.0f) - 0.025f * std::sin ((float) i * 0.9f)));
        hills.lineTo (w.getBottomRight());
        hills.closeSubPath();
        g.setColour (rgb (0x231b4a));
        g.fillPath (hills);
    }

    const auto curtain = [&] (float from, float to)
    {
        constexpr int folds = 5;
        const auto d = (to - from) / (float) folds, top = w.getY() - 4.0f * frame, foot = w.getBottom() + 3.0f * frame;
        for (int i = 0; i < folds; ++i)
        {
            const auto x = from + (float) i * d;
            juce::ColourGradient cloth (rgb (0x6d2417), x, 0.0f, rgb (0x7a2b18), x + d, 0.0f, false);
            cloth.addColour (0.45, rgb (0xc05a22));
            juce::Path p;
            p.startNewSubPath (x, top);
            p.lineTo (x + d, top);
            p.lineTo (x + d, foot);
            p.quadraticTo (x + 0.5f * d, foot + 1.4f * frame, x, foot);
            p.closeSubPath();
            g.setGradientFill (cloth);
            g.fillPath (p);
        }
    };
    constexpr float cloth = 21.0f;
    curtain (w.getX() - frame - cloth, w.getX() - frame + 5.0f);
    curtain (w.getRight() + frame - 5.0f, w.getRight() + frame + cloth);
    g.setColour (rgb (0xe0a33f));
    g.fillRect (w.getX() - 31.0f, w.getY() - 22.5f, w.getWidth() + 62.0f, 4.8f);
    for (const auto x : { w.getX() - 31.0f, w.getRight() + 31.0f })
        disc (g, { x, w.getY() - 20.1f }, 4.6f);
}

/** The sideboard, with records at one end and a plant at the other. */
void drawFurniture (juce::Graphics& g)
{
    juce::ColourGradient wood (rgb (0x8a4a22), 0.0f, board, rgb (0x4a2313), 0.0f, height, false);
    wood.addColour (0.2, rgb (0x6e3619));
    g.setGradientFill (wood);
    g.fillRect (0.0f, board, width, height - board);
    Dice dice (7);
    for (int i = 0; i < 26; ++i)
    {
        const auto y = board + 6.0f + dice() * (height - board - 6.0f), turn = dice() * twoPi, length = 60.0f + dice() * 190.0f, x = dice() * width - 30.0f;
        juce::Path grain;
        grain.startNewSubPath (x, y + 1.1f * std::sin (turn));
        for (int k = 1; k <= 18; ++k)
            grain.lineTo (x + length * (float) k / 18.0f, y + 1.1f * std::sin (turn + (float) k * 0.42f));
        g.setColour (rgb (dice() < 0.5f ? 0x2b120a : 0xc07a3c, 0.24f));
        g.strokePath (grain, juce::PathStrokeType (0.8f));
    }
    g.setColour (rgb (0xd98d4a));
    g.fillRect (0.0f, board, width, 1.6f);
    g.setColour (rgb (0x2b120a, 0.4f));
    g.fillRect (0.0f, board + 6.5f, width, 2.0f);
    for (const auto x : { 144.0f, 382.0f, 575.0f })
    {
        g.setColour (rgb (0x2b120a, 0.53f));
        g.fillRect (x - 0.8f, board + 8.5f, 1.6f, height - board);
        g.setColour (rgb (0xc98a4c));
        g.fillRect (x - 10.0f, board + 17.0f, 3.2f, 10.0f);
        g.fillRect (x + 7.0f, board + 17.0f, 3.2f, 10.0f);
    }

    static constexpr std::array<juce::uint32, 14> spines { 0xe0a33f, 0xf0e0bd, 0xb3391f, 0x2f8f88, 0x7d2b1d, 0xdd6b2a, 0xf0e0bd, 0x31507f, 0xa8431f, 0xe0a33f, 0x4b2a55, 0xdd6b2a, 0x2f8f88, 0xb3391f };
    auto x = 30.0f;
    for (const auto s : spines)
    {
        const auto thick = 3.3f + 2.4f * dice(), high = 53.0f - 2.2f * dice();
        g.setColour (rgb (s));
        g.fillRect (x, board - high, thick, high);
        g.setColour (juce::Colours::black.withAlpha (0.2f));
        g.fillRect (x + thick - 0.9f, board - high, 0.9f, high);
        x += thick + 0.4f;
    }

    constexpr float plantX = 597.0f, pot = 31.0f;
    for (int i = 0; i < 9; ++i)
    {
        const auto n = (float) (i - 4), lean = n * 0.16f + 0.05f * (dice() - 0.5f), length = 92.0f - 6.5f * std::abs (n) * (1.0f + 0.5f * dice());
        const Pt root (plantX + 2.2f * n, board - pot + 2.0f), tip (plantX + std::sin (lean) * length, board - pot - std::cos (lean) * length), middle = (root + tip) / 2.0f;
        juce::Path leaf, vein;
        leaf.startNewSubPath (root.translated (-4.2f, 0.0f));
        leaf.quadraticTo (middle.translated (-7.5f, 0.0f), tip);
        leaf.quadraticTo (middle.translated (7.5f, 0.0f), root.translated (4.2f, 0.0f));
        leaf.closeSubPath();
        g.setColour (rgb (i % 2 != 0 ? 0x2c5b43 : 0x3c7551));
        g.fillPath (leaf);
        vein.startNewSubPath (root);
        vein.quadraticTo (middle, tip);
        g.setColour (rgb (0x9ab86a, 0.4f));
        g.strokePath (vein, juce::PathStrokeType (0.8f));
    }
    juce::ColourGradient clay (rgb (0xf0a03c), plantX - 22.0f, 0.0f, rgb (0x93351c), plantX + 22.0f, 0.0f, false);
    clay.addColour (0.5, rgb (0xdd6b2a));
    juce::Path p;
    p.startNewSubPath (plantX - 22.0f, board - pot);
    p.lineTo (plantX + 22.0f, board - pot);
    p.lineTo (plantX + 16.0f, board);
    p.lineTo (plantX - 16.0f, board);
    p.closeSubPath();
    g.setGradientFill (clay);
    g.fillPath (p);
}

//==============================================================================
/** The room, dark and lit by both lamps. Light adds to what's there, so it has to be worked out point by point. It's kept as two pictures, and each new one is
    mixed out of them by hand: laying one over the other see-through would take ten times as long. */
class Room
{
public:
    void make (float newScale)
    {
        scale = newScale;
        shown = -1;
        const auto w = (int) std::ceil (width * scale), h = (int) std::ceil (height * scale);
        const auto blank = [w, h] { return juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType()); };
        auto room = blank();
        {
            juce::Graphics g (room);
            g.addTransform (juce::AffineTransform::scale (scale));
            drawWall (g);
            drawWindow (g);
            drawFurniture (g);
        }
        dark = blank();
        bright = blank();
        shine (room, dark, 0.0f);
        shine (room, bright, 1.0f);
        now = blank();
    }
    bool isMadeFor (float wanted) const { return juce::approximatelyEqual (scale, wanted); }

    /** burning: 0 with both lamps off, 1 as bright as they get. */
    void draw (juce::Graphics& g, float burning)
    {
        if (const auto wanted = juce::roundToInt (1000.0f * upTo1 (burning)); std::exchange (shown, wanted) != wanted)
        {
            const juce::Image::BitmapData from (dark, juce::Image::BitmapData::readOnly), to (bright, juce::Image::BitmapData::readOnly), out (now, juce::Image::BitmapData::writeOnly);
            const auto second = (unsigned) juce::roundToInt (256.0f * upTo1 (burning)), first = 256u - second;
            for (int y = 0; y < now.getHeight(); ++y)
            {
                const auto *p = from.getLinePointer (y), *q = to.getLinePointer (y);
                auto* r = out.getLinePointer (y);
                for (int i = 0; i < 4 * now.getWidth(); ++i)
                    r[i] = (juce::uint8) ((p[i] * first + q[i] * second + 128u) >> 8);
            }
        }
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality); // (just the pixels that are wanted)
        g.drawImageTransformed (now, juce::AffineTransform::scale (1.0f / scale));
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    }

private:
    void shine (const juce::Image& room, juce::Image& picture, float burning) const
    {
        static constexpr std::array<std::array<float, 3>, 2> light { std::array<float, 3> { 1.0f, 0.52f, 0.25f }, { 0.13f, 0.84f, 0.86f } }; // a warm one and a cool one
        const juce::Image::BitmapData from (room, juce::Image::BitmapData::readOnly), to (picture, juce::Image::BitmapData::writeOnly);
        juce::uint32 grain = 5;
        for (int y = 0; y < picture.getHeight(); ++y)
        {
            const auto* in = reinterpret_cast<const juce::PixelARGB*> (from.getLinePointer (y));
            auto* out = reinterpret_cast<juce::PixelARGB*> (to.getLinePointer (y));
            const auto py = ((float) y + 0.5f) / scale;
            for (int x = 0; x < picture.getWidth(); ++x)
            {
                const auto px = ((float) x + 0.5f) / scale;
                const bool isNight = window.contains (px, py); // the lamps don't light the sky
                std::array<float, 3> falls { 0.40f, 0.36f, 0.47f }, air {};
                for (size_t n = 0; n < lampX.size() && ! isNight; ++n)
                {
                    const auto dx = px - lampX[n], dy = (py - (board - 0.58f * tall)) * 0.9f, away = std::sqrt (dx * dx + dy * dy) / 190.0f;
                    const auto reach = burning * std::exp (-3.1f * away * away);
                    // and on the wood, where the lamp stands
                    const auto wood = py > board ? burning * std::exp (-juce::square (dx / 52.0f) - juce::square ((py - board) / 15.0f)) : 0.0f;
                    for (size_t c = 0; c < 3; ++c)
                    {
                        falls[c] += light[n][c] * (0.95f * reach + 0.9f * wood) + 0.17f * burning;
                        air[c] += light[n][c] * (74.0f * reach * reach + 40.0f * wood);
                    }
                }
                if (isNight)
                    falls = { 0.96f, 0.96f, 0.98f };
                grain = grain * 1664525u + 1013904223u; // (so that one can't see the steps in it)
                const auto rough = (float) (grain >> 16) / 65536.0f;
                const auto seen = [&] (juce::uint8 v, size_t c) { return (juce::uint8) juce::jlimit (0.0f, 255.0f, (float) v * falls[c] + air[c] + rough); };
                out[x].setARGB (255, seen (in[x].getRed(), 0), seen (in[x].getGreen(), 1), seen (in[x].getBlue(), 2));
            }
        }
    }

    juce::Image dark, bright, now;
    int shown = -1; // how bright it is in `now`, in thousandths
    float scale = 0.0f;
};

//==============================================================================
/** The liquid in one lamp and the wax in it, worked out point by point: where enough wax comes together it's one piece. */
class Glass
{
public:
    struct Blob { float x, y, r, strength; }; // on the picture

    void draw (juce::Graphics& g, const Colours& colours, float atX, const std::vector<Blob>& wax, float power, float shines, float cloudy, P::Hear hears, float scale)
    {
        const Rect area (atX - glassHalf * tall, board - glassTop * tall, 2.0f * glassHalf * tall, (glassTop - glassFoot) * tall);
        const auto fine = juce::jlimit (1.0f, 2.5f, scale);
        const auto w = juce::roundToInt (area.getWidth() * fine), h = juce::roundToInt (area.getHeight() * fine);
        if (image.getWidth() != w || image.getHeight() != h)
        {
            image = juce::Image (juce::Image::ARGB, w, h, true, juce::SoftwareImageType());
            amount.assign ((size_t) (w * h), 0.0f);
            thick = amount;
        }
        std::fill (amount.begin(), amount.end(), 0.0f);
        for (const auto& b : wax)
        {
            const auto reach = 1.9f * b.r * fine, x = (b.x - area.getX()) * fine, y = (b.y - area.getY()) * fine, scaled = 1.0f / (reach * reach);
            const auto x0 = juce::jmax (0, (int) std::floor (x - reach)), x1 = juce::jmin (w - 1, (int) std::ceil (x + reach)), y0 = juce::jmax (0, (int) std::floor (y - reach)), y1 = juce::jmin (h - 1, (int) std::ceil (y + reach));
            for (int j = y0; j <= y1; ++j)
            {
                auto* row = amount.data() + j * w;
                const auto down = juce::square ((float) j - y) * scaled;
                for (int i = x0; i <= x1; ++i)
                {
                    const auto d = juce::jmax (0.0f, 1.0f - down - juce::square ((float) i - x) * scaled);
                    row[i] += b.strength * d * d * d;
                }
            }
        }
        for (size_t i = 0; i < amount.size(); ++i)
            thick[i] = 1.5f * amount[i] / (0.5f + amount[i]); // for the light

        const auto foot = parts (colours.foot), middle = parts (colours.middle), top = parts (colours.top), lightest = parts (colours.bright), lit = parts (colours.wax), shade = parts (colours.shade);
        const auto reach = juce::jmax (2, juce::roundToInt (0.017f * tall * fine));
        const auto solid = hears == P::throughIt ? 0.74f : 1.0f, liquidity = (hears == P::inside ? 0.52f : 1.0f) * power;
        const juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
        for (int j = 0; j < h; ++j)
        {
            const auto v = (float) j / (float) h, low = v * v, upper = juce::jmin (1.0f, 2.0f * v), lower = juce::square (juce::jmax (0.0f, 2.0f * v - 1.0f));
            std::array<float, 3> liquid {};
            for (size_t c = 0; c < 3; ++c)
                liquid[c] = (between (between (top[c], middle[c], upper), foot[c], lower) * liquidity + 190.0f * cloudy * power) / (1.0f + cloudy);
            const auto *row = amount.data() + j * w, *above = thick.data() + juce::jmax (0, j - reach) * w, *below = thick.data() + juce::jmin (h - 1, j + reach) * w;
            auto* out = reinterpret_cast<juce::PixelARGB*> (pixels.getLinePointer (j));
            for (int i = 0; i < w; ++i)
            {
                auto colour = liquid;
                if (const auto edge = upTo1 ((row[i] - 0.3f) / 0.075f) * solid; edge > 0.0f)
                {
                    const auto under = upTo1 (0.4f + 0.62f * (above[i] - below[i]) + 0.16f * low), soft = upTo1 (1.9f * (under - 0.46f)), hot = soft * soft * (3.0f - 2.0f * soft) * shines, body = juce::jmin (1.0f, 1.7f * under);
                    for (size_t c = 0; c < 3; ++c)
                        colour[c] = between (colour[c], between (between (shade[c], lit[c], body), lightest[c], hot) * (0.12f + 0.9f * juce::jmin (1.08f, power)), edge);
                }
                out[i].setARGB (255, (juce::uint8) juce::jlimit (0.0f, 255.0f, colour[0]), (juce::uint8) juce::jlimit (0.0f, 255.0f, colour[1]), (juce::uint8) juce::jlimit (0.0f, 255.0f, colour[2]));
            }
        }
        g.setOpacity (1.0f);
        g.drawImage (image, area);

        juce::ColourGradient round (juce::Colours::black.withAlpha (0.42f), area.getX(), 0.0f, juce::Colours::black.withAlpha (0.48f), area.getRight(), 0.0f, false);
        round.addColour (0.2, juce::Colours::transparentBlack);
        round.addColour (0.8, juce::Colours::transparentBlack);
        g.setGradientFill (round);
        g.fillRect (area);
    }

private:
    juce::Image image;
    std::vector<float> amount, thick;
};

//==============================================================================
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), sceneHeight)
    {
        for (auto& side : lampsNow)
            side.place.fill (0.1f);
        juce::ColourGradient brass (rgb (0x5d3413), 0.0f, 0.0f, rgb (0x4a260f), 1.0f, 0.0f, false);
        for (const auto& [at, c] : std::initializer_list<std::pair<double, juce::uint32>> { { 0.2, 0xc98f3e }, { 0.36, 0xffe9b0 }, { 0.5, 0xd89c45 }, { 0.78, 0x8a5420 } })
            brass.addColour (at, rgb (c));
        for (size_t n = 0; n < lampX.size(); ++n)
        {
            glassShapes[n] = partOfLamp (lampGlass, lampX[n]);
            metals[n] = partOfLamp (lampFoot, lampX[n]);
            metals[n].addPath (partOfLamp (lampCap, lampX[n]));
            brasses[n] = brass;
            brasses[n].point1 = { lampX[n] - 0.16f * tall, 0.0f };
            brasses[n].point2 = { lampX[n] + 0.16f * tall, 0.0f };
        }
    }

    void move (const Moment& m) override
    {
        const auto t = (float) m.seconds;
        strums.read (m.light, P::strumsAt, m.isTwin, [this] (float, float force, float)
        {
            flash = juce::jmax (flash, 0.4f + 0.6f * force);
            if (ear <= 0.0f)
                ear = 1.0f;
        });
        flash *= std::exp (-5.0f * t);
        ear = juce::jmax (0.0f, ear - 3.2f * t);
        apart = m.knob (P::apart);
        glow = m.knob (P::glow);
        hears = (P::Hear) rotaryIndex (m.knob (P::hear), 3);
        if (! m.on)
        {
            // Switched off, the lamps go out and the wax sinks to the foot. Only the moon is left, and she gets full. It always ends in the very same picture.
            const auto most = isNew ? 1.0f : t;
            step (awake, 0.0f, 3.0f * most);
            step (moon, 0.5f, 1.6f * most);
            step (flash, 0.0f, 3.0f * most);
            step (cloudy, 0.0f, 3.5f * most);
            step (puffed, 0.0f, 3.5f * most);
            step (swing, 0.0f, 3.5f * most);
            step (hop, 0.0f, 90.0f * most);
            for (auto& lamp : lampsNow)
                for (auto& place : lamp.place)
                    step (place, -0.06f, 3.5f * most);
            shaking = ear = leap = 0.0f;
            hasHopped = false;
            isNew = false;
            return;
        }
        if (isNew)
            awake = 1.0f;
        step (awake, 1.0f, 3.0f * t);

        time += m.seconds;
        for (size_t side = 0; side < lampsNow.size(); ++side)
        {
            auto& lamp = lampsNow[side];
            for (int j = 0; j < P::numParts; ++j)
            {
                const auto to = m.light (P::placeAt + (int) side * P::numParts + j);
                auto& place = lamp.place[(size_t) j];
                // (when the wax goes back to the foot in silence, it glides there)
                place = isNew || j >= P::numPieces || std::abs (to - place) < 0.16f ? to : place + (to - place) * juce::jmin (1.0f, 5.0f * t);
            }
            for (int i = 0; i < P::numPieces; ++i)
            {
                lamp.round[(size_t) i] = m.light (P::roundAt + (int) side * P::numPieces + i);
                lamp.size[(size_t) i] = m.light (P::sizeAt + (int) side * P::numPieces + i);
            }
            for (int i = 0; i < P::numDrops; ++i)
                lamp.loose[(size_t) i] = m.light (P::looseAt + (int) side * P::numDrops + i);
        }
        pieces = juce::jmax (1.0f, m.light (P::many));
        const auto bulb = m.knob (P::bulb);
        burning += ((bulb > 0.02f ? between (0.5f, m.light (P::brightness), bulb) : 0.5f) - burning) * juce::jmin (1.0f, 14.0f * t);

        const auto shaken = m.light (P::shakenBy);
        const bool isHeld = m.knob (P::shake) >= 0.5f && shaken > 0.5f;
        cloudy = shaken;
        shaking = isHeld ? 1.0f : 0.0f;
        ease (puffed, shaken > 0.15f ? 1.0f : 0.0f, 7.0f * t);
        if (isHeld && ! hasHopped)
            leap = 85.0f; // the cat didn't expect that
        hasHopped = isHeld;
        hop = juce::jmax (0.0f, hop + leap * t);
        leap = hop > 0.0f ? leap - 330.0f * t : 0.0f;

        turn = m.light (P::commonRound);
        const auto seconds = m.light (P::roundTime);
        auto goes = seconds > 3.5f ? turn - moon : t / 3.5f; // (any faster and she would flicker)
        goes -= std::round (goes);
        moon += isNew ? goes : juce::jlimit (-2.0f * t, 2.0f * t, goes);
        moon -= std::floor (moon);
        isNew = false;
        ease (swing, std::cos (twoPi * turn) * (seconds > 0.9f ? 1.0f : 0.35f), 20.0f * t);
    }

private:
    //==============================================================================
    void drawBehind (juce::Graphics& g) override
    {
        // (This is called once for every size. From any closer than four times life-size the light needn't get sharper.)
        scale = juce::jmin (4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (! room.isMadeFor (scale))
            room.make (scale);
        room.draw (g, 0.0f);
    }

    void drawMoving (juce::Graphics& g) override
    {
        const auto power = awake * (0.55f + 0.24f * burning + 0.42f * flash);
        room.draw (g, power);
        drawMoon (g);
        for (size_t n = 0; n < lampX.size(); ++n)
            drawLamp (g, n);
        drawCat (g);
        drawWords (g);
    }

    /** She goes through her phases as the wax goes up and down, and is full when it's at the top. */
    void drawMoon (juce::Graphics& g) const
    {
        const juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (window.toNearestInt());
        const auto full = 0.5f - 0.5f * std::cos (twoPi * moon), edge = std::cos (twoPi * moon), side = moon < 0.5f ? 1.0f : -1.0f;
        g.setOpacity (0.2f + 0.7f * full);
        g.drawImage (halo, Rect (8.0f * moonSize, 8.0f * moonSize).withCentre (moonAt));
        g.setColour (rgb (0x39377f));
        disc (g, moonAt, moonSize);
        juce::Path lit;
        lit.addCentredArc (moonAt.x, moonAt.y, moonSize, moonSize, 0.0f, 0.0f, side * pi, true);
        lit.addCentredArc (moonAt.x, moonAt.y, juce::jmax (0.01f, std::abs (edge)) * moonSize, moonSize, 0.0f, side * pi, edge > 0.0f ? 0.0f : side * twoPi, false);
        lit.closeSubPath();
        g.setColour (rgb (0xfff1cd));
        g.fillPath (lit);
        g.setColour (rgb (0xe9cfa0).interpolatedWith (rgb (0x6e5f58), 1.0f - 0.85f * awake));
        g.fillRect (window.getCentreX() - 1.6f, window.getY(), 3.2f, window.getHeight());
        g.fillRect (window.getX(), window.getY() + 0.5f * window.getHeight(), window.getWidth(), 3.2f);
    }

    void drawLamp (juce::Graphics& g, size_t n)
    {
        const auto x = lampX[n];
        const auto& lamp = lampsNow[n];
        const auto split = upTo1 (2.0f * apart), stuck = 1.0f - upTo1 (4.0f * apart), loose = upTo1 (2.0f * apart - 1.0f), t = (float) std::fmod (time, 4000.0);
        const auto heightOf = [] (float place) { return board - tall * (glassTop - (glassTop - glassFoot) * (0.94f - 0.86f * place)); };

        blobs.clear();
        for (int i = -2; i <= 2; ++i) // what stays at the foot, and that's all of it with the lamp off
            blobs.push_back ({ x + (float) i * 0.042f * tall, heightOf (-0.052f) + awake * 0.9f * std::sin (0.8f * t + 1.7f * (float) i), between (0.066f, 0.056f, awake) * tall, 0.95f });
        const auto big = 0.064f * tall * std::pow (4.0f / pieces, 0.2f), left = 1.0f - 0.8f * upTo1 (1.5f * cloudy - 0.5f);
        for (int i = 0; i < P::numPieces; ++i)
        {
            const auto here = upTo1 (pieces - (float) i) * left * awake;
            if (here < 0.02f)
                continue;
            // They rise in the middle and sink along the glass. And a lump is a handful of pieces that stick together, never a smooth oval.
            const auto round = twoPi * lamp.round[(size_t) i], sinks = juce::jmax (0.0f, -std::sin (round)) * split, k = (float) i, third = (float) (i % 3);
            const auto aside = (i % 2 != 0 ? 1.0f : -1.0f) * (0.012f + 0.036f * sinks) + std::sin (0.5f * t + 2.4f * k) * (0.006f + 0.03f * stuck);
            const auto off = stuck * (0.062f * std::sin (2.1f * k + 0.37f * t) + 0.03f * third * std::sin (round));
            blobs.push_back ({ x + aside * tall, heightOf (lamp.place[(size_t) i]) + off * tall, big * std::sqrt (between (1.0f, lamp.size[(size_t) i], loose) * here) * (1.0f - stuck * (0.1f + 0.13f * third)), 1.0f });
        }
        for (int i = 0; i < P::numDrops; ++i)
            if (const auto free = juce::jmin (1.0f, 3.0f * lamp.loose[(size_t) i]); free > 0.03f && cloudy > 0.0f)
                blobs.push_back ({ x + std::sin (2.4f * (float) i + t * (1.5f + (float) (i % 3))) * 0.068f * tall, heightOf (lamp.place[(size_t) (P::numPieces + i)]), tall * (0.018f + 0.006f * (float) (i % 3)) * std::sqrt (free), 1.0f });

        const juce::Graphics::ScopedSaveState state (g);
        if (shaking > 0.0f)
            g.addTransform (juce::AffineTransform::rotation (shaking * 0.035f * std::sin (53.0f * t + (float) n), x, board).translated (shaking * 3.0f * std::sin (71.0f * t + 2.0f * (float) n), 0.0f));
        {
            const juce::Graphics::ScopedSaveState inGlass (g);
            g.reduceClipRegion (glassShapes[n]);
            glasses[n].draw (g, lampColours[n], x, blobs, 0.2f + awake * (0.62f + 0.3f * burning + 0.25f * flash), 0.35f + 0.65f * glow, 0.3f * upTo1 (1.3f * cloudy), hears, scale);
        }
        g.setColour (juce::Colours::white.withAlpha (0.14f + 0.24f * awake));
        g.drawLine (x - 0.083f * tall, board - 0.4f * tall, x - 0.05f * tall, board - 0.86f * tall, 1.7f);
        auto brass = brasses[n];
        if (awake < 1.0f)
            for (int i = 0; i < brass.getNumColours(); ++i)
                brass.setColour (i, brass.getColour (i).interpolatedWith (rgb (0x1f1216), 0.5f * (1.0f - awake)));
        g.setGradientFill (brass);
        g.fillPath (metals[n]);
    }

    /** From behind, looking at the moon. Its tail hangs down and swings with the wax. */
    void drawCat (juce::Graphics& g) const
    {
        const auto c = catTall, x = catAt.x, y = catAt.y - hop, breath = 1.0f + 0.012f * awake * std::sin (1.9f * (float) std::fmod (time, 4000.0));
        const auto hx = x + 0.02f * c, hy = y - 0.75f * c * breath, hr = 0.19f * c, flat = 0.6f * puffed, twitch = ear > 0.0f ? std::sin (ear * pi) : 0.0f;

        juce::Path whiskers;
        for (const float e : { -1.0f, 1.0f })
            for (const float k : { -0.12f, 0.05f, 0.22f })
            {
                whiskers.startNewSubPath (hx + 0.8f * e * hr, hy + hr * (0.32f + 0.5f * k));
                whiskers.quadraticTo (hx + 1.35f * e * hr, hy + hr * (0.26f + k), hx + 1.72f * e * hr, hy + hr * (0.3f + 2.2f * k));
            }
        g.setColour (rgb (0xffe9c4, 0.3f));
        g.strokePath (whiskers, juce::PathStrokeType (0.7f));

        juce::Path body;
        body.startNewSubPath (x - 0.27f * c, y);
        body.cubicTo (x - 0.42f * c, y - 0.1f * c, x - 0.36f * c, y - 0.36f * c, x - 0.19f * c, y - 0.5f * c * breath);
        body.quadraticTo (x - 0.12f * c, y - 0.56f * c, x - 0.1f * c, y - 0.62f * c);
        body.lineTo (x + 0.14f * c, y - 0.62f * c);
        body.quadraticTo (x + 0.14f * c, y - 0.56f * c, x + 0.2f * c, y - 0.5f * c * breath);
        body.cubicTo (x + 0.37f * c, y - 0.36f * c, x + 0.42f * c, y - 0.1f * c, x + 0.27f * c, y);
        body.closeSubPath();
        body.addEllipse (Rect (2.16f * hr, 1.88f * hr).withCentre ({ hx, hy }));
        for (const float e : { -1.0f, 1.0f })
        {
            const auto up = e > 0.0f ? twitch : 0.0f;
            const Pt outer (hx + 0.98f * e * hr, hy - 0.3f * hr), tip (hx + e * hr * (0.98f + 0.42f * flat + 0.16f * up), hy - hr * (1.62f - 1.05f * flat - 0.14f * up)), inner (hx + 0.2f * e * hr, hy - 0.86f * hr);
            const auto& first = e > 0.0f ? inner : outer;
            const auto& last = e > 0.0f ? outer : inner;
            body.startNewSubPath (first);
            body.lineTo (tip);
            body.lineTo (last);
            body.closeSubPath();
        }

        const auto thick = c * (0.075f + 0.07f * puffed), sway = 0.16f * c * swing;
        const auto tail = [&] (float aside)
        {
            juce::Path p;
            p.startNewSubPath (x + 0.2f * c + aside, y - 0.05f * c);
            p.cubicTo (x + 0.34f * c + aside, y + 0.06f * c, x + 0.3f * c + 0.5f * sway + aside, y + 0.24f * c, x + 0.27f * c + sway + aside, y + 0.36f * c);
            return p;
        };
        const juce::PathStrokeType brush (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (rgb (0x1a0d16));
        g.strokePath (tail (0.0f), brush);
        g.fillPath (body);

        // the light of the two lamps on its fur
        const auto fur = [&] (juce::uint32 colour, float from, float to, float strength)
        {
            juce::ColourGradient rim (rgb (colour, strength), x + from * c, 0.0f, rgb (colour, 0.0f), x + to * c, 0.0f, false);
            rim.addColour (0.35, rgb (colour, 0.28f * strength));
            g.setGradientFill (rim);
            g.fillPath (body);
        };
        fur (lampColours[0].rim, -0.36f, -0.1f, awake * (0.5f + 0.35f * flash));
        fur (lampColours[1].rim, 0.36f, 0.1f, awake * (0.5f + 0.35f * flash));
        g.setColour (rgb (0x3fa79a, 0.33f * awake));
        g.strokePath (tail (0.3f * thick), juce::PathStrokeType (0.22f * thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawWords (juce::Graphics& g) const
    {
        g.setFont (style().font (13.0f));
        const auto say = [&] (const char* text, Rect at, juce::Justification where)
        {
            g.setColour (rgb (0x2a0f10, 0.75f));
            g.drawText (text, at.translated (0.0f, 1.0f), where, false);
            g.setColour (rgb (0xffe9c4, 0.55f + 0.45f * awake));
            g.drawText (text, at, where, false);
        };
        say ("left ear", Rect (80.0f, 16.0f).withCentre ({ lampX[0], board + 20.0f }), juce::Justification::centred);
        say ("right ear", Rect (80.0f, 16.0f).withCentre ({ lampX[1], board + 20.0f }), juce::Justification::centred);
        say ("treble", Rect (191.0f, 62.0f, 42.0f, 16.0f), juce::Justification::centredRight);
        say ("bass", Rect (181.0f, 128.0f, 42.0f, 16.0f), juce::Justification::centredRight);
    }

    //==============================================================================
    struct Lamp
    {
        std::array<float, (size_t) P::numParts> place {};
        std::array<float, (size_t) P::numPieces> round {}, size {};
        std::array<float, (size_t) P::numDrops> loose {};
    };
    std::array<Lamp, 2> lampsNow;
    std::array<juce::Path, 2> glassShapes, metals;
    std::array<juce::ColourGradient, 2> brasses;
    std::array<Glass, 2> glasses;
    std::vector<Glass::Blob> blobs;
    Room room;
    P::Strums::Reader strums;

    double time = 0.0;
    float scale = 1.0f;
    bool isNew = true, hasHopped = false;
    float awake = 1.0f, burning = 0.5f, flash = 0.0f;   // whether it's on, the bulb, and a strum just now
    float pieces = 4.0f, apart = 0.0f, glow = 0.4f;
    P::Hear hears = P::around;
    float cloudy = 0.0f, shaking = 0.0f;
    float turn = 0.0f, moon = 0.2f, swing = 0.0f;
    float ear = 0.0f, puffed = 0.0f, hop = 0.0f, leap = 0.0f; // the cat's

    const juce::Image halo = []
    {
        juce::Image image (juce::Image::ARGB, 128, 128, true);
        juce::ColourGradient light (juce::Colour (0xaafff3d0), 64.0f, 64.0f, juce::Colour (0x00fff3d0), 128.0f, 64.0f, true);
        light.addColour (0.3, juce::Colour (0x33fff3d0));
        juce::Graphics g (image);
        g.setGradientFill (light);
        g.fillEllipse (Rect (128.0f, 128.0f));
        return image;
    }();
};
} // namespace

std::unique_ptr<juce::Component> makeWaxAndWaneFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::wax, P::heat, P::rise, P::height, P::apart, P::glow, P::bulb, P::lamps, P::mix, P::volume };
    l.keys = { { P::hear, 186, 70, { 70, 78, 70 } } };
    l.hold = P::shake;
    l.pose = 2.2;
    return std::make_unique<LivingFace> (p, slot, "waxandwane", style(), std::move (l), std::make_unique<Scene>());
}

void drawWaxAndWaneBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Shake"); }
} // namespace pe
