#pragma once

#include "FirstRun.h"
#include "StageControls.h"

//==============================================================================
/** THE SETUP GUIDE'S CAPTION (Design/11-first-run.md Revision B, B2 and B3; mock-up Design/mockups/first-run-b.html): a
    small light panel with an arrow, beside the control a step names, with the white ring on that control. It is the only
    light panel in the app. It shows words and the answers only the person can give; it sets nothing (its buttons only say
    what was pressed: onPress). It never takes keyboard focus: the rail (FirstRunGuide) is the guide's keyboard home.

    One component with two homes (B7, the architect, 2026-12-24): a child of the main window, painted like everything
    else; or, while a plugin is showing live in the Stage (a native view nothing of ours can be painted over), a desktop
    window of its own associated with the main window, which ignores key presses. The window that owns it places it
    (place() works out where) and moves it between homes. Audio settings and Room and phones each have one of their own,
    inside themselves. Its shadow is painted here, in the margin round the panel. Message thread only. */
class GuideCaption final : public pt::Tipped,
                           private Timer
{
public:
    GuideCaption();
    ~GuideCaption() override;

    struct Light { String name; bool on = false, red = false; };
    struct Cause { String strong, rest; bool seen = false, keys = false; };

    /** What it says, top to bottom (B2): the label, the title, the line, Hear yourself's three lights, the causes of Not
        yet, the grey note, the trail of a step on another screen, the buttons (with Show me as a text link on a hop). */
    struct Content
    {
        String label, tick;                  // "SETTING UP · STEP 3 · MIKE · PLUG IN" and, for 1.2 s after a tick, "✓ coming in"
        String title, line, note;
        bool blocked = false;                // a 4 pt amber left edge
        int width = 320;
        std::vector<Light> lights;
        std::vector<Cause> causes;
        StringArray trail;                   // "Mike's tab", "Input", "The socket"
        int trailAt = -1;                    // where the caption is on it now (drawn bold)
        std::vector<firstrun::Button> buttons;
        bool showMe = false;                 // the Show me link (on a hop of a trail only)
        bool backToList = false;             // "‹ Back to the list" (a Not yet cause's Show me moved it here)
        String hideHelp;                     // the ×'s hover help
        bool closable = true;

        String layoutKey() const;            // everything that changes its size or its parts
        bool empty() const                   { return title.isEmpty(); }
    };

    void setContent (const Content&);        // laid out again only if what is said changed; the lights repaint
    const Content& content() const           { return words; }

    enum class Side { below, above, right, left, none };
    static String sideWord (Side);

    /** Where it goes (B3): the first side of `sides` ("below,right") on which the whole panel lies inside `window` with
        8 pt to spare, its arrow can stay on the ring (16 pt from its corners), and it covers neither the ring nor any
        keep-clear area. Near an edge it slides along its side. If no side passes, the first is used, pulled inside the
        window (fitted = false). `ring` is the ring's own box (the control, 6 pt out). */
    struct Placement { Rectangle<int> panel; Side side = Side::none; int arrowAt = 0; bool fitted = true; };
    static Placement place (Rectangle<int> ring, const StringArray& sides, const Array<Rectangle<int>>& keepClear, Rectangle<int> window, Point<int> panelSize);

    /** The panel's size for the words given (the component is that and the shadow's margin round it). */
    Point<int> panelSize() const             { return { words.width, panelHeight }; }
    static constexpr int margin = 24;        // room for the shadow and the arrow, all round the panel

    /** Its placement in its parent's (or the screen's) coordinates, as place() gave it; no arrow (side none): the 0.6 s
        in the middle of the page at the first launch with no interface (B6). */
    void setPlacement (const Placement&, Point<int> origin = {});
    const Placement& placement() const       { return placed; }
    Rectangle<int> panelInParent() const     { return placed.panel; }

    /** Fades in over 180 ms (B2: when it appears or moves). */
    void fadeIn();

    std::function<void (firstrun::Action, int cause)> onPress;
    bool pointerIsOver() const;              // the pointer rests on it (the guide waits before moving on)

    var describe() const;                    // (do guide dump) the words and the parts' rectangles

    void paint (Graphics&) override;
    void resized() override;
    bool hitTest (int x, int y) override;
    void mouseMove (const MouseEvent&) override;
    void mouseExit (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;

    // the light panel's colours (B2: #ececec with #161616 text)
    static inline const Colour paper { 0xffececec }, ink { 0xff161616 };

private:
    void timerCallback() override;
    void layOut();
    Rectangle<int> panelLocal() const;

    struct Hit { Rectangle<int> area; firstrun::Action action = firstrun::Action::none; int cause = -1; String name, help; };
    std::vector<Hit> hits;
    const Hit* hitAt (Point<int>) const;

    Content words;
    String shownKey;
    Placement placed;
    int panelHeight = 80;
    double fadeStart = 0.0;

    // where each part is drawn, from the panel's top left
    Rectangle<int> labelArea, titleArea, lineArea, lightsArea, causesArea, noteArea, trailArea, buttonsArea, closeArea;
    std::vector<Rectangle<int>> buttonAreas, causeAreas, causeLinks;
    Rectangle<int> showMeArea, backArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GuideCaption)
};
