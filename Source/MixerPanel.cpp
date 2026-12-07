#include "MixerPanel.h"
#include "Studio/Project.h"

/*  THE MIXER TAB. See MixerPanel.h for how it is driven, and docs/stage2-plan.md for what is built in this stage
    and what is left out because the engine cannot back it yet.
*/

//==============================================================================
// THE WORDS. Every sentence the tab shows, for the screen and the help line, is here and only here, so the
// wording can be changed in one place (docs/glossary.md has the terms). A help line is a name and a sentence.
namespace
{
namespace words
{
String mixOf (const String& player)            { return player + "'s mix"; }

// the toolbar
const String mainMixName = "Main mix";
const String mainMixHelp = "What the room hears through the main outputs. Press 0 to come back here.";
String playerMixHelp (const String& player, int key)
{
    return "What " + player + " hears in their headphones. Changes here affect nobody else. If " + player
         + " changes it from their phone, the faders move here too." + (key > 0 && key <= 9 ? " Press " + String (key) + "." : String());
}
const String noMixLeft = "Live Room can carry eight player mixes, and they are all taken.";
const String widthName = "Strip width";
const String widthHelp = "Narrow fits more channels on the screen.";

// the band under the toolbar
const String editing = "Editing";
const String backToMain = "Back to Main mix";
const String backHelp = "Leave this player's mix and show the Main mix again. Press 0.";
String bandHelp (const String& player)         { return "You are editing what " + player + " hears. Press 0 to go back to the Main mix."; }
const String me = "me";
String groupHelp (const String& player)        { return player + "'s channels. Double-click to show " + mixOf (player) + "."; }
const String mainMixFacts = "What the room hears";
String playerMixFacts (const String& player)   { return "What " + player + " hears in their headphones. Nobody else's mix changes"; }
String channelCount (int n)                    { return n == 1 ? String ("1 channel") : String (n) + " channels"; }
String mutedCount (int n)                      { return String (n) + " muted"; }
String standbyCount (int n)                    { return String (n) + " on standby"; }
const String mixOff = "Off: no output chosen";
String unavailable (const String& output)      { return output + " (unavailable)"; }
String sharedWith (const String& output, const StringArray& others)   { return "Shares " + output + " with " + others.joinIntoString (" and "); }
const String bandWarningHelp = "Whoever listens there hears these mixes added together. Choose another output on the mix's strip.";

// a channel strip
String faderMainName (const String& channel)   { return channel; }
String faderMainHelp (const String& channel, const String& player)
{
    return "Level of " + player + "'s " + channel.toLowerCase() + " in the Main mix: the room and every headphone mix that has it.";
}
String faderMixName (const String& channel, const String& player)   { return channel + " in " + mixOf (player); }
String faderMixHelp (const String& player)
{
    return "How loud this is in " + player + "'s headphones. To take it out of their headphones only, pull this fader down.";
}
String faderMutedName (const String& channel)  { return channel + " (muted for everyone)"; }
const String faderMutedHelp = "Nobody hears it. Press 0 and unmute it in the Main mix.";
const String meterHelp = "How loud this channel is right now, after its Main mix fader and mute. In a player's mix it does not "
                         "follow that mix's fader. The white line holds the last peak.";
const String muteName = "Mute";
const String muteHelp = "Silences this channel in every mix: the room and everyone's headphones. Press M.";
String plateHelp (const String& player)        { return player + "'s. Click to select."; }
String plateHelpMe (const String& player)      { return player + "'s own channel, marked \"me\" in " + mixOf (player) + ". Click to select."; }
const String mutedForEveryone = "muted for everyone";
const String standby = "standby";
String standbyHelp (const String& player)      { return "Not sounding. " + player + " makes it live from their phone or on the Stage."; }

// the mix's own strip
const String outputSection = "Output";
const String outputName = "Output";
String outputHelp (const String& player)
{
    return player.isEmpty() ? String ("Which outputs on the interface the Main mix plays from: the room's speakers.")
                            : "Which outputs on the interface this mix plays from. " + player + "'s headphones should be plugged in there.";
}
const String outputOff = "Off";
const String limiterName = "Limiter";
const String limiterHelp = "Lit while the limiter is turning the output down, so nothing leaves the interface too loud.";
const String widthStereo = "Stereo";
const String widthOne = "One output";
const String widthOneLong = "One output: same sound in both ears";
const String widthRowName = "Width";
const String widthRowHelp = "Stereo for a pair of outputs; one output plays the same sound in both ears.";
const String click = "Click";
String clickHelp (const String& player)        { return "Whether " + player + " hears the click. K turns the click on and off for the band."; }
const String mainStripSub = "Output master";
const String mainFaderName = "Main mix";
const String mainFaderHelp = "Level of everything leaving the interface, before the limiter. The same control as Output in the top bar.";
String mixFaderName (const String& player)     { return mixOf (player) + " level"; }
String mixFaderHelp (const String& player)     { return "Overall level of " + mixOf (player) + ", after all its channels."; }
const String mainMeterHelp = "How loud everything leaving the interface is right now, after the limiter.";
String mixMeterHelp (const String& player)     { return "How loud " + mixOf (player) + " is right now."; }

// with no players
const String emptyTitle = "No players yet";
const String emptyText = "Each player you add on the Stage gets a channel here for every instrument and microphone, and a headphone mix of their own.";
const String goToStageHelp = "The room, where players are added.";
const String addPlayerHelp = "Add a drummer, guitarist, bassist, keyboard player or singer, or bring back a saved player.";
}
}

