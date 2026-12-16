#include "StagePanel.h"
#include "AmpPage.h"
#include "PlayerScreen.h"
#include "StageArt.h"
#include "Studio/Studio.h"
#include "Studio/Project.h"
#include "PluginParameters.h"

/*  THE STAGE TAB. See StagePanel.h for how it is driven, and docs/stage3-plan.md for what is built in this stage
    and what is left out because the engine cannot back it yet.
*/

//==============================================================================
// THE WORDS. Every sentence the tab shows, for the screen and the help line, is here and only here, so the
// wording can be changed in one place (docs/glossary.md has the terms). A help line is a name and a sentence.
namespace
{
namespace words
{
const String dot = String::fromUTF8 (" \xc2\xb7 ");

// the toolbar
const String addPlayer = "Add player";
const String addPlayerHelp = "Adds a drummer, guitarist, bassist, keyboard player or singer to the room." + dot + "Shift Cmd N";
const String notWhileRecording = "Not while recording: press Stop first.";
const String addFirst = "Add a player first.";
const String previousScene = "Previous scene";
const String nextScene = "Next scene";
String recalls (const String& name)          { return "Recalls " + name + "."; }
const String noScenes = "No scenes";
const String sceneName = "Scene";
const String sceneHelp = "A saved setup of the band: who is live, plugins, presets, levels and mixes." + dot + "Click: setlist" + dot + "Cmd S: update";
const String next = "Next";
const String noNext = "This is the last scene.";
const String update = "Update";
const String updateName = "Update scene";
String updateHelp (const String& name)       { return "Replaces " + name + " with the band as it is now, tempo and click included." + dot + "Cmd S"; }
const String saveNew = "Save as new...";   // (both places open a name box)
const String saveNewName = "Save as new scene";
const String saveNewHelp = "Keeps the band as it is now, tempo and click included, as a new scene." + dot + "Shift Cmd S";
const String sceneNameField = "Scene name";
const String sceneNameHelp = "Type the scene's name. Return keeps it, Escape keeps the name it has.";
const String clickName = "Click";
const String clickHelp = "Plays a click on every beat, in the mixes that have it switched on." + dot + "K";
const String tempoName = "Tempo";
const String tempoHelp = "The song's tempo; the click follows it." + dot + "Drag: change" + dot + "Shift-drag: fine" + dot + "Click: type";
const String signatureName = "Time signature";
const String signatureHelp = "Beats in a bar." + dot + "Click: choose";
const String tapName = "Tap tempo";
const String tapHelp = "Tap in time four times." + dot + "Shift T";
const String beatsName = "Beat";
const String beatsHelp = "The beat of the bar, while the click or the song runs.";

// deleting a scene
const String setlist = "Setlist";
const String deleteScene = "Delete...";
String deleteTitle (const String& name)      { return "Delete " + name + "?"; }
const String cantUndo = "This can't be undone.";
const String deleteButton = "Delete";
const String cancel = "Cancel";

// the markers
String markerHelp (int n)
{
    return String (n) + (n == 1 ? " instrument" : " instruments") + dot + "Click: their gear" + dot + "Double-click: their sound";
}
const String addTo = "Add to ";
const String addToHelp = "A microphone, an audio source or another instrument.";
const String liveName = "Live";
const String micLiveHelp = "A microphone is always live: it is heard whenever someone sings into it.";
const String liveOnHelp = "The instrument being played now. To put it on standby: right-click it in their gear. M silences it.";
const String standbyName = "standby · Make live", standbyHelp = "Loaded but silent." + dot + "Click: make it live (the other goes to standby)";
const String liveRecordingHelp = "Which instrument is live can't change while a take is recorded." + dot + "Press Stop first";
const String alreadyLive = "Already live. To put it on standby: right-click it in their gear. To silence it: M.";
String instrumentHelp (const String& player, const String& instrument, const String& plugin)
{
    return player + "'s " + instrument.toLowerCase() + (plugin == "Direct" ? String (", direct: as it comes in, with no amp or effects") : plugin.isNotEmpty() ? ", playing through " + plugin : String()) + "."
         + dot + "Click: their gear" + dot + "Double-click: their sound";
}
const String muteName = "Mute";
const String muteHelp = "Silences this instrument for everyone: the room and every player's headphones." + dot + "M" + dot + "Opt-click: all";
const String recName = "Recording";
String recHelp (const String& take)          { return "This instrument is being recorded" + (take.isNotEmpty() ? " into " + take.toLowerCase() : String()) + "."; }
String meterHelp (const String& player)
{
    return "How loud this is right now. The white line holds the last peak. Louder in " + player + "'s headphones: Mix link. Louder in the room: Mixes tab, Main mix.";
}
// (what an instrument has not been given, "No input chosen", "Electronic kit not chosen" / "Keyboard not chosen" / "No MIDI
//  device chosen", is worded by studio::Studio::notChosen, which is also Record take's reason for leaving it out)
const String fixIt = "Click: fix it in their gear";
const String noInputHelp = "Nothing is plugged in for this yet, so it makes no sound and is not recorded." + dot + fixIt;
String noMidiHelp (InstrumentType type)
{
    return String (type == InstrumentType::drums ? "Choose the MIDI device your kit is plugged in as."
                 : type == InstrumentType::keys ? "Choose the MIDI device your keyboard is plugged in as."
                 : "Choose the MIDI device that plays this.") + dot + fixIt;
}
const String deviceAwayHelp = "It plays again as soon as the device is back." + dot + fixIt;
/** The help line under a player's screen, built from what the back button says (the beginner-advocate's U2, 2026-12-11). */
String backHelp (const String& back, bool toGear, bool toStudio)
{
    return "Click " + back + ", top left, to go back to " + (toGear ? "the equipment room" : toStudio ? "the song" : "the band") + ", or press Escape";
}
const String recordsHere = "Superior Drummer's own record button does not record the band. To record the band: Record take, top right";
const String openHelp = "Click a player: their gear. Double-click: their sound. Drag a player to move them.";
const String openHelpPlain = "Click a player: their gear. Double-click: their sound.";   // (the plain room: no places to drag to)
const String thenRight = "Click: their sound, where it can be loaded again";
const String loadingHelp = "The plugin is being loaded; it sounds as soon as it is ready.";
String failedHelp (const String& why)        { return why + dot + fixIt; }
const String noSoundHelp = "Nothing makes this one's sound yet." + dot + "Click: choose a plugin";
// while a take is recorded: a live instrument left out of it says so on its row (the list is behind the window's sign, S3.1)
// (who is left out is Studio's rule, wouldRecordInBandTake; the reason is the row's own line, Studio's notChosen)
String notRecordedLine (const String& why)   { return why + ": not being recorded"; }
const String wentLiveLate = "Went live after the take began";
const String notRecordedHelp = "This take has no track for it. Choose what is missing after Stop; the next take records it.";
// a player whose own mix plays from no output: their headphones are silent
const String hearsNothing = "No headphones chosen";
String hearsNothingHelp (const String& player) { return player + " hears nothing: their mix is not sent to any headphone output yet." + dot + "Click: choose where they hear, on the Mixes tab"; }
String noOutputsHelp (const String& player, const String& reason)   { return player + " hears nothing: " + reason + " choose other headphones." + dot + "Click: choose, on the Mixes tab"; }
// a player's own instrument muted in their own mix (the Mixes tab's M, Design/04 1.4.2): they would see a live, unmuted
// instrument and hear nothing, so their marker says so, in mute blue, as a link to their mix
const String mutedInYourMix = "Muted in your mix";
String mutedInYourMixHelp (const String& player)
{
    return "Taken out of " + player + "'s own headphones with M in their mix; everyone else still hears it." + dot + "Click: open " + player + "'s mix, where M brings it back";
}
// the headphones link in a marker's header, on a player who has a mix of their own: that mix, in the Mixes tab
const String mixLink = "Mix";
String mixLinkName (const String& player)    { return player + "'s mix"; }
String mixLinkHelp (const String& player, bool silent)
{
    return "What " + player + " hears in their headphones, on the Mixes tab. Nothing changes until you move something there." + dot + "Click: open"
         + (silent ? " (" + player + " hears nothing now: their mix plays from no output.)" : String());
}

// the add menu on a marker
const String microphone = "Microphone";
const String audioSource = "Audio source (tablet, phone, player)";
const String electric = "Electric guitar";
const String acoustic = "Acoustic guitar";

// the scenes popover
const String noScenesYet = "No scenes yet";
const String noScenesText = "Set the band up for a song, then save it as a scene.";
const String renameButton = "Rename";
const String revert = "Back to saved";
const String revertHelp = "Brings the band back to the scene as it was saved.";
const String renameHelp = "Rename the current scene. Double-clicking a name does the same.";
const String deleteHelp = "Deletes the current scene. Asks first.";
const String sceneRowHelp = "Click: recall" + dot + "Double-click the name: rename" + dot + "Drag the grip: reorder";
String bpm (double tempo)                     { return String (roundToInt (tempo)) + " bpm"; }

// where the player stands (Design/03-stage.md P5, P6): only the picture
const String notInRoom = "Not in the room";
// (a drummer stands only at the riser, anyone else at any floor place: the room's places have no kinds on screen, Q1)
String allTaken (bool drummer, bool smallRoom = false)   { return drummer ? (smallRoom ? "the place for a kit is taken." : "the drum riser is taken.") : "every place is taken."; }
String notInRoomNote (bool drummer, const String& player, bool smallRoom = false)
{
    return allTaken (drummer, smallRoom).replaceSection (0, 1, drummer ? "T" : "E") + " " + player + " still plays, hears and records as normal.";
}
const String placeFree = "free";
String placeSwap (const String& other)        { return other + dot.trimEnd() + " swap"; }
String placeRefused (const String& other, const String& plays) { return other + " " + plays; }
String thenNotInRoom (const String& other)    { return other + " will then be not in the room. " + other + " still plays and records as normal."; }
const String soundUnchanged = "Nothing about the sound changes.";
String nowStandsAt (const String& player, const String& place) { return player + " now stands at " + place + "." + dot + "Cmd Z: undo"; }
// the band strip (P3): a player past the eighth has no mix of their own (maxMixes)
const String noMixLine = "No mix of their own";
String noMixHelp (const String& player)
{
    return "Live Room can carry eight player mixes, and they are all taken. " + player + " hears another player's mix or the Main mix.";
}
// the band strip (P3) and the room's not-in-the-room line (P5)
String notInRoomStripHelp (bool drummer, const String& player, bool smallRoom = false)
{
    return notInRoomNote (drummer, player, smallRoom) + dot
         + "Click: open " + player + "'s settings (Stands at)";
}
String morePlayers (int n)                     { return String (n) + (n == 1 ? " more player." : " more players."); }
String moreHelp (int warnings)
{
    return (warnings == 0 ? String() : warnings == 1 ? String ("One has a warning.") : String (warnings) + " have a warning.") + (warnings > 0 ? dot : String())
         + "Click: scroll" + dot + "Shift-scroll: scroll";
}
const String emptyOr = "or click a place in the room";
// why a drop is refused: the riser for anyone but a drummer, a floor place for a drummer
String wrongPlace (bool riser)                { return riser ? "The drum riser is for a drummer." : "The drum riser is the only place for a kit."; }
// (the Small room has no riser: its kit's place, Back middle, takes anyone, a drummer first; R6)
String wrongPlaceSmall (const String& kitPlace) { return kitPlace + " is the only place for a kit in the Small room."; }
String kitPlaceTaken (const String& other, const String& kitPlace) { return other + " plays drums, and " + kitPlace + " is the only place for a kit."; }
const String drumPads = "Drum pads...";
const String hatPedal = "Hi-hat pedal...";
const String pictureSection = "In the room";
const String pictureSectionHelp = "How this instrument looks in the room. Only the picture: the sound is the plugin's.";
// an instrument the player's place has no spot for (P7): said in their gear
const String notShownName = "Not shown in the room";
String notShown (const String& why, bool standby)   { return "Not shown in the live room: " + why + (standby ? "" : " It plays and records as normal."); }
const String riserShows = "the drum riser shows only a kit and a microphone.";
const String keysOrGuitar = "a place shows a keyboard or a guitar with its amp, not both.";
const String onStandby = "it is on standby. Only what is live is shown there.";
const String oneMic = "there is one microphone, and another of theirs has it.";
// the storage area (Design/09-rooms.md R7): grey, never orange
String storedLine (const stage::Stored& st, InstrumentType type)
{
    const auto keys = type == InstrumentType::keys, kit = type == InstrumentType::drums;
    const String plays = " It plays as normal when it is live.";

    switch (st.why)
    {
        case stage::Stored::shown:       return kit ? "Packed in its cases in the live room." : keys ? "Put away against the wall in the live room." : "Put away on the guitar rack in the live room.";
        case stage::Stored::rackFull:    return "Not shown in the live room: the guitar rack is full." + plays;
        case stage::Stored::wallFull:    return "Not shown in the live room: there is no room left against the wall." + plays;
        case stage::Stored::casesTaken:  return "Not shown in the live room: another kit is already packed there." + plays;
        case stage::Stored::inUse:
        case stage::Stored::noStorage:   break;
    }

    return {};
}
const String notShownHelp = "Only the picture: it plays, is heard and records as normal.";
const String matchesPlugin = "Matches the plugin";
const String savePlayer = "Keep a copy for later";   // (was "Save player": changes are kept by themselves; the owner's word of 2026-12-11)
const String saveAgain = "Keep a new copy for later";
String saved (const String& player)          { return "A copy of " + player + " is in Add player's list, to add back later."; }
const String remove = "Remove...";
String removeInstrument (const String& instrument) { return "Remove " + instrument; }
String removePlayer (const String& player)   { return "Remove " + player + " (the whole player)"; }
String removeTitle (const String& what)      { return "Remove " + what + "?"; }
const String removePlayerText = "This can't be undone. Keep a copy first to add them back later.";
const String removeButton = "Remove";

// the band's room (Design/09-rooms.md R1 to R6): the picker, Change room, the room's plate, a refused scene
String roomLine (const String& roomId)
{
    return roomId == "solo-a" ? String ("For one player, with all their instruments.")
         : roomId == "small-a" ? String ("For a band of up to 4 players.")
         : String ("For a band of any size. Eight players have a place in the picture.");
}
String holdsWords (int most)                   { return most == 1 ? String ("one player") : String (most) + " players"; }
String playersWords (int n)                    { return String (n) + (n == 1 ? " player" : " players"); }
const String chooseHeading = "Choose a room for the band";
const String chooseLine = "The room is the picture of where the band plays, and how many players it holds. It does not change how anyone sounds. You can change it later.";
const String chooseHint = "Not sure? Add your players first, and the room that fits them is marked Suggested.";
const String changeHeading = "Move the band to another room";
const String changeLine = "Nobody sounds any different: everyone keeps their instruments, sound and mixes, and songs and takes are not touched. Each player gets a place in the new room; drag them to change it.";
const String changeRoom = "Change room";
const String backToLive = String::fromUTF8 ("\xe2\x80\xb9 ") + "Live room";
const String backToLiveHelp = "Nothing changes." + dot + "Escape";
const String choose = "Choose", moveHere = "Move the band here", moving = String::fromUTF8 ("Moving\xe2\x80\xa6");
const String bandIsHere = "The band is here";
String suggestedFor (int n)                    { return "Suggested for " + playersWords (n); }
String fitsBest (int n)                        { return "Fits " + playersWords (n) + " best"; }
String tooMany (int most, int players)
{
    return "Holds " + holdsWords (most) + ". The band has " + String (players) + ", " + String (players - most) + " too many.";
}
String tooManyHelp (int most, int players)
{
    return "Holds " + holdsWords (most) + ". The band has " + String (players) + ". To move here, the band needs fewer players.";
}
String notSeatedWhy (const stage::Plan& room, stage::Kind kind)
{
    // R2.7: why they would have no place there, from the room's places and their kind
    if (kind == stage::Kind::drum)
        return room.roomId == "small-a" ? String ("the Small room has one place for a kit.") : "the " + room.name + " has one drum riser.";

    return room.roomId == "woodroom-b" ? String ("the Big room's seven floor places would be taken.") : "every place in the " + room.name + " would be taken.";
}
String notSeatedLine (const stage::Plan& room, const StringArray& names, const std::vector<stage::Kind>& kinds)
{
    if (names.isEmpty())
        return {};

    if (names.size() == 1)
        return names[0] + " would not be in the picture: " + notSeatedWhy (room, kinds.front()) + " " + names[0] + " still plays, hears and records as normal.";

    auto list = names;
    const auto last = list[list.size() - 1];
    list.remove (list.size() - 1);
    return list.joinIntoString (", ") + " and " + last + " would not be in the picture: " + notSeatedWhy (room, kinds.front()) + " They still play, hear and record as normal.";
}
String movedTo (const String& room)            { return "The band moved to the " + room + "." + dot + "Cmd Z: undo"; }
String firstChosen (const String& room)        { return "The band is in the " + room + ". Change it from the room's name, top left."; }
String moveTo (const String& room)             { return "Move the band to the " + room; }
// the room's plate (R3)
String plateCount (const stage::Plan& room, int players, int inPicture)
{
    if (players == 0)                       return "no players yet";
    if (room.most == 1 && players >= 1)     return playersWords (players) + ", full";
    if (room.most > 0)                      return String (players) + " of " + String (room.most) + " players" + (players >= room.most ? ", full" : "");
    if (inPicture < players)                return playersWords (players) + ", " + String (inPicture) + " in the picture";
    return playersWords (players);
}
String plateHelp (const stage::Plan& room, int players)
{
    const auto action = dot + "Click: change room" + dot + "File menu: Change room...";

    if (room.most == 0)
        return "Holds a band of any size; eight players have a place in the picture." + action;

    return "Holds " + (room.most == 1 ? String ("one player") : "up to " + String (room.most) + " players") + ", and the band has " + String (players) + "." + action;
}
String movedAndRecalled (const String& room, const String& scene) { return "The band moved to the " + room + ", and " + scene + " was recalled."; }
const String changeRoomDots = String::fromUTF8 ("Change room\xe2\x80\xa6");
// a scene refused for the room (R5)
String sceneRefused (const String& scene, int players, const stage::Plan& room)
{
    return "Can't switch to " + scene + ": it was saved with " + playersWords (players) + ", and the " + room.name + " holds " + (room.most == 1 ? String ("one player") : String (room.most)) + ".";
}
String moveThenRecall (const String& scene)    { return "Then " + scene + " is recalled." + dot + "Click"; }

// the empty room
const String emptyTitle = "No players yet";
const String emptyText = "Add each person in the band. Then choose the input they plug into and the sound they play through.";
const String playsThrough = "Sound plays through: ";
const String change = "Change...";
const String audioHelp = "The audio device everything plays through." + dot + "Click: Audio settings";
}
}

//==============================================================================
/** A small control drawn by a function: the scene selector, the Next read-out, the click button, the beat lights. */
class StagePanel::Drawn final : public Component
{
public:
    Drawn()
    {
        setWantsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
    }

    void paint (Graphics& g) override       { if (draw != nullptr) draw (g, *this); }
    void mouseUp (const MouseEvent& e) override
    {
        if (isEnabled() && onClick != nullptr && getLocalBounds().contains (e.getPosition()) && ! e.mods.isPopupMenu())
            onClick();
    }

    std::function<void (Graphics&, Drawn&)> draw;
    std::function<void()> onClick;
};

//==============================================================================
/** The tempo: a number in a well. Drag up or down (Shift: fine), scroll, or click to type. */
class StagePanel::TempoField final : public Component
{
public:
    explicit TempoField (Engine& e)  : engine (e)
    {
        setWantsKeyboardFocus (false);
        setRepaintsOnMouseActivity (true);
        setMouseCursor (MouseCursor::UpDownResizeCursor);
        ui::setHelp (*this, words::tempoName, words::tempoHelp);
    }

    void paint (Graphics& g) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (ui::bg0);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (isMouseOver() ? ui::tick : ui::lineSoft);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        if (editor != nullptr)
            return;

        auto r = getLocalBounds().reduced (6, 0);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText ("bpm", r.removeFromRight (jmax (24, GlyphArrangement::getStringWidthInt (ui::small(), "bpm") + 1)), Justification::centredRight, false);   // (24 on the Mac; Segoe UI's "bpm" is wider)
        g.setColour (ui::text1);
        g.setFont (ui::numbers (12.0f));
        g.drawText (String (engine.transport.bpm.load(), 1), r.withTrimmedRight (3), Justification::centredRight, false);
    }

    void mouseDown (const MouseEvent&) override   { atDown = engine.transport.bpm.load(); dragged = false; }

    void mouseDrag (const MouseEvent& e) override
    {
        const auto distance = -e.getDistanceFromDragStartY();

        if (! dragged && std::abs (distance) < 3)
            return;

        dragged = true;
        engine.setBpm (jlimit (30.0f, 300.0f, std::round ((atDown + (float) distance * (e.mods.isShiftDown() ? 0.05f : 0.5f)) * 10.0f) / 10.0f));
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (! dragged && getLocalBounds().contains (e.getPosition()))
            type();
    }

    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& d) override
    {
        if (d.isInertial || std::abs (d.deltaY) < 0.01f)
            return;

        engine.setBpm (jlimit (30.0f, 300.0f, engine.transport.bpm.load() + (d.deltaY > 0 ? 1.0f : -1.0f) * (e.mods.isShiftDown() ? 0.1f : 1.0f)));
        repaint();
    }

    void type()
    {
        editor = std::make_unique<TextEditor>();
        addAndMakeVisible (*editor);
        editor->setFont (ui::numbers (12.0f));
        editor->setJustification (Justification::centredRight);
        editor->setIndents (4, 3);
        editor->setColour (TextEditor::outlineColourId, ui::sel);
        editor->setColour (TextEditor::focusedOutlineColourId, ui::sel);
        editor->setText (String (engine.transport.bpm.load(), 1), false);
        editor->setBounds (getLocalBounds());
        editor->selectAll();
        editor->grabKeyboardFocus();

        const auto finish = [safe = SafePointer<TempoField> (this)] (bool keep)
        {
            MessageManager::callAsync ([safe, keep]
            {
                if (safe == nullptr || safe->editor == nullptr)
                    return;

                const auto text = safe->editor->getText().retainCharacters ("0123456789.,").replaceCharacter (',', '.');
                safe->editor.reset();

                if (keep && text.containsAnyOf ("0123456789"))
                    safe->engine.setBpm (jlimit (30.0f, 300.0f, text.getFloatValue()));

                safe->repaint();
            });
        };

        editor->onReturnKey = [finish] { finish (true); };
        editor->onFocusLost = [finish] { finish (true); };
        editor->onEscapeKey = [finish] { finish (false); };
        repaint();
    }

    bool typing() const   { return editor != nullptr; }

private:
    Engine& engine;
    float atDown = 120.0f;
    bool dragged = false;
    std::unique_ptr<TextEditor> editor;
};


//==============================================================================
/** A player's MARKER on the floor in front of their gear: a header (the identity stripe, the name; for a player
    with a mix of their own a headphones link, "Mix", to that mix in the Mixes tab, in Perform and Edit; in Edit a grip
    to move them and a plus to give them more), then one compact strip per instrument with, under each one that
    sounds, the line saying what it plays through. The rows are ChannelStrips (Size::row); the marker draws the rest.
*/
class StagePanel::Marker final : public Component
{
public:
    Marker (StagePanel& p, int owner)  : panel (p), ownerId (owner)
    {
        setWantsKeyboardFocus (false);

        // the link to their mix: its own component, so a click on it neither selects nor drags, and changes no sound
        addChildComponent (mixLink);
        mixLink.setMouseCursor (MouseCursor::PointingHandCursor);
        mixLink.draw = [this] (Graphics& g, Drawn& c) { paintMixLink (g, c, hearsNothing); };
        mixLink.onClick = [this] { panel.mixLinkClicked (ownerId); };
        addChildComponent (soundLink);
        soundLink.setMouseCursor (MouseCursor::PointingHandCursor);
        soundLink.draw = [] (Graphics& g, Drawn& c) { paintLink (g, c, "Sound"); };
        addChildComponent (gearLink);
        gearLink.setMouseCursor (MouseCursor::PointingHandCursor);
        gearLink.draw = [] (Graphics& g, Drawn& c) { paintLink (g, c, "Gear"); };
        gearLink.onClick = [this] { panel.select (panel.liveOf (ownerId)); panel.screen->showSound (false); };   // (during a take too: looking is free)
        soundLink.onClick = [this] { panel.activate (panel.liveOf (ownerId)); };
    }

