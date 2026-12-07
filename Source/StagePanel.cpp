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

//==============================================================================
namespace
{
var rectIn (const Component& c, Rectangle<int> r, const Component& window)
{
    const auto at = window.getLocalArea (&c, r);
    auto* o = new DynamicObject();
    o->setProperty ("x", at.getX());
    o->setProperty ("y", at.getY());
    o->setProperty ("w", at.getWidth());
    o->setProperty ("h", at.getHeight());
    return var (o);
}
}

String StagePanel::test (const StringArray& w)
{
    update();
    const auto verb = w[0];

    if (verb == "select")
    {
        select (w[1] == "none" ? 0 : w[1].getIntValue());
    }
    else if (verb == "dump")
    {
        auto* window = getTopLevelComponent();
        auto* root = new DynamicObject();
        root->setProperty ("selected", selected());
        root->setProperty ("room", rectIn (room, room.getLocalBounds(), *window));
        root->setProperty ("scene", engine.currentScene);
        File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
    }
    else
    {
        return "unknown: stagetab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
