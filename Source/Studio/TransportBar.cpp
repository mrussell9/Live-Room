#include "TransportBar.h"

namespace studio
{
namespace
{
String tempoString (double bpm)
{
    return std::abs (bpm - std::round (bpm)) < 0.05 ? String (roundToInt (bpm)) : String (bpm, 1);
}

String timeString (double seconds)
{
    seconds = jmax (0.0, seconds);
    const auto whole = (int64) seconds;
    const auto tenths = (int) ((seconds - (double) whole) * 10.0);
    const auto minutes = whole / 60;
    const auto tail = String (whole % 60).paddedLeft ('0', 2) + "." + String (tenths);

    if (minutes >= 60)
        return String (minutes / 60) + ":" + String (minutes % 60).paddedLeft ('0', 2) + ":" + tail;

    return String (minutes) + ":" + tail;
}
}

//==============================================================================
PositionDisplay::PositionDisplay (Arrange& arrange)  : a (arrange)
{
    setWantsKeyboardFocus (false);
}

void PositionDisplay::resized()
{
    auto area = getLocalBounds();
    barCell = area.removeFromLeft (88);
    timeCell = area.removeFromLeft (96);
    tempoCell = area.removeFromLeft (90);
    signatureCell = area;
}

void PositionDisplay::paint (Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (ui::well);
    g.fillRoundedRectangle (area, ui::corner);

    const auto cell = [&] (Rectangle<int> r, const String& caption, const String& value, Font font, Colour colour, const String& unit = {})
    {
        if (! g.getClipBounds().intersects (r))
            return;

        look::drawCaption (g, caption, { r.getX() + 11, 5, r.getWidth() - 12, 10 });
        g.setColour (colour);
        g.setFont (font);
        const auto valueArea = Rectangle<int> (r.getX() + 11, 15, r.getWidth() - 14, 19);
        g.drawText (value, valueArea, Justification::centredLeft, false);

        if (unit.isNotEmpty())
        {
            const auto used = roundToInt (GlyphArrangement::getStringWidth (font, value));
            g.setColour (ui::dimText);
            g.setFont (ui::small());
            g.drawText (unit, valueArea.withTrimmedLeft (used + 4).translated (0, 1), Justification::centredLeft, false);
        }
    };

    const auto big = ui::font (17.0f, ui::Weight::bold);
    const auto value = ui::font (15.0f, ui::Weight::medium);
    cell (barCell, state == 3 ? "Count-in" : "Bar", barText, big, state == 2 ? Colour (0xffee857d) : ui::text);
    cell (timeCell, "Time", timeText, value, ui::text.withAlpha (0.9f));
    cell (tempoCell, "Tempo", tempoText, value, ui::text.withAlpha (0.9f), "bpm");
    cell (signatureCell, "Meter", signatureText, value, ui::text.withAlpha (0.9f));

    g.setColour (ui::line.withAlpha (0.7f));

    for (const auto x : { timeCell.getX(), tempoCell.getX(), signatureCell.getX() })
        g.fillRect (x, 8, 1, getHeight() - 16);

    // the outline says what the transport is doing, as the Transport button on the Stage does
    g.setColour (state >= 2 ? ui::red : state == 1 ? ui::green.withAlpha (0.8f) : ui::line);
    g.drawRoundedRectangle (area, ui::corner, 1.0f);
}

void PositionDisplay::tick (int64 position)
{
    const auto newState = a.daw.isCountingIn() ? 3 : a.daw.isRecording() ? 2 : a.daw.isPlaying() ? 1 : 0;
    const auto bar = a.project.barsBeats (position);
    const auto time = timeString ((double) position / a.rate());
    const auto tempo = tempoString (draggingTempo && pendingTempo > 0.0 ? pendingTempo : a.project.bpm());
    const auto signature = String (a.project.beatsPerBar()) + "/4";

    if (newState != state)
    {
        state = newState;
        repaint();
    }

    if (bar != barText)               { barText = bar;               repaint (barCell.reduced (2)); }
    if (time != timeText)             { timeText = time;             repaint (timeCell.reduced (2)); }
    if (tempo != tempoText)           { tempoText = tempo;           repaint (tempoCell.reduced (2)); }
    if (signature != signatureText)   { signatureText = signature;   repaint (signatureCell.reduced (2)); }
}

void PositionDisplay::mouseMove (const MouseEvent& e)
{
    setMouseCursor (tempoCell.contains (e.getPosition()) ? MouseCursor::UpDownResizeCursor
                    : signatureCell.contains (e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
    setTooltip (tempoCell.contains (e.getPosition()) ? "Tempo: drag up or down, or double-click to type it"
                : signatureCell.contains (e.getPosition()) ? "Beats in a bar" : "Where the playhead is, in bars and beats and in minutes and seconds");
}

void PositionDisplay::mouseDown (const MouseEvent& e)
{
    if (tempoCell.contains (e.getPosition()))
    {
        draggingTempo = true;
        tempoAtDown = a.project.bpm();
        pendingTempo = 0.0;
    }
    else if (signatureCell.contains (e.getPosition()))
    {
        PopupMenu menu;
        menu.addSectionHeader ("Beats in a bar");

        for (const auto beats : { 2, 3, 4, 5, 6, 7, 9, 12 })
            menu.addItem (beats, String (beats) + "/4", true, beats == a.project.beatsPerBar());

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (signatureCell)), [this] (int beats)
        {
            if (beats > 0)
            {
                a.project.beginEdit ("Time signature");
                a.project.setTempo (a.project.bpm(), beats);
            }
        });
    }
}

void PositionDisplay::mouseDrag (const MouseEvent& e)
{
    if (! draggingTempo || std::abs (e.getDistanceFromDragStartY()) < 3)
        return;

    // a beat a minute for every three pixels; shift for tenths
    const auto step = e.mods.isShiftDown() ? 0.1 : 1.0;
    const auto bpm = jlimit (30.0, 300.0, std::round ((tempoAtDown - (double) e.getDistanceFromDragStartY() / 3.0 * step) / step) * step);

    pendingTempo = bpm;   // shown while dragging; made the project's tempo when the mouse is let go
}

void PositionDisplay::mouseUp (const MouseEvent&)
{
    if (std::exchange (draggingTempo, false) && pendingTempo > 0.0)
        a.requestTempo (pendingTempo);

    pendingTempo = 0.0;
}

void PositionDisplay::mouseDoubleClick (const MouseEvent& e)
{
    if (tempoCell.contains (e.getPosition()))
        typeTempo();
}

void PositionDisplay::typeTempo()
{
    tempoBox = std::make_unique<TextEditor>();
    addAndMakeVisible (*tempoBox);
    tempoBox->setFont (ui::font (15.0f, ui::Weight::medium));
    tempoBox->setInputRestrictions (6, "0123456789.");
    tempoBox->setText (tempoString (a.project.bpm()), false);
    tempoBox->setBounds (tempoCell.reduced (6, 7));
    tempoBox->selectAll();
    tempoBox->grabKeyboardFocus();

    const auto done = [this] (bool keep)
    {
        if (tempoBox == nullptr)
            return;

        const auto box = std::move (tempoBox);
        const auto bpm = box->getText().getDoubleValue();

        if (keep && bpm >= 30.0 && bpm <= 300.0)
            a.requestTempo (bpm);

        if (a.wantFocus != nullptr)
            a.wantFocus();
    };

    tempoBox->onReturnKey = [done] { done (true); };
    tempoBox->onEscapeKey = [done] { done (false); };
    tempoBox->onFocusLost = [done] { done (true); };
}

//==============================================================================
TransportBar::TransportBar (Arrange& arrange)  : a (arrange), display (arrange)
{
    for (auto* b : { &projectButton, &startButton, &playButton, &recordButton, &loopButton, &punchButton, &clickButton, &countInButton,
                     &snapButton, &gridButton, &splitButton, &followButton, &exportButton })
        addAndMakeVisible (b);

    addAndMakeVisible (display);

    projectButton.outlined = true;
    projectButton.heading = true;
    projectButton.chevron = true;
    projectButton.setTooltip ("This project: new, open, rename, show its files");
    projectButton.onClick = [this] { if (onProjectMenu != nullptr) onProjectMenu(); };

    playButton.lit = ui::green;
    playButton.litText = Colour (0xff0d1a11);
    playButton.iconSize = 18.0f;
    recordButton.lit = ui::red;
    recordButton.litText = Colours::white;
    recordButton.tint = ui::red.brighter (0.15f);
    recordButton.iconSize = 18.0f;
    punchButton.lit = ui::red;
    punchButton.litText = Colours::white;

    for (auto* b : { &countInButton, &gridButton })
    {
        b->outlined = true;
        b->chevron = true;
    }

    for (auto* b : { &clickButton, &snapButton, &followButton })
        b->quiet = true;

    exportButton.outlined = true;
    exportButton.label = "Export";

    startButton.onClick = [this] { a.daw.locate (0); a.reveal (0); };
    playButton.onClick = [this] { togglePlay(); };
    recordButton.onClick = [this] { toggleRecord(); };
    loopButton.onClick = [this] { toggleLoop(); };
    punchButton.onClick = [this] { togglePunch(); };
    clickButton.onClick = [this] { toggleClick(); };
    countInButton.onClick = [this] { showCountInMenu(); };
    gridButton.onClick = [this] { showGridMenu(); };
    exportButton.onClick = [this] { if (onExport != nullptr) onExport(); };

    const auto flip = [this] (bool& what)
    {
        what = ! what;
        refresh();

        if (a.onChange != nullptr)
            a.onChange (Arrange::view);
    };

    snapButton.onClick = [this, flip] { flip (a.snapOn); };
    splitButton.onClick = [this, flip] { flip (a.splitTool); };
    followButton.onClick = [this, flip] { flip (a.follow); };

    refresh();
}

void TransportBar::togglePlay()
{
    if (a.daw.isRecording() || a.daw.isPlaying())
        a.daw.stop();
    else
        a.daw.play();
}

void TransportBar::toggleRecord()
{
    if (a.daw.isRecording())
    {
        a.daw.stop();
    }
    else
    {
        a.daw.clearMessage();   // (a fresh try: what the last one complained of no longer stands unless it says so again)
        a.daw.record();
    }
}

void TransportBar::toggleLoop()
{
    auto loop = a.loopShown();

    if (loop.second <= loop.first)
    {
        // no range yet: the selection, or four bars from the bar the playhead is in
        loop = a.selectedRange();

        if (loop.second <= loop.first)
        {
            const auto perBar = a.project.samplesPerBeat() * a.project.beatsPerBar();
            const auto bar = std::floor (((double) a.daw.position() + 1.0) / perBar);
            loop = { (int64) std::llround (bar * perBar), (int64) std::llround ((bar + 4.0) * perBar) };
        }

        a.setLoop (loop.first, loop.second, true);
        return;
    }

    a.setLoop (loop.first, loop.second, ! a.loopOn());
}

void TransportBar::togglePunch()
{
    auto punch = a.punchShown();

    if (punch.second <= punch.first)
    {
        punch = a.loopShown();

        if (punch.second <= punch.first)
            punch = a.selectedRange();

        if (punch.second <= punch.first)
        {
            a.say ("Alt-drag in the ruler to mark where recording should punch in and out");
            return;
        }

        a.daw.setPunch (punch.first, punch.second, true);
    }
    else
    {
        a.daw.setPunch (punch.first, punch.second, ! a.daw.punchOn());
    }

    refresh();

    if (a.onChange != nullptr)
        a.onChange (Arrange::view);
}

void TransportBar::toggleClick()
{
    a.engine.setClick (! a.engine.transport.clickOn.load());
    refresh();
}

void TransportBar::showCountInMenu()
{
    PopupMenu menu;
    menu.addSectionHeader ("Count-in before recording");

    for (int bars = 0; bars <= 4; ++bars)
        menu.addItem (bars + 1, bars == 0 ? String ("None") : String (bars) + (bars == 1 ? " bar" : " bars"), true, bars == a.daw.countInBars());

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (countInButton), [this] (int result)
    {
        if (result > 0)
        {
            a.daw.setCountInBars (result - 1);
            refresh();
        }
    });
}

