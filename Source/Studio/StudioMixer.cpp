#include "StudioMixer.h"
#include "TrackInput.h"
#include "TrackHeader.h"
#include "StudioEmpty.h"
#include "../ChannelStrip.h"

namespace studio
{
namespace
{
constexpr int effectRows = 4, sendRows = 3;   // at most, the "+" (or "+n more") row included
constexpr double gestureGapMs = 400.0;        // calls closer than this from one strip are one drag: one undo step

String withoutAU (String name)   { return name.startsWith ("AU") ? name.substring (2).trimStart() : name; }
}

//==============================================================================
/** One strip and what its rows do. */
struct MixerPane::Strip
{
    enum class Kind { track, folder, bus, master };
    Kind kind = Kind::track;
    ValueTree track;
    int id = 0;
    ChannelStrip view;
    std::vector<Sec> sections;                                       // which section each of the view's sections is
    std::vector<std::vector<std::function<void (bool)>>> actions;    // [section][row]: a click (true: double-click)
    std::vector<std::vector<ValueTree>> sendBus;                     // [section][row]: the bus a send row goes to
    double lastLevel = 0.0, lastPan = 0.0, lastSend = 0.0;            // when each last changed (Time::getMillisecondCounterHiRes)
    bool automated = false;
};

//==============================================================================
MixerPane::MixerPane (Arrange& arrange)  : a (arrange)
{
    setOpaque (true);
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&strips, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (look::scrollBarSize);
    addAndMakeVisible (pinned);

    for (auto* b : { &recordButton, &newTrackButton })
    {
        addChildComponent (b);
        b->label = b->getName();
        b->outlined = true;
    }

    recordButton.onClick = [this] { if (onRecordTake != nullptr) onRecordTake(); };
    newTrackButton.onClick = [this] { if (onNewTrack != nullptr) onNewTrack(); };
    ui::setHelp (*this, "Song mixer", "Levels of the recorded song. What the band hears live is on the Stage.");
    rebuild();
}

MixerPane::~MixerPane() = default;

void MixerPane::paint (Graphics& g)
{
    g.fillAll (pt::bg2);

    // the line between the strips that scroll and those pinned at the right
    if (pinned.getWidth() > 0)
    {
        g.setColour (pt::line2);
        g.fillRect (pinned.getX() - cardGap - 1, pinned.getY() + 10, 1, pinned.getHeight() - 20);
    }

    // no tracks yet: what to do
    if (recordButton.isVisible())
    {
        const auto area = viewport.getBounds().withSizeKeepingCentre (jmin (viewport.getWidth() - 20, 420), 90).translated (0, -24);
        g.setColour (pt::text1);
        g.setFont (ui::font (15.0f, ui::Weight::medium));
        g.drawText ("No tracks yet", area.withHeight (22), Justification::centred, false);
        g.setColour (pt::text2);
        g.setFont (ui::font (13.0f));
        g.drawText ("Tracks appear here as channel strips once the song has some.", area.withTrimmedTop (26).withHeight (20), Justification::centred, true);
    }
}

void MixerPane::resized()
{
    layOutStrips();
}

//==============================================================================
String MixerPane::playerOf (const ValueTree& track) const
{
    const auto uid = textIn (track, ids::member);

    if (uid.isNotEmpty())
        for (auto* m : a.engine.members)
            if (m->uid == uid)
            {
                const auto* holder = m->ownerId != 0 ? a.engine.find (m->ownerId) : m;
                return holder != nullptr ? holder->name : m->name;
            }

    return {};
}

String MixerPane::plateName (const ValueTree& track, const TrackRow* row) const
{
    // where band-take tracks share an instrument's name, the plate names the player too: "Vocals · Yash" (06 2.2)
    const auto name = textIn (track, ids::name);
    const auto player = playerOf (track);

    if (player.isEmpty() || row == nullptr || row->folderId == 0 || name.containsIgnoreCase (player))
        return name;

    for (const auto& other : const_cast<Arrange&> (a).rows())
        if (other.id != row->id && other.folderId == row->folderId && textIn (other.node, ids::name) == name)
            return name + String::fromUTF8 (" \xc2\xb7 ") + player;

    return name;
}

MixerPane::Strip* MixerPane::stripFor (int trackId)
{
    for (auto& s : list)
        if (s->id == trackId)
            return s.get();

    return nullptr;
}

//==============================================================================
void MixerPane::rebuild()
{
    // The tracks as the timeline shows them (a closed folder's tracks are not among them), less MIDI tracks; then the
    // buses, then the Song master, pinned.
    struct Want { ValueTree track; Strip::Kind kind; };
    std::vector<Want> want;

    for (const auto& row : a.rows())
    {
        if (row.midi)
            continue;

        const auto kind = row.folder ? Strip::Kind::folder : a.project.isBus (row.node) ? Strip::Kind::bus : Strip::Kind::track;

        if (kind != Strip::Kind::bus)
            want.push_back ({ row.node, kind });
    }

    for (const auto& bus : a.project.buses())
        want.push_back ({ bus, Strip::Kind::bus });

    if (const auto master = a.project.masterTrack(); master.isValid())
        want.push_back ({ master, Strip::Kind::master });

    String key;

    for (const auto& w : want)
        key << (int) numberIn (w.track, ids::id) << ":" << (int) w.kind << " ";

    if (key != shownKey)
    {
        shownKey = key;
        list.clear();

        for (const auto& w : want)
        {
            auto s = std::make_unique<Strip>();
            s->kind = w.kind;
            s->track = w.track;
            s->id = (int) numberIn (w.track, ids::id);
            auto* strip = s.get();
            auto& v = s->view;
            const auto pinnedHere = w.kind == Strip::Kind::bus || w.kind == Strip::Kind::master;
            (pinnedHere ? pinned : strips).addAndMakeVisible (v);

            v.size = w.kind == Strip::Kind::folder ? ChannelStrip::Size::folder
                   : w.kind == Strip::Kind::master ? ChannelStrip::Size::master : ChannelStrip::Size::strip;
            v.signedScale = true;
            v.ptLook = true;   // the Stage's strips: charcoal, a lit white cap, white meters (owner, 2026-12-17)
            v.card = w.kind != Strip::Kind::folder;   // Revision S1: a card with its chain (a folder keeps its strip)
            v.readoutCaptions = true;
            v.controlRows = w.kind != Strip::Kind::folder;
            v.noteRow = false;
            v.hasPan = w.kind != Strip::Kind::folder;
            v.hasFader = w.kind != Strip::Kind::folder;

            v.readLevel = [this, strip]
            {
                if (strip->kind != Strip::Kind::folder)
                    return a.levelOf (strip->id);

                auto loudest = 0.0f;   // a folder: the loudest track inside

                for (const auto& t : a.project.tracksIn (strip->track))
                    loudest = jmax (loudest, a.levelOf ((int) numberIn (t, ids::id)));

                return loudest;
            };

            v.onFader = [this, strip] (float db)
            {
                const auto now = Time::getMillisecondCounterHiRes();
                a.setTrackMix (strip->id, ids::gainDb, (double) db, now - strip->lastLevel < gestureGapMs);
                strip->lastLevel = now;
            };

            v.onPan = [this, strip] (float pan)
            {
                const auto now = Time::getMillisecondCounterHiRes();
                a.setTrackMix (strip->id, ids::pan, (double) pan, now - strip->lastPan < gestureGapMs);
                strip->lastPan = now;
            };

            v.onLetter = [this, strip] (int letter, const ModifierKeys& mods)
            {
                const auto property = letter == 0 ? ids::mute : ids::solo;
                const auto on = ! flagIn (strip->track, property);

                if (mods.isAltDown())   // every strip's
                {
                    for (auto& other : list)
                        if (other->kind != Strip::Kind::master || letter == 0)
                            a.setTrackMix (other->id, property, on);
                }
                else if (letter == 1 && mods.isCommandDown())   // solo only this one
                {
                    for (auto& other : list)
                        if (other->id != strip->id && flagIn (other->track, ids::solo))
                            a.setTrackMix (other->id, ids::solo, false);

                    a.setTrackMix (strip->id, ids::solo, true);
                }
                else
                {
                    a.setTrackMix (strip->id, property, on);
                }
            };

            v.onSelect = [this, strip] (bool doubleClick)
            {
                if (a.onTrackClicked != nullptr && strip->kind != Strip::Kind::folder)
                {
                    a.onTrackClicked (strip->id);
                    MessageManager::callAsync ([safe = SafePointer<MixerPane> (this)] { if (safe != nullptr) safe->refresh(); });   // (the plate's selected look)
                }

                if (doubleClick && a.askName != nullptr && ! a.locked())
                {
                    auto track = strip->track;
                    a.askName ("Rename track", textIn (track, ids::name), [this, track] (const String& name)
                    {
                        if (name.trim().isNotEmpty() && ! a.locked())
                        {
                            a.project.beginEdit ("Rename track");
                            a.project.set (track, ids::name, name.trim());
                        }
                    });
                }
            };

            v.onFolder = [this, strip] (bool every)
            {
                const auto open = ! flagIn (strip->track, ids::open);

                if (every)
                {
                    for (const auto& row : a.rows())
                        if (row.folder)
                            a.setFolderOpen (row.id, open);
                }
                else
                {
                    a.setFolderOpen (strip->id, open);
                }
            };

            v.onSection = [this, strip] (int section, bool)
            {
                if (section < 0 || section >= (int) strip->sections.size())
                    return;

                switch (strip->sections[(size_t) section])
                {
                    case Sec::effects:  showEffects = effectsShut ? true : ! showEffects; effectsShut = false; break;
                    case Sec::sends:    showSends = sendsShut ? true : ! showSends; sendsShut = false; break;
                    case Sec::output:   showOutput = ! showOutput; break;
                    case Sec::source:   return;
                }

                refresh();
                layOutStrips();
            };

            v.onRow = [strip] (int section, int row, bool doubleClick)
            {
                if (section >= 0 && section < (int) strip->actions.size() && row >= 0 && row < (int) strip->actions[(size_t) section].size())
                    if (auto& act = strip->actions[(size_t) section][(size_t) row]; act != nullptr)
                        act (doubleClick);
            };

            v.onRowValue = [this, strip] (int section, int row, float value)
            {
                if (section < 0 || section >= (int) strip->sendBus.size() || row < 0 || row >= (int) strip->sendBus[(size_t) section].size())
                    return;

                const auto bus = strip->sendBus[(size_t) section][(size_t) row];

                if (! bus.isValid() || a.locked())
                    return;

                const auto now = Time::getMillisecondCounterHiRes();

                if (now - strip->lastSend >= gestureGapMs)
                    a.project.beginEdit ("Send level");

                strip->lastSend = now;
                a.project.setSend (strip->track, bus, (double) value, true);
            };

            v.onMessage = [this] (const String& words) { a.say (words); };
            list.push_back (std::move (s));
        }
    }

    for (auto& s : list)
        fill (*s);

    const auto noTracks = std::none_of (list.begin(), list.end(), [] (const auto& s) { return s->kind == Strip::Kind::track || s->kind == Strip::Kind::folder; });
    recordButton.setVisible (noTracks);
    newTrackButton.setVisible (noTracks);

    if (noTracks)   // (its target named, as the empty song's button and the toolbar's: "Record take · Band")
    {
        const auto words = recordTakeWords (a.daw.recordTarget());
        recordButton.label = words;
        ui::setHelp (recordButton, words, "Records what it names: everyone in the band, or the armed tracks. R record, Space stop");
    }

    layOutStrips();
    repaint();
}

//==============================================================================
void MixerPane::fill (Strip& s)
{
    auto& v = s.view;
    const auto& track = s.track;
    const TrackRow* row = nullptr;

    for (const auto& r : a.rows())
        if (r.id == s.id)
            row = &r;

    const auto locked = a.locked (false);
    const auto audio = textIn (track, ids::kind) == "audio" || s.kind == Strip::Kind::bus || s.kind == Strip::Kind::master;
    const auto player = playerOf (track);
    const auto name = plateName (track, row);

    v.identity = row != nullptr ? row->colour : look::colourOf (track);
    {
        const Member* who = nullptr;

        for (auto* m : a.engine.members)
            if (m->uid == textIn (track, ids::member))
                who = m;

        v.icon = s.kind == Strip::Kind::master ? pt::Icon::mix : s.kind == Strip::Kind::bus ? pt::Icon::module
               : who != nullptr ? pt::iconFor (*who) : a.project.takesInput (track) ? pt::Icon::socket : pt::Icon::wave;
        const auto into = a.project.outputOf (track);
        v.outputIcon = s.kind == Strip::Kind::master ? pt::Icon::speaker : into.isValid() && a.project.isBus (into) && ! a.project.isMaster (into) ? pt::Icon::module : pt::Icon::mix;
    }
    v.name = name;
    v.subLead = {};
    v.subName = s.kind == Strip::Kind::master ? String ("To Main mix") : s.kind == Strip::Kind::bus ? String ("Bus")
              : s.kind == Strip::Kind::folder ? String ("folder")
              : player.isNotEmpty() && name.containsIgnoreCase (player)   // ("Vocals · Yash": the player is named already; the kind instead, 06 2.2)
                  ? (textIn (track, ids::source) == "dry" ? String ("dry") : String ("wet"))
              : player;
    v.selected = a.selectedTrack == s.id;
    v.quiet = flagIn (track, ids::mute) || (row != nullptr && ! row->audible);
    v.wash = a.daw.isRecording() && a.liveTakes.count (s.id) != 0 ? pt::rec.withAlpha (0.10f) : Colour();
    v.groupLine = row != nullptr && row->folderId != 0 ? v.identity.withAlpha (0.8f) : Colour();
    v.folderOpen = row == nullptr || row->open;

    // the letters: M S (the Song master: M, its S disabled)
    const auto mutedBySolo = row != nullptr && ! row->audible && ! flagIn (track, ids::mute);
    v.letters.clear();
    ChannelStrip::Letter m { "M", look::mutedLit, look::mutedLit.withAlpha (0.45f),
                             flagIn (track, ids::mute) ? ChannelStrip::Letter::on : mutedBySolo ? ChannelStrip::Letter::implied : ChannelStrip::Letter::off,
                             true, "Mute", "Silences this track in the song. M" };
    ChannelStrip::Letter so { "S", ui::solo, ui::solo.withAlpha (0.45f), flagIn (track, ids::solo) ? ChannelStrip::Letter::on : ChannelStrip::Letter::off,
                              s.kind != Strip::Kind::master, "Solo", String::fromUTF8 ("Hear only the soloed tracks. S \xc2\xb7 \xe2\x8c\x98 Click only this") };

    if (s.kind == Strip::Kind::folder)
    {
        // a folder with a muted or soloed track inside: its letters dim
        for (const auto& t : a.project.tracksIn (track))
        {
            if (m.state == ChannelStrip::Letter::off && flagIn (t, ids::mute))   m.state = ChannelStrip::Letter::implied;
            if (so.state == ChannelStrip::Letter::off && flagIn (t, ids::solo))  so.state = ChannelStrip::Letter::implied;
        }

        m.help = "Silences every track in this folder. M";
        so.help = "Hear only this folder's tracks (and others soloed).";
    }

    v.letters.add (m);
    v.letters.add (so);

    // the sections
    v.sections.clear();
    s.sections.clear();
    s.actions.clear();
    s.sendBus.clear();

    const auto add = [&] (Sec which, ChannelStrip::Section section)
    {
        v.sections.push_back (std::move (section));
        s.sections.push_back (which);
        s.actions.emplace_back();
        s.sendBus.emplace_back();
    };

    if (s.kind != Strip::Kind::folder && ! tight)
    {
        // 1. the source: plain words, not a button
        ChannelStrip::Section source;
        const auto pair = a.project.pluginOutOf (track);
        source.title = s.kind == Strip::Kind::master ? String ("All") : s.kind == Strip::Kind::bus ? String ("In")
                     : pair > 0 ? "out " + String (pair * 2 - 1) + "/" + String (pair * 2)
                     : textIn (track, ids::source) == "dry" ? String ("Dry") : player.isNotEmpty() ? String ("Wet")
                     : a.project.takesInput (track) ? trackinput::chainWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track))   // (T8: Input 1, or Files)
                     : String ("Audio");
        source.canClose = false;
        source.role = ChannelStrip::Section::Role::source;
        source.helpName = source.title;
        source.help = s.kind == Strip::Kind::master ? "Everything in the song passes through it last, on its way to the Main mix. "
                                                      "Drums and keys played through a MIDI plugin go straight to the Main mix, not through it."
                    : s.kind == Strip::Kind::bus ? "What tracks play into it or send to it. It plays into the Song master."
                    : source.title == "Dry" ? player + "'s instrument as it came in, before the amp and effects."
                    : source.title == "Wet" ? player + "'s sound as it was heard in the room."
                    : a.project.takesInput (track) ? (a.project.inputOf (track) < 0 ? String ("No input: it plays its files. Choose an input in its chain (D) to record on it.")
                                                                                      : "It records " + trackinput::inputWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track))
                                                                                            + " as it comes in. Arm it and choose Hear it on its header.")
                    : "Where this track's sound comes from.";
        add (Sec::source, source);
    }

    if (audio && s.kind != Strip::Kind::folder && ! tight)
    {
        // 2. the effects: a light and a name each; "+" adds one; more than there is room for: "+n more"
        ChannelStrip::Section fx;
        const auto effects = a.project.effectsOf (track);
        const auto open = showEffects && ! effectsShut;
        fx.title = open ? String ("Effects") : effects.isEmpty() ? String ("Effects") : "Effects " + String (effects.size());
        fx.open = open || v.card;
        fx.role = ChannelStrip::Section::Role::effects;
        fx.helpName = "Effects";
        fx.help = "Show or hide the effect rows on every strip.";
        add (Sec::effects, fx);
        auto& section = v.sections.back();
        auto& acts = s.actions.back();
        const auto fits = (int) effects.size() + 1 <= effectRows;
        const auto named = fits ? effects.size() : effectRows - 1;
        const auto trackId = s.id;

        for (int i = 0; i < named; ++i)
        {
            const auto& fxTree = effects.getReference (i);
            const auto on = ! flagIn (fxTree, ids::bypass);
            ChannelStrip::Row r;
            r.kind = ChannelStrip::Row::Kind::slot;
            r.text = withoutAU (effectName (fxTree));
            r.colour = on ? pt::ok : pt::text3.withAlpha (0.35f);
            r.enabled = ! locked;
            r.helpName = r.text;
            r.help = "Effect " + String (i + 1) + " on " + name + (on ? "" : " (off)") + ". Click show it in Effects";
            section.rows.add (r);
            const auto effectId = (int) numberIn (fxTree, ids::id);
            acts.push_back ([this, trackId, effectId] (bool) { if (! a.locked()) a.openEffect (trackId, effectId); });
        }

        ChannelStrip::Row last;
        last.kind = ChannelStrip::Row::Kind::slot;
        last.empty = true;
        last.enabled = ! locked;

        if (fits)
        {
            last.text = "+";
            last.helpName = "Add effect";
            last.help = "Choose a plugin to put on this track, after the ones already here.";
            acts.push_back ([this, track, &v] (bool) { if (! a.locked()) showAddEffectMenu (a, track, &v); });
        }
        else
        {
            last.text = "+" + String (effects.size() - named) + " more";
            last.helpName = "Effects";
            last.help = "This track has " + String (effects.size()) + " effects. Click show them in Effects";
            const auto effectId = (int) numberIn (effects.getReference (named), ids::id);
            acts.push_back ([this, trackId, effectId] (bool) { if (! a.locked()) a.openEffect (trackId, effectId); });
        }

        section.rows.add (last);
    }

    if (s.kind == Strip::Kind::track && audio && ! tight)
    {
        // 3. the sends: the bus, its level as a bar to drag; "+" adds one
        ChannelStrip::Section sends;
        const auto list_ = a.project.sendsOf (track);
        const auto open = showSends && ! sendsShut;
        sends.title = open || list_.isEmpty() ? String ("Sends") : "Sends " + String (list_.size());
        sends.open = open || v.card;
        sends.role = ChannelStrip::Section::Role::sends;
        sends.helpName = "Sends";
        sends.help = "Show or hide the send rows on every strip.";
        add (Sec::sends, sends);
        auto& section = v.sections.back();
        auto& acts = s.actions.back();
        auto& buses = s.sendBus.back();

        for (int i = 0; i < list_.size() && i < sendRows - 1; ++i)
        {
            const auto& send = list_.getReference (i);
            ChannelStrip::Row r;
            r.kind = ChannelStrip::Row::Kind::send;
            r.text = textIn (send.bus, ids::name);
            r.value = (float) send.gainDb;
            r.colour = look::colourOf (send.bus);
            r.edge = true;
            r.enabled = ! locked;
            r.helpName = "Send to " + r.text;
            r.help = "How much of " + name + " is also sent to the " + r.text + " bus. "
                   + String::fromUTF8 ("Drag sideways change \xc2\xb7 \xe2\x87\xa7 Drag fine \xc2\xb7 Double-click type a value \xc2\xb7 \xe2\x8c\xa5 Click remove");
            section.rows.add (r);
            const auto bus = send.bus;
            acts.push_back ([this, track, bus] (bool)
            {
                if (ModifierKeys::getCurrentModifiers().isAltDown() && ! a.locked())
                {
                    a.project.beginEdit ("Remove send");
                    a.project.setSend (track, bus, -12.0, false);
                }
            });
            buses.push_back (bus);
        }

        ChannelStrip::Row plus;
        plus.kind = ChannelStrip::Row::Kind::slot;
        plus.empty = true;
        plus.text = "+";
        plus.enabled = ! locked;
        plus.helpName = "Add send";
        plus.help = "Send a copy of this track to a bus, for a shared reverb or a group.";
        section.rows.add (plus);
        acts.push_back ([this, track, &v] (bool) { if (! a.locked()) showRoutingMenu (a, track, &v); });
        buses.push_back ({});
    }

    if (audio && s.kind != Strip::Kind::folder && ! tight)
    {
        // 4. the output: a menu on a track; plain words on a bus and the Song master
        ChannelStrip::Section out;
        out.title = "Output";
        out.open = showOutput || v.card;
        out.role = ChannelStrip::Section::Role::output;
        out.helpName = "Output";
        out.help = "Where this track plays into: the Song master, or a bus.";
        add (Sec::output, out);
        ChannelStrip::Row r;
        const auto into = a.project.outputOf (track);

        if (s.kind == Strip::Kind::track)
        {
            r.kind = ChannelStrip::Row::Kind::slot;
            r.text = into.isValid() ? textIn (into, ids::name) : String ("Song master");
            r.menu = true;
            r.enabled = ! locked;
            r.helpName = "Output";
            r.help = "Where this track plays into: the Song master, or a bus.";
            s.actions.back().push_back ([this, track, &v] (bool) { if (! a.locked()) showRoutingMenu (a, track, &v); });
        }
        else
        {
            r.kind = ChannelStrip::Row::Kind::text;
            r.text = s.kind == Strip::Kind::master ? String ("Main mix") : String ("Song master");
            s.actions.back().push_back (nullptr);
        }

        v.sections.back().rows.add (r);
        s.sendBus.back().push_back ({});
    }

    // pan: "doubled" on a doubled recording, which takes no change
    v.pan = (float) (double) track.getProperty (ids::pan, 0.0);
    v.panDoubled = s.kind == Strip::Kind::track && a.project.isDoubled (track);
    v.panHelpName = "Pan";
    v.panHelp = "Left or right. Double-click centre.";
    v.panDoubledHelpName = "Pan doubled";
    v.panDoubledHelp = "This recording was made with the Doubler on, so it plays on both sides. Its pan is not used.";

    // the fader
    if (! s.automated)
        v.setFader ((float) (double) track.getProperty (ids::gainDb, 0.0));

    v.faderHelpName = name + " level";
    v.faderHelp = s.kind == Strip::Kind::master ? "How loud the whole song plays into the Main mix. Drums and keys played through a MIDI plugin go straight to the Main mix, not through the Song master."
                : "How loud " + name + " plays in the song.";
    v.plateHelp = s.kind == Strip::Kind::master ? "Song master. Everything in the song passes through it last, on its way to the Main mix. "
                                                  "Drums and keys played through a MIDI plugin go straight to the Main mix, not through it. Click select"
                : name + (player.isNotEmpty() ? ". " + player : String()) + String::fromUTF8 (". Click select \xc2\xb7 Double-click rename");
    v.folderHelpName = name;
    v.folderHelp = String (a.project.tracksIn (track).size()) + " tracks, shown as one strip. The meter is the loudest track inside. Click open or close";
    v.contentChanged();
}

