// The board on screen: the browser, dropping and swapping pedals, fitting the window, undo buttons, meters.
// (Included by EngineTests.cpp.)

namespace boardui
{
namespace
{
using juce::String;
using boardtests::typeOf;
using boardtests::rowString;

template <typename T>
void collect (juce::Component& c, std::vector<T*>& found)
{
    for (auto* child : c.getChildren())
    {
        if (auto* t = dynamic_cast<T*> (child))
            found.push_back (t);
        collect (*child, found);
    }
}

juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> p, juce::Point<float> down, int clicks = 1, juce::ModifierKeys mods = juce::ModifierKeys::leftButtonModifier)
{
    const auto now = juce::Time::getCurrentTime();
    return { juce::Desktop::getInstance().getMainMouseSource(), p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, now, down, now, clicks, p != down };
}

void searching()
{
    std::cout << "Browser: search and favourites\n";
    pe::PedalBrowser b;
    b.setSize (pe::PedalBrowser::width, 500);
    const auto all = (int) pe::getPedalTypes().size() + 1; // and the Splitter
    check ((int) b.getListed().size() == all, "it lists all " + String (all) + ", the Splitter among them");
    const auto first = [&] (const char* text) { b.setSearch (text); const auto l = b.getListed(); return l.empty() || l[0] < 0 ? String (l.empty() ? "nothing" : "splitter") : pe::getPedalTypes()[(size_t) l[0]].info.id; };
    check (first ("klon") == "kloncentaur", "\"klon\" finds " + first ("klon"));
    check (first ("hm2") == "bosshm2" && first ("HM-2") == "bosshm2", "\"hm2\" and \"HM-2\" both find the HM-2");
    check (first ("dl 4") == "line6dl4", "\"dl 4\" finds the DL4");
    check (first ("deco") == "twindeck", "\"deco\" finds the Twin Deck by its note");
    first ("boss delay");
    const auto delays = b.getListed();
    check (delays.size() == 4 && std::all_of (delays.begin(), delays.end(), [] (int t) { return pe::getPedalTypes()[(size_t) t].info.maker == "Boss"; }),
           "\"boss delay\" finds Boss's four (DM-2, DD-8, TE-2, and the PS-2, which is one too)");
    check (first ("parallel") == "splitter", "\"parallel\" finds the Splitter");
    check (first ("xyzzy") == "nothing", "nonsense finds nothing");
    b.setSearch ({});

    const auto klon = typeOf ("kloncentaur");
    check (! pe::PedalBrowser::isFavourite (klon), "no favourites to begin with");
    b.setFavourite (klon, true);
    b.setFavourite (typeOf ("bossce2"), true);
    check ((int) b.getListed().size() == all + 2 && b.getListed()[0] == typeOf ("bossce2") && b.getListed()[1] == klon, "favourites are listed first as well, by name");
    b.setFavourite (klon, false);
    check (! pe::PedalBrowser::isFavourite (klon) && pe::PedalBrowser::isFavourite (typeOf ("bossce2")), "and can be taken off again");
    b.setFavourite (typeOf ("bossce2"), false);

    // every pedal has a picture, quickly
    juce::SharedResourcePointer<pe::PedalPictures> pictures;
    juce::StringArray blank;
    const auto start = juce::Time::getMillisecondCounterHiRes();
    double slowest = 0.0;
    for (int t = pe::splitterEntry; t < (int) pe::getPedalTypes().size(); ++t)
    {
        if (t == -1) continue;
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        const auto& image = pictures->draw (t);
        slowest = juce::jmax (slowest, juce::Time::getMillisecondCounterHiRes() - t0);
        int solid = 0;
        for (int y = 0; y < image.getHeight(); y += 8)
            for (int x = 0; x < image.getWidth(); x += 8)
                solid += image.getPixelAt (x, y).getAlpha() > 200 ? 1 : 0;
        if (image.getWidth() < 40 || image.getHeight() < 40 || solid < 100)
            blank.add (t < 0 ? String ("splitter") : pe::getPedalTypes()[(size_t) t].info.id);
    }
   #if JUCE_MAC // Windows shrinks the artwork a little differently, and the picture was made on a Mac
    {
        const auto autopilot = typeOf ("autopilot");
        const auto& stored = pictures->draw (autopilot);
        const auto now = pictures->drawFromPanel (autopilot);
        double off = 0.0;
        if (stored.getBounds() == now.getBounds())
            for (int y = 0; y < now.getHeight(); ++y)
                for (int x = 0; x < now.getWidth(); ++x)
                {
                    const auto a = stored.getPixelAt (x, y), b = now.getPixelAt (x, y);
                    off += std::abs (a.getRed() - b.getRed()) + std::abs (a.getGreen() - b.getGreen()) + std::abs (a.getBlue() - b.getBlue());
                }
        off /= 3.0 * juce::jmax (1, now.getWidth() * now.getHeight());
        check (stored.getBounds() == now.getBounds() && off < 4.0, "the Autopilot's ready-made picture still looks like its panel (" + String (off, 2) + " of 255 off; if not, remake it with --autopilot-picture)");
    }
   #endif
    check (blank.isEmpty(), "every pedal has its picture " + blank.joinIntoString (", ") + " (all drawn in " + String (juce::Time::getMillisecondCounterHiRes() - start, 0) + " ms, slowest " + String (slowest, 0) + ")");
}

void dropping()
{
    std::cout << "Browser: dropping pedals on the board\n";
    PedalProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    p.addPedal (typeOf ("cleanboost"));
    p.addPedal (typeOf ("kloncentaur"));
    p.addPedal (typeOf ("bossce2"));
    PedalEditor ed (p);
    ed.setZoom (1.0);
    ed.setSize (1200, 620);
    ed.setBrowserOpen (true);
    auto& board = ed.getBoard();
    const auto bounds = [&] (int i) { return board.getItems()[i]->getBounds(); };
    const auto ocd = typeOf ("fulltoneocd");
    using Drop = pe::BoardComponent::Drop;

    check (board.findDrop (ocd, bounds (1).getCentre()) == Drop { 1, true }, "over the middle of a pedal: swap it");
    check (board.findDrop (ocd, { bounds (1).getX() + 10, 200 }) == Drop { 1, false }, "near its left edge: in front of it");
    check (board.findDrop (ocd, { bounds (1).getRight() - 10, 200 }) == Drop { 2, false }, "near its right edge: behind it");
    check (board.findDrop (ocd, { bounds (2).getRight() + 80, 200 }) == Drop { 3, false }, "past the last one: at the end");
    check (board.findDrop (ocd, { -5, 200 }).index < 0, "off the board: nowhere");
    check (board.findDrop (pe::splitterEntry, bounds (1).getCentre().translated (-20, 0)) == Drop { 1, false }, "the Splitter never swaps, it goes in front");

    // the real thing: hold a picture, drag it over the Centaur, let go
    std::vector<juce::Viewport*> views;
    collect (*ed.getBrowser(), views);
    const auto list = std::find_if (views.begin(), views.end(), [&] (auto* v) { return v->getParentComponent() == ed.getBrowser(); }); // (the search box has one inside too)
    auto* grid = (*list)->getViewedComponent();
    ed.getBrowser()->setSearch ("ocd");
    const juce::Point<float> from (80.0f, 80.0f);
    const auto over = grid->getLocalPoint (&board, bounds (1).getCentre().toFloat());
    grid->mouseMove (mouseAt (*grid, from, from));
    grid->mouseDown (mouseAt (*grid, from, from));
    grid->mouseDrag (mouseAt (*grid, over, from));
    grid->mouseUp (mouseAt (*grid, over, from));
    check (rowString (p) == "cleanboost fulltoneocd bossce2" && p.getUndoName() == "Swap Centaur for OCD", "dragged onto the Centaur: " + rowString (p) + " (\"" + p.getUndoName() + "\")");
    ed.refreshNow();
    const auto between = grid->getLocalPoint (&board, juce::Point<float> ((float) bounds (1).getX() - 11.0f, 250.0f));
    grid->mouseDown (mouseAt (*grid, from, from));
    grid->mouseDrag (mouseAt (*grid, between, from));
    grid->mouseUp (mouseAt (*grid, between, from));
    check (rowString (p) == "cleanboost fulltoneocd fulltoneocd bossce2", "dragged between two pedals: " + rowString (p));
    grid->mouseDown (mouseAt (*grid, from, from));
    grid->mouseDrag (mouseAt (*grid, from.translated (0, 60), from));
    grid->mouseUp (mouseAt (*grid, from.translated (0, 60), from));
    check (p.getChain().size() == 4, "let go over the browser: nothing happens");
    grid->mouseDoubleClick (mouseAt (*grid, from, from, 2));
    check (p.getChain().size() == 5 && p.getSlotType (p.getChain().back()) == ocd, "double-clicked: added at the end");
    ed.refreshNow();

    // choosing a replacement with a click
    ed.getBrowser()->setSearch ("bonsai");
    ed.startSwap (0);
    check (ed.getBrowser()->isSwapping(), "swapping from a pedal's menu asks for a replacement");
    grid->mouseDown (mouseAt (*grid, from, from));
    grid->mouseUp (mouseAt (*grid, from, from));
    check (rowString (p).startsWith ("jhsbonsai ") && ! ed.getBrowser()->isSwapping(), "one click makes the swap: " + rowString (p));
    ed.refreshNow();

    while (p.addPedal (typeOf ("cleanboost"))) {}
    ed.refreshNow();
    check (board.findDrop (ocd, { bounds (1).getX() - 11, 200 }).index < 0 && board.findDrop (ocd, { bounds (1).getX() + 6, 200 }).replaces, "a full board only takes swaps");
}

void arranging()
{
    std::cout << "Board: dragging, paths and undo buttons\n";
    PedalProcessor p;
    p.addPedal (typeOf ("cleanboost"));
    p.addPedal (typeOf ("testdrive"));
    p.addPedal (typeOf ("bossce2"));
    PedalEditor ed (p);
    ed.setZoom (1.0);
    ed.setSize (1200, 620);
    auto& board = ed.getBoard();
    const auto dragTo = [&] (int index, float byX)
    {
        auto& item = *board.getItems()[index];
        const juce::Point<float> from (12.0f, (float) item.getHeight() - 14.0f);
        item.mouseDown (mouseAt (item, from, from));
        item.mouseDrag (mouseAt (item, from.translated (byX, 0), from));
        juce::Desktop::getInstance().getAnimator().cancelAllAnimations (true);
        item.mouseUp (mouseAt (item, from, from));
        ed.refreshNow();
    };
    dragTo (0, 420.0f);
    check (rowString (p) != "cleanboost testdrive bossce2", "dragging the first pedal to the right moves it: " + rowString (p));
    p.undo();
    ed.refreshNow();
    check (rowString (p) == "cleanboost testdrive bossce2", "and undo takes it back");

    p.addSplitter (1);
    ed.refreshNow();
    std::vector<pe::PathTag*> tags;
    collect (board, tags);
    check (tags.size() == 2 && ! tags[0]->isOnB(), "each pedal between the Splitter and the Mixer has a path tag");
    const auto tall = board.getRequiredHeight();
    tags[0]->onClick();
    ed.refreshNow();
    tags.clear();
    collect (board, tags);
    check (rowString (p) == "cleanboost [ testdrive* bossce2 ]" && tags[0]->isOnB() && tags[0]->getY() > tags[1]->getY(), "a click on it moves the pedal to path B: " + rowString (p));
    check (board.getItems()[0]->getY() >= 40, "the paths have room above the pedals (" + String (tall) + " px in all)");
    dragTo (1, 5000.0f);
    check (p.getRow().isSplit() && p.getRow().find (BoardRow::splitter) < p.getRow().find (BoardRow::mixer), "the Splitter can't be dragged past the Mixer: " + rowString (p));

    std::vector<juce::Button*> buttons;
    collect (ed, buttons);
    juce::Button *undo = nullptr, *redo = nullptr;
    for (auto* b : buttons)
        if (b->getName() == "Undo") undo = b; else if (b->getName() == "Redo") redo = b;
    check (undo != nullptr && undo->isEnabled() && undo->getTooltip() == "Undo: Move Splitter" && ! redo->isEnabled(), "the Undo button says what it will undo: \"" + undo->getTooltip() + "\"");
    while (undo->isEnabled()) { undo->onClick(); ed.refreshNow(); }
    check (p.getRow().items.empty() && redo->isEnabled(), "undone to the empty board, and Redo is lit");
}

void fitting()
{
    std::cout << "Fit\n";
    PedalProcessor p;
    for (const char* id : { "line6dl4", "bosshm2", "afterglow", "kloncentaur", "jhsmuffuletta", "drumrunner", "bossce2", "autopilot" })
        p.addPedal (typeOf (id));
    PedalEditor ed (p);
    ed.setZoom (1.0);
    ed.setSize (1040, 520);
    auto& board = ed.getBoard();
    const auto onScreen = [&] (int i) { return ed.getLocalArea (board.getItems()[i], board.getItems()[i]->getLocalBounds()); };
    check (onScreen (7).getX() > ed.getWidth(), "eight pedals run off the window (the last one starts at " + String (onScreen (7).getX()) + " of " + String (ed.getWidth()) + " px)");
    ed.setFitBoard (true);
    bool all = true;
    for (int i = 0; i < 8; ++i)
        all = all && ed.getLocalBounds().contains (onScreen (i)) && onScreen (i).getY() >= 84;
    check (all, "Fit shows all eight");
    ed.setBrowserOpen (true);
    all = true;
    for (int i = 0; i < 8; ++i)
        all = all && onScreen (i).getRight() <= ed.getWidth() - pe::PedalBrowser::width;
    check (all, "and still does beside the browser");
    ed.setBrowserOpen (false);
    p.addSplitter (0);
    ed.refreshNow();
    all = true;
    for (int i = 0; i < 10; ++i)
        all = all && ed.getLocalBounds().contains (onScreen (i));
    check (all, "and with the Splitter and Mixer");
    board.onZoomIn (4);
    check (! ed.isFitting() && ed.getLocalBounds().contains (onScreen (4).getCentre()) && onScreen (4).getWidth() == board.getItems()[4]->getWidth(), "double-clicking a pedal goes in to full size, with that pedal in view");

    PedalProcessor small;
    small.addPedal (typeOf ("cleanboost"));
    PedalEditor ed2 (small);
    ed2.setZoom (1.0);
    ed2.setSize (1040, 520);
    ed2.setFitBoard (true);
    auto* one = ed2.getBoard().getItems()[0];
    check (ed2.getLocalArea (one, one->getLocalBounds()).getWidth() == one->getWidth(), "a board that already fits stays life-size");
}

void metering()
{
    std::cout << "Level meters\n";
    float level = 0.0f;
    pe::LevelMeter m ([&] { return std::exchange (level, 0.0f); }, true);
    m.setSize (72, 72);
    level = 0.5f;
    m.advance (0.033f);
    check (std::abs (m.getShownDb() + 6.0f) < 0.1f, "jumps to the level (" + String (m.getShownDb(), 1) + " dB)");
    for (int i = 0; i < 30; ++i)
        m.advance (1.0f / 30.0f);
    check (m.getShownDb() < -30.0f && m.getShownDb() > -34.0f, "falls 26 dB a second (" + String (m.getShownDb(), 1) + " dB)");
    level = 1.2f;
    m.advance (0.033f);
    check (m.getTooltip().contains ("1.6 dB"), "its tooltip gives the loudest peak");
    m.mouseDown (mouseAt (m, {}, {}));
    check (m.getTooltip().contains ("nothing yet"), "and a click resets it");
}
} // namespace
} // namespace boardui

static void boardUiTests()
{
    using namespace boardui;
    searching();
    dropping();
    arranging();
    fitting();
    metering();
}
