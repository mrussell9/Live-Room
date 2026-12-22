#pragma once

#include "ChannelStrip.h"

//==============================================================================
/** THE MIX PAGE of the player tabs (Design/10-player-tabs.md 4.5; first built as the Mixes tab, Design/04-mixer-and-phone.md
    part 1). The Stage chooses whose mix - the Main mix, or one player's own - and the same row of channel strips shows it: in the Main mix a fader is the
    channel's level for everyone, in a player's mix it is how loud that channel is in their headphones.

    Every setting has one home (Design/04-mixer-and-phone.md, revision of 2026-12-07): a strip here is one level
    in one mix, nothing else. A player's mix level is the strip pinned at the right; the Main mix has none (its
    level is Output in the top bar). What a channel listens to and plays through, and its mute, are the Stage's.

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
    bool keyPressed (const KeyPress&) override;   // 0 to 9 choose a mix; Left/Right a channel; Up/Down and Return act on it
    void refresh()                     { later(); }
    void tick();
    void selectMix (int ownerId);      // 0 = the Main mix
    int selected() const               { return selectedChannel > 0 && selectedChannel != Engine::studioChannelId ? selectedChannel : 0; }   // the instrument selected, if any
    void selectChannel (int channelId) { select (channelId); }   // (the selection handed across from the Stage)
    /*  In the player-tab Stage (docs/stage-tabs-plan.md 3.3; Design/10-player-tabs.md 4.5 and 5), the only place it is
        shown since the Mixes tab went (step b): no toolbar, no mix selector, no Output menu, no "Go to Stage"; the strips in
        the Stage's look on a panel, and for a player's mix a panel at the right with More me, Hears the click and Copy mix
        from. The mix is chosen by the Stage (selectMix); where it plays is the Stage's Output page (outputRows). */
    static constexpr int sideWidth = 250;
    /** Where each mix plays (Design/10 4.6, 5): the rows of the Output and Hears through lists, the same rules as the menu. */
    struct OutputRow { int code = -1; String text, who; bool stereo = false, available = true, chosen = false, header = false; };
    std::vector<OutputRow> outputRows (int mixId) const;
    void chooseOutputFor (int mixId, int outputCode)   { chooseOutput (mixId, outputCode); }
    String outputWarningOf (int mixId) const           { return outputWarning (mixId); }
    std::function<void()> onAddPlayer;   // the empty band's button

    /*  THE HEADPHONES PANEL (Design/10 Revision E2): on a player's tab, under the socket strip of their Output block.
        Compact: no header band and no group heads (strips are named by instrument), no pan; the player's headphone level
        is the pinned strip at the right, with More me (its icon, MORE ME and the knob) and the click as a button beside
        it. Copy mix from is not shown there. Set by the Stage before it shows the panel. */
    void setHeadphonesPanel (bool);
    bool isHeadphonesPanel() const     { return compact; }
    /** More me of a player's mix (the Band cards): read, and moved as the knob moves it (at most 6 dB a move). */
    float moreMeOf (int mixId)                         { update(); return moreMe (mixId); }
    String setMoreMeOf (int mixId, float target)       { update(); auto text = setMoreMe (mixId, target); update(); return text; }
    String test (const StringArray& words);   // developer aid (Studio/StudioTest.cpp, "do mixertab ..."): puts the tab in a given state

    std::function<void (int channelId)> onShowOnStage;   // "muted for everyone" was clicked: select that instrument on the Stage and show it
    std::function<void (const String&)> onMessage;   // something to say in the help line until the next thing (after a copy, say)