void TransportBar::showGridMenu()
{
    PopupMenu menu;
    menu.addSectionHeader ("Snap to");

    for (const auto g : { Arrange::Grid::bar, Arrange::Grid::beat, Arrange::Grid::half, Arrange::Grid::quarter })
        menu.addItem ((int) g + 1, Arrange::gridName (g), true, g == a.grid);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (gridButton), [this] (int result)
    {
        if (result > 0)
        {
            a.grid = (Arrange::Grid) (result - 1);
            a.snapOn = true;
            refresh();
        }
    });
}

void TransportBar::refresh()
{
    const auto recording = a.daw.isRecording();
    const auto playing = a.daw.isPlaying() || recording;

    playButton.icon = playing ? icons::stop() : icons::play();
    playButton.setToggleState (playing && ! recording, dontSendNotification);
    recordButton.setToggleState (recording, dontSendNotification);
    loopButton.setToggleState (a.loopOn(), dontSendNotification);
    punchButton.setToggleState (a.daw.punchOn(), dontSendNotification);
    clickButton.setToggleState (a.engine.transport.clickOn.load(), dontSendNotification);
    snapButton.setToggleState (a.snapOn, dontSendNotification);
    splitButton.setToggleState (a.splitTool, dontSendNotification);
    followButton.setToggleState (a.follow, dontSendNotification);

    const auto bars = a.daw.countInBars();
    countInButton.label = bars == 0 ? String ("Count-in off") : "Count-in " + String (bars);
    gridButton.label = Arrange::gridName (a.grid);

    // the project's name, with a light: amber while there are changes not yet saved (it saves itself)
    const auto hasFolder = a.project.folder() != File();
    const auto name = a.project.name();
    projectButton.label = name.isNotEmpty() ? name : String ("Untitled project");
    dirtyShown = a.project.isDirty();
    projectButton.dot = ! hasFolder ? ui::dimText.withAlpha (0.6f) : dirtyShown ? ui::accent : ui::green.withAlpha (0.85f);

    for (auto* b : { &projectButton, &playButton, &recordButton, &loopButton, &punchButton, &clickButton, &countInButton,
                     &snapButton, &gridButton, &splitButton, &followButton })
        b->repaint();
}

