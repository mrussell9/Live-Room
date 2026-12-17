#pragma once

#include "ChannelStrip.h"

/*  THE GEAR SIDEBAR (Design/03-stage.md revision T, T5 to T8): everything about a player that is chosen, beside the
    equipment room. It is what Player settings was. Three pages: the player; the plugin list, in the player's place; and
    "What do they play?", for adding somebody.

    It changes the engine only through the calls the rest of the app uses, and asks the Stage (the callbacks) for what
    the Stage owns: who is selected, the menus shared with the rest of it, the questions. It keeps ids, never a Member*.
    Message thread only.

    How it is drawn: lay() walks the page from the top once to write down everything it would show (`signature`); only if
    that differs from what stands there are the pieces made again. So a refresh costs no component, and nothing can be shown
    that the engine does not say now. */
class GearSidebar final : public Component
{
public:
    explicit GearSidebar (Engine&);
    ~GearSidebar() override;

    static constexpr int width = 320;
    enum class Page { player, plugins, add };

    void show (int instrumentId);                // whose (0: nobody). The plugin list stays only for the same instrument
    void showPlugins();                          // the list, its search field ready to type in
    void showPlayer();
    void startAdding (const String& place);      // "What do they play?"; place: the free place it was asked from, or empty
    /** A saved player asked for in a full room (File > Saved players): the adding page says so, naming them, with the move
        to the bigger room, after which they are added as saved (Design/09-rooms.md R4). */
    void wantSaved (const String& uid);
    bool roomFull() const;                       // the adding page shows "The Small room is full" in place of the tiles (R4)
    void addKind (InstrumentType, bool acoustic);
    bool adding() const                          { return page == Page::add; }
    Page currentPage() const                     { return page; }
    bool settingUp() const                       { return newId != 0; }   // somebody just added, not yet Done
    void finishAdding();                         // Done, Finish later, or the Stage went elsewhere
    bool escape();                               // the list closes, or the adding. False: there was nothing to close
    Rectangle<int> areaOf (const String& key);   // on the screen, scrolled into view
    void openMenu (needs::Fix);                  // Input's, Headphones' or the plugin list: where a warning's link leads
    void refresh();                              // the band changed
    void tick();                                 // 30 times a second

    void choosePlugin (const PluginDescription&);
    void chooseNoPlugin();
    void putBack();

    struct Preset { bool shown = false, edited = false; String name, kept; };       // kept: "Put my edited Yikes back", or empty

    // what the Stage does for it
    std::function<void (int instrumentId)> onSelect, onOpenPlugin, onDrumNotes, onAskToRemove;
    std::function<void (int instrumentId)> onAdded;                                  // a new player, already in the band
    std::function<void (int playerId)> onOpenPlayer;                                  // a full room's "Yash's gear" link: their gear
    std::function<void()> onHatPedal, onFinished, onCancelled, onClosePlugin;         // onClosePlugin: as the back button, while the plugin shows
    std::function<bool()> pluginShown;                                                // the plugin is shown beside the sidebar: Open reads Close (U2)
    /** After a switch (Engine::chooseLive made `nowId` live and put `wasId` on standby): said under the instruments, with a
        link back, until the next press here or another player (the beginner-advocate's U2, 2026-12-11). */
    void saySwitched (int nowId, int wasId);
    std::function<void (Component&)> onMidiMonitor;
    std::function<void (int instrumentId, bool live)> onState;
    std::function<void (int instrumentId, Rectangle<int> screenArea)> onInputMenu, onAmpMenu, onPresetMenu;
    std::function<void (int instrumentId)> onEditedBack;
    std::function<void (int instrumentId, int step)> onPresetStep;                  // Neural Amp Modeler's Preset row: < and > (Design/07 A8)
    std::function<void (int instrumentId)> onSaveNewPreset;                         // ...and its "Save as a new preset..."
    std::function<void (int playerId, Rectangle<int> screenArea)> onStandsAtMenu;
    std::function<void (int playerId, Component&)> onAddInstrumentMenu;
    std::function<void (const String& title, const String& text, const String& button, std::function<void()> yes)> onAsk;
    std::function<void (const String&)> say;
    std::function<Colour (const Member&)> colourOf;
    std::function<String (const Member& player)> standsAtText, standsAtNote;
    std::function<String (const Member& instrument)> notShownNote, ampText;          // ampText: "Cream combo", or empty for no such row
    std::function<Preset (const Member& instrument)> presetOf;
    bool pretendTake = false;

    void paint (Graphics&) override;
    void paintOverChildren (Graphics&) override;
    void resized() override;
    void visibilityChanged() override;           // Gear left: Amp picture folds (nothing is remembered from one visit to the next)
    bool keyPressed (const KeyPress&) override;  // Up and Down in the plugin list
    var describe() const;                        // a test copy: every piece with its words, whether it can be pressed, and where it is
    String test (const StringArray& words);      // a test copy: "press <words of a piece>", "search <text>", "name <text>"

private:
    class Item;
    class Body;

