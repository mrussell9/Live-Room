#include "PianoRoll.h"
#include "../SuperiorState.h"

#include <unordered_set>

namespace studio
{
namespace
{
constexpr int edgeGrab = 5;

/** The General MIDI drum list, for a kit whose own names can't be read. */
String generalMidiDrum (int note)
{
    static const std::map<int, const char*> list {
        { 35, "Kick 2" }, { 36, "Kick" }, { 37, "Side stick" }, { 38, "Snare" }, { 39, "Clap" }, { 40, "Snare 2" },
        { 41, "Floor tom 2" }, { 42, "Hi-hat closed" }, { 43, "Floor tom 1" }, { 44, "Hi-hat pedal" }, { 45, "Low tom" },
        { 46, "Hi-hat open" }, { 47, "Mid tom 2" }, { 48, "Mid tom 1" }, { 49, "Crash 1" }, { 50, "High tom" }, { 51, "Ride" },
        { 52, "China" }, { 53, "Ride bell" }, { 54, "Tambourine" }, { 55, "Splash" }, { 56, "Cowbell" }, { 57, "Crash 2" }, { 59, "Ride 2" } };

    const auto found = list.find (note);
    return found != list.end() ? String (found->second) : String();
}

String controllerName (int number)
{
    return number == 4 ? "Hi-hat pedal  (CC 4)" : number == 64 ? "Sustain pedal  (CC 64)" : number == 1 ? "Mod wheel  (CC 1)" : "Controller " + String (number);
}

bool isBlackKey (int note)
{
    const auto n = note % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}
}

/** The playhead's line in the piano roll: a sliver of a component, so moving it repaints nothing else. */
struct PianoRoll::Line final : public Component
{
    Line()   { setInterceptsMouseClicks (false, false); }

    void paint (Graphics& g) override
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (0, 0, 3, getHeight());
        g.setColour (look::playhead);
        g.fillRect (1, 0, 1, getHeight());
    }
};

PianoRoll::PianoRoll (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
    setWantsKeyboardFocus (false);
    line = std::make_unique<Line>();
    addChildComponent (*line);

    for (auto* b : { &quantiseButton, &strengthButton, &foldButton })
        addAndMakeVisible (b);

    // the typed fields down the left: Return or leaving the field applies it, Escape puts it back
    for (auto* f : { &clipField, &pitchField, &startField, &lengthField, &velocityField })
    {
        addChildComponent (f);
        f->getProperties().set ("alwaysShown", true);   // (the Studio's keys still work while it is not being typed in)
        f->setFont (ui::font (12.0f));
        f->setIndents (5, 2);
        f->setSelectAllWhenFocused (true);
        f->onReturnKey = [this, f] { applyField (*f); unfocusAllComponents(); };
        f->onFocusLost = [this, f] { applyField (*f); };
        f->onEscapeKey = [this] { updateFields(); unfocusAllComponents(); };
    }

    pitchField.setInputRestrictions (4, "0123456789#ABCDEFGabcdefg-");
    velocityField.setInputRestrictions (3, "0123456789");
    startField.setInputRestrictions (16, "0123456789.");
    lengthField.setInputRestrictions (16, "0123456789.");
    ui::setHelp (clipField, "Clip", "The clip's name. Type a new one and press Return");
    ui::setHelp (pitchField, "Pitch", "The selected notes' pitch: a name (A#3) or a number (0 to 127). Return sets every selected note to it");
    ui::setHelp (startField, "Start", "Where the first selected note starts: bar.beat.sixteenth. The others move with it");
    ui::setHelp (lengthField, "Length", "How long the selected notes are: bars.beats.sixteenths. Return sets every selected note to it");
    ui::setHelp (velocityField, "Velocity", "How hard the selected notes were played, 1 to 127. Return sets every selected note to it");

    foldButton.label = "All drums";
    foldButton.outlined = true;
    foldButton.onClick = [this]
    {
        fold = ! fold;
        scrolledToNotes = false;
        refresh();
    };

    quantiseButton.label = "Quantise";
    {
        Path p;   // notes pulled onto grid lines
        for (const auto x : { 3.0f, 8.0f, 13.0f })   { p.startNewSubPath (x, 2.5f); p.lineTo (x, 13.5f); }
        p.startNewSubPath (1.5f, 6.0f); p.lineTo (4.5f, 6.0f);
        p.startNewSubPath (6.5f, 10.0f); p.lineTo (9.5f, 10.0f);
        p.startNewSubPath (11.5f, 5.0f); p.lineTo (14.5f, 5.0f);
        quantiseButton.icon = icons::stroked (p, 1.4f);
    }
    quantiseButton.outlined = true;
    strengthButton.outlined = true;
    strengthButton.chevron = true;
    strengthButton.label = "100%";
    quantiseButton.onClick = [this] { quantise(); };
    strengthButton.onClick = [this] { showStrengthMenu(); };
}

//==============================================================================
// WHAT IS SHOWN
void PianoRoll::open (int id)
{
    clipId = id;
    select ({});
    selectedEvent = {};
    scrolledToNotes = false;
    names.clear();
    namesFrom.clear();
    clip = a.project.clipWithId (clipId);
    track = clip.getParent();
    readNames();
    refresh();
}

int64 PianoRoll::origin() const
{
    return numberIn (clip, ids::start) - numberIn (clip, ids::offset);
}

void PianoRoll::readNames()
{
    // A drum kit's rows are named. The drummer's own kit says which note is which drum, when its plugin is
    // one whose settings can be read (Superior Drummer); otherwise the General MIDI drum list stands in.
    Member* member = nullptr;

    for (auto* m : a.engine.members)
        if (m->uid == textIn (track, ids::member) && m->uid.isNotEmpty())
            member = m;

    drums = member != nullptr && member->type == InstrumentType::drums;

    if (! drums)
        return;

    if (auto* processor = member->processor())
    {
        const auto text = superior::read (*processor);

        if (text.isNotEmpty())
        {
            const auto kit = superior::describe (text);

            for (const auto& map : superior::mapping (text))
            {
                String piece;

                for (const auto& p : kit.pieces)
                    if (p.box == map.box && ! p.empty)
                        piece = p.label;

                if (piece.isEmpty())
                    continue;

                for (const auto& pad : map.pads)
                    if (! pad.isControl())
                        for (const auto note : pad.notes)
                            if (names.count (note) == 0)
                                names[note] = piece + (pad.label.isNotEmpty() && pad.label != piece ? "  " + pad.label.toLowerCase() : String());
            }

            if (! names.empty())
                namesFrom = member->name + "'s kit";
        }
    }

    if (names.empty())
    {
        for (int note = 35; note < 60; ++note)
            if (const auto name = generalMidiDrum (note); name.isNotEmpty())
                names[note] = name;

        namesFrom = "General MIDI drum names";
    }
}

