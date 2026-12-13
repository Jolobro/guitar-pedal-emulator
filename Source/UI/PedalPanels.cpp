#include "PedalPanels.h"

#include <map>

namespace pe
{
namespace
{
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

juce::Font font (const juce::String& name, float height, bool bold = true)
{
    return juce::Font (juce::FontOptions (name, height, bold ? juce::Font::bold : juce::Font::plain));
}

void print (juce::Graphics& g, const juce::String& text, const juce::Font& f, juce::Colour c, Rect r,
            juce::Justification j = juce::Justification::centred)
{
    g.setFont (f);
    g.setColour (c);
    g.drawFittedText (text, r.toNearestInt(), j, 1, 0.7f);
}

/** Text rotated by `degrees` about the centre of r. */
void printRotated (juce::Graphics& g, const juce::String& text, const juce::Font& f, juce::Colour c, Rect r, float degrees)
{
    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians (degrees), r.getCentreX(), r.getCentreY()));
    print (g, text, f, c, r);
}

/** The six-knob row across the top of the big Lovetone boxes. */
std::vector<Pt> topRow (int n, float x0, float step, float y = 100.0f)
{
    std::vector<Pt> v;
    for (int i = 0; i < n; ++i)
        v.push_back ({ x0 + step * (float) i, y });
    return v;
}

const juce::String futura = "Futura", marker = "Marker Felt";

//==============================================================================
PanelDesign doppelganger()
{
    static const juce::Colour cream (0xffdcc392), maroon (0xff6a1626);
    static const juce::Path swoosh = []
    {
        juce::Path p;
        p.startNewSubPath (250.0f, 67.0f);
        p.lineTo (400.0f, 67.0f);
        p.lineTo (400.0f, 376.0f);
        p.lineTo (165.0f, 376.0f);
        p.cubicTo (120.0f, 230.0f, 300.0f, 150.0f, 250.0f, 67.0f);
        p.closeSubPath();
        return p;
    }();

    PanelDesign d;
    d.at = topRow (6, 55.0f, 58.0f);
    for (auto p : { Pt (52, 182), Pt (52, 252), Pt (348, 182), Pt (348, 252), Pt (322, 336), Pt (78, 336) })
        d.at.push_back (p); // Antiphase, Square, Slow, Spectral, Vibrato, Dual LFO
    d.bypassAt = { 200, 336 };
    d.jacks = 4;
    d.strip = cream;
    d.stripText = maroon;
    d.knobRing = cream;
    d.labelColour = juce::Colour (0xfff1dfb8);
    d.inkAt = [] (Pt p) { return swoosh.contains (p) ? maroon : juce::Colour (0xfff1dfb8); };
    d.art = [] (juce::Graphics& g, Rect)
    {
        g.setColour (cream);
        g.fillPath (swoosh);
        g.setColour (maroon.withAlpha (0.5f));
        g.strokePath (swoosh, juce::PathStrokeType (1.5f));
        printRotated (g, "Doppel", font (futura, 44), cream, { 62, 150, 150, 52 }, -4.0f);
        printRotated (g, "ganger", font (futura, 40), maroon, { 172, 200, 170, 50 }, -4.0f);
    };
    return d;
}

PanelDesign meatball()
{
    static const juce::Path triangle = []
    {
        juce::Path p;
        p.addTriangle (200.0f, 138.0f, 66.0f, 380.0f, 334.0f, 380.0f);
        return p;
    }();
    static const juce::Colour navy (0xff1a4790);

    PanelDesign d;
    d.at = topRow (6, 55.0f, 58.0f);
    for (auto p : { Pt (62, 178), Pt (62, 262), Pt (338, 178), Pt (338, 262) })
        d.at.push_back (p); // Sweep, Bandwidth, Mode, Range
    d.bypassAt = { 200, 336 };
    d.jacks = 7;
    d.strip = juce::Colour (0xffdde3ee);
    d.stripText = navy;
    d.knobRing = juce::Colour (0xffe8eef8);
    d.labelColour = juce::Colours::white;
    d.inkAt = [] (Pt p) { return triangle.contains (p) ? navy : juce::Colours::white; };
    d.art = [] (juce::Graphics& g, Rect)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffbfd2ee), 200, 140, juce::Colour (0xff8fabd6), 200, 376, false));
        g.fillPath (triangle);
        juce::Path inner;
        inner.addTriangle (200.0f, 176.0f, 104.0f, 350.0f, 296.0f, 350.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillPath (inner);
        print (g, "Meatball", font (futura, 32), navy, { 122, 236, 156, 36 });
        print (g, "TRIGGER", font (futura, 13), juce::Colours::white, { 14, 312, 96, 16 });
        print (g, "FILTER", font (futura, 13), juce::Colours::white, { 290, 312, 96, 16 });
    };
    return d;
}

