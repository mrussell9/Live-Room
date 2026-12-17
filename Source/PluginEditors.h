#pragma once

#include <JuceHeader.h>

struct Member;
class Engine;

/*  The one owner of the plugins' editors: the members', and the Studio's track effects' when they stand in the
    effects panel (architect, 2026-12-11: a second place under this one owner, not a second owner).

    A plugin has one editor. It is in one of two places: in a window of its own (Member::window, as it always
    was), or handed to the Stage, which stands it inside Live Room's window. Asked for a second editor, JUCE
    gives nothing, and a window made without knowing that shows a list of sliders instead of the plugin. So
    everything that makes, moves, pictures, presses or closes a member's editor asks here, and nothing else
    calls createEditor on a member's plugin.

    The rule between the two places: the plugin's own window wins until it is closed. Opening it takes the
    editor from the Stage (the Stage is told first, through onLeavingStage); while it is open the Stage is
    given nothing.

    The Studio's effects (studio::EffectsPanel, through the second PluginScreen): an effect's editor is kept here
    under the effect's number, as a member's is under the member's. The two places never show a plugin together
    (PluginScreen sees to it), and each has its one callback. An effect's own window is the Studio's
    (Studio.cpp, EffectWindow): it calls releaseEffect before it makes its editor, and takeForStudio gives
    nothing while the plugin has an editor anywhere else.

    Message thread only. Nothing here is called from, or waits for, the audio thread.
*/
class PluginEditors final
{
public:
    explicit PluginEditors (Engine&);
    ~PluginEditors();

    enum class Place { none, ownWindow, stage };
    Place placeOf (const Member&) const;

    //==============================================================================
    // its own window
    void openOwnWindow (Member&);     // opens it, or brings it to the front; an editor on the Stage is let go of first
    bool closeOwnWindow (Member&);    // true if one was open. What was changed in Superior Drummer there is kept (Engine::syncDrumSettings)

    //==============================================================================
    // the Stage
    /*  The member's editor for the Stage to put in a component of its own: made now, or the one already handed
        over. Null while the plugin's own window is open, while it has no plugin, or if the plugin has no
        editor. The Stage never deletes it: leaveStage does. */
    AudioProcessorEditor* takeForStage (Member&);

    /*  The Stage is done with it. A plugin the Stage resized is first asked for the size it arrived with, because
        some (Neural DSP) keep the size of their window in a settings file that every host on the computer
        shares; then the editor is deleted, and what was changed in Superior Drummer is kept. */
    void leaveStage (int memberId);

    bool onStage (int memberId) const;

    /*  Called just before an editor on the Stage is deleted for a reason the Stage did not ask for: its own
        window is being opened, or the plugin is going. The Stage lets go of its pointer; it must not call
        leaveStage from here, and takeForStage gives it nothing for that member until the editor is gone (the
        plugin may be about to be removed). One callback, because an editor has one holder: whoever holds the
        Stage's editors sets it, with a SafePointer to itself captured, and clears it when it goes (architect's
        review of 8a340b2). */
    std::function<void (int memberId)> onLeavingStage;

    //==============================================================================
    // the Studio's effects panel
    /*  The effect's editor for the panel's place: made now, or the one already handed over. Null, and no fault,
        while the plugin has an editor somewhere else (its own window is open). A plugin with no editor of its
        own gets JUCE's list of its parameters, as in its own window. The place never deletes it: leaveStudio
        does, with the first size given back as on the Stage.
        The plugin is the Studio's own shared pointer to it (Studio::effectProcessor): a copy is kept here with the
        editor and let go only after the editor has been deleted, so the plugin cannot go while its editor is being
        made nor under an editor, whatever order the Studio does things in (architect, 2026-12-11). The Studio
        still releases first (Studio::onEffectGoing, releaseEffect); this is the net under that promise. If the
        effect was released while its editor was being made, the editor is deleted and nothing is given. */
    AudioProcessorEditor* takeForStudio (int effectId, const std::shared_ptr<AudioProcessor>&);
    void leaveStudio (int effectId);
    bool inStudio (int effectId) const;

    /*  The effect's plugin is about to be let go, or its own window is about to make its editor: the one in the
        panel goes first (the panel's place is told, onLeavingStudio). Nothing happens if none is held. */
    void releaseEffect (int effectId);

