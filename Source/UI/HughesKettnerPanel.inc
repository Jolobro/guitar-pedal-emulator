// Hughes & Kettner panels: the Tube Factor, laid out from the user's product photo with its perspective taken out, the
// Tubeman II and the Rotosphere MK II, from photos and the manual (2026-12-28).
// Included by PedalPanels.cpp after Tech21Panel.inc (uses its steel) and MXRDistortionPanel.inc (its mxrLettering).

/** The black bars along the back and the front: ribbed from side to side and rounded over. */
static void ribbedBar (juce::Graphics& g, Rect r, float ribs)
{
    juce::ColourGradient round (juce::Colour (0xff1d1e21), 0.0f, r.getY(), juce::Colour (0xff131416), 0.0f, r.getBottom(), false);
    round.addColour (0.35, juce::Colour (0xff4a4c52));
    g.setGradientFill (round);
    g.fillRect (r);
    for (auto y = r.getY() + ribs * 0.5f; y < r.getBottom(); y += ribs)
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (r.getX(), y, r.getWidth(), 1.8f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRect (r.getX(), y + 1.8f, r.getWidth(), 1.0f);
    }
}

/** The name on the window, traced from the photo: the outline of its handwriting. */
static juce::Path hughesKettnerScript()
{
    return juce::Drawable::parseSVGPath (
            "M229 171 238 173 243 172 245 163 247 145 249 125 252 113 255 112 258 118 258 130 255 150 253 167 256 171 262 170 "
            "264 160 266 145 270 130 274 125 279 129 281 136 279 146 290 143.5 300 142 307 142 311 147 314 153 305 155 "
            "295 157 284 160 289 171 292 184 297 179 303 172 309 167 313 170 316 176 320 169 327 161 336 155 342 156 344 145 "
            "346 131 351 123 356 126 358 135 356 150 353 170 356 183 360 174 363 167 368 166 372 174 374 183 379 182 381 172 "
            "385 163 391 159 397 163 400 173 402 183 410 181 419 181 414 173 407 164 408 157 415 154 422 155 427 163 418 166 "
            "424 173 430 182 434 190 430 194 422 195 415 192 409 189 403 193 395 196 385 193 376 196 371 193 366 188 361 192 "
            "356 196 351 195 347 188 343 176 341 186 344 205 346 222 343 233 336 236 327 231 319 221 314 207 314 198 309 188 "
            "305 185 299 191 292 196 286 193 282 184 279 176 275 175 273 184 275 196 274 203 269 204 264 196 262 184 259 181 "
            "252 182 250 190 249 202 245 205 240 200 240 190 241 184 235 182 229 181 226 176 Z "
            "M332 168 337 172 333 179 327 177 327 171 Z "
            "M318 184 325 184 326 190 320 191 Z "
            "M329 197 335 203 338 214 337 223 332 225 326 219 323 208 325 200 Z "
            "M462 124 453 131 450 143 453 157 446 163 440 174 441 186 448 194 458 196 466 193 471 189 475 196 480 200 484 196 "
            "481 189 477 183 482 173 486 165 480 159 474 166 469 172 463 164 468 157 475 147 475 135 470 127 Z "
            "M462 133 468 138 466 147 460 154 457 146 458 137 Z "
            "M456 169 462 175 465 183 459 187 450 186 448 177 Z "
            "M494 117 491 123 490 140 492 155 496 172 501 186 508 194 514 192 517 184 521 188 528 193 535 190 540 185 545 189 "
            "552 190 557 185 560 182 563 190 566 194 569 190 570 178 574 173 578 177 582 187 586 190 589 184 590 173 594 170 "
            "599 175 602 185 606 191 611 190 616 184 620 181 624 187 630 191 640 187 650 182 660 178 666 177 670 183 673 189 "
            "677 190 681 186 679 176 676 167 673 159 680 158 692 156 706 154 704 147 700 143 690 143 678 145 665 148 661 153 "
            "663 163 665 168 660 173 655 172 653 163 651 155 646 152 640 156 638 165 636 175 632 179 627 176 626 165 624 157 "
            "619 154 614 159 609 170 606 177 604 172 602 160 599 154 594 156 588 161 586 155 588 140 585 130 581 127 577 132 "
            "575 145 574 159 569 161 566 155 568 142 566 131 562 128 557 134 556 148 552 158 556 165 557 174 552 178 546 178 "
            "545 170 545 158 540 152 534 155 531 165 530 176 525 178 520 173 520 158 523 145 530 138 533 130 530 122 526 121 "
            "521 127 517 138 513 143 508 143 507 152 508 165 507 179 503 165 501 150 501 130 499 119 Z ")
        .createPathWithRoundedCorners (4.0f);
}

