#pragma once

#include "ModulationView.h"
#include "PanelPicture.h"
#include "PedalComponent.h"

#include <functional>
#include <memory>
#include <vector>

namespace pe
{
constexpr int livingWidth = 660, livingHeight = 450;
/** The picture on a living panel: this wide, 12 from the left and from the top. Its height is up to the pedal: 282 fills a panel with one row
    of knobs, 248 leaves room for a row of keys under them. */
constexpr int livingSceneWidth = 636, livingSceneAt = 12;

/** What makes one living panel look different from another. */
struct LivingStyle
{
    juce::Colour enamelTop, enamelBottom, edge; // the enclosure, and the shade round it and under its keys
    juce::Colour ink, softInk;                  // the controls' names, and their settings
    juce::Colour key, keyInk;                   // a selector's keys while they're out (one that's in is `knob` with `pointer`)
    juce::Colour knob, cap, pointer;
    juce::Colour track, arc;                    // the ring round a knob, and how much of it is turned up
    juce::Colour nameInk, nameShade;            // the pedal's name on the picture, and the soft shadow behind it

    juce::String typeface;                      // needs a row in PanelFonts.cpp, for Windows
    int typefaceStyle = juce::Font::plain;
    float nameSize = 14.5f, settingSize = 12.5f;

    /** The pedal's name as a white picture, 420 x 90 at four times its size (Source/Art/name_*.png, made by names.sh in Tools/Originals and
        Tools/Originals2). */
    const char* lettering = nullptr;
    int letteringSize = 0;
    juce::Point<float> letteringAt { 6.0f, -2.0f }; // its corner on the picture

    juce::Font font (float height) const;
};

/** The picture on a living panel. Something still is behind, then comes what moves, then what's still again, with the pedal's name. A subclass draws in the picture's own coordinates: 0, 0 is its corner. */
class LivingScene : public juce::Component
{
public:
    LivingScene (const LivingStyle&, int height);

    /** What the pedal is doing just now. */
    struct Moment
    {
        std::function<float (int)> light; // Pedal::light(), of the pedal itself or of its twin
        std::function<float (int)> knob;  // where a control is, wherever an LFO has it
        double seconds = 0.0;             // since the last moment
        bool on = true;                   // or bypassed: then every light is 0
        bool isTwin = false;              // nothing plays, so these are the twin's (see LivingFace)
    };
    /** About 30 times a second. What moves is drawn again after it. */
    virtual void move (const Moment&) = 0;

    void resized() override;

protected:
    virtual void drawBehind (juce::Graphics&) = 0;
    virtual void drawMoving (juce::Graphics&) = 0;
    virtual void drawInFront (juce::Graphics&) {}

private:
    struct Moving final : juce::Component
    {
        explicit Moving (LivingScene& s) : scene (s) { setInterceptsMouseClicks (false, false); }
        void paint (juce::Graphics& g) override { scene.drawMoving (g); }
        LivingScene& scene;
    };
    void drawFrame (juce::Graphics&);

    const LivingStyle& look;
    PanelPicture behind, front;
    Moving moving;
};

/** A panel with a picture that shows what its pedal is doing, a row of knobs, perhaps a row of keys, and two stomp switches: On, and one
    that works while it's held. While Logic isn't running the plugin, the picture goes on by itself: a second pedal of the
    same kind (the twin) then plays a made-up guitar that nobody hears.
    Children are named after what they control ("Chirp", "Octave 2", "Pedal"...). */
class LivingFace final : public juce::Component, private juce::Timer
{
public:
    struct Keys
    {
        int knob;                // a control with rotaryNames
        int x, captionWidth;     // where its caption starts, and how much room that has
        std::vector<int> widths; // of each key
    };
    struct Layout
    {
        std::vector<int> knobs;      // in a row, left to right
        std::vector<int> fromMiddle; // those of them whose ring starts at noon
        std::vector<Keys> keys;      // all in one row
        int hold = -1;               // the control under the right stomp switch
        double pose = 1.0;           // how long the twin has been playing in the first picture (in the browser, say), in seconds
    };
    LivingFace (PedalProcessor&, int slot, const juce::String& pedalId, const LivingStyle&, Layout, std::unique_ptr<LivingScene>);
    ~LivingFace() override;

    void paint (juce::Graphics&) override;

private:
    struct Knob;
    struct Key;

    juce::RangedAudioParameter& paramFor (int knob) const;
    float placeOf (int knob) const;
    bool isOn() const;
    void advance (double seconds);
    void show (double seconds);
    void refreshLeds();
    void timerCallback() override;

    PedalProcessor& processor;
    const int slot;
    const PedalInfo& info;
    const LivingStyle& style;
    const Layout layout;
    std::unique_ptr<LivingScene> scene;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Key>> keys;
    Footswitch footswitch, holdSwitch;
    juce::ButtonParameterAttachment bypass;
    juce::ParameterAttachment holdAttachment;
    bool isHeld = false;

    std::unique_ptr<Pedal> twin;
    juce::AudioBuffer<float> madeUp;
    double sinceNote = 10.0; // of the made-up guitar
    int note = 0;
    uint32_t lastCount = 0;
    double quietFor = 1.0;
    bool isRunning = false;
};

/** Everything on a living panel that stands still outside the picture. holdName: what the right stomp switch says. */
void drawLivingBackdrop (juce::Graphics&, const LivingStyle&, const juce::String& holdName);
} // namespace pe
