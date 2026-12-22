#include "StudioInspector.h"
#include "TrackInput.h"
#include "../ChannelStrip.h"
#include <deque>

namespace studio
{
namespace
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");

// the same eight colours as a track's own colour in its header's menu (TrackHeader.cpp)
const char* const handColours[] = { "ff4f9df7", "fff7a64f", "ff5fd38d", "ffe5647a", "ffb58cf2", "ffe8d24a", "ff4fd3d9", "fff28cc8" };
const char* const handColourNames[] = { "Blue", "Orange", "Green", "Rose", "Violet", "Yellow", "Teal", "Pink" };

constexpr int inset = 12, labelWidth = 78, rowHeight = 24, titleHeight = 26, buttonHeight = 22;

Font titleFont()     { return pt::font (11.0f, ui::Weight::bold).withExtraKerningFactor (0.08f); }   // a section's title: the Stage's label, upper case
Font textFont()      { return ui::body(); }                           // readings, 13
Font sentenceFont()  { return ui::body(); }

int textHeight (const String& text, const Font& font, int width)
{
    AttributedString s;
    s.append (text, font);
    s.setWordWrap (AttributedString::byWord);
    TextLayout layout;
    layout.createLayout (s, (float) jmax (10, width));
    return (int) std::ceil (layout.getHeight());
}

void drawWrapped (Graphics& g, const String& text, const Font& font, Colour colour, Rectangle<int> area,
                  Justification justification = Justification::topLeft)
{
    AttributedString s;
    s.append (text, font, colour);
    s.setWordWrap (AttributedString::byWord);
    s.setJustification (justification);
    TextLayout layout;
    layout.createLayout (s, (float) area.getWidth());
    layout.draw (g, area.toFloat());
}

String when (const String& iso)
{
    if (iso.isEmpty())
        return {};

    const auto t = Time::fromISO8601 (iso);
    const auto now = Time::getCurrentTime();
    const auto clock = t.formatted ("%H:%M");

    if (t.getYear() == now.getYear() && t.getDayOfYear() == now.getDayOfYear())
        return "today " + clock;

    if ((now - t).inDays() < 2.0 && now.getDayOfYear() != t.getDayOfYear() && (now - RelativeTime::days (1)).getDayOfYear() == t.getDayOfYear())
        return "yesterday " + clock;

    return t.formatted ("%e %b ").trimStart() + clock;
}
}

String inspectorLevel (double db)
{
    if (db <= ChannelStrip::lowestDb + 0.01)
        return "off";

    return look::decibels (db).replace (" dB", String::fromUTF8 ("\xc2\xa0" "dB"));   // (the number and its unit stay on one line)
}

//==============================================================================
/** What scrolls in the inspector: the lines it reads out, laid out down its width, and the few buttons among them. */
struct StudioInspector::Content final : public Component
{
    struct Line
    {
        enum class Kind { title, name, sentence, row, way, buttons, colours, letters, gap };
        Kind kind = Kind::row;
        String section;                  // the section it belongs to (a closed section shows its title only)
        String left, right;              // title: title, dim words; row: label, value; way: name, words; sentence: words
        bool lit = false;                // way: playing
        Colour colour;                   // name: the stripe; sentence: the words' colour if not the usual
        String helpName, help;
        std::vector<Component*> controls;
        Rectangle<int> area;
    };

    /** A letter button (R, M, S) as every strip and header draws one. */
    struct Letter final : public Component
    {
        ChannelStrip::Letter letter;
        std::function<void (const ModifierKeys&)> onClick;
        void paint (Graphics& g) override   { ChannelStrip::drawLetter (g, getLocalBounds(), letter, isMouseOver() && letter.enabled); }
        void mouseEnter (const MouseEvent&) override   { repaint(); }
        void mouseExit (const MouseEvent&) override    { repaint(); }
        void mouseDown (const MouseEvent& e) override  { if (letter.enabled && onClick != nullptr) onClick (e.mods); }
    };

    /** The colours a track can be given by hand, the one it has ringed. */
    struct Swatches final : public Component
    {
        std::vector<Colour> colours;
        int current = -1, over = -1;
        std::function<void (int)> onChoose;

        Rectangle<int> box (int i) const   { return { i * 22, 2, 18, 18 }; }
        int at (Point<int> p) const        { for (int i = 0; i < (int) colours.size(); ++i) if (box (i).contains (p)) return i; return -1; }

        void paint (Graphics& g) override
        {
            for (int i = 0; i < (int) colours.size(); ++i)
            {
                const auto b = box (i).toFloat();
                g.setColour (colours[(size_t) i]);
                g.fillRoundedRectangle (b.reduced (2.0f), 3.0f);

                if (i == current || i == over)
                {
                    g.setColour (i == current ? pt::text1 : pt::text3);
                    g.drawRoundedRectangle (b.reduced (0.5f), 4.5f, 1.5f);
                }
            }
        }

        void mouseMove (const MouseEvent& e) override  { if (const auto i = at (e.getPosition()); i != over) { over = i; repaint(); } }
        void mouseExit (const MouseEvent&) override    { over = -1; repaint(); }
        void mouseDown (const MouseEvent& e) override  { if (const auto i = at (e.getPosition()); i >= 0 && onChoose != nullptr) onChoose (i); }
    };

