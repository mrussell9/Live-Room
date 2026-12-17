#include "StageTabs.h"
#include "StageControls.h"
#include "MixerPanel.h"
#include "PlayerScreen.h"
#include "Presets.h"
#include "AmpPage.h"
#include "PluginParameters.h"
#include "Studio/Studio.h"

/*  THE STAGE AS PLAYER TABS (Design/10-player-tabs.md). Read StageTabs.h first. Every control here calls an engine setter
    the rest of the app already uses (Design/10 section 9); what the engine cannot back is not drawn. */

namespace
{
namespace words
{
const String notWhileRecording = "Not while recording: press Stop first.";
const String cantUndo = "This can't be undone.";
const String removePlayerText = "This can't be undone. Keep a copy first to add them back later.";
const String mainMix = "Main mix";
const String speakers = "Speakers";
const String mainLine = "What the room hears. Takes start at these levels.";
String headphones (const String& player)   { return player + "'s headphones"; }
String mixOf (const String& player)        { return player + "'s mix"; }
}

const String dot = String::fromUTF8 (" \xc2\xb7 ");

String bpmText (float bpm)   { return String (bpm, 1); }

void confirm (Component& near, const String& title, const String& message, const String& button, std::function<void()> then, std::function<void()> answered = {})
{
    AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon).withTitle (title).withMessage (message)
                                               .withButton (button, 1).withButton ("Cancel", 0).withAssociatedComponent (&near),
                            [then, answered] (int result)
                            {
                                if (answered != nullptr)               answered();
                                if (result == 1 && then != nullptr)    then();
                            });
}

/** The longer name of an instrument, for captions ("Electric guitar"): the player's own name for it, else by its kind. */
String longName (const Engine& engine, const Member& m)
{
    if (m.label.isNotEmpty())  return m.label;

    const auto usual = engine.instrumentName (m);

    if (m.source)                                   return usual;
    if (m.type == InstrumentType::guitar)           return usual.replace ("Electric", "Electric guitar").replace ("Acoustic", "Acoustic guitar");
    if (m.type == InstrumentType::drums)            return usual.replace ("Kit", "Drums");
    return usual;
}

Rectangle<float> iconBox (Rectangle<int> r, float size)   { return r.toFloat().withSizeKeepingCentre (size, size); }

/** A small dot. */
void drawDot (Graphics& g, Point<float> c, Colour colour, float size = 6.0f)
{
    g.setColour (colour);
    g.fillEllipse (Rectangle<float> (size, size).withCentre (c));
}

/** A caption over a group, with a line either side (the page row's "● ELECTRIC GUITAR"). */
void drawGroupCaption (Graphics& g, Rectangle<int> area, const String& text, Colour dotColour)
{
    const auto f = pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.10f);
    const auto words = text.toUpperCase();
    const auto w = pt::width (f, words) + (dotColour.isTransparent() ? 0 : 14);
    auto mid = area.withSizeKeepingCentre (jmin (w, area.getWidth()), area.getHeight());
    g.setColour (pt::line2);
    g.fillRect (area.getX(), area.getCentreY(), jmax (0, mid.getX() - 8 - area.getX()), 1);
    g.fillRect (mid.getRight() + 8, area.getCentreY(), jmax (0, area.getRight() - mid.getRight() - 8), 1);

    if (! dotColour.isTransparent())
    {
        drawDot (g, { (float) mid.getX() + 3.0f, (float) area.getCentreY() }, dotColour);
        mid.removeFromLeft (14);
    }

    g.setColour (pt::text3);
    g.setFont (f);
    g.drawText (words, mid, Justification::centredLeft, false);
}

/** A KeyPress from a test copy's words ("i", "0", "[", "cmd+return", "left"). */
KeyPress keyFrom (const String& text)
{
    auto mods = 0;
    auto rest = text;

    for (;;)
    {
        if (rest.startsWith ("cmd+"))         { mods |= ModifierKeys::commandModifier; rest = rest.substring (4); }
        else if (rest.startsWith ("shift+"))  { mods |= ModifierKeys::shiftModifier; rest = rest.substring (6); }
        else if (rest.startsWith ("ctrl+"))   { mods |= ModifierKeys::ctrlModifier; rest = rest.substring (5); }
        else if (rest.startsWith ("alt+"))    { mods |= ModifierKeys::altModifier; rest = rest.substring (4); }
        else break;
    }

    static const std::pair<const char*, int> named[] { { "return", KeyPress::returnKey }, { "escape", KeyPress::escapeKey }, { "left", KeyPress::leftKey },
                                                       { "right", KeyPress::rightKey }, { "up", KeyPress::upKey }, { "down", KeyPress::downKey },
                                                       { "tab", KeyPress::tabKey }, { "delete", KeyPress::deleteKey }, { "backspace", KeyPress::backspaceKey },
                                                       { "space", KeyPress::spaceKey } };

    for (const auto& [name, code] : named)
        if (rest == name)
            return KeyPress (code, ModifierKeys (mods), 0);

    const auto c = rest[0];
    return KeyPress ((int) CharacterFunctions::toUpperCase (c), ModifierKeys (mods), c);
}

var boxOf (Rectangle<int> r)
{
    auto* o = new DynamicObject();
    o->setProperty ("x", r.getX());
    o->setProperty ("y", r.getY());
    o->setProperty ("w", r.getWidth());
    o->setProperty ("h", r.getHeight());
    return var (o);
}
}

//==============================================================================
/** THE TAB ROW (Design/10 4.1): MAIN MIX, one tab per player, + ADD PLAYER. */
class StageTabs::TabRow final : public Component
{
public:
    explicit TabRow (StageTabs& s)  : stage (s)   { setRepaintsOnMouseActivity (true); }

    struct Entry { int id = 0; Rectangle<int> area; };   // id: 0 Main mix, -1 Add player, else a player
    std::vector<Entry> entries;
    bool compact = false;
    int scroll = 0, overflow = 0;
    Rectangle<int> leftArrow, rightArrow;

    static constexpr int fullWidth = 200, compactWidth = 132, gap = 6, addWidth = 140;

    void layout()
    {
        entries.clear();
        const auto players = stage.players();
        const auto room = getWidth() - 12 - addWidth - 12 - 12;
        const auto n = players.size() + 1;
        compact = n * (fullWidth + gap) > room;
        const auto w = compact ? compactWidth : fullWidth;
        overflow = jmax (0, n * (w + gap) - room);
        scroll = jlimit (0, overflow, scroll);
        const auto arrows = overflow > 0 ? 22 : 0;
        auto x = 12 + arrows - scroll;

        for (int i = -1; i < players.size(); ++i)
        {
            Entry e;
            e.id = i < 0 ? 0 : players[i]->id;
            e.area = { x, 12, w, 52 };
            entries.push_back (e);
            x += w + gap;
        }

        if (stage.tab == addTab)   // (the temporary tab NEW PLAYER at the end of the row: Design/10 6)
        {
            Entry e;
            e.id = addTab;
            e.area = { x, 12, w, 52 };
            entries.push_back (e);
        }

        Entry add;
        add.id = -2;
        add.area = { getWidth() - 12 - addWidth, 12, addWidth, 52 };
        entries.push_back (add);
        leftArrow = overflow > 0 ? Rectangle<int> (12, 12, 20, 52) : Rectangle<int>();
        rightArrow = overflow > 0 ? Rectangle<int> (add.area.getX() - 24, 12, 20, 52) : Rectangle<int>();
        repaint();
    }

    void paint (Graphics& g) override
    {
        g.fillAll (pt::bg1);
        const auto clip = Rectangle<int> (leftArrow.isEmpty() ? 0 : leftArrow.getRight() + 2, 0, (rightArrow.isEmpty() ? entries.back().area.getX() - 8 : rightArrow.getX() - 2) - (leftArrow.isEmpty() ? 0 : leftArrow.getRight() + 2), getHeight());
        const auto mouse = getMouseXYRelative();

        for (const auto& e : entries)
        {
            if (e.id == -2)
            {
                // + ADD PLAYER: a dashed outline (prominent in an empty band)
                const auto box = e.area.toFloat().reduced (0.5f);
                Path outline;
                outline.addRoundedRectangle (box, pt::cornerCard);
                const float dashes[] { 4.0f, 4.0f };
                PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
                const auto empty = stage.engine.members.isEmpty();
                g.setColour (isMouseOver() && e.area.contains (mouse) ? pt::bg4 : empty ? pt::bg3 : pt::bg1);
                g.fillRoundedRectangle (box, pt::cornerCard);
                g.setColour (empty ? pt::text1 : pt::line2.brighter (0.3f));
                g.fillPath (outline);
                auto r = e.area.withSizeKeepingCentre (18 + 10 + pt::width (pt::label(), "ADD PLAYER"), 20);
                pt::drawIcon (g, pt::Icon::plus, r.removeFromLeft (18).toFloat(), pt::text1);
                r.removeFromLeft (10);
                pt::drawLabel (g, "Add player", r, pt::text1);
                continue;
            }

            Graphics::ScopedSaveState save (g);
            g.reduceClipRegion (clip);
            paintTab (g, e, e.area.contains (mouse) && isMouseOver());
        }

        for (const auto& [arrow, left] : { std::pair (leftArrow, true), std::pair (rightArrow, false) })
            if (! arrow.isEmpty())
                pt::drawIcon (g, left ? pt::Icon::chevronLeft : pt::Icon::chevronRight, iconBox (arrow, 16.0f), (left ? scroll > 0 : scroll < overflow) ? pt::text1 : pt::textOff);
    }

    void paintTab (Graphics& g, const Entry& e, bool over)
    {
        const auto selected = e.id == stage.tab;
        auto area = selected ? e.area.withTop (8).withBottom (getHeight()) : e.area;
        auto* p = e.id > 0 ? stage.engine.find (e.id) : nullptr;
        const auto identity = p != nullptr ? stage.colourOf (*p) : pt::text1;

        g.setColour (selected ? pt::bg2 : over ? pt::bg5 : pt::bg4);
        g.fillRoundedRectangle (area.toFloat(), pt::cornerCard);

        if (selected)
        {
            g.fillRect (area.withTop (area.getBottom() - 10));   // (joined to the page row below)
            g.setColour (identity);
            g.fillRect (area.getX() + 4, area.getY(), area.getWidth() - 8, 2);
        }

        auto r = area.reduced (12, 0).withTrimmedTop (selected ? 4 : 0);
        const auto circle = r.removeFromLeft (28).withSizeKeepingCentre (28, 28);
        g.setColour (pt::bg0.withAlpha (0.6f));
        g.fillEllipse (circle.toFloat());

        // the icon: the live instrument's, in the player's colour; the Main mix's, white
        if (e.id == mainTab)       pt::drawIcon (g, pt::Icon::speaker, iconBox (circle, 16.0f), pt::text1, 1.5f);
        else if (e.id == addTab)   pt::drawIcon (g, pt::Icon::plus, iconBox (circle, 16.0f), pt::text1, 1.5f);
        else if (p != nullptr)
            if (auto* live = stage.engine.find (stage.liveOf (p->id)))
                pt::drawIcon (g, pt::iconFor (*live), iconBox (circle, 16.0f), stage.colourOf (*live), 1.5f);

        // dots on the icon: red while a take records them, amber when something of theirs needs fixing
        const auto warning = p != nullptr ? stage.warningOf (*p) : String();

        if (p != nullptr)
        {
            auto recorded = false;

            for (auto* m : stage.groupOf (*p))
                recorded = recorded || stage.engine.studio().isRecordingMember (m->uid);

            if (recorded)                    drawDot (g, { (float) circle.getRight() - 2.0f, (float) circle.getY() + 3.0f }, pt::rec, 7.0f);
            else if (warning.isNotEmpty())   drawDot (g, { (float) circle.getRight() - 2.0f, (float) circle.getY() + 3.0f }, pt::warn, 6.0f);
        }

        r.removeFromLeft (10);

        // the meters at the right: one thin bar per live instrument (the Main mix: its two sides)
        Array<float> levels;

        if (e.id == mainTab)
            levels.add (stage.engine.masterLevel), levels.add (stage.engine.masterLevel * 0.97f);
        else if (p != nullptr && ! compact)
            for (auto* m : stage.groupOf (*p))
                if (! m->standby)
                    levels.add (m->level);

        if (! compact && ! levels.isEmpty())
        {
            auto meters = r.removeFromRight (levels.size() * 6).withSizeKeepingCentre (levels.size() * 6, 28);

            for (auto level : levels)
                pt::drawMeter (g, meters.removeFromLeft (6).withTrimmedRight (2).toFloat(), pt::meterAt (level), true);

            r.removeFromRight (8);
        }

        const auto name = e.id == mainTab ? words::mainMix : e.id == addTab ? String ("New player") : p != nullptr ? p->name : String();
        String second;
        auto secondColour = pt::text3;

        if (e.id == mainTab)       second = words::speakers;
        else if (e.id == addTab)   second = "What do they play?";
        else if (p != nullptr)
        {
            StringArray live;

            for (auto* m : stage.groupOf (*p))
                if (! m->standby)
                    live.add (longName (stage.engine, *m));

            second = warning.isNotEmpty() ? warning : live.isEmpty() ? String ("Nothing live") : live.joinIntoString (" + ");
            secondColour = warning.isNotEmpty() ? pt::warn : pt::text3;
        }

        if (compact)
        {
            pt::drawLabel (g, name, r, selected ? pt::text1 : pt::text2, Justification::centredLeft, pt::tabName());
            return;
        }

        auto top = r.withHeight (r.getHeight() / 2).translated (0, 2);
        pt::drawLabel (g, name, top, selected ? pt::text1 : pt::text2, Justification::bottomLeft, pt::tabName());
        const auto secondFont = pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.06f);
        const auto secondArea = r.withTrimmedTop (r.getHeight() / 2 + 3);

        if (warning.isNotEmpty() && p != nullptr && pt::width (secondFont, second.toUpperCase()) > secondArea.getWidth())
            second = stage.warningOf (*p, true);   // (never cut: the shortest words, the rest in the hover help)

        g.setColour (secondColour);
        g.setFont (secondFont);

        if (warning.isNotEmpty())
            g.drawFittedText (second.toUpperCase(), secondArea.withHeight (16), Justification::topLeft, 1, 0.7f);
        else
            g.drawText (second.toUpperCase(), secondArea, Justification::topLeft, true);
    }

    const Entry* entryAt (Point<int> p) const
    {
        for (const auto& e : entries)
            if (e.area.contains (p) && (e.id == -2 || ((leftArrow.isEmpty() || p.x > leftArrow.getRight()) && (rightArrow.isEmpty() || p.x < rightArrow.getX()))))
                return &e;

        return nullptr;
    }

    void mouseDown (const MouseEvent& e) override
    {
        if (leftArrow.contains (e.getPosition()))    { scroll = jmax (0, scroll - 200); layout(); return; }
        if (rightArrow.contains (e.getPosition()))   { scroll = jmin (overflow, scroll + 200); layout(); return; }

        auto* entry = entryAt (e.getPosition());

        if (entry == nullptr)
            return;

        if (e.mods.isPopupMenu())
        {
            if (entry->id > 0)
                stage.showPlayerMenu (entry->id, this);

            return;
        }

        stage.showTab (entry->id == -2 ? addTab : entry->id);
    }

    void mouseMove (const MouseEvent& e) override
    {
        auto* entry = entryAt (e.getPosition());
        auto* p = entry != nullptr && entry->id > 0 ? stage.engine.find (entry->id) : nullptr;
        const auto index = entry == nullptr ? -1 : (int) (entry - entries.data());
        getProperties().set (ui::helpNameId, entry == nullptr ? String() : entry->id == -2 ? String ("Add player") : entry->id == mainTab ? words::mainMix : p != nullptr ? p->name : String ("New player"));
        getProperties().set (ui::helpTextId, entry == nullptr ? String()
                             : entry->id == -2 ? String ("A new tab for a player: say what they play, then plug them in.")
                             : entry->id == mainTab ? String ("What the room hears: every channel's level and pan, and where the speakers are. (0)")
                             : p != nullptr ? (stage.warningReason (*p).isNotEmpty() ? stage.warningReason (*p) + " " : String()) + "Everything of " + p->name + "'s: their instruments' inputs and plugins, their headphone mix and where it plays." + (index > 0 && index <= 9 ? " (" + String (index) + ")" : String()) + " Right-click: rename, keep a copy, remove."
                             : String());
    }

    StageTabs& stage;
};

//==============================================================================
/** THE PAGE ROW (Design/10 4.2 and 5): the tab's name and the instrument chips; the pages; the chosen instrument's Mute for
    everyone and In the Main mix (the Main mix: Output master); the player menu. */
class StageTabs::PageRow final : public Component
{
public:
    explicit PageRow (StageTabs& s)  : stage (s)
    {
        setRepaintsOnMouseActivity (true);
        mute.labelText = "Mute for everyone";
        mute.onColour = pt::mute;
        mute.onClick = [this] { if (auto* m = stage.instrument()) stage.toggleMute (m->id); };
        level.valueRight = true;
        level.labelText = "In the Main mix";
        level.onChange = [this] (float db)
        {
            if (stage.tab == mainTab)                   stage.engine.setMasterDb (db);
            else if (auto* m = stage.instrument())      stage.engine.setGainDb (*m, db);

            stage.refresh();
        };
        more.icon = pt::Icon::more;
        more.outlined = false;
        more.onClick = [this] { if (stage.tab > 0) stage.showPlayerMenu (stage.tab, &more); };
        ui::setHelp (more, "More", "Rename the player, keep a copy of them for later, or remove them.");

        for (auto* c : std::initializer_list<Component*> { &mute, &level, &more })
            addChildComponent (c);
    }

    struct Chip { int id = 0; Rectangle<int> area; };
    struct PageItem { Page page; Rectangle<int> area; };
    std::vector<Chip> chips;
    Rectangle<int> plusChip, titleArea, chipsRow, captionLeft, captionRight, rightCaption, divider;
    std::vector<PageItem> items;
    pt::Switch mute;
    pt::Knob level;
    pt::Button more;

    static constexpr int itemWidth = 134;

