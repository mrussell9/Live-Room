#include "StudioEmpty.h"

namespace studio
{
String memberLabel (Engine& engine, const Member& m)
{
    const auto* holder = m.ownerId != 0 ? engine.find (m.ownerId) : &m;
    return (holder != nullptr ? holder->name : m.name) + String::fromUTF8 ("  \xc2\xb7  ") + engine.instrumentName (m);
}

//==============================================================================
StudioEmpty::StudioEmpty (Arrange& arrange)  : a (arrange)
{
    addAndMakeVisible (emptyTrackButton);
    emptyTrackButton.label = "Add an empty track";
    emptyTrackButton.outlined = true;
    emptyTrackButton.chevron = true;
    emptyTrackButton.onClick = [this] { if (onAddEmptyTrack != nullptr) onAddEmptyTrack(); };
    refresh();
}

void StudioEmpty::refresh()
{
    String now;

    for (auto* m : a.engine.members)
        now << m->id << ":" << memberLabel (a.engine, *m) << ";";

    if (now == shown)
        return;

    shown = now;
    buttons.clear();

    for (auto* m : a.engine.members)
    {
        auto* b = buttons.add (new IconButton (memberLabel (a.engine, *m), icons::record(), "Arm " + m->name + " for recording"));
        b->label = b->getName();
        b->outlined = true;
        b->tint = ui::red.brighter (0.15f);
        b->iconSize = 12.0f;
        b->onClick = [this, id = m->id] { a.daw.armMember (id, true); };
        addAndMakeVisible (b);
    }

    resized();
    repaint();
}

void StudioEmpty::tick()
{
}

void StudioEmpty::describe (DynamicObject& into) const
{
    into.setProperty ("visible", isVisible());
    into.setProperty ("players", buttons.size());
}

void StudioEmpty::resized()
{
    // the players' buttons, in centred rows under the two lines of words
    const auto font = ui::strong();
    auto y = getHeight() / 2 - 14;
    const auto widest = jmin (getWidth() - 80, 760);
    Array<Array<IconButton*>> rows;
    rows.add ({});
    auto used = 0;

    for (auto* b : buttons)
    {
        const auto w = roundToInt (GlyphArrangement::getStringWidth (font, b->label)) + 46;

        if (used > 0 && used + w > widest)
        {
            rows.add ({});
            used = 0;
        }

        b->setSize (w, 30);
        rows.getReference (rows.size() - 1).add (b);
        used += w + 8;
    }

    for (auto& row : rows)
    {
        auto total = -8;

        for (auto* b : row)
            total += b->getWidth() + 8;

        auto x = (getWidth() - total) / 2;

        for (auto* b : row)
        {
            b->setTopLeftPosition (x, y);
            x += b->getWidth() + 8;
        }

        y += 38;
    }

    emptyTrackButton.setBounds ((getWidth() - 170) / 2, y + 12, 170, 28);
    wordsBottom = getHeight() / 2 - 30;
}

void StudioEmpty::paint (Graphics& g)
{
    g.fillAll (look::lanes);
    const auto nobody = buttons.isEmpty();
    g.setColour (ui::text);
    g.setFont (ui::font (20.0f, ui::Weight::bold));
    g.drawText ("Nothing recorded yet", 0, wordsBottom - 58, getWidth(), 28, Justification::centred);
    g.setColour (ui::dimText.brighter (0.35f));
    g.setFont (ui::font (13.0f));
    g.drawText (nobody ? "There is no one in the room. Add the band on the Stage tab, then come back here to record them."
                       : "Press Record take on the Stage to record everyone at once. Or arm one player here and press Record.",
                20, wordsBottom - 26, getWidth() - 40, 20, Justification::centred);
}
}
