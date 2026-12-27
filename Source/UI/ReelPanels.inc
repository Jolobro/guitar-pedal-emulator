// Panels of the Twin Deck, the Drum Runner and the Afterglow: original artwork (these pedals model
// Strymon designs but have their own names and looks). Included by PedalPanels.cpp inside its
// anonymous namespace (uses its Pt / Rect / font / print helpers).

namespace reelart
{
/** A tape reel: a wound pack of tape, three windows, a hub. */
inline void reel (juce::Graphics& g, Pt c, float r, float turn, juce::Colour metal, juce::Colour tape)
{
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillEllipse (Rect (2 * r, 2 * r).withCentre (c.translated (1.5f, 3.0f)));
    g.setColour (metal);
    g.fillEllipse (Rect (2 * r, 2 * r).withCentre (c));
    g.setColour (tape);
    for (int i = 0; i < 3; ++i)
    {
        juce::Path p;
        const float a = turn + juce::MathConstants<float>::twoPi * (float) i / 3.0f;
        p.addPieSegment (Rect (1.76f * r, 1.76f * r).withCentre (c), a - 0.78f, a + 0.78f, 0.42f);
        g.fillPath (p);
    }
    g.setColour (metal.darker (0.5f));
    g.drawEllipse (Rect (2 * r, 2 * r).withCentre (c), 1.0f);
    g.fillEllipse (Rect (0.3f * r, 0.3f * r).withCentre (c));
}
inline void section (juce::Graphics& g, const juce::String& name, Rect r, juce::Colour ink)
{
    g.setColour (juce::Colours::black.withAlpha (0.17f));
    g.fillRoundedRectangle (r, 9.0f);
    g.setColour (ink.withAlpha (0.35f));
    g.drawRoundedRectangle (r, 9.0f, 1.0f);
    print (g, name, font ("Avenir Next", 10.5f), ink.withAlpha (0.8f), r.withHeight (16.0f).translated (0.0f, 2.0f));
}
/** A thin rim round each knob, so black knobs stand out on the dark plate. */
inline void rims (juce::Graphics& g, std::initializer_list<Pt> centres, float diameter, juce::Colour colour)
{
    g.setColour (colour);
    for (auto c : centres)
        g.drawEllipse (Rect (diameter + 7.0f, diameter + 7.0f).withCentre (c), 1.4f);
}
/** The dark inset plate the knobs sit on. */
inline void plate (juce::Graphics& g, Rect r, juce::Colour dark, juce::Colour edge)
{
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.2f), 12.0f);
    g.setGradientFill (juce::ColourGradient (dark.brighter (0.06f), 0, r.getY(), dark.darker (0.35f), 0, r.getBottom(), false));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (edge);
    g.drawRoundedRectangle (r.reduced (1.0f), 11.0f, 1.2f);
}
inline void lit (juce::Graphics& g, Pt c, float size, juce::Colour colour, bool on)
{
    if (on)
    {
        g.setColour (colour.withAlpha (0.3f));
        g.fillEllipse (Rect (2.0f * size, 2.0f * size).withCentre (c));
    }
    g.setColour (on ? colour : colour.darker (2.2f));
    g.fillEllipse (Rect (size, size).withCentre (c));
}
/** Two-way switches' current positions, printed full size (a switch only has room for ON / OFF). */
struct Named { size_t index; Pt at; const char* off; const char* on; };
inline std::function<void (juce::Graphics&, const std::vector<float>&)> names (std::vector<Named> list, juce::Colour ink)
{
    return [list = std::move (list), ink] (juce::Graphics& g, const std::vector<float>& v)
    {
        for (const auto& n : list)
            print (g, v[n.index] >= 0.5f ? n.on : n.off, font ("Avenir Next", 10.0f), ink, { n.at.x + 12.0f, n.at.y - 7.0f, 58.0f, 14.0f }, juce::Justification::centredLeft);
    };
}
} // namespace reelart

/** A lamp with hover help. */
namespace reelart
{
inline PanelDesign::Lamp lamp (Pt at, int index, bool level, juce::Colour lit, const char* tip) { return { at, index, level, lit, tip }; }
} // namespace reelart