void PianoRoll::refresh()
{
    clip = a.project.clipWithId (clipId);
    track = clip.getParent();
    notes.clear();
    events.clear();
    eventLanes.clear();

    if (! clip.isValid() || textIn (track, ids::kind) != "midi")
    {
        clipId = 0;
        clip = {};
        triggerAsyncUpdate();
        repaint();
        return;
    }

    std::set<int> used;

    for (const auto& child : clip)
    {
        if (child.hasType (ids::NOTE))
        {
            Note n;
            n.node = child;
            n.t = numberIn (child, ids::t);
            n.length = jmax ((int64) 1, numberIn (child, ids::length));
            n.note = (int) numberIn (child, ids::note);
            n.velocity = (int) numberIn (child, ids::velocity);
            n.channel = child.hasProperty (ids::channel) ? (int) numberIn (child, ids::channel) : 1;
            used.insert (n.note);
            notes.push_back (n);
        }
        else if (child.hasType (ids::CC) || (child.hasType (ids::EVENT) && textIn (child, ids::status) == "polyAftertouch"))
        {
            const auto choke = child.hasType (ids::EVENT);
            const auto number = choke ? -1 : (int) numberIn (child, ids::number);
            auto lane = 0;

            for (; lane < (int) eventLanes.size(); ++lane)
                if (eventLanes[(size_t) lane].choke == choke && eventLanes[(size_t) lane].number == number)
                    break;

            if (lane == (int) eventLanes.size())
            {
                if (eventLanes.size() >= 4)
                    continue;   // (room for four lanes; a clip with more kinds of controller than that shows the first four)

                eventLanes.push_back ({ choke ? String ("Cymbal chokes") : controllerName (number), choke, number });
            }

            Event e;
            e.node = child;
            e.t = numberIn (child, ids::t);
            e.lane = lane;
            e.value = choke ? (int) numberIn (child, ids::d2) : (int) numberIn (child, ids::value);
            e.d1 = choke ? (int) numberIn (child, ids::d1) : number;
            events.push_back (e);
        }
    }

    std::sort (notes.begin(), notes.end(), [] (const Note& l, const Note& r) { return l.t < r.t; });
    foldButton.setVisible (drums);
    foldButton.setToggleState (! fold, dontSendNotification);

    // the rows: every key, or for a kit the drums it has and the notes the clip uses
    rows.clear();

    if (drums)
    {
        if (! fold || used.empty())   // every drum the kit has, or only the ones this clip plays
            for (const auto& name : names)
                used.insert (name.first);

        for (auto it = used.rbegin(); it != used.rend(); ++it)
            rows.push_back (*it);
    }
    else
    {
        for (int note = 127; note >= 0; --note)
            rows.push_back (note);
    }

    longest = 0;

    for (const auto& n : notes)
        longest = jmax (longest, n.length);

    // forget selected notes that are gone (deleted, or undone away)
    Array<ValueTree> still;
    still.ensureStorageAllocated (selected.size());

    for (const auto& node : selected)
        if (node.getParent().isValid())
            still.add (node);

    selected.swapWith (still);
    selectionDirty = true;
    triggerAsyncUpdate();   // (the fields down the left)

    if (! scrolledToNotes && getHeight() > 0 && ! rows.empty())
    {
        // begin with the notes in view
        scrolledToNotes = true;
        const auto top = notes.empty() ? rowOf (72) : rowOf (std::max_element (notes.begin(), notes.end(), [] (const Note& l, const Note& r) { return l.note < r.note; })->note);
        scrollY = 0;
        setScroll (jmax (0, top - 2) * rowHeight);
    }

    setScroll (scrollY);
    repaint();
}

void PianoRoll::setPlayhead (int64 position)
{
    const auto grid = gridArea();
    const auto x = grid.getX() + (int) std::floor (a.xOf (position));
    const auto shown = clip.isValid() && x >= grid.getX() && x < grid.getRight();
    line->setVisible (shown);

    if (shown)
        line->setBounds (x - 1, grid.getY(), 3, getHeight() - grid.getY());
}

//==============================================================================
// WHERE THINGS ARE
Rectangle<int> PianoRoll::gridArea() const
{
    const auto top = stripHeight + rulerHeight;
    return { left, top, jmax (0, a.viewWidth),
             jmax (rowHeight, getHeight() - top - velocityHeight - (int) eventLanes.size() * eventHeight) };
}

Rectangle<int> PianoRoll::velocityArea() const
{
    const auto grid = gridArea();
    return { grid.getX(), grid.getBottom(), grid.getWidth(), velocityHeight };
}

Rectangle<int> PianoRoll::eventArea (int lane) const
{
    const auto above = velocityArea();
    return { above.getX(), above.getBottom() + lane * eventHeight, above.getWidth(), eventHeight };
}

int PianoRoll::rowOf (int note) const
{
    if (! drums)
        return isPositiveAndBelow (note, 128) ? 127 - note : -1;

    for (size_t i = 0; i < rows.size(); ++i)
        if (rows[i] == note)
            return (int) i;

    return -1;
}

int PianoRoll::noteOfRow (int row) const
{
    return rows.empty() ? 60 : rows[(size_t) jlimit (0, (int) rows.size() - 1, row)];
}

void PianoRoll::setScroll (int y)
{
    const auto most = jmax (0, (int) rows.size() * rowHeight - gridArea().getHeight());
    y = jlimit (0, most, y);

    if (y != scrollY)
    {
        scrollY = y;
        repaint();
    }
}

int64 PianoRoll::gridStep() const
{
    const auto beat = a.project.samplesPerBeat();
    return (int64) std::llround (beat * a.gridBeats (a.grid));
}

Rectangle<float> PianoRoll::rectOf (const Note& n) const
{
    const auto row = rowOf (n.note);
    const auto x1 = (float) xOf (n.t), x2 = (float) xOf (n.t + n.length);
    return { x1, (float) yOfRow (row) + 1.0f, jmax (3.0f, x2 - x1 - 1.0f), (float) rowHeight - 2.0f };
}

PianoRoll::Note PianoRoll::preview (const Note& n) const
{
    auto shown = n;

    if (! n.selected)
        return shown;

    if (drag == Drag::move)
    {
        shown.t = jmax ((int64) 0, n.t + dragT);
        shown.note = noteOfRow (rowOf (n.note) + dragRows);
    }
    else if (drag == Drag::resize || drag == Drag::drawing)
    {
        shown.length = jmax ((int64) 64, n.length + dragT);
    }
    else if (drag == Drag::velocity)
    {
        shown.velocity = jlimit (1, 127, n.velocity + dragVelocity);
    }

    return shown;
}

int PianoRoll::noteAt (Point<int> p, bool* onEdge) const
{
    if (! gridArea().contains (p))
        return -1;

    const auto visible = visibleNotes();

    for (auto i = (int) visible.second; --i >= (int) visible.first;)
    {
        const auto r = rectOf (notes[(size_t) i]).expanded (0.0f, 1.0f);

        if (r.contains (p.toFloat()))
        {
            if (onEdge != nullptr)
                *onEdge = (float) p.x >= r.getRight() - jmin ((float) edgeGrab, r.getWidth() * 0.5f);   // (a short note still has an edge to pull)

            return i;
        }
    }

    return -1;
}

//==============================================================================
// DRAWING
void PianoRoll::resized()
{
    // the tool bar, from the left as the mockup has it: Quantise and its strength, then for a kit All drums
    auto strip = getLocalBounds().removeFromTop (stripHeight).reduced (10, 5).withTrimmedBottom (1);
    quantiseButton.setBounds (strip.removeFromLeft (104));
    strip.removeFromLeft (6);
    strengthButton.setBounds (strip.removeFromLeft (76));
    strip.removeFromLeft (14);
    foldButton.setBounds (strip.removeFromLeft (92));
    setScroll (scrollY);
    layOutDetails();
}

