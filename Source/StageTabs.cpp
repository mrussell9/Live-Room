#include "StageTabs.h"
#include "StageControls.h"
#include "MixerPanel.h"
#include "PlayerScreen.h"
#include "Presets.h"
#include "AmpPage.h"
#include "PluginParameters.h"
#include "Studio/Studio.h"
#include "Platform.h"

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

/** A standby instrument's "Use this": a button, outlined, that makes it the live one (the chip itself only selects).
    The owner, 2026-12-17: "Live" beside an instrument read as a state, not as something to press. */
void drawUseButton (Graphics& g, Rectangle<int> r, bool over)
{
    const auto box = r.toFloat().reduced (0.75f);
    g.setColour (over ? pt::bg5 : pt::bg2);
    g.fillRoundedRectangle (box, pt::cornerControl);
    g.setColour (over ? pt::text1 : pt::text2);
    g.drawRoundedRectangle (box, pt::cornerControl, 1.25f);
    pt::drawLabel (g, "Use this", r, pt::text1, Justification::centred, pt::font (11.5f, ui::Weight::bold).withExtraKerningFactor (0.02f));
}

/** The live instrument's mark, beside a standby one: a green dot and LIVE. A state: nothing to press. */
constexpr int liveTagWidth = 46;
void drawLiveTag (Graphics& g, Rectangle<int> r)
{
    drawDot (g, { (float) r.getX() + 4.0f, (float) r.getCentreY() }, pt::ok, 7.0f);
    pt::drawLabel (g, "LIVE", r.withTrimmedLeft (12), pt::ok, Justification::centredLeft, pt::font (10.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));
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
class StageTabs::TabRow final : public pt::Tipped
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
        const auto n = players.size() + 2;
        compact = n * (fullWidth + gap) > room;
        const auto w = compact ? compactWidth : fullWidth;
        overflow = jmax (0, n * (w + gap) - room);
        scroll = jlimit (0, overflow, scroll);
        const auto arrows = overflow > 0 ? 22 : 0;
        auto x = 12 + arrows - scroll;

        for (int i = -2; i < players.size(); ++i)   // BAND, MAIN MIX, then the players (Design/10 Revision C2: the Band first)
        {
            Entry e;
            e.id = i == -2 ? bandTab : i < 0 ? 0 : players[i]->id;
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
        if (e.id == bandTab)       pt::drawIcon (g, pt::Icon::band, iconBox (circle, 15.0f), pt::text1, 1.5f);
        else if (e.id == mainTab)  pt::drawIcon (g, pt::Icon::speaker, iconBox (circle, 16.0f), pt::text1, 1.5f);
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

        const auto name = e.id == bandTab ? String ("Band") : e.id == mainTab ? words::mainMix : e.id == addTab ? String ("New player") : p != nullptr ? p->name : String();
        String second;
        auto secondColour = pt::text3;

        if (e.id == bandTab)       second = String (stage.players().size()) + (stage.players().size() == 1 ? " player" : " players");
        else if (e.id == mainTab)  second = words::speakers;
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
        getProperties().set (ui::helpNameId, entry == nullptr ? String() : entry->id == -2 ? String ("Add player") : entry->id == bandTab ? String ("Band") : entry->id == mainTab ? words::mainMix : p != nullptr ? p->name : String ("New player"));
        getProperties().set (ui::helpTextId, entry == nullptr ? String()
                             : entry->id == -2 ? String ("A new tab for a player: say what they play, then plug them in.")
                             : entry->id == bandTab ? String ("Every player at a glance: their sound, Mute, and their headphones. (B)")
                             : entry->id == mainTab ? String ("What the room hears: every channel's level and pan, and where the speakers are. (0)")
                             : p != nullptr ? (stage.warningReason (*p).isNotEmpty() ? stage.warningReason (*p) + " " : String()) + "Everything of " + p->name + "'s: their instruments' inputs and plugins, their headphone mix and where it plays." + (index > 1 && index <= 10 ? " (" + String (index - 1) + ")" : String()) + " Right-click: rename, keep a copy, remove."
                             : String());
    }

    StageTabs& stage;
};

//==============================================================================
/** THE PAGE ROW (Design/10 Revision E): a player's name, their instrument chips (standby ones dim with ▶ Live) and Advanced;
    the Band's name and its counters; the Main mix's name, its two pages and Speaker volume. */
class StageTabs::PageRow final : public pt::Tipped
{
public:
    explicit PageRow (StageTabs& s)  : stage (s)
    {
        setRepaintsOnMouseActivity (true);
        level.valueRight = true;
        level.labelText = "Speaker volume";
        level.onChange = [this] (float db)
        {
            if (stage.tab == mainTab)
                stage.engine.setMasterDb (db);

            stage.refresh();
        };
        ui::setHelp (level, "Speaker volume", "How loud the speakers are, after every channel. Players' headphones do not change.");
        addChildComponent (level);
    }

    struct Chip { int id = 0; Rectangle<int> area, pill, tag; };   // (pill: Use this, on a standby one; tag: LIVE, on the live one beside it)
    struct PageItem { Page page; Rectangle<int> area; };
    struct Counter { pt::Icon icon; int count = 0; Colour colour; String name, help; Rectangle<int> area; bool dot = false; };
    std::vector<Chip> chips;
    std::vector<Counter> counters;
    Rectangle<int> plusChip, titleArea, advanced;
    std::vector<PageItem> items;
    pt::Knob level;

    static constexpr int itemWidth = 134, pillWidth = 74;

    static int heightFor (int tab)   { return tab == mainTab || tab == addTab ? pt::pagesHeight : 64; }

    void layout()
    {
        chips.clear();
        items.clear();
        counters.clear();
        auto r = getLocalBounds();
        auto* p = stage.player();
        const auto main = stage.tab == mainTab;
        level.setVisible (main);
        advanced = {};
        plusChip = {};

        if (main)
        {
            auto right = r.removeFromRight (220).withTrimmedRight (12);
            level.lowest = -60.0f;
            level.highest = 6.0f;
            level.zeroDb = -60.0f;
            level.setBounds (right.withSizeKeepingCentre (right.getWidth(), 46));
            auto left = r.removeFromLeft (jmin (r.getWidth() / 3 + 40, 460)).withTrimmedLeft (24);
            titleArea = left.withHeight (44).translated (0, 6);
            auto band = r.withTrimmedLeft (8).withSizeKeepingCentre (itemWidth * 2, r.getHeight()).withTrimmedTop (8);
            items.push_back ({ Page::mix, band.removeFromLeft (itemWidth) });
            items.push_back ({ Page::output, band.removeFromLeft (itemWidth) });
        }
        else if (stage.tab == addTab)
        {
            titleArea = r.withTrimmedLeft (24).withHeight (44).translated (0, 6);
        }
        else if (stage.tab == bandTab)
        {
            titleArea = r.withTrimmedLeft (24).withWidth (300);
            fillCounters();
            auto right = r.withTrimmedRight (28);

            for (auto it = counters.rbegin(); it != counters.rend(); ++it)
            {
                const auto w = 22 + 6 + pt::width (pt::numbers (15.0f, ui::Weight::bold), String (it->count));
                it->area = right.removeFromRight (w).withSizeKeepingCentre (w, 30);
                right.removeFromRight (22);
            }
        }
        else if (p != nullptr)
        {
            auto row = r.withTrimmedLeft (24);
            const auto nameWidth = pt::width (pt::title(), p->name.toUpperCase()) + 4;
            titleArea = row.removeFromLeft (nameWidth);
            row.removeFromLeft (24);
            advanced = r.withTrimmedRight (24).removeFromRight (130).withSizeKeepingCentre (130, 30);
            const auto chipFont = pt::font (13.0f, ui::Weight::medium);

            auto anyStandby = false;
            for (auto* m : stage.groupOf (*p))
                anyStandby = anyStandby || m->standby;

            for (auto* m : stage.groupOf (*p))
            {
                const auto name = stage.engine.instrumentName (*m);
                const auto tagged = anyStandby && ! m->standby;   // (LIVE only means something beside one that is not)
                const auto w = 14 + 18 + 10 + pt::width (chipFont, name) + 10 + (m->standby ? pillWidth : 8) + (tagged ? liveTagWidth + 8 : 0) + (m->muted ? 18 : 0) + 6;
                Chip chip;
                chip.id = m->id;
                chip.area = row.removeFromLeft (w).withSizeKeepingCentre (w, 34);
                chip.pill = m->standby ? chip.area.withLeft (chip.area.getRight() - pillWidth - 6).withWidth (pillWidth).withSizeKeepingCentre (pillWidth, 24) : Rectangle<int>();
                chip.tag = tagged ? chip.area.withLeft (chip.area.getRight() - liveTagWidth - 8).withWidth (liveTagWidth) : Rectangle<int>();
                chips.push_back (chip);
                row.removeFromLeft (8);
            }

            plusChip = row.removeFromLeft (36).withSizeKeepingCentre (36, 34);
        }

        repaint();
    }

    void fillCounters()
    {
        auto& engine = stage.engine;
        int players = 0, noHeadphones = 0, noPlugin = 0, clipped = 0, muted = 0, tooLoud = 0;

        for (auto* p : stage.players())
        {
            ++players;
            noHeadphones += needs::ears (engine, *p) != needs::Ears::fine ? 1 : 0;
            tooLoud += p->mixTooLoud ? 1 : 0;

            for (auto* m : stage.groupOf (*p))
                if (! m->standby)
                {
                    noPlugin += needs::whatIsWrong (engine, *m) == needs::Why::plugin ? 1 : 0;
                    clipped += m->inputClipped ? 1 : 0;
                    muted += m->muted ? 1 : 0;
                }
        }

        const auto add = [this] (pt::Icon icon, int count, Colour colour, const String& name, const String& help, bool dot = false)
        {
            Counter c;
            c.icon = icon, c.count = count, c.colour = colour, c.name = name, c.help = help, c.dot = dot;
            counters.push_back (c);
        };

        add (pt::Icon::person, players, pt::text2, "Players", "How many players are in the band.");

        if (noHeadphones > 0)  add (pt::Icon::headphonesOff, noHeadphones, pt::warn, "No headphones", "Players who hear nothing: no headphones chosen, or their outputs are not connected.");
        if (noPlugin > 0)      add (pt::Icon::module, noPlugin, pt::warn, "No plugin", "Instruments that make no sound until a plugin is chosen.");
        if (clipped > 0)       add (pt::Icon::socket, clipped, pt::rec, "Clipped", "Inputs that came in too loud and distorted. Turn the interface's gain down a little.", true);
        if (muted > 0)         add (pt::Icon::speakerMuted, muted, pt::mute, "Muted", "Instruments muted for everyone.");
        if (tooLoud > 0)       add (pt::Icon::headphones, tooLoud, pt::warn, "Too loud", "Headphone mixes held down by Ear protection: lower their headphone level.");
    }

    void paint (Graphics& g) override
    {
        g.fillAll (pt::bg2);
        auto* p = stage.player();
        auto* m = stage.instrument();
        const auto main = stage.tab == mainTab;
        const auto mouse = getMouseXYRelative();
        const auto over = [&] (Rectangle<int> a) { return isMouseOver() && a.contains (mouse); };

        const auto title = main ? words::mainMix : stage.tab == addTab ? String ("New player") : stage.tab == bandTab ? String ("Band") : p != nullptr ? p->name : String();
        pt::drawLabel (g, title, main || stage.tab == addTab ? titleArea.withHeight (30).translated (0, 4) : titleArea, pt::text1, Justification::centredLeft, pt::title());

        if (main || stage.tab == addTab)
        {
            g.setColour (pt::text3);
            g.setFont (pt::body());
            g.drawText (main ? words::mainLine : String ("Say what they play; the tab is theirs at once."), titleArea.withTrimmedTop (34).withHeight (20).translated (0, 4), Justification::centredLeft, true);
        }

        for (const auto& c : counters)
        {
            auto a = c.area;
            const auto icon = a.removeFromLeft (22).toFloat().withSizeKeepingCentre (20.0f, 20.0f);

            if (c.dot)  drawDot (g, icon.getCentre(), c.colour, 10.0f);
            else        pt::drawIcon (g, c.icon, icon, c.colour, 1.6f);

            a.removeFromLeft (6);
            g.setColour (c.colour == pt::text2 ? pt::text1 : c.colour);
            g.setFont (pt::numbers (15.0f, ui::Weight::bold));
            g.drawText (String (c.count), a, Justification::centredLeft, false);
        }

        for (const auto& chip : chips)
            if (auto* c = stage.engine.find (chip.id))
                paintChip (g, chip, *c, c->id == (m != nullptr ? m->id : 0), over (chip.area), over (chip.pill));

        if (! plusChip.isEmpty())
        {
            Path outline;
            outline.addRoundedRectangle (plusChip.toFloat().reduced (0.5f), pt::cornerControl);
            const float dashes[] { 3.0f, 3.0f };
            PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
            g.setColour (over (plusChip) ? pt::text1 : pt::line2.brighter (0.3f));
            g.fillPath (outline);
            pt::drawIcon (g, pt::Icon::plus, iconBox (plusChip, 14.0f), pt::text1, 1.5f);
        }

        if (! advanced.isEmpty())
        {
            const auto colour = over (advanced) ? pt::text1 : pt::text3;
            auto a = advanced;
            pt::drawIcon (g, pt::Icon::chevronRight, a.removeFromRight (16).toFloat().withSizeKeepingCentre (13.0f, 13.0f), colour, 1.6f);
            a.removeFromRight (8);
            pt::drawLabel (g, "Advanced", a, colour, Justification::centredRight, pt::font (12.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        }

        for (const auto& item : items)
            paintItem (g, item, over (item.area));
    }

    void paintChip (Graphics& g, const Chip& chip, const Member& c, bool selected, bool over, bool overPill)
    {
        const auto box = chip.area.toFloat().reduced (0.5f);
        const auto dim = c.standby;
        g.setColour (over && ! overPill ? pt::bg5 : dim ? pt::bg3 : pt::bg4);
        g.fillRoundedRectangle (box, pt::cornerControl);

        if (selected)
        {
            g.setColour (pt::text1);
            g.drawRoundedRectangle (box.reduced (0.5f), pt::cornerControl, 2.0f);
        }

        auto r = chip.area.reduced (14, 0);
        pt::drawIcon (g, pt::iconFor (c), r.removeFromLeft (18).toFloat().withSizeKeepingCentre (17.0f, 17.0f), stage.colourOf (c).withAlpha (dim ? 0.55f : 1.0f), 1.5f);
        r.removeFromLeft (10);
        const auto name = stage.engine.instrumentName (c);
        const auto font = pt::font (13.0f, ui::Weight::medium);
        g.setColour (dim ? pt::text3 : pt::text1);
        g.setFont (font);
        g.drawText (name, r.removeFromLeft (pt::width (font, name) + 2), Justification::centredLeft, false);
        r.removeFromLeft (8);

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

        if (! c.standby)
            pt::drawMeter (g, r.removeFromLeft (4).withSizeKeepingCentre (4, 16).toFloat(), pt::meterAt (c.level), true);

        if (! chip.pill.isEmpty())   // Use this: makes it live (the chip itself only selects)
            drawUseButton (g, chip.pill, overPill);

        if (! chip.tag.isEmpty())    // LIVE: the one heard (a state)
            drawLiveTag (g, chip.tag);

        if (needs::isProblem (needs::whatIsWrong (stage.engine, c)))
            drawDot (g, { box.getRight() - 4.0f, box.getY() + 4.0f }, pt::warn, 5.0f);
    }

    void paintItem (Graphics& g, const PageItem& item, bool over)
    {
        const auto shown = stage.page == item.page;
        auto r = item.area;
        const auto iconArea = r.removeFromTop (34);
        const auto colour = shown ? pt::text1 : over ? pt::text2 : pt::text3;
        pt::drawIcon (g, item.page == Page::mix ? pt::Icon::mix : pt::Icon::speaker, iconBox (iconArea.withTrimmedTop (6), 24.0f), colour, 1.6f);
        const auto [sub, warn] = subLine (item.page);

        if (warn)
            drawDot (g, { (float) iconArea.getCentreX() + 16.0f, (float) iconArea.getY() + 10.0f }, pt::warn, 6.0f);

        pt::drawLabel (g, item.page == Page::mix ? "Mix" : "Speakers output", r.removeFromTop (18), colour, Justification::centred, pt::font (11.5f, ui::Weight::bold).withExtraKerningFactor (0.10f));
        g.setColour (warn ? pt::warn : pt::text3);
        g.setFont (pt::caption());
        g.drawFittedText (sub, r.removeFromTop (16).reduced (4, 0), Justification::centred, 1, 0.9f);

        if (shown)
            drawDot (g, { (float) item.area.getCentreX(), (float) r.getY() + 4.0f }, pt::text1, 5.0f);
    }

    /** The line under a Main mix page's name, and whether it is a warning. */
    std::pair<String, bool> subLine (Page which) const
    {
        auto& engine = stage.engine;

        if (which == Page::mix)
            return { "Every channel", false };

        return { engine.mainOutput >= 0 ? Engine::outputName (engine.mainOutput).upToFirstOccurrenceOf (" (", false, false) : String ("Off"), engine.mainOutput < 0 };
    }

    void mouseDown (const MouseEvent& e) override
    {
        const auto at = e.getPosition();

        for (const auto& chip : chips)
            if (chip.area.contains (at))
            {
                if (e.mods.isPopupMenu())
                    return showChipMenu (chip.id);

                if (chip.pill.contains (at))
                    return stage.setState (chip.id, true);

                if (e.getNumberOfClicks() == 2)   // (double-click a standby chip: Make live)
                {
                    if (auto* c = stage.engine.find (chip.id); c != nullptr && c->standby)
                        stage.setState (chip.id, true);

                    return;
                }

                return stage.chooseInstrument (chip.id);
            }

        if (plusChip.contains (at) && stage.tab > 0)
            return stage.showAttachMenu (stage.tab, this);

        if (advanced.contains (at) && stage.tab > 0)
            return stage.showAdvanced (this);

        for (const auto& c : counters)
            if (c.area.contains (at))
                return;

        for (const auto& item : items)
            if (item.area.contains (at))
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

            if (chosen == rename)        stage.renameInstrument (id);
            else if (chosen == live)     stage.setState (id, true);
            else if (chosen == standby)  stage.setState (id, false);
            else if (chosen == remove)   stage.askToRemove (id);
        });
    }

    void mouseMove (const MouseEvent& e) override
    {
        String name, text;
        auto* p = stage.player();
        const auto at = e.getPosition();

        for (const auto& chip : chips)
            if (chip.area.contains (at))
                if (auto* c = stage.engine.find (chip.id))
                {
                    name = stage.engine.instrumentName (*c);
                    text = chip.pill.contains (at) ? "Use this: " + p->name + " is heard on the " + needs::instrumentWords (stage.engine, *c) + ", and the one live now goes on standby."
                         : chip.tag.contains (at) ? String ("Live: this is the one heard. The others are on standby.")
                         : c->standby ? String ("On standby: loaded and silent. Click: see its chain. Use this: make it the one heard.")
                         : c->type == InstrumentType::vocals ? String ("Click: see its chain. A microphone is always live.")
                         : String ("Live. Click: see its chain. Right-click: rename, standby, remove.");
                }

        if (plusChip.contains (at) && p != nullptr)
        {
            name = "Add";
            text = "Add an instrument or microphone for " + p->name + ".";
        }

        if (advanced.contains (at) && p != nullptr)
        {
            name = "Advanced";
            text = "Rename, standby, the MIDI monitor, keep a copy of " + p->name + ", remove.";
        }

        for (const auto& c : counters)
            if (c.area.contains (at))
                name = c.name, text = c.help;

        for (const auto& item : items)
            if (item.area.contains (at))
            {
                name = item.page == Page::mix ? "Mix" : "Speakers output";
                text = item.page == Page::mix ? String ("Every channel's level and pan in the Main mix. (X)") : String ("Where the room's speakers are plugged in, and how loud. (O)");
            }

        setTip (name, text);
    }

    StageTabs& stage;
};

//==============================================================================
namespace
{
/** A block of the chain: a dark card; the chosen one outlined white. */
void drawBlock (Graphics& g, Rectangle<int> area, bool chosen, bool over, bool dashed = false, Colour dashColour = pt::warn)
{
    const auto box = area.toFloat();

    if (chosen)
    {
        g.setColour (Colours::white.withAlpha (0.10f));
        g.fillRoundedRectangle (box.expanded (4.0f), pt::cornerCard + 3.0f);
    }

    g.setColour (over ? pt::bg5 : pt::bg4);
    g.fillRoundedRectangle (box, pt::cornerCard);

    if (dashed)
    {
        Path outline;
        outline.addRoundedRectangle (box.reduced (1.0f), pt::cornerCard);
        const float dashes[] { 5.0f, 4.0f };
        PathStrokeType (1.5f).createDashedStroke (outline, outline, dashes, 2);
        g.setColour (dashColour);
        g.fillPath (outline);
    }

    if (chosen)
    {
        g.setColour (pt::text1);
        g.drawRoundedRectangle (box.reduced (1.0f), pt::cornerCard, 2.0f);
    }
}

void drawSmallLabel (Graphics& g, const String& text, Rectangle<int> area, Colour colour, Justification j = Justification::centredLeft)
{
    pt::drawLabel (g, text, area, colour, j, pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.16f));
}

/** "1-2", "9", "" for off: an output code in the fewest words. */
String pairText (int code)
{
    if (code < 0)
        return {};

    const auto first = Engine::firstChannelOf (code) + 1;
    return Engine::isStereoOutput (code) ? String (first) + "-" + String (first + 1) : String (first);
}

/** The number of an input as the interface prints it ("2"), or its name ("EFNOTE 1") for another device; "" for none. */
String inputNumber (const Engine& engine, const Member& m)
{
    if (m.inputChannel < 0)
        return {};

    auto text = engine.inputName (m.inputChannel);

    if (text.startsWith ("Input "))
        text = text.fromFirstOccurrenceOf ("Input ", false, false);

    if (m.takesPair() && m.inputRight >= 0 && (m.source || m.hearsModule()))
        text << "+" << String (m.inputRight + 1);

    return text;
}
}

//==============================================================================
namespace
{
/** The window at the right of the chain (Design/10 Revision F): a panel whose left edge is open where the chosen block
    of the chain joins it, like a tab (`join`: that block's top and bottom, in the panel's own y). */
void drawWindowFrame (Graphics& g, Rectangle<int> area, Range<int> join)
{
    const auto box = area.toFloat();
    g.setColour (pt::bg3);
    g.fillRoundedRectangle (box, pt::cornerCard + 2.0f);
    g.setColour (pt::line);
    g.drawRoundedRectangle (box.reduced (0.5f), pt::cornerCard + 2.0f, 1.0f);

    if (! join.isEmpty())
    {
        g.setColour (pt::bg3);
        g.fillRect (Rectangle<int> (area.getX(), join.getStart() + 1, 2, join.getLength() - 2));
    }
}

/** A downward wire with its arrowhead (the chain's column). */
void drawDownWire (Graphics& g, float x, float top, float bottom, Colour colour, bool dashed = false, bool head = true)
{
    if (bottom - top < 2.0f)
        return;

    Path line;
    line.startNewSubPath (x, top);
    line.lineTo (x, bottom - (head ? 6.0f : 0.0f));
    Path stroke;

    if (dashed)
    {
        const float dashes[] { 6.0f, 5.0f };
        PathStrokeType (2.0f).createDashedStroke (stroke, line, dashes, 2);
    }
    else
    {
        PathStrokeType (2.0f).createStrokedPath (stroke, line);
    }

    g.setColour (colour);
    g.fillPath (stroke);

    if (head)
    {
        Path h;
        h.addTriangle (x - 5.0f, bottom - 7.0f, x + 5.0f, bottom - 7.0f, x, bottom);
        g.fillPath (h);
    }
}
}

//==============================================================================
/** THE CHAIN (Design/10 Revision F, Design/mockups/chain-left.html): the chosen instrument's signal path down a column at
    the left. INPUT (socket, number, a thin meter with its aim band, the clip light) > AMP (DI, its plugin, or ?) > its
    effects, one row each (dim when off), and + for another > the mute node > a fork down a spine into SPEAKERS OUTPUT
    and the player's OUTPUT. A click on a block shows it in the window at the right, which the chosen block joins like
    a tab; the mute node is Mute for everyone; Speakers output goes to the Main mix tab. An effect is dragged up or down
    to move it, and right-clicked for its menu. */
class StageTabs::ChainView final : public pt::Tipped
{
public:
    explicit ChainView (StageTabs& s)  : stage (s)   { setRepaintsOnMouseActivity (true); }

    static constexpr int padRight = 14;   // (between a block and the window; the chosen block runs across it)
    struct Fx { int id = 0; Rectangle<int> area; };
    Rectangle<int> inputBox, ampBox, addBox, speakersBox, outputBox;
    std::vector<Fx> fx;
    Rectangle<float> node;
    float forkTop = 0.0f, spineX = 0.0f;
    float shownLevel = -1.0f;
    bool shownClip = false, compact = false;
    String shownShape;
    int dragId = 0, dragTo = -1, dragY = 0;
    bool dragging = false;

    enum class Part { none, input, amp, effect, add, mute, speakers, output };

    Member* instrument() const   { return stage.instrument(); }

    /** What decides where the blocks are: the effects (number and order) and whether + shows. */
    String shape() const
    {
        String s;

        if (auto* m = instrument())
        {
            s << m->id << ":" << (int) addShown (*m) << ":";

            for (auto& e : m->effects)
                s << e.id << ",";
        }

        return s + ":" + String (getHeight());
    }

    bool addShown (const Member& m) const
    {
        return stage.effectsOffered (m) && (int) m.effects.size() < Member::mostEffects;
    }

    void resized() override   { layout(); }

    void layout()
    {
        shownShape = shape();
        fx.clear();
        auto* m = instrument();

        if (m == nullptr)
            return;

        const auto w = getWidth() - padRight;
        const auto H = getHeight();
        const auto n = stage.effectsOffered (*m) ? (int) m->effects.size() : 0;
        const auto add = addShown (*m);
        const auto pads = 12 + 12;

        // full size first; a short window (1240 x 760 with four effects) has the smaller one
        struct Sizes { int in, amp, fx, fxGap, add, node, ob, obGap, fork, arrowMin, arrowMax; };
        const Sizes full  { 88, 66, 40, 8, 30, 42, 76, 10, 22, 14, 40 };
        const Sizes small { 74, 56, 32, 6, 26, 36, 62, 8, 18, 10, 30 };
        const auto arrows = (n > 0 || add) ? 3 : 2;
        const auto fixedOf = [&] (const Sizes& z) { return z.in + z.amp + n * z.fx + jmax (0, n - 1) * z.fxGap + (add ? (n > 0 ? z.fxGap : 0) + z.add : 0) + z.node + z.fork + 2 * z.ob + z.obGap; };
        compact = H - pads - fixedOf (full) - arrows * full.arrowMin < 0;
        const auto& z = compact ? small : full;
        const auto spare = jmax (0, H - pads - fixedOf (z));
        const auto arrow = jlimit (z.arrowMin, z.arrowMax, spare / arrows);
        const auto under = jmax (0, spare - arrows * arrow);   // (what is left: between the mute node and the fork, so the outputs stand at the bottom)

        auto y = 12;
        inputBox = { 0, y, w, z.in };              y += z.in + arrow;
        ampBox = { 0, y, w, z.amp };               y += z.amp;

        if (n > 0 || add)
            y += arrow;

        for (int i = 0; i < n; ++i)
        {
            fx.push_back ({ m->effects[(size_t) i].id, { 0, y, w, z.fx } });
            y += z.fx + (i + 1 < n ? z.fxGap : 0);
        }

        if (add)
        {
            y += n > 0 ? z.fxGap : 0;
            addBox = { 0, y, w, z.add };
            y += z.add;
        }
        else
        {
            addBox = {};
        }

        y += arrow;
        node = Rectangle<float> ((float) z.node, (float) z.node).withCentre ({ (float) w * 0.5f, (float) y + (float) z.node * 0.5f });
        y += z.node + under;
        forkTop = (float) y;
        y += z.fork;
        spineX = 9.0f;
        speakersBox = { 24, y, w - 24, z.ob };     y += z.ob + z.obGap;
        outputBox = { 24, y, w - 24, z.ob };
    }

