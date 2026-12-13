#pragma once

#include "StudioMixer.h"
#include "PianoRoll.h"
#include "EffectsPanel.h"

namespace studio
{
/** The lower zone under the timeline: a 5 px divider, a 22 px tab bar (Song mixer X, Editor E, Effects D) and
    one occupant at a time. Design/05-studio.md section 11 and Design/06-studio-lower.md section 1; step V1 of
    docs/stage4-plan.md.

    It owns the three occupants as they are (the song's mixer, the piano roll, the effects panel) and shows one of
    them. It keeps the zone's state: which tab is showing (or none: closed, the bar alone), whether it is maximised,
    and a height for each tab. What showing a tab does beyond that (which clip the editor opens, which track the
    effects panel follows, telling the plugin's place it is open) is the Studio view's: it is told through onTab.

    HEIGHTS (06 section 1). A tab's height is the whole zone's, divider and bar included. Until it is dragged it is the
    larger of 258 px and 40 % of the window. The Effects tab, until its divider is dragged, stands as high as its
    panel asks (EffectsPanel::heightIn: what the plugin needs, Bigger), so a plugin is not cut short. Maximised, the
    zone takes the whole Studio column under the toolbar.

    THE PLUGIN'S VIEW (docs/architecture.md section 6). The effects panel's place lies over everything drawn in its
    rectangle. While the Effects tab is not the one showing, or the zone is closed, the panel is hidden and the Studio
    view tells it it is closed (EffectsPanel::setOpen), so its place is taken off. The panel has no grip of its own
    (EffectsPanel::grip is 0 since step V9): the zone's divider is the one to drag.
*/
class LowerZone final : public Component
{
public:
    explicit LowerZone (Arrange&);
    ~LowerZone() override;

    enum class Tab { none, mixer, editor, effects };

    MixerPane mixer;
    PianoRoll pianoRoll;
    EffectsPanel effects;

    Tab showing() const                  { return tab; }
    Tab lastShown() const                { return last; }
    bool isOpen() const                  { return tab != Tab::none; }
    bool maximised() const               { return isOpen() && max; }
    bool offers (Tab) const;             // Effects only where the panel can show a plugin

    /** Shows that tab's occupant (none: closes the zone). Only the zone's own state: see onTab. */
    void setShowing (Tab);
    void setMaximised (bool);

    /** The zone's height, divider and bar included: closed, open on its tab, or maximised (`whole`, the Studio's
        column under the toolbar). `mostForEffects`: the most the effects panel may take with the ruler and its track
        still in sight. */
    int heightIn (int windowHeight, int whole, int mostForEffects) const;
    int defaultHeight (int windowHeight) const;
    void resetHeight (Tab t)             { heights.erase (t); }
    bool heightKept (Tab t) const        { return heights.count (t) > 0; }

    /** Asks the Studio view to show a tab (none: close the zone; maximise: maximise it, or restore it). A click on
        a tab, the open button, the divider dragged up from closed or down below the smallest height. */
    std::function<void (Tab, bool maximise)> onShow;
    std::function<void()> onLayout;      // its height changed: the view lays itself out again
    std::function<void()> onChanged;     // something to keep in studio-view.xml

    /** The keyboard: the zone was clicked in (its bar shows the focus line) until something else is. */
    bool active() const                  { return focused; }
    void setActive (bool);

    // kept between runs (StudioView reads and writes studio-view.xml)
    void writeTo (XmlElement&) const;
    void readFrom (const XmlElement&);   // the heights and the last tab; not which tab is showing:
    static String savedTab (const XmlElement&);   // that the view opens itself ("mixer", "editor", "effects", "closed")

    void refresh();                      // after the song, the tracks or the selection changed
    void tick();                         // once per screen refresh, for anything that moves
    void describe (DynamicObject&) const;   // what it shows, for a test copy's driver

    void paint (Graphics&) override;
    void resized() override;
    void mouseDown (const MouseEvent&) override;
    void mouseDrag (const MouseEvent&) override;
    void mouseUp (const MouseEvent&) override;
    void mouseDoubleClick (const MouseEvent&) override;
    void mouseMove (const MouseEvent&) override;

    static constexpr int divider = look::stage4::zoneDivider, barHeight = look::stage4::zoneTabBar, smallest = look::stage4::zoneMin;
    static constexpr float share = look::stage4::zoneShare;
    static String nameOf (Tab);
    static String keyOf (Tab);

private:
    class TabButton;
    class Bar;

    int windowHeight() const;
    void showOccupant();
    void layOutBar();

    struct Watch final : public MouseListener   // a click anywhere in an occupant gives the zone the keyboard
    {
        explicit Watch (LowerZone& z)  : zone (z) {}
        void mouseDown (const MouseEvent&) override   { zone.setActive (true); }
        LowerZone& zone;
    };

    Arrange& a;
    Tab tab = Tab::none, last = Tab::mixer;
    bool max = false, focused = false;
    std::map<Tab, int> heights;          // by tab: the height it was dragged to
    bool draggingDivider = false;
    int heightAtDown = 0, wholeAtDown = 0;
    bool closeOnUp = false;

    std::unique_ptr<Bar> barStrip;
    OwnedArray<TabButton> tabs;
    IconButton maxButton { "Maximise", {}, "Maximise: the zone takes the whole Studio, and back (Shift and its key)" },
               openButton { "Open", {}, "Open or close the lower zone" };
    Rectangle<int> barArea, contextArea, body;
    String hint;                         // what the empty Editor says
    Watch watch { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowerZone)
};
}