/** Controls sit where the real plug-in has them: tape side left, doubler right, tempo column at the edge. */
static PanelDesign twinDeckPanel()
{
    static const juce::Colour cream (0xfff3e6cb), rust (0xffd9793f), brown (0xff4a2a1c), green (0xff4fd84a), ink (0xff1f3a36), teal (0xff2f6a61);
    static constexpr float a = 66, b = 184, c = 296, e = 400, f = 502;
    PanelDesign d;
    d.width = 566;
    d.height = 450;
    d.at = {
        { a, 104 }, { b, 196 }, { a, 200 }, { a, 296 },    // Saturation, Tone, Volume, Low Trim
        { e, 104 }, { c, 196 }, { e, 200 }, { e, 296 },    // Lag Time, Blend, Wobble, AF Rate
        { 66, 24 }, { 480, 24 },                           // Input, Output
        { b - 12, 106 },                                   // Voice
        { c, 106 }, { f, 262 }, { f, 330 }, { f, 104 },    // Type, Wide Stereo, Auto Flange, Sync
        { 260, 44 }, { f, 182 },                           // Headroom, Division
        { b, 300 }, { c, 300 },                            // Tape, Doubler
    };
    d.bypassAt = { a, 404 };
    d.knobStyle = PanelDesign::KnobStyle::smoothBlack;
    d.knobDiameter = 48.0f;
    d.knobDiameters = { 0, 0, 0, 0, 0, 0, 0, 0, 28, 28 };
    d.labelColour = cream;
    d.switchText = juce::Colours::transparentBlack;
    // cream lettering on the dark plate, dark lettering on the white enclosure
    d.inkAt = [] (Pt p) { return p.y > 58.0f && p.y < 376.0f ? cream : ink; };
    auto onPlate = reelart::names ({ { 10, d.at[10], "CLASSIC", "CASSETTE" }, { 12, d.at[12], "OFF", "ON" }, { 13, d.at[13], "OFF", "ON" },
                               { 14, d.at[14], "OFF", "ON" } }, cream);
    auto onWhite = reelart::names ({ { 15, d.at[15], "NORMAL", "STUDIO" } }, ink);
    d.live = [onPlate, onWhite] (juce::Graphics& g, const std::vector<float>& v) { onPlate (g, v); onWhite (g, v); };
    d.lamps = { reelart::lamp ({ 98, 24 }, 0, true, green, "Input level"),
                reelart::lamp ({ 448, 24 }, 1, true, green, "Output level"),
                };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbfaf6), 0, body.getY(), juce::Colour (0xffdcdad3), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 10.0f);
        reelart::plate (g, { 8, 60, 550, 312 }, juce::Colour (0xff151d1b), rust.withAlpha (0.55f));
        reelart::section (g, {}, { 14, 66, 224, 274 }, cream);
        reelart::section (g, {}, { 244, 66, 208, 274 }, cream);
        reelart::section (g, {}, { 458, 62, 94, 304 }, cream);
        reelart::rims (g, { { a, 104 }, { b, 196 }, { a, 200 }, { a, 296 }, { e, 104 }, { c, 196 }, { e, 200 }, { e, 296 } }, 48.0f, rust);
        const Pt left (190, 396), right (410, 396);
        g.setColour (brown);
        g.drawLine ({ left.translated (0, 36), right.translated (0, 36) }, 2.5f);
        reelart::reel (g, left, 36, 0.3f, teal, cream);
        reelart::reel (g, right, 36, 0.75f, rust, cream);
        print (g, "TWIN DECK", font ("Avenir Next", 24.0f), ink, { 228, 382, 144, 28 });
    };
    return d;
}

/** Two rows of knobs with the lit head buttons between them, as on the real unit; the settings it hides
    behind button combinations are the small knobs underneath. */