void PianoRoll::paint (Graphics& g)
{
    const auto began = Time::getHighResolutionTicks();
    const struct Timed
    {
        PianoRoll& roll; int64 from;
        ~Timed()
        {
            const auto ms = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - from) * 1000.0;
            ++roll.stats.paints;
            roll.stats.totalMs += ms;
            roll.stats.slowestMs = jmax (roll.stats.slowestMs, ms);
        }
    } timed { *this, began };

    syncSelection();
    const auto clipBounds = g.getClipBounds();
    g.fillAll (pt::bg3);

    // the tool bar along the top (no title and no close: the zone's bar has those)
    g.setColour (pt::bg2);
    g.fillRect (0, 0, getWidth(), stripHeight);
    g.setColour (pt::bg0);
    g.fillRect (0, stripHeight - 1, getWidth(), 1);

    if (! clip.isValid())
        return;

    const auto colour = look::colourOf (track);
    {
        const auto x = (foldButton.isVisible() ? foldButton.getRight() : strengthButton.getRight()) + 14;
        g.setColour (pt::text3);
        g.setFont (pt::font (13.0f));
        g.drawText (drums ? (namesFrom.endsWith ("kit") ? "Names from " + namesFrom : String ("Standard drum names: your kit may name them differently"))
                          : String ("Double-click to add a note"),
                    x, 0, jmax (0, getWidth() - x - 8), stripHeight, Justification::centredLeft, true);
    }

    paintRuler (g);

    const auto grid = gridArea();
    const auto firstRow = jmax (0, scrollY / rowHeight), lastRow = jmin ((int) rows.size() - 1, (scrollY + grid.getHeight()) / rowHeight);

    // the rows, and their names or keys down the left
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (0, grid.getY(), grid.getRight(), grid.getHeight());
        g.setColour (look::lanes);
        g.fillRect (grid);

        for (int row = firstRow; row <= lastRow; ++row)
        {
            const auto note = rows[(size_t) row];
            const auto y = yOfRow (row);
            const auto dark = drums ? row % 2 == 1 : isBlackKey (note);

            if (dark)
            {
                g.setColour (Colours::black.withAlpha (0.2f));
                g.fillRect (grid.getX(), y, grid.getWidth(), rowHeight);
            }

            if (! drums && note % 12 == 0)   // a line under every C
            {
                g.setColour (Colours::white.withAlpha (0.07f));
                g.fillRect (grid.getX(), y + rowHeight - 1, grid.getWidth(), 1);
            }

            // the key
            const Rectangle<int> key (infoWidth(), y, left - 1 - infoWidth(), rowHeight);

            if (drums)
            {
                g.setColour (row % 2 == 1 ? pt::bg3.darker (0.12f) : pt::bg3);
                g.fillRect (key);
                // (the note number is in the hover help: mouseMove)
                const auto found = names.find (note);
                g.setColour (found != names.end() ? pt::text1.withAlpha (0.92f) : pt::text3);
                g.setFont (ui::font (10.5f, ui::Weight::medium));
                g.drawText (found != names.end() ? found->second : "Note " + String (note), key.withTrimmedLeft (8).withTrimmedRight (6), Justification::centredLeft, true);
            }
            else
            {
                // a keyboard (Revision S1): ivory keys, the black ones shorter over them, a line where two white keys meet
                const auto keys = key.withTrimmedLeft (jmax (0, key.getWidth() - 70));
                g.setColour (Colour (0xffe4e4e2));
                g.fillRect (keys);

                if (isBlackKey (note))
                {
                    g.setColour (Colour (0xff161616));
                    g.fillRoundedRectangle (keys.withWidth (keys.getWidth() * 62 / 100).toFloat().withTrimmedTop (1.0f).withTrimmedBottom (1.0f), 1.5f);
                }
                else if (note % 12 == 0 || note % 12 == 5)
                {
                    g.setColour (Colour (0xff9a9a98));
                    g.fillRect (keys.withTop (keys.getBottom() - 1));
                }

                if (note % 12 == 0)
                {
                    g.setColour (Colour (0xff1a1a1a));
                    g.setFont (ui::font (9.5f, ui::Weight::bold));
                    g.drawText ("C" + String (note / 12 - 2), key.withTrimmedRight (6), Justification::centredRight, false);
                }
            }
        }

        // bars and beats, as in the lanes above
        const auto lines = a.gridLines();
        const auto perBar = lines.samplesPerBeat * lines.beatsPerBar;
        auto bar = jmax ((int64) 0, (int64) std::floor (a.scrollX / perBar));
        bar -= bar % lines.barStep;

        for (; (double) bar * perBar <= a.scrollX + (double) grid.getWidth() * a.samplesPerPixel(); bar += lines.barStep)
        {
            g.setColour (look::gridBar);
            g.fillRect (grid.getX() + roundToInt (a.xOf ((int64) std::llround ((double) bar * perBar))), grid.getY(), 1, getHeight() - grid.getY());

            if (lines.beats && lines.barStep == 1)
            {
                g.setColour (look::gridBeat);

                for (int beat = 1; beat < lines.beatsPerBar; ++beat)
                    g.fillRect (grid.getX() + roundToInt (a.xOf ((int64) std::llround (((double) bar * lines.beatsPerBar + beat) * lines.samplesPerBeat))),
                                grid.getY(), 1, getHeight() - grid.getY());
            }
        }

        // outside the clip is shaded: notes there are not played
        const auto clipX1 = grid.getX() + roundToInt (jlimit (-1.0e6, 1.0e6, a.xOf (numberIn (clip, ids::start))));
        const auto clipX2 = grid.getX() + roundToInt (jlimit (-1.0e6, 1.0e6, a.xOf (numberIn (clip, ids::start) + numberIn (clip, ids::length))));
        g.setColour (Colours::black.withAlpha (0.38f));
        g.fillRect (grid.getX(), grid.getY(), jmax (0, clipX1 - grid.getX()), getHeight() - grid.getY());
        g.fillRect (clipX2, grid.getY(), jmax (0, grid.getRight() - clipX2), getHeight() - grid.getY());
    }

    // The notes: the harder the hit, the brighter. Only those in view are looked at, and they are filled in a few
    // batches (one per shade), so a long take with every note selected costs no more than what is on screen.
    const auto visible = visibleNotes();
    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (grid);
        constexpr int shades = 8;
        RectangleList<float> byShade[shades], chosen, ghosts;

        // Zoomed far out, many notes fall on the same few pixels. Only the first note at each place in each row
        // is drawn, so there is never more to draw than there are places on screen to draw it.
        std::unordered_set<uint32> taken;

        for (auto i = visible.first; i < visible.second; ++i)
        {
            const auto& stored = notes[i];

            if (stored.selected && drag == Drag::move && dragCopy)
                ghosts.addWithoutMerging (rectOf (stored));   // the original stays while a copy is dragged

            const auto n = preview (stored);
            const auto r = rectOf (n);
            const auto row = rowOf (n.note);

            if (r.getRight() < (float) clipBounds.getX() || r.getX() > (float) clipBounds.getRight() || row < firstRow - 1 || row > lastRow + 1)
                continue;

            if (! taken.insert ((uint32) (row & 0xff) << 24 | (uint32) (stored.selected ? 1 : 0) << 23 | ((uint32) roundToInt (r.getX()) & 0x7fffff)).second)
                continue;

            if (stored.selected)
                chosen.addWithoutMerging (r.expanded (1.0f));

            byShade[jlimit (0, shades - 1, n.velocity * shades / 128)].addWithoutMerging (stored.selected ? r.reduced (0.5f) : r);
        }

        g.setColour (colour.withMultipliedBrightness (0.6f));
        g.fillRectList (ghosts);
        g.setColour (Colours::white);
        g.fillRectList (chosen);   // (a white edge round each selected note: the note itself is drawn over the middle)

        for (int shade = 0; shade < shades; ++shade)
        {
            const auto level = ((float) shade + 0.5f) / (float) shades;
            g.setColour (look::lanes.interpolatedWith (colour.interpolatedWith (Colours::white, 0.15f * level), 0.4f + 0.6f * level));
            g.fillRectList (byShade[shade]);
        }

        if (drag == Drag::band && ! band.isEmpty())
        {
            g.setColour (pt::text1.withAlpha (0.07f));
            g.fillRect (band);
            g.setColour (pt::text1.withAlpha (0.55f));
            g.drawRect (band, 1);
        }
    }

    // how hard each note was hit
    const auto velocity = velocityArea();
    g.setColour (Colours::black.withAlpha (0.25f));
    g.fillRect (velocity);
    g.setColour (pt::bg3);
    g.fillRect (0, velocity.getY(), left - 1, getHeight() - velocity.getY());
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRect (0, velocity.getY(), velocity.getRight(), 1);
    pt::drawLabel (g, "Velocity", Rectangle<int> (8, velocity.getY(), left - 14, velocity.getHeight()), pt::text3, Justification::centredLeft,
                   pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.10f));

    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (velocity);
        const auto room = (float) velocity.getHeight() - 10.0f;
        RectangleList<float> stems, chosenStems;
        std::vector<Point<float>> heads, chosenHeads;
        std::vector<int> hardest ((size_t) jmax (1, velocity.getWidth() + 16), 0);   // per pixel across: the hardest hit there, x2, +1 if selected

        // (one stem at each pixel across, the hardest hit that falls there: see the notes above)
        for (auto i = visible.first; i < visible.second; ++i)
        {
            const auto n = preview (notes[i]);
            const auto x = roundToInt (xOf (n.t)) - velocity.getX() + 8;

            if (isPositiveAndBelow (x, (int) hardest.size()))
                hardest[(size_t) x] = jmax (hardest[(size_t) x], n.velocity * 2 + (notes[i].selected ? 1 : 0));
        }

        for (size_t i = 0; i < hardest.size(); ++i)
            if (hardest[i] > 0)
            {
                const auto x = (float) ((int) i - 8 + velocity.getX());
                const auto isSel = (hardest[i] & 1) != 0;
                const auto top = (float) velocity.getBottom() - 3.0f - room * (float) (hardest[i] / 2) / 127.0f;
                auto& list = isSel ? chosenStems : stems;
                list.addWithoutMerging ({ x, top, 2.0f, (float) velocity.getBottom() - top });
                (isSel ? chosenHeads : heads).push_back ({ x + 1.0f, top });   // the round head to take hold of
            }

        const auto ink = colour.interpolatedWith (Colours::white, 0.25f);
        g.setColour (ink.withAlpha (0.85f));
        g.fillRectList (stems);

        for (const auto& h : heads)
            g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre (h));

        g.setColour (Colours::white);
        g.fillRectList (chosenStems);

        for (const auto& h : chosenHeads)
            g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (h));
    }

    // chokes and controllers
    for (int lane = 0; lane < (int) eventLanes.size(); ++lane)
    {
        const auto area = eventArea (lane);
        g.setColour (Colours::black.withAlpha (lane % 2 == 0 ? 0.36f : 0.28f));
        g.fillRect (area);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.fillRect (0, area.getY(), area.getRight(), 1);
        look::drawCaption (g, eventLanes[(size_t) lane].name, { infoWidth() + 6, area.getY(), left - infoWidth() - 8, area.getHeight() });
    }

    {
        Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (velocity.getX(), velocity.getBottom(), velocity.getWidth(), (int) eventLanes.size() * eventHeight);

        for (const auto& e : events)
        {
            const auto t = drag == Drag::event && e.node == selectedEvent ? eventT : e.t;
            const auto x = (float) xOf (t);

            if (x < (float) clipBounds.getX() - 6.0f || x > (float) clipBounds.getRight() + 6.0f)
                continue;

            const auto area = eventArea (e.lane).toFloat();
            const auto isSel = e.node == selectedEvent;
            g.setColour (isSel ? Colours::white : eventLanes[(size_t) e.lane].choke ? pt::warn : colour.interpolatedWith (Colours::white, 0.3f));

            if (eventLanes[(size_t) e.lane].choke)
            {
                // a choke: a small diamond where the cymbal was grabbed (hollow where it was let go)
                Path diamond;
                diamond.addQuadrilateral (x, area.getCentreY() - 5.0f, x + 4.5f, area.getCentreY(), x, area.getCentreY() + 5.0f, x - 4.5f, area.getCentreY());

                if (e.value > 0)   g.fillPath (diamond);
                else               g.strokePath (diamond, PathStrokeType (1.0f));
            }
            else
            {
                const auto h = jmax (2.0f, (area.getHeight() - 5.0f) * (float) e.value / 127.0f);
                g.fillRect (x, area.getBottom() - 2.0f - h, isSel ? 3.0f : 2.0f, h);
            }
        }
    }

    paintDetails (g);
}