    explicit Content (StudioInspector& o)  : owner (o), a (o.a) {}

    StudioInspector& owner;
    Arrange& a;
    std::deque<Line> lines;   // a deque: add() hands out references that later adds must not move
    std::vector<std::unique_ptr<Component>> controls;
    std::vector<std::pair<String, String>> buttonsShown;   // (for describe: label, section)
    int over = -1;
    bool empty = true;

    //==========================================================================
    Member* memberOf (const ValueTree& track) const
    {
        const auto uid = textIn (track, ids::member);

        if (uid.isNotEmpty())
            for (auto* m : a.engine.members)
                if (m->uid == uid)
                    return m;

        return nullptr;
    }

    String playerOf (const Member& m) const
    {
        const auto* holder = m.ownerId != 0 ? a.engine.find (m.ownerId) : &m;
        return holder != nullptr ? holder->name : m.name;
    }

    Line& add (Line::Kind kind, const String& section, const String& left = {}, const String& right = {})
    {
        Line line;
        line.kind = kind;
        line.section = section;
        line.left = left;
        line.right = right;
        lines.push_back (line);
        return lines.back();
    }

    IconButton& button (Line& line, const String& label, const String& key, std::function<void()> click, const String& helpName, const String& help)
    {
        auto b = std::make_unique<IconButton> (label, Path());
        b->label = key.isEmpty() ? label : label + "  " + key;
        b->outlined = true;
        b->onClick = std::move (click);
        ui::setHelp (*b, helpName, help);
        auto& ref = *b;
        line.controls.push_back (b.get());
        buttonsShown.push_back ({ label, line.section });
        addAndMakeVisible (*b);
        controls.push_back (std::move (b));
        return ref;
    }

    void letter (Line& line, const String& l, Colour lit, Colour dim, bool on, bool enabled, const String& helpName, const String& help,
                 std::function<void (const ModifierKeys&)> click)
    {
        auto b = std::make_unique<Letter>();
        b->letter.letter = l;
        b->letter.lit = lit;
        b->letter.dim = dim;
        b->letter.state = on ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
        b->letter.enabled = enabled;
        b->onClick = std::move (click);
        ui::setHelp (*b, helpName, help);
        line.controls.push_back (b.get());
        addAndMakeVisible (*b);
        controls.push_back (std::move (b));
    }