/** The case, `width` across: black bars along the back and the front, plastic cheeks, and between them the steel in two
    parts: a strip for the knobs (from topBar to step) and the plate sloping down to the front bar at `front`. */
static void hkCase (juce::Graphics& g, Rect body, const juce::Image& steel, float width, float topBar, float step, float front)
{
    g.setColour (juce::Colour (0xff232428));
    g.fillRect (body);
    const Rect plate (12, topBar, width - 24.0f, front - topBar);
    g.setOpacity (1.0f);
    g.drawImage (steel, plate);
    g.setColour (juce::Colours::black.withAlpha (0.1f)); // darker than the XXL's
    g.fillRect (plate);
    ribbedBar (g, { 2, 2, width - 4.0f, topBar - 2.0f }, 7.0f);
    ribbedBar (g, { 2, front, width - 4.0f, body.getBottom() - front }, 7.5f);
    for (auto [y, from, to] : { std::tuple { topBar, 0.5f, 0.0f }, std::tuple { front - 10.0f, 0.0f, 0.4f } }) // the bars' shadows
    {
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (from), 0.0f, y, juce::Colours::black.withAlpha (to), 0.0f, y + 10.0f, false));
        g.fillRect (plate.withY (y).withHeight (10.0f));
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, step - 9.0f, juce::Colours::black.withAlpha (0.4f), 0.0f, step, false));
    g.fillRect (plate.withY (step - 9.0f).withHeight (9.0f));
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    g.fillRect (plate.withY (step).withHeight (1.2f));
}

/** The window: a lit tube behind dark blue glass, in a bright bevel, with the maker's name, and a screw either side.
    248 wide and 75 high, from `top` down. */
static void hkWindow (juce::Graphics& g, float centreX, float top)
{
    juce::Graphics::ScopedSaveState moved (g);
    g.addTransform (juce::AffineTransform::translation (centreX - 165.0f, top - 156.0f));
    juce::Path window;
    window.startNewSubPath (41, 156);
    window.lineTo (289, 156);
    window.lineTo (289, 200);
    window.lineTo (165, 231);
    window.lineTo (41, 200);
    window.closeSubPath();
    g.setColour (juce::Colour (0xff031533));
    g.fillPath (window);
    {
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (window);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2f8ff2), 174.0f, 176.0f, juce::Colour (0x00104a9c), 290.0f, 205.0f, true));
        g.fillRect (window.getBounds());
        g.setColour (juce::Colour (0xff9fd2ff).withAlpha (0.3f)); // the tube
        g.fillRoundedRectangle (160, 150, 30, 90, 13.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillRoundedRectangle (164, 152, 4, 78, 2.0f);
        g.setColour (juce::Colour (0xff7db8ff).withAlpha (0.35f)); // the circuit board's edge
        g.fillRect (41.0f, 163.0f, 248.0f, 2.0f);
        juce::Random random (4);
        for (int i = 0; i < 46; ++i)
        {
            g.setColour (juce::Colour (0xffa9d4ff).withAlpha (0.15f + 0.35f * random.nextFloat()));
            const auto x = 44.0f + 240.0f * random.nextFloat();
            g.fillRect (x, 158.0f + 60.0f * random.nextFloat(), 1.4f, 2.0f);
        }
    }
    g.setColour (juce::Colour (0xff20242c));
    g.strokePath (window, juce::PathStrokeType (4.0f));
    g.setColour (juce::Colour (0xffe9edf4));
    g.strokePath (window, juce::PathStrokeType (1.8f));

    static const auto script = []
    {
        auto p = hughesKettnerScript();
        p.applyTransform (juce::AffineTransform::translation (-463.0f, -170.0f).scaled (0.43f).translated (165.0f, 188.0f));
        return p;
    }();
    g.setColour (juce::Colour (0xff041c4a).withAlpha (0.75f));
    g.fillPath (script);
    g.setColour (juce::Colour (0xff3d7dff).withAlpha (0.45f));
    g.strokePath (script, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved));
    g.setColour (juce::Colour (0xffd5deff));
    g.strokePath (script, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved));
    for (auto x : { 27.0f, 303.0f })
    {
        const auto head = Rect (11, 11).withCentre ({ x, 184 });
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f5f7), head.getX(), head.getY(), juce::Colour (0xff6d7075), head.getRight(), head.getBottom(), false));
        g.fillEllipse (head);
        g.setColour (juce::Colour (0xff2a2b2e));
        g.drawEllipse (head, 0.9f);
        g.fillEllipse (head.reduced (3.6f));
    }
}

