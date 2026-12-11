#pragma once

#include "StudioLook.h"
#include "Peaks.h"

/** The arrange view's shared state, and the three things drawn from it: the time ruler, the column of
    track headers, and the lanes of clips.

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
    Colour colour;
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
    enum class Grid { bar, beat, half, quarter };
    bool snapOn = true;
    Grid grid = Grid::beat;
    int64 snapped (int64 position, bool bypass) const;
    int64 snapToGridBefore (int64 position, bool bypass) const;   // the grid line at or before: where a new note begins
    static String gridName (Grid);

    struct GridLines { double samplesPerBeat = 24000.0; int beatsPerBar = 4, barStep = 1; bool beats = false; };
    GridLines gridLines() const;         // what is worth drawing at this zoom

    //==========================================================================
    // the project, laid out
    const std::vector<TrackRow>& rows();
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

    // markers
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
    void undo();
    void redo();
    String statusText;                   // what was just done or undone, for the line at the bottom
    bool locked (bool tell = true);      // recording: the project may not be edited (says so in the status line, unless told not to)
    void say (const String& text);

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
    bool stale = true, tracksStale = true;
    std::map<int, float> levels;
};

//==============================================================================
/** The time ruler: bars and beats, the loop range along its top edge and the punch range along its bottom.
    Click to move the playhead; drag to set the loop; alt-drag to set the punch range.
*/
class Ruler final : public Component
{
public:
    explicit Ruler (Arrange&);

    void paint (Graphics&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void mouseMagnify (const MouseEvent&, float) override;

    std::function<void (const MouseEvent&, const MouseWheelDetails&)> onWheel;
    std::function<void (const MouseEvent&, float)> onMagnify;

    struct DrawnText { String text; Rectangle<int> area; };
    std::vector<DrawnText> drawnText;   // (a test copy) every number and marker name the last paint drew, where

private:
    enum class Drag { none, locate, newLoop, loopStart, loopEnd, loopMove, newPunch };
    Drag zoneAt (Point<int>) const;
    void showMenu();

    Arrange& a;
    Drag drag = Drag::none;
    int64 anchor = 0, loopStartAtDown = 0, loopEndAtDown = 0, menuAt = 0;
    int menuMarker = -1;
    bool moved = false;
};

//==============================================================================
/** The lanes: every track's clips, drawn only where they are in view, and all the editing done with the mouse. */
class Lanes final : public Component
{
public:
    explicit Lanes (Arrange&);

    static float valueToY (SubLane::Kind, double value, Rectangle<int> lane);
    static double yToValue (SubLane::Kind, float y, Rectangle<int> lane);

