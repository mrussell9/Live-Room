#pragma once

#include "PluginPlace.h"
#include "PluginEditors.h"

/*  A PLAYER'S REAL PLUGIN INSIDE LIVE ROOM'S WINDOW (Design/03-stage.md revision S, S2 and S5): the native part
    behind PluginPlace.h, which is the line to the player's screen (PlayerScreen) and says what each side promises.

    How it stands there. A plugin's editor is a native view, above everything Live Room paints in the same window
    and clipped by none of Live Room's components. So it is not a child of this component: it stands in a second
    component (Host), put on the desktop as a child view of the main window's view, which lies exactly over this
    component's area and clips the plugin. That view is in the window only while the plugin is "live": the screen
    is at rest, nothing covers it, it is showing, and its place has stopped changing. At every other moment this
    component paints the plugin's last picture in the same place, as ordinary drawing, which slides, fades and
    dims with the rest. The picture is taken at the moment the view leaves.

    Editors are made and deleted only by PluginEditors (takeForStage, leaveStage). Up to editorsKept of them are
    kept, hidden, so that a second visit is quick; the one used longest ago goes first, and each goes when its
    plugin or player goes or its own window is asked for (PluginEditors tells: onLeavingStage, which this
    component sets with a SafePointer to itself and clears when it goes). Editors are held as SafePointers only,
    and the destructor hands every one back with leaveStage.

    Size (fitted(), the one replaceable part): a plugin that can be resized is asked for the area and takes what
    it answers with, centred. One that cannot (Superior Drummer) stands at its own size with its top left in view,
    cut off by the area where it is larger; wholeFits() says so. Its own Scale, or drawing it smaller, replaces
    that there once the choice is made; scale() is 1 until then.

    Keys. With the plugin's view holding the keyboard nothing of Live Room's is focused. A key the plugin has no
    use for comes up to Host; of those, Escape, Space, R, K, Page Up, Page Down and Command shortcuts are handed
    to the main window's contents (the handling the menu bar's keys share); every other key is dropped, so a
    Backspace the plugin ignored never removes a player. The keyboard is given back to Live Room before the
    plugin's view is hidden or deleted, and by a press on the bare ground beside the plugin.

    Message thread only. Nothing here is called from, waits for, or adds anything to the audio thread.
*/
class PluginScreen final : public PluginPlace,
                           private ComponentListener,
                           private Timer
{
public:
    explicit PluginScreen (Engine&);
    ~PluginScreen() override;

    static constexpr int editorsKept = 2;     // the one shown and the one before it (architect's review of c99375f: four cost about 475 MB,
                                              // Superior Drummer's alone 272, and each is a plugin's interface code running during takes)
    static bool anyHasKeyboard();             // (pluginScreenAnyHasKeyboard)
    static constexpr int picturesKept = 8;    // one for each player a band has; all but the shown one at half size

    //==============================================================================
    // PluginPlace
    void setMember (int instrumentId) override;
    void setAtRest (bool) override;
    void cover (const String& reason) override;
    void uncover (const String& reason) override;

    State state() const override;
    bool pluginIsLive() const override          { return live; }
    Rectangle<int> pluginBounds() const override;
    float scale() const override                { return shownScale; }
    bool wholeFits() const override             { return whole; }

    /*  For the line PlayerScreen writes when a plugin that cannot be resized is taller or wider than its place
        ("In its own menu, choose View, then Scale, then 90 %").
        wantedSize: the plugin's own view as it asks to be now, uncut. Empty until there is an editor.
        ownScalePercent: Superior Drummer's own Scale now. The plugin tells a host its size, never its scale, so it
        is read from the size: 100 times the size over one of its two known sizes at 100 % (1190 x 805 as it
        comes, 1150 x 734 at its smallest), where that is one of the steps its menu has. 0 for any other plugin and
        for a size that matches neither (a window size the person chose in its Size menu).
        */
    Point<int> wantedSize() const override;
    int ownScalePercent() const override;
    var describe() const override;

    /*  A test copy: "member <id>", "rest on|off", "cover <reason>", "uncover <reason>", "state <file>",
        "shot <file.png>" (what stands in the area now: the plugin's view, or this component's picture), "windowshot <file.png>" (the whole window as the system draws it), "activate" (the copy in front), "keyboard"
        (into the plugin, as a click on it does), "key <name> [cmd]" (a key through the app's own queue),
        "clearkeys". Empty if understood. */
    String test (const StringArray& words) override;

    //==============================================================================
    void paint (Graphics&) override;
    void resized() override;
    void moved() override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    struct Host;

    struct Kept
    {
        int memberId = 0;
        Component::SafePointer<AudioProcessorEditor> editor;
        bool resizable = false;
        double lastShown = 0.0;
    };

    struct Picture
    {
        Image image;
        Point<int> size;          // of the plugin when it was taken, in points
        bool resizable = false;
        double taken = 0.0;
        const void* of = nullptr; // the plugin it is a picture of: its processor's address, compared and never used
    };
    const Picture* pictureFor (int memberId) const;   // the member's picture, if it is of the plugin they have running now
    void dropStalePictures();                         // those of players who have gone, or of a plugin that has

    struct Fitted
    {
        Rectangle<int> at;        // in the area
        float scale = 1.0f;
        bool whole = true;
    };

    /*  THE ONE REPLACEABLE PART: where a plugin of this size stands in an area of that size. */
    static Fitted fitted (Rectangle<int> area, Point<int> size, bool resizable);

    void editorLeavingStage (int memberId);   // PluginEditors::onLeavingStage, which this component sets
    void componentMovedOrResized (Component&, bool wasMoved, bool wasResized) override;
    void componentVisibilityChanged (Component&) override;
    void timerCallback() override;

    void update();                              // brings what is in the window into line with what should be
    bool goLive (Member&);
    void leaveLive (bool takePicture);
    void fitEditor (Kept&);
    void placeHost();
    bool ensureHost();
    Rectangle<int> areaInWindow() const;
    void takePicture();
    void trimKept();
    void trimPictures();
    Kept* keptFor (int memberId);
    void forget (int memberId);
    void changed();
    void placeChanged();
    bool somethingOver() const;
    void giveKeyboardBack (bool onlyIfInside);
    bool keyFromPlugin (const KeyPress&);
    Component* windowContents() const;
    void watch (bool);

    Engine& engine;
    std::unique_ptr<Host> host;
    void* hostParent = nullptr;                 // the main window's view the host was put into
    Rectangle<int> hostAt;                      // where in that view it was last put
    std::vector<Kept> kept;
    std::map<int, Picture> pictures;

    int shownId = 0;
    bool atRest = false, live = false, whole = true, fitting = false, settling = false;
    bool updating = false, again = false, closing = false;
    Array<Component::SafePointer<Component>> watched;   // the parents listened to
    float shownScale = 1.0f;
    StringArray covers;
    const AudioProcessor* noEditorOf = nullptr; // this plugin gave no editor: not asked again
    double notBefore = 0.0;                     // the plugin's view is not put in before this (what we paint is seen first; a changing size has settled)
    int ticks = 0;

    // what the screen was last told: onChange only when one of these is different
    struct Told
    {
        State state = State::nobody;
        bool live = false, whole = true;
        float scale = 1.0f;
        Rectangle<int> bounds;
        bool operator== (const Told& o) const   { return state == o.state && live == o.live && whole == o.whole && approximatelyEqual (scale, o.scale) && bounds == o.bounds; }
    } told;

    // for the tests: what the last steps cost, and the keys that came up from a plugin
    double lastMakeMs = 0.0, lastShowMs = 0.0, lastPictureMs = 0.0;
    int made = 0, letGo = 0, netCovers = 0;
    StringArray keysHandedOn, keysDropped, pictureLog;
    String lastPicture;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginScreen)
};

