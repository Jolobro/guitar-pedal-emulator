#pragma once

#include "PluginProcessor.h"
#include "UI/BoardComponent.h"
#include "UI/PedalLookAndFeel.h"

class PedalEditor final : public juce::AudioProcessorEditor,
                          private juce::Timer
{
public:
    explicit PedalEditor (PedalProcessor&);
    ~PedalEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetBox();
    void presetChosen();
    void savePresetClicked();
    void deletePresetClicked();
    void updateBoardSize();

    PedalProcessor& pedalProcessor;
    pe::PedalLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton saveButton { "Save" }, deleteButton { "Delete" };

    juce::Slider preGainKnob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::Slider masterKnob { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow };
    juce::SliderParameterAttachment preGainAttachment, masterAttachment;

    juce::Viewport viewport;
    pe::BoardComponent board;

    int lastChainVersion = -1;
    juce::StringArray presetNames;
    juce::String shownPresetName;
    int presetRescanCountdown = 0;

    static constexpr int topBarHeight = 84;
    static constexpr int initPresetId = 1;
    static constexpr int firstPresetId = 100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalEditor)
};