    void layout()
    {
        chips.clear();
        items.clear();
        auto r = getLocalBounds();
        auto* p = stage.player();
        const auto main = stage.tab == mainTab;

        // the right end first: Mute for everyone and In the Main mix (a player), Output master (the Main mix)
        auto right = r.removeFromRight (main ? 220 : 366).withTrimmedRight (12);
        mute.setVisible (p != nullptr);
        level.setVisible (p != nullptr || main);
        more.setVisible (p != nullptr);

        if (p != nullptr)
        {
            more.setBounds (right.removeFromRight (30).withSizeKeepingCentre (30, 36).translated (0, 8));
            right.removeFromRight (8);
            rightCaption = right.withHeight (24).translated (0, 16);
            auto controls = right.withTrimmedTop (36).withTrimmedBottom (14);
            level.labelText = "In the Main mix";
            level.lowest = ChannelStrip::lowestDb;
            level.highest = ChannelStrip::highestDb;
            level.zeroDb = ChannelStrip::lowestDb;
            level.setBounds (controls.removeFromRight (170));
            controls.removeFromRight (14);
            mute.setBounds (controls.removeFromRight (152));
        }
        else if (main)
        {
            rightCaption = {};
            level.labelText = "Speaker volume";
            level.lowest = -60.0f;
            level.highest = 6.0f;
            level.zeroDb = -60.0f;
            level.setBounds (right.withSizeKeepingCentre (right.getWidth(), 46).translated (0, 0));
        }

        // the left: the name, and the chips under it
        auto left = r.removeFromLeft (jmin (r.getWidth() / 3 + 40, 460)).withTrimmedLeft (24);
        titleArea = left.withHeight (44).translated (0, 6);
        chipsRow = left.withTop (50).withHeight (30);

        if (p != nullptr)
        {
            auto row = chipsRow;
            const auto group = stage.groupOf (*p);
            const auto narrow = getWidth() < 1340;

            for (auto* m : group)
            {
                const auto name = stage.engine.instrumentName (*m);
                const auto standbyWord = m->standby && ! narrow;   // (narrow: the name dimmed says standby; the bar under the page row says it in words)
                const auto w = 14 + 16 + 8 + pt::width (pt::font (12.0f, ui::Weight::medium), name) + 10 + (standbyWord ? pt::width (pt::font (9.5f, ui::Weight::bold), "STANDBY") + 8 : 6) + (m->muted ? 18 : 0) + 6;
                chips.push_back ({ m->id, row.removeFromLeft (w) });
                row.removeFromLeft (6);
            }

            plusChip = row.removeFromLeft (30);
        }
        else
        {
            plusChip = {};
        }

        // the pages in the middle
        auto mid = r.withTrimmedLeft (8);

        if (p != nullptr)
        {
            const auto total = itemWidth * 4 + 20;
            auto band = mid.withSizeKeepingCentre (jmin (mid.getWidth(), total), mid.getHeight());
            captionLeft = band.withWidth (itemWidth * 2).withHeight (24).translated (0, 0);
            captionRight = captionLeft.translated (itemWidth * 2 + 20, 0);
            auto row = band.withTrimmedTop (20);
            items.push_back ({ Page::input, row.removeFromLeft (itemWidth) });
            items.push_back ({ Page::plugins, row.removeFromLeft (itemWidth) });
            divider = row.removeFromLeft (20).withSizeKeepingCentre (1, 56).translated (0, -4);
            items.push_back ({ Page::mix, row.removeFromLeft (itemWidth) });
            items.push_back ({ Page::output, row.removeFromLeft (itemWidth) });
        }
        else if (main)
        {
            captionLeft = captionRight = divider = {};
            auto band = mid.withSizeKeepingCentre (itemWidth * 2, mid.getHeight()).withTrimmedTop (8);
            items.push_back ({ Page::mix, band.removeFromLeft (itemWidth) });
            items.push_back ({ Page::output, band.removeFromLeft (itemWidth) });
        }
        else
        {
            captionLeft = captionRight = divider = {};
        }

        repaint();
    }

    void paint (Graphics& g) override
    {
        g.fillAll (pt::bg2);
        auto* p = stage.player();
        auto* m = stage.instrument();
        const auto main = stage.tab == mainTab;
        const auto mouse = getMouseXYRelative();

        // the name, and (the Main mix) what it is
        const auto title = main ? words::mainMix : stage.tab == addTab ? String ("New player") : p != nullptr ? p->name : String();
        pt::drawLabel (g, title, main ? titleArea.withHeight (30).translated (0, 4) : titleArea, pt::text1, Justification::centredLeft, pt::title());

        if (main)
        {
            g.setColour (pt::text3);
            g.setFont (pt::body());
            g.drawText (words::mainLine, titleArea.withTrimmedTop (34).withHeight (20).translated (0, 4), Justification::centredLeft, true);
        }
        else if (stage.tab == addTab)
        {
            g.setColour (pt::text3);
            g.setFont (pt::body());
            g.drawText ("Say what they play; the tab is theirs at once.", titleArea.withTrimmedTop (34).withHeight (20).translated (0, 4), Justification::centredLeft, true);
        }

        // the chips
        for (const auto& chip : chips)
            if (auto* c = stage.engine.find (chip.id))
                paintChip (g, chip, *c, c->id == (m != nullptr ? m->id : 0), chip.area.contains (mouse) && isMouseOver());

        if (! plusChip.isEmpty())
        {
            Path outline;
            outline.addRoundedRectangle (plusChip.toFloat().reduced (0.5f), pt::cornerControl);
            const float dashes[] { 3.0f, 3.0f };
            PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
            g.setColour (plusChip.contains (mouse) && isMouseOver() ? pt::text1 : pt::line2.brighter (0.3f));
            g.fillPath (outline);
            pt::drawIcon (g, pt::Icon::plus, iconBox (plusChip, 14.0f), pt::text1, 1.5f);
        }

        // the captions over the two groups of pages
        if (p != nullptr && m != nullptr)
        {
            drawGroupCaption (g, captionLeft, longName (stage.engine, *m), stage.colourOf (*m));
            drawGroupCaption (g, captionRight, words::headphones (p->name), {});
            g.setColour (pt::line2);
            g.fillRect (divider);
        }

        for (const auto& item : items)
            paintItem (g, item, item.area.contains (mouse) && isMouseOver());

        if (p != nullptr && m != nullptr)
            drawGroupCaption (g, rightCaption, stage.engine.instrumentName (*m), stage.colourOf (*m));
    }

    void paintChip (Graphics& g, const Chip& chip, const Member& c, bool selected, bool over)
    {
        const auto box = chip.area.toFloat().reduced (0.5f);
        g.setColour (over ? pt::bg5 : pt::bg4);
        g.fillRoundedRectangle (box, pt::cornerControl);

        if (selected)
        {
            g.setColour (pt::text1);
            g.drawRoundedRectangle (box, pt::cornerControl, 1.5f);
        }

        auto r = chip.area.reduced (10, 0);
        const auto dim = c.standby;
        pt::drawIcon (g, pt::iconFor (c), r.removeFromLeft (16).toFloat().withSizeKeepingCentre (15.0f, 15.0f), stage.colourOf (c).withAlpha (dim ? 0.55f : 1.0f), 1.5f);
        r.removeFromLeft (8);

        if (chip.area.getWidth() > 60)
        {
            const auto name = stage.engine.instrumentName (c);
            g.setColour (dim ? pt::text3 : pt::text1);
            g.setFont (pt::font (12.0f, ui::Weight::medium));
            g.drawText (name, r.removeFromLeft (pt::width (pt::font (12.0f, ui::Weight::medium), name) + 2), Justification::centredLeft, false);
            r.removeFromLeft (6);
        }

        if (c.muted)
        {
            const auto mBox = r.removeFromLeft (14).withSizeKeepingCentre (14, 14);
            g.setColour (pt::mute);
            g.fillRoundedRectangle (mBox.toFloat(), 3.0f);
            g.setColour (pt::bg0);
            g.setFont (pt::font (9.0f, ui::Weight::bold));
            g.drawText ("M", mBox, Justification::centred, false);
            r.removeFromLeft (4);
        }

        if (c.standby && r.getWidth() >= pt::width (pt::font (9.5f, ui::Weight::bold), "STANDBY"))
        {
            g.setColour (pt::text3);
            g.setFont (pt::font (9.5f, ui::Weight::bold).withExtraKerningFactor (0.06f));
            g.drawText ("STANDBY", r, Justification::centredLeft, false);
        }
        else if (! c.standby)
        {
            pt::drawMeter (g, r.removeFromLeft (3).withSizeKeepingCentre (3, 14).toFloat(), pt::meterAt (c.level), true);
        }

        if (needs::isProblem (needs::whatIsWrong (stage.engine, c)))
            drawDot (g, { box.getRight() - 4.0f, box.getY() + 4.0f }, pt::warn, 5.0f);
    }

    void paintItem (Graphics& g, const PageItem& item, bool over)
    {
        const auto shown = stage.page == item.page;
        auto r = item.area;
        const auto iconArea = r.removeFromTop (34);
        const auto icon = item.page == Page::input ? pt::Icon::input : item.page == Page::plugins ? pt::Icon::plugins
                        : item.page == Page::mix ? pt::Icon::mix : stage.tab == mainTab ? pt::Icon::speaker : pt::Icon::headphones;
        const auto colour = shown ? pt::text1 : over ? pt::text2 : pt::text3;
        pt::drawIcon (g, icon, iconBox (iconArea.withTrimmedTop (6), 24.0f), colour, 1.6f);

        const auto [sub, warn, ring] = subLine (item.page);

        if (warn)
            drawDot (g, { (float) iconArea.getCentreX() + 16.0f, (float) iconArea.getY() + 10.0f }, pt::warn, 6.0f);

        if (ring)
        {
            g.setColour (pt::warn);
            g.drawEllipse (iconBox (iconArea.withTrimmedTop (6), 32.0f), 1.5f);
        }

        const auto name = item.page == Page::input ? "Input" : item.page == Page::plugins ? "Plugins" : item.page == Page::mix ? "Mix" : "Output";
        pt::drawLabel (g, name, r.removeFromTop (18), colour, Justification::centred, pt::font (11.5f, ui::Weight::bold).withExtraKerningFactor (0.10f));
        g.setColour (warn ? pt::warn : pt::text3);
        g.setFont (pt::caption());
        g.drawFittedText (sub, r.removeFromTop (16).reduced (4, 0), Justification::centred, 1, 0.9f);

        if (shown)
            drawDot (g, { (float) item.area.getCentreX(), (float) r.getY() + 4.0f }, pt::text1, 5.0f);
    }

    /** The line under a page's name, whether it shows a warning, and (Output) the Too loud ring. */
    std::tuple<String, bool, bool> subLine (Page which) const
    {
        auto& engine = stage.engine;
        auto* p = stage.player();
        auto* m = stage.instrument();

        if (stage.tab == mainTab)
        {
            if (which == Page::mix)
                return { "Every channel", false, false };

            return { engine.mainOutput >= 0 ? Engine::outputName (engine.mainOutput).upToFirstOccurrenceOf (" (", false, false) : String ("Off"), engine.mainOutput < 0, false };
        }

        if (p == nullptr || m == nullptr)
            return { {}, false, false };

        const auto why = needs::whatIsWrong (engine, *m);

        switch (which)
        {
            case Page::input:
            {
                String text;

                if (! m->hearsModule() && (m->isInstrumentPlugin() || ((m->type == InstrumentType::drums || m->type == InstrumentType::keys) && ! m->plugin && m->inputChannel < 0)))
                    text = m->midiInput.isEmpty() ? String ("No MIDI device") : m->midiInput == Member::everyMidiDevice ? String ("All MIDI devices") : m->midiInput + " (MIDI)";
                else if (m->inputChannel < 0)
                    text = "No input";
                else if (m->takesPair() && m->inputRight >= 0 && (m->source || m->hearsModule()))
                    text = engine.inputName (m->inputChannel) + " + " + String (m->inputRight + 1);
                else
                    text = engine.inputName (m->inputChannel);

                return { text, why == needs::Why::input || why == needs::Why::midiDevice || why == needs::Why::deviceAway, false };
            }

            case Page::plugins:
            {
                const auto missing = why == needs::Why::missing || why == needs::Why::failed;
                return { missing ? (m->plugin ? m->plugin->name : String()) + (why == needs::Why::missing ? " missing" : " failed") : needs::soundName (*m),
                         why == needs::Why::plugin || missing, false };
            }

            case Page::mix:
                return { p->mixIndex < 0 ? String ("No mix of their own") : words::mixOf (p->name), false, false };

            case Page::output:
            {
                const auto ears = needs::ears (engine, *p);
                const auto text = p->mixIndex < 0 ? String ("No mix of their own")
                                : ears == needs::Ears::notChosen ? String ("No headphones")
                                : p->mixOutput >= 0 ? Engine::outputName (p->mixOutput).upToFirstOccurrenceOf (" (", false, false) : String ("Off");
                return { text, ears != needs::Ears::fine, p->mixTooLoud };
            }
        }

        return { {}, false, false };
    }

    void mouseDown (const MouseEvent& e) override
    {
        for (const auto& chip : chips)
            if (chip.area.contains (e.getPosition()))
            {
                if (e.mods.isPopupMenu())
                    return showChipMenu (chip.id);

                if (e.getNumberOfClicks() == 2)   // (double-click a standby chip: Make live, Design/10 4.2)
                {
                    if (auto* c = stage.engine.find (chip.id); c != nullptr && c->standby)
                        stage.setState (chip.id, true);

                    return;
                }

                return stage.chooseInstrument (chip.id);
            }

        if (plusChip.contains (e.getPosition()) && stage.tab > 0)
            return stage.showAttachMenu (stage.tab, this);

        for (const auto& item : items)
            if (item.area.contains (e.getPosition()))
                return stage.showPage (item.page);
    }

    void showChipMenu (int id)
    {
        auto* c = stage.engine.find (id);

        if (c == nullptr)
            return;

        enum { rename = 1, live, standby, remove };
        PopupMenu menu;
        menu.addSectionHeader (stage.engine.instrumentName (*c));
        menu.addItem (rename, "Rename...");

        if (c->type != InstrumentType::vocals)
        {
            if (c->standby)   menu.addItem (live, "Make live", ! stage.recording());
            else              menu.addItem (standby, "Put on standby", ! stage.recording());
        }

        menu.addSeparator();
        menu.addItem (remove, c->ownerId == 0 ? "Remove " + c->name + " from the band..." : "Remove " + stage.engine.instrumentName (*c) + "...", ! stage.recording());
        stage.lastMenu.clear();

        for (PopupMenu::MenuItemIterator it (menu); it.next();)
            if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
                stage.lastMenu.add (item.text);

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (Rectangle<int> (1, 1).withPosition (Desktop::getMousePosition())),
                            [safe = SafePointer<PageRow> (this), id] (int chosen)
        {
            if (safe == nullptr)
                return;

            auto& stage = safe->stage;

            if (chosen == rename)        { stage.chooseInstrument (id); stage.showPage (Page::input); }
            else if (chosen == live)     stage.setState (id, true);
            else if (chosen == standby)  stage.setState (id, false);
            else if (chosen == remove)   stage.askToRemove (id);
        });
    }

    void mouseMove (const MouseEvent& e) override
    {
        String name, text;
        auto* p = stage.player();

        for (const auto& chip : chips)
            if (chip.area.contains (e.getPosition()))
                if (auto* c = stage.engine.find (chip.id))
                {
                    name = stage.engine.instrumentName (*c);
                    text = c->standby ? "On standby: loaded and silent. Click: see its input and plugin. Double-click: make it live."
                         : c->type == InstrumentType::vocals ? String ("Click: see its input and plugin. A microphone is always live.")
                         : String ("Live. Click: see its input and plugin. Right-click: rename, standby, remove.");
                }

        if (plusChip.contains (e.getPosition()) && p != nullptr)
        {
            name = "Add";
            text = "Add an instrument or microphone for " + p->name;
        }

        for (const auto& item : items)
            if (item.area.contains (e.getPosition()))
            {
                const auto key = item.page == Page::input ? " (I)" : item.page == Page::plugins ? " (P)" : item.page == Page::mix ? " (X)" : " (O)";
                name = item.page == Page::input ? "Input" : item.page == Page::plugins ? "Plugins" : item.page == Page::mix ? "Mix" : "Output";
                text = stage.tab == mainTab ? (item.page == Page::mix ? String ("Every channel's level and pan in the Main mix.") : String ("Where the room's speakers are plugged in, and how loud."))
                     : item.page == Page::input ? String ("Where this instrument comes in.")
                     : item.page == Page::plugins ? String ("This instrument's plugin: its amp, kit or sound.")
                     : item.page == Page::mix && p != nullptr ? "What " + p->name + " hears in their headphones."
                     : p != nullptr ? "Where " + p->name + "'s headphones are plugged in, and how loud." : String();
                text << key;
            }

        getProperties().set (ui::helpNameId, name);
        getProperties().set (ui::helpTextId, text);
    }

    StageTabs& stage;
};

//==============================================================================
/** The line under the page row while the chosen chip is on standby (the beginner-advocate's MUST 4, 2026-12-17). */
class StageTabs::StandbyBar final : public Component
{
public:
    explicit StandbyBar (StageTabs& s)  : stage (s)
    {
        live.text = "Make live";
        live.onClick = [this] { if (auto* m = stage.instrument()) stage.setState (m->id, true); };
        addAndMakeVisible (live);
    }

    String text;
    pt::Button live;

    void paint (Graphics& g) override
    {
        auto r = getLocalBounds().reduced (16, 4);
        g.setColour (pt::bg4);
        g.fillRoundedRectangle (r.toFloat(), pt::cornerControl);
        r.reduce (14, 0);
        drawDot (g, { (float) r.getX() + 4.0f, (float) r.getCentreY() }, pt::text3, 7.0f);
        g.setColour (pt::text1);
        g.setFont (pt::body());
        g.drawText (text, r.withTrimmedLeft (16).withTrimmedRight (live.getWidth() + 12), Justification::centredLeft, true);
    }