//==============================================================================
// THE MOUSE
void PianoRoll::audition (int note, int velocity)
{
    // heard through this track's own instrument, and nobody else's
    for (auto* m : a.engine.members)
        if (m->uid.isNotEmpty() && m->uid == textIn (track, ids::member))
            a.daw.audition (m->id, note, jlimit (1, 127, velocity));
}

//==============================================================================
// WHICH NOTES ARE SELECTED, AND WHICH ARE IN VIEW
namespace
{
/** A number that stands for one note, made from everything the project holds about it. */
uint64 keyOf (int64 t, int64 length, int note, int velocity, int channel)
{
    auto h = (uint64) t * 0x9E3779B97F4A7C15ull;
    h ^= ((uint64) length + 0x7F4A7C15ull) * 0xC2B2AE3D27D4EB4Full + (h << 6) + (h >> 2);
    h ^= (uint64) (note | (velocity << 8) | (channel << 16)) * 0x165667B19E3779F9ull + (h << 6) + (h >> 2);
    return h;
}
}

void PianoRoll::select (const Array<ValueTree>& nodes)
{
    selected = nodes;
    selectionDirty = true;
    triggerAsyncUpdate();
}

void PianoRoll::syncSelection()
{
    /*  `selected` lists the selected notes; each note on screen also carries a yes or no, so that drawing and
        dragging never have to search that list (which made everything slower the more was selected). The yes
        or no is worked out here, once after each change, by looking every selected note up by what it holds.
        (Two notes alike in every respect count as one: selecting either selects both.)
    */
    if (! std::exchange (selectionDirty, false))
        return;

    std::unordered_set<uint64> keys;
    keys.reserve ((size_t) selected.size() * 2);

    for (const auto& node : selected)
        keys.insert (keyOf (numberIn (node, ids::t), jmax ((int64) 1, numberIn (node, ids::length)), (int) numberIn (node, ids::note),
                            (int) numberIn (node, ids::velocity), node.hasProperty (ids::channel) ? (int) numberIn (node, ids::channel) : 1));

    for (auto& n : notes)
        n.selected = ! keys.empty() && keys.count (keyOf (n.t, n.length, n.note, n.velocity, n.channel)) != 0;
}

std::pair<size_t, size_t> PianoRoll::visibleNotes() const
{
    // The notes are kept in order of time, so those in view are one run of them. (It is found a little wide:
    // by the longest note, which may start off to the left, and by however far a drag is carrying them.)
    const auto grid = gridArea();
    const auto slack = longest + std::abs (dragT) + (int64) (8.0 * a.samplesPerPixel());
    const auto from = tAt ((float) grid.getX()) - slack, to = tAt ((float) grid.getRight()) + slack;
    const auto first = std::lower_bound (notes.begin(), notes.end(), from, [] (const Note& n, int64 t) { return n.t < t; });
    const auto last = std::upper_bound (notes.begin(), notes.end(), to, [] (int64 t, const Note& n) { return t < n.t; });
    return { (size_t) (first - notes.begin()), (size_t) jmax ((std::ptrdiff_t) 0, last - notes.begin()) };
}

void PianoRoll::mouseMove (const MouseEvent& e)
{
    auto onEdge = false;
    const auto index = noteAt (e.getPosition(), &onEdge);
    setMouseCursor (index >= 0 && onEdge ? MouseCursor::RightEdgeResizeCursor
                    : velocityArea().contains (e.getPosition()) ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);

    // a kit's row names down the left: the note number in the hover help
    String name, text;

    if (drums && clip.isValid() && e.x < left && e.x >= infoWidth() && gridArea().withX (0).contains (e.getPosition()))
    {
        const auto note = noteOfRow ((e.y - gridArea().getY() + scrollY) / rowHeight);
        const auto found = names.find (note);
        name = found != names.end() ? found->second : "Note " + String (note);
        text = "MIDI note " + String (note) + (namesFrom.endsWith ("kit") ? String() : String (", by the standard drum names")) + ". Click to hear it";
    }

    if (getProperties()[ui::helpNameId].toString() != name || getProperties()[ui::helpTextId].toString() != text)
    {
        getProperties().set (ui::helpNameId, name);
        getProperties().set (ui::helpTextId, text);
    }
}

void PianoRoll::mouseDown (const MouseEvent& e)
{
    if (onActive != nullptr)
        onActive();

    if (a.locked())   // recording: the notes can be looked at, not changed
    {
        drag = Drag::none;
        return;
    }

    syncSelection();
    drag = Drag::none;
    removeOnUp = false;
    shiftAtDown = e.mods.isShiftDown();
    downAt = e.getPosition();
    dragT = 0;
    dragRows = 0;
    dragVelocity = 0;
    dragCopy = false;

    if (! clip.isValid())
        return;

    // a key down the left: hear it
    if (e.x < left && e.x >= infoWidth() && gridArea().withX (0).contains (downAt))
    {
        audition (noteOfRow ((e.y - gridArea().getY() + scrollY) / rowHeight), 100);
        return;
    }

    // a velocity stem
    if (velocityArea().contains (downAt))
    {
        auto best = -1;
        auto nearest = 6.0f;

        const auto visible = visibleNotes();

        for (auto i = visible.first; i < visible.second; ++i)
            if (const auto d = std::abs ((float) xOf (notes[i].t) - (float) e.x); d < nearest || (d <= nearest && best >= 0 && notes[i].selected))
            {
                nearest = d;
                best = (int) i;
            }

        if (best >= 0)
        {
            grabbed = notes[(size_t) best];

            if (! grabbed.selected)
                select ({ grabbed.node });

            drag = Drag::velocity;
            repaint();
        }

        return;
    }

    // a choke or a controller
    for (int lane = 0; lane < (int) eventLanes.size(); ++lane)
        if (eventArea (lane).contains (downAt))
        {
            selectedEvent = {};

            for (const auto& ev : events)
                if (ev.lane == lane && std::abs ((float) xOf (ev.t) - (float) e.x) <= 5.0f)
                {
                    selectedEvent = ev.node;
                    eventT = ev.t;
                    drag = Drag::event;
                }

            select ({});
            repaint();
            return;
        }

    if (! gridArea().contains (downAt))
        return;

    selectedEvent = {};
    auto onEdge = false;
    const auto index = noteAt (downAt, &onEdge);

    if (index < 0)
    {
        if (e.mods.isCommandDown())
        {
            // cmd-click draws a note, and dragging on gives it its length
            const auto step = gridStep();
            const auto t = jmax ((int64) 0, a.snapToGridBefore (origin() + tAt ((float) e.x), e.mods.isShiftDown()) - origin());
            const auto note = noteOfRow ((e.y - gridArea().getY() + scrollY) / rowHeight);
            a.project.beginEdit ("Draw note");
            const auto made = a.project.addNote (clip, t, step, note, 100);
            audition (note, 100);
            refresh();
            select ({ made });
            grabbed = { made, t, step, note, 100, 1 };
            drag = Drag::drawing;
            return;
        }

        // (which notes were selected before the band began is remembered on the notes themselves)
        for (auto& n : notes)
            n.wasSelected = e.mods.isShiftDown() && n.selected;

        if (! e.mods.isShiftDown())
            select ({});

        band = {};
        drag = Drag::band;
        repaint();
        return;
    }

    grabbed = notes[(size_t) index];

    if (e.mods.isShiftDown())
    {
        // (taken out of the selection only if the mouse comes up without dragging: shift is also how a drag goes without snap)
        if (grabbed.selected)
        {
            removeOnUp = true;
        }
        else
        {
            selected.add (grabbed.node);
            selectionDirty = true;
        }
    }
    else if (! grabbed.selected)
    {
        select ({ grabbed.node });
    }

    audition (grabbed.note, grabbed.velocity);
    drag = Drag::pending;
    dragCopy = onEdge;   // (remembered until the drag begins: which part was pressed)
    repaint();
}

