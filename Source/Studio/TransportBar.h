#pragma once

#include "Arrange.h"

namespace studio
{
/** The two counters, the tempo and the time signature, in one well in the toolbar (Design/05-studio.md section 2,
    controls 8 to 11). The bars counter is dragged up or down a beat at a time, or double-clicked to type a position
    ("17", "17.3"); the time counter is double-clicked to type one ("1:19.2"). The tempo is dragged (Shift: tenths)
    or typed; the signature opens a menu. Where the time counter has given way to a narrow window, a click on the
    bars counter shows the time in its place, and another click the bars again. Only a cell whose text changed is
    redrawn.
*/
class PositionDisplay final : public Component,
                              public SettableTooltipClient
{
public:
    explicit PositionDisplay (Arrange&);

    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void tick (int64 position);

    void setShowTime (bool);             // false: the time counter has given way
    void setShowUnit (bool);             // false: "bpm" has given way (before the time counter does)
    static constexpr int barWidth = 70, timeWidth = 88, tempoWidth = 92, tempoNoUnit = 62, signatureWidth = 40;
    static int widthFor (bool withTime, bool withUnit = true)
    {
        return (withTime ? barWidth + timeWidth : barWidth) + (withUnit ? tempoWidth : tempoNoUnit) + signatureWidth;
    }

    /** Where a typed position lands, in samples: "17" or "17.3" (bar, beat; from 1) and "1:19.2", "79.2" or
        "1:02:03" (time). -1 if the text says no position. */
    static int64 parseBars (const String&, double samplesPerBeat, int beatsPerBar);
    static int64 parseTime (const String&, double sampleRate);

    var describe (Point<int> offset) const;   // (offset: where the toolbar is in the view)

private:
    enum class Cell { none, bars, time, tempo, signature };
    Cell cellAt (Point<int>) const;
    void type (Cell);
    bool showsTimeInBars() const         { return ! showTime && swapped; }

    Arrange& a;
    Rectangle<int> barCell, timeCell, tempoCell, signatureCell;
    String barText, timeText, tempoText, signatureText;
    int state = 0;                       // 0 stopped, 1 playing, 2 recording, 3 counting in
    bool showTime = true, swapped = false, showUnit = true;
    Cell dragging = Cell::none;
    bool moved = false;
    double tempoAtDown = 120.0, pendingTempo = 0.0;
    int64 positionAtDown = 0;
    std::unique_ptr<TextEditor> box;
    Cell boxCell = Cell::none;
};

//==============================================================================
/** The Studio's toolbar after the song tabs (Design/05-studio.md section 2): Go to start, Stop, Play, Record take
    with what it will record and the "1 left out" sign, the counters, Loop, Punch, Click and Count-in, the two tools
    (Pointer, Split), Snap, Grid and Follow, then at the right zoom, the three panel buttons, Export and the overflow
    menu. Every control is 22 px high but the transport buttons, Record take and the counters (26).

    In a narrow window things give way rather than wrap (the view chooses how much: GiveWay): the zoom buttons go
    into the overflow menu, the time counter hides, Record take says only its target ("● Band"). The song tabs
    becoming one menu is the song tabs' own (SongTabs::setCompact).
*/
class TransportBar final : public Component
{
public:
    explicit TransportBar (Arrange&);
    ~TransportBar() override;

    void paint (Graphics&) override;
    void resized() override;
    void refresh();                      // the transport, project, band, panels or switches changed
    void tick (int64 position);          // every screen refresh: keeps the read-out moving

    std::function<void()> onExport, onSettings;
    std::function<void (Component& under)> onExperimental;   // the flask button: the Experimental menu under it (U1)
    std::function<void()> onLayoutChanged;   // what it needs across changed (Record take's words): the view lays out again
    std::function<void (int memberId)> onOpenOnStage;

    enum Panel { inspectorPanel, zonePanel, browserPanel };
    std::function<void (int panel)> onPanel;          // a panel button pressed: show or hide that panel
    std::function<bool (int panel)> panelOpen;

