// JHS PackRat and Bonsai panels, traced from the user's product photos (2026-12-14). Included by
// PedalPanels.cpp. Both photos are 1100 px square; panel = (photo - box corner) * 0.5244.

/** The layout the two share: four black JHS knobs, a nine-way selector numbered counter-clockwise
    from 11 o'clock, footswitch and LED at the bottom. Order: volume, filter/tone, distortion/drive, mode. */
static PanelDesign jhsNineWay (juce::Colour ink)
{
    PanelDesign d;
    d.width = 236;
    d.height = 444;
    d.at = { { 58, 62 }, { 58, 167 }, { 177, 62 }, { 177, 167 } };
    d.bypassAt = { 118, 394 };
    d.ledAt = Pt (188, 392);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::jhsBlack;
    d.knobDiameter = 68.0f;
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -36.0f;
    d.rotaryStepDeg = -36.0f;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    return d;
}

/** Knob names and the selector's printed positions (the 8th is a maker's icon, drawn by the panel). */
static void jhsNineWayLabels (juce::Graphics& g, juce::Colour ink, const juce::String& tone, const juce::String& gain,
                              const std::array<const char*, 7>& modes)
{
    const auto labels = font ("DIN Condensed", 16.0f);
    print (g, "VOLUME", labels, ink, { 18, 101, 80, 17 });
    print (g, gain, labels, ink, { 137, 101, 80, 17 });
    print (g, tone, labels, ink, { 18, 206, 80, 17 });

    const Pt at[] { { 147, 124 }, { 130, 149 }, { 130, 177 }, { 147, 203 }, { 176, 211 }, { 205, 203 }, { 221, 177 } };
    const auto small = font ("DIN Condensed", 11.5f);
    for (size_t i = 0; i < modes.size(); ++i)
        print (g, modes[i], small, ink, Rect (30.0f, 12.0f).withCentre (at[i]));
    print (g, "JHS", font ("Arial Black", 10.0f), ink, Rect (30.0f, 12.0f).withCentre ({ 209, 124 }));
}