    //==========================================================================
    void build()
    {
        lines.clear();
        buttonsShown.clear();
        controls.clear();   // (after the lines that pointed at them)
        over = -1;

        const auto track = a.project.trackWithId (owner.shownTrack);
        empty = ! track.isValid();

        if (empty)
            return;

        const auto id = owner.shownTrack;
        const auto kind = textIn (track, ids::kind);
        const auto folder = kind == "folder", midi = kind == "midi";
        const auto bus = a.project.isBus (track), master = a.project.isMaster (track);
        const auto dry = ! midi && ! folder && textIn (track, ids::source) == "dry";
        const auto pair = a.project.pluginOutOf (track);
        auto* m = memberOf (track);
        const auto uid = textIn (track, ids::member);
        const auto player = m != nullptr ? playerOf (*m) : String();
        const auto name = textIn (track, ids::name);
        const auto bandFolder = a.daw.bandFolder (false);
        const auto inBand = bandFolder.isValid() && (a.project.folderOf (track) == bandFolder || track == bandFolder);
        const auto soundName = m != nullptr && m->plugin.has_value() ? m->plugin->name : String();
        const auto ampLike = m != nullptr && (m->type == InstrumentType::guitar || m->type == InstrumentType::bass);

        // --- the plate: colour, name, R M S, what the track is
        {
            auto& plate = add (Line::Kind::name, "plate", name);
            plate.colour = look::colourOf (track);
            plate.helpName = name;
            plate.help = "The track's name. Double-click rename";

            const auto canArm = ! folder && ! bus && ! master && ! a.project.hasBacking (track);   // (an imported song's tracks record nothing)

            const auto audioTrack = trackinput::isAudioTrack (a, track);

            if (canArm)
                letter (plate, "R", pt::rec, ui::recDim, flagIn (track, ids::armed), audioTrack ? a.daw.canRecord (track) || flagIn (track, ids::armed) : m != nullptr,
                        "Record", audioTrack ? (a.daw.canRecord (track) ? String ("Record its input when Record take is pressed") : a.daw.trackInputProblem (id) + ". Choose an input in its chain (D)")
                                  : m != nullptr ? "Record this track when Record take is pressed. Shift R" : "Its player is not in the band: add them on the Stage to record them",
                        [this, track, audioTrack] (const ModifierKeys&)
                        {
                            if (auto* who = memberOf (track))
                                a.daw.armMember (who->id, ! flagIn (track, ids::armed),
                                                 a.project.folderOf (track).isValid() && a.project.folderOf (track) == a.daw.bandFolder (false));
                            else if (audioTrack)
                            {
                                const auto trackId = (int) numberIn (track, ids::id);
                                const auto on = ! flagIn (track, ids::armed);

                                if (a.daw.armTrack (trackId, on))
                                {
                                    if (on)   trackinput::sayArmed (a, trackId);
                                    else      trackinput::sayDisarmed (a, trackId);
                                }
                            }
                        });

            letter (plate, "M", pt::mute, ui::muteDim, flagIn (track, ids::mute), true, "Mute", "Silences this track in the song. M",
                    [this, track] (const ModifierKeys&) { const auto on = ! flagIn (track, ids::mute); a.project.beginEdit (on ? "Mute track" : "Unmute track"); a.project.set (track, ids::mute, on); });

            if (! master)
                letter (plate, "S", ui::solo, ui::soloDim, flagIn (track, ids::solo), true, "Solo", "Hear only the soloed tracks. S",
                        [this, track] (const ModifierKeys&) { const auto on = ! flagIn (track, ids::solo); a.project.beginEdit (on ? "Solo track" : "Unsolo track"); a.project.set (track, ids::solo, on); });

            String what;
            const auto instrument = m != nullptr ? a.engine.instrumentName (*m).toLowerCase() : name;

            if (master)                 what = "The Song master: everything in the song passes through it on its way to the Main mix.";
            else if (bus)               what = "A bus: tracks play into it or send a share of their sound to it.";
            else if (folder && track == bandFolder)
                what = "The band's takes: every instrument recorded at once, one row each.";
            else if (folder)            what = "A folder of " + String (a.project.tracksIn (track).size()) + " tracks. Its M and S act on all of them.";
            else if (a.project.hasBacking (track))   // an imported song's Original, or a part of it (U5)
            {
                const auto song = textIn (a.project.importOf (track), ids::name);
                what = textIn (track, ids::stem).isEmpty() ? song + ": the imported song. A song to play along to, never in a take."
                                                           : "A part of " + song + ", separated from it. Never in a take.";
            }
            else if (uid.isEmpty() && audioTrack)
                what = a.project.inputOf (track) < 0 ? String ("An audio track of its own, for files.")
                                                     : "An audio track of its own. It records " + trackinput::inputWords (a.engine, a.project.inputOf (track), a.project.inputRightOf (track)) + ".";
            else if (uid.isEmpty())     what = midi ? "A MIDI track of its own." : "An audio track of its own.";
            else if (m == nullptr)      what = "Its player is not in the room now.";
            else if (midi)              what = "The notes " + player + " played. They play through " + (soundName.isNotEmpty() ? soundName : String ("the plugin")) + " as it is set now.";
            else if (pair > 0)          what = player + "'s " + (soundName.isNotEmpty() ? soundName : String ("plugin")) + ", output " + String (pair * 2 - 1) + "/" + String (pair * 2) + " on its own.";
            else if (dry)               what = player + "'s " + instrument + " plain, " + (soundName.isEmpty() ? String ("as it came in.") : ampLike ? String ("before the amp.") : "before " + soundName + ".");
            else                        what = player + "'s " + instrument + " as heard" + (soundName.isEmpty() ? String (".") : ampLike ? String (", after the amp.") : ", after " + soundName + ".");

            add (Line::Kind::sentence, "plate", what);
        }

        // --- the take: which one is heard, and the ways it was kept
        if (! bus && ! master && (inBand || ! folder))
        {
            String title, right;
            int count = 0;

            if (inBand)
            {
                const auto takes = a.project.bandTakes();
                const auto chosen = a.project.chosenBandTake();
                count = takes.size();

                if (chosen.isValid())
                {
                    title = textIn (chosen, ids::name).isNotEmpty() ? textIn (chosen, ids::name) : "Take " + String (takes.indexOf (chosen) + 1);
                    right = "of " + String (count) + (when (textIn (chosen, ids::when)).isNotEmpty() ? dot + when (textIn (chosen, ids::when)) : String());
                }
            }
            else
            {
                for (const auto& row : a.rows())
                    if (row.id == id)
                    {
                        count = (int) row.takes.size();

                        for (const auto& pass : row.takes)
                            for (const auto& piece : pass.pieces)
                                if (piece.heard && title.isEmpty())
                                    title = pass.name.isNotEmpty() ? pass.name : "Take " + String (pass.number);

                        if (count > 0)
                            right = "of " + String (count);
                    }
            }

            if (title.isEmpty())
                title = count == 0 ? String ("Recorded") : String ("Take");

            if ((! folder && (! uid.isEmpty() || trackinput::isAudioTrack (a, track)) && (count > 0 || ! uid.isEmpty())) || inBand)
            {
                auto& t = add (Line::Kind::title, "take", title, right);
                t.helpName = "Take";
                t.help = "Which take is heard on this track. Click the title to close or open";
            }

            // the ways this instrument was kept: its wet track, its dry or MIDI copy (same player, same folder)
            if (! folder && uid.isNotEmpty() && pair == 0)
            {
                const auto parent = numberIn (track, ids::parent);

                for (const auto& other : a.project.tree)
                {
                    if (! other.hasType (ids::TRACK) || textIn (other, ids::member) != uid || numberIn (other, ids::parent) != parent
                        || a.project.pluginOutOf (other) > 0 || a.project.isBus (other))
                        continue;

                    const auto otherMidi = textIn (other, ids::kind) == "midi";
                    const auto otherDry = ! otherMidi && textIn (other, ids::source) == "dry";
                    const auto playing = ! flagIn (other, ids::mute);
                    const auto words = otherMidi ? String ("the notes played")
                                   : otherDry ? (soundName.isEmpty() ? String ("plain") : String ("plain, before ") + (ampLike ? String ("the amp") : soundName))
                                   : String ("as heard");
                    auto& way = add (Line::Kind::way, "take", otherMidi ? "MIDI" : otherDry ? "Dry" : "Wet", words + dot + (playing ? "playing" : "muted"));
                    way.lit = playing;
                    way.helpName = way.left;
                    way.help = (otherMidi ? String ("What was played, as notes.") : otherDry ? String ("The input as it came in, before its sound, kept so the sound can be changed later.") : String ("The instrument as the band heard it."))
                               + (other == track ? " This is the track chosen." : String());
                }
            }

            if (! folder && count > 1)
            {
                auto& row = add (Line::Kind::buttons, "take");
                button (row, "Take lanes", "", [this, id] { a.showTakes (id, a.takesOpen.count (id) == 0); }, "Take lanes",
                        "Shows every take of this track under it, to choose which part of which is heard. Shift A");
            }
        }

        // --- where its sound comes from (read from the room; changed on the Stage)
        if (! folder && ! bus && ! master && uid.isNotEmpty())
        {
            add (Line::Kind::title, "from", "Where it comes from").help = "The player, input and sound this track records. They are set on the Stage";

            if (m == nullptr)
            {
                add (Line::Kind::row, "from", "Player", "not in the room");
                add (Line::Kind::sentence, "from", "Add them on the Stage to record this track again.").colour = pt::text3;
            }
            else
            {
                add (Line::Kind::row, "from", "Player", player + dot + a.engine.instrumentName (*m));

                String input;
                if (m->inputChannel >= 0)
                    input = a.engine.inputName (m->inputChannel) + (m->inputRight >= 0 ? " and " + a.engine.inputName (m->inputRight) : String());
                else if (m->midiInput.isNotEmpty())
                    input = "MIDI" + dot + m->midiInput;
                else
                    input = "none chosen";

                add (Line::Kind::row, "from", "Input", input);
                add (Line::Kind::row, "from", "Sound", soundName.isNotEmpty() ? soundName : String ("none"));

                if (owner.onOpenOnStage != nullptr)
                {
                    auto& row = add (Line::Kind::buttons, "from");
                    const auto memberId = m->id;
                    button (row, "Open on the Stage", "", [this, memberId] { if (owner.onOpenOnStage != nullptr) owner.onOpenOnStage (memberId); },
                            "Open on the Stage", "Shows " + player + " on the Stage, where the input and the sound are changed");
                }
            }
        }

        // --- an audio track's input: readings, and a link to its INPUT block, where it is chosen (Design/05-studio.md T6)
        if (trackinput::isAudioTrack (a, track) && ! a.project.hasBacking (track))   // (an imported song's tracks have no input)
        {
            add (Line::Kind::title, "from", "Where it comes from").help = "The input this track records and how you hear it. Chosen in its INPUT block (D)";
            const auto left = a.project.inputOf (track), right = a.project.inputRightOf (track);
            const auto problem = a.daw.trackInputProblem (id);
            const auto players = trackinput::livePlayersOn (a, track);
            const auto input = trackinput::inputWords (a.engine, left, right);
            String inputText, hearText;

            if (left < 0)                                   inputText = "none: for files";
            else if (problem.isNotEmpty())                  inputText = input + dot + "not on this interface";
            else if (! players.isEmpty())                   inputText = input + dot + (right >= 0 ? "stereo pair" : "mono") + ", with " + a.daw.trackInputSharedWith (id);
            else                                            inputText = input + dot + (right >= 0 ? "stereo pair" : "mono");

            const auto monitor = a.project.monitorOf (track);
            const auto heardNow = a.daw.trackInputHeard (id);
            hearText = (monitor == Monitor::on ? String ("Always") : monitor == Monitor::off ? String ("Never") : String ("When armed"));

            if (left >= 0 && monitor != Monitor::off)
                hearText << dot << (heardNow ? String ("heard") : ! players.isEmpty() ? "not heard: " + a.daw.trackInputSharedWith (id) + " plays it" : String ("not heard now"));

            auto& inputRow = add (Line::Kind::row, "from", "Input", inputText);
            inputRow.helpName = "Input";
            inputRow.help = problem.isNotEmpty() && left >= 0 ? problem + ". Its takes still play. Choose another input to record on it, or connect the interface it was on"
                                                              : String ("The socket on the interface this track records");
            auto& hearRow = add (Line::Kind::row, "from", "Hear it", hearText);
            hearRow.helpName = "Hear it";
            hearRow.help = "When armed: you hear the input while its record button is lit. Always: even when it is off. Never: not heard";
            auto& keptRow = add (Line::Kind::row, "from", "Kept", "As it comes in");
            keptRow.helpName = "Kept as it comes in";
            keptRow.help = "One file a take, before the effects, so they can still be changed. Export makes a copy with them";

            if (owner.onShowInput != nullptr)
            {
                auto& row = add (Line::Kind::buttons, "from");
                button (row, "Choose input", "D", [this, id] { if (owner.onShowInput != nullptr) owner.onShowInput (id); },
                        "Choose input", "Opens the Effects tab on this track's INPUT block, where its input and Hear it are chosen");
            }
        }

        // --- a part of an imported song: whose headphones leave it out (Design/05 U5's inspector of a part)
        if (const auto part = a.project.partOf (track); ! folder && a.project.hasBacking (track) && textIn (track, ids::stem).isNotEmpty())
        {
            add (Line::Kind::title, "headphones", "In headphones").help = "Each player's own part is left out of their headphones, for this song";
            const auto p = Project::partNames().indexOf (part);

            if (part.isEmpty() || p < 0)
            {
                add (Line::Kind::sentence, "headphones", "Everyone hears it: mixed like other tracks.");
            }
            else
            {
                const auto off = a.daw.playersWithoutPart (part);

                for (auto* who : a.engine.members)
                    if (who->ownerId == 0 && who->mixIndex >= 0 && off.contains (who->name))
                        add (Line::Kind::sentence, "headphones", "Off for " + who->name + dot
                                                                 + (a.engine.partIsAutomatic (*who, p) ? String ("auto") : "set by " + who->name));

                add (Line::Kind::sentence, "headphones", off.isEmpty() ? String ("Everyone hears it") : String ("Everyone else hears it"));
                add (Line::Kind::sentence, "headphones", "Each player can change it for this song, on their phone or their Mix page.").colour = pt::text3;
            }
        }

        // --- what the song does with it
        if (! folder)
        {
            add (Line::Kind::title, "song", "In the song").help = "What the song does with this track. Changed on its header and in the Song mixer";

            if (midi)
            {
                auto& row = add (Line::Kind::row, "song", "Level", "plays through " + (soundName.isNotEmpty() ? soundName : String ("its player's plugin"))
                                                              + (m != nullptr ? ", at " + player + "'s Main mix level" : String()));
                row.helpName = "Level";
                row.help = "A MIDI track plays through its player's plugin, so it follows that player's level in the Main mix as it is now";
            }
            else
            {
                const auto db = (double) track.getProperty (ids::gainDb, 0.0);
                const auto pan = (double) track.getProperty (ids::pan, 0.0);
                const auto panWords = look::panText (pan, true);
                const auto automated = a.hasAutomation (track, false);
                auto& row = add (Line::Kind::row, "song", "Level", inspectorLevel (db) + (automated ? String (", follows its curve") : String()));
                add (Line::Kind::row, "song", "Pan", panWords + (a.hasAutomation (track, true) ? String (", follows its curve") : String()));
                row.helpName = "Level and pan";
                row.help = "How loud the track plays in the song, and where between left and right. Its level is changed on its header and in the Song mixer, its pan in the Song mixer";

                String effects;
                for (const auto& fx : a.project.effectsOf (track))
                    effects << (effects.isEmpty() ? "" : "\n") << effectName (fx) << (flagIn (fx, ids::bypass) ? " (off)" : "");

                add (Line::Kind::row, "song", "Effects", effects.isEmpty() ? String ("none") : effects);

                String into;
                if (master)                                         into = "Main mix";
                else if (bus)                                       into = a.project.masterTrack().isValid() ? textIn (a.project.masterTrack(), ids::name) : String ("Main mix");
                else if (const auto out = a.project.outputOf (track); out.isValid())   into = textIn (out, ids::name);
                else                                                into = a.project.masterTrack().isValid() ? textIn (a.project.masterTrack(), ids::name) : String ("Main mix");

                add (Line::Kind::row, "song", "Plays into", into);

                if (! bus && ! master)
                {
                    String sends;
                    for (const auto& s : a.project.sendsOf (track))
                        sends << (sends.isEmpty() ? "" : "\n") << textIn (s.bus, ids::name) << ", " << inspectorLevel (s.gainDb);

                    add (Line::Kind::row, "song", "Sends", sends.isEmpty() ? String ("none") : sends);
                }

                // where its own level started (docs/stage4-plan.md 1.1): a reading, never a second level
                if (a.project.takesLevel (track) && a.project.hasRecordedLevel (track))
                {
                    const auto who = m != nullptr ? player + "'s" : String ("the player's");
                    const auto took = a.project.recordedDb (track);
                    auto& rec = add (Line::Kind::sentence, "song", "Recorded at " + who + " Main mix level, " + inspectorLevel (took));
                    rec.colour = pt::text2;
                    rec.helpName = "Recorded at " + who + " Main mix level";
                    rec.help = (m != nullptr ? player : String ("The player")) + "'s level and pan in the Main mix when this was recorded: this track's own level and pan started there. "
                               + "Changing the Main mix no longer changes it."
                               + (a.project.levelUntouched (track) ? " Until its level or pan is changed in the Studio, the next take sets them again." : String());
                }
            }

            auto& links = add (Line::Kind::buttons, "song");

            if (owner.onShowMixer != nullptr)
                button (links, "Song mixer", "X", [this] { if (owner.onShowMixer != nullptr) owner.onShowMixer(); }, "Song mixer",
                        "Levels of the recorded song: this track's strip, with its pan, effects and sends. X");

            if (owner.onShowEffects != nullptr && ! midi)
                button (links, "Effects", "D", [this, id] { if (owner.onShowEffects != nullptr) owner.onShowEffects (id); }, "Effects",
                        "This track's effects, in the order the sound passes through them. D");

            if (links.controls.empty())
                lines.pop_back();
        }

        // --- colour: by hand when the Studio colours tracks by hand; otherwise where it comes from
        if (! folder)
        {
            add (Line::Kind::title, "colour", "Colour").help = "The colour the track is drawn in";

            if (a.engine.studioColourBy == (int) ColourBy::own)
            {
                auto& row = add (Line::Kind::colours, "colour");
                auto sw = std::make_unique<Swatches>();
                const auto now = ownColourOf (track);

                for (int i = 0; i < (int) std::size (handColours); ++i)
                {
                    sw->colours.push_back (Colour::fromString (handColours[i]));

                    if (now == sw->colours.back())
                        sw->current = i;
                }

                sw->onChoose = [this, track] (int i)
                {
                    // every track of the same player changes colour together (as the header's menu does)
                    const auto who = textIn (track, ids::member);
                    a.project.beginEdit ("Track colour");

                    for (const auto& other : a.project.tree)
                        if (other.hasType (ids::TRACK) && (other == track || (who.isNotEmpty() && textIn (other, ids::member) == who)))
                            a.project.set (other, ids::colour, String (handColours[i]));
                };
                ui::setHelp (*sw, "Colour", "Click a colour for this track. Every track of the same player takes it");
                row.right = sw->current >= 0 ? handColourNames[sw->current] : "";
                row.controls.push_back (sw.get());
                addAndMakeVisible (*sw);
                controls.push_back (std::move (sw));
            }
            else
            {
                const auto byPlayer = a.engine.studioColourBy == (int) ColourBy::player;
                auto& row = add (Line::Kind::row, "colour", "Given by", byPlayer ? "player" : "instrument");
                row.colour = look::colourOf (track);
                row.helpName = "Colour";
                row.help = String ("Tracks are coloured by ") + (byPlayer ? "player" : "instrument") + ". To give each track a colour by hand, choose that on Settings, Appearance";
            }
        }

        // --- the clip chosen on it
        if (const auto clip = a.project.clipWithId (owner.shownClip); clip.isValid() && clip.getParent() == track)
        {
            const auto samplesPerBar = a.project.samplesPerBeat() * a.project.beatsPerBar();
            const auto length = (double) numberIn (clip, ids::length) / jmax (1.0, samplesPerBar);
            const auto bars = std::abs (length - std::round (length)) < 0.01 ? String (roundToInt (length)) : String (length, 2);
            const auto ms = [this] (int64 samples) { return String (roundToInt ((double) samples * 1000.0 / a.project.sampleRate())) + String::fromUTF8 ("\xc2\xa0" "ms"); };

            add (Line::Kind::title, "clip", "Clip", textIn (clip, ids::name)).help = "The clip chosen on this track. Its values are changed on its own handles";
            add (Line::Kind::row, "clip", "Where", a.project.barsBeats (numberIn (clip, ids::start)) + ", " + bars + String::fromUTF8 ("\xc2\xa0") + (bars == "1" ? "bar" : "bars"));

            if (midi)
                add (Line::Kind::row, "clip", "Notes", String (clip.getNumChildren()));
            else
            {
                add (Line::Kind::row, "clip", "Gain", inspectorLevel ((double) clip.getProperty (ids::gainDb, 0.0)));
                add (Line::Kind::row, "clip", "Fades", (numberIn (clip, ids::fadeIn) == 0 && numberIn (clip, ids::fadeOut) == 0 ? String ("none") : ms (numberIn (clip, ids::fadeIn)) + " in, " + ms (numberIn (clip, ids::fadeOut)) + " out"));
            }

            auto& row = add (Line::Kind::buttons, "clip");
            button (row, "Split at playhead", "", [this] { a.splitSelectedAt (a.daw.position()); }, "Split at playhead", "Cuts the chosen clips where the playhead is. Cmd T");

            if (! midi)
                button (row, "Remove fades", "", [this] { a.removeFadesOfSelected(); }, "Remove fades", "Takes the fades off the chosen clips");
        }
    }

