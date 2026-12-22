#include "TransportBar.h"
#include "StudioEmpty.h"

namespace studio
{
namespace
{
String countInWords (int bars)
{
    return bars == 0 ? String ("No count-in") : "Count-in: " + String (bars) + (bars == 1 ? " bar" : " bars");
}

String countInLabel (int bars)   // the toolbar's: its icon says "count-in" (Revision S1: words only where a value shows)
{
    return bars == 0 ? String ("No count-in") : String (bars) + (bars == 1 ? " bar" : " bars");
}

String tempoString (double bpm)
{
    return String (bpm, 1);   // "120.0": always a tenth, as it can be dragged in tenths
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

String dot()   { return String::fromUTF8 (" \xc2\xb7 "); }

// the toolbar's own icons, in the 16 x 16 box of icons::
Path pointerIcon()
{
    Path p;
    p.startNewSubPath (4.0f, 2.0f);
    p.lineTo (4.0f, 13.0f);
    p.lineTo (6.8f, 10.4f);
    p.lineTo (8.8f, 14.4f);
    p.lineTo (10.6f, 13.6f);
    p.lineTo (8.6f, 9.6f);
    p.lineTo (12.4f, 9.6f);
    p.closeSubPath();
    return p.createPathWithRoundedCorners (0.6f);
}

Path splitIcon()
{
    // a cut down the middle, the two halves pushed apart
    Path p;
    p.addRoundedRectangle (7.3f, 1.5f, 1.4f, 13.0f, 0.7f);
    p.addTriangle (5.8f, 8.0f, 2.4f, 5.4f, 2.4f, 10.6f);
    p.addTriangle (10.2f, 8.0f, 13.6f, 5.4f, 13.6f, 10.6f);
    return p;
}

Path panelIcon (int which)   // 0 the inspector (left), 1 the lower zone (bottom), 2 the browser (right)
{
    Path frame;
    frame.addRoundedRectangle (2.0f, 3.0f, 12.0f, 10.0f, 1.2f);
    auto p = icons::stroked (frame, 1.2f);

    if (which == 0)       p.addRectangle (2.0f, 3.0f, 4.5f, 10.0f);
    else if (which == 1)  p.addRectangle (2.0f, 9.0f, 12.0f, 4.0f);
    else                  p.addRectangle (9.5f, 3.0f, 4.5f, 10.0f);

    return p;
}

Path overflowIcon()
{
    Path line;
    line.startNewSubPath (3.5f, 4.5f);
    line.lineTo (7.0f, 8.0f);
    line.lineTo (3.5f, 11.5f);
    line.startNewSubPath (8.5f, 4.5f);
    line.lineTo (12.0f, 8.0f);
    line.lineTo (8.5f, 11.5f);
    return icons::stroked (line, 1.4f);
}

Path countInIcon()   // an arrow into a post: bars of click, then in
{
    Path line;
    line.startNewSubPath (2.0f, 8.0f);
    line.lineTo (9.0f, 8.0f);
    line.startNewSubPath (6.2f, 5.0f);
    line.lineTo (9.2f, 8.0f);
    line.lineTo (6.2f, 11.0f);
    auto p = icons::stroked (line, 1.3f);
    p.addRoundedRectangle (11.6f, 3.0f, 1.3f, 10.0f, 0.6f);
    p.addRoundedRectangle (14.0f, 3.0f, 1.3f, 10.0f, 0.6f);
    return p;
}

Path lensIcon (bool in)   // a magnifier with a minus or a plus
{
    Path ring;
    ring.addEllipse (2.0f, 2.0f, 9.0f, 9.0f);
    ring.startNewSubPath (9.8f, 9.8f);
    ring.lineTo (14.0f, 14.0f);
    Path marks;
    marks.startNewSubPath (4.3f, 6.5f);
    marks.lineTo (8.7f, 6.5f);

    if (in)
    {
        marks.startNewSubPath (6.5f, 4.3f);
        marks.lineTo (6.5f, 8.7f);
    }

    auto p = icons::stroked (ring, 1.4f);
    p.addPath (icons::stroked (marks, 1.3f));
    return p;
}

Path exportIcon()   // a tray with an arrow out of it
{
    Path line;
    line.startNewSubPath (2.5f, 9.0f);
    line.lineTo (2.5f, 13.5f);
    line.lineTo (13.5f, 13.5f);
    line.lineTo (13.5f, 9.0f);
    line.startNewSubPath (8.0f, 10.0f);
    line.lineTo (8.0f, 2.0f);
    line.startNewSubPath (5.0f, 5.0f);
    line.lineTo (8.0f, 2.0f);
    line.lineTo (11.0f, 5.0f);
    return icons::stroked (line, 1.4f);
}

String lowerFirst (const String& s)   { return s.isEmpty() ? s : s.substring (0, 1).toLowerCase() + s.substring (1); }

String listed (const StringArray& names)   // "Electric solo", "Electric solo and Vocals", "A, B and C"
{
    if (names.size() <= 1)
        return names.joinIntoString ({});

    return names.joinIntoString (", ", 0, names.size() - 1) + " and " + names[names.size() - 1];
}

constexpr int transportSize = ui::largeHeight;   // 26: the transport buttons, Record take and the counters
}

//==============================================================================
/** A button of a dot and a word: Record take (red dot; filled red while recording) and the "1 left out" sign
    (orange dot, orange words, an orange edge). */
class TransportBar::WordButton final : public Button
{
public:
    WordButton (const String& name, Colour dotColour, bool warning)  : Button (name), dot (dotColour), warn (warning)
    {
        setWantsKeyboardFocus (false);
        setMouseClickGrabsKeyboardFocus (false);
    }