    Part partAt (Point<int> p, int* which = nullptr) const
    {
        if (inputBox.contains (p))                          return Part::input;
        if (ampBox.contains (p))                            return Part::amp;

        for (const auto& f : fx)
            if (f.area.contains (p))
            {
                if (which != nullptr)
                    *which = f.id;

                return Part::effect;
            }

        if (addBox.contains (p))                            return Part::add;
        if (node.expanded (4.0f).contains (p.toFloat()))    return Part::mute;
        if (speakersBox.contains (p))                       return Part::speakers;
        if (outputBox.contains (p))                         return Part::output;
        return Part::none;
    }

    Rectangle<int> chosenBox() const
    {
        if (stage.choosing == 0)   // (the effect chooser, from +: + is the chosen block)
            return addBox;

        if (stage.choosing > 0)    // (...from an effect's Change...: that effect)
        {
            for (const auto& f : fx) if (f.id == stage.choosing) return f.area;
            return {};
        }

        switch (stage.page)
        {
            case Page::input:    return inputBox;
            case Page::plugins:  return ampBox;
            case Page::effect:   for (const auto& f : fx) if (f.id == stage.effectId) return f.area;  return {};
            case Page::mix:
            case Page::output:   return outputBox;
        }

        return {};
    }

    /** The chosen block's top and bottom: where the window's left edge is open. */
    Range<int> join() const   { const auto b = chosenBox(); return b.isEmpty() ? Range<int>() : Range<int> (b.getY(), b.getBottom()); }

    void tick()
    {
        auto* m = instrument();

        if (m == nullptr || ! isVisible())
            return;

        if (shape() != shownShape)   // (an effect added, removed or moved, from a phone or a scene too: the column, and the window's join)
        {
            stage.layoutPages();
            repaint();
        }

        const auto level = pt::meterAt (m->standby ? 0.0f : stage.midiPlayed (*m) ? m->sendLevel : m->inputLevel);

        if (std::abs (level - shownLevel) > 0.004f || shownClip != m->inputClipped)
        {
            shownLevel = level;
            shownClip = m->inputClipped;
            repaint (inputBox.expanded (4));
        }
    }

    /** A block: a dark card; the chosen one is the window's colour and runs on into it, with a white edge at its left. */
    void drawCard (Graphics& g, Rectangle<int> area, bool chosen, bool over, bool dashed = false, Colour dashColour = pt::warn) const
    {
        if (chosen)
        {
            const auto joined = area.withRight (getWidth()).toFloat();
            Path p;
            p.addRoundedRectangle (joined.getX(), joined.getY(), joined.getWidth(), joined.getHeight(), pt::cornerCard + 2.0f, pt::cornerCard + 2.0f, true, false, true, false);
            g.setColour (pt::bg3);
            g.fillPath (p);
            g.setColour (pt::line);
            g.fillRect (joined.withHeight (1.0f).withTrimmedLeft (6.0f));
            g.fillRect (joined.withTop (joined.getBottom() - 1.0f).withTrimmedLeft (6.0f));
            g.setColour (pt::text1);
            g.fillRoundedRectangle (joined.withWidth (3.0f), 1.5f);
            return;
        }

        drawBlock (g, area, false, over, dashed, dashColour);
    }

    void paint (Graphics& g) override
    {
        auto* m = instrument();
        auto* p = stage.player();

        if (m == nullptr || p == nullptr)
            return;

        auto& engine = stage.engine;
        const auto mouse = getMouseXYRelative();
        int overFx = 0;
        const auto hovered = isMouseOver() && ! dragging ? partAt (mouse, &overFx) : Part::none;
        const auto standby = m->standby;
        const auto wire = Colour (0xff6a6a6a);
        const auto cx = (float) (getWidth() - padRight) * 0.5f;

        if (standby)
            g.beginTransparencyLayer (0.45f);

        // the wires, top to bottom
        const auto afterAmp = ! fx.empty() ? (float) fx.front().area.getY() : ! addBox.isEmpty() ? (float) addBox.getY() : node.getY();
        drawDownWire (g, cx, (float) inputBox.getBottom() + 2.0f, (float) ampBox.getY() - 2.0f, wire);
        drawDownWire (g, cx, (float) ampBox.getBottom() + 2.0f, afterAmp - 2.0f, wire);

        for (size_t i = 0; i + 1 < fx.size(); ++i)
            drawDownWire (g, cx, (float) fx[i].area.getBottom(), (float) fx[i + 1].area.getY(), wire, false, false);

        if (! addBox.isEmpty() && ! fx.empty())
            drawDownWire (g, cx, (float) fx.back().area.getBottom(), (float) addBox.getY(), wire, false, false);

        const auto beforeNode = ! addBox.isEmpty() ? (float) addBox.getBottom() : ! fx.empty() ? (float) fx.back().area.getBottom() : (float) ampBox.getBottom();

        if (! fx.empty() || ! addBox.isEmpty())
            drawDownWire (g, cx, beforeNode + 2.0f, node.getY() - 2.0f, wire);

        // after the mute node: dashed and blue when muted for everyone
        const auto out = m->muted ? pt::mute : wire;
        drawDownWire (g, cx, node.getBottom(), forkTop, out, m->muted, false);
        {
            Path f;
            f.startNewSubPath (cx, forkTop);
            f.cubicTo (cx, forkTop + (float) (speakersBox.getY() - forkTop) * 0.65f, spineX, forkTop + 4.0f, spineX, (float) speakersBox.getY());
            f.lineTo (spineX, (float) outputBox.getCentreY());
            Path stroke;

            if (m->muted)
            {
                const float dashes[] { 6.0f, 5.0f };
                PathStrokeType (2.0f).createDashedStroke (stroke, f, dashes, 2);
            }
            else
            {
                PathStrokeType (2.0f).createStrokedPath (stroke, f);
            }

            g.setColour (out);
            g.fillPath (stroke);

            for (const auto* box : { &speakersBox, &outputBox })
            {
                const auto y = (float) box->getCentreY();
                g.fillRect (Rectangle<float> (spineX, y - 1.0f, (float) box->getX() - spineX - 7.0f, 2.0f));
                Path head;
                head.addTriangle ((float) box->getX() - 8.0f, y - 5.0f, (float) box->getX() - 8.0f, y + 5.0f, (float) box->getX() - 1.0f, y);
                g.fillPath (head);
            }
        }

        paintInput (g, *m, hovered == Part::input);
        paintAmp (g, *m, hovered == Part::amp);

        for (const auto& f : fx)
            if (f.id != dragId || ! dragging)
                if (auto* e = m->effect (f.id))
                    paintEffect (g, *m, *e, f.area, hovered == Part::effect && overFx == f.id);

        if (! addBox.isEmpty() && chosenBox() == addBox)   // (the chooser is open: + runs on into the window, as a chosen block)
        {
            drawCard (g, addBox, true, false);
            auto r = addBox.reduced (14, 0).withTrimmedLeft (2);
            pt::drawIcon (g, pt::Icon::plus, r.removeFromLeft (22).toFloat().withSizeKeepingCentre (16.0f, 16.0f), pt::text1, 1.6f);
            r.removeFromLeft (11);
            g.setColour (pt::text1);
            g.setFont (pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.12f));
            g.drawFittedText ("ADD AN EFFECT", r, Justification::centredLeft, 1, 0.75f);
        }
        else if (! addBox.isEmpty())
        {
            const auto locked = stage.effectsLocked();
            const auto over = hovered == Part::add && ! locked;
            const auto b = addBox.toFloat().reduced (0.75f);
            Path outline;
            outline.addRoundedRectangle (b, 8.0f);
            const float dashes[] { 5.0f, 4.0f };
            PathStrokeType (1.5f).createDashedStroke (outline, outline, dashes, 2);
            g.setColour (locked ? pt::line2.withAlpha (0.5f) : over ? pt::text3 : pt::line2.brighter (0.1f));
            g.fillPath (outline);
            pt::drawIcon (g, pt::Icon::plus, addBox.toFloat().withSizeKeepingCentre (16.0f, 16.0f), locked ? pt::textOff : over ? pt::text1 : pt::text3, 1.6f);
        }

        // the mute node: a plain speaker; crossed and blue when muted for everyone
        g.setColour (m->muted ? pt::mute : hovered == Part::mute ? pt::bg5 : pt::bg4);
        g.fillEllipse (node);
        g.setColour (m->muted ? pt::mute.brighter (0.3f) : pt::line2);
        g.drawEllipse (node.reduced (0.75f), 1.5f);
        pt::drawIcon (g, m->muted ? pt::Icon::speakerMuted : pt::Icon::speakerOn, node.withSizeKeepingCentre (20.0f, 20.0f), m->muted ? pt::bg0 : pt::text1, 1.6f);

        if (m->muted)
            drawSmallLabel (g, "Muted", Rectangle<float> (node.getRight() + 8.0f, node.getCentreY() - 8.0f, 60.0f, 16.0f).toNearestInt(), pt::mute);

        // SPEAKERS OUTPUT: the instrument's Main mix level, and where the speakers are (set on the Main mix tab)
        {
            drawCard (g, speakersBox, false, hovered == Part::speakers);
            auto r = speakersBox.reduced (12, compact ? 7 : 10);
            drawSmallLabel (g, "Speakers output", r.removeFromTop (14), pt::text3);
            r.removeFromTop (compact ? 4 : 8);
            const auto pair = pairText (engine.mainOutput);
            paintPair (g, r.removeFromRight (62), pair, pair.isEmpty() ? String ("Off") : pair, pair.isEmpty() ? pt::warn : pt::text1, true);
            pt::drawIcon (g, pt::Icon::speaker, r.removeFromLeft (26).toFloat().withSizeKeepingCentre (22.0f, 26.0f), pt::text1, 1.5f);
            r.removeFromLeft (8);
            pt::drawValue (g, ChannelStrip::decibels (m->gainDb, false), "dB", r, Justification::centredLeft, pt::numbers (compact ? 18.0f : 21.0f, ui::Weight::medium));
        }

        // <PLAYER>'S OUTPUT: their headphones, the level, and the sockets they play from
        {
            drawCard (g, outputBox, chosenBox() == outputBox, hovered == Part::output);
            auto r = outputBox.reduced (12, compact ? 7 : 10);
            auto top = r.removeFromTop (14);
            const auto [problem, colour] = outputProblem (*p);
            const auto off = p->mixOutput < 0 || p->mixIndex < 0;
            const auto offWarns = off && colour == pt::warn;   // (hearing the Main mix on a device with one pair is not a fault)
            const auto mainMix = off && p->mixIndex >= 0 && needs::hearsMainMix (stage.engine, *p);   // (one pair: they hear the Main mix, as the speakers do)

            // The name, then the problem after a gap: in words when they fit whole, else the dot alone
            // (the struck socket pair below and the hover tip say the rest; the name is never squeezed into it).
            const auto labelFont = pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.16f);
            const auto name = (p->name + "'s output").toUpperCase();
            const auto nameW = jmin (top.getWidth() - (problem.isNotEmpty() && ! mainMix ? 18 : 0), pt::width (labelFont, name) + 2);
            g.setColour (mainMix ? pt::text2 : stage.colourOf (*p));   // (one pair: a plain grey label, as SPEAKERS OUTPUT: nothing to fix)
            g.setFont (labelFont);
            g.drawFittedText (name, top.removeFromLeft (nameW), Justification::centredLeft, 1, 0.7f);

            if (problem.isNotEmpty() && ! mainMix)
            {
                top.removeFromLeft (8);
                drawDot (g, { (float) top.getX() + 3.0f, (float) top.getCentreY() }, colour, 7.0f);
                const auto words = problem.toUpperCase();

                if (pt::width (labelFont, words) <= top.getWidth() - 10)
                {
                    g.setColour (colour);
                    g.drawText (words, top.withTrimmedLeft (10), Justification::centredLeft, false);
                }
            }
            r.removeFromTop (compact ? 4 : 8);

            if (! off)
                paintPair (g, r.removeFromRight (62), stage.outputPair (*p), stage.outputPair (*p), problem.isEmpty() ? pt::text1 : colour, false, problem.isNotEmpty());

            if (mainMix)   // the headphones icon (not crossed out) and the words: they hear the Main mix
            {
                pt::drawIcon (g, pt::Icon::headphones, r.removeFromLeft (26).toFloat().withSizeKeepingCentre (24.0f, 24.0f), pt::text1, 1.5f);
                r.removeFromLeft (8);
                g.setColour (pt::text1);
                g.setFont (pt::font (compact ? 14.0f : 15.0f, ui::Weight::medium));
                g.drawText ("Main mix", r, Justification::centredLeft, true);
            }
            else
            {
                pt::drawIcon (g, off ? pt::Icon::headphonesOff : pt::Icon::headphones, r.removeFromLeft (26).toFloat().withSizeKeepingCentre (24.0f, 24.0f), offWarns ? pt::warn : off ? pt::text3 : pt::text1, 1.5f);
                r.removeFromLeft (8);
                pt::drawValue (g, ChannelStrip::decibels (p->mixLevelDb, false), "dB", r, Justification::centredLeft, pt::numbers (compact ? 18.0f : 21.0f, ui::Weight::medium), p->mixTooLoud ? pt::warn : pt::text1);
            }
        }

        if (standby)
            g.endTransparencyLayer();

        // an effect being dragged: where it would go, and the effect under the mouse
        if (dragging && dragId != 0)
            if (auto* e = m->effect (dragId))
            {
                const auto targetY = dragTo <= 0 ? fx.front().area.getY() - 4 : dragTo >= (int) fx.size() ? fx.back().area.getBottom() + 3
                                                 : (fx[(size_t) dragTo - 1].area.getBottom() + fx[(size_t) dragTo].area.getY()) / 2;
                g.setColour (pt::text1);
                g.fillRoundedRectangle (Rectangle<float> (0.0f, (float) targetY - 1.0f, (float) (getWidth() - padRight), 2.0f), 1.0f);
                const auto& first = fx.front().area;
                auto area = first.withY (jlimit (0, getHeight() - first.getHeight(), dragY - first.getHeight() / 2));
                g.setColour (Colours::black.withAlpha (0.4f));
                g.fillRoundedRectangle (area.toFloat().translated (0.0f, 3.0f), pt::cornerCard);
                paintEffect (g, *m, *e, area, true);
            }
    }

    /** The sockets a block plays from, in a small field: "1-2". */
    static void paintPair (Graphics& g, Rectangle<int> area, const String& pair, const String& text, Colour colour, bool readOnly, bool struck = false)
    {
        auto pill = area.withSizeKeepingCentre (area.getWidth(), 24);

        if (! readOnly)
        {
            g.setColour (pt::bg2);
            g.fillRoundedRectangle (pill.toFloat(), pt::cornerControl);
            g.setColour (pt::line2);
            g.drawRoundedRectangle (pill.toFloat().reduced (0.5f), pt::cornerControl, 1.0f);
        }

        auto in = pill.reduced (7, 0);
        pt::drawIcon (g, pt::Icon::socket, in.removeFromLeft (14).toFloat().withSizeKeepingCentre (13.0f, 13.0f), colour, 1.5f);
        in.removeFromLeft (5);
        const auto font = pt::numbers (13.0f, ui::Weight::bold);
        pt::drawLabel (g, text, in, colour, Justification::centredLeft, font);

        if (struck)
        {
            g.setColour (colour);
            g.drawLine ((float) in.getX(), (float) in.getCentreY(), (float) in.getX() + (float) pt::width (font, pair), (float) in.getCentreY(), 1.5f);
        }
    }

    /** What is wrong with where the player's headphones play, in a word or two, and its colour; empty when nothing is. */
    std::pair<String, Colour> outputProblem (const Member& p) const
    {
        if (p.mixIndex < 0)        return { "No mix", pt::text3 };
        if (p.mixOutput < 0 && needs::hearsMainMix (stage.engine, p))   return { "Main mix", pt::text3 };   // (one pair of outputs: not a fault, owner's point 6)
        if (p.mixOutput < 0)       return { "Off", pt::warn };
        if (! stage.engine.outputChoices().contains (p.mixOutput))   return { "Not connected", pt::warn };
        return { {}, {} };
    }

    String inputProblem (const Member& m, Colour& colour) const
    {
        const auto why = needs::whatIsWrong (stage.engine, m);
        colour = pt::warn;

        if (! stage.midiPlayed (m) && m.inputClipped)   { colour = pt::rec; return "Clipped"; }
        if (why == needs::Why::input)                   return "No input";
        if (why == needs::Why::midiDevice)              return "No device";
        if (why == needs::Why::deviceAway)              return "Not connected";
        return {};
    }

    void paintInput (Graphics& g, const Member& m, bool over)
    {
        const auto midi = stage.midiPlayed (m);
        drawCard (g, inputBox, chosenBox() == inputBox, over);
        auto r = inputBox.reduced (14, compact ? 8 : 11).withTrimmedLeft (chosenBox() == inputBox ? 2 : 0);
        auto top = r.removeFromTop (14);
        Colour colour;
        const auto problem = inputProblem (m, colour);

        if (problem.isNotEmpty())
        {
            const auto w = 14 + pt::width (pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.16f), problem.toUpperCase());
            auto l = top.removeFromRight (w);
            drawDot (g, { (float) l.getX() + 3.0f, (float) l.getCentreY() }, colour, 7.0f);
            drawSmallLabel (g, problem, l.withTrimmedLeft (10), colour);
        }

        drawSmallLabel (g, "Input", top, pt::text3);
        auto meterRow = r.removeFromBottom (10);
        r.removeFromBottom (compact ? 4 : 8);
        pt::drawIcon (g, midi ? pt::Icon::midi : pt::Icon::socket, r.removeFromLeft (26).toFloat().withSizeKeepingCentre (24.0f, 24.0f), pt::text1, 1.6f);
        r.removeFromLeft (10);
        const auto number = midi ? String ("MIDI") : inputNumber (stage.engine, m);
        g.setColour (number.isEmpty() ? pt::warn : pt::text1);
        g.setFont (pt::numbers (number.length() > 3 ? 18.0f : compact ? 24.0f : 28.0f, ui::Weight::bold));
        g.drawFittedText (number.isEmpty() ? String::fromUTF8 ("\xe2\x80\x93") : number, r, Justification::centredLeft, 1, 0.6f);

        // the meter across: what comes in (a MIDI instrument: the sound after its plugin), the aim band, the clip light
        auto led = meterRow.removeFromRight (10);
        meterRow.removeFromRight (8);
        const auto bar = meterRow.toFloat().withSizeKeepingCentre ((float) meterRow.getWidth(), 8.0f);
        g.setColour (pt::meterWell);
        g.fillRoundedRectangle (bar, 2.0f);

        if (! midi)
        {
            const auto at = [&] (float db) { return bar.getX() + bar.getWidth() * jlimit (0.0f, 1.0f, 1.0f + db / 40.0f); };
            g.setColour (Colours::white.withAlpha (0.14f));
            g.fillRect (Rectangle<float> (at (-18.0f), bar.getY(), at (-6.0f) - at (-18.0f), bar.getHeight()));
        }

        const auto level = jmax (0.0f, shownLevel);

        if (level > 0.0f)
        {
            const auto lit = bar.withWidth (bar.getWidth() * level);
            ColourGradient gradient (pt::meter, bar.getX(), 0.0f, pt::meterClip, bar.getRight(), 0.0f, false);
            gradient.addColour (0.84, pt::meter);
            gradient.addColour (0.86, pt::meterHot);
            gradient.addColour (0.96, pt::meterHot);
            g.setGradientFill (gradient);
            g.fillRect (lit);
        }

        if (! midi)
            drawDot (g, led.toFloat().getCentre(), m.inputClipped ? pt::meterClip : pt::rec.withAlpha (0.28f), 10.0f);
    }

    void paintAmp (Graphics& g, const Member& m, bool over)
    {
        auto& engine = stage.engine;
        const auto noSound = ! m.plugin && ! needs::isDirect (m);
        const auto chosen = chosenBox() == ampBox;
        drawCard (g, ampBox, chosen, over, noSound);
        auto r = ampBox.reduced (14, compact ? 8 : 12).withTrimmedLeft (chosen ? 2 : 0);
        const auto why = needs::whatIsWrong (engine, m);
        const auto iconBox = r.removeFromLeft (30).toFloat().withSizeKeepingCentre (28.0f, 28.0f);
        r.removeFromLeft (12);
        auto words = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), 44));
        const auto big = pt::font (compact ? 19.0f : 22.0f, ui::Weight::bold).withExtraKerningFactor (0.12f);

        if (noSound)   // a MIDI instrument with no plugin: no sound yet
        {
            pt::drawLabel (g, "?", iconBox.toNearestInt(), pt::warn, Justification::centred, pt::font (30.0f, ui::Weight::bold));
            pt::drawLabel (g, "No plugin", words, pt::warn, Justification::centredLeft, pt::font (14.0f, ui::Weight::bold).withExtraKerningFactor (0.06f));
            return;
        }

        if (! m.plugin)   // DI: as it comes in, no amp
        {
            pt::drawIcon (g, pt::Icon::diBox, iconBox, pt::text1, 1.6f);
            pt::drawIcon (g, pt::Icon::lock, Rectangle<float> ((float) ampBox.getRight() - 24.0f, (float) ampBox.getY() + 8.0f, 14.0f, 14.0f), pt::text3, 1.4f);
            pt::drawLabel (g, "DI", words.removeFromTop (words.getHeight() / 2 + 2), pt::text1, Justification::bottomLeft, big);
            auto line = words.withTrimmedTop (4);
            pt::drawIcon (g, pt::Icon::wave, line.removeFromLeft (26).toFloat().withSizeKeepingCentre (26.0f, 14.0f), pt::text3, 1.4f);
            line.removeFromLeft (6);
            g.setColour (pt::text3);
            g.setFont (pt::font (12.0f, ui::Weight::medium));
            g.drawText ("plain " + needs::instrumentWords (engine, m), line, Justification::centredLeft, true);
            return;
        }

        const auto amp = (m.type == InstrumentType::guitar || m.type == InstrumentType::bass) && ! m.isInstrumentPlugin();
        pt::drawIcon (g, amp ? pt::Icon::amp : pt::Icon::module, iconBox, pt::text1, 1.6f);
        pt::drawLabel (g, amp ? "Amp" : "Plugin", words.removeFromTop (words.getHeight() / 2 + 2), pt::text1, Justification::bottomLeft, big);
        const auto broken = why == needs::Why::missing || why == needs::Why::failed;
        g.setColour (broken ? pt::warn : pt::text2);
        g.setFont (pt::font (12.0f, ui::Weight::medium));
        g.drawText (m.plugin->name + (why == needs::Why::missing ? " (missing)" : why == needs::Why::failed ? " (failed)" : m.loading ? String::fromUTF8 (" \xe2\x80\xa6") : String()),
                    words.withTrimmedTop (4), Justification::centredLeft, true);
    }

    void paintEffect (Graphics& g, const Member& m, const Member::Effect& e, Rectangle<int> area, bool over)
    {
        const auto chosen = chosenBox() == area && ! (dragging && dragId == e.id);
        drawCard (g, area, chosen, over);
        auto r = area.reduced (14, 0).withTrimmedLeft (chosen ? 2 : 0);
        const auto broken = e.error.isNotEmpty();
        const auto colour = broken ? pt::warn : ! e.on ? pt::text3 : chosen ? pt::text1 : pt::text2;
        pt::drawIcon (g, pt::iconForEffect (e.description), r.removeFromLeft (22).toFloat().withSizeKeepingCentre (compact ? 18.0f : 20.0f, compact ? 18.0f : 20.0f),
                      broken ? pt::warn : e.on ? pt::text1 : pt::textOff, 1.5f);
        r.removeFromLeft (11);

        const auto tag = broken ? String ("Failed") : e.loading ? String::fromUTF8 ("\xe2\x80\xa6") : ! e.on ? String ("Off") : String();

        if (tag.isNotEmpty())
        {
            auto t = r.removeFromRight (pt::width (pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.16f), tag.toUpperCase()) + 4);
            drawSmallLabel (g, tag, t, broken ? pt::warn : pt::text3, Justification::centredRight);
            r.removeFromRight (6);
        }

        g.setColour (colour);
        g.setFont (pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.12f));
        g.drawFittedText (stage.effectWords (e).toUpperCase(), r, Justification::centredLeft, 1, 0.75f);
        ignoreUnused (m);
    }

    String getTooltip() override
    {
        auto* m = instrument();
        auto* p = stage.player();

        if (m == nullptr || p == nullptr)
            return {};

        auto& engine = stage.engine;
        const auto what = needs::instrumentWords (engine, *m);
        int which = 0;

        switch (partAt (getMouseXYRelative(), &which))
        {
            case Part::input:
                return stage.midiPlayed (*m) ? "Input: the MIDI device the " + what + (needs::isMany (engine, *m) ? " are" : " is") + " played from. Click to choose it."
                                             : (m->inputChannel >= 0 ? engine.inputName (m->inputChannel) : String ("No input")) + ": the socket on the interface the " + what + " plugs into. Click to choose it and set the gain.";
            case Part::amp:
                if (! m->plugin)
                    return needs::isDirect (*m) ? "DI: the " + what + " as it comes in, no amp. Click to switch to AMP."
                                                : "No plugin: " + needs::possessive (engine, *m) + " make no sound until one is chosen. Click to choose.";
                return m->plugin->name + ": the " + what + "'s sound. Click for its window.";
            case Part::effect:
                if (auto* e = m->effect (which))
                {
                    if (e->error.isNotEmpty())
                        return effectNameOf (*e) + " did not load: the sound passes it by. Click to try again or remove it.";

                    return effectNameOf (*e) + (e->on ? String() : String (", off: kept, and the sound passes it by")) + ". Click for its window."
                         + (stage.effectsLocked() ? String (" (Not moved while recording.)") : String (" Drag to move it; right-click for more."));
                }
                break;
            case Part::add:
                return stage.effectsLocked() ? String ("Add an effect: not while recording.")
                                             : "Add an effect (reverb, delay, compressor...) after the " + String (m->plugin ? "amp" : "input") + ", up to " + String (Member::mostEffects) + ".";
            case Part::mute:
                return m->muted ? "Muted for everyone: nobody hears the " + what + ". Click to unmute. (M)"
                                : "Mute for everyone: nobody hears the " + what + ", in the room or in any headphones. (M)";
            case Part::speakers:
                return "Speakers output: the " + what + " in the Main mix, " + ChannelStrip::decibels (m->gainDb) + ". The speakers and every level are set on the Main mix tab. Click to go there.";
            case Part::output:
            {
                const auto [problem, colour] = outputProblem (*p);
                ignoreUnused (colour);
                return p->name + "'s output: their headphones" + (p->mixOutput >= 0 ? ", on outputs " + stage.outputPair (*p) : String()) + ", at " + ChannelStrip::decibels (p->mixLevelDb) + "."
                     + (problem == "Off" ? " Off: " + p->name + " hears nothing."
                        : problem == "Main mix" ? " " + p->name + " hears the Main mix with everyone: this audio device has one pair of outputs."
                        : problem == "Not connected" ? " Not connected: those outputs are not on the audio device in use." : String())
                     + " Click: choose the sockets, and their mix.";
            }
            case Part::none:  break;
        }

        return {};
    }

    static String effectNameOf (const Member::Effect& e)   { return e.description.name; }

    void mouseMove (const MouseEvent&) override   { setTip ({}, getTooltip()); }

    void mouseDown (const MouseEvent& e) override
    {
        dragId = 0;
        dragging = false;
        int which = 0;

        if (! e.mods.isPopupMenu() && partAt (e.getPosition(), &which) == Part::effect)
            dragId = which;
    }

    /** Where in the list of effects a drop at this height puts it (0 first). */
    int placeAt (int y) const
    {
        int to = 0;

        for (const auto& f : fx)
            if (f.id != dragId && y > f.area.getCentreY())
                ++to;

        return to;
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (dragId == 0 || fx.size() < 2 || stage.effectsLocked())
            return;

        if (! dragging && e.getDistanceFromDragStart() < 5)
            return;

        dragging = true;
        dragY = e.getPosition().y;
        dragTo = 0;   // (the line goes before the row at this index of all of them, the one dragged among them)

        for (const auto& f : fx)
            if (dragY > f.area.getCentreY())
                ++dragTo;
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        auto* m = instrument();

        if (m == nullptr)
            return;

        if (dragging)
        {
            const auto id = dragId;
            const auto to = placeAt (e.getPosition().y);
            dragging = false;
            dragId = 0;
            repaint();

            if (m->effectIndex (id) != to)
                stage.moveEffectTo (id, to);

            return;
        }

        int which = 0;
        const auto part = partAt (e.getPosition(), &which);

        if (e.mods.isPopupMenu())
        {
            if (part == Part::effect)
                stage.showEffectMenu (which, this);

            return;
        }

        if (e.mouseWasDraggedSinceMouseDown())
            return;

        switch (part)
        {
            case Part::input:     stage.showPage (Page::input); break;
            case Part::amp:       stage.showPage (Page::plugins); break;
            case Part::effect:    stage.showEffect (which); break;
            case Part::add:       if (! stage.effectsLocked()) stage.showEffectChooser(); else stage.say ("Add an effect after the take: not while recording."); break;
            case Part::mute:      stage.toggleMute (m->id); break;
            case Part::speakers:  stage.showTab (mainTab); break;
            case Part::output:    stage.showPage (Page::output); break;
            case Part::none:      break;
        }
    }

    StageTabs& stage;
};

