#include "PanelFonts.h"

#include <map>
#include <tuple>

// Build with PE_WINDOWS_LOOK=1 to see the Windows lettering and wording on the Mac.
#ifndef PE_WINDOWS_LOOK
 #define PE_WINDOWS_LOOK JUCE_WINDOWS
#endif

namespace pe
{
#if PE_WINDOWS_LOOK
namespace
{
/** What to use for a Mac typeface. Its size on the Mac, for a font height of 1: how tall the sample's first
    letter is, and how wide the whole sample. (Measured with JUCE on macOS 26.) */
struct StandIn
{
    const char* typeface;
    bool bold;
    float tall, wide;
    const char* onWindows;
    const char* style;
    const char* sample = "HORIZONTAL DRIVE LEVEL tone volume 0123456789";
};

const StandIn standIns[] = {
    { "Helvetica Neue",        false, 0.599f, 20.72f, "Arial", "Regular" },
    { "Helvetica Neue",        true,  0.599f, 21.13f, "Arial", "Bold" },
    { "Avenir Next",           false, 0.518f, 17.89f, "Segoe UI", "Regular" },
    { "Avenir Next",           true,  0.518f, 19.13f, "Segoe UI", "Bold" },
    { "Avenir Next Condensed", false, 0.518f, 13.50f, "Bahnschrift", "Condensed" },
    { "Avenir Next Condensed", true,  0.518f, 15.26f, "Bahnschrift", "Bold Condensed" },
    { "DIN Condensed",         true,  0.712f, 15.70f, "Bahnschrift", "Bold Condensed" },
    { "DIN Alternate",         true,  0.612f, 18.75f, "Bahnschrift", "Bold" },
    { "Futura",                false, 0.581f, 19.07f, "Trebuchet MS", "Regular" },
    { "Futura",                true,  0.580f, 21.64f, "Trebuchet MS", "Bold" },
    { "Arial Rounded MT Bold", true,  0.640f, 22.35f, "Arial", "Bold" },
    { "Marker Felt",           true,  0.810f, 19.59f, "Comic Sans MS", "Bold" },
    { "Chalkboard SE",         true,  0.527f, 18.02f, "Comic Sans MS", "Bold" },
    { "Herculanum",            true,  0.578f, 24.67f, "Segoe Print", "Bold" },
    { "Trattatello",           true,  0.322f, 11.60f, "Segoe Print", "Bold" },
    { "Luminari",              false, 0.681f, 18.84f, "Gabriola", "Regular" },
    { "Snell Roundhand",       true,  0.585f, 20.57f, "Segoe Script", "Bold" },
    { "Brush Script MT",       true,  0.545f, 16.65f, "Segoe Script", "Bold" },
    { "Baskerville",           false, 0.579f, 21.11f, "Times New Roman", "Regular" },
    { "Bodoni 72",             true,  0.584f, 19.30f, "Times New Roman", "Bold" },
    { "Superclarendon",        true,  0.617f, 26.56f, "Georgia", "Bold" },
    { "Copperplate",           true,  0.518f, 26.63f, "Georgia", "Bold" },
    { "American Typewriter",   false, 0.586f, 22.77f, "Georgia", "Regular" },
    { "American Typewriter",   true,  0.553f, 22.80f, "Georgia", "Bold" },
    { "Apple Symbols",         false, 0.424f, 1.03f,  "Segoe UI Symbol", "Regular", "\xe2\x98\x9e" },
    { "Hiragino Mincho ProN",  true,  0.923f, 1.00f,  "Yu Gothic", "Bold", "\xe6\x8a\x80" },
};

/** How much to change the stand-in's height, and then its width, to make it the size of the original. */
std::pair<float, float> fitting (const StandIn& s)
{
    const auto sample = juce::String::fromUTF8 (s.sample);
    const juce::Font asIs (juce::FontOptions (s.onWindows, s.style, 100.0f));
    juce::GlyphArrangement first;
    first.addLineOfText (asIs, sample.substring (0, 1), 0.0f, 0.0f);
    juce::Path outline;
    first.createPath (outline);
    const auto tall = outline.getBounds().getHeight() / 100.0f, wide = juce::GlyphArrangement::getStringWidth (asIs, sample) / 100.0f;
    if (tall <= 0.0f || wide <= 0.0f)
        return { 1.0f, 1.0f };
    const auto height = s.tall / tall;
    return { height, juce::jlimit (0.6f, 1.3f, s.wide / (wide * height)) };
}

juce::Font standInFor (const juce::Font& wanted, bool bold, bool italic)
{
    const StandIn* found = nullptr;
    for (const auto& s : standIns)
        if (wanted.getTypefaceName() == s.typeface && (found == nullptr || s.bold == bold))
            found = &s;
    if (found == nullptr)
        return wanted; // Windows has this one

    static std::map<const StandIn*, std::pair<float, float>> fittings; // (panels are only drawn on the message thread)
    auto it = fittings.find (found);
    if (it == fittings.end())
        it = fittings.emplace (found, fitting (*found)).first;

    const auto [height, width] = it->second;
    juce::String style (found->style);
    if (italic && ! juce::String (found->onWindows).startsWith ("Segoe S")) // the script slants by itself
        style = style == "Regular" ? juce::String ("Italic") : style + " Italic";
    return juce::Font (juce::FontOptions (found->onWindows, style, wanted.getHeight() * height).withHorizontalScale (width));
}
} // namespace

juce::Font panelFont (const juce::String& typeface, float height, int styleFlags)
{
    return standInFor (juce::Font (juce::FontOptions (typeface, height, styleFlags)),
                       (styleFlags & juce::Font::bold) != 0, (styleFlags & juce::Font::italic) != 0);
}

juce::Font panelFont (const juce::String& typeface, const juce::String& style, float height)
{
    const auto bold = style.contains ("Bold") || style == "Black" || style == "W6";
    return standInFor (juce::Font (juce::FontOptions (typeface, style, height)), bold, style.contains ("Italic"));
}

juce::String localWords (const juce::String& text)
{
    return text.replace ("Logic", "your DAW").replace ("the Trash", "the Recycle Bin").replace ("the command key", "Ctrl");
}
#else
juce::Font panelFont (const juce::String& typeface, float height, int styleFlags) { return juce::Font (juce::FontOptions (typeface, height, styleFlags)); }
juce::Font panelFont (const juce::String& typeface, const juce::String& style, float height) { return juce::Font (juce::FontOptions (typeface, style, height)); }
juce::String localWords (const juce::String& text) { return text; }
#endif

juce::Font widened (const juce::Font& font, float times) { return font.withHorizontalScale (font.getHorizontalScale() * times); }
} // namespace pe
