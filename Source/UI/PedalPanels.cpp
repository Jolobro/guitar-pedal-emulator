#include "AutopilotFace.h"
#include "DeadReckoningFace.h"
#include "DewPointFace.h"
#include "GliderFuzzFace.h"
#include "SayAgainFace.h"
#include "SkywaveFace.h"
#include "LivingFace.h"
#include "OriginalFaces.h"
#include "PanelFonts.h"
#include "PedalPanels.h"
#include "Pedals/Line6AM4.h"
#include "Pedals/Line6FM4.h"
#include "Pedals/Line6MM4.h"
#include "Pedals/Line6DL4.h"       // the DL4 panel prints what each knob does on the chosen model
#include "Pedals/BossCE1.h"        // the CE-1 panel marks which side its stomp switches are on
#include "Pedals/SIBEchodrive.h"   // the Echodrive panel prints its delay time
#include "Pedals/DBARooms.h"       // the Rooms panel says what FREQ and DEPTH do in the chosen mode
#include "Pedals/DOD250.h"          // the DOD 250 panel changes colour with its version
#include "Pedals/MXRDistortion.h"   // the MXR panel changes with the mode
#include "Pedals/DunlopWah.h"      // the Cry Baby panel names its circuits
#include "Pedals/MXRPhaser.h"      // the MXR panel lights the controls of the chosen phaser
#include "Pedals/DigiTechWhammy.h" // the Whammy panel lights the LED of the selected setting
#include "Pedals/YamahaSPX90.h"     // the SPX90 panel prints its settings on the LCD

#include <map>
#include <tuple>