    //==========================================================================
    int layout (int width)
    {
        auto y = 0;
        const auto inner = width - inset * 2;
        String section;

        for (auto& line : lines)
        {
            const auto shown = line.kind == Line::Kind::title || line.section == "plate" || ! owner.closed[line.section];

            for (auto* c : line.controls)
                c->setVisible (shown);

            if (! shown)
            {
                line.area = {};
                continue;
            }

            if (line.kind == Line::Kind::title)
                y += section.isEmpty() ? 0 : 6;   // (a little air above each section after the first)

            section = line.section;
            const auto value = inner - labelWidth;

            switch (line.kind)
            {
                case Line::Kind::name:
                {
                    line.area = { 0, y, width, 3 + 34 };
                    auto x = width - inset;

                    for (auto it = line.controls.rbegin(); it != line.controls.rend(); ++it)
                    {
                        x -= ui::smallHeight;
                        (*it)->setBounds (x, y + 3 + 8, ui::smallHeight, ui::smallHeight);
                        x -= 4;
                    }
                    break;
                }

                case Line::Kind::sentence:
                    line.area = { inset, y, inner, textHeight (line.left, sentenceFont(), inner) + 8 };
                    break;

                case Line::Kind::title:
                    line.area = { 0, y, width, titleHeight };
                    break;

                case Line::Kind::row:
                    line.area = { inset, y, inner, jmax (rowHeight, textHeight (line.right, textFont(), value) + 7) };
                    break;

                case Line::Kind::way:
                    line.area = { inset, y, inner, rowHeight };
                    break;

                case Line::Kind::buttons:
                {
                    // the buttons as wide as their words, on as many rows as they need
                    auto x = inset, top = y + 4;
                    for (auto* c : line.controls)
                    {
                        auto* b = dynamic_cast<IconButton*> (c);
                        const auto w = b != nullptr ? roundToInt (GlyphArrangement::getStringWidth (ui::strong(), b->label)) + 20 : 80;

                        if (x > inset && x + w > width - inset)
                        {
                            x = inset;
                            top += buttonHeight + 6;
                        }

                        c->setBounds (x, top, jmin (w, inner), buttonHeight);
                        x += w + 6;
                    }

                    line.area = { 0, y, width, top + buttonHeight + 6 - y };
                    break;
                }

                case Line::Kind::colours:
                    line.area = { inset, y, inner, 26 };

                    for (auto* c : line.controls)
                        c->setBounds (inset, y + 2, jmin (inner - 60, 22 * 8), 22);
                    break;

                case Line::Kind::letters:
                case Line::Kind::gap:
                    line.area = { 0, y, width, 6 };
                    break;
            }

            y = line.area.getBottom();
        }

        return y + 12;
    }