static PanelDesign drumRunnerPanel()
{
    static const juce::Colour cream (0xfff6ead2), brass (0xffe0b25a), green (0xff5dff62), amber (0xffffb020), red (0xffff4a36);
    static constexpr float headX[] = { 294, 358, 422, 486 };
    static constexpr float playY = 172, feedY = 222, panY = 292;
    PanelDesign d;
    d.width = 780;
    d.height = 450;
    d.at = {
        { 62, 60 }, { 166, 60 }, { 390, 60 }, { 614, 60 }, { 718, 60 }, // Rec Level, Mechanics, Time, Repeats, Echo Level
        { 62, 178 }, { 166, 178 }, { 614, 178 }, { 718, 178 },          // Low Cut, Wear, Spacing, Spring
        { 284, 62 }, { 496, 62 },                                       // Type, Speed
    };
    for (float y : { playY, feedY, panY })
        for (float x : headX)
            d.at.push_back ({ x, y });
    for (float x : { 193.0f, 587.0f, 718.0f, 324.0f, 456.0f })
        d.at.push_back ({ x, 404 });                                    // Infinite, Looper, Splice, Reverse, Pause
    for (auto p : { Pt (718, 292), Pt (166, 292), Pt (566, 292), Pt (642, 292), Pt (56, 298) })
        d.at.push_back (p);                                             // Spring Decay, Pause Ramp, Loop Repeats, Loop Level, Sync
    d.bypassAt = { 62, 404 };
    d.knobStyle = PanelDesign::KnobStyle::chromeCap;
    d.knobDiameter = 54.0f;
    d.knobDiameters.assign (33, 0.0f);
    for (size_t i = 19; i < 32; ++i)
        d.knobDiameters[i] = 28.0f;
    d.labelColour = cream;
    d.switchText = juce::Colours::transparentBlack;
    d.switchSize = { 56, 44 };
    d.live = reelart::names ({ { 32, d.at[32], "FREE", "TEMPO" } }, cream);
    for (int h = 0; h < 4; ++h)
        d.litButtons.push_back ({ 11 + h, green, amber });
    for (int h = 0; h < 4; ++h)
        d.litButtons.push_back ({ 15 + h, red, red });
    d.lamps = { reelart::lamp ({ 102, 24 }, 4, true, green, "Record level"),
                reelart::lamp ({ 430, 24 }, 6, false, juce::Colour (0xffffe9b0), "Delay time"),
                reelart::lamp ({ 652.5f, 404 }, 5, false, amber, "Loop") };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff787a33), 0, body.getY(), juce::Colour (0xff4c4e1e), 0, body.getBottom(), false));
        g.fillRoundedRectangle (body, 10.0f);
        reelart::plate (g, { 10, 10, 760, 318 }, juce::Colour (0xff191a13), brass.withAlpha (0.55f));
        reelart::section (g, {}, { 258, 134, 264, 190 }, cream);
        const auto f = font ("Avenir Next", 10.5f), n = font ("Avenir Next", 12.0f);
        print (g, "PLAYBACK", f, cream, { 258, 139, 264, 14 });
        print (g, "FEEDBACK", f, cream, { 258, 242, 264, 14 });
        for (int h = 0; h < 4; ++h)
        {
            g.setColour (brass.withAlpha (0.5f));
            g.drawLine (headX[h], playY + 14.0f, headX[h], feedY - 14.0f, 1.0f);
            g.setColour (brass);
            g.fillEllipse (Rect (17, 17).withCentre ({ headX[h], 0.5f * (playY + feedY) }));
            print (g, juce::String (h + 1), n, juce::Colour (0xff2c2710), Rect (17, 15).withCentre ({ headX[h], 0.5f * (playY + feedY) }));
        }
        print (g, "DRUM RUNNER", font ("Avenir Next", 17.0f), cream, { 312, 329, 156, 19 });
    };
    return d;
}

