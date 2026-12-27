#pragma once

#include "PluginProcessor.h"
#include "UI/BoardComponent.h"
#include "UI/LevelMeter.h"
#include "UI/PanelFonts.h"
#include "UI/PedalBrowser.h"
#include "UI/PedalLookAndFeel.h"

class PedalEditor final : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit PedalEditor (PedalProcessor&);
    ~PedalEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    /** Scales the whole interface (1 = normal) and resizes the window to match, as far as the
        screen allows. Doesn't save it as the preference. */
    void setZoom (double newZoom);
    /** Shrinks the board, but not the controls around it, until all of it shows. Not saved either. */
    void setFitBoard (bool);
    bool isFitting() const { return fitBoard; }
    /** Opens or closes the panel to pick pedals from. */
    void setBrowserOpen (bool);
    bool isBrowserOpen() const { return browser != nullptr && browser->isVisible(); }
    /** Opens it to choose what takes the place of the pedal at this index of the row. */
    void startSwap (int index);
    /** Opens it to choose a pedal for this place in the row. */
    void startInsert (int index);

    /** For tests. */
    pe::BoardComponent& getBoard() { return board; }
    pe::PedalBrowser* getBrowser() { return browser.get(); }
    void refreshNow() { timerCallback(); }

private:
    /** Everything in the window, laid out at 100% and scaled by the zoom. */
    struct Canvas final : public juce::Component
    {
        std::function<void (juce::Graphics&)> onPaint;
        void paint (juce::Graphics& g) override { onPaint (g); }
    };

    /** Every tooltip in the plugin goes through here. */
    struct Tooltips final : public juce::TooltipWindow
    {
        using TooltipWindow::TooltipWindow;
        juce::String getTipFor (juce::Component& c) override { return pe::localWords (TooltipWindow::getTipFor (c)); }
    };

    /** A curved arrow: undo, or redo when it points forward. */
    class ArrowButton final : public juce::Button
    {
    public:
        ArrowButton (const juce::String& name, bool pointsForward) : Button (name), forward (pointsForward) {}
        void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

    private:
        const bool forward;
    };

    /** The picture that follows the mouse while a pedal is dragged out of the browser. */
    struct DragPicture final : public juce::Component
    {
        juce::Image image;
        void paint (juce::Graphics& g) override;
    };

    void paintCanvas (juce::Graphics&);
    void layoutCanvas();
    void zoomChosen();
    void timerCallback() override;
    void refreshPresetBox();
    void refreshUndoButtons();
    void presetChosen();
    void savePresetClicked();
    void deletePresetClicked();
    void updateBoardSize();
    void makeBrowser();
    void pickPedal (int typeIndex);
    void dragPedal (int typeIndex, const juce::MouseEvent&, bool letGo);
    void endSwap();
    void reveal (int index);

    PedalProcessor& pedalProcessor;
    pe::PedalLookAndFeel lookAndFeel;
    Canvas canvas;
    Tooltips tooltips { &canvas, 600 };

    juce::ComboBox presetBox, zoomBox;
    juce::TextButton saveButton { "Save" }, deleteButton { "Delete" }, fitButton { "Fit" }, browseButton { "Pedals" };
    ArrowButton undoButton { "Undo", false }, redoButton { "Redo", true };

    juce::Slider preGainKnob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider masterKnob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::SliderParameterAttachment preGainAttachment, masterAttachment;
    pe::LevelMeter inputMeter, outputMeter;

    juce::Viewport viewport;
    juce::Component boardHolder; // what scrolls: holds the board at whatever size it's shown
    pe::BoardComponent board;
    std::unique_ptr<pe::PedalBrowser> browser; // made the first time it's opened
    DragPicture dragPicture;

    double zoom = 1.0;
    juce::Point<int> windowAt100 { 1040, 520 }; // the window size the user wants, before zooming
    bool zooming = false, fitBoard = false;

    int swapIndex = -1;         // the pedal the browser is choosing a replacement for
    int insertIndex = -1;       // or the place it's choosing a new one for
    int revealIndex = -1;       // scroll to this one once the board has been rebuilt
    juce::uint32 overBoardSince = 0;

    int lastChainVersion = -1;
    juce::StringArray presetNames;
    juce::String shownPresetName, shownUndoName, shownRedoName;
    int presetRescanCountdown = 0;

    static constexpr int topBarHeight = 84;
    static constexpr int initPresetId = 1;
    static constexpr int firstPresetId = 100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalEditor)
};