    void paint (Graphics& g) override
    {
        const auto width = getWidth(), inner = width - inset * 2, value = inner - labelWidth;

        for (int i = 0; i < (int) lines.size(); ++i)
        {
            const auto& line = lines[(size_t) i];

            if (line.area.isEmpty())
                continue;

            switch (line.kind)
            {
                case Line::Kind::name:
                {
                    auto area = line.area;
                    g.setColour (line.colour);
                    g.fillRect (area.removeFromTop (3));
                    g.setColour (pt::text1);
                    g.setFont (look::stage4::trackName());
                    const auto lettersWidth = (int) line.controls.size() * (ui::smallHeight + 4);
                    g.drawText (line.left, area.reduced (inset, 0).withTrimmedRight (lettersWidth + 4), Justification::centredLeft, true);
                    break;
                }

                case Line::Kind::sentence:
                    drawWrapped (g, line.left, sentenceFont(), line.colour.isTransparent() ? pt::text2 : line.colour, line.area.withTrimmedTop (2));
                    break;

                case Line::Kind::title:
                {
                    const auto isClosed = owner.closed[line.section];
                    auto area = line.area.reduced (inset, 0);
                    g.setColour (pt::line);
                    g.fillRect (line.area.withHeight (1));

                    pt::drawIcon (g, isClosed ? pt::Icon::chevronRight : pt::Icon::chevronDown,
                                  Rectangle<float> ((float) area.getX() - 1.0f, (float) area.getCentreY() - 5.5f, 11.0f, 11.0f), over == i ? pt::text1 : pt::text3, 2.0f);

                    area.removeFromLeft (16);
                    const auto title = line.left.toUpperCase();
                    const auto titleWidth = roundToInt (GlyphArrangement::getStringWidth (titleFont(), title)) + 2;
                    pt::drawLabel (g, title, area.removeFromLeft (titleWidth), over == i ? pt::text1 : pt::text2, Justification::centredLeft, titleFont());
                    g.setFont (ui::small());
                    g.setColour (pt::text3);
                    g.drawText (line.right, area.withTrimmedLeft (8), Justification::centredRight, true);
                    break;
                }

                case Line::Kind::row:
                {
                    auto area = line.area;
                    g.setFont (textFont());
                    g.setColour (pt::text3);
                    g.drawText (line.left, area.removeFromLeft (labelWidth).withHeight (textHeight ("A", textFont(), 100) + 8), Justification::centredLeft, true);

                    if (! line.colour.isTransparent())   // (a colour reading: its swatch before the words)
                    {
                        g.setColour (line.colour);
                        g.fillRoundedRectangle (area.removeFromLeft (12).withHeight (12).withY (area.getY() + 6).toFloat(), pt::cornerControl);
                        area.removeFromLeft (6);
                    }

                    drawWrapped (g, line.right, textFont(), pt::text1, area.withTrimmedTop (4).withWidth (jmin (area.getWidth(), value)));
                    break;
                }

                case Line::Kind::way:
                {
                    auto area = line.area;
                    const auto light = area.removeFromLeft (14).withSizeKeepingCentre (7, 7).toFloat();

                    if (line.lit)
                    {
                        g.setColour (pt::ok);
                        g.fillEllipse (light);
                    }
                    else
                    {
                        g.setColour (pt::text3);
                        g.drawEllipse (light.reduced (0.5f), 1.0f);
                    }

                    g.setFont (textFont());
                    g.setColour (pt::text1);
                    const auto w = roundToInt (GlyphArrangement::getStringWidth (textFont(), line.left)) + 8;
                    g.drawText (line.left, area.removeFromLeft (w), Justification::centredLeft, false);
                    g.setColour (pt::text3);
                    g.drawFittedText (line.right, area, Justification::centredLeft, 1, 0.85f);
                    break;
                }

                case Line::Kind::colours:
                    g.setFont (ui::small());
                    g.setColour (pt::text3);
                    g.drawText (line.right, line.area, Justification::centredRight, true);
                    break;

                case Line::Kind::buttons:
                case Line::Kind::letters:
                case Line::Kind::gap:
                    break;
            }
        }
    }

