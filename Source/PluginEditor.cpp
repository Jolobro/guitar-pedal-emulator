#include "PluginEditor.h"

using pe::Palette::accent;

namespace
{
constexpr int zoomPercents[] = { 100, 110, 125, 150, 175, 200 };
constexpr const char* zoomSetting = "zoomPercent";
constexpr const char* fitSetting = "fitBoard";
constexpr const char* browserSetting = "browserOpen";
constexpr int minWidth = 800, minHeight = 460, maxWidth = 2400, maxHeight = 900; // at 100%
} // namespace

PedalEditor::PedalEditor (PedalProcessor& p)
    : AudioProcessorEditor (p),
      pedalProcessor (p),
      preGainAttachment (*p.apvts.getParameter (PedalProcessor::preGainId), preGainKnob),
      masterAttachment (*p.apvts.getParameter (PedalProcessor::masterId), masterKnob),
      inputMeter ([&p] { return p.takeInputPeak(); }, true),
      outputMeter ([&p] { return p.takeOutputPeak(); }, false),
      board (p)
{
    setLookAndFeel (&lookAndFeel);
    canvas.onPaint = [this] (juce::Graphics& g) { paintCanvas (g); };
    addAndMakeVisible (canvas);

    for (auto* knob : { &preGainKnob, &masterKnob })
    {
        knob->getProperties().set ("masterKnob", true);
        knob->setTextBoxStyle (juce::Slider::TextBoxBelow, true, 72, 16);
        knob->setRotaryParameters (juce::degreesToRadians (225.0f), juce::degreesToRadians (495.0f), true);
        canvas.addAndMakeVisible (*knob);
    }
    preGainKnob.setDoubleClickReturnValue (true, 0.0);
    masterKnob.setDoubleClickReturnValue (true, 0.0);
    preGainKnob.setTooltip ("Pre-Gain: level going into the first pedal");
    masterKnob.setTooltip ("Master Volume: level coming out of the board");
    canvas.addAndMakeVisible (inputMeter);
    canvas.addAndMakeVisible (outputMeter);

    presetBox.setTextWhenNothingSelected ("No Preset");
    presetBox.onChange = [this] { presetChosen(); };
    canvas.addAndMakeVisible (presetBox);

    saveButton.onClick = [this] { savePresetClicked(); };
    deleteButton.onClick = [this] { deletePresetClicked(); };
    saveButton.setTooltip ("Save this board as a preset");
    deleteButton.setTooltip ("Move the selected preset to the Trash");
    canvas.addAndMakeVisible (saveButton);
    canvas.addAndMakeVisible (deleteButton);

    for (const auto percent : zoomPercents)
        zoomBox.addItem (juce::String (percent) + "%", percent);
    zoomBox.setTooltip ("Zoom: makes the whole plugin larger");
    zoomBox.onChange = [this] { zoomChosen(); };
    canvas.addAndMakeVisible (zoomBox);

    undoButton.onClick = [this] { pedalProcessor.undo(); };
    redoButton.onClick = [this] { pedalProcessor.redo(); };
    canvas.addAndMakeVisible (undoButton);
    canvas.addAndMakeVisible (redoButton);

    for (auto* button : { &fitButton, &browseButton })
    {
        button->setColour (juce::TextButton::buttonOnColourId, accent);
        button->setColour (juce::TextButton::textColourOnId, juce::Colour (0xff17181a));
        canvas.addAndMakeVisible (*button);
    }
    fitButton.setTooltip ("Fit: shows the whole board at once, however long it is. Double-click a pedal to go in close.");
    fitButton.onClick = [this]
    {
        setFitBoard (! fitBoard);
        pe::uiSettings().setValue (fitSetting, fitBoard);
        pe::uiSettings().saveIfNeeded();
    };
    browseButton.setTooltip ("Browse the pedals: search, keep favourites, and drag one onto the board");
    browseButton.onClick = [this]
    {
        setBrowserOpen (! isBrowserOpen());
        pe::uiSettings().setValue (browserSetting, isBrowserOpen());
        pe::uiSettings().saveIfNeeded();
    };

    board.onBrowse = [this] { setBrowserOpen (true); };
    board.onBrowseFor = [this] (int index) { startInsert (index); };
    board.onSwapRequested = [this] (int index) { startSwap (index); };
    board.onZoomIn = [this] (int index)
    {
        if (fitBoard)
        {
            setFitBoard (false);
            reveal (index);
        }
    };
    boardHolder.addAndMakeVisible (board);
    viewport.setViewedComponent (&boardHolder, false);
    viewport.setScrollBarThickness (8);
    canvas.addAndMakeVisible (viewport);
    dragPicture.setInterceptsMouseClicks (false, false);
    canvas.addChildComponent (dragPicture);
    addMouseListener (this, true); // see mouseDown()

    refreshPresetBox();
    refreshUndoButtons();
    lastChainVersion = pedalProcessor.getChainVersion();

    setResizable (true, true);
    setZoom (pe::uiSettings().getIntValue (zoomSetting, 100) / 100.0);
    setFitBoard (pe::uiSettings().getBoolValue (fitSetting, false));
    if (pe::uiSettings().getBoolValue (browserSetting, false))
        setBrowserOpen (true);

    startTimerHz (20);
}

