// DigiTech panels. Included by PedalPanels.cpp inside its anonymous namespace
// (uses its Pt / Rect / font / print helpers).

//==============================================================================
namespace whammyPanel
{
// Photo pixels (750 x 887, Whammy V front) scaled by 0.48.
constexpr float rowY0 = 40.3f, rowStep = 13.54f;
constexpr float harmonyLedX = 222.0f, whammyLedX = 328.0f;

/** Where the LED for selector position i sits: 0-9 the Whammy column, 10-18 the Harmony column,
    19-20 Detune Shallow / Deep. */
inline Pt ledFor (int i)
{
    if (i < 10)
        return { whammyLedX, rowY0 + rowStep * (float) i };
    if (i < 19)
        return { harmonyLedX, rowY0 + rowStep * (float) (i - 10) };
    return i == 19 ? Pt (218.0f, 181.5f) : Pt (331.0f, 181.5f);
}

inline void led (juce::Graphics& g, Pt c, bool on, float r = 2.6f)
{
    if (on)
    {
        g.setColour (juce::Colour (0xffff3020).withAlpha (0.4f));
        g.fillEllipse (Rect (r * 4.4f, r * 4.4f).withCentre (c));
    }
    g.setColour (on ? juce::Colour (0xffff4a30) : juce::Colour (0xff4a0d0b));
    g.fillEllipse (Rect (r * 2.0f, r * 2.0f).withCentre (c));
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.drawEllipse (Rect (r * 2.0f, r * 2.0f).withCentre (c), 0.7f);
}

/** A small up or down triangle, as printed before each interval. */
inline void arrow (juce::Graphics& g, Pt c, bool up, juce::Colour colour)
{
    juce::Path p;
    if (up)
        p.addTriangle (c.x, c.y - 2.4f, c.x - 2.2f, c.y + 1.8f, c.x + 2.2f, c.y + 1.8f);
    else
        p.addTriangle (c.x, c.y + 2.4f, c.x - 2.2f, c.y - 1.8f, c.x + 2.2f, c.y - 1.8f);
    g.setColour (colour);
    g.fillPath (p);
}

//==============================================================================
// The Drop Tune side of the Whammy DT, after the drawing and cover photo in its manual: the settings
// climb away from the selector above it (SHIFT UP) and fall away below it (SHIFT DOWN).
constexpr float dropSeam = 354.0f;
const Rect dropFrame { 363.0f, 19.0f, 180.0f, 173.0f };
const Pt dropSelector { 453.0f, 105.5f }, dropSwitch { 508.0f, 264.0f }, momentarySwitch { 508.0f, 370.0f };
const Pt whammySwitch { 243.0f, 366.0f }, onSwitch { 311.0f, 366.0f };
constexpr float switchLedRise = 36.0f;

/** The pill of Drop Tune setting i (0 = Down Oct + Dry .. 17 = Up Oct + Dry). */
inline Rect dropPill (int i)
{
    const bool up = i >= 9;
    const int column = up ? i - 9 : 8 - i; // 0 = one semitone .. 8 = Oct + Dry
    const float width = column < 7 ? 15.0f : column == 7 ? 25.0f : 31.0f;
    const float x = 367.0f + 16.4f * (float) juce::jmin (column, 7) + (column == 8 ? 26.4f : 0.0f);
    const float away = 20.0f + 4.4f * (float) column; // from the middle of the frame
    return Rect (width, 27.0f).withCentre ({ x + width * 0.5f, dropSelector.y + (up ? -away : away) });
}

/** Its LED: at the end that faces the selector. */
inline Pt dropLed (int i)
{
    const auto r = dropPill (i);
    return { r.getCentreX(), i >= 9 ? r.getBottom() - 6.0f : r.getY() + 6.0f };
}

/** The selected setting's LED, white-hot in the middle so it shows on the red pills too. */
inline void dropLit (juce::Graphics& g, int i)
{
    const auto c = dropLed (i);
    led (g, c, true, 2.8f);
    g.setColour (juce::Colour (0xffffe9d8));
    g.fillEllipse (Rect (3.4f, 3.4f).withCentre (c));
    g.setColour (juce::Colours::white.withAlpha (0.9f));
    g.drawRoundedRectangle (dropPill (i), 6.5f, 1.3f);
}

/** The "DT" under the Whammy logo: square letters, the T's stem an arrow pointing down. */
inline juce::Path dtLogo (Rect r)
{
    juce::Path p;
    const float h = r.getHeight() * 0.72f, bar = h * 0.3f, w = r.getWidth();
    juce::Path d, hole;
    d.startNewSubPath (0.0f, 0.0f);
    for (auto q : { Pt (w * 0.38f, 0.0f), Pt (w * 0.46f, h * 0.22f), Pt (w * 0.46f, h * 0.78f), Pt (w * 0.38f, h), Pt (0.0f, h) })
        d.lineTo (q);
    d.closeSubPath();
    d.addRectangle (bar, bar, w * 0.46f - 2.0f * bar, h - 2.0f * bar);
    d.setUsingNonZeroWinding (false);
    juce::Path t;
    const float stem = w * 0.76f, half = bar * 0.55f, head = r.getHeight();
    t.startNewSubPath (w * 0.51f, 0.0f);
    for (auto q : { Pt (w, 0.0f), Pt (w, bar), Pt (stem + half, bar), Pt (stem + half, head * 0.62f), Pt (stem + half * 2.9f, head * 0.62f), Pt (stem, head),
                    Pt (stem - half * 2.9f, head * 0.62f), Pt (stem - half, head * 0.62f), Pt (stem - half, bar), Pt (w * 0.51f, bar) })
        t.lineTo (q);
    t.closeSubPath();
    p.addPath (d);
    p.addPath (t);
    p.setUsingNonZeroWinding (false);
    p.applyTransform (juce::AffineTransform::translation (r.getX(), r.getY()));
    return p;
}

/** Everything printed on the Drop Tune side. */
inline void dropArt (juce::Graphics& g, juce::Colour red, juce::Colour panelBlack, juce::Colour grey, juce::Colour white)
{
    // where the Whammy V's box ends and this side begins
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (Rect (dropSeam, 0.0f, 1.2f, 430.0f));
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.fillRect (Rect (dropSeam + 1.2f, 0.0f, 1.0f, 430.0f));

    // the panel: red above, black below
    g.setColour (grey);
    g.fillRoundedRectangle (dropFrame, 3.0f);
    const auto inner = dropFrame.reduced (3.0f);
    g.setColour (red);
    g.fillRect (inner);
    g.setColour (panelBlack);
    g.fillRect (inner.withTop (dropSelector.y));

    const auto title = font ("Arial", 10.0f, true);
    print (g, "SHIFT UP", title, white, { 369.0f, 25.0f, 80.0f, 12.0f }, juce::Justification::centredLeft);
    print (g, "SHIFT DOWN", title, white, { 369.0f, 174.0f, 80.0f, 12.0f }, juce::Justification::centredLeft);

    for (int i = 0; i < pe::whammy::numDrops; ++i)
    {
        const auto r = dropPill (i);
        const bool up = i >= 9;
        const int st = std::abs (pe::whammy::dropSemitones (i));
        g.setColour (up ? panelBlack : red);
        g.fillRoundedRectangle (r, 6.5f);
        auto words = up ? r.withTrimmedBottom (10.5f) : r.withTrimmedTop (10.5f);
        if (pe::whammy::dropAddsDry (i))
        {
            const auto small = font ("Arial", 8.0f, true);
            print (g, "OCT", small, white, words.removeFromTop (words.getHeight() * 0.5f).translated (0.0f, up ? 1.0f : 0.0f));
            print (g, "+DRY", small, white, words.translated (0.0f, up ? 0.0f : -1.0f));
        }
        else
            print (g, st == 12 ? juce::String ("OCT") : juce::String (st), font ("Arial", st == 12 ? 10.0f : 11.5f, true), white, words);
        led (g, dropLed (i), false, 2.4f);
    }

    const auto logo = dtLogo ({ 371.0f, 203.0f, 74.0f, 41.0f });
    g.setColour (juce::Colour (0xff101012));
    g.strokePath (logo, juce::PathStrokeType (5.0f, juce::PathStrokeType::mitered));
    g.setColour (white);
    g.fillPath (logo);

    const auto name = font ("Arial", 11.0f, true);
    print (g, "DROP TUNE", name, white, { 384.0f, 258.0f, 92.0f, 13.0f }, juce::Justification::centredRight);
    print (g, "MOMENTARY", name, white, { 384.0f, 364.0f, 92.0f, 13.0f }, juce::Justification::centredRight);
}

/** A stomp switch's status light, as the panel's own bypass LED. */
inline void statusLed (juce::Graphics& g, Pt stomp, bool on) { led (g, stomp.translated (0.0f, -switchLedRise), on, 4.5f); }
} // namespace whammyPanel