PanelDesign ringStinger()
{
    static const juce::Colour ink (0xff1b0f17);
    PanelDesign d;
    d.at = topRow (6, 50.0f, 50.0f); // Depth .. Blend
    for (auto p : { Pt (338, 195), Pt (62, 195), Pt (78, 336), Pt (322, 336), Pt (350, 100) })
        d.at.push_back (p); // VCO Shape, LFO Type, LFO Lock, Octave, Volume
    d.bypassAt = { 200, 336 };
    d.knobDiameter = 38.0f;
    d.jacks = 7;
    d.strip = juce::Colour (0xff2b1a27);
    d.stripText = juce::Colour (0xfff7a8cf);
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect)
    {
        juce::Path sting;
        sting.addTriangle (130.0f, 300.0f, 300.0f, 150.0f, 250.0f, 300.0f);
        g.setColour (juce::Colour (0xfff58cc0));
        g.fillPath (sting);
        printRotated (g, "Ring", font (futura, 40), ink, { 110, 160, 130, 48 }, -35.0f);
        printRotated (g, "Stinger", font (futura, 46), ink, { 120, 205, 190, 56 }, -35.0f);
    };
    return d;
}

PanelDesign flange()
{
    static const juce::Colour pink (0xffea8ad2);
    PanelDesign d;
    d.at = topRow (6, 55.0f, 58.0f);
    for (auto p : { Pt (62, 198), Pt (130, 198), Pt (78, 336), Pt (322, 336) })
        d.at.push_back (p); // LFO Shape, Stereo, Space, Time
    d.bypassAt = { 200, 336 };
    d.jacks = 8;
    d.strip = juce::Colour (0xffd982c4);
    d.stripText = juce::Colour (0xff35185e);
    d.labelColour = juce::Colour (0xfff5b4e2);
    d.art = [] (juce::Graphics& g, Rect)
    {
        print (g, "?", font (futura, 150), pink, { 196, 120, 110, 180 });
        // curly flourishes
        g.setColour (pink.withAlpha (0.9f));
        for (auto [cx, cy, s] : { std::tuple { 350.0f, 190.0f, 1.0f }, std::tuple { 352.0f, 252.0f, 0.75f } })
        {
            juce::Path spiral;
            for (int i = 0; i <= 80; ++i)
            {
                const auto t = (float) i / 80.0f;
                const auto a = t * 9.0f;
                const auto r = s * (3.0f + 24.0f * t);
                const Pt p (cx + r * std::cos (a), cy + r * std::sin (a));
                if (i == 0)
                    spiral.startNewSubPath (p);
                else
                    spiral.lineTo (p);
            }
            g.strokePath (spiral, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        print (g, "The Flange", font (marker, 19, false), pink, { 18, 236, 170, 22 });
        print (g, "With No Name", font (marker, 19, false), pink, { 18, 256, 170, 22 });
    };
    return d;
}

PanelDesign wobulator()
{
    static const juce::Colour yellow (0xffefd534);
    PanelDesign d;
    d.at = topRow (4, 55.0f, 62.0f);
    for (auto p : { Pt (338, 215), Pt (62, 215), Pt (100, 336), Pt (300, 336) })
        d.at.push_back (p); // Mode, Wave, Left, Right
    d.bypassAt = { 200, 336 };
    d.jacks = 6;
    d.strip = yellow;
    d.stripText = juce::Colour (0xff103d39);
    d.knobRing = yellow;
    d.labelColour = yellow;
    d.art = [] (juce::Graphics& g, Rect)
    {
        // mode legend, top right
        const char* modes[] = { "TREMULANT", "PANNER", "VIBRATO", "DUAL PAN" };
        for (int i = 0; i < 4; ++i)
        {
            const auto y = 82.0f + 16.0f * (float) i;
            g.setColour (yellow);
            g.drawEllipse (268.0f, y + 3.0f, 9.0f, 9.0f, 1.3f);
            print (g, modes[i], font (futura, 10.5f), yellow, { 282, y, 100, 15 }, juce::Justification::centredLeft);
        }
        // the wobbly stacked name
        const juce::String name = "Wobulator";
        for (int i = 0; i < name.length(); ++i)
        {
            const auto row = i / 3, col = i % 3;
            const Rect r (150.0f + 34.0f * (float) col, 150.0f + 44.0f * (float) row, 34.0f, 44.0f);
            printRotated (g, name.substring (i, i + 1), font (marker, 38, false), yellow, r, (float) ((i * 37) % 30 - 15));
        }
    };
    return d;
}

PanelDesign brownSource()
{
    PanelDesign d;
    d.width = 280;
    d.height = 300;
    d.at = { { 58, 165 }, { 88, 72 }, { 222, 165 }, { 198, 70 } }; // Drive, Tone, Volume, Mode
    d.bypassAt = { 140, 260 };
    d.knobStyle = PanelDesign::KnobStyle::chickenHead;
    d.knobDiameter = 46.0f;
    d.labelColour = juce::Colour (0xfffaf1ea);
    d.art = [] (juce::Graphics& g, Rect)
    {
        g.setColour (juce::Colour (0xfffaf1ea).withAlpha (0.85f));
        g.drawEllipse (Rect (60, 60).withCentre ({ 88, 72 }), 1.4f);
        print (g, "Brown", font (futura, 30, false), juce::Colour (0xfffaf1ea), { 84, 112, 112, 36 });
        print (g, "Source", font (futura, 30, false), juce::Colour (0xfffaf1ea), { 84, 144, 112, 36 });
    };
    return d;
}

PanelDesign bigCheese()
{
    static const juce::Colour ink (0xff2a1608);
    PanelDesign d;
    d.width = 280;
    d.height = 300;
    d.at = { { 58, 162 }, { 205, 66 }, { 222, 162 }, { 75, 72 } }; // Curds, Hog/Bee, Whey, Mode
    d.bypassAt = { 140, 262 };
    d.knobStyle = PanelDesign::KnobStyle::chickenHead;
    d.knobDiameter = 46.0f;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect)
    {
        const juce::Colour purple (0xff4a3a8e);
        print (g, "Big", font (futura, 32), purple, { 90, 104, 100, 38 });
        print (g, "Cheese", font (futura, 32), purple, { 82, 138, 116, 38 });
        for (auto [text, r] : { std::pair { "BIG", Rect (20, 254, 50, 17) }, std::pair { "CHEESE", Rect (200, 254, 64, 17) } })
        {
            g.setColour (juce::Colour (0xfff7f3ea));
            g.fillRect (r);
            print (g, text, font (futura, 12), ink, r);
        }
    };
    return d;
}

//==============================================================================
// Roger Mayer, Sola Sound, Marshall, Bixonic

/** Hammertone paint: a fine mottle of light and dark specks. */
void hammertone (juce::Graphics& g, Rect body, int seed, float strength)
{
    juce::Random rng (seed);
    for (int i = 0; i < 2600; ++i)
    {
        const auto x = body.getX() + rng.nextFloat() * body.getWidth();
        const auto y = body.getY() + rng.nextFloat() * body.getHeight();
        const auto r = 1.0f + rng.nextFloat() * 2.2f;
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (strength * (0.3f + 0.7f * rng.nextFloat())));
        g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
    }
}

