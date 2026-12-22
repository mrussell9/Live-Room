#pragma once

#include "StudioLook.h"
#include "Peaks.h"

/** The arrange view's shared state. The three things drawn from it are declared in headers of their own:
    the time ruler (Ruler.h), the column of track headers (TrackHeader.h) and the lanes of clips (Lanes.h).

    `Arrange` is what they have in common: where the view is scrolled and zoomed to, the grid, which clips are
    selected, a laid-out copy of the project that is quick to draw from (rebuilt when the project changes),
    and every edit the mouse or keyboard can make. Each edit is one `beginEdit` on the project, so one undo
    takes back one action.

    FOR LATER PASSES. A track's row has room for more than its clips: `TrackRow::laneHeight` is the part the
    clips take and `height` the whole row, so automation or take lanes can be added beneath the clips without
    changing how anything here finds its place. A clip's takes are already gathered (`ClipBox::takes`).
    Double-clicking a MIDI clip is where a piano roll would open (Lanes::mouseDoubleClick).
*/
namespace studio
{
struct NoteBox
{
    int64 t = 0, length = 0;   // on the timeline's scale, from the clip's untrimmed start
    int note = 60, velocity = 100;
};

/** One clip as it is drawn. */
struct ClipBox
{
    ValueTree node;
    int id = 0;
    int64 start = 0, length = 0, offset = 0, fadeIn = 0, fadeOut = 0;
    double gainDb = 0.0;
    bool mute = false;
    int takeGroup = 0;
    String name, file;
    std::shared_ptr<PeakFile> peaks;   // audio clips
    std::vector<NoteBox> notes;        // midi clips, in order of time
    int lowestNote = 48, highestNote = 72;
    Array<int> takes;                  // the ids of every take of this stretch, this one included, oldest first
    int takeDepth = 1;                 // how many takes deep it is at its deepest (a take may lie under only part of it)
    int pass = 0;                      // which recording pass it came from ("Take 2"), counted within its take group; 0 if it has no rivals
    bool heard = true;                 // false for a take lying beneath another
    bool doubled = false;              // recorded with the player's Doubler on (Project::markDoubled)
    bool adds = false;                 // a stretch moved here from another part (Project.h, CLIP adds)
    std::vector<std::tuple<int64, int64, int64>> gaps;   // on the timeline: stretches moved out of it to another part (GAP), with their crossover

    int64 end() const   { return start + length; }
};

/** A lane under a track's clips: one of its takes, or the curve of its volume or pan. */
struct SubLane
{
    enum class Kind { take, gain, pan };
    Kind kind = Kind::take;
    int y = 0, height = 0;             // from the top of the row
    int pass = 0;                      // take lanes: which take
};

/** One take of a track: every piece that came from the same recording pass, however it has since been cut up. */
struct TakePass
{
    int number = 0;
    String name;                       // what the user called it, if anything
    std::vector<ClipBox> pieces;
};

/** One track as it is drawn: where its row is, and its clips. */
struct TrackRow
{
    ValueTree node;
    int id = 0;
    bool midi = false, dry = false, audible = true, armed = false;
    bool doubled = false;              // a clip heard on it was recorded doubled: its pan is not used ("pan doubled"; Project::isDoubled)
    bool master = false;               // the Song master (never among rows(): see masterRow)
    Colour colour;

    // a player's wet track and its copy, dry or MIDI (Project::copyOf). The copy has a row of its own only while it is
    // shown (Project::copyShown); folded, it is left out of the rows and the wet row speaks for it.
    int copyId = 0;                    // wet rows: the copy's track id, 0 if it has none
    bool copyMidi = false;             // ...which is a MIDI track (the disclosure reads "MIDI", else "Dry")
    bool copyShown = false;            // ...shown under it
    bool copyPlaying = false;          // ...Hear dry is on: the wet track is muted and the copy is heard ("muted, dry playing")
    int wetId = 0;                     // a copy's row: its wet track's id

    // a track in the band's folder with nothing in the chosen band take: "Not in Take 3: no input was chosen"
    String notIn;                      // the chosen take's name ("Take 3"), empty when it has something in it (or is not such a row)
    String notInWhy;                   // why, as it was when the take was recorded (Studio::notChosen's words), or empty if not known

    int y = 0, height = 80, laneHeight = 80;
    std::vector<ClipBox> clips;        // what is seen: every clip except takes lying beneath another
    std::vector<ClipBox> beneath;      // those takes
    std::vector<TakePass> takes;       // its takes, oldest first (empty if nothing was ever recorded over)

