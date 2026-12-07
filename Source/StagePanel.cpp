#include "StagePanel.h"

/*  THE STAGE TAB. See StagePanel.h for how it is driven, and docs/stage3-plan.md for what is built in this stage
    and what is left out because the engine cannot back it yet.
*/

//==============================================================================
StagePanel::StagePanel (Engine& e)  : room (e), engine (e), strip (e, room)
{
    addAndMakeVisible (room);
    addAndMakeVisible (strip);

    room.onSelectionChanged = [this] { strip.refresh(); resized(); };
    room.onContextMenu = [this] (int id, Component* target) { if (onContextMenu != nullptr) onContextMenu (id, target); };
    room.onActivate = [this] (int id, Component* target) { if (onActivate != nullptr) onActivate (id, target); };
}

StagePanel::~StagePanel() = default;

void StagePanel::select (int memberId)
{
    room.select (memberId);
}

void StagePanel::update()
{
    stale = false;
    room.sync();
    strip.refresh();
    resized();
}

void StagePanel::tick()
{
    if (stale)
        update();

    room.refreshMeters();
}

void StagePanel::resized()
{
    auto area = getLocalBounds();
    strip.setBounds (area.removeFromBottom (strip.idealHeight()));
    room.setBounds (area);
}