    /** The short ways to their gear and to their plugin, for whoever never thinks of a click on the card or a double-click (T2). */
    static void paintLink (Graphics& g, Drawn& c, const String& text)
    {
        const auto over = c.isMouseOver (true), down = c.isMouseButtonDown();
        const auto box = c.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (down ? ui::bg3 : over ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (box, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (box, ui::corner, 1.0f);
        g.setColour (over ? ui::text1 : ui::text2);
        g.setFont (ui::small());
        g.drawText (text, c.getLocalBounds(), Justification::centred, false);
    }

    static int soundLinkWidth()   { return GlyphArrangement::getStringWidthInt (ui::small(), "Sound") + 13; }
    static int gearLinkWidth()    { return GlyphArrangement::getStringWidthInt (ui::small(), "Gear") + 13; }

    /** Whether a card this wide has room for Gear with the player's whole name: Mix gives up its word first. The strip gives it
        to every card or to none; a click anywhere on the card opens their gear either way. */
    bool gearFits (int cardWidth) const
    {
        return 8 + GlyphArrangement::getStringWidthInt (ui::heading(), name) + 6 + gearLinkWidth() + 2 + (hasSound ? soundLinkWidth() + 2 : 0) + (hasMix ? 24 : 0) <= cardWidth - 4;
    }

    static constexpr int headHeight = 22, lineHeight = 17, outsideHeight = 19;

    static int mixLinkWidth()   { return 6 + 12 + 4 + GlyphArrangement::getStringWidthInt (ui::small(), words::mixLink) + 6; }

    static void paintMixLink (Graphics& g, Drawn& c, bool silent)
    {
        // a pair of headphones and the word, quiet until the pointer is over it. Neutral always: while the player
        // hears nothing the orange line "No headphones chosen" under the header says so, once (not twice in orange)
        const auto area = c.getLocalBounds().toFloat();
        const auto over = c.isMouseOver (true), down = c.isMouseButtonDown();

        if (over || down)
        {
            g.setColour (Colours::white.withAlpha (down ? 0.12f : 0.07f));
            g.fillRoundedRectangle (area.reduced (0.5f), ui::corner);
        }

        ignoreUnused (silent);
        const auto colour = over ? ui::text1 : ui::text2;
        auto r = c.getLocalBounds().reduced (6, 0);
        const auto icon = r.removeFromLeft (12).toFloat().withSizeKeepingCentre (12.0f, 12.0f);
        Path band;
        band.addCentredArc (icon.getCentreX(), icon.getY() + 6.5f, 4.6f, 4.6f, 0.0f, -MathConstants<float>::halfPi * 1.1f, MathConstants<float>::halfPi * 1.1f, true);
        g.setColour (colour);
        g.strokePath (band, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
        g.fillRoundedRectangle (icon.getX() + 0.6f, icon.getY() + 6.2f, 2.8f, 4.6f, 1.0f);
        g.fillRoundedRectangle (icon.getRight() - 3.4f, icon.getY() + 6.2f, 2.8f, 4.6f, 1.0f);
        r.removeFromLeft (4);
        g.setFont (ui::small());
        if (r.getWidth() > 8) g.drawText (words::mixLink, r, Justification::centredLeft, false);
    }

    int idealHeight() const
    {
        auto h = headHeight + 2 + (hearsNothing ? lineHeight + 2 : 0) + (outside ? outsideHeight : 0) + (! hasMix ? outsideHeight : 0);

        for (const auto& r : rows)
            h += ChannelStrip::rowHeight + (r.line.isNotEmpty() ? lineHeight : 0);

        return h;
    }

    void layout()
    {
        auto area = getLocalBounds().reduced (1).withTrimmedLeft (2);
        auto head = area.removeFromTop (headHeight);
        mixLink.setVisible (hasMix);
        // (a long name on a narrow card: the link to the mix keeps its headphones and leaves out the word)
        const auto needs = 8 + GlyphArrangement::getStringWidthInt (ui::heading(), name) + 6 + (hasSound ? soundLinkWidth() + 2 : 0) + (hasGear ? gearLinkWidth() + 2 : 0);
        const auto mixWidth = needs + mixLinkWidth() > head.getWidth() ? 24 : mixLinkWidth();
        mixLink.setBounds (hasMix ? head.removeFromRight (mixWidth).reduced (0, 3) : Rectangle<int>());
        soundLink.setVisible (hasSound);
        soundLink.setBounds (hasSound ? head.removeFromRight (soundLinkWidth() + 2).reduced (1, 2) : Rectangle<int>());
        gearLink.setVisible (hasGear);
        gearLink.setBounds (hasGear ? head.removeFromRight (gearLinkWidth() + 2).reduced (1, 2) : Rectangle<int>());
        hearsArea = hearsNothing ? area.removeFromTop (lineHeight + 2) : Rectangle<int>();
        noMixArea = ! hasMix ? area.removeFromTop (outsideHeight) : Rectangle<int>();
        outsideArea = outside ? area.removeFromTop (outsideHeight) : Rectangle<int>();

        for (auto& r : rows)
        {
            r.strip->setBounds (area.removeFromTop (ChannelStrip::rowHeight));
            r.lineArea = r.line.isNotEmpty() ? area.removeFromTop (lineHeight) : Rectangle<int>();
        }
    }

    /** Where the header's links begin (its width: there are none). */
    int linksFrom() const   { return gearLink.isVisible() ? gearLink.getX() : soundLink.isVisible() ? soundLink.getX() : mixLink.isVisible() ? mixLink.getX() : getWidth(); }

    void resized() override   { layout(); }

    void paint (Graphics& g) override
    {
        const auto selected = panel.room.selectedId == ownerId;
        const auto bounds = getLocalBounds();
        g.setColour (selected || panel.pointedOwner == ownerId ? ui::bg3 : ui::bg2);
        g.fillRect (bounds);

        auto head = bounds.reduced (1).withTrimmedLeft (2).withHeight (headHeight);
        g.setColour (selected ? ui::bg5 : ui::bg3);
        g.fillRect (head);
        g.setColour (ui::lineSoft);
        g.fillRect (head.withTop (head.getBottom() - 1));
        auto text = head.reduced (8, 0);

        g.setColour (ui::text1);
        g.setFont (ui::heading());
        const auto right = linksFrom() < getWidth() ? linksFrom() : text.getRight();   // (the name stops short of the links)
        g.drawText (name, text.withRight (jmin (text.getRight(), right - 4)), Justification::centredLeft, true);

        if (! hearsArea.isEmpty())   // their own mix plays from no output: their headphones are silent
        {
            auto line = hearsArea.withTrimmedLeft (8).withTrimmedRight (8);
            g.setColour (ui::warn);
            g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) line.getX() + 3.0f, (float) line.getCentreY() }));
            line.removeFromLeft (10);
            g.setFont (ui::small());
            g.drawText (hearsWords, line, Justification::centredLeft, true);
        }

        if (! noMixArea.isEmpty())     // past the eighth player: no mix of their own (grey, no dot: how it is, not a fault)
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (words::noMixLine, noMixArea.withTrimmedLeft (10).withTrimmedRight (8), Justification::centredLeft, true);
        }

        if (! outsideArea.isEmpty())   // not in the room: how the room is, not a problem (grey, no dot)
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (words::notInRoom, outsideArea.withTrimmedLeft (10).withTrimmedRight (8), Justification::centredLeft, true);
        }

        for (const auto& r : rows)
        {
            if (r.lineArea.isEmpty())
                continue;

            auto line = r.lineArea.withTrimmedLeft (22).withTrimmedRight (8);
            const auto dim = r.quiet ? 0.45f : 1.0f;

            if (! r.wash.isTransparent())
            {
                g.setColour (r.wash);
                g.fillRect (r.lineArea);
            }

            if (r.selected)
            {
                g.setColour (ui::bg3);
                g.fillRect (r.lineArea);
            }

            if (! r.dot.isTransparent())
            {
                g.setColour (r.dot.withMultipliedAlpha (dim));
                g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ (float) line.getX() + 3.0f, (float) line.getCentreY() - 1.0f }));
                line.removeFromLeft (10);
            }

            g.setColour ((r.mixMute ? ui::mute : r.dot.isTransparent() || r.dot == ui::text3 ? ui::text3 : r.dot == ui::bad ? ui::dangerText : ui::warn).withMultipliedAlpha (dim));
            g.setFont (ui::small());
            g.drawText (r.line, line.withTrimmedBottom (3), Justification::centredLeft, true);

            if (r.mixMute)   // (a link: underlined)
                g.fillRect (line.getX(), line.withTrimmedBottom (3).getCentreY() + 7, jmin (line.getWidth(), GlyphArrangement::getStringWidthInt (ui::small(), r.line)), 1);
        }

        // the identity stripe down the left edge, the outline (light blue when selected)
        g.setColour (identity);
        g.fillRect (bounds.withWidth (3));
        g.setColour (selected ? ui::sel : ui::lineDark);
        g.drawRect (bounds, 1);
    }

    void mouseMove (const MouseEvent& e) override
    {
        String title = name, text = markerHelpText();

        if (hearsArea.contains (e.getPosition()))
        {
            title = hearsWords;
            text = hearsHelp;
        }

        if (outsideArea.contains (e.getPosition()))
        {
            title = words::notInRoom + ".";
            text = outsideHelp;
        }

        if (noMixArea.contains (e.getPosition()))
        {
            title = words::noMixLine + ".";
            text = words::noMixHelp (name);
        }

        for (const auto& r : rows)
            if (r.lineArea.contains (e.getPosition()))
            {
                title = r.line;
                text = r.lineHelp;
            }

        if (getProperties()[ui::helpTextId].toString() != text)
            ui::setHelp (*this, title, text);
    }

    String markerHelpText() const   { return words::markerHelp ((int) rows.size()); }

    void mouseEnter (const MouseEvent&) override   { panel.room.setHover (ownerId); panel.repaint(); }
    void mouseExit (const MouseEvent&) override    { if (panel.room.hoverId == ownerId) { panel.room.setHover (0); panel.repaint(); } }

    void mouseDown (const MouseEvent& e) override
    {
        // (a press on a marker selects; markers are not dragged: the gear is)
        if (e.mods.isPopupMenu())
            return panel.showCommandMenu (ownerId, this);

        if (hearsArea.contains (e.getPosition()))
            return;   // (on mouse-up: the player's mix, with its Hears through menu)

        if (outsideArea.contains (e.getPosition()))
            return;   // (on mouse-up: their settings, with Stands at's menu open)

        for (const auto& r : rows)
            if (r.lineArea.contains (e.getPosition()))
                return;   // (on mouse-up, with the fix)

        panel.openPlayerScreen (ownerId);
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        for (const auto& r : rows)   // (a warning's click went to its fix)
            if (r.lineArea.contains (e.getPosition()))
                return;

        if (! e.mods.isPopupMenu() && ! hearsArea.contains (e.getPosition()) && ! outsideArea.contains (e.getPosition()))
            panel.activate (panel.liveOf (ownerId));
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (hearsArea.contains (e.getPosition()) && hearsArea.contains (e.getMouseDownPosition()))
            return panel.hearsLineClicked (ownerId);

        if (outsideArea.contains (e.getPosition()) && outsideArea.contains (e.getMouseDownPosition()))
            return panel.outsideLineClicked (ownerId);

        for (const auto& r : rows)
            if (r.lineArea.contains (e.getPosition()) && getLocalBounds().contains (e.getPosition()))
            {
                if (r.mixMute)   panel.mixLinkClicked (ownerId);   // ("Muted in your mix": their mix, where M brings it back)
                else             panel.soundLineClicked (r.id, localAreaToGlobal (r.lineArea));
            }
    }

    struct Row
    {
        int id = 0;
        std::unique_ptr<ChannelStrip> strip;
        String line, lineHelp;
        Colour dot, wash;
        bool quiet = false, selected = false;
        bool mixMute = false;      // the line is "Muted in your mix" (a link to their mix), not a problem
        Rectangle<int> lineArea;
    };

    StagePanel& panel;
    const int ownerId;
    String name;
    Colour identity;
    bool outside = false;              // not in the room (P5): one grey line under the header
    String outsideHelp;
    Rectangle<int> outsideArea, noMixArea;
    bool hearsNothing = false;         // a player with a mix of their own, playing from no output, or from one the device does not have
    String hearsWords, hearsHelp;
    bool hasSound = false;             // what they play has a plugin: the header has Sound
    bool hasMix = false;               // a player with a mix of their own: the header has the link to it
    Rectangle<int> hearsArea;
    std::vector<Row> rows;
    bool hasGear = false;              // the strip has room for Gear on every card
    Drawn mixLink, soundLink, gearLink;
};

//==============================================================================
/** The empty band, in the band strip (Design/03-stage.md P9): a title, a sentence, Add player and "or click a place in
    the room" (not in the plain room, which has no places); on a row of its own, where the sound plays through when that is the Mac's own speakers or nothing. */
class StagePanel::EmptyCard final : public Component
{
public:
    explicit EmptyCard (StagePanel& p)  : panel (p)
    {
        addAndMakeVisible (add);
        addChildComponent (change);
        ui::setStyle (change, "flat");
        ui::setHelp (add, words::addPlayer, words::addPlayerHelp);
        ui::setHelp (change, words::change, words::audioHelp);
        add.onClick = [this] { panel.showAddSheet(); };
        change.onClick = [this] { if (panel.onAudioSettings != nullptr) panel.onAudioSettings(); };
    }

    static constexpr int height = 96;

    void paint (Graphics& g) override
    {
        auto area = getLocalBounds().withTrimmedLeft (11).withTrimmedRight (8);
        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (words::emptyTitle, area.withY (8).withHeight (18), Justification::centredLeft, true);
        g.setColour (ui::text2);
        g.setFont (ui::body());
        g.drawText (words::emptyText, area.withY (27).withHeight (18), Justification::centredLeft, true);
        g.setColour (ui::text3);
        g.setFont (ui::small());

        if (panel.roomShowsPlaces())   // (the plain room has no places: a click there selects nobody, adds no one)
            g.drawText (words::emptyOr, area.withLeft (add.getRight() + 10).withY (add.getY()).withHeight (add.getHeight()), Justification::centredLeft, true);

        if (change.isVisible())
        {
            g.setColour (ui::warn);
            g.drawText (deviceText(), area.withY (change.getY()).withHeight (change.getHeight()).withRight (change.getX() - 6), Justification::centredLeft, true);
        }
    }

    void resized() override
    {
        add.setBounds (11, 50, 100, ui::controlHeight);
        const auto warn = builtIn() || deviceName().isEmpty();
        change.setVisible (warn);
        change.setBounds (11 + GlyphArrangement::getStringWidthInt (ui::small(), deviceText()) + 6, 76, 64, 18);
    }

    String deviceText() const
    {
        const auto device = deviceName();
        return words::playsThrough + (device.isNotEmpty() ? device : String ("nothing")) + ".";
    }

    String deviceName() const
    {
        auto* device = panel.engine.deviceManager.getCurrentAudioDevice();
        return device != nullptr ? device->getName() : String();
    }

    bool builtIn() const
    {
        const auto name = deviceName();
        return name.containsIgnoreCase ("MacBook") || name.containsIgnoreCase ("Built-in") || name.containsIgnoreCase ("Speakers")
            || name.containsIgnoreCase ("iMac") || name.containsIgnoreCase ("Mac mini") || name.containsIgnoreCase ("Mac Studio");
    }

    StagePanel& panel;
    TextButton add { "Add player" }, change { "Change..." };
};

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
}

//==============================================================================
/** THE ROOM PICKER (Design/09-rooms.md R2; docs/rooms-plan.md 10). One component, used twice: "Choose a room for the
    band" on a new band's first start (no way back), and Change room later (‹ Live room, Escape). Drawn where the room's
    picture is, between the toolbar and the band strip; not a window, so the toolbar, the strip, the menus and the
    phones go on working around it. Every card is worked out from the engine each time (Engine::canSetRoom,
    suggestedRoom): nothing here is kept that the engine does not say now. */
class StagePanel::RoomPicker final : public Component
{
public:
    explicit RoomPicker (StagePanel& p)  : panel (p)
    {
        setWantsKeyboardFocus (true);
        setTitle (words::chooseHeading);
        addChildComponent (back);
        ui::setStyle (back, "flat");
        ui::setHelp (back, words::backToLive + ".", words::backToLiveHelp);
        back.setWantsKeyboardFocus (false);
        back.onClick = [this] { panel.closeRoomPicker(); };
    }

    struct Info
    {
        String id, name, line, mark, why, action, help;
        bool grey = false, here = false, primary = false, markIsHere = false;
        Image picture;
    };

    class Card final : public Button
    {
    public:
        Card (RoomPicker& p, int i)  : Button ("room card"), picker (p), index (i)
        {
            setWantsKeyboardFocus (false);   // (the picker has the keys: Left, Right, Tab, Return; R2.9)
            setMouseCursor (MouseCursor::PointingHandCursor);
        }

        void paintButton (Graphics& g, bool over, bool down) override
        {
            const auto& c = picker.cards[(size_t) index];
            const auto active = ! c.grey && ! c.here && picker.movingTo.isEmpty();
            auto r = getLocalBounds();
            const auto box = r.toFloat().reduced (0.5f);
            g.setColour (active && (over || down) ? ui::bg3 : ui::bg2);
            g.fillRoundedRectangle (box, ui::cornerLarge);
            g.setColour (ui::lineSoft);
            g.drawRoundedRectangle (box, ui::cornerLarge, 1.0f);

            if (c.here)   // the band's own room: a 2 px lit line along its top, the sign of the current tab (R2.5)
            {
                g.setColour (ui::lit);
                g.fillRect (r.getX() + 1, r.getY(), r.getWidth() - 2, 2);
            }

            if (picker.focused == index && picker.hasKeyboardFocus (true) && active)
            {
                g.setColour (ui::sel);
                g.drawRoundedRectangle (box.expanded (1.5f), ui::cornerLarge + 1.0f, 1.0f);
            }

            if (c.picture.isValid() && picker.pictureHeight > 0)
            {
                auto im = r.removeFromTop (picker.pictureHeight).reduced (1, 1).withTrimmedBottom (-1);
                g.saveState();
                g.reduceClipRegion (im);
                g.setOpacity (c.grey ? 0.35f : 1.0f);
                g.drawImage (c.grey ? picker.grey (c.picture) : c.picture, im.toFloat(), RectanglePlacement::fillDestination);
                g.restoreState();
            }

            r = r.reduced (12, 0).withTrimmedTop (10).withTrimmedBottom (12);
            auto mark = r.removeFromTop (16);

            if (c.mark.isNotEmpty())
            {
                const auto m = mark.removeFromLeft (12).toFloat();

                // a plain dot for both marks: an arrow read as something that opens (beginner-advocate, U3)
                g.setColour (ui::lit);
                g.fillEllipse (m.withSizeKeepingCentre (7.0f, 7.0f).withX (m.getX()));

                g.setColour (ui::text1);
                g.setFont (ui::strong());
                g.drawText (c.mark, mark, Justification::centredLeft, true);
            }

            r.removeFromTop (3);
            g.setColour (c.grey ? ui::textOff : ui::text1);
            g.setFont (ui::heading());
            g.drawText (c.name, r.removeFromTop (19), Justification::centredLeft, true);
            r.removeFromTop (2);
            g.setColour (c.grey ? ui::textOff : ui::text2);
            g.setFont (ui::body());
            const auto lineLines = RoomPicker::linesFor (c.line, ui::body(), r.getWidth());
            g.drawFittedText (c.line, r.removeFromTop (lineLines * 17), Justification::topLeft, lineLines, 1.0f);

            if (c.why.isNotEmpty())
            {
                r.removeFromTop (4);
                const auto whyLines = RoomPicker::linesFor (c.why, ui::small(), r.getWidth());
                g.setColour (c.grey ? ui::text2 : ui::text3);
                g.setFont (ui::small());
                g.drawFittedText (c.why, r.removeFromTop (whyLines * 16), Justification::topLeft, whyLines, 1.0f);
            }

            // at the foot: the button, "The band is here" in its place, or nothing on a grey card (R2.2, R2.5, R2.6)
            if (c.action.isNotEmpty())
            {
                const auto w = GlyphArrangement::getStringWidthInt (ui::strong(), c.action) + 26;
                const auto b = r.removeFromBottom (24).removeFromLeft (w).toFloat().reduced (0.5f);
                const auto movingHere = picker.movingTo == c.id;
                const auto lit = c.primary || movingHere;
                g.setColour (lit ? (over && ! movingHere ? ui::litHover : ui::lit) : over ? ui::bg5 : ui::bg4);
                g.fillRoundedRectangle (b, ui::corner);
                g.setColour (ui::lineCtl);
                g.drawRoundedRectangle (b, ui::corner, 1.0f);
                g.setColour (lit ? ui::textOnLit : ui::text1);
                g.setFont (lit ? ui::strong() : ui::body());
                g.drawText (movingHere ? words::moving : c.action, b.toNearestInt(), Justification::centred, false);
            }
        }

        void clicked() override   { picker.choose (index); }

        RoomPicker& picker;
        const int index;
    };

    static int linesFor (const String& text, const Font& font, int width)
    {
        // greedy, word by word, as drawFittedText lays it out with no squashing
        if (text.isEmpty() || width <= 0)
            return 0;

        auto lines = 1;
        auto x = 0.0f;
        const auto space = GlyphArrangement::getStringWidth (font, " ");

        for (const auto& w : StringArray::fromTokens (text, " ", ""))
        {
            const auto ww = GlyphArrangement::getStringWidth (font, w);

            if (x > 0.0f && x + space + ww > (float) width)
            {
                ++lines;
                x = ww;
            }
            else
            {
                x += (x > 0.0f ? space : 0.0f) + ww;
            }
        }

        return lines;
    }

    Image grey (const Image& im) const
    {
        auto copy = im.createCopy();
        copy.desaturate();
        return copy;
    }

    bool firstStart() const     { return ! panel.engine.roomChosen() || firstMove; }