//==============================================================================
/** THE INPUT PANEL (Design/10 Revision F, chainleft-mike-input.png): the interface's input sockets in a strip, each
    labelled by the instrument on it (a click plugs this instrument into that one), the chooser for the rest (stereo
    pairs, a second device), a wide meter with AIM and the CLIP light, and a drawing of the interface's input (its
    socket, INST, GAIN). A MIDI instrument: the device chooser, its sound after the plugin, and the MIDI monitor. Help is
    in hover tips. */
class StageTabs::InputPage final : public pt::Tipped
{
public:
    explicit InputPage (StageTabs& s)  : stage (s)
    {
        setRepaintsOnMouseActivity (true);
        field.onClick = [this] { if (auto* m = stage.instrument()) stage.showInputMenu (m->id, field); };
        monitor.text = "MIDI monitor...";
        monitor.onClick = [this] { if (stage.onMidiMonitor != nullptr) stage.onMidiMonitor (&monitor); };
        ui::setHelp (monitor, "MIDI monitor", "Every note as it arrives from the MIDI device.");
        addAndMakeVisible (field);
        addChildComponent (monitor);
    }

    pt::MenuField field;
    pt::Button monitor;
    Rectangle<int> meterArea, aimArea, clipArea, card, socketArea, instArea, gainArea, strip;
    Range<int> joined;   // (where the chosen block of the chain joins this window)

    /** One of the interface's input sockets in the strip, and who is plugged into it. */
    struct InSocket { int channel = 0; Rectangle<int> socket, plate; String who; Colour colour; bool free = true, mine = false, dim = false;
                      float level = 0.0f; double litAt = 0.0; bool lit = false; };   // (U1: the socket's own level light)
    std::vector<InSocket> inSockets;
    bool onInterface = true;          // (the device in use is an audio interface: the front-panel drawing is shown)
    double interfaceAskedAt = 0.0;
    int socketsLeftOut = 0;   // (more inputs than fit: those are in the chooser)

    /** Who is on an input: the instruments' names (a standby one dim), the first one's colour. */
    void whoOn (InSocket& s) const
    {
        auto* mine = stage.instrument();
        StringArray names;
        auto live = false;

        for (auto* m : stage.engine.members)
            if (! stage.midiPlayed (*m) && (m->inputChannel == s.channel || (m->takesPair() && m->inputRight == s.channel && m->inputChannel >= 0)))
            {
                names.add (stage.engine.instrumentName (*m));
                live = live || ! m->standby;

                if (s.colour.isTransparent())
                    s.colour = stage.colourOf (*m);

                if (m == mine)
                    s.mine = true;
            }

        s.free = names.isEmpty();
        s.dim = ! s.free && ! live;
        s.who = s.free ? String ("Free") : names.joinIntoString (" + ");
    }
    ui::PeakHold hold;
    float level = 0.0f, held = 0.0f, loudest = -100.0f;
    bool clipped = false;
    int shownFor = 0;

    static float position (float gain)   { return jlimit (0.0f, 1.0f, 1.0f + Decibels::gainToDecibels (gain, -100.0f) / 40.0f); }   // (-40 to 0 dB, as the mock-up's scale)
    static float positionOfDb (float db) { return jlimit (0.0f, 1.0f, 1.0f + db / 40.0f); }

    bool midi() const          { auto* m = stage.instrument(); return m != nullptr && stage.midiPlayed (*m); }
    bool trueInput() const     { return stage.instrument() != nullptr && ! midi(); }
    bool hasInput() const      { auto* m = stage.instrument(); return trueInput() && m->inputChannel >= 0; }

    String gainName() const
    {
        auto* m = stage.instrument();
        const auto numbered = [] (int channel) { return channel >= 0 && channel < Engine::secondInputBase; };

        if (m == nullptr || ! numbered (m->inputChannel))
            return "the gain";

        return "Gain " + String (m->inputChannel + 1);
    }

    void clearClip()
    {
        if (auto* m = stage.instrument())
            m->inputClipped = false;

        clipped = false;
        repaint();
    }

    void fill()
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        if (shownFor != m->id)
        {
            shownFor = m->id;
            clipped = false;
            loudest = -100.0f;
        }

        const auto isMidi = midi();
        field.text = isMidi ? (m->midiInput.isEmpty() ? String ("No MIDI device") : m->midiInput == Member::everyMidiDevice ? String ("All MIDI devices") : m->midiInput)
                   : m->inputChannel < 0 ? String ("No input")
                   : "In " + inputNumber (stage.engine, *m);
        field.icon = isMidi ? pt::Icon::midi : pt::Icon::socket;
        field.textColour = field.text.startsWith ("No ") ? pt::warn : pt::text1;
        field.setTip (isMidi ? "Played from" : "Comes in on", isMidi ? "The MIDI device the " + needs::instrumentWords (stage.engine, *m) + " is played from. Click to choose."
                                                                     : "The socket on the audio interface the " + needs::instrumentWords (stage.engine, *m) + " is plugged into. Click to choose.");
        monitor.setVisible (isMidi || m->type == InstrumentType::drums);
        resized();
        repaint();
    }

    void tick()
    {
        auto* m = stage.instrument();

        if (m == nullptr || ! isVisible())
            return;

        const auto input = trueInput();

        // the Mac's own microphone has no INST or GAIN to draw: the front-panel drawing only on an audio interface
        // (asked once a second: the device list asks the system)
        if (const auto t = Time::getMillisecondCounterHiRes(); t - interfaceAskedAt > 1000.0)
        {
            interfaceAskedAt = t;
            const auto nowInterface = stage.engine.currentDeviceIsInterface() || ! stage.engine.deviceIsRunning();

            if (nowInterface != onInterface)
            {
                onInterface = nowInterface;
                resized();
                repaint();
            }
        }

        // U1 (Design/11-first-run.md 4.3a): a level light on every socket, so "play: the socket that lights up is yours"
        // works before one is chosen. Asking Studio::inputLevel meters every input; they go off two seconds after the last
        // asking (docs/realtime-rules.md 3.12), so only while this window is on screen.
        if (input && ! inSockets.empty())
        {
            auto& studio = stage.engine.studio();
            const auto t = Time::getMillisecondCounterHiRes();
            auto changed = false;

            for (auto& sk : inSockets)
            {
                sk.level = studio.inputLevel (sk.channel);

                if (sk.level > firstrun::soundFloor)
                    sk.litAt = t;

                const auto lit = sk.litAt > 0.0 && t - sk.litAt < 300.0;   // (held a moment: a pick's attack is short)

                if (lit != sk.lit)
                    sk.lit = lit, changed = true;
            }

            if (changed)
                repaint (strip);
        }

        const auto now = m->standby ? 0.0f : input ? m->inputLevel : m->sendLevel;
        const auto at = position (now);
        const auto peak = hold.update (at);
        loudest = jmax (loudest - 0.15f, Decibels::gainToDecibels (now, -100.0f));

        if (const auto lit = input ? m->inputClipped : clipped || now >= 0.999f; lit != clipped)
        {
            clipped = lit;
            repaint();
        }

        if (std::abs (at - level) > 0.002f || ! approximatelyEqual (peak, held))
        {
            level = at;
            held = peak;
            repaint (meterArea.expanded (2, 2));
        }
    }

    void resized() override
    {
        // top to bottom (the tall window at the right of the chain): the chooser, the sockets, the meter, the drawing
        std::map<int, double> litAt;   // (the lights' last sound, kept across a new layout)

        for (auto& sk : inSockets)
            litAt[sk.channel] = sk.litAt;

        inSockets.clear();
        socketsLeftOut = 0;
        auto r = getLocalBounds().reduced (32, 22);
        const auto isMidi = midi();
        const auto tight = getHeight() < 560;
        const auto stripH = isMidi ? 0 : tight ? 100 : 120;
        const auto meterH = 110;
        const auto fieldH = 40;
        // (the front-panel drawing goes when it would not fit: a short window with the setup strip open, 1240 x 660)
        const auto cardH = isMidi || ! onInterface ? 0 : r.getHeight() < fieldH + stripH + meterH + (tight ? 140 : 160) + 3 * 14 ? 0 : tight ? 140 : 160;
        const auto parts = isMidi || cardH == 0 ? 3 : 4;
        const auto spare = r.getHeight() - fieldH - stripH - meterH - cardH;
        const auto gap = jlimit (14, 80, spare / parts);
        r = r.withSizeKeepingCentre (r.getWidth(), jmin (r.getHeight(), fieldH + stripH + meterH + cardH + gap * (parts - 1) + 8));

        auto top = r.removeFromTop (fieldH);
        const auto fieldW = jmin (240, top.getWidth() / 3);
        field.setBounds (top.removeFromLeft (fieldW));

        if (isMidi)
        {
            top.removeFromLeft (16);
            monitor.setBounds (top.removeFromLeft (jmax (150, monitor.idealWidth())).withSizeKeepingCentre (jmax (150, monitor.idealWidth()), pt::controlHeight));
        }

        r.removeFromTop (gap);
        strip = {};

        if (! isMidi)
        {
            // the interface's input sockets: as many as fit, the rest through the chooser
            const auto names = stage.engine.inputChannelNames();
            const auto most = jmin (r.getWidth() - 24, 1060);
            const auto columnW = jlimit (74, 128, names.size() > 0 ? most / names.size() : 128);
            const auto shown = jmin (names.size(), most / columnW);
            socketsLeftOut = names.size() - shown;
            strip = r.removeFromTop (stripH).withSizeKeepingCentre (shown * columnW + 24, stripH);

            if (shown == 0)
                strip = {};
            auto row = strip.reduced (12, 12);
            const auto socketSize = tight ? 26 : 32;

            for (int i = 0; i < shown; ++i)
            {
                auto column = row.removeFromLeft (columnW).reduced (6, 0);
                InSocket s;
                s.channel = i;
                s.plate = column.removeFromBottom (tight ? 26 : 32);
                column.removeFromBottom (8);
                s.socket = column.withTrimmedTop (16).withSizeKeepingCentre (socketSize, socketSize).withY (column.getBottom() - socketSize);
                whoOn (s);
                s.litAt = litAt.count (i) ? litAt[i] : 0.0;
                inSockets.push_back (s);
            }

            r.removeFromTop (gap);
        }

        // the meter: AIM over it, the scale under it, the clip light at its right
        auto meterBlock = r.removeFromTop (meterH);
        meterBlock = meterBlock.withSizeKeepingCentre (jmin (meterBlock.getWidth(), 1000), meterH);
        clipArea = meterBlock.removeFromRight (64).withSizeKeepingCentre (56, 56).translated (0, 4);
        meterBlock.removeFromRight (20);
        meterArea = meterBlock.withTrimmedTop (40).withHeight (44);
        aimArea = Rectangle<int> (meterArea.getX() + roundToInt (meterArea.getWidth() * positionOfDb (-18.0f)), meterArea.getY() - 36,
                                  roundToInt (meterArea.getWidth() * (positionOfDb (-6.0f) - positionOfDb (-18.0f))), 30);
        r.removeFromTop (gap);

        card = isMidi ? Rectangle<int>() : r.removeFromTop (cardH).withSizeKeepingCentre (jmin (r.getWidth(), 380), cardH);

        if (! card.isEmpty())
        {
            auto c = card.reduced (24, 18);
            const auto third = c.getWidth() / 3;
            socketArea = c.removeFromLeft (third);
            instArea = c.removeFromLeft (third);
            gainArea = c;
        }
    }

    /** A click on a socket of the strip: this instrument comes in there. */
    bool chooseSocket (int channel)
    {
        auto* m = stage.instrument();

        if (m == nullptr || midi() || ! isPositiveAndBelow (channel, stage.engine.inputChannelNames().size()))
            return false;

        if (m->inputChannel != channel || m->inputRight >= 0)
            stage.engine.setInput (*m, channel);

        stage.refresh();
        fill();
        return true;
    }

    void paint (Graphics& g) override
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        drawWindowFrame (g, getLocalBounds(), joined);
        const auto isMidi = midi();

        // the sockets: each labelled by what is plugged in; this instrument's outlined, with a tick
        if (! strip.isEmpty())
        {
            pt::drawPanel (g, strip, pt::bg2);
            const auto mouse = getMouseXYRelative();

            for (const auto& s : inSockets)
            {
                const auto over = isMouseOver() && (s.socket.expanded (4).contains (mouse) || s.plate.contains (mouse)) && ! s.mine;
                g.setColour (pt::text3);
                g.setFont (pt::numbers (12.0f, ui::Weight::medium));
                g.drawText (String (s.channel + 1), s.socket.withY (s.socket.getY() - 20).withHeight (16).expanded (10, 0), Justification::centred, false);
                const auto c = s.socket.toFloat();
                g.setColour (pt::bg0);
                g.fillEllipse (c);
                g.setColour (s.mine || s.lit ? pt::text1 : over ? pt::text2 : pt::line2.brighter (0.2f));
                g.drawEllipse (c.reduced (1.0f), s.mine ? 2.5f : 2.0f);
                g.setColour (pt::line2.brighter (0.3f));
                g.drawEllipse (c.withSizeKeepingCentre (c.getWidth() * 0.3f, c.getWidth() * 0.3f), 1.5f);

                // its level light (U1): green while sound comes in on it, between the socket and its plate
                {
                    const auto light = Rectangle<float> (22.0f, 4.0f).withCentre ({ c.getCentreX(), (float) (s.socket.getBottom() + s.plate.getY()) * 0.5f });

                    if (s.lit)
                    {
                        g.setColour (pt::ok.withAlpha (0.35f));
                        g.fillRoundedRectangle (light.expanded (3.0f, 2.0f), 3.0f);
                    }

                    g.setColour (s.lit ? pt::ok : pt::bg5);
                    g.fillRoundedRectangle (light, 2.0f);
                }

                const auto box = s.plate.toFloat();
                g.setColour (over ? pt::bg5 : s.mine ? pt::bg4 : pt::bg3);
                g.fillRoundedRectangle (box, 5.0f);

                if (s.free)
                {
                    Path outline;
                    outline.addRoundedRectangle (box.reduced (0.75f), 5.0f);
                    const float dashes[] { 4.0f, 3.0f };
                    PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
                    g.setColour (pt::line2.brighter (0.2f));
                    g.fillPath (outline);
                }
                else
                {
                    g.setColour (s.mine ? pt::text1 : pt::line2);
                    g.drawRoundedRectangle (box.reduced (0.75f), 5.0f, s.mine ? 2.0f : 1.0f);
                    g.setColour (s.colour.withMultipliedAlpha (s.dim ? 0.5f : 1.0f));
                    g.fillRect (box.reduced (5.0f, 0.0f).withHeight (2.0f).translated (0.0f, s.mine ? 1.0f : 0.5f));
                }

                g.setColour (s.free || s.dim ? pt::text3 : pt::text1);
                g.setFont (pt::font (s.who.length() > 12 ? 9.5f : 11.0f, ui::Weight::bold).withExtraKerningFactor (0.10f));
                g.drawFittedText (s.who.toUpperCase(), s.plate.reduced (6, 0), Justification::centred, 1, 0.6f);

                if (s.mine)
                {
                    const auto badge = Rectangle<float> (18.0f, 18.0f).withCentre ({ box.getRight() - 1.0f, box.getY() + 1.0f });
                    g.setColour (pt::bg2);
                    g.fillEllipse (badge);
                    g.setColour (pt::ok);
                    g.drawEllipse (badge.reduced (1.0f), 1.5f);
                    pt::drawIcon (g, pt::Icon::check, badge.reduced (4.0f), pt::ok, 2.0f);
                }
            }

            if (socketsLeftOut > 0)
                drawSmallLabel (g, "+" + String (socketsLeftOut) + " more in the list", strip.withY (strip.getBottom() + 4).withHeight (16), pt::text3, Justification::centredRight);
        }

        // the meter: -40 to 0 dB; white, amber in the top 6 dB, red at the top
        const auto bar = meterArea.toFloat();
        g.setColour (pt::meterWell);
        g.fillRoundedRectangle (bar, 3.0f);
        const auto zone = [&] (float fromDb, float toDb, Colour c)
        {
            const auto a = positionOfDb (fromDb), b = jmin (positionOfDb (toDb), level);

            if (b > a)
            {
                g.setColour (c);
                g.fillRect (bar.withLeft (bar.getX() + bar.getWidth() * a).withRight (bar.getX() + bar.getWidth() * b));
            }
        };
        zone (-40.0f, -6.0f, Colour (0xffe9e9e9));
        zone (-6.0f, -1.0f, pt::meterHot);
        zone (-1.0f, 0.0f, pt::meterClip);

        if (held > 0.005f)
        {
            g.setColour (pt::meterPeak);
            g.fillRect (bar.getX() + bar.getWidth() * held - 1.0f, bar.getY(), 2.0f, bar.getHeight());
        }

        g.setFont (pt::numbers (12.0f));

        for (const auto db : { -40, -30, -20, -12, -6, 0 })
        {
            const auto x = bar.getX() + bar.getWidth() * positionOfDb ((float) db);
            g.setColour (pt::text3);
            g.drawText (String (db), Rectangle<float> (x - 20.0f, bar.getBottom() + 12.0f, 40.0f, 16.0f), Justification::centred, false);
        }

        if (hasInput())   // AIM: where the loudest notes should land (-18 to -6 dB)
        {
            const auto a = aimArea.toFloat();
            g.setColour (pt::text1);
            g.fillRect (a.getX(), a.getBottom() - 2.0f, a.getWidth(), 2.0f);
            g.fillRect (a.getX(), a.getY() + 8.0f, 2.0f, a.getHeight() - 8.0f);
            g.fillRect (a.getRight() - 2.0f, a.getY() + 8.0f, 2.0f, a.getHeight() - 8.0f);
            drawSmallLabel (g, "Aim", aimArea.withTrimmedBottom (4).withTrimmedTop (4), pt::text1, Justification::centred);
        }

        // CLIP: lit after a sound too loud for the interface; a click puts it out
        {
            const auto c = clipArea.toFloat();

            if (clipped)
            {
                g.setColour (pt::meterClip.withAlpha (0.25f));
                g.fillEllipse (c.expanded (6.0f));
            }

            g.setColour (clipped ? pt::meterClip : pt::rec.withAlpha (0.16f));
            g.fillEllipse (c);
            pt::drawLabel (g, "Clip", clipArea, clipped ? pt::text1 : pt::rec.withAlpha (0.55f), Justification::centred, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f));
        }

        // the interface's input: its socket, INST and GAIN (a drawing: what to do on the front of the interface)
        if (! card.isEmpty())
        {
            pt::drawPanel (g, card, pt::bg4);
            g.setColour (pt::line2);
            g.drawRoundedRectangle (card.toFloat().reduced (0.5f), pt::cornerCard, 1.0f);
            const auto labelRow = [] (Rectangle<int> a) { return a.removeFromBottom (18); };
            const auto instrument = m->type == InstrumentType::guitar || m->type == InstrumentType::bass;

            auto s = socketArea;
            const auto number = inputNumber (stage.engine, *m);
            drawSmallLabel (g, number.isEmpty() ? String::fromUTF8 ("\xe2\x80\x93") : number, labelRow (s), pt::text1, Justification::centred);
            const auto ring = s.withTrimmedBottom (24).toFloat().withSizeKeepingCentre (64.0f, 64.0f);
            g.setColour (pt::bg0);
            g.fillEllipse (ring);
            g.setColour (pt::line2.brighter (0.2f));
            g.drawEllipse (ring.reduced (1.0f), 3.0f);
            g.drawEllipse (ring.withSizeKeepingCentre (14.0f, 14.0f), 2.0f);

            auto i = instArea;
            drawSmallLabel (g, "Inst", labelRow (i), pt::text1, Justification::centred);
            const auto key = i.withTrimmedBottom (24).toFloat().withSizeKeepingCentre (54.0f, 32.0f);
            g.setColour (instrument ? pt::text1 : pt::bg5);
            g.fillRoundedRectangle (key, 4.0f);
            drawDot (g, key.getCentre(), instrument ? pt::ok : pt::textOff, 8.0f);

            auto gn = gainArea;
            drawSmallLabel (g, "Gain", labelRow (gn), pt::text1, Justification::centred);
            const auto knob = gn.withTrimmedBottom (24).toFloat().withSizeKeepingCentre (70.0f, 70.0f);
            pt::drawKnob (g, knob, 0.62f, 0.0f, true);

            if (clipped)   // turn it back a little
                pt::drawIcon (g, pt::Icon::turnBack, Rectangle<float> (26.0f, 26.0f).withCentre ({ knob.getRight() + 2.0f, knob.getY() + 2.0f }), pt::meterClip, 1.8f);
        }

        if (isMidi && ! m->plugin)
        {
            g.setColour (pt::warn);
            g.setFont (pt::body());
            g.drawText ("No sound until a plugin is chosen", meterArea.translated (0, 54), Justification::centredLeft, true);
        }
    }

    String getTooltip() override
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return {};

        const auto at = getMouseXYRelative();
        const auto what = needs::instrumentWords (stage.engine, *m);
        const auto in = m->inputChannel >= 0 ? stage.engine.inputName (m->inputChannel) : String ("the input");

        if (meterArea.expanded (0, 30).contains (at) || aimArea.contains (at))
            return midi() ? "The " + what + "'s sound after its plugin: no input to meter, it is played over MIDI."
                          : "What comes in on " + in + ", before the plugin. Play your loudest: the loudest notes should land in AIM.";

        for (const auto& sk : inSockets)
            if (sk.socket.expanded (4).contains (at) || sk.plate.contains (at))
                return sk.mine ? "Input " + String (sk.channel + 1) + ": the " + what + " comes in here."
                     : sk.free && sk.lit ? "Input " + String (sk.channel + 1) + ": sound is coming in. Click to choose it for the " + what + "."
                     : sk.free ? "Input " + String (sk.channel + 1) + ": free. Click: the " + what + " comes in here."
                               : "Input " + String (sk.channel + 1) + ": " + sk.who + (sk.dim ? " (on standby)" : String()) + ". Click: the " + what + " comes in here too, and both hear the same socket.";

        if (field.getBounds().contains (at))
            return {};

        if (clipArea.contains (at))
            return "Clip: lit when the sound coming in was too loud for the interface and distorted. Turn " + gainName() + " back a little, then click to clear it.";

        if (socketArea.contains (at))
            return in + " on the front of the interface: plug the " + what + " in here.";

        if (instArea.contains (at) && stage.engine.currentDeviceIsInterface())   // (the Mac's own microphone has no INST button)
            return m->type == InstrumentType::guitar || m->type == InstrumentType::bass
                 ? "INST: press it on the interface for a guitar or bass plugged straight in (if " + in + " has one)."
                 : "INST: leave it off for a microphone or a line source.";

        if (gainArea.contains (at))
            return gainName().substring (0, 1).toUpperCase() + gainName().substring (1) + ", on the interface: turn it while playing your loudest, until the loudest notes land in AIM."
                 + (clipped ? " Clip is lit: turn it back a little." : String());

        return {};
    }

    void mouseMove (const MouseEvent&) override   { setTip ({}, getTooltip()); }

    void mouseDown (const MouseEvent& e) override
    {
        if (clipArea.contains (e.getPosition()))
            clearClip();
    }

    void mouseUp (const MouseEvent& e) override
    {
        for (const auto& sk : inSockets)
            if ((sk.socket.expanded (4).contains (e.getPosition()) || sk.plate.contains (e.getPosition())) && ! sk.mine)
                return (void) chooseSocket (sk.channel);
    }

    StageTabs& stage;
};

//==============================================================================
/** THE AMP PANEL (Design/10 Revision E1, simple-mike-amp.png): AMP | DI (a guitar or bass), the plugin's name, Change,
    presets ← name →, Open full size; under them the plugin's own window (PlayerScreen, which never leaves this panel).
    DI: no plugin; the amp's settings are kept and AMP brings them back. A MIDI instrument with no plugin: the list to
    choose one (the PlayerScreen's own list). */
class StageTabs::PluginsPage final : public pt::Tipped
{
public:
    explicit PluginsPage (StageTabs& s, PlayerScreen& screen)  : stage (s), plugin (screen)
    {
        setRepaintsOnMouseActivity (true);
        addAndMakeVisible (plugin);   // (its one parent: it is shown and hidden with this panel, never moved)

        change.text = "Change...";
        change.outlined = false;
        change.onClick = [this] { plugin.showPluginList(); stage.refresh(); };
        open.icon = pt::Icon::expand;
        open.outlined = false;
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

        ui::setHelp (open, "Open full size", "The plugin in a window of its own, as large as it likes. (Cmd Return)");
        ui::setHelp (preset, "Preset", "The plugin's presets, as the phones list them.");
        ui::setHelp (previous, "Previous preset", "The preset before this one.");
        ui::setHelp (next, "Next preset", "The preset after this one.");
        ui::setHelp (save, "Save", "Saves the amp as it is now into this preset.");
        ui::setHelp (saveAs, "Save as", "Saves the amp as it is now as a new preset.");

        for (auto* c : std::initializer_list<Component*> { &change, &open, &previous, &next, &preset, &save, &saveAs, &back })
            addChildComponent (c);
    }

    PlayerScreen& plugin;
    Range<int> joined;   // (where the chosen block of the chain joins this window)
    pt::Button change, open, previous, next, save, saveAs, back;
    pt::MenuField preset;
    Rectangle<int> bar, well, ampButton, diButton, nameArea, separator;
    String headName;
    bool showSwitch = false, di = false;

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