/** The cast "rocket" body: two slotted fins at the back, tapering to a rounded nose. */
juce::Path rocketOutline()
{
    juce::Path p;
    p.startNewSubPath (10.0f, 10.0f);
    p.lineTo (66.0f, 10.0f);
    p.lineTo (70.0f, 34.0f);
    p.lineTo (180.0f, 34.0f);
    p.lineTo (184.0f, 10.0f);
    p.lineTo (240.0f, 10.0f);
    p.cubicTo (248.0f, 140.0f, 205.0f, 292.0f, 125.0f, 340.0f);
    p.cubicTo (45.0f, 292.0f, 2.0f, 140.0f, 10.0f, 10.0f);
    p.closeSubPath();
    return p;
}

PanelDesign rocket (juce::Colour paint, bool glossy)
{
    PanelDesign d;
    d.width = 250;
    d.height = 346;
    d.outline = rocketOutline();
    d.at = { { 88, 58 }, { 162, 58 } }; // Volume, Fuzz (the Axis adds its Stock switch)
    d.bypassAt = { 125, 228 };
    d.knobStyle = PanelDesign::KnobStyle::davies;
    d.knobDiameter = 30.0f;
    d.screws = false;
    d.ledCaption = false;
    d.labelColour = paint.getPerceivedBrightness() > 0.55f ? juce::Colour (0xcc1a1a1a) : juce::Colour (0xccffffff);
    d.switchText = d.labelColour;
    d.art = [paint, glossy] (juce::Graphics& g, Rect body)
    {
        hammertone (g, body, glossy ? 7 : 11, glossy ? 0.05f : 0.08f);
        // the slots in each fin
        for (auto [x0, x1] : { std::pair { 36.0f, 54.0f }, std::pair { 214.0f, 196.0f } })
        {
            g.setColour (paint.darker (0.8f));
            g.drawLine (x0, 10.0f, x1, 112.0f, 5.0f);
            g.setColour (paint.brighter (0.35f).withAlpha (0.8f));
            g.drawLine (x0 + (x1 > x0 ? 4.0f : -4.0f), 10.0f, x1 + (x1 > x0 ? 4.0f : -4.0f), 106.0f, 1.5f);
        }
        // shadow under the back wall where the knobs sit
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), 125, 34, juce::Colours::transparentBlack, 125, 50, false));
        g.fillRect (70.0f, 34.0f, 110.0f, 16.0f);
        // the raised oval round the footswitch
        const Rect oval (84, 150, 82, 142);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.drawEllipse (oval.translated (1.5f, 2.5f), 2.5f);
        g.setGradientFill (juce::ColourGradient (paint.brighter (0.2f), oval.getX(), oval.getY(), paint.darker (0.15f), oval.getRight(), oval.getBottom(), false));
        g.fillEllipse (oval);
        g.setColour (paint.brighter (0.5f).withAlpha (0.6f));
        g.drawEllipse (oval, 1.2f);
        if (glossy)
        {
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.14f), 70, 170, juce::Colours::transparentWhite, 70, 240, true));
            g.fillEllipse (30, 120, 80, 120);
        }
    };
    return d;
}