    /** The cards, as the engine answers now; true if anything shown changed. */
    bool fill()
    {
        auto& e = panel.engine;
        const auto first = firstStart();
        const auto recording = panel.recordingNow();
        const auto players = e.playerCount();
        auto* suggested = e.suggestedRoom();
        std::vector<Info> now;
        String shape;

        for (auto& plan : stage::rooms())
        {
            Info c;
            c.id = plan.roomId;
            c.name = plan.name;
            c.line = words::roomLine (plan.roomId);
            const auto fit = e.canSetRoom (plan.roomId);
            c.here = ! first && fit.answer == Engine::RoomMove::same;

            if (c.here)
            {
                c.mark = words::bandIsHere;
                c.markIsHere = true;
            }
            else if (suggested == &plan && players > 0)
            {
                c.mark = first ? words::suggestedFor (players) : words::fitsBest (players);
            }

            if (fit.answer == Engine::RoomMove::tooManyPlayers)
            {
                c.grey = true;
                c.why = words::tooMany (fit.most, fit.players);
                c.help = words::tooManyHelp (fit.most, fit.players);
            }
            else if (! c.here && ! fit.notSeated.isEmpty())
            {
                c.why = words::notSeatedLine (plan, fit.notSeated, fit.notSeatedKind);
            }

            if ((recording || fit.answer == Engine::RoomMove::recording) && ! c.here)
                c.grey = true;   // (the engine's own answer, and the shell's count-in)

            c.action = c.here || c.grey ? String() : first ? words::choose : words::moveHere;
            c.primary = ! c.grey && ! c.here && suggested == &plan && players > 0;

            if (c.help.isEmpty())
                c.help = c.here ? words::bandIsHere + "." : recording ? words::notWhileRecording
                                : plan.roomId == "woodroom-b" ? String ("Holds a band of any size; eight players have a place in the picture.") + words::dot + "Click or Return"
                                : "Holds " + (plan.most == 1 ? String ("one player") : "up to " + String (plan.most) + " players") + "." + words::dot + "Click or Return";

            c.picture = previews[plan.roomId];

            if (! c.picture.isValid() && ! triedPreview.contains (plan.roomId))
            {
                triedPreview.add (plan.roomId);   // (read once a showing; none: the card is its words alone, R2.2, R8)
                const auto previewFile = stage::artFolder (stage::Room::live, plan.roomId).getChildFile ("preview.jpg");

                if (previewFile.existsAsFile())
                    previews[plan.roomId] = c.picture = ImageFileFormat::loadFrom (previewFile);
            }

            shape << c.id << c.mark << c.why << c.action << (int) c.grey << (int) c.here << (int) c.primary << (int) c.picture.isValid() << "|";
            now.push_back (std::move (c));
        }

        shape << (int) first << (int) recording << (int) players << movingTo << getWidth() << "x" << getHeight();

        if (shape == shown)
            return false;

        shown = shape;
        cards = std::move (now);
        setTitle (first ? words::chooseHeading : words::changeHeading);

        while (buttons.size() < (int) cards.size())
            addAndMakeVisible (buttons.add (new Card (*this, buttons.size())));

        if (! isPositiveAndBelow (focused, (int) cards.size()) || ! choosable (focused))
        {
            focused = -1;

            for (int i = 0; i < (int) cards.size(); ++i)
                if (cards[(size_t) i].primary)
                    focused = i;

            if (focused < 0)
                for (int i = 0; i < (int) cards.size() && focused < 0; ++i)
                    if (choosable (i))
                        focused = i;
        }

        for (int i = 0; i < (int) cards.size(); ++i)
        {
            auto& c = cards[(size_t) i];
            auto* b = buttons[i];
            b->setEnabled (choosable (i) || c.here || c.grey);   // (grey and here: they say why under the pointer, and do nothing)
            b->setMouseCursor (choosable (i) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
            StringArray read;   // VoiceOver: mark, name, line, why, action (R2.9)

            for (auto& part : { c.mark, c.name, c.line, c.why, c.action })
                if (part.isNotEmpty())
                    read.add (part.trimCharactersAtEnd ("."));

            b->setTitle (read.joinIntoString (". ") + (c.grey ? ". Dimmed" : ""));
            ui::setHelp (*b, c.name + ".", c.help);
        }

        resized();
        repaint();
        return true;
    }

    bool choosable (int i) const
    {
        return isPositiveAndBelow (i, (int) cards.size()) && ! cards[(size_t) i].grey && ! cards[(size_t) i].here && movingTo.isEmpty();
    }

    void choose (int i)
    {
        if (choosable (i))
            panel.chooseRoom (cards[(size_t) i].id);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg1);

        if (! firstStart())
        {
            g.setColour (ui::bg2);
            g.fillRect (0, 0, getWidth(), headerHeight);
            g.setColour (ui::lineDark);
            g.fillRect (0, headerHeight - 1, getWidth(), 1);
            g.setColour (ui::text1);
            g.setFont (ui::heading());
            g.drawText (words::changeRoom, Rectangle<int> (back.getRight() + 10, 0, 300, headerHeight - 1), Justification::centredLeft, false);
        }

        g.setColour (ui::text1);
        g.setFont (ui::heading());
        g.drawText (firstStart() ? words::chooseHeading : words::changeHeading, headingArea, Justification::centred, true);

        if (panel.recordingNow())   // (also on the first start: R10 lets a take run while the picker is up)
        {
            // the line gives way to the reason, with a red dot before it (R2.3)
            const auto w = GlyphArrangement::getStringWidthInt (ui::body(), words::notWhileRecording);
            auto r = lineArea.withSizeKeepingCentre (w + 15, 18);
            g.setColour (ui::rec);
            g.fillEllipse (r.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
            r.removeFromLeft (7);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (words::notWhileRecording, r, Justification::centredLeft, false);
        }
        else
        {
            g.setColour (ui::text2);
            g.setFont (ui::body());
            g.drawFittedText (lineText(), lineArea, Justification::centredTop, 3, 1.0f);
        }

        if (! hintArea.isEmpty())
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (words::chooseHint, hintArea, Justification::centred, true);
        }
    }

    String lineText() const     { return firstStart() ? words::chooseLine : words::changeLine; }

    void resized() override
    {
        auto area = getLocalBounds();
        back.setVisible (! firstStart());

        if (! firstStart())
        {
            auto header = area.removeFromTop (headerHeight);
            back.setBounds (header.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::body(), words::backToLive) + 24).reduced (4, 5));
        }

        area = area.reduced (24, 16);
        const auto n = (int) cards.size();
        const auto anyPicture = std::any_of (cards.begin(), cards.end(), [] (const Info& c) { return c.picture.isValid(); });
        const auto widest = ! anyPicture ? 300 : getTopLevelComponent() != nullptr && getTopLevelComponent()->getWidth() >= 1400 ? 400 : 360;
        const auto cardW = jlimit (280, widest, n > 0 ? (area.getWidth() - 16 * (n - 1)) / n : widest);
        const auto rowW = n * cardW + jmax (0, n - 1) * 16;
        const auto lineW = jmin (700, area.getWidth());
        const auto lineH = linesFor (lineText(), ui::body(), lineW) * 17;
        const auto hinted = firstStart() && panel.engine.playerCount() == 0;

        // the words of the tallest card; the pictures take what height is left, and go below 110 (R2.2)
        auto textH = 0;

        for (auto& c : cards)
        {
            auto h = 10 + 16 + 3 + 19 + 2 + linesFor (c.line, ui::body(), cardW - 24) * 17;

            if (c.why.isNotEmpty())
                h += 4 + linesFor (c.why, ui::small(), cardW - 24) * 16;

            textH = jmax (textH, h + 10 + 24 + 12);
        }

        const auto around = 20 + 6 + lineH + 16 + (hinted ? 30 : 0);
        pictureHeight = anyPicture ? jmin (cardW * 3 / 5, area.getHeight() - around - textH) : 0;

        if (pictureHeight < 110)
            pictureHeight = 0;

        const auto cardH = textH + pictureHeight;
        const auto blockH = around + cardH;
        auto y = area.getY() + jmax (0, (area.getHeight() - blockH) / 2);
        headingArea = { area.getX(), y, area.getWidth(), 20 };
        y += 20 + 6;
        lineArea = Rectangle<int> (0, y, lineW, lineH).withCentre ({ area.getCentreX(), y + lineH / 2 });
        y += lineH + 16;
        auto x = area.getX() + jmax (0, (area.getWidth() - rowW) / 2);

        for (int i = 0; i < buttons.size(); ++i)
        {
            buttons[i]->setVisible (i < n);
            buttons[i]->setBounds (x, y, cardW, cardH);
            x += cardW + 16;
        }

        y += cardH;
        hintArea = hinted ? Rectangle<int> (area.getX(), y + 14, area.getWidth(), 16) : Rectangle<int>();
    }

    bool keyPressed (const KeyPress& key) override
    {
        // R2.9: Left / Right and Tab move between the cards that can be chosen; Return or Space chooses; Escape leaves
        // Change room (only Change room). 1, 2 and 3 are the Mixes tab's
        const auto step = [this] (int d)
        {
            for (int k = 1; k <= (int) cards.size(); ++k)
            {
                const auto i = (focused + d * k + (int) cards.size() * 4) % (int) cards.size();

                if (choosable (i))
                {
                    focused = i;
                    repaint();
                    return true;
                }
            }

            return true;
        };

        if (key.isKeyCode (KeyPress::leftKey) || (key.isKeyCode (KeyPress::tabKey) && key.getModifiers().isShiftDown()))   return step (-1);
        if (key.isKeyCode (KeyPress::rightKey) || key.isKeyCode (KeyPress::tabKey))                                          return step (1);
        if (key.isKeyCode (KeyPress::returnKey) || key.isKeyCode (KeyPress::spaceKey))                                       { choose (focused); return true; }

        if (key.isKeyCode (KeyPress::escapeKey))
        {
            if (! firstStart())
                panel.closeRoomPicker();

            return true;   // (the first start has no way back: Escape leaves it where it is)
        }

        return false;
    }

    void focusGained (FocusChangeType) override   { repaint(); }
    void focusLost (FocusChangeType) override     { repaint(); }

    std::unique_ptr<AccessibilityHandler> createAccessibilityHandler() override
    {
        struct Handler final : public AccessibilityHandler
        {
            explicit Handler (RoomPicker& p)  : AccessibilityHandler (p, AccessibilityRole::group), picker (p) {}
            String getTitle() const override   { return picker.firstStart() ? words::chooseHeading : words::changeHeading; }
            String getHelp() const override    { return picker.lineText(); }
            RoomPicker& picker;
        };

        return std::make_unique<Handler> (*this);
    }

    var describe() const
    {
        auto* o = new DynamicObject();
        auto* window = getTopLevelComponent();
        o->setProperty ("shown", isVisible());
        o->setProperty ("mode", firstStart() ? "first" : "change");
        o->setProperty ("heading", firstStart() ? words::chooseHeading : words::changeHeading);
        o->setProperty ("line", panel.recordingNow() ? words::notWhileRecording : lineText());
        o->setProperty ("hint", hintArea.isEmpty() ? String() : words::chooseHint);
        o->setProperty ("back", back.isVisible() ? back.getButtonText() : String());
        o->setProperty ("moving", movingTo);
        o->setProperty ("pictureHeight", pictureHeight);
        o->setProperty ("focused", isPositiveAndBelow (focused, (int) cards.size()) ? cards[(size_t) focused].id : String());
        o->setProperty ("hasFocus", hasKeyboardFocus (true));

        if (window != nullptr)
            o->setProperty ("rect", rectIn (*this, getLocalBounds(), *window));

        Array<var> list;

        for (int i = 0; i < (int) cards.size(); ++i)
        {
            auto& c = cards[(size_t) i];
            auto* co = new DynamicObject();
            co->setProperty ("id", c.id);
            co->setProperty ("name", c.name);
            co->setProperty ("line", c.line);
            co->setProperty ("mark", c.mark);
            co->setProperty ("why", c.why);
            co->setProperty ("action", movingTo == c.id ? words::moving : c.action);
            co->setProperty ("grey", c.grey);
            co->setProperty ("here", c.here);
            co->setProperty ("default", c.primary);
            co->setProperty ("picture", c.picture.isValid());
            co->setProperty ("help", c.help);
            co->setProperty ("voiceOver", buttons[i]->getTitle());

            if (window != nullptr)
                co->setProperty ("rect", rectIn (*buttons[i], buttons[i]->getLocalBounds(), *window));

            list.add (var (co));
        }

        o->setProperty ("cards", list);
        return var (o);
    }

    void reset()
    {
        shown.clear();
        triedPreview.clear();
        previews.clear();
        focused = -1;
    }

    static constexpr int headerHeight = 32;
    StagePanel& panel;
    TextButton back { words::backToLive };
    std::vector<Info> cards;
    OwnedArray<Card> buttons;
    std::map<String, Image> previews;
    StringArray triedPreview;
    String shown, movingTo;      // movingTo: the room chosen, until its first picture is on screen ("Moving...", R2.8)
    bool firstMove = false;      // the move being made is a new band's first choice (the picker keeps its first-start words meanwhile)
    double movingSince = 0.0;
    int focused = -1, pictureHeight = 0;
    Rectangle<int> headingArea, lineArea, hintArea;
};

//==============================================================================
/** A scene refused because the room holds fewer players than it has (Design/09-rooms.md R5): the reason, over the room
    at its top, with the one button that moves the band to the smallest room that holds the scene and then recalls it.
    Drawn from Engine::roomRefusal, so it stays until the engine forgets the refusal (the next click elsewhere, another
    scene action, Stop, a move), never on a timer. */
class StagePanel::RefusedNotice final : public Component
{
public:
    explicit RefusedNotice (StagePanel& p)  : panel (p)
    {
        addAndMakeVisible (move);
        move.setWantsKeyboardFocus (false);
        move.onClick = [this] { panel.moveForRefusedScene(); };
    }

    bool fill()
    {
        auto& e = panel.engine;
        const auto r = e.roomRefusal;
        auto* scene = e.scenes[r.scene];
        auto* to = stage::room (r.roomId);
        const auto now = scene != nullptr && to != nullptr ? words::sceneRefused (scene->name, r.players, e.room()) : String();
        const auto button = to != nullptr ? words::moveTo (to->name) : String();

        if (now == text && button == move.getButtonText())
            return false;

        text = now;
        move.setButtonText (button);
        ui::setHelp (move, button + ".", scene != nullptr ? words::moveThenRecall (scene->name) : String());
        setTitle (text);
        return true;
    }

    int idealWidth() const
    {
        return 12 + 8 + 10 + GlyphArrangement::getStringWidthInt (ui::body(), text) + 10 + buttonWidth() + 6;
    }

    int buttonWidth() const   { return GlyphArrangement::getStringWidthInt (ui::body(), move.getButtonText()) + 22; }

    void paint (Graphics& g) override
    {
        const auto box = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Colour (0xf5222222));
        g.fillRoundedRectangle (box, ui::corner);
        g.setColour (ui::warn);
        g.drawRoundedRectangle (box, ui::corner, 1.0f);
        auto r = getLocalBounds().withTrimmedLeft (12).withRight (move.getX() - 10);
        g.fillEllipse (r.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
        r.removeFromLeft (10);
        g.setColour (ui::text1);
        g.setFont (ui::body());
        g.drawFittedText (text, r, Justification::centredLeft, 2, 1.0f);
    }

    void resized() override
    {
        move.setBounds (getLocalBounds().removeFromRight (buttonWidth() + 6).withTrimmedRight (6).withSizeKeepingCentre (buttonWidth(), ui::controlHeight));
    }

    StagePanel& panel;
    String text;
    TextButton move;
};

/** Every mouse press anywhere in the app: the notices that stay "until the next click" go (a refused scene's, R5; the first
    choice's message, R2.8). JUCE calls this after the pressed component's own mouseDown: it works because every scene recall
    on the Stage acts on mouseUp (setlist rows, the buttons). A control that recalled a scene on mouseDown would have its
    refused notice forgotten at once. */
struct StagePanel::ClickWatch final : public MouseListener
{
    std::function<void (const MouseEvent&)> down;
    void mouseDown (const MouseEvent& e) override   { if (down != nullptr) down (e); }
};

//==============================================================================
/** THE BAND STRIP (Design/03-stage.md P3): under the room, one row of entries (the markers) in the order the players
    stand, those not in the room last after a divider. It scrolls sideways when the entries at 168 do not fit, with a
    button over each edge that hides entries ("‹ 3", "3 ›"). StagePanel::placeMarkers lays it out. */
class StagePanel::Strip final : public Component,
                                private Timer
{
public:
    explicit Strip (StagePanel& p)  : panel (p)
    {
        for (auto* b : { &left, &right })
        {
            addChildComponent (*b);
            b->setMouseCursor (MouseCursor::PointingHandCursor);
        }

        left.draw = [this] (Graphics& g, Drawn& d) { paintMore (g, d, true); };
        right.draw = [this] (Graphics& g, Drawn& d) { paintMore (g, d, false); };
        left.onClick = [this] { panel.scrollStrip (panel.stripScroll - (getWidth() - 16), true); };
        right.onClick = [this] { panel.scrollStrip (panel.stripScroll + (getWidth() - 16), true); };
    }

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg1);
        g.setColour (ui::lineSoft);
        g.fillRect (0, 0, getWidth(), 1);

        if (dividerX >= 0)   // between the players in the room and those who are not
            g.fillRect (dividerX, 6, 1, getHeight() - 10);
    }

    void paintMore (Graphics& g, Drawn& d, bool atLeft)
    {
        // a fade over the edge, the count of hidden entries, and a dot when any of them has a warning
        const auto b = d.getLocalBounds().toFloat();
        g.setGradientFill (ColourGradient (ui::bg1, atLeft ? b.getX() : b.getRight(), 0.0f, ui::bg1.withAlpha (0.0f), atLeft ? b.getRight() : b.getX(), 0.0f, false));
        g.fillRect (b);
        auto pill = b.withSizeKeepingCentre (26.0f, 22.0f);
        g.setColour (d.isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (pill, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (pill.reduced (0.5f), ui::corner, 1.0f);
        const auto count = atLeft ? hiddenLeft : hiddenRight;
        const auto text = atLeft ? String::fromUTF8 ("\xe2\x80\xb9 ") + String (count) : String (count) + String::fromUTF8 (" \xe2\x80\xba");
        g.setColour (ui::text1);
        g.setFont (ui::small());
        g.drawText (text, pill, Justification::centred, false);
        const auto dot = atLeft ? leftDot : rightDot;

        if (! dot.isTransparent())
        {
            g.setColour (dot);
            g.fillEllipse (pill.getRight() - 5.0f, pill.getY() - 1.0f, 6.0f, 6.0f);
        }
    }

    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel) override
    {
        auto dx = wheel.deltaX;

        if (approximatelyEqual (dx, 0.0f) && e.mods.isShiftDown())   // (Shift-scroll: sideways)
            dx = wheel.deltaY;

        if (approximatelyEqual (dx, 0.0f))
            return;

        panel.scrollStrip (panel.stripScroll - roundToInt (dx * 300.0f), false);
        startTimer (180);   // (when it stops: to an entry's left edge)
    }

    void timerCallback() override
    {
        stopTimer();
        panel.scrollStrip (panel.stripScroll, true);
    }

    StagePanel& panel;
    Drawn left, right;
    int dividerX = -1, hiddenLeft = 0, hiddenRight = 0;
    Colour leftDot, rightDot;
};

namespace { void confirm (Component& near, const String& title, const String& message, const String& button, std::function<void()> then, std::function<void()> answered = {}); }

//==============================================================================
/** The setlist (spec section 8): every scene as a row, recall with a click, rename with a double-click, drag
    the grip to reorder; under it Update, Save as new, Rename, Revert and Delete for the current scene. Shown in
    a CallOutBox from the scene selector; it reads the engine whenever it paints, so it is never out of date. */
class StagePanel::ScenesPopover final : public Component,
                                        private Timer
{
public:
    explicit ScenesPopover (StagePanel& p)  : panel (p)
    {
        for (auto* b : { &update, &saveNew, &rename, &revert, &remove })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
            ui::setStyle (*b, "ghost");
        }

        ui::setStyle (remove, "danger");
        ui::setHelp (update, words::updateName, words::updateHelp ("the current scene"));
        ui::setHelp (saveNew, words::saveNewName, words::saveNewHelp);
        ui::setHelp (rename, words::renameButton, words::renameHelp);
        ui::setHelp (revert, words::revert, words::revertHelp);
        ui::setHelp (remove, words::deleteScene, words::deleteHelp);
        update.onClick = [this] { panel.updateScene(); repaint(); };
        saveNew.onClick = [this] { panel.engine.addScene(); panel.refresh(); startRename (panel.engine.currentScene); };
        rename.onClick = [this] { startRename (panel.engine.currentScene); };
        revert.onClick = [this] { if (panel.engine.currentScene >= 0) panel.engine.recallScene (panel.engine.currentScene); panel.refresh(); };
        remove.onClick = [this] { askToDelete(); };
        layout();
        startTimerHz (4);
    }

    static constexpr int width = 440, rowHeight = 28, buttonsHeight = 44, emptyHeight = 110;
    void stop()                              { stopTimer(); }

    void layout()
    {
        const auto count = panel.engine.scenes.size();
        shownCount = count;
        setSize (width, count == 0 ? emptyHeight : jmin (12, count) * rowHeight + 8 + buttonsHeight);
        auto bar = getLocalBounds().removeFromBottom (buttonsHeight).reduced (8, 9);

        if (count == 0)
        {
            for (auto* b : { &update, &rename, &revert, &remove })
                b->setVisible (false);

            saveNew.setBounds (bar.withSizeKeepingCentre (110, bar.getHeight()));
            return;
        }

        for (auto* b : { &update, &rename, &revert, &remove })
            b->setVisible (true);

        update.setBounds (bar.removeFromLeft (64));
        bar.removeFromLeft (6);

        saveNew.setBounds (bar.removeFromLeft (104));
        bar.removeFromLeft (6);
        rename.setBounds (bar.removeFromLeft (66));
        bar.removeFromLeft (6);
        revert.setBounds (bar.removeFromLeft (100));
        remove.setBounds (bar.removeFromRight (70));
    }

    Rectangle<int> rowArea (int i) const     { return { 0, 4 + i * rowHeight, width, rowHeight }; }

    int rowAt (int y) const
    {
        const auto i = (y - 4) / rowHeight;
        return y >= 4 && i < jmin (12, panel.engine.scenes.size()) ? i : -1;
    }

    void paint (Graphics& g) override
    {
        auto& band = panel.engine;

        if (band.scenes.isEmpty())
        {
            auto area = getLocalBounds().reduced (16, 12);
            g.setColour (ui::text1);
            g.setFont (ui::heading());
            g.drawText (words::noScenesYet, area.removeFromTop (20), Justification::centred);
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawFittedText (words::noScenesText, area.removeFromTop (30), Justification::centred, 2);
            return;
        }

        const auto current = band.currentScene;

        for (int i = 0; i < jmin (12, band.scenes.size()); ++i)
        {
            auto row = rowArea (i);

            if (i == current)
            {
                g.setColour (ui::selRow);
                g.fillRect (row);
            }
            else if (i == overRow)
            {
                g.setColour (ui::bg4);
                g.fillRect (row);
            }

            g.setColour (ui::lineDark);
            g.fillRect (row.withTop (row.getBottom() - 1));
            auto r = row.reduced (8, 0);

            // the grip, the play mark on the current one, the number
            auto grip = r.removeFromLeft (12);
            g.setColour (ui::text3);

            for (int dy = -4; dy <= 4; dy += 4)
                for (int dx = 0; dx <= 4; dx += 4)
                    g.fillEllipse ((float) grip.getX() + 2.0f + (float) dx, (float) grip.getCentreY() - 1.0f + (float) dy, 2.0f, 2.0f);

            auto mark = r.removeFromLeft (16);

            if (i == current)
            {
                Path p;
                const auto c = mark.getCentre().toFloat();
                p.addTriangle (c.x - 3.0f, c.y - 4.0f, c.x - 3.0f, c.y + 4.0f, c.x + 4.0f, c.y);
                g.setColour (ui::mon);
                g.fillPath (p);
            }

            g.setColour (ui::text3);
            g.setFont (ui::numbers (11.0f));
            g.drawText (String (i + 1), r.removeFromLeft (20), Justification::centredLeft);

            auto* scene = band.scenes[i];
            const auto sceneTempo = scene->band != nullptr ? scene->band->getDoubleAttribute ("bpm", 0.0) : 0.0;
            g.setFont (ui::numbers (11.0f));
            g.drawText (sceneTempo > 0.0 ? words::bpm (sceneTempo) : String(), r.removeFromRight (60), Justification::centredRight);

            if (current >= 0 && i == current + 1)
            {
                g.setFont (ui::small());
                g.drawText (words::next, r.removeFromRight (40), Justification::centredRight);
            }

            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (scene->name, r, Justification::centredLeft, true);
        }

        g.setColour (ui::lineDark);
        g.fillRect (0, getHeight() - buttonsHeight, getWidth(), 1);
    }

    void timerCallback() override
    {
        if (panel.engine.scenes.size() != shownCount)
        {
            layout();

            if (auto* box = findParentComponentOfClass<CallOutBox>())
                box->updatePosition (box->getBounds().withSize (1, 1), box->getParentMonitorArea());   // (keeps its place; the box follows its content's size)
        }

        const auto current = panel.engine.currentScene;
        update.setEnabled (current >= 0 && ! panel.engine.studio().isRecording());
        rename.setEnabled (current >= 0);
        revert.setEnabled (current >= 0);
        remove.setEnabled (current >= 0);
        repaint();
    }

    void mouseMove (const MouseEvent& e) override
    {
        const auto row = rowAt (e.y);
        overRow = row;
        ui::setHelp (*this, row >= 0 && panel.engine.scenes[row] != nullptr ? panel.engine.scenes[row]->name : String(), words::sceneRowHelp);
        repaint();
    }

    void mouseExit (const MouseEvent&) override   { overRow = -1; repaint(); }

    void mouseDown (const MouseEvent& e) override
    {
        dragRow = rowAt (e.y);
        dragging = dragRow >= 0 && e.x < 24;   // (the grip)
    }

    void mouseDrag (const MouseEvent& e) override
    {
        if (! dragging || dragRow < 0)
            return;

        // one place at a time, as the pointer crosses into the next row
        const auto target = jlimit (0, panel.engine.scenes.size() - 1, rowAt (jlimit (4, getHeight() - buttonsHeight - 1, e.y)));

        while (target != dragRow && target >= 0)
        {
            const auto delta = target > dragRow ? 1 : -1;
            panel.engine.moveScene (dragRow, delta);
            dragRow += delta;
        }

        panel.refresh();
        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (std::exchange (dragging, false) || e.mouseWasDraggedSinceMouseDown())
            return;

        if (const auto row = rowAt (e.y); row >= 0 && e.getNumberOfClicks() == 1)
        {
            panel.engine.recallScene (row);
            panel.refresh();
            repaint();
        }
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        if (const auto row = rowAt (e.y); row >= 0 && e.x > 56)
            startRename (row);
    }

    void startRename (int index)
    {
        if (panel.engine.scenes[index] == nullptr)
            return;

        layout();
        nameField = std::make_unique<TextEditor>();
        nameField->setFont (ui::body());
        nameField->setIndents (6, 4);
        nameField->setColour (TextEditor::outlineColourId, ui::sel);
        nameField->setColour (TextEditor::focusedOutlineColourId, ui::sel);
        nameField->setText (panel.engine.scenes[index]->name, false);
        ui::setHelp (*nameField, words::sceneNameField, words::sceneNameHelp);
        addAndMakeVisible (*nameField);
        nameField->setBounds (rowArea (index).withTrimmedLeft (64).withTrimmedRight (80).reduced (0, 2));
        nameField->selectAll();
        nameField->grabKeyboardFocus();
        const auto finish = [safe = SafePointer<ScenesPopover> (this), index] (bool keep)
        {
            MessageManager::callAsync ([safe, index, keep]
            {
                if (safe == nullptr || safe->nameField == nullptr)
                    return;

                const auto name = safe->nameField->getText().trim();
                safe->nameField.reset();

                if (keep && name.isNotEmpty())
                    safe->panel.engine.renameScene (index, name);

                safe->panel.refresh();
                safe->repaint();
            });
        };
        nameField->onReturnKey = [finish] { finish (true); };
        nameField->onFocusLost = [finish] { finish (true); };
        nameField->onEscapeKey = [finish] { finish (false); };
    }

    void askToDelete()
    {
        const auto index = panel.engine.currentScene;

        if (auto* scene = panel.engine.scenes[index])
            confirm (panel, words::deleteTitle (scene->name), words::cantUndo, words::deleteButton,
                     [safe = SafePointer<StagePanel> (&panel), index] { if (safe != nullptr) { safe->engine.deleteScene (index); safe->refresh(); } });
    }

    StagePanel& panel;
    int shownCount = 0, overRow = -1, dragRow = -1;
    bool dragging = false;
    TextButton update { words::update }, saveNew { words::saveNew }, rename { words::renameButton }, revert { words::revert }, remove { words::deleteScene };
    std::unique_ptr<TextEditor> nameField;
};

