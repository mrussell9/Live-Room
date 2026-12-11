#pragma once

#include <JuceHeader.h>

struct Member;
class Engine;

/*  The one owner of the members' plugin editors.

    A plugin has one editor. It is in one of two places: in a window of its own (Member::window, as it always
    was), or handed to the Stage, which stands it inside Live Room's window. Asked for a second editor, JUCE
    gives nothing, and a window made without knowing that shows a list of sliders instead of the plugin. So
    everything that makes, moves, pictures, presses or closes a member's editor asks here, and nothing else
    calls createEditor on a member's plugin.

    The rule between the two places: the plugin's own window wins until it is closed. Opening it takes the
    editor from the Stage (the Stage is told first, through onLeavingStage); while it is open the Stage is
    given nothing.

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
    void release (Member&);    // the plugin is about to be taken away (Engine::clearPlugin): its window or its editor on the Stage goes
    void releaseAll();         // the engine is closing

    //==============================================================================
    // the editor wherever it is: in its own window, or showing on the Stage
    bool showing (const Member&) const;
    Image picture (const Member&) const;                                   // as it is drawn now; null if it is not showing
    bool press (const Member&, float xFraction, float yFraction) const;    // a click at that point of it

    bool giveSizeBack = true;   // (a test may switch it off to see what a plugin does with a size it was left at)

private:
    struct OnStage
    {
        Component::SafePointer<AudioProcessorEditor> editor;
        Rectangle<int> arrived;     // its size when it was made: what its own window would have opened at
        bool resizable = false;
    };

    void letGo (int memberId, bool tellStage, bool sync);
    Component* shownComponent (const Member&) const;

    Engine& engine;
    std::map<int, OnStage> stage;
    int goingId = 0;            // the member whose editor letGo is deleting now: takeForStage gives nothing for it

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEditors)
};