void PianoRoll::mouseDrag (const MouseEvent& e)
{
    if (drag == Drag::none)
        return;

    syncSelection();
    const auto bypass = e.mods.isShiftDown();

    if (drag == Drag::pending)
    {
        if (e.getDistanceFromDragStart() < 3)
            return;

        drag = dragCopy ? Drag::resize : Drag::move;
        dragCopy = false;
        removeOnUp = false;
    }

    if (drag == Drag::move)
    {
        const auto wanted = origin() + grabbed.t + (tAt ((float) e.x) - tAt ((float) downAt.x));
        dragT = a.snapped (wanted, bypass) - origin() - grabbed.t;
        dragRows = (e.y - downAt.y + (e.y > downAt.y ? rowHeight / 2 : -rowHeight / 2)) / rowHeight;
        dragCopy = e.mods.isAltDown();
    }
    else if (drag == Drag::resize || drag == Drag::drawing)
    {
        // a note being drawn ends where the pointer is; one being resized keeps the pointer's hold on its edge
        const auto end = a.snapped (drag == Drag::drawing ? origin() + tAt ((float) e.x)
                                                          : origin() + grabbed.t + grabbed.length + (tAt ((float) e.x) - tAt ((float) downAt.x)), bypass) - origin();
        dragT = jmax (bypass ? (int64) 64 : gridStep(), end - grabbed.t) - grabbed.length;
    }
    else if (drag == Drag::velocity)
    {
        dragVelocity = roundToInt ((float) (downAt.y - e.y) * 127.0f / ((float) velocityHeight - 10.0f));
    }
    else if (drag == Drag::event)
    {
        for (const auto& ev : events)
            if (ev.node == selectedEvent)
                eventT = jmax ((int64) 0, a.snapped (origin() + ev.t + (tAt ((float) e.x) - tAt ((float) downAt.x)), bypass) - origin());
    }
    else if (drag == Drag::band)
    {
        band = Rectangle<int> (downAt, e.getPosition()).getIntersection (gridArea());
        selected.clearQuick();

        for (auto& n : notes)
        {
            n.selected = n.wasSelected || rectOf (n).intersects (band.toFloat());

            if (n.selected)
                selected.add (n.node);
        }

        selectionDirty = false;   // (the notes have just been marked directly)
    }

    repaint();
}

void PianoRoll::mouseUp (const MouseEvent&)
{
    triggerAsyncUpdate();   // (whatever was chosen or changed: the fields follow)
    const auto was = std::exchange (drag, Drag::none);
    Array<Note> changed;

    if (was == Drag::pending && removeOnUp)
    {
        selected.removeFirstMatchingValue (grabbed.node);
        selectionDirty = true;
    }
    else if (was == Drag::pending && ! shiftAtDown)
    {
        select ({ grabbed.node });   // a plain click on one of several selected notes leaves just that one
    }

    syncSelection();

    for (const auto& n : notes)
        if (n.selected)
            changed.add (n);

    if (was == Drag::move && (dragT != 0 || dragRows != 0 || dragCopy))
    {
        drag = Drag::move;   // (so that preview() gives where each note lands)
        a.project.beginEdit (String (dragCopy ? "Copy " : "Move ") + String (changed.size()) + (changed.size() == 1 ? " note" : " notes"));
        Array<ValueTree> made;

        for (const auto& n : changed)
        {
            const auto to = preview (n);

            if (dragCopy)   made.add (a.project.addNote (clip, to.t, to.length, to.note, to.velocity, n.channel));
            else            a.project.moveNote (n.node, to.t, to.length, to.note, to.velocity);
        }

        drag = Drag::none;

        if (dragCopy)
            select (made);
    }
    else if (was == Drag::resize && dragT != 0)
    {
        a.project.beginEdit ("Resize notes");

        for (const auto& n : changed)
            a.project.moveNote (n.node, n.t, jmax ((int64) 64, n.length + dragT), n.note, n.velocity);
    }
    else if (was == Drag::drawing && dragT != 0)
    {
        for (const auto& n : changed)   // (still the same undo step as the note being drawn)
            a.project.moveNote (n.node, n.t, jmax ((int64) 64, n.length + dragT), n.note, n.velocity);
    }
    else if (was == Drag::velocity && dragVelocity != 0)
    {
        a.project.beginEdit ("Velocity");

        for (const auto& n : changed)
            a.project.moveNote (n.node, n.t, n.length, n.note, jlimit (1, 127, n.velocity + dragVelocity));

        a.say ("Velocity " + (changed.size() == 1 ? String (jlimit (1, 127, changed[0].velocity + dragVelocity))
                                                  : String (dragVelocity > 0 ? "+" : "") + String (dragVelocity) + " on " + String (changed.size()) + " notes"));
    }
    else if (was == Drag::event && selectedEvent.isValid())
    {
        for (const auto& ev : events)
            if (ev.node == selectedEvent && ev.t != eventT)
            {
                // (the project has no "move" for these: the event is taken out and put back at its new time, as one step)
                const auto choke = eventLanes[(size_t) ev.lane].choke;
                const auto channel = ev.node.hasProperty (ids::channel) ? (int) numberIn (ev.node, ids::channel) : 1;
                a.project.beginEdit (choke ? "Move choke" : "Move controller");

                if (choke)
                {
                    a.project.removeEvent (ev.node);
                    selectedEvent = a.project.addEvent (clip, eventT, "polyAftertouch", ev.d1, ev.value, channel);
                }
                else
                {
                    a.project.removeCC (ev.node);
                    selectedEvent = a.project.addCC (clip, eventT, ev.d1, ev.value, channel);
                }

                break;
            }
    }

    dragT = 0;
    dragRows = 0;
    dragVelocity = 0;
    dragCopy = false;
    band = {};
    refresh();
}

void PianoRoll::mouseDoubleClick (const MouseEvent& e)
{
    if (! clip.isValid() || ! gridArea().contains (e.getPosition()) || a.locked())
        return;

    if (const auto index = noteAt (e.getPosition()); index >= 0)
    {
        // double-click a note: it goes
        select ({ notes[(size_t) index].node });
        deleteSelected();
        return;
    }

    const auto t = jmax ((int64) 0, a.snapToGridBefore (origin() + tAt ((float) e.x), e.mods.isShiftDown()) - origin());
    const auto note = noteOfRow ((e.y - gridArea().getY() + scrollY) / rowHeight);
    a.project.beginEdit ("Add note");
    const auto made = a.project.addNote (clip, t, gridStep(), note, 100);
    audition (note, 100);
    refresh();
    select ({ made });
    repaint();
}

void PianoRoll::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& details)
{
    // up and down moves through the notes here; sideways and zooming are the arrange view's
    if (! e.mods.isCommandDown() && ! e.mods.isCtrlDown() && ! e.mods.isShiftDown() && std::abs (details.deltaY) > std::abs (details.deltaX))
        setScroll (scrollY - roundToInt (details.deltaY * 320.0f));
    else if (onWheel != nullptr)
        onWheel (e, details);
}

void PianoRoll::mouseMagnify (const MouseEvent& e, float scale)
{
    if (onMagnify != nullptr)
        onMagnify (e, scale);
}

//==============================================================================
// EDITS
void PianoRoll::deleteSelected()
{
    if (selectedEvent.isValid())
    {
        a.project.beginEdit (selectedEvent.hasType (ids::CC) ? "Delete controller" : "Delete choke");

        if (selectedEvent.hasType (ids::CC))   a.project.removeCC (selectedEvent);
        else                                   a.project.removeEvent (selectedEvent);

        selectedEvent = {};
        refresh();
        return;
    }

    if (selected.isEmpty())
        return;

    a.project.beginEdit ("Delete " + String (selected.size()) + (selected.size() == 1 ? " note" : " notes"));

    for (const auto& node : selected)
        a.project.removeNote (node);

    select ({});
    refresh();
}

