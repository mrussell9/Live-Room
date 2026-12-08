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

    // The bar (and beat) numbers and the markers' names share the one row: a marker's name stops before the next
    // number (cut with an ellipsis there), and a number that would sit under a marker's flag or name is left out,
    // so no two words ever overlap (QA, 2026-12-08: "name5..."). Laid out first, then drawn.
    const auto numberFont = ui::font (10.5f, ui::Weight::medium);
    struct Label { int x, width; String text; bool beat; bool hidden = false; };
    std::vector<Label> labels;
    std::vector<int> barLines, beatLines;
    const auto spanFirst = a.scrollX + (double) (clip.getX() - 180) * a.samplesPerPixel();
    const auto spanLast = a.scrollX + (double) (clip.getRight() + 240) * a.samplesPerPixel();   // (numbers just outside the clip still stop a marker's name)
    auto labelBar = jmax ((int64) 0, (int64) std::floor (jmin (firstSample, spanFirst) / perBar));
    labelBar -= labelBar % grid.barStep;

    for (; (double) labelBar * perBar <= spanLast; labelBar += grid.barStep)
    {
        const auto x = roundToInt (a.xOf ((int64) std::llround ((double) labelBar * perBar)));
        const auto text = String (labelBar + 1);
        labels.push_back ({ x + 5, roundToInt (std::ceil (GlyphArrangement::getStringWidth (numberFont, text))), text, false });

        if ((double) labelBar * perBar <= lastSample)
            barLines.push_back (x);

        if (grid.beats && grid.barStep == 1)
            for (int beat = 1; beat < grid.beatsPerBar; ++beat)
            {
                const auto bx = roundToInt (a.xOf ((int64) std::llround (((double) labelBar * grid.beatsPerBar + beat) * grid.samplesPerBeat)));
                beatLines.push_back (bx);

                if (pixelsPerBeat >= 64.0)
                {
                    const auto beatText = String (labelBar + 1) + "." + String (beat + 1);
                    labels.push_back ({ bx + 5, roundToInt (std::ceil (GlyphArrangement::getStringWidth (numberFont, beatText))), beatText, true });
                }
            }
    }

    struct Name { int x; String text; int width; };
    std::vector<Name> names;

    for (const auto& marker : a.project.tree)
        if (marker.hasType (ids::MARKER))
        {
            const auto x = roundToInt (a.xOf (numberIn (marker, ids::t)));
            const auto text = textIn (marker, ids::name);
            const auto start = x + 10;
            auto end = start + jmin (110, roundToInt (std::ceil (GlyphArrangement::getStringWidth (ui::small(), text))));

            for (const auto& label : labels)   // (stops 4 px before the next number that starts after its flag)
                if (label.x >= start && label.x - 4 < end)
                    end = label.x - 4;

            names.push_back ({ x, text, jmax (0, end - start) });

            for (auto& label : labels)          // (a number under the flag or the name gives way)
                if (label.x < start + jmax (0, end - start) + 2 && label.x + label.width > x - 2 && label.x < start)
                    label.hidden = true;
        }

    drawnText.clear();
    g.setFont (numberFont);

    for (const auto x : barLines)
    {
        g.setColour (ui::line.brighter (0.25f));
        g.fillRect (x, h - 11, 1, 11);
    }

    for (const auto x : beatLines)
    {
        g.setColour (ui::line.brighter (0.1f));
        g.fillRect (x, h - 5, 1, 5);
    }

    for (const auto& label : labels)
        if (! label.hidden && label.x < clip.getRight() + 4 && label.x + label.width > clip.getX() - 4)
        {
            g.setColour (label.beat ? ui::dimText.withAlpha (0.8f) : ui::text.withAlpha (0.78f));
            g.drawText (label.text, label.x, loopBand - 1, 60, h - loopBand - 4, Justification::centredLeft, false);
            drawnText.push_back ({ label.text, { label.x, loopBand - 1, label.width, h - loopBand - 4 } });
        }

    // markers: a small flag and a name
    for (const auto& name : names)
    {
        const auto x = name.x;

        if (x > clip.getX() - 120 && x < clip.getRight() + 4)
        {
            Path flag;
            flag.addTriangle ((float) x, (float) loopBand, (float) x + 7.0f, (float) loopBand + 4.0f, (float) x, (float) loopBand + 8.0f);
            g.setColour (ui::green);
            g.fillPath (flag);
            g.fillRect (x, loopBand, 1, h - loopBand);

            if (name.width >= 12)
            {
                g.setFont (ui::small());
                g.drawText (name.text, x + 10, loopBand - 2, name.width, 12, Justification::centredLeft, true);
                drawnText.push_back ({ name.text, { x + 10, loopBand - 2, jmin (name.width, roundToInt (std::ceil (GlyphArrangement::getStringWidth (ui::small(), name.text)))), 12 } });
            }
        }
    }

    g.setFont (numberFont);

    // the loop range, along the top: amber while the loop is on, grey while it is off
    if (const auto loop = a.loopShown(); loop.second > loop.first)
    {
        const auto x1 = (float) a.xOf (loop.first), x2 = (float) a.xOf (loop.second);
        const auto bar2 = Rectangle<float> (x1, 1.0f, jmax (2.0f, x2 - x1), (float) loopBand - 3.0f);
        const auto on = a.loopOn() || a.loopPreview.has_value();
        g.setColour (on ? ui::sel : ui::dimText.withAlpha (0.45f));
        g.fillRoundedRectangle (bar2, 2.0f);
        g.setColour ((on ? ui::sel : ui::dimText).withAlpha (on ? 0.9f : 0.4f));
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