    int lineAt (Point<int> p) const
    {
        for (int i = 0; i < (int) lines.size(); ++i)
            if (lines[(size_t) i].area.contains (p))
                return i;

        return -1;
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto i = lineAt (e.getPosition());

        if (i == over)
            return;

        over = i;
        const auto* line = i >= 0 ? &lines[(size_t) i] : nullptr;
        getProperties().set (ui::helpNameId, line != nullptr ? (line->helpName.isNotEmpty() ? line->helpName : line->left) : String());
        getProperties().set (ui::helpTextId, line != nullptr ? line->help : String());
        repaint();
    }

    void mouseExit (const MouseEvent&) override   { over = -1; repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        if (const auto i = lineAt (e.getPosition()); i >= 0 && lines[(size_t) i].kind == Line::Kind::title)
        {
            auto& isClosed = owner.closed[lines[(size_t) i].section];
            isClosed = ! isClosed;
            owner.resized();
        }
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        const auto i = lineAt (e.getPosition());

        if (i < 0 || lines[(size_t) i].kind != Line::Kind::name || a.askName == nullptr || a.locked())
            return;

        const auto track = a.project.trackWithId (owner.shownTrack);
        a.askName ("Rename track", textIn (track, ids::name), [this, track] (const String& typed)
        {
            if (typed.trim().isNotEmpty() && track.isValid())
            {
                a.project.beginEdit ("Rename track");
                a.project.set (track, ids::name, typed.trim());
            }
        });
    }
};