PedalEditor::~PedalEditor()
{
    removeMouseListener (this);
    setLookAndFeel (nullptr);
}

void PedalEditor::mouseDown (const juce::MouseEvent& e)
{
    // a click anywhere but in the search box gives the keyboard back to Logic (space bar = play)
    if (browser != nullptr && dynamic_cast<juce::TextEditor*> (e.eventComponent) == nullptr
        && e.eventComponent->findParentComponentOfClass<juce::TextEditor>() == nullptr)
        unfocusAllComponents();
}

void PedalEditor::setZoom (double newZoom)
{
    zoom = juce::jlimit (zoomPercents[0] / 100.0, *std::prev (std::end (zoomPercents)) / 100.0, newZoom);
    zoomBox.setSelectedId (juce::roundToInt (zoom * 100.0), juce::dontSendNotification);

    // leave room on the screen for the host's own title bar and header
    auto screen = juce::Rectangle<int> (0, 0, 1280, 800);
    const auto& displays = juce::Desktop::getInstance().getDisplays();
    if (const auto* display = isShowing() ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay())
        screen = display->userArea;
    const int roomW = juce::jmax (minWidth, screen.getWidth() - 20), roomH = juce::jmax (minHeight, screen.getHeight() - 110);

    auto scaled = [this] (int size) { return juce::roundToInt (size * zoom); };
    const juce::ScopedValueSetter<bool> guard (zooming, true);
    setResizeLimits (juce::jmin (scaled (minWidth), roomW), juce::jmin (scaled (minHeight), roomH), scaled (maxWidth), scaled (maxHeight));
    // at 100% the window keeps whatever size it was given, even one too big for this screen
    setSize (zoom > 1.0 ? juce::jmin (scaled (windowAt100.x), roomW) : windowAt100.x,
             zoom > 1.0 ? juce::jmin (scaled (windowAt100.y), roomH) : windowAt100.y);
    layoutCanvas(); // the window may already have had that size
}

void PedalEditor::zoomChosen()
{
    const auto percent = zoomBox.getSelectedId();
    if (percent <= 0)
        return;
    pe::uiSettings().setValue (zoomSetting, percent);
    pe::uiSettings().saveIfNeeded();
    setZoom (percent / 100.0);
}

void PedalEditor::paint (juce::Graphics& g)
{
    g.fillAll (pe::Palette::background);
}

