#include "PluginEditor.h"

using pe::Palette::accent;

PedalEditor::PedalEditor (PedalProcessor& p)
    : AudioProcessorEditor (p),
      pedalProcessor (p),
      preGainAttachment (*p.apvts.getParameter (PedalProcessor::preGainId), preGainKnob),
      masterAttachment (*p.apvts.getParameter (PedalProcessor::masterId), masterKnob),
      board (p)
{
    setLookAndFeel (&lookAndFeel);

    for (auto* knob : { &preGainKnob, &masterKnob })
    {
        knob->getProperties().set ("masterKnob", true);
        knob->setTextBoxStyle (juce::Slider::TextBoxBelow, true, 72, 16);
        knob->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        addAndMakeVisible (*knob);
    }
    preGainKnob.setDoubleClickReturnValue (true, 0.0);
    masterKnob.setDoubleClickReturnValue (true, 0.0);
    preGainKnob.setTooltip ("Pre-Gain: level going into the first pedal");
    masterKnob.setTooltip ("Master Volume: level coming out of the board");

    presetBox.setTextWhenNothingSelected ("No Preset");
    presetBox.onChange = [this] { presetChosen(); };
    addAndMakeVisible (presetBox);

    saveButton.onClick = [this] { savePresetClicked(); };
    deleteButton.onClick = [this] { deletePresetClicked(); };
    saveButton.setTooltip ("Save this board as a preset");
    deleteButton.setTooltip ("Move the selected preset to the Trash");
    addAndMakeVisible (saveButton);
    addAndMakeVisible (deleteButton);

    viewport.setViewedComponent (&board, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);

    refreshPresetBox();
    lastChainVersion = pedalProcessor.getChainVersion();

    setResizable (true, true);
    setResizeLimits (720, 460, 2400, 900);
    setSize (1040, 520);

    startTimerHz (20);
}

PedalEditor::~PedalEditor()
{
    setLookAndFeel (nullptr);
}

void PedalEditor::paint (juce::Graphics& g)
{
    g.fillAll (pe::Palette::background);

    auto bar = getLocalBounds().removeFromTop (topBarHeight);
    g.setGradientFill (juce::ColourGradient (pe::Palette::topBar.brighter (0.06f), 0.0f, 0.0f,
                                             pe::Palette::topBar.darker (0.15f), 0.0f, (float) bar.getBottom(), false));
    g.fillRect (bar);
    g.setColour (pe::Palette::topBarEdge);
    g.drawHorizontalLine (bar.getBottom() - 1, 0.0f, (float) getWidth());

    // Title
    g.setColour (pe::Palette::text);
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawText ("PEDAL EMULATOR", 20, 14, 260, 26, juce::Justification::centredLeft);
    g.setColour (pe::Palette::dimText);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawText ("Drag pedals to reorder. Signal flows left to right.", 20, 42, 320, 18, juce::Justification::centredLeft);

    // Knob captions
    g.setColour (pe::Palette::text);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    for (auto* knob : { &preGainKnob, &masterKnob })
        g.drawText (knob == &preGainKnob ? "PRE-GAIN" : "MASTER", knob->getX() - 20, 4, knob->getWidth() + 40, 14,
                    juce::Justification::centred);

    g.setColour (accent.withAlpha (0.9f));
    g.fillRect (0, topBarHeight - 2, getWidth(), 2);
}

void PedalEditor::resized()
{
    auto bounds = getLocalBounds();
    auto bar = bounds.removeFromTop (topBarHeight);

    masterKnob.setBounds (bar.removeFromRight (90).withTrimmedTop (16).withTrimmedBottom (4));
    preGainKnob.setBounds (bar.removeFromRight (80).withTrimmedTop (16).withTrimmedBottom (4));
    bar.removeFromRight (20);

    auto presetRow = bar.withSizeKeepingCentre (bar.getWidth(), 28);
    deleteButton.setBounds (presetRow.removeFromRight (64));
    presetRow.removeFromRight (6);
    saveButton.setBounds (presetRow.removeFromRight (64));
    presetRow.removeFromRight (8);
    presetBox.setBounds (presetRow.removeFromRight (juce::jmin (240, juce::jmax (140, presetRow.getWidth() - 340))));

    viewport.setBounds (bounds);
    updateBoardSize();
}

void PedalEditor::updateBoardSize()
{
    const auto h = viewport.getHeight() - (board.getRequiredWidth() > viewport.getWidth() ? viewport.getScrollBarThickness() : 0);
    board.setSize (juce::jmax (viewport.getWidth(), board.getRequiredWidth()), h);
}

void PedalEditor::timerCallback()
{
    const auto version = pedalProcessor.getChainVersion();
    if (version != lastChainVersion)
    {
        lastChainVersion = version;
        board.rebuild();
        updateBoardSize();
    }

    if (--presetRescanCountdown <= 0)
    {
        presetRescanCountdown = 40; // every 2 seconds: picks up presets added in Finder
        if (pedalProcessor.presets.getPresetNames() != presetNames)
            refreshPresetBox();
    }

    if (pedalProcessor.presets.getCurrentPresetName() != shownPresetName)
        refreshPresetBox();
}

void PedalEditor::refreshPresetBox()
{
    presetNames = pedalProcessor.presets.getPresetNames();
    shownPresetName = pedalProcessor.presets.getCurrentPresetName();

    presetBox.clear (juce::dontSendNotification);
    presetBox.addItem ("Init (empty board)", initPresetId);
    if (! presetNames.isEmpty())
        presetBox.addSeparator();

    for (int i = 0; i < presetNames.size(); ++i)
        presetBox.addItem (presetNames[i], firstPresetId + i);

    const auto index = presetNames.indexOf (shownPresetName);
    if (index >= 0)
        presetBox.setSelectedId (firstPresetId + index, juce::dontSendNotification);
    else
        presetBox.setText (shownPresetName, juce::dontSendNotification);

    deleteButton.setEnabled (index >= 0);
}

void PedalEditor::presetChosen()
{
    const auto id = presetBox.getSelectedId();

    if (id == initPresetId)
        pedalProcessor.resetBoard();
    else if (id >= firstPresetId && id - firstPresetId < presetNames.size())
        pedalProcessor.presets.loadPreset (presetNames[id - firstPresetId]);

    refreshPresetBox();
}

void PedalEditor::savePresetClicked()
{
    auto* window = new juce::AlertWindow ("Save Preset", "Name this board:", juce::MessageBoxIconType::NoIcon, this);
    window->setLookAndFeel (&lookAndFeel);
    window->addTextEditor ("name", pedalProcessor.presets.getCurrentPresetName());
    window->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PedalEditor> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window] (int result)
    {
        if (safeThis == nullptr || result != 1)
            return;

        const auto name = window->getTextEditorContents ("name").trim();
        if (name.isNotEmpty())
        {
            safeThis->pedalProcessor.presets.savePreset (name);
            safeThis->refreshPresetBox();
        }
    }), true);
}

void PedalEditor::deletePresetClicked()
{
    const auto name = pedalProcessor.presets.getCurrentPresetName();
    if (name.isEmpty() || ! presetNames.contains (name))
        return;

    auto* window = new juce::AlertWindow ("Delete Preset", "Move \"" + name + "\" to the Trash?",
                                          juce::MessageBoxIconType::QuestionIcon, this);
    window->setLookAndFeel (&lookAndFeel);
    window->addButton ("Delete", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PedalEditor> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, name] (int result)
    {
        if (safeThis == nullptr || result != 1)
            return;
        safeThis->pedalProcessor.presets.deletePreset (name);
        safeThis->refreshPresetBox();
    }), true);
}