static PanelDesign packRat()
{
    static const juce::Colour ink (0xffe8e8e6);
    auto d = jhsNineWay (ink);
    d.art = [] (juce::Graphics& g, Rect body)
    {
        // textured charcoal powder coat
        juce::Random rng (1979);
        for (int i = 0; i < 2600; ++i)
        {
            g.setColour ((i % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.06f));
            g.fillRect (body.getX() + rng.nextFloat() * body.getWidth(), body.getY() + rng.nextFloat() * body.getHeight(), 1.2f, 1.2f);
        }
        jhsNineWayLabels (g, ink, "FILTER", "DISTORTION", { "OG", "WHT", "TRB", "BRAT", "DRTY", "LA", "GRF" });

        // Caroline's mark: a three-bladed star over rings in a square
        {
            const Pt c (222, 149);
            g.setColour (ink);
            g.drawRoundedRectangle (Rect (14.0f, 14.0f).withCentre (c), 1.5f, 0.8f);
            for (float r : { 2.5f, 4.2f, 5.9f })
                g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.6f);
            juce::Path star;
            star.addStar (c, 3, 2.0f, 11.0f, 0.0f);
            g.fillPath (star);
        }

        // the rat, in the pixels of a 4x crop of the photo
        const auto toPanel = juce::AffineTransform::scale (0.1311f).translated (46.1f, 220.8f);
        auto stroke = [&] (const char* svg, float width)
        {
            auto p = juce::Drawable::parseSVGPath (svg);
            p.applyTransform (toPanel);
            g.setColour (ink);
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        // left ear, brow tuft, right ear, right cheek
        stroke ("M328 402 C190 400 120 330 114 230 C110 150 116 92 136 92 C160 100 176 112 200 110 C240 104 240 70 272 68 "
                "C330 72 400 180 402 325 C440 316 480 314 525 323 L487 298 L434 292 L482 285 L532 298 L505 262 L453 248 "
                "C540 250 610 272 648 328 C700 260 720 200 742 140 C756 100 785 80 820 80 C880 80 922 130 922 220 "
                "C922 290 915 335 872 338 C840 340 842 360 838 378 C834 392 810 388 780 392 C795 430 815 490 840 515 L882 520 "
                "L818 534 L826 560 L882 592 L796 580 C820 620 846 650 846 685 C840 730 800 745 772 735 C755 728 745 715 738 702", 1.8f);
        // left cheek and jaw fur
        stroke ("M328 402 C300 450 270 500 210 518 C240 530 265 532 292 522 C290 550 270 575 232 590 L270 588 C235 630 225 680 255 725 "
                "C258 700 262 680 274 658 C285 700 310 730 348 744 L338 698 C360 730 400 748 448 748 L454 716 "
                "C510 765 580 815 630 822 C655 824 670 818 684 808", 1.8f);
        // inner ears and brows
        stroke ("M312 354 C210 350 140 250 156 180 C165 140 210 160 240 156 C262 152 275 140 284 122 "
                "M690 344 C740 320 750 220 776 168 C800 120 860 110 886 194", 1.4f);
        stroke ("M404 440 C480 410 500 465 572 470 M632 460 C680 460 690 405 734 400", 1.5f);
        // snout wrinkles
        stroke ("M560 550 C585 505 620 495 658 512 M598 585 C625 535 675 525 726 548 M640 625 C655 580 690 568 725 576", 1.4f);
        // grin and muzzle
        stroke ("M380 606 C395 580 415 572 440 578 M404 580 C430 650 520 690 612 692 C640 730 665 745 690 744 C715 742 730 725 738 702", 1.6f);
        // nose
        stroke ("M738 700 L694 665 C680 625 705 598 738 598 C772 600 790 630 776 662 Z M728 622 C745 622 755 632 756 648", 1.6f);
        // the chipped tooth
        stroke ("M676 746 L702 926 L782 896 L754 842 L784 860 L774 738 M736 708 L728 836 L740 908", 1.6f);
        // whiskers, like lightning
        stroke ("M46 654 L164 672 L262 626 L306 632 L342 612 L386 650 L524 592 "
                "M182 880 L272 820 L294 820 L280 794 L380 780 L440 676 L540 618 "
                "M340 968 L416 918 L398 880 L434 808 L478 802 L480 780 L558 640 "
                "M762 528 L850 474 L888 480 L934 448 L990 460 L1074 380 "
                "M768 556 L880 556 L918 534 L972 544 L982 520 L1020 496 L1148 514 "
                "M768 586 L866 638 L916 616 L948 640 L1022 612 L1046 610 L1048 598 L1144 620", 1.1f);
        // red eyes
        auto eyes = juce::Drawable::parseSVGPath ("M416 486 C440 465 510 475 538 496 C510 525 430 525 416 486 Z "
                                                  "M656 484 C690 455 740 435 760 452 C765 480 720 495 656 484 Z");
        eyes.applyTransform (toPanel);
        g.setColour (juce::Colour (0xffe8454a));
        g.fillPath (eyes);
    };
    return d;
}

