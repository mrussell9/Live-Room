#pragma once

#include "Arrange.h"

namespace studio
{
/** The read-out in the middle of the transport bar: where the playhead is in bars and beats and in minutes
    and seconds, the tempo and the time signature. The tempo can be dragged up and down or typed; the
    signature opens a menu. Only the part whose text changed is redrawn.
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

    static constexpr int width = 346;

private:
    void typeTempo();

    Arrange& a;
    Rectangle<int> barCell, timeCell, tempoCell, signatureCell;
    String barText, timeText, tempoText, signatureText;
    int state = 0;                       // 0 stopped, 1 playing, 2 recording, 3 counting in
    bool draggingTempo = false;
    double tempoAtDown = 120.0, pendingTempo = 0.0;
    std::unique_ptr<TextEditor> tempoBox;
};

//==============================================================================
/** The Studio's transport bar: the project, play and record, the read-out, loop, punch, click and count-in,
    and the editing switches (snap, the split tool, follow).
*/
class TransportBar final : public Component
{
public:
    explicit TransportBar (Arrange&);

    void paint (Graphics&) override;
    void resized() override;
    void refresh();                      // the transport, project or switches changed
    void tick (int64 position);          // call often: keeps the read-out moving

    std::function<void()> onProjectMenu, onExport;
    IconButton projectButton { "Project", {} };

    // what the buttons do, also reached from the keyboard
    void togglePlay();
    void toggleRecord();
    void toggleLoop();
    void togglePunch();
    void toggleClick();

private:
    void showCountInMenu();
    void showGridMenu();

    Arrange& a;
    IconButton startButton { "Start", icons::toStart(), "Back to the start (Return)" },
               playButton { "Play", icons::play(), "Play or stop (space bar)" },
               recordButton { "Record", icons::record(), "Record the armed players (R)" },
               loopButton { "Loop", icons::loop(), "Loop: play the loop range round and round (L). Drag in the ruler to set it" },
               punchButton { "Punch", icons::punch(), "Punch: record only inside the punch range. Alt-drag in the ruler to set it" },
               clickButton { "Click", icons::metronome(), "Click (K)" },
               countInButton { "Count-in", {}, "How many bars of click are counted in before recording starts" },
               snapButton { "Snap", icons::magnet(), "Snap to the grid (N). Hold shift while dragging to go without it" },
               gridButton { "Grid", {}, "What moves and cuts snap to" },
               splitButton { "Split", icons::scissors(), "Split tool (T): click a clip to cut it there. Cmd-T cuts the selected clips at the playhead" },
               followButton { "Follow", icons::follow(), "Follow the playhead (F)" },
               exportButton { "Export", {}, "Export the mix, or every track, as audio files (Cmd-E)" };
    PositionDisplay display;
    Array<int> dividers;
    bool dirtyShown = false;
};
}
