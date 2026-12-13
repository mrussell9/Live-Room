#pragma once

#include "Arrange.h"

namespace studio
{
/** The grid's lines below the beat, drawn the same in the ruler and the lanes: halvings of the beat down to the grid
    in force (Auto: down to what it has picked at this zoom), each only while its lines stand 6 px apart or more.
    0: none; 1: the 1/2 beat; 2: the 1/4 beat; and so on. */
inline int subdivisionLevels (const Arrange& a, double pixelsPerBeat)
{
    const auto finest = a.gridBeats (a.gridInForce());
    int levels = 0;

    for (double step = 0.5; step >= finest - 1.0e-9 && pixelsPerBeat * step >= 6.0 && levels < 6; step *= 0.5)
        ++levels;

    return levels;
}

/** A grid line's colour down the lanes, fainter the finer it is: 0 the bar, 1 the beat, 2 the 1/2 beat, 3 the 1/4 ... */
inline Colour gridLineColour (int level)
{
    static constexpr uint8 alpha[] = { 0x28, 0x19, 0x13, 0x0d, 0x09, 0x07, 0x06, 0x06 };
    return Colours::white.withAlpha (alpha[jlimit (0, 7, level)]);
}

/** The ruler block (Design/05-studio.md section 3): three rows, each with one job, so nothing hides behind a modifier.
      Bars     20 px  bar numbers and ticks; the loop bar on its top 6 px, with a short leg at each end.
                      Click: the playhead. Drag in empty ruler: draw the loop. Drag an end: resize. Drag the middle:
                      move it. Double-click the loop: on / off. (Alt-drag: the punch range, as before.)
      Time     14 px  minutes and seconds; the punch bar on its bottom 4 px, dim red off, bright red on.
                      Drag: draw the punch range. Drag an end: resize. Double-click: punch on / off.
      Markers  16 px  a flag per marker with its name. Click a flag: the playhead there. Drag it: move (one undo step).
                      Double-click a flag: rename. Double-click empty: add one and type its name.
    Right-click anywhere gives the loop, punch and marker menu as before. Shift while dragging ignores the snap.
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
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseWheelMove (const MouseEvent&, const MouseWheelDetails&) override;
    void mouseMagnify (const MouseEvent&, float) override;

    std::function<void (const MouseEvent&, const MouseWheelDetails&)> onWheel;
    std::function<void (const MouseEvent&, float)> onMagnify;

    struct DrawnText { String text; Rectangle<int> area; };
    std::vector<DrawnText> drawnText;   // (a test copy) every number and marker name the last paint drew, where

    enum class Row { bars, time, markers };
    Row rowAt (int y) const;
    Rectangle<int> rowArea (Row) const;
    var describe() const;               // for a test copy: the rows, the loop and punch bars, the flags

private:
    enum class Drag { none, locate, newLoop, loopStart, loopEnd, loopMove, newPunch, punchStart, punchEnd, marker };
    Drag zoneAt (Point<int>) const;
    void showMenu();
    void setHelpFor (Point<int>);
    void paintBars (Graphics&, Rectangle<int> clip);
    void paintTime (Graphics&, Rectangle<int> clip);
    void paintMarkers (Graphics&, Rectangle<int> clip);
    int flagAt (Point<int>) const;      // the marker whose flag (or name) is there in the markers row, or -1

    Arrange& a;
    Drag drag = Drag::none;
    int64 anchor = 0, startAtDown = 0, endAtDown = 0, menuAt = 0;
    int menuMarker = -1, draggedMarker = -1;
    std::optional<int64> markerPreview;  // where the dragged flag would land
    bool moved = false;
};
}
