#include "Ruler.h"

namespace studio
{
namespace
{
using namespace look::stage4;
constexpr int edgeGrab = 5;
constexpr int flagWidth = 7;

String secondsText (double seconds)
{
    const auto whole = (int) std::floor (seconds + 0.0005);
    return String (whole / 60) + ":" + String (whole % 60).paddedLeft ('0', 2);
}
}

Ruler::Ruler (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
}

Ruler::Row Ruler::rowAt (int y) const
{
    return y < rulerBars ? Row::bars : y < rulerBars + rulerTime ? Row::time : Row::markers;
}

Rectangle<int> Ruler::rowArea (Row row) const
{
    const auto w = getWidth();
    return row == Row::bars ? Rectangle<int> (0, 0, w, rulerBars)
         : row == Row::time ? Rectangle<int> (0, rulerBars, w, rulerTime)
         : Rectangle<int> (0, rulerBars + rulerTime, w, jmax (rulerMarkers, getHeight() - rulerBars - rulerTime));
}

//==============================================================================
void Ruler::paint (Graphics& g)
{
    const auto clip = g.getClipBounds();
    g.fillAll (ui::bg2);
    drawnText.clear();

    paintBars (g, clip);
    paintTime (g, clip);
    paintMarkers (g, clip);

    // a hairline between the rows, and the block's foot
    g.setColour (ui::lineSoft);
    g.fillRect (clip.getX(), rulerBars, clip.getWidth(), 1);
    g.fillRect (clip.getX(), rulerBars + rulerTime, clip.getWidth(), 1);
    g.setColour (ui::lineDark);
    g.fillRect (clip.getX(), getHeight() - 1, clip.getWidth(), 1);
}

void Ruler::paintBars (Graphics& g, Rectangle<int> clip)
{
    const auto row = rowArea (Row::bars);
    const auto grid = a.gridLines();
    const auto perBar = grid.samplesPerBeat * grid.beatsPerBar;
    const auto pixelsPerBar = perBar / a.samplesPerPixel();
    const auto pixelsPerBeat = grid.samplesPerBeat / a.samplesPerPixel();

    // a number on every bar when a bar is 30 px or wider, else every 4 (8, 16... when it is narrower still)
    int64 step = 1;

    while (pixelsPerBar * (double) step < 30.0)
        step = step == 1 ? 4 : step * 2;

    const auto font = ui::font (11.0f, ui::Weight::medium);
    g.setFont (font);
    auto bar = jmax ((int64) 0, (int64) std::floor ((a.scrollX + (double) (clip.getX() - 60) * a.samplesPerPixel()) / perBar));
    bar -= bar % step;
    const auto last = a.scrollX + (double) (clip.getRight() + 4) * a.samplesPerPixel();

    for (; (double) bar * perBar <= last; bar += step)
    {
        const auto x = roundToInt (a.xOf ((int64) std::llround ((double) bar * perBar)));
        g.setColour (ui::text3);
        g.fillRect (x, row.getBottom() - 8, 1, 8);
        const auto text = String (bar + 1);
        const auto width = GlyphArrangement::getStringWidthInt (font, text);
        g.setColour (ui::text2);
        g.drawText (text, x + 4, row.getY() + 5, width + 2, row.getHeight() - 5, Justification::centredLeft, false);
        drawnText.push_back ({ text, { x + 4, row.getY() + 5, width, row.getHeight() - 5 } });

        // the beats' ticks between, when there is room, and "5.2", "5.3" where a beat is wide enough for its number;
        // then the grid's lines below the beat, shorter and fainter the finer they are
        if (step == 1 && pixelsPerBeat >= 8.0)
        {
            const auto beatFont = ui::font (10.0f);
            const auto labels = pixelsPerBeat >= (double) GlyphArrangement::getStringWidthInt (beatFont, String (bar + 1) + ".4") + 14.0
                                && pixelsPerBeat >= (double) (width + 12);

            for (int beat = 1; beat < grid.beatsPerBar; ++beat)
            {
                const auto bx = roundToInt (a.xOf ((int64) std::llround (((double) bar * grid.beatsPerBar + beat) * grid.samplesPerBeat)));
                g.setColour (ui::text3.withMultipliedAlpha (0.85f));
                g.fillRect (bx, row.getBottom() - 6, 1, 6);

                if (labels)
                {
                    const auto beatText = String (bar + 1) + "." + String (beat + 1);
                    const auto beatWidth = GlyphArrangement::getStringWidthInt (beatFont, beatText);
                    g.setColour (ui::text3);
                    g.setFont (beatFont);
                    g.drawText (beatText, bx + 3, row.getY() + 6, beatWidth + 2, row.getHeight() - 6, Justification::centredLeft, false);
                    drawnText.push_back ({ beatText, { bx + 3, row.getY() + 6, beatWidth, row.getHeight() - 6 } });
                    g.setFont (font);
                }
            }

            const auto levels = subdivisionLevels (a, pixelsPerBeat);

            for (int k = 1; k <= levels; ++k)
            {
                const auto parts = 1 << k;
                g.setColour (ui::text3.withMultipliedAlpha (jmax (0.45f, 0.8f - 0.1f * (float) k)));

                for (int beat = 0; beat < grid.beatsPerBar; ++beat)
                    for (int j = 1; j < parts; j += 2)
                    {
                        const auto bx = roundToInt (a.xOf ((int64) std::llround (((double) bar * grid.beatsPerBar + beat + (double) j / parts) * grid.samplesPerBeat)));
                        const auto tick = look::gridTickHeight (k);   // 4, 3, 2, 2 px under the beat's 6
                        g.fillRect (bx, row.getBottom() - tick, 1, tick);
                    }
            }
        }
    }

    // the loop bar along the top 6 px, a short leg at each end: lit while on, grey while off
    if (const auto loop = a.loopShown(); loop.second > loop.first)
    {
        const auto x1 = (float) a.xOf (loop.first), x2 = (float) a.xOf (loop.second);
        const auto on = a.loopOn() || a.loopPreview.has_value();
        const auto colour = on ? loopOn : ui::text3.withAlpha (0.55f);
        g.setColour (colour);
        g.fillRect (Rectangle<float> (x1, 0.0f, jmax (2.0f, x2 - x1), (float) loopBar));
        g.fillRect (Rectangle<float> (x1, 0.0f, 2.0f, (float) loopBar + 5.0f));
        g.fillRect (Rectangle<float> (x2 - 2.0f, 0.0f, 2.0f, (float) loopBar + 5.0f));
    }
}

void Ruler::paintTime (Graphics& g, Rectangle<int> clip)
{
    const auto row = rowArea (Row::time);
    const auto rate = a.rate();
    const auto pixelsPerSecond = rate / a.samplesPerPixel();

    // a reading every so many seconds, at least 64 px apart
    static const int steps[] = { 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1200 };
    auto step = steps[numElementsInArray (steps) - 1];

    for (const auto s : steps)
        if (pixelsPerSecond * s >= 64.0) { step = s; break; }

    const auto font = ui::font (10.0f);
    g.setFont (font);
    const auto first = jmax (0.0, (a.scrollX + (double) (clip.getX() - 60) * a.samplesPerPixel()) / rate);
    const auto lastSecond = (a.scrollX + (double) (clip.getRight() + 4) * a.samplesPerPixel()) / rate;

    for (auto s = (int) (std::floor (first / step) * step); s <= lastSecond; s += step)
    {
        const auto x = roundToInt (a.xOf ((int64) std::llround (s * rate)));
        g.setColour (ui::lineCtl);
        g.fillRect (x, row.getY() + 1, 1, 4);
        const auto text = secondsText (s);
        const auto width = GlyphArrangement::getStringWidthInt (font, text);
        g.setColour (ui::text3);
        g.drawText (text, x + 4, row.getY(), width + 2, row.getHeight() - punchBar, Justification::centredLeft, false);
        drawnText.push_back ({ text, { x + 4, row.getY(), width, row.getHeight() - punchBar } });
    }

    // the punch bar along the bottom 4 px
    if (const auto punch = a.punchShown(); punch.second > punch.first)
    {
        const auto x1 = (float) a.xOf (punch.first), x2 = (float) a.xOf (punch.second);
        g.setColour (a.daw.punchOn() || a.punchPreview.has_value() ? punchOn : punchOff);
        g.fillRect (Rectangle<float> (x1, (float) (row.getBottom() - punchBar), jmax (2.0f, x2 - x1), (float) punchBar));
    }
}

void Ruler::paintMarkers (Graphics& g, Rectangle<int> clip)
{
    const auto row = rowArea (Row::markers);
    const auto all = a.markers();
    const auto font = ui::small();
    g.setFont (font);

    for (int i = 0; i < all.size(); ++i)
    {
        const auto t = i == draggedMarker && markerPreview.has_value() ? *markerPreview : numberIn (all[i], ids::t);
        const auto x = roundToInt (a.xOf (t));
        const auto text = textIn (all[i], ids::name);

        // the name stops where the next flag begins
        auto end = x + flagWidth + 4 + jmin (140, GlyphArrangement::getStringWidthInt (font, text) + 1);

        if (i + 1 < all.size())
            end = jmin (end, roundToInt (a.xOf (numberIn (all[i + 1], ids::t))) - 4);

        if (end < clip.getX() - 4 || x > clip.getRight() + 4)
            continue;

        Path flag;
        flag.addTriangle ((float) x, (float) row.getY() + 2.0f, (float) (x + flagWidth), (float) row.getY() + 6.0f, (float) x, (float) row.getY() + 10.0f);
        g.setColour (i == draggedMarker ? ui::sel : ui::text2);
        g.fillPath (flag);
        g.fillRect (x, row.getY() + 2, 1, row.getHeight() - 2);

        const auto nameArea = Rectangle<int> (x + flagWidth + 3, row.getY(), jmax (0, end - x - flagWidth - 3), row.getHeight());

        if (nameArea.getWidth() >= 12)
        {
            g.setColour (ui::text2);
            g.drawText (text, nameArea, Justification::centredLeft, true);
            drawnText.push_back ({ text, nameArea.withWidth (jmin (nameArea.getWidth(), GlyphArrangement::getStringWidthInt (font, text))) });
        }
    }
}

//==============================================================================
int Ruler::flagAt (Point<int> p) const
{
    if (rowAt (p.y) != Row::markers)
        return -1;

    const auto all = a.markers();
    auto found = -1;

    for (int i = 0; i < all.size(); ++i)
    {
        const auto x = roundToInt (a.xOf (numberIn (all[i], ids::t)));
        auto end = x + flagWidth + 4 + jmin (140, GlyphArrangement::getStringWidthInt (ui::small(), textIn (all[i], ids::name)) + 1);

        if (i + 1 < all.size())
            end = jmin (end, roundToInt (a.xOf (numberIn (all[i + 1], ids::t))) - 4);

        if (p.x >= x - 3 && p.x <= jmax (x + flagWidth + 2, end))
            found = i;   // (the later one wins where two touch: it is drawn on top)
    }

    return found;
}

Ruler::Drag Ruler::zoneAt (Point<int> p) const
{
    const auto row = rowAt (p.y);

    if (row == Row::bars)
    {
        if (const auto loop = a.loopShown(); loop.second > loop.first)
        {
            const auto x1 = roundToInt (a.xOf (loop.first)), x2 = roundToInt (a.xOf (loop.second));

            if (std::abs (p.x - x1) <= edgeGrab)                  return Drag::loopStart;
            if (std::abs (p.x - x2) <= edgeGrab)                  return Drag::loopEnd;
            if (p.x > x1 && p.x < x2 && p.y < loopBar + 4)        return Drag::loopMove;
        }

        return Drag::locate;
    }

    if (row == Row::time)
    {
        if (const auto punch = a.punchShown(); punch.second > punch.first)
        {
            const auto x1 = roundToInt (a.xOf (punch.first)), x2 = roundToInt (a.xOf (punch.second));

            if (std::abs (p.x - x1) <= edgeGrab)   return Drag::punchStart;
            if (std::abs (p.x - x2) <= edgeGrab)   return Drag::punchEnd;
        }

        return Drag::newPunch;
    }

    return flagAt (p) >= 0 ? Drag::marker : Drag::locate;
}

void Ruler::setHelpFor (Point<int> p)
{
    const auto row = rowAt (p.y);
    const auto zone = zoneAt (p);
    String name, text;

    if (zone == Drag::loopStart || zone == Drag::loopEnd)      name = "Loop", text = "Drag the end to make the loop longer or shorter. Shift ignores the grid";
    else if (zone == Drag::loopMove)                           name = "Loop", text = "Drag to move the loop. Double-click turns the loop on or off. L";
    else if (zone == Drag::punchStart || zone == Drag::punchEnd) name = "Punch in/out", text = "Drag the end to move where recording starts or stops";
    else if (zone == Drag::marker)                             name = "Marker", text = "Click: the playhead there. Drag move. Double-click rename. Right-click delete";
    else if (row == Row::bars)                                 name = "Bars", text = "Click: the playhead there. Drag to draw the loop. Right-click loop, punch and markers";
    else if (row == Row::time)                                 name = "Time", text = "Drag to draw the punch range: only that part is recorded while Punch is on. Double-click turns it on or off";
    else                                                       name = "Markers", text = "Double-click to add a marker and type its name. , and . go to the one before and after";

    ui::setHelp (*this, name, text);
}

void Ruler::mouseMove (const MouseEvent& e)
{
    const auto zone = zoneAt (e.getPosition());
    setMouseCursor (zone == Drag::loopStart || zone == Drag::loopEnd || zone == Drag::punchStart || zone == Drag::punchEnd ? MouseCursor::LeftRightResizeCursor
                    : zone == Drag::loopMove || zone == Drag::marker ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
    setHelpFor (e.getPosition());
}

void Ruler::mouseExit (const MouseEvent&)
{
    setMouseCursor (MouseCursor::NormalCursor);
}

void Ruler::mouseDown (const MouseEvent& e)
{
    if (a.locked (false))
    {
        drag = Drag::none;
        a.locked();
        return;
    }

    if (e.mods.isPopupMenu())
    {
        drag = Drag::none;
        menuAt = a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown());
        menuMarker = flagAt (e.getPosition());

        if (menuMarker < 0)
            menuMarker = a.markerAt (e.position.x);

        showMenu();
        return;
    }

    moved = false;
    anchor = a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown());
    drag = e.mods.isAltDown() && rowAt (e.y) == Row::bars ? Drag::newPunch : zoneAt (e.getPosition());
    draggedMarker = drag == Drag::marker ? flagAt (e.getPosition()) : -1;
    markerPreview.reset();