namespace
{
int textWidth (const Font& font, const String& text)   { return roundToInt (std::ceil (GlyphArrangement::getStringWidth (font, text))); }
String shortOutput (const String& name)                 { return name.upToFirstOccurrenceOf (" (", false, false); }
}

//==============================================================================
/** A button of the mix selector: the player's identity stripe at its left edge, lit when it is the mix shown. */
class MixerPanel::MixButton final : public Component
{
public:
    MixButton (int id, const String& text, Colour c)  : mixId (id), name (text), colour (c)
    {
        setWantsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
        setMouseCursor (MouseCursor::PointingHandCursor);
    }

    int idealWidth() const   { return textWidth (ui::strong(), name) + 22; }

    void paint (Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (0.5f);
        const auto over = isMouseOver() && isEnabled();
        g.setColour (! isEnabled() ? ui::bg3 : lit ? (over ? ui::litHover : ui::lit) : over ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        if (mixId != 0)
        {
            g.setColour (isEnabled() ? colour : colour.withMultipliedAlpha (0.4f));
            g.fillRect (area.withWidth (3.0f).reduced (0.0f, 1.0f).translated (1.0f, 0.0f));
        }

        g.setColour (! isEnabled() ? ui::textOff : lit ? ui::textOnLit : ui::text1);
        g.setFont (ui::strong());
        g.drawText (name, getLocalBounds().withTrimmedLeft (mixId != 0 ? 4 : 0), Justification::centred, true);
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && getLocalBounds().contains (e.getPosition()) && onClick != nullptr)
            onClick();
    }

    const int mixId;
    const String name;
    const Colour colour;
    bool lit = false;
    std::function<void()> onClick;
};

//==============================================================================
/** What scrolls sideways: the strips. */
class MixerPanel::Content final : public Component
{
public:
    struct Head { Rectangle<int> area; String name; Colour colour; int ownerId = 0; };
    std::vector<Head> heads;
    std::function<void (int ownerId)> onOpenMix;

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg1);

        for (const auto& head : heads)
        {
            auto area = head.area;
            g.setColour (ui::bg3);
            g.fillRect (area);
            g.setColour (ui::lineDark);
            g.fillRect (area.removeFromBottom (1));
            g.fillRect (area.removeFromRight (1));
            g.setColour (head.colour);
            g.fillRect (area.removeFromLeft (3));
            g.setColour (ui::text1);
            g.setFont (ui::font (11.0f, ui::Weight::bold));
            g.drawText (head.name, area.reduced (6, 0), Justification::centredLeft, true);
        }
    }

    const Head* headAt (Point<int> p) const
    {
        for (const auto& head : heads)
            if (head.area.contains (p))
                return &head;

        return nullptr;
    }

    void mouseMove (const MouseEvent& e) override
    {
        auto* head = headAt (e.getPosition());
        getProperties().set (ui::helpNameId, head != nullptr ? head->name : String());
        getProperties().set (ui::helpTextId, head != nullptr ? words::groupHelp (head->name) : String());
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (auto* head = headAt (e.getPosition()); head != nullptr && onOpenMix != nullptr)
            onOpenMix (head->ownerId);
    }
};

