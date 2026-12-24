#pragma once

#include "PlayerNeeds.h"
#include "ChannelStrip.h"

#include "GearSidebar.h"
#include "PluginPlace.h"

/*  A PLAYER'S PLUGIN (Design/10-player-tabs.md 4.4): the right side of a player tab's Plugins page, the player's real
    plugin or the list one is chosen from (GearSidebar's plugin page). What stands in for one whose
    plugin is loading, failed, missing or in its own window is drawn by this file; the plugin itself is PluginPlace's.

    It owns no settings: every control changes the engine through the calls the rest of the app uses, or asks the
    Stage (the callbacks) for what the Stage owns: who is selected, the menus, Player settings. Message thread only.
    Nothing of ours is ever drawn over a live plugin (S5): whoever is about to calls cover() first. */
class PlayerScreen final : public Component
{
public:
    explicit PlayerScreen (Engine&);
    ~PlayerScreen() override;

    static constexpr int headerHeight = ui::toolbarHeight;

    /*  TABBED (docs/stage-tabs-plan.md 3.3; Design/10-player-tabs.md 4.4): the right side of a player tab's Plugins page,
        the only form it has now that the old Stage is gone. No header (the page draws its own line over the plugin), no Gear view and no equipment room, no sidebar
        beside the plugin: the plugin list is shown in the body in place of the plugin while one is chosen, or while the
        instrument has none. Direct shows its words with Choose a plugin. States, messages, presets and the own window
        are as ever. Set once, before it is shown. */
    void setTabbed();
    bool isTabbed() const                        { return tabbed; }
    bool listShown() const;                      // (tabbed) the plugin list stands in the body
    Rectangle<int> listArea() const;             // ...where it stands, in this component (empty when it does not): the setup guide rings it
    Rectangle<int> liveArea() const;             // where a plugin's own view is live in the window (a native view, above all we paint), or empty
    String presetName() const                    { return preset.name; }
    bool presetEdited() const                    { return preset.edited; }
    bool presetReadable() const                  { return preset.readable; }
    void readPresetNow()                         { readPreset (true); }

    // --- what the Stage tells it
    void setHome (Rectangle<int>);               // where it stands when it has arrived
    void show (int instrumentId);                // that instrument's plugin, or the list
    void showSound (bool);                       // the plugin or the list; one without a plugin shows the list all the same
    bool soundShows() const;                     // ...which of the two it is now
    int shown() const                            { return shownId; }
    void refresh();                              // the band, a plugin or a level changed: reads the engine again
    void tick();                                 // 30 times a second: meters, and what no message tells of
    void cover (const String& reason);           // something of ours is about to be drawn over the plugin
    void uncover (const String& reason);

    // --- what it asks of the Stage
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

    Member* member() const                       { return engine.find (shownId); }
    Member* player() const;
    bool recording() const;
    bool kitRefused (const Member&) const;
    void place();
    void setAtRest (bool);
    void arrive();
    void leave();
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
    bool wanted = false, atRest = false;
    double openingSince = 0.0;
    PresetState preset;
    int presetFor = 0;
    bool soundWanted = false;                    // the view asked for last
    bool pretendElsewhere = false;               // (a test copy: as where plugins cannot be shown here)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlayerScreen)
};