PanelDesign axisFuzz()
{
    auto d = rocket (juce::Colour (0xffee6a22), true);
    d.at.push_back ({ 125, 112 }); // Stock (220R/1n) switch
    return d;
}

PanelDesign octavia()
{
    return rocket (juce::Colour (0xffb7babe), false);
}

PanelDesign toneBender()
{
    static const juce::Colour red (0xffd9252b), ink (0xff121212), yellow (0xfff0dc3a);
    PanelDesign d;
    d.width = 230;
    d.height = 376;
    d.at = { { 62, 110 }, { 168, 118 }, { 112, 178 }, { 190, 300 } }; // Volume, Tone, Fuzz, Hybrid
    d.bypassAt = { 98, 326 };
    d.ledAt = Pt (206, 26);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::chromeCap;
    d.knobDiameter = 40.0f;
    d.printKnobLabels = false;
    d.labelColour = red;
    d.switchText = ink.withAlpha (0.75f);
    d.art = [] (juce::Graphics& g, Rect)
    {
        print (g, "INSTRUMENT", font ("Helvetica Neue", 9), red, { 16, 12, 80, 11 }, juce::Justification::centredLeft);
        print (g, "AMPLIFIER", font ("Helvetica Neue", 9), red, { 150, 50, 70, 11 }, juce::Justification::centredRight);
        {
            // TONE-BENDER: black letters with a red outline
            juce::GlyphArrangement ga;
            ga.addFittedText (font ("Arial Black", 30), juce::String::fromUTF8 ("TONE\xc2\xb7" "BENDER"), 10, 20, 210, 34, juce::Justification::centred, 1, 0.8f);
            juce::Path text;
            ga.createPath (text);
            g.setColour (red);
            g.strokePath (text, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (ink);
            g.fillPath (text);
        }
        print (g, "SOLA SOUND", font ("Helvetica Neue", 10, false), ink, { 60, 56, 110, 12 });
        print (g, juce::String::fromUTF8 ("LONDON \xc2\xb7 ENGLAND"), font ("Helvetica Neue", 10, false), ink, { 50, 68, 130, 12 });

        // red arrows curling round each knob
        for (auto [c, r] : { std::pair { Pt (62, 110), 30.0f }, std::pair { Pt (168, 118), 30.0f }, std::pair { Pt (112, 178), 30.0f } })
            for (float side : { -1.0f, 1.0f })
            {
                juce::Path arc;
                const auto a0 = side * juce::degreesToRadians (100.0f), a1 = side * juce::degreesToRadians (155.0f);
                arc.addCentredArc (c.x, c.y, r, r, 0.0f, a0, a1, true);
                g.setColour (red);
                g.strokePath (arc, juce::PathStrokeType (1.8f));
                const Pt tip (c.x + r * std::sin (a1), c.y - r * std::cos (a1));
                juce::Path head;
                head.addTriangle (-4.5f, -3.0f, 4.5f, -3.0f, 0.0f, 5.0f);
                g.fillPath (head, juce::AffineTransform::rotation (a1 - juce::MathConstants<float>::pi * (side > 0 ? 0.5f : -0.5f) + side * 1.2f).translated (tip));
            }
        print (g, "VOLUME", font ("Arial Black", 12), red, { 22, 144, 80, 14 });
        print (g, "TONE", font ("Arial Black", 12), red, { 128, 152, 80, 14 });

        // FUZZ starburst
        juce::Path burst;
        const Pt c (110, 248);
        for (int i = 0; i < 28; ++i)
        {
            const auto a = juce::MathConstants<float>::twoPi * (float) i / 28.0f;
            const auto outer = (i % 2) == 0;
            const Pt pt (c.x + (outer ? 82.0f : 58.0f) * std::sin (a), c.y - (outer ? 46.0f : 32.0f) * std::cos (a));
            if (i == 0) burst.startNewSubPath (pt); else burst.lineTo (pt);
        }
        burst.closeSubPath();
        g.setColour (red);
        g.fillPath (burst, juce::AffineTransform::translation (3.0f, 3.0f));
        g.setColour (ink);
        g.fillPath (burst);
        g.setColour (yellow);
        g.strokePath (burst, juce::PathStrokeType (2.0f), juce::AffineTransform::scale (0.86f, 0.8f, c.x, c.y));
        printRotated (g, "FUZZ", font ("Arial Black", 30), red, { 58, 230, 110, 38 }, -6.0f);
        printRotated (g, "FUZZ", font ("Arial Black", 30), yellow, { 55, 227, 110, 38 }, -6.0f);

        // PRE-SET BUTTON / HIT IT!
        print (g, "PRE-SET", font ("Helvetica Neue", 10), red, { 14, 296, 60, 12 });
        print (g, "BUTTON", font ("Helvetica Neue", 10), red, { 124, 334, 56, 12 });
        juce::Path banner;
        banner.startNewSubPath (22, 354);
        banner.lineTo (150, 354);
        banner.lineTo (180, 368);
        banner.lineTo (22, 370);
        banner.closeSubPath();
        g.setColour (ink);
        g.fillPath (banner);
        print (g, "HIT IT!", font ("Arial Black", 12), yellow, { 34, 355, 100, 14 });
    };
    return d;
}

PanelDesign guvnor()
{
    static const juce::Colour stripe (0xff7d1b16);
    PanelDesign d;
    d.width = 290;
    d.height = 350;
    for (int i = 0; i < 5; ++i)
        d.at.push_back ({ 36.0f + 54.5f * (float) i, 46.0f });
    d.bypassAt = { 145, 258 };
    d.ledAt = Pt (145, 212);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::marshall;
    d.knobDiameter = 38.0f;
    d.pointerColours = { juce::Colour (0xffe8382c), juce::Colour (0xff3c8ee0), juce::Colour (0xff3c8ee0),
                         juce::Colour (0xff3c8ee0), juce::Colour (0xfff0dc3c) };
    d.printKnobLabels = false;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        hammertone (g, body.withHeight (110), 3, 0.04f);
        const char* names[] = { "GAIN", "BASS", "MIDDLE", "TREBLE", "LEVEL" };
        for (int i = 0; i < 5; ++i)
        {
            const auto x = 36.0f + 54.5f * (float) i;
            g.setColour (juce::Colours::white.withAlpha (0.85f));
            g.drawLine (x - 6, 70, x - 13, 78, 1.0f);
            g.drawLine (x + 6, 70, x + 13, 78, 1.0f);
            print (g, "0", font ("Helvetica Neue", 9, false), juce::Colours::white, { x - 24, 74, 10, 11 });
            print (g, "10", font ("Helvetica Neue", 9, false), juce::Colours::white, { x + 12, 74, 14, 11 });
            print (g, names[i], font ("Helvetica Neue", 10, false), juce::Colours::white, { x - 27, 98, 54, 12 });
        }
        print (g, "Marshall", font ("Snell Roundhand", 52), juce::Colours::white, { 40, 122, 210, 66 });
        for (float y : { 228.0f, 250.0f, 270.0f, 288.0f, 304.0f, 318.0f, 330.0f, 340.0f })
        {
            g.setColour (stripe);
            g.fillRect (body.getX(), y, body.getWidth(), 2.0f);
        }
        printRotated (g, "The Guv'nor", font ("Brush Script MT", 44, false), juce::Colours::black.withAlpha (0.6f), { 42, 292, 214, 52 }, -4.0f);
        printRotated (g, "The Guv'nor", font ("Brush Script MT", 44, false), juce::Colours::white, { 40, 290, 214, 52 }, -4.0f);
    };
    return d;
}