    const auto range = drag == Drag::punchStart || drag == Drag::punchEnd ? a.punchShown() : a.loopShown();
    startAtDown = range.first;
    endAtDown = range.second;
}

void Ruler::mouseDrag (const MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    if (! moved && std::abs (e.getDistanceFromDragStartX()) < 4)
        return;

    moved = true;
    const auto here = a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown());

    if (drag == Drag::locate)   // a drag, not a click: in the bars row it draws a loop
        drag = rowAt (e.getMouseDownY()) == Row::bars ? Drag::newLoop : Drag::none;

    if (drag == Drag::newLoop)            a.loopPreview = std::make_pair (jmin (anchor, here), jmax (anchor, here));
    else if (drag == Drag::newPunch)      a.punchPreview = std::make_pair (jmin (anchor, here), jmax (anchor, here));
    else if (drag == Drag::loopStart)     a.loopPreview = std::make_pair (jmin (here, endAtDown), jmax (here, endAtDown));
    else if (drag == Drag::loopEnd)       a.loopPreview = std::make_pair (jmin (here, startAtDown), jmax (here, startAtDown));
    else if (drag == Drag::punchStart)    a.punchPreview = std::make_pair (jmin (here, endAtDown), jmax (here, endAtDown));
    else if (drag == Drag::punchEnd)      a.punchPreview = std::make_pair (jmin (here, startAtDown), jmax (here, startAtDown));
    else if (drag == Drag::marker)        markerPreview = jmax ((int64) 0, here);
    else if (drag == Drag::loopMove)
    {
        // the whole range moves, by a whole number of grid steps
        const auto delta = jmax (-startAtDown, here - anchor);
        a.loopPreview = std::make_pair (startAtDown + delta, endAtDown + delta);
    }

    repaint();

    if (a.onChange != nullptr)
        a.onChange (Arrange::view);
}