//==============================================================================
namespace
{
void drawDropArrow (Graphics& g, Point<float> c, Colour colour)
{
    Path p;
    p.addTriangle (c.x - 3.0f, c.y - 1.6f, c.x + 3.0f, c.y - 1.6f, c.x, c.y + 1.8f);
    g.setColour (colour);
    g.fillPath (p);
}

/** The metronome: a tall triangle with its arm. */
void drawMetronome (Graphics& g, Rectangle<float> box, Colour colour)
{
    const auto c = box.getCentre();
    Path body;
    body.addTriangle (c.x - 4.5f, c.y + 6.0f, c.x + 4.5f, c.y + 6.0f, c.x, c.y - 6.5f);
    g.setColour (colour);
    g.strokePath (body, PathStrokeType (1.3f, PathStrokeType::curved, PathStrokeType::rounded));
    g.drawLine (c.x, c.y + 3.5f, c.x + 4.5f, c.y - 4.0f, 1.3f);
}

/** Asks before something that can't be undone; `then` runs only on yes, `answered` before it on either answer. */
void confirm (Component& near, const String& title, const String& message, const String& button, std::function<void()> then, std::function<void()> answered)
{
    AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon).withTitle (title).withMessage (message)
                                               .withButton (button, 1).withButton (words::cancel, 0).withAssociatedComponent (&near),
                            [then, answered] (int result)
                            {
                                if (answered != nullptr)               answered();
                                if (result == 1 && then != nullptr)    then();
                            });
}
}

//==============================================================================
StagePanel::StagePanel (Engine& e)  : room (e), engine (e)
{
    setWantsKeyboardFocus (true);
    addAndMakeVisible (room);
    room.onContextMenu = [this] (int id, Component* target) { showCommandMenu (id, target); };
    room.onActivate = [this] (int id, Component*) { activate (id); };
    room.onPick = [this] (int id)   // (empty floor: nobody, the whole room)
    {
        // (a player's own id is also what a click on their place or tag gives: their screen opens on what they play)
        auto* m = engine.find (id);
        select (m != nullptr && m->standby ? liveOf (m->ownerId != 0 ? m->ownerId : id) : id);
    };
    room.onPickStored = [this] (int id) { select (id); };   // (a stored instrument: their Gear with it chosen; it does not go live, R7)
    room.onLayout = [this] { placeMarkers(); };

    // the photoreal room (Design/03-stage.md P1 to P6): free places offered, drops, the strip lit from the room
    room.onOffer = [this] (const String& place) { showAddSheet (place); };
    room.onMoveTo = [this] (int ownerId, const String& place) { standAt (ownerId, place); };
    room.onPoint = [this] (int ownerId)
    {
        if (std::exchange (pointedOwner, ownerId) != ownerId)
            for (auto* mk : markers)
                mk->repaint();
    };
    room.identityOf = [this] (int ownerId) { auto* o = engine.find (ownerId); return o != nullptr ? colourOf (*o) : ui::text3; };
    room.warningOf = [this] (int ownerId)
    {
        // the worst warning line of theirs in the strip: red for a failed plugin, else orange (P2)
        Colour worst;

        for (auto* mk : markers)
            if (mk->ownerId == ownerId && mk->hearsNothing)   // (as in the thin strip)
                worst = ui::warn;

        for (auto* mk : markers)
            if (mk->ownerId == ownerId)
                for (auto& r : mk->rows)
                    if (r.line.isNotEmpty() && ! r.mixMute && (r.dot == ui::bad || r.dot == ui::warn))
                        worst = r.dot == ui::bad || worst == ui::bad ? ui::bad : ui::warn;

        return worst;
    };
    room.warningTextOf = [this] (int ownerId)
    {
        // every warning line of theirs in the strip, for VoiceOver (P11)
        StringArray said;

        for (auto* mk : markers)
            if (mk->ownerId == ownerId && mk->hearsNothing)
                said.add (mk->hearsWords);

        for (auto* mk : markers)
            if (mk->ownerId == ownerId)
                for (auto& r : mk->rows)
                    if (r.line.isNotEmpty() && ! r.mixMute && (r.dot == ui::bad || r.dot == ui::warn))
                        if (auto* m = engine.find (r.id))   // "Vocals, no input chosen" (beginner-advocate S4: each warning, with its instrument)
                            said.addIfNotAlreadyThere (engine.instrumentName (*m) + ", " + r.line.substring (0, 1).toLowerCase() + r.line.substring (1));

        return said.joinIntoString (". ");
    };
    room.onMove = [this] (int ownerId, Rectangle<int> screenArea) { showStandsAtMenu (ownerId, screenArea); };
    room.canAdd = [this] { return ! engine.studio().isRecording(); };
    room.refusalOf = [this] (int ownerId, const String& place) { return dropRefusal (ownerId, place); };
    picker = std::make_unique<ChannelControls> (hidden, engine, [this] { return engine.find (menuTarget); });
    strip = std::make_unique<Strip> (*this);
    addAndMakeVisible (*strip);
    emptyCard = std::make_unique<EmptyCard> (*this);
    strip->addChildComponent (*emptyCard);

    // the band's room (Design/09-rooms.md): the picker over the room's place, the plate at its top left, a refused scene's notice
    roomPicker = std::make_unique<RoomPicker> (*this);
    addChildComponent (*roomPicker);
    plate = std::make_unique<Drawn>();
    addChildComponent (*plate);
    plate->setMouseCursor (MouseCursor::PointingHandCursor);
    plate->onClick = [this] { if (! recordingNow()) showRoomPicker(); };
    plate->draw = [this] (Graphics& g, Drawn& d)
    {
        // drawn like a name tag (R3): the room's name and its count; after a divider, Change room...
        const auto box = d.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Colour (0xeb222222));
        g.fillRoundedRectangle (box, ui::corner);
        auto r = d.getLocalBounds();
        const auto changeW = GlyphArrangement::getStringWidthInt (ui::small(), words::changeRoomDots) + 18;
        auto change = r.removeFromRight (changeW);
        const auto enabled = ! recordingNow();

        if (d.isMouseOver() && enabled)
        {
            g.setColour (ui::bg5);
            g.fillRect (change.reduced (0, 1).withTrimmedRight (1));
        }

        g.setColour (ui::lineSoft);
        g.drawRoundedRectangle (box, ui::corner, 1.0f);
        g.setColour (Colour (0xff3a3a3a));
        g.fillRect (change.getX(), 1, 1, d.getHeight() - 2);
        g.setColour (enabled ? ui::text1 : ui::textOff);
        g.setFont (ui::small());
        g.drawText (words::changeRoomDots, change, Justification::centred, false);
        r = r.withTrimmedLeft (9).withTrimmedRight (9);
        g.setColour (ui::text1);
        g.setFont (ui::font (11.0f, ui::Weight::bold));
        g.drawText (plateName, r, Justification::centredLeft, false);
        r.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::font (11.0f, ui::Weight::bold), plateName) + 6);
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (plateCount, r, Justification::centredLeft, false);
    };
    refusedNotice = std::make_unique<RefusedNotice> (*this);
    addChildComponent (*refusedNotice);
    clickWatch = std::make_unique<ClickWatch>();
    clickWatch->down = [this] (const MouseEvent& e) { anyClick (e); };
    Desktop::getInstance().addGlobalMouseListener (clickWatch.get());

    // a player's screen, over the room (Design/03-stage.md revision S)
    screen = std::make_unique<PlayerScreen> (engine);
    addChildComponent (*screen);
    thin = std::make_unique<ThinStrip> (engine);
    addChildComponent (*thin);
    screen->colourOf = thin->colourOf = [this] (const Member& m) { return colourOf (m); };
    screen->onBack = [this]
    {
        if (fromStudio && onBackToStudio != nullptr)
            onBackToStudio();   // (the other tab first: nothing slides away on the way there)

        select (0);
    };
    screen->onInstrument = [this] (int id) { chooseInstrument (id); };
    screen->onViewChanged = [this] { if (onSelectionChanged != nullptr) onSelectionChanged (selectedId); };   // (the help line: U2)
    joinSidebar();
    screen->onOpenMix = [this] (int id, bool outputs) { outputs ? hearsLineClicked (id) : mixLinkClicked (id); };
    screen->say = [this] (const String& t) { say (t); };
    screen->warningOf = [this] (int id) { return thin->warningOf != nullptr ? thin->warningOf (id) : String(); };
    screen->onFolded = [this]   // (once a visit, U3)
    {
        auto* m = engine.find (selectedId);
        auto* p = m != nullptr && m->ownerId != 0 ? engine.find (m->ownerId) : m;

        if (m != nullptr && p != nullptr && m->plugin)
        {
            const auto gear = p->name + "'s gear";   // (as the back button and the strip name it)
            say (gear + " is folded at the right so " + m->plugin->name + " fits. Click " + gear + " to open it.");
        }
    };
    screen->onArrived = [this] { resized(); };
    screen->onGone = [this] { fromStudio = false; screen->setBackToStudio (false); room.lookAgain(); };   // (what changed meanwhile is outlined once: T4)
    thin->onPlayer = [this] (int id) { openPlayerScreen (id); };
    thin->onContext = [this] (int id) { showCommandMenu (liveOf (id), thin.get()); };
    thin->warningOf = [this] (int id)
    {
        auto* o = engine.find (id);

        if (o != nullptr)
            for (auto& n : needs::of (engine, *o, take()))
                if (auto* m = engine.find (n.memberId))
                    return n.headphones ? needs::earsWords (engine, *o) : n.late ? words::wentLiveLate : needs::shortWords (engine, *m);

        return String();
    };

    // --- the toolbar
    for (auto* b : { &addButton, &previousButton, &signatureButton, &tapButton })
    {
        addAndMakeVisible (b);
        b->setWantsKeyboardFocus (false);
    }

    addButton.onClick = [this] { showAddSheet(); };

    ui::setStyle (previousButton, "previous");
    previousButton.setConnectedEdges (Button::ConnectedOnRight);
    previousButton.onClick = [this] { engine.stepScene (-1); };

    ui::setHelp (signatureButton, words::signatureName, words::signatureHelp);
    signatureButton.onClick = [this]
    {
        PopupMenu menu;

        for (int beats = 2; beats <= 7; ++beats)
            menu.addItem (beats, String (beats) + "/4", true, engine.transport.beatsPerBar.load() == beats);

        menu.showMenuAsync (PopupMenu::Options().withTargetComponent (signatureButton), [safe = SafePointer<StagePanel> (this)] (int chosen)
        {
            if (safe != nullptr && chosen > 0)
            {
                safe->engine.setBeatsPerBar (chosen);
                safe->refresh();
            }
        });
    };

    ui::setStyle (tapButton, "ghost");
    ui::setHelp (tapButton, words::tapName, words::tapHelp);
    tapButton.onClick = [this] { engine.tapTempo(); refresh(); };

    sceneSelector = std::make_unique<Drawn>();
    addAndMakeVisible (*sceneSelector);
    ui::setHelp (*sceneSelector, words::sceneName, words::sceneHelp);
    sceneSelector->setMouseCursor (MouseCursor::PointingHandCursor);
    sceneSelector->onClick = [this] { showScenes(); };
    sceneSelector->draw = [this] (Graphics& g, Drawn& d)
    {
        const auto area = d.getLocalBounds().toFloat().reduced (0.5f);
        const auto enabled = d.isEnabled();
        g.setColour (! enabled ? ui::bg3 : d.isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);
        auto r = d.getLocalBounds().reduced (8, 0);
        drawDropArrow (g, { (float) r.removeFromRight (8).getCentreX(), area.getCentreY() }, enabled ? ui::text3 : ui::textOff);
        r.removeFromRight (4);

        if (auto* scene = engine.scenes[engine.currentScene])
        {
            g.setColour (ui::text3);
            g.setFont (ui::numbers (11.0f));
            const auto number = String (engine.currentScene + 1);
            g.drawText (number, r.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::numbers (11.0f), number) + 6), Justification::centredLeft, false);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (scene->name, r, Justification::centredLeft, true);
        }
        else
        {
            g.setColour (enabled ? ui::text3 : ui::textOff);
            g.setFont (ui::body());
            g.drawText (engine.scenes.isEmpty() ? words::noScenes : words::setlist, r, Justification::centredLeft, true);
        }
    };

    // Next: one button that names the scene it recalls ("Next: 3 Harbour lights" and an arrow)
    nextButton = std::make_unique<Drawn>();
    addAndMakeVisible (*nextButton);
    nextButton->onClick = [this] { engine.stepScene (1); };
    nextButton->draw = [this] (Graphics& g, Drawn& d)
    {
        const auto area = d.getLocalBounds().toFloat().reduced (0.5f);
        const auto enabled = d.isEnabled();
        g.setColour (! enabled ? ui::bg3 : d.isMouseButtonDown() ? ui::bg5.brighter (0.08f) : d.isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);

        auto r = d.getLocalBounds().reduced (8, 0);
        const auto arrow = r.removeFromRight (8).toFloat();
        const auto c = arrow.getCentre();
        Path p;
        p.addTriangle (c.x - 2.5f, c.y - 4.0f, c.x - 2.5f, c.y + 4.0f, c.x + 3.0f, c.y);
        g.setColour (enabled ? ui::text2 : ui::textOff);
        g.fillPath (p);
        r.removeFromRight (6);

        const auto label = words::next + (nextShort ? String() : String (":"));
        g.setColour (enabled ? ui::text1 : ui::textOff);
        g.setFont (ui::body());
        g.drawText (label, r.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::body(), label) + 6), Justification::centredLeft, false);

        if (auto* scene = engine.scenes[engine.currentScene + 1]; scene != nullptr && engine.currentScene >= 0 && ! nextShort)
        {
            const auto number = String (engine.currentScene + 2);
            g.setColour (ui::text3);
            g.setFont (ui::numbers (11.0f));
            g.drawText (number, r.removeFromLeft (GlyphArrangement::getStringWidthInt (ui::numbers (11.0f), number) + 5), Justification::centredLeft, false);
            g.setColour (ui::text1);
            g.setFont (ui::body());
            g.drawText (scene->name, r, Justification::centredLeft, true);
        }
    };

    clickButton = std::make_unique<Drawn>();
    addAndMakeVisible (*clickButton);
    ui::setHelp (*clickButton, words::clickName, words::clickHelp);
    clickButton->onClick = [this] { engine.setClick (! engine.transport.clickOn.load()); refresh(); };
    clickButton->draw = [this] (Graphics& g, Drawn& d)
    {
        const auto on = engine.transport.clickOn.load();
        const auto area = d.getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (on ? (d.isMouseOver() ? ui::litHover : ui::lit) : d.isMouseOver() ? ui::bg5 : ui::bg4);
        g.fillRoundedRectangle (area, ui::corner);
        g.setColour (ui::lineCtl);
        g.drawRoundedRectangle (area, ui::corner, 1.0f);
        drawMetronome (g, area, on ? ui::textOnLit : ui::text2);
    };

    tempo = std::make_unique<TempoField> (engine);
    addAndMakeVisible (*tempo);

    beatLights = std::make_unique<Drawn>();
    addAndMakeVisible (*beatLights);
    ui::setHelp (*beatLights, words::beatsName, words::beatsHelp);
    beatLights->draw = [this] (Graphics& g, Drawn& d)
    {
        const auto beats = jlimit (1, 7, engine.transport.beatsPerBar.load());
        const auto now = engine.transport.beatInBar.load();
        auto x = 2.0f;

        for (int i = 0; i < beats; ++i)
        {
            const auto dot = Rectangle<float> (x, (float) d.getHeight() * 0.5f - 3.5f, 7.0f, 7.0f);
            g.setColour (i == now ? ui::lit : ui::bg0);
            g.fillEllipse (dot);

            if (i != now)
            {
                g.setColour (ui::lineSoft);
                g.drawEllipse (dot.reduced (0.5f), 1.0f);
            }

            x += 10.0f;
        }
    };

    refresh();
}

StagePanel::~StagePanel()
{
    Desktop::getInstance().removeGlobalMouseListener (clickWatch.get());

    if (auto* pop = dynamic_cast<ScenesPopover*> (scenesPopover.getComponent()))
        pop->stop();   // (a popover still open as the window closes reads this panel no more)

    pinnedScenesBox.reset();
    pinnedScenes.reset();
}

//==============================================================================
void StagePanel::say (const String& text)
{
    saidStays = false;
    saidRoom.clear();
    said = text;
    saidAt = Time::getMillisecondCounterHiRes();

    if (onMessage != nullptr)
        onMessage (text);
}

void StagePanel::select (int memberId)
{
    // a player (their own instrument), one of their instruments, or nobody
    auto* m = engine.find (memberId);
    selectedId = m != nullptr ? m->id : 0;
    room.selectedMemberId = selectedId;
    room.select (m == nullptr ? 0 : m->ownerId != 0 ? m->ownerId : m->id);
    room.repaint();
    fillMarkers();

    if (room.selectedId != 0)
        showInStrip (room.selectedId);

    auto* o = m == nullptr ? nullptr : m->ownerId != 0 ? engine.find (m->ownerId) : m;
    shownOwner = o != nullptr ? o->id : 0;
    shownOwnerName = o != nullptr ? o->name : String();

    const auto opens = selectedId != 0 && ! screen->isOpen();

    if (opens)
        room.lookAway();

    resized();   // (where the screen stands, before it is shown)

    if (selectedId != 0)   screen->show (selectedId, isShowing());
    else                   screen->goAway (isShowing());

    if (opens && isShowing())
        letSecondClickThrough();

    thin->setSelected (shownOwner);
    resized();

    if (onSelectionChanged != nullptr)
        onSelectionChanged (selectedId);
}

void StagePanel::update()
{
    stale = false;

    if (selectedId != 0 && engine.find (selectedId) == nullptr)
    {
        // the instrument shown is gone: what they play now; the player is (removed, or a scene without them): the whole room
        if (engine.find (shownOwner) != nullptr)
        {
            openPlayerScreen (shownOwner);
        }
        else
        {
            const auto name = shownOwnerName;
            select (0);

            if (name.isNotEmpty())
                say (name + " is not in the band now.");
        }
    }

    room.sync();
    fillToolbar();

    if (saidRoom.isNotEmpty() && saidRoom != engine.room().roomId)   // ("The band moved to the Big room" is no longer true: undone, or moved again)
        say ({});

    // a player the engine seated (a place came free, or they changed kind): their tag lit for about 1 s (P5)
    for (auto* m : engine.members)
        if (m->ownerId == 0)
        {
            const auto known = seenStations.find (m->id);

            if (known != seenStations.end() && known->second != m->station && m->station.isNotEmpty() && m->id != movedByHand)
                room.flashTag (m->id);

            seenStations[m->id] = m->station;
        }

    movedByHand = 0;

    if (structure() != shownStructure)
        rebuildMarkers();

    fillMarkers();
    resized();
    fillScreen();
    placeRoomThings();
    repaint();
}


//==============================================================================
// THE BAND'S ROOM (Design/09-rooms.md R2 to R5)
bool StagePanel::recordingNow() const
{
    return engine.studio().isRecording() || engine.studio().isCountingIn() || pretendTake;
}

bool StagePanel::roomPickerShown() const   { return roomPicker != nullptr && roomPicker->isVisible(); }
bool StagePanel::refusedSceneShown() const { return refusedNotice != nullptr && refusedNotice->isShowing(); }