PanelDesign bluesbreaker()
{
    static const juce::Colour blue (0xff36a9e1);
    PanelDesign d;
    d.width = 240;
    d.height = 340;
    d.at = { { 182, 52 }, { 120, 52 }, { 58, 52 } }; // Volume, Tone, Gain (Gain sits on the left)
    d.bypassAt = { 120, 250 };
    d.ledAt = Pt (120, 204);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::marshall;
    d.knobDiameter = 40.0f;
    d.pointerColours = { blue, blue, blue };
    d.printKnobLabels = false;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // the folded top lip the knobs sit on
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (body.withHeight (96));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.7f), 0, 96, juce::Colours::transparentBlack, 0, 106, false));
        g.fillRect (body.getX(), 96.0f, body.getWidth(), 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawHorizontalLine (95, body.getX(), body.getRight());

        for (auto [text, x] : { std::pair { "Gain", 58.0f }, std::pair { "Tone", 120.0f }, std::pair { "Volume", 182.0f } })
            print (g, text, font ("Helvetica Neue", 11), juce::Colour (0xffe8e8e8), { x - 30, 112, 60, 13 });
        // BLUES BREAKER between two pairs of lines
        g.setColour (blue);
        g.fillRect (12.0f, 128.0f, 216.0f, 1.6f);
        g.fillRect (12.0f, 156.0f, 216.0f, 1.6f);
        {
            juce::GlyphArrangement ga;
            ga.addFittedText (font ("Arial Black", 24), "BLUES BREAKER", 20, 129, 200, 27, juce::Justification::centred, 1, 0.8f);
            juce::Path text;
            ga.createPath (text);
            text.applyTransform (juce::AffineTransform::shear (-0.18f, 0.0f).translated (26.0f, 0.0f));
            g.setColour (juce::Colours::black);
            g.strokePath (text, juce::PathStrokeType (3.0f));
            g.setColour (blue);
            g.fillPath (text);
        }
        // the embossed script on the lower panel
        print (g, "Marshall", font ("Snell Roundhand", 46), juce::Colours::black.withAlpha (0.55f), { 22, 280, 200, 56 });
        print (g, "Marshall", font ("Snell Roundhand", 46), juce::Colours::white.withAlpha (0.07f), { 20, 278, 200, 56 });
    };
    return d;
}