    void resized() override
    {
        live.setBounds (getLocalBounds().reduced (16, 4).reduced (8, 3).removeFromRight (jmax (110, live.idealWidth())));
    }

    StageTabs& stage;
};

//==============================================================================
/** INPUT (Design/10 4.3): where the chosen instrument comes in, what arrives, and the instrument's own settings. */
class StageTabs::InputPage final : public Component
{
public:
    explicit InputPage (StageTabs& s)  : stage (s)
    {
        field.onClick = [this] { if (auto* m = stage.instrument()) stage.showInputMenu (m->id, field); };
        ui::setHelp (field, "Comes in on", "The socket on the audio interface it is plugged into, or the MIDI device it is played from.");

        for (auto* b : { &pads, &pedal, &monitor, &choose })
            b->upper = true;

        pads.text = "Drum pads...";
        pedal.text = "Hi-hat pedal...";
        monitor.text = "MIDI monitor...";
        choose.text = "Choose a plugin";
        pads.onClick = [this] { if (auto* m = stage.instrument(); m != nullptr && stage.onDrumNotes != nullptr) stage.onDrumNotes (m->id); };
        pedal.onClick = [this] { if (stage.onHatPedal != nullptr) stage.onHatPedal(); };
        monitor.onClick = [this] { if (stage.onMidiMonitor != nullptr) stage.onMidiMonitor (&monitor); };
        choose.onClick = [this] { stage.showPage (Page::plugins); };
        module.text = "Kit module's own sound";
        module.onClick = [this]
        {
            if (auto* m = stage.instrument())
            {
                if (stage.recording())
                    return stage.say (words::notWhileRecording);

                stage.engine.setModuleSound (*m, ! m->moduleSound);
                stage.refresh();
            }
        };
        ui::setHelp (module, "Kit module's own sound", "Hear the kit module's own sounds from its two inputs, in place of the plugin (which stays loaded).");

        name.setFont (pt::body());
        name.setColour (TextEditor::backgroundColourId, pt::bg0);
        name.setColour (TextEditor::textColourId, pt::text1);
        name.setColour (TextEditor::outlineColourId, pt::bg0);
        name.setColour (TextEditor::focusedOutlineColourId, pt::text1);
        name.setIndents (10, 8);
        name.onReturnKey = [this] { commitName(); stage.grabKeyboardFocus(); };
        name.onFocusLost = [this] { commitName(); };
        name.onEscapeKey = [this] { shownName.clear(); fill(); stage.grabKeyboardFocus(); };
        ui::setHelp (name, "Name", "What this instrument is called on its chip, its strips and the phones. Clear it to go back to the usual name.");

        live.text = "Make live";
        standby.text = "Put on standby";
        standby.outlined = false;
        remove.outlined = false;
        live.onClick = [this] { if (auto* m = stage.instrument()) stage.setState (m->id, true); };
        standby.onClick = [this] { if (auto* m = stage.instrument()) stage.setState (m->id, false); };
        remove.onClick = [this] { if (auto* m = stage.instrument()) stage.askToRemove (m->id); };

        for (auto* c : std::initializer_list<Component*> { &field, &pads, &pedal, &monitor, &module, &choose, &name, &live, &standby, &remove })
            addChildComponent (c);

        clipLight.onClick = [this] { clearClip(); };
        addAndMakeVisible (clipLight);
    }

    /** The place of the Clip light, which paint() draws: a click puts the light out, and it has the help line. */
    struct ClipLight final : public Component
    {
        std::function<void()> onClick;
        void mouseDown (const MouseEvent&) override   { if (onClick != nullptr) onClick(); }
    };

    pt::MenuField field;
    pt::Button pads, pedal, monitor, choose, live, standby, remove;
    pt::Switch module;
    TextEditor name;
    ClipLight clipLight;
    String shownName;
    Rectangle<int> left, right, meterArea, statusArea, gainArea, historyArea;
    ui::PeakHold hold;
    float level = 0.0f, held = 0.0f, loudest = -100.0f;
    bool clipped = false, heard = false;
    double heardAt = 0.0;
    std::vector<float> history;       // the loudest of each half second, the last 30 seconds (the screen keeps it: nothing new in the engine)
    float halfSecondPeak = 0.0f;
    int halfSecondTicks = 0, historyFor = 0;

    /*  Played over MIDI, so the page says Played from and the bar is the sound after the plugin. A kit heard as its
        module's own sound (Kit module's own sound: Member::hearsModule) is not: its plugin is loaded but silent, and
        what is heard comes in on the module's input pair, so the page is an audio instrument's (Comes in on, Loudest).
    */
    bool midi() const
    {
        auto* m = stage.instrument();
        return m != nullptr && ! m->hearsModule()
            && (m->isInstrumentPlugin() || ((m->type == InstrumentType::drums || m->type == InstrumentType::keys) && ! m->plugin && m->inputChannel < 0));
    }

    /*  The bar is what comes in on the instrument's input, before its plugin (Member::inputLevel; Design/10 4.3,
        Phase 1b): every instrument that is not played over MIDI, a kit heard as its module included. A MIDI instrument
        has no input to meter: its bar is the sound after the plugin (Member::sendLevel).
    */
    bool trueInput() const
    {
        return stage.instrument() != nullptr && ! midi();
    }

    bool hasInput() const    // ...and an input is chosen: the Aim here band and the words about the interface's Gain knob
    {
        auto* m = stage.instrument();
        return trueInput() && m->inputChannel >= 0;
    }

    String caption() const   { return trueInput() ? "Loudest" : "Sound after the plugin"; }

    /*  The Gain knob's name as it is printed on the interface ("Gain 1"; a pair has two). An input of a second device
        has no number of the interface's: "the gain". */
    String gainName() const
    {
        auto* m = stage.instrument();
        const auto numbered = [] (int channel) { return channel >= 0 && channel < Engine::secondInputBase; };

        if (m == nullptr || ! numbered (m->inputChannel))
            return "the gain";

        const auto pair = m->takesPair() && numbered (m->inputRight) && (m->source || m->hearsModule());
        return "Gain " + String (m->inputChannel + 1) + (pair ? " and Gain " + String (m->inputRight + 1) : String());
    }

    String gainWords() const   // the words in the box under the bar (hasInput)
    {
        auto* m = stage.instrument();
        auto* p = stage.player();

        if (m == nullptr || p == nullptr)
            return {};

        return "Turn " + gainName() + " on the front of the interface while " + p->name + " plays as loud as they will. Stop when the loudest notes land in AIM HERE. "
               "If CLIP lights, turn it back a little and click the light to clear it. "
             + (m->hearsModule() ? String ("The bar shows the kit module's own sound as it comes in. Live Room has no gain of its own for an input.")
                : m->plugin ? "The bar shows the " + longName (stage.engine, *m).toLowerCase() + " as " + (needs::isMany (stage.engine, *m) ? "they come" : "it comes") + " in, before " + needs::soundName (*m) + ": nothing in the plugin moves it."
                          : String ("Live Room has no gain of its own for an input."));
    }

    void clearClip()   // a click on the Clip light
    {
        if (auto* m = stage.instrument())
            m->inputClipped = false;

        clipped = false;
        repaint (meterArea.expanded (0, 40));
    }

    void commitName()
    {
        if (auto* m = stage.instrument(); m != nullptr && name.getText() != shownName)
        {
            stage.engine.setInstrumentName (*m, name.getText());
            shownName.clear();
            stage.refresh();
        }
    }

    void fill()
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        if (historyFor != m->id)
        {
            historyFor = m->id;
            history.clear();
            clipped = heard = false;
            loudest = -100.0f;
        }

        const auto isMidi = midi();
        field.text = isMidi ? (m->midiInput.isEmpty() ? String ("No MIDI device") : m->midiInput == Member::everyMidiDevice ? String ("All MIDI devices") : m->midiInput)
                   : m->inputChannel < 0 ? String ("No input")
                   : m->takesPair() && m->inputRight >= 0 && (m->source || m->hearsModule()) ? stage.engine.inputName (m->inputChannel) + " + " + String (m->inputRight + 1)
                   : stage.engine.inputName (m->inputChannel);
        field.icon = isMidi ? pt::Icon::keys : pt::Icon::input;
        field.textColour = field.text.startsWith ("No ") ? pt::warn : pt::text1;
        field.setVisible (true);
        const auto drums = m->type == InstrumentType::drums;
        pads.setVisible (drums && isSuperior (*m));
        pedal.setVisible (drums && isSuperior (*m));
        monitor.setVisible (isMidi || drums);
        module.setVisible (drums && m->plugin.has_value());
        module.on = m->moduleSound;
        choose.setVisible (isMidi && ! m->plugin);

        if (! name.hasKeyboardFocus (true))
        {
            const auto now = stage.engine.instrumentName (*m);

            if (now != shownName)
            {
                shownName = now;
                name.setText (now, false);
            }
        }

        name.setVisible (true);
        const auto vocals = m->type == InstrumentType::vocals;
        live.setVisible (! vocals && m->standby);
        standby.setVisible (! vocals && ! m->standby);
        live.setEnabled (! stage.recording());
        standby.setEnabled (! stage.recording());
        remove.text = m->ownerId == 0 ? "Remove " + m->name + " from the band..." : "Remove " + stage.engine.instrumentName (*m) + "...";
        remove.setVisible (true);
        remove.setEnabled (! stage.recording());
        ui::setHelp (clipLight, "Clip light", trueInput() ? "Lit after the sound coming in was too loud for the interface and distorted. Turn " + gainName() + " on the interface back a little, then click the light to clear it."
                                                          : String ("Lit after the sound got too loud and distorted. Click to clear."));
        ui::setHelp (remove, remove.text, m->ownerId == 0 ? "This is " + m->name + "'s first instrument: removing it removes " + m->name + " and everything of theirs." : "Removes this instrument; " + m->name + " keeps the rest.");
        resized();
        repaint();
    }

    void tick()
    {
        auto* m = stage.instrument();

        if (m == nullptr || ! isVisible())
            return;

        // what comes in, before the plugin; for an instrument played over MIDI, the sound after the plugin
        const auto input = trueInput();
        const auto now = m->standby ? 0.0f : input ? m->inputLevel : m->sendLevel;
        const auto at = pt::meterAt (now);
        const auto peak = hold.update (at);
        const auto db = Decibels::gainToDecibels (now, -100.0f);
        loudest = jmax (loudest - 0.15f, db);   // (the big read-out falls back slowly)

        // the Clip light: the input's own, kept by the engine from the samples as they came in (Member::inputClipped),
        // so it is lit by the interface's input and by nothing the plugin or a level does
        if (const auto lit = input ? m->inputClipped : clipped || now >= 0.999f; lit != clipped)
        {
            clipped = lit;
            repaint (meterArea.expanded (0, 40));
        }

        if (at > 0.2f)
        {
            heard = true;
            heardAt = Time::getMillisecondCounterHiRes();
        }

        halfSecondPeak = jmax (halfSecondPeak, at);

        if (++halfSecondTicks >= 15)
        {
            history.push_back (halfSecondPeak);

            if (history.size() > 60)
                history.erase (history.begin());

            halfSecondPeak = 0.0f;
            halfSecondTicks = 0;
            repaint (historyArea);
        }

        if (std::abs (at - level) > 0.002f || ! approximatelyEqual (peak, held))
        {
            level = at;
            held = peak;
            repaint (meterArea.expanded (0, 40));
            repaint (statusArea);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 0).withTrimmedBottom (14);
        right = r.removeFromRight (280);
        r.removeFromRight (12);
        left = r;

        auto l = left.reduced (16, 14);
        l.removeFromTop (24);   // the instrument's name and LIVE
        l.removeFromTop (6);
        l.removeFromTop (20);   // COMES IN ON
        auto fieldRow = l.removeFromTop (pt::controlHeight);
        field.setBounds (fieldRow.removeFromLeft (220));
        l.removeFromTop (24);

        // the MIDI buttons in a row under the field
        auto buttons = Rectangle<int>();

        if (pads.isVisible() || pedal.isVisible() || monitor.isVisible() || choose.isVisible() || module.isVisible())
        {
            buttons = l.removeFromTop (pt::controlHeight);
            l.removeFromTop (22);

            for (auto* b : { &choose, &pads, &pedal, &monitor })
                if (b->isVisible())
                {
                    b->setBounds (buttons.removeFromLeft (b->idealWidth()));
                    buttons.removeFromLeft (8);
                }

            if (module.isVisible())
                module.setBounds (buttons.removeFromLeft (260));
        }

        meterArea = l.removeFromTop (30);
        clipLight.setBounds (meterArea.withLeft (meterArea.getRight() - 40).withBottom (meterArea.getBottom() + 6).withTop (meterArea.getY() - 8));
        l.removeFromTop (40);   // the scale and Aim here
        gainArea = hasInput() ? l.removeFromTop (108) : l.removeFromTop (40);
        l.removeFromTop (24);

        // the status line at the panel's foot, the last 30 seconds taking every pixel between (nothing floats in an
        // empty half of the panel at 1440 x 900: step a's pictures). Too short for a graph: the status line only.
        statusArea = l.removeFromBottom (22);
        l.removeFromBottom (18);
        historyArea = l.getHeight() >= 80 ? l : Rectangle<int>();

        auto rr = right.reduced (16, 14);
        rr.removeFromTop (24);   // THIS INSTRUMENT
        rr.removeFromTop (20);   // NAME
        name.setBounds (rr.removeFromTop (pt::controlHeight));
        rr.removeFromTop (24 + 10 + 20 + 44 + 8);   // the line under it, SOUNDING, Live or Standby and its line (as paint draws them)
        auto b = rr.removeFromTop (pt::controlHeight);
        live.setBounds (b.withWidth (jmax (120, live.idealWidth())));
        standby.setBounds (b.withWidth (jmax (150, standby.idealWidth())));
        rr.removeFromTop (14);
        remove.setBounds (rr.removeFromTop (pt::controlHeight).withWidth (jmin (rr.getWidth(), remove.idealWidth())));
    }

    void paint (Graphics& g) override
    {
        auto* m = stage.instrument();
        auto* p = stage.player();

        if (m == nullptr || p == nullptr)
            return;

        pt::drawPanel (g, left);
        pt::drawPanel (g, right);

        auto l = left.reduced (16, 14);
        auto head = l.removeFromTop (24);
        const auto title = longName (stage.engine, *m).toUpperCase();
        pt::drawLabel (g, title, head, pt::text1);
        head.removeFromLeft (pt::width (pt::label(), title) + 14);
        const auto liveNow = ! m->standby;
        drawDot (g, { (float) head.getX() + 3.0f, (float) head.getCentreY() }, liveNow ? pt::ok : pt::text3);
        pt::drawLabel (g, m->type == InstrumentType::vocals ? String ("Always live") : liveNow ? String ("Live") : String ("Standby"), head.withTrimmedLeft (12), liveNow ? pt::ok : pt::text3,
                       Justification::centredLeft, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.06f));

        const auto isMidi = midi();
        l.removeFromTop (6);
        pt::drawLabel (g, isMidi ? "Played from" : "Comes in on", l.removeFromTop (20), pt::text1);
        g.setColour (pt::text3);
        g.setFont (pt::body());
        const auto what = longName (stage.engine, *m).toLowerCase();
        const auto is = needs::isMany (stage.engine, *m) ? " are" : " is";
        g.drawText (isMidi ? "The MIDI device the " + what + is + " played from." : "The socket on the audio interface the " + what + is + " plugged into.",
                    field.getBounds().withX (field.getRight() + 28).withRight (l.getRight() - 230), Justification::centredLeft, true);

        // the read-out: Loudest (what comes in, before the plugin), or for a MIDI instrument the sound after the plugin
        const auto readout = Rectangle<int> (l.getRight() - 220, field.getY() - 26, 220, 60);
        pt::drawLabel (g, caption(), readout.withHeight (18), pt::text1, Justification::centredRight);
        pt::drawValue (g, loudest <= -99.0f ? String::fromUTF8 ("\xe2\x80\x93") : String (loudest, 1), "dB", readout.withTrimmedTop (20), Justification::right, pt::big());

        // the bar: -60 to 0 dB, a peak line, Aim here (-18 to -6) where the bar is what comes in, the latching Clip light
        auto bar = meterArea.withTrimmedRight (44);
        const auto clip = meterArea.withLeft (meterArea.getRight() - 34).withTrimmedTop (2);
        g.setColour (pt::meterWell);
        g.fillRect (bar);

        if (hasInput())
        {
            const auto x1 = bar.getX() + roundToInt (bar.getWidth() * (1.0f - 18.0f / 60.0f)), x2 = bar.getX() + roundToInt (bar.getWidth() * (1.0f - 6.0f / 60.0f));
            g.setColour (Colours::white.withAlpha (0.10f));
            g.fillRect (Rectangle<int> (x1, bar.getY(), x2 - x1, bar.getHeight()));
        }

        pt::drawMeter (g, bar.reduced (0, 7).toFloat(), level, false, held);

        g.setFont (pt::numbers (10.5f));

        for (const auto db : { -60, -48, -36, -24, -18, -12, -6, -3, 0 })
        {
            const auto x = (float) bar.getX() + (float) bar.getWidth() * (1.0f + (float) db / 60.0f);
            g.setColour (pt::tick);
            g.fillRect (x, (float) bar.getBottom() + 2.0f, 1.0f, 4.0f);
            g.setColour (pt::text3);
            g.drawText (String (db), Rectangle<float> (x - 16.0f, (float) bar.getBottom() + 7.0f, 32.0f, 14.0f), Justification::centred, false);
        }

        if (hasInput())
        {
            const auto x = (float) bar.getX() + (float) bar.getWidth() * (1.0f - 12.0f / 60.0f);
            pt::drawLabel (g, "Aim here", Rectangle<float> (x - 50.0f, (float) bar.getBottom() + 24.0f, 100.0f, 14.0f).toNearestInt(), pt::text2, Justification::centred, pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        }

        g.setColour (clipped ? pt::meterClip : pt::rec.withAlpha (0.25f));
        g.fillEllipse (clip.withSizeKeepingCentre (12, 12).translated (0, -6).toFloat());
        pt::drawLabel (g, "Clip", clip.withTrimmedTop (16).withHeight (14).translated (0, 2).expanded (6, 0), pt::text3, Justification::centred, pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));

        // where the gain is
        if (hasInput())
        {
            auto box = gainArea;
            g.setColour (pt::line2);
            g.drawRoundedRectangle (box.toFloat().reduced (0.5f), pt::cornerCard, 1.0f);
            box.reduce (16, 12);
            pt::drawKnob (g, box.removeFromLeft (box.getHeight()).toFloat(), 0.62f, 0.0f, true);
            box.removeFromLeft (18);
            pt::drawLabel (g, "The gain is the knob on the interface", box.removeFromTop (22), pt::text1);
            g.setColour (pt::text2);
            g.setFont (pt::body());
            g.drawFittedText (gainWords(), box, Justification::topLeft, 3, 1.0f);   // (wrapped, never squeezed into fewer lines)
        }
        else if (! isMidi)   // no input chosen: nothing comes in to show
        {
            g.setColour (pt::text3);
            g.setFont (pt::body());
            g.drawFittedText ("No input is chosen: choose the socket above, and the bar shows what comes in.", gainArea.withTrimmedLeft (2), Justification::centredLeft, 2);
        }
        else if (! m->plugin)
        {
            g.setColour (pt::warn);
            g.setFont (pt::body());
            g.drawText ("No sound yet: " + needs::possessive (stage.engine, *m) + " need" + (needs::isMany (stage.engine, *m) ? "" : "s") + " a plugin.", gainArea, Justification::centredLeft, true);
        }

        // the last 30 seconds: the loudest of each half second
        if (auto history30 = historyArea; ! history30.isEmpty())
        {
            pt::drawLabel (g, "The last 30 seconds", history30.removeFromTop (22), pt::text1);
            history30.removeFromTop (4);
            auto graph = history30;
            g.setColour (pt::bg0);
            g.fillRect (graph);

            if (hasInput())
            {
                const auto y1 = graph.getBottom() - graph.getHeight() * (1.0f - 6.0f / 60.0f), y2 = graph.getBottom() - graph.getHeight() * (1.0f - 18.0f / 60.0f);
                g.setColour (Colours::white.withAlpha (0.06f));
                g.fillRect (Rectangle<float> ((float) graph.getX(), y1, (float) graph.getWidth(), y2 - y1));
            }

            // its levels, as the bar's scale reads them, at its left edge, and the time along its foot
            if (graph.getHeight() >= 120)
            {
                g.setFont (pt::numbers (10.5f));

                for (const auto db : { 0, -12, -24, -36, -48 })
                {
                    const auto y = (float) graph.getBottom() - (float) graph.getHeight() * (1.0f + (float) db / 60.0f);
                    g.setColour (Colours::white.withAlpha (0.05f));
                    g.fillRect (Rectangle<float> ((float) graph.getX() + 34.0f, std::floor (y), (float) graph.getWidth() - 34.0f, 1.0f));
                    g.setColour (pt::text3);
                    g.drawText (db == 0 ? String ("0") : String::fromUTF8 ("\xe2\x88\x92") + String (-db),
                                Rectangle<float> ((float) graph.getX() + 4.0f, y - (db == 0 ? 0.0f : 7.0f), 26.0f, 14.0f), Justification::centredRight, false);
                }

                g.setColour (pt::text3);
                g.drawText ("30 s ago", graph.reduced (8, 6).removeFromBottom (14).withTrimmedLeft (30), Justification::centredLeft, false);
                g.drawText ("now", graph.reduced (8, 6).removeFromBottom (14), Justification::centredRight, false);
            }

            if (history.size() > 1)
            {
                Path p;
                const auto step = (float) graph.getWidth() / 59.0f;
                auto x = (float) graph.getRight() - step * (float) (history.size() - 1);
                p.startNewSubPath (x, (float) graph.getBottom());

                for (auto v : history)
                {
                    p.lineTo (x, (float) graph.getBottom() - (float) graph.getHeight() * v);
                    x += step;
                }

                p.lineTo (x - step, (float) graph.getBottom());
                p.closeSubPath();
                g.setColour (pt::bg5);
                g.fillPath (p);
                g.setColour (pt::text2);
                g.strokePath (p, PathStrokeType (1.2f));
            }
            else
            {
                g.setColour (pt::text3);
                g.setFont (pt::caption());
                g.drawText ("What arrives is drawn here as it plays.", graph, Justification::centred, false);
            }
        }

        // the status line
        {
            // (nothing to meter, the box above says why: no input chosen, or a MIDI instrument with no plugin; "Play
            // something" beside "No sound yet" would contradict it, the beginner-advocate's pass, 2026-12-17)
            const auto nothingToMeter = ! m->standby && ! hasInput() && (! isMidi || ! m->plugin);
            const auto recent = heard && Time::getMillisecondCounterHiRes() - heardAt < 4000.0;
            const auto colour = m->standby ? pt::text3 : recent ? pt::ok : pt::warn;
            const auto text = m->standby ? String ("On standby: nothing comes in until it is made live.")
                            : recent ? String ("Sound is coming in.") : String ("Play something: the bar should move.");
            if (! nothingToMeter)
            {
                drawDot (g, { (float) statusArea.getX() + 4.0f, (float) statusArea.getCentreY() }, colour, 8.0f);
                g.setColour (colour);
                g.setFont (pt::body());
                g.drawText (text, statusArea.withTrimmedLeft (14), Justification::centredLeft, true);
            }
        }

        // this instrument
        auto rr = right.reduced (16, 14);
        pt::drawLabel (g, "This instrument", rr.removeFromTop (24), pt::text1);
        pt::drawLabel (g, "Name", rr.removeFromTop (20), pt::text1, Justification::centredLeft, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.06f));
        rr.removeFromTop (pt::controlHeight);
        g.setColour (pt::text3);
        g.setFont (pt::caption());
        g.drawText ("Clear it to go back to the usual name.", rr.removeFromTop (24), Justification::centredLeft, true);
        rr.removeFromTop (10);
        pt::drawLabel (g, "Sounding", rr.removeFromTop (20), pt::text1, Justification::centredLeft, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.06f));
        auto state = rr.removeFromTop (44);

        if (m->type == InstrumentType::vocals)
        {
            drawDot (g, { (float) state.getX() + 4.0f, (float) state.getY() + 9.0f }, pt::ok);
            g.setColour (pt::text3);
            g.setFont (pt::caption());
            g.drawText (m->source ? "An audio source is always live." : "A microphone is always live.", state.withTrimmedLeft (14), Justification::topLeft, true);
        }
        else
        {
            const auto liveName = [this, m]
            {
                auto* owner = m->ownerId != 0 ? stage.engine.find (m->ownerId) : m;
                auto* active = owner != nullptr ? stage.engine.activeInstrument (*owner) : nullptr;
                return active != nullptr && active != m ? stage.engine.instrumentName (*active) : String();
            }();

            drawDot (g, { (float) state.getX() + 4.0f, (float) state.getY() + 9.0f }, m->standby ? pt::text3 : pt::ok);
            pt::drawLabel (g, m->standby ? "Standby" : "Live", state.withHeight (18).withTrimmedLeft (14), m->standby ? pt::text3 : pt::ok, Justification::centredLeft, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.06f));
            g.setColour (pt::text3);
            g.setFont (pt::caption());
            g.drawFittedText (m->standby ? (liveName.isNotEmpty() ? "Loaded and silent. Making it live puts the " + liveName.toLowerCase() + " on standby." : String ("Loaded and silent."))
                                         : "Choosing another instrument puts this one on standby. It stays ready but silent.",
                              state.withTrimmedTop (18), Justification::topLeft, 2);
        }

        if (stage.recording())
        {
            g.setColour (pt::warn);
            g.setFont (pt::caption());
            g.drawText (words::notWhileRecording, remove.getBounds().translated (0, pt::controlHeight + 6).withWidth (rr.getWidth()), Justification::centredLeft, true);
        }
    }

    StageTabs& stage;
};

