#pragma once

#include "MainComponent.h"

//==============================================================================
/** THE STAGE TAB (Design/03-stage.md; the plan is docs/stage3-plan.md). The room with the band standing in it.

    It owns the room as MixerPanel owns its strips. Everything here runs on the message thread and changes the
    band only through the engine's setters, so phones see each change at their next poll. refresh() only notes
    that something changed; tick() (30 times a second) does the work. No Member* is kept between calls:
    callbacks hold ids and look the member up again.
*/
class StagePanel final : public Component
{
public:
    explicit StagePanel (Engine&);
    ~StagePanel() override;

    void resized() override;
    void refresh()                     { stale = true; }
    void tick();
    void select (int memberId);        // a player or one of their instruments (0: nobody)
    int selected() const               { return room.selectedId; }
    String test (const StringArray& words);   // developer aid (Studio/StudioTest.cpp, "do stagetab ..."): puts the tab in a given state

    // what the window does for it (MainComponent keeps the menus every tab shares)
    std::function<void (int memberId, Component* target)> onContextMenu, onActivate;

    RoomComponent room;

private:
    void update();

    Engine& engine;
    MemberStrip strip;
    bool stale = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StagePanel)
};
