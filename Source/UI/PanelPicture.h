#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <cmath>
#include <functional>

namespace pe
{
/** The still part of a pedal's panel, kept as a picture. Drawing one takes 10 to 40 ms, and lamps and LFOs move about on
    top of it all the time. It's drawn again when it's told to, and at another size once the board has stopped zooming:
    until then the picture is stretched. */
class PanelPicture final : public juce::Component
{
public:
    explicit PanelPicture (std::function<void (juce::Graphics&)> drawing) : draw (std::move (drawing))
    {
        setInterceptsMouseClicks (false, false);
    }

    /** Part of it has changed (a light that went on, say). */
    void refresh (juce::Rectangle<int> area)
    {
        stale.add (area);
        repaint (area);
    }

    /** Whether to stretch the picture there is instead of drawing it at another size. */
    void setHeld (bool shouldBe) noexcept { held = shouldBe; }
    /** Draws it at the size it's shown at now, if that changed while it was held. */
    void sharpen()
    {
        held = false;
        if (! juce::approximatelyEqual (scaleOfImage, scaleShown))
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto scale = g.getInternalContext().getPhysicalPixelScaleFactor();
        scaleShown = scale;
        const auto width = (int) std::ceil ((float) getWidth() * scale), height = (int) std::ceil ((float) getHeight() * scale);
        const bool resized = image.isNull() || ! juce::approximatelyEqual (scale, scaleOfImage);
        if (resized && ! (held && ! image.isNull()))
        {
            if ((juce::int64) width * height > maxPixels)
            {
                // seen from very close it would take too much memory, but then only a small part of it is in view
                image = {};
                draw (g);
                return;
            }
            image = juce::Image (juce::Image::ARGB, juce::jmax (1, width), juce::jmax (1, height), true);
            scaleOfImage = scale;
            stale = getLocalBounds();
        }
        if (! stale.isEmpty())
        {
            juce::Graphics into (image);
            into.addTransform (juce::AffineTransform::scale (scaleOfImage));
            into.reduceClipRegion (stale);
            auto& context = into.getInternalContext();
            context.setFill (juce::Colours::transparentBlack);
            context.fillRect (getLocalBounds(), true);
            context.setFill (juce::Colours::black);
            draw (into);
            stale.clear();
        }
        // It has just the pixels that are wanted, but on a zoomed board they rarely fall on the screen's own. Blending neighbours to
        // make up for that takes up to ten times as long, and all it does is blur them.
        g.setImageResamplingQuality (juce::approximatelyEqual (scale, scaleOfImage) ? juce::Graphics::lowResamplingQuality : juce::Graphics::mediumResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / scaleOfImage));
    }

private:
    static constexpr juce::int64 maxPixels = 4'500'000; // 18 MB: a large pedal at twice life-size on a sharp screen

    std::function<void (juce::Graphics&)> draw;
    juce::Image image;
    juce::RectangleList<int> stale;
    float scaleOfImage = 1.0f, scaleShown = 1.0f;
    bool held = false;
};
} // namespace pe