    // folders (Project.h): a folder is a row of its own; the tracks inside it follow, indented, while it is open
    bool folder = false, band = false, open = true;   // band: the folder the whole-band takes are recorded into
    int depth = 0;                     // 1 for a track inside a folder
    int folderId = 0;                  // the folder a track is in, or 0

    /** What a folder shows of one of the tracks inside it: its colour and where its heard clips lie. */
    struct Inside
    {
        Colour colour;
        bool wetAudio = false;
        std::vector<ClipBox> clips;    // (without their notes: only where they are, and the picture of an audio clip)
    };

    std::vector<Inside> inside;        // folders only
    std::vector<SubLane> subs;         // the lanes open beneath the clips, top to bottom

    const SubLane* subAt (int yInRow) const
    {
        for (const auto& s : subs)
            if (yInRow >= s.y && yInRow < s.y + s.height)
                return &s;

        return nullptr;
    }
};

//==============================================================================
class Arrange final : private ValueTree::Listener,
                      private AsyncUpdater
{
public:
    explicit Arrange (Engine&);
    ~Arrange() override;

    Engine& engine;
    Studio& daw;
    Project& project;
    PeakStore peaks;

    /** What changed, for whoever draws it (the flags can be combined). */
    enum { view = 1, content = 2, tracks = 4, selection = 8, status = 16 };
    std::function<void (int)> onChange;
    std::function<void (int clipId)> openMidiClip;   // opens the piano roll on that clip
    std::function<void()> separate;                  // Separate instruments... on the selected clip (the view's sheet)
    std::function<String()> whyNoSeparate;           // why it is greyed now, or empty
    std::function<void (int trackId)> onTrackClicked;                 // a track's header: the effects panel follows
    std::function<void (int trackId, int effectId)> showEffectInPanel;   // set where the panel can show a plugin; without it an effect opens in its own window
    void openEffect (int trackId, int effectId)   { showEffectInPanel != nullptr ? showEffectInPanel (trackId, effectId) : daw.openEffect (effectId); }
    int panelTrack = 0;                  // the track whose effects the panel shows (0: no panel): its header is marked
    std::function<void()> wantFocus;     // gives the keyboard back to the Studio (after a click in the lanes, or typing a name)

    //==========================================================================
    // where the view is
    double pixelsPerSecond = 60.0;
    double scrollX = 0.0;                // the sample at the left edge of the lanes
    int scrollY = 0;
    double heightScale = 1.0;            // vertical zoom: every row's height is multiplied by it
    int viewWidth = 800, viewHeight = 400;   // the size of the lanes

    static constexpr double minZoom = 0.2, maxZoom = 1500.0;   // pixels to a second

    double rate() const                  { return project.sampleRate(); }
    double samplesPerPixel() const       { return rate() / pixelsPerSecond; }
    double leftEdge() const              { return -12.0 * samplesPerPixel(); }   // a little room before bar 1, for the playhead's cap
    double xOf (int64 sample) const      { return ((double) sample - scrollX) / samplesPerPixel(); }
    int64 sampleAt (double x) const      { return (int64) std::llround (scrollX + x * samplesPerPixel()); }
    int64 timelineLength() const;        // how far the timeline can be scrolled: past the last clip, the loop and the playhead
    void setZoom (double newPixelsPerSecond, double anchorX);   // the sample under anchorX stays there
    void setScroll (double newScrollX, int newScrollY);
    void setHeightScale (double scale);
    void zoomToRange (int64 from, int64 to);
    void zoomToFit();
    void zoomToSelection();              // or to everything, if nothing is selected
    void reveal (int64 sample);          // scrolls so that this is in view

    // The loop and punch ranges as they are shown: while one is being dragged out in the ruler, that is
    // the range being dragged, which becomes the real one when the mouse is let go.
    std::optional<std::pair<int64, int64>> loopPreview, punchPreview;
    std::pair<int64, int64> loopShown() const;
    std::pair<int64, int64> punchShown() const;
    bool loopOn() const                  { return flagIn (project.tree, ids::loopOn); }

    //==========================================================================
    // the grid
    enum class Grid { bar, beat, half, quarter, eighth, sixteenth, automatic };   // a beat (1/4 note), half (1/8 note) ... sixteenth: 1/16 beat (1/64 note)
    bool snapOn = true;
    Grid grid = Grid::beat;
    /** The grid snapping goes by: the one chosen, or for Auto the finest of gridChoices() whose lines are 12 px apart
        or more at the zoom as it is now (the bar when even those are closer). */
    Grid gridInForce() const;
    int64 snapped (int64 position, bool bypass) const;
    int64 snapToGridBefore (int64 position, bool bypass) const;   // the grid line at or before: where a new note begins
    static String gridName (Grid);                                // Bar, 1/4 note ... 1/64 note; "Auto" for automatic: the button shows "Auto · " + gridName (gridInForce())
    /** One step of this grid in beats: Bar the song's beats per bar, Beat 1, then 0.5, 0.25, 0.125 and 0.0625.
        Automatic gives the step of gridInForce(). */
    double gridBeats (Grid) const;
    /** The grids to choose from, coarse to fine, in menu order (not Auto): Bar, 1/4 note, 1/8 ... 1/64 note. */
    static const std::vector<Grid>& gridChoices();

    struct GridLines { double samplesPerBeat = 24000.0; int beatsPerBar = 4, barStep = 1; bool beats = false; };
    GridLines gridLines() const;         // what is worth drawing at this zoom

    //==========================================================================
    // the project, laid out
    const std::vector<TrackRow>& rows();  // every track shown, top to bottom: not the Song master, not a folded copy
    const TrackRow* masterRow();          // the Song master laid out (y 0, its own height) to be pinned at the foot; nullptr if none
    int contentHeight();
    int rowAt (int yInLanes);            // the index of the row at this height in the lanes, or -1
    const ClipBox* find (int clipId, int* rowIndex = nullptr);
    void invalidate();                   // the project changed: lay it out again before it is next wanted
    void coloursChanged()                { invalidate(); changed (tracks | content); }   // the Studio's colour settings were changed

    //==========================================================================
    // selection and tools
    std::set<int> selected;
    void select (std::set<int> ids);
    void selectAll();
    std::pair<int64, int64> selectedRange();   // the stretch of time the selection covers (0, 0 if none)
    bool splitTool = false, follow = true;

    //==========================================================================
    // edits: one undo step each
    void deleteSelected();
    void duplicateSelected();
    void splitSelectedAt (int64 position);
    void splitClipAt (int clipId, int64 position);   // that clip, and the rest of the selection if it is part of it
    void toggleMuteSelected();
    void rename (int clipId, const String& name);
    void moveSelected (int64 delta, int rowDelta, bool copy);
    void trimSelected (bool startEdge, int64 delta);
    void fadeSelected (bool fadeIn, int64 length);
    void changeGainOfSelected (double deltaDb);
    void resetGainOfSelected();
    void removeFadesOfSelected();
    void chooseTake (int clipId);

    /** Cut, copy and paste of clips. The clipboard holds copies of the selected clips (in memory, with the take beneath
        each left behind) and the song they came from; paste puts them at the playhead, the earliest at it and the rest
        as they lay, onto the tracks they came from, or, when they came from one track, onto `selectedTrack` if it is
        of the same kind. Pasted clips are new (new ids, a take group each, no band take). One undo step each. Not into
        another song: the files are that song's (refused with a sentence). */
    void copySelected();
    void cutSelected();
    void pasteAt (int64 position);
    bool canPaste() const;
    int selectedTrack = 0;               // the track the view has chosen (its header clicked), 0 if none: where a paste from one track goes

    /** One take heard alone (Option-click its take lane): Studio::auditionTake with every piece of that take. Not an
        edit. Ends at endAudition() (the next click), at Stop, at an edit of that track and when a take starts.
        Both tell the view (status) when they change what is heard. */
    void auditionTake (int trackId, int pass);
    void endAudition();
    std::pair<int, int> audition() const;   // (track, take) heard alone now, or (0, 0)

    // takes and comping (a take is every piece from one recording pass: see TakePass)
    std::set<int> takesOpen;             // the tracks whose take lanes are showing, by id
    void showTakes (int trackId, bool show);
    void comp (int trackId, int pass, int64 from, int64 to);   // that stretch of that take becomes what is heard
    void useWholeTake (int trackId, int pass);
    void deleteTake (int trackId, int pass);
    void renameTake (int trackId, int pass, const String& name);
    void flattenTakes (int trackId);     // keeps only what is heard
    static constexpr int64 compFade = 480;   // samples: the crossfade where one take hands over to another

    // automation lanes
    std::map<int, int> automationOpen;   // by track id: 1 = volume showing, 2 = pan, 3 = both
    void showAutomation (int trackId, bool pan, bool show);
    void addAutomationPoint (int trackId, bool pan, int64 t, double value);
    void moveAutomationPoint (int trackId, bool pan, int index, int64 t, double value);
    void removeAutomationPoint (int trackId, bool pan, int index);
    double automatedValue (const ValueTree& track, bool pan, int64 t) const;   // what the track's volume or pan is at that moment
    bool hasAutomation (const ValueTree& track, bool pan) const;

    // folders, and the band's takes (one press of Record Band makes one: every instrument at once)
    void addFolder();
    void setFolderOpen (int folderId, bool open);
    void dropTrack (int trackId, int beforeRow, bool intoFolderAbove);   // a header dragged to another place: see TrackHeader
    Array<ValueTree> bandTakes() const       { return project.bandTakes(); }
    int chosenBandTake() const;              // its place among bandTakes(), or -1
    int bandTakeWithId (int id) const;       // where the take with that id is among bandTakes(), or -1 if it has gone
    void chooseBandTake (int index);
    void renameBandTake (int index, const String& name);
    void deleteBandTake (int index);

    // copies: a band take's (or a player's) dry or MIDI copy beside the wet track (TrackRow::copyId)
    void showCopy (int trackId, bool show);       // unfold or fold it under its wet track (one undo step). trackId: either of the two
    /** Hear dry (true) / Hear wet (false): which of the wet track and its copy is heard, one undo step that mutes one and
        unmutes the other. trackId: either of the two. Not while recording. */
    void hearCopy (int trackId, bool copy);

    /** Test copies only: the word "arrange" of the test commands (Studio::arrangeDoor), {verb, ...}. Answers with what
        the verb did and the rows as laid out. */
    var testDoor (const var& command);

    /** The song's own recordings (its media/ folder), read when asked for (never on a timer), by take: for each file its
        length and where it is used (the band take, else the track it is on); a file no clip uses has neither. */
    struct SongFile { String name; int64 length = 0; String take, track; };
    std::vector<SongFile> songFiles() const;
    /** Places a song file on an audio track at `start` (snapped), the whole recording, as one undo step. Not on a MIDI
        track, a folder or a bus (refused with a sentence); false if refused. */
    bool placeFile (const String& fileName, int trackId, int64 start);

    // markers
    void moveMarker (int index, int64 t);                   // snapped, one undo step
    void goToMarker (int index);                            // the playhead goes there
    void addMarker (int64 t, const String& name);
    void renameMarker (int index, const String& name);     // index: among the markers, in order of time
    void removeMarker (int index);
    void jumpToMarker (int direction);                      // -1: the one before the playhead, 1: the one after
    Array<ValueTree> markers() const;                       // in order of time
    int markerAt (double x) const;                          // the marker whose flag is at this place in the ruler, or -1

    // dragging a track to another place in the list
    void moveTrackTo (int trackId, int index);
    int dropLine = -1;                   // while a track is being dragged: the row it would land before (-1: none)
    bool dropInto = false;               // and whether, at the foot of a folder, it would land inside it

    /** Tempo. Recorded audio can't follow a change of tempo, so it stays where it is in time. Everything that is
        written in bars and beats does follow: MIDI clips and their notes, automation, markers, the loop and the
        punch range keep their musical positions. With audio in the project the user is told that first
        (requestTempo); applyTempo makes the change, as one undo step.
    */
    void requestTempo (double bpm);
    void applyTempo (double bpm);
    std::function<void (const String& title, const String& text, const String& okText, std::function<void()>)> askConfirm;

    /** Asks the user for a name (the Studio shows its name panel) and hands back what they typed. */
    std::function<void (const String& title, const String& initial, std::function<void (const String&)>)> askName;
    void setLoop (int64 from, int64 to, bool on);
    void setLoopToSelection();
    /** "Move the looped stretch to" (Project::moveStretch): the parts of the same separated song this clip's part could
        give the loop's stretch to, {track id, name}, in the folder's order. Empty: not a part's clip. */
    std::vector<std::pair<int, String>> partsToMoveTo (int clipId);
    String whyNoStretch (int clipId);                 // why the loop can't be moved from this clip now, or empty
    void moveLoopedStretch (int clipId, int toTrackId);   // one undo step, "Move to Guitar"
    void undo();
    void redo();
    String statusText;                   // what was just done or undone, for the line at the bottom
    bool locked (bool tell = true);      // recording: the project may not be edited (says so in the status line, unless told not to)
    bool fixedSelected();                // a selected clip may not be moved, trimmed or split alone (Project::whyFixed): says why
    void say (const String& text);

    /** THE ONE DOOR that stays open during a take (docs/stage4-plan.md 1.2): a track's level, pan, mute and solo.
        `property` is ids::gainDb, ids::pan, ids::mute or ids::solo, of a track (for a folder: mute and solo only).
        It is the only edit here that does not ask locked(): while a take is recorded or counted in, the headers
        and the Song mixer's strips change these four through it and nothing else gets through. Outside a take it
        is the same ordinary edit.
          - What it changes is what is HEARD, never what is recorded: the recording's taps are on the players'
            live path, before any of this. It reaches the audio thread as every edit does, as a new snapshot,
            and the mix moves to it over a block (level and pan) or a short fade (mute and solo).
          - Each call is one undo step. A drag (a fader held and moved) passes `sameGesture` from its second call
            on, and the whole drag is then one step. An edit made during a band take makes that take an undo
            step of its own, laid after it; a wet track whose level or pan was changed during its own take keeps
            the Studio's setting (the take does not give it the player's level again).
        Returns false, having changed nothing and begun no undo step, for a track that is not there, any other
        property, or a value of the wrong sort. A value the track already has is done (true) with no step.
    */
    bool setTrackMix (int trackId, const Identifier& property, const var& value, bool sameGesture = false);

    /** Whether the selection could be moved by this many rows: every clip must land on a track of its own kind. */
    bool canMoveRows (int rowDelta);

    //==========================================================================
    // meters, and the take being recorded
    void tick();                         // call thirty times a second
    float levelOf (int trackId) const;

    /** A take while it is being recorded (Studio::takeSoFar), so it can be drawn as it grows. */
    struct LiveTake
    {
        int64 start = 0, length = 0;
        int samplesPerPeak = 0;
        std::vector<float> lowest, highest;
    };

    std::map<int, LiveTake> liveTakes;   // by track id; empty when nothing is being recorded
    int64 liveStart = -1;                // the earliest start and latest end among them (-1: none)
    int64 liveEnd = 0;

private:
    void valueTreePropertyChanged (ValueTree&, const Identifier&) override;
    void valueTreeChildAdded (ValueTree&, ValueTree&) override;
    void valueTreeChildRemoved (ValueTree&, ValueTree&, int) override;
    void valueTreeChildOrderChanged (ValueTree&, int, int) override    { treeChanged (true); }
    void valueTreeRedirected (ValueTree&) override;
    void treeChanged (bool trackListChanged);
    void handleAsyncUpdate() override;
    void changed (int what);
    void layOut();
    Array<ValueTree> selectedNodes (bool withTakesBeneath);

    std::vector<TrackRow> laidOut;
    std::optional<TrackRow> laidMaster;
    var describeRows();
    bool stale = true, tracksStale = true;
    std::map<int, float> levels;
    struct Clipboard { Array<ValueTree> clips; Array<int> tracks; int64 earliest = 0; String song; };
    Clipboard clipboard;
    String songKey() const;
    int auditionPass = 0;
    int gestureTrack = 0;                // setTrackMix: the track, property and undo step of the drag going on,
    Identifier gestureProperty;          // so that its later calls join that step and no other
    String gestureEdit;
};

//==============================================================================
/** The menu for one take of a track: use it throughout, name it, delete it, flatten. */
void showTakeMenu (Arrange&, int trackId, int pass);
int passHolding (Arrange&, int trackId, int clipId);   // which take of that track the clip belongs to now, or 0

/** The menus a track's effects and its routing are changed from (the track's header and its strip in the mixer). */
inline String effectName (const ValueTree& effect)   // macOS's own are called AUDelay and so on: without the AU
{
    const auto name = textIn (effect, ids::name);
    return textIn (effect, ids::plugin).startsWith ("AudioUnit") && name.startsWith ("AU") && name.length() > 3 ? name.substring (2) : name;
}

void showEffectsMenu (Arrange&, const ValueTree& track, Component* target);
void showAddEffectMenu (Arrange&, const ValueTree& track, Component* target);   // only the plugins to choose from
void showRoutingMenu (Arrange&, const ValueTree& track, Component* target);   // where it plays into, and what it sends to
float meterPosition (float gain);   // how far up a meter a level reaches: nothing at -54 dB, full at 0 dB
}