void Ruler::mouseUp (const MouseEvent&)
{
    const auto was = std::exchange (drag, Drag::none);
    const auto marker = std::exchange (draggedMarker, -1);
    const auto movedTo = std::exchange (markerPreview, std::nullopt);

    if (was == Drag::none)
        return;

    if (! moved)
    {
        a.loopPreview.reset();
        a.punchPreview.reset();

        // a click: the playhead there; on a flag, to the marker itself
        if (was == Drag::marker && isPositiveAndBelow (marker, a.markers().size()))
            a.daw.locate (numberIn (a.markers()[marker], ids::t));
        else if (was != Drag::loopStart && was != Drag::loopEnd)
            a.daw.locate (anchor);

        repaint();
        return;
    }

    if (was == Drag::marker && movedTo.has_value() && marker >= 0)
        a.moveMarker (marker, *movedTo);

    if (const auto loop = std::exchange (a.loopPreview, std::nullopt))
        if (loop->second > loop->first)
            a.setLoop (loop->first, loop->second, was == Drag::newLoop ? true : a.loopOn());

    if (const auto punch = std::exchange (a.punchPreview, std::nullopt))
    {
        if (punch->second > punch->first)
        {
            a.daw.setPunch (punch->first, punch->second, was == Drag::newPunch ? true : a.daw.punchOn());
            a.say ("Punch in at " + a.project.barsBeats (punch->first) + ", out at " + a.project.barsBeats (punch->second));
        }
    }

    repaint();

    if (a.onChange != nullptr)
        a.onChange (Arrange::view | Arrange::status);
}