    void paint (Graphics&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void mouseMagnify (const MouseEvent&, float) override;

    bool cancelDrag();                   // Escape: true if there was one to cancel
    void startRename (int clipId);
    Rectangle<int> rectOf (const ClipBox&, const TrackRow&) const;   // where a clip is drawn, in this component

    std::function<void (const MouseEvent&, const MouseWheelDetails&)> onWheel;
    std::function<void (const MouseEvent&, float)> onMagnify;

    // how long drawing takes, for the developer's read-out
    struct PaintStats { int paints = 0; double totalMs = 0.0, slowestMs = 0.0; double pixels = 0.0; };
    PaintStats stats;

private:
    enum class Zone { none, body, trimStart, trimEnd, fadeIn, fadeOut, gain, takes };
    struct Hit { int clipId = 0; int row = -1; Zone zone = Zone::none; };
    enum class Drag { none, pending, move, trimStart, trimEnd, fadeIn, fadeOut, gain, band, comp, point };

    Hit hitAt (Point<int>);
    void setHover (Hit);
    void updateCursor (const Hit&, const ModifierKeys&);
    void showClipMenu (int clipId, int64 at);
    void showLaneMenu (int64 at);
    void showTakesMenu (int clipId);
    void addTakeItems (PopupMenu&, const ClipBox&, int firstId);
    void finishRename (bool keep);
    Rectangle<int> gainBadge (Rectangle<int> clipRect) const;
    Rectangle<int> takesBadge (Rectangle<int> clipRect, const ClipBox&) const;

    struct Shown { bool selected = false, hovered = false, ghost = false; Zone hoverZone = Zone::none; };
    void drawGrid (Graphics&, Rectangle<int> area);
    void drawClip (Graphics&, const TrackRow&, const ClipBox&, Rectangle<int>, Shown);
    void drawWave (Graphics&, const ClipBox&, Rectangle<int> body, Colour, Rectangle<int> clipBounds);
    void drawNotes (Graphics&, const ClipBox&, Rectangle<int> body, Colour, Rectangle<int> clipBounds);
    void drawLiveTake (Graphics&, const TrackRow&, Rectangle<int> clipBounds);
    void drawSubLanes (Graphics&, const TrackRow&, Rectangle<int> clipBounds);
    void drawFolder (Graphics&, const TrackRow&, Rectangle<int> clipBounds);
    Rectangle<int> subRect (const TrackRow&, const SubLane&) const;
    bool subLaneDown (const MouseEvent&);        // a press in a take or automation lane: true if it was one
    int pointAt (const TrackRow&, const SubLane&, Point<int>) const;   // the automation point under the pointer, or -1
    ClipBox preview (const ClipBox&) const;   // a selected clip as the drag in progress would leave it

    Arrange& a;
    Hit hover, grabbed;
    Drag drag = Drag::none;
    Point<int> downAt;
    int64 downSample = 0;
    ClipBox grabbedClip;                 // as it was when the mouse went down
    int64 dragDelta = 0;                 // move and trim: how far, in samples
    int dragRows = 0;                    // move: how many rows down
    bool dragCopy = false;
    int64 dragFade = 0;
    double dragGain = 0.0;
    Rectangle<int> band;                 // the rubber band

    // a press in a lane beneath the clips
    int subTrack = 0;                    // the track's id
    SubLane subDown;
    int downPiece = 0;                   // comping: the piece of a take that was pressed, if any
    int64 compFrom = 0, compTo = 0;      // comping: the stretch swept so far
    int pointIndex = -1;                 // automation: the point being dragged (-1: a new one)
    int64 pointT = 0;
    double pointValue = 0.0;
    bool subMoved = false;
    std::set<int> selectedBeforeBand;
    bool deselectOnUp = false;           // a plain click on one clip of a selection leaves only that clip selected
    bool removeOnUp = false;             // a shift-click on a selected clip takes it out of the selection
    int splitLineX = -1;                 // the split tool's line, under the pointer
    std::unique_ptr<TextEditor> renameBox;
    int renaming = 0;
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

/** A small flat slider for a track's volume or pan: drag sideways, double-click to put it back. */
class MiniSlider final : public Component,
                         public SettableTooltipClient
{
public:
    MiniSlider (double minimum, double maximum, double restingValue, bool fromCentre);

    void paint (Graphics&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void setValue (double);

    double value = 0.0;
    std::function<void()> onDragStart, onDrag, onDragEnd;   // one undo step from start to end
    std::function<String (double)> textFor;
    double skew = 1.0;                   // above 1 gives the upper part of the range more room
    bool automated = false;              // it is following an automation curve: its thumb is amber

private:
    double proportion() const;
    const double low, high, resting;
    const bool centred;
    double valueAtDown = 0.0;
    bool dragging = false;
};

//==============================================================================
/** One track's header: name, whose it is, what kind, record, mute, solo, volume, pan and a meter. */
class TrackHeader final : public Component,
                          public SettableTooltipClient
{
public:
    TrackHeader (Arrange&, const ValueTree& track);

    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    bool reordering = false;             // being dragged up or down the list
    void refresh();                      // after the track or the band changed
    void tick();                         // redraws the meter if the level changed

    ValueTree track;
    int mainHeight = 80;                 // the part beside the clips; lanes open beneath it make the header taller

private:
    Member* member() const;
    String subtitle() const;
    void showMenu();
    void setOnTrack (const Identifier& property, const var& value, const String& what);

    Arrange& a;
    Label name;
    IconButton armButton { "R", {} }, muteButton { "M", {} }, soloButton { "S", {} };
    IconButton openButton { "Open", icons::chevronRight(), "Show or hide the tracks inside (double-click the folder does the same)" },
               previousTake { "Previous take", icons::chevronLeft(), "The band take before this one" },
               nextTake { "Next take", icons::chevronRight(), "The band take after this one" },
               takeChooser { "Band take", {}, "Which take of the whole band is heard: choose, rename or delete" };
    bool isFolder() const                { return textIn (track, ids::kind) == "folder"; }
    bool isBandFolder() const;
    void showBandTakeMenu();
    IconButton takesButton { "Takes", icons::layers(), "Show this track's takes as lanes: sweep across a take to make that stretch the one that is heard" },
               autoButton { "Automation", icons::curve(), "Show the volume or pan curve under the clips" };
    IconButton effectsButton { "FX", {}, "Effects on this track: add a plugin, open it, turn it off or remove it" };
    bool hasEffects() const;             // an audio track (wet or dry): its sound can pass through plugins of its own
    void showEffectsMenu();
    const TrackRow* row() const;
    void showAutomationMenu();
    bool lockedShown = false;            // its controls are disabled because a recording is going on
    MiniSlider volume { -60.0, 6.0, 0.0, false }, pan { -1.0, 1.0, 0.0, true };
    Rectangle<int> meterArea, badgeArea, subtitleArea;
    float shownLevel = -1.0f;
    bool resizing = false;
    int heightAtDown = 0;
};

/** The column of headers, scrolled up and down with the lanes. */
class HeaderList final : public Component
{
public:
    explicit HeaderList (Arrange&);

    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;   // the line that shows where a dragged track would land
    void resized() override               { layOut(); }
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void rebuild();                      // the list of tracks changed
    void refresh();                      // something about them changed
    void layOut();                       // rows moved (scrolling, heights)
    void tick();

    std::function<void (const MouseEvent&, const MouseWheelDetails&)> onWheel;

private:
    Arrange& a;
    OwnedArray<TrackHeader> headers;
};
}
