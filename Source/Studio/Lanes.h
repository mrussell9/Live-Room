#pragma once

#include "Arrange.h"

namespace studio
{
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
}
