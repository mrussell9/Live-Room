#pragma once

#include "Arrange.h"

namespace studio
{
/** One take of the track heard alone, or (if it is the one heard alone now) the chosen parts again. */
void toggleAudition (Arrange&, int trackId, int pass);

/** The lanes (Design/05-studio.md sections 5 and 6): every track's clips, drawn only where they are in view, and all
    the editing done with the mouse. A clip: body in a dark shade of its track's colour, the waveform or notes in the
    full colour, a 13 px name strip (dropped at small height) with "take n" after the name when takes lie beneath it.
    Selected or under the pointer, at medium height or taller: square fade handles at the top corners, the gain handle
    at the top centre with a line across at its level, the takes badge at the bottom left.
    An empty lane: a click in its upper half moves the playhead (a drag there does nothing); in its lower half a drag
    draws a box that selects clips and a click deselects. A take lane: sweep to comp, click a dim piece to use it,
    double-click to use the whole take, Option-click to hear that take alone until the next click. A row with nothing
    of the chosen band take says "Not in Take n" and why; during a take, a row left out says why it is not recorded.
    The Song master's lane is pinned at the foot, hatched. A song file or an effect dragged from the browser lands on
    the track under the pointer. */
class Lanes final : public Component,
                    public DragAndDropTarget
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
    var describe();                      // for a test copy: rows' words, the audition, the pinned master, the drop target

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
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
    enum class Drag { none, pending, move, trimStart, trimEnd, fadeIn, fadeOut, gain, band, comp, point, locate };

    Hit hitAt (Point<int>);
    void setHover (Hit);
    void setLaneHelp (const String& name, const String& text);   // a take lane's hover help; empty: none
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
    /** A row with nothing in the chosen band take ("Not in Take n") shows no clips in its main lane, only the words;
        the other takes stay in its take lanes. */
    static bool hidesClips (const TrackRow& row)   { return row.notIn.isNotEmpty(); }
    void drawClip (Graphics&, const TrackRow&, const ClipBox&, Rectangle<int>, Shown);
    void drawSeparating (Graphics&, const ClipBox&, Rectangle<int> clipRect);   // the job's label and bar on the Original's clip
    struct JobHit { Rectangle<int> area; int importId = 0; String action; };
    std::vector<JobHit> jobHits;          // the label's words that can be clicked, where they were last drawn
    void drawWave (Graphics&, const ClipBox&, Rectangle<int> body, Colour, Rectangle<int> clipBounds);
    void drawNotes (Graphics&, const ClipBox&, Rectangle<int> body, Colour, Rectangle<int> clipBounds);
    void drawLiveTake (Graphics&, const TrackRow&, Rectangle<int> clipBounds);
    void drawSubLanes (Graphics&, const TrackRow&, Rectangle<int> clipBounds);
    void drawFolder (Graphics&, const TrackRow&, Rectangle<int> clipBounds);
    void drawRowWords (Graphics&, const TrackRow&, Rectangle<int> clipBounds);   // "Not in Take 3: ...", "Not being recorded: ..."
    void drawHandovers (Graphics&, const TrackRow&, Rectangle<int> clipBounds);  // a small cross where one take hands over to another
    void drawMaster (Graphics&, Rectangle<int> clipBounds);
    String rowWords (const TrackRow&) const;
    int masterHeight();                  // the pinned Song master's lane (0: none)
    int dropRow = -1;                    // the row a dragged item would land on (-1: none)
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
}
