#include "MainComponent.h"
#include "InspectorList.h"

InspectorList::InspectorList()
{
    strip.size = ChannelStrip::Size::panel;
    strip.hasFader = strip.hasMeter = false;
    port.setViewedComponent (&strip, false);
    port.setScrollBarsShown (true, false, false, false);
    port.setScrollBarThickness (8);
    addAndMakeVisible (port);

    strip.onRow = [this] (int section, int row, bool doubleClick)
    {
        if (isPositiveAndBelow (section, (int) clicks.size()) && isPositiveAndBelow (row, (int) clicks[(size_t) section].size()))
            if (auto f = clicks[(size_t) section][(size_t) row])
                f (doubleClick, strip.rowArea (section, row) + strip.getScreenPosition());
    };

    strip.onRowValue = [this] (int section, int row, float value)
    {
        if (isPositiveAndBelow (section, (int) values.size()) && isPositiveAndBelow (row, (int) values[(size_t) section].size()))
            if (auto f = values[(size_t) section][(size_t) row])
                f (value);
    };
}

void InspectorList::begin()
{
    pending.clear();
    pendingClicks.clear();
    pendingValues.clear();
}

void InspectorList::addSection (const String& title, const String& help)
{
    ChannelStrip::Section s;
    s.title = title;
    s.helpName = title;
    s.help = help;
    s.canClose = false;
    pending.push_back (s);
    pendingClicks.emplace_back();
    pendingValues.emplace_back();
}

void InspectorList::addRow (Row row, Click click, Value value)
{
    if (pending.empty())
        addSection ({});

    pending.back().rows.add (row);
    pendingClicks.back().push_back (std::move (click));
    pendingValues.back().push_back (std::move (value));
}

bool InspectorList::finish (const String& key)
{
    clicks = std::move (pendingClicks);
    values = std::move (pendingValues);
    pendingClicks.clear();
    pendingValues.clear();

    String now;
    now << key << "|";

    for (const auto& section : pending)
    {
        now << section.title << section.rows.size() << ":";

        for (const auto& row : section.rows)
            now << (int) row.kind << row.label << ",";
    }

    if (now != shape || pending.size() != strip.sections.size())
    {
        shape = now;
        strip.sections = std::move (pending);
        pending.clear();
        strip.contentChanged();
        resized();
        return true;
    }

    for (size_t i = 0; i < pending.size(); ++i)
        strip.sections[i].rows.swapWith (pending[i].rows);

    pending.clear();
    strip.repaint();
    return false;
}

void InspectorList::resized()
{
    port.setBounds (getLocalBounds());
    const auto needs = strip.sectionsHeight();
    strip.setSize (getWidth() - (needs > getHeight() ? port.getScrollBarThickness() : 0), jmax (getHeight(), needs));
}

bool InspectorList::clickRow (const String& sectionTitle, const String& rowLabel)
{
    for (int i = 0; i < (int) strip.sections.size(); ++i)
    {
        const auto& section = strip.sections[(size_t) i];

        if (section.title != sectionTitle)
            continue;

        for (int row = 0; row < section.rows.size(); ++row)
            if (section.rows.getReference (row).label == rowLabel)
            {
                const auto area = strip.rowArea (i, row);

                if (area.getBottom() > port.getViewPositionY() + port.getViewHeight() || area.getY() < port.getViewPositionY())
                    port.setViewPosition (0, jmax (0, area.getBottom() - port.getViewHeight() + 8));

                strip.onRow (i, row, false);
                return true;
            }
    }

    return false;
}

bool InspectorList::testRow (const String& sectionTitle, int row, std::optional<float> value)
{
    for (int i = 0; i < (int) strip.sections.size(); ++i)
        if (strip.sections[(size_t) i].title == sectionTitle && isPositiveAndBelow (row, strip.sections[(size_t) i].rows.size()))
        {
            if (value.has_value())
            {
                strip.sections[(size_t) i].rows.getReference (row).value = *value;
                strip.onRowValue (i, row, *value);
            }
            else
            {
                strip.onRow (i, row, false);
            }

            return true;
        }

    return false;
}

InspectorList::Row InspectorList::text (const String& label, const String& t, const String& helpName, const String& help, Colour colour)
{
    Row r;
    r.kind = Row::Kind::text;
    r.label = label;
    r.text = t;
    r.colour = colour;
    r.helpName = helpName;
    r.help = help;
    return r;
}

InspectorList::Row InspectorList::level (const String& label, float db, const String& helpName, const String& help)
{
    Row r;
    r.kind = Row::Kind::send;
    r.label = label;
    r.value = db;
    r.helpName = helpName;
    r.help = help;
    return r;
}

InspectorList::Row InspectorList::slot (const String& label, const String& t, bool menu, const String& helpName, const String& help)
{
    Row r;
    r.kind = Row::Kind::slot;
    r.menu = menu;
    r.label = label;
    r.text = t;
    r.helpName = helpName;
    r.help = help;
    return r;
}
