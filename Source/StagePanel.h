#pragma once

#include "InspectorList.h"
#include "PlayerNeeds.h"

class PlayerScreen;
class ThinStrip;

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
    bool keyPressed (const KeyPress&) override;   // the Stage's keys; the rest go to the window's commands
    void refresh()                     { stale = true; }
    void tick();
    void select (int memberId);        // a player or one of their instruments (0: nobody)
    int selected() const               { return selectedId; }
    bool settingsWanted() const;       // the older panel is open (only without the players' screens: their gear is in GearSidebar)

    /*  A PLAYER'S SCREEN (Design/03-stage.md revision S; PlayerScreen.h). Somebody is selected: their screen shows, over the
        room. Nobody is: the whole room. `screens` is off only in a test copy that runs the embed trial, which stands
        in the same place: the Stage is then as it was before revision S. */
    bool screens = true;
    int openPlayer() const;                              // whose screen is open (0: the whole room)
    Array<int> playersInOrder() const;                   // as the strip has them
    needs::Take take() const;                            // the band take being recorded, if one is
    void goToFix (const needs::Need&);                   // S3.1: the one place that mends it
    void makeLive (int memberId)       { setState (memberId, true); }
    String idleHelp() const;                             // the help line while the pointer is over nothing in particular
    bool pluginMayShow() const;                          // small panels open in windows of their own then (S5): a plugin is above all we draw
    static void callOut (std::unique_ptr<Component> content, Component& from, Component& window, bool ownWindow);
    void saveNewScene();               // the band as it is now, as a new scene after the current one, then its name is typed
    void updateScene();                // the current scene replaced with the band as it is now (the setlist's Update, Cmd S)
    String test (const StringArray& words);   // developer aid (Studio/StudioTest.cpp, "do stagetab ..."): puts the tab in a given state

    // what the window does for it (MainComponent keeps the menus every tab shares)
    std::function<void (const String&)> onMessage;   // something to say in the help line until the next thing
    std::function<void()> onAudioSettings;
    std::function<void (int memberId)> onDrumNotes, onSelectionChanged;
    std::function<void (int playerId, bool withOutputMenu)> onOpenMix;   // the Mixes tab, on this player's mix (the Mix link; "No headphones chosen" with its Hears through menu open)
    std::function<void()> onHatPedal, onShowPhones;
    void openFromStudio (int memberId);      // a track's plugin is its player's: their screen, with the way back to the Studio
    std::function<void()> onBackToStudio;
    std::function<void (Component* from)> onMidiMonitor;
    void showAddSheet();               // Add player: the sheet over the Stage
    void showAddSheet (const String& place);   // ...opened from a free place in the room (P4): its kind chosen, that place wished for
    void closeAddSheet();
    void added (int memberId);         // something was just added: it selected, the inspector open
    int toolbarRightReserve = 0;       // room left free at the toolbar's right end for Record take
    int toolbarRightReserveNoCaption = 0;   // the same without its "Song" caption, when the toolbar gives way
    std::function<void()> onRightNarrow;    // wantsNoCaption() changed: the window places Record take again
    bool wantsNoCaption() const        { return noCaption; }

    RoomComponent room;