        const auto hasPlugin = m->plugin.has_value();
        const auto list = plugin.listShown();
        const auto taking = stage.recording();
        showSwitch = stage.canDI (*m);
        di = showSwitch && ! hasPlugin && ! list;
        plugin.setVisible (! di);
        change.setVisible (hasPlugin && ! list);
        change.setEnabled (! taking);
        change.setTip ("Change...", taking ? words::notWhileRecording : String ("The list of plugins for this instrument. Its settings are kept if you come back to it."));
        open.setVisible (hasPlugin && ! list && m->processor() != nullptr);
        open.setTip (plugin.state() == PlayerScreen::State::ownWindow ? "Show it here" : "Open full size",
                     plugin.state() == PlayerScreen::State::ownWindow ? String ("The plugin is in its own window: show it here again. (Cmd Return)")
                                                                      : String ("The plugin in a window of its own, as large as it likes. (Cmd Return)"));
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
        headName = list ? "Choose a plugin for " + needs::possessive (stage.engine, *m) : di ? String ("Plain " + needs::instrumentWords (stage.engine, *m)) : needs::soundName (*m);
        resized();
        repaint();
    }

    void resized() override
    {
        // the thin bar, then the plugin's own window, as large as the window at the right of the chain allows (Revision F)
        auto r = getLocalBounds();
        bar = r.removeFromTop (58).reduced (18, 0);
        r.removeFromTop (8);
        well = r.reduced (14, 0).withTrimmedBottom (14);
        auto row = bar.withSizeKeepingCentre (bar.getWidth(), 44);

        if (showSwitch)
        {
            auto sw = row.removeFromLeft (170);
            ampButton = sw.removeFromLeft (85).reduced (4);
            diButton = sw.reduced (4);
            row.removeFromLeft (16);
            separator = row.removeFromLeft (1).withSizeKeepingCentre (1, 32);
            row.removeFromLeft (24);
        }
        else
        {
            ampButton = diButton = separator = {};
        }

        open.setBounds (row.removeFromRight (40).withSizeKeepingCentre (40, 40));
        row.removeFromRight (16);

        if (preset.isVisible())
        {
            if (save.isVisible())
            {
                saveAs.setBounds (row.removeFromRight (78).withSizeKeepingCentre (78, pt::controlHeight));
                save.setBounds (row.removeFromRight (56).withSizeKeepingCentre (56, pt::controlHeight));
                row.removeFromRight (8);
            }

            next.setBounds (row.removeFromRight (36).withSizeKeepingCentre (36, 40));
            auto field = row.removeFromRight (jmin (260, row.getWidth() / 3));
            preset.setBounds (field.withSizeKeepingCentre (field.getWidth(), 40));
            previous.setBounds (row.removeFromRight (36).withSizeKeepingCentre (36, 40));
            row.removeFromRight (16);
        }

        const auto nameWidth = jmin (row.getWidth() - change.idealWidth() - 8, pt::width (pt::font (17.0f, ui::Weight::medium), headName) + 8);   // (Change... whole, the name cut first)
        nameArea = row.removeFromLeft (jmax (0, nameWidth));
        row.removeFromLeft (8);
        change.setBounds (row.removeFromLeft (jmin (row.getWidth(), change.idealWidth())).withSizeKeepingCentre (jmin (row.getWidth(), change.idealWidth()), pt::controlHeight));
        back.setBounds (well.getX(), well.getY(), jmin (well.getWidth(), back.idealWidth() + 20), 0);
        plugin.setHome (well);
        plugin.setBounds (well);
    }

    void paint (Graphics& g) override
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        drawWindowFrame (g, getLocalBounds(), joined);
        g.setColour (pt::line);
        g.fillRect (getLocalBounds().reduced (1, 0).withY (bar.getBottom()).withHeight (1));
        const auto mouse = getMouseXYRelative();

        if (showSwitch)   // AMP | DI
        {
            const auto sw = ampButton.getUnion (diButton).expanded (4).toFloat();
            g.setColour (pt::bg1);
            g.fillRoundedRectangle (sw, pt::cornerControl + 2.0f);
            const auto taking = stage.recording();

            for (const auto& [area, name, icon, lit] : { std::tuple (ampButton, "Amp", pt::Icon::amp, ! di), std::tuple (diButton, "DI", pt::Icon::diBox, di) })
            {
                const auto over = isMouseOver() && area.contains (mouse) && ! lit;

                if (lit || over)
                {
                    g.setColour (lit ? pt::bg5 : pt::bg4);
                    g.fillRoundedRectangle (area.toFloat(), pt::cornerControl);
                }

                if (lit)
                {
                    g.setColour (pt::text1);
                    g.drawRoundedRectangle (area.toFloat().reduced (0.75f), pt::cornerControl, 1.5f);
                }

                const auto colour = taking && ! lit ? pt::textOff : lit ? pt::text1 : pt::text3;
                const auto font = pt::font (12.5f, ui::Weight::bold).withExtraKerningFactor (0.10f);
                auto in = area.withSizeKeepingCentre (jmin (area.getWidth(), 18 + 8 + 6 + pt::width (font, String (name).toUpperCase())), area.getHeight());
                pt::drawIcon (g, icon, in.removeFromLeft (18).toFloat().withSizeKeepingCentre (17.0f, 17.0f), colour, 1.5f);
                in.removeFromLeft (8);
                pt::drawLabel (g, name, in, colour, Justification::centredLeft, font);
            }

            g.setColour (pt::line2);
            g.fillRect (separator);
        }

        g.setColour (pt::text1);
        g.setFont (pt::font (17.0f, ui::Weight::medium));
        g.drawText (headName, nameArea, Justification::centredLeft, true);

        if (di)   // DI: no plugin; what AMP brings back
        {
            g.setColour (pt::bg2);
            g.fillRoundedRectangle (well.toFloat(), pt::cornerControl);
            auto c = well.withSizeKeepingCentre (jmin (well.getWidth(), 520), 140);
            pt::drawIcon (g, pt::Icon::diBox, c.removeFromTop (48).toFloat().withSizeKeepingCentre (48.0f, 48.0f), pt::text2, 1.5f);
            c.removeFromTop (10);
            pt::drawLabel (g, "DI", c.removeFromTop (30), pt::text1, Justification::centred, pt::font (24.0f, ui::Weight::bold).withExtraKerningFactor (0.10f));
            g.setColour (pt::text3);
            g.setFont (pt::body());
            const auto kept = ! m->kept.empty() ? m->kept.front().plugin.name : String();
            g.drawText (kept.isNotEmpty() ? "AMP brings back " + kept + ", as it was." : String ("AMP: choose an amp."), c.removeFromTop (24), Justification::centred, true);
        }
    }

    String getTooltip() override
    {
        const auto at = getMouseXYRelative();
        auto* m = stage.instrument();

        if (m == nullptr || ! showSwitch)
            return getProperties()[ui::helpTextId].toString();

        const auto taking = stage.recording();
        const auto what = needs::instrumentWords (stage.engine, *m);

        if (ampButton.contains (at))
            return taking ? words::notWhileRecording : "AMP: the " + what + " through an amp plugin." + (! m->plugin && ! m->kept.empty() ? " Brings back " + m->kept.front().plugin.name + ", as it was." : String());

        if (diButton.contains (at))
            return taking ? words::notWhileRecording : "DI: the " + what + " as it comes in, no amp. The amp's settings are kept for AMP.";

        return {};
    }

    void mouseMove (const MouseEvent&) override   { setTip ({}, getTooltip()); }

    void mouseUp (const MouseEvent& e) override
    {
        auto* m = stage.instrument();

        if (m == nullptr || ! showSwitch)
            return;

        if (ampButton.contains (e.getPosition()) && di)          stage.setDI (m->id, false);
        else if (diButton.contains (e.getPosition()) && ! di)    stage.setDI (m->id, true);
    }

    StageTabs& stage;
};

//==============================================================================
/** AN EFFECT'S WINDOW (Design/10 Revision F, chainleft-sam-di.png): a thin bar (its icon and name, Change..., On, Remove,
    Open full size) over the effect plugin's own window, in a place of its own (PluginPlace, the Studio's kind, given
    an instrument's effect: PluginEditors' chain key). Loading, failed and in-its-own-window are said here in its place.
    Adding, removing and changing are refused while the band is recorded (the buttons are dim and say so); On is not,
    except for an effect that delays the sound and cannot bypass itself (the engine refuses, the line says why). */
class StageTabs::EffectPage final : public pt::Tipped
{
public:
    explicit EffectPage (StageTabs& s)  : stage (s)
    {
        setRepaintsOnMouseActivity (true);
        place = PluginPlace::make (stage.engine);

        if (place != nullptr)
        {
            addChildComponent (*place);
            place->onChange = [this] { repaint(); };
        }

        change.text = "Change...";
        change.outlined = false;
        change.onClick = [this] { if (auto* e = stage.shownEffect()) stage.showEffectChooser (e->id); };
        onOff.text = "On";
        onOff.onClick = [this] { if (auto* e = stage.shownEffect()) stage.switchEffect (e->id, ! e->on); };
        remove.text = "Remove";
        remove.icon = pt::Icon::close;
        remove.onClick = [this] { if (auto* e = stage.shownEffect()) stage.removeEffectNow (e->id); };
        open.icon = pt::Icon::expand;
        open.outlined = false;
        open.onClick = [this] { toggleOwnWindow(); };
        again.text = "Load it again";
        again.onClick = [this]
        {
            auto* m = stage.instrument();
            auto* e = stage.shownEffect();

            if (m != nullptr && e != nullptr && ! stage.engine.loadEffectAgain (*m, e->id))
                stage.say (stage.effectsLocked() ? words::notWhileRecording : String ("It could not be loaded again."));

            stage.refresh();
        };
        here.text = "Show it here";
        here.onClick = [this] { if (auto* e = stage.shownEffect()) { stage.engine.editors.closeChainWindow (e->id); fill(); } };
        front.text = "Bring it to the front";
        front.outlined = false;
        front.onClick = [this] { toggleOwnWindow(); };

        for (auto* c : std::initializer_list<Component*> { &change, &onOff, &remove, &open, &again, &here, &front })
            addChildComponent (c);
    }

    ~EffectPage() override
    {
        if (place != nullptr)
        {
            place->onChange = nullptr;
            place->setEffect (nullptr, {});
        }
    }

    enum class State { none, loading, failed, ownWindow, unheard, plugin };

    std::unique_ptr<PluginPlace> place;
    pt::Button change, remove, open, again, here, front;
    pt::Switch onOff;
    Rectangle<int> bar, well, nameArea;
    Range<int> joined;
    int told = 0;           // the effect the place was given last
    String head;

    State stateNow() const
    {
        auto* m = stage.instrument();
        auto* e = stage.shownEffect();

        if (m == nullptr || e == nullptr)                         return State::none;
        if (e->error.isNotEmpty())                                return State::failed;
        if (e->loading || e->processor() == nullptr)              return State::loading;
        if (stage.engine.editors.chainWindowOpen (e->id))         return State::ownWindow;
        if (place == nullptr || ! place->canShowEffects())        return State::ownWindow;
        return State::plugin;
    }

    void toggleOwnWindow()
    {
        auto* m = stage.instrument();
        auto* e = stage.shownEffect();

        if (m == nullptr || e == nullptr || e->processor() == nullptr)
            return;

        if (told == e->id && place != nullptr)   // (one view to a plugin: the place's goes first)
        {
            told = 0;
            place->setEffect (nullptr, {});
        }

        stage.engine.editors.openChainWindow (e->id, stage.engine.effectPlugin (*m, e->id), m->name + " - " + e->description.name);
        fill();
    }

    /** The place is told what it shows: the effect while it is the plugin's state and this window is showing; nothing
        otherwise (given back before it is hidden, as the Studio's panel does). */
    void tellPlace()
    {
        if (place == nullptr)
            return;

        auto* m = stage.instrument();
        auto* e = stage.shownEffect();
        const auto id = isVisible() && stateNow() == State::plugin && m != nullptr && e != nullptr ? e->id : 0;

        if (id == 0 && told != 0)
        {
            told = 0;
            place->setEffect (nullptr, {});
        }

        place->setVisible (id != 0);

        if (id != told)
        {
            told = id;
            place->setEffect (stage.engine.effectPlugin (*m, id), "chain effect " + String (id));
        }

        place->setAtRest (isVisible());
    }

    /** The engine is about to let the effect go (Engine::onEffectGoing): the place gives its editor back first. */
    void going (int effectId)
    {
        if (told == effectId && place != nullptr)
        {
            told = 0;
            place->setEffect (nullptr, {});
        }
    }

    void visibilityChanged() override   { tellPlace(); }

    void fill()
    {
        auto* m = stage.instrument();
        auto* e = stage.shownEffect();
        const auto state = stateNow();
        const auto locked = stage.effectsLocked();
        const auto has = m != nullptr && e != nullptr;

        head = has ? e->description.name : String();
        change.setVisible (has);
        change.setEnabled (! locked);
        change.setTip ("Change...", locked ? "Change the effect after the take: not while recording." : String ("Another effect plugin in its place. This one's settings go."));
        onOff.setVisible (has && state != State::failed);
        onOff.on = has && e->on;
        onOff.text = has && e->on ? "On" : "Off";
        onOff.setTip (onOff.text, has && e->on ? "On: click to switch it off. Off, it is kept with its settings, and the sound passes it by."
                                               : "Off: kept with its settings; the sound passes it by. Click to switch it on.");
        remove.setVisible (has);
        remove.setEnabled (! locked);
        remove.setTip ("Remove", locked ? "Remove it after the take: not while recording."
                                        : has ? "Takes " + e->description.name + " out of the chain, with its settings. (Off keeps it.)" : String());
        open.setVisible (has && e->processor() != nullptr && state != State::ownWindow);
        open.setTip ("Open full size", "The effect in a window of its own, as large as it likes.");
        again.setVisible (state == State::failed);
        again.setEnabled (! locked);
        here.setVisible (state == State::ownWindow && has && stage.engine.editors.chainWindowOpen (e->id));
        front.setVisible (here.isVisible());
        resized();
        tellPlace();
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        bar = r.removeFromTop (58).reduced (18, 0);
        r.removeFromTop (8);
        well = r.reduced (14, 0).withTrimmedBottom (14);
        auto row = bar.withSizeKeepingCentre (bar.getWidth(), 44);
        open.setBounds (row.removeFromRight (40).withSizeKeepingCentre (40, 40));
        row.removeFromRight (12);
        remove.setBounds (row.removeFromRight (remove.idealWidth()).withSizeKeepingCentre (remove.idealWidth(), pt::controlHeight + 4));
        row.removeFromRight (16);

        if (onOff.isVisible())
        {
            onOff.setBounds (row.removeFromRight (84).withSizeKeepingCentre (84, 24));
            row.removeFromRight (16);
        }

        auto left = row;
        left.removeFromLeft (34);   // (its icon)
        const auto nameWidth = jmin (left.getWidth() - change.idealWidth() - 8, pt::width (pt::font (17.0f, ui::Weight::medium), head) + 8);
        nameArea = left.removeFromLeft (jmax (0, nameWidth));
        left.removeFromLeft (8);
        change.setBounds (left.removeFromLeft (jmin (left.getWidth(), change.idealWidth())).withSizeKeepingCentre (jmin (left.getWidth(), change.idealWidth()), pt::controlHeight));

        auto c = well.withSizeKeepingCentre (jmin (well.getWidth(), 460), 150).withTrimmedTop (92);
        auto buttons = c.removeFromTop (pt::controlHeight + 6);
        const auto w1 = again.isVisible() ? again.idealWidth() : here.idealWidth();
        const auto w2 = front.idealWidth();
        auto pair = buttons.withSizeKeepingCentre (w1 + (front.isVisible() ? 12 + w2 : 0), buttons.getHeight());
        again.setBounds (pair.removeFromLeft (w1));
        here.setBounds (again.getBounds());
        pair.removeFromLeft (12);
        front.setBounds (pair.removeFromLeft (w2));

        if (place != nullptr)
            place->setBounds (well);
    }

    void paint (Graphics& g) override
    {
        drawWindowFrame (g, getLocalBounds(), joined);
        g.setColour (pt::line);
        g.fillRect (getLocalBounds().reduced (1, 0).withY (bar.getBottom()).withHeight (1));
        auto* m = stage.instrument();
        auto* e = stage.shownEffect();

        if (m == nullptr || e == nullptr)
            return;

        const auto row = bar.withSizeKeepingCentre (bar.getWidth(), 44);
        pt::drawIcon (g, pt::iconForEffect (e->description), row.withWidth (24).toFloat().withSizeKeepingCentre (22.0f, 22.0f), e->on ? pt::text1 : pt::textOff, 1.6f);
        g.setColour (e->on ? pt::text1 : pt::text2);
        g.setFont (pt::font (17.0f, ui::Weight::medium));
        g.drawText (head, nameArea, Justification::centredLeft, true);

        const auto state = stateNow();

        if (state == State::plugin)
            return;

        g.setColour (pt::bg2);
        g.fillRoundedRectangle (well.toFloat(), pt::cornerControl);
        auto c = well.withSizeKeepingCentre (jmin (well.getWidth(), 560), 150);
        pt::drawIcon (g, pt::iconForEffect (e->description), c.removeFromTop (40).toFloat().withSizeKeepingCentre (36.0f, 36.0f), state == State::failed ? pt::warn : pt::text3, 1.5f);
        c.removeFromTop (12);
        const auto title = state == State::failed    ? e->description.name + " did not load."
                         : state == State::loading   ? "Loading " + e->description.name + String::fromUTF8 ("\xe2\x80\xa6")
                         : state == State::ownWindow ? e->description.name + " is in a window of its own."
                                                     : String();
        pt::drawLabel (g, title, c.removeFromTop (24), state == State::failed ? pt::warn : pt::text1, Justification::centred, pt::font (16.0f, ui::Weight::medium));
        g.setColour (pt::text3);
        g.setFont (pt::body());
        const auto line = state == State::failed    ? "The sound passes it by, so nothing goes silent. " + e->error
                        : state == State::loading   ? String ("It is heard as soon as it has loaded.")
                        : state == State::ownWindow ? String ("Its window is changed there; what is changed is kept.")
                                                    : String();
        g.drawFittedText (line, c.removeFromTop (20), Justification::centred, 1, 0.8f);
    }

    String getTooltip() override   { return getProperties()[ui::helpTextId].toString(); }

    StageTabs& stage;
};

//==============================================================================
/** THE EFFECT CHOOSER (owner, 2026-12-18: "do that plugin addition in the plugin window itself in a more stylized
    manner"). + (or an effect's Change...) shows the effect plugins in the window at the right, in place of a menu that
    stood wherever the + was: a search field, and tiles grouped by kind as the sound goes (Drive, Compressor, EQ and
    filter, Delay, Reverb, Other), each its icon, name and maker. A click, or Return on the tile the arrows lit, chooses
    it: the chooser goes at once and the new effect's window shows it loading (Engine::addEffect makes it 60 ms later).
    Escape, Cancel or a click on another block: back to what was shown. While it is open the chain shows + (or the
    effect being changed) as the chosen block. It offers only Engine::effectChoicesFor, and nothing while recording. */
class StageTabs::ChooserPage final : public pt::Tipped
{
public:
    /** The search field: hands Up, Down, Return and Escape (and Left and Right while it is empty) to the chooser. */
    class Field final : public TextEditor
    {
    public:
        std::function<bool (const KeyPress&)> onKey;
        bool keyPressed (const KeyPress& k) override   { return (onKey != nullptr && onKey (k)) || TextEditor::keyPressed (k); }
    };

    /** The tiles, in a viewport (drawn by the page). */
    class Grid final : public pt::Tipped
    {
    public:
        explicit Grid (ChooserPage& p)  : page (p)   {}
        void paint (Graphics& g) override                 { page.paintGrid (g); }
        void mouseMove (const MouseEvent& e) override     { page.hover (page.tileAt (e.getPosition())); }
        void mouseExit (const MouseEvent&) override       { page.hover (-1); }
        void mouseUp (const MouseEvent& e) override
        {
            if (! e.mouseWasDraggedSinceMouseDown())
                if (const auto i = page.tileAt (e.getPosition()); i >= 0)
                    page.pick (i);
        }
        ChooserPage& page;
    };

    struct Tile { int item = -1; int kind = 0; Rectangle<int> area; };   // item: its index in StageTabs::chooserItems
    struct Section { int kind = 0; Rectangle<int> area; };

    static int kindOf (const PluginDescription& d)
    {
        switch (pt::iconForEffect (d))
        {
            case pt::Icon::drive:       return 0;
            case pt::Icon::compressor:  return 1;
            case pt::Icon::eq:          return 2;
            case pt::Icon::delay:       return 3;
            case pt::Icon::reverb:      return 4;
            default:                    return 5;
        }
    }

    static String kindName (int k)
    {
        static const char* names[] { "Drive", "Compressor", "EQ and filter", "Delay", "Reverb", "Other effects" };
        return names[jlimit (0, 5, k)];
    }

    static pt::Icon kindIcon (int k)
    {
        static const pt::Icon icons[] { pt::Icon::drive, pt::Icon::compressor, pt::Icon::eq, pt::Icon::delay, pt::Icon::reverb, pt::Icon::effect };
        return icons[jlimit (0, 5, k)];
    }

    explicit ChooserPage (StageTabs& s)  : stage (s), grid (*this)
    {
        setRepaintsOnMouseActivity (true);
        port.setViewedComponent (&grid, false);
        port.setScrollBarsShown (true, false);
        port.setScrollBarThickness (6);
        addAndMakeVisible (port);

        field.setFont (pt::body());
        field.setIndents (12, 0);
        field.setJustification (Justification::centredLeft);
        field.setColour (TextEditor::backgroundColourId, pt::bg1);
        field.setColour (TextEditor::outlineColourId, pt::line2);
        field.setColour (TextEditor::focusedOutlineColourId, pt::text3);
        field.setColour (TextEditor::textColourId, pt::text1);
        field.setColour (TextEditor::highlightColourId, pt::bg5);
        field.setColour (CaretComponent::caretColourId, pt::text1);
        field.setTitle ("Search the effects");
        field.onTextChange = [this] { search = field.getText().trim(); highlighted = search.isEmpty() ? -1 : 0; lay(); };
        field.onKey = [this] (const KeyPress& k) { return key (k); };
        addAndMakeVisible (field);

        cancel.text = "Cancel";
        cancel.icon = pt::Icon::close;
        cancel.outlined = false;
        cancel.onClick = [this] { stage.closeChooser(); };
        cancel.setTip ("Cancel", "Nothing is added; back to what was shown. (Escape)");
        addAndMakeVisible (cancel);

        scan.text = "Look for new plugins";
        scan.onClick = [this] { stage.engine.startScan(); fill(); };
        scan.setTip ("Look for new plugins", "Goes through the plugins installed on this Mac.");
        addChildComponent (scan);
    }

    ~ChooserPage() override   { port.setViewedComponent (nullptr, false); }

    StageTabs& stage;
    Viewport port;
    Grid grid;
    Field field;
    pt::Button cancel, scan;
    Rectangle<int> bar, well, titleArea;
    Range<int> joined;
    String title, search, shownNames;
    std::vector<Tile> tiles;          // as shown, in order
    std::vector<Section> sections;
    int highlighted = -1, hovered = -1, columns = 1;

    /** Opened afresh: an empty search, nothing lit, the field ready to type in. */
    void open()
    {
        search.clear();
        field.setText ({}, false);
        highlighted = hovered = -1;
        port.setViewPosition (0, 0);
        fill();
    }

    void visibilityChanged() override
    {
        if (isShowing())
            MessageManager::callAsync ([safe = SafePointer<ChooserPage> (this)] { if (safe != nullptr && safe->isShowing()) safe->field.grabKeyboardFocus(); });
    }

    /** What is offered now (a scan may have found more) and the words of the bar. */
    void fill()
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        auto* replaced = stage.choosing > 0 ? m->effect (stage.choosing) : nullptr;
        title = replaced != nullptr ? "Change " + replaced->description.name + " to"
                                    : "Add an effect after the " + String (m->plugin ? "amp" : "input");
        stage.chooserItems = stage.engine.effectChoicesFor (*m);
        stage.lastMenu.clear();

        for (const auto& d : stage.chooserItems)
            stage.lastMenu.add (d.name);

