#pragma once

#include "InspectorList.h"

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
    void paintOverChildren (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;   // P, Escape; the rest go to the window's commands
    void refresh()                     { stale = true; }
    void tick();
    void select (int memberId);        // a player or one of their instruments (0: nobody)
    int selected() const               { return selectedId; }
    bool isEditing() const             { return editing || engine.members.isEmpty(); }
    void setEditing (bool);
    void saveNewScene();               // the band as it is now, as a new scene after the current one, then its name is typed
    bool levelsLocked() const          { return lockLevels; }   // (View > Lock levels in Perform)
    void setLevelsLocked (bool);
    String test (const StringArray& words);   // developer aid (Studio/StudioTest.cpp, "do stagetab ..."): puts the tab in a given state

    // what the window does for it (MainComponent keeps the menus every tab shares)
    std::function<void (int memberId, Component* target)> onContextMenu, onActivate;
    std::function<void (const String&)> onMessage;   // something to say in the help line until the next thing
    std::function<void()> onAudioSettings;
    std::function<void (int memberId)> onDrumNotes, onOpenInMixer, onSelectionChanged;
    std::function<void (int playerId)> onOpenMix;   // the Mixes tab, on this player's mix (the link on their marker)
    std::function<void()> onHatPedal, onShowPhones;
    std::function<void (Component* from)> onMidiMonitor;
    void showInspector (bool);
    void showAddSheet();               // Add player: the sheet over the Stage
    void closeAddSheet();
    void added (int memberId);         // something was just added: Edit, it selected, the inspector open
    bool isInspectorShown() const      { return inspectorShown; }
    int toolbarRightReserve = 0;       // room left free at the toolbar's right end for Record take

    RoomComponent room;

private:
    class Drawn;
    class TempoField;
    class Marker;
    class EmptyCard;
    class Inspector;
    class ScenesPopover;
    class AddSheet;

    void update();
    String structure() const;
    void rebuildMarkers();
    void fillMarkers();
    void placeMarkers();
    void fillRow (ChannelStrip&, Member&, bool narrow);
    std::unique_ptr<ChannelStrip> makeRow (int memberId);   // a compact strip for an instrument, its callbacks set
    void fillInspector();
    void fillSections (InspectorList&, Member& instrument, Member& player);
    static StringArray ampNames (const Member&);
    static int ampChoice (const Member&);
    void showAmpMenu (int memberId, Rectangle<int> screenArea);
    void setAmp (int memberId, int choice);
    void showHearsMenu (int ownerId, Rectangle<int> screenArea);
    void askToRemove (int memberId, Component* near);   // near == nullptr: the Delete key (no menu, the selected one)
    void removeNow (int memberId);
    void step (bool players, int direction);
    String soundLine (const Member&, Colour& dot) const;   // what an instrument plays through, or what is wrong
    bool recordingTake() const;                            // a band take is being recorded (Record take)
    bool inTake (const Member&) const;                     // ...and this instrument has tracks in it
    bool leftOutOfTake (const Member&) const;              // ...and this one is live but has none: it says so until Stop
    Rectangle<int> noticeArea() const;                     // where the sentence naming them is drawn
    void mixLinkClicked (int ownerId);                     // the headphones link on a marker: the Mixes tab on their mix
    void hearsLineClicked (int ownerId);                   // "Hears nothing" on a marker: Edit, the player, the Hears through menu
    void soundLineClicked (int memberId, Rectangle<int> screenArea);
    void showInputMenu (int memberId, Rectangle<int> screenArea);
    void showPluginMenu (int memberId, Rectangle<int> screenArea);
    void showAttachMenu (int ownerId, Component* target);
    void locked();                     // a locked fader was touched: say why, and pulse the Perform / Edit switch
    Colour colourOf (const Member&) const;
    void loadViewSettings();
    void saveViewSettings() const;
    void readPresets();                // the preset or kit name for the sound lines, one instrument at a time
    void fillToolbar();
    void layoutToolbar();
    void showScenes (bool pinned = false);   // the setlist popover (pinned: not modal, for a test copy)
    void startSceneRename (int index);
    void say (const String&);

    static constexpr int barHeight = ui::toolbarHeight;

    Engine& engine;
    std::unique_ptr<Inspector> inspector;
    std::unique_ptr<AddSheet> addSheet;
    Component::SafePointer<CallOutBox> scenesBox;
    Component::SafePointer<Component> scenesPopover;   // (the ScenesPopover inside scenesBox, while it is open)
    std::unique_ptr<ScenesPopover> pinnedScenes;
    std::unique_ptr<CallOutBox> pinnedScenesBox;
    bool inspectorShown = true;
    int inspectorWidth = 300;
    bool stale = true;
    bool editing = false;
    bool lockLevels = true;
    int selectedId = 0;                // the selected instrument (its player is room.selectedId)
    uint32 pulseUntil = 0;             // the Perform / Edit switch is outlined until then
    OwnedArray<Marker> markers;
    String shownStructure;
    std::unique_ptr<EmptyCard> emptyCard;
    std::map<int, String> presetNames; // by instrument id: what readPresets last found
    int presetTurn = 0, presetTicks = 0, recordingTicks = 0;
    bool narrowMarkers = false;
    Component hidden;                  // the input and plugin menus are the Stage's own ChannelControls, borrowed
    int menuTarget = 0;
    std::unique_ptr<ChannelControls> picker;
    String said;
    double saidAt = 0.0;
    String notice;                     // while a take is recorded: the live instruments left out of it, and why
    bool pretendTake = false;          // (a test copy: shown as while a take is recorded, without recording)

    // the toolbar
    TextButton performButton { "Perform" }, editButton { "Edit" }, addButton { "Add player" };
    TextButton previousButton, nextButton, updateButton { "Update" }, saveNewButton { "Save as new..." };
    TextButton signatureButton { "4/4" }, tapButton { "Tap" };
    std::unique_ptr<Drawn> sceneSelector, nextReadout, clickButton, beatLights;
    std::unique_ptr<TempoField> tempo;
    std::unique_ptr<TextEditor> sceneName;   // the name of a scene being typed, over the selector
    Array<int> dividers;                     // where the lines between the toolbar's groups are
    int shownBeat = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StagePanel)
};