//==============================================================================
/** PLUGINS (Design/10 4.4): the chain column (its input, its plugin, to the mixes) and the plugin itself (PlayerScreen). */
class StageTabs::PluginsPage final : public Component
{
public:
    explicit PluginsPage (StageTabs& s, PlayerScreen& screen)  : stage (s), plugin (screen)
    {
        addAndMakeVisible (plugin);   // (its one parent: it is shown and hidden with this page, never moved)

        change.text = "Change...";
        change.onClick = [this] { plugin.showPluginList(); stage.refresh(); };
        open.text = "Open full size";
        open.icon = pt::Icon::window;
        open.onClick = [this] { plugin.toggleOwnWindow(); stage.refresh(); };
        previous.icon = pt::Icon::chevronLeft;
        next.icon = pt::Icon::chevronRight;
        previous.outlined = next.outlined = false;
        previous.onClick = [this] { step (-1); };
        next.onClick = [this] { step (1); };
        preset.icon = pt::Icon::scene;
        preset.onClick = [this] { plugin.showPresetMenu (preset.getScreenBounds()); };
        save.text = "Save";
        saveAs.text = "Save as";
        save.outlined = saveAs.outlined = false;
        save.onClick = [this] { plugin.saveChangesToPreset(); };
        saveAs.onClick = [this] { plugin.saveNewPreset(); };
        back.text = "Put it back";
        back.outlined = false;
        back.onClick = [this] { plugin.putEditedBack(); stage.refresh(); };

        for (const auto& [b, page, text] : { std::tuple (&pedals, PluginPage::pedals, "Pedals"), std::tuple (&amp, PluginPage::amp, "Amp"), std::tuple (&cab, PluginPage::cab, "Cab") })
        {
            b->text = text;
            b->onClick = [this, which = page] { if (auto* m = stage.instrument()) { stage.engine.showPluginPage (*m, which); shownPage = which; stage.refresh(); } };
            addChildComponent (b);
        }

        ui::setHelp (change, "Change...", "The list of plugins for this instrument. Its settings are kept if you come back to it.");
        ui::setHelp (open, "Open full size", "The plugin in a window of its own, as large as it likes. (Cmd Return)");
        ui::setHelp (preset, "Preset", "The plugin's presets, as the phones list them.");

        for (auto* c : std::initializer_list<Component*> { &change, &open, &previous, &next, &preset, &save, &saveAs, &back })
            addChildComponent (c);
    }

    PlayerScreen& plugin;
    pt::Button change, open, previous, next, save, saveAs, back, pedals, amp, cab;
    pt::MenuField preset;
    Rectangle<int> column, card, head, well;
    std::optional<PluginPage> shownPage;
    String headName, headLine;
    int shownFor = 0;

    void step (int direction)
    {
        auto* m = stage.instrument();

        if (m != nullptr && m->plugin && m->plugin->name == "Neural Amp Modeler")
            plugin.stepPreset (direction);
        else if (auto* processor = m != nullptr ? m->processor() : nullptr)
        {
            const auto n = processor->getNumPrograms();

            if (n > 1)
                processor->setCurrentProgram ((processor->getCurrentProgram() + direction + n) % n);
        }

        stage.refresh();
    }

    bool builtInAmp() const
    {
        auto* m = stage.instrument();
        return m != nullptr && m->plugin && m->plugin->name == "Neural Amp Modeler";
    }

    void fill()
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        if (shownFor != m->id)
        {
            shownFor = m->id;
            shownPage.reset();
        }

        const auto hasPlugin = m->plugin.has_value();
        const auto list = plugin.listShown();
        const auto taking = stage.recording();
        change.setVisible (hasPlugin && ! list);
        change.setEnabled (! taking);
        ui::setHelp (change, "Change...", taking ? words::notWhileRecording : String ("The list of plugins for this instrument. Its settings are kept if you come back to it."));
        open.setVisible (hasPlugin && ! list && m->processor() != nullptr);
        open.text = plugin.state() == PlayerScreen::State::ownWindow ? "Show it here" : "Open full size";
        const auto presets = hasPlugin && ! list && m->processor() != nullptr && (plugin.presetReadable() || builtInAmp());
        preset.setVisible (presets);
        previous.setVisible (presets);
        next.setVisible (presets);
        preset.text = plugin.presetName().isNotEmpty() ? plugin.presetName() : String ("No preset");
        preset.unit = plugin.presetEdited() ? "edited" : String();
        save.setVisible (presets && builtInAmp());
        saveAs.setVisible (presets && builtInAmp());
        back.setVisible (! list && m->edited.has_value());
        back.text = m->edited && m->edited->name.isNotEmpty() ? "Put my edited " + m->edited->name + " back" : String ("Put my own settings back");

        const auto pages = hasPlugin && m->processor() != nullptr && (builtInAmp() || presets::pageNumber (m->plugin->name, presets::Page::amp) >= 0);
        pedals.setVisible (pages);
        amp.setVisible (pages);
        cab.setVisible (pages && builtInAmp());

        for (auto* b : { &pedals, &amp, &cab })
            b->lit = shownPage.has_value() && ((b == &pedals && *shownPage == PluginPage::pedals) || (b == &amp && *shownPage == PluginPage::amp) || (b == &cab && *shownPage == PluginPage::cab));

        headName = list ? "Choose a plugin for " + needs::possessive (stage.engine, *m) : needs::soundName (*m);
        headLine = longName (stage.engine, *m) + (plugin.state() == PlayerScreen::State::plugin ? dot + "its own window, drawn here" : String());
        resized();
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 0).withTrimmedBottom (14);
        column = r.removeFromLeft (getWidth() < 1340 ? 230 : 270);
        r.removeFromLeft (16);
        head = r.removeFromTop (44);
        well = r.withTrimmedTop (4);

        auto row = head.withTrimmedLeft (jmin (210, head.getWidth() / 4));
        change.setBounds (row.removeFromLeft (100).withSizeKeepingCentre (96, pt::controlHeight));
        open.setBounds (row.removeFromRight (jmax (150, open.idealWidth())).withSizeKeepingCentre (jmax (150, open.idealWidth()), pt::controlHeight));
        row.removeFromRight (20);
        auto presetRow = row.withSizeKeepingCentre (jmin (row.getWidth(), 460), pt::controlHeight);
        previous.setBounds (presetRow.removeFromLeft (28));
        next.setBounds (presetRow.removeFromLeft (28));
        presetRow.removeFromLeft (6);

        if (save.isVisible())
        {
            saveAs.setBounds (presetRow.removeFromRight (78));
            save.setBounds (presetRow.removeFromRight (56));
            presetRow.removeFromRight (6);
        }

        preset.setBounds (presetRow);

        // the chain column: input, the plugin card, to the mixes
        auto c = column.reduced (12, 14);
        c.removeFromTop (24 + 26 + 24 + 10);   // PLUGINS, the instrument, its input
        card = c.removeFromTop (pedals.isVisible() ? 96 : 66);
        auto buttons = card.reduced (12, 10).removeFromBottom (22);
        const auto n = cab.isVisible() ? 3 : 2;
        const auto w = (buttons.getWidth() - (n - 1) * 4) / n;

        for (auto* b : { &pedals, &amp, &cab })
            if (b->isVisible())
            {
                b->setBounds (buttons.removeFromLeft (w));
                buttons.removeFromLeft (4);
            }

        back.setBounds (well.getX(), well.getY(), jmin (well.getWidth(), back.idealWidth() + 20), 0);
        plugin.setHome (well);
        plugin.setBounds (well);
    }

    void paint (Graphics& g) override
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        pt::drawPanel (g, column);
        auto c = column.reduced (12, 14);
        auto top = c.removeFromTop (24);
        pt::drawLabel (g, "Plugins", top, pt::text1);
        g.setColour (pt::text3);
        g.setFont (pt::caption());
        g.drawText ("its plugin", top, Justification::centredRight, false);

        auto who = c.removeFromTop (26);
        pt::drawIcon (g, pt::iconFor (*m), who.removeFromLeft (18).toFloat().withSizeKeepingCentre (15.0f, 15.0f), stage.colourOf (*m), 1.5f);
        who.removeFromLeft (8);
        pt::drawLabel (g, longName (stage.engine, *m), who, pt::text1, Justification::centredLeft, pt::font (11.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        pt::drawLabel (g, m->type == InstrumentType::vocals ? String ("Always live") : m->standby ? String ("Standby") : String ("Live"), who, m->standby ? pt::text3 : pt::ok,
                       Justification::centredRight, pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));

        // the wire from the input to the card and on to the mixes
        const auto wireX = (float) c.getX() + 7.0f;
        auto input = c.removeFromTop (24);
        pt::drawIcon (g, pt::Icon::input, input.removeFromLeft (14).toFloat().withSizeKeepingCentre (12.0f, 12.0f), pt::text3, 1.4f);
        input.removeFromLeft (10);
        g.setColour (pt::text3);
        g.setFont (pt::caption());
        g.drawText (m->inputChannel >= 0 ? stage.engine.inputName (m->inputChannel) : m->midiInput.isNotEmpty() ? m->midiInput : String ("No input"), input, Justification::centredLeft, true);
        g.setColour (pt::line2);
        g.fillRect (Rectangle<float> (wireX, (float) input.getBottom(), 1.0f, (float) card.getY() - (float) input.getBottom()));

        const auto standby = m->standby;
        g.setColour (pt::bg2);
        g.fillRoundedRectangle (card.toFloat(), pt::cornerControl);
        g.setColour (standby ? pt::line2 : pt::text1);
        g.drawRoundedRectangle (card.toFloat().reduced (0.75f), pt::cornerControl, 1.5f);
        auto inner = card.reduced (12, 10);
        auto line1 = inner.removeFromTop (20);
        const auto kind = m->isInstrumentPlugin() ? (m->type == InstrumentType::drums ? "DRUMS" : "KEYS") : m->plugin ? (m->type == InstrumentType::guitar || m->type == InstrumentType::bass ? "AMP" : "EFFECT") : "";
        g.setColour (pt::text3);
        g.setFont (pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        g.drawText (kind, line1.removeFromRight (50), Justification::centredRight, false);
        g.setColour (standby ? pt::text3 : pt::text1);
        g.setFont (pt::name());
        g.drawText (needs::soundName (*m), line1, Justification::centredLeft, true);
        g.setColour (pt::text3);
        g.setFont (pt::caption());
        const auto presetName = plugin.presetName();
        g.drawText (! m->plugin ? String (needs::isDirect (*m) ? needs::directLine : "No plugin chosen")
                    : presetName.isNotEmpty() ? "Preset: " + presetName + (plugin.presetEdited() ? " (edited)" : "") : String ("Its own settings"),
                    inner.removeFromTop (18), Justification::centredLeft, true);

        g.setColour (pt::line2);
        g.fillRect (Rectangle<float> (wireX, (float) card.getBottom(), 1.0f, 18.0f));
        auto out = Rectangle<int> (c.getX(), card.getBottom() + 12, c.getWidth(), 20);
        pt::drawIcon (g, pt::Icon::mix, out.removeFromLeft (14).toFloat().withSizeKeepingCentre (12.0f, 12.0f), pt::text3, 1.4f);
        out.removeFromLeft (10);
        g.setColour (pt::text3);
        g.drawText ("To the mixes", out, Justification::centredLeft, false);

        auto foot = column.reduced (14, 14).removeFromBottom (60);
        g.setFont (pt::caption());
        g.setColour (stage.recording() ? pt::warn : pt::text3);
        auto* p = stage.player();
        g.drawFittedText (stage.recording() ? String ("Recording: plugins can't be changed. Presets can.")
                          : "Each instrument has its own plugin." + (p != nullptr && stage.groupOf (*p).size() > 1 ? " Choose another of " + p->name + "'s instruments above to see its plugin." : String()),
                          foot, Justification::bottomLeft, 4);

        // the head over the plugin
        auto h = head.withWidth (jmin (210, head.getWidth() / 4));
        g.setColour (pt::text1);
        g.setFont (pt::name().boldened());
        g.drawText (headName, h.removeFromTop (24).translated (0, 2), Justification::bottomLeft, true);
        g.setColour (pt::text3);
        g.setFont (pt::caption());
        g.drawText (headLine, h, Justification::topLeft, true);

        g.setColour (pt::bg0);
        g.fillRoundedRectangle (well.toFloat(), pt::cornerControl);
    }

    StageTabs& stage;
};