PanelDesign expandora()
{
    static const juce::Colour red (0xffc8102e);
    static const Pt centre (150, 158);
    static constexpr float radius = 146.0f;
    PanelDesign d;
    d.width = 300;
    d.height = 316;
    d.outline.addEllipse (Rect (radius * 2.0f, radius * 2.0f).withCentre (centre));
    d.at = { { 88, 152 }, { 150, 152 }, { 212, 152 }, { 138, 84 }, { 168, 84 } }; // Gain, Tone, Level, D1, D2
    d.bypassAt = { 150, 270 };
    d.ledAt = Pt (150, 30);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::silverSkirt;
    d.knobDiameter = 50.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slide;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = red;
    d.art = [] (juce::Graphics& g, Rect)
    {
        // spun aluminium: bright and dark sectors radiating from the centre
        for (int i = 0; i < 180; ++i)
        {
            const auto a0 = juce::MathConstants<float>::twoPi * (float) i / 180.0f;
            const auto a1 = juce::MathConstants<float>::twoPi * (float) (i + 1) / 180.0f;
            const auto shade = 0.5f + 0.5f * std::cos (2.0f * a0 - 0.5f);
            juce::Path wedge;
            wedge.startNewSubPath (centre);
            wedge.lineTo (centre.x + 160.0f * std::sin (a0), centre.y - 160.0f * std::cos (a0));
            wedge.lineTo (centre.x + 160.0f * std::sin (a1), centre.y - 160.0f * std::cos (a1));
            wedge.closeSubPath();
            g.setColour (juce::Colour (0xff8f9297).interpolatedWith (juce::Colour (0xfff1f2f4), shade));
            g.fillPath (wedge);
        }
        for (float r = 4.0f; r < radius; r += 2.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.drawEllipse (Rect (r * 2.0f, r * 2.0f).withCentre (centre), 0.6f);
        }
        // the switch window
        const Rect box (100, 48, 96, 60);
        g.setColour (juce::Colour (0xff9a9da2));
        g.fillRect (box);
        g.setColour (juce::Colour (0xff3a3b3e));
        g.drawRect (box, 1.5f);
        const auto ink = juce::Colour (0xff111111);
        print (g, "D1", font ("Helvetica Neue", 10), ink, { 126, 50, 24, 11 });
        print (g, "D2", font ("Helvetica Neue", 10), ink, { 156, 50, 24, 11 });
        print (g, "Lo", font ("Helvetica Neue", 10), ink, { 102, 66, 20, 11 });
        print (g, "Hi", font ("Helvetica Neue", 10), ink, { 102, 92, 20, 11 });

        for (auto [text, x] : { std::pair { "GAIN", 88.0f }, std::pair { "TONE", 150.0f }, std::pair { "LEVEL", 212.0f } })
            print (g, text, font ("Trattatello", 24), red, { x - 42, 180, 84, 26 });
        print (g, "Expandora", font ("Trattatello", 42), red, { 50, 206, 200, 46 });
    };
    return d;
}

PanelDesign shoegazer()
{
    static const juce::Colour pink (0xffff3f6c), orange (0xffff6b2c), plum (0xff35203d);
    PanelDesign d;
    d.width = 340;
    d.height = 356;
    // knobs: TP Volume, TP Texture on the left, SM Volume, SM Texture on the right
    d.at.resize (9);
    d.at[3] = { 56, 92 };   // TP Volume
    d.at[2] = { 132, 92 };  // TP Texture
    d.at[1] = { 208, 92 };  // SM Volume
    d.at[0] = { 284, 92 };  // SM Texture
    d.at[5] = { 62, 318 };  // Torn's Peaker footswitch (left)
    d.at[4] = { 278, 318 }; // Soda Meiser footswitch (right)
    d.at[6] = { 92, 172 };  // TP Osc
    d.at[7] = { 170, 172 }; // Order Reverse
    d.at[8] = { 248, 172 }; // SM Chaos
    d.bypassAt = { 170, 320 };
    d.showLed = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::silverSkirt;
    d.knobDiameter = 46.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = plum;
    d.switchText = plum.withAlpha (0.8f);
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // the printed photo: orange with plum halftone shadows, inside a neon-pink border
        const auto image = body.reduced (12.0f, 14.0f).withTrimmedTop (6.0f);
        g.setColour (orange);
        g.fillRoundedRectangle (image, 6.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (image.toNearestInt());
            auto shade = [] (float x, float y)
            {
                // smooth blobs: a guitar-ish diagonal shadow band and a few patches
                const auto band = std::sin ((x * 0.55f + y) * 0.022f + 1.3f) * 0.5f + 0.5f;
                const auto blob = std::sin (x * 0.031f) * std::cos (y * 0.027f + 0.8f) * 0.5f + 0.5f;
                const auto top = juce::jlimit (0.0f, 1.0f, (y - 120.0f) / 50.0f); // the label band stays light
                return top * juce::jlimit (0.0f, 1.0f, 1.8f * (0.62f * band + 0.38f * blob) - 0.85f);
            };
            for (float y = image.getY(); y < image.getBottom(); y += 4.0f)
                for (float x = image.getX(); x < image.getRight(); x += 4.0f)
                {
                    const auto v = shade (x, y);
                    if (v < 0.05f)
                        continue;
                    const auto r = 2.4f * std::sqrt (v);
                    g.setColour (plum.withAlpha (0.85f));
                    g.fillEllipse (x + 2.0f - r, y + 2.0f - r, r * 2.0f, r * 2.0f);
                }
            // hot pink highlights
            g.setColour (pink.withAlpha (0.55f));
            g.fillEllipse (196, 236, 110, 70);
            g.fillEllipse (30, 30, 280, 70);
        }
        g.setColour (plum.withAlpha (0.7f));
        g.drawRoundedRectangle (image.reduced (2.0f).withHeight (60.0f), 8.0f, 1.0f);

        const auto thin = juce::Font (juce::FontOptions ("Avenir Next", 17.0f, juce::Font::plain));
        for (auto [text, x] : { std::pair { "volume", 56.0f }, std::pair { "texture", 132.0f },
                                std::pair { "volume", 208.0f }, std::pair { "texture", 284.0f } })
            print (g, text, thin, plum, { x - 38, 48, 76, 20 });
        print (g, "TP OSC", font ("Avenir Next", 10), plum, { 62, 136, 60, 11 });
        print (g, "ORDER", font ("Avenir Next", 10), plum, { 140, 136, 60, 11 });
        print (g, "SM CHAOS", font ("Avenir Next", 10), plum, { 218, 136, 60, 11 });

        print (g, "shoegazer", font ("Avenir Next", 50), plum.withAlpha (0.5f), { 22, 208, 300, 56 });
        print (g, "shoegazer", font ("Avenir Next", 50), pink, { 20, 206, 300, 56 });
        print (g, "DEVI EVER : CYMRU", font ("Avenir Next", 12), plum, { 110, 340, 120, 14 });
    };
    return d;
}