void StagePanel::showRoomPicker()
{
    // R2.1: reached from the live room; a player's screen (or the adding of one) goes first
    if (screenWanted())
    {
        if (screen->adding())
            screen->sidebar->escape();

        select (0);
    }

    changingRoom = true;
    roomPicker->reset();
    placeRoomThings();

    if (roomPicker->isShowing())
        roomPicker->grabKeyboardFocus();
}

void StagePanel::closeRoomPicker()
{
    if (! engine.roomChosen())   // (the first start has no way back)
        return;

    changingRoom = false;
    placeRoomThings();
}

void StagePanel::chooseRoom (const String& roomId)
{
    const auto first = ! engine.roomChosen();
    const auto answer = engine.setRoom (roomId);
    auto* plan = stage::room (roomId);

    if (plan == nullptr || (answer != Engine::RoomMove::ok && ! (answer == Engine::RoomMove::same && first)))
    {
        if (answer == Engine::RoomMove::recording)
            say (words::notWhileRecording);

        roomPicker->fill();
        return;
    }

    roomPicker->movingTo = roomId;
    roomPicker->firstMove = first;
    roomPicker->movingSince = Time::getMillisecondCounterHiRes();
    roomPicker->fill();

    if (first)
    {
        say (words::firstChosen (plan->name));
        saidStays = true;   // (until the next click: the band is plugging in cables at that moment, R2.8)
    }
    else
    {
        say (words::movedTo (plan->name));
        saidRoom = roomId;
    }

    refresh();
    update();
}

void StagePanel::showAddSaved (const String& uid)
{
    showAddSheet();

    if (! screen->adding())
        return;   // (refused: recording)

    screen->sidebar->wantSaved (uid);
}

void StagePanel::moveForRefusedScene()
{
    // R5: the band moved to the smallest room that holds the scene, then the scene recalled. The refusal is copied
    // first: the move forgets it (Engine::roomRefusal)
    const auto refusal = engine.roomRefusal;
    auto* plan = stage::room (refusal.roomId);

    if (plan == nullptr || refusal.scene < 0)
        return;

    if (const auto answer = engine.setRoom (refusal.roomId); answer != Engine::RoomMove::ok)
    {
        if (answer == Engine::RoomMove::recording)
            say (words::notWhileRecording);

        return;
    }

    const auto* scene = engine.scenes[refusal.scene];
    const auto sceneName = scene != nullptr ? scene->name : String();
    engine.recallScene (refusal.scene);
    say (words::movedAndRecalled (plan->name, sceneName));   // (no Cmd Z: the scene's players don't fit the room before, so the move has no undo)
    refresh();
}

void StagePanel::anyClick (const MouseEvent& e)
{
    // a press anywhere: what stays "until the next click" goes, unless the press is on the thing itself
    auto* on = e.eventComponent;

    if (saidStays && said.isNotEmpty())
        say ({});

    if (engine.roomRefusal.scene >= 0 && ! (on != nullptr && (on == refusedNotice.get() || refusedNotice->isParentOf (on))))
    {
        engine.forgetRefusal();
        placeRoomThings();
    }
}

void StagePanel::fillPlate()
{
    auto inPicture = 0;

    for (auto* m : engine.members)
        if (m->ownerId == 0 && ! Engine::notInRoom (*m))
            ++inPicture;

    const auto& r = engine.room();
    plateName = r.name;
    plateCount = words::plateCount (r, engine.playerCount(), inPicture);
    plate->setTitle (plateName + ", " + plateCount + ". " + words::changeRoom);
    const auto shape = plateName + plateCount + String ((int) recordingNow());

    if (shape == plateShape)
        return;   // (asked five times a second: repainted only when its words change)

    plateShape = shape;
    ui::setHelp (*plate, recordingNow() ? words::changeRoom + "." : plateName + ".", recordingNow() ? words::notWhileRecording : words::plateHelp (r, engine.playerCount()));
    plate->repaint();
}

void StagePanel::placeRoomThings()
{
    if (roomPicker == nullptr || room.getWidth() <= 0)
        return;

    // the picker: a new band's first start, Change room, or a choice whose picture is on its way; never over a player's screen
    const auto pickerWanted = (! engine.roomChosen() || changingRoom || roomPicker->movingTo.isNotEmpty()) && ! screenWanted();
    roomPicker->setBounds (room.getBounds());

    if (pickerWanted)
        roomPicker->fill();   // (six seatings asked of the engine: only while the picker is wanted, not five times a second all rehearsal)

    if (pickerWanted != roomPicker->isVisible())
    {
        roomPicker->setVisible (pickerWanted);
        emptyCard->repaint();   // ("or click a place in the room" only while the room's places are there to click)

        if (pickerWanted)
        {
            roomPicker->toFront (false);

            if (roomPicker->isShowing() && (getCurrentlyFocusedComponent() == nullptr || isParentOf (getCurrentlyFocusedComponent()) || getCurrentlyFocusedComponent() == this))
                roomPicker->grabKeyboardFocus();
        }
    }

    // the plate: in the live room only, not over a player's screen or the picker, not while a player is dragged (R3)
    const auto plateWanted = engine.roomChosen() && ! pickerWanted && ! screenWanted() && ! room.dragging();
    fillPlate();
    const auto plateW = GlyphArrangement::getStringWidthInt (ui::font (11.0f, ui::Weight::bold), plateName) + 6
                      + GlyphArrangement::getStringWidthInt (ui::small(), plateCount) + 18
                      + GlyphArrangement::getStringWidthInt (ui::small(), words::changeRoomDots) + 18;
    plate->setBounds (room.getX() + 12, room.getY() + 10, plateW, 24);

    if (plateWanted && ! plate->isVisible())
        plate->toFront (false);

    plate->setVisible (plateWanted);

    // a refused scene: centred in the room's width at its top, or in the space right of the plate if it would reach it (R3, R5)
    const auto noticeWanted = engine.roomRefusal.scene >= 0 && stage::room (engine.roomRefusal.roomId) != nullptr && ! pickerWanted && ! screenWanted();

    if (noticeWanted)
    {
        refusedNotice->fill();
        auto space = room.getBounds().reduced (12, 0);
        auto w = jmin (refusedNotice->idealWidth(), space.getWidth());
        auto box = Rectangle<int> (0, room.getY() + 10, w, 32).withCentre ({ space.getCentreX(), room.getY() + 26 });

        if (plate->isVisible() && box.getX() < plate->getRight() + 10)
        {
            space = space.withLeft (plate->getRight() + 10);
            w = jmin (refusedNotice->idealWidth(), space.getWidth());
            const auto twoLines = w < refusedNotice->idealWidth();
            box = Rectangle<int> (0, 0, w, twoLines ? 46 : 32).withCentre ({ space.getCentreX(), room.getY() + 10 + (twoLines ? 23 : 16) });
        }

        refusedNotice->setBounds (box);

        if (! refusedNotice->isVisible())
            refusedNotice->toFront (false);
    }

    refusedNotice->setVisible (noticeWanted);
}

//==============================================================================
// A PLAYER'S SCREEN (Design/03-stage.md revision S)
bool StagePanel::screenWanted() const     { return selectedId != 0 || screen->adding(); }

void StagePanel::letSecondClickThrough()
{
    // (what slides in would otherwise take the second click of a double-click; until that time has passed the mouse goes to
    // the room and the strip under it, where the first click was)
    const auto turn = ++secondClicks;
    screen->setInterceptsMouseClicks (false, false);
    thin->setInterceptsMouseClicks (false, false);
    Timer::callAfterDelay (MouseEvent::getDoubleClickTimeout() + 30, [safe = SafePointer<StagePanel> (this), turn]
    {
        if (safe != nullptr && safe->secondClicks == turn)
        {
            safe->screen->setInterceptsMouseClicks (true, true);
            safe->thin->setInterceptsMouseClicks (true, true);
        }
    });
}

void StagePanel::joinSidebar()
{
    auto& s = *screen->sidebar;
    auto& r = *screen->gearRoom;
    r.onInstrument = s.onSelect = [this] (int id) { chooseInstrument (id); };
    r.onOpenPlugin = s.onOpenPlugin = [this] (int id) { if (selectedId == id) screen->showSound (true); };
    r.onChoosePlugin = [this] (int) { screen->showPluginList(); };
    s.pluginShown = [this] { return screen->soundShows(); };
    s.onClosePlugin = [this] { screen->stepBack(); };
    s.onDrumNotes = [this] (int id) { if (onDrumNotes != nullptr) onDrumNotes (id); };
    s.onHatPedal = [this] { if (onHatPedal != nullptr) onHatPedal(); };
    s.onMidiMonitor = [this] (Component& from) { if (onMidiMonitor != nullptr) onMidiMonitor (&from); };
    s.onState = [this] (int id, bool live) { setState (id, live); };
    s.onInputMenu = [this] (int id, Rectangle<int> at) { showInputMenu (id, at); };
    s.onAmpMenu = [this] (int id, Rectangle<int> at) { showAmpMenu (id, at, true); };
    s.onPresetMenu = [this] (int, Rectangle<int> at) { screen->showPresetMenu (at); };
    s.onEditedBack = [this] (int) { screen->putEditedBack(); };
    s.onPresetStep = [this] (int, int step) { screen->stepPreset (step); };
    s.onSaveNewPreset = [this] (int) { screen->saveNewPreset(); };
    s.onStandsAtMenu = [this] (int id, Rectangle<int> at) { showStandsAtMenu (id, at); };
    s.onAddInstrumentMenu = [this] (int id, Component& from) { showAttachMenu (id, &from); };
    s.onAskToRemove = [this] (int id) { screen->sidebar->settingUp() && engine.find (id) != nullptr && engine.find (id)->ownerId == 0 ? removeNow (id) : askToRemove (id, nullptr); };
    s.onAdded = [this] (int id)
    {
        refresh();
        update();
        select (id);
    };
    s.onFinished = [this] { select (0); };
    s.onOpenPlayer = [this] (int id) { openPlayerScreen (id); };
    s.onCancelled = [this]
    {
        screen->goAway (isShowing());
        resized();
    };
    s.onAsk = [this] (const String& title, const String& text, const String& button, std::function<void()> yes) { confirm (*this, title, text, button, std::move (yes), {}); };
    s.say = [this] (const String& t)
    {
        say (t);

        if (t.startsWith ("The band moved to the "))   // (the full room's move: the line goes if the band is moved back, R4)
            saidRoom = engine.room().roomId;

        refresh();
    };
    s.colourOf = [this] (const Member& m) { return colourOf (m); };
    s.standsAtText = [this] (const Member& p) { return standsAtText (p); };
    s.standsAtNote = [this] (const Member& p) { return notInRoomNote (p); };
    s.notShownNote = [this] (const Member& m)
    {
        // stored (R7): where it is put away, or why not; else what the place cannot show, as before
        if (m.standby && room.photoreal())
            for (auto& st : room.stored())
                if (st.instrument == String (m.id))
                    if (const auto line = words::storedLine (st, m.type); line.isNotEmpty())
                        return line;

        const auto why = notShownReason (m);
        return why.isEmpty() ? String() : words::notShown (why, m.standby);
    };
    s.ampText = [] (const Member& m) { return (m.type == InstrumentType::guitar || m.type == InstrumentType::bass) && m.followsToneKing() ? ampNames (m)[jlimit (0, 3, m.toneKingColour)] : String(); };
    s.presetOf = [this] (const Member& m) { return screen->presetOf (m); };
}

int StagePanel::openPlayer() const   { return selectedId != 0 ? shownOwner : 0; }

Array<int> StagePanel::playersInOrder() const
{
    Array<int> ids;

    for (auto* mk : stripOrder())
        ids.add (mk->ownerId);

    return ids;
}

needs::Take StagePanel::take() const   { return needs::Take::now (engine, pretendTake); }

int StagePanel::liveOf (int ownerId) const
{
    // what they are playing; a player with only a microphone live: the microphone; nothing live: their own instrument
    Member* found = nullptr;

    for (auto* m : engine.members)
        if ((m->id == ownerId || m->ownerId == ownerId) && ! m->standby
            && (found == nullptr || (found->type == InstrumentType::vocals && m->type != InstrumentType::vocals)))
            found = m;

    return found != nullptr ? found->id : ownerId;
}

void StagePanel::fillScreen()
{
    Array<int> ids;
    auto outside = -1;

    for (auto* mk : stripOrder())
    {
        if (outside < 0 && mk->outside)
            outside = ids.size();

        ids.add (mk->ownerId);
    }

    screen->pretendTake = pretendTake;
    thin->setPlayers (ids, outside);
    screen->refresh();
}

String StagePanel::idleHelp() const
{
    if (screen->adding())
        return "Choose what they play, on the right.";

    if (engine.members.isEmpty())
        return {};

    if (auto* m = engine.find (selectedId))
        return m->processor() != nullptr && isSuperior (*m) && screen->soundShows() ? words::recordsHere   // (Superior Drummer keeps Escape: its own line)
             : words::backHelp (screen->backText(), screen->soundShows(), fromStudio);

    return roomShowsPlaces() ? words::openHelp : words::openHelpPlain;
}

bool StagePanel::pluginMayShow() const   { return isVisible() && screen->isVisible(); }

void StagePanel::callOut (std::unique_ptr<Component> content, Component& from, Component& window, bool ownWindow)
{
    // a small panel pointing at its button: inside the window, or in a window of its own while a plugin, which is above
    // everything we draw, may be under it (S5)
    if (ownWindow)   CallOutBox::launchAsynchronously (std::move (content), from.getScreenBounds(), nullptr);
    else             CallOutBox::launchAsynchronously (std::move (content), window.getLocalArea (&from, from.getLocalBounds()), &window);
}

void StagePanel::openGear (int memberId, needs::Fix fix)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    if (fix != needs::Fix::headphones && engine.studio().isRecording())
        return say (words::notWhileRecording);

    select (memberId);
    screen->showSound (false);
    MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), memberId, fix]
    {
        if (safe == nullptr || safe->selectedId != memberId)
            return;

        safe->update();
        safe->screen->sidebar->openMenu (fix);
    });
}

void StagePanel::goToFix (const needs::Need& n)
{
    if (n.fix == needs::Fix::headphones)
        return openGear (liveOf (n.playerId), n.fix);

    auto* m = engine.find (n.memberId);

    if (m == nullptr)
        return;

    if (n.fix == needs::Fix::input || n.fix == needs::Fix::plugin)
        return openGear (n.memberId, n.fix);

    select (n.memberId);

    if (engine.studio().isRecording())
        return;

    if (n.fix == needs::Fix::loadAgain)
        engine.loadPluginAgain (*m);

    refresh();
}

void StagePanel::tick()
{
    if (said.isNotEmpty() && ! saidStays && Time::getMillisecondCounterHiRes() - saidAt > 8000.0)
        say ({});

    if (stale)
        update();

    // the room chosen: "Moving..." until its first picture is on screen (R2.8; at most 3 s, e.g. a Stage not shown)
    if (roomPicker->movingTo.isNotEmpty() && (room.pictureShown() || Time::getMillisecondCounterHiRes() - roomPicker->movingSince > 3000.0))
    {
        roomPicker->movingTo.clear();
        roomPicker->firstMove = false;
        changingRoom = false;
        placeRoomThings();
    }

    if (presetTicks % 6 == 0)   // (a phone may add a player while the picker is open, or a take start: R10)
        placeRoomThings();

    for (auto* marker : markers)
        for (auto& r : marker->rows)
            r.strip->tick();

    if (screenWanted())
    {
        screen->tick();
        thin->tick();

        if (presetTicks % 10 == 0)
            thin->refresh();
    }

    if (const auto now = engine.studio().isRecording(); now != shownRecording)   // (the live lights are disabled while recording)
    {
        shownRecording = now;
        fillMarkers();
    }

    if (engine.studio().isRecording() && ++recordingTicks % 4 == 0)   // (the R lights blink through the count-in)
        fillMarkers();

    ++presetTicks;

    if (const auto beat = engine.transport.beatInBar.load(); beat != shownBeat)
    {
        shownBeat = beat;
        beatLights->repaint();
    }
}

Colour StagePanel::colourOf (const Member& m) const
{
    const auto& schemes = studio::colourSchemes();
    const auto& scheme = schemes[(size_t) jlimit (0, (int) schemes.size() - 1, engine.studioColourScheme)];
    return Colour (scheme.colours[jlimit (0, 7, (int) m.type)]);
}

//==============================================================================
String StagePanel::structure() const
{
    String text;
    text << "|";

    for (auto* owner : engine.members)
        if (owner->ownerId == 0)
        {
            text << owner->id << ":";

            for (auto* m : engine.members)
                if (m == owner || m->ownerId == owner->id)
                    text << m->id << ",";

            text << ";";
        }

    return text;
}

void StagePanel::added (int memberId)
{
    // after any add (a test copy's "add"): the new one selected, their screen open
    refresh();
    update();
    select (memberId);
}

void StagePanel::showAddSheet (const String& place)
{
    // the adding of a player, in the equipment room (T7); from a free place in the room, that place wished for
    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    selectedId = 0;
    shownOwner = 0;
    room.selectedMemberId = 0;
    room.select (0);
    room.lookAway();
    screen->startAdding (place, isShowing());
    thin->setSelected (0);
    fillMarkers();
    resized();

    if (onSelectionChanged != nullptr)
        onSelectionChanged (0);
}

void StagePanel::showAddSheet()
{
    showAddSheet (String());
}

StringArray StagePanel::ampNames (const Member& m)
{
    // Amps come from the plugin: Nolly's and Darkglass's follow it, Tone King's colour is chosen here
    return m.followsNolly() || m.followsDarkglass() ? StringArray { words::matchesPlugin, "No amp" }
         : m.followsToneKing() ? StringArray { "Turquoise combo", "Red combo", "Brown combo", "Cream combo", "No amp" } : StringArray { "No amp" };
}

int StagePanel::ampChoice (const Member& m)
{
    if (m.followsToneKing())
        return m.amp == noAmp ? 4 : jlimit (0, 3, m.toneKingColour);

    return m.followsPlugin() && m.amp != noAmp ? 0 : ampNames (m).size() - 1;
}

void StagePanel::showAmpMenu (int memberId, Rectangle<int> screenArea, bool coloursOnly)
{
    auto* m = engine.find (memberId);

    if (m == nullptr || (coloursOnly && ! m->followsToneKing()))
        return;

    PopupMenu menu;
    const auto names = ampNames (*m);

    for (int i = 0; i < (coloursOnly ? 4 : names.size()); ++i)   // (Gear's Amp colour: the colours, ticked whether or not the amp is hidden)
        menu.addItem (i + 1, names[i], true, i == (coloursOnly ? jlimit (0, 3, m->toneKingColour) : ampChoice (*m)));

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea), [safe = SafePointer<StagePanel> (this), memberId] (int chosen)
    {
        if (safe != nullptr && chosen > 0)
            safe->setAmp (memberId, chosen - 1);
    });
}

void StagePanel::setAmp (int memberId, int choice)
{
    if (auto* m = engine.find (memberId))
    {
        // No amp, or an amp again, through the engine (its take rule and its undo step: docs/amp-looks-plan.md section 4).
        // setAmpShown answers false when nothing changed (the amp already shown): a colour is written all the same
        if (m->followsToneKing())   // its menu is the four colours, then "No amp"
        {
            if (choice < 4 && engine.pluginChangesAllowed() && m->toneKingColour != choice)
            {
                m->toneKingColour = choice;   // (Phase 1 keeps the colour's own code: plan section 8)
                engine.touch();
            }

            engine.setAmpShown (*m, choice < 4);
        }
        else
        {
            engine.setAmpShown (*m, choice == 0);
        }

        refresh();
    }
}

/** An instrument chosen in Gear (its row, or itself in the equipment room) is the live one: one rule, Engine::chooseLive,
    the same as the phones'. Refused during a take: the words, and the one shown stays. A microphone is only shown. */
void StagePanel::chooseInstrument (int memberId)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    auto* owner = m->ownerId != 0 ? engine.find (m->ownerId) : m;
    auto* was = owner != nullptr ? engine.activeInstrument (*owner) : nullptr;

    if (const auto why = engine.chooseLive (*m); why.isNotEmpty())
        return say (why);

    select (memberId);
    refresh();

    // a switch is said in the sidebar, with the way back (the beginner-advocate's U2, 2026-12-11)
    if (auto* now = owner != nullptr ? engine.activeInstrument (*owner) : nullptr; was != nullptr && now == m && now != was)
        screen->sidebar->saySwitched (now->id, was->id);
}

void StagePanel::setState (int memberId, bool makeLive)
{
    auto* m = engine.find (memberId);
    auto* owner = m != nullptr ? (m->ownerId != 0 ? engine.find (m->ownerId) : m) : nullptr;

    if (owner == nullptr || m->type == InstrumentType::vocals)
        return;

    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    if (makeLive)            engine.setActive (*owner, memberId);   // (as the marker's light: the player's others go to standby)
    else if (! m->standby)   engine.setActive (*owner, -1);     // (a player has one live instrument: this one goes to standby, none is live)

    refresh();
}

void StagePanel::openFromStudio (int memberId)
{
    activate (memberId);
    fromStudio = selectedId != 0;
    screen->setBackToStudio (fromStudio);
}

void StagePanel::activate (int memberId)
{
    // a double-click on an instrument: straight to its plugin; one without: their gear, the list of plugins open (T1)
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    if (! m->plugin)
        return openGear (memberId, needs::Fix::plugin);

    select (memberId);
    screen->showSound (true);
}

void StagePanel::showCommandMenu (int memberId, Component* target)
{
    // right-click on gear or a marker: commands only (Design/02-direction.md section 2). The settings are in their gear.
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    auto* o = m->ownerId != 0 ? engine.find (m->ownerId) : m;

    // (a right-click opens nobody: Q4)
    enum { openWindow = 1, pads, pedal, savePlayer, removeItem };
    PopupMenu menu;
    menu.addSectionHeader (o != nullptr ? o->name + words::dot.trimEnd() + " " + engine.instrumentName (*m) : engine.instrumentName (*m));
    menu.addItem (openWindow, "Open plugin", m->plugin.has_value());

    if (m->type == InstrumentType::drums && isSuperior (*m))
    {
        menu.addItem (pads, words::drumPads);
        menu.addItem (pedal, words::hatPedal);
    }

    menu.addSeparator();

    if (o != nullptr)
        menu.addItem (savePlayer, engine.isSaved (*o) ? words::saveAgain : words::savePlayer);

    // (a player's first instrument cannot go without them: said here, and asked at once)
    menu.addItem (removeItem, m->ownerId == 0 ? "Remove " + m->name + "..." : words::remove, ! engine.studio().isRecording());
    lastMenu.clear();

    for (PopupMenu::MenuItemIterator it (menu); it.next();)
        if (const auto& item = it.getItem(); item.itemID != 0 && ! item.isSectionHeader)
            lastMenu.add (item.text);

    if (target == nullptr)   // (a test copy: the menu is only read)
        return;

    const auto ownerId = o != nullptr ? o->id : 0;
    // (from the photoreal room there is no component per item: the menu opens at the pointer)
    const auto options = target == &room ? PopupMenu::Options().withTargetScreenArea (Rectangle<int> (1, 1).withPosition (Desktop::getMousePosition()))
                                         : PopupMenu::Options().withTargetComponent (target);
    menu.showMenuAsync (options, [safe = SafePointer<StagePanel> (this), memberId, ownerId] (int chosen)
    {
        if (safe == nullptr)
            return;

        auto* c = safe->engine.find (memberId);

        if (c == nullptr)
            return;

        if (chosen == openWindow)                                safe->activate (memberId);   // (plugins open here, never by themselves in a window: T)
        else if (chosen == pads && safe->onDrumNotes != nullptr) safe->onDrumNotes (memberId);
        else if (chosen == pedal && safe->onHatPedal != nullptr) safe->onHatPedal();
        else if (chosen == savePlayer && ownerId != 0)
        {
            safe->engine.saveMember (ownerId);

            if (auto* owner = safe->engine.find (ownerId))
                safe->say (words::saved (owner->name));
        }
        else if (chosen == removeItem)                           safe->askToRemove (memberId, c->ownerId == 0 ? nullptr : safe.getComponent());
    });
}