void PianoRoll::duplicateSelected()
{
    // the copies follow straight on, at the next grid line after the last selected note ends
    int64 first = std::numeric_limits<int64>::max(), last = 0;
    Array<Note> chosen;

    syncSelection();

    for (const auto& n : notes)
        if (n.selected)
        {
            chosen.add (n);
            first = jmin (first, n.t);
            last = jmax (last, n.t + n.length);
        }

    if (chosen.isEmpty())
        return;

    const auto step = gridStep();
    const auto span = ((last - first + step - 1) / step) * step;
    a.project.beginEdit ("Duplicate notes");
    Array<ValueTree> made;

    for (const auto& n : chosen)
        made.add (a.project.addNote (clip, n.t + span, n.length, n.note, n.velocity, n.channel));

    select (made);
    refresh();
}

void PianoRoll::selectAll()
{
    selected.clearQuick();

    for (auto& n : notes)
    {
        n.selected = true;
        selected.add (n.node);
    }

    selectionDirty = false;
    triggerAsyncUpdate();
    repaint();
}

void PianoRoll::nudge (int steps, int rowSteps)
{
    Array<Note> chosen;
    syncSelection();

    for (const auto& n : notes)
        if (n.selected)
            chosen.add (n);

    if (chosen.isEmpty())
        return;

    a.project.beginEdit ("Nudge notes");

    for (const auto& n : chosen)
        a.project.moveNote (n.node, jmax ((int64) 0, n.t + steps * gridStep()), n.length, noteOfRow (rowOf (n.note) + rowSteps), n.velocity);

    if (rowSteps != 0 && chosen.size() == 1)
        audition (noteOfRow (rowOf (chosen[0].note) + rowSteps), chosen[0].velocity);

    refresh();
}

void PianoRoll::quantise()
{
    if (a.locked())
        return;

    // each note moves towards the nearest grid line: all the way at 100%, part of the way at less
    const auto step = gridStep();
    auto count = 0;
    syncSelection();
    a.project.beginEdit ("Quantise " + String (roundToInt (strength * 100.0)) + "%");

    for (const auto& n : notes)
        if (selected.isEmpty() || n.selected)
        {
            const auto place = origin() + n.t;
            const auto nearest = (int64) std::llround ((double) place / (double) step) * step;
            const auto to = jmax ((int64) 0, n.t + (int64) std::llround ((double) (nearest - place) * strength));

            if (to != n.t)
            {
                a.project.moveNote (n.node, to, n.length, n.note, n.velocity);
                ++count;
            }
        }

    a.say ("Quantised " + String (count) + (count == 1 ? " note" : " notes") + " to the " + Arrange::gridName (a.grid).toLowerCase() + " grid");
    refresh();
}

void PianoRoll::showStrengthMenu()
{
    PopupMenu menu;
    menu.addSectionHeader ("Quantise strength");

    for (const auto percent : { 100, 75, 50, 25 })
        menu.addItem (percent, String (percent) + "%", true, roundToInt (strength * 100.0) == percent);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (strengthButton), [this] (int result)
    {
        if (result > 0)
        {
            strength = result / 100.0;
            strengthButton.label = String (result) + "%";
            strengthButton.repaint();
        }
    });
}

bool PianoRoll::keyPressed (const KeyPress& key)
{
    if (! clip.isValid())
        return false;

    if (a.locked (false) && key != KeyPress::escapeKey)
        return false;   // (recording: the Studio's own handling says why, if the key was an edit)

    const auto mods = key.getModifiers();
    const auto code = key.getKeyCode();
    const auto letter = [&] (char c) { return code == c || code == CharacterFunctions::toUpperCase ((juce_wchar) c); };

    if (key == KeyPress::deleteKey || key == KeyPress::backspaceKey)   { deleteSelected(); return true; }
    if (mods.isCommandDown() && letter ('a'))                          { selectAll(); return true; }
    if (mods.isCommandDown() && letter ('d'))                          { duplicateSelected(); return true; }
    if (! mods.isCommandDown() && letter ('q'))                        { quantise(); return true; }

    if (! selected.isEmpty())
    {
        const auto octave = mods.isShiftDown() && ! drums ? 12 : 1;

        if (key.isKeyCode (KeyPress::leftKey))    { nudge (-1, 0); return true; }
        if (key.isKeyCode (KeyPress::rightKey))   { nudge (1, 0); return true; }
        if (key.isKeyCode (KeyPress::upKey))      { nudge (0, -octave); return true; }
        if (key.isKeyCode (KeyPress::downKey))    { nudge (0, octave); return true; }
    }

    if (key == KeyPress::escapeKey)
    {
        if (! selected.isEmpty() || selectedEvent.isValid())
        {
            select ({});
            selectedEvent = {};
            repaint();
        }
        else if (onClose != nullptr)
        {
            onClose();
        }

        return true;
    }

    return false;
}

var PianoRoll::describe()
{
    syncSelection();
    auto* root = new DynamicObject();
    root->setProperty ("clip", clipId);
    root->setProperty ("drums", drums);
    root->setProperty ("names", namesFrom);
    root->setProperty ("gridX", gridArea().getX());
    root->setProperty ("gridY", gridArea().getY());
    root->setProperty ("velocityY", velocityArea().getY());
    root->setProperty ("rowHeight", rowHeight);
    root->setProperty ("scrollY", scrollY);
    root->setProperty ("selected", selected.size());
    Array<var> list, lanes, rowList;

    root->setProperty ("count", (int) notes.size());

    for (const auto& n : notes)
    {
        if (list.size() >= 3000)
            break;   // (enough for a test to find its notes by; a long take would make this very large)

        const auto r = rectOf (n);
        auto* o = new DynamicObject();
        o->setProperty ("t", n.t);
        o->setProperty ("length", n.length);
        o->setProperty ("note", n.note);
        o->setProperty ("velocity", n.velocity);
        o->setProperty ("x", r.getX());
        o->setProperty ("y", r.getY());
        o->setProperty ("w", r.getWidth());
        o->setProperty ("selected", n.selected);
        list.add (var (o));
    }

    for (int i = 0; i < (int) eventLanes.size(); ++i)
    {
        auto* o = new DynamicObject();
        o->setProperty ("name", eventLanes[(size_t) i].name);
        o->setProperty ("y", eventArea (i).getY());
        Array<var> times;

        for (const auto& e : events)
            if (e.lane == i)
                times.add (e.t);

        o->setProperty ("t", times);
        lanes.add (var (o));
    }

    for (const auto note : rows)
    {
        const auto found = names.find (note);
        rowList.add (String (note) + (found != names.end() ? " " + found->second : String()));
    }

    root->setProperty ("notes", list);
    root->setProperty ("lanes", lanes);
    root->setProperty ("left", left);
    root->setProperty ("infoWidth", infoWidth());
    root->setProperty ("rulerY", stripHeight);
    root->setProperty ("closeButton", false);   // (the zone's bar has Close)
    auto* fields = new DynamicObject();

    for (const auto& d : detailRows)
        if (d.label.isNotEmpty())
        {
            auto* f = new DynamicObject();
            f->setProperty ("text", d.field != nullptr ? d.field->getText() : d.text);
            f->setProperty ("typed", d.field != nullptr);
            f->setProperty ("shown", ! d.labelArea.isEmpty());
            f->setProperty ("enabled", d.field == nullptr || d.field->isEnabled());
            f->setProperty ("rect", Array<var> { d.valueArea.getX(), d.valueArea.getY(), d.valueArea.getWidth(), d.valueArea.getHeight() });
            fields->setProperty (d.label, var (f));
        }

    root->setProperty ("fields", var (fields));
    root->setProperty ("rows", rowList);
    return var (root);
}

//==============================================================================
// THE RULER: the bar numbers over the notes (the timeline's own ruler can be far above)
void PianoRoll::setLeftWidth (int width)
{
    if (std::exchange (left, jmax (120, width)) != left)
    {
        resized();
        repaint();
    }
}

