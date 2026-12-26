#include "StudioBrowser.h"

namespace studio
{
namespace
{
constexpr int tabsHeight = 26, searchHeight = 26;

String lengthText (int64 samples, double rate)
{
    const auto seconds = rate > 0.0 ? (int) std::llround ((double) samples / rate) : 0;
    return String (seconds / 60) + ":" + String (seconds % 60).paddedLeft ('0', 2);
}

bool builtIn (const PluginDescription& d)   { return d.pluginFormatName == "AudioUnit" && d.manufacturerName == "Apple"; }
String shownName (const PluginDescription& d)   { return builtIn (d) && d.name.startsWith ("AU") ? d.name.substring (2) : d.name; }

/** The Common group: four of macOS's own effects under plain names, each with one line of what it does. The first of
    a row's plugin names that is installed is the one. */
struct Common { const char* name; const char* line; std::initializer_list<const char*> plugins; };
const Common commons[] = {
    { "Reverb",     "Makes it sound like a bigger room",   { "AUReverb2", "AUMatrixReverb" } },
    { "Delay",      "Repeats what is played, as an echo",  { "AUDelay" } },
    { "EQ",         "Makes it brighter, darker or fuller", { "AUNBandEQ" } },
    { "Compressor", "Evens out the loud and quiet parts",  { "AUDynamicsProcessor" } },
};

String formatWords (const PluginDescription& d)
{
    const auto kind = d.pluginFormatName == "AudioUnit" ? String ("Audio Unit (AU)") : d.pluginFormatName;
    return d.name + String::fromUTF8 (" \xc2\xb7 ") + kind + (builtIn (d) ? String (", built into macOS")
                                                                         : d.manufacturerName.isNotEmpty() ? ", by " + d.manufacturerName : String());
}
}

//==============================================================================
/** The rows, drawn in one component: headers, then names with a second line or a word at the right. */
class StudioBrowser::List final : public Component
{
public:
    explicit List (StudioBrowser& b)  : browser (b)   { setWantsKeyboardFocus (false); }

    int rowAt (int y) const
    {
        auto top = 0;

        for (int i = 0; i < (int) browser.rows.size(); ++i)
        {
            const auto h = browser.rows[(size_t) i].height;

            if (y >= top && y < top + h)
                return i;

            top += h;
        }

        return -1;
    }

    Rectangle<int> rowRect (int index) const
    {
        auto top = 0;

        for (int i = 0; i < index && i < (int) browser.rows.size(); ++i)
            top += browser.rows[(size_t) i].height;

        return { 0, top, getWidth(), index >= 0 && index < (int) browser.rows.size() ? browser.rows[(size_t) index].height : 0 };
    }

    int totalHeight() const
    {
        auto h = 0;

        for (const auto& r : browser.rows)
            h += r.height;

        return h;
    }

    void paint (Graphics& g) override
    {
        const auto clip = g.getClipBounds();

        for (int i = 0; i < (int) browser.rows.size(); ++i)
        {
            const auto r = rowRect (i);

            if (! r.intersects (clip))
                continue;

            const auto& row = browser.rows[(size_t) i];

            if (row.header)
            {
                pt::drawLabel (g, row.text, r.reduced (10, 0).withTrimmedTop (6), pt::text3, Justification::centredLeft,
                               pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));   // (the Stage's labels)
                continue;
            }

            if (i == browser.selected)
            {
                g.setColour (pt::bg4);
                g.fillRect (r);
                look::stage4::drawSelectionLine (g, r);
            }
            else if (i == over)
            {
                g.setColour (pt::bg3);
                g.fillRect (r);
            }

            auto inside = r.reduced (10, 0);
            const auto sideFont = ui::font (11.0f);

            if (row.side.isNotEmpty())
            {
                g.setColour (pt::text3);
                g.setFont (sideFont);
                g.drawText (row.side, inside.removeFromRight (GlyphArrangement::getStringWidthInt (sideFont, row.side) + 2), Justification::centredRight, false);
                inside.removeFromRight (6);
            }

            g.setColour (pt::text1);
            g.setFont (ui::font (13.0f));

            if (row.sub.isEmpty())
            {
                g.drawText (row.text, inside, Justification::centredLeft, true);
            }
            else
            {
                g.drawText (row.text, inside.withHeight (r.getHeight() / 2 + 2).withTrimmedTop (2), Justification::centredLeft, true);
                g.setColour (pt::text3);
                g.setFont (sideFont);
                g.drawText (row.sub, inside.withTrimmedTop (r.getHeight() / 2), Justification::centredLeft, true);
            }
        }
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto now = rowAt (e.y);

        if (std::exchange (over, now) != now)
            repaint();