namespace pe
{
namespace
{
using Pt = juce::Point<float>;
using Rect = juce::Rectangle<float>;

juce::Font font (const juce::String& name, float height, bool bold = true)
{
    return panelFont (name, height, bold ? juce::Font::bold : juce::Font::plain);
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

        const auto thin = panelFont ("Avenir Next", 17.0f, juce::Font::plain);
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
    static constexpr float drop = 74.0f; // everything under the control deck moved down for the added row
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
//==============================================================================
/** Text as an outline path (for bubble letters drawn with a fill and a stroke). */
juce::Path textPath (const juce::String& text, const juce::Font& f, float x, float baseline)
{
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (f, text, x, baseline);
    juce::Path p;
    glyphs.createPath (p);
    return p;
}

PanelDesign fuzzFactory()
{
    static const juce::Colour ink (0xff141414);
    PanelDesign d;
    d.width = 430;
    d.height = 310;
    d.at = { { 58, 78 }, { 136, 78 }, { 214, 78 }, { 292, 78 }, { 370, 78 } }; // vol gate comp drive stab
    d.bypassAt = { 182, 222 };
    d.ledAt = Pt (182, 172);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::glossyDome;
    d.knobDiameter = 68.0f;
    d.printKnobLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect)
    {
        // hand-lettered control names
        const auto hand = font ("Chalkboard SE", 25.0f);
        for (auto [text, x] : { std::pair { "vol", 58.0f }, std::pair { "gate", 136.0f }, std::pair { "comp", 214.0f },
                                std::pair { "drive", 292.0f }, std::pair { "stab", 370.0f } })
            print (g, text, hand, ink, { x - 40, 116, 80, 30 });
        printRotated (g, "out", font ("Chalkboard SE", 15.0f), ink, { 0, 140, 40, 18 }, 90.0f);
        printRotated (g, "in", font ("Chalkboard SE", 15.0f), ink, { 398, 140, 30, 18 }, 90.0f);

        // little painted doodles between the knobs
        auto star = [&] (Pt c, float r, juce::Colour col)
        {
            juce::Path p;
            p.addStar (c, 5, r * 0.45f, r, 0.0f);
            g.setColour (col);
            g.fillPath (p);
        };
        star ({ 97, 36 }, 9.0f, juce::Colour (0xfff5c518));
        g.setColour (juce::Colour (0xff9d8fd6));
        g.fillEllipse (166, 28, 16, 16);
        g.setColour (juce::Colours::white);
        g.drawEllipse (169, 31, 10, 10, 1.2f);
        g.drawLine (174, 31, 174, 41, 1.2f);
        for (int i = 0; i < 6; ++i) // a red-and-white flower
        {
            const auto a = (float) i * juce::MathConstants<float>::twoPi / 6.0f;
            g.setColour (i % 2 == 0 ? juce::Colour (0xffe0382f) : juce::Colours::white);
            g.fillEllipse (331 + 6.0f * std::sin (a) - 4.0f, 34 - 6.0f * std::cos (a) - 4.0f, 8, 8);
        }
        g.setColour (juce::Colour (0xff3faa3c));
        g.fillEllipse (328, 31, 6, 6);

        // the bubble-letter logo, every letter its own colour
        const juce::Colour colours[] { juce::Colour (0xffe8262b), juce::Colour (0xffef6a1c), juce::Colour (0xfff2a516),
                                       juce::Colour (0xfff7d21b), juce::Colour (0xffe8262b), juce::Colour (0xffef6a1c) };
        auto bubble = [&] (const juce::String& word, float x, float baseline, float size, int colourOffset)
        {
            const auto f = font ("Chalkboard SE", size);
            float cx = x;
            for (int i = 0; i < word.length(); ++i)
            {
                const auto letter = word.substring (i, i + 1);
                auto p = textPath (letter, f, cx, baseline + (i % 2 == 0 ? 0.0f : -3.0f));
                g.setColour (ink);
                g.strokePath (p, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (colours[(size_t) ((i + colourOffset) % 6)]);
                g.fillPath (p);
                cx += juce::GlyphArrangement::getStringWidth (f, letter) * 0.92f;
            }
        };
        bubble ("Fuzz", 26, 222, 66, 0);
        bubble ("Factory", 16, 280, 52, 3);

        // the ZVEX "planet Z" badge above the LED
        g.setColour (ink);
        g.drawEllipse (172, 146, 20, 20, 1.5f);
        print (g, "Z", font ("Futura", 13), ink, { 172, 146, 20, 20 });
        g.drawEllipse (163, 152, 38, 8, 1.0f);

        print (g, "VEXTER SERIES", font ("Helvetica Neue", 12), ink, { 250, 156, 150, 16 });
        print (g, "Z V E X", font ("Futura", 44), ink, { 230, 176, 190, 48 });
        print (g, "E F F E C T S", font ("Futura", 17), ink, { 240, 226, 170, 22 });
    };
    return d;
}

/** An original cartoon cat (a tuxedo cat sitting up, tail curled round), drawn at c, height h. */
void drawCat (juce::Graphics& g, Pt c, float h)
{
    const auto s = h / 100.0f;
    const auto at = [&] (float x, float y) { return Pt (c.x + x * s, c.y + y * s); };
    const juce::Colour black (0xff1b1b1f), white (0xfffaf6ee), outline (0xff0b0b0d);
    const juce::PathStrokeType stroke (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    // tail, curling round the front paws
    juce::Path tail;
    tail.startNewSubPath (at (22, 38));
    tail.cubicTo (at (48, 30), at (46, 52), at (18, 50));
    g.setColour (outline);
    g.strokePath (tail, juce::PathStrokeType (9.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (black);
    g.strokePath (tail, juce::PathStrokeType (6.0f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // body: a pear shape, black with a white chest
    juce::Path body;
    body.startNewSubPath (at (-12, -12));
    body.cubicTo (at (-30, 10), at (-30, 48), at (-16, 52));
    body.lineTo (at (16, 52));
    body.cubicTo (at (30, 48), at (30, 10), at (12, -12));
    body.closeSubPath();
    g.setColour (black);
    g.fillPath (body);
    juce::Path chest;
    chest.startNewSubPath (at (-8, -6));
    chest.cubicTo (at (-16, 18), at (-12, 44), at (0, 50));
    chest.cubicTo (at (12, 44), at (16, 18), at (8, -6));
    chest.closeSubPath();
    g.setColour (white);
    g.fillPath (chest);
    g.setColour (outline);
    g.strokePath (body, stroke);
    // white front paws
    for (float x : { -9.0f, 9.0f })
    {
        g.setColour (white);
        g.fillEllipse (Rect (at (x - 7, 45), at (x + 7, 55)));
        g.setColour (outline);
        g.drawEllipse (Rect (at (x - 7, 45), at (x + 7, 55)), 1.6f);
    }

    // head: round, with pointed ears
    juce::Path head;
    head.startNewSubPath (at (-26, -24));
    head.lineTo (at (-24, -52)); // left ear tip
    head.lineTo (at (-10, -40));
    head.quadraticTo (at (0, -43), at (10, -40));
    head.lineTo (at (24, -52)); // right ear tip
    head.lineTo (at (26, -24));
    head.cubicTo (at (28, -4), at (14, 4), at (0, 4));
    head.cubicTo (at (-14, 4), at (-28, -4), at (-26, -24));
    head.closeSubPath();
    g.setColour (black);
    g.fillPath (head);
    g.setColour (outline);
    g.strokePath (head, stroke);
    // pink inner ears
    g.setColour (juce::Colour (0xfff2a0b0));
    for (float side : { -1.0f, 1.0f })
    {
        juce::Path ear;
        ear.addTriangle (at (side * 21, -46), at (side * 21, -32), at (side * 12, -38));
        g.fillPath (ear);
    }
    // white muzzle blaze
    juce::Path muzzle;
    muzzle.addEllipse (Rect (at (-13, -16), at (13, 3)));
    g.setColour (white);
    g.fillPath (muzzle);
    juce::Path blaze;
    blaze.addTriangle (at (0, -34), at (-6, -14), at (6, -14));
    g.fillPath (blaze);

    // big green eyes with a glint
    for (float x : { -11.0f, 11.0f })
    {
        const Rect eye (at (x - 6, -30), at (x + 6, -16));
        g.setColour (juce::Colour (0xff8fd14f));
        g.fillEllipse (eye);
        g.setColour (outline);
        g.drawEllipse (eye, 1.2f);
        g.fillEllipse (Rect (at (x - 2, -28), at (x + 2, -18)));
        g.setColour (juce::Colours::white);
        g.fillEllipse (Rect (at (x + 1, -27), at (x + 3.4f, -24.6f)));
    }
    // nose, mouth and whiskers
    juce::Path nose;
    nose.addTriangle (at (-3, -12), at (3, -12), at (0, -9));
    g.setColour (juce::Colour (0xffe77d93));
    g.fillPath (nose);
    juce::Path mouth;
    mouth.startNewSubPath (at (-5, -6));
    mouth.quadraticTo (at (-2, -4), at (0, -8.5f));
    mouth.quadraticTo (at (2, -4), at (5, -6));
    g.setColour (outline);
    g.strokePath (mouth, juce::PathStrokeType (1.3f));
    g.setColour (outline.withAlpha (0.8f));
    for (float side : { -1.0f, 1.0f })
        for (float dy : { -3.0f, 1.0f })
            g.drawLine (juce::Line<float> (at (side * 12, -8 + dy * 0.4f), at (side * 32, -10 + dy * 1.6f)), 1.0f);
}

PanelDesign fuzzFactory7()
{
    static const juce::Colour orange (0xfff2741f), cream (0xfffbf3e6), ink (0xff181818), red (0xffd8231f);
    const Pt centre (165, 150);
    static constexpr float radius = 96.0f;
    auto around = [centre] (float degrees)
    {
        const auto a = juce::degreesToRadians (degrees);
        return Pt (centre.x + radius * std::sin (a), centre.y - radius * std::cos (a));
    };
    PanelDesign d;
    d.width = 330;
    d.height = 450;
    // vol, gate, comp, drive, stab, tone, subs ("fat" on the pedal), tone footswitch
    d.at = { around (-104), around (-52), around (0), around (52), around (104), around (-154), around (154), { 64, 400 } };
    d.bypassAt = { 266, 400 };
    d.ledAt = Pt (centre.x, centre.y + 24);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::whiteScallop;
    d.knobDiameter = 48.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = cream;
    d.art = [centre] (juce::Graphics& g, Rect)
    {
        // one clean star outline behind the knob ring
        juce::Path star;
        star.addStar (centre, 5, 62.0f, 128.0f, 0.0f);
        g.setColour (cream);
        g.strokePath (star, juce::PathStrokeType (5.0f, juce::PathStrokeType::mitered));
        g.setColour (ink);
        g.strokePath (star, juce::PathStrokeType (1.2f, juce::PathStrokeType::mitered));

        // the window onto the two germanium transistors
        const Rect window (centre.x - 40, centre.y - 40, 80, 80);
        g.setColour (juce::Colour (0xff0d0d10));
        g.fillEllipse (window);
        g.setColour (juce::Colour (0xffd23a2a).withAlpha (0.35f));
        g.drawEllipse (window.reduced (3.0f), 3.0f);
        for (float dx : { -17.0f, 17.0f })
        {
            const Rect can (centre.x + dx - 13, centre.y - 19, 26, 26);
            g.setColour (juce::Colour (0xffe9b4a6).withAlpha (0.6f));
            g.drawEllipse (can.expanded (2.5f), 2.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffd9d6d2), can.getX(), can.getY(),
                                                     juce::Colour (0xff6b625c), can.getRight(), can.getBottom(), false));
            g.fillEllipse (can);
            g.setColour (juce::Colour (0xffb04a36));
            for (float leg : { -5.0f, 0.0f, 5.0f })
                g.drawLine (centre.x + dx + leg, centre.y + 8, centre.x + dx + leg * 1.4f, centre.y + 30, 1.0f);
        }

        // control names round the window, each facing its knob
        const auto small = font ("Futura", 11.0f);
        for (auto [name, degrees] : { std::pair { "VOLUME", -104.0f }, std::pair { "GATE", -52.0f }, std::pair { "COMP", 0.0f },
                                      std::pair { "DRIVE", 52.0f }, std::pair { "STAB", 104.0f }, std::pair { "TONE", -154.0f },
                                      std::pair { "FAT", 154.0f } })
        {
            const auto a = juce::degreesToRadians (degrees);
            const Pt p (centre.x + 54.0f * std::sin (a), centre.y - 54.0f * std::cos (a));
            auto rotation = degrees;
            if (std::abs (degrees) > 90.0f)
                rotation += 180.0f; // keep the lower names upright
            printRotated (g, name, small, cream, { p.x - 30, p.y - 7, 60, 14 }, rotation);
        }

        // the title, kept simple
        print (g, "FUZZ FACTORY", font ("Futura", 30), cream, { 18, 270, 250, 36 }, juce::Justification::centredLeft);
        const Rect seven (262, 262, 52, 52);
        g.setColour (cream);
        g.fillEllipse (seven);
        print (g, "7", font ("Futura", 40), red, seven.translated (0, 1));
        print (g, "ZVEX", font ("Futura", 14), cream.withAlpha (0.85f), { 18, 306, 80, 16 }, juce::Justification::centredLeft);

        drawCat (g, { 165, 370 }, 96.0f);
    };
    return d;
}

} // namespace

//==============================================================================
/** Boss compact plate: OUTPUT / INPUT legends with their arrows (signal flows right to left). */
static void bossJackLegends (juce::Graphics& g, juce::Colour ink, float y)
{
    const auto helv = panelFont ("Helvetica Neue", "Bold", 13.0f);
    const auto arrow = [&g, ink] (float x0, float x1, float yy)
    {
        juce::Path p;
        p.startNewSubPath (x1, yy);
        p.lineTo (x0 + 2.0f, yy);
        p.startNewSubPath (x0 + 7.0f, yy - 5.5f);
        p.lineTo (x0 + 1.5f, yy);
        p.lineTo (x0 + 7.0f, yy + 5.5f);
        g.setColour (ink);
        g.strokePath (p, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    arrow (15, 31, y);
    print (g, "OUTPUT", helv, ink, { 35, y - 8.0f, 64, 16 }, juce::Justification::centredLeft);
    print (g, "INPUT", helv, ink, { 134, y - 8.0f, 54, 16 }, juce::Justification::centredRight);
    arrow (189, 206, y);
}

/** Boss compact rubber pad with the BOSS logo moulded in; the logo's badge starts at logoAt. */
static void bossPad (juce::Graphics& g, Rect pad, Pt logoAt, float logoScale)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (pad.translated (0.0f, 1.5f).expanded (1.0f), 7.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff252622), pad.getX(), pad.getY(),
                                             juce::Colour (0xff161714), pad.getX(), pad.getBottom(), false));
    g.fillRoundedRectangle (pad, 6.0f);
    juce::Random rng (3);
    for (int i = 0; i < 700; ++i) // matte rubber grain
    {
        g.setColour (juce::Colours::white.withAlpha (0.015f + 0.02f * rng.nextFloat()));
        g.fillRect (pad.getX() + rng.nextFloat() * pad.getWidth(), pad.getY() + rng.nextFloat() * pad.getHeight(), 1.0f, 1.0f);
    }

    // moulded logo: a raised outline caught by the light on its top edge, no colour of its own
    const auto place = juce::AffineTransform::scale (logoScale).translated (logoAt);
    const auto emboss = [&g, &place] (juce::Path p)
    {
        p.applyTransform (place);
        g.setColour (juce::Colours::white.withAlpha (0.13f));
        g.strokePath (p, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (0.0f, -0.8f));
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.strokePath (p, juce::PathStrokeType (1.2f), juce::AffineTransform::translation (0.0f, 0.8f));
        g.setColour (juce::Colour (0xff1e1f1b));
        g.fillPath (p);
    };
    juce::Path badge; // the square badge with its "b"
    badge.addRoundedRectangle (0.0f, 0.0f, 34.0f, 34.0f, 3.0f);
    emboss (badge);
    juce::Path b;
    b.addRoundedRectangle (9.0f, 5.0f, 4.5f, 24.0f, 1.0f);
    b.addEllipse (9.0f, 13.0f, 17.0f, 16.0f);
    juce::Path hole;
    hole.addEllipse (13.5f, 17.0f, 8.0f, 8.0f);
    b.addPath (hole);
    b.setUsingNonZeroWinding (false);
    emboss (b);

    juce::GlyphArrangement ga;
    ga.addFittedText (widened (panelFont ("Arial Black", 50.0f, juce::Font::plain), 1.1f),
                      "BOSS", 40.0f, -4.0f, 122.0f, 42.0f, juce::Justification::centred, 1);
    juce::Path word;
    ga.createPath (word);
    emboss (word);
}

//==============================================================================
/** Boss OD-3, from the user's photo: orange-yellow compact box, big Level and Drive knobs either side of
    the CHECK LED, the small checkered Tone knob between them, the hinged plate printed OUTPUT / INPUT
    and "OverDrive OD-3" over a black rubber pad with the BOSS logo moulded in. */
static PanelDesign bossOD3()
{
    static const juce::Colour ink (0xff1a1714);
    PanelDesign d;
    d.width = 220;
    d.height = 412;
    d.at = { { 55, 52 }, { 110, 92 }, { 162, 52 } }; // Level, Tone, Drive
    d.knobStyle = PanelDesign::KnobStyle::bossBig;
    d.knobStyles = { PanelDesign::KnobStyle::bossBig, PanelDesign::KnobStyle::bossChecker, PanelDesign::KnobStyle::bossBig };
    d.knobDiameter = 60.0f;
    d.knobDiameters = { 60.0f, 44.0f, 60.0f };
    d.treadle = juce::Rectangle<float> (4.0f, 136.0f, 212.0f, 270.0f);
    d.bypassAt = { 110, 270 };
    d.ledAt = Pt (109, 26);
    d.ledCaption = false;
    d.screws = false;
    d.printKnobLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        const auto helv = [] (float h) { return panelFont ("Helvetica Neue", "Bold", h); };
        const auto dot = [&g] (Pt p) { g.setColour (ink); g.fillEllipse (p.x - 2.3f, p.y - 2.3f, 4.6f, 4.6f); };

        // the fixed top section is a touch lighter than the hinged plate
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (body.withBottom (133.0f));

        // knob markings: a dot at 12 o'clock and one at each end of the travel
        for (float x : { 55.0f, 162.0f })
        {
            dot ({ x + 1.5f, 19.0f });
            dot ({ x - 17.0f, 87.0f });
            dot ({ x + 20.0f, 87.0f });
        }
        print (g, "LEVEL", helv (13.5f), ink, { 22, 98, 70, 16 });
        print (g, "DRIVE", helv (13.5f), ink, { 127, 98, 70, 16 });
        print (g, "TONE", helv (13.0f), ink, { 80, 55, 60, 15 });
        print (g, "CHECK", helv (8.5f), ink, { 84, 11, 50, 10 });

        // the seam where the plate hinges up
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRect (body.getX(), 133.0f, body.getWidth(), 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        g.fillRect (body.getX(), 135.0f, body.getWidth(), 1.0f);

        bossJackLegends (g, ink, 160.0f);

        // model name
        print (g, "OverDrive", panelFont ("Avenir Next", "Medium", 52.0f), ink, { 10, 192, 200, 46 });
        print (g, "OD-3", panelFont ("Avenir Next", "Medium", 27.0f), ink, { 130, 230, 74, 24 },
               juce::Justification::centredRight);

        bossPad (g, Rect (11, 257, 199, 124), Pt (30, 268), 1.0f);
    };
    return d;
}


//==============================================================================
/** Boss HM-2W Heavy Metal (Waza Craft), from the user's photo: black compact box, four orange-capped
    knobs in a row (LEVEL, COLOR MIX L and H under a bracket, DIST.), CHECK LED top centre, orange
    lettering, "Heavy Metal HM-2w" on the plate and the Waza Craft badge on the rubber pad. The S/C mode
    switch is on top (Boss moved it there on the HM-2W); the photo doesn't show it, so its spot is a guess. */
static PanelDesign bossHM2W()
{
    static const juce::Colour orange (0xffe9852f);
    PanelDesign d;
    d.width = 220;
    d.height = 393;
    d.at = { { 39, 62 }, { 87, 62 }, { 134, 62 }, { 181, 62 }, { 42, 21 } }; // Level, Low, High, Dist, Mode
    d.knobStyle = PanelDesign::KnobStyle::bossOrange;
    d.knobDiameter = 36.0f;
    d.treadle = juce::Rectangle<float> (4.0f, 126.0f, 212.0f, 262.0f);
    d.bypassAt = { 110, 300 };
    d.ledAt = Pt (110, 24);
    d.ledCaption = false;
    d.screws = false;
    d.printKnobLabels = false;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchText = orange;
    d.printSwitchLabels = false;
    d.labelColour = orange;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        const auto helv = [] (float h) { return panelFont ("Helvetica Neue", "Bold", h); };
        const auto dot = [&g] (Pt p) { g.setColour (orange); g.fillEllipse (p.x - 1.9f, p.y - 1.9f, 3.8f, 3.8f); };

        // the fixed top section is a touch lighter than the hinged plate
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRect (body.withBottom (123.0f));

        for (float x : { 39.0f, 87.0f, 134.0f, 181.0f })
        {
            dot ({ x, 41.0f });
            dot ({ x - 16.0f, 87.0f });
            dot ({ x + 16.0f, 87.0f });
        }
        print (g, "CHECK", helv (7.5f), orange, { 85, 7, 50, 10 });
        print (g, "S", helv (8.5f), orange, { 17, 16, 10, 10 });  // mode switch: Standard left, Custom right
        print (g, "C", helv (8.5f), orange, { 57, 16, 10, 10 });
        print (g, "LEVEL", helv (12.5f), orange, { 11, 93, 56, 15 });
        print (g, "DIST.", helv (12.5f), orange, { 153, 93, 56, 15 });
        print (g, "L", helv (7.5f), orange, { 71, 92, 10, 9 });
        print (g, "H", helv (7.5f), orange, { 140, 92, 10, 9 });
        print (g, "COLOR MIX", helv (6.8f), orange, { 82, 92, 57, 9 });
        g.setColour (orange); // the bracket under COLOR MIX
        g.fillRect (75.0f, 104.0f, 71.0f, 1.3f);
        g.fillRect (75.0f, 100.0f, 1.3f, 5.0f);
        g.fillRect (144.7f, 100.0f, 1.3f, 5.0f);

        // the seam where the plate hinges up
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRect (body.getX(), 123.0f, body.getWidth(), 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.fillRect (body.getX(), 125.0f, body.getWidth(), 1.0f);

        bossJackLegends (g, orange, 150.0f);
        print (g, "Heavy Metal", panelFont ("Avenir Next", "Demi Bold", 31.0f), orange, { 14, 191, 192, 32 });
        print (g, "HM-2w", panelFont ("Avenir Next", "Demi Bold", 15.0f), orange, { 120, 217, 70, 16 },
               juce::Justification::centredRight);

        bossPad (g, Rect (22, 239, 176, 135), Pt (40, 254), 0.85f);

        // the Waza Craft badge: a black plate with a pale border, 技 and the name in white
        const Rect badge (52, 288, 116, 29);
        g.setColour (juce::Colour (0xff0b0b0b));
        g.fillRoundedRectangle (badge, 3.0f);
        g.setColour (juce::Colour (0xffb8b8b4));
        g.drawRoundedRectangle (badge.reduced (1.5f), 2.5f, 1.0f);
        print (g, juce::String::fromUTF8 ("\xe6\x8a\x80"), panelFont ("Hiragino Mincho ProN", "W6", 24.0f),
               juce::Colours::white, { 55, 289, 28, 27 });
        print (g, "WAZA CRAFT", helv (11.5f), juce::Colours::white, { 84, 293, 82, 15 }, juce::Justification::centredLeft);
        g.setColour (juce::Colours::white);
        g.fillRect (84.0f, 309.0f, 80.0f, 1.0f);
    };
    return d;
}

//==============================================================================
/** TKOG Oxford Drive V2, from the user's photo: 1590B matte black box with gold rounded lettering,
    BASS / CONTOUR / TREBLE across the top, the CLIP and VOICE mini toggles beside GAIN and VOLUME,
    the big OXFORD DRIVE title, script "tkog" bottom left, clear LED and "BYPASS" bottom right. */
static PanelDesign oxfordDrive()
{
    static const juce::Colour gold (0xffd9b45a);
    PanelDesign d;
    d.width = 262;
    d.height = 430;
    // Bass, Contour, Treble, Gain, Volume, Clip, Voice
    d.at = { { 50, 96 }, { 131, 96 }, { 212, 96 }, { 172, 190 }, { 226, 190 }, { 40, 190 }, { 112, 190 } };
    d.bypassAt = { 131, 368 };
    d.ledAt = Pt (212, 352);
    d.ledCaption = false;
    d.screws = false;
    d.jacks = 2;
    d.knobStyle = PanelDesign::KnobStyle::marshall; // black ribbed knobs, white pointer
    d.knobDiameter = 38.0f;
    d.printKnobLabels = false;
    d.labelColour = gold;
    d.switchText = gold;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // matte finish: a faint speckle
        juce::Random rng (7);
        for (int i = 0; i < 900; ++i)
        {
            g.setColour (juce::Colours::white.withAlpha (0.018f + 0.02f * rng.nextFloat()));
            g.fillRect (body.getX() + rng.nextFloat() * body.getWidth(), body.getY() + rng.nextFloat() * body.getHeight(), 1.0f, 1.0f);
        }
        const auto rounded = [] (float h) { return panelFont ("Arial Rounded MT Bold", h, juce::Font::plain); };
        const auto label = rounded (10.5f);
        // jack legends along the top edge (OUTPUT left, INPUT right, power between)
        print (g, "OUTPUT", rounded (7.5f), gold, { body.getX() + body.getWidth() * 0.25f - 30, 40, 60, 9 });
        print (g, "INPUT", rounded (7.5f), gold, { body.getX() + body.getWidth() * 0.75f - 30, 40, 60, 9 });
        print (g, "+9V DC", rounded (7.5f), gold, { 106, 22, 50, 9 });
        struct Name { float x, y; const char* text; };
        for (auto n : { Name { 50, 96, "BASS" }, Name { 131, 96, "CONTOUR" }, Name { 212, 96, "TREBLE" },
                        Name { 172, 190, "GAIN" }, Name { 226, 190, "VOLUME" } })
            print (g, n.text, label, gold, { n.x - 34, n.y - 36, 68, 12 });
        // the contour symbol: a hump then a dip, above the name
        {
            juce::Path s;
            s.startNewSubPath (116, 51);
            s.cubicTo (121, 43, 126, 43, 131, 51);
            s.cubicTo (136, 59, 141, 59, 146, 51);
            g.setColour (gold);
            g.strokePath (s, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        print (g, "OXFORD", rounded (44.0f), gold, { 14, 232, 234, 48 });
        print (g, "DRIVE", rounded (44.0f), gold, { 14, 276, 234, 48 });
        print (g, "tkog", font ("Snell Roundhand", 30), gold, { 12, 386, 90, 36 }, juce::Justification::centredLeft);
        print (g, "BYPASS", rounded (8.0f), gold, { 186, 362, 52, 10 });
    };
    return d;
}

//==============================================================================
/** Electro-Harmonix Deluxe Memory Man (big box), from the user's photo (2026-12-13): brushed
    aluminium, a black triangle with the logo, red DELUXE, printed knob scales. */
static PanelDesign memoryMan()
{
    static const juce::Colour red (0xffcf2a22), ink (0xff26272a), silver (0xffdedfdc);
    PanelDesign d;
    d.width = 400;
    d.height = 330;
    // Level, Blend, Feedback, Delay, Depth (printed "Chorus-Vibrato"), Chorus/Vibrato switch on the top edge
    d.at = { { 260, 76 }, { 352, 76 }, { 352, 166 }, { 352, 254 }, { 264, 256 }, { 340, 10 } };
    d.bypassAt = { 72, 258 };
    d.ledAt = Pt (74, 46);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::ehx;
    d.knobDiameter = 52.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // brushed aluminium: fine horizontal grain
        juce::Random rng (1978);
        for (float y = body.getY(); y < body.getBottom(); y += 1.0f)
        {
            g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.02f + 0.04f * rng.nextFloat()));
            g.drawHorizontalLine ((int) y, body.getX(), body.getRight());
        }

        // the black panel: a triangle running down from the top left, squared off at the bottom
        juce::Path black;
        black.startNewSubPath (10, 22);
        black.lineTo (306, 236);
        black.lineTo (306, 314);
        black.lineTo (10, 314);
        black.closeSubPath();
        black = black.createPathWithRoundedCorners (5.0f);
        g.setColour (juce::Colour (0xff141416));
        g.fillPath (black);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.strokePath (black, juce::PathStrokeType (0.8f));

        // printed scales: an arc with tick marks round each knob
        auto scale = [&] (Pt c, juce::Colour arc, juce::Colour ticks, int n)
        {
            const float r = 31.0f;
            juce::Path p;
            p.addCentredArc (c.x, c.y, r, r, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
            g.setColour (arc);
            g.strokePath (p, juce::PathStrokeType (1.1f));
            g.setColour (ticks);
            for (int i = 0; i < n; ++i)
            {
                const auto a = juce::degreesToRadians (-135.0f + 270.0f * (float) i / (float) (n - 1));
                const Pt dir (std::sin (a), -std::cos (a));
                g.drawLine (juce::Line<float> (c + dir * r, c + dir * (r + 5.0f)), 1.0f);
            }
        };
        for (auto c : { Pt (260, 76), Pt (352, 76), Pt (352, 166), Pt (352, 254) })
            scale (c, red, ink, 11);
        scale ({ 264, 256 }, silver, silver, 11);

        // control names
        const auto label = font ("Helvetica Neue", 10.5f, false);
        print (g, "Level", label, ink, { 225, 112, 70, 13 });
        print (g, "Blend", label, ink, { 317, 112, 70, 13 });
        print (g, "Feedback", label, ink, { 317, 202, 70, 13 });
        print (g, "Delay", label, ink, { 317, 290, 70, 13 });
        print (g, "Chorus-Vibrato", font ("Helvetica Neue", 10.5f), juce::Colours::white, { 214, 292, 100, 13 });

        // the overload LED (unlit: the plugin has no level meters on its pedals)
        const Rect ol (251, 131, 10, 10);
        g.setColour (juce::Colour (0xff4a1410));
        g.fillEllipse (ol);
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.fillEllipse (ol.reduced (3.0f).translated (-1.0f, -1.5f));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (ol, 1.0f);
        print (g, "OverLoad", font ("Helvetica Neue", 9.5f, false), ink, { 226, 143, 60, 12 });

        // top edge: power switch, jacks, and their legends
        auto jack = [&] (float x)
        {
            const Pt c (x, 9);
            juce::Path nut;
            nut.addPolygon (c, 6, 8.5f, 0.0f);
            g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe4e5e7), c.x, c.y - 8, juce::Colour (0xff6c6e72), c.x, c.y + 8, false));
            g.fillPath (nut);
            g.setColour (juce::Colour (0xff121213));
            g.fillEllipse (c.x - 5.0f, c.y - 5.0f, 10.0f, 10.0f);
        };
        for (auto x : { 147.0f, 216.0f, 281.0f })
            jack (x);
        g.setColour (juce::Colour (0xff1a1a1c)); // the power slide switch, top left
        g.fillRoundedRectangle (62, 5, 18, 9, 1.5f);
        g.setColour (juce::Colour (0xff3a3a3e));
        g.fillRoundedRectangle (64, 6, 7, 7, 1.0f);
        const auto small = font ("Helvetica Neue", 9.5f, false);
        print (g, "Power", small, red, { 49, 24, 50, 12 });
        print (g, "Echo Out", small, ink, { 117, 24, 60, 12 });
        print (g, "Direct Out", small, ink, { 186, 24, 60, 12 });
        print (g, "Input", small, ink, { 251, 24, 60, 12 });
        print (g, "Chorus-", small, ink, { 300, 24, 40, 12 }, juce::Justification::centredRight);
        print (g, "Vibrato", small, red, { 340, 24, 44, 12 }, juce::Justification::centredLeft);

