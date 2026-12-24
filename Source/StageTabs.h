#pragma once

#include "StageView.h"

class MixerPanel;
class PlayerScreen;
class ChannelControls;

//==============================================================================
/** THE STAGE AS PLAYER TABS (Design/10-player-tabs.md, Revision E and E2; the plan is docs/stage-tabs-plan.md). No room and no
    gear pictures: a row of tabs, BAND (a card per player), MAIN MIX, one per player, + ADD PLAYER. A player's tab is the
    signal chain of the instrument chosen in its chips, drawn: INPUT > AMP (or DI, or the instrument's plugin) > a mute node >
    a fork to SPEAKERS OUTPUT (its Main mix level) and the player's OUTPUT (their headphones). A click on a block shows its
    panel under the chain: the input, the plugin itself, or where the player's headphones plug in with their mix. The Main
    mix tab has MIX and SPEAKERS OUTPUT pages. The scene bar sits in the top bar and the click, tempo and phones in the
    footer; the window puts its own things (Stage / Studio, Record take, the help line, the audio read-out, Settings) beside them.

    It owns one MixerPanel (the Main mix's page, and a player's mix in their Output panel), one PlayerScreen (one plugin place,
    in the AMP panel: never moved to another parent), and the panels; changing tab points them at another player. Everything
    here runs on the message thread and changes the band only through the engine's setters (Design/10 section 9), so phones
    see each change at their next poll. refresh() only notes that something changed; tick() does the work. Ids, never a
    Member*, are kept between calls. Help is in hover tips (TooltipClient), never on the page. */
class StageTabs final : public StageView
{
public:
    explicit StageTabs (Engine&);
    ~StageTabs() override;

    enum class Page { input, plugins, mix, output, effect };   // a player's tab: the block shown (input, plugins = AMP, output, one of the effects); mix is shown as output there
    static constexpr int mainTab = 0, addTab = -1, bandTab = -3;

    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;

    // StageView
    void refresh() override            { stale = true; }
    void tick() override;
    void select (int memberId) override;
    int selected() const override;
    int openPlayer() const override    { return tab > 0 ? tab : 0; }
    Array<int> playersInOrder() const override;
    needs::Take take() const override;
    void goToFix (const needs::Need&) override;
    void makeLive (int memberId) override;
    String idleHelp() const override;
    bool pluginMayShow() const override;
    void saveNewScene() override;
    void updateScene() override;
    String test (const StringArray& words) override;
    void openFromStudio (int memberId) override;
    void showAddSheet() override       { showTab (addTab); }
    void added (int memberId) override;
    bool recordingNow() const override;
    void showMix (int playerId, bool output) override;
    int footerLeftWidth() const override;
    Rectangle<int> sceneBarArea() const override;
    Rectangle<int> ringArea (firstrun::Ring, int memberId, int input) const override;
    Array<Rectangle<int>> keepClear (firstrun::Ring, int memberId) const override;
    Rectangle<int> livePluginArea() const override;
    void renamePlayerNow (int playerId) override   { renamePlayer (playerId); }

    // what the window gives it
    std::function<int()> phonesSeen;   // how many phones are connected (Remote)
    int topRightReserve = 600;         // the top bar's right end the window's own controls take (Play, Record take, the clock)

    void showTab (int playerIdOrMain);  // 0 the Main mix, -1 Add player, -3 the Band, else a player
    void showPage (Page);
    void chooseInstrument (int memberId);   // the chip: selection only (Design/10 D4; it never makes it live)
    void showEffect (int effectId);         // one of the chosen instrument's effects, in the window at the right

private:
    class TabRow;
    class PageRow;
    class ChainView;
    class InputPage;
    class PluginsPage;
    class EffectPage;
    class ChooserPage;
    class HeadphonesPanel;
    class OutputPage;
    class BandPage;
    class AddPage;
    class SceneBar;
    class Footer;

    friend class TabRow;
    friend class PageRow;
    friend class ChainView;
    friend class InputPage;
    friend class PluginsPage;
    friend class EffectPage;
    friend class ChooserPage;
    friend class HeadphonesPanel;
    friend class OutputPage;
    friend class BandPage;
    friend class AddPage;
    friend class SceneBar;
    friend class Footer;