        resized();
        lay();
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        bar = r.removeFromTop (58).reduced (18, 0);
        r.removeFromTop (8);
        well = r.reduced (14, 0).withTrimmedBottom (14);
        auto row = bar.withSizeKeepingCentre (bar.getWidth(), 44);
        cancel.setBounds (row.removeFromRight (cancel.idealWidth()).withSizeKeepingCentre (cancel.idealWidth(), pt::controlHeight + 4));
        row.removeFromRight (12);
        const auto fieldWidth = jlimit (160, 300, row.getWidth() / 3);
        field.setBounds (row.removeFromRight (fieldWidth).withSizeKeepingCentre (fieldWidth, 34));
        row.removeFromRight (16);
        row.removeFromLeft (34);   // (the icon)
        titleArea = row;
        port.setBounds (well.reduced (2, 4));
        scan.setBounds (well.withSizeKeepingCentre (scan.idealWidth(), pt::controlHeight + 4).translated (0, 60));
        lay();
    }

    /** The tiles, from the search and the width: sections by kind, each a grid of tiles at least 230 wide. */
    void lay()
    {
        tiles.clear();
        sections.clear();
        auto* m = stage.instrument();
        const auto w = port.getWidth() - port.getScrollBarThickness();

        if (m == nullptr || w <= 0)
            return;

        constexpr int pad = 18, gap = 10, tileHeight = 64, headHeight = 30, minWidth = 230;
        columns = jmax (1, (w - 2 * pad + gap) / (minWidth + gap));
        const auto tileWidth = (w - 2 * pad - (columns - 1) * gap) / columns;
        std::array<Array<int>, 6> byKind;

        for (int i = 0; i < stage.chooserItems.size(); ++i)
        {
            const auto& d = stage.chooserItems.getReference (i);

            if (search.isEmpty() || (d.name + " " + d.manufacturerName + " " + kindName (kindOf (d))).containsIgnoreCase (search))
                byKind[(size_t) kindOf (d)].add (i);
        }

        auto y = 10;
        const auto kinds = (int) std::count_if (byKind.begin(), byKind.end(), [] (const Array<int>& a) { return ! a.isEmpty(); });

        for (int k = 0; k < 6; ++k)
        {
            auto& list = byKind[(size_t) k];

            if (list.isEmpty())
                continue;

            std::sort (list.begin(), list.end(), [this] (int a, int b) { return stage.chooserItems.getReference (a).name.compareNatural (stage.chooserItems.getReference (b).name) < 0; });

            if (kinds > 1)   // (one kind only: no heading, the tiles alone)
            {
                sections.push_back ({ k, { pad, y, w - 2 * pad, headHeight } });
                y += headHeight;
            }
            else
            {
                y += 8;
            }

            for (int n = 0; n < list.size(); ++n)
            {
                const auto col = n % columns, rowAt = n / columns;
                tiles.push_back ({ list[n], k, { pad + col * (tileWidth + gap), y + rowAt * (tileHeight + gap), tileWidth, tileHeight } });
            }

            y += ((list.size() + columns - 1) / columns) * (tileHeight + gap) + 12;
        }

        highlighted = tiles.empty() ? -1 : jmin (highlighted, (int) tiles.size() - 1);
        hovered = jmin (hovered, (int) tiles.size() - 1);
        grid.setSize (w, jmax (y + 8, port.getHeight()));
        scan.setVisible (stage.chooserItems.isEmpty() && ! stage.engine.isScanning());
        shownNames.clear();

        for (const auto& t : tiles)
            shownNames << stage.chooserItems.getReference (t.item).name << "|";

        grid.repaint();
        repaint();
    }

    int tileAt (Point<int> p) const
    {
        for (int i = 0; i < (int) tiles.size(); ++i)
            if (tiles[(size_t) i].area.contains (p))
                return i;

        return -1;
    }

    void hover (int i)
    {
        if (i == hovered)
            return;

        hovered = i;
        grid.setTip ({}, tipFor (i));
        grid.repaint();
    }

    /** What a tile says when pointed at. */
    String tipFor (int i) const
    {
        auto* m = stage.instrument();

        if (m == nullptr || ! isPositiveAndBelow (i, (int) tiles.size()))
            return {};

        const auto& d = stage.chooserItems.getReference (tiles[(size_t) i].item);
        auto* replaced = stage.choosing > 0 ? m->effect (stage.choosing) : nullptr;
        const auto by = d.manufacturerName.isNotEmpty() ? ", by " + d.manufacturerName : String();

        if (replaced != nullptr && isSamePlugin (replaced->description, d))
            return d.name + by + ": in use here. Click to keep it.";

        return d.name + by + (replaced != nullptr ? ". Click: it takes the place of " + replaced->description.name + ", whose settings go."
                                                  : ". Click: it goes after the " + String (m->effects.empty() ? (m->plugin ? "amp" : "input") : "last effect") + ", on.");
    }

    void pick (int i)
    {
        if (isPositiveAndBelow (i, (int) tiles.size()))
            stage.chooseEffect (stage.chooserItems.getReference (tiles[(size_t) i].item));
    }

    /** Lights a tile (the arrows) and scrolls it into view. */
    void light (int i)
    {
        if (tiles.empty())
            return;

        highlighted = jlimit (0, (int) tiles.size() - 1, i);
        const auto a = tiles[(size_t) highlighted].area;
        const auto top = port.getViewPositionY();

        if (a.getY() - 40 < top)                                port.setViewPosition (0, jmax (0, a.getY() - 40));   // (its section's heading too)
        else if (a.getBottom() + 10 > top + port.getHeight())   port.setViewPosition (0, a.getBottom() + 10 - port.getHeight());

        grid.repaint();
    }

    /** The nearest tile above or below the lit one (a grid's Up and Down, across sections too). */
    int verticalFrom (int from, bool down) const
    {
        const auto a = tiles[(size_t) from].area;
        int best = -1, bestRow = 0, bestDx = 0;

        for (int i = 0; i < (int) tiles.size(); ++i)
        {
            const auto b = tiles[(size_t) i].area;

            if (down ? b.getY() <= a.getY() : b.getY() >= a.getY())
                continue;

            const auto dy = std::abs (b.getY() - a.getY()), dx = std::abs (b.getX() - a.getX());

            if (best < 0 || dy < bestRow || (dy == bestRow && dx < bestDx))
                best = i, bestRow = dy, bestDx = dx;
        }

        return best < 0 ? from : best;
    }

    bool key (const KeyPress& k)
    {
        if (k.isKeyCode (KeyPress::escapeKey))   { stage.closeChooser(); return true; }

        if (k.isKeyCode (KeyPress::returnKey))
        {
            if (isPositiveAndBelow (highlighted, (int) tiles.size()))   pick (highlighted);
            else if (tiles.size() == 1)                                 pick (0);
            return true;
        }

        if (tiles.empty())
            return false;

        const auto none = ! isPositiveAndBelow (highlighted, (int) tiles.size());

        if (k.isKeyCode (KeyPress::downKey))   { light (none ? 0 : verticalFrom (highlighted, true)); return true; }
        if (k.isKeyCode (KeyPress::upKey))     { light (none ? 0 : verticalFrom (highlighted, false)); return true; }

        if (search.isEmpty() && (k.isKeyCode (KeyPress::leftKey) || k.isKeyCode (KeyPress::rightKey)))
        {
            light (none ? 0 : highlighted + (k.isKeyCode (KeyPress::rightKey) ? 1 : -1));
            return true;
        }

        return false;
    }

    void paint (Graphics& g) override
    {
        drawWindowFrame (g, getLocalBounds(), joined);
        g.setColour (pt::line);
        g.fillRect (getLocalBounds().reduced (1, 0).withY (bar.getBottom()).withHeight (1));
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        const auto row = bar.withSizeKeepingCentre (bar.getWidth(), 44);
        auto* replaced = stage.choosing > 0 ? m->effect (stage.choosing) : nullptr;
        pt::drawIcon (g, replaced != nullptr ? pt::iconForEffect (replaced->description) : pt::Icon::plus, row.withWidth (24).toFloat().withSizeKeepingCentre (22.0f, 22.0f), pt::text1, 1.6f);
        g.setColour (pt::text1);
        g.setFont (pt::font (17.0f, ui::Weight::medium));
        g.drawText (title, titleArea, Justification::centredLeft, true);

        g.setColour (pt::bg2);
        g.fillRoundedRectangle (well.toFloat(), pt::cornerControl);

        if (! tiles.empty())
            return;

        // nothing to show: none installed, or none by that name
        auto c = well.withSizeKeepingCentre (jmin (well.getWidth(), 560), 110).translated (0, -20);
        const auto none = stage.chooserItems.isEmpty();
        pt::drawIcon (g, pt::Icon::effect, c.removeFromTop (40).toFloat().withSizeKeepingCentre (36.0f, 36.0f), pt::text3, 1.5f);
        c.removeFromTop (12);
        pt::drawLabel (g, none ? (stage.engine.isScanning() ? String ("Looking for plugins...") : String ("No effect plugins are installed"))
                               : String ("No effect by that name"),
                       c.removeFromTop (24), pt::text1, Justification::centred, pt::font (16.0f, ui::Weight::medium));
        g.setColour (pt::text3);
        g.setFont (pt::body());
        g.drawText (none ? String ("Install one (VST3), then look again.") : String ("Try a part of its name, its maker or its kind."), c.removeFromTop (20), Justification::centred, true);
    }

    void paintOverChildren (Graphics& g) override
    {
        // (a focused text field shows no words of its own)
        if (field.getText().isEmpty())
        {
            g.setColour (pt::text3);
            g.setFont (pt::body());
            g.drawText ("Search", field.getBounds().reduced (13, 0), Justification::centredLeft, false);
        }
    }

    void paintGrid (Graphics& g)
    {
        auto* m = stage.instrument();

        if (m == nullptr)
            return;

        auto* replaced = stage.choosing > 0 ? m->effect (stage.choosing) : nullptr;

        for (const auto& s : sections)
        {
            auto r = s.area;
            pt::drawIcon (g, kindIcon (s.kind), r.removeFromLeft (16).toFloat().withSizeKeepingCentre (15.0f, 15.0f), pt::text3, 1.5f);
            r.removeFromLeft (8);
            const auto name = kindName (s.kind).toUpperCase();
            const auto font = pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.14f);
            pt::drawLabel (g, name, r, pt::text3, Justification::centredLeft, font);
            const auto lineX = r.getX() + pt::width (font, name) + 12;
            g.setColour (pt::line);
            g.fillRect (lineX, r.getCentreY(), jmax (0, r.getRight() - lineX), 1);
        }

        for (int i = 0; i < (int) tiles.size(); ++i)
        {
            const auto& t = tiles[(size_t) i];
            const auto& d = stage.chooserItems.getReference (t.item);
            const auto over = i == hovered, lit = i == highlighted;
            const auto inUse = replaced != nullptr && isSamePlugin (replaced->description, d);
            auto inChain = false;

            for (const auto& e : m->effects)
                inChain = inChain || (replaced == nullptr && isSamePlugin (e.description, d));

            const auto box = t.area.toFloat();
            g.setColour (over ? pt::bg5 : pt::bg4);
            g.fillRoundedRectangle (box, pt::cornerCard);
            g.setColour (lit || inUse ? pt::text1 : over ? pt::tick : pt::line2);
            g.drawRoundedRectangle (box.reduced (lit ? 0.75f : 0.5f), pt::cornerCard, lit ? 1.5f : 1.0f);

            auto r = t.area.reduced (12, 0);
            const auto badge = r.removeFromLeft (40).toFloat().withSizeKeepingCentre (40.0f, 40.0f);
            g.setColour (pt::bg1);
            g.fillRoundedRectangle (badge, pt::cornerControl);
            g.setColour (pt::line);
            g.drawRoundedRectangle (badge.reduced (0.5f), pt::cornerControl, 1.0f);
            pt::drawIcon (g, pt::iconForEffect (d), badge.withSizeKeepingCentre (22.0f, 22.0f), over || lit ? pt::text1 : pt::text2, 1.5f);
            r.removeFromLeft (12);

            const auto tag = inUse ? String ("In use") : inChain ? String ("In the chain") : String();
            const auto tagFont = pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.14f);

            if (tag.isNotEmpty())
            {
                auto tagArea = r.removeFromRight (pt::width (tagFont, tag.toUpperCase()) + 2);
                pt::drawLabel (g, tag, tagArea.withHeight (22).withY (t.area.getY() + 9), inUse ? pt::text1 : pt::text3, Justification::centredRight, tagFont);
                r.removeFromRight (8);
            }

            const auto maker = d.manufacturerName.isNotEmpty();
            auto words = r.withSizeKeepingCentre (r.getWidth(), maker ? 38 : 20);
            g.setColour (pt::text1);
            g.setFont (pt::name());
            g.drawFittedText (d.name, words.removeFromTop (20), Justification::centredLeft, 1, 0.85f);
            g.setColour (pt::text3);
            g.setFont (pt::caption());
            g.drawText (d.manufacturerName, words, Justification::centredLeft, true);
        }
    }

    String getTooltip() override   { return getProperties()[ui::helpTextId].toString(); }
};

//==============================================================================
/** THE PLAYER'S OUTPUT PANEL (Design/10 Revision E2, simple-mike-headphones.png): across the top, the interface's output
    sockets (pairs as brackets, each socket alone too), each labelled by who plays there, and Off; a click chooses where the
    player's headphones play. Under it the player's mix (the Stage's MixerPanel, laid over mixArea in its headphones form). */
class StageTabs::HeadphonesPanel final : public pt::Tipped
{
public:
    explicit HeadphonesPanel (StageTabs& s)  : stage (s)   { setRepaintsOnMouseActivity (true); }

    struct Socket { int channel = 0; Rectangle<int> area; };
    struct Plate { int code = 0; Rectangle<int> area; String who; Colour colour; bool free = true; };
    std::vector<Socket> sockets;
    std::vector<Plate> plates;
    Rectangle<int> strip, offButton, offPlate, mixArea, note;
    Range<int> joined;   // (where the chosen block of the chain joins this window)
    String shownState;

    int mixId() const   { return stage.tab > 0 ? stage.tab : 0; }

    /** Who plays from an output: the names of the mixes whose output takes any of its sockets, and the first one's colour. */
    std::pair<StringArray, Colour> whoOn (int code) const
    {
        const auto overlaps = [code] (int other)
        {
            if (code < 0 || other < 0)
                return false;

            const auto a = Engine::firstChannelOf (code), b = Engine::firstChannelOf (other);
            const auto aEnd = a + (Engine::isStereoOutput (code) ? 1 : 0), bEnd = b + (Engine::isStereoOutput (other) ? 1 : 0);
            return a <= bEnd && b <= aEnd;
        };

        StringArray names;
        Colour colour;
        auto& engine = stage.engine;

        if (overlaps (engine.mainOutput))
        {
            names.add (Engine::isStereoOutput (engine.mainOutput) || ! Engine::isStereoOutput (code) ? String ("Speakers") : "Speakers " + pairText (engine.mainOutput) + String::fromUTF8 (" \xc2\xb7 mono"));
            colour = pt::text2;
        }

        for (auto* p : stage.players())
            if (p->mixIndex >= 0 && overlaps (p->mixOutput))
            {
                names.add (Engine::isStereoOutput (p->mixOutput) || ! Engine::isStereoOutput (code) ? p->name : p->name + " " + pairText (p->mixOutput) + String::fromUTF8 (" \xc2\xb7 mono"));

                if (colour.isTransparent())
                    colour = stage.colourOf (*p);
            }

        return { names, colour };
    }

    String state() const
    {
        String s;
        s << stage.engine.mainOutput << ":";

        for (auto* p : stage.players())
            s << p->id << "=" << p->mixOutput << "," << p->name << ";";

        for (auto c : stage.engine.outputChoices())
            s << c << ",";

        return s + String (mixId());
    }

    void fill()
    {
        shownState = state();
        resized();
        repaint();
    }

    void tick()
    {
        if (isVisible() && state() != shownState)
            fill();
    }

    void resized() override
    {
        sockets.clear();
        plates.clear();
        auto r = getLocalBounds().reduced (20, 16);
        const auto choices = stage.engine.outputChoices();
        Array<int> pairs;

        for (auto c : choices)
            if (Engine::isStereoOutput (c))
                pairs.add (c);

        const auto offWidth = 96;
        const auto pairWidth = jmin (132, (r.getWidth() - offWidth - 40) / jmax (1, pairs.size()));
        const auto height = jlimit (92, 116, getHeight() / 4);
        const auto width = pairWidth * pairs.size() + 24 + offWidth + 20;
        strip = r.removeFromTop (height).withSizeKeepingCentre (jmin (r.getWidth(), width), height);
        r.removeFromTop (12);
        mixArea = r;
        auto row = strip.reduced (12, 10);
        auto offColumn = row.removeFromRight (offWidth);
        const auto socketSize = jlimit (26, 34, pairWidth / 4);
        const auto plateHeight = 30;

        for (auto code : pairs)
        {
            auto column = row.removeFromLeft (pairWidth).reduced (6, 0);
            Plate plate;
            plate.code = code;
            plate.area = column.removeFromBottom (plateHeight);
            const auto [names, colour] = whoOn (code);
            plate.who = names.isEmpty() ? String ("Free") : names.joinIntoString (" + ");
            plate.colour = colour;
            plate.free = names.isEmpty();
            plates.push_back (plate);
            column.removeFromBottom (8);
            auto sockRow = column.withTrimmedTop (16);
            const auto first = Engine::firstChannelOf (code);

            for (int i = 0; i < 2; ++i)
            {
                Socket s;
                s.channel = first + i;
                s.area = sockRow.removeFromLeft (sockRow.getWidth() / (2 - i)).withSizeKeepingCentre (socketSize, socketSize).withY (column.getBottom() - socketSize);
                sockets.push_back (s);
            }
        }

        offPlate = offColumn.removeFromBottom (plateHeight).reduced (6, 0);
        offButton = offColumn.withTrimmedBottom (8).withTrimmedTop (16).withSizeKeepingCentre (socketSize, socketSize).withY (offPlate.getY() - 8 - socketSize);
        note = strip.withY (strip.getBottom() + 2).withHeight (0);
    }

    void paint (Graphics& g) override
    {
        drawWindowFrame (g, getLocalBounds(), joined);
        auto* p = stage.player();

        if (p == nullptr)
            return;

        pt::drawPanel (g, strip, pt::bg2);
        const auto chosen = p->mixOutput;
        const auto mouse = getMouseXYRelative();
        const auto over = [&] (Rectangle<int> a) { return isMouseOver() && a.contains (mouse); };
        const auto numberFont = pt::numbers (12.0f, ui::Weight::medium);

        for (const auto& s : sockets)
        {
            const auto mine = chosen >= 0 && (Engine::isStereoOutput (chosen) ? Engine::firstChannelOf (chosen) == (s.channel & ~1) : chosen == s.channel);
            g.setColour (pt::text3);
            g.setFont (numberFont);
            g.drawText (String (s.channel + 1), s.area.withY (s.area.getY() - 20).withHeight (16).expanded (10, 0), Justification::centred, false);
            const auto c = s.area.toFloat();
            g.setColour (pt::bg0);
            g.fillEllipse (c);
            g.setColour (mine ? pt::text1 : over (s.area) ? pt::text2 : pt::line2.brighter (0.2f));
            g.drawEllipse (c.reduced (1.0f), mine ? 2.5f : 2.0f);
            g.setColour (pt::line2.brighter (0.3f));
            g.drawEllipse (c.withSizeKeepingCentre (c.getWidth() * 0.3f, c.getWidth() * 0.3f), 1.5f);
        }

        for (const auto& plate : plates)
        {
            const auto mine = chosen >= 0 && (Engine::isStereoOutput (chosen) ? chosen == plate.code : Engine::firstChannelOf (plate.code) == (chosen & ~1));
            const auto box = plate.area.toFloat();
            g.setColour (over (plate.area) ? pt::bg5 : mine ? pt::bg4 : pt::bg3);
            g.fillRoundedRectangle (box, 5.0f);

            if (plate.free)
            {
                Path outline;
                outline.addRoundedRectangle (box.reduced (0.75f), 5.0f);
                const float dashes[] { 4.0f, 3.0f };
                PathStrokeType (1.0f).createDashedStroke (outline, outline, dashes, 2);
                g.setColour (pt::line2.brighter (0.2f));
                g.fillPath (outline);
            }
            else
            {
                g.setColour (mine ? pt::text1 : pt::line2);
                g.drawRoundedRectangle (box.reduced (0.75f), 5.0f, mine ? 2.0f : 1.0f);
                g.setColour (plate.colour);
                g.fillRect (box.reduced (5.0f, 0.0f).withHeight (2.0f).translated (0.0f, mine ? 1.0f : 0.5f));
            }

            pt::drawLabel (g, plate.who, plate.area.reduced (6, 0), plate.free ? pt::text3 : pt::text1, Justification::centred,
                           pt::font (plate.who.length() > 12 ? 9.5f : 11.0f, ui::Weight::bold).withExtraKerningFactor (0.10f));

            if (mine && ! plate.free)
            {
                const auto badge = Rectangle<float> (18.0f, 18.0f).withCentre ({ box.getRight() - 1.0f, box.getY() + 1.0f });
                g.setColour (pt::bg2);
                g.fillEllipse (badge);
                g.setColour (pt::ok);
                g.drawEllipse (badge.reduced (1.0f), 1.5f);
                pt::drawIcon (g, pt::Icon::check, badge.reduced (4.0f), pt::ok, 2.0f);
            }
        }

        // Off; on a device with one pair of outputs a player with none hears the Main mix: that plate reads Main mix, not a
        // warning (as the chain's OUTPUT block does, 6f6f2fb)
        const auto mainMix = chosen < 0 && needs::hearsMainMix (stage.engine, *p);
        const auto offWarns = chosen < 0 && ! mainMix;
        g.setColour (pt::line2);
        g.fillRect (Rectangle<int> (offPlate.getX() - 10, strip.getY() + 14, 1, strip.getHeight() - 28));
        pt::drawIcon (g, mainMix ? pt::Icon::headphones : pt::Icon::power, offButton.toFloat().withSizeKeepingCentre (24.0f, 24.0f),
                      offWarns ? pt::warn : mainMix || over (offButton) || over (offPlate) ? pt::text1 : pt::text2, 1.6f);
        g.setColour (over (offPlate) ? pt::bg5 : pt::bg3);
        g.fillRoundedRectangle (offPlate.toFloat(), 5.0f);
        g.setColour (offWarns ? pt::warn : mainMix ? pt::text1 : pt::line2);
        g.drawRoundedRectangle (offPlate.toFloat().reduced (0.75f), 5.0f, chosen < 0 ? 2.0f : 1.0f);
        pt::drawLabel (g, mainMix ? "Main mix" : "Off", offPlate, offWarns ? pt::warn : pt::text1, Justification::centred, pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.10f));

        // the chosen output is not on the device in use
        if (chosen >= 0 && ! stage.engine.outputChoices().contains (chosen))
        {
            const auto text = (Engine::isStereoOutput (chosen) ? "Outputs " : "Output ") + pairText (chosen) + " not connected";
            const auto w = 16 + pt::width (pt::font (10.0f, ui::Weight::bold).withExtraKerningFactor (0.16f), text.toUpperCase());
            auto line = Rectangle<int> (strip.getX() - 20 - w, strip.getCentreY() - 8, w, 16);   // (at the strip's left: over it, it ran into the socket numbers)
            drawDot (g, { (float) line.getX() + 4.0f, (float) line.getCentreY() }, pt::warn, 7.0f);
            drawSmallLabel (g, text, line.withTrimmedLeft (14), pt::warn);
        }

        if (p->mixIndex < 0)
        {
            g.setColour (pt::text3);
            g.setFont (pt::body());
            g.drawText ("No mix of their own: Live Room carries eight player mixes.", mixArea, Justification::centred, true);
        }
    }

    String getTooltip() override
    {
        auto* p = stage.player();

        if (p == nullptr)
            return {};

        const auto at = getMouseXYRelative();

        for (const auto& s : sockets)
            if (s.area.expanded (4).contains (at))
                return "Output " + String (s.channel + 1) + " alone: " + p->name + " hears the same sound in both ears. Click to choose it.";

        for (const auto& plate : plates)
            if (plate.area.contains (at))
                return "Outputs " + pairText (plate.code) + (plate.free ? String (": free.") : ": " + plate.who + ".")
                     + (plate.free || plate.who == p->name ? " Click: " + p->name + "'s headphones play here."
                                                           : " Choosing them for " + p->name + " too means both play there, added together.");

        if (offButton.contains (at) || offPlate.contains (at))
            return "Off: " + p->name + " hears nothing.";

        return {};
    }

    void mouseMove (const MouseEvent&) override   { setTip ({}, getTooltip()); }

    /** A click on a socket (that output alone), a plate (the pair) or Off: where the player's headphones play. */
    bool choose (int code)
    {
        auto* p = stage.player();

        if (p == nullptr || p->mixIndex < 0)
            return false;

        stage.mixer->chooseOutputFor (p->id, code);
        stage.refresh();
        fill();
        return true;
    }

    void mouseUp (const MouseEvent& e) override
    {
        const auto at = e.getPosition();

        for (const auto& s : sockets)
            if (s.area.expanded (4).contains (at))
                return (void) choose (s.channel);

        for (const auto& plate : plates)
            if (plate.area.contains (at))
                return (void) choose (plate.code);

        if (offButton.contains (at) || offPlate.contains (at))
            choose (-1);
    }

    StageTabs& stage;
};

//==============================================================================
/** THE BAND (Design/10 Revision C2 and E2, simple-band-4.png): one portrait card per player. Their colour, icon and name
    (a click opens their tab) and one status; per live instrument the chain in small; standby ones as a dim row with ▶ Live;
    one big Mute (every live instrument of theirs, for everyone); OUTPUT: the headphones' sockets and level (a fader with
    its meter); More me; the click. Help in hover tips only. */
class StageTabs::BandPage final : public Component
{
public:
    explicit BandPage (StageTabs& s)  : stage (s)
    {
        // nobody in the band (the owner, 2026-12-22): the page's middle says so, with the one next step
        addPlayer.text = "Add player";
        addPlayer.lit = true;
        addPlayer.onClick = [this] { stage.showTab (addTab); };
        ui::setHelp (addPlayer, "Add player", "Say what they play, then plug them in");
        addChildComponent (addPlayer);
    }

    pt::Button addPlayer;
    Rectangle<int> emptyArea;   // (the message's; none while anyone is in the band)

    void paint (Graphics& g) override
    {
        if (emptyArea.isEmpty())
            return;

        pt::drawLabel (g, "No players yet", emptyArea.withHeight (30), pt::text1, Justification::centred, pt::font (24.0f, ui::Weight::bold).withExtraKerningFactor (0.14f));
        g.setColour (pt::text2);
        g.setFont (pt::font (15.0f));
        g.drawText ("Add the first player: say what they play, then plug them in.", emptyArea.withTrimmedTop (42).withHeight (22), Justification::centred, true);

        // (Revision B: the pointer line to the strip below is gone: the guide's caption is on Add player itself, B6)
        // while the setup guide's Interface step is blocked, Add player is drawn outlined (still clickable), so the
        // caption is the brightest thing on screen
        if (addPlayer.lit == stage.guideQuietAdd)
        {
            addPlayer.lit = ! stage.guideQuietAdd;
            addPlayer.repaint();
        }
    }

    /** A player's headphone level: a vertical fader, -40 to +6 dB drawn evenly (lower squeezed into the bottom tenth), with the mix's meter. */
    class Fader final : public pt::Tipped
    {
    public:
        Fader()   { setRepaintsOnMouseActivity (true); }

        float value = 0.0f, meter = 0.0f;
        bool tooLoud = false;
        std::function<void (float)> onChange;
        Rectangle<int> slot, meters, scale, readout;

        static float positionOf (float db)   { return db >= -40.0f ? 0.1f + 0.9f * (jmin (6.0f, db) + 40.0f) / 46.0f : 0.1f * jmax (0.0f, db + 60.0f) / 20.0f; }
        static float dbAt (float pos)        { pos = jlimit (0.0f, 1.0f, pos); return pos >= 0.1f ? -40.0f + (pos - 0.1f) / 0.9f * 46.0f : -60.0f + pos / 0.1f * 20.0f; }

        void resized() override
        {
            auto r = getLocalBounds();
            const auto short_ = getHeight() < 130;   // (the Band card's compact section: a smaller read-out)
            readout = r.removeFromBottom (short_ ? 26 : 34);
            r.removeFromBottom (short_ ? 2 : 6);
            auto column = r.withSizeKeepingCentre (jmin (r.getWidth(), 92), r.getHeight());
            scale = column.removeFromLeft (28);
            slot = column.removeFromLeft (28).reduced (0, 6);
            column.removeFromLeft (8);
            meters = column.removeFromLeft (14).reduced (0, 6);
        }

        float yOf (float db) const   { return (float) slot.getBottom() - (float) slot.getHeight() * positionOf (db); }

        void paint (Graphics& g) override
        {
            const auto enabled = isEnabled();
            g.setFont (pt::numbers (11.0f));

            // the scale: 0 and -40 always, then -20, +6 and -10 where each has room (a short fader drops the middle ones
            // rather than print them over each other)
            Array<Rectangle<float>> drawn;
            g.setColour (pt::text3);

            for (const auto db : { 0, -40, -20, 6, -10 })
            {
                const auto at = Rectangle<float> ((float) scale.getX(), yOf ((float) db) - 7.0f, (float) scale.getWidth() - 4.0f, 14.0f);
                auto clear = true;

                for (const auto& d : drawn)
                    clear = clear && ! at.expanded (0.0f, 1.0f).intersects (d);

                if (! clear)
                    continue;

                drawn.add (at);
                g.drawText (db > 0 ? "+" + String (db) : String (db), at, Justification::centredRight, false);
            }

            g.setColour (pt::faderSlot);
            g.fillRoundedRectangle (slot.toFloat().withSizeKeepingCentre (4.0f, (float) slot.getHeight()), 2.0f);
            g.setColour (pt::tick);
            g.fillRect (Rectangle<float> ((float) slot.getX() + 4.0f, yOf (0.0f), (float) slot.getWidth() - 8.0f, 1.0f));
            const auto m = meters.toFloat();
            pt::drawMeter (g, m.withWidth (m.getWidth() * 0.5f - 1.5f), meter, true, -1.0f, ! enabled);
            pt::drawMeter (g, m.withLeft (m.getCentreX() + 1.5f), meter * 0.97f, true, -1.0f, ! enabled);
            const auto cap = Rectangle<float> ((float) slot.getWidth(), 16.0f).withCentre ({ (float) slot.getCentreX(), yOf (value) });
            pt::drawFaderCap (g, cap, isMouseOver() || dragging, enabled);
            pt::drawValue (g, ChannelStrip::decibels (value, false), "dB", readout, Justification::centred, pt::numbers (readout.getHeight() > 30 ? 24.0f : 18.0f, ui::Weight::medium),
                           ! enabled ? pt::textOff : tooLoud ? pt::warn : pt::text1);
        }