//==============================================================================
MixerPanel::MixerPanel (Engine& e)  : engine (e)
{
    setWantsKeyboardFocus (true);
    content = std::make_unique<Content>();
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (false, true, false, true);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
    addAndMakeVisible (masterStrip);
    masterStrip.size = ChannelStrip::Size::master;

    for (auto* b : { &wideButton, &narrowButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
        ui::setHelp (*b, words::widthName, words::widthHelp);
    }

    wideButton.setConnectedEdges (Button::ConnectedOnRight);
    narrowButton.setConnectedEdges (Button::ConnectedOnLeft);
    wideButton.onClick = [this] { narrow = false; later(); update(); };
    narrowButton.onClick = [this] { narrow = true; later(); update(); };

    content->onOpenMix = [this] (int ownerId)
    {
        if (const auto i = mixIds.indexOf (ownerId); i >= 0 && mixButtons[i]->isEnabled())
            selectMix (ownerId);
    };

    addChildComponent (backButton);
    backButton.setWantsKeyboardFocus (false);
    ui::setHelp (backButton, words::backToMain, words::backHelp);
    backButton.onClick = [this] { selectMix (0); };

    addChildComponent (stageButton);
    addChildComponent (addButton);
    ui::setStyle (stageButton, "primary");
    ui::setHelp (stageButton, "Go to Stage", words::goToStageHelp);
    ui::setHelp (addButton, "Add player", words::addPlayerHelp);
    stageButton.onClick = [this] { if (onGoToStage != nullptr) onGoToStage(); };
    addButton.onClick = [this] { if (onAddPlayer != nullptr) onAddPlayer(); };

    // the mix's own strip: in the Main mix the Output master, in a player's mix that mix's level
    masterStrip.readLevel = [this]
    {
        auto* owner = mixOwner();
        return owner != nullptr ? owner->mixMeter : engine.masterLevel;
    };

    masterStrip.onFader = [this] (float db)
    {
        if (auto* owner = mixOwner())   engine.setMixLevelDb (*owner, db);
        else                            engine.setMasterDb (db);

        later();
    };

    masterStrip.onRow = [this] (int section, int row, bool)
    {
        if (section != 0)
            return;

        const auto& r = masterStrip.sections[0].rows.getReference (row);

        if (r.kind == ChannelStrip::Row::Kind::slot)
        {
            showOutputMenu (selectedMix, masterStrip.rowArea (0, row) + masterStrip.getScreenPosition());
        }
        else if (r.kind == ChannelStrip::Row::Kind::tick)
        {
            if (auto* owner = mixOwner())
                engine.setMixClick (*owner, ! owner->mixClick);

            later();
        }
    };

    masterStrip.onSelect = [this] (bool) { select (0); };
}

MixerPanel::~MixerPanel()
{
    viewport.setViewedComponent (nullptr, false);
}

//==============================================================================
Member* MixerPanel::mixOwner() const   { return selectedMix != 0 ? engine.find (selectedMix) : nullptr; }

String MixerPanel::mixName (int mixId) const
{
    auto* owner = mixId != 0 ? engine.find (mixId) : nullptr;
    return owner != nullptr ? words::mixOf (owner->name) : words::mainMixName;
}

Colour MixerPanel::colourOf (const Member& m) const
{
    const auto& schemes = studio::colourSchemes();
    const auto& scheme = schemes[(size_t) jlimit (0, (int) schemes.size() - 1, engine.studioColourScheme)];
    return Colour (scheme.colours[jlimit (0, 7, (int) m.type)]);
}

int MixerPanel::outputOf (int mixId) const
{
    if (mixId == 0)
        return engine.mainOutput;

    auto* owner = engine.find (mixId);
    return owner != nullptr ? owner->mixOutput : -1;
}

String MixerPanel::outputWarning (int mixId) const
{
    const auto output = outputOf (mixId);

    if (output < 0)
        return words::mixOff;

    if (! engine.outputChoices().contains (output))
        return words::unavailable (shortOutput (Engine::outputName (output)));

    StringArray others;

    for (const auto& name : engine.sharersOf (mixId))
        others.add (name == "the main mix" ? words::mainMixName : words::mixOf (name));

    return others.isEmpty() ? String() : words::sharedWith (shortOutput (Engine::outputName (output)), others);
}

void MixerPanel::showOutputMenu (int mixId, Rectangle<int> screenArea)
{
    const auto current = outputOf (mixId);
    const auto choices = engine.outputChoices();
    PopupMenu menu;
    menu.addItem (1, words::outputOff, true, current < 0);
    auto addedPairs = false;

    if (! choices.isEmpty())
        menu.addSeparator();

    for (const auto code : choices)
    {
        if (Engine::isStereoOutput (code) && ! std::exchange (addedPairs, true))
            menu.addSeparator();

        menu.addItem (code + 2, Engine::outputName (code), true, code == current);
    }

    if (current >= 0 && ! choices.contains (current))
    {
        menu.addSeparator();
        menu.addItem (current + 2, words::unavailable (Engine::outputName (current)), false, true);
    }

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                        [safe = SafePointer<MixerPanel> (this), mixId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0)
            return;

        if (mixId == 0)
            safe->engine.setMainOutput (chosen - 2);
        else if (auto* owner = safe->engine.find (mixId))
            safe->engine.setMixOutput (*owner, chosen - 2);

        safe->later();
    });
}

//==============================================================================
void MixerPanel::selectMix (int ownerId)
{
    selectedMix = ownerId;
    later();
    update();
}

void MixerPanel::tick()
{
    if (stale)
        update();

    for (auto* strip : strips)
        strip->tick();

    masterStrip.tick();
}

void MixerPanel::collect()
{
    channels.clear();
    groups.clear();

    for (auto* m : engine.members)
    {
        if (m->ownerId != 0)
            continue;

        Group group;
        group.ownerId = m->id;
        group.name = m->name;
        group.colour = colourOf (*m);

        Array<Member*> theirs { m };
        theirs.addArray (engine.attachmentsOf (m->id));

        for (auto* c : theirs)
        {
            group.channels.add ((int) channels.size());
            channels.push_back ({ c->id, m->id, engine.instrumentName (*c), m->name, colourOf (*c) });
        }

        groups.push_back (group);
    }
}