void PianoRoll::paintRuler (Graphics& g)
{
    const Rectangle<int> area (0, stripHeight, getWidth(), rulerHeight);
    g.setColour (pt::bg3);
    g.fillRect (area);
    g.setColour (pt::bg0);
    g.fillRect (area.withTop (area.getBottom() - 1));

    const auto time = area.withLeft (left).withWidth (jmax (0, a.viewWidth));
    Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (time);
    const auto lines = a.gridLines();
    const auto perBar = lines.samplesPerBeat * lines.beatsPerBar;

    if (perBar <= 0.0)
        return;

    // a number every bar where they fit, else every 2, 4, 8... bars; a beat tick where beats are 6 px apart
    const auto barPixels = perBar / a.samplesPerPixel();
    auto step = 1;

    while (barPixels * step < 30.0 && step < 1024)
        step *= 2;

    const auto beatPixels = lines.samplesPerBeat / a.samplesPerPixel();
    auto bar = jmax ((int64) 0, (int64) std::floor (a.scrollX / perBar));
    bar -= bar % step;
    const auto font = ui::font (10.0f);
    g.setFont (font);

    for (; (double) bar * perBar <= a.scrollX + (double) time.getWidth() * a.samplesPerPixel(); bar += step)
    {
        const auto x = time.getX() + roundToInt (a.xOf ((int64) std::llround ((double) bar * perBar)));
        g.setColour (pt::text3);
        g.fillRect (x, area.getY() + 2, 1, rulerHeight - 3);
        g.drawText (String (bar + 1), x + 3, area.getY(), 40, rulerHeight - 1, Justification::centredLeft, false);

        if (step == 1 && beatPixels >= 6.0)
        {
            g.setColour (pt::text3.withAlpha (0.6f));

            for (int beat = 1; beat < lines.beatsPerBar; ++beat)
                g.fillRect (time.getX() + roundToInt (a.xOf ((int64) std::llround (((double) bar * lines.beatsPerBar + beat) * lines.samplesPerBeat))),
                            area.getBottom() - 5, 1, 4);
        }
    }
}

//==============================================================================
// THE DETAILS DOWN THE LEFT: the clip's, and the selected notes' as typed fields
namespace
{
const char* const pitchNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
String pitchName (int note)   { return String (pitchNames[note % 12]) + String (note / 12 - 2); }   // (60 is C3, as the keyboard says)

std::optional<int> parsePitch (String text)
{
    text = text.trim();

    if (text.containsOnly ("0123456789"))
        return text.isNotEmpty() && text.getIntValue() <= 127 ? std::optional<int> (text.getIntValue()) : std::nullopt;

    const auto letter = String ("C D EF G A B").indexOf (text.substring (0, 1).toUpperCase());

    if (text.isEmpty() || letter < 0 || text[0] == ' ')
        return std::nullopt;

    auto rest = text.substring (1);
    auto pitch = letter;

    if (rest.startsWith ("#"))                               { ++pitch; rest = rest.substring (1); }
    else if (rest.startsWith ("b") && rest.length() > 1)    { --pitch; rest = rest.substring (1); }

    if (rest.isEmpty() || ! rest.trimCharactersAtStart ("-").containsOnly ("0123456789"))
        return std::nullopt;

    const auto note = (rest.getIntValue() + 2) * 12 + pitch;
    return isPositiveAndBelow (note, 128) ? std::optional<int> (note) : std::nullopt;
}

constexpr int64 ticksPerSixteenth = 240;
}

String PianoRoll::positionText (int64 songSample) const
{
    const auto lines = a.gridLines();
    const auto ticks = (int64) std::llround ((double) songSample / lines.samplesPerBeat * 4.0 * ticksPerSixteenth);
    const auto perBar = (int64) lines.beatsPerBar * 4 * ticksPerSixteenth;
    const auto inBar = ticks % perBar;
    const auto tick = inBar % ticksPerSixteenth;
    return String (ticks / perBar + 1) + "." + String (inBar / (4 * ticksPerSixteenth) + 1) + "." + String ((inBar / ticksPerSixteenth) % 4 + 1)
           + (tick != 0 ? "." + String (tick) : String());
}

String PianoRoll::lengthText (int64 samples) const
{
    const auto lines = a.gridLines();
    const auto ticks = (int64) std::llround ((double) samples / lines.samplesPerBeat * 4.0 * ticksPerSixteenth);
    const auto perBar = (int64) lines.beatsPerBar * 4 * ticksPerSixteenth;
    const auto inBar = ticks % perBar;
    const auto tick = inBar % ticksPerSixteenth;
    return String (ticks / perBar) + "." + String (inBar / (4 * ticksPerSixteenth)) + "." + String ((inBar / ticksPerSixteenth) % 4)
           + (tick != 0 ? "." + String (tick) : String());
}

namespace
{
std::optional<std::array<int64, 4>> partsOf (const String& text)
{
    auto parts = StringArray::fromTokens (text.trim(), ".", "");
    parts.removeEmptyStrings();

    if (parts.isEmpty() || parts.size() > 4)
        return std::nullopt;

    std::array<int64, 4> out { 0, 0, 0, 0 };

    for (int i = 0; i < parts.size(); ++i)
    {
        if (! parts[i].containsOnly ("0123456789"))
            return std::nullopt;

        out[(size_t) i] = parts[i].getLargeIntValue();
    }

    return out;
}
}

std::optional<int64> PianoRoll::parsePosition (const String& text) const
{
    const auto parts = partsOf (text);

    if (! parts || (*parts)[0] < 1)
        return std::nullopt;

    const auto p = *parts;
    const auto lines = a.gridLines();
    const auto ticks = (p[0] - 1) * lines.beatsPerBar * 4 * ticksPerSixteenth + jmax ((int64) 0, p[1] - 1) * 4 * ticksPerSixteenth
                       + jmax ((int64) 0, p[2] - 1) * ticksPerSixteenth + p[3];
    return (int64) std::llround ((double) ticks * lines.samplesPerBeat / (4.0 * ticksPerSixteenth));
}

std::optional<int64> PianoRoll::parseLength (const String& text) const
{
    const auto parts = partsOf (text);

    if (! parts)
        return std::nullopt;

    const auto p = *parts;
    const auto lines = a.gridLines();
    const auto ticks = p[0] * lines.beatsPerBar * 4 * ticksPerSixteenth + p[1] * 4 * ticksPerSixteenth + p[2] * ticksPerSixteenth + p[3];
    return ticks > 0 ? std::optional<int64> ((int64) std::llround ((double) ticks * lines.samplesPerBeat / (4.0 * ticksPerSixteenth))) : std::nullopt;
}

void PianoRoll::handleAsyncUpdate()
{
    updateFields();
}

void PianoRoll::updateFields()
{
    syncSelection();
    std::vector<const Note*> chosen;

    for (const auto& n : notes)
        if (n.selected)
            chosen.push_back (&n);

    const auto same = [&chosen] (auto get) { for (auto* n : chosen) if (get (*n) != get (*chosen.front())) return false; return true; };
    const auto put = [] (TextEditor& f, const String& text)
    {
        if (! f.hasKeyboardFocus (false))
            f.setText (text, false);
    };
    const auto any = ! chosen.empty();
    const auto editable = any && ! a.locked (false);
    put (clipField, textIn (clip, ids::name));
    clipField.setEnabled (clip.isValid() && ! a.locked (false));

    for (auto* f : { &pitchField, &startField, &lengthField, &velocityField })
        f->setEnabled (editable);

    if (! any)
    {
        for (auto* f : { &pitchField, &startField, &lengthField, &velocityField })
            put (*f, {});
    }
    else
    {
        const auto first = std::min_element (chosen.begin(), chosen.end(), [] (const Note* l, const Note* r) { return l->t < r->t; });
        put (pitchField, same ([] (const Note& n) { return n.note; }) ? (drums ? String (chosen.front()->note) : pitchName (chosen.front()->note)) : String ("multiple"));
        put (startField, positionText (origin() + (*first)->t));
        put (lengthField, same ([] (const Note& n) { return n.length; }) ? lengthText (chosen.front()->length) : String ("multiple"));
        put (velocityField, same ([] (const Note& n) { return n.velocity; }) ? String (chosen.front()->velocity) : String ("multiple"));
    }

    // what plays it, and the plain words between the fields
    playsThrough.clear();

    // (the same words as the track's header: TrackHeader::reading)
    const auto uid = textIn (track, ids::member);
    playsThrough = uid.isEmpty() ? String ("No plugin: it has no player, so it is silent") : String ("Silent: its player is not in the room");

    for (auto* m : a.engine.members)
        if (m->uid == uid && uid.isNotEmpty())
            playsThrough = m->plugin.has_value() ? m->name + String::fromUTF8 (" \xc2\xb7 ") + m->plugin->name : m->name + ": no plugin, so it is silent";

    const auto word = drums ? (chosen.size() == 1 ? "hit" : "hits") : (chosen.size() == 1 ? "note" : "notes");
    String piece;

    if (drums && any && same ([] (const Note& n) { return n.note; }))
        if (const auto found = names.find (chosen.front()->note); found != names.end())
            piece = found->second;

    detailRows.clear();
    const auto add = [this] (const String& label, TextEditor* field = nullptr, const String& text = {}) { detailRows.push_back ({ label, field, text, {}, {} }); };
    add ("Track", nullptr, textIn (track, ids::name));   // (Revision S1: drawn as a heading, the track's NAME and what it is)

    if (! drums)
    {
        add ("Plays through", nullptr, playsThrough);
        detailRows.back().wide = GlyphArrangement::getStringWidthInt (ui::font (12.0f), playsThrough) > infoWidth() - 14 - 78
                              || playsThrough.containsIgnoreCase ("silent");   // (a warning: across the column, orange)
    }

    add ("Clip", &clipField);

    add ({});   // (a line between the clip's and the selection's)
    add ("Selected", nullptr, any ? String ((int) chosen.size()) + " " + word : String ("none"));

    if (drums)
    {
        add ("Piece", nullptr, ! any ? String() : piece.isNotEmpty() ? piece : same ([] (const Note& n) { return n.note; }) ? "Note " + pitchField.getText() : String ("multiple"));
        add ("Velocity", &velocityField);
        add ("Start", &startField);
        add ("Length", &lengthField);
    }
    else
    {
        add ("Pitch", &pitchField);
        add ("Start", &startField);
        add ("Length", &lengthField);
        add ("Velocity", &velocityField);
    }

    layOutDetails();
    repaint (0, stripHeight, infoWidth(), getHeight() - stripHeight);
}