    void lay();                                  // the page, from what the engine says now
    void layPlayer();
    void layPlugins();
    void layChanged (const Member&);             // "The sound changed: ...", and the way back
    int layAmpPicture (const Member&, int top, bool draw);   // Amp picture (Design/03-stage.md V2 to V13): its height; laid only when draw
    int wrapped (Rectangle<int> area, const String& before, const String& link, const String& after, Colour, bool draw,
                 std::function<void (Item&)> press = {}, const String& linkHelp = {}, bool linkEnabled = true);   // grey words that wrap, one phrase a link: the lines used
    void ampPictureChanged (bool changed);       // after a click in Amp picture: the line that only the picture changed
    String soundNow() const;
    void layAdd();
    int layFull();                               // a full room, in place of the tiles (R4): the height used
    void moveToBigger();                         // the full page's button: the band moved to the bigger room (then a saved player added)
    void addSaved (const String& uid);
    void layBar();
    void changePlugin (int instrumentId, std::optional<PluginDescription>);   // none: No plugin
    void showHeadphonesMenu (Rectangle<int> screenArea);
    void showRowMenu (int instrumentId);
    String removeWords (const Member&) const;
    void renameInstrument (int instrumentId);
    void commitName();
    Member* instrument() const                   { return engine.find (shownId); }
    Member* player() const;
    bool recording() const;

    // the pieces, from the top down. Each writes itself into the signature and, when `making`, is made
    struct Look { bool enabled = true, warn = false, on = false, primary = false, danger = false, menu = false, link = false; };
    Item& item (const String& key, Rectangle<int> area, const String& words, Look, std::function<void (Item&)> press, const String& help = {});
    void words (Rectangle<int> area, const String&, Font, Colour, Justification = Justification::centredLeft, int lines = 1);
    void ground (Rectangle<int> area, Colour fill, Colour edge = Colours::transparentBlack);
    void picture (Rectangle<int> area, const String& gearItem);
    void heading (const String&, const String& action = {}, std::function<void (Item&)> press = {}, const String& help = {});
    void menuRow (const String& key, const String& caption, const String& text, Look, std::function<void (Item&)> press, const String& help);
    void rule();

    Engine& engine;
    Page page = Page::player;
    int shownId = 0, newId = 0, ticks = 0;
    bool heard = false;                          // sound has come in from the new player since they were added
    String lookSaidFor, changedTo;              // what the sound was when lookSaid was said; the plugin the sound changed to
    int changedId = 0;                           // the instrument whose sound was changed here last, while it is shown
    String switchSaid;                           // "Yash now plays the acoustic. The electric is on standby."
    String movedSaid;                            // "The band is in the Big room now.", over the tiles until the next press (R4)
    String savedWanted;                          // the saved player a full room's page is for (empty: a new player)
    int switchBack = 0;                          // the instrument its link makes live again
    String wish, lookSaid, search, opened;       // opened: (a test copy) the field a warning's link opened, last
    int ampOpenFor = 0;                          // the instrument whose Amp picture is open (V3: folded again on Done, another instrument, or leaving Gear)
    int highlighted = -1;                        // in the plugin list, by the arrow keys
    Array<PluginDescription> listed;             // the list as it is shown

    Viewport port;
    std::unique_ptr<Body> body;
    OwnedArray<Item> items, gone;                // gone: pieces taken away while one of them may still be in its own click
    std::vector<std::function<void (Graphics&)>> drawn;
    TextEditor name, searchField;
    std::unique_ptr<Item> unmade;                // while a page is only being written down: somewhere for the caller's extras to go
    std::unique_ptr<Item> back;                  // the way out of the list, or of adding
    int y = 0, meterAt = -1;
    bool making = false, nameShown = false;
    String signature, writing;
    ui::PeakHold peak;
    float level = 0.0f, shownPeak = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GearSidebar)
};

/** The gear's pictures outside the room: a cut-out the art has made, else a plain drawing with no maker on it. */
namespace gear
{
File folder();                                   // the equipment room's pictures; LIVEROOM_EQUIPMENT_ART in a test copy
void drawCutout (Graphics&, Rectangle<int> area, const String& item);
String itemForPlugin (const String& pluginName, InstrumentType);   // the picture that stands for a plugin; "unit" for one we do not know
String itemForSound (const Member&);             // the same for what an instrument has: its amp as the room draws it
String lookName (InstrumentType, int model);     // "Sunburst", "Black kit": what a picture shows, never a maker
Array<int> looksFor (const Member&);             // the pictures it can have (an electric never the acoustic)
}
