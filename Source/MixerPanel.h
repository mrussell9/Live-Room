#pragma once

#include "ChannelStrip.h"

//==============================================================================
/** THE MIXER TAB (Design/04-mixer-and-phone.md, part 1). Choose whose mix in the toolbar - the Main mix, or
    one player's own - and the same row of channel strips shows that mix: in the Main mix a fader is the
    channel's level for everyone, in a player's mix it is how loud that channel is in their headphones. While
    a player's mix is being edited the band under the toolbar, the fader wells and the mix's own strip take
    that player's colour, so it cannot be mistaken for the Main mix.

    Channels stand under their player, and a player's group folds to one strip. The chosen mix's own strip
    (its level, its output, its click) is pinned at the right. The Send overview shows every channel in every
    mix as one grid, and the inspector the details of the strip or mix that is selected.
*/
class MixerPanel final : public Component
{
public:
    explicit MixerPanel (Engine&);
    ~MixerPanel() override;

    void paint (Graphics&) override;
    void resized() override;
    bool keyPressed (const KeyPress&) override;   // 0 to 9 choose a mix, G the overview, I the inspector, arrows the selected strip
    void refresh();
    void tick();
    void selectMix (int ownerId);      // 0 = the Main mix
    String test (const StringArray& words);   // developer aid (Studio/StudioTest.cpp, "do mixertab ..."): puts the tab in a given state

    std::function<void()> onGoToStage, onAddPlayer;

private:
    class MixButton;
    class Area;
    class Grid;
    friend class Grid;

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
        bool collapsed = false;
    };

    Member* mixOwner() const;
    Member* ownerOfMix (int mixId) const   { return mixId != 0 ? engine.find (mixId) : nullptr; }
    String mixName (int mixId) const;
    Colour mixColour (int mixId) const;
    float levelIn (int mixId, int channelId) const;
    void setLevelIn (int mixId, int channelId, float db);
    float mixLevel (int mixId) const;
    void setMixLevel (int mixId, float db);
    int outputOf (int mixId) const;
    String outputWarning (int mixId) const;          // why nobody may be hearing this mix as meant, or empty
    float moreMe (int mixId) const;                  // how far the player's own channels stand above the rest in their mix
    void setMoreMe (int mixId, float db);
    bool canMoreMe (int mixId) const;
    void copyMix (int toMixId, int fromMixId);       // (from 0: every channel as it stands in the Main mix)
    void undoCopy();

    void showOutputMenu (int mixId, Rectangle<int> screenArea);
    void showCopyMenu (Rectangle<int> screenArea);
    void showInputMenu (int channelId, Rectangle<int> screenArea);
    void showPluginMenu (int channelId, Rectangle<int> screenArea);
    void setMutedAll (bool);
    void clearAllClips();

    void rebuild();                    // makes the strips again (the band, the mix or the view changed)
    void fill();                       // puts every value into the strips that are there
    void fillChannel (ChannelStrip&, const Channel&);
    void fillSummary (ChannelStrip&, const Group&);
    void fillMaster();
    void fillInspector();
    void layoutStrips();
    void select (int channelId);       // a channel's id, mixItself, or 0 for nothing
    void later()                       { stale = true; }   // something changed: catch up on the next tick
    ChannelStrip* stripFor (int channelId) const;

    static constexpr int barHeight = ui::toolbarHeight, bandHeight = 26, groupHeight = 20, inspectorWidth = ChannelStrip::panelWidth;
    static constexpr int mixItself = -1, roomGroup = -3;
    enum Sections { inputSection, effectsSection, sendsSection, sectionCount };

    Engine& engine;
    int selectedMix = 0;
    int selectedChannel = 0;
    bool overview = false, narrow = false, inspectorOpen = false;
    bool sectionOpen[sectionCount] { true, true, true };
    Array<int> collapsed;              // the players whose groups are folded
    bool stale = false;

    std::vector<Channel> channels;
    std::vector<Group> groups;
    Array<int> mixIds;                 // 0, then every player
    String shownStructure;

    // the toolbar
    OwnedArray<MixButton> mixButtons;
    Slider moreMeSlider { Slider::LinearHorizontal, Slider::TextBoxRight };
    TextButton copyButton { "Copy mix from" }, stripsButton { "Strips" }, overviewButton { "Send overview" },
               wideButton { "Wide" }, narrowButton { "Narrow" }, inspectorButton { "Inspector" };
    ComboBox outputBox;
    ToggleButton clickBox { "Click" };
    Array<std::pair<String, Rectangle<int>>> captions;

    // the band under it, and the strips
    std::unique_ptr<Area> band;
    TextButton backButton { "Back to Main mix" };
    Viewport viewport;
    std::unique_ptr<Area> content;
    Array<int> groupEdges;             // where each group ends across the strips, for the line after it
    OwnedArray<Area> groupHeads;
    OwnedArray<ChannelStrip> strips;
    Array<int> stripIds;               // which channel each strip is (a folded group's: groupBase + its owner)
    static constexpr int groupBase = 100000;
    ChannelStrip masterStrip;
    std::unique_ptr<Grid> grid;
    Viewport gridView;
    ChannelStrip inspector;
    Viewport inspectorView;
    std::map<std::pair<int, int>, std::function<void (bool doubleClick)>> inspectorClicks;   // what each of the inspector's rows does
    std::map<std::pair<int, int>, std::function<void (float)>> inspectorValues;
    TextButton stageButton { "Go to Stage" }, addButton { "Add player..." };
    Rectangle<int> emptyArea;

    // what Copy mix replaced, so it can be brought back
    int undoMix = 0;
    std::map<int, float> undoSends;

    // the input menu is the Stage's own, borrowed (ChannelControls builds it)
    Component hidden;
    int inputTarget = 0;
    std::unique_ptr<ChannelControls> inputPicker;
    int clickSerial = 0;               // lets a double-click on a plugin's slot cancel the menu its first click asked for

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerPanel)
};