void PianoRoll::layOutDetails()
{
    // a row each, label then value; a kit's narrow column has the label above its value. Rows that do not fit are left out.
    const auto stacked = drums;
    const auto rowH = stacked ? 32 : 21, labelW = 74;
    auto y = stripHeight + 6;
    const auto bottom = getHeight() - 4;
    for (auto* f : { &clipField, &pitchField, &startField, &lengthField, &velocityField })
        f->setVisible (false);

    for (auto& d : detailRows)
    {
        if (d.label.isEmpty())   // the line
        {
            d.labelArea = { 8, y + 3, infoWidth() - 14, 1 };
            y += 8;
            continue;
        }

        const auto heading = d.label == "Track" && ! stacked;
        const Rectangle<int> row (8, y, infoWidth() - 14, heading ? 30 : d.wide ? 13 + 32 : rowH);
        y += row.getHeight();
        const auto fits = row.getBottom() <= bottom && clip.isValid();
        d.labelArea = stacked || d.wide ? row.withHeight (13) : row.withWidth (labelW);
        d.valueArea = d.wide ? row.withTrimmedTop (14)
                    : stacked ? row.withTrimmedTop (13).withHeight (18) : row.withTrimmedLeft (labelW + 4).withSizeKeepingCentre (row.getWidth() - labelW - 4, 19);

        if (! fits)
            d.labelArea = d.valueArea = {};

        if (d.field != nullptr)
        {
            d.field->setBounds (d.valueArea.withWidth (jmin (d.valueArea.getWidth(), d.field == &clipField ? 140 : 70)));
            d.field->setVisible (fits);
        }
    }
}

void PianoRoll::paintDetails (Graphics& g)
{
    const Rectangle<int> column (0, stripHeight, infoWidth(), getHeight() - stripHeight);
    g.setColour (pt::bg3);
    g.fillRect (column);
    g.setColour (pt::bg0);
    g.fillRect (column.getRight() - 1, column.getY(), 1, column.getHeight());

    for (const auto& d : detailRows)
    {
        if (d.labelArea.isEmpty())
            continue;

        if (d.label.isEmpty())
        {
            g.setColour (pt::line);
            g.fillRect (d.labelArea);
            continue;
        }

        if (d.label == "Track" && ! drums)   // the heading: the track's colour, its NAME, whose and what kind
        {
            const auto row = d.labelArea.getUnion (d.valueArea);
            g.setColour (look::colourOf (track));
            g.fillRect (row.getX(), row.getY() + 6, 3, 18);
            g.setColour (pt::text1);
            g.setFont (pt::font (14.0f, ui::Weight::bold).withExtraKerningFactor (0.05f));
            const auto name = d.text.toUpperCase();
            const auto w = jmin (row.getWidth() - 12, GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 2);
            g.drawText (name, row.withTrimmedLeft (11).withWidth (w), Justification::centredLeft, true);
            g.setColour (pt::text3);
            g.setFont (pt::font (12.0f));
            String who;

            for (auto* m : a.engine.members)
                if (m->uid == textIn (track, ids::member) && m->uid.isNotEmpty())
                    who = m->name + String::fromUTF8 (" \xc2\xb7 ");

            g.drawText (who + "MIDI", row.withTrimmedLeft (11 + w + 6), Justification::centredLeft, true);
            continue;
        }

        if (d.label == "Plays through" && d.text.containsIgnoreCase ("silent"))   // a warning, as on the track's header
        {
            const auto row = d.labelArea.getUnion (d.valueArea);
            g.setColour (pt::warn);
            g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) row.getX() + 4.0f, (float) row.getY() + 9.0f }));
            g.setFont (pt::font (12.5f, ui::Weight::medium));
            g.drawFittedText (d.text, row.withTrimmedLeft (13), Justification::topLeft, 3, 1.0f);
            continue;
        }

        g.setColour (pt::text3);
        g.setFont (ui::font (11.0f));
        g.drawText (d.label, d.labelArea, Justification::centredLeft, true);

        if (d.field == nullptr)
        {
            g.setColour (pt::text1);
            g.setFont (ui::font (12.0f));
            if (d.wide)   g.drawFittedText (d.text, d.valueArea, Justification::topLeft, 2, 1.0f);
            else          g.drawText (d.text, d.valueArea, Justification::centredLeft, true);
        }
    }
}

void PianoRoll::applyField (TextEditor& f)
{
    const auto text = f.getText().trim();

    if (! clip.isValid() || a.locked())
        return updateFields();

    if (&f == &clipField)
    {
        a.rename (clipId, text);
        return updateFields();
    }

    syncSelection();
    std::vector<Note> chosen;

    for (const auto& n : notes)
        if (n.selected)
            chosen.push_back (n);

    if (chosen.empty() || text.isEmpty() || text == "multiple")
        return updateFields();

    // each typed value is one undo step; a value that cannot be read changes nothing and says why
    const auto edit = [&] (const String& what, auto change)
    {
        a.project.beginEdit (what);

        for (auto n : chosen)
        {
            change (n);
            a.project.moveNote (n.node, n.t, n.length, n.note, n.velocity);
        }
    };

    if (&f == &pitchField)
    {
        if (const auto pitch = parsePitch (text))
            edit ("Set pitch", [p = *pitch] (Note& n) { n.note = p; });
        else
            a.say ("Type a pitch as a name (A#3) or a number from 0 to 127");
    }
    else if (&f == &velocityField)
    {
        if (text.containsOnly ("0123456789") && isPositiveAndBelow (text.getIntValue() - 1, 127))
            edit ("Set velocity", [v = text.getIntValue()] (Note& n) { n.velocity = v; });
        else
            a.say ("Velocity goes from 1 to 127");
    }
    else if (&f == &lengthField)
    {
        if (const auto length = parseLength (text))
            edit ("Set length", [l = jmax ((int64) 64, *length)] (Note& n) { n.length = l; });
        else
            a.say ("Type a length as bars.beats.sixteenths, such as 0.1.2");
    }
    else if (&f == &startField)
    {
        const auto first = std::min_element (chosen.begin(), chosen.end(), [] (const Note& l, const Note& r) { return l.t < r.t; })->t;

        if (const auto at = parsePosition (text); at && *at - origin() >= 0)
            edit ("Move notes", [by = *at - origin() - first] (Note& n) { n.t += by; });
        else
            a.say (at ? String ("That is before the clip's own start") : String ("Type where it starts as bar.beat.sixteenth, such as 10.1.1"));
    }

    updateFields();
}

bool PianoRoll::typeInto (const String& field, const String& text)
{
    auto* f = field == "clip" ? &clipField : field == "pitch" ? &pitchField : field == "start" ? &startField
            : field == "length" ? &lengthField : field == "velocity" ? &velocityField : nullptr;

    if (f == nullptr || ! f->isVisible() || ! f->isEnabled())
        return false;

    f->setText (text, false);
    applyField (*f);
    return true;
}
}