//==============================================================================
void MixerPane::layOutStrips()
{
    // Revision S1: the strips are cards sharing the width evenly (never narrower than cardMin: then the tracks scroll);
    // the buses and the Song master at the right after a line; a folder keeps its narrow strip
    auto area = getLocalBounds().reduced (12, 0).withTrimmedTop (10).withTrimmedBottom (10);
    const auto height = jmax (200, area.getHeight() - look::scrollBarSize);
    auto pinnedCount = 0, trackCount = 0, folders = 0;

    for (auto& s : list)
    {
        if (s->view.getParentComponent() == &pinned)   ++pinnedCount;
        else if (s->kind == Strip::Kind::folder)       ++folders;
        else                                           ++trackCount;
    }

    const auto pinnedWidth = pinnedCount > 0 ? pinnedCount * pinnedCardWidth + (pinnedCount - 1) * cardGap + 2 * cardGap + 1 : 0;
    pinned.setBounds (area.removeFromRight (pinnedWidth).withTrimmedLeft (pinnedCount > 0 ? 2 * cardGap + 1 : 0).withHeight (height));
    viewport.setBounds (area.withHeight (area.getHeight()));
    const auto spare = area.getWidth() - folders * (trackWidth + cardGap);
    const auto cardWidth = trackCount > 0 ? jlimit (cardMin, cardMax, (spare - (trackCount - 1) * cardGap) / trackCount) : cardMin;

    int xs = 0, xp = 0;

    for (auto& s : list)
    {
        auto& v = s->view;
        const auto isPinned = v.getParentComponent() == &pinned;
        const auto width = s->kind == Strip::Kind::folder ? trackWidth : isPinned ? pinnedCardWidth : cardWidth;
        auto& x = isPinned ? xp : xs;
        v.nameLines = 1;
        v.reservedTop = 0;
        v.setBounds (x, 0, width, height);
        v.contentChanged();
        x += width + cardGap;
    }

    strips.setSize (jmax (1, xs - cardGap), height);

    const auto recordWidth = GlyphArrangement::getStringWidthInt (ui::strong(), recordButton.label) + 40;
    const auto buttons = viewport.getBounds().withSizeKeepingCentre (recordWidth + 130, 28).translated (0, 34);
    recordButton.setBounds (buttons.withWidth (recordWidth));
    newTrackButton.setBounds (buttons.withTrimmedLeft (recordWidth + 10));
}