    std::function<void (int effectId)> onLeavingStudio;   // as onLeavingStage, for the Studio's place

    //==============================================================================
    // an instrument's effects on the Stage (Member::effects; Design/10 Revision F: the chosen effect's window to the
    // right of the chain). Their numbers are the Engine's (one count for the band), counted apart from the Studio's,
    // so they are a third kind of key. The same rules as the Studio's: takeForChain gives the editor for the Stage's
    // effect place (a plugin with no window of its own: JUCE's list of its parameters), nothing while it is in its
    // own window; the plugin is Engine::effectPlugin's shared pointer, kept here until the editor is deleted.
    AudioProcessorEditor* takeForChain (int effectId, const std::shared_ptr<AudioProcessor>&);
    void leaveChain (int effectId);
    bool inChain (int effectId) const;
    std::function<void (int effectId)> onLeavingChain;   // as onLeavingStage, for the Stage's effect place

    /*  Its own window ("Open full size"): the editor on the Stage goes first (onLeavingChain). One per effect;
        closed by its close button, by closeChainWindow, or when the effect goes (releaseChainEffect). */
    void openChainWindow (int effectId, const std::shared_ptr<AudioProcessor>&, const String& title);
    bool closeChainWindow (int effectId);
    bool chainWindowOpen (int effectId) const;
    std::function<void()> onChainWindowClosed;            // (by its own close button: the Stage shows the effect again)

    /*  The effect is about to go (Engine::onEffectGoing): its editor, wherever it is, is deleted now. */
    void releaseChainEffect (int effectId);

    //==============================================================================
    void release (Member&);    // the plugin is about to be taken away (Engine::clearPlugin): its window or its editor on the Stage goes
    void releaseAll();         // the engine is closing

    //==============================================================================
    // the editor wherever it is: in its own window, or showing on the Stage
    bool showing (const Member&) const;
    Image picture (const Member&) const;                                   // as it is drawn now; null if it is not showing
    bool press (const Member&, float xFraction, float yFraction) const;    // a click at that point of it

    bool giveSizeBack = true;   // (a test may switch it off to see what a plugin does with a size it was left at)

private:
    /*  Whose editor: a member's (held by the Stage's place) or an effect's (held by the Studio's). The two kinds
        of number are counted apart, so the kind is part of the key. */
    enum Kind { memberKind = 0, studioKind = 1, chainKind = 2 };

    struct Key
    {
        int kind = memberKind;
        int id = 0;
        bool operator< (const Key& o) const    { return kind != o.kind ? kind < o.kind : id < o.id; }
        bool operator== (const Key& o) const   { return kind == o.kind && id == o.id; }
    };

    struct Held
    {
        Component::SafePointer<AudioProcessorEditor> editor;
        const AudioProcessor* of = nullptr;   // the plugin it is the editor of: compared, never used
        std::shared_ptr<AudioProcessor> alive; // an effect's plugin, kept alive until its editor has been deleted (a member's is the engine's)
        Rectangle<int> arrived;     // its size when it was made: what its own window would have opened at
        bool resizable = false;
    };

    AudioProcessorEditor* held (Key, const AudioProcessor&);   // the one already handed over, if it is this plugin's
    AudioProcessorEditor* keep (Key, AudioProcessor&, AudioProcessorEditor*, std::shared_ptr<AudioProcessor> alive = {});
    AudioProcessorEditor* takeEffect (Key, const std::shared_ptr<AudioProcessor>&);   // the Studio's and the chain's, alike
    void letGo (Key, bool tellPlace, bool sync);
    Component* shownComponent (const Member&) const;

    Engine& engine;
    std::map<Key, Held> editors;
    Key going;                  // whose editor letGo is deleting now: nothing is given for it until it is gone
    // A list, since there are two places for effects (the Studio's panel and the Stage's chain): each place leaves an
    // effect before it asks for another, and the two never make the same key (architect's review of 87010b5).
    std::map<Key, bool> making;  // whose editors takeEffect is making now, and whether each was released meanwhile (deleted as soon as it is made)

    struct ChainWindow;
    std::map<int, std::unique_ptr<ChainWindow>> chainWindows;   // an instrument's effects in windows of their own

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditors)
};