void Ruler::mouseDoubleClick (const MouseEvent& e)
{
    if (a.locked())
        return;

    const auto p = e.getPosition();
    const auto row = rowAt (p.y);

    if (row == Row::bars)
    {
        // on the loop: on / off
        if (const auto loop = a.loopShown(); loop.second > loop.first && p.x >= roundToInt (a.xOf (loop.first)) - edgeGrab
                                                                       && p.x <= roundToInt (a.xOf (loop.second)) + edgeGrab)
        {
            a.setLoop (loop.first, loop.second, ! a.loopOn());
            a.say (a.loopOn() ? "Loop on" : "Loop off");
        }
    }
    else if (row == Row::time)
    {
        if (const auto punch = a.punchShown(); punch.second > punch.first)
        {
            a.daw.setPunch (punch.first, punch.second, ! a.daw.punchOn());
            a.say (a.daw.punchOn() ? "Punch on: only the punch range is recorded" : "Punch off");
        }
        else
        {
            a.say ("Drag in the time row to draw the punch range first");
        }
    }
    else if (const auto index = flagAt (p); index >= 0)
    {
        if (a.askName != nullptr)
            a.askName ("Rename marker", textIn (a.markers()[index], ids::name), [&arrange = a, index] (const String& name) { arrange.renameMarker (index, name); });
    }
    else
    {
        const auto at = a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown());

        if (a.askName != nullptr)
            a.askName ("New marker", "Marker " + String (a.markers().size() + 1), [&arrange = a, at] (const String& name) { arrange.addMarker (at, name); });
        else
            a.addMarker (at, "Marker " + String (a.markers().size() + 1));
    }

    repaint();

    if (a.onChange != nullptr)
        a.onChange (Arrange::view | Arrange::status);
}