        void setValue (float db)   { if (! dragging && ! approximatelyEqual (db, value)) { value = db; repaint(); } }
        void setMeter (float position, bool loud)   { if (std::abs (position - meter) > 0.004f || loud != tooLoud) { meter = position; tooLoud = loud; repaint (meters.getUnion (readout)); } }

        void mouseDown (const MouseEvent& e) override
        {
            atDown = value;
            dragging = false;
            ignoreUnused (e);
        }

        void mouseDrag (const MouseEvent& e) override
        {
            if (! isEnabled())
                return;

            dragging = true;
            const auto pos = positionOf (atDown) - (float) e.getDistanceFromDragStartY() / (float) jmax (1, slot.getHeight()) * (e.mods.isShiftDown() ? 0.1f : 1.0f);
            move (std::round (dbAt (pos) * 10.0f) / 10.0f);
        }

        void mouseUp (const MouseEvent&) override   { dragging = false; repaint(); }
        void mouseDoubleClick (const MouseEvent&) override   { if (isEnabled()) move (0.0f); }

        void mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) override
        {
            if (isEnabled() && std::abs (w.deltaY) > 0.0f)
                move (jlimit (-60.0f, 6.0f, value + (w.deltaY > 0 ? 0.5f : -0.5f)));
        }

        void move (float db)
        {
            db = jlimit (-60.0f, 6.0f, db);

            if (approximatelyEqual (db, value))
                return;

            value = db;
            repaint();

            if (onChange != nullptr)
                onChange (db);
        }

    private:
        float atDown = 0.0f;
        bool dragging = false;
    };

    /** One player's card. */
    class Card final : public pt::Tipped
    {
    public:
        Card (StageTabs& s, int id)  : stage (s), playerId (id)
        {
            setRepaintsOnMouseActivity (true);
            fader.onChange = [this] (float db)
            {
                if (auto* p = player())
                    stage.engine.setMixLevelDb (*p, db);

                stage.refresh();
            };
            moreMe.lowest = -12.0f;
            moreMe.highest = 12.0f;
            moreMe.zeroDb = moreMe.restDb = 0.0f;
            moreMe.maxStep = 6.0f;
            moreMe.showValue = true;
            moreMe.onChange = [this] (float target)
            {
                if (const auto text = stage.mixer->setMoreMeOf (playerId, target); text.isNotEmpty())
                    stage.say (text);

                stage.refresh();
            };
            addAndMakeVisible (fader);
            addAndMakeVisible (moreMe);
        }

        StageTabs& stage;
        const int playerId;
        Fader fader;
        pt::Knob moreMe;
        struct Tile { int id = 0; Rectangle<int> area, pill; bool standby = false, tagged = false; };   // (tagged: LIVE, beside a standby one)
        std::vector<Tile> tiles;
        Rectangle<int> header, nameArea, tilesArea, muteButton, section, outputHalf, moreHalf, clickButton, pairArea;
        int tilesHeight = 0;   // (the band's tallest set of tiles: every card's are as tall)

        Member* player() const   { return stage.engine.find (playerId); }

        Array<Member*> live() const
        {
            Array<Member*> list;

            if (auto* p = player())
                for (auto* m : stage.groupOf (*p))
                    if (! m->standby)
                        list.add (m);

            return list;
        }

        static int liveTileHeight (int cardHeight)    { return cardHeight < 600 ? 70 : 84; }
        static int standbyTileHeight (int cardHeight) { return cardHeight < 600 ? 38 : 44; }

        int tilesNeeded (int cardHeight) const
        {
            auto h = 0;

            if (auto* p = player())
                for (auto* m : stage.groupOf (*p))
                    h += (m->standby ? standbyTileHeight (cardHeight) : liveTileHeight (cardHeight)) + 8;

            return jmax (0, h - 8);
        }

        void resized() override
        {
            auto r = getLocalBounds();
            const auto small = getHeight() < 600;
            // tight: the section under Mute would be too short for the knob over the click, so the head, Mute and the gaps
            // give it 20 pt (the whole band's cards are the same height, so they still line up; owner, 2026-12-18)
            const auto regularSection = getHeight() - (small ? 72 : 96) - tilesHeight - 3 * (small ? 10 : 14) - (small ? 42 : 54);
            const auto tight = small && regularSection < sectionNeeded;
            const auto gap = tight ? 8 : small ? 10 : 14;
            header = r.removeFromTop (tight ? 64 : small ? 72 : 96);
            nameArea = header.reduced (12, tight ? 6 : 10);
            auto body = r.reduced (small ? 10 : 14, 0).withTrimmedBottom (gap);
            tilesArea = body.removeFromTop (tilesHeight);
            body.removeFromTop (gap);
            muteButton = body.removeFromTop (tight ? 36 : small ? 42 : 54);
            body.removeFromTop (gap);
            section = body;
            tiles.clear();
            auto t = tilesArea;

            if (auto* p = player())
            {
                const auto group = stage.groupOf (*p);
                const auto needed = tilesNeeded (getHeight());
                t = t.withSizeKeepingCentre (t.getWidth(), jmin (t.getHeight(), needed));

                auto anyStandby = false;
                for (auto* m : group)
                    anyStandby = anyStandby || m->standby;

                for (auto* m : group)
                {
                    Tile tile;
                    tile.id = m->id;
                    tile.standby = m->standby;
                    tile.tagged = anyStandby && ! m->standby;
                    tile.area = t.removeFromTop (m->standby ? standbyTileHeight (getHeight()) : liveTileHeight (getHeight()));
                    tile.pill = m->standby ? tile.area.reduced (10, 0).removeFromRight (74).withSizeKeepingCentre (74, 24) : Rectangle<int>();
                    tiles.push_back (tile);
                    t.removeFromTop (8);
                }
            }

            // the section: OUTPUT | MORE ME. Stacked (the icon, MORE ME, the knob and its value, the click) when there is room
            // for a knob of at least 60 pt; else compact: the icon beside MORE ME on OUTPUT's row, a lower click (Design/10, G1)
            auto s = section.reduced (small ? 6 : 10, small ? 8 : 12);
            compact = s.getHeight() < 16 + 24 + 16 + 4 + knobNeeded + 24 + (small ? 8 + 40 : 16 + 52);
            outputHalf = s.removeFromLeft (s.getWidth() / 2);
            moreHalf = s;
            auto o = outputHalf;
            o.removeFromTop (16);   // OUTPUT
            pairArea = o.removeFromTop (compact ? 24 : 28);
            o.removeFromTop (compact ? 2 : 4);
            fader.setBounds (o);
            auto mh = moreHalf.reduced (6, 0);

            if (compact)
            {
                moreLabel = mh.removeFromTop (16);
                const auto w = jmin (moreLabel.getWidth(), 18 + 6 + 64);
                moreIcon = moreLabel.withSizeKeepingCentre (w, 16).removeFromLeft (18);
                moreLabel = moreLabel.withSizeKeepingCentre (w, 16).withTrimmedLeft (18 + 6);
                mh.removeFromTop (4);
                clickButton = mh.removeFromBottom (34);
                mh.removeFromBottom (6);
            }
            else
            {
                mh.removeFromTop (16);
                moreIcon = mh.removeFromTop (24);
                moreLabel = mh.removeFromTop (16);
                mh.removeFromTop (4);
                clickButton = mh.removeFromBottom (small ? 40 : 52);
                mh.removeFromBottom (small ? 8 : 16);
            }

            moreMe.setBounds (mh.withSizeKeepingCentre (jmin (mh.getWidth(), 110), jmin (mh.getHeight(), small ? 96 : 140)));
        }

        // the section's height for the stacked form: 16 + 24 + 16 + 4 (the head of More me), a knob of 60 and its value (24),
        // 8 and the click (40), and the section's own margins (2 x 8). Below it the compact form, whose knob is larger.
        static constexpr int knobNeeded = 60;
        static constexpr int sectionNeeded = 16 + 24 + 16 + 4 + knobNeeded + 24 + 8 + 40 + 2 * 8;
        bool compact = false;
        Rectangle<int> moreIcon, moreLabel;

        void fill()
        {
            auto* p = player();

            if (p == nullptr)
                return;

            const auto noMix = p->mixIndex < 0;
            const auto off = p->mixOutput < 0;
            fader.setValue (p->mixLevelDb);
            fader.setEnabled (! noMix);
            fader.setAlpha (off ? 0.45f : 1.0f);
            moreMe.setValue (std::round (stage.mixer->moreMeOf (p->id) * 10.0f) / 10.0f);
            moreMe.setEnabled (! noMix);
            moreMe.setAlpha (off ? 0.45f : 1.0f);
            fader.setTip ("Headphones", "How loud " + p->name + "'s headphones are, after all their channels. Double-click: 0 dB.");
            moreMe.setTip ("More me", p->name + "'s own channels, louder or softer than the rest of their mix (at most 6 dB a move).");
            repaint();
        }

        void tick()
        {
            if (auto* p = player())
                fader.setMeter (pt::meterAt (p->mixMeter), p->mixTooLoud);

            repaint (tilesArea);
        }

        /** The status: one dot and at most two words, the most urgent first; nothing when all is well. */
        std::pair<String, Colour> status() const
        {
            auto* p = player();

            if (p == nullptr)
                return {};

            auto& engine = stage.engine;

            if (needs::ears (engine, *p) == needs::Ears::notChosen)   return { "No headphones", pt::warn };
            if (needs::ears (engine, *p) != needs::Ears::fine)        return { "Hears nothing", pt::warn };

            for (auto* m : live())
                if (m->inputClipped)   return { "Clipped", pt::rec };

            for (auto* m : live())
                if (needs::whatIsWrong (engine, *m) == needs::Why::plugin)   return { "No plugin", pt::warn };

            for (auto* m : live())
                if (needs::isProblem (needs::whatIsWrong (engine, *m)))   return { needs::whatIsWrong (engine, *m) == needs::Why::input ? "No input" : "To fix", pt::warn };

            if (allMuted())         return { "Muted", pt::mute };
            if (p->mixTooLoud)      return { "Too loud", pt::warn };
            return {};
        }

        bool allMuted() const
        {
            const auto list = live();

            if (list.isEmpty())
                return false;

            for (auto* m : list)
                if (! m->muted)
                    return false;

            return true;
        }

        void paint (Graphics& g) override
        {
            auto* p = player();

            if (p == nullptr)
                return;

            auto& engine = stage.engine;
            const auto colour = stage.colourOf (*p);
            const auto small = getHeight() < 600;
            const auto narrow = getWidth() < 240;
            const auto box = getLocalBounds().toFloat();
            const auto mouse = getMouseXYRelative();
            const auto over = [&] (Rectangle<int> a) { return isMouseOver() && a.contains (mouse); };

            g.setColour (pt::bg3);
            g.fillRoundedRectangle (box, pt::cornerCard + 2.0f);
            {
                Graphics::ScopedSaveState save (g);
                Path clip;
                clip.addRoundedRectangle (box, pt::cornerCard + 2.0f);
                g.reduceClipRegion (clip);
                g.setGradientFill (ColourGradient (colour.withAlpha (0.20f), 0.0f, 0.0f, colour.withAlpha (0.0f), 0.0f, (float) header.getBottom() + 30.0f, false));
                g.fillRect (header.withBottom (header.getBottom() + 30));
                g.setColour (colour);
                g.fillRect (box.withHeight (3.0f));
            }

            g.setColour (pt::line);
            g.drawRoundedRectangle (box.reduced (0.5f), pt::cornerCard + 2.0f, 1.0f);

            // the head: icon, name, status, the way to their tab
            auto h = nameArea;
            const auto circleSize = small || narrow ? 44 : 56;
            const auto circle = h.removeFromLeft (circleSize).withSizeKeepingCentre (circleSize, circleSize).toFloat();
            g.setColour (pt::bg0.withAlpha (0.55f));
            g.fillEllipse (circle);
            g.setColour (colour.withAlpha (0.7f));
            g.drawEllipse (circle.reduced (1.0f), 1.5f);

            if (auto* shown = engine.find (stage.liveOf (p->id)))
                pt::drawIcon (g, pt::iconFor (*shown), circle.reduced (circleSize * 0.24f), stage.colourOf (*shown), 1.6f);

            h.removeFromLeft (narrow ? 10 : 16);
            pt::drawIcon (g, pt::Icon::chevronRight, h.removeFromRight (18).toFloat().withSizeKeepingCentre (14.0f, 14.0f), over (header) ? pt::text1 : pt::text3, 1.6f);
            const auto [words, statusColour] = status();
            const auto nameFont = pt::font (narrow ? 17.0f : small ? 19.0f : 23.0f, ui::Weight::bold).withExtraKerningFactor (0.10f);

            if (words.isEmpty())
            {
                pt::drawLabel (g, p->name, h, pt::text1, Justification::centredLeft, nameFont);
            }
            else
            {
                pt::drawLabel (g, p->name, h.removeFromTop (h.getHeight() / 2 + 4), pt::text1, Justification::bottomLeft, nameFont);
                auto line = h.withTrimmedTop (4).withHeight (18);
                drawDot (g, { (float) line.getX() + 5.0f, (float) line.getCentreY() }, statusColour, 9.0f);
                g.setColour (statusColour);
                g.setFont (pt::font (narrow ? 10.0f : 11.5f, ui::Weight::bold).withExtraKerningFactor (0.08f));
                g.drawFittedText (words.toUpperCase(), line.withTrimmedLeft (16), Justification::centredLeft, 1, 0.6f);
            }

            // the instruments: a live one's chain in small; a standby one dim, with ▶ Live
            for (const auto& tile : tiles)
                if (auto* m = engine.find (tile.id))
                    paintTile (g, tile, *m, over (tile.area), over (tile.pill));

            // Mute: every live instrument of theirs, for everyone
            {
                const auto muted = allMuted();
                const auto b = muteButton.toFloat();
                g.setColour (muted ? pt::mute : over (muteButton) ? pt::bg5 : pt::bg3.brighter (0.03f));
                g.fillRoundedRectangle (b, pt::cornerCard);
                g.setColour (muted ? pt::mute.brighter (0.2f) : pt::line2);
                g.drawRoundedRectangle (b.reduced (0.75f), pt::cornerCard, 1.5f);
                const auto text = muted ? String ("Muted") : String ("Mute");
                const auto font = pt::font (small ? 14.0f : 16.0f, ui::Weight::bold).withExtraKerningFactor (0.12f);
                auto in = muteButton.withSizeKeepingCentre (26 + 12 + pt::width (font, text.toUpperCase()), muteButton.getHeight());
                pt::drawIcon (g, pt::Icon::speakerMuted, in.removeFromLeft (26).toFloat().withSizeKeepingCentre (24.0f, 24.0f), muted ? pt::bg0 : pt::text1, 1.6f);
                in.removeFromLeft (12);
                pt::drawLabel (g, text, in, muted ? pt::bg0 : pt::text1, Justification::centredLeft, font);
            }

            // the section: OUTPUT (the headphones' sockets and level) | More me and the click
            g.setColour (Colour (0xff1c1c1c));
            g.fillRoundedRectangle (section.toFloat(), pt::cornerCard);
            g.setColour (pt::line);
            g.fillRect (Rectangle<int> (outputHalf.getRight(), section.getY() + 18, 1, section.getHeight() - 36));
            const auto mainMix = p->mixOutput < 0 && needs::hearsMainMix (engine, *p);   // (one pair of outputs: they hear the Main mix, not a fault)
            const auto off = p->mixOutput < 0 && ! mainMix;
            drawSmallLabel (g, "Output", outputHalf.withHeight (16), pt::text3, Justification::centred);
            {
                const auto pair = stage.outputPair (*p);
                const auto font = pt::numbers (narrow ? 13.0f : 15.0f, ui::Weight::bold);
                const auto words = pt::font (narrow ? 13.0f : 15.0f, ui::Weight::medium);
                const auto w = 24 + (mainMix ? 8 + pt::width (words, "Main mix") + 2 : off ? 0 : 8 + 16 + 4 + pt::width (font, pair));
                auto a = pairArea.withSizeKeepingCentre (jmin (pairArea.getWidth(), w), pairArea.getHeight());
                pt::drawIcon (g, off ? pt::Icon::headphonesOff : pt::Icon::headphones, a.removeFromLeft (24).toFloat().withSizeKeepingCentre (22.0f, 22.0f), off ? pt::warn : pt::text1, 1.6f);

                if (mainMix)
                {
                    a.removeFromLeft (8);
                    g.setColour (pt::text1);
                    g.setFont (words);
                    g.drawText ("Main mix", a, Justification::centredLeft, true);
                }
                else if (! off)
                {
                    a.removeFromLeft (8);
                    const auto connected = engine.outputChoices().contains (p->mixOutput);
                    pt::drawIcon (g, pt::Icon::socket, a.removeFromLeft (16).toFloat().withSizeKeepingCentre (14.0f, 14.0f), connected ? pt::text2 : pt::warn, 1.5f);
                    a.removeFromLeft (4);
                    pt::drawLabel (g, pair, a, connected ? pt::text1 : pt::warn, Justification::centredLeft, font);
                }
            }

            const auto offAlpha = p->mixOutput < 0 ? 0.45f : 1.0f;   // (More me acts on their own mix: dim while there is none, one pair too)
            const auto iconSize = compact ? 16.0f : 22.0f;
            pt::drawIcon (g, pt::Icon::moreMe, moreIcon.toFloat().withSizeKeepingCentre (iconSize, iconSize), pt::text1.withMultipliedAlpha (offAlpha), compact ? 1.4f : 1.6f);
            drawSmallLabel (g, "More me", moreLabel, pt::text3.withMultipliedAlpha (offAlpha), compact ? Justification::centredLeft : Justification::centred);

            // the click
            {
                const auto on = p->mixClick;
                const auto b = clickButton.toFloat();
                g.setColour (over (clickButton) ? pt::bg5 : pt::bg4);
                g.fillRoundedRectangle (b, pt::cornerControl);
                g.setColour ((on ? pt::text2 : pt::line2).withMultipliedAlpha (offAlpha));
                g.drawRoundedRectangle (b.reduced (0.75f), pt::cornerControl, 1.5f);
                auto in = clickButton.withSizeKeepingCentre (46, clickButton.getHeight());
                pt::drawIcon (g, pt::Icon::metronome, in.removeFromLeft (24).toFloat().withSizeKeepingCentre (22.0f, 22.0f), pt::text1.withMultipliedAlpha (offAlpha), 1.6f);
                drawDot (g, in.withTrimmedLeft (10).toFloat().getCentre(), on ? pt::ok : pt::textOff, 8.0f);
            }
        }

        void paintTile (Graphics& g, const Tile& tile, const Member& m, bool over, bool overPill)
        {
            auto& engine = stage.engine;
            const auto box = tile.area.toFloat();
            g.setColour (over && ! overPill ? pt::bg5 : tile.standby ? pt::bg3.brighter (0.02f) : pt::bg4);
            g.fillRoundedRectangle (box, pt::cornerCard);
            g.setColour (pt::line);
            g.drawRoundedRectangle (box.reduced (0.5f), pt::cornerCard, 1.0f);
            auto r = tile.area.reduced (12, 0);
            const auto nameFont = pt::font (13.5f, ui::Weight::medium);

            if (tile.standby)
            {
                pt::drawIcon (g, pt::iconFor (m), r.removeFromLeft (18).toFloat().withSizeKeepingCentre (17.0f, 17.0f), stage.colourOf (m).withAlpha (0.55f), 1.5f);
                r.removeFromLeft (10);
                g.setColour (pt::text3);
                g.setFont (nameFont);
                g.drawText (engine.instrumentName (m), r.withTrimmedRight (tile.pill.getWidth() + 8), Justification::centredLeft, true);
                drawUseButton (g, tile.pill, overPill);
                return;
            }

            // its name
            auto top = r.removeFromTop (r.getHeight() * 2 / 5).withTrimmedTop (4);
            if (tile.tagged)
                drawLiveTag (g, top.removeFromRight (liveTagWidth));
            pt::drawIcon (g, pt::iconFor (m), top.removeFromLeft (18).toFloat().withSizeKeepingCentre (17.0f, 17.0f), stage.colourOf (m), 1.5f);
            top.removeFromLeft (10);
            g.setColour (pt::text1);
            g.setFont (nameFont);
            g.drawText (engine.instrumentName (m), top, Justification::centredLeft, true);

            // the chain in small: the input (socket, number, meter) > the amp, DI, the plugin or ? > the speakers and the headphones
            auto row = r.withTrimmedBottom (8);
            const auto cy = (float) row.getCentreY();
            const auto midi = stage.midiPlayed (m);
            auto in = row.removeFromLeft (midi ? 28 : 50);
            pt::drawIcon (g, midi ? pt::Icon::midi : pt::Icon::socket, in.removeFromLeft (20).toFloat().withSizeKeepingCentre (18.0f, 18.0f), pt::text2, 1.5f);

            if (! midi)
            {
                in.removeFromLeft (6);
                const auto number = inputNumber (engine, m);
                g.setColour (number.isEmpty() ? pt::warn : pt::text1);
                g.setFont (pt::numbers (15.0f, ui::Weight::medium));
                g.drawText (number.isEmpty() ? String::fromUTF8 ("\xe2\x80\x93") : number, in.removeFromLeft (14), Justification::centredLeft, false);
            }

            auto meter = row.removeFromLeft (6).withSizeKeepingCentre (5, 24).toFloat();
            pt::drawMeter (g, meter, pt::meterAt (midi ? m.sendLevel : m.inputLevel), true);

            if (! midi)
                drawDot (g, { meter.getCentreX(), meter.getY() - 6.0f }, m.inputClipped ? pt::meterClip : pt::rec.withAlpha (0.25f), 7.0f);

            auto ends = row.removeFromRight (20);
            const auto off = player() != nullptr && player()->mixOutput < 0 && ! needs::hearsMainMix (stage.engine, *player());
            pt::drawIcon (g, pt::Icon::speaker, ends.withHeight (ends.getHeight() / 2).toFloat().withSizeKeepingCentre (14.0f, 16.0f), pt::text2, 1.4f);
            pt::drawIcon (g, off ? pt::Icon::headphonesOff : pt::Icon::headphones, ends.withTrimmedTop (ends.getHeight() / 2).toFloat().withSizeKeepingCentre (16.0f, 16.0f), off ? pt::warn : pt::text2, 1.4f);
            row.removeFromRight (6);
            row.removeFromLeft (6);
            const auto wire = [&] (float x1, float x2) { g.setColour (pt::text3.withAlpha (0.7f)); g.fillRect (Rectangle<float> (x1, cy - 0.75f, jmax (0.0f, x2 - x1), 1.5f)); };
            const auto noSound = ! m.plugin && ! needs::isDirect (m);
            const auto hasBlock = m.plugin || noSound || stage.canDI (m);

            // its effects after the amp (or the input), in small: an icon each, dim when off (Design/10 Revision F)
            const auto effects = stage.effectsOffered (m) ? (int) m.effects.size() : 0;
            const auto fxStep = 18;
            const auto blockW = hasBlock ? jmin (row.getWidth() - 20 - effects * fxStep, 48) : 0;
            auto group = row.withSizeKeepingCentre (jmin (row.getWidth() - 12, blockW + effects * fxStep + (hasBlock && effects > 0 ? 4 : 0)), 34);
            wire ((float) row.getX(), (float) group.getX());
            wire ((float) group.getRight(), (float) row.getRight());
            const auto block = group.removeFromLeft (blockW);

            if (effects > 0)
            {
                group.removeFromLeft (hasBlock ? 4 : 0);

                for (const auto& e : m.effects)
                {
                    const auto cell = group.removeFromLeft (fxStep).toFloat();
                    pt::drawIcon (g, pt::iconForEffect (e.description), cell.withSizeKeepingCentre (14.0f, 14.0f),
                                  e.error.isNotEmpty() ? pt::warn : e.on ? pt::text2 : pt::textOff, 1.3f);
                }
            }

            if (! hasBlock)   // (a microphone with nothing after it: the wire runs straight on)
                return;

            const auto b = block.toFloat();

            if (noSound)
            {
                Path outline;
                outline.addRoundedRectangle (b.reduced (0.75f), 5.0f);
                const float dashes[] { 4.0f, 3.0f };
                PathStrokeType (1.5f).createDashedStroke (outline, outline, dashes, 2);
                g.setColour (pt::warn);
                g.fillPath (outline);
                pt::drawLabel (g, "?", block, pt::warn, Justification::centred, pt::font (15.0f, ui::Weight::bold));
                return;
            }

            g.setColour (pt::bg2);
            g.fillRoundedRectangle (b, 5.0f);
            g.setColour (pt::line2);
            g.drawRoundedRectangle (b.reduced (0.5f), 5.0f, 1.0f);

            if (! m.plugin)
                pt::drawLabel (g, "DI", block, pt::text1, Justification::centred, pt::font (12.5f, ui::Weight::bold).withExtraKerningFactor (0.10f));
            else
                pt::drawIcon (g, (m.type == InstrumentType::guitar || m.type == InstrumentType::bass) && ! m.isInstrumentPlugin() ? pt::Icon::amp : pt::Icon::module,
                              b.withSizeKeepingCentre (22.0f, 22.0f), pt::text1, 1.5f);
        }

        String getTooltip() override
        {
            auto* p = player();

            if (p == nullptr)
                return {};

            const auto at = getMouseXYRelative();
            auto& engine = stage.engine;

            if (header.contains (at))
            {
                const auto reason = stage.warningReason (*p);
                return (reason.isNotEmpty() ? reason + " " : String()) + "Click: " + p->name + "'s tab, with everything of theirs.";
            }

            for (const auto& tile : tiles)
                if (tile.area.contains (at))
                    if (auto* m = engine.find (tile.id))
                    {
                        if (tile.pill.contains (at))
                            return "Use this: " + p->name + " is heard on the " + needs::instrumentWords (engine, *m) + "; the one live now goes on standby.";

                        if (tile.standby)
                            return "On standby: loaded and silent.";

                        const auto what = needs::instrumentWords (engine, *m);
                        auto sound = m->plugin ? m->plugin->name : needs::isDirect (*m) ? String ("DI: as it comes in, no amp") : String ("No plugin: no sound yet");

                        if (stage.effectsOffered (*m))
                            for (const auto& e : m->effects)
                                sound << " > " << e.description.name << (e.on ? "" : " (off)");

                        return engine.instrumentName (*m) + (stage.midiPlayed (*m) ? String (", played over MIDI") : m->inputChannel >= 0 ? " on " + engine.inputName (m->inputChannel) : String (", no input")) + " > " + sound
                             + " > the speakers and " + p->name + "'s headphones." + (m->inputClipped ? " Clipped: turn the gain on the interface down a little." : String()) + " Click: " + what + "'s chain.";
                    }

            if (muteButton.contains (at))
                return allMuted() ? "Muted for everyone. Click to unmute." : "Mute " + p->name + " for everyone: nobody hears their live instruments, in the room or in any headphones.";

            if (pairArea.contains (at) || outputHalf.withHeight (16).contains (at))
                return p->mixOutput < 0 && needs::hearsMainMix (engine, *p) ? p->name + " hears the Main mix with everyone: this audio device has one pair of outputs."
                     : p->mixOutput < 0 ? "No headphones chosen: " + p->name + " hears nothing. Choose them on " + p->name + "'s tab (OUTPUT)."
                                        : p->name + "'s headphones play from outputs " + stage.outputPair (*p) + ".";

            if (clickButton.contains (at))
                return String ("Hears the click: whether ") + p->name + " hears the click when the band's click is on (K). " + (p->mixClick ? "On." : "Off.");

            if (moreHalf.contains (at))
                return p->name + "'s own channels, louder or softer than the rest of their mix.";

            return {};
        }

        void mouseMove (const MouseEvent&) override   { setTip ({}, getTooltip()); }

        void mouseUp (const MouseEvent& e) override
        {
            auto* p = player();

            if (p == nullptr || e.mouseWasDraggedSinceMouseDown())
                return;

            const auto at = e.getPosition();

            if (header.contains (at))
                return stage.showTab (p->id);

            for (const auto& tile : tiles)
                if (tile.area.contains (at))
                {
                    if (tile.pill.contains (at))
                        return stage.setState (tile.id, true);

                    stage.chooseInstrument (tile.id);
                    return stage.showPage (Page::input);
                }

            if (muteButton.contains (at))
                return stage.toggleBandMute (p->id);

            if (clickButton.contains (at) && p->mixIndex >= 0)
            {
                stage.engine.setMixClick (*p, ! p->mixClick);
                stage.refresh();
                repaint();
            }
        }
    };

    OwnedArray<Card> cards;
    String shownIds;

    void fill()
    {
        String ids;

        for (auto* p : stage.players())
            ids << p->id << ":" << stage.groupOf (*p).size() << ",";

        if (ids != shownIds)
        {
            shownIds = ids;
            cards.clear();

            for (auto* p : stage.players())
                addAndMakeVisible (cards.add (new Card (stage, p->id)));

            resized();
        }

        for (auto* c : cards)
            c->fill();
    }

    void tick()
    {
        if (isVisible())
            for (auto* c : cards)
                c->tick();
    }

    Card* cardOf (int playerId) const
    {
        for (auto* c : cards)
            if (c->playerId == playerId)
                return c;

        return nullptr;
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (24, 0).withTrimmedBottom (20).withTrimmedTop (4);
        const auto n = cards.size();
        emptyArea = n == 0 ? getLocalBounds().withSizeKeepingCentre (jmin (560, r.getWidth()), 172) : Rectangle<int>();
        addPlayer.setVisible (n == 0);
        addPlayer.setBounds (emptyArea.withTrimmedTop (92).withHeight (44).withSizeKeepingCentre (200, 44));
        repaint();

        if (n == 0)
            return;

        const auto perRow = n <= 6 ? n : (n + 1) / 2;
        const auto rows = (n + perRow - 1) / perRow;
        const auto gap = n <= 4 ? 20 : 12;
        const auto w = jmin (420, (r.getWidth() - gap * (perRow - 1)) / perRow);
        const auto h = (r.getHeight() - gap * (rows - 1)) / rows;
        const auto total = w * perRow + gap * (perRow - 1);
        auto x0 = r.getX() + (r.getWidth() - total) / 2;

        // every card's instruments take as much room as the most any player needs, so their Mute buttons and faders line up
        auto tiles = 0;

        for (auto* c : cards)
            tiles = jmax (tiles, c->tilesNeeded (h));

        for (int i = 0; i < n; ++i)
        {
            auto* c = cards[i];
            c->tilesHeight = tiles;
            c->setBounds (x0 + (i % perRow) * (w + gap), r.getY() + (i / perRow) * (h + gap), w, h);
        }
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
        pt::drawLabel (g, main ? "Speakers output" : "Hears through", head, pt::text1);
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
        cancel.onClick = [this] { stage.showTab (stage.players().isEmpty() ? bandTab : stage.players().getLast()->id); };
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
    sceneBar = std::make_unique<SceneBar> (*this);
    footer = std::make_unique<Footer> (*this);

    for (auto* c : std::initializer_list<Component*> { tabRow.get(), pageRow.get(), sceneBar.get(), footer.get() })
        addAndMakeVisible (c);

    mixer = std::make_unique<MixerPanel> (engine);
    addChildComponent (*mixer);
    mixer->onShowOnStage = [this] (int channelId) { select (channelId); };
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
        s.onPluginChosen = [this] (int)   // (the list closes on a choice, at once: "is loading" in the plugin's place, drawn before the plugin is made: Engine::assignPlugin)
        {
            if (screen == nullptr || screen->sidebar->currentPage() != GearSidebar::Page::plugins)
                return;

            screen->sidebar->showPlayer();
            screen->showSound (true);
            refresh();
        };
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

    chain = std::make_unique<ChainView> (*this);
    effectPage = std::make_unique<EffectPage> (*this);
    addChildComponent (*effectPage);
    chooserPage = std::make_unique<ChooserPage> (*this);
    addChildComponent (*chooserPage);
    inputPage = std::make_unique<InputPage> (*this);
    headphonesPanel = std::make_unique<HeadphonesPanel> (*this);
    outputPage = std::make_unique<OutputPage> (*this);
    bandPage = std::make_unique<BandPage> (*this);
    addPage = std::make_unique<AddPage> (*this);

    for (auto* c : std::initializer_list<Component*> { chain.get(), inputPage.get(), headphonesPanel.get(), outputPage.get(), bandPage.get(), addPage.get() })
        addChildComponent (c);

    picker = std::make_unique<ChannelControls> (hidden, engine, [this] { return engine.find (menuTarget); });

    // an effect's plugin is about to go: its editor goes first, wherever it is (the Stage's place, its own window)
    engine.onEffectGoing = [safe = SafePointer<StageTabs> (this), &editors = engine.editors] (int, int id)
    {
        if (safe != nullptr && safe->effectPage != nullptr)
            safe->effectPage->going (id);

        editors.releaseChainEffect (id);
    };
    engine.editors.onChainWindowClosed = [safe = SafePointer<StageTabs> (this)] { if (safe != nullptr) safe->refresh(); };

    refresh();
}

