#pragma once

#include "PlayerNeeds.h"
#include "ChannelStrip.h"

#include "GearRoom.h"
#include "GearSidebar.h"
#include "PluginPlace.h"

/*  A PLAYER'S SCREEN (Design/03-stage.md revisions S and T), over the Stage's room, with the band in one thin row below
    (ThinStrip). Two views under one header: GEAR, the equipment room with the sidebar beside it, where everything of theirs
    is chosen and where somebody new is added; and SOUND, their real plugin. What stands in Sound for one whose
    plugin is loading, failed, missing or in its own window is drawn by this file; the plugin itself is PluginPlace's.

    It owns no settings: every control changes the engine through the calls the rest of the app uses, or asks the
    Stage (the callbacks) for what the Stage owns: who is selected, the menus, Player settings. Message thread only.
    Nothing of ours is ever drawn over a live plugin (S5): whoever is about to calls cover() first. */
class PlayerScreen final : public Component,
                           private Timer
{
public:
    explicit PlayerScreen (Engine&);
    ~PlayerScreen() override;

    static constexpr int headerHeight = ui::toolbarHeight, slideMs = 250, fadeMs = 200;

    /*  TABBED (docs/stage-tabs-plan.md 3.3; Design/10-player-tabs.md 4.4): the right side of a player tab's Plugins page. No
        slide, no header (the page draws its own line over the plugin), no Gear view and no equipment room, no sidebar
        beside the plugin: the plugin list is shown in the body in place of the plugin while one is chosen, or while the
        instrument has none. Direct shows its words with Choose a plugin. States, messages, presets and the own window
        are as ever. Set once, before it is shown. */
    void setTabbed();
    bool isTabbed() const                        { return tabbed; }
    bool listShown() const;                      // (tabbed) the plugin list stands in the body
    String presetName() const                    { return preset.name; }
    bool presetEdited() const                    { return preset.edited; }
    bool presetReadable() const                  { return preset.readable; }
    void readPresetNow()                         { readPreset (true); }

    // --- what the Stage tells it
    void setHome (Rectangle<int>);               // where it stands when it has arrived
    void show (int instrumentId, bool animate);  // that instrument's screen: slides in if none was open; to another player, no slide
    void goAway (bool animate);                  // slides out; onGone when it has
    void showSound (bool);                       // Sound or Gear, kept from player to player; one without a plugin shows Gear all the same
    bool soundShows() const;                     // ...which of the two it is now
    void startAdding (const String& place, bool animate);   // the equipment room with nobody's gear in it: "What do they play?"
    bool adding() const                          { return wanted && shownId == 0 && sidebar->adding(); }
    bool isOpen() const                          { return wanted && (shownId != 0 || adding()); }
    bool openedFromGear() const                  { return soundFromGear; }   // the plugin shows, opened from Gear: Escape and the back button go to Gear
    String backText() const;                     // what the back button says: "Yash's gear", "Live room" or "Studio"
    void stepBack();                             // one level up: a plugin opened in Gear to Gear; else the live room (onBack)
    bool hasArrived() const                      { return wanted && progress >= 1.0f; }
    int shown() const                            { return shownId; }
    void refresh();                              // the band, a plugin or a level changed: reads the engine again
    void tick();                                 // 30 times a second: meters, and what no message tells of
    void setBackToStudio (bool);                 // opened from the Studio: the header's first button says so (T10)
    void cover (const String& reason);           // something of ours is about to be drawn over the plugin
    void uncover (const String& reason);

    // --- what it asks of the Stage
    std::function<void()> onBack, onArrived, onGone;
    std::function<void()> onViewChanged;   // Gear to the plugin or back: the help line follows the back button (U2)

    /*  The gear sidebar folded (U3, the beginner-advocate's conditions of 2026-12-11): beside a plugin that cannot be
        resized and is wider than the place left beside the sidebar (Superior Drummer at 1440), the sidebar folds to
        a strip at the right that says "Yash's gear" sideways, and the plugin has the width. A click on the strip
        brings the sidebar out over the plugin's right side (the plugin covered by its picture meanwhile, a shade
        and an edge between them); the strip again, a click on the plugin, or Escape folds it. Every plugin that fits
        keeps the sidebar beside it; nothing is remembered from one visit to the next. */
    bool gearFolded() const                      { return folded; }
    bool gearOut() const                         { return folded && gearIsOut; }
    void bringGearOut (bool yes);
    std::function<String (int playerId)> warningOf;   // the player's first warning in words, or nothing: the strip's orange dot
    std::function<void()> onFolded;                   // folded for the first time on this visit: the help line says why once
    static constexpr int foldWidth = 40;
    std::function<void (int memberId)> onInstrument;
    std::function<void (int playerId, bool withOutputMenu)> onOpenMix;
    std::function<void (const String&)> say;
    std::function<Colour (const Member&)> colourOf;
    bool pretendTake = false;

    // --- what the menus and Cmd Return do, wherever they are asked from
    void toggleOwnWindow();
    void showPluginList();                       // Gear, with the sidebar's list of plugins open: the one place a plugin is chosen
    void showPresetMenu (Rectangle<int> screenArea);
    GearSidebar::Preset presetOf (const Member&) const;
    void putEditedBack();                         // the settings the last preset was loaded over
    // Neural Amp Modeler's presets, the band's (Design/07 A8)
    void stepPreset (int step);                   // < and >: the next or previous of the band's presets, wrapping round
    void saveNewPreset (const String& name = {}, bool replace = false);   // Save as a new preset... (empty: asks for the name)
    void saveChangesToPreset (bool askFirst = true);                      // Save changes to <preset>
    String presetQuestion;                        // (a test copy: the question asked last)

    std::unique_ptr<GearSidebar> sidebar;        // (the Stage sets its callbacks)
    std::unique_ptr<GearRoom> gearRoom;

    void paint (Graphics&) override;
    void resized() override;
    var describe() const;                        // a test copy: the state, and where everything stands
    String test (const StringArray& words);      // a test copy: "press <part>", "level <dB>", "row <n>"

    enum class State { none, noPlugin, loading, failed, missing, ownWindow, noWindow, elsewhere, plugin };   // elsewhere: this copy cannot show a plugin here, only in its own window
    State state() const;

private:
    class Item;
    class Header;
    class Message;
    class Ground;
    class Fold;
    class Shade;

    Member* member() const                       { return engine.find (shownId); }
    Member* player() const;
    bool recording() const;
    bool kitRefused (const Member&) const;
    void timerCallback() override;
    void place();
    void setAtRest (bool);
    void slideIn (bool animate);
    void fill();
    void readPreset (bool force);
    String tooTallText() const;
    void loadPreset (int index);
    static String editedWords (const Member&);

    struct PresetState { bool readable = false, edited = false; String name; int index = -1; };

    Engine& engine;
    bool tabbed = false;
    std::unique_ptr<Header> header;
    std::unique_ptr<Message> message;
    std::unique_ptr<Ground> ground;
    std::unique_ptr<PluginPlace> plugin;
    Rectangle<int> home, body, tallArea;         // tallArea: the line over a Superior Drummer that does not fit; empty otherwise
    String tallText;
    Label tallLine;                               // Superior Drummer is larger than its place: how it is, not a fault (grey)
    int shownId = 0, ticks = 0;
    bool wanted = false, moving = false, fades = false, atRest = false;
    float progress = 0.0f, from = 0.0f;
    double startedAt = 0.0, openingSince = 0.0;
    PresetState preset;
    int presetFor = 0;
    bool soundWanted = false, soundFromGear = false;                    // the view asked for last
    bool pretendElsewhere = false;               // (a test copy: as where plugins cannot be shown here)
    std::unique_ptr<Fold> fold;
    std::unique_ptr<Shade> shade;
    bool folded = false, gearIsOut = false, foldSaid = false, coveredForGear = false;
    bool foldWanted() const;
    void layFold();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlayerScreen)
};

//==============================================================================
/** The band in one row under a player's screen: stripe, name, warning dot, M, meter. A click goes to that player. */
class ThinStrip final : public Component
{
public:
    explicit ThinStrip (Engine&);
    ~ThinStrip() override;
    static constexpr int height = 40;

    void setPlayers (const Array<int>& playerIds, int firstOutside);   // in strip order; from firstOutside on they are not in the room (-1: all are)
    void setSelected (int playerId);
    void refresh();
    void tick();
    void paint (Graphics&) override;
    void resized() override;
    var describe() const;
    bool press (int playerId, bool onMute);   // (a test copy)

    std::function<void (int playerId)> onPlayer;
    std::function<void (int playerId)> onContext;
    std::function<Colour (const Member&)> colourOf;
    std::function<String (int playerId)> warningOf;   // their first warning in words, or nothing

private:
    class Entry;
    Engine& engine;
    OwnedArray<Entry> entries;
    int selected = 0, outsideFrom = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThinStrip)
};