/** The bright rim of a light. */
static void hkLightRim (juce::Graphics& g, Pt centre)
{
    const auto rim = Rect (14, 14).withCentre (centre);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff2f3f5), rim.getX(), rim.getY(), juce::Colour (0xff64676c), rim.getRight(), rim.getBottom(), false));
    g.fillEllipse (rim);
    g.setColour (juce::Colour (0xff333438));
    g.drawEllipse (rim, 0.8f);
}

/** Black ribbed bars front and back, engine-turned steel between them, the blue window lit from behind and the two stomp
    switches either side of the triangle. The real one has no Input knob (the red one) and no Voice switch. */
static PanelDesign hkTubeFactor()
{
    static const juce::Colour ink (0xff101013), black (0xff222327);
    static constexpr float switchX = 218.0f, knobY = 96.0f;
    PanelDesign d;
    d.width = 330;
    d.height = 440;
    d.at = { { 40, knobY }, { 290, knobY }, { 97, knobY }, { 260, 306 }, { 158, knobY }, { switchX, knobY } }; // Drive, Voicing, Output, Factor, Input, Voice
    d.bypassAt = { 70, 306 };
    d.ledAt = Pt (70, 252);
    d.ledColour = juce::Colour (0xff7fe82e);
    d.footswitchLedColour = juce::Colour (0xffff3a24);
    d.footswitchLedRise = 54.0f;
    d.ledCaption = false;
    d.printFootswitchLabels = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::flatRibbed;
    d.knobDiameter = 50.0f;
    d.pointerColours = { black, black, black, black, juce::Colour (0xffc8161d) };
    d.switchPositionNames = false; // printed below, dark on the steel
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.live = [] (juce::Graphics& g, const std::vector<float>& values)
    {
        const auto position = values.size() > 5 ? juce::roundToInt (values[5] * 2.0f) : 0;
        const char* names[] = { "POST", "OFF", "PRE" }; // from the bottom up
        for (int i = 0; i < 3; ++i)
            print (g, names[i], font (futura, 10.0f), ink.withAlpha (i == position ? 1.0f : 0.62f),
                   Rect (28, 12).withPosition (switchX + 13.0f, knobY + 8.0f - 14.0f * (float) i), juce::Justification::centredLeft);
    };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        static const auto steel = engineTurnedSteel (306, 304, 58.0f, 84.0f, 58.0f, 12);
        hkCase (g, body, steel, 330.0f, 58.0f, 133.0f, 362.0f);

        const auto label = font (futura, 12.0f);
        for (auto [name, x] : { std::pair { "DRIVE", 40.0f }, std::pair { "OUTPUT", 97.0f }, std::pair { "INPUT", 158.0f }, std::pair { "VOICE", 218.0f }, std::pair { "VOICING", 290.0f } })
            print (g, name, label, ink, Rect (62, 14).withCentre ({ x, 143.5f }));
        print (g, "ON", label, ink, Rect (60, 14).withCentre ({ 70, 270 }));
        print (g, "FACTOR 2 ON", label, ink, Rect (100, 14).withCentre ({ 260, 270 }));
        print (g, "ON/OFF", font (futura, 14.0f), ink, Rect (80, 16).withCentre ({ 66, 344 }));
        print (g, "FACTOR 1/2", font (futura, 14.0f), ink, Rect (90, 16).withCentre ({ 270, 344 }));

        hkWindow (g, 165.0f, 156.0f);
        hkLightRim (g, { 70, 252 });
        hkLightRim (g, { 260, 252 });

        // the triangle, with a tube in its tip
        g.setColour (ink);
        juce::Path triangle;
        triangle.addTriangle (165, 239, 105, 353, 225, 353);
        g.strokePath (triangle, juce::PathStrokeType (1.5f));
        g.drawRoundedRectangle (159.5f, 259, 11, 21, 5.0f, 1.2f);
        g.fillRect (162.5f, 266.0f, 5.0f, 9.0f);
        g.drawLine (165, 262, 165, 280, 1.0f);
        g.fillRect (159.5f, 279.0f, 11.0f, 4.0f);
        g.fillRect (161.5f, 283.0f, 7.0f, 2.5f);
        const auto serif = font ("Times New Roman", 40.0f);
        mxrLettering (g, "TUBE", serif, ink, { 165, 300 }, 43.0f, 16.0f);
        mxrLettering (g, "F", serif, ink, { 133.5f, 333 }, 16.0f, 28.0f);
        mxrLettering (g, "ACTO", serif, ink, { 164.5f, 331.5f }, 44.0f, 22.0f);
        mxrLettering (g, "R", serif, ink, { 195.5f, 333 }, 17.0f, 28.0f);
        g.fillRect (143.0f, 315.0f, 44.0f, 1.2f);
        g.fillRect (143.0f, 346.0f, 44.0f, 1.2f);
    };
    return d;
}

