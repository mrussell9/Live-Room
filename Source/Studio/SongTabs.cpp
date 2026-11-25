#include "SongTabs.h"

namespace studio
{
String suggestSongName (Engine& engine)
{
    const auto taken = Project::namesIn (engine.studio().projectsFolder());

    // the setlist scene the band is on, if there isn't a song of that name already
    if (isPositiveAndBelow (engine.currentScene, engine.scenes.size()))
        if (const auto scene = engine.scenes[engine.currentScene]->name.trim(); scene.isNotEmpty() && ! taken.contains (scene, true))
            return scene;

    for (int n = taken.size() + 1;; ++n)
        if (! taken.contains ("Song " + String (n), true))
            return "Song " + String (n);
}

SongTabs::SongTabs (Engine& e)  : engine (e), daw (e.studio())
{
    setOpaque (true);
    setWantsKeyboardFocus (false);

    for (auto* b : { &addButton, &otherButton })
    {
        addAndMakeVisible (b);
        b->iconSize = 12.0f;
    }

    addButton.onClick = [this] { startNewSong(); };
    otherButton.onClick = [this] { showOtherSongs(); };
    refresh();
}

void SongTabs::refresh()
{
    const auto names = daw.songTabs();
    const auto nowBusy = daw.isRecording() || daw.isExporting();
    auto same = (int) tabs.size() == names.size() && current == daw.currentSong() && busy == nowBusy;

    for (int i = 0; same && i < names.size(); ++i)
        same = tabs[(size_t) i].name == names[i];

    if (same)
        return;

    tabs.clear();

    for (const auto& name : names)
        tabs.push_back ({ name, {}, {} });

    current = daw.currentSong();
    busy = nowBusy;
    addButton.setEnabled (! busy);
    otherButton.setEnabled (! busy);
    layOut();
    repaint();
}

void SongTabs::layOut()
{
    // each tab is as wide as its name needs, within limits; if they don't all fit they all give a little
    const auto font = ui::strong();
    auto wanted = 0;
    std::vector<int> widths;

    for (const auto& tab : tabs)
    {
        widths.push_back (jlimit (96, 230, roundToInt (GlyphArrangement::getStringWidth (font, tab.name.isNotEmpty() ? tab.name : String ("Untitled"))) + 58));
        wanted += widths.back();
    }

    const auto room = jmax (100, getWidth() - 16 - 70 - (box != nullptr && naming ? 190 : 0));
    const auto squeeze = wanted > room ? (double) room / (double) wanted : 1.0;
    auto x = 12;

    for (size_t i = 0; i < tabs.size(); ++i)
    {
        const auto w = jmax (60, roundToInt (widths[i] * squeeze));
        tabs[i].area = { x, 4, w, getHeight() - 4 };
        tabs[i].cross = { x + w - 24, 4 + (getHeight() - 4 - 18) / 2, 18, 18 };
        x += w + 2;
    }

    if (box != nullptr && naming)
    {
        boxArea = { x + 2, 6, 180, getHeight() - 10 };
        x += 190;
    }

    addButton.setBounds (x + 4, 6, 26, getHeight() - 10);
    otherButton.setBounds (x + 32, 6, 26, getHeight() - 10);

    if (box != nullptr)
    {
        if (! naming)
            for (const auto& tab : tabs)
                if (tab.name == current)
                    boxArea = tab.area.reduced (6, 3).withTrimmedRight (20);

        box->setBounds (boxArea);
    }
}

void SongTabs::resized()
{
    layOut();
}

void SongTabs::paint (Graphics& g)
{
    g.fillAll (ui::background.darker (0.25f));
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    for (size_t i = 0; i < tabs.size(); ++i)
    {
        const auto& tab = tabs[i];
        const auto open = tab.name == current;
        const auto over = (int) i == hover && ! busy;
        const auto area = tab.area.toFloat();

        if (open || over)
        {
            // the open song's tab runs into the bar beneath it; the others are only words until pointed at
            Path shape;
            shape.addRoundedRectangle (area.getX(), area.getY(), area.getWidth(), area.getHeight() + (open ? 1.0f : -3.0f), ui::corner, ui::corner, true, true, ! open, ! open);
            g.setColour (open ? ui::panel : Colours::white.withAlpha (0.05f));
            g.fillPath (shape);
        }

        if (open)
        {
            g.setColour (ui::accent);
            g.fillRoundedRectangle (area.getX() + 8.0f, area.getY(), area.getWidth() - 16.0f, 2.0f, 1.0f);

            // a light for whether it is saved (it saves itself)
            g.setColour (daw.project().folder() == File() ? ui::dimText.withAlpha (0.6f) : daw.project().isDirty() ? ui::accent : ui::green.withAlpha (0.85f));
            g.fillEllipse (area.getX() + 11.0f, area.getCentreY() - 3.0f, 6.0f, 6.0f);
        }

        if (! (box != nullptr && ! naming && open))
        {
            g.setColour ((open ? ui::text : ui::dimText.brighter (over ? 0.5f : 0.15f)).withMultipliedAlpha (busy && ! open ? 0.45f : 1.0f));
            g.setFont (open ? ui::font (12.5f, ui::Weight::bold) : ui::strong());
            g.drawText (tab.name.isNotEmpty() ? tab.name : String ("Untitled"), tab.area.withTrimmedLeft (open ? 24 : 14).withTrimmedRight (26), Justification::centredLeft, true);
        }

        // the cross puts the tab away (not the last one, and not while recording)
        if ((open || over) && tabs.size() > 1 && ! busy && box == nullptr)
        {
            const auto lit = over && hoverCross;

            if (lit)
            {
                g.setColour (Colours::white.withAlpha (0.1f));
                g.fillRoundedRectangle (tab.cross.toFloat(), 4.0f);
            }

            g.setColour (ui::text.withAlpha (lit ? 1.0f : 0.55f));
            icons::draw (g, icons::cross(), tab.cross.toFloat(), 11.0f);
        }
    }

    // where a dragged tab would land
    if (dragging && dropBefore >= 0)
    {
        const auto x = dropBefore < (int) tabs.size() ? tabs[(size_t) dropBefore].area.getX() - 1 : tabs.back().area.getRight() + 1;
        g.setColour (ui::accent);
        g.fillRect (x - 1, 6, 3, getHeight() - 10);
    }
}

int SongTabs::tabAt (Point<int> p) const
{
    for (size_t i = 0; i < tabs.size(); ++i)
        if (tabs[i].area.contains (p))
            return (int) i;

    return -1;
}

void SongTabs::mouseMove (const MouseEvent& e)
{
    const auto index = tabAt (e.getPosition());
    const auto onCross = index >= 0 && tabs[(size_t) index].cross.contains (e.getPosition());

    if (index != hover || onCross != hoverCross)
    {
        hover = index;
        hoverCross = onCross;
        repaint();
    }

    setTooltip (busy ? "Songs can't be switched while recording" : onCross ? "Put this tab away. The song is kept: open it again from the menu at the end"
                : index >= 0 ? "Click to switch to this song. Double-click to rename it, drag to move it" : String());
}

void SongTabs::mouseExit (const MouseEvent&)
{
    hover = -1;
    repaint();
}

void SongTabs::mouseDown (const MouseEvent& e)
{
    finish (! naming);   // (a click elsewhere: a rename that was typed is kept, a new song is not made)
    pressed = busy ? -1 : tabAt (e.getPosition());
    dragging = false;
    dropBefore = -1;

    if (pressed >= 0 && e.mods.isPopupMenu())
    {
        showTabMenu (std::exchange (pressed, -1));
        return;
    }

    hoverCross = pressed >= 0 && tabs[(size_t) pressed].cross.contains (e.getPosition()) && tabs.size() > 1;
}

void SongTabs::mouseDrag (const MouseEvent& e)
{
    if (pressed < 0 || hoverCross || (! dragging && std::abs (e.getDistanceFromDragStartX()) < 8))
        return;

    dragging = true;
    auto before = (int) tabs.size();

    for (size_t i = 0; i < tabs.size(); ++i)
        if (e.x < tabs[i].area.getCentreX())
        {
            before = (int) i;
            break;
        }

    if (before != dropBefore)
    {
        dropBefore = before;
        repaint();
    }
}

void SongTabs::mouseUp (const MouseEvent& e)
{
    const auto index = std::exchange (pressed, -1);

    if (index < 0 || index >= (int) tabs.size())
        return;

    const auto name = tabs[(size_t) index].name;

    if (std::exchange (dragging, false))
    {
        const auto before = std::exchange (dropBefore, -1);

        if (before >= 0 && before != index && before != index + 1)
            daw.moveSongTab (name, before > index ? before - 1 : before);
    }
    else if (hoverCross && tabs[(size_t) index].cross.contains (e.getPosition()))
    {
        daw.closeSongTab (name);

        if (say != nullptr)
            say (name + " is put away, not deleted: the menu at the end of the tabs opens it again");
    }
    else if (name != current)
    {
        if (! daw.switchSong (name) && say != nullptr)
            say ("Couldn't open " + name);
    }

    refresh();
    repaint();
}

void SongTabs::mouseDoubleClick (const MouseEvent& e)
{
    if (const auto index = tabAt (e.getPosition()); index >= 0 && ! busy && tabs[(size_t) index].name == current)
        startRename();
}

//==============================================================================
void SongTabs::startNewSong()
{
    if (busy)
        return;

    finish (false);
    naming = true;
    box = std::make_unique<TextEditor>();
    addAndMakeVisible (*box);
    box->setFont (ui::strong());
    box->setText (suggestSongName (engine), false);
    box->setTooltip ("The new song's name: Return makes it, Escape or a click elsewhere doesn't");
    layOut();
    box->selectAll();
    box->grabKeyboardFocus();
    box->onReturnKey = [this] { finish (true); };
    box->onEscapeKey = [this] { finish (false); };
    box->onFocusLost = [this] { finish (false); };   // (a song is only made on purpose: with Return)
    repaint();
}

void SongTabs::startRename()
{
    if (busy)
        return;

    finish (false);
    naming = false;
    box = std::make_unique<TextEditor>();
    addAndMakeVisible (*box);
    box->setFont (ui::strong());
    box->setText (current, false);
    layOut();
    box->selectAll();
    box->grabKeyboardFocus();
    box->onReturnKey = [this] { finish (true); };
    box->onEscapeKey = [this] { finish (false); };
    box->onFocusLost = [this] { finish (true); };
    repaint();
}

void SongTabs::finish (bool keep)
{
    if (box == nullptr)
        return;

    const auto field = std::move (box);   // (so that losing focus as it goes doesn't come back here)
    const auto name = field->getText().trim();

    if (keep && name.isNotEmpty())
    {
        if (naming)
        {
            if (! daw.newSong (name) && say != nullptr)
                say ("Couldn't start a new song called " + name);
        }
        else if (name != current)
        {
            if (! daw.renameSong (name) && say != nullptr)
                say ("Couldn't rename it: is there already a song called " + name + "?");
        }
    }

    refresh();
    layOut();
    repaint();

    if (wantFocus != nullptr)
        wantFocus();
}

void SongTabs::showTabMenu (int index)
{
    enum { renameIt = 1, closeIt, reveal };
    const auto name = tabs[(size_t) index].name;
    const auto isOpen = name == current;
    PopupMenu menu;
    menu.addSectionHeader (name);
    menu.addItem (renameIt, "Rename...", isOpen);
    menu.addItem (closeIt, "Put this tab away (the song is kept)", tabs.size() > 1);
    menu.addItem (reveal, "Show its files in Finder", isOpen && daw.project().folder() != File());

    menu.showMenuAsync (PopupMenu::Options(), [safe = SafePointer<SongTabs> (this), name] (int result)
    {
        if (safe == nullptr)
            return;

        if (result == renameIt)       safe->startRename();
        else if (result == closeIt)   safe->daw.closeSongTab (name);
        else if (result == reveal)    safe->daw.project().folder().revealToUser();

        safe->refresh();
    });
}

void SongTabs::showOtherSongs()
{
    // every song on disk that has no tab
    const auto open = daw.songTabs();
    StringArray others;

    for (const auto& name : Project::namesIn (daw.projectsFolder()))
        if (! open.contains (name))
            others.add (name);

    PopupMenu menu;
    menu.addSectionHeader ("Open a song again");

    for (int i = 0; i < others.size(); ++i)
        menu.addItem (i + 1, others[i]);

    if (others.isEmpty())
        menu.addItem (-1, "Every song has a tab", false);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (otherButton), [safe = SafePointer<SongTabs> (this), others] (int result)
    {
        if (safe != nullptr && result > 0 && ! safe->daw.switchSong (others[result - 1]) && safe->say != nullptr)
            safe->say ("Couldn't open " + others[result - 1]);
    });
}

var SongTabs::describe() const
{
    Array<var> list;

    for (const auto& tab : tabs)
    {
        auto* o = new DynamicObject();
        o->setProperty ("name", tab.name);
        o->setProperty ("x", tab.area.getX());
        o->setProperty ("w", tab.area.getWidth());
        o->setProperty ("open", tab.name == current);
        list.add (var (o));
    }

    auto* root = new DynamicObject();
    root->setProperty ("tabs", list);
    root->setProperty ("addX", addButton.getBounds().getCentreX());
    root->setProperty ("typing", box != nullptr);
    return var (root);
}
}
