#pragma once

#include "InspectorList.h"

//==============================================================================
/** THE MIXER TAB (Design/04-mixer-and-phone.md, part 1). Choose whose mix in the toolbar - the Main mix, or
    one player's own - and the same row of channel strips shows that mix: in the Main mix a fader is the
    channel's level for everyone, in a player's mix it is how loud that channel is in their headphones.

    The chosen mix's own strip (its level and output; for a player's mix its click) is pinned at the right.
    In the Main mix that strip is also the Output master: the two are one level in the engine.

    Only what the engine backs is drawn (docs/stage2-plan.md, section 1). Everything here runs on the message
    thread and changes the band only through the engine's setters, so phones see each change at their next poll.
    refresh() only notes that something changed; tick() (30 times a second) does the work, so a phone dragging
    a fader costs one update per frame and a strip being dragged here is never rebuilt under the mouse.
    No Member* is kept between calls: callbacks hold ids and look the member up again.
*/
class MixerPanel final : public Component
{
public:
    explicit MixerPanel (Engine&);
    ~MixerPanel() override;

    void paint (Graphics&) override;
    void resized() override;
    void mouseMove (const MouseEvent&) override;
    void mouseDown (const MouseEvent&) override;   // a click on the band selects the mix itself
    bool keyPressed (const KeyPress&) override;   // 0 to 9 choose a mix; Left/Right a channel; Up/Down, Return and M act on it
    void refresh()                     { later(); }
    void tick();
    void selectMix (int ownerId);      // 0 = the Main mix
    int selected() const               { return selectedChannel > 0 && selectedChannel != Engine::studioChannelId ? selectedChannel : 0; }   // the instrument selected, if any
    void selectChannel (int channelId) { select (channelId); }   // (the selection handed across from the Stage)
    String test (const StringArray& words);   // developer aid (Studio/StudioTest.cpp, "do mixertab ..."): puts the tab in a given state

    std::function<void()> onGoToStage, onAddPlayer;
    std::function<void (const String&)> onMessage;   // something to say in the help line until the next thing (after a copy, say)
    int toolbarRightReserve = 0;       // room left free at the toolbar's right end for what the window puts there (Record take)

private:
    class MixButton;
    class MoreMe;
    class Content;
    class Overview;

    /** One strip's worth of the band: an instrument or microphone, or (id = Engine::studioChannelId) the song's playback. */
    struct Channel
    {
        int id = 0, ownerId = 0;       // (ownerId: the player it belongs to; 0 for the song)
        String name, player;
        Colour colour;
    };

    struct Group
    {
        int ownerId = 0;
        String name;
        Colour colour;
        Array<int> channels;           // indexes into `channels`
    };

    Member* mixOwner() const;
    String mixName (int mixId) const;
    Colour colourOf (const Member&) const;           // a player's or instrument's identity colour (the Studio's scheme)
    int outputOf (int mixId) const;
    String outputWarning (int mixId) const;          // why nobody may be hearing this mix as meant, or empty
    String warningHelp (int mixId) const;            // that warning explained for the help line (with a leading space), or empty

    void showOutputMenu (int mixId, Rectangle<int> screenArea);

    /*  MORE ME (stage 2, docs/stage2-plan.md section 1): no stored offset, a ganged move. moreMe = the mean send
        level of the mix owner's own channels minus the mean of everyone else's. setMoreMe moves every own channel
        by the same amount (their differences kept), never more than 6 dB in one change and never past the
        fader's ends, so a move there and back restores every level. Returns what the help line should say, if anything.
    */
    float moreMe (int mixId) const;
    String setMoreMe (int mixId, float target);
    void copyMix (int toMixId, int fromMixId);       // send levels only; from 0: each channel as it stands in the Main mix
    void undoCopy();
    bool canUndoCopy() const               { return undoMix != 0 && undoMix == selectedMix && ! undoSends.empty(); }
    void showCopyMenu();
    void say (const String& text);     // a message in the help line, until the mix changes, the mouse moves or a few seconds pass
    void showInputMenu (int channelId, Rectangle<int> screenArea);
    void showPluginMenu (int channelId, Rectangle<int> screenArea);