    String label;
    Colour dot;
    bool dotShown = true;                // (blinks during the count-in)
    bool warn;

    // "Record take · Band": RECORD TAKE in the label type, "· BAND" dim after it; the sign: "● 7 NOT RECORDED" in orange
    static Font mainFont()   { return pt::font (13.0f, ui::Weight::bold).withExtraKerningFactor (0.10f); }
    static Font restFont()   { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f); }

    static std::pair<String, String> split (const String& text)
    {
        const auto dotAt = text.indexOf (String::fromUTF8 (" \xc2\xb7 "));
        return dotAt < 0 ? std::pair (text, String()) : std::pair (text.substring (0, dotAt), text.substring (dotAt));
    }

    int widthFor (const String& text) const
    {
        const auto [main, rest] = split (text);
        return 14 + 9 + 9 + pt::width (mainFont(), main.toUpperCase()) + (rest.isNotEmpty() ? 4 + pt::width (restFont(), rest.toUpperCase()) : 0) + 16;
    }

    void paintButton (Graphics& g, bool over, bool down) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto on = getToggleState();
        const auto alpha = isEnabled() ? 1.0f : 0.4f;

        if (! warn || over || down)
        {
            g.setColour ((on ? pt::rec : warn ? pt::bg4 : pt::bg4).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (area, pt::cornerControl);

            if (isEnabled() && (over || down) && ! on)
            {
                g.setColour (Colours::white.withAlpha (down ? 0.12f : 0.06f));
                g.fillRoundedRectangle (area, pt::cornerControl);
            }
        }

        auto content = getLocalBounds().reduced (14, 0);
        const auto light = content.removeFromLeft (9).toFloat().withSizeKeepingCentre (warn ? 7.0f : 9.0f, warn ? 7.0f : 9.0f);

        if (dotShown)
        {
            g.setColour ((on ? Colours::white : dot).withMultipliedAlpha (alpha));
            g.fillEllipse (light);
        }

        content.removeFromLeft (9);
        const auto [main, rest] = split (label);
        const auto colour = (warn ? pt::warn : on ? Colours::white : pt::text1).withMultipliedAlpha (alpha);
        pt::drawLabel (g, main, content, colour, Justification::centredLeft, mainFont());

        if (rest.isNotEmpty())
            pt::drawLabel (g, rest, content.withTrimmedLeft (pt::width (mainFont(), main.toUpperCase()) + 4).translated (0, 1),
                           on ? Colours::white.withAlpha (0.8f) : pt::text3.withMultipliedAlpha (alpha), Justification::centredLeft, restFont());
    }
};

//==============================================================================
PositionDisplay::PositionDisplay (Arrange& arrange)  : a (arrange)
{
    setWantsKeyboardFocus (false);
}

void PositionDisplay::setShowTime (bool show)
{
    if (show == showTime)
        return;

    showTime = show;
    swapped = false;
    resized();
    repaint();
}

void PositionDisplay::setShowUnit (bool show)
{
    if (std::exchange (showUnit, show) != show)
    {
        resized();
        repaint();
    }
}

void PositionDisplay::resized()
{
    auto area = getLocalBounds();
    barCell = area.removeFromLeft (barWidth);
    timeCell = showTime ? area.removeFromLeft (timeWidth) : Rectangle<int>();
    tempoCell = area.removeFromLeft (showUnit ? tempoWidth : tempoNoUnit);
    signatureCell = area;

    if (box != nullptr)
        box.reset();
}

void PositionDisplay::paint (Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (pt::bg0);
    g.fillRoundedRectangle (area, pt::cornerControl);
    g.setColour (pt::line2);
    g.drawRoundedRectangle (area, pt::cornerControl, 1.0f);

    const auto digits = state == 2 ? pt::rec : pt::text1;
    const auto draw = [&] (Rectangle<int> r, const String& value, Font font, Colour colour, const String& unit = {})
    {
        if (r.isEmpty() || ! g.getClipBounds().intersects (r))
            return;

        const auto valueWidth = GlyphArrangement::getStringWidthInt (font, value);
        const auto unitWidth = unit.isNotEmpty() ? GlyphArrangement::getStringWidthInt (ui::small(), unit) + 4 : 0;
        auto text = r.withSizeKeepingCentre (jmin (r.getWidth() - 8, valueWidth + unitWidth), r.getHeight());
        g.setColour (colour);
        g.setFont (font);
        g.drawText (value, text.removeFromLeft (valueWidth + 1), Justification::centredLeft, false);

        if (unit.isNotEmpty())
        {
            g.setColour (pt::text3);
            g.setFont (ui::small());
            g.drawText (unit, text.withTrimmedLeft (3).translated (0, 1), Justification::centredLeft, false);
        }
    };

    const auto locked = state >= 2;
    draw (barCell, showsTimeInBars() ? timeText : barText, look::stage4::counter(), digits);
    draw (timeCell, timeText, look::stage4::counter(), digits);
    draw (tempoCell, tempoText, ui::numbers (14.0f, ui::Weight::medium), locked ? pt::textOff : pt::text1, showUnit ? "bpm" : "");
    draw (signatureCell, signatureText, ui::numbers (14.0f, ui::Weight::medium), locked ? pt::textOff : pt::text1);

    g.setColour (pt::line);

    for (const auto& r : { timeCell, tempoCell, signatureCell })
        if (! r.isEmpty())
            g.fillRect (r.getX(), 4, 1, getHeight() - 8);
}

void PositionDisplay::tick (int64 position)
{
    const auto newState = a.daw.isCountingIn() ? 3 : a.daw.isRecording() ? 2 : a.daw.isPlaying() ? 1 : 0;
    const auto bar = a.project.barsBeats (position);
    const auto time = timeString ((double) position / a.rate());
    const auto tempo = tempoString (dragging == Cell::tempo && pendingTempo > 0.0 ? pendingTempo : a.project.bpm());
    const auto signature = String (a.project.beatsPerBar()) + "/4";

    if (newState != state)
    {
        state = newState;
        repaint();
    }

    if (bar != barText)               { barText = bar;               repaint (barCell.reduced (2)); }
    if (time != timeText)             { timeText = time;             repaint ((showTime ? timeCell : barCell).reduced (2)); }
    if (tempo != tempoText)           { tempoText = tempo;           repaint (tempoCell.reduced (2)); }
    if (signature != signatureText)   { signatureText = signature;   repaint (signatureCell.reduced (2)); }
}

PositionDisplay::Cell PositionDisplay::cellAt (Point<int> p) const
{
    if (barCell.contains (p))        return Cell::bars;
    if (timeCell.contains (p))       return Cell::time;
    if (tempoCell.contains (p))      return Cell::tempo;
    if (signatureCell.contains (p))  return Cell::signature;
    return Cell::none;
}

void PositionDisplay::mouseMove (const MouseEvent& e)
{
    const auto cell = cellAt (e.getPosition());
    setMouseCursor (cell == Cell::tempo || cell == Cell::bars ? MouseCursor::UpDownResizeCursor
                    : cell == Cell::signature ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);

    String name, text;

    switch (cell)
    {
        case Cell::bars:       name = "Position"; text = showTime ? "Bars and beats. Drag change · Double-click type"
                                                                  : "Bars and beats. Click show the time · Drag change · Double-click type"; break;
        case Cell::time:       name = "Position"; text = "Minutes and seconds. Double-click type"; break;
        case Cell::tempo:      name = "Tempo"; text = "The song's tempo; the click and the Stage use it too. Drag change · Shift-drag 0.1 · Double-click type"; break;
        case Cell::signature:  name = "Time signature"; text = "Beats in a bar"; break;
        case Cell::none:       break;
    }

    getProperties().set (ui::helpNameId, name);
    setTooltip (text);
}

void PositionDisplay::mouseDown (const MouseEvent& e)
{
    const auto cell = cellAt (e.getPosition());
    dragging = Cell::none;
    moved = false;

    if (cell == Cell::tempo || cell == Cell::signature)
    {
        if (a.locked())
            return;

        if (cell == Cell::tempo)
        {
            dragging = Cell::tempo;
            tempoAtDown = a.project.bpm();
            pendingTempo = 0.0;
            return;
        }

        PopupMenu menu;
        menu.addSectionHeader ("Beats in a bar");

        for (const auto beats : { 2, 3, 4, 5, 6, 7, 9, 12 })
            menu.addItem (beats, String (beats) + "/4", true, beats == a.project.beatsPerBar());

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (signatureCell)), [this] (int beats)
        {
            if (beats > 0 && ! a.locked())
            {
                a.project.beginEdit ("Time signature");
                a.project.setTempo (a.project.bpm(), beats);
            }
        });
    }
    else if (cell == Cell::bars)
    {
        dragging = Cell::bars;
        positionAtDown = a.daw.position();
    }
}

void PositionDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragging == Cell::none || (! moved && std::abs (e.getDistanceFromDragStartY()) < 3))
        return;

    moved = true;

    if (dragging == Cell::tempo)
    {
        // a beat a minute for every three pixels; shift for tenths
        const auto step = e.mods.isShiftDown() ? 0.1 : 1.0;
        pendingTempo = jlimit (30.0, 300.0, std::round ((tempoAtDown - (double) e.getDistanceFromDragStartY() / 3.0 * step) / step) * step);
        // (shown while dragging; made the song's tempo when the mouse is let go)
    }
    else if (dragging == Cell::bars && ! a.daw.isRecording())
    {
        // a beat for every six pixels, up is later
        const auto beats = -e.getDistanceFromDragStartY() / 6;
        const auto perBeat = a.project.samplesPerBeat();
        const auto from = std::floor ((double) positionAtDown / perBeat + 1.0e-9);
        const auto to = (int64) std::llround (jmax (0.0, from + beats) * perBeat);

        if (to != a.daw.position())
        {
            a.daw.locate (to);
            a.reveal (to);
        }
    }
}

void PositionDisplay::mouseUp (const MouseEvent&)
{
    const auto was = std::exchange (dragging, Cell::none);

    if (was == Cell::tempo && moved && pendingTempo > 0.0)
        a.requestTempo (pendingTempo);

    if (was == Cell::bars && ! moved && ! showTime)
    {
        swapped = ! swapped;   // the narrow window's one counter: bars, then the time
        repaint (barCell);
    }

    pendingTempo = 0.0;
}

void PositionDisplay::mouseDoubleClick (const MouseEvent& e)
{
    const auto cell = cellAt (e.getPosition());

    if (cell == Cell::tempo && ! a.locked())
        type (Cell::tempo);
    else if ((cell == Cell::bars || cell == Cell::time) && ! a.daw.isRecording())
        type (cell == Cell::bars && showsTimeInBars() ? Cell::time : cell);
}

int64 PositionDisplay::parseBars (const String& text, double samplesPerBeat, int beatsPerBar)
{
    const auto parts = StringArray::fromTokens (text.trim(), ".:, ", {});

    if (parts.isEmpty() || parts.size() > 2 || ! parts[0].containsOnly ("0123456789") || (parts.size() == 2 && ! parts[1].containsOnly ("0123456789")))
        return -1;

    const auto bar = parts[0].getIntValue();
    const auto beat = parts.size() > 1 ? parts[1].getIntValue() : 1;

    if (bar < 1 || beat < 1 || beat > beatsPerBar)
        return -1;

    return (int64) std::llround ((double) ((bar - 1) * beatsPerBar + beat - 1) * samplesPerBeat);
}