String MixerPanel::structure() const
{
    String s;
    s << (int) narrow << "|";   // (not the chosen mix: choosing one only fills values in, so the button pressed is never deleted under the mouse)

    for (auto* m : engine.members)
        s << m->id << ":" << m->ownerId << ":" << m->name << ":" << engine.instrumentName (*m) << ":" << (int) (m->mixIndex >= 0) << ",";

    return s;
}

void MixerPanel::update()
{
    stale = false;

    if (selectedMix != 0 && (engine.find (selectedMix) == nullptr || engine.find (selectedMix)->ownerId != 0))
        selectedMix = 0;   // (the player whose mix it was has gone: back to the Main mix)

    collect();
    const auto now = structure();

    if (now != shownStructure)
    {
        shownStructure = now;
        rebuild();
    }

    fill();
}

void MixerPanel::rebuild()
{
    // --- the mix selector: the Main mix, then one button per player in the Stage's order
    mixButtons.clear();
    mixIds.clearQuick();
    mixIds.add (0);
    auto* main = mixButtons.add (new MixButton (0, words::mainMixName, ui::text3));
    ui::setHelp (*main, words::mainMixName, words::mainMixHelp);

    for (const auto& group : groups)
    {
        auto* owner = engine.find (group.ownerId);
        auto* b = mixButtons.add (new MixButton (group.ownerId, group.name, group.colour));
        const auto key = mixIds.size();
        mixIds.add (group.ownerId);

        if (owner != nullptr && owner->mixIndex < 0)
        {
            b->setEnabled (false);
            ui::setHelp (*b, words::mixOf (group.name), words::noMixLeft);
        }
        else
        {
            ui::setHelp (*b, words::mixOf (group.name), words::playerMixHelp (group.name, key));
        }
    }

    for (auto* b : mixButtons)
    {
        b->onClick = [this, id = b->mixId] { selectMix (id); };
        addAndMakeVisible (b);
    }

    // --- one strip per channel
    strips.clear();
    stripIds.clearQuick();

    for (const auto& channel : channels)
    {
        auto* strip = strips.add (new ChannelStrip());
        const auto id = channel.id;
        stripIds.add (id);
        strip->size = narrow ? ChannelStrip::Size::narrow : ChannelStrip::Size::wide;
        strip->readLevel = [this, id] { auto* c = engine.find (id); return c != nullptr ? c->level : 0.0f; };

        strip->onFader = [this, id] (float db)
        {
            auto* c = engine.find (id);

            if (c == nullptr)
                return;

            if (auto* owner = mixOwner())   engine.setSendDb (*owner, id, db);
            else                            engine.setGainDb (*c, db);

            later();
        };

        strip->onLetter = [this, id] (int, const ModifierKeys&)
        {
            if (auto* c = engine.find (id); c != nullptr && mixOwner() == nullptr)
                engine.setMuted (*c, ! c->muted);

            later();
        };

        strip->onSelect = [this, id] (bool) { select (id); };
        strip->onClearAllClips = [this]
        {
            for (auto* s : strips)
                s->clearClip();

            masterStrip.clearClip();
        };

        content->addAndMakeVisible (strip);
    }

    resized();
}

void MixerPanel::fill()
{
    auto* owner = mixOwner();

    for (auto* b : mixButtons)
    {
        b->lit = b->mixId == selectedMix;
        b->repaint();
    }

    wideButton.setToggleState (! narrow, dontSendNotification);
    narrowButton.setToggleState (narrow, dontSendNotification);

    for (int i = 0; i < strips.size(); ++i)
        for (const auto& channel : channels)
            if (channel.id == stripIds[i])
                fillChannel (*strips[i], channel);

    fillMaster();
    backButton.setVisible (owner != nullptr);
    repaint (bandArea);
}

void MixerPanel::fillChannel (ChannelStrip& strip, const Channel& channel)
{
    auto* c = engine.find (channel.id);
    auto* owner = mixOwner();

    if (c == nullptr)
        return;

    const auto letters = strip.letters.size();
    strip.name = channel.name;
    strip.shortName = channel.name.substring (0, 6);
    strip.identity = channel.colour;
    strip.standby = c->standby;
    strip.quiet = c->muted;
    strip.selected = channel.id == selectedChannel;
    strip.subName = channel.player;

    if (c->standby)                      strip.subName = channel.player + " · " + words::standby;
    else if (c->muted && owner != nullptr)   strip.subName = words::mutedForEveryone;

    const auto mine = owner != nullptr && channel.ownerId == owner->id;   // (the rule /state uses for "mine")
    strip.tag = mine ? words::me : String();
    strip.tagColour = owner != nullptr ? colourOf (*owner) : Colour();
    strip.wash = owner != nullptr ? colourOf (*owner).withAlpha (mine ? 0.20f : 0.07f) : Colour();
    strip.plateHelp = c->standby ? words::standbyHelp (channel.player) : mine ? words::plateHelpMe (channel.player) : words::plateHelp (channel.player);
    strip.meterHelp = words::meterHelp;

    if (owner == nullptr)
    {
        strip.setFader (c->gainDb);
        strip.faderHelpName = words::faderMainName (channel.name);
        strip.faderHelp = words::faderMainHelp (channel.name, channel.player);

        ChannelStrip::Letter m;
        m.letter = "M";
        m.lit = ui::mute;
        m.dim = ui::muteDim;
        m.state = c->muted ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
        m.enabled = ! c->standby;
        m.helpName = words::muteName;
        m.help = words::muteHelp;
        strip.letters = { m };
    }
    else
    {
        strip.setFader (engine.sendDb (*owner, channel.id));
        strip.faderHelpName = c->muted ? words::faderMutedName (channel.name) : words::faderMixName (channel.name, owner->name);
        strip.faderHelp = c->muted ? words::faderMutedHelp : words::faderMixHelp (owner->name);
        strip.letters.clear();
    }

    if (letters != strip.letters.size())
        strip.contentChanged();
    else
        strip.repaint();
}

