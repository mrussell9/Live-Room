#pragma once

#include "PlayerNeeds.h"
#include "ChannelStrip.h"

#if __has_include("PluginScreen.h")
 #include "PluginScreen.h"
 #define LIVEROOM_PLUGIN_SCREEN 1
#else
 #define LIVEROOM_PLUGIN_SCREEN 0   // (the plugin's own part is being written: until it is here, its place is plain ground with the plugin's name)
#endif

/*  A PLAYER'S SCREEN (Design/03-stage.md revision S): their real plugin under a Live Room header, over the Stage's
    room, with the band in one thin row below (ThinStrip). What stands here for a player without a plugin, one whose
    plugin is loading, failed, missing or in its own window is drawn by this file; the plugin itself is PluginScreen's.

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

    // --- what the Stage tells it
    void setHome (Rectangle<int>);               // where it stands when it has arrived
    void show (int instrumentId, bool animate);  // that instrument's screen: slides in if none was open; to another player, no slide
    void goAway (bool animate);                  // slides out; onGone when it has
    bool isOpen() const                          { return wanted && shownId != 0; }
    bool hasArrived() const                      { return wanted && progress >= 1.0f; }
    int shown() const                            { return shownId; }
    void setSettings (Component* panel, int width);   // Player settings, standing at the right under the header (null: closed)
    void refresh();                              // the band, a plugin or a level changed: reads the engine again
    void tick();                                 // 30 times a second: meters, and what no message tells of
    void cover (const String& reason);           // something of ours is about to be drawn over the plugin
    void uncover (const String& reason);

    // --- what it asks of the Stage
    std::function<void()> onBack, onToggleSettings, onArrived, onGone;
    std::function<void (int memberId)> onInstrument, onMakeLive, onFixInput;
    std::function<void (int memberId, Rectangle<int> screenArea)> onPluginMenu;
    std::function<void (int playerId, bool withOutputMenu)> onOpenMix;
    std::function<void (const String&)> say;
    std::function<String (int memberId)> outputName;   // "Outputs 5 + 6"
    std::function<Colour (const Member&)> colourOf;
    bool settingsOpen = false;                   // how Player settings' button is drawn
    bool pretendTake = false;

    // --- what the menus and Cmd Return do, wherever they are asked from
    void toggleOwnWindow();
    void showPluginMenu();                       // from the Sound menu's button
    void showPresetMenu();

    void paint (Graphics&) override;
    void resized() override;
    var describe() const;                        // a test copy: the state, and where everything stands
    String test (const StringArray& words);      // a test copy: "press <part>", "level <dB>", "row <n>"

    enum class State { none, plain, loading, failed, missing, ownWindow, noWindow, plugin };
    State state() const;

private:
    class Item;
    class Header;
    class Message;
    class Plain;
    class Ground;

    Member* member() const                       { return engine.find (shownId); }
    Member* player() const;
    bool recording() const;
    void timerCallback() override;
    void place();
    void setAtRest (bool);
    void fill();
    void readPreset (bool force);
    void loadPreset (int index);

    struct PresetState { bool readable = false, edited = false; String name; int index = -1; };

    Engine& engine;
    std::unique_ptr<Header> header;
    std::unique_ptr<Message> message;
    std::unique_ptr<Plain> plain;
    std::unique_ptr<Ground> ground;
   #if LIVEROOM_PLUGIN_SCREEN
    PluginScreen plugin { engine };
   #endif
    Component::SafePointer<Component> settings;
    int settingsWidth = 300;
    Rectangle<int> home, body;
    int shownId = 0, ticks = 0;
    bool wanted = false, moving = false, fades = false, atRest = false;
    float progress = 0.0f, from = 0.0f;
    double startedAt = 0.0, openingSince = 0.0;
    PresetState preset;
    int presetOf = 0;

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