/** DigiTech Whammy V (5th gen), from the user's photo, plus a small plate for the Whammy II
    switch and the II's Mix knob in the empty red space above the footswitch, and the Whammy DT's
    Drop Tune side added on the right: red box, black rubber
    treadle with the red WHAMMY plate down it, the Harmony / Whammy LED columns either side of the
    Classic / Chords toggle and the selector knob, the Detune row, the logo. */
static PanelDesign digitechWhammy()
{
    using namespace whammyPanel;
    static const juce::Colour red (0xffd0202a), panelBlack (0xff121214), grey (0xffd6d6d6), white (0xfff4f4f4);
    PanelDesign d;
    d.width = 554;
    d.height = 426;
    d.at = {
        { 111, 210 }, // Treadle (drawn by the treadle control over expressionArea)
        { 277, 112 }, // Setting selector
        { 277, 55 },  // Classic / Chords
        { 245, 282 }, // Model II / V
        { 309, 280 }, // II Mix
        dropSelector,
        dropSwitch,
        momentarySwitch,
        whammySwitch,
    };
    d.expressionControl = 0;
    d.expressionArea = { 30.0f, 12.0f, 162.0f, 396.0f };
    d.expressionPlate = red;
    d.expressionLogo = "Whammy";
    d.bypassAt = onSwitch;
    d.footswitchLedRise = switchLedRise;
    d.footswitchLeds = false; // drawn below: Drop Tune's also follows MOMENTARY, which has none
    d.printFootswitchLabels = false;
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::smoothBlack;
    d.knobDiameters = { 0.0f, 30.0f, 0.0f, 0.0f, 24.0f, 30.0f };
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -150.0f;
    d.rotaryStepDeg = 15.0f;
    d.rotaryAngles[5] = { 110.0f, 320.0f / (float) (pe::whammy::numDrops - 1) }; // clockwise from Down Oct + Dry, lower right
    d.switchStyle = PanelDesign::SwitchStyle::bat;
    d.switchText = juce::Colours::transparentBlack; // the art prints CLASSIC / CHORDS and II / V
    d.printKnobLabels = false;
    d.printSwitchLabels = false;

    d.art = [] (juce::Graphics& g, Rect)
    {
        // the treadle's well
        g.setColour (juce::Colour (0xff0c0c0d));
        g.fillRoundedRectangle ({ 22.0f, 4.0f, 178.0f, 412.0f }, 12.0f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawRoundedRectangle ({ 22.5f, 4.5f, 177.0f, 411.0f }, 12.0f, 1.0f);

        // the control panel: grey frame, black columns, red centre, white Detune strip
        const Rect frame (211.0f, 19.0f, 130.0f, 173.0f);
        g.setColour (grey);
        g.fillRoundedRectangle (frame, 3.0f);
        g.setColour (panelBlack);
        g.fillRect (Rect (214.0f, 22.0f, 49.0f, 151.0f));
        g.fillRect (Rect (290.0f, 22.0f, 48.0f, 151.0f));
        g.setColour (red);
        g.fillRect (Rect (263.0f, 22.0f, 27.0f, 151.0f));
        g.setColour (white);
        g.fillRect (Rect (214.0f, 173.5f, 124.0f, 16.0f));

        const auto bold = font ("Arial", 8.0f, true);
        print (g, "HARMONY", bold, white, { 214.0f, 23.0f, 49.0f, 10.0f });
        print (g, "WHAMMY", bold, white, { 290.0f, 23.0f, 48.0f, 10.0f });

        // Classic / Chords label box
        g.setColour (white);
        g.fillRoundedRectangle ({ 264.5f, 21.5f, 24.0f, 67.0f }, 2.0f);
        print (g, "CLASSIC", font ("Arial", 6.0f, true), panelBlack, { 262.0f, 22.0f, 30.0f, 7.5f });
        print (g, "CHORDS", font ("Arial", 6.0f, true), panelBlack, { 262.0f, 80.0f, 30.0f, 7.5f });

        // the rows: a black pill per setting with its LED, intervals in white
        const auto rowFont = font ("Arial", 6.6f, true);
        struct Half { bool up; const char* text; };
        const std::pair<Half, Half> harmony[] = {
            { { false, "OCT" }, { true, "OCT" } }, { { false, "5TH" }, { false, "4TH" } }, { { false, "4TH" }, { false, "3RD" } },
            { { true, "5TH" }, { true, "7TH" } },  { { true, "5TH" }, { true, "6TH" } },   { { true, "4TH" }, { true, "5TH" } },
            { { true, "3RD" }, { true, "4TH" } },  { { true, "b3RD" }, { true, "3RD" } },  { { true, "2ND" }, { true, "3RD" } },
        };
        const Half whammyRows[] = { { true, "2 OCT" }, { true, "OCT" }, { true, "5TH" }, { true, "4TH" }, { false, "2ND" },
                                    { false, "4TH" }, { false, "5TH" }, { false, "OCT" }, { false, "2 OCT" } };
        for (int i = 0; i < 10; ++i)
        {
            const float y = rowY0 + rowStep * (float) i;
            g.setColour (juce::Colour (0xff2a2a2d));
            g.drawRoundedRectangle ({ 216.0f, y - 5.2f, 45.0f, 10.4f }, 5.0f, 0.8f);
            g.drawRoundedRectangle ({ 292.0f, y - 5.2f, 44.0f, 10.4f }, 5.0f, 0.8f);

            if (i < 9)
            {
                const auto& [a, b] = harmony[i];
                arrow (g, { 229.0f, y }, a.up, white);
                print (g, a.text, rowFont, white, { 231.0f, y - 4.0f, 14.0f, 8.0f }, juce::Justification::centredLeft);
                arrow (g, { 246.5f, y }, b.up, white);
                print (g, b.text, rowFont, white, { 248.5f, y - 4.0f, 13.0f, 8.0f }, juce::Justification::centredLeft);
                arrow (g, { 297.0f, y }, whammyRows[i].up, white);
                print (g, whammyRows[i].text, rowFont, white, { 299.5f, y - 4.0f, 22.0f, 8.0f }, juce::Justification::centredLeft);
            }
            else
            {
                // the legend: heel interval / toe interval on the ramp
                g.setColour (red);
                g.drawLine (226.0f, y + 3.0f, 258.0f, y - 3.0f, 1.2f);
                g.setColour (grey);
                g.fillRoundedRectangle ({ 243.0f, y - 2.5f, 15.0f, 4.0f }, 1.0f);
                print (g, "DIVE BOMB", font ("Arial", 6.0f, true), white, { 293.0f, y - 4.0f, 31.0f, 8.0f });
            }
            if (i < 9)
                led (g, { harmonyLedX, y }, false);
            led (g, { whammyLedX, y }, false);
        }

        // Detune row
        g.setColour (panelBlack);
        g.fillRoundedRectangle ({ 215.0f, 176.0f, 46.0f, 11.0f }, 5.5f);
        g.fillRoundedRectangle ({ 291.0f, 176.0f, 46.0f, 11.0f }, 5.5f);
        print (g, "SHALLOW", font ("Arial", 6.4f, true), white, { 222.0f, 177.0f, 38.0f, 9.0f });
        print (g, "DEEP", font ("Arial", 6.4f, true), white, { 291.0f, 177.0f, 34.0f, 9.0f });
        print (g, "DETUNE", font ("Arial", 6.6f, true), red, { 261.0f, 177.0f, 31.0f, 9.0f });
        led (g, ledFor (19), false);
        led (g, ledFor (20), false);

        // the logo: outlined letters with a line running out to the right, and TM
        {
            juce::GlyphArrangement ga;
            ga.addFittedText (font ("Arial Black", 25.0f, true), "Whammy", 208.0f, 197.0f, 118.0f, 28.0f, juce::Justification::centredLeft, 1);
            juce::Path p;
            ga.createPath (p);
            g.setColour (white);
            g.strokePath (p, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (red.darker (0.15f));
            g.fillPath (p);
            g.setColour (white);
            g.drawLine (p.getBounds().getRight() + 2.0f, 202.0f, 340.0f, 202.0f, 1.6f);
            print (g, "TM", font ("Arial", 4.5f, false), white, { 333.0f, 196.0f, 8.0f, 5.0f });
        }

        // the added Whammy II plate: model switch and the II's Mix knob
        const Rect plate (213.0f, 236.0f, 127.0f, 78.0f);
        g.setColour (grey);
        g.fillRoundedRectangle (plate, 3.0f);
        g.setColour (panelBlack);
        g.fillRoundedRectangle (plate.reduced (2.5f), 2.0f);
        print (g, "MODEL", font ("Arial", 7.0f, true), white, { 216.0f, 240.0f, 58.0f, 9.0f });
        print (g, "II MIX", font ("Arial", 7.0f, true), white, { 282.0f, 240.0f, 56.0f, 9.0f });
        print (g, "V", font ("Arial Black", 9.0f, true), white, { 258.0f, 257.0f, 14.0f, 11.0f });
        print (g, "II", font ("Arial Black", 9.0f, true), white, { 258.0f, 296.0f, 14.0f, 11.0f });
        for (int i = 0; i <= 10; ++i)
        {
            // the Mix knob's scale, dry to wet
            const float a = juce::degreesToRadians (-135.0f + 27.0f * (float) i);
            const Pt c (309.0f, 280.0f), dir (std::sin (a), -std::cos (a));
            g.setColour (grey.withAlpha (0.8f));
            g.drawLine ({ c + dir * 15.0f, c + dir * (i % 5 == 0 ? 19.0f : 17.0f) }, 0.9f);
        }
        print (g, "DRY", font ("Arial", 5.5f, true), grey, { 287.0f, 298.0f, 14.0f, 7.0f });
        print (g, "WET", font ("Arial", 5.5f, true), grey, { 317.0f, 298.0f, 14.0f, 7.0f });

        // the stomp switches' names
        const auto name = font ("Arial", 11.0f, true);
        print (g, "WHAMMY", name, white, { 213.0f, 394.0f, 60.0f, 13.0f });
        print (g, "ON", name, white, { 281.0f, 394.0f, 60.0f, 13.0f });

        dropArt (g, red, panelBlack, grey, white);

        // the screws round the top
        for (auto p : { Pt (225, 9), Pt (348, 102), Pt (12, 102), Pt (12, 365), Pt (348, 366), Pt (453, 9), Pt (545, 264), Pt (545, 370) })
        {
            g.setColour (juce::Colour (0xff1a1a1c));
            g.fillEllipse (Rect (7.0f, 7.0f).withCentre (p));
            g.setColour (juce::Colour (0xff505055));
            g.drawEllipse (Rect (7.0f, 7.0f).withCentre (p), 0.8f);
        }
    };

    d.live = [] (juce::Graphics& g, const std::vector<float>& v)
    {
        if (v.size() < 9)
            return;
        const int sel = pe::rotaryIndex (v[1], pe::whammy::numSettings);
        led (g, ledFor (sel), true);
        dropLit (g, pe::rotaryIndex (v[5], pe::whammy::numDrops));
        statusLed (g, dropSwitch, pe::DigiTechWhammy::dropSounds (v[6], v[7]));
        statusLed (g, whammySwitch, v[8] >= 0.5f);

        // the model switch's LEDs, and a note when the II never had the chosen setting
        const bool isII = v[3] < 0.5f;
        led (g, { 275.0f, 262.5f }, ! isII, 2.0f);
        led (g, { 275.0f, 301.5f }, isII, 2.0f);
        if (isII)
        {
            const auto note = pe::whammy::setting (sel).onII ? juce::String ("II: CLASSIC ONLY") : juce::String ("NOT ON THE II");
            print (g, note, font ("Arial", 5.5f, true), juce::Colour (0xffff6a50), { 216.0f, 305.0f, 60.0f, 7.0f });
        }
    };
    return d;
}