private:
    class Content;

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

    StringArray playingAt (int outputCode, int exceptMixId) const;   // the mixes that play from an output, but one
    void chooseOutput (int mixId, int outputCode);

    /*  MORE ME (stage 2, docs/stage2-plan.md section 1): no stored offset, a ganged move. moreMe = the mean send
        level of the mix owner's own channels minus the mean of everyone else's. setMoreMe moves every own channel
        by the same amount (their differences kept), never more than 6 dB in one change and never past the
        fader's ends, so a move there and back restores every level. Returns what the help line should say, if anything.
    */
    float moreMe (int mixId) const;
    String setMoreMe (int mixId, float target);
    void copyMix (int toMixId, int fromMixId);       // each channel's level, pan and mute in this mix; from 0: as it stands in the Main mix (level and pan, no mute)
    void undoCopy();
    bool canUndoCopy() const               { return undoMix != 0 && undoMix == selectedMix && ! undoSends.empty(); }
    void showCopyMenu();
    void say (const String& text);     // a message in the help line, until the mix changes, the mouse moves or a few seconds pass

    void update();                     // catches up with the engine: rebuilds if the band or the view changed, else fills values in
    String structure() const;
    void collect();                    // reads the band into `channels` and `groups`
    void rebuild();                    // makes the strips again (the band, the mix or the view changed)
    void fill();                       // puts every value into the strips that are there
    void fillChannel (ChannelStrip&, const Channel&);
    void fillPart (ChannelStrip&, const Channel&);   // a part of the song (Design/04 R1)
    String partsSongName() const;        // the imported song whose parts the mix shows
    void fillSummary (ChannelStrip&, const Group&);   // a folded group's one strip: the loudest meter
    void setFolded (int groupId, bool);
    static int groupOf (const Channel& c)  { return c.id == Engine::studioChannelId ? roomGroupId : Engine::isPartChannel (c.id) ? partsGroupId : c.ownerId; }
    static bool isSongGroup (int ownerId)  { return ownerId == roomGroupId || ownerId == partsGroupId; }   // nobody's: the song and its parts, in a player's mix only
    void fillMaster();                 // the pinned strip (a player's mix only)
    void layoutStrips();
    void select (int channelId);       // a channel's id, -1 for the mix's own strip, or 0 for nothing
    void step (int direction);         // selects the channel before or after the selected one (the arrow keys)
    ChannelStrip* selectedStrip() const;
    void later()                       { stale = true; }   // something changed: catch up on the next tick

    // pan, mute in this mix and the limiter light (Design/04 1.4.1, 1.4.2, 1.6; revision of 2026-12-08)
    void panMoved (int channelId, float pan);        // a strip's pan was moved: the Main mix's, or this mix's
    void muteClicked (int channelId);                // M (or key M): mute in this mix, or (muted for everyone, M unlit) its menu
    void showMuteMenu (int channelId);
    void muteMenuChosen (int channelId, int mixId, int item);   // 1: Unmute for everyone (on the Stage); 2: Also mute in this mix
    bool panIsOff() const;                           // the mix shown plays from one output: every pan is off
    bool hearsDoublerPlain() const;                  // ...and a channel in it is doubled: its listener hears it plain (07 A3b)
    String panOffLine() const;                       // the header band's line for that, or empty
    String freePair() const;                         // a pair of outputs no other mix plays from, by name ("Outputs 1-2"), or empty
    bool tooLoud (int mixId) const                   { return tooLoudMixes.count (mixId) > 0; }
    void followLimiters();                           // (each tick) Lim, "Too loud: lower Mix level" and the dot on the mix button
    File hintsFile() const                           { return engine.dataFolder().getChildFile ("hints.xml"); }   // one-time lines already shown on this Mac (not the band's session)
    bool hintSeen (const String& name) const;
    void markHintSeen (const String& name);

    static constexpr int bandHeight = 26, groupHeight = 22, groupHeight2 = 38, groupGap = 4;   // (a head of one line, of two)
    static constexpr int roomGroupId = -3;   // the Room group's "owner"
    static constexpr int partsGroupId = -4;  // the parts of an imported song (Design/04 R1, 05 U1)

    Engine& engine;
    int selectedMix = 0;
    int selectedChannel = 0;
    bool stale = true;
    bool compact = false;              // the headphones panel (setHeadphonesPanel)
    String said;                       // the message the help line shows, if any
    double saidAt = 0.0;
    Point<int> mouseWhenSaid;

    std::vector<Channel> channels;
    std::vector<Group> groups;
    Array<int> mixIds;                 // 0, then every player
    String shownStructure;

    StringArray bandFacts() const;           // the header band's line of facts

    // what Copy mix replaced, so it can be brought back (one step; there is no mix history in the engine)
    int undoMix = 0;
    std::map<int, Member::Send> undoSends;           // (level, pan and mute in this mix, as they were)

    // the band under it, the strips, and the mix's own strip pinned at the right
    Rectangle<int> bandArea;
    Viewport viewport;
    int stripWidth = ChannelStrip::maxStripWidth;   // every strip's width, from layoutStrips
    int nameLines = 1;                 // the lines every plate keeps for its name (2 when a name needs them at this width)
    bool stripsScroll = false;         // whether they need more than the area (at 64 px each)
    std::unique_ptr<Content> content;
    OwnedArray<ChannelStrip> strips;
    Array<int> stripIds;               // which channel each strip is
    std::set<int> folded;              // the groups (by owner id) folded into one strip each
    OwnedArray<ChannelStrip> summaries;
    Array<int> summaryIds;             // which group each summary strip stands for
    ChannelStrip masterStrip;          // a player's mix level (hidden in the Main mix)
    Rectangle<int> pinnedHead;
    Rectangle<int> pinArea;            // the pinned strip and its head (a player's mix)
    int headHeight = groupHeight;      // every group head's height: groupHeight2 when any head's name takes two lines
    int headLines = 1;
    TextButton stageButton { "Add player" };   // the empty band's

    class Side;
    std::unique_ptr<Side> side;                // (a player's mix) More me, Hears the click, Copy mix from
    Rectangle<int> card, sideArea;             // the strips' panel and the side panel
    std::set<int> tooLoudMixes;              // the mixes showing them now
    bool limShown = false;                   // the pinned strip's Lim, as drawn
    String hint;                             // the one-time line at the band's right end (the first Main mix pan), while it shows
    double hintAt = 0.0;
    int muteMenuFor = 0;                     // the channel whose M menu was last opened and not yet answered (for the test hooks)
    int muteMenuOpens = 0;                   // how many times one was opened
    StringArray muteMenuItems;
    Rectangle<int> emptyArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerPanel)
};