//==============================================================================
/** OUTPUT (Design/10 4.6 and 5): where the mix plays, as a list, and its level. */
class StageTabs::OutputPage final : public Component
{
public:
    explicit OutputPage (StageTabs& s)  : stage (s)
    {
        setRepaintsOnMouseActivity (true);
        knob.showValue = true;
        knob.onChange = [this] (float db)
        {
            if (stage.tab == mainTab)                                   stage.engine.setMasterDb (db);
            else if (auto* p = stage.player(); p != nullptr)            stage.engine.setMixLevelDb (*p, db);

            stage.refresh();
        };
        addAndMakeVisible (knob);
    }

    pt::Knob knob;
    std::vector<MixerPanel::OutputRow> rows;
    std::vector<Rectangle<int>> rowAreas;
    Rectangle<int> left, right, meterArea, limArea, wordsArea;
    float shownLevel = 0.0f;
    bool limOn = false, tooLoud = false;

    int mixId() const   { return stage.tab == mainTab ? 0 : stage.tab; }

    void fill()
    {
        rows = stage.mixer->outputRows (mixId());
        auto* p = stage.player();
        knob.lowest = -60.0f;
        knob.highest = stage.tab == mainTab ? 6.0f : ChannelStrip::highestDb;
        knob.zeroDb = -60.0f;
        knob.setValue (stage.tab == mainTab ? stage.engine.masterDb : p != nullptr ? p->mixLevelDb : 0.0f);
        knob.setEnabled (stage.tab == mainTab || (p != nullptr && p->mixIndex >= 0));
        ui::setHelp (knob, stage.tab == mainTab ? "Speaker volume" : "Mix level",
                     stage.tab == mainTab ? "How loud the speakers are, after every channel. Players' headphones do not change. Ear protection after it is always on."
                                          : "How loud " + (p != nullptr ? p->name : String()) + "'s headphones are, after all their channels.");
        resized();
        repaint();
    }

    void tick()
    {
        if (! isVisible())
            return;

        auto* p = stage.player();
        const auto level = stage.tab == mainTab ? stage.engine.masterLevel : p != nullptr ? p->mixMeter : 0.0f;
        const auto lim = stage.tab == mainTab ? stage.engine.limiterDb > 0.3f : p != nullptr && p->mixLimiterDb > 0.3f;
        const auto loud = stage.tab == mainTab ? stage.engine.limiterDb >= Member::tooLoudDb : p != nullptr && p->mixTooLoud;

        if (std::abs (pt::meterAt (level) - shownLevel) > 0.002f || lim != limOn || loud != tooLoud)
        {
            shownLevel = pt::meterAt (level);
            limOn = lim;
            tooLoud = loud;
            repaint (right);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16, 0).withTrimmedBottom (14);
        left = r.removeFromLeft (jmin (430, r.getWidth() / 3));
        r.removeFromLeft (12);
        right = r;

        rowAreas.clear();
        auto l = left.reduced (8, 14);
        l.removeFromTop (30);

        for (const auto& row : rows)
        {
            const auto twoLines = row.code < 0 || ! row.stereo;
            rowAreas.push_back (l.removeFromTop (twoLines ? 50 : 40));
            l.removeFromTop (4);
        }

        auto c = right.reduced (16, 14).withTrimmedTop (30).withTrimmedBottom (40);
        auto mid = c.withSizeKeepingCentre (jmin (c.getWidth(), 320), jmin (c.getHeight(), 330));
        meterArea = mid.removeFromRight (26).withSizeKeepingCentre (24, jmin (mid.getHeight(), 320));
        mid.removeFromRight (30);
        auto k = mid.withTrimmedBottom (80);
        knob.setBounds (k.withSizeKeepingCentre (jmin (k.getWidth(), 170), jmin (k.getHeight(), 210)));
        limArea = mid.removeFromBottom (70).removeFromTop (26);
        wordsArea = limArea.translated (0, 28);
    }

    void paint (Graphics& g) override
    {
        auto* p = stage.player();
        const auto main = stage.tab == mainTab;

        if (! main && p == nullptr)
            return;

        pt::drawPanel (g, left);
        pt::drawPanel (g, right);
        auto l = left.reduced (16, 14);
        auto head = l.removeFromTop (24);
        pt::drawLabel (g, main ? "Output" : "Hears through", head, pt::text1);
        g.setColour (pt::text3);
        g.setFont (pt::caption());
        g.drawText (main ? String ("where the room's speakers are plugged in") : "where " + p->name + "'s headphones are plugged in", head, Justification::centredRight, true);

        const auto mouse = getMouseXYRelative();

        for (size_t i = 0; i < rows.size() && i < rowAreas.size(); ++i)
        {
            const auto& row = rows[i];
            auto a = rowAreas[i];
            const auto over = a.contains (mouse) && isMouseOver() && row.available;

            if (row.chosen || over)
            {
                g.setColour (row.chosen ? pt::bg5 : pt::bg4);
                g.fillRoundedRectangle (a.toFloat(), pt::cornerControl);
            }

            a.reduce (14, 0);
            const auto radio = a.removeFromLeft (16).withSizeKeepingCentre (16, 16).toFloat();
            g.setColour (row.chosen ? pt::text1 : pt::text3);
            g.drawEllipse (radio.reduced (0.75f), 1.5f);

            if (row.chosen)
                g.fillEllipse (radio.reduced (4.5f));

            a.removeFromLeft (12);

            if (row.chosen && row.available && row.code >= 0)   // (Off is not a good answer: no tick)
                pt::drawIcon (g, pt::Icon::check, a.removeFromRight (16).toFloat().withSizeKeepingCentre (16.0f, 16.0f), pt::ok, 1.8f);

            const auto second = row.code < 0 ? row.who : ! row.stereo ? String (main ? "left and right together" : "same sound in both ears") : String();
            auto title = second.isNotEmpty() ? a.withTrimmedBottom (a.getHeight() / 2) : a;
            g.setColour (row.available ? pt::text1 : pt::warn);
            g.setFont (pt::name().boldened());
            g.drawText (row.code < 0 ? String ("Off") : row.text, title, second.isNotEmpty() ? Justification::bottomLeft : Justification::centredLeft, true);

            if (second.isNotEmpty())
            {
                g.setColour (pt::text3);
                g.setFont (pt::caption());
                g.drawText (second, a.withTrimmedTop (a.getHeight() / 2), Justification::topLeft, true);
            }

            if (row.code >= 0 && row.who.isNotEmpty())
            {
                g.setColour (pt::text3);
                g.setFont (pt::caption());
                g.drawText (row.who, title.withTrimmedRight (row.chosen ? 6 : 0), Justification::centredRight, true);
            }
        }

        // the level
        auto r = right.reduced (16, 14);
        auto rhead = r.removeFromTop (24);
        pt::drawLabel (g, main ? "Speaker volume" : "Mix level", rhead, pt::text1);
        g.setColour (pt::text3);
        g.setFont (pt::caption());
        g.drawText (main ? String ("the last level before the speakers") : "how loud " + p->name + "'s headphones are", rhead, Justification::centredRight, true);

        if (! main && p->mixIndex < 0)
        {
            g.setColour (pt::warn);
            g.setFont (pt::body());
            g.drawText ("No mix of their own: only eight players can have one.", r, Justification::centred, true);
            return;
        }

        const auto m = meterArea.toFloat();
        pt::drawMeter (g, m.withWidth (m.getWidth() * 0.5f - 2.0f), shownLevel, true);
        pt::drawMeter (g, m.withLeft (m.getCentreX() + 2.0f), shownLevel * 0.97f, true);

        // the limiter's light: plain words for what it does (beginner-advocate, 2026-12-17: "Ear protection", not
        // "Safety limiter", not LIM). It is always on in the engine (MasterProcessor: the Main mix and every mix).
        const auto label = String ("Ear protection: always on");
        const auto w = 14 + pt::width (pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f), label.toUpperCase());
        auto lim = limArea.withSizeKeepingCentre (w, limArea.getHeight());
        const auto filled = tooLoud;
        g.setColour (filled ? pt::warn : limOn ? pt::warn : pt::textOff);

        if (filled)   g.fillEllipse (lim.removeFromLeft (8).withSizeKeepingCentre (8, 8).toFloat());
        else          g.drawEllipse (lim.removeFromLeft (8).withSizeKeepingCentre (8, 8).toFloat().reduced (0.5f), 1.2f);

        lim.removeFromLeft (6);
        pt::drawLabel (g, label, lim, filled || limOn ? pt::warn : pt::text3, Justification::centredLeft, pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));

        g.setFont (pt::body().boldened());
        g.setColour (pt::warn);

        if (filled)
            g.drawText (main ? String ("Too loud: lower Speaker volume") : String ("Too loud: lower Mix level"), wordsArea, Justification::centred, false);

        g.setColour (pt::text3);
        g.setFont (pt::body());
        g.drawText (main ? String ("Set each channel's level in Mix; this is the room's last level before the speakers.")
                         : String ("Turn the interface's headphone knob for this output to set how loud it can go; set the balance of the band in Mix."),
                    right.reduced (16, 14).removeFromBottom (22), Justification::centredLeft, true);
    }

    void mouseUp (const MouseEvent& e) override
    {
        for (size_t i = 0; i < rows.size() && i < rowAreas.size(); ++i)
            if (rowAreas[i].contains (e.getPosition()) && rows[i].available)
            {
                stage.mixer->chooseOutputFor (mixId(), rows[i].code);
                stage.refresh();
                return;
            }
    }

    StageTabs& stage;
};

//==============================================================================
/** ADD PLAYER (Design/10 6): "What do they play?" with six tiles and the saved players. */
class StageTabs::AddPage final : public Component
{
public:
    explicit AddPage (StageTabs& s)  : stage (s)
    {
        setRepaintsOnMouseActivity (true);
        cancel.text = "Cancel";
        cancel.onClick = [this] { stage.showTab (stage.players().isEmpty() ? mainTab : stage.players().getLast()->id); };
        addAndMakeVisible (cancel);
    }

    struct Tile { String name; InstrumentType type; bool acoustic = false, source = false; pt::Icon icon; Rectangle<int> area; };
    std::vector<Tile> tiles { { "Guitar", InstrumentType::guitar, false, false, pt::Icon::guitar, {} }, { "Bass", InstrumentType::bass, false, false, pt::Icon::bass, {} },
                              { "Drums", InstrumentType::drums, false, false, pt::Icon::drums, {} }, { "Keys", InstrumentType::keys, false, false, pt::Icon::keys, {} },
                              { "Vocals", InstrumentType::vocals, false, false, pt::Icon::voice, {} }, { "Audio source", InstrumentType::vocals, false, true, pt::Icon::source, {} } };
    struct Saved { String uid, name, summary; Rectangle<int> area; };
    std::vector<Saved> saved;
    pt::Button cancel;
    Rectangle<int> panel;

    void fill()
    {
        saved.clear();

        for (const auto& s : stage.engine.savedMembers())
            saved.push_back ({ s.uid, s.name, s.summary, {} });

        resized();
        repaint();
    }

    void resized() override
    {
        panel = getLocalBounds().reduced (16, 0).withTrimmedBottom (14);
        auto r = panel.reduced (32, 28);
        r.removeFromTop (70);
        auto row = r.removeFromTop (150).withSizeKeepingCentre (jmin (r.getWidth(), 6 * 150 + 5 * 12), 150);

        for (auto& t : tiles)
        {
            t.area = row.removeFromLeft (150);
            row.removeFromLeft (12);
        }

        r.removeFromTop (30);
        auto list = r.withSizeKeepingCentre (jmin (r.getWidth(), 6 * 150 + 5 * 12), r.getHeight());
        list.removeFromTop (saved.empty() ? 0 : 26);

        for (auto& s : saved)
            s.area = list.removeFromTop (28).withWidth (360);

        cancel.setBounds (list.removeFromTop (60).removeFromBottom (pt::controlHeight).withWidth (110));
    }