void StagePanel::hearsLineClicked (int ownerId)
{
    // "No headphones chosen" on a marker: the Mixes tab on that player's mix, with its Hears through menu open
    // (the one home of where they hear). Later, not inside the click: the Stage is hidden by it.
    MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), ownerId]
    {
        if (safe != nullptr && safe->onOpenMix != nullptr)
            if (auto* owner = safe->engine.find (ownerId); owner != nullptr && owner->mixIndex >= 0)
                safe->onOpenMix (ownerId, true);
    });
}

void StagePanel::mixLinkClicked (int ownerId)
{
    // the headphones link on a marker: the Mixes tab on that player's mix. Nothing else changes: no level, no
    // mode, no selection (Perform and Edit alike). (Later, not inside the click: the Stage is hidden by it.)
    MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), ownerId]
    {
        if (safe != nullptr && safe->onOpenMix != nullptr)
            if (auto* owner = safe->engine.find (ownerId); owner != nullptr && owner->mixIndex >= 0)
                safe->onOpenMix (ownerId, false);
    });
}

void StagePanel::askToRemove (int memberId, Component* near)
{
    // Remove...: this instrument, or the whole player; each asks first
    auto* m = engine.find (memberId);

    if (m == nullptr || engine.studio().isRecording())
        return say (m == nullptr ? String() : words::notWhileRecording);

    auto* o = m->ownerId != 0 ? engine.find (m->ownerId) : m;

    if (o == nullptr)
        return;

    const auto removeIt = [this] (int id, const String& what, const String& text)
    {
        screen->cover ("question");   // (the plugin's picture stands in until the answer: S5)
        confirm (*this, words::removeTitle (what), text, words::removeButton, [safe = SafePointer<StagePanel> (this), id]
        {
            if (safe != nullptr)
                safe->removeNow (id);
        },
        [safe = SafePointer<StagePanel> (this)]
        {
            if (safe != nullptr)
                safe->screen->uncover ("question");
        });
    };

    const auto instrument = engine.instrumentName (*m);
    const auto player = o->name;
    const auto instrumentId = m->id, playerId = o->id;

    if (near == nullptr)   // (the Delete key: the selected one, no menu)
        return m->ownerId != 0 ? removeIt (instrumentId, instrument, words::cantUndo) : removeIt (playerId, player, words::removePlayerText);

    PopupMenu menu;

    if (m->ownerId != 0)
        menu.addItem (1, words::removeInstrument (instrument) + "...");

    menu.addItem (2, words::removePlayer (player) + "...");
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (near), [removeIt, instrument, player, instrumentId, playerId] (int chosen)
    {
        if (chosen == 1)        removeIt (instrumentId, instrument, words::cantUndo);
        else if (chosen == 2)   removeIt (playerId, player, words::removePlayerText);
    });
}

void StagePanel::removeNow (int memberId)
{
    if (engine.find (memberId) == nullptr || engine.studio().isRecording())
        return;

    // (update() says what is shown next: what the player plays now, or the whole room with the player gone)
    engine.removeMember (memberId);
    shownOwnerName = {};
    update();
}

void StagePanel::step (bool players, int direction)
{
    // Left / Right: the previous or next player; Up / Down: the previous or next instrument of that player
    Array<int> ids;
    auto* m = engine.find (selectedId);
    const auto ownerId = m == nullptr ? 0 : m->ownerId != 0 ? m->ownerId : m->id;

    if (players)   // in strip order: where they stand across the room, those not in the room last (P11)
        for (auto* mk : stripOrder())
            ids.add (mk->ownerId);
    else
        for (auto* c : engine.members)
            if (c->id == ownerId || c->ownerId == ownerId)
                ids.add (c->id);

    if (ids.isEmpty())
        return;

    const auto at = ids.indexOf (players ? ownerId : selectedId);

    if (players)
        return openPlayerScreen (ids[at < 0 ? 0 : jlimit (0, ids.size() - 1, at + direction)]);

    select (ids[at < 0 ? (direction > 0 ? 0 : ids.size() - 1) : jlimit (0, ids.size() - 1, at + direction)]);
}

std::unique_ptr<ChannelStrip> StagePanel::makeRow (int id)
{
    // one compact strip for an instrument: the marker's rows are these
    auto made = std::make_unique<ChannelStrip>();
    auto& strip = *made;
    strip.size = ChannelStrip::Size::row;
    strip.hasFader = false;   // (status only: a level is the Mixes tab's)

    strip.readLevel = [this, id] { auto* c = engine.find (id); return c != nullptr ? c->level : 0.0f; };
    strip.onSelect = [this, id, self = made.get()] (bool doubleClick)
    {
        chooseInstrument (id);   // (a row of a player's card: what Gear shows is the live one, Engine::chooseLive)

        if (doubleClick)
            activate (id);
    };
    strip.onLetter = [this, id] (int letter, const ModifierKeys& mods)
    {
        auto* c = engine.find (id);

        if (c == nullptr || letter != (int) (engine.studio().isRecordingMember (c->uid) ? 1 : 0))
            return;   // (R is a light, not a button)

        const auto mute = ! c->muted;

        if (mods.isAltDown())   // every channel
        {
            for (auto* other : engine.members)
                if (! other->standby)
                    engine.setMuted (*other, mute);
        }
        else
        {
            engine.setMuted (*c, mute);
        }

        refresh();
    };
    strip.onLive = [this, id]
    {
        auto* c = engine.find (id);
        auto* owner = c != nullptr ? (c->ownerId != 0 ? engine.find (c->ownerId) : c) : nullptr;

        if (owner == nullptr || c->type == InstrumentType::vocals)
            return;

        if (engine.studio().isRecording())   // (which instrument is live is fixed while a take is recorded, as in Player settings' State)
            return say (words::notWhileRecording);

        // (one way: a click makes an instrument live, never puts one on standby; that is Player settings' State)
        if (c->standby)   engine.setActive (*owner, id);
        else              say (words::alreadyLive);

        refresh();
    };
    strip.onClearAllClips = [this]
    {
        for (auto* mk : markers)
            for (auto& r : mk->rows)
                r.strip->clearClip();
    };

    return made;
}

void StagePanel::rebuildMarkers()
{
    shownStructure = structure();
    markers.clear();

    for (auto* owner : engine.members)
    {
        if (owner->ownerId != 0)
            continue;

        auto* marker = markers.add (new Marker (*this, owner->id));
        strip->addAndMakeVisible (marker);

        for (auto* m : engine.members)
        {
            if (m != owner && m->ownerId != owner->id)
                continue;

            Marker::Row row;
            row.id = m->id;
            row.strip = makeRow (m->id);
            auto& strip = *row.strip;
            marker->addAndMakeVisible (strip);
            marker->rows.push_back (std::move (row));
        }
    }
}

void StagePanel::fillRow (ChannelStrip& strip, Member& m)
{
    auto* owner = m.ownerId != 0 ? engine.find (m.ownerId) : &m;
    const auto instrument = engine.instrumentName (m);
    const auto player = owner != nullptr ? owner->name : String();
    auto& studio = engine.studio();
    const auto recorded = (studio.isRecording() || pretendTake) && inTake (m);
    const auto blinkOff = studio.isCountingIn() && (Time::getMillisecondCounter() / 250) % 2 == 1;

    strip.name = instrument;
    strip.selected = m.id == selectedId;
    strip.standby = m.standby;
    strip.quiet = m.muted;
    strip.wash = recorded ? ui::rec.withAlpha (0.16f) : Colour();
    // (a microphone is always live: its light is on, solid, as the glossary says; beginner-advocate S5, 2026-12-09)
    strip.live = m.type != InstrumentType::vocals && m.standby ? ChannelStrip::Live::hollow : ChannelStrip::Live::on;
    strip.liveEnabled = ! studio.isRecording();
    strip.liveHelpName = m.type != InstrumentType::vocals && m.standby && ! studio.isRecording() ? words::standbyName : words::liveName;
    strip.liveHelp = m.type == InstrumentType::vocals ? words::micLiveHelp
                   : studio.isRecording() ? words::liveRecordingHelp : m.standby ? words::standbyHelp : words::liveOnHelp;
    strip.plateHelp = words::instrumentHelp (player, instrument, needs::isDirect (m) ? String ("Direct") : m.plugin ? m.plugin->name : String());
    strip.meterHelp = words::meterHelp (player);

    Array<ChannelStrip::Letter> letters;

    if (recorded)
    {
        ChannelStrip::Letter r;
        r.letter = "R";
        r.lit = ui::rec;
        r.dim = ui::recDim;
        r.state = blinkOff ? ChannelStrip::Letter::implied : ChannelStrip::Letter::on;
        r.enabled = false;
        r.helpName = words::recName;
        r.help = words::recHelp (studio.recordingTakeName());
        letters.add (r);
    }

    ChannelStrip::Letter mute;
    mute.letter = "M";
    mute.lit = ui::mute;
    mute.dim = ui::muteDim;
    mute.state = m.muted ? ChannelStrip::Letter::on : ChannelStrip::Letter::off;
    mute.enabled = ! m.standby;
    mute.helpName = words::muteName;
    mute.help = words::muteHelp;
    letters.add (mute);

    const auto shapeChanged = letters.size() != strip.letters.size();
    strip.letters = letters;

    if (shapeChanged)   strip.contentChanged();
    else                strip.repaint();
}

void StagePanel::fillMarkers()
{
    auto heightsChanged = false;

    for (auto* marker : markers)
    {
        auto* owner = engine.find (marker->ownerId);

        if (owner == nullptr)
            continue;

        marker->name = owner->name;
        marker->identity = colourOf (*owner);
        const auto outside = Engine::notInRoom (*owner);
        heightsChanged = heightsChanged || marker->outside != outside;
        marker->outside = outside;
        marker->outsideHelp = outside ? words::notInRoomStripHelp (engine.stationKind (*owner) == stage::Kind::drum, owner->name, engine.room().roomId == "small-a") : String();
        const auto ears = needs::ears (engine, *owner);
        const auto hearsNothing = ears != needs::Ears::fine;
        marker->hearsHelp = ears == needs::Ears::noOutputs ? words::noOutputsHelp (owner->name, needs::earsReason (engine, *owner)) : words::hearsNothingHelp (owner->name);

        if (const auto said = needs::earsWords (engine, *owner); said != marker->hearsWords)
        {
            marker->hearsWords = said;
            marker->repaint();
        }

        heightsChanged = heightsChanged || marker->hearsNothing != hearsNothing;
        marker->hearsNothing = hearsNothing;
        const auto hasMix = owner->mixIndex >= 0;

        auto* plays = engine.find (liveOf (owner->id));
        const auto hasSound = plays != nullptr && plays->plugin.has_value();

        if (marker->hasMix != hasMix || marker->hasSound != hasSound)
        {
            heightsChanged = heightsChanged || marker->hasMix != hasMix;
            marker->hasMix = hasMix;
            marker->hasSound = hasSound;
            marker->layout();
            marker->repaint();
        }

        if (hasSound)
            ui::setHelp (marker->soundLink, "Sound.", owner->name + "'s " + (plays->type == InstrumentType::guitar || plays->type == InstrumentType::bass ? "amp and effects" : "plugin") + ": " + plays->plugin->name + "." + words::dot + "Click: open it");

        ui::setHelp (marker->gearLink, "Gear.", owner->name + "'s instruments, plugin, input and headphones." + words::dot + "Click: open them");

        ui::setHelp (marker->mixLink, words::mixLinkName (owner->name), words::mixLinkHelp (owner->name, hearsNothing));

        for (auto& r : marker->rows)
        {
            auto* m = engine.find (r.id);

            if (m == nullptr)
                continue;

            fillRow (*r.strip, *m);
            Colour dot;
            auto line = soundLine (*m, dot);   // (a line only for a problem: nothing when all is well)
            const auto why = needs::whatIsWrong (engine, *m);
            r.lineHelp = why == needs::Why::loading ? words::loadingHelp
                       : why == needs::Why::failed || why == needs::Why::missing ? words::failedHelp (m->loadError.isNotEmpty() ? m->loadError : line)
                       : why == needs::Why::plugin ? words::noSoundHelp
                       : why == needs::Why::deviceAway ? words::deviceAwayHelp
                       : why == needs::Why::midiDevice ? words::noMidiHelp (m->type) : words::noInputHelp;

            if (m->standby && dot == ui::warn)   // (a missing input on an instrument not in use: noted, not a warning)
                dot = ui::text3;

            if (leftOutOfTake (*m))              // while a take is recorded: the live ones left out say so
            {
                line = words::notRecordedLine (dot == ui::warn ? line : words::wentLiveLate);
                dot = ui::warn;
                r.lineHelp = words::notRecordedHelp;
            }

            auto shown = line.isNotEmpty() && (! m->standby || ! dot.isTransparent() || m->loading);

            // their own instrument muted in their own mix: said here when nothing more urgent has the line (one line a row)
            r.mixMute = ! shown && owner->mixIndex >= 0 && engine.sendMuted (*owner, m->id);

            if (r.mixMute)
            {
                line = words::mutedInYourMix;
                r.lineHelp = words::mutedInYourMixHelp (owner->name);
                dot = {};
                shown = true;
            }

            heightsChanged = heightsChanged || r.line.isNotEmpty() != shown;
            r.line = shown ? line : String();
            r.dot = dot;
            r.quiet = m->muted;
            r.selected = m->id == selectedId;
            r.wash = r.strip->wash;
        }

        marker->repaint();
    }

    if (heightsChanged)
        resized();   // (the strip may grow: a warning is never hidden)
    else if (strip != nullptr && ! markers.isEmpty() && markers.getFirst()->getParentComponent() == strip.get())
        placeMarkers();
}

bool StagePanel::recordingTake() const
{
    return pretendTake || engine.studio().isRecordingBand();
}

bool StagePanel::inTake (const Member& m) const
{
    return pretendTake ? engine.studio().wouldRecordInBandTake (m.uid) : engine.studio().isRecordingMember (m.uid);
}

bool StagePanel::leftOutOfTake (const Member& m) const
{
    return recordingTake() && ! m.standby && ! inTake (m);
}

String StagePanel::soundLine (const Member& m, Colour& dot) const
{
    const auto why = needs::whatIsWrong (engine, m);
    dot = needs::isProblem (why) ? ui::warn : Colour();   // (a failed plugin too: red is for recording and clipping, S3.1)
    return needs::shortWords (engine, m);   // (what it plays through is in its player's screen, not on the marker)
}

std::vector<StagePanel::Marker*> StagePanel::stripOrder() const
{
    // in the room: by where the tag stands across the picture (the same x: the nearer place first); then those who are
    // not in the room, in the order they were added
    std::vector<Marker*> in, out;

    for (auto* mk : markers)
    {
        auto* o = engine.find (mk->ownerId);
        (o != nullptr && Engine::notInRoom (*o) ? out : in).push_back (mk);
    }

    std::stable_sort (in.begin(), in.end(), [this] (Marker* a, Marker* b)
    {
        const auto pa = room.standPoint (a->ownerId), pb = room.standPoint (b->ownerId);
        return std::abs (pa.x - pb.x) > 0.5f ? pa.x < pb.x : pa.y > pb.y;
    });

    in.insert (in.end(), out.begin(), out.end());
    return in;
}

void StagePanel::placeMarkers()
{
    /*  THE BAND STRIP (Design/03-stage.md P3). One row, 8 px in from the strip's ends: with n entries and the row
        L px wide each is w = (L - 8 (n - 1)) / n, kept within 168 to 240. When n at 168 do not fit, they stay 168
        and the strip scrolls sideways; a button over each edge hiding entries says how many.
    */
    if (strip == nullptr)
        return;

    constexpr int gap = 8, smallest = 168, widest = 240, pad = 8;
    const auto order = stripOrder();
    const auto n = (int) order.size();
    const auto length = strip->getWidth() - pad * 2;
    const auto w = n == 0 ? 0 : jlimit (smallest, widest, (length - gap * (n - 1)) / n);
    stripEntry = w;
    stripContent = n == 0 ? 0 : n * w + gap * (n - 1);
    stripScroll = jlimit (0, jmax (0, stripContent - length), stripScroll);
    strip->dividerX = -1;
    strip->hiddenLeft = strip->hiddenRight = 0;
    strip->leftDot = strip->rightDot = {};
    const auto inner = strip->getHeight() - 8;
    const auto gears = std::all_of (order.begin(), order.end(), [w] (Marker* mk) { return mk->gearFits (w); });
    // which edges have a button: any entry past them at all
    const auto cutLeft = stripScroll > 0;
    const auto cutRight = stripContent - stripScroll > length;

    for (int i = 0; i < n; ++i)
    {
        auto* mk = order[(size_t) i];
        const auto x = pad + i * (w + gap) - stripScroll;
        mk->hasGear = gears;
        mk->setBounds (x, 4, w, jmin (inner, mk->idealHeight()));
        mk->layout();
        mk->setVisible (true);

        if (i > 0 && mk->outside && ! order[(size_t) i - 1]->outside)
            strip->dividerX = x - gap / 2;

        // hidden past an edge: counted, and its warning shown on the edge's button. An edge with a button keeps the
        // button's 28 pt clear: an entry reaching under it counts as hidden there too
        const auto hiddenL = x < (cutLeft ? 28 + 2 : pad - 1), hiddenR = x + w > strip->getWidth() - (cutRight ? 28 + 2 : pad - 1);

        if (hiddenL || hiddenR)
        {
            // an entry cut by an edge is counted on that edge's button and not drawn under it: the button never covers
            // part of an entry (its Mix link or M), it stands over the fade alone
            mk->setVisible (false);
            (hiddenL ? strip->hiddenLeft : strip->hiddenRight)++;
            auto& dot = hiddenL ? strip->leftDot : strip->rightDot;
            const auto warn = room.warningOf != nullptr ? room.warningOf (mk->ownerId) : Colour();

            if (! warn.isTransparent() && dot != ui::bad)
                dot = warn;
        }
    }

    const auto buttonAt = [this] (Drawn& b, bool show, bool atLeft, int count, Colour dot)
    {
        b.setVisible (show);
        b.setBounds (atLeft ? 0 : strip->getWidth() - 28, 1, 28, strip->getHeight() - 1);
        ui::setHelp (b, words::morePlayers (count), words::moreHelp (dot.isTransparent() ? 0 : 1));
        b.toFront (false);
        b.repaint();
    };

    buttonAt (strip->left, strip->hiddenLeft > 0, true, strip->hiddenLeft, strip->leftDot);
    buttonAt (strip->right, strip->hiddenRight > 0, false, strip->hiddenRight, strip->rightDot);
    strip->repaint();
}

void StagePanel::scrollStrip (int to, bool snap)
{
    const auto length = strip->getWidth() - 16;
    const auto step = stripEntry + 8;

    if (snap && step > 8)   // (to an entry's left edge)
        to = roundToInt ((float) to / (float) step) * step;

    to = jlimit (0, jmax (0, stripContent - length), to);

    if (to != stripScroll)
    {
        stripScroll = to;
        placeMarkers();
    }
}

void StagePanel::showInStrip (int ownerId)
{
    const auto order = stripOrder();
    const auto length = strip->getWidth() - 16;

    for (int i = 0; i < (int) order.size(); ++i)
        if (order[(size_t) i]->ownerId == ownerId)
        {
            // clear of the edge buttons too (28 pt over each edge with entries past it; 22 more than the strip's pad)
            const auto x = i * (stripEntry + 8);
            const auto button = 22 + 2;

            if (x < stripScroll + (stripScroll > 0 ? button : 0))
                scrollStrip (jmax (0, x - (x > 0 ? button : 0)), false);
            else if (x + stripEntry > stripScroll + length - (stripContent - stripScroll > length ? button : 0))
                scrollStrip (x + stripEntry - length + (x + stripEntry < stripContent ? button : 0), false);
        }
}

String StagePanel::dropRefusal (int ownerId, const String& place) const
{
    auto* o = engine.find (ownerId);
    auto* station = engine.room().find (place);

    if (o == nullptr || station == nullptr)
        return {};

    Member* other = nullptr;
    const auto answer = engine.canSetStation (*o, place, &other);

    const auto small = engine.room().roomId == "small-a";
    const auto kitPlace = engine.room().drums.isEmpty() ? String() : Engine::placeName (engine.room().drums[0]);

    if (answer == stage::Move::wrongKind)
        return small ? words::wrongPlaceSmall (kitPlace) : words::wrongPlace (station->isRiser());

    if (answer == stage::Move::otherCannotSwap && other != nullptr)
        return small && engine.stationKind (*other) == stage::Kind::drum ? words::kitPlaceTaken (other->name, kitPlace)
                                                                       : words::placeRefused (other->name, playsWords (*other)) + ".";

    return {};
}

//==============================================================================
void StagePanel::soundLineClicked (int memberId, Rectangle<int> screenArea)
{
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    Colour dot;
    const auto line = soundLine (*m, dot);

    if (line.isEmpty() || m->loading)
        return select (memberId);

    // the fix happens in its one home: their gear, at the Input or the Sound that mends it
    const auto why = needs::whatIsWrong (engine, *m);
    const auto plugin = why == needs::Why::plugin || why == needs::Why::failed || why == needs::Why::missing;
    ignoreUnused (screenArea);

    needs::Need n;
    n.playerId = m->ownerId != 0 ? m->ownerId : m->id;
    n.memberId = m->id;
    n.fix = ! plugin ? needs::Fix::input : why == needs::Why::plugin ? needs::Fix::plugin : needs::Fix::playerScreen;   // (failed: their screen has Load it again)
    goToFix (n);
}

void StagePanel::showInputMenu (int memberId, Rectangle<int> screenArea)
{
    // the Stage's own input menu (ChannelControls builds it), borrowed: its hidden box is never shown
    menuTarget = memberId;
    picker->refresh();
    picker->inputBox.getRootMenu()->showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                                                   [safe = SafePointer<StagePanel> (this), memberId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->engine.find (memberId) == nullptr)
            return;

        safe->menuTarget = memberId;
        safe->picker->refresh();
        safe->picker->inputBox.setSelectedId (chosen, sendNotificationSync);
        safe->refresh();
    });
}

void StagePanel::showPluginMenu (int memberId, Rectangle<int> screenArea)
{
    menuTarget = memberId;
    picker->refresh();
    picker->pluginBox.getRootMenu()->showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea),
                                                    [safe = SafePointer<StagePanel> (this), memberId] (int chosen)
    {
        if (safe == nullptr || chosen <= 0 || safe->engine.find (memberId) == nullptr)
            return;

        safe->menuTarget = memberId;
        safe->picker->refresh();
        safe->picker->pluginBox.setSelectedId (chosen, sendNotificationSync);
        safe->refresh();
    });
}