//==============================================================================
void Ruler::showMenu()
{
    enum { loopOnOff = 1, loopToSelection, punchOnOff, punchToLoop, punchToSelection, clearPunch, addMarker, renameMarker, deleteMarker };
    const auto loop = a.loopShown();
    const auto punch = a.punchShown();
    const auto range = a.selectedRange();
    const auto hasSelection = range.second > range.first;

    PopupMenu menu;
    menu.addSectionHeader ("Loop");
    menu.addItem (loopOnOff, "Loop", loop.second > loop.first, a.loopOn());
    menu.addItem (loopToSelection, "Loop the selection", hasSelection);
    menu.addSeparator();
    menu.addSectionHeader ("Punch in/out");
    menu.addItem (punchOnOff, "Punch in/out", punch.second > punch.first, a.daw.punchOn());
    menu.addItem (punchToLoop, "Punch range to the loop", loop.second > loop.first);
    menu.addItem (punchToSelection, "Punch range to the selection", hasSelection);
    menu.addItem (clearPunch, "Clear punch range", punch.second > punch.first);

    menu.addSeparator();
    menu.addSectionHeader ("Markers");
    menu.addItem (addMarker, "Add marker here (" + a.project.barsBeats (menuAt) + ")...");
    menu.addItem (renameMarker, "Rename marker...", menuMarker >= 0);
    menu.addItem (deleteMarker, "Delete marker", menuMarker >= 0);

    menu.showMenuAsync (PopupMenu::Options(), [safe = SafePointer<Ruler> (this), &arrange = a, loop, punch, range, at = menuAt, marker = menuMarker] (int result)
    {
        if (result == deleteMarker)
            arrange.removeMarker (marker);
        else if ((result == addMarker || result == renameMarker) && arrange.askName != nullptr)
            arrange.askName (result == addMarker ? "New marker" : "Rename marker",
                             result == addMarker ? "Marker " + String (arrange.markers().size() + 1) : textIn (arrange.markers()[marker], ids::name),
                             [&arrange, adding = result == addMarker, at, marker] (const String& name)
                             {
                                 if (adding)   arrange.addMarker (at, name);
                                 else          arrange.renameMarker (marker, name);
                             });

        if (result == loopOnOff)               arrange.setLoop (loop.first, loop.second, ! arrange.loopOn());
        else if (result == loopToSelection)    arrange.setLoopToSelection();
        else if (result == punchOnOff)         arrange.daw.setPunch (punch.first, punch.second, ! arrange.daw.punchOn());
        else if (result == punchToLoop)        arrange.daw.setPunch (loop.first, loop.second, true);
        else if (result == punchToSelection)   arrange.daw.setPunch (range.first, range.second, true);
        else if (result == clearPunch)         arrange.daw.setPunch (0, 0, false);

        if (safe != nullptr)
            safe->repaint();

        if (result != 0 && arrange.onChange != nullptr)
            arrange.onChange (Arrange::view);
    });
}

