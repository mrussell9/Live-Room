#pragma once

#include "Arrange.h"

namespace studio
{
/** The browser (key B, the right side panel): effects to add and the song's own files.
    Design/05-studio.md section 10.

    An empty shell for now (step V0 of docs/stage4-plan.md): nothing makes one yet and it draws nothing.
    It is filled in by its own step of the plan.
*/
class StudioBrowser final : public Component
{
public:
    explicit StudioBrowser (Arrange&);

    void refresh();                      // after the song, the tracks or the selection changed
    void tick();                         // once per screen refresh, for anything that moves
    void describe (DynamicObject&) const;   // what it shows, for a test copy's driver

private:
    [[maybe_unused]] Arrange& a;         // (used once the step that fills it in lands)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StudioBrowser)
};
}