StageTabs::~StageTabs()
{
    engine.onEffectGoing = [&editors = engine.editors] (int, int id) { editors.releaseChainEffect (id); };
    engine.editors.onChainWindowClosed = nullptr;
    effectPage.reset();   // (its place gives its effect back)
    bandPage.reset();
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

    closeChooser (false);
    tab = id;

    if (tab == mainTab && (page == Page::input || page == Page::plugins))
        page = Page::mix;
    else if (tab > 0)
        page = playerPage;

    if (tab > 0 && page == Page::mix)   // (a player's mix is in their Output block's panel)
        page = Page::output;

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

    if (tab == addTab || tab == bandTab)
        return;

    if (tab > 0 && p == Page::mix)
        p = Page::output;

    if (p == Page::effect && shownEffect() == nullptr)
        p = Page::plugins;

    closeChooser (false);   // (another block clicked while choosing: that block)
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

void StageTabs::showEffect (int id)
{
    auto* m = instrument();

    if (m == nullptr || m->effect (id) == nullptr)
        return;

    effectId = id;
    showPage (Page::effect);
}

void StageTabs::chooseInstrument (int memberId)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    const auto owner = m->ownerId != 0 ? m->ownerId : m->id;

    if (choosing >= 0 && choosingFor != m->id)
        closeChooser (false);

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

bool StageTabs::midiPlayed (const Member& m) const
{
    return ! m.hearsModule() && (m.isInstrumentPlugin() || ((m.type == InstrumentType::drums || m.type == InstrumentType::keys) && ! m.plugin && m.inputChannel < 0));
}

bool StageTabs::canDI (const Member& m) const
{
    return (m.type == InstrumentType::guitar || m.type == InstrumentType::bass) && ! m.source && ! m.isInstrumentPlugin();
}

String StageTabs::outputPair (const Member& p) const   { return pairText (p.mixOutput); }

void StageTabs::setDI (int memberId, bool di)
{
    // DI is no plugin (needs::isDirect): Engine::choosePlugin with none keeps the outgoing plugin's settings in Member::kept,
    // most recent first; AMP chooses that plugin again, and choosePlugin hands it back its settings. Nothing kept: the list.
    auto* m = engine.find (memberId);

    if (m == nullptr || ! canDI (*m))
        return;

    if (recording())
        return say (words::notWhileRecording);

    if (di)
    {
        if (m->plugin)
            engine.choosePlugin (*m, nullptr);
    }
    else if (! m->plugin)
    {
        if (! m->kept.empty())
        {
            const auto wanted = m->kept.front().plugin;
            engine.choosePlugin (*m, &wanted);
        }
        else
        {
            chooseInstrument (memberId);
            showPage (Page::plugins);
            screen->showPluginList();
        }
    }

    refresh();
}

void StageTabs::toggleBandMute (int playerId)
{
    auto* p = engine.find (playerId);

    if (p == nullptr)
        return;

    Array<Member*> live;

    for (auto* m : groupOf (*p))
        if (! m->standby)
            live.add (m);

    auto all = ! live.isEmpty();

    for (auto* m : live)
        all = all && m->muted;

    for (auto* m : live)
        engine.setMuted (*m, ! all);

    say (all ? String() : p->name + " muted for everyone: nobody hears them, in any mix.");
    refresh();
}

void StageTabs::renameInstrument (int memberId)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    auto* window = new AlertWindow ("Rename " + engine.instrumentName (*m), "What it is called on its chip, its strips and the phones. Empty: the usual name.", MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", m->label);
    window->addButton ("Rename", 1, KeyPress (KeyPress::returnKey));
    window->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    window->enterModalState (true, ModalCallbackFunction::create ([safe = SafePointer<StageTabs> (this), memberId, window] (int result)
    {
        if (safe != nullptr && result == 1)
            if (auto* c = safe->engine.find (memberId))
            {
                safe->engine.setInstrumentName (*c, window->getTextEditorContents ("name").trim().substring (0, 40));
                safe->refresh();
            }
    }), true);
}

void StageTabs::showAdvanced (Component* target)
{
    // what a player's tab no longer shows (Design/10 Revision E3), in one menu
    auto* p = player();
    auto* m = instrument();

    if (p == nullptr || m == nullptr)
        return;

    enum { renamePlayerItem = 1, renameItem, liveItem, standbyItem, monitorItem, padsItem, pedalItem, moduleItem, keepItem, removeItem, removePlayerItem };
    const auto taking = recording();
    const auto name = engine.instrumentName (*m);
    PopupMenu menu;
    menu.addSectionHeader (p->name);
    menu.addItem (renamePlayerItem, "Rename " + p->name + "...");
    menu.addItem (keepItem, engine.isSaved (*p) ? "Keep a copy of " + p->name + " again" : "Keep a copy of " + p->name + " for later");
    menu.addSectionHeader (name);
    menu.addItem (renameItem, "Rename " + name + "...");

    if (m->type != InstrumentType::vocals)
    {
        if (m->standby)   menu.addItem (liveItem, "Make live", ! taking);
        else              menu.addItem (standbyItem, "Put on standby", ! taking);
    }

    if (midiPlayed (*m) || m->type == InstrumentType::drums)
        menu.addItem (monitorItem, "MIDI monitor...");

    if (m->type == InstrumentType::drums && isSuperior (*m))
    {
        menu.addItem (padsItem, "Drum pads...");
        menu.addItem (pedalItem, "Hi-hat pedal...");
    }

    if (m->type == InstrumentType::drums && m->plugin)
        menu.addItem (moduleItem, "Kit module's own sound", ! taking, m->moduleSound);

    menu.addSeparator();

    if (m->ownerId != 0)
        menu.addItem (removeItem, "Remove " + name + "...", ! taking);

    menu.addItem (removePlayerItem, "Remove " + p->name + " from the band...", ! taking);
    lastMenu.clear();

    for (PopupMenu::MenuItemIterator it (menu); it.next();)
        if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
            lastMenu.add (item.text);

    if (target == nullptr)
        return;

    const auto playerId = p->id, id = m->id;
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target).withTargetScreenArea (Rectangle<int> (1, 1).withPosition (Desktop::getMousePosition())),
                        [safe = SafePointer<StageTabs> (this), playerId, id, target = SafePointer<Component> (target)] (int chosen)
    {
        if (safe == nullptr || chosen <= 0)
            return;

        auto& s = *safe;

        switch (chosen)
        {
            case renamePlayerItem:  s.renamePlayer (playerId); break;
            case renameItem:        s.renameInstrument (id); break;
            case liveItem:          s.setState (id, true); break;
            case standbyItem:       s.setState (id, false); break;
            case monitorItem:       if (s.onMidiMonitor != nullptr) s.onMidiMonitor (target.getComponent()); break;
            case padsItem:          if (s.onDrumNotes != nullptr) s.onDrumNotes (id); break;
            case pedalItem:         if (s.onHatPedal != nullptr) s.onHatPedal(); break;
            case moduleItem:        if (auto* c = s.engine.find (id)) { s.engine.setModuleSound (*c, ! c->moduleSound); s.refresh(); } break;
            case keepItem:
                s.engine.saveMember (playerId);

                if (auto* o = s.engine.find (playerId))
                    s.say (o->name + " is kept: Add player brings them back as they are now.");
                break;
            case removeItem:        s.askToRemove (id); break;
            case removePlayerItem:  s.askToRemove (playerId); break;
            default: break;
        }
    });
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
    Array<int> ids { bandTab, mainTab };
    ids.addArray (playersInOrder());
    const auto at = jmax (0, ids.indexOf (tab));
    showTab (ids[(at + direction + ids.size()) % ids.size()]);
}


//==============================================================================
String StageTabs::structure() const
{
    String text;

    for (auto* m : engine.members)
    {
        text << m->id << ":" << m->ownerId << ":" << (int) m->standby << ":" << (int) m->muted << ":" << m->name << ":" << engine.instrumentName (*m) << ":";

        for (auto& e : m->effects)
            text << e.id << (e.on ? "+" : "-") << (int) e.loading << (int) e.error.isNotEmpty() << ".";

        text << ",";
    }

    return text + "|" + String (tab) + "|" + String ((int) page);
}

void StageTabs::update()
{
    stale = false;

    if (tab > 0 && engine.find (tab) == nullptr)   // (the player shown is gone: a phone took them out, or a scene did)
    {
        if (tabName.isNotEmpty())
            say (tabName + " is not in the band now.");

        tab = engine.members.isEmpty() ? bandTab : mainTab, page = Page::mix;   // (the last one gone: the Band says what to do next)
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

    if (tab == mainTab)
        pageRow->level.setValue (engine.masterDb);

    sceneBar->fill();
    footer->layout();

    if (changed)
        layoutPages();

    if (tab > 0 && page == Page::effect && shownEffect() == nullptr)   // (removed, by a scene or a phone: the amp)
        layoutPages();

    if (choosing >= 0)   // (the chooser stays only while what it was opened for still stands: a take, a phone or a scene may change that)
    {
        auto* m = instrument();
        const auto stands = tab > 0 && m != nullptr && m->id == choosingFor && effectsOffered (*m) && ! effectsLocked()
                         && (choosing == 0 ? (int) m->effects.size() < Member::mostEffects : m->effect (choosing) != nullptr);

        if (! stands)
        {
            if (m != nullptr && m->id == choosingFor && effectsLocked())
                say ("Not while recording: effects are added and changed between takes.");

            closeChooser();
        }
    }

    if (inputPage->isVisible())        inputPage->fill();
    if (pluginsPage->isVisible())      pluginsPage->fill();
    if (effectPage->isVisible())       effectPage->fill();
    if (chooserPage->isVisible())      chooserPage->fill();
    if (outputPage->isVisible())       outputPage->fill();
    if (headphonesPanel->isVisible())  headphonesPanel->fill();
    if (bandPage->isVisible())         bandPage->fill();

    if (tab > 0 && chain->shape() != chain->shownShape)   // (an effect added, removed or moved: the column and the join)
        layoutPages();

    chain->repaint();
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

    chain->tick();
    inputPage->tick();
    outputPage->tick();
    headphonesPanel->tick();

    if (ticks % 3 == 0)   // the meters on the tabs, chips and cards
    {
        tabRow->repaint();
        pageRow->repaint();
        bandPage->tick();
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
    r.removeFromBottom (bottomReserve);   // (the setup strip, docked above the footer: MainComponent places it)
    tabRow->setBounds (r.removeFromTop (pt::tabsHeight));
    tabRow->layout();
    contentArea = r;
    layoutPages();
}

void StageTabs::layoutPages()
{
    // the page row is as tall as the tab needs (a player's and the Band's: one line), then what the tab shows
    auto r = contentArea;
    pageRow->setBounds (r.removeFromTop (PageRow::heightFor (tab)));
    const auto player = tab > 0;

    if (player && page == Page::effect && shownEffect() == nullptr)   // (that effect is gone, or another instrument is chosen)
        page = playerPage = Page::plugins;

    const auto playerPage = page == Page::mix ? Page::output : page;
    const auto chooser = player && choosing >= 0;   // (the effect chooser stands in the window, over what it showed)
    const auto shown = player && ! chooser;
    chain->setVisible (player);
    inputPage->setVisible (shown && playerPage == Page::input);
    pluginsPage->setVisible (shown && playerPage == Page::plugins);
    effectPage->setVisible (shown && playerPage == Page::effect);
    headphonesPanel->setVisible (shown && playerPage == Page::output);
    chooserPage->setVisible (chooser);
    mixer->setVisible ((shown && playerPage == Page::output) || (tab == mainTab && page == Page::mix));
    outputPage->setVisible (tab == mainTab && page == Page::output);
    bandPage->setVisible (tab == bandTab);
    addPage->setVisible (tab == addTab);
    mixer->setHeadphonesPanel (player);

    if (player)
    {
        // the chain down a column at the left, the chosen block's window filling the rest (Design/mockups/chain-left.html:
        // 236 pt of column at 1440 wide, 220 under 1400), the block joined to the window like a tab
        auto body = r.reduced (24, 0).withTrimmedBottom (16);
        const auto columnWidth = getWidth() < 1400 ? 220 : 236;
        chainArea = body.removeFromLeft (columnWidth);
        detailArea = body;
        chain->setBounds (chainArea);
        chain->layout();
        const auto join = chain->join() + (chainArea.getY() - detailArea.getY());
        inputPage->joined = pluginsPage->joined = effectPage->joined = headphonesPanel->joined = chooserPage->joined = join;

        for (auto* c : std::initializer_list<Component*> { inputPage.get(), pluginsPage.get(), effectPage.get(), headphonesPanel.get(), chooserPage.get() })
        {
            c->setBounds (detailArea);
            c->repaint();
        }

        headphonesPanel->resized();
        mixer->setBounds (headphonesPanel->mixArea + detailArea.getPosition());
        mixer->toFront (false);
    }
    else
    {
        r.removeFromTop (8);

        for (auto* c : std::initializer_list<Component*> { mixer.get(), outputPage.get(), addPage.get() })
            c->setBounds (r);

        bandPage->setBounds (contentArea.withTrimmedTop (PageRow::heightFor (tab)));
    }

    if (inputPage->isVisible())        inputPage->fill();
    if (pluginsPage->isVisible())      pluginsPage->fill();
    if (effectPage->isVisible())       effectPage->fill();
    if (outputPage->isVisible())       outputPage->fill();
    if (headphonesPanel->isVisible())  headphonesPanel->fill();
    if (addPage->isVisible())          addPage->fill();
    if (bandPage->isVisible())         bandPage->fill();

    pageRow->layout();
    chain->repaint();
}

//==============================================================================
String StageTabs::idleHelp() const
{
    if (engine.members.isEmpty())
        return "Add the first player with + Add player, at the right of the tabs.";

    if (tab == bandTab)
        return "Hover for what it does. Click a name for the rest.";

    if (tab == mainTab)
        return page == Page::mix ? "Main mix: what the room hears. The level of each channel here does not change anyone's headphones."
                                 : "Where the room's speakers are plugged in, and the last level before them.";

    if (tab == addTab)
        return "Choose what they play.";

    return "Click a block to open it on the right. Hover for what it does.";
}

bool StageTabs::pluginMayShow() const   { return isVisible() && pluginsPage->isVisible(); }

//==============================================================================
bool StageTabs::effectsLocked() const   { return recording() || ! engine.effectChangesAllowed(); }
bool StageTabs::effectsOffered (const Member& m) const   { return engine.effectsHeard (m); }

Member::Effect* StageTabs::shownEffect() const
{
    auto* m = instrument();
    return m != nullptr && effectId != 0 && effectsOffered (*m) ? m->effect (effectId) : nullptr;
}

String StageTabs::effectWords (const Member::Effect& e) const   { return e.description.name; }

void StageTabs::showEffectChooser (int replacing)
{
    auto* m = instrument();

    if (m == nullptr || ! effectsOffered (*m))
        return;

    if (effectsLocked())
        return say ("Not while recording: effects are added and changed between takes.");

    if (replacing == 0 && (int) m->effects.size() >= Member::mostEffects)
        return say ("At most " + String (Member::mostEffects) + " effects on one instrument.");

    if (replacing != 0 && m->effect (replacing) == nullptr)
        return;

    // in the window at the right, in place of what it shows (which comes back on Escape): ChooserPage
    choosing = replacing;
    choosingFor = m->id;
    afterPick.clear();
    layoutPages();
    chooserPage->open();
    chain->repaint();
}

void StageTabs::closeChooser (bool relayout)
{
    if (choosing < 0)
        return;

    choosing = -1;
    choosingFor = 0;

    if (chooserPage->field.hasKeyboardFocus (false))
        grabKeyboardFocus();

    if (relayout)
    {
        layoutPages();
        update();
    }
}

void StageTabs::chooseEffect (const PluginDescription& d)
{
    auto* m = instrument();
    const auto replacing = choosing;

    if (m == nullptr || replacing < 0)
        return;

    // the one it would change, chosen again: nothing changes (its settings would go), the chooser goes
    if (auto* e = replacing > 0 ? m->effect (replacing) : nullptr; e != nullptr && isSamePlugin (e->description, d))
    {
        closeChooser (false);
        showEffect (replacing);
        return;
    }

    // the chooser goes first, so the new effect's window, saying it is loading, is what is drawn next (the plugin is
    // made 60 ms later: Engine::addEffect)
    closeChooser (false);
    addChosenEffect (d, replacing);

    if (chooserPage->isVisible())   // (refused: what was shown, and the line says why)
        layoutPages();

    if (choosing < 0 && effectPage->isVisible())
        afterPick = effectPage->stateNow() == EffectPage::State::loading ? "loading" : String ((int) effectPage->stateNow());
}

void StageTabs::addChosenEffect (const PluginDescription& d, int replacing)
{
    auto* m = instrument();

    if (m == nullptr)
        return;

    const auto at = replacing != 0 ? m->effectIndex (replacing) : -1;

    if (replacing != 0 && at < 0)
        return;

    const auto id = engine.addEffect (*m, d, at);

    if (id == 0)
    {
        say (effectsLocked() ? String ("Not while recording: effects are added and changed between takes.")
                             : (int) m->effects.size() >= Member::mostEffects ? "At most " + String (Member::mostEffects) + " effects on one instrument."
                                                                             : d.name + " could not be added.");
        return;
    }

    if (replacing != 0)
        engine.removeEffect (*m, replacing);

    showEffect (id);
    refresh();
}

bool StageTabs::removeEffectNow (int id)
{
    auto* m = instrument();
    auto* e = m != nullptr ? m->effect (id) : nullptr;

    if (e == nullptr)
        return false;

    if (effectsLocked())
    {
        say ("Not while recording: remove it after the take.");
        return false;
    }

    const auto name = e->description.name;
    const auto index = m->effectIndex (id);

    if (! engine.removeEffect (*m, id))
    {
        say (name + " could not be removed now.");
        return false;
    }

    // the one before it is shown next, else the amp
    if (page == Page::effect && effectId == id)
    {
        if (index > 0 && index - 1 < (int) m->effects.size())
            showEffect (m->effects[(size_t) index - 1].id);
        else if (! m->effects.empty())
            showEffect (m->effects.front().id);
        else
            showPage (Page::plugins);
    }

    say (name + " is out of the chain.");
    refresh();
    return true;
}

bool StageTabs::moveEffectTo (int id, int to)
{
    auto* m = instrument();

    if (m == nullptr || m->effect (id) == nullptr)
        return false;

    if (effectsLocked())
    {
        say ("Not while recording: move it after the take.");
        return false;
    }

    const auto done = engine.moveEffect (*m, id, jlimit (0, (int) m->effects.size() - 1, to));

    if (! done)
        say ("It could not be moved now.");

    refresh();
    layoutPages();
    return done;
}

bool StageTabs::switchEffect (int id, bool on)
{
    auto* m = instrument();
    auto* e = m != nullptr ? m->effect (id) : nullptr;

    if (e == nullptr)
        return false;

    const auto name = e->description.name;

    if (! engine.setEffectOn (*m, id, on))
    {
        say ("Not while recording: " + name + " delays the sound and cannot pass it by itself, so switching it would move the take in time. Switch it after the take.");
        return false;
    }

    refresh();
    return true;
}

void StageTabs::showEffectMenu (int id, Component* target)
{
    auto* m = instrument();
    auto* e = m != nullptr ? m->effect (id) : nullptr;

    if (e == nullptr)
        return;

    const auto index = m->effectIndex (id);
    const auto locked = effectsLocked();
    PopupMenu menu;
    menu.addSectionHeader (e->description.name);
    menu.addItem (1, "Open");
    menu.addItem (2, e->on ? "Turn off" : "Turn on", e->error.isEmpty());
    menu.addSeparator();
    menu.addItem (3, "Move up", ! locked && index > 0);
    menu.addItem (4, "Move down", ! locked && index < (int) m->effects.size() - 1);
    menu.addSeparator();
    menu.addItem (5, "Remove", ! locked);
    lastMenu.clear();

    for (PopupMenu::MenuItemIterator it (menu); it.next();)
        if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
            lastMenu.add (item.text + (item.isEnabled ? "" : " (dim)"));

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target),
                        [safe = SafePointer<StageTabs> (this), id, index] (int result)
    {
        if (safe == nullptr || result <= 0)
            return;

        auto* now = safe->instrument();
        auto* fx = now != nullptr ? now->effect (id) : nullptr;

        if (fx == nullptr)
            return;

        switch (result)
        {
            case 1:  safe->showEffect (id); break;
            case 2:  safe->switchEffect (id, ! fx->on); break;
            case 3:  safe->moveEffectTo (id, index - 1); break;
            case 4:  safe->moveEffectTo (id, index + 1); break;
            case 5:  safe->removeEffectNow (id); break;
            default: break;
        }
    });
}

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

