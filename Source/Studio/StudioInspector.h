#pragma once

#include "Arrange.h"

namespace studio
{
/** The inspector (key I, the left side panel): readings that explain the selected track and clip,
    and the home of the track's colour. Design/05-studio.md section 9.

    An empty shell for now (step V0 of docs/stage4-plan.md): nothing makes one yet and it draws nothing.
    It is filled in by its own step of the plan.
*/
class StudioInspector final : public Component
{
public:
    explicit StudioInspector (Arrange&);

    void refresh();                      // after the song, the tracks or the selection changed
    void tick();                         // once per screen refresh, for anything that moves
    void describe (DynamicObject&) const;   // what it shows, for a test copy's driver

private:
    [[maybe_unused]] Arrange& a;         // (used once the step that fills it in lands)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioInspector)
};
}
