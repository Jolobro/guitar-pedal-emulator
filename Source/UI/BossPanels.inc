// Boss compact pedals, laid out from Boss's product photos (and, for the discontinued TW-1, PN-2, PS-2, DF-2
// and MZ-2, photos on modulargrid.net). They share one builder: the control section on top, then the hinged plate
// with the jack legends, the name and the rubber pad, all of which is the on/off switch.
//
// Different from the real ones on purpose, for legibility: stacked double knobs are two separate knobs, a selector
// prints the name of the position it is in under the knob, and Sync / Output switches are added below the knobs.

class BossPanel
{
public:
    using KS = PanelDesign::KnobStyle;
    using Print = std::function<void (juce::Graphics&)>;

    BossPanel (int width, float sectionHeight, juce::uint32 topInk, juce::uint32 plateInk)
        : top (sectionHeight), ink (topInk), lower (plateInk)
    {
        d.width = width;
        d.knobStyle = KS::bossLine;
        d.rotaryAsKnob = true;
        d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
        d.switchSize = { 38.0f, 24.0f };
        d.ledAt = Pt ((float) width * 0.5f, 13.0f);
        d.ledCaption = false;
        d.screws = false;
        d.printKnobLabels = d.printSwitchLabels = d.printFootswitchLabels = false;
        d.footswitchLeds = false;
        d.labelColour = juce::Colour (topInk);
        d.switchText = juce::Colour (topInk);
    }