        if (now >= 0 && ! browser.rows[(size_t) now].header)
        {
            const auto& row = browser.rows[(size_t) now];
            ui::setHelp (*this, row.text, browser.tab == Tab::effects
                         ? row.format + String::fromUTF8 (". Drag onto a track to add it after its other effects \xc2\xb7 Return or double-click: add it to the chosen track")
                         : "Drag onto a lane to place this recording there");
        }
    }

    void mouseExit (const MouseEvent&) override   { over = -1; repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        pressed = rowAt (e.y);
        dragged = false;

        if (pressed >= 0 && ! browser.rows[(size_t) pressed].header)
        {
            browser.selected = pressed;
            browser.grabKeyboardFocus();
            repaint();
        }
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (! dragged && pressed >= 0 && e.getDistanceFromDragStart() > 4 && ! browser.rows[(size_t) pressed].header)
        {
            dragged = true;
            browser.startDrag (pressed);
        }
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (const auto i = rowAt (e.y); i >= 0 && browser.tab == Tab::effects && ! browser.rows[(size_t) i].header)
        {
            browser.selected = i;
            browser.addChosen();
        }
    }

private:
    StudioBrowser& browser;
    int over = -1, pressed = -1;
    bool dragged = false;
};

//==============================================================================
StudioBrowser::StudioBrowser (Arrange& arrange)  : a (arrange)
{
    setWantsKeyboardFocus (true);

    for (auto* b : { &effectsTab, &filesTab })
    {
        addAndMakeVisible (b);
        b->label = b->getName();
        b->quiet = true;
    }

    effectsTab.onClick = [this] { showTab (Tab::effects); };
    filesTab.onClick = [this] { showTab (Tab::files); };

    addAndMakeVisible (search);
    search.getProperties().set ("alwaysShown", true);   // (the Studio's keys still work while it is not being typed in)
    search.setTextToShowWhenEmpty ("Search effects", pt::text3);
    search.setFont (ui::font (13.0f));
    search.setIndents (8, 5);
    search.onTextChange = [this] { selected = -1; rebuildRows(); };
    search.onReturnKey = [this] { addChosen(); };
    search.onEscapeKey = [this] { search.clear(); rebuildRows(); };

    list = std::make_unique<List> (*this);
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (list.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (look::scrollBarSize);
    showTab (Tab::effects);
}

StudioBrowser::~StudioBrowser() = default;

void StudioBrowser::showTab (Tab t)
{
    tab = t;
    effectsTab.setToggleState (t == Tab::effects, dontSendNotification);
    filesTab.setToggleState (t == Tab::files, dontSendNotification);
    search.setVisible (t == Tab::effects);
    selected = -1;

    if (t == Tab::files && filesStale && isShowing())
        loadFiles();

    if (t == Tab::effects)
        choices = a.daw.effectChoices();

    rebuildRows();
    resized();
}

void StudioBrowser::loadFiles()
{
    files = a.songFiles();
    filesStale = false;
    shownSong = a.project.tree;
    ++fileReads;
}

void StudioBrowser::visibilityChanged()
{
    // the browser opens: the files are read now (and only now, after a take, or for another song)
    if (isVisible())
    {
        wasRecording = a.daw.isRecording();   // (a take that ended while it was hidden is read below)
        choices = a.daw.effectChoices();

        if (tab == Tab::files)
            loadFiles();
        else
            filesStale = true;

        rebuildRows();
    }
}

void StudioBrowser::refresh()
{
    // another song: its files are another folder's
    if (a.project.tree != shownSong)
    {
        filesStale = true;

        if (tab == Tab::files && isShowing())
            loadFiles();

        rebuildRows();
    }
}

void StudioBrowser::tick()
{
    // a take that has ended has written new files
    const auto recording = a.daw.isRecording();

    if (std::exchange (wasRecording, recording) && ! recording)
    {
        filesStale = true;

        if (tab == Tab::files && isShowing())
        {
            loadFiles();
            rebuildRows();
        }
    }
}

//==============================================================================
void StudioBrowser::rebuildRows()
{
    rows.clear();

    if (tab == Tab::effects)
    {
        const auto words = StringArray::fromTokens (search.getText().trim(), " ", "");
        const auto matches = [&words] (const PluginDescription& d)
        {
            for (const auto& w : words)
                if (w.isNotEmpty() && ! (d.name.containsIgnoreCase (w) || d.manufacturerName.containsIgnoreCase (w)))
                    return false;

            return true;
        };

        // Common first (four plain names), then "Built into macOS", then each maker in turn
        {
            auto first = true;

            for (const auto& c : commons)
            {
                auto found = -1;

                for (const auto* plugin : c.plugins)
                    for (int i = 0; i < choices.size() && found < 0; ++i)
                        if (builtIn (choices.getReference (i)) && choices.getReference (i).name == plugin)
                            found = i;

                auto wanted = true;

                for (const auto& w : words)
                    if (w.isNotEmpty() && ! (String (c.name).containsIgnoreCase (w) || String (c.line).containsIgnoreCase (w)
                                             || (found >= 0 && matches (choices.getReference (found)))))
                        wanted = false;

                if (found < 0 || ! wanted)
                    continue;

                if (std::exchange (first, false))
                    rows.push_back ({ true, "Common", {}, {}, {}, {}, -1, 26 });

                const auto& d = choices.getReference (found);
                Row r;
                r.text = c.name;
                r.sub = c.line;
                r.drag = "effect:" + d.createIdentifierString();
                r.format = formatWords (d);
                r.choice = found;
                r.height = 36;
                rows.push_back (r);
            }
        }

        std::map<String, std::vector<int>> byMaker;
        std::vector<int> apple;

        for (int i = 0; i < choices.size(); ++i)
            if (const auto& d = choices.getReference (i); matches (d))
                (builtIn (d) ? apple : byMaker[d.manufacturerName.isNotEmpty() ? d.manufacturerName : String ("Other")]).push_back (i);

        const auto addGroup = [this] (const String& title, std::vector<int> list_)
        {
            if (list_.empty())
                return;

            std::sort (list_.begin(), list_.end(), [this] (int x, int y) { return shownName (choices.getReference (x)).compareNatural (shownName (choices.getReference (y))) < 0; });
            rows.push_back ({ true, title, {}, {}, {}, {}, -1, 26 });

            for (const auto i : list_)
            {
                const auto& d = choices.getReference (i);
                Row r;
                r.text = shownName (d);
                r.format = formatWords (d);   // (AU or VST3 in the hover help, not on the row)
                r.drag = "effect:" + d.createIdentifierString();
                r.choice = i;
                rows.push_back (r);
            }
        };

        addGroup ("Built into macOS", apple);

        for (auto& [maker, list_] : byMaker)
            addGroup (maker, list_);

        if (choices.isEmpty())
            rows.push_back ({ true, "No effect plugins are installed", {}, {}, {}, {}, -1, 30 });
        else if (rows.empty())
            rows.push_back ({ true, "No effect matches \"" + search.getText().trim() + "\"", {}, {}, {}, {}, -1, 30 });
    }
    else
    {
        // by take, in the order the song's folder gives them
        std::vector<String> order;
        std::map<String, std::vector<const Arrange::SongFile*>> byTake;

        for (const auto& f : files)
        {
            // a band take by its name; a track's own take is on that track; a file no clip uses stands apart
            const auto take = f.take.isNotEmpty() ? f.take : f.track.isNotEmpty() ? String ("On tracks") : String ("Not used");

            if (byTake.find (take) == byTake.end())
                order.push_back (take);

            byTake[take].push_back (&f);
        }

        for (const auto& take : order)
        {
            rows.push_back ({ true, take, {}, {}, {}, {}, -1, 26 });

            for (const auto* f : byTake[take])
            {
                Row r;
                r.text = File::createFileWithoutCheckingPath ("/" + f->name).getFileNameWithoutExtension();
                r.sub = f->track.isNotEmpty() ? "on " + f->track : String();
                r.side = lengthText (f->length, a.rate());
                r.drag = "songfile:" + f->name;
                r.height = r.sub.isNotEmpty() ? 36 : 24;
                rows.push_back (r);
            }
        }

        if (rows.empty())
            rows.push_back ({ true, filesStale ? String() : String ("Nothing recorded in this song yet"), {}, {}, {}, {}, -1, 30 });
    }

    if (selected >= (int) rows.size())
        selected = -1;

    if (list != nullptr)
    {
        list->setSize (jmax (1, viewport.getMaximumVisibleWidth()), jmax (1, list->totalHeight()));
        list->repaint();
    }
}

void StudioBrowser::addChosen()
{
    if (tab != Tab::effects)
        return;

    if (selected < 0)   // (Return in the search field: the first that matches)
        for (int i = 0; i < (int) rows.size() && selected < 0; ++i)
            if (! rows[(size_t) i].header)
                selected = i;

    if (selected < 0 || rows[(size_t) selected].choice < 0)
        return;

    const auto track = a.project.trackWithId (a.selectedTrack);

    if (! track.isValid() || textIn (track, ids::kind) != "audio")
        return a.say ("Choose an audio track first: click its header, then press Return again");

    const auto& choice = choices.getReference (rows[(size_t) selected].choice);

    if (! a.daw.addEffect (a.selectedTrack, choice))
        return a.say ("Effects can't be changed while recording or exporting");

    if (const auto all = a.project.effectsOf (track); a.showEffectInPanel != nullptr && ! all.isEmpty())
        a.showEffectInPanel (a.selectedTrack, (int) numberIn (all.getLast(), ids::id));   // (the new one opens in the panel)

    a.say ("Added " + rows[(size_t) selected].text + " to " + textIn (track, ids::name));   // (after the Effects tab opens, which clears the line)

    list->repaint();
}

String StudioBrowser::dragDescription() const
{
    return selected >= 0 && selected < (int) rows.size() ? rows[(size_t) selected].drag : String();
}

void StudioBrowser::startDrag (int row)
{
    auto* container = DragAndDropContainer::findParentDragContainerFor (this);

    if (container == nullptr || row < 0 || row >= (int) rows.size() || rows[(size_t) row].drag.isEmpty())
        return;

    // the picture: the row's name on a small plate
    const auto& r = rows[(size_t) row];
    const auto font = ui::font (13.0f);
    const auto width = jmin (260, GlyphArrangement::getStringWidthInt (font, r.text) + 20);
    Image picture (Image::ARGB, width, 24, true);
    {
        Graphics g (picture);
        g.setColour (pt::bg4.withAlpha (0.92f));
        g.fillRoundedRectangle (picture.getBounds().toFloat(), 4.0f);
        g.setColour (pt::text1);
        g.setFont (font);
        g.drawText (r.text, picture.getBounds().reduced (10, 0), Justification::centredLeft, true);
    }

    if (onDragStarting != nullptr)
        onDragStarting();   // hide first: a plugin's own view would lie over the picture

    container->startDragging (r.drag, this, ScaledImage (picture), false);
}

bool StudioBrowser::keyPressed (const KeyPress& key)
{
    if (key == KeyPress::returnKey)
    {
        addChosen();
        return true;
    }

    if (key == KeyPress::upKey || key == KeyPress::downKey)
    {
        const auto step = key == KeyPress::upKey ? -1 : 1;

        for (auto i = selected + step; i >= 0 && i < (int) rows.size(); i += step)
            if (! rows[(size_t) i].header)
            {
                selected = i;
                viewport.setViewPosition (0, jlimit (0, jmax (0, list->getHeight() - viewport.getHeight()),
                                                     list->rowRect (i).getY() - viewport.getHeight() / 2));
                list->repaint();
                break;
            }

        return true;
    }

    return false;
}

//==============================================================================
void StudioBrowser::paint (Graphics& g)
{
    g.fillAll (pt::bg3);
    g.setColour (pt::bg0);
    g.fillRect (0, tabsHeight - 1, getWidth(), 1);
}

void StudioBrowser::resized()
{
    auto area = getLocalBounds();
    auto tabs = area.removeFromTop (tabsHeight).reduced (6, 3);
    effectsTab.setBounds (tabs.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::strong(), "Effects") + 20));
    tabs.removeFromLeft (4);
    filesTab.setBounds (tabs.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::strong(), "Song files") + 20));

    if (tab == Tab::effects)
        search.setBounds (area.removeFromTop (searchHeight + 8).reduced (8, 4));

    viewport.setBounds (area);
    rebuildRows();
}

