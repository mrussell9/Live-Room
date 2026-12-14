#pragma once

#include "ChannelStrip.h"

//==============================================================================
/** An inspector's list of sections and rows: one ChannelStrip laid out as a panel, in a viewport, with what a
    click on each row does and what a new value from it does kept beside it. Shared by the Mixer's inspector
    and the Stage's (docs/stage3-plan.md, section 3).

    Fill it the same way every time: begin(), then addSection / addRow for everything shown, then finish().
    The strip is laid out again only when the rows themselves change (which rows, of which kinds); a value
    changing is a repaint, so a drag on a row is never cut short by a refill.
*/
class InspectorList final : public Component
{
public:
    using Row = ChannelStrip::Row;
    using Click = std::function<void (bool doubleClick, Rectangle<int> screenArea)>;
    using Value = std::function<void (float)>;

    InspectorList();

    void begin();
    void addSection (const String& title, const String& help = {});
    void addRow (Row, Click click = {}, Value value = {});
    bool finish (const String& key = {});   // true if it was laid out again (its height may have changed)

    void resized() override;
    int contentHeight() const              { return strip.sectionsHeight(); }

    /** A click on the row with this label in the section with that title, as the mouse would, scrolled into view
        first (so a menu opens beside it). False if there is no such row. */
    bool clickRow (const String& sectionTitle, const String& rowLabel);

    /** For a test: a click on a row of the section with that title, or (with a value) a value set as a drag would. */
    bool testRow (const String& sectionTitle, int row, std::optional<float> value);

    // (rows that build themselves the same way everywhere)
    static Row text (const String& label, const String& text, const String& helpName, const String& help, Colour colour = {});
    static Row level (const String& label, float db, const String& helpName, const String& help);
    static Row slot (const String& label, const String& text, bool menu, const String& helpName, const String& help);

    ChannelStrip strip;                    // (its name, sub-name and identity are the owner's to set)

private:
    Viewport port;
    std::vector<ChannelStrip::Section> pending;
    std::vector<std::vector<Click>> clicks, pendingClicks;
    std::vector<std::vector<Value>> values, pendingValues;
    String shape;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (InspectorList)
};