    /** A plate behind the controls: black, or brushed metal. */
    BossPanel& plate (juce::uint32 colour, bool brushed = false)
    {
        const auto w = (float) d.width, h = top;
        art.push_back ([=] (juce::Graphics& g)
        {
            const Rect r (8.0f, 5.0f, w - 16.0f, h - 11.0f);
            const juce::Colour c (colour);
            g.setGradientFill (juce::ColourGradient (c.brighter (0.08f), r.getX(), r.getY(), c.darker (0.12f), r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 4.0f);
            if (brushed)
            {
                juce::Random rng (5);
                for (float y = r.getY() + 2.0f; y < r.getBottom() - 2.0f; y += 1.0f)
                {
                    g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.05f * rng.nextFloat()));
                    g.fillRect (r.getX() + 1.0f, y, r.getWidth() - 2.0f, 1.0f);
                }
            }
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        });
        return *this;
    }

    BossPanel& knob (Pt at, float size, KS style, juce::uint32 colour, const juce::String& label, bool labelBelow = false, float fontSize = 0.0f)
    {
        control (at, size, style, colour);
        const auto c = juce::Colour (ink);
        const auto h = fontSize > 0.0f ? fontSize : (size > 50.0f ? 13.0f : 11.0f);
        art.push_back ([=] (juce::Graphics& g)
        {
            g.setColour (c);
            const auto r = size * 0.5f + 4.5f;
            for (float deg : { -140.0f, 0.0f, 140.0f })
            {
                const auto a = juce::degreesToRadians (deg);
                const Pt p (at.x + r * std::sin (a), at.y - r * std::cos (a));
                g.fillEllipse (p.x - 1.7f, p.y - 1.7f, 3.4f, 3.4f);
            }
            const auto y = labelBelow ? at.y + size * 0.5f + 7.0f : at.y - size * 0.5f - 9.0f - h;
            print (g, label, bold (h), c, { at.x - 45.0f, y, 90.0f, h + 2.0f });
        });
        return *this;
    }

    /** A selector: its caption above, a dot per position, and the name of the present one below. */
    BossPanel& selector (Pt at, float size, KS style, juce::uint32 colour, const juce::String& label, std::vector<juce::String> names, float nameSize = 11.0f)
    {
        const auto index = control (at, size, style, colour);
        const auto n = (int) names.size();
        const auto step = juce::jmin (45.0f, 264.0f / (float) (n - 1)), first = -0.5f * step * (float) (n - 1);
        d.rotaryAngles[(int) index] = { first, step };
        const auto c = juce::Colour (ink);
        art.push_back ([=] (juce::Graphics& g)
        {
            g.setColour (c);
            for (int i = 0; i < n; ++i)
            {
                const auto a = juce::degreesToRadians (first + step * (float) i), r = size * 0.5f + 4.5f;
                const Pt p (at.x + r * std::sin (a), at.y - r * std::cos (a));
                g.fillEllipse (p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f);
            }
            print (g, label, bold (11.0f), c, { at.x - 45.0f, at.y - size * 0.5f - 20.0f, 90.0f, 13.0f });
        });
        live.push_back ([=] (juce::Graphics& g, const std::vector<float>& v)
        {
            if (index < v.size())
                print (g, names[(size_t) rotaryIndex (v[index], n)], bold (nameSize), c, { at.x - 40.0f, at.y + size * 0.5f + 6.0f, 80.0f, nameSize + 2.0f });
        });
        return *this;
    }

    BossPanel& slide (Pt at, const juce::String& left, const juce::String& right, float fontSize = 10.5f)
    {
        control (at, 0.0f, KS::bossLine, 0);
        const auto c = juce::Colour (ink);
        art.push_back ([=] (juce::Graphics& g)
        {
            print (g, left, bold (fontSize), c, { at.x - 79.0f, at.y - 7.0f, 60.0f, 14.0f }, juce::Justification::centredRight);
            print (g, right, bold (fontSize), c, { at.x + 19.0f, at.y - 7.0f, 60.0f, 14.0f }, juce::Justification::centredLeft);
        });
        return *this;
    }
    BossPanel& slide3 (Pt at, const juce::String& left, const juce::String& middle, const juce::String& right)
    {
        control (at, 0.0f, KS::bossLine, 0);
        const auto c = juce::Colour (ink);
        art.push_back ([=] (juce::Graphics& g)
        {
            print (g, left, bold (10.5f), c, { at.x - 84.0f, at.y - 7.0f, 60.0f, 14.0f }, juce::Justification::centredRight);
            print (g, middle, bold (10.5f), c, { at.x - 30.0f, at.y - 21.0f, 60.0f, 13.0f });
            print (g, right, bold (10.5f), c, { at.x + 24.0f, at.y - 7.0f, 60.0f, 14.0f }, juce::Justification::centredLeft);
        });
        return *this;
    }
    BossPanel& buttons (Pt at, float gap, int n, const juce::String& caption)
    {
        const auto index = control (at, 0.0f, KS::bossLine, 0);
        d.buttonRowControl = (int) index;
        d.buttonGap = gap;
        const auto c = juce::Colour (ink);
        art.push_back ([=] (juce::Graphics& g)
        {
            for (int i = 0; i < n; ++i)
                print (g, juce::String (i + 1), bold (12.0f), c, { at.x + gap * ((float) i - 0.5f * (float) (n - 1)) - 12.0f, at.y - 37.0f, 24.0f, 14.0f });
            print (g, caption, bold (10.0f), c, { at.x - 80.0f, at.y + 24.0f, 160.0f, 13.0f });
        });
        return *this;
    }
    /** The stomp for what the real pedal does when its one switch is held down. */
    BossPanel& stomp (const juce::String& name, const juce::String& note)
    {
        control ({ 44.0f, 0.0f }, 0.0f, KS::bossLine, 0);
        stompIndex = (int) d.at.size() - 1;
        stompName = name;
        stompNote = note;
        return *this;
    }
    BossPanel& text (const juce::String& t, Rect r, float size, juce::Justification j = juce::Justification::centred)
    {
        const auto c = juce::Colour (ink);
        art.push_back ([=] (juce::Graphics& g) { print (g, t, bold (size), c, r, j); });
        return *this;
    }
    BossPanel& lamp (Pt at, const juce::String& tip) { d.lamps.push_back ({ at, 0, false, juce::Colour (0xffff4022), tip }); return *this; }

    struct Title { juce::String text; float size; juce::Justification j = juce::Justification::centredRight; };

    PanelDesign build (std::vector<Title> title, bool waza = false, bool tidyCheck = true)
    {
        const auto w = (float) d.width;
        const bool hasStomp = stompIndex >= 0;
        const auto padTop = top + 124.0f, padH = hasStomp ? 92.0f : 118.0f, padBottom = padTop + padH;
        d.height = (int) (padBottom + (hasStomp ? 66.0f : 10.0f));
        d.treadle = Rect (4.0f, top + 3.0f, w - 8.0f, padBottom - top);
        d.bypassAt = { w * 0.5f, padTop + padH * 0.5f };
        if (hasStomp)
        {
            const Pt at (44.0f, padBottom + 32.0f);
            d.at[(size_t) stompIndex] = at;
            lamp ({ 82.0f, at.y - 9.0f }, stompName);
        }
        const auto plateInk = juce::Colour (lower), topInk = juce::Colour (ink);
        const auto t = top;
        const auto si = stompIndex;
        const auto sn = stompName, note = stompNote;
        d.art = [=, prints = art] (juce::Graphics& g, Rect body)
        {
            g.setColour (juce::Colours::white.withAlpha (0.05f));
            g.fillRect (body.withBottom (t));
            for (const auto& p : prints)
                p (g);
            if (tidyCheck)
                print (g, "CHECK", bold (8.5f), topInk, { w * 0.5f + 8.0f, 8.0f, 40.0f, 10.0f }, juce::Justification::centredLeft);
            g.setColour (juce::Colours::black.withAlpha (0.4f));
            g.fillRect (body.getX(), t, body.getWidth(), 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.fillRect (body.getX(), t + 2.0f, body.getWidth(), 1.0f);
            {
                juce::Graphics::ScopedSaveState save (g);
                g.addTransform (juce::AffineTransform::scale (w / 220.0f, 1.0f));
                bossJackLegends (g, plateInk, t + 24.0f);
            }
            float total = 0.0f;
            for (const auto& line : title)
                total += line.size * 0.98f;
            auto y = t + 40.0f + juce::jmax (0.0f, (80.0f - total) * 0.5f);
            for (const auto& line : title)
            {
                print (g, line.text, panelFont ("Avenir Next", "Demi Bold", line.size), plateInk, { 14.0f, y, w - 28.0f, line.size }, line.j);
                y += line.size * 0.98f;
            }
            const Rect pad (13.0f, t + 124.0f, w - 26.0f, padH);
            const auto scale = waza || padH < 100.0f ? 0.8f : 1.0f;
            bossPad (g, pad, Pt ((w - 162.0f * scale) * 0.5f, t + (waza ? 132.0f : padH < 100.0f ? 152.0f : 138.0f)), scale);
            if (waza)
            {
                const Rect badge (w * 0.5f - 62.0f, t + 124.0f + (padH < 100.0f ? 52.0f : 62.0f), 124.0f, 31.0f);
                g.setColour (juce::Colour (0xff0b0b0b));
                g.fillRoundedRectangle (badge, 3.0f);
                g.setColour (juce::Colour (0xffb8b8b4));
                g.drawRoundedRectangle (badge.reduced (1.5f), 2.5f, 1.0f);
                print (g, juce::String::fromUTF8 ("\xe6\x8a\x80"), panelFont ("Hiragino Mincho ProN", "W6", 25.0f), juce::Colours::white,
                       { badge.getX() + 3.0f, badge.getY() + 1.0f, 30.0f, 29.0f });
                print (g, "WAZA CRAFT", bold (12.0f), juce::Colours::white, { badge.getX() + 35.0f, badge.getY() + 6.0f, 86.0f, 15.0f }, juce::Justification::centredLeft);
                g.setColour (juce::Colours::white);
                g.fillRect (badge.getX() + 35.0f, badge.getY() + 23.0f, 82.0f, 1.0f);
            }
            if (si >= 0)
            {
                print (g, sn, bold (13.0f), plateInk, { 92.0f, padBottom + 15.0f, w - 104.0f, 16.0f }, juce::Justification::centredLeft);
                g.setColour (plateInk);
                g.setFont (bold (10.0f));
                g.drawFittedText (note, juce::Rectangle<float> (76.0f, padBottom + 32.0f, w - 86.0f, 26.0f).toNearestInt(), juce::Justification::topLeft, 2, 0.9f);
            }
        };
        if (! live.empty())
            d.live = [all = live] (juce::Graphics& g, const std::vector<float>& v)
            {
                for (const auto& p : all)
                    p (g, v);
            };
        return d;
    }

    static juce::Font bold (float h) { return panelFont ("Helvetica Neue", "Bold", h); }

private:
    size_t control (Pt at, float size, KS style, juce::uint32 colour)
    {
        d.at.push_back (at);
        d.knobDiameters.push_back (size);
        d.knobStyles.push_back (style);
        d.pointerColours.push_back (juce::Colour (colour != 0 ? colour : 0xfff4f4f0));
        return d.at.size() - 1;
    }
    PanelDesign d;
    float top;
    juce::uint32 ink, lower;
    std::vector<Print> art;
    std::vector<std::function<void (juce::Graphics&, const std::vector<float>&)>> live;
    int stompIndex = -1;
    juce::String stompName, stompNote;
};

