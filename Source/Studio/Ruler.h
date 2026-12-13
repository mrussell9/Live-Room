#pragma once

#include "Arrange.h"

namespace studio
{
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
