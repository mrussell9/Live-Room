#include "Arrange.h"

namespace studio
{
namespace
{
constexpr int loopBand = 10;      // the strip along the top that the loop range lives in
constexpr int punchBand = 4;      // and the one along the bottom for the punch range
constexpr int edgeGrab = 5;
}

Ruler::Ruler (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
}

void Ruler::paint (Graphics& g)
{
    const auto clip = g.getClipBounds();
    const auto h = getHeight();
    g.fillAll (ui::panel);

    // bars, and beats when there is room
    const auto grid = a.gridLines();
    const auto perBar = grid.samplesPerBeat * grid.beatsPerBar;
    const auto pixelsPerBeat = grid.samplesPerBeat / a.samplesPerPixel();
    const auto firstSample = a.scrollX + (double) (clip.getX() - 60) * a.samplesPerPixel();
    const auto lastSample = a.scrollX + (double) (clip.getRight() + 4) * a.samplesPerPixel();
    auto bar = jmax ((int64) 0, (int64) std::floor (firstSample / perBar));
    bar -= bar % grid.barStep;

    g.setFont (ui::font (10.5f, ui::Weight::medium));

    for (; (double) bar * perBar <= lastSample; bar += grid.barStep)
    {
        const auto x = roundToInt (a.xOf ((int64) std::llround ((double) bar * perBar)));
        g.setColour (ui::line.brighter (0.25f));
        g.fillRect (x, h - 11, 1, 11);
        g.setColour (ui::text.withAlpha (0.78f));
        g.drawText (String (bar + 1), x + 5, loopBand - 1, 60, h - loopBand - 4, Justification::centredLeft, false);

        if (grid.beats && grid.barStep == 1)
            for (int beat = 1; beat < grid.beatsPerBar; ++beat)
            {
                const auto bx = roundToInt (a.xOf ((int64) std::llround (((double) bar * grid.beatsPerBar + beat) * grid.samplesPerBeat)));
                g.setColour (ui::line.brighter (0.1f));
                g.fillRect (bx, h - 5, 1, 5);

                if (pixelsPerBeat >= 64.0)
                {
                    g.setColour (ui::dimText.withAlpha (0.8f));
                    g.drawText (String (bar + 1) + "." + String (beat + 1), bx + 5, loopBand - 1, 60, h - loopBand - 4, Justification::centredLeft, false);
                    g.setFont (ui::font (10.5f, ui::Weight::medium));
                }
            }
    }

    // markers: a small flag and a name
    for (const auto& marker : a.project.tree)
        if (marker.hasType (ids::MARKER))
        {
            const auto x = roundToInt (a.xOf (numberIn (marker, ids::t)));

            if (x > clip.getX() - 120 && x < clip.getRight() + 4)
            {
                Path flag;
                flag.addTriangle ((float) x, (float) loopBand, (float) x + 7.0f, (float) loopBand + 4.0f, (float) x, (float) loopBand + 8.0f);
                g.setColour (ui::green);
                g.fillPath (flag);
                g.fillRect (x, loopBand, 1, h - loopBand);
                g.setFont (ui::small());
                g.drawText (textIn (marker, ids::name), x + 10, loopBand - 2, 110, 12, Justification::centredLeft, true);
                g.setFont (ui::font (10.5f, ui::Weight::medium));
            }
        }

    // the loop range, along the top: amber while the loop is on, grey while it is off
    if (const auto loop = a.loopShown(); loop.second > loop.first)
    {
        const auto x1 = (float) a.xOf (loop.first), x2 = (float) a.xOf (loop.second);
        const auto bar2 = Rectangle<float> (x1, 1.0f, jmax (2.0f, x2 - x1), (float) loopBand - 3.0f);
        const auto on = a.loopOn() || a.loopPreview.has_value();
        g.setColour (on ? ui::accent : ui::dimText.withAlpha (0.45f));
        g.fillRoundedRectangle (bar2, 2.0f);
        g.setColour ((on ? ui::accent : ui::dimText).withAlpha (on ? 0.9f : 0.4f));
        g.fillRect (bar2.getX(), 1.0f, 1.0f, (float) h - 1.0f);
        g.fillRect (bar2.getRight() - 1.0f, 1.0f, 1.0f, (float) h - 1.0f);
    }

    // the punch range, along the bottom
    if (const auto punch = a.punchShown(); punch.second > punch.first)
    {
        const auto x1 = (float) a.xOf (punch.first), x2 = (float) a.xOf (punch.second);
        g.setColour (ui::red.withAlpha (a.daw.punchOn() || a.punchPreview.has_value() ? 1.0f : 0.4f));
        g.fillRect (x1, (float) (h - punchBand), jmax (2.0f, x2 - x1), (float) punchBand - 1.0f);
    }

    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (clip.getX(), h - 1, clip.getWidth(), 1);
}

//==============================================================================
Ruler::Drag Ruler::zoneAt (Point<int> p) const
{
    const auto loop = a.loopShown();

    if (loop.second > loop.first && p.y < loopBand + 2)
    {
        const auto x1 = roundToInt (a.xOf (loop.first)), x2 = roundToInt (a.xOf (loop.second));

        if (std::abs (p.x - x1) <= edgeGrab)   return Drag::loopStart;
        if (std::abs (p.x - x2) <= edgeGrab)   return Drag::loopEnd;
        if (p.x > x1 && p.x < x2)              return Drag::loopMove;
    }

    return Drag::locate;
}

void Ruler::mouseMove (const MouseEvent& e)
{
    const auto zone = zoneAt (e.getPosition());
    setMouseCursor (zone == Drag::loopStart || zone == Drag::loopEnd ? MouseCursor::LeftRightResizeCursor
                    : zone == Drag::loopMove ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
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
        menuMarker = a.markerAt (e.position.x);
        showMenu();
        return;
    }

    moved = false;
    anchor = a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown());
    const auto loop = a.loopShown();
    loopStartAtDown = loop.first;
    loopEndAtDown = loop.second;
    drag = e.mods.isAltDown() ? Drag::newPunch : zoneAt (e.getPosition());
}