void MixerPanel::fillMaster()
{
    auto* owner = mixOwner();
    auto& s = masterStrip;
    const auto output = outputOf (selectedMix);
    const auto warning = outputWarning (selectedMix);
    const auto shapeBefore = s.sections.size() == 0 ? -1 : s.sections[0].rows.size();

    ChannelStrip::Section out;
    out.title = words::outputSection;
    out.canClose = false;

    ChannelStrip::Row slot;
    slot.kind = ChannelStrip::Row::Kind::slot;
    slot.menu = true;
    slot.text = output < 0 ? words::outputOff : shortOutput (Engine::outputName (output));
    slot.colour = warning.isNotEmpty() ? ui::warn : Colours::transparentBlack;
    slot.helpName = words::outputName;
    slot.help = words::outputHelp (owner != nullptr ? owner->name : String()) + (warning.isNotEmpty() ? " " + warning + "." : String());
    out.rows.add (slot);

    if (owner != nullptr)
    {
        ChannelStrip::Row width;
        width.kind = ChannelStrip::Row::Kind::text;
        width.text = output >= 0 && ! Engine::isStereoOutput (output) ? words::widthOne : words::widthStereo;
        width.helpName = words::widthRowName;
        width.help = output >= 0 && ! Engine::isStereoOutput (output) ? words::widthOneLong + "." : words::widthRowHelp;
        out.rows.add (width);

        ChannelStrip::Row click;
        click.kind = ChannelStrip::Row::Kind::tick;
        click.text = words::click;
        click.on = owner->mixClick;
        click.helpName = words::click;
        click.help = words::clickHelp (owner->name);
        out.rows.add (click);
    }
    else
    {
        ChannelStrip::Row limiter;
        limiter.kind = ChannelStrip::Row::Kind::text;
        limiter.text = words::limiterName;
        limiter.colour = engine.limiterDb > 0.1f ? ui::warn : ui::text3;
        limiter.helpName = words::limiterName;
        limiter.help = words::limiterHelp;
        out.rows.add (limiter);
    }

    s.sections.clear();
    s.sections.push_back (out);
    s.name = owner != nullptr ? words::mixOf (owner->name) : words::mainMixName;
    s.subName = owner != nullptr ? slot.text : words::mainStripSub;
    s.identity = owner != nullptr ? colourOf (*owner) : ui::text3;
    s.wash = owner != nullptr ? colourOf (*owner) : Colour();
    s.selected = selectedChannel == -1;
    s.setFader (owner != nullptr ? owner->mixLevelDb : engine.masterDb);
    s.faderHelpName = owner != nullptr ? words::mixFaderName (owner->name) : words::mainFaderName;
    s.faderHelp = owner != nullptr ? words::mixFaderHelp (owner->name) : words::mainFaderHelp;
    s.meterHelp = owner != nullptr ? words::mixMeterHelp (owner->name) : words::mainMeterHelp;
    s.plateHelp = s.faderHelp;

    if (shapeBefore != s.sections[0].rows.size())
        s.contentChanged();
    else
        s.repaint();
}

void MixerPanel::select (int channelId)
{
    selectedChannel = channelId;
    fill();
}