    void update();
    String structure() const;
    Member* player() const;                 // the open tab's player (nullptr on the Main mix or adding)
    Member* instrument() const;             // the chosen instrument of the open tab
    int instrumentOf (int playerId) const;  // the chip chosen on that player's tab (remembered while the app runs)
    int liveOf (int playerId) const;        // what the player is playing (a tab opened afresh chooses it)
    Array<Member*> groupOf (const Member& player) const;
    Array<Member*> players() const;
    Colour colourOf (const Member&) const;
    String warningOf (const Member& player, bool shortest = false) const;   // the first thing to fix of the player, in few words (shortest: the fewest, for a narrow tab)
    String warningReason (const Member& player) const;                      // ...and as a whole sentence, for the tab's hover help
    void layoutPages();
    void say (const String&);
    bool recording() const;
    void setState (int memberId, bool live);
    void askToRemove (int memberId);
    void removeNow (int memberId);
    void showAttachMenu (int playerId, Component* target);
    void showPlayerMenu (int playerId, Component* target);
    void renamePlayer (int playerId);
    void renameInstrument (int memberId);
    void showInputMenu (int memberId, Component& target);
    void showMidiMenu (int memberId, Component& target);
    void toggleMute (int memberId);
    void setDI (int memberId, bool di);         // AMP | DI: DI is no plugin (Engine::choosePlugin with none; the amp's settings kept); AMP brings the kept one back
    bool canDI (const Member&) const;           // a guitar or bass on an input (not over MIDI, not a microphone)
    bool midiPlayed (const Member&) const;      // played over MIDI (drums or keys through an instrument plugin), not heard from an input
    String outputPair (const Member& player) const;   // "3-4", "9" (a single output), "" for off
    void showAdvanced (Component* target);      // a player's tab: Advanced (rename, standby, MIDI monitor, keep a copy, remove)
    void toggleBandMute (int playerId);         // a Band card's Mute: every live instrument of theirs, for everyone
    void layoutContent();

    // An instrument's effects (Design/10 Revision F; Engine::addEffect and the rest). All through the engine's calls;
    // a refusal is said in the help line. Adding, removing, moving and changing are refused while the band is recorded
    // (effectsLocked); on and off are not, except for an effect that delays the sound and cannot bypass itself.
    bool effectsLocked() const;
    bool effectsOffered (const Member&) const;       // its effects are in its sound (not a pair heard straight)
    Member::Effect* shownEffect() const;             // the effect shown on the right, if that is what is shown
    void showEffectChooser (int replacing = 0);    // "+" (or Change...): the effect plugins to choose from, in the window at the right (ChooserPage)
    void closeChooser (bool relayout = true);      // back to what was shown (Escape, Cancel, another block)
    void chooseEffect (const PluginDescription&);  // a tile chosen: the chooser goes at once, then the effect is added (or put in the changed one's place)
    void addChosenEffect (const PluginDescription&, int replacing);
    bool removeEffectNow (int effectId);
    bool moveEffectTo (int effectId, int to);
    bool switchEffect (int effectId, bool on);
    void showEffectMenu (int effectId, Component* target);   // right-click on an effect in the chain
    String effectWords (const Member::Effect&) const;        // its name, as the chain writes it
    void stepInstrument (int direction);
    void stepTab (int direction);

    Engine& engine;
    int tab = bandTab;
    String tabName;                       // the name of the player whose tab is open, as last seen (they may go)
    Page page = Page::mix;
    Page playerPage = Page::plugins;          // the block a player tab shows (kept from tab to tab)
    int effectId = 0;                         // Page::effect: which of the instrument's effects (its number)
    int choosing = -1, choosingFor = 0;       // the effect chooser: -1 closed, 0 adding (+), else the effect being changed; for that instrument
    std::map<int, int> chosen;                // per player: the chip chosen
    bool stale = true, pretendTake = false;
    String shownStructure, said;
    double saidAt = 0.0;
    int ticks = 0;

    std::unique_ptr<TabRow> tabRow;
    std::unique_ptr<PageRow> pageRow;
    std::unique_ptr<MixerPanel> mixer;
    std::unique_ptr<PlayerScreen> screen;
    std::unique_ptr<ChainView> chain;
    std::unique_ptr<InputPage> inputPage;
    std::unique_ptr<PluginsPage> pluginsPage;
    std::unique_ptr<EffectPage> effectPage;
    std::unique_ptr<ChooserPage> chooserPage;
    std::unique_ptr<HeadphonesPanel> headphonesPanel;
    std::unique_ptr<OutputPage> outputPage;
    std::unique_ptr<BandPage> bandPage;
    std::unique_ptr<AddPage> addPage;
    std::unique_ptr<SceneBar> sceneBar;
    std::unique_ptr<Footer> footer;
    Rectangle<int> contentArea, chainArea, detailArea;

    Component hidden;                         // the input menus are ChannelControls', borrowed (as the old Stage did)
    int menuTarget = 0;
    std::unique_ptr<ChannelControls> picker;
    StringArray lastMenu;                     // (a test copy: the last menu's items)
    Array<PluginDescription> chooserItems;    // (the effect chooser's choices, as last offered)
    String afterPick;                         // (a test copy: what the window showed right after a tile was chosen)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StageTabs)
};