    struct GiveWay { bool zoom = true, time = true, longRecord = true, tempoUnit = true; };
    int widthFor (GiveWay, int songsWidth, bool topBar) const;   // how wide the window must be for that row to show all it is let show

    /** Revision S1 (Design/05-studio.md): the bar covers the window's top bar and the toolbar row under it. The top bar
        holds the transport (centred), the "n not recorded" sign at its right; the window's own LIVE ROOM, Stage / Studio
        pills and Output master stand over it (leftReserve, rightReserve: what they take at each end). The toolbar row has
        the song tabs (the view's, up to songsRight), then the icons. Only the buttons take the mouse. */
    static constexpr int topRow = pt::topHeight, toolRow = 44;
    int leftReserve = 308, rightReserve = 260, songsRight = 0;
    void setGiveWay (GiveWay);
    GiveWay giveWay() const              { return given; }

    // what the buttons do, also reached from the keyboard
    void togglePlay();                   // Space: plays, or stops what plays or records
    void stop();
    void toggleRecord();                 // R and Record take: the Studio's own Record take (Studio::recordTake), or Stop
    void toggleLoop();
    void togglePunch();
    void toggleClick();
    void zoomIn();
    void zoomOut();
    void zoomFit();

    /** For a test copy: every control, where it is, what it says and whether it shows. */
    var describe() const;
    Array<const Button*> zoomButtons() const   { return { &zoomOutButton, &zoomFitButton, &zoomInButton }; }

private:
    class WordButton;
    void showCountInMenu();
    void showGridMenu();
    void showLeftOut();
    void showOverflow();
    String recordHelp (const Studio::RecordTarget&) const;
    int layOut (GiveWay, int width, bool apply);   // the width it took (the wider row)
    int topWanted = 0, toolWanted = 0;             // (each row's, from the last layOut)

    Arrange& a;
    IconButton startButton { "Go to start", icons::toStart(), "Return" },
               stopButton { "Stop", icons::stop(), "Space. After a recording the playhead goes back where the take began. Again: back to where play began" },
               playButton { "Play", icons::play(), "From the playhead. Space" },
               loopButton { "Loop", icons::loop(), "Plays the light bar in the ruler round and round. L" },
               punchButton { "Punch in/out", icons::punch(), "Records only inside the red bar in the ruler. Drag in the time ruler to draw the range" },
               clickButton { "Click", icons::metronome(), "K" },
               countInButton { "Count-in", {}, "Bars of click before recording starts. Click to choose" },
               pointerButton { "Smart pointer", {}, "Moves, trims, fades and sets gain depending on where you point at a clip" },
               splitButton { "Split tool", {}, "Click a clip to cut it. T. Cmd T splits at the playhead" },
               snapButton { "Snap", icons::magnet(), "Drags stick to the grid. N. Hold Shift to ignore it" },
               gridButton { "Grid", {}, "What drags and cuts stick to" },
               followButton { "Follow", icons::follow(), "The view keeps up with the playhead. F" },
               zoomOutButton { "Zoom out", icons::minus(), "Cmd -" },
               zoomFitButton { "Fit", icons::fit(), "The selection, or the whole song. Z the selection, Shift Z the song" },
               zoomInButton { "Zoom in", icons::plus(), "Cmd =" },
               inspectorButton { "Inspector", {}, "What the chosen track is, and where its sound comes from. I" },
               zoneButton { "Lower zone", {}, "The Song mixer, the Editor and Effects. X, E, D" },
               browserButton { "Browser", {}, "Effects to add to a track. B" },
               exportButton { "Export", {}, "A mix of the song, and a file per track if you want. Cmd E" },
               experimentalButton { "Experimental", icons::flask(), "Separate a song's instruments, and what it made. Made by the computer: it may be wrong in places" },
               overflowButton { "More", {}, "What has no room in the toolbar: zoom" };
    std::unique_ptr<WordButton> recordButton, leftOutButton;
    PositionDisplay display;
    Array<int> dividers;
    GiveWay given;
    String recordWords;                  // what Record take said when last laid out
    int leftOutCount = -1;
    int ticks = 0;
};
}
