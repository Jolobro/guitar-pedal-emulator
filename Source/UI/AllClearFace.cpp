#include "OriginalFaces.h"
#include "LivingFace.h"
#include "Pedals/AllClear.h"

#include <BinaryData.h>

namespace pe
{
namespace
{
using P = AllClear;
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

const LivingStyle& style()
{
    static const LivingStyle s = []
    {
        LivingStyle l;
        l.enamelTop = juce::Colour (0xffd13a22);
        l.enamelBottom = juce::Colour (0xffa92412);
        l.edge = juce::Colour (0xff6d1308);
        l.ink = juce::Colour (0xfffff3d6);
        l.softInk = juce::Colour (0xffffd9bd);
        l.key = juce::Colour (0xff7d1a0d);
        l.keyInk = juce::Colour (0xfffff3d6);
        l.knob = juce::Colour (0xff1d2a30);
        l.cap = juce::Colour (0xff3a4c55);
        l.pointer = juce::Colour (0xfffff3d6);
        l.track = juce::Colour (0xff7d190b);
        l.arc = juce::Colour (0xffffd98a);
        l.nameInk = juce::Colour (0xff1d2a30);
        l.nameShade = juce::Colour (0x99f6edc8);
        l.typeface = "DIN Alternate";
        l.typefaceStyle = juce::Font::bold;
        l.nameSize = 14.5f;
        l.settingSize = 13.0f;
        l.lettering = BinaryData::name_allclear_png;
        l.letteringSize = BinaryData::name_allclear_pngSize;
        return l;
    }();
    return s;
}

constexpr int sceneHeight = 248;
constexpr float width = (float) livingSceneWidth, height = (float) sceneHeight;
constexpr float pi = juce::MathConstants<float>::pi;

const juce::Colour red (0xffc42d18), night (0xff1d2a30), lamp (0xffffd98a);

float between (float a, float b, float t) { return a + (b - a) * t; }
float upTo1 (float v) { return juce::jlimit (0.0f, 1.0f, v); }

//==============================================================================
/** Where each siren stands: how far across, how high its head is, its size, and the row of houses it stands behind. The nearest is in the
    middle, and the others are on the side that they're heard from. */
struct Post { float x, y, size; int behind; juce::uint32 colour; };
constexpr std::array<Post, (size_t) P::numSirens> posts { Post { 318.0f, 84.0f, 0.95f, 2, 0xff1a2930 },  Post { 112.0f, 104.0f, 0.62f, 2, 0xff2b3e47 }, Post { 548.0f, 100.0f, 0.56f, 2, 0xff2b3e47 },
                                                          Post { 452.0f, 113.0f, 0.44f, 1, 0xff43575e }, Post { 214.0f, 116.0f, 0.40f, 1, 0xff43575e }, Post { 604.0f, 118.0f, 0.38f, 1, 0xff43575e } };

/** A row of houses: its highest and lowest roofs, how wide a house is, the colour of the walls up by the roofs and
    down in the morning mist, and of the light on the edges of the roofs. */
struct Row { float highest, lowest, wide; juce::uint32 colour, mist, edge; int seed; };
constexpr std::array<Row, 3> rows { Row { 148.0f, 184.0f, 33.0f, 0xff8a9a97, 0xffa9ab97, 0xffd9cfa6, 21 }, Row { 178.0f, 206.0f, 44.0f, 0xff546a72, 0xff6d7f80, 0xff93a094, 8 }, Row { 202.0f, 224.0f, 58.0f, 0xff22343e, 0xff1d2c35, 0xff4a6068, 5 } };
constexpr int rowsTop = 128; // nothing of a house is higher

/** One row's houses, all in one shape: flat roofs and gables, with a chimney here and there. Where a siren stands behind them there's a flat
    roof. windows: every place where there could be one. */
juce::Path housesIn (int which, std::vector<Rect>* windows = nullptr)
{
    const auto& row = rows[(size_t) which];
    std::vector<float> flats;
    for (const auto& post : posts)
        if (post.behind == which)
            flats.push_back (post.x - 0.4f * row.wide);
    std::sort (flats.begin(), flats.end());

    juce::Random dice (row.seed);
    juce::Path houses;
    size_t next = 0;
    for (float x = -14.0f; x < width + 14.0f;)
    {
        auto w = row.wide * (0.6f + 0.8f * dice.nextFloat());
        auto roof = between (row.highest, row.lowest, dice.nextFloat());
        const auto kind = dice.nextFloat();
        bool isFlat = kind > 0.55f, hasChimney = kind > 0.3f;
        if (next < flats.size() && x + w > flats[next])
        {
            if (const auto room = flats[next] - x; room > 9.0f)
                w = room;
            else
            {
                w = 0.8f * row.wide + room;
                roof = between (row.highest, row.lowest, 0.45f);
                isFlat = true;
                hasChimney = false;
                ++next;
            }
        }
        houses.addRectangle (Rect (x, roof, w + 0.7f, height - roof));
        if (! isFlat)
            houses.addTriangle (x - 2.0f, roof + 0.5f, x + 0.5f * w, roof - 0.36f * w, x + w + 2.0f, roof + 0.5f);
        if (hasChimney)
            houses.addRectangle (Rect (x + 0.68f * w, roof - 0.3f * w - 3.0f, juce::jmax (3.0f, 0.13f * w), 0.34f * w + 3.0f));
        if (windows != nullptr)
            for (float v = roof + 8.0f; v < height - 9.0f; v += 12.5f)
                for (float u = x + 6.0f; u < x + w - 8.0f; u += 10.5f)
                    windows->push_back ({ u, v, 4.0f, 6.0f });
        x += w;
    }
    return houses;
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
/** Rooftops at first light, with up to six sirens. What they do is what the pedal does: how high they sing and how loud, and where their
    horns point. A line across the sky writes down the note you play and where the first siren has got to. */
class Scene final : public LivingScene
{
public:
    Scene() : LivingScene (style(), sceneHeight)
    {
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            town[(size_t) i] = std::make_unique<PanelPicture> ([i] (juce::Graphics& g)
            {
                const auto& row = rows[(size_t) i];
                g.addTransform (juce::AffineTransform::translation (0.0f, (float) -rowsTop));
                const auto houses = housesIn (i);
                g.setColour (juce::Colour (row.edge));
                g.fillPath (houses);
                g.setGradientFill (juce::ColourGradient (juce::Colour (row.colour), 0.0f, row.highest, juce::Colour (row.mist), 0.0f, row.lowest + 26.0f, false));
                g.fillPath (houses, juce::AffineTransform::translation (0.0f, 0.9f));
            });
            town[(size_t) i]->setSize (livingSceneWidth, sceneHeight - rowsTop);
        }
        std::vector<Rect> all;
        housesIn (2, &all);
        juce::Random dice (44);
        for (const auto& place : all)
            windows.push_back ({ place, dice.nextFloat() });
        for (int i = 0; i < P::numSirens; ++i)
            sirens[(size_t) i].way = 1.9f * (float) i + 0.5f * pi;
        for (size_t i = 0; i < glows.size(); ++i)
        {
            const juce::Colour colour (0xffff5a3c);
            const auto loud = (float) i / (float) (glows.size() - 1);
            glows[i] = roundLight ({ { 0.0, colour.withAlpha (0.6f * loud).getARGB() }, { 0.35, colour.withAlpha (0.25f * loud).getARGB() }, { 1.0, colour.withAlpha (0.0f).getARGB() } }, 64);
        }
    }

    void move (const Moment& m) override
    {
        const auto seconds = (float) m.seconds;
        time += m.seconds;
        // Switched off, all of it comes to rest within half a second, and then looks like a panel that was never on
        power = juce::jlimit (0.0f, 1.0f, power + (m.on ? 4.0f : -3.0f) * seconds);
        const auto turning = juce::jmin (1.0f, 7.0f * m.knob (P::turn)), howMany = (float) P::sirenCount (m.knob (P::town));
        auto loudest = 0.0f;
        for (int i = 0; i < P::numSirens; ++i)
        {
            auto& s = sirens[(size_t) i];
            const auto light = [&] (int first) { return m.light (first + i); };
            s.hz = light (P::sung);
            // (it goes down slowly, or a horn that turns fast would flash)
            s.loud = juce::jmax (upTo1 (2.1f * light (P::loudness)), s.loud - (m.on ? 2.2f : 4.0f) * seconds);
            loudest = juce::jmax (loudest, s.loud);
            // At rest the horns point to both sides. When they turn, one of them faces us while it's loudest.
            if (m.on)
                s.way = light (P::facing) + (1.0f - turning) * 0.5f * pi;
            s.there += (upTo1 (howMany - (float) i) - s.there) * (1.0f - std::exp (-seconds / 0.12f)); // (by the knob: the pedal itself fades them in anew whenever Logic starts)
            s.spin = std::fmod (s.spin + seconds * juce::jlimit (0.0f, 7.0f, s.hz / 90.0f), betweenHoles);
            if (! m.on)
                s.spin += ((s.spin < 0.5f * betweenHoles ? 0.0f : betweenHoles) - s.spin) * (1.0f - std::exp (-seconds / 0.08f));

            // the rings go out at one speed: the higher it sings, the closer together they are
            const auto scale = ringScale (i), way = 46.0f * scale * seconds;
            for (auto& r : s.rings)
                r.out += way;
            s.rings.erase (std::remove_if (s.rings.begin(), s.rings.end(), [&] (const Ring& r) { return r.out > ringsReach * scale; }), s.rings.end());
            s.sinceRing += way;
            if (const auto apart = scale * juce::jlimit (7.5f, 34.0f, 29.0f - 7.7f * std::log2 (juce::jmax (60.0f, s.hz) / 110.0f)); s.sinceRing >= apart)
            {
                s.sinceRing = std::fmod (s.sinceRing, apart);
                if (s.loud > 0.02f)
                    s.rings.push_back ({ s.sinceRing, s.loud });
            }
        }
        haze = 0.22f * m.knob (P::distance);
        rattle = juce::jmax (m.knob (P::grit), 0.8f * m.light (P::cranked)); // a worn-out motor, or one that runs away
        // it wakes people up, and after a while they go back to bed
        awake += (loudest - awake) * (1.0f - std::exp (-seconds / (loudest > awake ? 5.0f : m.on ? 14.0f : 0.1f)));

        const auto note = m.light (P::chased) * std::pow (2.0f, (float) P::octaveOf (m.knob (P::octave)));
        line.push_back ({ time, note, sirens[0].hz, upTo1 (2.1f * m.light (P::loudness)) });
        while (line.size() > 2 && time - line.front().time > 5.2)
            line.erase (line.begin());
        if (power <= 0.0f)
        {
            line.clear();
            for (auto& s : sirens)
                s.rings.clear();
        }
    }

private:
    void drawBehind (juce::Graphics& g) override
    {
        juce::ColourGradient sky (juce::Colour (0xff86b3bb), 0.0f, 0.0f, juce::Colour (0xffee8a55), 0.0f, 212.0f, false);
        sky.addColour (0.38, juce::Colour (0xffc9d8bf));
        sky.addColour (0.68, juce::Colour (0xfff8dc97));
        sky.addColour (0.9, juce::Colour (0xfff6a866));
        g.setGradientFill (sky);
        g.fillAll();
        g.setOpacity (0.75f);
        g.drawImage (roundLight ({ { 0.0, 0xfffff6cf }, { 0.3, 0x99fff0ba }, { 1.0, 0x00ffe9a6 } }, 256), Rect (430.0f, 190.0f).withCentre ({ 408.0f, 196.0f })); // the sun, just below the roofs

        juce::Random dice (9);
        for (const auto& [x, y, wide] : { std::tuple { 520.0f, 60.0f, 150.0f }, { 60.0f, 78.0f, 120.0f }, { 420.0f, 88.0f, 170.0f }, { 600.0f, 104.0f, 130.0f }, { 150.0f, 112.0f, 160.0f }, { 330.0f, 126.0f, 150.0f }, { 20.0f, 134.0f, 140.0f }, { 520.0f, 137.0f, 180.0f } })
        {
            g.setColour (juce::Colour (0xfffff3d2).withAlpha (0.2f + 0.16f * dice.nextFloat()));
            for (int i = 0; i < 5; ++i)
                g.fillEllipse (Rect (wide * (0.32f + 0.4f * dice.nextFloat()), 5.0f + 6.0f * dice.nextFloat()).withCentre ({ x + wide * (dice.nextFloat() - 0.5f), y + 6.0f * (dice.nextFloat() - 0.5f) }));
        }
    }

    void drawMoving (juce::Graphics& g) override
    {
        for (int row = 0; row < (int) rows.size(); ++row) // from back to front
        {
            for (int i = P::numSirens; --i >= 0;)
                if (posts[(size_t) i].behind == row)
                    drawSiren (g, i);
            {
                juce::Graphics::ScopedSaveState save (g);
                g.addTransform (juce::AffineTransform::translation (0.0f, (float) rowsTop));
                town[(size_t) row]->paint (g);
            }
            if (row == 0)
                drawLine (g);
        }
        for (int i = 0; i < 16 && power > 0.0f; ++i) // somebody is up already
        {
            const auto chimney = i < 8 ? Pt (205.0f, 193.0f) : Pt (511.0f, 189.0f);
            const auto age = (float) std::fmod (0.11 * time + 0.125 * i + 0.013 * chimney.x, 1.0), r = 1.8f + 8.0f * age;
            g.setOpacity (0.5f * power * juce::jmin (1.0f, 9.0f * age) * std::pow (1.0f - age, 1.4f));
            g.drawImage (smoke, Rect (2.0f * r, 2.0f * r).withCentre (chimney.translated (26.0f * std::pow (age, 1.5f) + 2.0f * std::sin (5.0f * age + (float) time), -40.0f * age)));
        }
        const auto wakes = 0.2f + 0.3f * awake;
        for (const auto& w : windows)
            if (w.sleep < wakes)
            {
                g.setColour (lamp.withAlpha (upTo1 (40.0f * (wakes - w.sleep))));
                g.fillRect (w.place);
            }
    }

    void drawInFront (juce::Graphics& g) override
    {
        // what the dots and the line are
        const auto y = 36.0f;
        g.setFont (style().font (13.0f));
        g.setColour (night);
        for (int i = 0; i < 3; ++i)
            g.fillEllipse (Rect (3.4f, 3.4f).withCentre ({ 509.0f + 7.7f * (float) i, y }));
        g.drawText ("you", Rect (530.0f, y - 8.0f, 30.0f, 16.0f), juce::Justification::centredLeft);
        g.setColour (red);
        g.fillRoundedRectangle (Rect (20.0f, 3.6f).withCentre ({ 580.0f, y }), 1.8f);
        g.drawText ("siren", Rect (563.0f, y - 8.0f, 60.0f, 16.0f), juce::Justification::centredRight);
    }

    //==============================================================================
    static float heightOf (float hz) { return juce::jmax (57.0f, between (160.0f, 57.0f, std::log2 (juce::jmax (20.0f, hz) / 60.0f) / std::log2 (1400.0f / 60.0f))); }
    float across (double when) const { return width * (0.982f - 0.194f * (float) (time - when)); }

    /** What you play (dots) and where the siren has got to (line), over the last five seconds. */
    void drawLine (juce::Graphics& g)
    {
        if (line.size() < 2)
            return;
        constexpr auto apart = 1.0 / 16.0; // seconds
        size_t at = 0;
        for (auto when = std::ceil (line.front().time / apart) * apart; when <= line.back().time; when += apart)
        {
            while (at + 1 < line.size() && line[at].time < when)
                ++at;
            if (line[at].note <= 0.0f)
                continue;
            g.setColour (night.withAlpha (0.7f * power * (0.25f + 0.75f * upTo1 (1.0f - (float) (time - when) / 5.0f))));
            g.fillEllipse (Rect (3.4f, 3.4f).withCentre ({ across (when), heightOf (line[at].note) }));
        }

        // The line is thicker where it's louder, so it's a shape. It fades towards the left in strips: with one long gradient it would take five times as long to draw.
        const auto pointAt = [&] (size_t i) { return Pt (across (line[i].time), heightOf (line[i].hz)); };
        const auto halfAt = [&] (size_t i) { return 0.7f + 1.2f * line[i].loud; };
        const auto isThere = [&] (size_t i) { return line[i].loud >= 0.01f; };
        std::vector<Pt> lower;
        size_t first = 0;
        for (int x = 0; x < livingSceneWidth; x += stripWidth)
        {
            while (first + 3 < line.size() && across (line[first + 2].time) < (float) x)
                ++first;
            juce::Path ribbon;
            const auto finish = [&]
            {
                for (auto p = lower.rbegin(); p != lower.rend(); ++p)
                    ribbon.lineTo (*p);
                if (! lower.empty())
                    ribbon.closeSubPath();
                lower.clear();
            };
            for (auto i = first; i < line.size(); ++i)
            {
                if (i > first + 1 && across (line[i - 2].time) > (float) (x + stripWidth))
                    break; // (a little further than the strip, so that its ends are square)
                if (! isThere (i))
                {
                    finish();
                    continue;
                }
                const auto way = pointAt (juce::jmin (i + 1, line.size() - 1)) - pointAt (i > 0 ? i - 1 : 0);
                const auto half = halfAt (i) * (i > 0 && ! isThere (i - 1) ? 0.2f : 1.0f); // it starts as thin as a brush does
                const auto side = Pt (way.y, -way.x) * (half / juce::jmax (0.01f, way.getDistanceFromOrigin()));
                if (lower.empty())
                    ribbon.startNewSubPath (pointAt (i) + side);
                else
                    ribbon.lineTo (pointAt (i) + side);
                lower.push_back (pointAt (i) - side);
            }
            finish();
            if (ribbon.isEmpty())
                continue;
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (x, 0, stripWidth, sceneHeight);
            g.setColour (red.withAlpha (power * juce::jmin (1.0f, 0.1f + 0.9f * ((float) x + 0.5f * (float) stripWidth) / width)));
            g.fillPath (ribbon);
        }
        if (const auto last = line.size() - 1; isThere (last))
        {
            g.setColour (red.withAlpha (power));
            g.fillEllipse (Rect (2.0f * halfAt (last), 2.0f * halfAt (last)).withCentre (pointAt (last)));
        }
    }

    void drawSiren (juce::Graphics& g, int which)
    {
        const auto& s = sirens[(size_t) which];
        const auto& post = posts[(size_t) which];
        if (s.there < 0.01f)
            return;
        const auto m = post.size, ground = rows[(size_t) post.behind].lowest + 4.0f;
        const auto shake = 0.9f * m * rattle * rattle * s.loud;
        const auto x = post.x + shake * std::sin (71.0f * (float) std::fmod (time, 60.0) + (float) which);
        const auto y = between (ground + 24.0f * m, post.y, s.there) + shake * std::sin (47.0f * (float) std::fmod (time, 60.0)); // it comes up from behind the roofs
        const auto dark = juce::Colour (post.colour).interpolatedWith (juce::Colour (0xff93a29d), haze);

        if (s.loud > 0.01f)
        {
            const auto r = 62.0f * m * (0.6f + s.loud);
            g.setOpacity (1.0f);
            g.drawImage (glows[(size_t) juce::roundToInt (s.loud * (float) (glows.size() - 1))], Rect (2.0f * r, 2.0f * r).withCentre ({ x, y }));
        }
        for (const auto& ring : s.rings)
        {
            const auto r = 24.0f * m + ring.out, half = 1.1f * m;
            g.setColour (red.withAlpha (0.85f * power * ring.loud * upTo1 (1.0f - ring.out / (ringsReach * ringScale (which)))));
            for (const auto side : { 0.5f * pi, 1.5f * pi })
            {
                juce::Path arc;
                arc.addPieSegment (Rect (2.0f * (r + half), 2.0f * (r + half)).withCentre ({ x, y }), side - 0.5f, side + 0.5f, (r - half) / (r + half));
                g.fillPath (arc);
            }
        }

        // the mast
        g.setColour (dark);
        g.fillRect (Rect (x - 3.2f * m, y, 6.4f * m, ground + 24.0f - y));
        for (const float side : { -1.0f, 1.0f })
        {
            juce::Path leg;
            leg.startNewSubPath (x, y + 56.0f * m);
            leg.lineTo (x + side * 3.0f * m, y + 56.0f * m);
            leg.lineTo (x + side * 19.0f * m, ground + 20.0f);
            leg.lineTo (x + side * 14.5f * m, ground + 20.0f);
            leg.lineTo (x, y + 70.0f * m);
            leg.closeSubPath();
            g.fillPath (leg);
        }

        // two horns, back to back: first the one that points away from us, then the wheel's housing, then the other
        const auto sideways = std::sin (s.way), towards = std::cos (s.way);
        const auto horn = [&] (float end)
        {
            const auto out = end * sideways, open = juce::jlimit (-1.0f, 1.0f, end * towards + 0.36f), half = juce::jmax (1.2f, 19.5f * m * std::abs (open));
            const Pt mouth (x + 33.0f * m * out, y);
            juce::Path cone;
            cone.startNewSubPath (x + 5.0f * m * out, y - 7.0f * m);
            cone.lineTo (mouth.x, y - 19.5f * m);
            cone.lineTo (mouth.x, y + 19.5f * m);
            cone.lineTo (x + 5.0f * m * out, y + 7.0f * m);
            cone.closeSubPath();
            g.setColour (dark);
            g.fillPath (cone);
            g.fillEllipse (Rect (2.0f * half, 39.0f * m).withCentre (mouth));
            if (open <= 0.0f)
                return;
            const auto inside = Rect (2.0f * half - 1.8f * m, 39.0f * m - 2.4f * m).withCentre (mouth);
            g.setOpacity (1.0f);
            g.drawImage (cold, inside);
            if (s.loud > 0.01f)
            {
                g.setOpacity (s.loud);
                g.drawImage (hot, inside);
            }
        };
        horn (towards > 0.0f ? -1.0f : 1.0f);
        g.setColour (dark);
        g.fillRoundedRectangle (Rect (22.0f * m, 30.0f * m).withCentre ({ x, y }), 5.0f * m);
        juce::Path cap;
        cap.addPieSegment (Rect (28.0f * m, 10.0f * m).withCentre ({ x, y - 14.0f * m }), -0.5f * pi, 0.5f * pi, 0.0f);
        g.fillPath (cap);
        for (int i = 0; i < 5; ++i) // the holes go round
            if (const auto round = s.spin + betweenHoles * (float) i, front = std::cos (round); front > 0.0f)
            {
                g.setColour (juce::Colour (0xfff8dc97).withAlpha (0.8f * front));
                g.fillRect (Rect (1.7f * m, 18.0f * m).withCentre ({ x + 8.6f * m * std::sin (round), y }));
            }
        horn (towards > 0.0f ? 1.0f : -1.0f);
    }

    //==============================================================================
    static constexpr float ringsReach = 100.0f, betweenHoles = 0.4f * pi;
    static constexpr int stripWidth = 16;
    static float ringScale (int which) { return 0.5f + 0.6f * posts[(size_t) which].size; }

    struct Ring { float out, loud; };
    struct Siren
    {
        float hz = 0.0f, loud = 0.0f, way = 0.0f, there = 0.0f, spin = 0.0f, sinceRing = 0.0f;
        std::vector<Ring> rings;
    };
    struct Written { double time; float note, hz, loud; };
    struct Window { Rect place; float sleep; }; // how soundly they sleep there, 0 to 1

    std::array<Siren, (size_t) P::numSirens> sirens;
    std::vector<Written> line;
    std::vector<Window> windows;
    double time = 0.0;
    float power = 0.0f, awake = 0.0f, haze = 0.0f, rattle = 0.0f;
    std::array<std::unique_ptr<PanelPicture>, 3> town;
    std::array<juce::Image, 32> glows; // from silent to loud: a picture that's drawn as it is takes a third of the time of one that's made see-through
    const juce::Image smoke = roundLight ({ { 0.0, 0xfffff1d6 }, { 0.5, 0x99fff1d6 }, { 1.0, 0x00fff1d6 } }, 64),
                      cold = roundLight ({ { 0.0, 0xff10181c }, { 0.22, 0xff18232a }, { 0.29, 0xff35434a }, { 0.62, 0xff43535a }, { 0.92, 0xff56686f }, { 1.0, 0xff6b7e84 } }),
                      hot = roundLight ({ { 0.0, 0xffffe3b0 }, { 0.22, 0xffffc58a }, { 0.31, 0xffff8450 }, { 0.62, 0xffff603e }, { 0.92, 0xfff04a2b }, { 1.0, 0xffff7a52 } });
};
} // namespace

std::unique_ptr<juce::Component> makeAllClearFace (PedalProcessor& p, int slot)
{
    LivingFace::Layout l;
    l.knobs = { P::weight, P::town, P::breath, P::grit, P::distance, P::turn, P::mix, P::volume };
    l.keys = { { P::octave, 12, 56, { 32, 32, 32, 32 } }, { P::row, 218, 82, { 40, 68, 68, 36, 36, 56 } } };
    l.hold = P::crank;
    l.pose = 2.4;
    return std::make_unique<LivingFace> (p, slot, "allclear", style(), std::move (l), std::make_unique<Scene>());
}

void drawAllClearBackdrop (juce::Graphics& g) { drawLivingBackdrop (g, style(), "Crank"); }
} // namespace pe