static PanelDesign bonsai()
{
    static const juce::Colour ink (0xff1b2420);
    auto d = jhsNineWay (ink);
    d.ledColour = juce::Colour (0xffb6ff2e);
    d.art = [] (juce::Graphics& g, Rect)
    {
        jhsNineWayLabels (g, ink, "TONE", "DRIVE", { "OD1", "808", "TS9", "MSL", "TS10", "XR", "TS7" });

        // Keeley's mark: a K struck through a ring
        {
            const Pt c (222, 149);
            g.setColour (ink);
            g.drawEllipse (c.x - 6.5f, c.y - 6.5f, 13.0f, 13.0f, 0.9f);
            juce::Path p;
            p.startNewSubPath (c.x - 8.5f, c.y - 3.5f);
            p.lineTo (c.x - 1.0f, c.y - 3.5f);
            p.lineTo (c.x - 3.0f, c.y + 4.0f);
            p.startNewSubPath (c.x + 4.5f, c.y - 4.0f);
            p.lineTo (c.x - 1.8f, c.y + 0.5f);
            p.lineTo (c.x + 1.2f, c.y + 3.8f);
            p.lineTo (c.x + 8.5f, c.y + 3.8f);
            g.strokePath (p, juce::PathStrokeType (1.2f));
        }

        // the circuit-board bonsai, in the pixels of an enlarged crop of the photo
        constexpr float s = 0.11363f;
        const auto toPanel = juce::AffineTransform::scale (s).translated (55.1f, 223.4f);
        auto p = juce::Drawable::parseSVGPath (
            // trunk traces and branches, left to right
            "M436 864 L460 838 L444 700 L514 548 L430 524 L356 458 L264 452 L216 452 L158 466 M264 452 L232 416 L208 382 L140 354 "
            "M486 864 L494 836 L480 700 L558 526 L452 498 L356 458 "
            "M540 864 L516 700 L596 514 L670 420 L496 420 L430 350 L430 284 M468 392 L402 384 L364 358 L318 378 L290 346 M364 358 L368 292 L322 258 "
            "M598 864 L578 836 L550 700 L632 520 L720 402 L582 350 L574 244 L510 206 M582 336 L660 272 L680 222 L756 214 L756 126 L742 106 "
            "M586 296 L660 272 M748 190 L722 184 L714 172 M756 214 L792 182 M756 214 L790 256 "
            "M652 864 L630 838 L584 700 L672 510 L860 388 L992 352 L1018 268 M992 328 L964 304 "
            "M710 862 L676 836 L618 700 L700 522 L866 418 L946 452 L1048 452 "
            // the pot: one folded trace
            "M946 868 L172 868 L204 906 L922 906 L882 946 L236 946 L268 984 L848 984");
        p.applyTransform (toPanel);
        g.setColour (ink);
        g.strokePath (p, juce::PathStrokeType (1.9f));
        // solder pads
        for (auto c : { Pt (108, 344), Pt (128, 478), Pt (292, 242), Pt (272, 326), Pt (432, 254), Pt (484, 190), Pt (728, 78),
                        Pt (694, 154), Pt (814, 164), Pt (814, 280), Pt (1028, 236), Pt (942, 286), Pt (1080, 452) })
        {
            const auto q = c.transformedBy (toPanel);
            g.drawEllipse (q.x - 2.9f, q.y - 2.9f, 5.8f, 5.8f, 1.7f);
        }
    };
    return d;
}

/** JHS Clover, traced from the user's product photo (2026-12-21): panel = (photo - (327, 130)) * 0.528.
    Low Cut is a small switch on the side of the real pedal; here it sits left of the footswitch. */