int64 PositionDisplay::parseTime (const String& text, double sampleRate)
{
    const auto parts = StringArray::fromTokens (text.trim(), ":", {});

    if (parts.isEmpty() || parts.size() > 3)
        return -1;

    auto seconds = 0.0;

    for (const auto& part : parts)
    {
        if (part.isEmpty() || ! part.containsOnly ("0123456789."))
            return -1;

        seconds = seconds * 60.0 + part.getDoubleValue();
    }

    return (int64) std::llround (seconds * sampleRate);
}

void PositionDisplay::type (Cell cell)
{
    box = std::make_unique<TextEditor>();
    boxCell = cell;
    addAndMakeVisible (*box);
    const auto where = cell == Cell::time ? (showTime ? timeCell : barCell) : cell == Cell::bars ? barCell : tempoCell;
    box->setFont (cell == Cell::tempo ? ui::numbers (14.0f, ui::Weight::medium) : look::stage4::counter());
    box->setJustification (Justification::centred);
    box->setInputRestrictions (10, cell == Cell::time ? "0123456789.:" : "0123456789.");
    box->setText (cell == Cell::tempo ? tempoString (a.project.bpm()) : cell == Cell::time ? timeText : barText, false);
    box->setIndents (2, 0);
    box->setBounds (where.reduced (3, 2));
    box->selectAll();
    box->grabKeyboardFocus();

    const auto done = [this] (bool keep)
    {
        if (box == nullptr)
            return;

        const auto field = std::move (box);
        const auto text = field->getText();
        const auto which = std::exchange (boxCell, Cell::none);

        if (keep && which == Cell::tempo)
        {
            const auto bpm = text.getDoubleValue();

            if (bpm >= 30.0 && bpm <= 300.0)
                a.requestTempo (bpm);
        }
        else if (keep)
        {
            const auto to = which == Cell::time ? parseTime (text, a.rate()) : parseBars (text, a.project.samplesPerBeat(), a.project.beatsPerBar());

            if (to >= 0 && ! a.daw.isRecording())
            {
                a.daw.locate (to);
                a.reveal (to);
            }
            else if (to < 0)
            {
                a.say (which == Cell::time ? "Type a time as minutes and seconds, like 1:19.2" : "Type a position as bar and beat, like 17.3");
            }
        }

        if (a.wantFocus != nullptr)
            a.wantFocus();
    };

    box->onReturnKey = [done] { done (true); };
    box->onEscapeKey = [done] { done (false); };
    box->onFocusLost = [done] { done (true); };
}

var PositionDisplay::describe (Point<int> offset) const
{
    auto* o = new DynamicObject();
    o->setProperty ("bars", showsTimeInBars() ? timeText : barText);
    o->setProperty ("time", showTime ? timeText : String());
    o->setProperty ("timeShown", showTime);
    o->setProperty ("unitShown", showUnit);
    o->setProperty ("tempo", tempoText);
    o->setProperty ("signature", signatureText);
    o->setProperty ("typing", box != nullptr);

    const auto rect = [this, offset] (Rectangle<int> r)
    {
        auto* c = new DynamicObject();
        c->setProperty ("x", r.getX() + getX() + offset.x);
        c->setProperty ("y", r.getY() + getY() + offset.y);
        c->setProperty ("w", r.getWidth());
        c->setProperty ("h", r.getHeight());
        return var (c);
    };

    o->setProperty ("barCell", rect (barCell));
    o->setProperty ("timeCell", showTime ? rect (timeCell) : var());
    o->setProperty ("tempoCell", rect (tempoCell));
    return var (o);
}