Rectangle<int> StageTabs::ringArea (firstrun::Ring ring, int memberId, int input) const
{
    using firstrun::Ring;
    auto* m = memberId != 0 ? engine.find (memberId) : nullptr;
    const auto owner = m != nullptr ? (m->ownerId != 0 ? m->ownerId : m->id) : 0;
    const auto onTab = owner != 0 && tab == owner;
    const auto from = [this] (const Component& c, Rectangle<int> r) { return c.isVisible() && ! r.isEmpty() ? getLocalArea (&c, r) : Rectangle<int>(); };
    const auto tabEntry = [this] (int id)
    {
        for (const auto& e : tabRow->entries)
            if (e.id == id && (e.id == -2 || (e.area.getX() >= 0 && e.area.getRight() <= tabRow->getWidth() - TabRow::addWidth - 12)))
                return getLocalArea (tabRow.get(), e.id == tab ? e.area.withTop (8) : e.area);

        return Rectangle<int>();
    };
    ignoreUnused (input);

    switch (ring)
    {
        case Ring::addPlayerBand:   return bandPage->isVisible() && bandPage->addPlayer.isVisible() ? from (bandPage->addPlayer, bandPage->addPlayer.getLocalBounds()) : tabEntry (-2);
        case Ring::addPlayerTab:    return tab == addTab ? Rectangle<int>() : tabEntry (-2);
        case Ring::playerTab:       return tabEntry (owner);
        case Ring::inputBlock:      return onTab ? from (*chain, chain->inputBox) : Rectangle<int>();
        case Ring::inputSockets:
        {
            if (! onTab || ! inputPage->isVisible() || instrument() != m)
                return {};

            for (const auto& sk : inputPage->inSockets)   // the one that lights up, if one does; else the whole strip
                if (sk.lit && sk.free)
                    return from (*inputPage, sk.socket.withTop (sk.socket.getY() - 20).getUnion (sk.plate).expanded (4, 0));

            return from (*inputPage, inputPage->strip);
        }
        case Ring::playedFrom:      return onTab && inputPage->isVisible() ? from (*inputPage, inputPage->field.getBounds()) : Rectangle<int>();
        case Ring::meter:
        case Ring::clip:
        case Ring::aim:
        {
            if (! onTab || ! inputPage->isVisible() || instrument() != m)
                return {};

            const auto r = ring == Ring::meter ? inputPage->meterArea : ring == Ring::clip ? inputPage->clipArea : inputPage->aimArea;
            return from (*inputPage, r);
        }
        case Ring::tiles:
        {
            if (tab != addTab || ! addPage->isVisible() || addPage->tiles.empty())
                return {};

            auto all = addPage->tiles.front().area;

            for (auto& t : addPage->tiles)
                all = all.getUnion (t.area);

            return from (*addPage, all);
        }
        case Ring::pluginList:      return onTab && screen->isShowing() ? from (*screen, screen->listArea()) : Rectangle<int>();
        case Ring::mixMute:         return onTab && headphonesPanel->isVisible() && mixer->isShowing() ? from (*mixer, mixer->muteAreaOf (memberId)) : Rectangle<int>();
        case Ring::mixFader:        return onTab && headphonesPanel->isVisible() && mixer->isShowing() ? from (*mixer, mixer->mixLevelArea()) : Rectangle<int>();
        case Ring::soundBlock:      return onTab ? from (*chain, chain->ampBox) : Rectangle<int>();
        case Ring::advanced:        return onTab ? from (*pageRow, pageRow->advanced) : Rectangle<int>();
        case Ring::outputBlock:     return onTab ? from (*chain, chain->outputBox) : Rectangle<int>();
        case Ring::outputSockets:   return onTab && headphonesPanel->isVisible() ? from (*headphonesPanel, headphonesPanel->strip) : Rectangle<int>();
        case Ring::muteNode:        return onTab ? from (*chain, chain->node.toNearestInt()) : Rectangle<int>();
        case Ring::click:           return from (*footer, footer->click);
        case Ring::phones:          return from (*footer, footer->phones);
        case Ring::none: case Ring::audioReadout: case Ring::recordTake: case Ring::play:
        case Ring::fixSign: case Ring::studioTab: case Ring::stageTab: case Ring::phonesCode: case Ring::audioList: case Ring::railEntry: break;
    }

    return {};
}

Array<Rectangle<int>> StageTabs::keepClear (firstrun::Ring ring, int memberId) const
{
    using firstrun::Ring;
    Array<Rectangle<int>> keep;
    const auto from = [this] (const Component& c, Rectangle<int> r) { return c.isVisible() && ! r.isEmpty() ? getLocalArea (&c, r) : Rectangle<int>(); };
    const auto add = [&keep] (Rectangle<int> r) { if (! r.isEmpty()) keep.add (r); };
    ignoreUnused (memberId);

    // the players' tabs: their second line is status ("No input chosen")
    for (const auto& e : tabRow->entries)
        if (e.id > 0 && e.area.getX() >= 0 && e.area.getRight() <= tabRow->getWidth())
            add (getLocalArea (tabRow.get(), e.area));

    // on the Band page, each card's head: the player's name and what they still need ("NO INPUT")
    if (bandPage->isVisible())
        for (auto* c : bandPage->cards)
            if (c->isVisible())
                add (getLocalArea (bandPage.get(), c->getBounds().withHeight (jmin (c->getHeight(), 130))));

    // on a player's tab, the chain's blocks: the map the trail teaches
    if (tab > 0 && chain->isVisible())
        for (auto r : { chain->inputBox, chain->ampBox, chain->speakersBox, chain->outputBox, chain->node.toNearestInt() })
            add (from (*chain, r));

    // the INPUT window's readings, while the ring is in it: each socket's light and plate, the meter, the drawing
    if ((ring == Ring::inputSockets || ring == Ring::meter || ring == Ring::clip || ring == Ring::aim) && inputPage->isVisible())
    {
        for (const auto& sk : inputPage->inSockets)
            add (from (*inputPage, sk.socket.withTop (sk.socket.getY() - 20).getUnion (sk.plate)));

        add (from (*inputPage, inputPage->meterArea.getUnion (inputPage->aimArea).getUnion (inputPage->clipArea)));
        add (from (*inputPage, inputPage->card));
    }

    // AIM and CLIP stay readable whatever is ringed (the meter itself may be covered on Not yet's list: COMING IN is in
    // the caption, B3)
    if (inputPage->isVisible())
    {
        add (from (*inputPage, inputPage->aimArea));
        add (from (*inputPage, inputPage->clipArea));
    }

    // the OUTPUT window's pair plates (who is on each pair)
    if ((ring == Ring::outputSockets || ring == Ring::mixMute || ring == Ring::mixFader) && headphonesPanel->isVisible())
        for (const auto& pl : headphonesPanel->plates)
            add (from (*headphonesPanel, pl.area));

    return keep;
}

Rectangle<int> StageTabs::livePluginArea() const
{
    if (! isVisible() || ! pluginsPage->isVisible() || ! screen->isShowing())
        return {};

    const auto r = screen->liveArea();
    return r.isEmpty() ? r : getLocalArea (screen.get(), r);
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
        if (choosing >= 0)
        {
            closeChooser();
            return true;
        }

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

        if (upper == 'B')              { showTab (bandTab); return true; }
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
    const auto pageOf = [] (const String& s) { return s == "input" ? Page::input : s == "plugins" || s == "amp" ? Page::plugins : s == "output" ? Page::output : s == "effect" ? Page::effect : Page::mix; };
    const auto pageName = [this] (Page p) { return p == Page::input ? "input" : p == Page::plugins ? "plugins" : p == Page::effect ? "effect" : p == Page::mix && tab <= 0 ? "mix" : "output"; };
    const auto mouseAt = [] (Component& c, Point<int> at, Point<int> down, bool popup = false)
    {
        return MouseEvent (Desktop::getInstance().getMainMouseSource(), at.toFloat(), popup ? ModifierKeys (ModifierKeys::popupMenuClickModifier) : ModifierKeys(),
                           MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, Time::getCurrentTime(), down.toFloat(), Time::getCurrentTime(), 1, at != down);
    };

    if (verb == "tab")              showTab (w[1] == "main" ? mainTab : w[1] == "add" ? addTab : w[1] == "band" ? bandTab : w[1].getIntValue());
    else if (verb == "section" || verb == "block")   showPage (pageOf (w[1]));
    else if (verb == "instrument")  chooseInstrument (w[1].getIntValue());
    else if (verb == "select")      select (w[1] == "none" ? 0 : w[1].getIntValue());
    else if (verb == "activate")    { select (w[1].getIntValue()); showPage (Page::plugins); }
    else if (verb == "amppage")     // amppage <id> <words>: Neural Amp Modeler's page of that instrument (AmpPage.cpp, amp::pageTest),
    {                               // in its player's AMP panel (opened first when another instrument or block is showing)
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
    else if (verb == "pill")        // pill <id>: a standby chip's ▶ Live, clicked
    {
        for (const auto& chip : pageRow->chips)
            if (chip.id == w[1].getIntValue())
            {
                if (chip.pill.isEmpty())
                    return "no Live on that chip";

                pageRow->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), chip.pill.getCentre().toFloat(), {}, MouseInputSource::defaultPressure, 0.0f, 0.0f, 0.0f, 0.0f,
                                                pageRow.get(), pageRow.get(), Time::getCurrentTime(), chip.pill.getCentre().toFloat(), Time::getCurrentTime(), 1, false));
                update();
                return {};
            }

        return "no such chip";
    }
    else if (verb == "chain")       // chain input|amp|mute|speakers|output: that part of the chain, clicked
    {
        if (! chain->isVisible())
            return "no chain here";

        // (chain fx <n>: the n-th effect, 0 first; chain add: the +; chain menu <n>: the n-th effect right-clicked, its menu read and closed)
        const auto n = w[2].getIntValue();
        const auto box = w[1] == "input" ? chain->inputBox : w[1] == "amp" ? chain->ampBox : w[1] == "speakers" ? chain->speakersBox : w[1] == "output" ? chain->outputBox
                       : w[1] == "add" ? chain->addBox : (w[1] == "fx" || w[1] == "menu") ? (isPositiveAndBelow (n, (int) chain->fx.size()) ? chain->fx[(size_t) n].area : Rectangle<int>())
                       : chain->node.toNearestInt();

        if (box.isEmpty())
            return "no such block in the chain: " + w.joinIntoString (" ", 1);

        const auto at = box.getCentre();
        chain->mouseDown (mouseAt (*chain, at, at, w[1] == "menu"));
        chain->mouseUp (mouseAt (*chain, at, at, w[1] == "menu"));

        if (w[1] == "menu" || w[1] == "add")
            PopupMenu::dismissAllActiveMenus();
    }
    else if (verb == "di")          setDI (w[1].getIntValue(), w[2] != "off");   // di <id> on|off: the AMP | DI switch
    else if (verb == "fx")          // an instrument's effects, as the Stage's own controls do it (Design/10 Revision F)
    {
        auto* m = instrument();

        if (m == nullptr)
            return "no instrument";

        if ((w[1] == "choose" || w[1] == "change") && w.size() > 2)   // fx choose <name...>: + clicked and that tile chosen; fx change <name...>: the shown one's Change..., then that tile
        {
            if (w[1] == "change" && (shownEffect() == nullptr || ! effectPage->change.isVisible() || ! effectPage->change.isEnabled()))
                return "Change... is not there to click";

            if (w[1] == "choose" && (chain->addBox.isEmpty() || effectsLocked()))
                return chain->addBox.isEmpty() ? "no + in the chain" : "+ is dim";

            if (w[1] == "change")
                effectPage->change.onClick();
            else
                chain->mouseUp (mouseAt (*chain, chain->addBox.getCentre(), chain->addBox.getCentre()));

            update();
            const auto wanted = w.joinIntoString (" ", 2);

            if (! chooserPage->isVisible())
                return "the chooser did not open";

            for (int i = 0; i < (int) chooserPage->tiles.size(); ++i)
                if (chooserItems.getReference (chooserPage->tiles[(size_t) i].item).name == wanted)
                {
                    const auto at = chooserPage->tiles[(size_t) i].area.getCentre();
                    chooserPage->grid.mouseUp (mouseAt (chooserPage->grid, at, at));
                    update();
                    return {};
                }

            closeChooser();
            return "not offered: " + wanted;
        }
        else if (w[1] == "change")  // fx change: the shown effect's Change... clicked (the chooser opens for it)
        {
            if (shownEffect() == nullptr || ! effectPage->isVisible() || ! effectPage->change.isVisible())
                return "Change... is not there to click";

            if (! effectPage->change.isEnabled())
                return "Change... is dim";

            const auto at = effectPage->change.getLocalBounds().getCentre();
            effectPage->change.mouseUp (mouseAt (effectPage->change, at, at));
        }
        else if (w[1] == "menu")    // fx menu: the chooser opened from + and closed again; its choices read (dump: menu)
        {
            showEffectChooser();
            closeChooser();
        }
        else if (w[1] == "search")  { if (! chooserPage->isVisible()) return "no chooser open";  chooserPage->field.setText (w.joinIntoString (" ", 2), true); }   // fx search <text>: typed into the chooser's field
        else if (w[1] == "key")     // fx key <key>: pressed in the chooser's field (down, up, left, right, return, escape)
        {
            if (! chooserPage->isVisible())
                return "no chooser open";

            const auto k = w[2] == "down" ? KeyPress (KeyPress::downKey) : w[2] == "up" ? KeyPress (KeyPress::upKey) : w[2] == "left" ? KeyPress (KeyPress::leftKey)
                         : w[2] == "right" ? KeyPress (KeyPress::rightKey) : w[2] == "return" ? KeyPress (KeyPress::returnKey) : KeyPress (KeyPress::escapeKey);

            if (! chooserPage->field.keyPressed (k))
                return "key not taken";
        }
        else if (w[1] == "pick")    // fx pick <name...>: that tile of the open chooser clicked
        {
            const auto wanted = w.joinIntoString (" ", 2);

            if (! chooserPage->isVisible())
                return "no chooser open";

            for (const auto& t : chooserPage->tiles)
                if (chooserItems.getReference (t.item).name == wanted)
                {
                    const auto at = t.area.getCentre();
                    chooserPage->grid.mouseUp (mouseAt (chooserPage->grid, at, at));
                    update();
                    return {};
                }

            return "no such tile: " + wanted;
        }
        else if (w[1] == "show")    showEffect (w[2].getIntValue());
        else if (w[1] == "switch" || w[1] == "remove" || w[1] == "window" || w[1] == "here" || w[1] == "again")   // a button of the effect's window, clicked
        {
            auto& b = w[1] == "switch" ? static_cast<Component&> (effectPage->onOff) : w[1] == "remove" ? static_cast<Component&> (effectPage->remove)
                    : w[1] == "window" ? static_cast<Component&> (effectPage->open) : w[1] == "here" ? static_cast<Component&> (effectPage->here) : static_cast<Component&> (effectPage->again);

            if (! effectPage->isVisible() || ! b.isVisible())
                return "that button is not showing";

            if (! b.isEnabled())
                return "that button is dim";

            const auto at = b.getLocalBounds().getCentre();
            b.mouseUp (mouseAt (b, at, at));
        }
        else if (w[1] == "drag")    // fx drag <n> <to>: the n-th effect dragged in the column to the place of the to-th
        {
            const auto from = w[2].getIntValue(), to = w[3].getIntValue();

            if (! isPositiveAndBelow (from, (int) chain->fx.size()) || ! isPositiveAndBelow (to, (int) chain->fx.size()))
                return "no such effect in the column";

            const auto start = chain->fx[(size_t) from].area.getCentre();
            const auto target = chain->fx[(size_t) to].area.getCentre() + Point<int> (0, to > from ? 6 : -6);
            chain->mouseDown (mouseAt (*chain, start, start));
            chain->mouseDrag (mouseAt (*chain, target, start));
            chain->mouseUp (mouseAt (*chain, target, start));
        }
        else return "fx choose|change <name> | menu | show <id> | switch | remove | window | here | again | drag <n> <to>";
    }
    else if (verb == "insocket")    // insocket <n>: the Input panel's socket n (0 first), clicked
    {
        if (! inputPage->isVisible())
            return "the Input panel is not showing";

        if (! inputPage->chooseSocket (w[1].getIntValue()))
            return "no such socket";
    }
    else if (verb == "socket")      // socket <code>: the Output panel's socket (a single output), plate (a pair) or Off (-1), clicked
    {
        if (! headphonesPanel->isVisible())
            return "the Output panel is not showing";

        if (! headphonesPanel->choose (w[1].getIntValue()))
            return "no mix to choose an output for";
    }
    else if (verb == "card")        // card <player> mute | click | level <dB> | moreme <dB> | name: a Band card's control
    {
        auto* card = bandPage->cardOf (w[1].getIntValue());

        if (card == nullptr || ! bandPage->isVisible())
            return "no such card showing";

        if (w[2] == "mute")         toggleBandMute (card->playerId);
        else if (w[2] == "click")   { if (auto* p = card->player()) engine.setMixClick (*p, ! p->mixClick); }
        else if (w[2] == "level")   card->fader.move (w[3].getFloatValue());
        else if (w[2] == "moreme")  card->moreMe.turnTo (w[3].getFloatValue());
        else if (w[2] == "name")    showTab (card->playerId);
        else return "no such part: " + w[2];
    }
    else if (verb == "bandadd")     // the empty band's Add player in the middle of the Band tab
    {
        if (! bandPage->isVisible() || ! bandPage->addPlayer.isVisible())
            return "no Add player showing";

        bandPage->addPlayer.onClick();
    }
    else if (verb == "advanced")    { showAdvanced (nullptr); }
    else if (verb == "knob")        // knob page|output <dB>: the Main mix's Speaker volume (page row) or its Output page's knob
    {
        auto& knob = w[1] == "page" ? pageRow->level : outputPage->knob;

        if (! knob.isVisible() || ! knob.isEnabled())
            return "that knob is not showing";

        knob.turnTo (w[2].getFloatValue());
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
    else if (verb == "input")   // input choose <item text>: the input menu, chosen as if clicked; input clip: the Clip light, clicked
    {
        auto* m = instrument();

        if (m == nullptr)
            return "no instrument";

        if (w[1] == "clip")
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
        o->setProperty ("tab", tab == mainTab ? var ("main") : tab == addTab ? var ("add") : tab == bandTab ? var ("band") : var (tab));
        o->setProperty ("section", pageName (page));
        o->setProperty ("player", openPlayer());
        o->setProperty ("instrument", selected());
        o->setProperty ("selected", selected());
        o->setProperty ("idleHelp", idleHelp());
        o->setProperty ("compact", tabRow->compact);
        o->setProperty ("menu", lastMenu.joinIntoString ("|"));
        o->setProperty ("said", said);
        Array<var> tabs;

        for (const auto& e : tabRow->entries)
        {
            auto* t = new DynamicObject();
            t->setProperty ("id", e.id == -2 ? var ("addButton") : e.id == mainTab ? var ("main") : e.id == addTab ? var ("add") : e.id == bandTab ? var ("band") : var (e.id));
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
                c->setProperty ("pill", ! chip.pill.isEmpty());   // (Use this)
                c->setProperty ("liveTag", ! chip.tag.isEmpty());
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
            auto* sct = new DynamicObject();
            const auto [sub, warn] = pageRow->subLine (item.page);
            sct->setProperty ("name", pageName (item.page));
            sct->setProperty ("sub", sub);
            sct->setProperty ("warning", warn);
            sct->setProperty ("rect", boxOf (item.area));
            sections.add (var (sct));
        }

        o->setProperty ("sections", sections);
        o->setProperty ("advanced", ! pageRow->advanced.isEmpty());

        // the chain: what each block says, from the engine's figures
        auto* ch = new DynamicObject();
        ch->setProperty ("visible", chain->isVisible());

        if (auto* m = instrument(); m != nullptr && chain->isVisible())
        {
            auto* p = player();
            ch->setProperty ("inputNumber", midiPlayed (*m) ? String ("MIDI") : inputNumber (engine, *m));
            ch->setProperty ("amp", ! m->plugin ? (needs::isDirect (*m) ? "DI" : "?") : m->plugin->name);
            ch->setProperty ("muted", m->muted);
            ch->setProperty ("speakersDb", m->gainDb);
            ch->setProperty ("speakersPair", pairText (engine.mainOutput));
            ch->setProperty ("outputLabel", p->name + "'s output");
            ch->setProperty ("outputDb", p->mixLevelDb);
            ch->setProperty ("outputPair", outputPair (*p));
            ch->setProperty ("outputProblem", chain->outputProblem (*p).first);
            ch->setProperty ("chosen", boxOf (chain->chosenBox()));
            ch->setProperty ("rect", boxOf (chain->getBounds()));
            ch->setProperty ("inputBox", boxOf (chain->inputBox + chain->getPosition()));
            ch->setProperty ("ampBox", boxOf (chain->ampBox + chain->getPosition()));
            ch->setProperty ("speakersBox", boxOf (chain->speakersBox + chain->getPosition()));
            ch->setProperty ("outputBox", boxOf (chain->outputBox + chain->getPosition()));
        }

        if (auto* m = instrument(); m != nullptr && chain->isVisible())
        {
            Array<var> fxs;

            for (const auto& f : chain->fx)
                if (auto* e = m->effect (f.id))
                {
                    auto* v = new DynamicObject();
                    v->setProperty ("id", e->id);
                    v->setProperty ("name", e->description.name);
                    v->setProperty ("on", e->on);
                    v->setProperty ("loading", e->loading);
                    v->setProperty ("error", e->error);
                    v->setProperty ("chosen", page == Page::effect && effectId == e->id);
                    v->setProperty ("rect", boxOf (f.area + chain->getPosition()));
                    fxs.add (var (v));
                }

            ch->setProperty ("effects", fxs);
            ch->setProperty ("add", chain->addBox.isEmpty() ? var() : boxOf (chain->addBox + chain->getPosition()));
            ch->setProperty ("addDim", effectsLocked());
            ch->setProperty ("compact", chain->compact);
            ch->setProperty ("join", String (chain->join().getStart()) + " " + String (chain->join().getEnd()));
        }

        o->setProperty ("chain", var (ch));
        o->setProperty ("window", boxOf (detailArea));

        auto* ep = new DynamicObject();
        ep->setProperty ("visible", effectPage->isVisible());

        if (auto* e = shownEffect())
        {
            ep->setProperty ("id", e->id);
            ep->setProperty ("head", effectPage->head);
            ep->setProperty ("state", (int) effectPage->stateNow());
            ep->setProperty ("on", effectPage->onOff.on);
            ep->setProperty ("onEnabled", effectPage->onOff.isEnabled());
            ep->setProperty ("removeEnabled", effectPage->remove.isVisible() && effectPage->remove.isEnabled());
            ep->setProperty ("changeEnabled", effectPage->change.isVisible() && effectPage->change.isEnabled());
            ep->setProperty ("removeTip", effectPage->remove.getTooltip());
            ep->setProperty ("told", effectPage->told);
            ep->setProperty ("well", boxOf (effectPage->well + effectPage->getPosition()));
            ep->setProperty ("place", effectPage->place != nullptr ? effectPage->place->describe() : var());
            ep->setProperty ("ownWindow", engine.editors.chainWindowOpen (e->id));
        }

        o->setProperty ("effectPanel", var (ep));
        o->setProperty ("panel", inputPage->isVisible() ? "input" : pluginsPage->isVisible() ? "amp" : effectPage->isVisible() ? "effect" : headphonesPanel->isVisible() ? "output"
                               : chooserPage->isVisible() ? "chooser" : "");

        auto* cp = new DynamicObject();   // the effect chooser
        cp->setProperty ("visible", chooserPage->isVisible());
        cp->setProperty ("changing", choosing > 0 ? var (choosing) : var());
        cp->setProperty ("title", chooserPage->title);
        cp->setProperty ("search", chooserPage->search);
        cp->setProperty ("focused", chooserPage->field.hasKeyboardFocus (false));
        cp->setProperty ("columns", chooserPage->columns);
        cp->setProperty ("lit", isPositiveAndBelow (chooserPage->highlighted, (int) chooserPage->tiles.size())
                                    ? var (chooserItems.getReference (chooserPage->tiles[(size_t) chooserPage->highlighted].item).name) : var());
        cp->setProperty ("afterPick", afterPick);
        Array<var> tilesShown, kinds;

        for (const auto& t : chooserPage->tiles)
            tilesShown.add (chooserItems.getReference (t.item).name);

        for (const auto& k : chooserPage->sections)
            kinds.add (ChooserPage::kindName (k.kind));

        cp->setProperty ("tiles", tilesShown);
        cp->setProperty ("sections", kinds);
        cp->setProperty ("well", boxOf (chooserPage->well + chooserPage->getPosition()));
        o->setProperty ("chooser", var (cp));
        o->setProperty ("mixerCompact", mixer->isHeadphonesPanel() && mixer->isVisible());

        auto* input = new DynamicObject();
        input->setProperty ("field", inputPage->field.text);
        input->setProperty ("visible", inputPage->isVisible());
        input->setProperty ("trueInput", inputPage->trueInput());   // the bar is what comes in, before the plugin

        if (auto* m = instrument())
        {
            // the engine's own figures (dB, -100 for nothing), whatever the panel shows: before the plugin, and after it
            input->setProperty ("level", Decibels::gainToDecibels (m->inputLevel, -100.0f));
            input->setProperty ("clipped", m->inputClipped);
            input->setProperty ("after", Decibels::gainToDecibels (m->sendLevel, -100.0f));
            input->setProperty ("stageMeter", static_cast<GainProcessor*> (m->gainNode->getProcessor())->isMeteringInput());
            // ...and what the panel shows of them (the bar: -40 to 0 dB)
            input->setProperty ("shows", inputPage->trueInput() ? "input" : "afterPlugin");
            input->setProperty ("bar", inputPage->level);
            input->setProperty ("loudest", inputPage->loudest);
            input->setProperty ("clipLight", inputPage->clipped);
            input->setProperty ("aimHere", inputPage->hasInput());
            input->setProperty ("card", ! inputPage->card.isEmpty());
            input->setProperty ("onInterface", inputPage->onInterface);   // (the drawing only on an audio interface: none for the Mac's own microphone)
            Array<var> sockets;

            for (const auto& sk : inputPage->inSockets)
            {
                auto* v = new DynamicObject();
                v->setProperty ("channel", sk.channel);
                v->setProperty ("who", sk.who);
                v->setProperty ("mine", sk.mine);
                v->setProperty ("free", sk.free);
                sockets.add (var (v));
            }

            input->setProperty ("sockets", sockets);
        }

        o->setProperty ("input", var (input));

        auto* amp = new DynamicObject();
        amp->setProperty ("visible", pluginsPage->isVisible());
        amp->setProperty ("switch", pluginsPage->showSwitch);
        amp->setProperty ("di", pluginsPage->di);
        amp->setProperty ("head", pluginsPage->headName);
        amp->setProperty ("screenShown", screen->isVisible());
        o->setProperty ("amp", var (amp));

        auto* hp = new DynamicObject();
        hp->setProperty ("visible", headphonesPanel->isVisible());
        Array<var> plates;

        for (const auto& plate : headphonesPanel->plates)
        {
            auto* v = new DynamicObject();
            v->setProperty ("code", plate.code);
            v->setProperty ("who", plate.who);
            v->setProperty ("free", plate.free);
            plates.add (var (v));
        }

        hp->setProperty ("plates", plates);
        hp->setProperty ("sockets", (int) headphonesPanel->sockets.size());
        hp->setProperty ("strip", boxOf (headphonesPanel->strip + headphonesPanel->getPosition()));
        hp->setProperty ("mix", boxOf (mixer->getBounds()));
        o->setProperty ("headphones", var (hp));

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

        auto* band = new DynamicObject();
        band->setProperty ("visible", bandPage->isVisible());
        band->setProperty ("empty", ! bandPage->emptyArea.isEmpty());
        band->setProperty ("addPlayer", bandPage->addPlayer.isVisible() ? boxOf (bandPage->addPlayer.getBounds() + bandPage->getPosition()) : var());
        Array<var> cards, counters;

        for (auto* c : bandPage->cards)
            if (auto* p = c->player())
            {
                auto* v = new DynamicObject();
                v->setProperty ("id", p->id);
                v->setProperty ("rect", boxOf (c->getBounds() + bandPage->getPosition()));
                v->setProperty ("status", c->status().first);
                v->setProperty ("allMuted", c->allMuted());
                v->setProperty ("level", c->fader.value);
                v->setProperty ("moreMe", c->moreMe.value);
                v->setProperty ("tiles", (int) c->tiles.size());
                v->setProperty ("mute", boxOf (c->muteButton + c->getPosition() + bandPage->getPosition()));
                v->setProperty ("section", boxOf (c->section + c->getPosition() + bandPage->getPosition()));
                cards.add (var (v));
            }

        for (const auto& c : pageRow->counters)
        {
            auto* v = new DynamicObject();
            v->setProperty ("name", c.name);
            v->setProperty ("count", c.count);
            counters.add (var (v));
        }

        band->setProperty ("cards", cards);
        band->setProperty ("counters", counters);
        o->setProperty ("band", var (band));

        o->setProperty ("mixer", var (mixer->isVisible()));
        o->setProperty ("pageRowLevel", pageRow->level.value);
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

        if (pluginsPage->isVisible())
            o->setProperty ("pluginWell", boxOf (pluginsPage->well + pluginsPage->getPosition()));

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