private:
    bool fromStudio = false;                 // the player's screen was opened from a track (openFromStudio)
    class Drawn;
    class TempoField;
    class Marker;
    class Strip;
    class EmptyCard;
    class Inspector;
    class ScenesPopover;
    class AddSheet;

    void update();
    String structure() const;
    void rebuildMarkers();
    void fillMarkers();
    void placeMarkers();               // the band strip under the room (Design/03-stage.md P3): entries in the order the players stand
    std::vector<Marker*> stripOrder() const;   // in-room players by where their tag stands across the picture, then those not in the room
    void scrollStrip (int to, bool snap);
    void showInStrip (int ownerId);    // scrolls the strip so this player's entry is whole
    String dropRefusal (int ownerId, const String& place) const;   // why a drop or a menu row cannot put them there
    void lightAddPlaces();             // the Add player sheet's places, lit in the room (P4)
    void fillRow (ChannelStrip&, Member&);
    std::unique_ptr<ChannelStrip> makeRow (int memberId);   // a compact strip for an instrument, its callbacks set
    void fillInspector();
    void fillSections (InspectorList&, Member& instrument, Member& player);
    void fillAmpRow (InspectorList&, Member& instrument);
    static StringArray ampNames (const Member&);
    static int ampChoice (const Member&);
    void showAmpMenu (int memberId, Rectangle<int> screenArea, bool coloursOnly = false);   // coloursOnly: Gear's Amp colour (Tone King's four)
    void setAmp (int memberId, int choice);
    String stateWords (const Member&) const;               // "live", "standby", or nothing (a microphone is always on)
    String listStateWords (const Member&) const;           // Player settings' list: "live" or "standby" on every row (a microphone: "live")
    bool hasState (const Member&) const;                   // whether it can be put on standby (not a microphone or audio source)
    void showStateMenu (int memberId, Rectangle<int> screenArea);
    void chooseInstrument (int memberId);
    void setState (int memberId, bool makeLive);           // Player settings' State: the one place an instrument is put on standby
    void activate (int memberId);                          // a double-click: the plugin's window, or with none the Plugin menu in Player settings
    void showCommandMenu (int memberId, Component* target); // right-click: commands only
    StringArray lastMenu;              // (a test copy: the right-click menu's items, last built)
    StringArray lastPlaces;            // (a test copy: Stands at's rows, last built)
    void askToRemove (int memberId, Component* near);   // near == nullptr: the Delete key (no menu, the selected one)
    void removeNow (int memberId);
    void step (bool players, int direction);
    String soundLine (const Member&, Colour& dot) const;   // what is wrong with an instrument, or nothing
    bool recordingTake() const;                            // a band take is being recorded (Record take)
    bool inTake (const Member&) const;                     // ...and this instrument has tracks in it
    bool leftOutOfTake (const Member&) const;              // ...and this one is live but has none: it says so until Stop
    Rectangle<int> noticeArea() const;                     // where the sentence naming them is drawn
    void mixLinkClicked (int ownerId);                     // the headphones link on a marker: the Mixes tab on their mix
    void hearsLineClicked (int ownerId);
    void outsideLineClicked (int ownerId);                 // "Not in the room" on an entry: their settings, Stands at's menu open                   // "No headphones chosen" on a marker: their mix on the Mixes tab, Hears through open
    void soundLineClicked (int memberId, Rectangle<int> screenArea);
    int liveOf (int ownerId) const;                        // the instrument a player is playing (their screen opens on it)
    void openPlayerScreen (int ownerId)  { select (liveOf (ownerId)); }
    void fillScreen();
    void joinSidebar();                                    // what the gear's sidebar asks of the Stage
    void openGear (int memberId, needs::Fix);              // their gear, at what mends this: its menu or list open
    bool screenWanted() const;                             // somebody's screen, or the adding of somebody, is over the room
    void letSecondClickThrough();                          // a double-click on a player is two clicks in the room, though the first one opened their gear (T1)
    void showInputMenu (int memberId, Rectangle<int> screenArea);
    void showPluginMenu (int memberId, Rectangle<int> screenArea);
    void showAttachMenu (int ownerId, Component* target);

    /*  Stands at (Design/03-stage.md P6): where a player stands, in Player settings. The menu's rows are worked out
        from the engine each time (standsAtRows), so the menu and a test read the same thing. */
    struct PlaceRow
    {
        String station, text, right;   // a place's id, its name, and at the right "free", "Lee · swap" or why it can't be chosen
        String note;                   // shown under the menu while this row is highlighted (a player who is not in the room)
        bool enabled = true, ticked = false, header = false, separator = false;
    };
    std::vector<PlaceRow> standsAtRows (int ownerId) const;
    void showStandsAtMenu (int ownerId, Rectangle<int> screenArea);
    void standAt (int ownerId, const String& station);
    String standsAtText (const Member& player) const;     // "Front left", or "Not in the room"
    String notInRoomNote (const Member& player) const;    // under it while they are not in the room; else nothing
    String playsWords (const Member& player) const;       // "plays drums", "plays bass", "sings"
    bool roomShowsPlaces() const;                        // the room draws each player at their place (not the plain room, which has no pictures)
    String notShownReason (const Member& instrument) const;   // why the room cannot show it (P7: its place has no spot for it); empty: shown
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
   #if LIVEROOM_STAGE_LIVE
    std::unique_ptr<class StageLiveView> liveView;      // the live 3D room over the room (a prototype; StageLiveView.h)
   #endif
    std::unique_ptr<PlayerScreen> screen;               // over the room while somebody is selected
    std::unique_ptr<ThinStrip> thin;                    // under it: the band in one row
    int shownOwner = 0;                                 // whose screen it is, kept for when their instrument or they go
    String shownOwnerName;
    int secondClicks = 0;
    std::unique_ptr<AddSheet> addSheet;
    Component::SafePointer<CallOutBox> scenesBox;
    Component::SafePointer<Component> scenesPopover;   // (the ScenesPopover inside scenesBox, while it is open)
    std::unique_ptr<ScenesPopover> pinnedScenes;
    std::unique_ptr<CallOutBox> pinnedScenesBox;
    int inspectorWidth = 300;
    bool stale = true;
    int selectedId = 0;                // the selected instrument (its player is room.selectedId)
    OwnedArray<Marker> markers;
    String shownStructure;
    std::unique_ptr<EmptyCard> emptyCard;
    std::map<int, String> presetNames; // by instrument id: what readPresets last found
    int presetTurn = 0, presetTicks = 0, recordingTicks = 0;
    bool shownRecording = false;       // whether a take was being recorded when the markers were last filled
    std::unique_ptr<Strip> strip;      // the band strip: the markers stand in it, in one row
    int stripHeight = 0;               // its height now: grows at once when a line would not fit, shrinks only when the band changes (P3)
    String stripShape;                 // the band's structure stripHeight was worked out for
    int stripScroll = 0, stripContent = 0, stripEntry = 0;   // how far it is scrolled sideways, how wide its row is, an entry's width
    int pointedOwner = 0;              // a player whose gear or tag is under the pointer in the room: their entry lit
    std::map<int, String> seenStations;   // where each player stood at the last update (to light a tag the engine moved, P5)
    int movedByHand = 0;               // a player just moved by Stands at or a drop (their tag is not lit)
    String fieldKeyTaker;              // (a test copy: who took the last "fieldkey")
    Point<int> floorAt { -1, -1 };     // (a test copy: where the last "floor" click landed, in the room)
    String openedRow;                  // (a test copy: the Player settings row a warning's click opened, last)
    Component hidden;                  // the input and plugin menus are the Stage's own ChannelControls, borrowed
    int menuTarget = 0;
    std::unique_ptr<ChannelControls> picker;
    String said;
    double saidAt = 0.0;
    String notice;                     // while a take is recorded: the live instruments left out of it, and why
    bool pretendTake = false;          // (a test copy: shown as while a take is recorded, without recording)

    // the toolbar
    TextButton addButton { "Add player" };
    TextButton previousButton;
    TextButton signatureButton { "4/4" }, tapButton { "Tap" };
    std::unique_ptr<Drawn> sceneSelector, nextButton, clickButton, beatLights;
    bool noCaption = false;            // (a narrow window: Record take without its "Song" caption)
    bool nextShort = false;            // (a narrow window: Next keeps its word and arrow, not the scene's name)
    std::unique_ptr<TempoField> tempo;
    std::unique_ptr<TextEditor> sceneName;   // the name of a scene being typed, over the selector
    Array<int> dividers;                     // where the lines between the toolbar's groups are
    int shownBeat = -2;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StagePanel)
};