var Ruler::describe() const
{
    const auto rect = [this] (Rectangle<int> r)
    {
        auto* o = new DynamicObject();
        o->setProperty ("x", r.getX() + getX());
        o->setProperty ("y", r.getY() + getY());
        o->setProperty ("w", r.getWidth());
        o->setProperty ("h", r.getHeight());
        return var (o);
    };

    auto* o = new DynamicObject();
    o->setProperty ("bars", rect (rowArea (Row::bars)));
    o->setProperty ("time", rect (rowArea (Row::time)));
    o->setProperty ("markers", rect (rowArea (Row::markers)));
    o->setProperty ("height", getHeight());

    const auto range = [&] (std::pair<int64, int64> r, bool on)
    {
        auto* d = new DynamicObject();
        d->setProperty ("from", r.first);
        d->setProperty ("to", r.second);
        d->setProperty ("x1", roundToInt (a.xOf (r.first)) + getX());
        d->setProperty ("x2", roundToInt (a.xOf (r.second)) + getX());
        d->setProperty ("on", on);
        return var (d);
    };
    o->setProperty ("loop", range (a.loopShown(), a.loopOn()));
    o->setProperty ("punch", range (a.punchShown(), a.daw.punchOn()));

    Array<var> flags;

    for (const auto& m : a.markers())
    {
        auto* f = new DynamicObject();
        f->setProperty ("name", textIn (m, ids::name));
        f->setProperty ("t", numberIn (m, ids::t));
        f->setProperty ("x", roundToInt (a.xOf (numberIn (m, ids::t))) + getX());
        flags.add (var (f));
    }

    o->setProperty ("flags", flags);

    Array<var> texts;

    for (const auto& t : drawnText)
    {
        auto* d = new DynamicObject();
        d->setProperty ("text", t.text);
        d->setProperty ("rect", rect (t.area));
        texts.add (var (d));
    }

    o->setProperty ("texts", texts);
    return var (o);
}

void Ruler::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel)
{
    if (onWheel != nullptr)
        onWheel (e, wheel);
}

void Ruler::mouseMagnify (const MouseEvent& e, float scale)
{
    if (onMagnify != nullptr)
        onMagnify (e, scale);
}
}