/** The same case, wider: ten knobs over the window and a stomp switch for each channel. The real one has no bypass and both
    outputs on its back: here they're on the front bar. */
static PanelDesign hkTubeman()
{
    static const juce::Colour ink (0xff101013), black (0xff222327), pale (0xffd9dadd);
    static constexpr float knobY = 86.0f, first = 45.0f, apart = 41.6f, middle = 232.0f, channelGap = 146.0f, lightY = 231.0f;
    PanelDesign d;
    d.width = 464;
    d.height = 432;
    for (int i = 0; i < 10; ++i)
        d.at.push_back ({ first + apart * (float) i, knobY });
    d.at.push_back ({ middle, 291 }); // Channel
    d.at.push_back ({ 74, 389 });     // Output
    d.bypassAt = { middle, 389 };
    d.ledAt = Pt (middle - 44.0f, 389);
    d.ledColour = juce::Colour (0xff5aa8ff);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::flatRibbed;
    d.knobDiameter = 34.0f;
    d.pointerColours = std::vector<juce::Colour> (10, black);
    d.rotaryAsKnob = true;
    d.buttonRowControl = 10;
    d.buttonGap = channelGap;
    d.buttonRowStomps = true;
    d.switchText = pale;
    d.switchSize = { 96.0f, 50.0f }; // room for the position's name
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = pale;
    d.live = [] (juce::Graphics& g, const std::vector<float>& values)
    {
        const auto on = values.size() > 10 ? rotaryIndex (values[10], 3) : 0;
        const juce::Colour lights[] { juce::Colour (0xff57e04a), juce::Colour (0xffffc928), juce::Colour (0xffff3a24) };
        for (int i = 0; i < 3; ++i)
        {
            const auto light = Rect (9, 9).withCentre ({ middle + channelGap * (float) (i - 1), lightY });
            if (i == on)
            {
                g.setColour (lights[i].withAlpha (0.35f));
                g.fillEllipse (light.expanded (5.0f));
            }
            g.setColour (i == on ? lights[i] : lights[i].darker (2.2f));
            g.fillEllipse (light);
        }
    };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        static const auto steel = engineTurnedSteel (440, 290, 58.0f, 84.0f, 58.0f, 21);
        hkCase (g, body, steel, 464.0f, 56.0f, 115.0f, 346.0f);

        const auto label = font (futura, 9.6f);
        const char* names[] = { "VOLUME", "GAIN", "VOLUME", "GAIN", "VOICING", "VOLUME", "BASS", "MID", "TREBLE", "MASTER" };
        for (int i = 0; i < 10; ++i)
            print (g, names[i], label, ink, Rect (apart, 11).withCentre ({ first + apart * (float) i, 123.5f }));
        for (auto [text, from, to] : { std::tuple { "CH 1", 0, 0 }, std::tuple { "CH 2", 1, 2 }, std::tuple { "CH 3", 3, 5 }, std::tuple { "EQ", 6, 8 } })
        {
            const auto left = first + apart * (float) from - 17.0f, right = first + apart * (float) to + 17.0f, centre = 0.5f * (left + right);
            print (g, text, label, ink, Rect (32, 11).withCentre ({ centre, 134.5f }));
            if (from == to)
                continue;
            g.fillRect (left, 134.0f, centre - 16.0f - left, 1.0f);
            g.fillRect (centre + 16.0f, 134.0f, right - centre - 16.0f, 1.0f);
        }
        print (g, "VOLUME", label, ink, Rect (apart, 11).withCentre ({ first + apart * 9.0f, 134.5f }));

        hkWindow (g, middle, 145.0f);
        for (int i = -1; i <= 1; ++i)
        {
            hkLightRim (g, { middle + channelGap * (float) i, lightY });
            print (g, "CHANNEL " + juce::String (i + 2), font (futura, 14.0f), ink, Rect (100, 16).withCentre ({ middle + channelGap * (float) i, 327 }));
        }
        mxrLettering (g, "TUBEMAN", font (futura, 30.0f), ink, { middle, 249 }, 104.0f, 14.5f);
        print (g, "GUITAR RECORDING STATION", font (futura, 7.5f), ink, Rect (130, 9).withCentre ({ middle, 262 }));

        print (g, "OUTPUT", font (futura, 11.0f), pale, Rect (70, 13).withCentre ({ 74, 356 }));
        print (g, "ON", font (futura, 11.0f), pale, Rect (30, 13).withCentre ({ middle - 44.0f, 374 }));
        print (g, "BYPASS", font (futura, 11.0f), pale, Rect (60, 13).withCentre ({ middle + 57.0f, 389 }));
    };
    return d;
}