PanelDesign ibanezDE7()
{
    static const juce::Colour ink (0xff222326), badge (0xff3ea7de), badgeInk (0xff1d4f8f);
    constexpr float drop = 74.0f; // everything under the control deck moved down for the added row
    PanelDesign d;
    d.width = 236;
    d.height = 420;
    // Level, Repeat, Time, Range, Mode; then the added Infinite, Ping-Pong and Sync
    d.at = { { 194, 44 }, { 118, 44 }, { 42, 44 }, { 52, 108 }, { 182, 108 }, { 30, 170 }, { 204, 170 }, { 142, 160 }, { 80, 170 } };
    d.bypassAt = { 118, 290 + drop };
    d.treadle = juce::Rectangle<float> (14.0f, 210.0f + drop, 208.0f, 128.0f);
    d.ledAt = Pt (120, 106);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::toneLok;
    d.knobDiameter = 38.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchOnLeft = true; // Mode: Echo is the left position (and On, for the added switches)
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // the raised control deck and the ledge under it
        const float deckBottom = 138.0f + drop;
        const Rect deck (8, 6, 220, deckBottom - 6.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (deck, 8.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), 0, deckBottom, juce::Colours::transparentBlack, 0, deckBottom + 12.0f, false));
        g.fillRect (body.getX(), deckBottom, body.getWidth(), 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine ((int) deckBottom - 1, deck.getX() + 6.0f, deck.getRight() - 6.0f);

        const auto small = font ("Helvetica Neue", 7.5f, false), label = font ("Helvetica Neue", 10.5f, false);
        print (g, juce::String::fromUTF8 ("\xe2\x8a\x95-\xe2\x97\x8f-\xe2\x8a\x96 DC9V78mA"), small, ink, { 70, 8, 90, 9 });

        // printed scales round the knobs
        for (auto [x, name] : { std::pair { 42.0f, "DELAY TIME" }, std::pair { 118.0f, "REPEAT" }, std::pair { 194.0f, "DELAY LEVEL" } })
        {
            const Pt c (x, 44);
            for (int i = 0; i <= 6; ++i)
            {
                const auto a = juce::degreesToRadians (-135.0f + 45.0f * (float) i);
                const Pt dir (std::sin (a), -std::cos (a));
                g.setColour (ink.withAlpha (0.8f));
                g.drawLine (juce::Line<float> (c + dir * 23.0f, c + dir * 27.0f), 1.0f);
            }
            print (g, "0", small, ink, { x - 22, 64, 10, 9 });
            print (g, "10", small, ink, { x + 10, 64, 14, 9 });
            print (g, name, label, ink, { x - 38, 72, 76, 13 });
        }
        // switch legends
        print (g, "120-650", small, ink, { 34, 84, 40, 9 });
        print (g, "30-160", small, ink, { 4, 92, 30, 9 });
        print (g, "480-2600", small, ink, { 68, 92, 40, 9 });
        print (g, "ms", font ("Helvetica Neue", 6.5f, false), ink, { 92, 100, 14, 8 });
        print (g, "RANGE", label, ink, { 22, 118, 60, 13 });
        print (g, "ECHO", small, ink, { 160, 92, 24, 9 });
        print (g, "DELAY", small, ink, { 182, 92, 30, 9 });
        print (g, "MODE", label, ink, { 152, 118, 60, 13 });

        // the added row, set off by a thin rule
        g.setColour (ink.withAlpha (0.25f));
        g.drawHorizontalLine (136, 18.0f, 218.0f);
        const auto rowLabel = font ("Helvetica Neue", 9.0f, false);
        for (auto [x, name] : { std::pair { 30.0f, "INFINITE" }, std::pair { 80.0f, "ADD" }, std::pair { 204.0f, "PING-PONG" } })
        {
            print (g, "ON", small, ink, { x - 18, 154, 16, 9 });
            print (g, "OFF", small, ink, { x + 2, 154, 20, 9 });
            print (g, name, rowLabel, ink, { x - 32, 181, 64, 12 });
        }
        print (g, "SYNC", rowLabel, ink, { 112, 197, 60, 12 });

        // lower section: jack legends, badge and name
        print (g, juce::String::fromUTF8 ("\xe2\x97\x80OUT"), small, ink, { 12, 148 + drop, 40, 9 }, juce::Justification::centredLeft);
        print (g, "(MONO)", small, ink, { 12, 156 + drop, 40, 9 }, juce::Justification::centredLeft);
        print (g, "DRY", small, ink, { 16, 170 + drop, 40, 9 }, juce::Justification::centredLeft);
        print (g, juce::String::fromUTF8 ("\xe2\x97\x80OUT"), small, ink, { 12, 178 + drop, 40, 9 }, juce::Justification::centredLeft);
        print (g, juce::String::fromUTF8 ("IN\xe2\x97\x80"), small, ink, { 186, 148 + drop, 40, 9 }, juce::Justification::centredRight);
        const Rect plate (58, 146 + drop, 50, 42);
        g.setColour (badge);
        g.fillRect (plate);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRect (plate, 1.0f);
        print (g, "DE7", font ("Arial Black", 24), badgeInk, plate.reduced (2.0f));
        print (g, "DELAY/ECHO", font ("Helvetica Neue", 14), ink, { 110, 156 + drop, 116, 20 }, juce::Justification::centredLeft);

        // the slope down to the treadle, and the treadle face with its four grip slots
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.18f), 0, 194 + drop, juce::Colours::white.withAlpha (0.08f), 0, 212 + drop, false));
        g.fillRect (body.getX(), 194.0f + drop, body.getWidth(), 18.0f);
        const Rect face (18, 214 + drop, 200, 120);
        g.setColour (juce::Colours::black.withAlpha (0.2f));
        g.drawRoundedRectangle (face.translated (0.0f, 1.5f), 10.0f, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (face, 10.0f);
        const auto top = face.getY() + 15.0f, bottom = face.getBottom() - 15.0f;
        for (auto [x, y] : { std::pair { 34.0f, top }, std::pair { 202.0f, top }, std::pair { 34.0f, bottom }, std::pair { 202.0f, bottom } })
        {
            const Rect slot (x - 9.0f, y - 4.0f, 18.0f, 8.0f);
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation (juce::degreesToRadians ((x < 100.0f) == (y < face.getCentreY()) ? 25.0f : -25.0f), x, y));
            g.setColour (juce::Colours::black.withAlpha (0.3f));
            g.fillRoundedRectangle (slot, 4.0f);
            g.setColour (juce::Colours::white.withAlpha (0.3f));
            g.drawRoundedRectangle (slot.translated (0.0f, 1.0f), 4.0f, 0.8f);
        }
        // the cast Ibanez logo
        const auto logo = font ("Bodoni 72", 40);
        const auto logoY = face.getCentreY() - 26.0f;
        print (g, "Ibanez", logo, juce::Colours::white.withAlpha (0.35f), { 30, logoY + 2, 180, 52 });
        print (g, "Ibanez", logo, juce::Colour (0xff6c6f74), { 28, logoY, 180, 52 });
    };
    return d;
}
} // namespace

const PanelDesign* findPanelDesign (const juce::String& pedalId)
{
    static const std::map<juce::String, PanelDesign> designs {
        { "lovetonedoppelganger", doppelganger() },
        { "lovetonemeatball", meatball() },
        { "lovetoneringstinger", ringStinger() },
        { "lovetoneflange", flange() },
        { "lovetonewobulator", wobulator() },
        { "lovetonebrownsource", brownSource() },
        { "lovetonebigcheese", bigCheese() },
        { "rogermayeraxisfuzz", axisFuzz() },
        { "rogermayeroctavia", octavia() },
        { "solasoundmk4hybrid", toneBender() },
        { "marshallguvnor", guvnor() },
        { "marshallbluesbreaker", bluesbreaker() },
        { "bixonicexpandora", expandora() },
        { "devievershoegazer", shoegazer() },
        { "ibanezde7", ibanezDE7() },
    };
    const auto it = designs.find (pedalId);
    return it != designs.end() ? &it->second : nullptr;
}
} // namespace pe