//==============================================================================
void MixerPanel::paint (Graphics& g)
{
    g.fillAll (ui::bg1);
    auto* owner = mixOwner();

    // the toolbar
    g.setColour (ui::bg3);
    g.fillRect (0, 0, getWidth(), barHeight);
    g.setColour (ui::lineDark);
    g.fillRect (0, barHeight - 1, getWidth(), 1);
    g.setColour (ui::text3);
    g.setFont (ui::small());
    g.drawText ("Mix", mixLabel, Justification::centredLeft, false);

    // the band: which mix, a line of facts, and at the right anything that stops it being heard as meant
    // In a player's mix it takes their colour, with a line of it along the top and an "Editing" tag, so it
    // cannot be mistaken for the Main mix (spec 1.6). This is identity colour, never a state colour.
    auto band = bandArea;
    g.setColour (ui::bg2);
    g.fillRect (band);

    if (owner != nullptr)
    {
        const auto colour = colourOf (*owner);
        g.setColour (colour.withAlpha (0.24f));
        g.fillRect (band);
        g.setColour (colour);
        g.fillRect (band.withHeight (3));
    }

    g.setColour (ui::lineDark);
    g.fillRect (band.removeFromBottom (1));
    band.reduce (8, 0);

    if (owner != nullptr)
    {
        band.removeFromRight (backButton.getWidth() + 10);
        const auto tagFont = ui::font (11.0f, ui::Weight::bold);
        const auto tag = band.removeFromLeft (textWidth (tagFont, words::editing) + 12).withSizeKeepingCentre (textWidth (tagFont, words::editing) + 12, 16).translated (0, 1);
        g.setColour (colourOf (*owner));
        g.fillRoundedRectangle (tag.toFloat(), ui::corner);
        g.setColour (ui::textOnLit);
        g.setFont (tagFont);
        g.drawText (words::editing, tag, Justification::centred, false);
        band.removeFromLeft (8);
    }

    const auto name = mixName (selectedMix);
    g.setColour (ui::text1);
    g.setFont (ui::heading());
    const auto nameWidth = textWidth (ui::heading(), name);
    g.drawText (name, band.removeFromLeft (nameWidth), Justification::centredLeft, false);
    band.removeFromLeft (10);

    StringArray facts;

    if (owner != nullptr)
    {
        facts.add (words::playerMixFacts (owner->name));
    }
    else
    {
        auto muted = 0, standby = 0;

        for (const auto& channel : channels)
            if (auto* c = engine.find (channel.id))
            {
                muted += c->muted ? 1 : 0;
                standby += c->standby ? 1 : 0;
            }

        facts.add (words::mainMixFacts);
        facts.add (words::channelCount ((int) channels.size()));

        if (muted > 0)     facts.add (words::mutedCount (muted));
        if (standby > 0)   facts.add (words::standbyCount (standby));
    }

    const auto output = outputOf (selectedMix);
    facts.add (output < 0 ? words::outputOff : shortOutput (Engine::outputName (output)));

    const auto warning = outputWarning (selectedMix);

    if (warning.isNotEmpty())
    {
        const auto width = jmin (band.getWidth() / 2, textWidth (ui::small(), warning) + 16);
        auto right = band.removeFromRight (width);
        g.setColour (ui::warn);
        g.fillEllipse (Rectangle<float> (7.0f, 7.0f).withCentre ({ (float) right.getX() + 4.0f, (float) right.getCentreY() }));
        g.setFont (ui::small());
        g.drawText (warning, right.withTrimmedLeft (12), Justification::centredLeft, true);
        band.removeFromRight (12);
    }

    g.setColour (ui::text3);
    g.setFont (ui::small());
    g.drawText (facts.joinIntoString (" · "), band, Justification::centredLeft, true);

    // the head over the pinned strip
    g.setColour (ui::bg3);
    g.fillRect (pinnedHead);
    g.setColour (ui::lineDark);
    g.fillRect (pinnedHead.withHeight (1).withY (pinnedHead.getBottom() - 1));
    g.fillRect (pinnedHead.withWidth (1));
    g.setColour (ui::text2);
    g.setFont (ui::font (11.0f, ui::Weight::bold));
    g.drawText ("Mix", pinnedHead.reduced (6, 0), Justification::centredLeft, false);

    // with no players: the empty state, centred where the strips would be
    if (channels.empty() && ! emptyArea.isEmpty())
    {
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (words::emptyTitle, emptyArea.withHeight (20), Justification::centred, false);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawFittedText (words::emptyText, emptyArea.withTrimmedTop (26).withHeight (32), Justification::centred, 2, 1.0f);
    }
}

