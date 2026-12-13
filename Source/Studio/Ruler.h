#pragma once

#include "Arrange.h"

namespace studio
{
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
}