//==============================================================================
TransportBar::TransportBar (Arrange& arrange)  : a (arrange), display (arrange)
{
    recordButton = std::make_unique<WordButton> ("Record take", pt::rec, false);
    leftOutButton = std::make_unique<WordButton> ("Left out", pt::warn, true);

    for (auto* b : { &startButton, &stopButton, &playButton, &loopButton, &punchButton, &clickButton, &countInButton,
                     &pointerButton, &splitButton, &snapButton, &gridButton, &followButton, &zoomOutButton, &zoomFitButton,
                     &zoomInButton, &inspectorButton, &zoneButton, &browserButton, &exportButton, &experimentalButton, &overflowButton })
        addAndMakeVisible (b);

    addAndMakeVisible (*recordButton);
    addChildComponent (*leftOutButton);
    addAndMakeVisible (display);

    setInterceptsMouseClicks (false, true);   // (it covers the top bar and the toolbar row: what is between its buttons is others')
    playButton.lit = pt::ok;
    playButton.litText = pt::bg0;

    for (auto* b : { &startButton, &stopButton, &playButton })
        b->iconSize = 18.0f;

    // switches and tools: while on only raised, the icon lit (the mock-up's quiet toolbar); Punch's icon red
    for (auto* b : { &loopButton, &punchButton, &clickButton, &pointerButton, &splitButton, &snapButton, &followButton,
                     &inspectorButton, &zoneButton, &browserButton })
        b->quiet = true;

    countInButton.icon = countInIcon();
    zoomOutButton.icon = lensIcon (false);
    zoomInButton.icon = lensIcon (true);
    exportButton.icon = exportIcon();

    punchButton.lit = pt::rec;
    punchButton.litText = Colours::white;
    pointerButton.icon = pointerIcon();
    splitButton.icon = splitIcon();
    inspectorButton.icon = panelIcon (0);
    zoneButton.icon = panelIcon (1);
    browserButton.icon = panelIcon (2);
    overflowButton.icon = overflowIcon();

    countInButton.outlined = true;
    gridButton.outlined = true;
    gridButton.chevron = true;

    for (auto* b : { &zoomOutButton, &zoomFitButton, &zoomInButton })
        b->iconSize = 16.0f;

    exportButton.outlined = true;
    exportButton.label = "Export";
    experimentalButton.outlined = true;
    experimentalButton.iconSize = 14.0f;
    experimentalButton.onClick = [this] { if (onExperimental != nullptr) onExperimental (experimentalButton); };

    startButton.onClick = [this] { a.daw.locate (0); a.reveal (0); };
    stopButton.onClick = [this] { stop(); };
    playButton.onClick = [this] { if (! a.daw.isPlaying() && ! a.daw.isRecording()) a.daw.play(); };
    recordButton->onClick = [this] { toggleRecord(); };
    leftOutButton->onClick = [this] { showLeftOut(); };
    loopButton.onClick = [this] { toggleLoop(); };
    punchButton.onClick = [this] { togglePunch(); };
    clickButton.onClick = [this] { toggleClick(); };
    countInButton.onClick = [this] { showCountInMenu(); };
    gridButton.onClick = [this] { showGridMenu(); };
    exportButton.onClick = [this] { if (onExport != nullptr) onExport(); };
    overflowButton.onClick = [this] { showOverflow(); };
    zoomOutButton.onClick = [this] { zoomOut(); };
    zoomFitButton.onClick = [this] { zoomFit(); };
    zoomInButton.onClick = [this] { zoomIn(); };

    const auto panel = [this] (int which) { if (onPanel != nullptr) onPanel (which); };
    inspectorButton.onClick = [panel] { panel (inspectorPanel); };
    zoneButton.onClick = [panel] { panel (zonePanel); };
    browserButton.onClick = [panel] { panel (browserPanel); };

    const auto setTool = [this] (bool split)
    {
        if (a.daw.isRecording() || a.splitTool == split)
            return;

        a.splitTool = split;
        refresh();

        if (a.onChange != nullptr)
            a.onChange (Arrange::view);
    };

    pointerButton.onClick = [setTool] { setTool (false); };
    splitButton.onClick = [setTool] { setTool (true); };

    const auto flip = [this] (bool& what)
    {
        what = ! what;
        refresh();

        if (a.onChange != nullptr)
            a.onChange (Arrange::view);
    };

    snapButton.onClick = [this, flip] { flip (a.snapOn); };
    followButton.onClick = [this, flip] { flip (a.follow); };

    refresh();
}

TransportBar::~TransportBar() = default;

//==============================================================================
void TransportBar::togglePlay()
{
    if (a.daw.isRecording() || a.daw.isPlaying())
        a.daw.stop();
    else
        a.daw.play();
}

void TransportBar::stop()
{
    a.daw.stop();
}