void MixerPanel::resized()
{
    auto area = getLocalBounds();

    // --- the toolbar: the mix selector at the left; the strip width, and room for Record take, at the right
    auto bar = area.removeFromTop (barHeight).withTrimmedBottom (1).reduced (8, 0);
    bar.removeFromRight (toolbarRightReserve);
    const auto inBar = [&bar] (int width, bool fromRight = false)
    {
        auto r = fromRight ? bar.removeFromRight (width) : bar.removeFromLeft (width);
        return r.withSizeKeepingCentre (width, ui::controlHeight);
    };

    narrowButton.setBounds (inBar (58, true));
    wideButton.setBounds (inBar (50, true));
    bar.removeFromRight (12);
    mixLabel = inBar (24);

    auto room = bar.getWidth();
    auto wanted = 0;

    for (auto* b : mixButtons)
        wanted += b->idealWidth() + 2;

    const auto squeeze = wanted > room ? (float) room / (float) wanted : 1.0f;

    for (auto* b : mixButtons)
    {
        b->setBounds (inBar (jmax (30, (int) ((float) b->idealWidth() * squeeze))));
        bar.removeFromLeft (2);
    }

    // --- the band
    bandArea = area.removeFromTop (bandHeight);
    backButton.setBounds (bandArea.withTrimmedRight (8).removeFromRight (118).withSizeKeepingCentre (118, ui::smallHeight + 2).translated (0, 1));

    // --- the mix's own strip, pinned at the right
    auto pinned = area.removeFromRight (ChannelStrip::masterWidth);
    pinnedHead = pinned.removeFromTop (groupHeight);
    masterStrip.setBounds (pinned);

    viewport.setBounds (area);
    layoutStrips();

    // --- with no players, the empty state where the strips would be
    const auto empty = channels.empty();
    stageButton.setVisible (empty);
    addButton.setVisible (empty);
    emptyArea = empty ? area.withSizeKeepingCentre (jmin (420, area.getWidth() - 40), 100) : Rectangle<int>();

    if (empty)
    {
        auto buttons = emptyArea.withTrimmedTop (66).withHeight (ui::controlHeight);
        const auto total = 96 + 8 + 104;
        buttons = buttons.withSizeKeepingCentre (total, ui::controlHeight);
        stageButton.setBounds (buttons.removeFromLeft (96));
        buttons.removeFromLeft (8);
        addButton.setBounds (buttons);
    }

    repaint();
}

void MixerPanel::layoutStrips()
{
    // Channels stand under their player: a head as wide as the group's strips, then the strips. The strips never
    // grow longer than the window needs (the strip caps its fader at 500 px and leaves the rest blank above).
    const auto width = ChannelStrip::widthOf (narrow ? ChannelStrip::Size::narrow : ChannelStrip::Size::wide);
    const auto scrolls = strips.size() * width > viewport.getWidth();   // (the scroll bar takes its room only when it is there, so faders stay in line with the pinned strip)
    const auto height = jmax (100, viewport.getHeight() - (scrolls ? viewport.getScrollBarThickness() : 0));
    auto x = 0;
    content->heads.clear();

    for (const auto& group : groups)
    {
        const auto left = x;

        for (const auto index : group.channels)
            if (const auto i = stripIds.indexOf (channels[(size_t) index].id); i >= 0)
            {
                strips[i]->setBounds (x, groupHeight, width, height - groupHeight);
                x += width;
            }

        if (x > left)
            content->heads.push_back ({ { left, 0, x - left, groupHeight }, group.name, group.colour, group.ownerId });
    }

    content->setSize (jmax (x, viewport.getWidth()), height);
    content->repaint();
}

void MixerPanel::mouseMove (const MouseEvent& e)
{
    // the band says whose mix this is; anywhere else on the panel itself says nothing
    auto* owner = mixOwner();
    const auto overBand = bandArea.contains (e.getPosition());
    getProperties().set (ui::helpNameId, overBand ? mixName (selectedMix) : String());
    getProperties().set (ui::helpTextId, ! overBand ? String() : owner != nullptr ? words::bandHelp (owner->name) : words::mainMixHelp);
}

//==============================================================================
bool MixerPanel::keyPressed (const KeyPress& key)
{
    if (key.getModifiers().isAnyModifierKeyDown())
        return false;

    const auto c = key.getTextCharacter();

    if (c >= '0' && c <= '9')
    {
        const auto index = c - '0';

        if (index < mixIds.size() && isPositiveAndBelow (index, mixButtons.size()) && mixButtons[index]->isEnabled())
            selectMix (mixIds[index]);

        return true;
    }

    return false;
}