/** One column per section in the real plug-in's order; the pedal's sequencer runs along the bottom. */
static PanelDesign afterglowPanel()
{
    static const juce::Colour sand (0xfff9e3cf), peach (0xffff9d6b), rose (0xffe0607e);
    static constexpr float x[] = { 62, 174, 286, 398, 510, 622, 734 }, y[] = { 58, 136, 216, 294 };
    static constexpr float sw = 14, stepX = 288, stepGap = 47;
    PanelDesign d;
    d.width = 800;
    d.height = 450;
    d.at = {
        { x[0], y[0] }, { x[0], y[2] }, { x[1], y[0] }, { x[1], y[3] },          // Length, Pre-Delay, Size, Glide
        { x[2], y[0] }, { x[2], y[1] }, { x[2], y[3] },                          // Low Cut, High Cut, Resonance
        { x[3], y[0] }, { x[3], y[1] },                                          // Speed, Depth
        { x[4], y[0] }, { x[4], y[2] }, { x[5], y[0] }, { x[6], y[0] },          // Shimmer, Interval, Glimmer, Drive
        { x[5], y[2] }, { x[6], y[2] },                                          // Reverb, Dry
        { x[0], y[1] + 4 }, { x[1], y[1] + 4 }, { x[1], y[2] - 2 }, { x[2] - sw, y[2] + 4 }, // Texture, Quantize, Scale, Filter
        { x[3], y[2] + 4 }, { x[3], y[3] - 1 },                                  // Mod Target, Mod Shape
        { x[4] - sw, y[1] + 4 }, { x[5] - sw, y[1] + 4 }, { x[6] - sw, y[1] + 4 }, // Shimmer Type, Enhance, Drive At
        { x[0], 408 }, { x[0] - sw, y[3] + 4 }, { 150, 408 }, { 226, 398 },      // Hold, Hold Mode, Sequence, Seq Rate
    };
    for (int i = 0; i < 8; ++i)
        d.at.push_back ({ stepX + stepGap * (float) i, 398.0f });
    d.bypassAt = { x[6], 408 };
    d.knobStyle = PanelDesign::KnobStyle::davies;
    d.knobDiameter = 42.0f;
    d.knobDiameters.assign (36, 0.0f);
    for (size_t i = 28; i < 36; ++i)
        d.knobDiameters[i] = 30.0f;
    d.labelColour = sand;
    d.switchText = juce::Colours::transparentBlack;
    d.live = reelart::names ({ { 18, d.at[18], "REGEN", "LOW PASS" }, { 21, d.at[21], "INPUT", "REGEN" }, { 22, d.at[22], "LOW", "HIGH" },
                               { 23, d.at[23], "PRE", "POST" }, { 25, d.at[25], "INFINITE", "FREEZE" } }, sand);
    d.lamps = { reelart::lamp ({ x[3] + 38, 22 }, 0, false, peach, "Modulation"),
                reelart::lamp ({ x[5] + 38, y[2] - 28 }, 1, false, rose, "Reverb level") };
    static const char* const stepTips[8] = { "Step 1", "Step 2",
                                             "Step 3", "Step 4",
                                             "Step 5", "Step 6",
                                             "Step 7", "Step 8" };
    for (int i = 0; i < 8; ++i)
        d.lamps.push_back (reelart::lamp ({ stepX + stepGap * (float) i, 371.0f }, 2 + i, false, peach, stepTips[i]));
    d.art = [] (juce::Graphics& g, Rect body)
    {
        juce::ColourGradient dusk (juce::Colour (0xff101d44), 0, body.getY(), juce::Colour (0xff0b1533), 0, body.getBottom(), false);
        dusk.addColour (0.45, juce::Colour (0xff182c5e));
        dusk.addColour (0.76, juce::Colour (0xff274683));
        g.setGradientFill (dusk);
        g.fillRoundedRectangle (body, 10.0f);
        {
            juce::Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (Rect (body.getX(), 262, body.getWidth(), 78).toNearestInt());
            for (auto [size, alpha] : { std::pair { 170.0f, 0.25f }, std::pair { 104.0f, 0.5f } })
            {
                g.setColour (peach.withAlpha (alpha));
                g.fillEllipse (Rect (size, size).withCentre ({ 722, 352 }));
            }
        }
        // one plate: the first four columns run further down than the last three
        juce::Path shape;
        shape.startNewSubPath (5, 6);
        for (auto q : { Pt (795, 6), Pt (795, 262), Pt (457, 262), Pt (457, 348), Pt (5, 348) })
            shape.lineTo (q);
        shape.closeSubPath();
        shape = shape.createPathWithRoundedCorners (12.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff141a29), 0, 6, juce::Colour (0xff0a0d17), 0, 348, false));
        g.fillPath (shape);
        g.setColour (peach.withAlpha (0.45f));
        g.strokePath (shape, juce::PathStrokeType (1.2f));
        reelart::rims (g, { { x[0], y[0] }, { x[0], y[2] }, { x[1], y[0] }, { x[1], y[3] }, { x[2], y[0] }, { x[2], y[1] }, { x[2], y[3] }, { x[3], y[0] },
                            { x[3], y[1] }, { x[4], y[0] }, { x[4], y[2] }, { x[5], y[0] }, { x[6], y[0] }, { x[5], y[2] }, { x[6], y[2] } }, 42.0f, peach.withAlpha (0.75f));
        const char* names[] = { "DECAY", "CORE", "TONE", "MOD", "SHIMMER", "GLIMMER", "DRIVE" };
        for (int i = 0; i < 7; ++i)
            reelart::section (g, names[i], { x[i] - 53.0f, 10, 106, i < 4 ? 334.0f : i == 4 ? 250.0f : 164.0f }, sand);
        reelart::section (g, {}, { 188, 352, 458, 88 }, sand);
        print (g, "AFTERGLOW", font ("Avenir Next", 27.0f), sand, { 462, 292, 200, 32 }, juce::Justification::centredLeft);
    };
    return d;
}