void TransportBar::toggleRecord()
{
    if (a.daw.isRecording())
    {
        a.daw.stop();
        return;
    }

    a.daw.clearMessage();   // (a fresh try: what the last one complained of no longer stands unless it says so again)

    if (! a.daw.recordTake() && a.daw.message().isNotEmpty())
        a.say (a.daw.message());

    refresh();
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
    if (a.locked())
        return;

    auto punch = a.punchShown();

    if (punch.second <= punch.first)
    {
        punch = a.loopShown();

        if (punch.second <= punch.first)
            punch = a.selectedRange();

        if (punch.second <= punch.first)
        {
            a.say ("Drag in the time ruler, under the bar numbers, to draw where recording punches in and out");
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

void TransportBar::zoomIn()    { a.setZoom (a.pixelsPerSecond * 1.5, a.viewWidth * 0.5); }
void TransportBar::zoomOut()   { a.setZoom (a.pixelsPerSecond / 1.5, a.viewWidth * 0.5); }
void TransportBar::zoomFit()   { a.zoomToSelection(); }

//==============================================================================
void TransportBar::showCountInMenu()
{
    if (a.locked())
        return;

    PopupMenu menu;
    menu.addSectionHeader ("Count-in before recording");

    for (int bars = 0; bars <= 4; ++bars)
        menu.addItem (bars + 1, countInWords (bars), true, bars == a.daw.countInBars());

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
    // Auto follows the zoom: the finest grid whose lines stand far enough apart (Arrange::gridInForce)
    PopupMenu menu;
    menu.addSectionHeader ("Grid");
    menu.addItem ((int) Arrange::Grid::automatic + 1, "Auto (follows the zoom, now " + Arrange::gridName (a.gridInForce()) + ")", true,
                  a.grid == Arrange::Grid::automatic);
    menu.addSeparator();

    for (const auto g : Arrange::gridChoices())
        menu.addItem ((int) g + 1, Arrange::gridName (g), true, g == a.grid);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (gridButton), [this] (int result)
    {
        if (result > 0)
        {
            a.grid = (Arrange::Grid) (result - 1);
            a.snapOn = true;
            refresh();

            if (a.onChange != nullptr)
                a.onChange (Arrange::view);
        }
    });
}

void TransportBar::showLeftOut()
{
    // who a band take leaves out and why, each with the way to the Stage
    const auto target = a.daw.recordTarget();
    PopupMenu menu;
    menu.addSectionHeader (target.leftOut.size() == 1 ? String ("Not recorded in a band take") : String ((int) target.leftOut.size()) + " not recorded in a band take");
    std::vector<int> memberIds;

    for (const auto& out : target.leftOut)
    {
        menu.addItem (-1, leftOutReason (out), false);
        auto id = -1;

        for (auto* m : a.engine.members)
            if (m->uid == out.uid)
                id = m->id;

        if (id >= 0 && onOpenOnStage != nullptr)
        {
            memberIds.push_back (id);
            menu.addItem ((int) memberIds.size(), "Choose on the Stage");
        }

        menu.addSeparator();
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (leftOutButton.get()), [this, memberIds] (int result)
    {
        if (isPositiveAndNotGreaterThan (result, (int) memberIds.size()) && result > 0 && onOpenOnStage != nullptr)
            onOpenOnStage (memberIds[(size_t) result - 1]);
    });
}

void TransportBar::showOverflow()
{
    enum { zoomOutItem = 1, fitItem, zoomInItem, coloursItem };
    PopupMenu menu;
    menu.addSectionHeader ("Zoom");
    { PopupMenu::Item item ("Zoom out"); item.itemID = zoomOutItem; item.shortcutKeyDescription = "Cmd -"; menu.addItem (item); }
    { PopupMenu::Item item ("Zoom to fit"); item.itemID = fitItem; item.shortcutKeyDescription = "Shift Z"; menu.addItem (item); }
    { PopupMenu::Item item ("Zoom in"); item.itemID = zoomInItem; item.shortcutKeyDescription = "Cmd ="; menu.addItem (item); }
    menu.addSeparator();
    if (onSettings != nullptr)   // (the Studio leaves it unset: the colours are in Settings > Appearance)
        menu.addItem (coloursItem, "How tracks are coloured...");

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (overflowButton), [this] (int result)
    {
        if (result == zoomOutItem)        zoomOut();
        else if (result == fitItem)       a.zoomToFit();
        else if (result == zoomInItem)    zoomIn();
        else if (result == coloursItem && onSettings != nullptr)   onSettings();
    });
}

String TransportBar::recordHelp (const Studio::RecordTarget& target) const
{
    if (target.nobody)
        return "Nothing to record yet: add a track (+ Track) or add the band on the Stage";

    if (! target.band && a.engine.members.isEmpty())
        return "Records " + listed (target.tracks) + ". R";

    if (! target.band)
        return "Records only " + listed (target.tracks) + ". Turn " + (target.tracks.size() == 1 ? "its" : "their") + " R off to record the whole band. R";

    const auto bars = a.daw.countInBars();
    const auto after = bars == 0 ? String() : bars == 1 ? String (" after one bar of click") : " after " + String (bars) + " bars of click";
    return "Records everyone in the band" + after + ". Press R on a track to record only that track. R";
}

//==============================================================================
void TransportBar::refresh()
{
    const auto recording = a.daw.isRecording();
    const auto playing = a.daw.isPlaying() || recording;

    playButton.setToggleState (playing && ! recording, dontSendNotification);
    recordButton->setToggleState (recording && ! a.daw.isCountingIn(), dontSendNotification);
    loopButton.setToggleState (a.loopOn(), dontSendNotification);
    punchButton.setToggleState (a.daw.punchOn(), dontSendNotification);
    clickButton.setToggleState (a.engine.transport.clickOn.load(), dontSendNotification);
    snapButton.setToggleState (a.snapOn, dontSendNotification);
    pointerButton.setToggleState (! a.splitTool, dontSendNotification);
    splitButton.setToggleState (a.splitTool, dontSendNotification);
    followButton.setToggleState (a.follow, dontSendNotification);

    for (auto [b, which] : { std::pair (&inspectorButton, (int) inspectorPanel), std::pair (&zoneButton, (int) zonePanel), std::pair (&browserButton, (int) browserPanel) })
        b->setToggleState (panelOpen != nullptr && panelOpen (which), dontSendNotification);

    // locked while recording (05 section 12); the pointer still selects
    for (auto* b : { &countInButton, &pointerButton, &splitButton, &exportButton })
        b->setEnabled (! recording);

    ui::setHelp (countInButton, countInWords (a.daw.countInBars()), "Bars of click before recording starts. Click to choose");

    const auto bars = a.daw.countInBars();
    const auto countWords = countInLabel (bars);
    const auto countChanged = std::exchange (countInButton.label, countWords) != countWords;
    const auto gridWords = a.grid == Arrange::Grid::automatic ? "Auto" + dot() + Arrange::gridName (a.gridInForce())
                                                              : Arrange::gridName (a.grid);

    // a new label may need a wider button: lay the bar out again (its bounds may not change, so resized() is called here)
    if (std::exchange (gridButton.label, gridWords) != gridWords || countChanged)
        MessageManager::callAsync ([safe = SafePointer<TransportBar> (this)]
        {
            if (safe == nullptr)
                return;

            safe->resized();

            if (safe->onLayoutChanged != nullptr)
                safe->onLayoutChanged();
        });

    // Record take: what it would record now, or what it records
    const auto target = a.daw.recordTarget();
    const auto words = target.words();
    recordButton->label = recordTakeWords (target, ! given.longRecord);   // (the empty song's words: StudioEmpty.h)
    ui::setHelp (*recordButton, recordTakeWords (target), recording ? String ("Recording. Space or R stops") : recordHelp (target));

    // (nobody in the band and nothing armed: a grey dot, nothing to record yet; Design/05-studio.md T1)
    if (const auto dotColour = target.nobody ? pt::text3 : pt::rec; recordButton->dot != dotColour)
    {
        recordButton->dot = dotColour;
        recordButton->repaint();
    }

    const auto signWords = leftOutWords (target);   // (empty when no one is left out, or when armed tracks are the target)
    // (short of room, with Record take's short words, the sign is its number alone: "2 not recorded" in its help)
    leftOutButton->label = given.longRecord ? signWords : signWords.upToFirstOccurrenceOf (" ", false, false);
    const auto out = recording || leftOutButton->label.isEmpty() ? 0 : (int) target.leftOut.size();
    leftOutButton->setVisible (out > 0);

    if (out > 0)
    {
        const auto& first = target.leftOut.front();
        auto text = first.name + " will not be recorded" + (first.why.isNotEmpty() ? ": " + lowerFirst (first.why) : String()) + ". Choose an input on the Stage.";

        if (out > 1)
            text = String (out) + " instruments will not be recorded: " + first.name + " and others.";

        ui::setHelp (*leftOutButton, signWords, text + " Click see who, and why");
    }

    if (std::exchange (recordWords, words) != words || std::exchange (leftOutCount, out) != out)
    {
        if (onLayoutChanged != nullptr)
            onLayoutChanged();   // (Record take's width changed: the toolbar is laid out again)

        resized();
    }

    for (auto* c : getChildren())
        c->repaint();
}

void TransportBar::tick (int64 position)
{
    display.tick (position);

    // Record take blinks twice a second through the count-in
    const auto blinkOn = ! a.daw.isCountingIn() || (Time::getMillisecondCounter() / 250) % 2 == 0;

    if (blinkOn != recordButton->dotShown)
    {
        recordButton->dotShown = blinkOn;
        recordButton->repaint();
    }

    // what Record take would record follows the R buttons and the band: looked at a few times a second
    if (++ticks % 10 == 0)
    {
        const auto target = a.daw.recordTarget();

        if (target.words() != recordWords || (a.daw.isRecording() || leftOutWords (target).isEmpty() ? 0 : (int) target.leftOut.size()) != leftOutCount
            || recordButton->getToggleState() != (a.daw.isRecording() && ! a.daw.isCountingIn()))
            refresh();
    }
}

//==============================================================================
int TransportBar::widthFor (GiveWay g, int songsWidth, bool topBar) const
{
    auto* self = const_cast<TransportBar*> (this);
    const auto keep = std::tuple (self->songsRight, self->topWanted, self->toolWanted);
    self->songsRight = songsWidth;
    self->layOut (g, 100000, false);
    const auto wanted = topBar ? self->topWanted : self->toolWanted;
    std::tie (self->songsRight, self->topWanted, self->toolWanted) = keep;
    return wanted;
}

void TransportBar::setGiveWay (GiveWay g)
{
    const auto changed = g.zoom != given.zoom || g.time != given.time || g.longRecord != given.longRecord || g.tempoUnit != given.tempoUnit;
    given = g;

    if (changed)
    {
        recordButton->label = recordTakeWords (a.daw.recordTarget(), ! given.longRecord);
        const auto signWords = leftOutWords (a.daw.recordTarget());
        leftOutButton->label = given.longRecord ? signWords : signWords.upToFirstOccurrenceOf (" ", false, false);
        resized();
    }
}

int TransportBar::layOut (GiveWay g, int width, bool apply)
{
    // Returns the window width it needs: the wider of its two rows.
    constexpr int big = 34, icon = 32, control = pt::controlHeight;

    if (apply)
        dividers.clear();

    // THE TOP BAR: the transport, centred in the window where it can be, between the window's own things at each end;
    // the "n not recorded" sign at its right end
    const auto recordText = recordTakeWords (a.daw.recordTarget(), ! g.longRecord);
    const auto recordWidth = recordButton->widthFor (recordText);
    const auto displayWidth = PositionDisplay::widthFor (g.time, g.tempoUnit);
    const auto group = icon + 2 + icon + 2 + icon + 10 + recordWidth + 12 + displayWidth;
    const auto signWords = leftOutWords (a.daw.recordTarget());
    const auto signWidth = leftOutButton->isVisible() ? leftOutButton->widthFor (g.longRecord ? signWords : signWords.upToFirstOccurrenceOf (" ", false, false)) : 0;
    topWanted = leftReserve + 16 + group + 16 + signWidth + (signWidth > 0 ? 8 : 0) + rightReserve;

    if (apply)
    {
        const auto topY = [] (int h) { return (topRow - h) / 2; };
        auto signRight = width - rightReserve - 12;

        if (signWidth > 0)
        {
            leftOutButton->setBounds (signRight - signWidth, topY (control), signWidth, control);
            signRight -= signWidth + 8;
        }

        auto x = jlimit (leftReserve + 16, jmax (leftReserve + 16, signRight - group), (width - group) / 2);
        const auto put = [&] (Component& c, int w, int h, int gap) { c.setBounds (x, topY (h), w, h); x += w + gap; };
        put (startButton, icon, big, 2);
        put (stopButton, icon, big, 2);
        put (playButton, icon, big, 10);
        put (*recordButton, recordWidth, big, 12);
        put (display, displayWidth, big, 0);
        display.setShowTime (g.time);
        display.setShowUnit (g.tempoUnit);
    }

    // THE TOOLBAR ROW: after the song tabs, the switches and tools; from the right Export, the panels and zoom
    auto x = songsRight + 6, right = width - 8;
    const auto rowY = topRow + (toolRow - control) / 2;
    const auto place = [&] (Component& c, int w)
    {
        if (apply)
            c.setBounds (x, rowY, w, control);

        x += w;
    };
    const auto placeRight = [&] (Component& c, int w)
    {
        right -= w;

        if (apply)
            c.setBounds (right, rowY, w, control);
    };
    const auto divide = [&] (bool atLeft)
    {
        if (atLeft)   { x += 7; if (apply) dividers.add (x); x += 8; }
        else          { right -= 7; if (apply) dividers.add (right); right -= 8; }
    };

    divide (true);
    place (loopButton, icon);    x += 4;
    place (punchButton, icon);   x += 4;
    place (clickButton, icon);   x += 6;
    // (the count-in: its icon and "1 bar"; IconButton's 9 each side, the icon's 16 and 6, the words)
    place (countInButton, GlyphArrangement::getStringWidthInt (ui::strong(), countInLabel (a.daw.countInBars())) + 9 + 16 + 6 + 9 + 4);
    divide (true);
    place (pointerButton, icon);   x += 4;
    place (splitButton, icon);
    divide (true);
    place (snapButton, icon);   x += 6;
    // (wide enough for "Auto · 1/4 beat": the label, the chevron and the button's insets)
    place (gridButton, jlimit (70, 176, GlyphArrangement::getStringWidthInt (ui::strong(), gridButton.label) + 18 + 12 + 8));   x += 6;
    place (followButton, icon);

    // Export, the three panels and zoom; the overflow (zoom by menu) only once zoom has given way
    placeRight (exportButton, GlyphArrangement::getStringWidthInt (ui::strong(), "Export") + 9 + 16 + 6 + 9 + 6);
    right -= 6;

    // Experimental (U1): the flask and its word left of Export; where zoom has given way, the flask alone (the word in the tip)
    if (apply)
        experimentalButton.label = g.zoom ? "Experimental" : String();

    placeRight (experimentalButton, g.zoom ? GlyphArrangement::getStringWidthInt (ui::strong(), "Experimental") + 9 + 16 + 6 + 9 + 6 : icon);
    divide (false);
    placeRight (browserButton, icon);     right -= 4;
    placeRight (zoneButton, icon);        right -= 4;
    placeRight (inspectorButton, icon);

    if (apply)
        overflowButton.setVisible (! g.zoom);

    if (! g.zoom)
    {
        divide (false);
        placeRight (overflowButton, 26);
    }

    for (auto* b : { &zoomInButton, &zoomFitButton, &zoomOutButton })
    {
        if (apply)
            b->setVisible (g.zoom);

        if (g.zoom)
        {
            if (b == &zoomInButton)
                divide (false);
            else
                right -= 4;

            placeRight (*b, icon);
        }
    }

    toolWanted = x + 16 + (width - right);
    return jmax (topWanted, toolWanted);
}

void TransportBar::resized()
{
    layOut (given, getWidth(), true);
}

void TransportBar::paint (Graphics& g)
{
    // the top bar, as the Stage's (the window's LIVE ROOM, pills and Output master stand over it), and the toolbar row
    g.setColour (pt::bg2);
    g.fillRect (0, 0, getWidth(), topRow);
    g.setColour (pt::line);
    g.fillRect (0, topRow - 1, getWidth(), 1);
    pt::drawLabel (g, "Live Room", Rectangle<int> (16, 0, 120, topRow), pt::text1, Justification::centredLeft,
                   pt::font (13.0f, ui::Weight::bold).withExtraKerningFactor (0.30f));

    g.setColour (pt::bg2);
    g.fillRect (songsRight, topRow, getWidth() - songsRight, toolRow);
    g.setColour (pt::line);

    for (const auto x : dividers)
        g.fillRect (x, topRow + 11, 1, toolRow - 22);

    g.fillRect (0, getHeight() - 1, getWidth(), 1);
}

var TransportBar::describe() const
{
    auto* root = new DynamicObject();
    Array<var> controls;

    const auto add = [&controls, this] (const Button& b, const String& label)
    {
        auto* o = new DynamicObject();
        o->setProperty ("name", b.getName());
        o->setProperty ("label", label);
        o->setProperty ("visible", b.isVisible());
        o->setProperty ("enabled", b.isEnabled());
        o->setProperty ("on", b.getToggleState());
        o->setProperty ("help", b.getProperties()[ui::helpTextId].toString().isNotEmpty() ? b.getProperties()[ui::helpTextId].toString()
                                                                                          : const_cast<Button&> (b).getTooltip());
        o->setProperty ("helpName", b.getProperties()[ui::helpNameId].toString());
        auto* r = new DynamicObject();
        r->setProperty ("x", b.getX() + getX());
        r->setProperty ("y", b.getY() + getY());
        r->setProperty ("w", b.getWidth());
        r->setProperty ("h", b.getHeight());
        o->setProperty ("rect", var (r));
        controls.add (var (o));
    };

    for (auto* b : { &startButton, &stopButton, &playButton })
        add (*b, {});

    add (*recordButton, recordButton->label);
    add (*leftOutButton, leftOutButton->label);

    for (auto* b : { &loopButton, &punchButton, &clickButton, &countInButton, &pointerButton, &splitButton, &snapButton, &gridButton,
                     &followButton, &zoomOutButton, &zoomFitButton, &zoomInButton, &inspectorButton, &zoneButton, &browserButton,
                     &exportButton, &experimentalButton, &overflowButton })
        add (*b, b->label);

    root->setProperty ("controls", controls);
    root->setProperty ("counter", display.describe (getPosition()));
    root->setProperty ("zoomShown", given.zoom);
    root->setProperty ("timeShown", given.time);
    root->setProperty ("longRecord", given.longRecord);

    auto* d = new DynamicObject();
    d->setProperty ("x", display.getX() + getX());
    d->setProperty ("y", display.getY() + getY());
    d->setProperty ("w", display.getWidth());
    d->setProperty ("h", display.getHeight());
    root->setProperty ("counterRect", var (d));
    return var (root);
}
}