    void paint (Graphics& g) override
    {
        pt::drawPanel (g, panel);
        auto r = panel.reduced (32, 28);
        pt::drawLabel (g, "What do they play?", r.removeFromTop (30), pt::text1, Justification::centred, pt::font (18.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        g.setColour (pt::text3);
        g.setFont (pt::body());
        g.drawText ("Choose one. More instruments or a microphone can be added later, with the + beside their name.", r.removeFromTop (24), Justification::centred, true);
        const auto mouse = getMouseXYRelative();
        const auto taking = stage.recording();

        for (const auto& t : tiles)
        {
            const auto over = t.area.contains (mouse) && isMouseOver() && ! taking;
            g.setColour (over ? pt::bg5 : pt::bg4);
            g.fillRoundedRectangle (t.area.toFloat(), pt::cornerCard);
            auto a = t.area.reduced (10, 18);
            pt::drawIcon (g, t.icon, a.removeFromTop (70).toFloat().withSizeKeepingCentre (48.0f, 48.0f), taking ? pt::textOff : pt::identity (t.type, t.source), 1.6f);
            pt::drawLabel (g, t.name, a.withTrimmedTop (10), taking ? pt::textOff : pt::text1, Justification::centredTop);
        }

        if (! saved.empty())
        {
            auto first = saved.front().area.translated (0, -26);
            pt::drawLabel (g, "Saved players", first, pt::text1);

            for (const auto& s : saved)
            {
                g.setColour (s.area.contains (mouse) && isMouseOver() ? pt::text1 : pt::text2);
                g.setFont (pt::body().boldened());
                g.drawText (s.name, s.area, Justification::centredLeft, false);
                g.setColour (pt::text3);
                g.setFont (pt::caption());
                g.drawText (s.summary, s.area.withTrimmedLeft (pt::width (pt::body().boldened(), s.name) + 10), Justification::centredLeft, true);
            }
        }

        if (taking)
        {
            g.setColour (pt::warn);
            g.setFont (pt::body());
            g.drawText (words::notWhileRecording, tiles.front().area.withY (tiles.front().area.getBottom() + 6).withRight (tiles.back().area.getRight()).withHeight (20), Justification::centred, false);
        }
    }

    void add (const Tile& t)
    {
        if (stage.recording())
            return stage.say (words::notWhileRecording);

        Member* m = nullptr;

        if (t.source)
        {
            // an audio source alone is a player whose own Member is the source (as a phone's addMember with source)
            m = stage.engine.addPlayer (InstrumentType::vocals);

            if (m != nullptr)
                m->source = true;
        }
        else
        {
            m = stage.engine.addPlayer (t.type, t.acoustic);
        }

        if (m == nullptr)
            return;

        stage.engine.touch();
        stage.added (m->id);
        stage.showPage (Page::input);
    }

    void mouseUp (const MouseEvent& e) override
    {
        for (const auto& t : tiles)
            if (t.area.contains (e.getPosition()))
                return add (t);

        for (const auto& s : saved)
            if (s.area.contains (e.getPosition()))
            {
                if (stage.recording())
                    return stage.say (words::notWhileRecording);

                if (auto* m = stage.engine.addSavedMember (s.uid))
                    stage.added (m->id);

                return;
            }
    }

    StageTabs& stage;
};

//==============================================================================
/** THE SCENE BAR in the top bar (Design/10 D8, the beginner-advocate's MUST 3): SCENE over the field, ‹ › joined to it,
    Update scene, Save as new scene. */
class StageTabs::SceneBar final : public Component
{
public:
    explicit SceneBar (StageTabs& s)  : stage (s)
    {
        previous.icon = pt::Icon::chevronLeft;
        next.icon = pt::Icon::chevronRight;
        previous.onClick = [this] { stage.engine.stepScene (-1); stage.refresh(); };
        next.onClick = [this] { stage.engine.stepScene (1); stage.refresh(); };
        field.icon = pt::Icon::scene;
        field.onClick = [this] { showMenu(); };
        update.text = "Update scene";
        saveAs.text = "Save as new scene";
        update.outlined = saveAs.outlined = false;
        update.onClick = [this] { stage.updateScene(); };
        saveAs.onClick = [this] { stage.saveNewScene(); };
        ui::setHelp (previous, "Previous scene", "Page Up");
        ui::setHelp (next, "Next scene", "Page Down");
        ui::setHelp (field, "Scene", "A scene is the band's whole setup saved by name: who plays what, plugins and levels. Click: the setlist.");
        ui::setHelp (update, "Update scene", "The scene shown is replaced with the band as it is now. (Cmd S)");
        ui::setHelp (saveAs, "Save as new scene", "The band as it is now, as a new scene; then type its name. (Shift Cmd S)");

        for (auto* c : std::initializer_list<Component*> { &previous, &next, &field, &update, &saveAs })
            addAndMakeVisible (c);
    }

    pt::Button previous, next, update, saveAs;
    pt::MenuField field;
    std::unique_ptr<TextEditor> naming;

    static constexpr int idealWidth = 26 + 250 + 26 + 16 + 130 + 160;

    void fill()
    {
        auto& e = stage.engine;
        const auto current = e.currentScene;
        auto* scene = e.scenes[current];
        field.text = scene != nullptr ? String (current + 1) + "   " + scene->name : e.scenes.isEmpty() ? String ("No scenes yet") : String ("Choose a scene");
        field.textColour = scene != nullptr ? pt::text1 : pt::text3;
        previous.setEnabled (current > 0);
        next.setEnabled (current + 1 < e.scenes.size() && current >= 0);
        update.setEnabled (scene != nullptr && ! stage.recording());
        saveAs.setEnabled (! e.members.isEmpty());
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const auto narrow = getWidth() < idealWidth;   // (narrow: the field gives way first, then the words; the setlist menu has both always)
        update.text = getWidth() < 470 ? "Update" : "Update scene";
        saveAs.text = getWidth() < 470 ? "Save as new" : "Save as new scene";
        update.setVisible (getWidth() >= 380);
        saveAs.setVisible (getWidth() >= 380);

        if (! update.isVisible())
        {
            auto row = r.withTrimmedTop (14).withSizeKeepingCentre (r.getWidth(), pt::controlHeight).translated (0, 6);
            previous.setBounds (row.removeFromLeft (26));
            next.setBounds (row.removeFromRight (26));
            field.setBounds (row);
            return;
        }

        const auto saveW = saveAs.idealWidth(), updateW = update.idealWidth();
        saveAs.setBounds (r.removeFromRight (saveW).withSizeKeepingCentre (saveW, pt::controlHeight));
        update.setBounds (r.removeFromRight (updateW).withSizeKeepingCentre (updateW, pt::controlHeight));
        r.removeFromRight (narrow ? 8 : 16);
        auto row = r.withTrimmedTop (14).withSizeKeepingCentre (r.getWidth(), pt::controlHeight).translated (0, 6);
        previous.setBounds (row.removeFromLeft (26));
        next.setBounds (row.removeFromRight (26));
        field.setBounds (row);

        if (naming != nullptr)
            naming->setBounds (field.getBounds());
    }

    void paint (Graphics& g) override
    {
        // SCENE over the field (as SONG over the song), the arrows joined to it
        pt::drawLabel (g, "Scene", field.getBounds().withY (0).withHeight (16).translated (-26, 2), pt::text3, Justification::centredLeft, pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        const auto joined = previous.getBounds().getUnion (next.getBounds()).toFloat();
        g.setColour (pt::bg4);
        g.fillRoundedRectangle (joined, pt::cornerControl);
        g.setColour (pt::bg2);
        g.fillRect (previous.getRight(), previous.getY(), 1, previous.getHeight());
        g.fillRect (next.getX() - 1, next.getY(), 1, next.getHeight());
    }

    void showMenu()
    {
        auto& e = stage.engine;
        PopupMenu menu;
        menu.addSectionHeader ("Setlist");

        for (int i = 0; i < e.scenes.size(); ++i)
            menu.addItem (i + 1, String (i + 1) + "  " + e.scenes[i]->name, true, i == e.currentScene);

        if (e.scenes.isEmpty())
            menu.addItem (-1, "No scenes yet: Save as new scene keeps the band as it is", false, false);

        menu.addSeparator();
        menu.addItem (2000, "Update scene", e.scenes[e.currentScene] != nullptr && ! stage.recording());
        menu.addItem (2001, "Save as new scene...", ! e.members.isEmpty());

        if (auto* scene = e.scenes[e.currentScene])
        {
            menu.addSeparator();
            menu.addItem (1000, "Rename \"" + scene->name + "\"...");
            menu.addItem (1001, "Move up", e.currentScene > 0);
            menu.addItem (1002, "Move down", e.currentScene + 1 < e.scenes.size());
            menu.addItem (1003, "Delete \"" + scene->name + "\"...");
        }

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (field), [safe = SafePointer<SceneBar> (this)] (int chosen)
        {
            if (safe == nullptr || chosen == 0)
                return;

            auto& engine = safe->stage.engine;
            const auto current = engine.currentScene;

            if (chosen > 0 && chosen <= engine.scenes.size())   engine.recallScene (chosen - 1);
            else if (chosen == 1000)                             safe->rename (current);
            else if (chosen == 2000)                             safe->stage.updateScene();
            else if (chosen == 2001)                             safe->stage.saveNewScene();
            else if (chosen == 1001)                             engine.moveScene (current, -1);
            else if (chosen == 1002)                             engine.moveScene (current, 1);
            else if (chosen == 1003)
                if (auto* scene = engine.scenes[current])
                    confirm (*safe, "Delete \"" + scene->name + "\"?", words::cantUndo, "Delete", [safe, current] { if (safe != nullptr) { safe->stage.engine.deleteScene (current); safe->stage.refresh(); } });

            safe->stage.refresh();
        });
    }

    void rename (int index)
    {
        auto* scene = stage.engine.scenes[index];

        if (scene == nullptr)
            return;

        naming = std::make_unique<TextEditor>();
        naming->setFont (pt::body());
        naming->setColour (TextEditor::backgroundColourId, pt::bg0);
        naming->setColour (TextEditor::textColourId, pt::text1);
        naming->setColour (TextEditor::outlineColourId, pt::text1);
        naming->setColour (TextEditor::focusedOutlineColourId, pt::text1);
        naming->setIndents (12, 7);
        naming->setText (scene->name, false);
        ui::setHelp (*naming, "Scene's name", "Return: keep it. Escape: as it was.");
        addAndMakeVisible (*naming);
        naming->setBounds (field.getBounds());
        naming->selectAll();
        naming->grabKeyboardFocus();

        const auto finish = [safe = SafePointer<SceneBar> (this), index] (bool keep)
        {
            MessageManager::callAsync ([safe, index, keep]
            {
                if (safe == nullptr || safe->naming == nullptr)
                    return;

                const auto name = safe->naming->getText().trim();
                safe->naming.reset();

                if (keep && name.isNotEmpty())
                    safe->stage.engine.renameScene (index, name);

                safe->stage.refresh();
            });
        };

        naming->onReturnKey = [finish] { finish (true); };
        naming->onFocusLost = [finish] { finish (true); };
        naming->onEscapeKey = [finish] { finish (false); };
    }

    StageTabs& stage;
};

//==============================================================================
/** THE FOOTER's left part (Design/10 D9): Click, Tap and the tempo, the time signature and beat lights, the phones. The
    window puts the help line, the audio read-out and Settings to its right. */
class StageTabs::Footer final : public Component
{
public:
    explicit Footer (StageTabs& s)  : stage (s)   { setRepaintsOnMouseActivity (true); }

    Rectangle<int> click, tap, bpm, signature, beats, phones;
    std::unique_ptr<TextEditor> typing;

    int idealWidth() const   { return phones.getRight() + 16; }

    void layout()
    {
        auto r = getLocalBounds().withTrimmedLeft (14);
        const auto item = [&] (int w) { auto a = r.removeFromLeft (w); r.removeFromLeft (14); return a; };
        click = item (84);
        tap = item (34);
        r.removeFromLeft (-10);
        bpm = item (72);
        signature = item (30);
        beats = item (12 * jlimit (1, 7, stage.engine.transport.beatsPerBar.load()));
        const auto n = stage.phonesSeen != nullptr ? stage.phonesSeen() : 0;
        phones = item (24 + pt::width (pt::label(), phoneWords (n).toUpperCase()));
    }

    static String phoneWords (int n)   { return n == 0 ? String ("No phones connected") : n == 1 ? String ("1 phone connected") : String (n) + " phones connected"; }

    void paint (Graphics& g) override
    {
        g.fillAll (pt::bg0);
        const auto mouse = getMouseXYRelative();
        const auto over = [&] (Rectangle<int> r) { return isMouseOver() && r.contains (mouse); };
        const auto f = pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.06f);
        const auto& t = stage.engine.transport;

        auto c = click;
        pt::drawIcon (g, pt::Icon::metronome, c.removeFromLeft (14).toFloat().withSizeKeepingCentre (13.0f, 13.0f), t.clickOn.load() ? pt::text1 : pt::text3, 1.4f);
        c.removeFromLeft (6);
        pt::drawLabel (g, "Click", c.removeFromLeft (pt::width (f, "CLICK")), over (click) || t.clickOn.load() ? pt::text1 : pt::text3, Justification::centredLeft, f);
        c.removeFromLeft (6);
        g.setColour (t.clickOn.load() ? pt::ok : pt::text3);
        g.setFont (pt::font (10.0f, ui::Weight::bold));
        g.drawText (t.clickOn.load() ? "ON" : "OFF", c, Justification::centredLeft, false);

        pt::drawLabel (g, "Tap", tap, over (tap) ? pt::text1 : pt::text2, Justification::centredLeft, f);

        if (typing == nullptr)
            pt::drawValue (g, bpmText (t.bpm.load()), "BPM", bpm, Justification::left, pt::numbers (12.0f, ui::Weight::bold), over (bpm) ? pt::text1 : pt::text1);

        pt::drawLabel (g, String (t.beatsPerBar.load()) + "/4", signature, over (signature) ? pt::text1 : pt::text2, Justification::centredLeft, f);
        const auto now = t.beatInBar.load();

        for (int i = 0; i < jlimit (1, 7, t.beatsPerBar.load()); ++i)
            drawDot (g, { (float) beats.getX() + 4.0f + 12.0f * (float) i, (float) beats.getCentreY() }, i == now ? pt::text1 : pt::textOff, 5.0f);

        const auto n = stage.phonesSeen != nullptr ? stage.phonesSeen() : 0;
        auto p = phones;
        pt::drawIcon (g, pt::Icon::phone, p.removeFromLeft (14).toFloat().withSizeKeepingCentre (13.0f, 13.0f), pt::text2, 1.4f);
        p.removeFromLeft (8);
        pt::drawLabel (g, phoneWords (n), p, over (phones) ? pt::text1 : pt::text2, Justification::centredLeft, f);

        g.setColour (pt::line2);

        for (auto* r : { &click, &bpm, &beats, &phones })
            g.fillRect (r->getRight() + 7, 8, 1, getHeight() - 16);
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto at = e.getPosition();
        String name, text;

        if (click.contains (at))           { name = "Click"; text = "The band's click, in every headphone mix that hears it. (K)"; }
        else if (tap.contains (at))        { name = "Tap tempo"; text = "Tap it in time: the tempo follows the last few taps. (Shift T)"; }
        else if (bpm.contains (at))        { name = "Tempo"; text = "Click to type a tempo."; }
        else if (signature.contains (at))  { name = "Time signature"; text = "Beats in a bar."; }
        else if (phones.contains (at))     { name = "Phones"; text = "How phones join: each player can set their own mix from their phone."; }

        getProperties().set (ui::helpNameId, name);
        getProperties().set (ui::helpTextId, text);
    }

    void mouseUp (const MouseEvent& e) override
    {
        const auto at = e.getPosition();
        auto& engine = stage.engine;

        if (click.contains (at))           { engine.setClick (! engine.transport.clickOn.load()); }
        else if (tap.contains (at))        { engine.tapTempo(); }
        else if (bpm.contains (at))        { typeTempo(); }
        else if (phones.contains (at))     { if (stage.onShowPhones != nullptr) stage.onShowPhones(); }
        else if (signature.contains (at))
        {
            PopupMenu menu;

            for (int beats = 2; beats <= 7; ++beats)
                menu.addItem (beats, String (beats) + "/4", true, engine.transport.beatsPerBar.load() == beats);

            menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (signature)), [safe = SafePointer<Footer> (this)] (int chosen)
            {
                if (safe != nullptr && chosen > 0)
                {
                    safe->stage.engine.setBeatsPerBar (chosen);
                    safe->layout();
                    safe->stage.refresh();
                }
            });
        }

        repaint();
    }

    void typeTempo()
    {
        typing = std::make_unique<TextEditor>();
        typing->setFont (pt::numbers (12.0f, ui::Weight::bold));
        typing->setColour (TextEditor::backgroundColourId, pt::bg3);
        typing->setColour (TextEditor::textColourId, pt::text1);
        typing->setColour (TextEditor::outlineColourId, pt::text1);
        typing->setColour (TextEditor::focusedOutlineColourId, pt::text1);
        typing->setIndents (4, 3);
        typing->setText (bpmText (stage.engine.transport.bpm.load()), false);
        typing->setBounds (bpm.withSizeKeepingCentre (bpm.getWidth(), 22));
        addAndMakeVisible (*typing);
        typing->selectAll();
        typing->grabKeyboardFocus();

        const auto finish = [safe = SafePointer<Footer> (this)] (bool keep)
        {
            MessageManager::callAsync ([safe, keep]
            {
                if (safe == nullptr || safe->typing == nullptr)
                    return;

                const auto value = safe->typing->getText().getFloatValue();
                safe->typing.reset();

                if (keep && value >= 20.0f && value <= 300.0f)
                    safe->stage.engine.setBpm (value);

                safe->repaint();
            });
        };

        typing->onReturnKey = [finish] { finish (true); };
        typing->onFocusLost = [finish] { finish (true); };
        typing->onEscapeKey = [finish] { finish (false); };
    }

    StageTabs& stage;
};

//==============================================================================
StageTabs::StageTabs (Engine& e)  : engine (e)
{
    setWantsKeyboardFocus (true);

    tabRow = std::make_unique<TabRow> (*this);
    pageRow = std::make_unique<PageRow> (*this);
    standbyBar = std::make_unique<StandbyBar> (*this);
    sceneBar = std::make_unique<SceneBar> (*this);
    footer = std::make_unique<Footer> (*this);

    for (auto* c : std::initializer_list<Component*> { tabRow.get(), pageRow.get(), sceneBar.get(), footer.get() })
        addAndMakeVisible (c);

    addChildComponent (*standbyBar);

    mixer = std::make_unique<MixerPanel> (engine);
    addChildComponent (*mixer);
    mixer->onShowOnStage = [this] (int channelId) { select (channelId); showPage (Page::input); };
    mixer->onMessage = [this] (const String& t) { say (t); };
    mixer->onAddPlayer = [this] { showTab (addTab); };

    screen = std::make_unique<PlayerScreen> (engine);
    screen->setTabbed();
    pluginsPage = std::make_unique<PluginsPage> (*this, *screen);
    addChildComponent (*pluginsPage);
    screen->colourOf = [this] (const Member& m) { return colourOf (m); };
    screen->say = [this] (const String& t) { say (t); };
    screen->onInstrument = [this] (int id) { chooseInstrument (id); };

    // the plugin list (GearSidebar's), in the plugin's place
    {
        auto& s = *screen->sidebar;
        s.colourOf = [this] (const Member& m) { return colourOf (m); };
        s.say = [this] (const String& t) { say (t); refresh(); };
        s.presetOf = [this] (const Member& m) { return screen->presetOf (m); };
        s.pluginShown = [this] { return screen->soundShows(); };
        s.onClosePlugin = [] {};
        s.onSelect = [this] (int id) { chooseInstrument (id); };
        s.onOpenPlugin = [this] (int) { screen->showSound (true); refresh(); };
        s.onDrumNotes = [this] (int id) { if (onDrumNotes != nullptr) onDrumNotes (id); };
        s.onHatPedal = [this] { if (onHatPedal != nullptr) onHatPedal(); };
        s.onMidiMonitor = [this] (Component& from) { if (onMidiMonitor != nullptr) onMidiMonitor (&from); };
        s.onState = [this] (int id, bool live) { setState (id, live); };
        s.onInputMenu = [this] (int id, Rectangle<int>) { showPage (Page::input); ignoreUnused (id); };
        s.onPresetMenu = [this] (int, Rectangle<int> at) { screen->showPresetMenu (at); };
        s.onEditedBack = [this] (int) { screen->putEditedBack(); };
        s.onPresetStep = [this] (int, int step) { screen->stepPreset (step); };
        s.onSaveNewPreset = [this] (int) { screen->saveNewPreset(); };
        s.onAddInstrumentMenu = [this] (int id, Component& from) { showAttachMenu (id, &from); };
        s.onAskToRemove = [this] (int id) { askToRemove (id); };
        s.onAsk = [this] (const String& title, const String& text, const String& button, std::function<void()> yes) { confirm (*this, title, text, button, std::move (yes)); };
        s.onAdded = [this] (int id) { added (id); };
        s.onCancelled = [this] {};
        s.onFinished = [] {};
    }

    inputPage = std::make_unique<InputPage> (*this);
    outputPage = std::make_unique<OutputPage> (*this);
    addPage = std::make_unique<AddPage> (*this);

    for (auto* c : std::initializer_list<Component*> { inputPage.get(), outputPage.get(), addPage.get() })
        addChildComponent (c);

    picker = std::make_unique<ChannelControls> (hidden, engine, [this] { return engine.find (menuTarget); });

    refresh();
}

StageTabs::~StageTabs()
{
    mixer.reset();
    pluginsPage.reset();   // (the plugin's place goes with the screen, after the page that holds it)
    screen.reset();
}

//==============================================================================
Array<Member*> StageTabs::players() const
{
    Array<Member*> list;

    for (auto* m : engine.members)
        if (m->ownerId == 0)
            list.add (m);

    return list;
}

Array<int> StageTabs::playersInOrder() const
{
    Array<int> ids;

    for (auto* p : players())
        ids.add (p->id);

    return ids;
}

Array<Member*> StageTabs::groupOf (const Member& p) const
{
    Array<Member*> group;
    group.add (const_cast<Member*> (&p));
    group.addArray (engine.attachmentsOf (p.id));
    return group;
}