static PanelDesign clover()
{
    static const juce::Colour ink (0xff20241c);
    PanelDesign d;
    d.width = 236;
    d.height = 445;
    d.at = { { 45, 57 }, { 191, 57 }, { 45, 158 }, { 118, 158 }, { 191, 158 }, { 44, 396 } }; // volume, eq, bass, middle, treble, low cut
    d.bypassAt = { 118, 396 };
    d.ledAt = Pt (189, 396);
    d.ledCaption = false;
    d.screws = false;
    d.knobStyle = PanelDesign::KnobStyle::jhsBlack;
    d.knobDiameter = 70.0f;
    d.pointerColours.assign (5, juce::Colour (0xfff0363a));
    d.rotaryAsKnob = true;
    d.rotaryFirstDeg = -128.0f; // Full EQ at the bottom, then clockwise
    d.rotaryStepDeg = 38.0f;
    d.switchStyle = PanelDesign::SwitchStyle::slideHorizontal;
    d.switchText = juce::Colours::transparentBlack;
    d.printKnobLabels = false;
    d.printSwitchLabels = false;
    d.labelColour = ink;
    d.art = [] (juce::Graphics& g, Rect)
    {
        const auto labels = font ("DIN Condensed", 17.0f);
        print (g, "VOLUME", labels, ink, { 5, 97, 80, 18 });
        print (g, "BASS", labels, ink, { 5, 199, 80, 18 });
        print (g, "MIDDLE", labels, ink, { 78, 199, 80, 18 });
        print (g, "TREBLE", labels, ink, { 151, 199, 80, 18 });
        print (g, "LOW CUT", font ("DIN Condensed", 13.0f), ink, { 14, 370, 60, 14 });

        // the EQ selector's scale
        const Pt c (191, 57);
        g.setColour (ink);
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, 42.0f, 42.0f, 0.0f, juce::degreesToRadians (-128.0f), juce::degreesToRadians (-52.0f), true);
        for (float deg : { -128.0f, -90.0f, -52.0f })
        {
            const auto a = juce::degreesToRadians (deg);
            arc.startNewSubPath (c.getPointOnCircumference (deg > -91.0f && deg < -89.0f ? 42.0f : 38.0f, a));
            arc.lineTo (c.getPointOnCircumference (deg > -91.0f && deg < -89.0f ? 49.0f : 46.0f, a));
        }
        g.strokePath (arc, juce::PathStrokeType (1.8f));
        const auto small = font ("DIN Condensed", 13.5f);
        print (g, "NO EQ", small, ink, { 114, 21, 40, 14 });
        print (g, "NO MIDS", small, ink, { 97, 50, 44, 14 });
        print (g, "FULL EQ", small, ink, { 111, 88, 44, 14 });

        // the shamrock, in the pixels of a 5x crop of the photo
        const auto toPanel = juce::AffineTransform::scale (0.1056f).translated (60.2f, 221.8f);
        auto stroke = [&] (const char* svg, float width)
        {
            auto p = juce::Drawable::parseSVGPath (svg);
            p.applyTransform (toPanel);
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
        };
        auto fill = [&] (const char* svg)
        {
            auto p = juce::Drawable::parseSVGPath (svg);
            p.applyTransform (toPanel);
            g.fillPath (p);
        };
        // outer line
        stroke ("M438 276 C390 232 335 192 283 192 C205 192 158 280 166 390 C100 440 62 505 66 565 C72 640 145 692 250 688 "
                "C340 684 430 640 534 618 "
                "M440 278 C440 170 490 97 562 97 C625 97 680 140 728 190 C850 188 942 245 942 325 C942 385 900 440 846 486 "
                "C960 488 1042 560 1042 635 C1042 695 1000 745 936 782 C925 900 870 982 788 982 C700 982 635 910 605 810 C580 730 565 670 542 612", 1.5f);
        // the leaves' thick inner line
        stroke ("M464 356 C410 285 350 233 293 233 C230 233 196 305 208 409 C140 455 108 510 111 560 C117 620 175 655 260 650 C300 647 330 638 350 630", 2.7f);
        stroke ("M492 330 C478 210 500 140 565 140 C625 140 670 185 714 234 C830 226 908 265 908 330 C908 390 855 450 770 492", 2.7f);
        stroke ("M785 526 C910 520 1006 575 1006 635 C1006 685 960 725 900 758 C897 870 860 942 790 942 C720 942 665 880 640 800", 2.7f);
        // ... tapering into the middle
        fill ("M452 358 L476 352 C495 420 512 490 524 550 C508 500 480 420 452 358 Z");
        fill ("M479 326 L505 328 C515 400 540 480 556 546 C530 480 490 400 479 326 Z");
        fill ("M762 482 L778 503 C710 530 640 540 580 558 C640 530 700 515 762 482 Z");
        fill ("M784 514 L787 539 C730 560 670 570 608 588 C660 560 725 545 784 514 Z");
        fill ("M628 804 L652 796 C625 740 600 670 584 620 C592 680 605 740 628 804 Z");
        fill ("M345 619 L354 641 C410 615 470 595 526 572 C465 585 410 600 345 619 Z");
        // veins and stem
        fill ("M692 344 C630 410 590 470 568 548 C605 480 640 415 692 344 Z");
        fill ("M352 478 C420 492 480 520 526 564 C470 535 415 510 352 478 Z");
        fill ("M592 602 C650 665 720 705 798 736 C710 712 640 670 592 602 Z");
        fill ("M530 624 C450 690 370 800 366 910 C364 985 420 1022 500 1008 C430 1000 395 970 396 905 C400 810 455 725 530 624 Z");
    };
    return d;
}
