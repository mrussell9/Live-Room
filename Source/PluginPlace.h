#pragma once

#include <JuceHeader.h>

class Engine;

/*  WHERE A PLAYER'S PLUGIN STANDS on their screen (Design/03-stage.md revision S): the line between what Live Room draws
    (PlayerScreen: the header, the messages, the slide) and the plugin's own native view (plugin-host's, not written yet).
    PlayerScreen owns one of these, made by make(), and knows nothing else about the plugin's view. Until the real one is
    written make() gives a placeholder that says so, for test copies only: anywhere else canShowPlugins() is false and the
    screen offers the plugin's own window instead.

    What PlayerScreen promises:
    - setBounds: always a plain rectangle of the main window, under the header and left of Player settings. While the screen
      slides it is the parent that moves; setAtRest (false) came before it.
    - Coming in: setAtRest (false), setMember (id), the slide, setAtRest (true). Player to player: only setMember, still at
      rest. Leaving: setAtRest (false), the slide, setMember (0).
    - Nothing of ours is drawn over this rectangle while pluginIsLive(), except between cover() and uncover().
    - Whether the plugin is missing, failed, loading or in its own window is read from the engine (Member::loadFailure,
      PluginEditors::placeOf), not from here: the component is then hidden, not told.

    What the plugin's view promises:
    - A native view is above everything we paint, so it is in the window only at rest and uncovered. Otherwise a picture of
      it stands in the same place. Never a flash of nothing between the two.
    - Size: as it is when it fits; asked to resize, if it can; otherwise drawn smaller. Superior Drummer: its own Scale
      first, then drawn smaller; never clipped is the goal (S2). Until then wholeFits() says false and the header says so.
    - Keys it hands on to the window when the plugin did not take them: Escape, Space, R, K, Page Up, Page Down and the
      Command shortcuts. Never Delete, Backspace, Return, M or the arrows.
    - Its editor comes from PluginEditors (takeForStage, leaveStage), nowhere else.

    Keys go to the main window's content component (MainComponent::keyPressed), which asks the tab first, then the menu bar.

    Message thread only. */
class PluginPlace : public Component
{
public:
    enum class State
    {
        nobody,      // setMember (0)
        opening,     // its view is being made. PlayerScreen writes "Opening ..." after a second
        ready,       // its view, or the picture of it, is there
        noEditor     // the plugin has none: PlayerScreen offers its list of controls
    };

    static std::unique_ptr<PluginPlace> make (Engine&);

    virtual bool canShowPlugins() const        { return true; }

    virtual void setMember (int instrumentId) = 0;    // whose plugin; 0 nobody. The same one again changes nothing
    /** For the Studio's effects panel (studio::EffectsPanel) instead of setMember: a track's effect, with a key that stays
        its own while this song is open; null: nobody. When the call returns, the editor of the one before has been given
        up: the Studio may delete that plugin next. */
    virtual void setEffect (std::shared_ptr<AudioProcessor>, const String& /*key*/)   {}
    virtual bool canShowEffects() const        { return false; }      // until it can, an effect opens in a window of its own
    virtual void setAtRest (bool) = 0;                // false while the screen slides or fades
    virtual void cover (const String& reason) = 0;    // something of ours is about to be drawn over it; a set of reasons (a reason twice is once)
    virtual void uncover (const String& reason) = 0;

    virtual State state() const = 0;
    virtual bool pluginIsLive() const = 0;            // the real view is in the window now, above all we paint
    virtual Rectangle<int> pluginBounds() const = 0;  // where the plugin is, in this component; empty until it is known
    virtual float scale() const = 0;                  // 1 its own size or larger; 0.62: drawn at 62 %. The header says so
    virtual bool wholeFits() const = 0;               // false: part of it is out of sight, and the header says that
    virtual bool shownResizable() const        { return true; }  // the plugin shown can be fitted to any place (false: Superior Drummer, standing at its own size)
    virtual Point<int> wantedSize() const      { return {}; }    // the plugin's own view as it asks to be now, uncut; empty until it is made
    virtual int ownScalePercent() const        { return 0; }     // Superior Drummer's own Scale now; 0: another plugin, or it cannot be told
    /** A plugin larger than the place that cannot be made smaller (wholeFits() false): how far its top left is moved up
        and left out of sight. Kept by the place between nothing and wantedSize() less the place; scrolled() is what is
        used now, and onChange fires when that changes. Whoever owns the place draws the bars. */
    virtual void setScroll (Point<int>)        {}
    virtual Point<int> scrolled() const        { return {}; }
    virtual Point<int> mostScroll() const      { return {}; }    // as far as it can go now; nothing: all of it is in sight

    std::function<void()> onChange;                   // any of the five above changed: shown, gone, failed to open, resized

    virtual var describe() const               { return {}; }    // (a test copy)
    virtual String test (const StringArray&)   { return "nothing to test here"; }   // (a test copy: screen plugin <words>; empty if understood)
};