Member* StageTabs::player() const   { return tab > 0 ? engine.find (tab) : nullptr; }

Member* StageTabs::instrument() const
{
    auto* p = player();
    return p != nullptr ? engine.find (instrumentOf (p->id)) : nullptr;
}

int StageTabs::instrumentOf (int playerId) const
{
    if (const auto it = chosen.find (playerId); it != chosen.end())
        if (auto* m = engine.find (it->second); m != nullptr && (m->id == playerId || m->ownerId == playerId))
            return m->id;

    return liveOf (playerId);
}

int StageTabs::liveOf (int ownerId) const
{
    // what they are playing; a player with only a microphone live: the microphone; nothing live: their own instrument
    Member* found = nullptr;

    for (auto* m : engine.members)
        if ((m->id == ownerId || m->ownerId == ownerId) && ! m->standby
            && (found == nullptr || (found->type == InstrumentType::vocals && m->type != InstrumentType::vocals)))
            found = m;

    return found != nullptr ? found->id : ownerId;
}

Colour StageTabs::colourOf (const Member& m) const   { return pt::identity (m.type, m.source); }

/*  The words under a player's name on their tab. Hearing nothing comes first (needs::of puts it first). A warning is never
    cut: the tab draws the full words if they fit, else the shortest ones ("Hears nothing"), and its hover help has the
    whole sentence (beginner-advocate, 2026-12-17: "OUTPUTS 3-4 NOT C..."). */
String StageTabs::warningOf (const Member& p, bool shortest) const
{
    for (auto& n : needs::of (const_cast<Engine&> (engine), p, take()))
        if (auto* m = engine.find (n.memberId))
        {
            if (n.headphones)
                return ! shortest && needs::ears (engine, p) == needs::Ears::notChosen ? needs::earsWords (engine, p) : String ("Hears nothing");

            if (! shortest)
                return needs::shortWords (engine, *m);

            switch (n.why)
            {
                case needs::Why::plugin:      return "No plugin";
                case needs::Why::input:       return "No input";
                case needs::Why::midiDevice:  return "No MIDI device";
                case needs::Why::loading:     return "Loading...";
                case needs::Why::failed:      return "Plugin failed";
                case needs::Why::missing:     return "Plugin missing";
                case needs::Why::deviceAway:  return "Not connected";
                case needs::Why::nothing:     break;
            }

            return needs::shortWords (engine, *m);
        }

    return {};
}

String StageTabs::warningReason (const Member& p) const
{
    for (auto& n : needs::of (const_cast<Engine&> (engine), p, take()))
    {
        auto text = n.text();

        if (n.action.isNotEmpty())
            text << (text.endsWith (", or") || text.endsWith (" or") ? " " + n.action + "." : " " + n.action + ".");

        return text;
    }

    return {};
}

needs::Take StageTabs::take() const     { return needs::Take::now (const_cast<Engine&> (engine), pretendTake); }
bool StageTabs::recording() const       { return engine.studio().isRecording() || engine.studio().isCountingIn() || pretendTake || engine.pretendTake; }
bool StageTabs::recordingNow() const    { return recording(); }
int StageTabs::selected() const         { auto* m = instrument(); return m != nullptr ? m->id : 0; }

void StageTabs::say (const String& text)
{
    said = text;
    saidAt = Time::getMillisecondCounterHiRes();

    if (onMessage != nullptr)
        onMessage (text);
}

//==============================================================================
void StageTabs::showTab (int id)
{
    if (id == addTab && recording())
        return say (words::notWhileRecording);

    if (id > 0 && engine.find (id) == nullptr)
        id = mainTab;

    if (auto* m = id > 0 ? engine.find (id) : nullptr; m != nullptr && m->ownerId != 0)
        id = m->ownerId;

    tab = id;

    if (tab == mainTab && (page == Page::input || page == Page::plugins))
        page = Page::mix;
    else if (tab > 0)
        page = playerPage;

    if (tab == addTab)
        addPage->fill();

    update();
    layoutPages();

    if (onSelectionChanged != nullptr)
        onSelectionChanged (selected());
}

void StageTabs::showPage (Page p)
{
    if (tab == mainTab && (p == Page::input || p == Page::plugins))
        return;

    if (tab == addTab)
        return;

    page = p;

    if (tab > 0)
        playerPage = p;

    layoutPages();
    update();

    if (onSelectionChanged != nullptr)
        onSelectionChanged (selected());
}

void StageTabs::showMix (int playerId, bool output)
{
    auto* p = playerId > 0 ? engine.find (playerId) : nullptr;
    showTab (p != nullptr ? (p->ownerId != 0 ? p->ownerId : p->id) : mainTab);
    showPage (output ? Page::output : Page::mix);
}

void StageTabs::chooseInstrument (int memberId)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    const auto owner = m->ownerId != 0 ? m->ownerId : m->id;
    chosen[owner] = m->id;

    if (tab != owner)
        showTab (owner);

    mixer->selectChannel (m->id);
    update();
    layoutPages();

    if (onSelectionChanged != nullptr)
        onSelectionChanged (selected());
}

void StageTabs::select (int memberId)
{
    if (memberId == 0)
        return showTab (mainTab);

    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    chooseInstrument (memberId);
}

void StageTabs::added (int memberId)
{
    stale = true;
    update();
    chooseInstrument (memberId);
    showPage (Page::input);
}

void StageTabs::openFromStudio (int memberId)
{
    select (memberId);
    showPage (Page::plugins);
}

void StageTabs::makeLive (int memberId)   { setState (memberId, true); }

void StageTabs::setState (int memberId, bool live)
{
    auto* m = engine.find (memberId);
    auto* owner = m != nullptr ? (m->ownerId != 0 ? engine.find (m->ownerId) : m) : nullptr;

    if (owner == nullptr || m->type == InstrumentType::vocals)
        return;

    if (recording())
        return say (words::notWhileRecording);

    if (live)
    {
        if (const auto why = engine.chooseLive (*m); why.isNotEmpty())
            return say (why);
    }
    else if (! m->standby)
    {
        engine.setActive (*owner, -1);
    }

    refresh();
}

void StageTabs::toggleMute (int memberId)
{
    if (auto* m = engine.find (memberId))
    {
        engine.setMuted (*m, ! m->muted);
        say (m->muted ? needs::possessive (engine, *m) + " muted for everyone: nobody hears it, in any mix." : String());
        refresh();
    }
}

void StageTabs::askToRemove (int memberId)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    if (recording())
        return say (words::notWhileRecording);

    auto* o = m->ownerId != 0 ? engine.find (m->ownerId) : m;

    if (o == nullptr)
        return;

    const auto player = m->ownerId == 0;
    const auto what = player ? o->name : needs::possessive (engine, *m);
    const auto id = m->id;
    screen->cover ("question");   // (the plugin's picture stands in until the answer: S5)
    confirm (*this, "Remove " + what + "?", player ? words::removePlayerText : words::cantUndo, "Remove",
             [safe = SafePointer<StageTabs> (this), id] { if (safe != nullptr) safe->removeNow (id); },
             [safe = SafePointer<StageTabs> (this)] { if (safe != nullptr) safe->screen->uncover ("question"); });
}

void StageTabs::removeNow (int memberId)
{
    if (engine.find (memberId) == nullptr || recording())
        return;

    engine.removeMember (memberId);
    stale = true;
    update();
}

void StageTabs::showAttachMenu (int ownerId, Component* target)
{
    auto* owner = engine.find (ownerId);

    if (owner == nullptr)
        return;

    if (recording())
        return say (words::notWhileRecording);

    enum { mic = 100, source, acousticItem = 200 };
    PopupMenu menu;
    menu.addSectionHeader ("Add for " + owner->name);
    menu.addItem (mic, "Microphone", owner->type != InstrumentType::vocals && engine.micOf (ownerId) == nullptr);
    menu.addItem (source, "Audio source (a tablet, a phone)");
    menu.addSeparator();

    for (auto type : allInstrumentTypes())
        if (type == InstrumentType::guitar)
        {
            menu.addItem ((int) type + 1, "Electric guitar");
            menu.addItem (acousticItem, "Acoustic guitar");
        }
        else if (type != InstrumentType::vocals)
        {
            menu.addItem ((int) type + 1, instrumentLabel (type));
        }

    lastMenu.clear();

    for (PopupMenu::MenuItemIterator it (menu); it.next();)
        if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
            lastMenu.add (item.text);

    if (target == nullptr)
        return;

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [safe = SafePointer<StageTabs> (this), ownerId] (int result)
    {
        if (safe == nullptr || result <= 0)
            return;

        auto& engine = safe->engine;
        auto* o = engine.find (ownerId);

        if (o == nullptr)
            return;

        Member* made = nullptr;

        if (result == acousticItem)   made = &engine.attach (*o, InstrumentType::guitar, true);
        else if (result == source)    made = &engine.attach (*o, InstrumentType::vocals, false, true);
        else                          made = &engine.attach (*o, result == mic ? InstrumentType::vocals : (InstrumentType) (result - 1));

        safe->added (made->id);
    });
}

void StageTabs::showPlayerMenu (int playerId, Component* target)
{
    auto* p = engine.find (playerId);

    if (p == nullptr)
        return;

    enum { rename = 1, keep, remove };
    PopupMenu menu;
    menu.addSectionHeader (p->name);
    menu.addItem (rename, "Rename " + p->name + "...");
    menu.addItem (keep, (engine.isSaved (*p) ? "Keep a copy of " + p->name + " again" : "Keep a copy of " + p->name + " for later"));
    menu.addSeparator();
    menu.addItem (remove, "Remove " + p->name + "...", ! recording());
    lastMenu.clear();

    for (PopupMenu::MenuItemIterator it (menu); it.next();)
        if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
            lastMenu.add (item.text);

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [safe = SafePointer<StageTabs> (this), playerId] (int chosen)
    {
        if (safe == nullptr)
            return;

        if (chosen == rename)        safe->renamePlayer (playerId);
        else if (chosen == keep)
        {
            safe->engine.saveMember (playerId);

            if (auto* o = safe->engine.find (playerId))
                safe->say (o->name + " is kept: Add player brings them back as they are now.");
        }
        else if (chosen == remove)   safe->askToRemove (playerId);
    });
}

void StageTabs::renamePlayer (int playerId)
{
    auto* p = engine.find (playerId);

    if (p == nullptr)
        return;

    auto* window = new AlertWindow ("Rename " + p->name, "The player's name, on their tab, their strips and their phone.", MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", p->name);
    window->addButton ("Rename", 1, KeyPress (KeyPress::returnKey));
    window->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    window->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<StageTabs> (this), playerId, window] (int result)
    {
        const auto name = window->getTextEditorContents ("name").trim().substring (0, 40);

        if (safe != nullptr && result == 1 && name.isNotEmpty())
            if (auto* o = safe->engine.find (playerId))
            {
                for (auto* m : safe->engine.members)   // (a player's name is on every Member of theirs, as Gear's Name row sets it)
                    if (m->id == playerId || m->ownerId == playerId)
                        m->name = name;

                safe->engine.touch();
                ignoreUnused (o);
                safe->refresh();
            }
    }), true);
}

void StageTabs::showInputMenu (int memberId, Component& target)
{
    // the input menu ChannelControls builds (audio inputs, pairs, the second device, MIDI devices), borrowed: its box is never shown
    menuTarget = memberId;
    picker->refresh();
    lastMenu.clear();

    for (PopupMenu::MenuItemIterator it (*picker->inputBox.getRootMenu(), true); it.next();)
        if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
            lastMenu.add (String (item.itemID) + "=" + item.text);

    picker->inputBox.getRootMenu()->showMenuAsync (PopupMenu::Options().withTargetComponent (&target),
                                                   [safe = SafePointer<StageTabs> (this), memberId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->engine.find (memberId) == nullptr)
            return;

        safe->menuTarget = memberId;
        safe->picker->refresh();
        safe->picker->inputBox.setSelectedId (chosen, sendNotificationSync);
        safe->refresh();
    });
}

void StageTabs::showMidiMenu (int memberId, Component& target)   { showInputMenu (memberId, target); }

void StageTabs::stepInstrument (int direction)
{
    auto* p = player();
    auto* m = instrument();

    if (p == nullptr || m == nullptr)
        return;

    const auto group = groupOf (*p);
    const auto at = group.indexOf (m);
    chooseInstrument (group[jlimit (0, group.size() - 1, at + direction)]->id);
}

void StageTabs::stepTab (int direction)
{
    Array<int> ids { mainTab };
    ids.addArray (playersInOrder());
    const auto at = jmax (0, ids.indexOf (tab));
    showTab (ids[(at + direction + ids.size()) % ids.size()]);
}


//==============================================================================
String StageTabs::structure() const
{
    String text;

    for (auto* m : engine.members)
        text << m->id << ":" << m->ownerId << ":" << (int) m->standby << ":" << (int) m->muted << ":" << m->name << ":" << engine.instrumentName (*m) << ",";

    return text + "|" + String (tab) + "|" + String ((int) page);
}

void StageTabs::update()
{
    stale = false;

    if (tab > 0 && engine.find (tab) == nullptr)   // (the player shown is gone: a phone took them out, or a scene did)
    {
        if (tabName.isNotEmpty())
            say (tabName + " is not in the band now.");

        tab = mainTab, page = Page::mix;
    }

    tabName = tab > 0 && engine.find (tab) != nullptr ? engine.find (tab)->name : String();

    const auto now = structure();
    const auto changed = now != shownStructure;
    shownStructure = now;

    if (tab > 0)
    {
        mixer->selectMix (engine.find (tab) != nullptr && engine.find (tab)->mixIndex >= 0 ? tab : 0);

        screen->show (instrumentOf (tab));
    }
    else
    {
        mixer->selectMix (0);
    }

    mixer->refresh();
    screen->refresh();

    tabRow->layout();
    pageRow->layout();

    if (auto* m = instrument())
    {
        pageRow->mute.on = m->muted;
        pageRow->level.setValue (m->gainDb);
        pageRow->mute.repaint();

        auto* p = player();
        auto* live = p != nullptr ? engine.activeInstrument (*p) : nullptr;
        standbyBar->text = engine.instrumentName (*m) + " is on standby: " + (p != nullptr ? p->name : String()) + " is heard on "
                         + (live != nullptr ? engine.instrumentName (*live) : String ("nothing")) + ".";
    }
    else if (tab == mainTab)
    {
        pageRow->level.setValue (engine.masterDb);
    }

    sceneBar->fill();
    footer->layout();

    if (changed)
        layoutPages();

    if (inputPage->isVisible())    inputPage->fill();
    if (pluginsPage->isVisible())  pluginsPage->fill();
    if (outputPage->isVisible())   outputPage->fill();

    standbyBar->repaint();
    repaint();
}

void StageTabs::tick()
{
    if (said.isNotEmpty() && Time::getMillisecondCounterHiRes() - saidAt > 8000.0)
        say ({});

    if (stale)
        update();

    ++ticks;

    if (mixer->isVisible())
        mixer->tick();

    if (pluginsPage->isVisible())
    {
        screen->tick();

        if (ticks % 10 == 0)
            pluginsPage->fill();
    }

    inputPage->tick();
    outputPage->tick();

    if (ticks % 3 == 0)   // the meters on the tabs and chips
    {
        tabRow->repaint();
        pageRow->repaint (pageRow->chipsRow.expanded (4));
    }

    if (ticks % 15 == 0)   // (a level or a mute from a phone, the click, a scene: nobody tells)
    {
        update();
        footer->repaint();
    }
    else if (engine.transport.beatInBar.load() >= 0)
    {
        footer->repaint (footer->beats);
    }
}

//==============================================================================
void StageTabs::paint (Graphics& g)
{
    // the top bar (the window's Stage / Studio, Record take and the clock stand in it) and the body
    g.fillAll (pt::bg2);
    g.setColour (pt::bg2);
    g.fillRect (0, 0, getWidth(), pt::topHeight);
    g.setColour (pt::line);
    g.fillRect (0, pt::topHeight - 1, getWidth(), 1);
    pt::drawLabel (g, "Live Room", Rectangle<int> (16, 0, 120, pt::topHeight), pt::text1, Justification::centredLeft, pt::font (13.0f, ui::Weight::bold).withExtraKerningFactor (0.30f));
}

Rectangle<int> StageTabs::sceneBarArea() const   { return sceneBar->getBounds(); }
int StageTabs::footerLeftWidth() const           { return footer->idealWidth(); }

void StageTabs::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (pt::topHeight);
    // the scene bar between Stage / Studio and the window's controls at the right, centred in that space
    const auto span = top.withTrimmedLeft (318).withTrimmedRight (topRightReserve + 8);
    const auto sceneWidth = jmax (0, jmin (SceneBar::idealWidth, span.getWidth()));
    sceneBar->setBounds (span.withSizeKeepingCentre (sceneWidth, pt::topHeight).withTrimmedBottom (4));
    sceneBar->setVisible (sceneWidth >= 230);
    footer->setBounds (r.removeFromBottom (pt::footHeight));
    footer->layout();
    tabRow->setBounds (r.removeFromTop (pt::tabsHeight));
    tabRow->layout();
    pageRow->setBounds (r.removeFromTop (pt::pagesHeight));
    pageRow->layout();
    contentArea = r;
    layoutPages();
}

void StageTabs::layoutPages()
{
    auto r = contentArea;
    auto* m = instrument();
    const auto standby = tab > 0 && m != nullptr && m->standby;
    standbyBar->setVisible (standby);

    if (standby)
        standbyBar->setBounds (r.removeFromTop (44));

    r.removeFromTop (standby ? 4 : 8);

    const auto player = tab > 0;
    inputPage->setVisible (player && page == Page::input);
    pluginsPage->setVisible (player && page == Page::plugins);
    mixer->setVisible ((player || tab == mainTab) && page == Page::mix);
    outputPage->setVisible ((player || tab == mainTab) && page == Page::output);
    addPage->setVisible (tab == addTab);

    for (auto* c : std::initializer_list<Component*> { inputPage.get(), pluginsPage.get(), mixer.get(), outputPage.get(), addPage.get() })
        c->setBounds (r);

    if (inputPage->isVisible())    inputPage->fill();
    if (pluginsPage->isVisible())  pluginsPage->fill();
    if (outputPage->isVisible())   outputPage->fill();
    if (addPage->isVisible())      addPage->fill();

    pageRow->layout();
}