void Ruler::mouseDrag (const MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    if (! moved && std::abs (e.getDistanceFromDragStartX()) < 4)
        return;

    moved = true;
    const auto here = a.snapped (a.sampleAt (e.position.x), e.mods.isShiftDown());

    if (drag == Drag::locate)   // a drag, not a click: it marks out a loop
        drag = Drag::newLoop;

    if (drag == Drag::newLoop)          a.loopPreview = std::make_pair (jmin (anchor, here), jmax (anchor, here));
    else if (drag == Drag::newPunch)    a.punchPreview = std::make_pair (jmin (anchor, here), jmax (anchor, here));
    else if (drag == Drag::loopStart)   a.loopPreview = std::make_pair (jmin (here, loopEndAtDown), jmax (here, loopEndAtDown));
    else if (drag == Drag::loopEnd)     a.loopPreview = std::make_pair (jmin (here, loopStartAtDown), jmax (here, loopStartAtDown));
    else if (drag == Drag::loopMove)
    {
        // the whole range moves, by a whole number of grid steps
        const auto delta = jmax (-loopStartAtDown, here - anchor);
        a.loopPreview = std::make_pair (loopStartAtDown + delta, loopEndAtDown + delta);
    }

    if (a.onChange != nullptr)
        a.onChange (Arrange::view);
}

void Ruler::mouseUp (const MouseEvent&)
{
    const auto was = std::exchange (drag, Drag::none);

    if (was == Drag::none)
        return;

    if (! moved)
    {
        a.loopPreview.reset();
        a.punchPreview.reset();

        if (was == Drag::locate || was == Drag::loopMove || was == Drag::newPunch)
            a.daw.locate (anchor);

        return;
    }

    if (const auto loop = std::exchange (a.loopPreview, std::nullopt))
    {
        if (loop->second > loop->first)
            a.setLoop (loop->first, loop->second, was == Drag::newLoop ? true : a.loopOn());
    }

    if (const auto punch = std::exchange (a.punchPreview, std::nullopt))
    {
        if (punch->second > punch->first)
        {
            a.daw.setPunch (punch->first, punch->second, true);
            a.say ("Punch in at " + a.project.barsBeats (punch->first) + ", out at " + a.project.barsBeats (punch->second));
        }
    }

    if (a.onChange != nullptr)
        a.onChange (Arrange::view | Arrange::status);
}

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
    menu.addItem (loopToSelection, "Set loop to selection", hasSelection);
    menu.addSeparator();
    menu.addSectionHeader ("Punch in and out");
    menu.addItem (punchOnOff, "Record only inside the punch range", punch.second > punch.first, a.daw.punchOn());
    menu.addItem (punchToLoop, "Set punch range to the loop", loop.second > loop.first);
    menu.addItem (punchToSelection, "Set punch range to selection", hasSelection);
    menu.addItem (clearPunch, "Clear punch range", punch.second > punch.first);

    menu.addSeparator();
    menu.addSectionHeader ("Markers");
    menu.addItem (addMarker, "Add a marker at " + a.project.barsBeats (menuAt) + "...");
    menu.addItem (renameMarker, "Rename this marker...", menuMarker >= 0);
    menu.addItem (deleteMarker, "Delete this marker", menuMarker >= 0);

    menu.showMenuAsync (PopupMenu::Options(), [this, loop, punch, range] (int result)
    {
        if (result == deleteMarker)
            a.removeMarker (menuMarker);
        else if ((result == addMarker || result == renameMarker) && a.askName != nullptr)
            a.askName (result == addMarker ? "New marker" : "Rename marker",
                       result == addMarker ? "Marker " + String (a.markers().size() + 1) : textIn (a.markers()[menuMarker], ids::name),
                       [this, adding = result == addMarker] (const String& name)
                       {
                           if (adding)   a.addMarker (menuAt, name);
                           else          a.renameMarker (menuMarker, name);
                       });

        if (result == loopOnOff)               a.setLoop (loop.first, loop.second, ! a.loopOn());
        else if (result == loopToSelection)    a.setLoopToSelection();
        else if (result == punchOnOff)         a.daw.setPunch (punch.first, punch.second, ! a.daw.punchOn());
        else if (result == punchToLoop)        a.daw.setPunch (loop.first, loop.second, true);
        else if (result == punchToSelection)   a.daw.setPunch (range.first, range.second, true);
        else if (result == clearPunch)         a.daw.setPunch (0, 0, false);

        if (result != 0 && a.onChange != nullptr)
            a.onChange (Arrange::view);
    });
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
