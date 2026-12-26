#include "../PluginPlace.h"
#include "../PluginScreen.h"

/*  WHERE A PLAYER'S PLUGIN STANDS, on Windows: NOWHERE INSIDE LIVE ROOM'S WINDOW YET (docs/windows-port-plan.md 2.1).
    The Mac's is PluginScreen (Source/PluginScreen.cpp and .mm), which only Cocoa can do. Here PluginPlace::make
    (PluginPlace.cpp, unchanged) is given a place that answers no to canShowPlugins() and to canShowEffects(), so the
    player's screen offers the plugin's own window instead (PlayerScreen.cpp) and a Studio effect opens in a window of
    its own. The built-in amp is not touched by this: its page is Live Room's own drawing (AmpPage.cpp).

    The real thing (a child window of the main window, GetFocus and SetFocus, PrintWindow for the picture) is step
    W10, only if friends ask for other makers' plugins inside the Stage. With it come the real answers of
    pluginScreenHandingOn and pluginScreenAnyHasKeyboard (PlatformWin.cpp).

    Written in step W1, compiled and linked only: that a player's screen then offers the plugin's own window on
    Windows was read in PlayerScreen.cpp (State::elsewhere), not seen.
*/
namespace
{
class NoPluginPlace final : public PluginPlace
{
public:
    NoPluginPlace()                                    { setInterceptsMouseClicks (false, false); }

    bool canShowPlugins() const override               { return false; }

    void setMember (int) override                      {}
    void setAtRest (bool) override                     {}
    void cover (const String&) override                {}
    void uncover (const String&) override              {}

    State state() const override                       { return State::nobody; }
    bool pluginIsLive() const override                 { return false; }
    Rectangle<int> pluginBounds() const override       { return {}; }
    float scale() const override                       { return 1.0f; }
    bool wholeFits() const override                    { return true; }
};
}

std::unique_ptr<PluginPlace> makePluginScreen (Engine&)
{
    return std::make_unique<NoPluginPlace>();
}
