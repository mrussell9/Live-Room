#pragma once

#include "TransportBar.h"
#include "SongTabs.h"
#include "LowerZone.h"
#include "StudioInspector.h"
#include "StudioBrowser.h"
#include "Ruler.h"
#include "Lanes.h"
#include "TrackHeader.h"

/** The Studio tab: Live Room's arrange view.

    THE FRAME (step V1 of docs/stage4-plan.md; Design/05-studio.md section 1, 06-studio-lower.md section 1)
      one toolbar row      the song tabs, then the transport, then zoom and the Studio's settings
      inspector (I)        a side panel at the left, 240 px wide (200 to 360, its right edge dragged)
      browser (B)          a side panel at the right, the same; under 1300 px only one of the two shows
      the middle column    the corner block (+ Track, the count, track height, markers) over the headers; the
                           ruler and lanes; under them the lower zone (LowerZone: Song mixer X, Editor E, Effects D)
      What is open, how wide and how high is the view's own, kept in <data>/studio-view.xml (never in the song).
      What was the status line along the bottom is said by the app's help line (onStatus).

    HOW IT IS PUT TOGETHER
      SongTabs       a tab for each song the band is recording                                          (SongTabs.*)
      TransportBar   play and record, the read-out, loop, punch, click, count-in, snap   (TransportBar.*)
      LowerZone      the song's mixer, the piano roll and a track's effects, one at a time              (LowerZone.*)
      StudioInspector, StudioBrowser   the side panels                       (StudioInspector.*, StudioBrowser.*)
      Ruler          bars and beats, the loop and punch ranges                                          (Ruler.*)
      HeaderList     one TrackHeader per track, down the left                                           (TrackHeader.*)
      Lanes          the clips, and every edit made with the mouse                                      (Lanes.*)
      StudioEmpty    what a song with no tracks shows                                                   (StudioEmpty.*)
      Arrange        what those share: zoom, scroll, the grid, the selection, the edits themselves      (Arrange.*)
      PeakStore      the pictures of the recordings, read on background threads                         (Peaks.*)
      sheets         the Export and project-name panels that open over the view                         (StudioSheets.*)

    WHAT IS REDRAWN WHEN. While the timeline plays only the playhead moves: it is a sliver of a component
    laid over the ruler and lanes, moved once per screen refresh, so what is painted each frame is the few
    pixels it left and the few it arrived at. The read-out repaints a cell when its text changes and a meter
    when its level does. The lanes are painted in full only when the view scrolls or zooms, or the project changes.
*/
namespace studio
{
class StudioEmpty;
class PanelEdge;
class HeaderEdge;

class StudioView final : public Component,
                         public DragAndDropContainer,       // the browser's drags (effects, song files)
                         public FileDragAndDropTarget,      // a song file from the Finder: the import sheet (U2)
                         private ChangeListener,
                         private Timer,
                         private ScrollBar::Listener
{
public:
    explicit StudioView (Engine&);
    ~StudioView() override;

    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;
    void visibilityChanged() override;
    void dragOperationEnded (const DragAndDropTarget::SourceDetails&) override;
    void mouseDown (const MouseEvent&) override   { grabKeyboardFocus(); }

    // the panels that open over the view
    void showExport();
    void showSettings();

    // IMPORT AND SEPARATE (Design/05-studio.md Revision U)
    void chooseImportFile();             // File > Import audio...: the chooser, then the import sheet
    void showImport (const File&);       // the import sheet for that file
    void chooseMidiFile();               // File > Import MIDI file...: the chooser, then who plays it
    void importMidi (const File&);       // a MIDI file onto a player's MIDI track (asks who, when more than one plays MIDI)
    void chooseCloneHeroFolder();        // File > Import Clone Hero song...: the folder chooser, then importCloneHero
    void importCloneHero (const File& folder);   // the song and its drum chart (asks which drummer, when there are several)
    int chosenImport() const;            // the import of the selected clip, or of the track or Parts folder clicked last (0: none)
    String whyNoSeparate() const;        // why Separate instruments... is greyed now, or empty
    void separateChosen();               // Separate instruments...: the sheet, on the chosen import
    void cancelSeparatingNow();          // Cancel separating: the job running
    void mixChosenParts (bool likeOtherTracks);   // Mix them like other tracks / Leave each player's part out again
    enum class PartsMix { none, partsOut, mixed };
    PartsMix chosenPartsMix() const;     // what the chosen import's parts do now (none: it has no parts)
    PopupMenu experimentalMenu();        // the toolbar's flask button: the menu bar's Experimental menu, as items

    bool isInterestedInFileDrag (const StringArray&) override;
    void fileDragEnter (const StringArray&, int, int) override;
    void fileDragExit (const StringArray&) override;
    void filesDropped (const StringArray&, int, int) override;
    void closeSheet();
    bool sheetOpen() const                        { return sheet != nullptr; }
    bool textFieldOpen() const;                   // something in the Studio is being typed into

    // The parts (public so that the developer's test driver, StudioTest.cpp, can reach them).
    Engine& engine;
    Arrange arrange;
    SongTabs songs { engine };           // one tab for each song, along the top
    TransportBar bar { arrange };
    Component timeline;                  // holds the ruler, the lanes and the playhead, and clips them to its edges
    Ruler ruler { arrange };
    Lanes lanes { arrange };
    HeaderList headers { arrange };
    LowerZone zone { arrange };          // under the lanes: one of the three below at a time
    PianoRoll& pianoRoll { zone.pianoRoll };   // the Editor tab, while a MIDI clip is open in it
    void openPianoRoll (int clipId);     // 0: the editor shows no clip
    MixerPane& mixer { zone.mixer };     // the Song mixer tab
    void showMixer (bool);
    EffectsPanel& effects { zone.effects };    // the Effects tab: a track's effects
    void showEffects (bool);             // (nothing where the panel cannot show a plugin)
    void openEffectInPanel (int trackId, int effectId);
    void showZone (LowerZone::Tab, bool maximise = false);   // as its key does: X, E, D (Shift: maximise); none closes it

    StudioInspector inspector { arrange };
    StudioBrowser browser { arrange };
    void showInspector (bool);
    void showBrowser (bool);
    bool inspectorShown() const;         // open, and not given way to the browser in a narrow window
    bool browserShown() const;
    void describeFrame (DynamicObject&) const;   // where every part of the frame is, for a test copy
    std::function<void (int memberId)> onOpenOnStage;   // a MIDI track's plugin is its player's
    ScrollBar acrossBar { false }, downBar { true };
    int64 shownPosition() const                   { return playheadAt; }

    struct FrameStats { int frames = 0; double totalMs = 0.0, slowestMs = 0.0; };
    FrameStats frameStats;               // the work done each screen refresh, for the developer's read-out

private:
    class Playhead;
    class Sheet;

    void changeListenerCallback (ChangeBroadcaster*) override;
    void timerCallback() override;
    void scrollBarMoved (ScrollBar*, double newRangeStart) override;
    void arrangeChanged (int what);
    void frame();                        // once per screen refresh
    void movePlayhead();
    void holdLanes (bool asPicture);
    void syncScrollBars();
    void wheel (const MouseEvent&, const MouseWheelDetails&, Component& from);
    void magnify (const MouseEvent&, float scale, Component& from);
    void showAddMenu();

public:
    /** Adds an empty track: "audio", "midi", "bus", "folder" or "master". An audio track is an audio track of no one on
        the first input no live player uses, armed (addAudioTrack). */
    void addTrack (const String& kind);
    /** An audio track of no one (Design/05-studio.md T1, T2) on an input or pair (-1: none, for files; Studio::firstFree:
        the first input no live player uses), armed when it can record; chosen, and with `openInput` the lower zone opens
        on its INPUT block. The help line says what to do next. */
    void addAudioTrack (int left, int right, bool openInput);
    std::function<void (const String& left, const String& right)> onStatus;   // the app's help line shows these
    bool drawOwnStatus = true;           // (read by nothing since V1: the Studio has no status line of its own; the help line says it)

private:
    void projectSwitched();
    void showSheet (std::unique_ptr<Component> card);
    bool fileOver = false;
    String jobShown;                     // what the separation's label said when the lanes were last drawn               // a song file is being dragged over the Studio: its selection outline

    IconButton addButton { "Add track", icons::plus(), "A player's tracks, an empty track, a folder, a bus" },
               shorterButton { "Shorter tracks", icons::minus(), "Every track shorter. Alt Cmd scroll" },
               tallerButton { "Taller tracks", icons::plus(), "Every track taller. Alt Cmd scroll" },
               heightsButton { "Track height", icons::layers(), "Small, Medium or Large for every track" },
               previousMarker { "Previous marker", icons::chevronLeft(), "The playhead to the marker before it. ," },
               addMarker { "Add marker", icons::plus(), "A marker where the playhead is" },
               nextMarker { "Next marker", icons::chevronRight(), "The playhead to the marker after it. ." },
               inspectorKey { "Close the inspector", {}, "I" },
               browserKey { "Close the browser", {}, "B" };
    std::unique_ptr<Playhead> playhead;
    std::unique_ptr<StudioEmpty> emptyState;
    std::unique_ptr<Sheet> sheet;
    std::unique_ptr<VBlankAttachment> vblank;
    std::unique_ptr<Timer> testDriver;   // only in a test copy: see StudioTest.cpp
    friend class PanelEdge;
    friend class HeaderEdge;

    Rectangle<int> cornerArea, countArea, markersCaption, inspectorTitle, browserTitle, inspectorArea, browserArea;
    std::unique_ptr<PanelEdge> inspectorEdge, browserEdge;
    std::unique_ptr<HeaderEdge> headerEdge;   // the right edge of the header column: dragged, 200 to 400 px
    int headerWidth = look::stage4::headerWidth;
    void showHeightsMenu();
    bool inspectorOpen = false, browserOpen = false, browserLast = false;   // (browserLast: of the two, the browser was opened last)
    int inspectorWidth = look::stage4::sidePanelWidth, browserWidth = look::stage4::sidePanelWidth;
    bool readingView = false;
    void loadViewSettings();
    void saveViewSettings() const;
    int effectsMostIn (int column) const;   // how high the effects panel may stand with the ruler and its track in sight
    int trackCount() const;              // the rows in view (StudioView.cpp)
    int foldedCopies() const;
    String countWords() const;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    std::pair<int, int> auditionShown;
    bool recordingSeen = false;
    // a take of armed tracks (not the band's): its tracks and the newest clip before it, for T7's line after it
    std::vector<int> takeTracks;
    int clipBeforeTake = 0, afterTakeTicks = 0;
    void sayAfterTake();
    int redoneAtSay = 0;                 // how many steps could be redone when the status line last spoke          // recording at the last tick   // the take heard alone when the headers were last painted
    bool songEmpty();                    // no track but the Song master
    String shownFolder;
    int shownOpened = 0;
    int lastTrack = 0;                   // the track clicked last: its header, or a clip on it
    void trackClicked (int trackId);
public:
    void setAllHeights (int height);      // Small (24), Medium (44) or Large (66) for every track, one undo step
private:
    void showPanelTrack();               // scrolls so that the track stands above the panel
    bool settingBars = false, fitWhenSized = true;
    uint32 statusSaidAt = 0;
    String statusLeft, statusRight;
    int ticks = 0;
    std::pair<int, int> songsWidths;     // what the song tabs needed when last laid out (full, compact)

    // the playhead, moved smoothly between the positions the audio engine reports
    int64 playheadAt = 0, reportedAt = -1;
    double reportedTime = 0.0;
    int liveDrawnTo = 0;
    bool lanesHeld = false, turningPage = false;
    bool pianoActive = false;            // the piano roll was the last pane clicked in: the keys are its
    uint32 lanesChangedAt = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioView)
};

/** In a test copy (LIVEROOM_DATA_DIR and LIVEROOM_STUDIO_TEST both set): a driver that reads scripts of mouse
    and key presses from a folder and plays them into the view, so editing can be tested for real.
*/
std::unique_ptr<Timer> makeTestDriver (StudioView&);
}