void StagePanel::showAttachMenu (int ownerId, Component* target)
{
    auto* owner = engine.find (ownerId);

    if (owner == nullptr)
        return;

    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    enum { mic = 100, source, acousticItem = 200 };
    PopupMenu menu;
    menu.addSectionHeader (words::addTo + owner->name);
    menu.addItem (mic, words::microphone, owner->type != InstrumentType::vocals && engine.micOf (ownerId) == nullptr);
    menu.addItem (source, words::audioSource);
    menu.addSeparator();

    for (auto type : allInstrumentTypes())
        if (type == InstrumentType::guitar)
        {
            menu.addItem ((int) type + 1, words::electric);
            menu.addItem (acousticItem, words::acoustic);
        }
        else if (type != InstrumentType::vocals)
        {
            menu.addItem ((int) type + 1, instrumentLabel (type));
        }

    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [safe = SafePointer<StagePanel> (this), ownerId] (int result)
    {
        if (safe == nullptr || result <= 0)
            return;

        auto& engine = safe->engine;
        auto* o = engine.find (ownerId);

        if (o == nullptr)
            return;

        Member* added = nullptr;

        if (result == acousticItem)   added = &engine.attach (*o, InstrumentType::guitar, true);
        else if (result == source)    added = &engine.attach (*o, InstrumentType::vocals, false, true);
        else                          added = &engine.attach (*o, result == mic ? InstrumentType::vocals : (InstrumentType) (result - 1));

        safe->added (added->id);
    });
}

//==============================================================================
//==============================================================================
// Stands at (Design/03-stage.md P5, P6). Everything here reads the engine; Engine::setStation does the move.
String StagePanel::notShownReason (const Member& m) const
{
    // what the place's spots cannot show (Q1, Q11): the riser has a kit; a floor place a keyboard, or one guitar or bass with
    // its amp; and a microphone
    auto* o = m.ownerId != 0 ? engine.find (m.ownerId) : &m;

    if (o == nullptr || Engine::notInRoom (*o) || ! roomShowsPlaces())
        return {};

    const auto kind = engine.stationKind (*o);

    // only what is live is drawn (the owner's word of 2026-12-11): an instrument on standby is not
    if (m.standby)
        return words::onStandby;

    switch (m.type)
    {
        case InstrumentType::drums:   return {};   // (a player with a kit is a drummer, and stands at the riser)
        case InstrumentType::keys:    return kind == stage::Kind::drum ? words::riserShows : String();
        case InstrumentType::guitar:
        case InstrumentType::bass:    return kind == stage::Kind::drum ? words::riserShows : kind == stage::Kind::keys ? words::keysOrGuitar : String();
        case InstrumentType::vocals:
            if (m.source)
                return {};

            return engine.micOf (o->id) == &m || &m == o ? String() : words::oneMic;   // (the riser has a microphone too)
    }

    return {};
}

bool StagePanel::roomShowsPlaces() const
{
    return room.photoreal() && ! roomPickerShown();   // (the picker covers the room's places: nothing there to click or drag)
}

String StagePanel::standsAtText (const Member& player) const
{
    return Engine::notInRoom (player) ? words::notInRoom : Engine::placeName (player.station);
}

String StagePanel::notInRoomNote (const Member& player) const
{
    return Engine::notInRoom (player) ? words::notInRoomNote (engine.stationKind (player) == stage::Kind::drum, player.name, engine.room().roomId == "small-a") : String();
}

String StagePanel::playsWords (const Member& player) const
{
    switch (engine.stationKind (player))
    {
        case stage::Kind::drum:      return "plays drums";
        case stage::Kind::keys:      return "plays keys";
        case stage::Kind::stringed:  return engine.bassFirst (player) ? "plays bass" : "plays guitar";
        case stage::Kind::vocal:     return "sings";
    }

    return {};
}

std::vector<StagePanel::PlaceRow> StagePanel::standsAtRows (int ownerId) const
{
    std::vector<PlaceRow> rows;
    auto* o = engine.find (ownerId);

    if (o == nullptr || o->ownerId != 0)
        return rows;

    const auto kind = engine.stationKind (*o);
    const auto outside = Engine::notInRoom (*o);

    const auto rowFor = [&] (const String& id)
    {
        PlaceRow row;
        row.station = id;
        row.text = Engine::placeName (id);
        Member* other = nullptr;
        const auto answer = engine.canSetStation (*o, id, &other);
        row.ticked = answer == stage::Move::same;
        row.enabled = answer == stage::Move::ok || answer == stage::Move::same;

        if (answer == stage::Move::otherCannotSwap && other != nullptr)
            row.right = words::placeRefused (other->name, playsWords (*other));
        else if (other != nullptr && ! row.ticked)
            row.right = words::placeSwap (other->name);
        else if (! row.ticked)
            row.right = words::placeFree;

        if (outside)
            row.note = other != nullptr ? words::thenNotInRoom (other->name) : words::soundUnchanged;

        return row;
    };

    // one row for every place they could stand at, in the order of the band strip (a drummer: only the riser)
    for (auto& station : engine.room().stations)
        if (stage::accepts (station, kind))
            rows.push_back (rowFor (station.id));

    // where they are now, when it is not a place: ticked, not a choice
    if (outside)
    {
        PlaceRow line, here;
        line.separator = true;
        here.text = words::notInRoom;
        here.ticked = true;
        here.enabled = false;
        here.note = words::soundUnchanged;
        rows.push_back (line);
        rows.push_back (here);
    }

    return rows;
}

namespace
{
/*  The Stands at menu's rows as menu items of their own, so the menu knows which row is highlighted: the note under the
    menu names the player a swap would leave out of the room (P6), and the room will light the highlighted place once
    it is the photoreal picture. Drawn exactly as the look's own menu items. */
struct StandsAtShared
{
    int highlighted = -1;
    std::function<void (int row)> onHighlight;   // the room lights the highlighted row's place (P6)

    void set (int row)
    {
        if (std::exchange (highlighted, row) != row && onHighlight != nullptr)
            onHighlight (row);
    }
};

class PlaceItem final : public PopupMenu::CustomComponent
{
public:
    PlaceItem (std::shared_ptr<StandsAtShared> s, int i, const String& t, const String& r, bool en, bool tick)
        : PopupMenu::CustomComponent (en), shared (std::move (s)), index (i), text (t), right (r), enabled (en), ticked (tick) {}

    void getIdealSize (int& width, int& height) override
    {
        width = 21 + GlyphArrangement::getStringWidthInt (ui::body(), text) + 24 + GlyphArrangement::getStringWidthInt (ui::body(), right) + 16;
        height = ui::controlHeight;
    }

    void paint (Graphics& g) override
    {
        if (isItemHighlighted() && enabled)
            shared->set (index);
        else if (shared->highlighted == index)
            shared->set (-1);

        getLookAndFeel().drawPopupMenuItem (g, getLocalBounds(), false, enabled, isItemHighlighted(), ticked, false, text, right, nullptr, nullptr);
    }

    std::shared_ptr<StandsAtShared> shared;
    int index;
    String text, right;
    bool enabled, ticked;
};

class PlaceNote final : public PopupMenu::CustomComponent, private Timer
{
public:
    PlaceNote (std::shared_ptr<StandsAtShared> s, StringArray n, String r)  : PopupMenu::CustomComponent (false), shared (std::move (s)), notes (std::move (n)), resting (std::move (r))
    {
        startTimerHz (20);
    }

    void getIdealSize (int& width, int& height) override
    {
        width = 200;
        height = 34;
    }

    String shown() const   { return isPositiveAndBelow (shared->highlighted, notes.size()) && notes[shared->highlighted].isNotEmpty() ? notes[shared->highlighted] : resting; }

    void paint (Graphics& g) override
    {
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawFittedText (shown(), getLocalBounds().reduced (22, 2).withTrimmedRight (-14), Justification::centredLeft, 2, 1.0f);
    }

    void timerCallback() override
    {
        if (const auto now = shown(); now != drawn)
        {
            drawn = now;
            repaint();
        }
    }

    std::shared_ptr<StandsAtShared> shared;
    StringArray notes;
    String resting, drawn;
};
}

void StagePanel::showStandsAtMenu (int ownerId, Rectangle<int> screenArea)
{
    const auto rows = standsAtRows (ownerId);

    if (rows.empty())
        return;

    PopupMenu menu;
    auto shared = std::make_shared<StandsAtShared>();
    StringArray notes, stations;
    String resting;

    for (int i = 0; i < (int) rows.size(); ++i)
    {
        const auto& row = rows[(size_t) i];
        notes.add (row.note);
        stations.add (row.station);

        if (row.separator)        menu.addSeparator();
        else if (row.header)      menu.addSectionHeader (row.text);
        else
        {
            PopupMenu::Item item;
            item.itemID = i + 1;
            item.isEnabled = row.enabled && ! row.ticked;
            item.customComponent = new PlaceItem (shared, i, row.text, row.right, row.enabled, row.ticked);
            menu.addItem (std::move (item));
        }

        if (row.note.isNotEmpty() && ! row.enabled)
            resting = row.note;   // (the not-in-the-room row's: shown while no swap is highlighted)
    }

    if (resting.isNotEmpty())
        menu.addCustomItem (10000, std::make_unique<PlaceNote> (shared, notes, resting), nullptr);

    // the room follows the menu: the highlighted row's place lit as a drop target, the player's own place dashed
    room.lightMenuPlace (ownerId, {});
    shared->onHighlight = [safe = SafePointer<StagePanel> (this), ownerId, stations] (int row)
    {
        if (safe != nullptr)
            safe->room.lightMenuPlace (ownerId, stations[row]);
    };

    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea).withMinimumWidth (screenArea.getWidth()),
                        [safe = SafePointer<StagePanel> (this), ownerId, stations] (int chosen)
    {
        if (safe == nullptr)
            return;

        safe->room.lightMenuPlace (0, {});

        if (chosen > 0)
            safe->standAt (ownerId, stations[chosen - 1]);
    });
}

void StagePanel::standAt (int ownerId, const String& station)
{
    auto* o = engine.find (ownerId);

    if (o == nullptr)
        return;

    if (engine.setStation (*o, station) == stage::Move::ok)
    {
        movedByHand = ownerId;   // (moved by hand: their tag jumps there, unlit)
        say (words::nowStandsAt (o->name, Engine::placeName (station)));
    }

    refresh();
}

void StagePanel::outsideLineClicked (int ownerId)
{
    // "Not in the room" on an entry (P5): their screen, their gear open with Stands at's menu
    openPlayerScreen (ownerId);
    screen->showSound (false);
    MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), ownerId]
    {
        if (safe != nullptr)
            safe->showStandsAtMenu (ownerId, safe->screen->sidebar->areaOf ("stands at"));
    });
}

void StagePanel::fillToolbar()
{
    const auto empty = engine.members.isEmpty();
    const auto recording = engine.studio().isRecording();
    const auto scenes = engine.scenes.size();
    const auto current = engine.currentScene;
    const auto hasCurrent = isPositiveAndBelow (current, scenes);

    addButton.setEnabled (! recording);
    ui::setHelp (addButton, words::addPlayer, recording ? words::notWhileRecording : words::addPlayerHelp);

    previousButton.setEnabled (! empty && current > 0);
    ui::setHelp (previousButton, words::previousScene, empty ? words::addFirst : current > 0 ? words::recalls (engine.scenes[current - 1]->name) + words::dot + "Page Up" : String());
    sceneSelector->setEnabled (! empty || scenes > 0);
    ui::setHelp (*sceneSelector, words::sceneName, empty && scenes == 0 ? words::addFirst : words::sceneHelp);
    nextButton->setEnabled (! empty && hasCurrent && current + 1 < scenes);
    ui::setHelp (*nextButton, words::nextScene, empty ? words::addFirst : hasCurrent && current + 1 < scenes ? words::recalls (engine.scenes[current + 1]->name) + words::dot + "Page Down" : words::noNext);

    signatureButton.setButtonText (String (engine.transport.beatsPerBar.load()) + "/4");

    for (auto* c : std::initializer_list<Component*> { sceneSelector.get(), nextButton.get(), clickButton.get(), tempo.get(), beatLights.get() })
        c->repaint();
}

void StagePanel::layoutToolbar()
{
    /*  Left to right: Add player | previous, scene, Next | click, tempo, time signature, Tap, beat lights, and at the
        right end the window's Record take with its "Song" caption. Nothing in it changes with a mode, because there is
        none. When the window is narrow, items leave in this order: beat lights, the scene name on Next (it keeps "Next"
        and the arrow), Add player's words (the plus stays), the time signature, and last Record take's "Song" caption
        (it says what Record take records into; a bare song name beside it did not).
    */
    auto bar = Rectangle<int> (0, 0, getWidth(), barHeight).withTrimmedBottom (1).reduced (8, 0);
    const auto groupGap = 15;
    const auto addWidth = GlyphArrangement::getStringWidthInt (ui::strong(), "+  " + words::addPlayer) + 22;

    bool shed[5] {};   // beats, next's name, add words, signature, the "Song" caption (the last to go: beginner-advocate, 2026-12-08)
    const auto reserve = [&] { return shed[4] && toolbarRightReserveNoCaption > 0 ? toolbarRightReserveNoCaption : toolbarRightReserve; };
    const auto widthNeeded = [&]
    {
        auto w = shed[2] ? 26 : addWidth;                                     // Add player
        w += groupGap + 22 + 2 + 190 + 2 + (shed[1] ? 64 : 186);               // previous, scene, Next
        w += groupGap + 26 + 4 + 82 + (shed[3] ? 0 : 4 + 38) + 4 + 40;         // click, tempo, signature, Tap
        if (! shed[0]) w += 8 + 70;                                           // beat lights
        return w + reserve();
    };

    for (int i = 0; i < 5 && widthNeeded() > bar.getWidth(); ++i)
        shed[i] = true;

    bar.removeFromRight (reserve());

    if (std::exchange (noCaption, shed[4]) != shed[4] && onRightNarrow != nullptr)
        MessageManager::callAsync ([safe = SafePointer<StagePanel> (this)] { if (safe != nullptr && safe->onRightNarrow != nullptr) safe->onRightNarrow(); });

    const auto inBar = [&bar] (int width) { return bar.removeFromLeft (width).withSizeKeepingCentre (width, ui::controlHeight); };
    dividers.clearQuick();
    const auto divide = [&] { bar.removeFromLeft (7); dividers.add (bar.getX()); bar.removeFromLeft (8); };

    addButton.setButtonText (shed[2] ? "+" : "+  " + words::addPlayer);
    addButton.setBounds (inBar (shed[2] ? 26 : addWidth));

    divide();
    previousButton.setBounds (inBar (22));
    bar.removeFromLeft (2);
    sceneSelector->setBounds (inBar (190));
    bar.removeFromLeft (2);
    nextShort = shed[1];
    nextButton->setBounds (inBar (shed[1] ? 64 : 186));

    if (sceneName != nullptr)
        sceneName->setBounds (sceneSelector->getBounds());

    divide();
    clickButton->setBounds (inBar (26));
    bar.removeFromLeft (4);
    tempo->setBounds (inBar (82));
    signatureButton.setVisible (! shed[3]);

    if (! shed[3])
    {
        bar.removeFromLeft (4);
        signatureButton.setBounds (inBar (38));
    }

    bar.removeFromLeft (4);
    tapButton.setBounds (inBar (40));
    beatLights->setVisible (! shed[0]);

    if (! shed[0])
    {
        bar.removeFromLeft (8);
        beatLights->setBounds (inBar (70));
    }
}

void StagePanel::paint (Graphics& g)
{
    g.fillAll (ui::bg1);
    g.setColour (ui::bg3);
    g.fillRect (0, 0, getWidth(), barHeight);
    g.setColour (ui::lineDark);
    g.fillRect (0, barHeight - 1, getWidth(), 1);

    for (const auto x : dividers)
        g.fillRect (x, 0, 1, barHeight - 1);

    if (toolbarRightReserve > 0)
        g.fillRect (getWidth() - 8 - (noCaption && toolbarRightReserveNoCaption > 0 ? toolbarRightReserveNoCaption : toolbarRightReserve) + 1, 0, 1, barHeight - 1);
}

void StagePanel::resized()
{
    layoutToolbar();
    auto area = getLocalBounds().withTrimmedTop (barHeight);

    // a player's screen: over the room and the upper part of the strip, which keep their places under it, so nothing
    // jumps while it slides; the band's thin row takes the bottom once it has arrived (S2)
    {
        auto under = area;
        const auto row = under.removeFromBottom (ThinStrip::height);
        const auto showThin = screenWanted() && screen->hasArrived();
        screen->setHome (under);
        thin->setBounds (row);
        thin->setVisible (showThin);
    }

    // the band strip under the room (P3): as tall as its tallest entry, with room for one warning line more than the
    // band needs now; it grows at once when a line would not fit, shrinks only when the band changes; at most 40%
    int tallest = 0;

    for (auto* mk : markers)
        tallest = jmax (tallest, mk->idealHeight());

    if (engine.members.isEmpty())
    {
        stripHeight = EmptyCard::height;
        stripShape = {};
    }
    else if (const auto shape = structure(); shape != stripShape)
    {
        stripShape = shape;
        stripHeight = tallest + Marker::lineHeight + 8;
    }
    else
    {
        stripHeight = jmax (stripHeight, tallest + 8);
    }

    strip->setBounds (area.removeFromBottom (jmin (stripHeight, (int) (area.getHeight() * 0.4f))));
    room.setBounds (area);
    placeRoomThings();
    emptyCard->setVisible (engine.members.isEmpty());
    emptyCard->setBounds (strip->getLocalBounds());

    placeMarkers();
}

//==============================================================================
void StagePanel::showScenes (bool pinned)
{
    // the setlist popover, from the scene selector (in the window, so it stays inside it)
    if (scenesBox != nullptr)
        return;

    auto* window = getParentComponent() != nullptr ? getParentComponent() : this;
    const auto area = window->getLocalArea (this, sceneSelector->getBounds());
    auto content = std::make_unique<ScenesPopover> (*this);
    scenesPopover = content.get();

    if (pinned)   // (for a test copy, which is never the app in front: the same box, not modal, so it is not closed at once)
    {
        pinnedScenes = std::move (content);
        pinnedScenesBox = pluginMayShow() ? std::make_unique<CallOutBox> (*pinnedScenes, sceneSelector->getScreenBounds(), nullptr)
                                          : std::make_unique<CallOutBox> (*pinnedScenes, area, window);
        pinnedScenesBox->setVisible (true);
        scenesBox = pinnedScenesBox.get();
        return;
    }

    if (pluginMayShow())   // (a window of its own, above a plugin: S5)
        scenesBox = &CallOutBox::launchAsynchronously (std::move (content), sceneSelector->getScreenBounds(), nullptr);
    else
        scenesBox = &CallOutBox::launchAsynchronously (std::move (content), area, window);
}

void StagePanel::updateScene()
{
    if (isPositiveAndBelow (engine.currentScene, engine.scenes.size()) && ! engine.studio().isRecording())
        engine.updateScene (engine.currentScene);
}

void StagePanel::saveNewScene()
{
    if (engine.members.isEmpty())
        return;

    const auto index = engine.addScene();
    update();
    startSceneRename (index);
}

void StagePanel::startSceneRename (int index)
{
    auto* scene = engine.scenes[index];

    if (scene == nullptr)
        return;

    sceneName = std::make_unique<TextEditor>();
    sceneName->getProperties().set ("scene", index);
    ui::setHelp (*sceneName, words::sceneNameField, words::sceneNameHelp);
    sceneName->setFont (ui::body());
    sceneName->setIndents (6, 3);
    sceneName->setColour (TextEditor::outlineColourId, ui::sel);
    sceneName->setColour (TextEditor::focusedOutlineColourId, ui::sel);
    sceneName->setText (scene->name, false);
    addAndMakeVisible (*sceneName);
    sceneName->setBounds (sceneSelector->getBounds());
    sceneName->selectAll();
    sceneName->grabKeyboardFocus();

    const auto finish = [safe = SafePointer<StagePanel> (this), index] (bool keep)
    {
        MessageManager::callAsync ([safe, index, keep]
        {
            if (safe == nullptr || safe->sceneName == nullptr)
                return;

            const auto name = safe->sceneName->getText().trim();
            safe->sceneName.reset();

            if (keep && name.isNotEmpty())
                safe->engine.renameScene (index, name);

            safe->refresh();

            if (safe->isShowing())
                safe->grabKeyboardFocus();
        });
    };

    sceneName->onReturnKey = [finish] { finish (true); };
    sceneName->onFocusLost = [finish] { finish (true); };
    sceneName->onEscapeKey = [finish] { finish (false); };
}

//==============================================================================
bool StagePanel::keyPressed (const KeyPress& key)
{
    const auto mods = key.getModifiers();

    if (key.isKeyCode (KeyPress::escapeKey))
    {
        // (popovers and menus close themselves; then a player's screen, one level at a time)
        if (screenWanted() && ! screen->soundShows() && screen->sidebar->escape())   // (the list of plugins, or the adding)
            return true;

        if (screenWanted() && screen->isOpen() && ! room.dragging())   // (one level up, as the back button: the plugin, Gear, then the live room or the Studio)
        {
            screen->stepBack();
            return true;
        }

        if (room.dragging())   // (a drag first: nothing changes)
        {
            room.cancelDrag();
            return true;
        }

        if (selectedId == 0)
            return false;

        select (0);
        return true;
    }

    if (engine.members.isEmpty())
        return false;

    const auto plain = ! mods.isAnyModifierKeyDown();

    if (selectedId == 0)
        return false;   // (the whole room: its places have the keys, Tab and Return: RoomComponent::keyPressed)

    if (plain && (key.isKeyCode (KeyPress::leftKey) || key.isKeyCode (KeyPress::rightKey)))
    {
        step (true, key.isKeyCode (KeyPress::leftKey) ? -1 : 1);
        return true;
    }

    if (plain && (key.isKeyCode (KeyPress::upKey) || key.isKeyCode (KeyPress::downKey)))
    {
        step (false, key.isKeyCode (KeyPress::upKey) ? -1 : 1);
        return true;
    }

    auto* m = engine.find (selectedId);

    if (m == nullptr)
        return false;   // (Return with nothing selected is "go to start", the window's)

    if (plain && (key.getKeyCode() == 'M' || key.getTextCharacter() == 'm'))
    {
        if (! m->standby)
            engine.setMuted (*m, ! m->muted);

        refresh();
        return true;
    }

    if (key.isKeyCode (KeyPress::returnKey) && mods.isCommandDown())
    {
        screen->toggleOwnWindow();
        return true;
    }

    if (plain && key.isKeyCode (KeyPress::returnKey))
    {
        if (auto* o = m->ownerId != 0 ? engine.find (m->ownerId) : m; o != nullptr && m->standby)
            engine.setActive (*o, m->id);

        refresh();
        return true;
    }

    if (plain && (key.isKeyCode (KeyPress::deleteKey) || key.isKeyCode (KeyPress::backspaceKey)))
    {
        askToRemove (m->id, nullptr);
        return true;
    }

    return false;
}

//==============================================================================

namespace
{
/** (test hook) the id of the menu item whose text is this, else the first that contains it; 0 if none */
int menuItemWithText (const PopupMenu& menu, const String& text, StringArray* all = nullptr)
{
    auto found = 0, contains = 0;
    PopupMenu::MenuItemIterator it (menu, true);

    while (it.next())
    {
        const auto& item = it.getItem();

        if (item.itemID == 0 || item.isSeparator || item.isSectionHeader)
            continue;

        if (all != nullptr)
            all->add (String (item.itemID) + "=" + item.text);

        if (found == 0 && item.isEnabled && item.text == text)                                  found = item.itemID;
        else if (contains == 0 && item.isEnabled && item.text.containsIgnoreCase (text))        contains = item.itemID;
    }

    return found != 0 ? found : contains;
}
}