void PedalEditor::paintCanvas (juce::Graphics& g)
{
    const auto width = canvas.getWidth();
    auto bar = canvas.getLocalBounds().removeFromTop (topBarHeight);
    g.setGradientFill (juce::ColourGradient (pe::Palette::topBar.brighter (0.06f), 0.0f, 0.0f,
                                             pe::Palette::topBar.darker (0.15f), 0.0f, (float) bar.getBottom(), false));
    g.fillRect (bar);
    g.setColour (pe::Palette::topBarEdge);
    g.drawHorizontalLine (bar.getBottom() - 1, 0.0f, (float) width);

    // Title (kept clear of the controls in a narrow window)
    const auto titleWidth = presetBox.getX() - 34;
    g.setColour (pe::Palette::text);
    g.setFont (juce::Font (juce::FontOptions (20.0f, juce::Font::bold)));
    g.drawFittedText ("PEDAL EMULATOR", 20, 14, juce::jmin (260, titleWidth), 26, juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (pe::Palette::dimText);
    g.setFont (juce::Font (juce::FontOptions (12.0f)));
    g.drawFittedText ("Drag pedals to reorder. Signal flows left to right.", 20, 41, juce::jmin (320, titleWidth), 30, juce::Justification::topLeft, 2, 1.0f);

    // Knob captions
    g.setColour (pe::Palette::text);
    g.setFont (juce::Font (juce::FontOptions (11.0f, juce::Font::bold)));
    for (auto* knob : { &preGainKnob, &masterKnob })
        g.drawText (knob == &preGainKnob ? "PRE-GAIN" : "MASTER", knob->getX() - 20, 4, knob->getWidth() + 40, 14,
                    juce::Justification::centred);

    g.setColour (accent.withAlpha (0.9f));
    g.fillRect (0, topBarHeight - 2, width, 2);
}

void PedalEditor::resized()
{
    if (! zooming) // dragged by the corner: keep that size through later zoom changes
        windowAt100 = { juce::roundToInt (getWidth() / zoom), juce::roundToInt (getHeight() / zoom) };
    layoutCanvas();
}

void PedalEditor::layoutCanvas()
{
    canvas.setTransform (juce::AffineTransform::scale ((float) zoom));
    canvas.setBounds (0, 0, (int) std::ceil (getWidth() / zoom), (int) std::ceil (getHeight() / zoom));

    auto bounds = canvas.getLocalBounds();
    auto bar = bounds.removeFromTop (topBarHeight).withTrimmedRight (6);

    // in the order the signal takes: into the board, and out of it
    outputMeter.setBounds (bar.removeFromRight (28).withTrimmedTop (5).withTrimmedBottom (7));
    masterKnob.setBounds (bar.removeFromRight (80).withTrimmedTop (16).withTrimmedBottom (4));
    preGainKnob.setBounds (bar.removeFromRight (80).withTrimmedTop (16).withTrimmedBottom (4));
    inputMeter.setBounds (bar.removeFromRight (72).withTrimmedTop (5).withTrimmedBottom (7));
    bar.removeFromRight (10);

    // two rows of controls: presets, then the view
    const auto controlsWidth = juce::jlimit (300, 392, bar.getWidth() - 250); // leaving room for the title
    auto controls = bar.removeFromRight (controlsWidth).withSizeKeepingCentre (controlsWidth, 62);
    auto row = controls.removeFromTop (28);
    deleteButton.setBounds (row.removeFromRight (60));
    row.removeFromRight (6);
    saveButton.setBounds (row.removeFromRight (54));
    row.removeFromRight (6);
    presetBox.setBounds (row);

    controls.removeFromTop (6);
    row = controls.removeFromTop (28);
    undoButton.setBounds (row.removeFromLeft (32));
    row.removeFromLeft (4);
    redoButton.setBounds (row.removeFromLeft (32));
    row.removeFromLeft (12);
    fitButton.setBounds (row.removeFromLeft (44));
    row.removeFromLeft (6);
    zoomBox.setBounds (row.removeFromLeft (74));
    row.removeFromLeft (12);
    browseButton.setBounds (row);

    if (isBrowserOpen())
        browser->setBounds (bounds.removeFromRight (pe::PedalBrowser::width));
    viewport.setBounds (bounds);
    updateBoardSize();
}

void PedalEditor::updateBoardSize()
{
    const auto needW = board.getRequiredWidth(), needH = board.getRequiredHeight();
    auto width = 0, height = 0;
    auto scale = 1.0;
    if (fitBoard)
    {
        // smaller until it all shows, but never larger than life
        scale = juce::jmin (1.0, viewport.getWidth() / (double) needW, viewport.getHeight() / (double) needH);
        width = juce::jmax (needW, (int) (viewport.getWidth() / scale));
        height = juce::jmax (needH, (int) (viewport.getHeight() / scale));
    }
    else
    {
        // fill the window; scroll sideways for a long board, and up and down when a pedal is taller than the window
        const auto bar = viewport.getScrollBarThickness();
        const bool tall = needH > viewport.getHeight() - (needW > viewport.getWidth() ? bar : 0);
        const bool wide = needW > viewport.getWidth() - (tall ? bar : 0);
        width = juce::jmax (viewport.getWidth() - (tall ? bar : 0), needW);
        height = juce::jmax (viewport.getHeight() - (wide ? bar : 0), needH);
    }
    viewport.setScrollBarsShown (! fitBoard, ! fitBoard);
    board.setTransform (juce::AffineTransform::scale ((float) scale));
    board.setBounds (0, 0, width, height);
    boardHolder.setSize ((int) (width * scale), (int) (height * scale));
}

void PedalEditor::setFitBoard (bool shouldFit)
{
    fitBoard = shouldFit;
    fitButton.setToggleState (fitBoard, juce::dontSendNotification);
    updateBoardSize();
}

void PedalEditor::reveal (int index)
{
    if (fitBoard || ! juce::isPositiveAndBelow (index, board.getItems().size()))
        return;
    const auto item = board.getItems()[index]->getBounds();
    viewport.setViewPosition (item.getCentreX() - viewport.getMaximumVisibleWidth() / 2, viewport.getViewPositionY());
}

//==============================================================================
// The browser

void PedalEditor::makeBrowser()
{
    browser = std::make_unique<pe::PedalBrowser>();
    browser->onPick = [this] (int type) { pickPedal (type); };
    browser->onDrag = [this] (int type, const juce::MouseEvent& e) { dragPedal (type, e, false); };
    browser->onDragEnd = [this] (int type, const juce::MouseEvent& e) { dragPedal (type, e, true); };
    browser->onSwapCancelled = [this] { endSwap(); };
    browser->onClose = [this]
    {
        setBrowserOpen (false);
        pe::uiSettings().setValue (browserSetting, false);
        pe::uiSettings().saveIfNeeded();
    };
    browser->setSplitterAvailable (! pedalProcessor.isSplit());
    canvas.addChildComponent (*browser);
    dragPicture.toFront (false);
}

void PedalEditor::setBrowserOpen (bool open)
{
    if (open && browser == nullptr)
        makeBrowser();
    if (browser == nullptr)
        return;
    if (! open)
        endSwap();
    browser->setVisible (open);
    browseButton.setToggleState (open, juce::dontSendNotification);
    layoutCanvas();
}

void PedalEditor::startSwap (int index)
{
    const auto row = pedalProcessor.getRow();
    if (! juce::isPositiveAndBelow (index, (int) row.items.size()) || ! BoardRow::isPedal (row.items[(size_t) index]))
        return;
    setBrowserOpen (true);
    endSwap();
    swapIndex = index;
    browser->setSwapping (pe::getPedalTypes()[(size_t) pedalProcessor.getSlotType (row.items[(size_t) index])].info.name);
    board.showSwapTarget (index);
    reveal (index);
}

void PedalEditor::startInsert (int index)
{
    setBrowserOpen (true);
    endSwap();
    insertIndex = index;
    browser->setChoosing ("Click a pedal to put it in the loop");
    board.showDrop ({ index, false });
}

void PedalEditor::endSwap()
{
    swapIndex = insertIndex = -1;
    board.showSwapTarget (-1);
    board.showDrop ({});
    if (browser != nullptr)
        browser->setSwapping ({});
}

void PedalEditor::pickPedal (int typeIndex)
{
    const auto why = typeIndex == pe::splitterEntry ? juce::String()
                   : pedalProcessor.whyNoRoom (typeIndex, swapIndex >= 0 ? pedalProcessor.getRow().items[(size_t) swapIndex] : -1);
    if (swapIndex >= 0)
    {
        const auto index = swapIndex;
        endSwap();
        if (pedalProcessor.replacePedalAt (index, typeIndex))
            revealIndex = index;
        else if (why.isNotEmpty())
            browser->showNote (why);
        return;
    }
    if (typeIndex == pe::splitterEntry)
    {
        if (pedalProcessor.addSplitter (0)) // the whole board on path A, with B left clean beside it
            revealIndex = 0;
        return;
    }
    // where it was asked for; one with a loop goes in front of the whole board, which is how it's meant to be used;
    // any other at the end
    const auto asked = insertIndex;
    const auto index = asked >= 0 ? asked : pe::getPedalTypes()[(size_t) typeIndex].info.hasLoop ? 0 : pedalProcessor.getRow().endOfBoard();
    if (asked >= 0)
        endSwap();
    if (pedalProcessor.addPedal (typeIndex, index))
        revealIndex = index;
    else
        browser->showNote (why);
}

void PedalEditor::dragPedal (int typeIndex, const juce::MouseEvent& e, bool letGo)
{
    const auto onCanvas = e.getEventRelativeTo (&canvas).getPosition();
    const auto onBoard = e.getEventRelativeTo (&board).getPosition();
    const bool overBoard = viewport.getBounds().contains (onCanvas);
    if (letGo)
    {
        dragPicture.setVisible (false);
        overBoardSince = 0;
        const auto drop = overBoard ? board.findDrop (typeIndex, onBoard) : pe::BoardComponent::Drop();
        if (board.dropPedal (typeIndex, drop))
            endSwap();
        else if (overBoard && typeIndex != pe::splitterEntry)
            if (const auto why = pedalProcessor.whyNoRoom (typeIndex); why.isNotEmpty())
                browser->showNote (why);
        return;
    }

    if (! dragPicture.isVisible())
    {
        juce::SharedResourcePointer<pe::PedalPictures> pictures;
        dragPicture.image = pictures->draw (typeIndex);
        dragPicture.setSize (dragPicture.image.getWidth() / 2, dragPicture.image.getHeight() / 2);
        dragPicture.setVisible (true);
    }
    dragPicture.setCentrePosition (onCanvas);

    // Scrolls when held near an edge for a moment, but not just for coming in from the side
    const auto now = juce::Time::getMillisecondCounter();
    overBoardSince = overBoard ? (overBoardSince == 0 ? now : overBoardSince) : 0;
    if (overBoard && now - overBoardSince > 400)
        board.scrollNear (onBoard);
    board.showDrop (overBoard ? board.findDrop (typeIndex, onBoard) : pe::BoardComponent::Drop { insertIndex, false });
}

void PedalEditor::DragPicture::paint (juce::Graphics& g)
{
    g.setOpacity (0.85f);
    g.drawImage (image, getLocalBounds().toFloat(), juce::RectanglePlacement::centred);
}

void PedalEditor::ArrowButton::paintButton (juce::Graphics& g, bool isMouseOver, bool isButtonDown)
{
    getLookAndFeel().drawButtonBackground (g, *this, findColour (juce::TextButton::buttonColourId), isMouseOver && isEnabled(), isButtonDown);
    juce::Path p;
    p.addCentredArc (0.0f, 1.5f, 5.5f, 5.5f, 0.0f, juce::degreesToRadians (-80.0f), juce::degreesToRadians (125.0f), true);
    juce::Path arrow;
    juce::PathStrokeType (1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded).createStrokedPath (arrow, p);
    arrow.addTriangle (-9.6f, 0.0f, -1.6f, 0.6f, -5.0f, 6.2f);
    g.setColour (pe::Palette::text.withAlpha (isEnabled() ? 1.0f : 0.3f));
    g.fillPath (arrow, juce::AffineTransform::scale (forward ? -1.0f : 1.0f, 1.0f).translated ((float) getWidth() * 0.5f, (float) getHeight() * 0.5f - 0.5f));
}

void PedalEditor::refreshUndoButtons()
{
    const auto describe = [] (ArrowButton& button, bool enabled, const juce::String& name, const juce::String& nothing)
    {
        button.setEnabled (enabled);
        button.setTooltip (enabled ? button.getName() + ": " + name : nothing);
    };
    shownUndoName = pedalProcessor.getUndoName();
    shownRedoName = pedalProcessor.getRedoName();
    describe (undoButton, pedalProcessor.canUndo(), shownUndoName, "Undo: nothing to undo. This covers pedals added, removed, swapped or moved, and presets; Logic's own Undo covers the knobs.");
    describe (redoButton, pedalProcessor.canRedo(), shownRedoName, "Redo: nothing to redo");
}

void PedalEditor::timerCallback()
{
    const auto version = pedalProcessor.getChainVersion();
    if (version != lastChainVersion)
    {
        lastChainVersion = version;
        endSwap(); // the pedal it was for may be gone
        board.rebuild();
        updateBoardSize();
        if (browser != nullptr)
            browser->setSplitterAvailable (! pedalProcessor.isSplit());
        refreshUndoButtons();
        reveal (std::exchange (revealIndex, -1));
    }
    else if (pedalProcessor.getUndoName() != shownUndoName || pedalProcessor.getRedoName() != shownRedoName)
        refreshUndoButtons();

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

    auto* window = new juce::AlertWindow ("Delete Preset", pe::localWords ("Move \"" + name + "\" to the Trash?"),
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
