#pragma once

#include "TransportBar.h"
#include "PianoRoll.h"
#include "SongTabs.h"
#include "StudioMixer.h"
#include "EffectsPanel.h"
#include "Ruler.h"
#include "Lanes.h"
#include "TrackHeader.h"

/** The Studio tab: Live Room's arrange view.

    HOW IT IS PUT TOGETHER
      SongTabs       a tab for each song the band is recording                                          (SongTabs.*)
      TransportBar   play and record, the read-out, loop, punch, click, count-in, snap   (TransportBar.*)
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

class StudioView final : public Component,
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
    void mouseDown (const MouseEvent&) override   { grabKeyboardFocus(); }

    // the panels that open over the view
    void showExport();
    void showSettings();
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
    PianoRoll pianoRoll { arrange };     // the pane under the lanes, while a MIDI clip is open in it
    void openPianoRoll (int clipId);     // 0 closes it
    MixerPane mixer { arrange };         // the song's mixer, in the same place (one or the other)
    void showMixer (bool);
    EffectsPanel effects { arrange };    // a track's effects, in the same place again
    void showEffects (bool);             // (nothing where the panel cannot show a plugin)
    void openEffectInPanel (int trackId, int effectId);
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
    /** Adds an empty track: "audio", "midi", "bus", "folder" or "master". */
    void addTrack (const String& kind);
    std::function<void (const String& left, const String& right)> onStatus;   // the app's help line shows these
    bool drawOwnStatus = true;           // false while the app's help line shows them instead

private:
    void projectSwitched();
    void showSheet (std::unique_ptr<Component> card);
    String hintForEmptyLanes();

    IconButton settingsButton { "Studio settings", icons::gear(), "Studio settings: how tracks are coloured" },
               addButton { "Add", icons::plus(), "Record a player, or add an empty track" },
               zoomOutButton { "Zoom out", icons::minus(), "Zoom out (Cmd and minus, or pinch)" },
               zoomInButton { "Zoom in", icons::plus(), "Zoom in (Cmd and plus, or pinch)" },
               zoomFitButton { "Fit", icons::fit(), "Zoom to the selection, or to everything (Z)" },
               shorterButton { "Shorter", icons::minus(), "Shorter tracks (Alt-Cmd-scroll)" },
               tallerButton { "Taller", icons::plus(), "Taller tracks (Alt-Cmd-scroll)" },
               effectsButton { "Effects", {}, "The effects of the track you click: each with its own plugin (D)" },
               mixerButton { "Mixer", {}, "The song's mixer: a channel strip for every track, bus and the master (X)" };
    std::unique_ptr<Playhead> playhead;
    std::unique_ptr<StudioEmpty> emptyState;
    std::unique_ptr<Sheet> sheet;
    std::unique_ptr<VBlankAttachment> vblank;
    std::unique_ptr<Timer> testDriver;   // only in a test copy: see StudioTest.cpp

    Rectangle<int> cornerArea, statusArea, widthCaption, heightCaption;
    int statusRightEdge = 0;
    String shownFolder;
    int shownOpened = 0;
    int lastTrack = 0;                   // the track clicked last: its header, or a clip on it
    void trackClicked (int trackId);
    void showPanelTrack();               // scrolls so that the track stands above the panel
    bool settingBars = false, fitWhenSized = true;
    uint32 statusSaidAt = 0;
    String statusLeft, statusRight;
    int ticks = 0;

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