//==============================================================================
namespace
{
var rectIn (const Component& c, Rectangle<int> r, const Component& window)
{
    const auto at = window.getLocalArea (&c, r);
    auto* o = new DynamicObject();
    o->setProperty ("x", at.getX());
    o->setProperty ("y", at.getY());
    o->setProperty ("w", at.getWidth());
    o->setProperty ("h", at.getHeight());
    return var (o);
}

var describeStrip (const ChannelStrip& s, int id, const Component& window)
{
    auto* o = new DynamicObject();
    o->setProperty ("id", id);
    o->setProperty ("name", s.name);
    o->setProperty ("sub", s.subName);
    o->setProperty ("short", s.shortName);
    o->setProperty ("tag", s.tag);
    o->setProperty ("fader", s.hasFader ? var (s.fader()) : var());
    o->setProperty ("meter", s.hasMeter);
    o->setProperty ("standby", s.standby);
    o->setProperty ("quiet", s.quiet);
    o->setProperty ("selected", s.selected);
    o->setProperty ("wash", s.wash.isTransparent() ? String() : s.wash.toDisplayString (true));
    o->setProperty ("narrow", s.size == ChannelStrip::Size::narrow);
    o->setProperty ("faderHelp", s.faderHelpName + ": " + s.faderHelp);
    StringArray letters;

    for (const auto& l : s.letters)
        letters.add (l.letter + (l.state == ChannelStrip::Letter::on ? ":on" : l.state == ChannelStrip::Letter::implied ? ":implied" : ":off") + (l.enabled ? "" : ":disabled"));

    o->setProperty ("letters", letters.joinIntoString (" "));
    Array<var> sections;

    for (int i = 0; i < (int) s.sections.size(); ++i)
    {
        const auto& section = s.sections[(size_t) i];
        auto* so = new DynamicObject();
        so->setProperty ("title", section.title);
        so->setProperty ("open", section.open);
        Array<var> rows;

        for (int j = 0; j < section.rows.size(); ++j)
        {
            const auto& row = section.rows.getReference (j);
            auto* r = new DynamicObject();
            const char* kinds[] { "slot", "send", "text", "tick", "pan", "meter" };
            r->setProperty ("kind", kinds[(int) row.kind]);
            r->setProperty ("text", row.text);
            r->setProperty ("value", row.value);
            r->setProperty ("on", row.on);
            r->setProperty ("empty", row.empty);
            r->setProperty ("tag", row.tag);
            r->setProperty ("light", row.colour.isTransparent() ? String() : row.colour.toDisplayString (false));
            r->setProperty ("help", row.helpName + ": " + row.help);

            if (section.open)
                r->setProperty ("rect", rectIn (s, s.rowArea (i, j), window));

            rows.add (var (r));
        }

        so->setProperty ("rows", rows);
        sections.add (var (so));
    }

    o->setProperty ("sections", sections);

    if (s.hasFader)
        o->setProperty ("faderRect", rectIn (s, s.faderBounds(), window));

    o->setProperty ("rect", rectIn (s, s.getLocalBounds(), window));
    o->setProperty ("visible", s.isShowing());
    return var (o);
}
}

String MixerPanel::test (const StringArray& w)
{
    update();
    const auto verb = w[0];
    const auto stripOf = [this] (int id) -> ChannelStrip* { const auto i = stripIds.indexOf (id); return i >= 0 ? strips[i] : nullptr; };

    if (verb == "mix")
    {
        const auto id = w[1].getIntValue();

        if (id != 0 && (engine.find (id) == nullptr || ! mixIds.contains (id)))
            return "no such mix: " + w[1] + "\n";

        selectMix (id);
    }
    else if (verb == "width")
    {
        auto& b = w[1] == "narrow" ? narrowButton : wideButton;

        if (b.onClick != nullptr)
            b.onClick();
    }
    else if (verb == "select")
    {
        select (w[1] == "none" ? 0 : w[1] == "mix" ? -1 : w[1].getIntValue());
    }
    else if (verb == "fader")
    {
        auto* s = w[1] == "mix" ? &masterStrip : stripOf (w[1].getIntValue());

        if (s == nullptr)
            return "no strip: " + w[1] + "\n";

        s->nudge (w[2].getFloatValue() - s->fader());   // (as the arrow keys and a drag do: through the strip's own callback)
    }
    else if (verb == "scroll")
    {
        viewport.setViewPosition (w[1].getIntValue(), 0);
    }
    else if (verb == "key")
    {
        const auto key = KeyPress::createFromDescription (w.joinIntoString (" ", 1));

        if (! key.isValid() || ! keyPressed (key))
            return "key not taken: " + w.joinIntoString (" ") + "\n";
    }
    else if (verb == "dump")
    {
        auto* window = getTopLevelComponent();
        auto* root = new DynamicObject();
        root->setProperty ("mix", selectedMix);
        root->setProperty ("mixName", mixName (selectedMix));
        root->setProperty ("narrow", narrow);
        root->setProperty ("selected", selectedChannel);
        root->setProperty ("warning", outputWarning (selectedMix));
        root->setProperty ("empty", channels.empty());
        root->setProperty ("scrollX", viewport.getViewPositionX());
        root->setProperty ("contentWidth", content->getWidth());
        root->setProperty ("viewWidth", viewport.getViewWidth());
        root->setProperty ("back", backButton.isVisible());
        Array<var> buttons;

        for (auto* b : mixButtons)
        {
            auto* o = new DynamicObject();
            o->setProperty ("id", b->mixId);
            o->setProperty ("name", b->name);
            o->setProperty ("lit", b->lit);
            o->setProperty ("enabled", b->isEnabled());
            o->setProperty ("rect", rectIn (*b, b->getLocalBounds(), *window));
            buttons.add (var (o));
        }

        root->setProperty ("mixButtons", buttons);
        Array<var> list;

        for (int i = 0; i < strips.size(); ++i)
            list.add (describeStrip (*strips[i], stripIds[i], *window));

        root->setProperty ("strips", list);
        root->setProperty ("master", describeStrip (masterStrip, -1, *window));
        File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
    }
    else if (verb == "view" || verb == "inspector" || verb == "fold" || verb == "moreme" || verb == "copy" || verb == "undocopy")
    {
        return "not built in this stage: " + w.joinIntoString (" ") + "\n";
    }
    else
    {
        return "unknown: mixertab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