//==============================================================================
StudioInspector::StudioInspector (Arrange& arrange)  : a (arrange), content (std::make_unique<Content> (*this))
{
    viewport.setViewedComponent (content.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (look::stage4::scrollBarRight);
    addAndMakeVisible (viewport);
    ui::setHelp (*this, "Inspector", "What the chosen track is, where its sound comes from and what the song does with it. I");
    refresh();
}

StudioInspector::~StudioInspector()
{
    viewport.setViewedComponent (nullptr, false);
}

void StudioInspector::showTrack (int trackId)
{
    chosenTrack = trackId;
    refresh();
}

void StudioInspector::refresh()
{
    // the track: the one chosen, else the one whose effects are in the panel, else that of the first clip chosen
    auto track = chosenTrack != 0 && a.project.trackWithId (chosenTrack).isValid() ? chosenTrack : a.panelTrack;
    auto clip = 0;

    if (track != 0 && ! a.project.trackWithId (track).isValid())
        track = 0;

    for (const auto id : a.selected)
    {
        const auto node = a.project.clipWithId (id);

        if (! node.isValid())
            continue;

        const auto owner = (int) numberIn (node.getParent(), ids::id);

        if (track == 0)
            track = owner;

        if (owner == track)
        {
            clip = id;
            break;
        }
    }

    shownTrack = track;
    shownClip = clip;
    content->build();
    resized();
    repaint();
}

void StudioInspector::tick()
{
}

void StudioInspector::resized()
{
    auto area = getLocalBounds();
    viewport.setBounds (area);
    const auto width = area.getWidth() - (viewport.isVerticalScrollBarShown() ? viewport.getScrollBarThickness() : 0);
    content->setSize (width, jmax (area.getHeight(), content->layout (width)));
    content->repaint();
}

void StudioInspector::paint (Graphics& g)
{
    g.fillAll (pt::bg3);

    g.setColour (pt::bg0);
    g.fillRect (getWidth() - 1, 0, 1, getHeight());

    if (content->empty)
    {
        // nothing chosen: what to do to see something here (02 section 5, empty states)
        auto area = getLocalBounds().reduced (inset, 0).withSizeKeepingCentre (getWidth() - inset * 2, 80);
        g.setColour (pt::text1);
        g.setFont (ui::font (12.0f, ui::Weight::bold));
        g.drawText ("No track chosen", area.removeFromTop (22), Justification::centred, false);
        drawWrapped (g, "Click a track's name to see what it is here.", ui::body(), pt::text3, area.withTrimmedTop (4), Justification::centredTop);
    }
}

void StudioInspector::describe (DynamicObject& into) const
{
    into.setProperty ("visible", isVisible());
    into.setProperty ("track", shownTrack);
    into.setProperty ("clip", shownClip);
    into.setProperty ("chosen", chosenTrack);
    into.setProperty ("empty", content->empty);

    Array<var> shown, sections;

    for (const auto& line : content->lines)
    {
        auto o = new DynamicObject();
        o->setProperty ("section", line.section);
        o->setProperty ("kind", (int) line.kind);
        o->setProperty ("left", line.left);
        o->setProperty ("right", line.right);
        o->setProperty ("lit", line.lit);
        o->setProperty ("help", line.help);
        o->setProperty ("shown", ! line.area.isEmpty());
        o->setProperty ("bounds", line.area.toString());
        shown.add (var (o));
    }

    for (const auto& [section, isClosed] : closed)
        if (isClosed)
            sections.add (section);

    Array<var> buttons;
    for (const auto& [label, section] : content->buttonsShown)
        buttons.add (label);

    into.setProperty ("lines", shown);
    into.setProperty ("closed", sections);
    into.setProperty ("buttons", buttons);
    into.setProperty ("height", content->getHeight());
}
}
