#include "Arrange.h"

namespace studio
{
namespace
{
constexpr int smallestRow = 24;   // (look::stage4::trackSmall)

String countOf (int n, const char* one)
{
    return n == 1 ? String (one) : String (n) + " " + one + "s";
}
}

Arrange::Arrange (Engine& e)  : engine (e), daw (e.studio()), project (e.studio().project()), peaks (e.studio().formats())
{
    project.tree.addListener (this);
    peaks.onProgress = [this] { changed (content); };

    // (test copies: the test word "trackMix" comes through the same door as the headers and strips)
    daw.trackMixDoor = [this] (int trackId, const String& property, const var& value, bool sameGesture)
    {
        return Identifier::isValidIdentifier (property) && setTrackMix (trackId, Identifier (property), value, sameGesture);
    };
    daw.arrangeDoor = [this] (const var& command) { return testDoor (command); };
}

Arrange::~Arrange()
{
    daw.trackMixDoor = nullptr;
    daw.arrangeDoor = nullptr;
    project.tree.removeListener (this);
    cancelPendingUpdate();
}

void Arrange::changed (int what)
{
    if (onChange != nullptr)
        onChange (what);
}

//==============================================================================
// THE PROJECT CHANGING
void Arrange::valueTreePropertyChanged (ValueTree& tree, const Identifier&)   { treeChanged (tree.hasType (ids::TRACK) || tree.hasType (ids::PROJECT)); }
void Arrange::valueTreeChildAdded (ValueTree& parent, ValueTree&)             { treeChanged (parent.hasType (ids::PROJECT)); }
void Arrange::valueTreeChildRemoved (ValueTree& parent, ValueTree&, int)      { treeChanged (parent.hasType (ids::PROJECT)); }

void Arrange::valueTreeRedirected (ValueTree&)
{
    // another project
    peaks.clear();
    selected.clear();
    treeChanged (true);
}

void Arrange::treeChanged (bool trackListChanged)
{
    stale = true;
    tracksStale = tracksStale || trackListChanged;
    triggerAsyncUpdate();   // an edit changes many things at once: tell the screen once
}

void Arrange::handleAsyncUpdate()
{
    const auto what = content | status | (tracksStale ? tracks : 0);
    tracksStale = false;
    changed (what);
}

void Arrange::invalidate()
{
    stale = true;
}

//==============================================================================
// WHERE THE VIEW IS
int64 Arrange::timelineLength() const
{
    const auto furthest = jmax (project.length(), numberIn (project.tree, ids::loopEnd), daw.position());
    const auto screen = (int64) ((double) viewWidth * samplesPerPixel());
    return jmax (furthest + screen / 2, screen);   // always half a screen of room after the last thing
}

void Arrange::setZoom (double newPixelsPerSecond, double anchorX)
{
    const auto anchor = scrollX + anchorX * samplesPerPixel();
    pixelsPerSecond = jlimit (minZoom, maxZoom, newPixelsPerSecond);
    scrollX = jmax (leftEdge(), anchor - anchorX * samplesPerPixel());
    changed (view);
}

void Arrange::setScroll (double newScrollX, int newScrollY)
{
    newScrollX = jlimit (leftEdge(), jmax (leftEdge(), (double) timelineLength() - (double) viewWidth * samplesPerPixel() * 0.5), newScrollX);
    newScrollY = jlimit (0, jmax (0, contentHeight() - viewHeight + 40), newScrollY);

    if (! approximatelyEqual (newScrollX, scrollX) || newScrollY != scrollY)
    {
        scrollX = newScrollX;
        scrollY = newScrollY;
        changed (view);
    }
}

void Arrange::setHeightScale (double scale)
{
    scale = jlimit (0.4, 3.0, scale);

    if (! approximatelyEqual (scale, heightScale))
    {
        heightScale = scale;
        stale = true;
        changed (view | tracks);
        setScroll (scrollX, scrollY);
    }
}

void Arrange::zoomToRange (int64 from, int64 to)
{
    if (to <= from || viewWidth <= 0)
        return;

    // a little air either side
    pixelsPerSecond = jlimit (minZoom, maxZoom, (double) viewWidth * 0.94 / ((double) (to - from) / rate()));
    scrollX = jmax (leftEdge(), (double) from - (double) viewWidth * 0.03 * samplesPerPixel());
    changed (view);
}

void Arrange::zoomToFit()
{
    const auto eightBars = (int64) (project.samplesPerBeat() * project.beatsPerBar() * 8.0);
    zoomToRange (0, jmax (project.length(), eightBars));
}

void Arrange::zoomToSelection()
{
    const auto range = selectedRange();

    if (range.second > range.first)
        zoomToRange (range.first, range.second);
    else
        zoomToFit();
}

void Arrange::reveal (int64 sample)
{
    const auto x = xOf (sample);

    if (x < 0.0 || x > (double) viewWidth)
        setScroll ((double) sample - (double) viewWidth * 0.25 * samplesPerPixel(), scrollY);
}

std::pair<int64, int64> Arrange::loopShown() const
{
    return loopPreview ? *loopPreview : std::make_pair (numberIn (project.tree, ids::loopStart), numberIn (project.tree, ids::loopEnd));
}

std::pair<int64, int64> Arrange::punchShown() const
{
    return punchPreview ? *punchPreview : std::make_pair (daw.punchStart(), daw.punchEnd());
}

//==============================================================================
// THE GRID
Arrange::Grid Arrange::gridInForce() const
{
    if (grid != Grid::automatic)
        return grid;

    const auto pixelsPerBeat = project.samplesPerBeat() / samplesPerPixel();
    const auto& choices = gridChoices();

    for (auto g = choices.rbegin(); g != choices.rend(); ++g)   // (finest first)
        if (pixelsPerBeat * gridBeats (*g) >= 12.0)
            return *g;

    return Grid::bar;
}

double Arrange::gridBeats (Grid g) const
{
    switch (g == Grid::automatic ? gridInForce() : g)
    {
        case Grid::bar:        return (double) jmax (1, project.beatsPerBar());
        case Grid::beat:       return 1.0;
        case Grid::half:       return 0.5;
        case Grid::quarter:    return 0.25;
        case Grid::eighth:     return 0.125;
        case Grid::sixteenth:  return 0.0625;
        case Grid::automatic:  break;
    }

    return 1.0;
}

const std::vector<Arrange::Grid>& Arrange::gridChoices()
{
    static const std::vector<Grid> choices { Grid::bar, Grid::beat, Grid::half, Grid::quarter, Grid::eighth, Grid::sixteenth };
    return choices;
}

int64 Arrange::snapped (int64 position, bool bypass) const
{
    if (! snapOn || bypass)
        return jmax ((int64) 0, position);

    return project.snapToBeat (position, gridBeats (grid));
}

int64 Arrange::snapToGridBefore (int64 position, bool bypass) const
{
    position = jmax ((int64) 0, position);

    if (! snapOn || bypass)
        return position;

    const auto step = project.samplesPerBeat() * gridBeats (grid);
    return step >= 1.0 ? (int64) std::llround (std::floor (((double) position + 0.5) / step) * step) : position;
}

String Arrange::gridName (Grid g)
{
    // Named by the note, as musicians say it (the owner: "quarter note divisions"). A song's beat is always a
    // quarter note (a song has beats per bar only, x/4: Engine gives the plugins x/4 too), so the beat is "1/4 note".
    // Were a song ever to have another beat (6/8), these would have to follow it.
    switch (g)
    {
        case Grid::automatic:  return "Auto";
        case Grid::bar:        return "Bar";
        case Grid::beat:       return "1/4 note";
        case Grid::half:       return "1/8 note";
        case Grid::quarter:    return "1/16 note";
        case Grid::eighth:     return "1/32 note";
        case Grid::sixteenth:  return "1/64 note";
    }

    return {};
}

Arrange::GridLines Arrange::gridLines() const
{
    GridLines lines;
    lines.samplesPerBeat = project.samplesPerBeat();
    lines.beatsPerBar = project.beatsPerBar();
    const auto pixelsPerBeat = lines.samplesPerBeat / samplesPerPixel();
    const auto pixelsPerBar = pixelsPerBeat * lines.beatsPerBar;

    while (pixelsPerBar * lines.barStep < 46.0 && lines.barStep < (1 << 20))
        lines.barStep *= 2;

    lines.beats = pixelsPerBeat >= 13.0;
    return lines;
}

//==============================================================================
// THE PROJECT, LAID OUT
const std::vector<TrackRow>& Arrange::rows()
{
    if (stale)
        layOut();

    return laidOut;
}

const TrackRow* Arrange::masterRow()
{
    if (stale)
        layOut();

    return laidMaster ? &*laidMaster : nullptr;
}

int Arrange::contentHeight()
{
    const auto& all = rows();
    return all.empty() ? 0 : all.back().y + all.back().height;
}

int Arrange::rowAt (int y)
{
    const auto& all = rows();

    for (size_t i = 0; i < all.size(); ++i)
        if (y + scrollY >= all[i].y && y + scrollY < all[i].y + all[i].height)
            return (int) i;

    return -1;
}

const ClipBox* Arrange::find (int clipId, int* rowIndex)
{
    const auto& all = rows();

    for (size_t r = 0; r < all.size(); ++r)
        for (const auto& clip : all[r].clips)
            if (clip.id == clipId)
            {
                if (rowIndex != nullptr)
                    *rowIndex = (int) r;

                return &clip;
            }

    return nullptr;
}

void Arrange::layOut()
{
    stale = false;
    laidOut.clear();
    laidMaster.reset();
    auto anySolo = false;

    for (const auto& track : project.tree)
        anySolo = anySolo || (track.hasType (ids::TRACK) && flagIn (track, ids::solo));

    const auto hasFolder = project.folder() != File();
    std::set<int> stillThere;
    auto y = 0;

    // folders: which are open, muted or soloed, and where each one's row is, for the tracks inside to add to
    //          (a folder inside another takes on what the outer one says: closed, muted, soloed)
    struct FolderState { bool open = true, mute = false, solo = false; int row = -1; int parent = 0; int depth = 0; bool shown = true; };
    std::map<int, FolderState> folders;
    const auto bandFolder = daw.bandFolder (false);
    const auto bandFolderId = (int) numberIn (bandFolder, ids::id);
    const auto chosenTake = project.chosenBandTake();
    const auto chosenId = (int) numberIn (chosenTake, ids::id);
    const auto leftOut = project.leftOutOf (chosenTake);

    for (const auto& track : project.tree)
        if (track.hasType (ids::TRACK) && textIn (track, ids::kind) == "folder")
        {
            folders[(int) numberIn (track, ids::id)] = { ! track.hasProperty (ids::open) || flagIn (track, ids::open), flagIn (track, ids::mute), flagIn (track, ids::solo), -1,
                                                         (int) numberIn (track, ids::parent) };
            anySolo = anySolo || flagIn (track, ids::solo);
        }

    for (const auto& track : project.tree)   // (in order: an outer folder always comes before those inside it)
        if (track.hasType (ids::TRACK) && textIn (track, ids::kind) == "folder")
        {
            auto& state = folders[(int) numberIn (track, ids::id)];

            if (const auto outer = folders.find (state.parent); state.parent != 0 && outer != folders.end() && &outer->second != &state)
            {
                state.depth = outer->second.depth + 1;
                state.shown = outer->second.shown && outer->second.open;
                state.mute = state.mute || outer->second.mute;
                state.solo = state.solo || outer->second.solo;
            }
        }

    for (const auto& track : project.tree)
    {
        if (! track.hasType (ids::TRACK))
            continue;

        TrackRow row;
        row.node = track;
        row.id = (int) numberIn (track, ids::id);
        row.midi = textIn (track, ids::kind) == "midi";
        row.folder = textIn (track, ids::kind) == "folder";
        row.dry = ! row.midi && ! row.folder && textIn (track, ids::source) == "dry";
        row.armed = flagIn (track, ids::armed);
        row.doubled = project.isDoubled (track);
        row.master = project.isMaster (track);

        // a copy (dry or MIDI) beside its wet track: soloed with it (Studio's solo rule), and while folded not a row
        const auto wet = project.wetOf (track);
        const auto soloedToo = wet.isValid() && flagIn (wet, ids::solo);

        if (wet.isValid())
        {
            row.wetId = (int) numberIn (wet, ids::id);

            if (! project.copyShown (wet))
                continue;
        }

        if (const auto copy = project.copyOf (track); copy.isValid())
        {
            row.copyId = (int) numberIn (copy, ids::id);
            row.copyMidi = textIn (copy, ids::kind) == "midi";
            row.copyShown = project.copyShown (track);
            row.copyPlaying = flagIn (track, ids::mute) && ! flagIn (copy, ids::mute);
        }

        row.audible = ! flagIn (track, ids::mute) && (! anySolo || flagIn (track, ids::solo) || soloedToo);
        row.colour = look::colourOf (track);
        row.y = y;
        row.height = jmax (smallestRow, roundToInt ((double) jmax ((int64) 8, numberIn (track, ids::height)) * heightScale));

        if (row.folder)
        {
            // a folder's own row: a line of its own, with a picture of what is inside. It is slim while it is open.
            row.band = track == bandFolder;
            const auto state = folders[row.id];
            row.open = state.open;
            row.depth = state.depth;
            row.folderId = state.depth > 0 ? state.parent : 0;

            if (! state.shown)
                continue;   // (inside a closed folder)

            row.colour = row.band ? pt::text2 : pt::text3;
            row.height = row.open ? (row.band ? 64 : 34) : jmax (row.band ? 64 : 48, row.height);   // (the band's has a second line: which take is heard)
            row.laneHeight = row.height;
            folders[row.id].row = (int) laidOut.size();
            y += row.height;
            laidOut.push_back (std::move (row));
            continue;
        }

        if (const auto found = folders.find ((int) numberIn (track, ids::parent)); found != folders.end() && numberIn (track, ids::parent) != 0)
        {
            row.depth = found->second.depth + 1;
            row.folderId = found->first;
            row.audible = ! flagIn (track, ids::mute) && ! found->second.mute && (! anySolo || flagIn (track, ids::solo) || found->second.solo || soloedToo);
        }

        // in the band's folder, with nothing of the chosen band take: says so, and why if the take knows
        if (chosenId != 0 && bandFolderId != 0 && project.isInside (track, bandFolder))
        {
            auto has = false;

            for (const auto& clip : track)
                has = has || (clip.hasType (ids::CLIP) && (int) numberIn (clip, ids::pass) == chosenId);

            if (! has)
            {
                row.notIn = textIn (chosenTake, ids::name);

                for (const auto& out : leftOut)
                    if (out.member == textIn (track, ids::member))
                        row.notInWhy = out.why;
            }
        }

        row.laneHeight = row.height;

        std::vector<ClipBox> all;

        for (const auto& node : track)
        {
            if (! node.hasType (ids::CLIP))
                continue;

            ClipBox clip;
            clip.node = node;
            clip.id = (int) numberIn (node, ids::id);
            clip.start = numberIn (node, ids::start);
            clip.length = jmax ((int64) 1, numberIn (node, ids::length));
            clip.offset = numberIn (node, ids::offset);
            clip.fadeIn = numberIn (node, ids::fadeIn);
            clip.fadeOut = numberIn (node, ids::fadeOut);
            clip.gainDb = (double) node.getProperty (ids::gainDb);
            clip.mute = flagIn (node, ids::mute);
            clip.doubled = flagIn (node, ids::doubled);
            clip.takeGroup = (int) numberIn (node, ids::take);
            clip.name = textIn (node, ids::name);
            clip.file = textIn (node, ids::file);
            clip.adds = flagIn (node, ids::adds);

            for (const auto& gap : node)
                if (gap.hasType (ids::GAP))
                    clip.gaps.push_back ({ clip.start + numberIn (gap, ids::from) - clip.offset, clip.start + numberIn (gap, ids::to) - clip.offset, numberIn (gap, ids::fadeIn) });

            if (row.midi)
            {
                clip.lowestNote = 127;
                clip.highestNote = 0;

                for (const auto& child : node)
                    if (child.hasType (ids::NOTE))
                    {
                        NoteBox note;
                        note.t = numberIn (child, ids::t);
                        note.length = numberIn (child, ids::length);
                        note.note = (int) numberIn (child, ids::note);
                        note.velocity = (int) numberIn (child, ids::velocity);
                        clip.lowestNote = jmin (clip.lowestNote, note.note);
                        clip.highestNote = jmax (clip.highestNote, note.note);
                        clip.notes.push_back (note);
                    }

                std::sort (clip.notes.begin(), clip.notes.end(), [] (const NoteBox& l, const NoteBox& r) { return l.t < r.t; });

                if (clip.notes.empty())
                {
                    clip.lowestNote = 48;
                    clip.highestNote = 72;
                }

                if (clip.name.isEmpty())
                    clip.name = "MIDI";
            }
            else
            {
                if (hasFolder && clip.file.isNotEmpty())
                    clip.peaks = peaks.get (project.mediaFile (clip.file));

                if (clip.name.isEmpty())
                    clip.name = File::createLegalFileName (clip.file).upToLastOccurrenceOf (".", false, false);
            }

            all.push_back (std::move (clip));
        }

        // A take that is muted while another of its group sounds over it lies beneath that one, out of sight.
        for (auto& clip : all)
        {
            auto hidden = false;

            if (clip.mute && clip.takeGroup > 0)
                for (const auto& other : all)
                    if (other.id != clip.id && other.takeGroup == clip.takeGroup && ! other.mute
                        && other.start < clip.end() && other.end() > clip.start)
                    {
                        hidden = true;
                        break;
                    }

            (hidden ? row.beneath : row.clips).push_back (clip);
        }

        // Which recording pass each piece of a take group came from. Recording again over a stretch makes a new
        // pass; cutting a pass up for comping leaves its pieces in the same pass. Audio pieces of one pass share
        // a recording file. MIDI pieces have no file, so they are sorted into as few passes as will hold them
        // without two pieces of one pass overlapping.
        {
            std::vector<ClipBox*> grouped;

            for (auto* list : { &row.clips, &row.beneath })
                for (auto& clip : *list)
                {
                    clip.heard = list == &row.clips;

                    if (clip.takeGroup > 0)
                        grouped.push_back (&clip);
                }

            std::sort (grouped.begin(), grouped.end(), [] (const ClipBox* l, const ClipBox* r) { return l->id < r->id; });
            std::map<int, StringArray> keysOf;                                       // by take group, oldest pass first
            std::map<int, std::vector<std::vector<std::pair<int64, int64>>>> packed;  // midi: what each pass holds so far

            for (auto* clip : grouped)
            {
                auto key = clip->file;

                if (row.midi)
                {
                    auto& passes = packed[clip->takeGroup];
                    size_t index = 0;

                    for (; index < passes.size(); ++index)
                    {
                        auto clash = false;

                        for (const auto& held : passes[index])
                            clash = clash || (held.first < clip->end() - compFade * 2 && held.second > clip->start + compFade * 2);

                        if (! clash)
                            break;
                    }

                    if (index == passes.size())
                        passes.push_back ({});

                    passes[index].push_back ({ clip->start, clip->end() });
                    key = String ((int) index);
                }

                auto& keys = keysOf[clip->takeGroup];
                keys.addIfNotAlreadyThere (key);
                clip->pass = keys.indexOf (key) + 1;
            }

            size_t most = 0;

            for (auto* clip : grouped)
            {
                if (keysOf[clip->takeGroup].size() < 2)
                    clip->pass = 0;   // never recorded over: not a take of anything

                most = jmax (most, (size_t) clip->pass);
            }

            row.takes.resize (most);
            const auto trackName = textIn (track, ids::name);

            for (auto* clip : grouped)
                if (clip->pass > 0)
                {
                    auto& take = row.takes[(size_t) clip->pass - 1];
                    take.number = clip->pass;
                    const auto given = textIn (clip->node, ids::name);

                    if (take.name.isEmpty() && given.isNotEmpty() && given != trackName && clip->file.upToLastOccurrenceOf (".", false, false) != given)
                        take.name = given;
                }

            // what lies under each clip that is seen
            for (auto& clip : row.clips)
            {
                clip.takes.add (clip.id);
                std::set<int> passes { clip.pass };

                if (clip.takeGroup > 0)
                    for (const auto& other : row.beneath)
                        if (other.takeGroup == clip.takeGroup && other.start < clip.end() - compFade * 2 && other.end() > clip.start + compFade * 2)
                        {
                            clip.takes.add (other.id);
                            passes.insert (other.pass);
                        }

                clip.takes.sort();   // ids are given out in order, so this is oldest first
                clip.takeDepth = (int) passes.size();
                stillThere.insert (clip.id);
            }

            for (auto* clip : grouped)
                if (clip->pass > 0)
                    row.takes[(size_t) clip->pass - 1].pieces.push_back (*clip);
        }

        // the lanes open beneath the clips: takes (newest on top), then volume, then pan
        if (takesOpen.count (row.id) != 0)
            for (auto pass = (int) row.takes.size(); pass >= 1; --pass)
            {
                row.subs.push_back ({ SubLane::Kind::take, row.height, 38, pass });
                row.height += 38;
            }

        if (const auto found = automationOpen.find (row.id); found != automationOpen.end())
            for (const auto pan : { false, true })
                if ((found->second & (pan ? 2 : 1)) != 0)
                {
                    row.subs.push_back ({ pan ? SubLane::Kind::pan : SubLane::Kind::gain, row.height, 58, 0 });
                    row.height += 58;
                }

        std::sort (row.clips.begin(), row.clips.end(), [] (const ClipBox& l, const ClipBox& r) { return l.start < r.start; });

        if (row.folderId != 0)
        {
            // what its folder shows of it; and while the folder is closed, that is all that is shown of it
            const auto& state = folders[row.folderId];

            for (auto id = row.folderId; id != 0;)   // (its folder, and every folder that one is in)
            {
                const auto& above = folders[id];

                if (isPositiveAndBelow (above.row, (int) laidOut.size()))
                {
                    TrackRow::Inside mini;
                    mini.colour = row.colour;
                    mini.wetAudio = ! row.midi && ! row.dry;
                    mini.clips = row.clips;

                    for (auto& clip : mini.clips)
                        clip.notes.clear();

                    laidOut[(size_t) above.row].inside.push_back (std::move (mini));
                }

                id = above.depth > 0 ? above.parent : 0;
            }

            if (! state.open || ! state.shown)
            {
                for (const auto& clip : row.clips)
                    stillThere.erase (clip.id);   // (out of sight: it can't stay selected)

                continue;
            }
        }

        if (row.master)   // (pinned at the foot by whoever draws it: not one of the rows)
        {
            row.y = 0;
            laidMaster = std::move (row);
            continue;
        }

        y += row.height;
        laidOut.push_back (std::move (row));
    }

    // forget selected clips that are gone (deleted, undone, or now lying beneath another take)
    for (auto it = selected.begin(); it != selected.end();)
        it = stillThere.count (*it) != 0 ? std::next (it) : selected.erase (it);
}

//==============================================================================
// SELECTION
void Arrange::select (std::set<int> clipIds)
{
    if (clipIds != selected)
    {
        selected = std::move (clipIds);
        changed (selection);
    }
}

void Arrange::selectAll()
{
    std::set<int> all;

    for (const auto& row : rows())
        for (const auto& clip : row.clips)
            all.insert (clip.id);

    select (std::move (all));
}

std::pair<int64, int64> Arrange::selectedRange()
{
    int64 from = std::numeric_limits<int64>::max(), to = 0;

    for (const auto& row : rows())
        for (const auto& clip : row.clips)
            if (selected.count (clip.id) != 0)
            {
                from = jmin (from, clip.start);
                to = jmax (to, clip.end());
            }

    return to > from ? std::make_pair (from, to) : std::make_pair ((int64) 0, (int64) 0);
}

Array<ValueTree> Arrange::selectedNodes (bool withTakesBeneath)
{
    Array<ValueTree> nodes;

    for (const auto& row : rows())
        for (const auto& clip : row.clips)
            if (selected.count (clip.id) != 0)
            {
                nodes.add (clip.node);

                if (withTakesBeneath)
                    for (const auto& other : row.beneath)
                        if (clip.takes.contains (other.id))
                            nodes.add (other.node);
            }

    return nodes;
}

bool Arrange::locked (bool tell)
{
    // While a take is being recorded (or counted in) the project is not to be edited: an edit, or an undo,
    // could take away the very tracks and clips the recording is being written to.
    if (! (daw.isRecording() || daw.isCountingIn()))
        return false;

    if (tell)
        say ("Not while recording: press Stop first.");

    return true;
}

bool Arrange::fixedSelected()
{
    // A separated song's clips move together (Project::whyFixed): until they can be moved as one, none of them is moved,
    // trimmed or split alone, and the help line says why. Nothing is begun, so no empty undo step is left.
    for (const auto& id : selected)
        if (const auto why = project.whyFixed (project.clipWithId (id)); why.isNotEmpty())
        {
            say (why);
            return true;
        }

    return false;
}

void Arrange::say (const String& text)
{
    statusText = text;
    changed (status);
}

bool Arrange::setTrackMix (int trackId, const Identifier& property, const var& value, bool sameGesture)
{
    // (Never asks locked(): see Arrange.h. Everything that could refuse is settled before an undo step is begun,
    //  so a refusal leaves the undo history as it was: a band take's tracks, made a moment ago, still join their take.)
    const auto track = project.trackWithId (trackId);
    const auto level = property == ids::gainDb, pan = property == ids::pan;
    const auto mute = property == ids::mute, solo = property == ids::solo;

    if (! track.isValid() || ! (level || pan || mute || solo))
        return false;

    if (level || pan)
    {
        const auto number = value.isInt() || value.isInt64() || (value.isDouble() && std::isfinite ((double) value));

        if (! number || textIn (track, ids::kind) == "folder")   // (a folder has no sound of its own)
            return false;

        // (the project keeps a level and a pan within its own limits: what it is given is compared as given)
        if (track.hasProperty (property) && exactlyEqual ((double) track.getProperty (property), pan ? jlimit (-1.0, 1.0, (double) value) : (double) value))
            return true;
    }
    else
    {
        if (! (value.isBool() || value.isInt() || value.isInt64()))
            return false;

        if (flagIn (track, property) == (bool) value)
            return true;
    }

    const String edit (level ? "Track level" : pan ? "Track pan"
                       : mute ? ((bool) value ? "Mute track" : "Unmute track") : ((bool) value ? "Solo track" : "Unsolo track"));

    // A later step of the same drag joins the step the drag began, as long as that is still the open one.
    const auto joins = sameGesture && (level || pan) && gestureTrack == trackId && gestureProperty == property
                       && gestureEdit == edit && project.undo.getCurrentTransactionName() == edit
                       && project.undo.getNumActionsInCurrentTransaction() > 0;

    if (! joins)
        project.beginEdit (edit);

    if (! project.set (track, property, value))
        return false;

    gestureTrack = trackId;
    gestureProperty = property;
    gestureEdit = edit;

    if (level)      say ("Level " + look::decibels ((double) track.getProperty (ids::gainDb)));
    else if (pan)   say ("Pan " + look::panText ((double) track.getProperty (ids::pan)));

    return true;
}

//==============================================================================
// EDITS
void Arrange::deleteSelected()
{
    if (locked())
        return;

    const auto count = (int) selected.size();
    const auto nodes = selectedNodes (true);   // a clip goes with the takes beneath it

    if (nodes.isEmpty())
        return;

    project.beginEdit ("Delete " + countOf (count, "clip"));

    for (const auto& node : nodes)
        project.removeClip (node);

    selected.clear();
    say ("Deleted " + countOf (count, "clip"));
}

void Arrange::duplicateSelected()
{
    if (locked())
        return;

    const auto range = selectedRange();
    const auto nodes = selectedNodes (false);

    if (nodes.isEmpty())
        return;

    // The copies follow straight on: at the next grid line after the selection ends.
    auto span = range.second - range.first;
    const auto next = snapped (range.second, false);

    if (next >= range.second && next - range.second < (int64) (project.samplesPerBeat() * project.beatsPerBar()))
        span = next - range.first;

    project.beginEdit ("Duplicate " + countOf (nodes.size(), "clip"));
    std::set<int> copies;

    for (const auto& node : nodes)
        copies.insert ((int) numberIn (project.duplicateClip (node, numberIn (node, ids::start) + span), ids::id));

    stale = true;
    selected = copies;
    say ("Duplicated " + countOf (nodes.size(), "clip"));
    changed (selection);
}

void Arrange::splitSelectedAt (int64 position)
{
    if (locked() || fixedSelected())
        return;

    struct Cut { ValueTree node; bool seen; };
    Array<Cut> cuts;

    for (const auto& row : rows())
        for (const auto& clip : row.clips)
            if (selected.count (clip.id) != 0 && position > clip.start && position < clip.end())
            {
                cuts.add ({ clip.node, true });

                for (const auto& other : row.beneath)   // the takes beneath are cut too, so each side can have its own take
                    if (clip.takes.contains (other.id) && position > other.start && position < other.end())
                        cuts.add ({ other.node, false });
            }

    if (cuts.isEmpty())
    {
        say (selected.empty() ? "Select a clip to split it" : "The selected clips are not under that point");
        return;
    }

    project.beginEdit ("Split");
    auto count = 0;

    for (const auto& cut : cuts)
    {
        const auto right = project.splitClip (cut.node, position);

        if (cut.seen && right.isValid())
        {
            selected.insert ((int) numberIn (right, ids::id));
            ++count;
        }
    }

    stale = true;
    say ("Split " + countOf (count, "clip") + " at " + project.barsBeats (position));
    changed (selection);
}

void Arrange::splitClipAt (int clipId, int64 position)
{
    if (selected.count (clipId) == 0)
        selected = { clipId };

    splitSelectedAt (position);
}

void Arrange::toggleMuteSelected()
{
    if (locked())
        return;

    const auto nodes = selectedNodes (false);

    if (nodes.isEmpty())
        return;

    auto anyHeard = false;

    for (const auto& node : nodes)
        anyHeard = anyHeard || ! flagIn (node, ids::mute);

    project.beginEdit (String (anyHeard ? "Mute " : "Unmute ") + countOf (nodes.size(), "clip"));

    for (const auto& node : nodes)
        project.set (node, ids::mute, anyHeard);

    say (String (anyHeard ? "Muted " : "Unmuted ") + countOf (nodes.size(), "clip"));
}

void Arrange::rename (int clipId, const String& newName)
{
    if (locked())
        return;

    if (const auto* clip = find (clipId); clip != nullptr && newName.trim().isNotEmpty() && newName.trim() != clip->name)
    {
        project.beginEdit ("Rename clip");
        project.set (clip->node, ids::name, newName.trim());
    }
}

bool Arrange::canMoveRows (int rowDelta)
{
    if (rowDelta == 0)
        return true;

    const auto& all = rows();

    for (size_t r = 0; r < all.size(); ++r)
        for (const auto& clip : all[r].clips)
            if (selected.count (clip.id) != 0)
            {
                const auto target = (int) r + rowDelta;

                if (! isPositiveAndBelow (target, (int) all.size()) || all[(size_t) target].midi != all[r].midi)
                    return false;
            }

    return true;
}

void Arrange::moveSelected (int64 delta, int rowDelta, bool copy)
{
    if (locked() || fixedSelected())
        return;

    if (! canMoveRows (rowDelta))
        rowDelta = 0;

    struct Move { ValueTree node, toTrack; int64 start; bool seen; };
    Array<Move> moves;
    const auto& all = rows();
    int64 earliest = std::numeric_limits<int64>::max();

    for (size_t r = 0; r < all.size(); ++r)
        for (const auto& clip : all[r].clips)
            if (selected.count (clip.id) != 0)
            {
                const auto target = all[(size_t) ((int) r + rowDelta)].node;
                moves.add ({ clip.node, target, clip.start, true });
                earliest = jmin (earliest, clip.start);

                if (! copy)
                    for (const auto& other : all[r].beneath)   // its other takes stay beneath it
                        if (clip.takes.contains (other.id))
                            moves.add ({ other.node, target, other.start, false });
            }

    if (moves.isEmpty())
        return;

    delta = jmax (delta, -earliest);   // nothing before the start of the timeline

    if (delta == 0 && rowDelta == 0 && ! copy)
        return;

    const auto count = (int) selected.size();
    project.beginEdit (String (copy ? "Copy " : "Move ") + countOf (count, "clip"));
    std::set<int> copies;

    for (const auto& move : moves)
    {
        if (copy)
        {
            const auto made = project.duplicateClip (move.node, move.start + delta);
            project.moveClip (made, move.start + delta, move.toTrack);
            copies.insert ((int) numberIn (made, ids::id));
        }
        else
        {
            project.moveClip (move.node, move.start + delta, move.toTrack);
        }
    }

    if (copy)
    {
        stale = true;
        selected = copies;
        changed (selection);
    }

    say (String (copy ? "Copied " : "Moved ") + countOf (count, "clip"));
}

void Arrange::trimSelected (bool startEdge, int64 delta)
{
    if (locked() || fixedSelected())
        return;

    struct Trim { ValueTree node; int64 start, end; };
    Array<Trim> trims;

    for (const auto& row : rows())
        for (const auto& clip : row.clips)
            if (selected.count (clip.id) != 0)
                trims.add ({ clip.node, clip.start, clip.end() });

    if (trims.isEmpty() || delta == 0)
        return;

    project.beginEdit ("Trim " + countOf (trims.size(), "clip"));

    for (const auto& trim : trims)
        project.trimClip (trim.node, startEdge ? jmax ((int64) 0, trim.start + delta) : trim.start, startEdge ? trim.end : trim.end + delta);

    say ("Trimmed " + countOf (trims.size(), "clip"));
}

void Arrange::fadeSelected (bool fadeIn, int64 length)
{
    if (locked())
        return;

    struct Fade { ValueTree node; int64 in, out; };
    Array<Fade> fades;

    for (const auto& row : rows())
        if (! row.midi)
            for (const auto& clip : row.clips)
                if (selected.count (clip.id) != 0)
                    fades.add ({ clip.node, clip.fadeIn, clip.fadeOut });

    if (fades.isEmpty())
        return;

    project.beginEdit (fadeIn ? "Fade in" : "Fade out");

    for (const auto& fade : fades)
        project.setFades (fade.node, fadeIn ? jmax ((int64) 0, length) : fade.in, fadeIn ? fade.out : jmax ((int64) 0, length));

    say (String (fadeIn ? "Fade in " : "Fade out ") + String ((double) length / rate(), 2) + " s");
}

void Arrange::removeFadesOfSelected()
{
    if (locked())
        return;

    const auto nodes = selectedNodes (false);

    if (nodes.isEmpty())
        return;

    project.beginEdit ("Remove fades");

    for (const auto& node : nodes)
        project.setFades (node, 0, 0);
}

void Arrange::changeGainOfSelected (double deltaDb)
{
    if (locked())
        return;

    const auto nodes = selectedNodes (false);

    if (nodes.isEmpty() || approximatelyEqual (deltaDb, 0.0))
        return;

    project.beginEdit ("Clip gain");

    for (const auto& node : nodes)
        project.set (node, ids::gainDb, jlimit (-60.0, 24.0, (double) node.getProperty (ids::gainDb) + deltaDb));

    say ("Clip gain " + (nodes.size() == 1 ? look::decibels ((double) nodes[0].getProperty (ids::gainDb))
                                           : String (deltaDb > 0.0 ? "+" : "") + String (deltaDb, 1) + " dB"));
}

void Arrange::resetGainOfSelected()
{
    if (locked())
        return;

    const auto nodes = selectedNodes (false);

    if (nodes.isEmpty())
        return;

    project.beginEdit ("Reset clip gain");

    for (const auto& node : nodes)
        project.set (node, ids::gainDb, 0.0);
}

void Arrange::chooseTake (int clipId)
{
    if (locked())
        return;

    const auto node = project.clipWithId (clipId);

    if (! node.isValid())
        return;

    project.beginEdit ("Choose take");
    project.chooseTake (node);
    stale = true;
    selected = { clipId };
    say ("Chose another take");
    changed (selection);
}

//==============================================================================
// CUT, COPY AND PASTE
String Arrange::songKey() const
{
    // (the song's folder; an unsaved song is told apart by when it was opened)
    return project.folder() != File() ? project.folder().getFullPathName() : "unsaved " + String (project.timesOpened());
}

void Arrange::copySelected()
{
    const auto nodes = selectedNodes (false);

    if (nodes.isEmpty())
    {
        say ("Select a clip to copy it");
        return;
    }

    clipboard = {};
    clipboard.song = songKey();
    clipboard.earliest = std::numeric_limits<int64>::max();

    for (const auto& node : nodes)
    {
        clipboard.clips.add (node.createCopy());
        clipboard.tracks.add ((int) numberIn (node.getParent(), ids::id));
        clipboard.earliest = jmin (clipboard.earliest, numberIn (node, ids::start));
    }

    say ("Copied " + countOf (nodes.size(), "clip"));
}

void Arrange::cutSelected()
{
    if (locked())
        return;

    const auto count = (int) selected.size();

    if (count == 0)
    {
        say ("Select a clip to cut it");
        return;
    }

    copySelected();
    const auto nodes = selectedNodes (true);   // (a clip goes with the takes beneath it, as Delete does)
    project.beginEdit ("Cut " + countOf (count, "clip"));

    for (const auto& node : nodes)
        project.removeClip (node);

    selected.clear();
    say ("Cut " + countOf (count, "clip"));
}

bool Arrange::canPaste() const
{
    return ! clipboard.clips.isEmpty() && clipboard.song == songKey();
}

void Arrange::pasteAt (int64 position)
{
    if (locked())
        return;

    if (clipboard.clips.isEmpty())
    {
        say ("Nothing to paste: copy a clip first");
        return;
    }

    if (clipboard.song != songKey())
    {
        say ("Clips can only be pasted into the song they were copied from");
        return;
    }

    // where each goes: its own track, or the chosen track when they all came from one track of that kind
    auto oneTrack = true;

    for (const auto id : clipboard.tracks)
        oneTrack = oneTrack && id == clipboard.tracks.getFirst();

    const auto chosen = project.trackWithId (selectedTrack);
    const auto midiOf = [] (const ValueTree& t) { return textIn (t, ids::kind) == "midi"; };
    const auto clipsAreMidi = ! clipboard.clips.getFirst().hasProperty (ids::file);   // (an audio clip has its recording's file)
    const auto useChosen = oneTrack && chosen.isValid() && textIn (chosen, ids::kind) != "folder" && ! project.isBus (chosen)
                           && midiOf (chosen) == clipsAreMidi;

    Array<std::pair<ValueTree, ValueTree>> places;   // (clip, onto)

    for (int i = 0; i < clipboard.clips.size(); ++i)
    {
        const auto onto = useChosen ? chosen : project.trackWithId (clipboard.tracks[i]);

        if (onto.isValid())
            places.add ({ clipboard.clips[i], onto });
    }

    if (places.isEmpty())
    {
        say ("The tracks those clips came from are gone");
        return;
    }

    project.beginEdit ("Paste " + countOf (places.size(), "clip"));
    std::set<int> made;
    position = jmax ((int64) 0, position);

    for (const auto& [clip, onto] : places)
    {
        auto copy = clip.createCopy();
        copy.setProperty (ids::start, position + numberIn (clip, ids::start) - clipboard.earliest, nullptr);
        copy.setProperty (ids::mute, false, nullptr);
        copy.removeProperty (ids::pass, nullptr);   // (no band take: it was not recorded in one)

        // (a new clip of its own: new id and take group, added as one more clip on that track; Project keeps it in its file)
        const auto isMidi = midiOf (onto);
        auto added = isMidi ? project.addMidiClip (onto, numberIn (copy, ids::start), numberIn (copy, ids::length))
                            : project.addAudioClip (onto, textIn (copy, ids::file), numberIn (copy, ids::start), numberIn (copy, ids::length), numberIn (copy, ids::offset));

        if (! added.isValid())
            continue;

        for (const auto* property : { &ids::name, &ids::gainDb, &ids::fadeIn, &ids::fadeOut, &ids::doubled })
            if (copy.hasProperty (*property))
                added.setProperty (*property, copy.getProperty (*property), &project.undo);

        if (isMidi)   // (how much of its own start is trimmed: its notes keep their place in it)
            added.setProperty (ids::offset, numberIn (copy, ids::offset), &project.undo);

        for (const auto& child : copy)   // (a MIDI clip's notes and the rest, in its own time)
            added.appendChild (child.createCopy(), &project.undo);

        made.insert ((int) numberIn (added, ids::id));
    }

    stale = true;
    selected = made;
    say ("Pasted " + countOf ((int) made.size(), "clip") + " at " + project.barsBeats (position));
    changed (selection);
}

//==============================================================================
// ONE TAKE HEARD ALONE
void Arrange::auditionTake (int trackId, int pass)
{
    for (const auto& row : rows())
        if (row.id == trackId && isPositiveAndBelow (pass - 1, (int) row.takes.size()))
        {
            Array<int> clips;

            for (const auto& piece : row.takes[(size_t) pass - 1].pieces)
                clips.add (piece.id);

            if (daw.auditionTake (trackId, clips))
            {
                auditionPass = pass;
                say ("Hearing take " + String (pass) + " alone");
                changed (status);   // (what draws it hears of it here: the take lanes' play buttons)
            }

            return;
        }
}

void Arrange::endAudition()
{
    const auto was = daw.auditionedTrack() != 0;
    auditionPass = 0;
    daw.endAudition();

    if (was)
        changed (status);
}

std::pair<int, int> Arrange::audition() const
{
    const auto track = daw.auditionedTrack();
    return track != 0 ? std::make_pair (track, auditionPass) : std::make_pair (0, 0);
}

//==============================================================================
// SONG FILES
std::vector<Arrange::SongFile> Arrange::songFiles() const
{
    std::vector<SongFile> files;
    const auto media = project.mediaFolder();

    if (media == File() || ! media.isDirectory())
        return files;

    AudioFormatManager formats;
    formats.registerBasicFormats();

    for (const auto& file : media.findChildFiles (File::findFiles, false, "*.wav;*.aif;*.aiff"))
    {
        SongFile entry;
        entry.name = file.getFileName();

        if (std::unique_ptr<AudioFormatReader> reader { formats.createReaderFor (file) }; reader != nullptr && reader->sampleRate > 0.0)
            entry.length = (int64) ((double) reader->lengthInSamples * rate() / reader->sampleRate);

        for (const auto& track : project.tree)
            if (track.hasType (ids::TRACK) && entry.track.isEmpty())
                for (const auto& clip : track)
                    if (clip.hasType (ids::CLIP) && textIn (clip, ids::file) == entry.name)
                    {
                        entry.track = textIn (track, ids::name);

                        for (const auto& take : project.bandTakes())
                            if (numberIn (take, ids::id) == numberIn (clip, ids::pass) && numberIn (clip, ids::pass) != 0)
                                entry.take = textIn (take, ids::name);

                        break;
                    }

        files.push_back (entry);
    }

    // by take (oldest band take first, then the rest by name)
    const auto order = [this] (const SongFile& f)
    {
        const auto takes = project.bandTakes();

        for (int i = 0; i < takes.size(); ++i)
            if (textIn (takes[i], ids::name) == f.take && f.take.isNotEmpty())
                return i;

        return takes.size();
    };

    std::stable_sort (files.begin(), files.end(), [&] (const SongFile& l, const SongFile& r)
    {
        return order (l) != order (r) ? order (l) < order (r) : l.name.compareNatural (r.name) < 0;
    });

    return files;
}

bool Arrange::placeFile (const String& fileName, int trackId, int64 start)
{
    if (locked())
        return false;

    const auto track = project.trackWithId (trackId);

    if (! track.isValid() || textIn (track, ids::kind) != "audio" || project.isBus (track))
    {
        say ("A recording goes on an audio track");
        return false;
    }

    const auto file = project.mediaFile (fileName);

    if (fileName.isEmpty() || file == File() || ! file.existsAsFile() || file.getParentDirectory() != project.mediaFolder())
    {
        say ("That recording is not in this song");
        return false;
    }

    int64 length = 0;

    for (const auto& entry : songFiles())
        if (entry.name == fileName)
            length = entry.length;

    if (length <= 0)
    {
        say ("That recording can't be read");
        return false;
    }

    start = snapped (start, false);
    project.beginEdit ("Place " + file.getFileNameWithoutExtension());
    const auto clip = project.addAudioClip (track, fileName, start, length, 0);

    if (! clip.isValid())
        return false;

    stale = true;
    selected = { (int) numberIn (clip, ids::id) };
    say ("Placed " + file.getFileNameWithoutExtension() + " at " + project.barsBeats (start));
    changed (selection);
    return true;
}

void Arrange::setLoop (int64 from, int64 to, bool on)
{
    if (locked())
        return;

    project.beginEdit ("Loop");
    project.setLoop (from, to, on);
}

void Arrange::setLoopToSelection()
{
    const auto range = selectedRange();

    if (range.second > range.first)
        setLoop (range.first, range.second, true);
}

std::vector<std::pair<int, String>> Arrange::partsToMoveTo (int clipId)
{
    std::vector<std::pair<int, String>> parts;
    const auto clip = project.clipWithId (clipId);
    const auto track = clip.getParent();

    if (! clip.isValid() || ! track.hasProperty (ids::stem))
        return parts;

    for (const auto& other : project.partTracksOf (project.importOf (track)))
        if (other != track && textIn (other, ids::kind) != "folder")
            parts.push_back ({ (int) numberIn (other, ids::id), textIn (other, ids::name) });

    return parts;
}

String Arrange::whyNoStretch (int clipId)
{
    const auto clip = project.clipWithId (clipId);
    const auto [from, to] = loopShown();

    if (daw.isRecording())
        return "Not while recording";

    if (to <= from)
        return "Loop the stretch first: drag across it in the ruler";

    if (numberIn (clip, ids::start) >= to || numberIn (clip, ids::start) + numberIn (clip, ids::length) <= from)
        return "The loop isn't over this clip";

    return {};
}

void Arrange::moveLoopedStretch (int clipId, int toTrackId)
{
    if (locked())
        return;

    if (const auto why = whyNoStretch (clipId); why.isNotEmpty())
    {
        say (why);
        return;
    }

    const auto clip = project.clipWithId (clipId);
    const auto fromTrack = clip.getParent();
    const auto toTrack = project.trackWithId (toTrackId);
    const auto [from, to] = loopShown();

    project.beginEdit ("Move to " + textIn (toTrack, ids::name));

    // (10 ms: short enough to keep the stretch where the loop says, long enough that neither part clicks alone)
    if (! project.moveStretch (fromTrack, toTrack, from, to, (int64) std::lround (0.010 * rate())))
    {
        say ("Nothing heard there to move");
        return;
    }

    select ({});
    say ("Moved " + project.barsBeats (from) + String::fromUTF8 (" \u2013 ") + project.barsBeats (to) + " from "
         + textIn (fromTrack, ids::name) + " to " + textIn (toTrack, ids::name));
}

void Arrange::undo()
{
    if (locked())
        return;

    const auto what = project.undo.getUndoDescription();

    if (daw.undo())   // (the Studio's own: it refuses while recording)
        say ("Undid: " + (what.isEmpty() ? String ("last change") : what));
    else
        say ("Nothing to undo");
}

void Arrange::redo()
{
    if (locked())
        return;

    const auto what = project.undo.getRedoDescription();

    if (daw.redo())
        say ("Redid: " + (what.isEmpty() ? String ("last change") : what));
    else
        say ("Nothing to redo");
}

//==============================================================================
// TAKES AND COMPING
void Arrange::showTakes (int trackId, bool show)
{
    if (show)   takesOpen.insert (trackId);
    else        takesOpen.erase (trackId);

    stale = true;
    changed (view | tracks);
}

void Arrange::comp (int trackId, int pass, int64 from, int64 to)
{
    if (locked())
        return;

    if (to < from)
        std::swap (from, to);

    struct Piece { ValueTree node; int pass; int64 start, end; };
    std::vector<Piece> pieces;
    auto audio = false;

    for (const auto& row : rows())
        if (row.id == trackId)
        {
            audio = ! row.midi;

            for (const auto& take : row.takes)
                for (const auto& piece : take.pieces)
                    pieces.push_back ({ piece.node, piece.pass, piece.start, piece.end() });
        }

    if (pieces.empty() || to - from < compFade * 4)
        return;

    project.beginEdit ("Comp: take " + String (pass));

    // Every take is cut at both ends of the stretch, so that this stretch can be chosen by itself. (A cut is
    // not made right beside an edge: that would only shave off the crossfade of an earlier comp.)
    for (const auto at : { from, to })
        for (size_t i = 0, count = pieces.size(); i < count; ++i)
            if (at > pieces[i].start + compFade * 2 && at < pieces[i].end - compFade * 2)
            {
                const auto right = project.splitClip (pieces[i].node, at);

                if (right.isValid())
                {
                    pieces.push_back ({ right, pieces[i].pass, at, pieces[i].end });
                    pieces[i].end = at;
                }
            }

    auto chosen = 0;

    for (const auto& piece : pieces)
        if (piece.pass == pass && piece.start >= from - compFade * 2 && piece.end <= to + compFade * 2)
        {
            project.chooseTake (piece.node);
            ++chosen;

            // Audio hands over with a short crossfade: the chosen piece reaches a little past each end and fades.
            if (audio)
            {
                project.trimClip (piece.node, jmax ((int64) 0, piece.start - compFade), piece.end + compFade);
                project.setFades (piece.node, compFade, compFade);
            }
        }

    stale = true;
    say (chosen > 0 ? "Take " + String (pass) + " is heard from " + project.barsBeats (from) + " to " + project.barsBeats (to)
                    : "Take " + String (pass) + " has nothing there");
}

void Arrange::useWholeTake (int trackId, int pass)
{
    if (locked())
        return;

    for (const auto& row : rows())
        if (row.id == trackId && isPositiveAndBelow (pass - 1, (int) row.takes.size()))
        {
            Array<ValueTree> nodes;

            for (const auto& piece : row.takes[(size_t) pass - 1].pieces)
                nodes.add (piece.node);

            project.beginEdit ("Use take " + String (pass));

            for (const auto& node : nodes)
                project.chooseTake (node);

            stale = true;
            say ("Take " + String (pass) + " is heard throughout");
            return;
        }
}

void Arrange::deleteTake (int trackId, int pass)
{
    if (locked())
        return;

    for (const auto& row : rows())
        if (row.id == trackId && isPositiveAndBelow (pass - 1, (int) row.takes.size()))
        {
            Array<ValueTree> nodes;

            for (const auto& piece : row.takes[(size_t) pass - 1].pieces)
                nodes.add (piece.node);

            project.beginEdit ("Delete take " + String (pass));

            for (const auto& node : nodes)
                project.removeClip (node);   // (the recording itself stays in the project's media folder)

            stale = true;
            say ("Deleted take " + String (pass) + ". Its recording is still in the project's folder");
            return;
        }
}

void Arrange::renameTake (int trackId, int pass, const String& name)
{
    if (locked())
        return;

    for (const auto& row : rows())
        if (row.id == trackId && isPositiveAndBelow (pass - 1, (int) row.takes.size()) && name.trim().isNotEmpty())
        {
            Array<ValueTree> nodes;

            for (const auto& piece : row.takes[(size_t) pass - 1].pieces)
                nodes.add (piece.node);

            project.beginEdit ("Rename take");

            for (const auto& node : nodes)
                project.set (node, ids::name, name.trim());

            return;
        }
}

void Arrange::flattenTakes (int trackId)
{
    if (locked())
        return;

    for (const auto& row : rows())
        if (row.id == trackId)
        {
            Array<ValueTree> nodes;

            for (const auto& clip : row.beneath)
                nodes.add (clip.node);

            if (nodes.isEmpty())
                return;

            project.beginEdit ("Flatten takes");

            for (const auto& node : nodes)
                project.removeClip (node);

            takesOpen.erase (trackId);
            stale = true;
            say ("Kept only what is heard (" + countOf (nodes.size(), "piece") + " removed)");
            changed (tracks | view);
            return;
        }
}

//==============================================================================
// FOLDERS, AND THE BAND'S TAKES
void Arrange::addFolder()
{
    if (locked())
        return;

    project.beginEdit ("New folder");
    project.addFolder ("Folder");
}

void Arrange::setFolderOpen (int folderId, bool open)
{
    if (const auto node = project.trackWithId (folderId); node.isValid())
    {
        project.beginEdit (open ? "Open folder" : "Close folder");
        project.set (node, ids::open, open);
    }
}

void Arrange::dropTrack (int trackId, int beforeRow, bool intoFolderAbove)
{
    if (locked())
        return;

    /*  A header was dragged and let go with the drop line before row `beforeRow` (the number of rows: at the
        end). Where that is in the project: before that row's track. Which folder it ends up in: the folder
        of the row it lands before, if that row is inside one; or, at the foot of an open folder, that folder
        if the pointer was held to the right (intoFolderAbove), and none if it was held to the left.
        A folder can be put inside another the same way, but never inside itself.
    */
    const auto node = project.trackWithId (trackId);
    const auto& all = rows();

    if (! node.isValid())
        return;

    const auto isFolder = textIn (node, ids::kind) == "folder";
    ValueTree before, parent;

    if (isPositiveAndBelow (beforeRow, (int) all.size()))
    {
        before = all[(size_t) beforeRow].node;

        if (all[(size_t) beforeRow].depth > 0)
            parent = project.trackWithId (all[(size_t) beforeRow].folderId);
    }

    if (! parent.isValid() && intoFolderAbove && beforeRow > 0 && beforeRow <= (int) all.size())
    {
        const auto& above = all[(size_t) beforeRow - 1];

        if (above.folder && above.open)       parent = above.node;
        else if (above.depth > 0)             parent = project.trackWithId (above.folderId);
    }

    if (parent == node)
        parent = {};

    if (isFolder && (project.isInside (parent, node) || project.isInside (before, node)))
        return;   // (a folder dropped among what is inside it: not done)

    project.beginEdit (isFolder ? "Move folder" : "Move track");

    if (project.folderOf (node) != parent)
        project.setParent (node, parent);

    // its place: just before the track it was dropped before (or at the very end)
    const auto from = project.tree.indexOf (node);
    auto to = before.isValid() ? project.tree.indexOf (before) : project.numTracks();

    if (to > from)
        --to;   // (taking it out first moves everything after it up by one)

    if (! (parent.isValid() && ! before.isValid()) && ! (parent.isValid() && numberIn (before, ids::parent) != numberIn (parent, ids::id)))
        project.moveTrack (node, to);   // (dropped at the foot of a folder, setParent has already put it there)

    stale = true;
}

int Arrange::bandTakeWithId (int id) const
{
    const auto all = project.bandTakes();

    for (int i = 0; i < all.size(); ++i)
        if ((int) numberIn (all[i], ids::id) == id && id != 0)
            return i;

    return -1;
}

int Arrange::chosenBandTake() const
{
    return project.bandTakes().indexOf (project.chosenBandTake());
}

void Arrange::chooseBandTake (int index)
{
    if (locked())
        return;

    if (const auto all = project.bandTakes(); isPositiveAndBelow (index, all.size()))
    {
        project.beginEdit ("Choose " + textIn (all[index], ids::name));
        project.chooseBandTake (all[index]);
        stale = true;
        say (textIn (all[index], ids::name) + " is the one heard");
    }
}

void Arrange::renameBandTake (int index, const String& name)
{
    if (locked())
        return;

    if (const auto all = project.bandTakes(); isPositiveAndBelow (index, all.size()) && name.trim().isNotEmpty())
    {
        project.beginEdit ("Rename band take");

        if (! project.set (all[index], ids::name, name.trim()))
            say ("That take can't be renamed yet");
    }
}

void Arrange::deleteBandTake (int index)
{
    if (locked())
        return;

    if (const auto all = project.bandTakes(); isPositiveAndBelow (index, all.size()))
    {
        const auto name = textIn (all[index], ids::name);
        project.beginEdit ("Delete " + name);
        project.removeBandTake (all[index]);
        stale = true;
        say ("Deleted " + name + ". Its recordings are still in the song's folder");
    }
}

//==============================================================================
// COPIES
void Arrange::showCopy (int trackId, bool show)
{
    auto wet = project.trackWithId (trackId);

    if (const auto other = project.wetOf (wet); other.isValid())
        wet = other;

    if (! project.copyOf (wet).isValid() || project.copyShown (wet) == show)
        return;

    project.beginEdit (show ? "Show copy" : "Fold copy");
    project.showCopy (wet, show);
    stale = true;
    changed (tracks | view);
}

void Arrange::hearCopy (int trackId, bool copy)
{
    if (locked())
        return;

    auto wet = project.trackWithId (trackId);

    if (const auto other = project.wetOf (wet); other.isValid())
        wet = other;

    const auto second = project.copyOf (wet);

    if (! second.isValid())
        return;

    const auto midi = textIn (second, ids::kind) == "midi";

    if (flagIn (wet, ids::mute) == copy && flagIn (second, ids::mute) == ! copy)
        return;   // (already so)

    project.beginEdit (copy ? (midi ? "Hear MIDI" : "Hear dry") : "Hear wet");
    project.set (wet, ids::mute, copy);
    project.set (second, ids::mute, ! copy);
    say (copy ? (midi ? "Playing the MIDI: the wet track is muted" : "Playing dry: the wet track is muted") : "Playing wet");
}

//==============================================================================
// TEST COPIES
var Arrange::describeRows()
{
    const auto one = [] (const TrackRow& row)
    {
        auto* o = new DynamicObject();
        o->setProperty ("id", row.id);
        o->setProperty ("name", textIn (row.node, ids::name));
        o->setProperty ("y", row.y);
        o->setProperty ("depth", row.depth);
        o->setProperty ("audible", row.audible);
        o->setProperty ("doubled", row.doubled);
        o->setProperty ("copyId", row.copyId);
        o->setProperty ("copyShown", row.copyShown);
        o->setProperty ("copyPlaying", row.copyPlaying);
        o->setProperty ("wetId", row.wetId);
        o->setProperty ("notIn", row.notIn);
        o->setProperty ("notInWhy", row.notInWhy);
        Array<var> clips;

        for (const auto& clip : row.clips)
            clips.add (clip.id);

        o->setProperty ("clips", clips);
        return var (o);
    };

    auto* root = new DynamicObject();
    Array<var> list;

    for (const auto& row : rows())
        list.add (one (row));

    root->setProperty ("rows", list);
    root->setProperty ("master", masterRow() != nullptr ? one (*masterRow()) : var());
    root->setProperty ("status", statusText);
    Array<var> chosen;

    for (const auto id : selected)
        chosen.add (id);

    root->setProperty ("selected", chosen);
    return var (root);
}

var Arrange::testDoor (const var& c)
{
    const auto verb = c["verb"].toString();
    const auto track = (int) c["track"];

    if (verb == "showCopy")         showCopy (track, (bool) c["on"]);
    else if (verb == "hearCopy")    hearCopy (track, (bool) c["on"]);
    else if (verb == "select")
    {
        std::set<int> ids;

        if (const auto* list = c["clips"].getArray())
            for (const auto& id : *list)
                ids.insert ((int) id);

        select (ids);
    }
    else if (verb == "moveStretch")  moveLoopedStretch ((int) c["clip"], (int) c["to"]);
    else if (verb == "songFiles")    {}   // (the answer lists them)
    else if (verb == "selectTrack")  selectedTrack = track;
    else if (verb == "copy")         copySelected();
    else if (verb == "cut")          cutSelected();
    else if (verb == "paste")        pasteAt (c.hasProperty ("at") ? (int64) (double) c["at"] : daw.position());
    else if (verb == "audition")     auditionTake (track, (int) c["pass"]);
    else if (verb == "endAudition")  endAudition();
    else if (verb == "placeFile")    placeFile (c["file"].toString(), track, (int64) (double) c["start"]);
    else if (verb == "addMarker")    addMarker ((int64) (double) c["t"], c["name"].toString());
    else if (verb == "moveMarker")   moveMarker ((int) c["index"], (int64) (double) c["t"]);
    else if (verb == "goToMarker")   goToMarker ((int) c["index"]);
    else if (verb == "zoom")         setZoom ((double) c["pps"], 0.0);
    else if (verb == "grid")
    {
        const auto g = c["grid"].toString();
        grid = g == "auto" ? Grid::automatic : g == "bar" ? Grid::bar : g == "half" ? Grid::half : g == "quarter" ? Grid::quarter
             : g == "eighth" ? Grid::eighth : g == "sixteenth" ? Grid::sixteenth : Grid::beat;

        if (c.hasProperty ("snap"))
            snapOn = (bool) c["snap"];

        changed (view);
    }
    else if (verb != "rows")
        return "unknown verb " + verb;

    auto answer = describeRows();
    auto* o = answer.getDynamicObject();
    o->setProperty ("gridInForce", gridName (gridInForce()));
    o->setProperty ("grid", gridName (grid));
    o->setProperty ("snapped", c.hasProperty ("snapOf") ? var ((double) snapped ((int64) (double) c["snapOf"], false)) : var());
    o->setProperty ("canPaste", canPaste());
    o->setProperty ("auditionTrack", audition().first);
    o->setProperty ("auditionPass", audition().second);
    Array<var> files, marks;

    if (verb == "songFiles")
        for (const auto& f : songFiles())
        {
            auto* e = new DynamicObject();
            e->setProperty ("name", f.name);
            e->setProperty ("length", f.length);
            e->setProperty ("take", f.take);
            e->setProperty ("track", f.track);
            files.add (var (e));
        }

    for (const auto& m : markers())
    {
        auto* e = new DynamicObject();
        e->setProperty ("name", textIn (m, ids::name));
        e->setProperty ("t", numberIn (m, ids::t));
        marks.add (var (e));
    }

    o->setProperty ("songFiles", files);
    o->setProperty ("markers", marks);
    return answer;
}

//==============================================================================
// MARKERS, AND MOVING TRACKS
Array<ValueTree> Arrange::markers() const
{
    Array<ValueTree> found;

    for (const auto& child : project.tree)
        if (child.hasType (ids::MARKER))
            found.add (child);

    std::stable_sort (found.begin(), found.end(), [] (const ValueTree& l, const ValueTree& r) { return numberIn (l, ids::t) < numberIn (r, ids::t); });
    return found;
}

int Arrange::markerAt (double x) const
{
    const auto all = markers();

    for (int i = all.size(); --i >= 0;)
        if (const auto mx = xOf (numberIn (all[i], ids::t)); x >= mx - 3.0 && x <= mx + 70.0)
            return i;

    return -1;
}

void Arrange::addMarker (int64 t, const String& name)
{
    if (locked())
        return;

    project.beginEdit ("Add marker");
    project.addMarker (jmax ((int64) 0, t), name.trim().isNotEmpty() ? name.trim() : "Marker " + String (markers().size() + 1));
    say ("Marker at " + project.barsBeats (t));
}

void Arrange::renameMarker (int index, const String& name)
{
    if (locked())
        return;

    if (const auto all = markers(); isPositiveAndBelow (index, all.size()) && name.trim().isNotEmpty())
    {
        project.beginEdit ("Rename marker");
        project.set (all[index], ids::name, name.trim());
    }
}

void Arrange::removeMarker (int index)
{
    if (locked())
        return;

    if (const auto all = markers(); isPositiveAndBelow (index, all.size()))
    {
        project.beginEdit ("Delete marker");
        project.removeMarker (all[index]);
    }
}

void Arrange::moveMarker (int index, int64 t)
{
    if (locked())
        return;

    if (const auto all = markers(); isPositiveAndBelow (index, all.size()))
    {
        const auto to = snapped (t, false);

        if (to == numberIn (all[index], ids::t))
            return;

        project.beginEdit ("Move marker");
        project.set (all[index], ids::t, to);
        say (textIn (all[index], ids::name) + " at " + project.barsBeats (to));
    }
}

void Arrange::goToMarker (int index)
{
    if (const auto all = markers(); isPositiveAndBelow (index, all.size()))
    {
        const auto t = numberIn (all[index], ids::t);
        daw.locate (t);
        reveal (t);
        say (textIn (all[index], ids::name));
    }
}

void Arrange::jumpToMarker (int direction)
{
    const auto all = markers();
    const auto now = daw.position();
    ValueTree target;

    for (const auto& marker : all)
    {
        const auto t = numberIn (marker, ids::t);

        if (direction > 0 && t > now + 480 && ! target.isValid())   target = marker;
        if (direction < 0 && t < now - 480)                          target = marker;
    }

    if (target.isValid())
    {
        daw.locate (numberIn (target, ids::t));
        reveal (numberIn (target, ids::t));
        say (textIn (target, ids::name));
    }
    else
    {
        say (all.isEmpty() ? "No markers yet: right-click the ruler to add one" : direction > 0 ? "No marker after here" : "No marker before here");
    }
}

void Arrange::moveTrackTo (int trackId, int index)
{
    if (locked())
        return;

    const auto track = project.trackWithId (trackId);

    if (track.isValid())
    {
        project.beginEdit ("Move track");
        project.moveTrack (track, jlimit (0, jmax (0, project.numTracks() - 1), index));
    }
}

//==============================================================================
// TEMPO
void Arrange::requestTempo (double bpm)
{
    if (locked())
        return;

    bpm = jlimit (30.0, 300.0, bpm);

    if (std::abs (bpm - project.bpm()) < 1.0e-6)
        return;

    auto audio = false;

    for (const auto& row : rows())
        audio = audio || (! row.midi && ! (row.clips.empty() && row.beneath.empty()));

    if (audio && askConfirm != nullptr)
        askConfirm ("Change the tempo to " + String (bpm, 1).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + " bpm?",
                    "Recorded audio can't follow a change of tempo: it stays where it is in time, so it will no longer line up with the bars. "
                    "MIDI clips, automation, markers and the loop keep their bars and beats. One undo puts everything back.",
                    "Change tempo", [this, bpm] { applyTempo (bpm); });
    else
        applyTempo (bpm);
}

void Arrange::applyTempo (double bpm)
{
    if (locked())
        return;

    bpm = jlimit (30.0, 300.0, bpm);
    const auto ratio = project.bpm() / bpm;   // how much longer a beat becomes, in samples

    if (std::abs (ratio - 1.0) < 1.0e-9)
        return;

    const auto scaled = [ratio] (int64 t) { return (int64) std::llround ((double) t * ratio); };
    project.beginEdit ("Tempo " + String (bpm, 1) + " bpm");

    for (const auto& track : project.tree)
    {
        if (! track.hasType (ids::TRACK))
            continue;

        if (textIn (track, ids::kind) == "midi")
        {
            Array<ValueTree> midiClips;

            for (const auto& clip : track)
                if (clip.hasType (ids::CLIP))
                    midiClips.add (clip);

            for (const auto& clip : midiClips)
            {
                // what is inside it, counted from the clip's own beginning
                Array<ValueTree> inside;

                for (const auto& child : clip)
                    inside.add (child);

                for (const auto& child : inside)
                {
                    const auto t = numberIn (child, ids::t);
                    const auto channel = child.hasProperty (ids::channel) ? (int) numberIn (child, ids::channel) : 1;

                    if (child.hasType (ids::NOTE))
                    {
                        project.moveNote (child, scaled (t), jmax ((int64) 1, scaled (numberIn (child, ids::length))),
                                          (int) numberIn (child, ids::note), (int) numberIn (child, ids::velocity));
                    }
                    else if (child.hasType (ids::CC))
                    {
                        const auto number = (int) numberIn (child, ids::number), value = (int) numberIn (child, ids::value);
                        project.removeCC (child);
                        project.addCC (clip, scaled (t), number, value, channel);
                    }
                    else if (child.hasType (ids::EVENT))
                    {
                        const auto status = textIn (child, ids::status);
                        const auto d1 = (int) numberIn (child, ids::d1), d2 = (int) numberIn (child, ids::d2);
                        project.removeEvent (child);
                        project.addEvent (clip, scaled (t), status, d1, d2, channel);
                    }
                }

                // then the clip itself: where it starts, how much of its beginning is trimmed off, how long it is
                const auto start = numberIn (clip, ids::start), length = numberIn (clip, ids::length), offset = numberIn (clip, ids::offset);
                const auto newStart = scaled (start);
                project.moveClip (clip, newStart);

                if (const auto more = scaled (offset) - offset; more != 0)
                {
                    project.trimClip (clip, newStart + more, jmax (newStart + more + 1, newStart + length));
                    project.moveClip (clip, newStart);
                }

                project.trimClip (clip, newStart, newStart + jmax ((int64) 1, scaled (length)));
            }
        }

        for (const auto& lane : track)
            if (lane.hasType (ids::AUTOMATION))
            {
                Array<ValueTree> points;

                for (const auto& point : lane)
                    points.add (point);

                // (from whichever end keeps them from passing one another on the way)
                for (int i = 0; i < points.size(); ++i)
                {
                    const auto& point = points.getReference (ratio > 1.0 ? points.size() - 1 - i : i);
                    project.movePoint (point, scaled (numberIn (point, ids::t)), (double) point.getProperty (ids::value));
                }
            }
    }

    for (const auto& marker : project.tree)
        if (marker.hasType (ids::MARKER))
            project.set (marker, ids::t, scaled (numberIn (marker, ids::t)));

    project.setLoop (scaled (numberIn (project.tree, ids::loopStart)), scaled (numberIn (project.tree, ids::loopEnd)), loopOn());
    project.setTempo (bpm, project.beatsPerBar());

    // The punch range belongs to the Studio, not the project, so the project's undo knows nothing of it. It is
    // put into the same undo step by hand: undoing the tempo change puts the punch range back as well.
    if (daw.punchEnd() > daw.punchStart())
    {
        struct PunchChange final : public UndoableAction
        {
            PunchChange (Studio& s, int64 f0, int64 t0, int64 f1, int64 t1, bool isOn)  : studio (s), from0 (f0), to0 (t0), from1 (f1), to1 (t1), on (isOn) {}
            bool perform() override   { studio.setPunch (from1, to1, on); return true; }
            bool undo() override      { studio.setPunch (from0, to0, on); return true; }
            Studio& studio;
            int64 from0, to0, from1, to1;
            bool on;
        };

        project.undo.perform (new PunchChange (daw, daw.punchStart(), daw.punchEnd(), scaled (daw.punchStart()), scaled (daw.punchEnd()), daw.punchOn()));
    }

    stale = true;
    say ("Tempo " + String (bpm, 1) + " bpm. Audio stayed in time; MIDI, automation, markers and the loop kept their bars");
}

//==============================================================================
// AUTOMATION
void Arrange::showAutomation (int trackId, bool pan, bool show)
{
    auto& bits = automationOpen[trackId];
    bits = show ? (bits | (pan ? 2 : 1)) : (bits & ~(pan ? 2 : 1));
    stale = true;
    changed (view | tracks);
}

bool Arrange::hasAutomation (const ValueTree& track, bool pan) const
{
    return project.automation (track, pan ? "pan" : "gain", false).getNumChildren() > 0;
}

double Arrange::automatedValue (const ValueTree& track, bool pan, int64 t) const
{
    const auto resting = (double) track.getProperty (pan ? ids::pan : ids::gainDb);
    const auto lane = project.automation (track, pan ? "pan" : "gain", false);
    return lane.isValid() ? project.valueAt (lane, t, resting) : resting;
}

void Arrange::addAutomationPoint (int trackId, bool pan, int64 t, double value)
{
    if (locked())
        return;

    const auto track = project.trackWithId (trackId);

    if (! track.isValid())
        return;

    project.beginEdit (pan ? "Add pan point" : "Add level point");
    project.addPoint (project.automation (track, pan ? "pan" : "gain", true), jmax ((int64) 0, t), value);
}

void Arrange::moveAutomationPoint (int trackId, bool pan, int index, int64 t, double value)
{
    if (locked())
        return;

    const auto lane = project.automation (project.trackWithId (trackId), pan ? "pan" : "gain", false);

    if (isPositiveAndBelow (index, lane.getNumChildren()))
    {
        project.beginEdit (pan ? "Move pan point" : "Move level point");
        project.movePoint (lane.getChild (index), jmax ((int64) 0, t), value);
    }
}

void Arrange::removeAutomationPoint (int trackId, bool pan, int index)
{
    if (locked())
        return;

    const auto lane = project.automation (project.trackWithId (trackId), pan ? "pan" : "gain", false);

    if (isPositiveAndBelow (index, lane.getNumChildren()))
    {
        project.beginEdit (pan ? "Delete pan point" : "Delete level point");
        project.removePoint (lane.getChild (index));
    }
}

//==============================================================================
// METERS, AND THE TAKE BEING RECORDED
float Arrange::levelOf (int trackId) const
{
    const auto found = levels.find (trackId);
    return found != levels.end() ? found->second : 0.0f;
}

void Arrange::tick()
{
    const auto& all = rows();
    const auto recording = daw.isRecording();
    int64 earliest = std::numeric_limits<int64>::max(), latest = 0;

    if (const auto* master = masterRow())
        levels[master->id] = jmax (daw.trackLevel (master->id), levels[master->id] * 0.82f);

    for (const auto& row : all)
    {
        // The studio empties a track's peak as it is read, so it is read here once for everyone who shows it.
        auto& level = levels[row.id];
        level = jmax (daw.trackLevel (row.id), level * 0.82f);

        if (! recording)
            continue;

        // what has been recorded on this track so far: only the peaks that are new since last time are fetched
        auto& take = liveTakes[row.id];
        Studio::TakeSoFar info;

        if (daw.takeSoFar (row.id, info, (int) take.lowest.size(), take.lowest, take.highest) && info.length > 0)
        {
            take.start = info.start;
            take.length = info.length;
            take.samplesPerPeak = info.samplesPerPeak;
            earliest = jmin (earliest, info.start);
            latest = jmax (latest, info.start + info.length);
        }
        else
        {
            liveTakes.erase (row.id);
        }
    }

    if (recording && latest > 0)
    {
        liveStart = earliest;
        liveEnd = latest;
    }
    else if (liveStart >= 0 || ! liveTakes.empty())
    {
        liveStart = -1;
        liveTakes.clear();
        changed (content);
    }
}
}
