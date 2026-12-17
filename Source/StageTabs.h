#pragma once

#include "StageView.h"

class MixerPanel;
class PlayerScreen;
class ChannelControls;

//==============================================================================
/** THE STAGE AS PLAYER TABS (Design/10-player-tabs.md; the plan is docs/stage-tabs-plan.md). No room and no gear pictures:
    a row of tabs, MAIN MIX, one per player, + ADD PLAYER. A player's tab has four pages, INPUT and PLUGINS of the instrument
    chosen in its chips, MIX and OUTPUT of the player; the Main mix tab has MIX and OUTPUT. The scene bar sits in the top
    bar and the click, tempo and phones in the footer; the window puts its own things (Stage / Studio, Record take, the
    help line, the audio read-out, Settings) beside them.

    It owns one MixerPanel (embedded), one PlayerScreen (tabbed, so one plugin place), and the pages; changing tab points
    them at another player. Everything here runs on the message thread and changes the band only through the engine's
    setters (Design/10 section 9), so phones see each change at their next poll. refresh() only notes that something
    changed; tick() does the work. Ids, never a Member*, are kept between calls. */
class StageTabs final : public StageView
{
public:
    explicit StageTabs (Engine&);
    ~StageTabs() override;

    enum class Page { input, plugins, mix, output };
    static constexpr int mainTab = 0, addTab = -1;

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

    // what the window gives it
    std::function<int()> phonesSeen;   // how many phones are connected (Remote)
    int topRightReserve = 600;         // the top bar's right end the window's own controls take (Play, Record take, the clock)

    void showTab (int playerIdOrMain);  // 0 the Main mix, -1 Add player, else a player
    void showPage (Page);
    void chooseInstrument (int memberId);   // the chip: selection only (Design/10 D4; it never makes it live)

private:
    class TabRow;
    class PageRow;
    class InputPage;
    class PluginsPage;
    class OutputPage;
    class AddPage;
    class SceneBar;
    class Footer;
    class StandbyBar;

    friend class TabRow;
    friend class PageRow;
    friend class InputPage;
    friend class PluginsPage;
    friend class OutputPage;
    friend class AddPage;
    friend class SceneBar;
    friend class Footer;
    friend class StandbyBar;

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
    void showInputMenu (int memberId, Component& target);
    void showMidiMenu (int memberId, Component& target);
    void toggleMute (int memberId);
    void stepInstrument (int direction);
    void stepTab (int direction);

    Engine& engine;
    int tab = mainTab;
    String tabName;                       // the name of the player whose tab is open, as last seen (they may go)
    Page page = Page::mix;
    Page playerPage = Page::input;            // the page a player tab shows (kept from tab to tab)
    std::map<int, int> chosen;                // per player: the chip chosen
    bool stale = true, pretendTake = false;
    String shownStructure, said;
    double saidAt = 0.0;
    int ticks = 0;

    std::unique_ptr<TabRow> tabRow;
    std::unique_ptr<PageRow> pageRow;
    std::unique_ptr<StandbyBar> standbyBar;
    std::unique_ptr<MixerPanel> mixer;
    std::unique_ptr<PlayerScreen> screen;
    std::unique_ptr<InputPage> inputPage;
    std::unique_ptr<PluginsPage> pluginsPage;
    std::unique_ptr<OutputPage> outputPage;
    std::unique_ptr<AddPage> addPage;
    std::unique_ptr<SceneBar> sceneBar;
    std::unique_ptr<Footer> footer;
    Rectangle<int> contentArea;

    Component hidden;                         // the input menus are ChannelControls', borrowed (as the old Stage did)
    int menuTarget = 0;
    std::unique_ptr<ChannelControls> picker;
    StringArray lastMenu;                     // (a test copy: the last menu's items)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StageTabs)
};