void TransportBar::tick (int64 position)
{
    display.tick (position);

    if (a.project.isDirty() != dirtyShown)
        refresh();
}

void TransportBar::resized()
{
    auto area = getLocalBounds().withTrimmedBottom (1).reduced (16, 0);
    const auto row = [&area] (int width, int height = 30) { return area.removeFromLeft (width).withSizeKeepingCentre (width, height); };
    const auto fromRight = [&area] (int width, int height = 30) { return area.removeFromRight (width).withSizeKeepingCentre (width, height); };
    dividers.clear();

    const auto divide = [this, &area] (bool atLeft)
    {
        if (atLeft)   { area.removeFromLeft (7);  dividers.add (area.getX()); area.removeFromLeft (8); }
        else          { area.removeFromRight (7); dividers.add (area.getRight()); area.removeFromRight (8); }
    };

    projectButton.setBounds (row (jlimit (150, 220, getWidth() - 1070)));
    divide (true);
    startButton.setBounds (row (34));
    area.removeFromLeft (2);
    playButton.setBounds (row (40, 34));
    area.removeFromLeft (2);
    recordButton.setBounds (row (40, 34));
    area.removeFromLeft (14);
    display.setBounds (row (PositionDisplay::width, 38));
    area.removeFromLeft (14);

    for (auto* b : { &loopButton, &punchButton, &clickButton })
    {
        b->setBounds (row (34));
        area.removeFromLeft (4);
    }

    countInButton.setBounds (row (112));

    exportButton.setBounds (fromRight (72));
    divide (false);
    followButton.setBounds (fromRight (34));
    area.removeFromRight (4);
    splitButton.setBounds (fromRight (34));
    divide (false);
    gridButton.setBounds (fromRight (92));
    area.removeFromRight (4);
    snapButton.setBounds (fromRight (34));
}

void TransportBar::paint (Graphics& g)
{
    g.fillAll (ui::panel);
    g.setColour (ui::line);

    for (const auto x : dividers)
        g.fillRect (x, 14, 1, getHeight() - 29);

    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0, getHeight() - 1, getWidth(), 1);
}
}
