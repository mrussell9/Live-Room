#pragma once

#include "Engine.h"

/*  EMBED TRIAL. Not a feature: an experiment to answer whether a player's real plugin window can stand inside
    Live Room's own window, in the Stage's room area, under a thin header. Tests/plugin_embed.py
    measures it and prints what it finds.

    It exists only in a test copy started with LIVEROOM_EMBED_TRIAL=1 (and LIVEROOM_DATA_DIR, which every test
    copy has); without both, nothing here is made and the app is as it was. To take it out again: delete
    PluginEmbedTrial.h/.cpp/.mm, Tests/plugin_embed.py, and the lines marked "EMBED TRIAL" in MainComponent.h,
    MainComponent.cpp, Engine.h, Engine.cpp and CMakeLists.txt.

    Everything here runs on the message thread. Nothing is added to the audio thread.
*/
class PluginEmbedTrial final : public Component,
                               private ComponentListener,
                               private KeyListener,
                               private Timer
{
public:
    static bool wanted();

    /*  roomArea: the Stage's room, which the panel covers. window: the window's contents, whose keys are watched.
        selectedId: who is selected on the Stage (0: nobody); the panel follows it. select: selects there. */
    PluginEmbedTrial (Engine&, Component& roomArea, Component& window, std::function<int()> selectedId, std::function<void (int)> select);
    ~PluginEmbedTrial() override;

    void pluginGoing (int memberId);            // the engine is about to take this member's plugin away: its editor goes first
    String test (const StringArray& words);     // "embed <verb> ..." from the test driver (Tests/plugin_embed.py lists the verbs)

    void paint (Graphics&) override;
    void resized() override;
    void moved() override;
    void visibilityChanged() override;

    static constexpr int headerHeight = 36;

private:
    struct Held
    {
        int memberId = 0;
        Component::SafePointer<AudioProcessorEditor> editor;
        Rectangle<int> natural;                 // the size it had when it was made, before anything was asked of it
        bool resizable = false;
        double createMs = 0.0;
        int64 footprintBefore = 0;
    };

    struct Body final : public Component
    {
        void paint (Graphics&) override;
        Image picture;                          // what slides in when the plugin itself is shown only at the end
        Rectangle<int> pictureAt;
        String message;
    };

    void componentMovedOrResized (Component&, bool, bool) override;
    using Component::keyPressed;
    bool keyPressed (const KeyPress&, Component*) override;
    void timerCallback() override;

    void show (int memberId);
    void bring();
    void hideShown();
    Held* heldFor (int memberId);
    AudioProcessorEditor* make (Member&);
    void forget (int memberId, bool deleteIt);
    void fit();
    void place();
    void layoutBody();
    void setOwnView (bool);
    void setZoom (float);
    int pluginMemberFor (int selected) const;
    void* windowView() const;
    void* editorView (AudioProcessorEditor&) const;
    Rectangle<int> seenAt (AudioProcessorEditor&) const;   // where the plugin is seen, in the window (smaller than its editor when it is drawn smaller)
    var state();
    var probe();

    Engine& engine;
    Component& room;
    Component& window;
    std::function<int()> selected;
    std::function<void (int)> select;
    Body body;
    TextButton ownWindow { "Open in its own window" }, back { "Back to the room" };

    std::vector<Held> held;
    std::map<int, std::pair<Image, Rectangle<int>>> pictures;   // each plugin as it last looked and where it stood, for the slide
    int shownId = 0, followed = -1, ticks = 0;
    bool follow = true, keep = false, fitToArea = true, fitting = false, inOwnWindow = false, heldAt = false;
    bool ownView = false;                       // the area under the header is a view of its own inside the window (it clips the plugin)
    bool zoomToFit = false;                     // a plugin that cannot be resized is drawn smaller to fit (the plugin is not told)
    float zoom = 1.0f;
    bool zoomed = false;                        // the shown plugin's view has been given a frame of our own
    String zoomFound;                           // what the view looked like the last time it had to be put right
    int zoomFixes = 0;                          // how often the plugin's view had lost that and was put right again
    bool giveSizeBack = true;                   // a resized plugin is asked for its first size again before its editor closes
    int noEditorId = 0;                         // a plugin that had no window to give: not asked again
    enum class Slide { off, live, picture } slide = Slide::off;

    // the slide in progress, and what was measured of the last one
    bool sliding = false, pendingEditor = false;
    double slideStart = 0.0, lastStep = 0.0;
    Array<double> stepIntervals, stepCosts;

    // what the last show cost
    double shownAt = 0.0, createMs = 0.0, layoutMs = 0.0, freeMs = 0.0, pictureMs = 0.0;
    bool madeNew = false, waitingForPicture = false;
    StringArray keysSeen;                       // the keys that reached Live Room's window
    StringArray keysAtTop;                      // the keys that reached the window's frame with nothing of Live Room's focused

    /*  With a plugin's view holding the keyboard, nothing of Live Room's is focused, and a key the plugin had no use
        for arrives at the window's frame, which has no use for it either. `forward` hands such a key to the window's
        contents, as if it had been pressed with the Stage focused. */
    struct TopKeys final : public KeyListener
    {
        explicit TopKeys (PluginEmbedTrial& o) : owner (o) {}
        bool keyPressed (const KeyPress&, Component*) override;
        PluginEmbedTrial& owner;
    };

    TopKeys topKeys { *this };
    Component::SafePointer<Component> topLevel;
    bool forward = false, refocus = true;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PluginEmbedTrial)
};

// PluginEmbedTrial.mm: what only Cocoa can say or do
juce::String embedTrialResponder (void* windowView, void* pluginView);   // who has the keyboard in that window
juce::String embedTrialWindows();                                        // every window the app has open, as JSON
void embedTrialActivate (void* windowView);                              // the test copy in front, its window taking keys
void embedTrialKey (void* windowView, int keyCode, const juce::String& characters, bool command);   // a key as the app's own queue gets one
void embedTrialDrag (void* windowView, float x0, float y0, float x1, float y1, bool rightButton, int clicks = 1);  // press, move, let go (fractions of the view)
juce::Image embedTrialWindowPicture (int index);                         // one of the app's windows, by its place in embedTrialWindows
void* embedTrialWindowContent (int index);             // the contents view of that window of the app, by its place in embedTrialWindows
int embedTrialZoom (void* pluginView, int naturalWidth, int naturalHeight, float scale, juce::String* found = nullptr);   // the view draws that many points into a frame `scale` times as large; true if it had to be put right
bool embedTrialScreenAccess();                                           // whether macOS lets this process picture the screen (asks nothing)