//==============================================================================
void StudioBrowser::describe (DynamicObject& into) const
{
    into.setProperty ("visible", isVisible());
    into.setProperty ("tab", tab == Tab::effects ? "effects" : "files");
    into.setProperty ("search", search.getText());
    into.setProperty ("fileReads", fileReads);
    into.setProperty ("selected", selected);
    into.setProperty ("drag", dragDescription());
    Array<var> all;

    for (int i = 0; i < (int) rows.size(); ++i)
    {
        const auto& r = rows[(size_t) i];
        auto* o = new DynamicObject();
        const auto at = getLocalArea (list.get(), list->rowRect (i)) + getPosition();
        o->setProperty ("header", r.header);
        o->setProperty ("text", r.text);
        o->setProperty ("sub", r.sub);
        o->setProperty ("side", r.side);
        o->setProperty ("format", r.format);
        o->setProperty ("drag", r.drag);
        o->setProperty ("rect", Array<var> { at.getX(), at.getY(), at.getWidth(), at.getHeight() });   // (in the view)
        all.add (var (o));
    }

    into.setProperty ("rows", all);
}

void StudioBrowser::test (const StringArray& words, String& errors)
{
    const auto verb = words[0];

    if (verb == "tab")              showTab (words[1] == "files" ? Tab::files : Tab::effects);
    else if (verb == "search")      search.setText (words.joinIntoString (" ", 1), true);
    else if (verb == "select")      { selected = jlimit (-1, (int) rows.size() - 1, words[1].getIntValue()); list->repaint(); }
    else if (verb == "return")      keyPressed (KeyPress (KeyPress::returnKey));
    else                            errors << "browser: unknown " << verb << "\n";
}
}