/** The same case with three knobs and three stomp switches. As on the real one, a trimmer for each rotor's fast speed stands
    either side of ROTOR BALANCE; the mode switch is on its back in reality. */
static PanelDesign hkRotosphere()
{
    static const juce::Colour ink (0xff101013), black (0xff222327);
    static constexpr float knobY = 86.0f, middle = 212.0f;
    PanelDesign d;
    d.width = 424;
    d.height = 432;
    d.at = { { 48, knobY }, { 124, knobY }, { 332, knobY }, { 346, 286 }, { middle, 286 }, { 208, knobY }, { 276, 92 }, { 388, 92 } }; // Drive, Output, Balance, Speed, Breaker, Mode, Drum Fast, Horn Fast
    d.bypassAt = { 78, 286 };
    d.ledAt = Pt (78, 228);
    d.ledColour = juce::Colour (0xff7fe82e);
    d.ledCaption = false;
    d.footswitchLeds = false; // only SLOW has one
    d.printFootswitchLabels = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::flatRibbed;
    d.knobDiameter = 46.0f;
    d.pointerColours = std::vector<juce::Colour> (8, black);
    d.knobStyles = std::vector<PanelDesign::KnobStyle> (8, PanelDesign::KnobStyle::flatRibbed);
    d.knobStyles[6] = d.knobStyles[7] = PanelDesign::KnobStyle::trimmer;
    d.knobDiameters = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 19.0f, 19.0f };
    d.switchText = ink;
    d.switchSize = { 96.0f, 50.0f }; // room for the position's name
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.lamps = { { { 276, 70 }, 0, false, juce::Colour (0xffff4022), "Bass drum: flashes as it comes round" },
                { { 388, 70 }, 1, false, juce::Colour (0xffff4022), "Horn: flashes as it comes round" },
                { { 86, 70 }, 2, false, juce::Colour (0xffffb52e), "Tube saturation: lit when the tube distorts" } };
    d.live = [] (juce::Graphics& g, const std::vector<float>& values)
    {
        const bool on = values.size() > 3 && values[3] >= 0.5f;
        const juce::Colour lit (0xffffc928);
        const auto light = Rect (9, 9).withCentre ({ 346, 228 });
        if (on)
        {
            g.setColour (lit.withAlpha (0.35f));
            g.fillEllipse (light.expanded (5.0f));
        }
        g.setColour (on ? lit : lit.darker (2.2f));
        g.fillEllipse (light);
    };
    d.art = [] (juce::Graphics& g, Rect body)
    {
        static const auto steel = engineTurnedSteel (400, 290, 58.0f, 84.0f, 58.0f, 33);
        hkCase (g, body, steel, 424.0f, 56.0f, 115.0f, 346.0f);
        const auto label = font (futura, 11.5f), small = font (futura, 9.5f);
        print (g, "DRIVE", label, ink, Rect (60, 13).withCentre ({ 48, 125.5f }));
        print (g, "OUTPUT", label, ink, Rect (60, 13).withCentre ({ 124, 125.5f }));
        print (g, "SAT", small, ink, Rect (30, 11).withCentre ({ 86, 83 }));
        print (g, "MODE", label, ink, Rect (60, 13).withCentre ({ 206, 125.5f }));
        print (g, "ROTOR BALANCE", label, ink, Rect (104, 13).withCentre ({ 332, 125.5f }));
        print (g, "DRUM", small, ink, Rect (40, 11).withCentre ({ 276, 108.5f }));
        print (g, "HORN", small, ink, Rect (40, 11).withCentre ({ 388, 108.5f }));
        for (float side : { -1.0f, 1.0f }) // towards the bass, towards the horn
        {
            juce::Path arrow;
            arrow.addTriangle (332.0f + side * 58.0f, 121.5f, 332.0f + side * 58.0f, 129.5f, 332.0f + side * 65.0f, 125.5f);
            g.setColour (ink);
            g.fillPath (arrow);
        }

        hkWindow (g, middle, 142.0f);
        for (auto [name, x] : { std::pair { "EFFECT ON", 78.0f }, std::pair { "SLOW", 346.0f } })
        {
            hkLightRim (g, { x, 228 });
            print (g, name, font (futura, 11.0f), ink, Rect (80, 13).withCentre ({ x, 245 }));
        }
        for (auto [name, x] : { std::pair { "BYPASS", 78.0f }, std::pair { "BREAKER", middle }, std::pair { "SLOW - FAST", 346.0f } })
            print (g, name, font (futura, 14.0f), ink, Rect (110, 16).withCentre ({ x, 324 }));

        // the name between two arcs, taller at its ends
        g.setColour (ink);
        for (float side : { -1.0f, 1.0f })
        {
            juce::Path arc;
            arc.startNewSubPath (middle - 88.0f, 238.0f + side * 18.5f);
            arc.quadraticTo (middle, 238.0f + side * 9.0f, middle + 88.0f, 238.0f + side * 18.5f);
            g.strokePath (arc, juce::PathStrokeType (1.4f));
        }
        g.fillPath (bentText ("ROTOSPHERE", font (futura, 30.0f), middle - 52.0f, middle + 52.0f, [] (float u) { return 228.5f - 3.5f * u * u; },
                              [] (float u) { return 247.5f + 3.5f * u * u; }));
        print (g, "TUBE", font (futura, 10.5f), ink, Rect (32, 12).withCentre ({ middle - 70.0f, 238 }));
        print (g, "MK II", font (futura, 10.5f), ink, Rect (32, 12).withCentre ({ middle + 70.0f, 238 }));
    };
    return d;
}
