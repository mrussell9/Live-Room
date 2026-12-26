#pragma once

#include "Arrange.h"
#include "../PluginPlace.h"
#include "TrackInput.h"

/** A track's effects, at the bottom of the Studio under the tracks (Design/03-stage.md T10): the ones the sound passes
    through from left to right, one of them open with its plugin's own view, the others folded to a column with their
    light and name. It shares that place with the song's mixer and the piano roll: one of the three at a time.

    The plugin's view is a PluginPlace of its own, given an effect (setEffect) where a player's screen gives a player.
    Until that view can show an effect (PluginPlace::canShowEffects), available() is false: nothing in the Studio offers
    the panel, and an effect opens in a window of its own as it always has.

    A native view lies above everything the window paints, so nothing of ours is drawn over the place's rectangle: the
    Studio's sheets call setCovered first, and menus are windows of their own. Message thread only. */
namespace studio
{
class EffectsPanel final : public Component,
                           public TooltipClient,
                           private ScrollBar::Listener
{
public:
    explicit EffectsPanel (Arrange&);
    ~EffectsPanel() override;

    bool available() const                        { return place != nullptr && place->canShowEffects(); }
    int trackShown() const                        { return isOpen ? trackId : 0; }
    bool isBigger() const                         { return bigger; }

    void showTrack (int id);                      // another track: the effect that was open on it, or its first
    void showEffect (int id, int effectId);
    /** An audio track's INPUT block chosen (Design/05-studio.md T4): its panel in place of an effect's. An audio track
        with no effects shows it from the start; with effects, until another block is clicked, its first effect. */
    void showInput (int id);
    bool inputShown() const;
    void refresh();                               // the project changed
    void songChanged();                           // another song: ids begin again, so nothing is remembered
    void setOpen (bool);                          // the panel is shown or put away
    void setOnScreen (bool);                      // the Studio tab is, or is not, the one in front
    void setCovered (bool);                       // a sheet lies over the Studio
    void setDragging (bool);                      // a drag picture is on screen (the hide-first rule): its own reason
    void tick();                                  // follows what sends no message: loading done, a window closed

    /** How high it stands: its header (Revision S1: the chain, then the open effect's bar) and what the plugin needs (with the bar across under a plugin wider than its
        place that cannot be made narrower), up to 56 % of the window; a height it was given (a test copy's "height"); Bigger:
        `most`. The zone's divider, dragged, sets the zone's own height for this tab (LowerZone). */
    int heightIn (int windowHeight, int most) const;
    /** grip: none of its own, the zone's divider is the one to drag (06-studio-lower.md 1); kept at 0 so the zone's sums stand. */
    static constexpr int grip = 0, chainHeight = 88, barHeight = 48, header = chainHeight + barHeight, smallest = 280;

    std::function<void()> onHeight;               // (onHeight: it wants another height, lay the view out again)
    std::function<void (int memberId)> onOpenOnStage;

    void paint (Graphics&) override;
    void resized() override;
    void mouseUp (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    String getTooltip() override;

    var describe() const;                         // a test copy
    String test (const StringArray& words);       // a test copy: "do effects <words>"

private:
    enum class State { noTrack, folder, midi, none, loading, failed, ownWindow, plugin, input };
    class Fold;
    class Title;

    ValueTree track() const;
    Array<ValueTree> effects() const;
    int openId() const;                           // the effect that is open on this track, or 0
    State stateNow() const;
    Member* player() const;                       // whose MIDI track it is
    void open (int effectId);
    void toggle (int effectId);
    void showMenuFor (int effectId, Component* target);
    void addEffect (Component* target);
    void tellPlace();                             // the plugin's view is told what it shows
    String signature() const;
    void scrollBarMoved (ScrollBar*, double) override;
    void layPlace();
    void layChain();                              // Revision S1: the chain's cards, left to right
    void step (int by);                           // the effect before or after the open one
    enum class Card { none, head, source, send, level, output, onOff };
    Card cardAt (Point<int>) const;                              // the plugin's place, and bars beside it for one that is larger and cannot be made smaller

    Arrange& a;
    std::unique_ptr<PluginPlace> place;
    int trackId = 0, told = 0;                    // (told: the effect the place was given last)
    std::map<int, int> openOn;                    // by track: the effect that was open on it last
    std::map<int, bool> inputOn;                  // by track (audio tracks): the INPUT block was chosen last (true) or an effect (false)
    std::unique_ptr<InputPanel> inputPanel;
    float sourceLevel = 0.0f;                     // the INPUT block's small meter, as drawn
    bool pretendTake = false;                     // (a test copy: as while a take is recorded)
    bool isOpen = false, onScreen = true, covered = false, dragging = false, bigger = false;
    int dragged = 0;                              // a height it was given (a test copy's "height"); 0: as the plugin needs
    mutable int needed = 0;                       // the height the last plugin asked for: kept while there is only something to say, so the tracks stay put
    String shownSignature;

    OwnedArray<Fold> folds;                       // every effect but the open one, in the sound's order
    std::unique_ptr<Title> title;
    IconButton biggerButton { "Bigger", {} }, windowButton { "Own window", {}, "Opens this effect in a window of its own" },
               previousButton { "Previous effect", icons::chevronLeft(), "The effect before this one" },
               nextButton { "Next effect", icons::chevronRight(), "The effect after this one" },
               addButton { "Add effect", icons::plus(), "Add an effect after the ones already here" },
               firstAction { "First action", {} }, secondAction { "Second action", {} };
    ScrollBar down { true }, across { false };
    static constexpr int barWidth = 10;
    Rectangle<int> nameArea, recordingArea, body, messageArea;
    Rectangle<int> headArea, sourceCard, sendCard, levelCard, outputCard, barArea, switchArea, frameArea;
    Card hovered = Card::none;
    Component menuAnchor;                         // (where a card's menu opens from)
    std::vector<Rectangle<int>> chainOrder;       // every card of the chain, left to right: the wires run between them
    String heading, sentence, recordingText;      // (recordingText: why Add effect is grey during a take)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EffectsPanel)
};
}