void MixerPane::refresh()
{
    rebuild();
}

void MixerPane::tick()
{
    // a take starting or ending: the rows it locks, and the red wash on the strips it records
    if (const auto recordingNow = a.daw.isRecording(); recordingNow != wasRecording || (recordingNow && a.liveTakes.size() != washedCount))
    {
        wasRecording = recordingNow;
        washedCount = a.liveTakes.size();
        refresh();
    }

    const auto position = a.daw.position();

    for (auto& s : list)
    {
        auto& v = s->view;

        if (s->kind != Strip::Kind::folder)
        {
            // a fader whose level follows a line on the timeline moves with it
            s->automated = a.hasAutomation (s->track, false);

            if (s->automated)
                v.setFader ((float) a.automatedValue (s->track, false, position));

            if (a.hasAutomation (s->track, true) && ! v.panDoubled)
                v.setPan ((float) a.automatedValue (s->track, true, position));
        }

        v.tick();
    }
}

//==============================================================================
var MixerPane::describe()
{
    auto* o = new DynamicObject();
    Array<var> all;

    for (auto& s : list)
    {
        auto& v = s->view;
        auto* d = new DynamicObject();
        const auto onView = getLocalArea (&v, v.getLocalBounds());
        d->setProperty ("id", s->id);
        d->setProperty ("kind", s->kind == Strip::Kind::folder ? "folder" : s->kind == Strip::Kind::bus ? "bus" : s->kind == Strip::Kind::master ? "master" : "track");
        d->setProperty ("name", v.name);
        d->setProperty ("sub", v.subName);
        d->setProperty ("nameCut", v.nameIsCut());
        d->setProperty ("pinned", v.getParentComponent() == &pinned);
        d->setProperty ("x", onView.getX());
        d->setProperty ("y", onView.getY());
        d->setProperty ("w", onView.getWidth());
        d->setProperty ("h", onView.getHeight());
        d->setProperty ("shown", viewport.getBounds().intersects (onView) || v.getParentComponent() == &pinned);
        d->setProperty ("fader", v.fader());
        d->setProperty ("faderTop", getLocalArea (&v, v.faderBounds()).getY());
        d->setProperty ("faderRect", Array<var> { getLocalArea (&v, v.faderBounds()).getX(), getLocalArea (&v, v.faderBounds()).getY(),
                                                  v.faderBounds().getWidth(), v.faderBounds().getHeight() });
        d->setProperty ("pan", v.panShown());
        d->setProperty ("panDoubled", v.panDoubled);
        d->setProperty ("selected", v.selected);
        d->setProperty ("quiet", v.quiet);
        d->setProperty ("wash", ! v.wash.isTransparent());
        d->setProperty ("folderOpen", v.folderOpen);

        Array<var> letters;

        for (int i = 0; i < v.letters.size(); ++i)
        {
            auto* l = new DynamicObject();
            const auto r = getLocalArea (&v, v.letterBounds (i));
            l->setProperty ("letter", v.letters[i].letter);
            l->setProperty ("state", v.letters[i].state == ChannelStrip::Letter::on ? "on" : v.letters[i].state == ChannelStrip::Letter::implied ? "implied" : "off");
            l->setProperty ("enabled", v.letters[i].enabled);
            l->setProperty ("rect", Array<var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() });
            letters.add (var (l));
        }

        d->setProperty ("letters", letters);

        Array<var> sections;

        for (int i = 0; i < (int) v.sections.size(); ++i)
        {
            const auto& sec = v.sections[(size_t) i];
            auto* x = new DynamicObject();
            x->setProperty ("title", sec.title);
            x->setProperty ("open", sec.open);
            Array<var> rows;

            for (int j = 0; j < sec.rows.size(); ++j)
            {
                auto* r = new DynamicObject();
                const auto& row = sec.rows.getReference (j);
                const auto at = sec.open ? getLocalArea (&v, v.rowArea (i, j)) : Rectangle<int>();
                r->setProperty ("text", row.text);
                r->setProperty ("kind", row.kind == ChannelStrip::Row::Kind::send ? "send" : row.kind == ChannelStrip::Row::Kind::text ? "text" : "slot");
                r->setProperty ("value", row.value);
                r->setProperty ("on", row.colour == pt::ok);
                r->setProperty ("enabled", row.enabled);
                r->setProperty ("rect", Array<var> { at.getX(), at.getY(), at.getWidth(), at.getHeight() });
                rows.add (var (r));
            }

            x->setProperty ("rows", rows);
            sections.add (var (x));
        }

        d->setProperty ("sections", sections);
        all.add (var (d));
    }

    o->setProperty ("strips", all);
    o->setProperty ("empty", recordButton.isVisible());
    o->setProperty ("showEffects", showEffects && ! effectsShut);
    o->setProperty ("showSends", showSends && ! sendsShut);
    o->setProperty ("showOutput", showOutput);
    o->setProperty ("tight", tight);
    o->setProperty ("viewport", Array<var> { viewport.getX(), viewport.getY(), viewport.getWidth(), viewport.getHeight() });
    o->setProperty ("scrollX", viewport.getViewPositionX());
    return var (o);
}
}