std::unique_ptr<PluginPlace> makePluginScreen (Engine&);

// PluginScreen.mm: what only Cocoa can say or do
bool pluginScreenHasKeyboard (void* hostView);      // the window's first responder is that view or inside it
/** True only inside the call that hands a plain key from a plugin on to the main window (PluginScreen::keyFromPlugin).
    The main window's keyPressed takes nothing while a plugin's view has the keyboard, except then. */
bool pluginScreenHandingOn();
/** Whether a plugin's view in any PluginScreen (the Stage's, the Studio's) has the keyboard. For the main window's
    keyPressed, which then takes nothing but the key handed on (pluginScreenHandingOn). */
bool pluginScreenAnyHasKeyboard();
void pluginScreenKeyboardTo (void* windowView);     // that view becomes the window's first responder; the window's place among windows is left alone

juce::String pluginScreenTestViews (void* hostView);
bool pluginScreenDisplayAsleep();
juce::Image pluginScreenPicture (void* nsView, int x, int y, int w, int h);   // that part of the view as it is drawn now (points from its top left), at the screen's pixels

// (for a test copy: what a person does with the keyboard, through the app's own event queue)
void pluginScreenTestActivate (void* windowView);
bool pluginScreenTestKeyboardInto (void* hostView, float xFraction, float yFraction);
void pluginScreenTestKey (void* windowView, int keyCode, const juce::String& characters, bool command);
juce::String pluginScreenTestResponder (void* windowView, void* hostView);