String StagePanel::test (const StringArray& w)
{
    update();
    const auto verb = w[0];

    if (verb == "select")
    {
        select (w[1] == "none" ? 0 : w[1].getIntValue());
    }
    else if (verb == "room")   // room point x y | cache MB | again: the photoreal room's own (RoomComponent::artTest)
    {
        if (const auto said = room.artTest (w); said.isNotEmpty())
            return said;
    }
    else if (verb == "floor")
    {
        // floor: a click on empty floor, as the mouse would (on the room itself, clear of gear, tags and free places;
        // the plain room is all empty floor: a point below its words)
        auto at = Point<int> (-1, -1);

        if (room.photoreal())
            at = room.bareFloor();
        else if (! room.getLocalBounds().isEmpty())
            at = { room.getWidth() / 2, room.getHeight() - jmax (4, room.getHeight() / 6) };

        if (at.x < 0)
            return "no empty floor found\n";

        const auto p = at.toFloat();
        room.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                    &room, &room, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
        room.mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                  &room, &room, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
        floorAt = at;
    }
    else if (verb == "amppage")    // amppage <id> <words>: Neural Amp Modeler's page of that instrument (AmpPage.cpp, amp::pageTest)
    {
        auto* m = engine.find (w[1].getIntValue());
        auto* a = m != nullptr ? dynamic_cast<amp::Processor*> (m->processor()) : nullptr;

        if (a == nullptr)
            return "no built-in amp on that instrument: " + w[1] + "\n";

        auto rest = w;
        rest.removeRange (0, 2);

        if (const auto problem = amp::pageTest (*a, rest); problem.isNotEmpty())
            return problem + "\n";
    }
    else if (verb == "activate")   // activate <id>: a double-click on that instrument
    {
        activate (w[1].getIntValue());
    }
    else if (verb == "adding")     // adding [place]: Add player, in the equipment room
    {
        showAddSheet (w[1]);
    }
    else if (verb == "addsaved")   // addsaved <uid>: File > Saved players > that player, as the menu does (a full room: Add player's page says so)
    {
        if (! engine.canAddPlayer())       showAddSaved (w[1]);
        else if (auto* m = engine.addSavedMember (w[1]))   select (m->id);
        else                               return "no such saved player: " + w[1] + "\n";
    }
    else if (verb == "changeroom")   // changeroom: Change room, as the plate or File > Change room... opens it
    {
        showRoomPicker();
    }
    else if (verb == "plate")   // plate: a click on the room's plate
    {
        if (! plate->isVisible())
            return "the plate is not shown\n";

        plate->onClick();
    }
    else if (verb == "picker")   // picker choose <room id> | key <key> | back: as the mouse or the keys would on the picker
    {
        if (! roomPicker->isVisible())
            return "the picker is not shown\n";

        if (w[1] == "choose")
        {
            for (int i = 0; i < (int) roomPicker->cards.size(); ++i)
                if (roomPicker->cards[(size_t) i].id == w[2])
                {
                    if (! roomPicker->choosable (i))
                        return "that card cannot be chosen: " + w[2] + "\n";

                    roomPicker->choose (i);
                    return {};
                }

            return "no such card: " + w[2] + "\n";
        }

        if (w[1] == "key")
            return roomPicker->keyPressed (KeyPress::createFromDescription (w.joinIntoString (" ", 2))) ? String() : "key not taken\n";

        if (w[1] == "back")
        {
            if (! roomPicker->back.isVisible())
                return "no way back on the first start\n";

            roomPicker->back.onClick();
        }
    }
    else if (verb == "notice")   // notice move: the refused scene's button
    {
        if (! refusedNotice->isVisible())
            return "no notice is shown\n";

        refusedNotice->move.onClick();
    }
    else if (verb == "anyclick")   // anyclick: a press somewhere else in the window (what stays until the next click goes)
    {
        anyClick (MouseEvent (Desktop::getInstance().getMainMouseSource(), {}, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, this, this, Time::getCurrentTime(), {}, Time::getCurrentTime(), 1, false));
    }
    else if (verb == "answer")   // answer <0 Cancel | 1>: the question that is open, as its button would
    {
        auto* question = dynamic_cast<AlertWindow*> (Component::getCurrentlyModalComponent());

        if (question == nullptr)
            return "no question is open\n";

        question->exitModalState (w[1].getIntValue());
    }
    else if (verb == "screen")   // screen press back | window | settings | mix | first | second | live | tab <id> | mute <id> | row <n>; level <dB>; preset <n>
    {
        if (w[1] == "thin" || w[1] == "thinmute")
            return thin->press (w[2].getIntValue(), w[1] == "thinmute") ? String() : String ("no such player");

        auto rest = w;
        rest.remove (0);

        if (const auto problem = screen->test (rest); problem.isNotEmpty())
            return problem;
    }
    else if (verb == "quiet")
    {
        // quiet: nothing said in the help line, no menu open (before a picture)
        say ({});
        PopupMenu::dismissAllActiveMenus();
    }
    else if (verb == "mixlink")
    {
        // mixlink <player id>: a click on the marker's headphones link, as the mouse would (down and up on it)
        auto* mk = [&]() -> Marker* { for (auto* m : markers) if (m->ownerId == w[1].getIntValue()) return m; return nullptr; }();

        if (mk == nullptr || ! mk->mixLink.isVisible())
            return "no Mix link on that marker: " + w[1] + "\n";

        auto& c = mk->mixLink;
        const auto p = c.getLocalBounds().getCentre().toFloat();
        c.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                 &c, &c, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
        c.mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                               &c, &c, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
    }
    else if (verb == "hearsline")
    {
        // hearsline <player id>: a click on the marker's "Hears nothing" line
        auto* mk = [&]() -> Marker* { for (auto* m : markers) if (m->ownerId == w[1].getIntValue()) return m; return nullptr; }();

        if (mk == nullptr || mk->hearsArea.isEmpty())
            return "no Hears nothing line on that marker: " + w[1] + "\n";

        hearsLineClicked (mk->ownerId);
    }
    else if (verb == "popover")
    {
        // popover on|off: the setlist popover; popover row <n> | doubleclick <n> | drag <n> <to>: as the mouse would on it
        if (w[1] == "on")        showScenes (true);
        else if (w[1] == "off")  { pinnedScenesBox.reset(); pinnedScenes.reset(); scenesPopover = nullptr; }
        else if (pinnedScenesBox != nullptr && scenesPopover != nullptr)
        {
            auto& pop = *dynamic_cast<ScenesPopover*> (scenesPopover.getComponent());
            const auto event = [&pop] (Point<int> p, int clicks, bool dragged, Point<int> down)
            {
                return MouseEvent (Desktop::getInstance().getMainMouseSource(), p.toFloat(), ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                   &pop, &pop, Time::getCurrentTime(), down.toFloat(), Time::getCurrentTime(), clicks, dragged);
            };
            const auto at = pop.rowArea (w[2].getIntValue()).getCentre();

            if (w[1] == "row")               { pop.mouseDown (event (at, 1, false, at)); pop.mouseUp (event (at, 1, false, at)); }
            else if (w[1] == "doubleclick")  pop.mouseDoubleClick (event (at, 2, false, at));
            else if (w[1] == "drag")
            {
                const auto grip = Point<int> (12, at.y), to = Point<int> (12, pop.rowArea (w[3].getIntValue()).getCentreY());
                pop.mouseDown (event (grip, 1, false, grip));
                pop.mouseDrag (event (to, 1, true, grip));
                pop.mouseUp (event (to, 1, true, grip));
            }
        }
        else
        {
            return "the popover is not open\n";
        }
    }
    else if (verb == "pick")
    {
        // pick input|plugin <id> <text>: the item of the Source or Plugin menu with that text, as a click on it would (the same path)
        // pick hears <player id> <output code>: the Hears through menu's choice
        if (w[1] == "unrecorded")
        {
            // pick unrecorded on|off: show the Stage as while a take is recorded, with the takers the ones Record take
            // would record now (for a check and a picture without recording anything)
            pretendTake = w[2] != "off";
            fillMarkers();
            fillScreen();
            placeRoomThings();
            fillToolbar();
        }
        else if (w[1] == "hears")
        {
            auto* o = engine.find (w[2].getIntValue());

            if (o == nullptr)
                return "no such player: " + w[2] + "\n";

            engine.setMixOutput (*o, w[3].getIntValue());
            refresh();
        }
        else
        {
            const auto id = w[2].getIntValue();
            const auto plugin = w[1] == "plugin";

            if (engine.find (id) == nullptr)
                return "no such instrument: " + w[2] + "\n";

            menuTarget = id;
            picker->refresh();
            auto& box = plugin ? picker->pluginBox : picker->inputBox;
            StringArray all;
            const auto item = menuItemWithText (*box.getRootMenu(), w.joinIntoString (" ", 3), &all);

            if (item == 0)
                return "no such menu item: " + w.joinIntoString (" ", 3) + " in " + all.joinIntoString (" | ") + "\n";

            box.setSelectedId (item, sendNotificationSync);
            refresh();
        }
    }
    else if (verb == "add")
    {
        // add <type number> [to <player id>]: a new player (drums 0, guitar 1, bass 2, keys 3, vocals 4), or an instrument given to a player
        const auto type = (InstrumentType) jlimit (0, 4, w[1].getIntValue());

        if (w[2] == "to")
        {
            if (auto* o = engine.find (w[3].getIntValue()))
                added (engine.attach (*o, type).id);
        }
        else
        {
            if (auto* m = engine.addPlayer (type))   // (nullptr: the band's room is full, and nothing was made)
                added (m->id);
            else
                return "the room is full: no player was added\n";
        }
    }
    else if (verb == "remove")
    {
        // remove <id>: as the Delete key on it (the confirmation is left open for a picture)
        // remove <id> now: as if the confirmation was answered Remove
        if (w[2] == "now")
            return removeNow (w[1].getIntValue()), String();

        select (w[1].getIntValue());
        askToRemove (w[1].getIntValue(), nullptr);
    }
    else if (verb == "live" || verb == "mute")
    {
        // live <id> | mute <id> [alt]: on the marker's row
        ChannelStrip* strip = nullptr;

        for (auto* mk : markers)
            for (auto& r : mk->rows)
                if (r.id == w[1].getIntValue())
                    strip = r.strip.get();

        if (strip == nullptr)
            return "no marker row: " + w[1] + "\n";

        if (verb == "live")
        {
            if (strip->onLive != nullptr) strip->onLive();
        }
        else if (verb == "mute")
        {
            const auto m = strip->letters.size() - 1;
            strip->onLetter (m, w[2] == "alt" ? ModifierKeys (ModifierKeys::altModifier) : ModifierKeys());
        }
    }
    else if (verb == "standsat")
    {
        // standsat <player id>: Stands at's menu, built and read (not shown): one "text|right|enabled|ticked|header|separator|note" per row
        // standsat <player id> show: shown, as a click on the button would (for a picture)
        // standsat <player id> <place id>: as if that row was chosen
        if (w[2] == "show")
        {
            outsideLineClicked (w[1].getIntValue());
        }
        else if (w[2].isNotEmpty())
        {
            standAt (w[1].getIntValue(), w[2]);
        }
        else
        {
            lastPlaces.clear();

            for (auto& row : standsAtRows (w[1].getIntValue()))
                lastPlaces.add (row.text + "|" + row.right + "|" + (row.enabled ? "1" : "0") + "|" + (row.ticked ? "1" : "0") + "|"
                                + (row.header ? "1" : "0") + "|" + (row.separator ? "1" : "0") + "|" + row.note + "|" + row.station);
        }
    }
    else if (verb == "menu")
    {
        // menu <id>: the right-click menu of that instrument or player, built and read (not shown)
        showCommandMenu (w[1].getIntValue(), nullptr);
    }
    else if (verb == "warning")
    {
        // warning <id>: a click on that row's line on its marker (a warning; or "Muted in your mix", which opens their mix)
        for (auto* mk : markers)
            for (auto& r : mk->rows)
                if (r.id == w[1].getIntValue())
                {
                    if (r.lineArea.isEmpty())
                        return "no warning line on that row: " + w[1] + "\n";

                    if (r.mixMute)   mixLinkClicked (mk->ownerId);
                    else             soundLineClicked (r.id, mk->localAreaToGlobal (r.lineArea));

                    return {};
                }

        return "no marker row: " + w[1] + "\n";
    }
    else if (verb == "say")
    {
        // say [text]: puts that in the help line (nothing: clears what was said), so a check can tell a new message from an old one
        say (w.joinIntoString (" ", 1));
    }
    else if (verb == "state")
    {
        // state <id> live|standby: as Gear's State would
        setState (w[1].getIntValue(), w[2] == "live");
    }
    else if (verb == "key")
    {
        const auto key = KeyPress::createFromDescription (w.joinIntoString (" ", 1));

        if (! key.isValid() || ! keyPressed (key))
            return "key not taken: " + w.joinIntoString (" ") + "\n";
    }
    else if (verb == "tempo")
    {
        engine.setBpm (w[1].getFloatValue());
    }
    else if (verb == "signature")
    {
        engine.setBeatsPerBar (w[1].getIntValue());
    }
    else if (verb == "scene")
    {
        // scene recall <n> | update | new [name] | rename <n> <name> | move <n> <delta> | delete <n>   (scenes count from 0)
        const auto what = w[1];
        const auto n = w[2].getIntValue();

        if (what == "recall")        engine.recallScene (n);
        else if (what == "update")   updateScene();
        else if (what == "new")      { saveNewScene(); if (sceneName != nullptr && w[2].isNotEmpty()) { sceneName->setText (w.joinIntoString (" ", 2)); sceneName->onReturnKey(); } }
        else if (what == "rename")   engine.renameScene (n, w.joinIntoString (" ", 3));
        else if (what == "move")     engine.moveScene (n, w[3].getIntValue());
        else if (what == "delete")   engine.deleteScene (n);
        else if (what == "revert")   { if (engine.currentScene >= 0) engine.recallScene (engine.currentScene); }
        else                         return "no such scene action: " + what + "\n";
    }
    else if (verb == "dump")
    {
        auto* window = getTopLevelComponent();
        auto* root = new DynamicObject();
        root->setProperty ("selected", selected());
        root->setProperty ("screen", screen->describe());
        root->setProperty ("thin", thin->isVisible() ? thin->describe() : var());
        root->setProperty ("idleHelp", idleHelp());
        root->setProperty ("room", rectIn (room, room.getLocalBounds(), *window));
        root->setProperty ("scene", engine.currentScene);
        root->setProperty ("said", said);
        root->setProperty ("menu", lastMenu);
        root->setProperty ("places", lastPlaces);
        root->setProperty ("bpm", engine.transport.bpm.load());
        root->setProperty ("beatsPerBar", engine.transport.beatsPerBar.load());
        root->setProperty ("click", engine.transport.clickOn.load());
        StringArray names;

        for (auto* scene : engine.scenes)
            names.add (scene->name);

        root->setProperty ("scenes", names);
        root->setProperty ("popover", scenesBox != nullptr && scenesBox->isVisible());
        root->setProperty ("popoverOwnWindow", scenesBox != nullptr && scenesBox->isOnDesktop());
        if (scenesBox != nullptr)
            root->setProperty ("popoverRect", rectIn (*scenesBox, scenesBox->getLocalBounds(), *window));

        if (auto* pop = dynamic_cast<ScenesPopover*> (scenesPopover.getComponent()))
        {
            StringArray shown;

            for (auto* b : { &pop->update, &pop->saveNew, &pop->rename, &pop->revert, &pop->remove })
                if (b->isVisible())
                    shown.add (b->getButtonText());

            root->setProperty ("popoverButtons", shown);
        }
        Array<var> items;

        for (auto* c : std::initializer_list<Component*> { &addButton, &previousButton, sceneSelector.get(), nextButton.get(), clickButton.get(), tempo.get(),
                                                           &signatureButton, &tapButton, beatLights.get() })
        {
            if (! c->isVisible())
                continue;

            auto* o = new DynamicObject();
            const auto name = c->getProperties()[ui::helpNameId].toString();
            o->setProperty ("name", dynamic_cast<TextButton*> (c) != nullptr && ui::styleOf (*c).isEmpty() ? dynamic_cast<TextButton*> (c)->getButtonText() : name);
            o->setProperty ("enabled", c->isEnabled());
            o->setProperty ("rect", rectIn (*c, c->getLocalBounds(), *window));
            items.add (var (o));
        }

        root->setProperty ("toolbar", items);
        root->setProperty ("empty", engine.members.isEmpty());
        root->setProperty ("emptyCard", emptyCard->isVisible());
        root->setProperty ("floorAt", floorAt.x < 0 ? var() : rectIn (room, Rectangle<int> (floorAt.x, floorAt.y, 1, 1), *window));

        Array<var> list;

        for (auto* mk : markers)
        {
            auto* o = new DynamicObject();
            o->setProperty ("player", mk->ownerId);
            o->setProperty ("name", mk->name);
            o->setProperty ("visible", mk->isVisible());
            o->setProperty ("hearsNothing", mk->hearsArea.isEmpty() ? String() : mk->hearsWords);
            o->setProperty ("mixLink", mk->mixLink.isVisible() ? words::mixLink : String());
            o->setProperty ("mixLinkHelp", mk->mixLink.getProperties()[ui::helpTextId].toString());
            o->setProperty ("mixLinkWarn", false);   // (never orange: the "No headphones chosen" line is the one warning)
            o->setProperty ("mixLinkRect", rectIn (*mk, mk->mixLink.getBounds(), *window));
            // (the room the name has in the header, and what it needs: from after the stripe and grip to short of the link or +)
            o->setProperty ("nameRoom", jmin (mk->linksFrom(), mk->getWidth() - 9) - 4 - 11);
            o->setProperty ("gearLink", mk->gearLink.isVisible());
            o->setProperty ("gearLinkHelp", mk->gearLink.getProperties()[ui::helpTextId].toString());
            o->setProperty ("soundLinkHelp", mk->soundLink.getProperties()[ui::helpTextId].toString());
            o->setProperty ("hearsHelp", mk->hearsNothing ? mk->hearsHelp : String());
            o->setProperty ("nameWidth", GlyphArrangement::getStringWidthInt (ui::heading(), mk->name));

            o->setProperty ("rect", rectIn (*mk, mk->getLocalBounds(), *window));
            o->setProperty ("outside", mk->outside ? words::notInRoom : String());
            o->setProperty ("outsideRect", rectIn (*mk, mk->outsideArea, *window));
            o->setProperty ("noMix", ! mk->noMixArea.isEmpty());
            o->setProperty ("pointed", pointedOwner == mk->ownerId);

            if (auto* owner = engine.find (mk->ownerId))
                o->setProperty ("station", owner->station);
            Array<var> rows;

            for (auto& r : mk->rows)
            {
                auto* ro = new DynamicObject();
                const auto& st = *r.strip;
                ro->setProperty ("id", r.id);
                ro->setProperty ("name", st.name);
                ro->setProperty ("live", st.live == ChannelStrip::Live::on ? "on" : st.live == ChannelStrip::Live::hollow ? "hollow" : "none");
                ro->setProperty ("liveEnabled", st.liveEnabled);
                ro->setProperty ("liveHelp", st.liveHelp);
                ro->setProperty ("standby", st.standby);
                ro->setProperty ("muted", st.quiet);
                ro->setProperty ("fader", st.hasFader ? var (st.fader()) : var());
                ro->setProperty ("selected", st.selected);
                ro->setProperty ("records", engine.find (r.id) != nullptr && engine.studio().wouldRecordInBandTake (engine.find (r.id)->uid));
                ro->setProperty ("line", r.line);
                ro->setProperty ("lineLink", r.mixMute);   // ("Muted in your mix", in mute blue: a link to their mix)
                ro->setProperty ("meterHelp", st.meterHelp);
                ro->setProperty ("help", st.plateHelp);
                ro->setProperty ("dot", r.dot.isTransparent() ? String() : r.dot == ui::bad ? String ("red") : r.dot == ui::text3 ? String ("grey") : String ("orange"));
                StringArray letters;

                for (const auto& l : st.letters)
                    letters.add (l.letter + (l.state == ChannelStrip::Letter::off ? ":off" : ":on"));

                ro->setProperty ("letters", letters.joinIntoString (" "));
                ro->setProperty ("wash", ! st.wash.isTransparent());
                ro->setProperty ("rect", rectIn (st, st.getLocalBounds(), *window));

                if (st.hasFader)
                    ro->setProperty ("faderRect", rectIn (st, st.faderBounds(), *window));

                rows.add (var (ro));
            }

            o->setProperty ("rows", rows);
            o->setProperty ("help", mk->markerHelpText());   // (the help line over the marker's header)
            list.add (var (o));
        }

        root->setProperty ("markers", list);
        {
            // the band strip (P3): where it is, its entries in order, how far it is scrolled, its edge buttons
            auto* so = new DynamicObject();
            so->setProperty ("rect", rectIn (*strip, strip->getLocalBounds(), *window));
            so->setProperty ("entry", stripEntry);
            so->setProperty ("content", stripContent);
            so->setProperty ("scroll", stripScroll);
            so->setProperty ("divider", strip->dividerX);
            so->setProperty ("hiddenLeft", strip->hiddenLeft);
            so->setProperty ("hiddenRight", strip->hiddenRight);
            so->setProperty ("leftDot", strip->leftDot.isTransparent() ? String() : strip->leftDot == ui::bad ? String ("red") : String ("orange"));
            so->setProperty ("rightDot", strip->rightDot.isTransparent() ? String() : strip->rightDot == ui::bad ? String ("red") : String ("orange"));
            so->setProperty ("leftRect", rectIn (strip->left, strip->left.getLocalBounds(), *window));
            so->setProperty ("rightRect", rectIn (strip->right, strip->right.getLocalBounds(), *window));
            so->setProperty ("rightHelp", strip->right.getProperties()[ui::helpNameId].toString() + " " + strip->right.getProperties()[ui::helpTextId].toString());
            Array<var> order;

            for (auto* mk : stripOrder())
                order.add (mk->ownerId);

            so->setProperty ("order", order);
            root->setProperty ("strip", var (so));
        }
        root->setProperty ("photoreal", room.photoreal());

        if (! room.photoreal())   // the plain room's words (docs/cleanup-old-stage.md 2)
        {
            auto* plain = new DynamicObject();
            plain->setProperty ("title", RoomComponent::plainTitle());
            plain->setProperty ("text", RoomComponent::plainText());
            root->setProperty ("roomPlain", var (plain));
        }

        root->setProperty ("artFolder", stage::artFolder (stage::Room::live, engine.room().roomId).getFullPathName());
        root->setProperty ("roomShown", room.roomShown());   // the room whose pictures the Stage read last (U1)
        root->setProperty ("picker", roomPicker->describe());
        {
            auto* po = new DynamicObject();   // the room's plate (Design/09-rooms.md R3)
            po->setProperty ("shown", plate->isVisible());
            po->setProperty ("name", plateName);
            po->setProperty ("count", plateCount);
            po->setProperty ("change", words::changeRoomDots);
            po->setProperty ("enabled", ! recordingNow());
            po->setProperty ("helpName", plate->getProperties()[ui::helpNameId].toString());
            po->setProperty ("help", plate->getProperties()[ui::helpTextId].toString());
            po->setProperty ("voiceOver", plate->getTitle());
            po->setProperty ("rect", rectIn (*plate, plate->getLocalBounds(), *window));
            root->setProperty ("plate", var (po));
            auto* no = new DynamicObject();   // a scene refused for the room (R5)
            no->setProperty ("shown", refusedNotice->isVisible());
            no->setProperty ("text", refusedNotice->text);
            no->setProperty ("button", refusedNotice->move.getButtonText());
            no->setProperty ("buttonHelp", refusedNotice->move.getProperties()[ui::helpTextId].toString());
            no->setProperty ("rect", rectIn (*refusedNotice, refusedNotice->getLocalBounds(), *window));
            root->setProperty ("refusedNotice", var (no));
            root->setProperty ("saidStays", saidStays);
        }
        root->setProperty ("roomView", room.describe());
        File (w.joinIntoString (" ", 1).unquoted()).replaceWithText (JSON::toString (var (root)));
    }
    else
    {
        return "unknown: stagetab " + w.joinIntoString (" ") + "\n";
    }

    update();
    return {};
}