        // "Echo/Chorus/Vibrato" along the edge of the triangle
        {
            juce::Graphics::ScopedSaveState save (g);
            g.addTransform (juce::AffineTransform::rotation (std::atan2 (214.0f, 296.0f), 163.0f, 96.0f));
            g.setFont (panelFont ("Helvetica Neue", 15.0f, juce::Font::bold | juce::Font::italic));
            g.setColour (red);
            g.drawText ("Echo/Chorus/Vibrato", Rect (73, 87, 180, 18), juce::Justification::centred);
        }

        // DELUXE: red block letters outlined in white
        {
            const auto f = font ("Arial Black", 27.0f);
            auto p = textPath ("DELUXE", f, 0.0f, 0.0f);
            const auto bounds = p.getBounds();
            p.applyTransform (juce::AffineTransform::scale (118.0f / bounds.getWidth(), 1.35f)
                                  .translated (22.0f - bounds.getX() * 118.0f / bounds.getWidth(), 163.0f));
            g.setColour (juce::Colours::white);
            g.strokePath (p, juce::PathStrokeType (3.0f, juce::PathStrokeType::mitered));
            g.setColour (red);
            g.fillPath (p);
        }

        // MEMORY MAN: wide outlined letters, cut through by a thin line like the original's lettering
        auto bigWord = [&] (const juce::String& word, Rect box)
        {
            auto p = textPath (word, font ("Futura", 50.0f, false), 0.0f, 0.0f);
            const auto b = p.getBounds();
            p.applyTransform (juce::AffineTransform::fromTargetPoints (b.getTopLeft(), box.getTopLeft(),
                                                                       b.getTopRight(), box.getTopRight(),
                                                                       b.getBottomLeft(), box.getBottomLeft()));
            g.setColour (juce::Colour (0xffe6e6e2));
            g.fillPath (p);
            g.setColour (juce::Colour (0xff141416));
            g.fillRect (box.getX(), box.getY() + box.getHeight() * 0.56f, box.getWidth(), 1.6f);
            g.strokePath (p, juce::PathStrokeType (0.8f));
        };
        bigWord ("MEMORY", { 18, 180, 228, 38 });
        bigWord ("MAN", { 98, 224, 120, 38 });