namespace
{
using BKS = PanelDesign::KnobStyle;
constexpr juce::uint32 bossGold = 0xffd6b27c, bossSilver = 0xffd9dadb, bossWhite = 0xfff4f4f2;
constexpr float rowY = 66.0f, small = 42.0f; // the row of four
constexpr float rowX[] = { 38.0f, 93.0f, 147.0f, 202.0f };
const auto leftText = juce::Justification::centredLeft;
}

/** Big knob, small knob between and below, big knob; the Waza switch over the small one. */
static BossPanel bossThree (float h, juce::uint32 ink, juce::uint32 cap, const char* a, const char* b, const char* c)
{
    BossPanel p (220, h, ink, ink);
    p.knob ({ 52, 54 }, 60, BKS::bossBig, cap, a, true);
    p.knob ({ 110, 92 }, 42, BKS::bossChecker, cap, b, false, 11.0f);
    p.knob ({ 168, 54 }, 60, BKS::bossBig, cap, c, true);
    return p;
}

static PanelDesign bossBD2()
{
    return bossThree (126, 0xffe0a83c, bossGold, "LEVEL", "TONE", "GAIN").slide ({ 110, 36 }, "S", "C")
        .build ({ { "Blues", 35.0f, leftText }, { "Driver", 35.0f }, { "BD-2w", 16.0f } }, true);
}
static PanelDesign bossDS1()
{
    return bossThree (126, 0xff1b1512, bossSilver, "TONE", "LEVEL", "DIST").slide ({ 110, 36 }, "S", "C")
        .build ({ { "Distortion", 39.0f }, { "DS-1w", 18.0f } }, true);
}
static PanelDesign bossDM2()
{
    BossPanel p (220, 152, 0xff150c0e, 0xff150c0e);
    p.knob ({ 52, 54 }, 60, BKS::bossBig, bossSilver, "REPEAT RATE", true, 11.5f);
    p.knob ({ 110, 92 }, 42, BKS::bossChecker, bossSilver, "ECHO", false, 11.0f);
    p.knob ({ 168, 54 }, 60, BKS::bossBig, bossSilver, "INTENSITY", true, 11.5f);
    return p.slide ({ 110, 36 }, "S", "C").slide ({ 110, 134 }, "FREE", "SYNC").build ({ { "Delay", 46.0f }, { "DM-2w", 18.0f } }, true);
}
static PanelDesign bossCE2()
{
    BossPanel p (220, 138, 0xff11181b, 0xff11181b);
    p.knob ({ 46, 54 }, 60, BKS::bossBig, bossSilver, "RATE", true);
    p.knob ({ 174, 54 }, 60, BKS::bossBig, bossSilver, "DEPTH", true);
    p.slide3 ({ 110, 64 }, "", "S / CE-1", "");
    p.text ("S  CHO  VIB", { 76, 74, 68, 13 }, 10.0f);
    return p.slide ({ 110, 122 }, "MONO", "ST").build ({ { "Chorus", 46.0f }, { "CE-2w", 18.0f } }, true);
}
static PanelDesign bossTR2()
{
    return bossThree (152, 0xfff1f4f2, bossGold, "RATE", "WAVE", "DEPTH").slide ({ 110, 134 }, "FREE", "SYNC")
        .build ({ { "Tremolo", 45.0f }, { "TR-2", 18.0f } });
}
static PanelDesign bossTW1()
{
    BossPanel p (220, 126, 0xff1b1410, 0xff1b1410);
    p.knob ({ 52, 54 }, 60, BKS::bossBig, bossSilver, "SENS", true);
    p.knob ({ 168, 54 }, 60, BKS::bossBig, bossSilver, "PEAK", true);
    return p.text ("DRIVE", { 80, 62, 60, 14 }, 11.5f).slide ({ 110, 102 }, "", "")
        .text ("DOWN    UP", { 75, 79, 70, 13 }, 10.5f).build ({ { "T Wah", 46.0f }, { "TW-1", 18.0f } });
}
static PanelDesign bossFZ5()
{
    BossPanel p (220, 134, 0xff17191b, 0xff17191b);
    p.knob ({ 48, 54 }, 60, BKS::bossBig, bossSilver, "LEVEL", true);
    p.selector ({ 110, 78 }, 42, BKS::bossChecker, bossSilver, "MODE", { "FACE", "MAESTRO", "OCTAVE" });
    p.knob ({ 172, 54 }, 60, BKS::bossBig, bossSilver, "FUZZ", true);
    return p.text ("BOOST >", { 160, 106, 56, 12 }, 10.0f).build ({ { "Fuzz", 50.0f }, { "FZ-5", 18.0f } });
}
static PanelDesign bossMT2()
{
    BossPanel p (240, 178, 0xfff0f0ee, 0xffee5a34);
    p.plate (0xff19191b);
    p.knob ({ 48, 62 }, small, BKS::bossLine, bossWhite, "LEVEL");
    p.knob ({ 120, 62 }, small, BKS::bossLine, bossWhite, "HIGH");
    p.knob ({ 48, 128 }, small, BKS::bossLine, bossWhite, "LOW");
    p.knob ({ 120, 128 }, small, BKS::bossLine, bossWhite, "MIDDLE");
    p.knob ({ 192, 128 }, small, BKS::bossLine, bossWhite, "MID FREQ");
    p.knob ({ 192, 62 }, small, BKS::bossLine, bossWhite, "DIST");
    return p.slide ({ 120, 162 }, "S", "C").build ({ { "Metal Zone", 38.0f }, { "MT-2w", 18.0f } }, true);
}
static PanelDesign bossDF2()
{
    BossPanel p (240, 110, 0xfff0a03a, 0xff17130d);
    p.plate (0xff17171a);
    const char* names[] = { "LEVEL", "TONE", "DIST", "OVERTONE" };
    for (int i = 0; i < 4; ++i)
        p.knob ({ rowX[i], rowY }, small, BKS::bossSmall, 0xffe8912c, names[i], false, i == 3 ? 9.5f : 11.0f);
    return p.stomp ("FEEDBACK", "Play a note, then hold").build ({ { "SUPER", 24.0f, leftText }, { "Distortion", 24.0f, leftText }, { "& Feedbacker", 24.0f, leftText }, { "DF-2", 16.0f } });
}
static PanelDesign bossMZ2()
{
    BossPanel p (240, 144, 0xffe8352d, 0xffe8352d);
    p.knob ({ rowX[0], rowY }, small, BKS::bossSmall, 0xffdd2a26, "LEVEL").knob ({ rowX[1], rowY }, small, BKS::bossSmall, 0xffdd2a26, "TONE");
    p.knob ({ rowX[2], rowY }, small, BKS::bossSmall, 0xffdd2a26, "DRIVE");
    p.selector ({ rowX[3], rowY }, small, BKS::bossSmall, 0xffdd2a26, "MODE", { "SINGLE", "DOUB I", "DOUB II", "DOUB III", "CHO I", "CHO II" });
    return p.slide ({ 120, 124 }, "MONO", "ST").build ({ { "Digital", 24.0f, leftText }, { "Metalizer", 38.0f }, { "MZ-2", 17.0f } });
}
static PanelDesign bossDC2()
{
    BossPanel p (240, 146, 0xfff2f0f6, 0xff16131b);
    p.plate (0xff17161a);
    p.buttons ({ 120, 62 }, 52, 4, "MODE SELECTOR");
    return p.slide ({ 62, 122 }, "S", "SDD-320").slide ({ 186, 122 }, "MONO", "ST").build ({ { "Dimension C", 36.0f }, { "DC-2w", 18.0f } }, true);
}
static PanelDesign bossVB2()
{
    BossPanel p (240, 140, 0xfff2f4f5, 0xff0f1417);
    p.plate (0xff131416);
    const juce::uint32 red = 0xffe8372c;
    p.knob ({ rowX[0], rowY }, small, BKS::bossLine, red, "RATE").knob ({ rowX[1], rowY }, small, BKS::bossLine, red, "DEPTH");
    p.knob ({ rowX[2], rowY }, small, BKS::bossLine, red, "RISE TIME", false, 10.0f);
    p.selector ({ rowX[3], rowY }, small, BKS::bossLine, red, "MODE", { "UNLATCH", "BYPASS", "LATCH" });
    return p.slide ({ 120, 122 }, "S", "C").stomp ("VIBRATO", "UNLATCH: hold. Others: press on / off").build ({ { "Vibrato", 46.0f }, { "VB-2w", 18.0f } }, true);
}
static PanelDesign bossBF3()
{
    BossPanel p (240, 168, 0xfff0eef0, 0xff1a121a);
    p.plate (0xff232024);
    p.knob ({ 36, 62 }, 40, BKS::bossLine, bossWhite, "MANUAL", false, 10.5f).knob ({ 92, 62 }, 40, BKS::bossLine, bossWhite, "RES").knob ({ 36, 126 }, 40, BKS::bossLine, bossWhite, "DEPTH");
    p.knob ({ 92, 126 }, 40, BKS::bossLine, bossWhite, "RATE");
    p.selector ({ 172, 58 }, 46, BKS::bossLine, bossWhite, "MODE", { "ULTRA", "STANDARD", "GATE/PAN", "MOMENTARY" });
    return p.slide ({ 176, 116 }, "FREE", "SYNC").slide ({ 176, 142 }, "MONO", "ST").stomp ("HOLD", "For MOMENTARY mode").build ({ { "Flanger", 45.0f }, { "BF-3", 18.0f } });
}
static PanelDesign bossPN2()
{
    BossPanel p (240, 140, 0xfff2f4f2, 0xff14201a);
    p.plate (0xff151617);
    p.knob ({ 48, rowY }, small, BKS::bossSmall, 0xffb9bbbd, "RATE").knob ({ 118, rowY }, small, BKS::bossSmall, 0xffb9bbbd, "DEPTH");
    p.selector ({ 190, rowY }, small, BKS::bossSmall, 0xffb9bbbd, "MODE", { "PAN ~", "PAN SQR", "TREM ~", "TREM SQR" });
    return p.slide ({ 120, 122 }, "FREE", "SYNC").lamp ({ 18, 40 }, "Follows RATE").build ({ { "Tremolo/Pan", 36.0f }, { "PN-2", 18.0f } });
}
static PanelDesign bossSL2()
{
    BossPanel p (240, 202, 0xfff0f3f1, 0xff101a17);
    p.plate (0xff141616);
    p.knob ({ 36, 62 }, 40, BKS::bossLine, bossWhite, "BALANCE", false, 10.0f).knob ({ 90, 62 }, 40, BKS::bossLine, bossWhite, "ATTACK", false, 10.0f);
    p.selector ({ 145, 62 }, 40, BKS::bossLine, bossWhite, "VARIATION", { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" });
    p.selector ({ 202, 62 }, 40, BKS::bossLine, bossWhite, "TYPE", { "SINGLE 1", "SINGLE 2", "DUAL 3", "DUAL 4", "TREM 5", "HARM 6", "SFX 7", "SFX 8" }, 10.0f);
    p.knob ({ 36, 134 }, 40, BKS::bossLine, bossWhite, "TEMPO").knob ({ 90, 134 }, 40, BKS::bossLine, bossWhite, "DUTY");
    p.slide ({ 64, 178 }, "FREE", "SYNC");
    p.selector ({ 172, 146 }, 40, BKS::bossLine, bossWhite, "OUTPUT", { "FIXED", "EFX / DIR", "RANDOM", "PING-PONG", "AUTO PAN", "3D CROSS", "3D ROTATE" });
    return p.lamp ({ 14, 112 }, "Blinks on the beat").build ({ { "Slicer", 46.0f }, { "SL-2", 18.0f } });
}
static PanelDesign bossDD8()
{
    BossPanel p (240, 144, 0xfff3f1ea, 0xff1d2766);
    p.plate (0xff151517);
    const juce::uint32 blue = 0xff1fa3dc;
    p.knob ({ rowX[0], rowY }, small, BKS::bossSmall, blue, "E.LEVEL").knob ({ rowX[1], rowY }, small, BKS::bossSmall, blue, "FEEDBACK", false, 9.5f).knob ({ rowX[2], rowY }, small, BKS::bossSmall, blue, "TIME");
    p.selector ({ rowX[3], rowY }, small, BKS::bossSmall, blue, "MODE", { "STANDARD", "ANALOG", "TAPE", "WARM", "REVERSE", "+RV", "SHIM", "MOD", "WARP", "GLT", "LOOP" });
    return p.slide ({ 62, 124 }, "FREE", "SYNC").slide3 ({ 174, 128 }, "MONO", "ST", "PAN")
        .stomp ("PEDAL", "LOOP: rec / play / dub. GLT, others: hold").build ({ { "Digital Delay", 34.0f }, { "DD-8", 18.0f } });
}
static PanelDesign bossTE2()
{
    BossPanel p (240, 140, 0xff1a1b1c, 0xff17a2b4);
    p.plate (0xffb9b3ab, true);
    p.knob ({ rowX[0], rowY }, small, BKS::bossSmall, bossGold, "E.LEVEL").knob ({ rowX[1], rowY }, small, BKS::bossSmall, bossGold, "TONE");
    p.knob ({ rowX[2], rowY }, small, BKS::bossSmall, bossGold, "FEEDBACK", false, 9.5f).knob ({ rowX[3], rowY }, small, BKS::bossSmall, bossGold, "S-TIME");
    return p.slide ({ 120, 118 }, "MONO", "ST").stomp ("HOLD", "Freezes the sound").build ({ { "Tera Echo", 40.0f }, { "TE-2", 18.0f } });
}
static PanelDesign bossRV6()
{
    BossPanel p (240, 144, 0xff141414, 0xffe1e3e5);
    p.plate (0xff8f8b86, true);
    p.knob ({ rowX[0], rowY }, small, BKS::bossLine, bossWhite, "E.LEVEL").knob ({ rowX[1], rowY }, small, BKS::bossLine, bossWhite, "TONE").knob ({ rowX[2], rowY }, small, BKS::bossLine, bossWhite, "TIME");
    p.selector ({ rowX[3], rowY }, small, BKS::bossLine, bossWhite, "MODE", { "ROOM", "HALL", "PLATE", "SPRING", "MODULATE", "+DELAY", "SHIMMER", "DYNAMIC" });
    return p.slide ({ 120, 122 }, "MONO", "ST").build ({ { "Reverb", 46.0f }, { "RV-6", 18.0f } });
}
static PanelDesign bossPS2()
{
    BossPanel p (240, 144, 0xffe4e8ec, 0xffc9d0d6);
    p.knob ({ rowX[0], rowY }, small, BKS::bossSmall, 0xffb9bbbd, "BALANCE").knob ({ rowX[1], rowY }, small, BKS::bossSmall, 0xffb9bbbd, "F.BACK").knob ({ rowX[2], rowY }, small, BKS::bossSmall, 0xffb9bbbd, "FINE/MAN.", false, 9.5f);
    p.selector ({ rowX[3], rowY }, small, BKS::bossSmall, 0xffb9bbbd, "MODE", { "125 ms", "500 ms", "2 s", "MANUAL", "+1 oct", "-1 oct" });
    return p.slide ({ 62, 124 }, "FREE", "SYNC").slide ({ 178, 124 }, "MIX", "SPLIT").build ({ { "Digital", 22.0f, leftText }, { "Pitch Shifter", 27.0f }, { "/Delay   PS-2", 25.0f } });
}
static PanelDesign bossMO2()
{
    BossPanel p (240, 140, 0xff1a1b1c, 0xff2b2f6b);
    p.plate (0xffb9b3ab, true);
    p.knob ({ rowX[0], rowY }, small, BKS::bossSmall, bossGold, "BALANCE").knob ({ rowX[1], rowY }, small, BKS::bossSmall, bossGold, "TONE").knob ({ rowX[2], rowY }, small, BKS::bossSmall, bossGold, "DETUNE");
    p.selector ({ rowX[3], rowY }, small, BKS::bossSmall, bossGold, "MODE", { "1", "2", "3" });
    return p.slide ({ 120, 118 }, "MONO", "ST").build ({ { "Multi", 33.0f, leftText }, { "Overtone", 33.0f }, { "MO-2", 17.0f } });
}
static PanelDesign bossAW3()
{
    BossPanel p (240, 118, 0xfff1eee4, 0xff17150f);
    p.plate (0xff1a1917);
    p.knob ({ rowX[0], rowY }, small, BKS::bossLine, bossWhite, "DECAY").knob ({ rowX[1], rowY }, small, BKS::bossLine, bossWhite, "MANUAL").knob ({ rowX[2], rowY }, small, BKS::bossLine, bossWhite, "SENS");
    p.selector ({ rowX[3], rowY }, small, BKS::bossLine, bossWhite, "MODE", { "UP", "DOWN", "SHARP", "HUMANIZER", "TEMPO" });
    p.text ("VOWEL 2", { 64, 94, 58, 12 }, 10.0f).text ("VOWEL 1", { 118, 94, 58, 12 }, 10.0f);
    return p.build ({ { "Dynamic Wah", 35.0f }, { "AW-3", 18.0f } });
}
static PanelDesign bossAC3()
{
    BossPanel p (240, 176, 0xfff3efe6, 0xff1b1510);
    p.plate (0xff18211f);
    p.knob ({ 40, 62 }, small, BKS::bossLine, bossWhite, "REVERB").knob ({ 40, 130 }, small, BKS::bossLine, bossWhite, "LEVEL");
    p.knob ({ 112, 62 }, small, BKS::bossLine, bossWhite, "BODY").knob ({ 112, 130 }, small, BKS::bossLine, bossWhite, "TOP");
    p.selector ({ 188, 62 }, 46, BKS::bossLine, bossWhite, "MODE", { "STANDARD", "JUMBO", "ENHANCE", "PIEZO" });
    return p.slide ({ 188, 136 }, "MONO", "ST").build ({ { "Acoustic", 33.0f, leftText }, { "Simulator", 33.0f }, { "AC-3", 17.0f } });
}
