#pragma once

#include "MainComponent.h"

//==============================================================================
/** THE STAGE TAB (Design/03-stage.md; the plan is docs/stage3-plan.md). The room with the band standing in it,
    under the Stage's own toolbar: Perform / Edit, Add player (Edit), the scenes, the click and the tempo. Record
    take is the window's, placed at the toolbar's right end (toolbarRightReserve), as on the Mixer.

    Perform is for playing, Edit adds the controls that change the band. The mode is the panel's alone: not in
    the engine, not in session.xml, not sent to phones. An empty band is always in Edit.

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

    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;   // P, Escape; the rest go to the window's commands
    void refresh()                     { stale = true; }
    void tick();
    void select (int memberId);        // a player or one of their instruments (0: nobody)
    int selected() const               { return room.selectedId; }
    bool isEditing() const             { return editing || engine.members.isEmpty(); }
    void setEditing (bool);
    void saveNewScene();               // the band as it is now, as a new scene after the current one, then its name is typed
    String test (const StringArray& words);   // developer aid (Studio/StudioTest.cpp, "do stagetab ..."): puts the tab in a given state

    // what the window does for it (MainComponent keeps the menus every tab shares)
    std::function<void (int memberId, Component* target)> onContextMenu, onActivate;
    std::function<void (Component* target)> onAddPlayer;
    std::function<void (const String&)> onMessage;   // something to say in the help line until the next thing
    int toolbarRightReserve = 0;       // room left free at the toolbar's right end for Record take

    RoomComponent room;

private:
    class Drawn;
    class TempoField;

    void update();
    void fillToolbar();
    void layoutToolbar();
    void showSceneMenu();
    void startSceneRename (int index);
    void say (const String&);

    static constexpr int barHeight = ui::toolbarHeight;

    Engine& engine;
    MemberStrip strip;
    bool stale = true;
    bool editing = false;
    String said;
    double saidAt = 0.0;

    // the toolbar
    TextButton performButton { "Perform" }, editButton { "Edit" }, addButton { "Add player" };
    TextButton previousButton, nextButton, updateButton { "Update" }, saveNewButton { "Save as new" };
    TextButton signatureButton { "4/4" }, tapButton { "Tap" };
    std::unique_ptr<Drawn> sceneSelector, nextReadout, clickButton, beatLights;
    std::unique_ptr<TempoField> tempo;
    std::unique_ptr<TextEditor> sceneName;   // the name of a scene being typed, over the selector
    Array<int> dividers;                     // where the lines between the toolbar's groups are
    int shownBeat = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StagePanel)
};