        // maker's mark
        print (g, "electro-harmonix", font ("American Typewriter", 17.0f), juce::Colour (0xffcfcfcb), { 16, 290, 164, 20 }, juce::Justification::centredLeft);
        print (g, "MADE IN U.S.A.", font ("Helvetica Neue", 7.5f), juce::Colour (0xffcfcfcb), { 180, 296, 50, 10 }, juce::Justification::centredLeft);
    };
    return d;
}

/** JHS Muffuletta: matte black box, four yellow knobs, the mode icons round the selector and a
    steaming muffuletta sandwich (traced from the product photo, scaled to 236 x 436). */
PanelDesign muffuletta()
{
    static const juce::Colour ink (0xfff2c400);
    PanelDesign d;
    d.width = 236;
    d.height = 436;
    d.at = { { 63, 78 }, { 63, 166 }, { 172, 78 }, { 172, 166 } }; // volume, tone, sustain, mode
    d.bypassAt = { 118, 390 };
    d.ledAt = Pt (176, 384);
    d.ledAmber = true;
    d.ledCaption = false;
    d.screws = false;
    d.jacks = 1;
    d.knobStyle = PanelDesign::KnobStyle::jhs;
    d.knobDiameter = 64.0f;
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = 90.0f; // 3 o'clock, then clockwise round to 9 o'clock and one more (Hizumitas)
    d.rotaryStepDeg = 36.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;

    // the mode icons, in the rotary's order; s = size (about the icon's half-width)
    static const auto icon = [] (juce::Graphics& g, int which, Pt c, float s, float stroke)
    {
        g.setColour (ink);
        juce::Path p;
        switch (which)
        {
            case 0: // the op-amp (Siamese Dream) slot: a tall, thin-lined heart with a little stem at the tip
            {
                p.startNewSubPath (c.x, c.y + s * 1.25f);
                p.cubicTo (c.x + s * 0.3f, c.y + s * 0.6f, c.x + s * 1.05f, c.y + s * 0.1f, c.x + s * 0.95f, c.y - s * 0.6f);
                p.cubicTo (c.x + s * 0.85f, c.y - s * 1.2f, c.x + s * 0.1f, c.y - s * 1.15f, c.x, c.y - s * 0.5f);
                p.cubicTo (c.x - s * 0.1f, c.y - s * 1.15f, c.x - s * 0.85f, c.y - s * 1.2f, c.x - s * 0.95f, c.y - s * 0.6f);
                p.cubicTo (c.x - s * 1.05f, c.y + s * 0.1f, c.x - s * 0.3f, c.y + s * 0.6f, c.x, c.y + s * 1.25f);
                p.quadraticTo (c.x + s * 0.05f, c.y + s * 1.5f, c.x - s * 0.15f, c.y + s * 1.7f);
                g.strokePath (p, juce::PathStrokeType (stroke * 0.85f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                return;
            }
            case 1: // ram's head: a curled horn and a little face
            {
                for (int i = 0; i <= 40; ++i)
                {
                    const auto t = (float) i / 40.0f, a = t * 3.4f * juce::MathConstants<float>::pi;
                    const Pt q (c.x - s * 0.3f + s * 0.75f * (1.0f - t) * std::cos (a), c.y + s * 0.75f * (1.0f - t) * std::sin (a));
                    i == 0 ? p.startNewSubPath (q) : p.lineTo (q);
                }
                p.startNewSubPath (c.x + s * 0.35f, c.y - s * 0.35f);
                p.quadraticTo (c.x + s * 1.2f, c.y - s * 0.1f, c.x + s * 0.9f, c.y + s * 0.6f);
                p.quadraticTo (c.x + s * 0.5f, c.y + s * 0.9f, c.x + s * 0.2f, c.y + s * 0.5f);
                p.startNewSubPath (c.x + s * 1.0f, c.y + s * 0.15f);
                p.quadraticTo (c.x + s * 1.5f, c.y - s * 0.4f, c.x + s * 1.3f, c.y + s * 0.5f);
                g.strokePath (p, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.fillEllipse (c.x + s * 0.55f, c.y + s * 0.05f, s * 0.22f, s * 0.22f);
                return;
            }
            case 2: // triangle
                p.addTriangle (c.x, c.y - s * 0.85f, c.x + s * 0.95f, c.y + s * 0.75f, c.x - s * 0.95f, c.y + s * 0.75f);
                g.strokePath (p, juce::PathStrokeType (stroke * 1.2f, juce::PathStrokeType::mitered));
                return;
            case 3: // pi
                print (g, juce::String::fromUTF8 ("\xcf\x80"), font ("Georgia", s * 2.4f), ink, { c.x - s * 1.3f, c.y - s * 1.4f, s * 2.6f, s * 2.6f });
                return;
            case 4: // star
                p.addStar (c, 5, s * 0.42f, s, 0.0f);
                g.fillPath (p);
                return;
            case 5: // Civil War cannon: barrel aimed up-right over a spoked wheel
            {
                juce::Path barrel;
                barrel.addQuadrilateral (c.x - s * 1.3f, c.y + s * 0.15f, c.x - s * 1.3f, c.y + s * 0.65f,
                                         c.x + s * 1.2f, c.y - s * 0.15f, c.x + s * 1.2f, c.y - s * 0.55f);
                g.fillPath (barrel);
                g.fillEllipse (c.x + s * 1.1f, c.y - s * 0.6f, s * 0.35f, s * 0.5f);
                const Pt w (c.x - s * 0.35f, c.y + s * 0.55f);
                g.drawEllipse (w.x - s * 0.5f, w.y - s * 0.5f, s, s, stroke);
                for (int i = 0; i < 4; ++i)
                {
                    const auto a = (float) i * juce::MathConstants<float>::pi / 4.0f;
                    g.drawLine (w.x - s * 0.5f * std::cos (a), w.y - s * 0.5f * std::sin (a), w.x + s * 0.5f * std::cos (a), w.y + s * 0.5f * std::sin (a), stroke * 0.7f);
                }
                return;
            }
            case 6: // Hizumitas: an elk's head, after the Elk Sustainar it recreates
            {
                for (float side : { -1.0f, 1.0f })
                {
                    auto at = [&] (float x, float y) { return Pt (c.x + side * s * x, c.y + s * y); };
                    p.startNewSubPath (at (0.2f, 0.1f)); // main beam, then three tines
                    p.quadraticTo (at (1.15f, -0.1f), at (1.1f, -1.25f));
                    p.startNewSubPath (at (0.55f, 0.0f));
                    p.lineTo (at (0.4f, -0.75f));
                    p.startNewSubPath (at (0.92f, -0.35f));
                    p.lineTo (at (0.7f, -1.15f));
                    p.startNewSubPath (at (0.8f, -0.15f));
                    p.lineTo (at (1.5f, -0.5f));
                }
                g.strokePath (p, juce::PathStrokeType (stroke * 0.85f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                juce::Path head;
                head.startNewSubPath (c.x - s * 0.45f, c.y + s * 0.15f);
                head.lineTo (c.x + s * 0.45f, c.y + s * 0.15f);
                head.lineTo (c.x + s * 0.2f, c.y + s * 1.15f);
                head.lineTo (c.x - s * 0.2f, c.y + s * 1.15f);
                head.closeSubPath();
                g.fillPath (head);
                return;
            }
            default: return;
        }
    };

    d.art = [] (juce::Graphics& g, Rect body)
    {
        // matte powder coat: a faint fixed speckle
        juce::Random rng (2015);
        for (int i = 0; i < 1400; ++i)
        {
            g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f));
            g.fillRect (body.getX() + rng.nextFloat() * body.getWidth(), body.getY() + rng.nextFloat() * body.getHeight(), 1.0f, 1.0f);
        }

        const auto labels = font ("DIN Condensed", 14.0f);
        print (g, "VOLUME", labels, ink, { 23, 112, 80, 16 });
        print (g, "SUSTAIN", labels, ink, { 132, 112, 80, 16 });
        print (g, "TONE", labels, ink, { 23, 200, 80, 16 });

        // mode icons round the selector, 36 degrees apart from 3 o'clock
        const Pt mode (172, 166);
        for (int i = 0; i < 7; ++i)
        {
            const auto a = juce::degreesToRadians (90.0f + 36.0f * (float) i);
            icon (g, i, mode + Pt (std::sin (a), -std::cos (a)) * 45.0f, 6.0f, 1.4f);
        }

        // steam
        const auto wobbly = juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        g.setColour (ink);
        for (auto [x, top, h] : { std::tuple { 101.0f, 238.0f, 30.0f }, std::tuple { 117.0f, 228.0f, 38.0f }, std::tuple { 133.0f, 240.0f, 20.0f } })
        {
            juce::Path s;
            s.startNewSubPath (x, top + h);
            s.cubicTo (x - 7.0f, top + h * 0.7f, x + 7.0f, top + h * 0.35f, x, top);
            g.strokePath (s, wobbly);
        }

        // the sandwich: domed top bun with crust marks, the mode icons as the filling, wavy layers, bottom bun
        const auto line = juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        juce::Path bun;
        bun.startNewSubPath (63, 302);
        bun.cubicTo (66, 282, 172, 278, 178, 300);
        bun.cubicTo (150, 303, 92, 305, 63, 302);
        g.strokePath (bun, line);
        for (float x = 74.0f; x < 166.0f; x += 7.5f)
        {
            // slanted crust marks just under the dome's edge
            auto domeAt = [] (float xx) { return 285.5f + 0.0055f * (xx - 120.0f) * (xx - 120.0f); };
            g.drawLine (x, domeAt (x) + 9.0f, x + 5.0f, domeAt (x + 5.0f) + 3.0f, 1.3f);
        }
        const int order[] { 3, 4, 1, 5, 0, 2, 6 }; // as drawn in the photo: pi, star, ram, cannon, heart (JHS on the real one), triangle; then the elk
        for (int i = 0; i < 7; ++i)
            icon (g, order[i], { 74.0f + 15.0f * (float) i, i == 6 ? 310.0f : 309.0f }, i == 6 ? 3.6f : 4.2f, 1.1f);
        for (float y : { 316.0f, 320.0f })
        {
            juce::Path wave;
            wave.startNewSubPath (64, y);
            for (float x = 64.0f; x <= 176.0f; x += 4.0f)
                wave.lineTo (x, y + 1.6f * std::sin (x * 0.55f + y));
            g.strokePath (wave, juce::PathStrokeType (1.2f));
        }
        juce::Path bottom;
        bottom.startNewSubPath (62, 318);
        bottom.cubicTo (66, 334, 172, 334, 178, 318);
        g.strokePath (bottom, line);
    };
    return d;
}

//==============================================================================
/** Klon Centaur (gold), from the user's photo (2026-12-14): mustard-gold box, three oxblood
    knobs, oxblood serif lettering, the centaur line drawing. Drawn in the photo's pixels scaled
    by 0.36: X = (x - 380) * 0.36, Y = (y - 120) * 0.36. */
static PanelDesign klonCentaur()
{
    static const juce::Colour ink (0xff7a2618);
    PanelDesign d;
    d.width = 400;
    d.height = 302;
    d.at = { { 65, 74 }, { 198, 74 }, { 331, 74 } }; // Gain, Treble, Output
    d.bypassAt = { 263, 247 };
    d.ledAt = Pt (28, 120);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::klon;
    d.knobDiameter = 58.0f;
    d.printKnobLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // matte powder coat: a faint speckle
        juce::Random rng (1994);
        for (int i = 0; i < 1400; ++i)
        {
            g.setColour ((i % 3 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.03f + 0.03f * rng.nextFloat()));
            g.fillRect (body.getX() + rng.nextFloat() * body.getWidth(), body.getY() + rng.nextFloat() * body.getHeight(), 1.0f, 1.0f);
        }
        const auto serif = panelFont ("Baskerville", 15.0f, juce::Font::plain).withExtraKerningFactor (0.08f);
        print (g, "GAIN", serif, ink, { 25, 113, 80, 16 });
        print (g, "TREBLE", serif, ink, { 148, 113, 100, 16 });
        print (g, "OUTPUT", serif, ink, { 281, 113, 100, 16 });
        print (g, "CENTAUR", panelFont ("Baskerville", 14.0f, juce::Font::plain).withExtraKerningFactor (0.06f),
               ink, { 291, 240, 80, 16 }, juce::Justification::centredLeft);
        print (g, "TM", panelFont ("Baskerville", 5.0f, juce::Font::plain), ink, { 366, 248, 9, 6 });

        // the centaur, in the photo's coordinates
        juce::Path c;
        auto stroke = [&c] (std::initializer_list<float> pts)
        {
            auto it = pts.begin();
            c.startNewSubPath (it[0], it[1]);
            for (size_t i = 2; i + 1 < pts.size(); i += 2)
                c.lineTo (it[i], it[i + 1]);
        };
        auto curve = [&c] (float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3)
        {
            c.startNewSubPath (x0, y0);
            c.cubicTo (x1, y1, x2, y2, x3, y3);
        };
        // sword: a long leaf blade, a cross-guard and the fist
        curve (503, 646, 535, 628, 570, 619, 598, 615);
        curve (503, 646, 540, 640, 572, 630, 598, 624);
        stroke ({ 597, 604, 603, 633 });
        c.addEllipse (600, 607, 13, 14);
        // sword arm: fist, forearm down to the elbow, up to the shoulder
        curve (611, 617, 625, 636, 640, 652, 655, 655);
        curve (655, 655, 672, 655, 690, 648, 706, 643);
        curve (613, 625, 626, 646, 640, 664, 658, 666);
        curve (658, 666, 678, 664, 694, 660, 708, 656);
        // head, beard and neck
        c.addEllipse (722, 590, 26, 32);
        curve (726, 612, 730, 626, 742, 628, 746, 614);
        stroke ({ 730, 624, 728, 640 });
        stroke ({ 742, 626, 746, 640 });
        // pointing arm, out to the right
        curve (750, 640, 800, 637, 860, 640, 912, 646);
        curve (762, 655, 810, 651, 860, 652, 902, 653);
        stroke ({ 902, 653, 916, 647, 912, 646 });
        // shoulders and torso, down into the horse's chest
        curve (706, 643, 716, 640, 728, 640, 750, 640);
        curve (708, 656, 712, 680, 724, 705, 728, 735);
        curve (762, 655, 760, 684, 756, 708, 770, 742);
        stroke ({ 735, 668, 742, 684, 754, 676 });
        // horse: back, rump, tail
        curve (728, 735, 700, 738, 650, 742, 606, 772);
        curve (606, 772, 575, 786, 552, 815, 556, 860);
        curve (566, 790, 548, 820, 560, 850, 576, 866);
        // chest and belly
        curve (770, 742, 790, 750, 802, 760, 806, 778);
        curve (642, 820, 690, 814, 745, 815, 784, 806);
        // hind legs (planted, under the rump)
        curve (606, 772, 596, 800, 604, 818, 622, 828);
        stroke ({ 622, 828, 640, 868, 618, 892, 600, 896 });
        stroke ({ 642, 820, 660, 862, 640, 888 });
        stroke ({ 662, 820, 690, 856, 722, 878, 738, 896, 716, 898 });
        stroke ({ 690, 818, 712, 850, 740, 870 });
        // front legs (rearing, to the right)
        stroke ({ 784, 806, 806, 808, 838, 786, 862, 818, 852, 830 });
        stroke ({ 806, 778, 832, 772, 870, 798 });
        stroke ({ 770, 812, 800, 846, 790, 860 });
        stroke ({ 760, 810, 772, 836, 780, 850 });

        g.setColour (ink);
        g.strokePath (c, juce::PathStrokeType (4.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (-380.0f, -120.0f).scaled (0.36f));
    };
    return d;
}

//==============================================================================
/** Montreal Assembly Count to 5, from the user's photo: plain sky-blue box, four white fluted
    knobs down the left with their names printed beside them, the M / Q / E mini toggles and the
    RGB LED on the right, soft switch bottom left, bypass bottom right. The four small knobs (the
    Q-held layers) and their names are additions: the real pedal reaches them by holding Q. */
static PanelDesign countTo5()
{
    static const juce::Colour ink (0xff0e1013);
    PanelDesign d;
    d.width = 250;
    d.height = 410;
    d.at = {
        { 47, 56 },   // Mix
        { 47, 117 },  // Dir 1
        { 47, 179 },  // Len B / Len S / Dir 2
        { 47, 243 },  // Fbk / Rand / Dir 3
        { 147, 153 }, // M (the switch draws its lever 15 px left of this point)
        { 179, 153 }, // Q
        { 212, 153 }, // E
        { 52, 364 },  // Soft footswitch
        { 142, 254 }, // Filter / Tempo
        { 204, 254 }, // LFO / Variance
        { 142, 300 }, // Depth / Heads
        { 204, 300 }, // Distance
    };
    d.knobDiameters = { 0, 0, 0, 0, 0, 0, 0, 0, 25, 25, 25, 25 };
    d.bypassAt = { 178, 364 };
    d.ledAt = Pt (164, 214);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::whiteScallop;
    d.knobDiameter = 44.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect)
    {
        const auto big = font ("Helvetica Neue", 14.5f);
        auto lines = [&] (Pt knob, std::initializer_list<const char*> names)
        {
            const auto n = (float) names.size();
            float y = knob.y - 7.0f * (n - 1.0f) - 4.0f;
            for (auto* name : names)
            {
                print (g, name, big, ink, { knob.x + 25.0f, y - 7.0f, 60.0f, 15.0f }, juce::Justification::centredLeft);
                y += 14.0f;
            }
        };
        lines ({ 47, 56 }, { "MIX" });
        lines ({ 47, 117 }, { "DIR 1" });
        lines ({ 47, 179 }, { "LEN B", "LEN S", "DIR 2" });
        lines ({ 47, 243 }, { "FBK", "RAND", "DIR 3" });
        for (auto [name, x] : { std::pair { "M", 132.0f }, std::pair { "Q", 164.0f }, std::pair { "E", 197.0f } })
            print (g, name, big, ink, { x - 10.0f, 118.0f, 20.0f, 15.0f });

        // the added Q-layer knobs: small print, Mode 1 name over Mode 3 name
        const auto small = font ("Helvetica Neue", 7.5f);
        for (auto [c, top, bottom] : { std::tuple { Pt (142, 254), "FILTER", "TEMPO" }, std::tuple { Pt (204, 254), "LFO", "VARIANCE" },
                                       std::tuple { Pt (142, 300), "DEPTH", "HEADS" }, std::tuple { Pt (204, 300), "DISTANCE", "" } })
        {
            print (g, top, small, ink.withAlpha (0.8f), { c.x - 30.0f, c.y + 13.0f, 60.0f, 9.0f });
            print (g, bottom, small, ink.withAlpha (0.8f), { c.x - 30.0f, c.y + 21.0f, 60.0f, 9.0f });
        }
    };
    return d;
}

#include "EHXModulationPanels.inc"
#include "EQDPanels.inc"
#include "DigiTechPanels.inc"
#include "ChaseBlissPanels.inc"
#include "LostFoundPanel.inc"
#include "FenderPanels.inc"
#include "AutopilotPanel.inc"
#include "GliderFuzzPanel.inc"
#include "SkywavePanel.inc"
#include "OriginalsPanels.inc"
#include "DewPointPanel.inc"
#include "DeadReckoningPanel.inc"
#include "SayAgainPanel.inc"
#include "TKOGPanels.inc"
#include "SSBSPanels.inc"
#include "FairfieldPanels.inc"
#include "JHSPanels.inc"
#include "MoogPanels.inc"
#include "OverdrivePanels.inc"
#include "ManticPanel.inc"
#include "ReelPanels.inc"
#include "EBSPanels.inc"
#include "CarlMartinPanel.inc"
#include "YamahaPanels.inc"
#include "Line6Panels.inc"
#include "Line6FoursPanels.inc"
#include "SIBPanel.inc"
#include "DunlopPanel.inc"
#include "BossCE1Panel.inc"
#include "BossPanels.inc"
#include "MXRDistortionPanel.inc"
#include "MXRPhaserPanel.inc"
#include "MXRDynaCompPanel.inc"
#include "DODPanels.inc"
#include "UtilityPanels.inc"
#include "EAEPanel.inc"
#include "DBAPanel.inc"
#include "DBAFuzzPanels.inc"
#include "DBADigitalPanels.inc"
#include "Tech21Panel.inc"
#include "HughesKettnerPanel.inc"

const PanelDesign* findPanelDesign (const juce::String& pedalId)
{
    // functions, called one at a time: a list of finished designs took 135 KB of stack, and Windows only has 1 MB
    static constexpr std::pair<const char*, PanelDesign (*)()> makers[] {
        { "noisegate", noiseGate },
        { "lovetonedoppelganger", doppelganger },
        { "lovetonemeatball", meatball },
        { "lovetoneringstinger", ringStinger },
        { "lovetoneflange", flange },
        { "lovetonewobulator", wobulator },
        { "lovetonebrownsource", brownSource },
        { "lovetonebigcheese", bigCheese },
        { "rogermayeraxisfuzz", axisFuzz },
        { "rogermayeroctavia", octavia },
        { "solasoundmk4hybrid", toneBender },
        { "marshallguvnor", guvnor },
        { "marshallbluesbreaker", bluesbreaker },
        { "bixonicexpandora", expandora },
        { "tech21xxl", tech21XXL },
        { "hktubefactor", hkTubeFactor },
        { "hktubeman", hkTubeman },
        { "hkrotosphere", hkRotosphere },
        { "tech21doubledrive", tech21DoubleDrive },
        { "tech21bassdriver", tech21BassDriver },
        { "tech21sansamp", tech21SansAmp },
        { "devievershoegazer", shoegazer },
        { "ibanezde7", ibanezDE7 },
        { "zvexfuzzfactory", fuzzFactory },
        { "zvexfuzzfactory7", fuzzFactory7 },
        { "bossod3", bossOD3 },
        { "bosshm2", bossHM2W },
        { "bossce1", bossCE1 },
        { "tkogoxforddrive", oxfordDrive },
        { "ehxdeluxememoryman", memoryMan },
        { "ehxsmallstone", smallStone },
        { "ehxsmallclone", smallClone },
        { "ehxbadstone", badStone },
        { "ehxechoflanger", echoflanger },
        { "ehxdoublemuff", doubleMuff },
        { "mtlasmcountto5", countTo5 },
        { "jhsmuffuletta", muffuletta },
        { "jhspackrat", packRat },
        { "jhsbonsai", bonsai },
        { "jhsclover", clover },
        { "kloncentaur", klonCentaur },
        { "crowtherhotcake", hotCake },
        { "fulltoneocd", fulltoneOCD },
        { "eaelongsword", eaeLongsword },
        { "mxrdistortion", mxrDistortion },
        { "mxrdynacomp", mxrDynaComp },
        { "dod250", dodOverdrive250 },
        { "dod440", dodEnvelopeFilter440 },
        { "dodgonkulator", dodGonkulator },
        { "fendergodzilla", fenderGodzilla },
        { "fendershieldsblender", fenderShieldsBlender },
        { "autopilot", autopilotPanel },
        { "tkogeq201", tkogEQ201 },
        { "eqdrainbowmachine", rainbowMachine },
        { "digitechwhammy", digitechWhammy },
        { "chaseblissmood", chaseBlissMood },
        { "chaseblissbadmood", chaseBlissBadMood },
        { "ehxmicrosynth", microSynth },
        { "ssbsmini", ssbsMini },
        { "fairfieldaccountant", fairfieldAccountant },
        { "fairfieldbarbershop", fairfieldBarbershop },
        { "fairfield20more", fairfield20More },
        { "fairfieldrogerthat", fairfieldRogerThat },
        { "fairfieldshallowwater", fairfieldShallowWater },
        { "fairfieldmeetmaude", fairfieldMeetMaude },
        { "fairfieldrandysrevenge", fairfieldRandysRevenge },
        { "chaseblisslostfound", chaseBlissLostFound },
        { "moogmf101s", moogMF101S },
        { "moogmf102s", moogMF102S },
        { "moogmf103s", moogMF103S },
        { "moogmf104s", moogMF104S },
        { "moogmf105s", moogMF105S },
        { "moogmf107s", moogMF107S },
        { "moogmf108s", moogMF108S },
        { "moogmf109s", moogMF109S },
        { "manticflexpro", manticFlexPro },
        { "twindeck", twinDeckPanel },
        { "drumrunner", drumRunnerPanel },
        { "afterglow", afterglowPanel },
        { "ebsvalvedrive", ebsValveDrive },
        { "ebsmultidrive", ebsMultiDrive },
        { "carlmartincomplimiter", carlMartinCompressor },
        { "yamahaspx90er2", yamahaSPX90 },
        { "line6dl4", line6DL4 },
        { "line6mm4", line6MM4 },
        { "line6fm4", line6FM4 },
        { "line6dm4", line6DM4 },
        { "line6am4", line6AM4 },
        { "sibvaridrive", sibVaridrive },
        { "sibechodrive", sibEchodrive },
        { "dunlopcrybaby", dunlopWah },
        { "bossbd2", bossBD2 },
        { "bossds1", bossDS1 },
        { "bossmt2", bossMT2 },
        { "bossfz5", bossFZ5 },
        { "bossdf2", bossDF2 },
        { "bossmz2", bossMZ2 },
        { "bossce2", bossCE2 },
        { "bossdc2", bossDC2 },
        { "bossvb2", bossVB2 },
        { "bossbf3", bossBF3 },
        { "bosstr2", bossTR2 },
        { "bosspn2", bossPN2 },
        { "bosssl2", bossSL2 },
        { "bossdm2", bossDM2 },
        { "bossdd8", bossDD8 },
        { "bosste2", bossTE2 },
        { "bossrv6", bossRV6 },
        { "bossps2", bossPS2 },
        { "bossmo2", bossMO2 },
        { "bosstw1", bossTW1 },
        { "bossaw3", bossAW3 },
        { "bossac3", bossAC3 },
        { "mxrphaser", mxrPhaser },
        { "dbatsa2", totalSonicAnnihilation },
        { "dbafuzzwar", fuzzWar },
        { "dbaabsolutedestruction", absoluteDestruction },
        { "dbaspacebender", spaceBender },
        { "dbarooms", roomsPanel },
        { "gliderfuzz", gliderFuzzPanel },
        { "skywave", skywavePanel },
        { "dewpoint", dewPointPanel },
        { "deadreckoning", deadReckoningPanel },
        { "sayagain", sayAgainPanel },
        { "thinice", thinIcePanel },
        { "murmuration", murmurationPanel },
        { "twelveclocks", twelveClocksPanel },
        { "allclear", allClearPanel },
        { "faultline", faultLinePanel },
        { "porchlight", porchLightPanel },
        { "heliopause", heliopausePanel },
        { "waxandwane", waxAndWanePanel },
    };
    static const auto designs = []
    {
        std::map<juce::String, PanelDesign> made;
        for (const auto& [id, make] : makers)
            made.emplace (id, make());
        return made;
    }();
    const auto it = designs.find (pedalId);
    return it != designs.end() ? &it->second : nullptr;
}
} // namespace pe
