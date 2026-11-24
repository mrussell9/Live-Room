#pragma once

#include "TransportBar.h"
#include "PianoRoll.h"

/** The Studio tab: Live Room's arrange view.

    HOW IT IS PUT TOGETHER
      TransportBar   the project, play and record, the read-out, loop, punch, click, count-in, snap   (TransportBar.*)
      Ruler          bars and beats, the loop and punch ranges                                          (Ruler.cpp)
      HeaderList     one TrackHeader per track, down the left                                           (TrackHeader.cpp)
      Lanes          the clips, and every edit made with the mouse                                      (Lanes.cpp)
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
    void showProjectName (bool renaming);
    void closeSheet();
    String nameProject (bool renaming, const String& name);   // makes or renames the project; returns what went wrong, if anything
    bool sheetOpen() const                        { return sheet != nullptr; }

    // The parts (public so that the developer's test driver, StudioTest.cpp, can reach them).
    Engine& engine;
    Arrange arrange;
    TransportBar bar { arrange };
    Component timeline;                  // holds the ruler, the lanes and the playhead, and clips them to its edges
    Ruler ruler { arrange };
    Lanes lanes { arrange };
    HeaderList headers { arrange };
    PianoRoll pianoRoll { arrange };     // the pane under the lanes, while a MIDI clip is open in it
    void openPianoRoll (int clipId);     // 0 closes it
    ScrollBar acrossBar { false }, downBar { true };
    int64 shownPosition() const                   { return playheadAt; }

    struct FrameStats { int frames = 0; double totalMs = 0.0, slowestMs = 0.0; };
    FrameStats frameStats;               // the work done each screen refresh, for the developer's read-out

private:
    class Playhead;
    class EmptyState;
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
    void showProjectMenu();
    void showAddMenu();
    void projectSwitched();
    void fetchMessage();
    void showSheet (std::unique_ptr<Component> card);
    String hintForEmptyLanes();

    IconButton addButton { "Add", icons::plus(), "Record a band member, or add an empty track" },
               zoomOutButton { "Zoom out", icons::minus(), "Zoom out (Cmd and minus, or pinch)" },
               zoomInButton { "Zoom in", icons::plus(), "Zoom in (Cmd and plus, or pinch)" },
               zoomFitButton { "Fit", icons::fit(), "Zoom to the selection, or to everything (Z)" },
               shorterButton { "Shorter", icons::minus(), "Shorter tracks (Alt-Cmd-scroll)" },
               tallerButton { "Taller", icons::plus(), "Taller tracks (Alt-Cmd-scroll)" };
    std::unique_ptr<Playhead> playhead;
    std::unique_ptr<EmptyState> emptyState;
    std::unique_ptr<Sheet> sheet;
    std::unique_ptr<VBlankAttachment> vblank;
    std::unique_ptr<Timer> testDriver;   // only in a test copy: see StudioTest.cpp

    Rectangle<int> bannerArea, cornerArea, statusArea, widthCaption, heightCaption;
    int statusRightEdge = 0;
    String message;                      // what the engine has to say (a sample-rate mismatch, a file it can't read)
    String shownFolder;
    bool messageStale = true, settingBars = false, fitWhenSized = true;
    uint32 messageFetchedAt = 0, statusSaidAt = 0;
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