    void update();                     // catches up with the engine: rebuilds if the band or the view changed, else fills values in
    String structure() const;
    void collect();                    // reads the band into `channels` and `groups`
    void rebuild();                    // makes the strips again (the band, the mix or the view changed)
    void fill();                       // puts every value into the strips that are there
    void fillChannel (ChannelStrip&, const Channel&);
    void fillSummary (ChannelStrip&, const Group&);   // a folded group's one strip: the loudest meter, M on all (Main mix)
    void setFolded (int groupId, bool);
    static int groupOf (const Channel& c)  { return c.id == Engine::studioChannelId ? roomGroupId : c.ownerId; }
    void fillMaster();
    void layoutStrips();
    void select (int channelId);       // a channel's id, -1 for the mix's own strip, or 0 for nothing
    void step (int direction);         // selects the channel before or after the selected one (the arrow keys)
    ChannelStrip* selectedStrip() const;
    void later()                       { stale = true; }   // something changed: catch up on the next tick
    void showOverview (bool);          // the Send overview (G) instead of the strips
    void showInspector (bool);         // the Inspector (I) at the right
    void fillInspector();              // what is selected, as rows: a channel, the mix, or nothing

    static constexpr int barHeight = ui::toolbarHeight, bandHeight = 26, groupHeight = 20;
    static constexpr int roomGroupId = -3;   // the Room group's "owner"
    enum Sections { inputSection, effectsSection, sendsSection, sectionCount };

    Engine& engine;
    int selectedMix = 0;
    int selectedChannel = 0;
    bool narrow = false;
    bool sectionOpen[sectionCount] { true, true, false };   // (Sends start closed: the beginner's path does not need them)
    Array<int> sendTargets;            // the players whose mixes the Sends bars go to, in order
    bool stale = true;
    String said;                       // the message the help line shows, if any
    double saidAt = 0.0;
    Point<int> mouseWhenSaid;

    std::vector<Channel> channels;
    std::vector<Group> groups;
    Array<int> mixIds;                 // 0, then every player
    String shownStructure;

    // the toolbar
    OwnedArray<MixButton> mixButtons;
    TextButton wideButton { "Wide" }, narrowButton { "Narrow" };
    Rectangle<int> mixLabel, moreMeLabel;
    std::unique_ptr<MoreMe> moreMeControl;
    TextButton copyButton { "Copy mix from" };
    TextButton stripsButton { "Strips" }, overviewButton { "Send overview" };
    bool overviewShown = false;

    // what Copy mix replaced, so it can be brought back (one step; there is no mix history in the engine)
    int undoMix = 0;
    std::map<int, float> undoSends;

    // the band under it, the strips, and the mix's own strip pinned at the right
    Rectangle<int> bandArea;
    TextButton backButton { "Back to Main mix" };
    Viewport viewport;
    std::unique_ptr<Content> content;
    OwnedArray<ChannelStrip> strips;
    Array<int> stripIds;               // which channel each strip is
    std::set<int> folded;              // the groups (by owner id) folded into one strip each
    OwnedArray<ChannelStrip> summaries;
    Array<int> summaryIds;             // which group each summary strip stands for
    // the Inspector (I): the shared strip laid out as a panel, its rows' actions kept beside it
    TextButton inspectorButton { "Inspector" };
    bool inspectorShown = false;
    InspectorList inspectorList;
    ChannelStrip& inspector = inspectorList.strip;
    Rectangle<int> inspectorArea;

    Viewport overviewPort;
    std::unique_ptr<Overview> overview;
    ChannelStrip masterStrip;
    Rectangle<int> pinnedHead;
    TextButton stageButton { "Go to Stage" }, addButton { "Add player..." };
    Rectangle<int> emptyArea;

    // the input and plugin menus are the Stage's own, borrowed (ChannelControls builds them on a hidden parent)
    Component hidden;
    int inputTarget = 0;
    std::unique_ptr<ChannelControls> inputPicker;
    int clickSerial = 0;               // lets a double-click on a plugin's slot cancel the menu its first click asked for

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerPanel)
};