//==============================================================================
String StageTabs::idleHelp() const
{
    if (engine.members.isEmpty())
        return "Add the first player with + Add player, at the right of the tabs.";

    if (tab == mainTab)
        return page == Page::mix ? "Main mix: what the room hears. The level of each channel here does not change anyone's headphones."
                                 : "Where the room's speakers are plugged in, and the last level before them.";

    if (tab == addTab)
        return "Choose what they play.";

    switch (page)
    {
        case Page::input:   return "Where this instrument comes in. Gain is set on the interface; the bar shows what arrives.";
        case Page::plugins: return "The plugin draws itself here. Cmd Return opens it full size in a window of its own.";
        case Page::mix:     return "Only this player's headphones change. Drag a fader; double-click to type a level.";
        case Page::output:  return "Where this player hears, and how loud.";
    }

    return {};
}

bool StageTabs::pluginMayShow() const   { return isVisible() && pluginsPage->isVisible(); }

void StageTabs::updateScene()
{
    if (isPositiveAndBelow (engine.currentScene, engine.scenes.size()) && ! engine.studio().isRecording())
    {
        engine.updateScene (engine.currentScene);
        say ("\"" + engine.scenes[engine.currentScene]->name + "\" now holds the band as it is.");
    }
}

void StageTabs::saveNewScene()
{
    if (engine.members.isEmpty())
        return;

    const auto index = engine.addScene();
    update();
    sceneBar->rename (index);
}

void StageTabs::goToFix (const needs::Need& n)
{
    // each fix has one page (docs/stage-tabs-plan.md table 1: input to Input, plugin and loadAgain to Plugins, headphones to Output)
    if (n.fix == needs::Fix::headphones)
        return showMix (n.playerId, true);

    auto* m = engine.find (n.memberId);

    if (m == nullptr)
        return;

    chooseInstrument (m->id);

    if (n.fix == needs::Fix::input)
        return showPage (Page::input);

    showPage (Page::plugins);

    if (n.fix == needs::Fix::loadAgain && ! engine.studio().isRecording())
        engine.loadPluginAgain (*m);
    else if (n.fix == needs::Fix::plugin && ! recording())
        screen->showPluginList();

    refresh();
}

//==============================================================================
bool StageTabs::keyPressed (const KeyPress& key)
{
    const auto mods = key.getModifiers();
    const auto plain = ! (mods.isCommandDown() || mods.isCtrlDown() || mods.isAltDown());
    const auto code = key.getKeyCode();
    // (a key made from its description, as the menu bar's and the test driver's are, carries no text character: its code is the letter)
    const auto c = key.getTextCharacter() != 0 ? key.getTextCharacter()
                 : code > 0 && code < 128 && CharacterFunctions::isLetterOrDigit ((juce_wchar) code) ? CharacterFunctions::toLowerCase ((juce_wchar) code) : (juce_wchar) 0;

    if (key.isKeyCode (KeyPress::escapeKey))
    {
        if (pluginsPage->isVisible() && screen->listShown() && screen->sidebar->escape())
            return true;

        if (tab == addTab)
        {
            showTab (players().isEmpty() ? mainTab : players().getLast()->id);
            return true;
        }

        return false;
    }

    if (key.isKeyCode (KeyPress::tabKey) && mods.isCtrlDown())
    {
        stepTab (mods.isShiftDown() ? -1 : 1);
        return true;
    }

    if (plain && ! mods.isShiftDown() && c >= '0' && c <= '9')   // 0 the Main mix, 1 to 9 the players
    {
        const auto n = c - '0';
        const auto list = players();

        if (n == 0)                  showTab (mainTab);
        else if (n <= list.size())   showTab (list[n - 1]->id);

        return true;
    }

    if (plain && ! mods.isShiftDown())
    {
        const auto upper = CharacterFunctions::toUpperCase (c);

        if (upper == 'I' && tab > 0)   { showPage (Page::input); return true; }
        if (upper == 'P' && tab > 0)   { showPage (Page::plugins); return true; }
        if (upper == 'X')              { showPage (Page::mix); return true; }
        if (upper == 'O')              { showPage (Page::output); return true; }
        if (c == '[')                  { stepInstrument (-1); return true; }
        if (c == ']')                  { stepInstrument (1); return true; }

        if (upper == 'M')   // one meaning everywhere: mute for everyone, the chosen instrument (the beginner-advocate's MUST 1)
        {
            const auto id = tab > 0 ? selected() : mixer->selected();

            if (id != 0)
                toggleMute (id);

            return true;
        }
    }

    if (key.isKeyCode (KeyPress::returnKey) && mods.isCommandDown())
    {
        if (auto* m = instrument(); m != nullptr && m->processor() != nullptr)
        {
            if (! pluginsPage->isVisible())
                showPage (Page::plugins);

            screen->toggleOwnWindow();
        }

        return true;
    }

    if (mixer->isVisible() && (key.isKeyCode (KeyPress::leftKey) || key.isKeyCode (KeyPress::rightKey) || key.isKeyCode (KeyPress::upKey)
                               || key.isKeyCode (KeyPress::downKey) || key.isKeyCode (KeyPress::returnKey)))
        return mixer->keyPressed (key);

    if (plain && key.isKeyCode (KeyPress::returnKey) && tab > 0)
    {
        if (auto* m = instrument(); m != nullptr && m->standby)
            setState (m->id, true);

        return true;
    }

    if (plain && (key.isKeyCode (KeyPress::deleteKey) || key.isKeyCode (KeyPress::backspaceKey)) && tab > 0)
    {
        if (auto* m = instrument())
            askToRemove (m->id);

        return true;
    }

    ignoreUnused (code);
    return false;
}

//==============================================================================
String StageTabs::test (const StringArray& w)
{
    update();
    const auto verb = w[0];
    const auto pageOf = [] (const String& s) { return s == "input" ? Page::input : s == "plugins" ? Page::plugins : s == "output" ? Page::output : Page::mix; };
    const auto pageName = [] (Page p) { return p == Page::input ? "input" : p == Page::plugins ? "plugins" : p == Page::mix ? "mix" : "output"; };

    if (verb == "tab")              showTab (w[1] == "main" ? mainTab : w[1] == "add" ? addTab : w[1].getIntValue());
    else if (verb == "section")     showPage (pageOf (w[1]));
    else if (verb == "instrument")  chooseInstrument (w[1].getIntValue());
    else if (verb == "select")      select (w[1] == "none" ? 0 : w[1].getIntValue());
    else if (verb == "activate")    { select (w[1].getIntValue()); showPage (Page::plugins); }
    else if (verb == "amppage")     // amppage <id> <words>: Neural Amp Modeler's page of that instrument (AmpPage.cpp, amp::pageTest),
    {                               // on its player's Plugins page (opened first when another instrument or page is showing)
        auto* m = engine.find (w[1].getIntValue());
        auto* a = m != nullptr ? dynamic_cast<amp::Processor*> (m->processor()) : nullptr;

        if (a == nullptr)
            return "no built-in amp on that instrument: " + w[1] + "\n";

        if (selected() != m->id || page != Page::plugins)
        {
            select (m->id);
            showPage (Page::plugins);
        }

        auto rest = w;
        rest.removeRange (0, 2);

        if (const auto problem = amp::pageTest (*a, rest); problem.isNotEmpty())
            return problem + "\n";
    }
    else if (verb == "live")        setState (w[1].getIntValue(), true);
    else if (verb == "standby")     setState (w[1].getIntValue(), false);
    else if (verb == "mute")        toggleMute (w[1].getIntValue());
    else if (verb == "knob")        // knob page|output <dB>: the page row's knob (In the Main mix, Output master) or the Output page's, turned there
    {
        auto& knob = w[1] == "page" ? pageRow->level : outputPage->knob;

        if (! knob.isVisible() || ! knob.isEnabled())
            return "that knob is not showing";

        knob.turnTo (w[2].getFloatValue());
    }
    else if (verb == "switch")      // switch mute: the page row's Mute for everyone, clicked
    {
        if (! pageRow->mute.isVisible())
            return "no Mute for everyone here";

        pageRow->mute.onClick();
    }
    else if (verb == "pretend")     { pretendTake = w[1] != "off"; screen->pretendTake = pretendTake; }
    else if (verb == "quiet")       { say ({}); PopupMenu::dismissAllActiveMenus(); }   // nothing said in the help line, no menu open (before a picture)
    else if (verb == "addinstrument")
    {
        auto* o = engine.find (w[1].getIntValue());

        if (o == nullptr || recording())
            return recording() ? words::notWhileRecording : "no such player";

        Member* made = nullptr;

        if (w[2] == "acoustic")     made = &engine.attach (*o, InstrumentType::guitar, true);
        else if (w[2] == "source")  made = &engine.attach (*o, InstrumentType::vocals, false, true);
        else if (w[2] == "mic")     made = &engine.attach (*o, InstrumentType::vocals);
        else if (w[2] == "keys")    made = &engine.attach (*o, InstrumentType::keys);
        else if (w[2] == "bass")    made = &engine.attach (*o, InstrumentType::bass);
        else if (w[2] == "drums")   made = &engine.attach (*o, InstrumentType::drums);
        else                        made = &engine.attach (*o, InstrumentType::guitar);

        added (made->id);
    }
    else if (verb == "add")   // add guitar|bass|drums|keys|vocals|source: as a tile on Add player
    {
        showTab (addTab);

        for (const auto& t : addPage->tiles)
            if (t.name.toLowerCase().startsWith (w[1]) || (w[1] == "source" && t.source))
            {
                addPage->add (t);
                break;
            }
    }
    else if (verb == "remove")
    {
        if (w[2] == "now")   removeNow (w[1].getIntValue());
        else                 askToRemove (w[1].getIntValue());
    }
    else if (verb == "answer")   // answer <n>: the question on screen (Remove ...?) answered, 1 its button, 0 Cancel
    {
        auto* question = dynamic_cast<AlertWindow*> (Component::getCurrentlyModalComponent());

        if (question == nullptr)
            return "no question on screen";

        question->exitModalState (w[1].getIntValue());
    }
    else if (verb == "input")   // input choose <item text>: the Comes in on menu, chosen as if clicked; input clip: the Clip light, clicked
    {
        auto* m = instrument();

        if (m == nullptr)
            return "no instrument";

        if (w[1] == "clip")   // input clip: the Clip light, clicked
        {
            inputPage->clearClip();
            return {};
        }

        menuTarget = m->id;
        picker->refresh();
        auto* menu = picker->inputBox.getRootMenu();
        const auto wanted = w.joinIntoString (" ", 2);
        auto found = 0;
        lastMenu.clear();

        for (PopupMenu::MenuItemIterator it (*menu, true); it.next();)
            if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
            {
                lastMenu.add (item.text);

                if (found == 0 && item.isEnabled && item.text == wanted)
                    found = item.itemID;
            }

        if (w[1] == "menu")
            return {};

        if (found == 0)
            return "no such input: " + wanted;

        picker->inputBox.setSelectedId (found, sendNotificationSync);
    }
    else if (verb == "output")   // output choose <code>
    {
        mixer->chooseOutputFor (tab == mainTab ? 0 : tab, w[2].getIntValue());
    }
    else if (verb == "chipmenu")   // the right-click menu of a chip, read only
    {
        pageRow->showChipMenu (w[1].getIntValue());
        PopupMenu::dismissAllActiveMenus();
    }
    else if (verb == "attachmenu")
    {
        showAttachMenu (w[1].getIntValue(), nullptr);
    }
    else if (verb == "key")
    {
        return keyPressed (keyFrom (w[1])) ? String() : "the key did nothing";
    }
    else if (verb == "mixer")
    {
        auto rest = w;
        rest.remove (0);
        return mixer->test (rest);
    }
    else if (verb == "list")        { showPage (Page::plugins); screen->showPluginList(); refresh(); }   // the plugin list, as Change... opens it
    else if (verb == "screen")
    {
        auto rest = w;
        rest.remove (0);
        return screen->test (rest);
    }
    else if (verb == "scene")   // scene step <n> | save | update
    {
        if (w[1] == "step")         engine.stepScene (w[2].getIntValue());
        else if (w[1] == "save")    { engine.addScene(); }
        else if (w[1] == "update")  updateScene();
    }
    else if (verb == "dump")
    {
        auto* o = new DynamicObject();
        o->setProperty ("tab", tab == mainTab ? var ("main") : tab == addTab ? var ("add") : var (tab));
        o->setProperty ("section", pageName (page));
        o->setProperty ("player", openPlayer());
        o->setProperty ("instrument", selected());
        o->setProperty ("selected", selected());
        o->setProperty ("idleHelp", idleHelp());
        o->setProperty ("compact", tabRow->compact);
        o->setProperty ("standbyBar", standbyBar->isVisible() ? standbyBar->text : String());
        o->setProperty ("menu", lastMenu.joinIntoString ("|"));
        o->setProperty ("said", said);
        Array<var> tabs;

        for (const auto& e : tabRow->entries)
        {
            auto* t = new DynamicObject();
            t->setProperty ("id", e.id == -2 ? var ("addButton") : e.id == mainTab ? var ("main") : e.id == addTab ? var ("add") : var (e.id));
            t->setProperty ("rect", boxOf (e.area));

            if (auto* p = e.id > 0 ? engine.find (e.id) : nullptr)
            {
                t->setProperty ("name", p->name);
                t->setProperty ("warning", warningOf (*p));
            }

            tabs.add (var (t));
        }

        o->setProperty ("tabs", tabs);
        Array<var> chips;

        for (const auto& chip : pageRow->chips)
            if (auto* m = engine.find (chip.id))
            {
                auto* c = new DynamicObject();
                c->setProperty ("id", m->id);
                c->setProperty ("name", engine.instrumentName (*m));
                c->setProperty ("type", (int) m->type);
                c->setProperty ("live", ! m->standby);
                c->setProperty ("standby", m->standby);
                c->setProperty ("muted", m->muted);
                c->setProperty ("selected", m->id == selected());
                c->setProperty ("warning", needs::shortWords (engine, *m));
                c->setProperty ("rect", boxOf (chip.area));
                chips.add (var (c));
            }

        o->setProperty ("instruments", chips);
        Array<var> sections;

        for (const auto& item : pageRow->items)
        {
            auto* s = new DynamicObject();
            const auto [sub, warn, ring] = pageRow->subLine (item.page);
            s->setProperty ("name", pageName (item.page));
            s->setProperty ("sub", sub);
            s->setProperty ("warning", warn);
            s->setProperty ("ring", ring);
            s->setProperty ("rect", boxOf (item.area));
            sections.add (var (s));
        }

        o->setProperty ("sections", sections);
        auto* input = new DynamicObject();
        input->setProperty ("field", inputPage->field.text);
        input->setProperty ("visible", inputPage->isVisible());
        input->setProperty ("trueInput", inputPage->trueInput());   // the bar is what comes in, before the plugin

        if (auto* m = instrument())
        {
            // the engine's own figures (dB, -100 for nothing), whatever the page shows: before the plugin, and after it
            input->setProperty ("level", Decibels::gainToDecibels (m->inputLevel, -100.0f));
            input->setProperty ("clipped", m->inputClipped);
            input->setProperty ("after", Decibels::gainToDecibels (m->sendLevel, -100.0f));
            input->setProperty ("stageMeter", static_cast<GainProcessor*> (m->gainNode->getProcessor())->isMeteringInput());   // its input pair goes past the feed: metered at its volume stage
            // ...and what the page shows of them
            input->setProperty ("shows", inputPage->trueInput() ? "input" : "afterPlugin");
            input->setProperty ("caption", inputPage->caption());
            input->setProperty ("bar", inputPage->level);
            input->setProperty ("loudest", inputPage->loudest);
            input->setProperty ("clipLight", inputPage->clipped);
            input->setProperty ("aimHere", inputPage->hasInput());
            input->setProperty ("gainWords", inputPage->hasInput() ? inputPage->gainWords() : String());
        }
        o->setProperty ("input", var (input));
        auto* output = new DynamicObject();
        Array<var> rows;

        for (const auto& row : outputPage->rows)
        {
            auto* v = new DynamicObject();
            v->setProperty ("code", row.code);
            v->setProperty ("text", row.text);
            v->setProperty ("who", row.who);
            v->setProperty ("chosen", row.chosen);
            v->setProperty ("available", row.available);
            rows.add (var (v));
        }

        output->setProperty ("rows", rows);
        output->setProperty ("knob", outputPage->knob.value);
        output->setProperty ("knobEnabled", outputPage->knob.isEnabled());
        output->setProperty ("limiter", outputPage->limOn);
        output->setProperty ("tooLoud", outputPage->tooLoud);
        output->setProperty ("visible", outputPage->isVisible());
        o->setProperty ("output", var (output));
        o->setProperty ("mixer", var (mixer->isVisible()));
        o->setProperty ("pageRowLevel", pageRow->level.value);
        o->setProperty ("pageRowMute", pageRow->mute.on);
        o->setProperty ("screen", screen->describe());
        o->setProperty ("plugins", pluginsPage->isVisible());
        o->setProperty ("pluginHead", pluginsPage->headName);
        o->setProperty ("scene", sceneBar->field.text);
        o->setProperty ("sceneIndex", engine.currentScene);
        {
            Array<var> names;

            for (auto* sc : engine.scenes)
                names.add (sc->name);

            o->setProperty ("scenes", names);
        }
        o->setProperty ("footer", footer->idealWidth());

        if (auto* pl = screen->isVisible() ? pluginsPage.get() : nullptr)
            o->setProperty ("pluginWell", boxOf (pl->well));

        FileOutputStream out { File (w[1]) };

        if (out.openedOk())
        {
            out.setPosition (0);
            out.truncate();
            out.writeText (JSON::toString (var (o)), false, false, nullptr);
        }
    }
    else
    {
        return "no such word: " + verb;
    }

    update();
    return {};
}
