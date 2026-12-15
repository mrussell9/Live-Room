#include "StagePanel.h"
#include "AmpPage.h"
#include "PlayerScreen.h"
#include "PluginEmbedTrial.h"
#include "StageArt.h"
#include "Studio/Studio.h"
#include "Studio/Project.h"
#include "PluginParameters.h"
#include "Presets.h"
#include "Art.h"
#include "StageLiveView.h"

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
// (Player settings open: "Their settings are at the right"; closed, nothing is at the right: the click opens it)
String markerHelp (int n, bool settingsOpen, bool screens)
{
    if (screens)
        return String (n) + (n == 1 ? " instrument" : " instruments") + dot + "Click: their gear" + dot + "Double-click: their sound";

    return String (n) + (n == 1 ? " instrument" : " instruments") + dot + (settingsOpen ? "Click: select" + dot + "Their settings are at the right" : String ("Click to open their settings"));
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
String deviceAway (const String& device)     { return device + " not connected"; }
const String deviceAwayHelp = "It plays again as soon as the device is back." + dot + fixIt;
String loadingSound (const String& plugin)   { return "Loading " + plugin + "..."; }
/** The help line under a player's screen, built from what the back button says (the beginner-advocate's U2, 2026-12-11). */
String backHelp (const String& back, bool toGear, bool toStudio)
{
    return "Click " + back + ", top left, to go back to " + (toGear ? "the equipment room" : toStudio ? "the song" : "the band") + ", or press Escape";
}
const String recordsHere = "Superior Drummer's own record button does not record the band. To record the band: Record take, top right";
const String openHelp = "Click a player: their gear. Double-click: their sound. Drag a player to move them.";
const String thenRight = "Click: their sound, where it can be loaded again";
const String loadingHelp = "The plugin is being loaded; it sounds as soon as it is ready.";
String failedHelp (const String& why)        { return why + dot + fixIt; }
const String noSound = "No sound chosen";
const String noSoundHelp = "Nothing makes this one's sound yet." + dot + "Click: choose a plugin";
// while a take is recorded: the live instruments left out of it, kept on screen until Stop
// "Not being recorded: Yash's vocals (no input chosen), Mason's drums (electronic kit not chosen)."
// (who is left out is Studio's rule, wouldRecordInBandTake; the reason is the row's own line, Studio's notChosen)
String leftOut (const String& player, const String& instrument, const String& why)   { return player + "'s " + instrument.toLowerCase() + " (" + why.toLowerCase() + ")"; }
String unrecorded (const StringArray& who)   { return "Not being recorded: " + who.joinIntoString (", ") + "."; }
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

// the Add player sheet
const String sheetTitle = "Add player";
const String savedPlayers = "Saved players";
const String savedHelp = "Click: add them as they were saved, with their instruments, plugins and settings.";
const String forget = "Forget";
String forgetTitle (const String& name)        { return "Forget " + name + "?"; }
const String forgetText = "The saved copy is deleted. This can't be undone.";
const String newPlayer = "New player";
const String tileHelp = "Click: a new player who plays this" + dot + "Double-click: add them at once";
const String nameLabel = "Name";
const String inputLabel = "Input";
const String later = "Choose later";
const String soundLabel = "Sound";
const String noSoundChoice = "No sound for now";
const String keysChooseLater = "Choose later";   // (Keys' first choice: Live Room has no keyboard sound of its own; owner, 2026-12-09)
const String noKeysSound = "Live Room has no keyboard sound of its own yet. Choose a keyboard plugin in their gear.";
const String hearsLabel = "Headphones";   // (the sheet's word; on the Mixes tab the menu is Hears through)
const String chooseInput = "Choose an input", chooseKeyboard = "Choose your keyboard", chooseKit = "Choose your electronic kit", chooseMidi = "Choose a MIDI device";
const String hearsHelp = "The headphone output this player's own mix plays from.";
const String showCode = "Show the code for their phone (their own mix)";
const String showCodeHelp = "Opens Room and phones, so the player can scan the code and get their own mix on their phone.";
String addName (const String& name)            { return "Add " + name; }
const String addNameHelp = "Adds the player with these choices; all of them can be changed later in Player settings." + dot + "Return";
const String cancelHelp = "Closes this without adding anyone." + dot + "Escape";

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

// Player settings (the panel at the right)
const String inspectorName = "Player settings";
String inspectorHelp (const String& player)
{
    return "How " + (player.isNotEmpty() ? player : String ("the player")) + " is set up: their instruments, inputs and sounds. Levels and headphones are on the Mixes tab.";
}
const String closeName = "Close Player settings";
const String closeHelpScreen = "The player's sound stays open. Player settings, top right, opens it again.";
const String closeHelp = "Gives the room the whole width. Click a player to open it again." + dot + "Escape" + dot + "A click on empty floor does the same";
const String stateLabel = "State";
const String stateHelp = "Live: the instrument being played now. Standby: loaded but silent." + dot + "Click: choose";
const String live = "live", standby = "standby";
const String liveChoice = "Live", standbyChoice = "Standby";
const String makeLive = "make it live (the player's others go to standby)", toStandby = "put it on standby";
const String micAlwaysLive = "Microphones and audio sources are always live; M on the marker silences them.";
const String playerLabel = "Player";
const String playerNameHelp = "The player's name, on their phone and in the Mixes tab." + dot + "Click: rename";
const String instrumentLabel = "Instrument";
// where the player stands (Design/03-stage.md P5, P6): only the picture
const String standsAtLabel = "Stands at";
String standsAtHelp (const String& player)
{
    return "Where " + player + " stands in the room. Left and right are as you see the band in the live room. Only the picture: nothing about the sound changes." + dot + "Click: choose a place, or swap with someone";
}
const String notInRoom = "Not in the room";
// (a drummer stands only at the riser, anyone else at any floor place: the room's places have no kinds on screen, Q1)
String allTaken (bool drummer)                { return drummer ? "the drum riser is taken." : "every place is taken."; }
String notInRoomNote (bool drummer, const String& player)
{
    return allTaken (drummer).replaceSection (0, 1, drummer ? "T" : "E") + " " + player + " still plays, hears and records as normal.";
}
const String placeFree = "free";
String placeSwap (const String& other)        { return other + dot.trimEnd() + " swap"; }
String placeRefused (const String& other, const String& plays) { return other + " " + plays; }
String thenNotInRoom (const String& other)    { return other + " will then be not in the room. " + other + " still plays and records as normal."; }
const String soundUnchanged = "Nothing about the sound changes.";
String nowStandsAt (const String& player, const String& place) { return player + " now stands at " + place + "." + dot + "Cmd Z: undo"; }
// the Add player sheet's line (P5): a reading, not a control
const String standsAtColon = "Stands at:";
const String notInRoomColon = "Not in the room:";
const String placeYouClicked = " (the place you clicked)";
// the band strip (P3): a player past the eighth has no mix of their own (maxMixes)
const String noMixLine = "No mix of their own";
String noMixHelp (const String& player)
{
    return "Live Room can carry eight player mixes, and they are all taken. " + player + " hears another player's mix or the Main mix.";
}
// the band strip (P3) and the room's not-in-the-room line (P5)
String notInRoomStripHelp (bool drummer, const String& player)
{
    return notInRoomNote (drummer, player) + dot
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
String notInRoomLine (bool drummer, const String& player)
{
    return " " + allTaken (drummer) + " " + player + " still plays, hears and records as normal.";
}
/** The sheet was opened from a place this player cannot stand at. The place they get follows, in bold. */
String wishRefused (bool riser, const String& player)
{
    return (riser ? String ("The drum riser is for a drummer, so ") : String ("Drummers stand at the drum riser, so ")) + player + " stands at " + (riser ? "" : "the ");
}
const String instrumentNameHelp = "What this instrument is called on the phone and in the Mixes tab. Clear it to go back to the usual name.";
const String addInstrument = "+  Add instrument or microphone";
const String addInstrumentHelp = "Gives this player a microphone, an audio source or another instrument.";
const String inputSection = "Input";
const String inputSectionHelp = "Where this instrument's sound comes in.";
const String sourceLabel = "Source";
const String sourceHelp = "The input on the audio interface it is plugged into, or the MIDI device that plays it." + dot + "Click: choose";
String sourceHelpFor (const String& player, const String& instrument, bool overMidi)
{
    return overMidi ? "The MIDI device " + player + "'s " + instrument.toLowerCase() + " is played from." + dot + "Click: choose"
                    : "Where " + player + "'s " + instrument.toLowerCase() + " plugs in: the number on the interface's front." + dot + "Click: choose";
}
const String everyMidi = "All MIDI devices";
const String midiMonitor = "MIDI monitor...";
const String midiMonitorHelp = "Shows every MIDI message arriving, to check a kit or keyboard is getting through.";
const String kitSection = "Kit setup";
const String kitSectionHelp = "How the drum kit's pads and pedal play Superior Drummer.";
const String drumPads = "Drum pads...";
const String drumPadsHelp = "Choose which sound each pad on your kit plays.";
const String hatPedal = "Hi-hat pedal...";
const String hatPedalHelp = "How far the hi-hat opens as the pedal moves, and what the pedal sends.";
const String pictureSection = "In the room";
const String pictureSectionHelp = "How this instrument looks in the room. Only the picture: the sound is the plugin's.";
const String soundSection = "Sound";
const String soundSectionHelp = "The plugin that makes this instrument's sound.";
const String pluginLabel = "Plugin";
const String pluginHelp = "The amp, effect or instrument plugin it plays through." + dot + "Click: choose";
const String windowLabel = "Window";
const String openWindow = "Open plugin window";
const String noWindow = "No plugin window";
const String openWindowHelp = "Opens the plugin's own window, with all its controls." + dot + "Cmd Return";
const String presetName = "Preset";
const String presetHelp = "The plugin's preset or kit, as Live Room last read it. Change it in the plugin's window.";
const String ampLabel = "Amp shown";
const String ampHelp = "Which amp stands in the room for this instrument. Only the picture; the sound is the plugin's. The room shows the amp of the instrument that is live." + dot + "Click: choose";
const String noAmpShown = "None";   // (the reason is in its help: the full line did not fit the row)
const String noAmpShownHelp = "This sound has no amp, so no amp stands at this place.";
// an instrument the player's place has no spot for (P7): said only here, in Player settings
const String notShownName = "Not shown in the room";
String notShown (const String& why, bool standby)   { return "Not shown in the live room: " + why + (standby ? "" : " It plays and records as normal."); }
const String riserShows = "the drum riser shows only a kit and a microphone.";
const String keysOrGuitar = "a place shows a keyboard or a guitar with its amp, not both.";
const String onStandby = "it is on standby. Only what is live is shown there.";
const String oneMic = "there is one microphone, and another of theirs has it.";
const String notShownHelp = "Only the picture: it plays, is heard and records as normal.";
const String matchesPlugin = "Matches the plugin";
const String nowhereYet = "No headphones chosen";
const String everyOutputInUse = "Every headphone output is in use.";
const String savePlayer = "Keep a copy for later";   // (was "Save player": changes are kept by themselves; the owner's word of 2026-12-11)
const String saveAgain = "Keep a new copy for later";
const String savePlayerHelp = "Puts this player, with all their gear and sounds, in Add player's list, to add back later. A new copy replaces the old one. Your changes are kept by themselves: you never need this to keep them.";
String saved (const String& player)          { return "A copy of " + player + " is in Add player's list, to add back later."; }
const String remove = "Remove...";
const String removeHelp = "Removes this instrument or the whole player. Asks first.";
String removeInstrument (const String& instrument) { return "Remove " + instrument; }
String removePlayer (const String& player)   { return "Remove " + player + " (the whole player)"; }
String removeTitle (const String& what)      { return "Remove " + what + "?"; }
const String removePlayerText = "This can't be undone. Keep a copy first to add them back later.";
const String removeButton = "Remove";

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
        g.drawText ("bpm", r.removeFromRight (24), Justification::centredRight, false);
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

    String markerHelpText() const   { return words::markerHelp ((int) rows.size(), panel.settingsWanted(), panel.screens); }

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
                return panel.screens ? void() : panel.select (r.id);   // (with a player's screen: on mouse-up, with the fix)

        panel.screens ? panel.openPlayerScreen (ownerId) : panel.select (ownerId);
    }

    void mouseDoubleClick (const MouseEvent& e) override
    {
        for (const auto& r : rows)   // (a warning's click went to its fix)
            if (r.lineArea.contains (e.getPosition()))
                return;

        if (panel.screens && ! e.mods.isPopupMenu() && ! hearsArea.contains (e.getPosition()) && ! outsideArea.contains (e.getPosition()))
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
    the room"; on a row of its own, where the sound plays through when that is the Mac's own speakers or nothing. */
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
/** The Add player sheet (spec section 7): saved players and six tiles at the left, the new player's name,
    input, sound and headphone output at the right; every field has a default, so a tile and Return is as fast
    as the old menu. It covers the Stage while it is open (a dark backdrop with the card at the top). */
class StagePanel::AddSheet final : public Component
{
public:
    struct Tile { InstrumentType type; bool acoustic; String label; };

    explicit AddSheet (StagePanel& p)  : panel (p)
    {
        setWantsKeyboardFocus (true);
        tiles = { { InstrumentType::drums, false, "Drums" }, { InstrumentType::guitar, false, "Electric" }, { InstrumentType::guitar, true, "Acoustic" },
                  { InstrumentType::bass, false, "Bass" }, { InstrumentType::keys, false, "Keys" }, { InstrumentType::vocals, false, "Vocals" } };
        saved = panel.engine.savedMembers();

        addAndMakeVisible (name);
        name.setFont (ui::body());
        name.setIndents (6, 0);
        name.setJustification (Justification::centredLeft);
        name.setColour (TextEditor::backgroundColourId, ui::well);
        name.setColour (TextEditor::outlineColourId, ui::line);
        name.setColour (TextEditor::focusedOutlineColourId, ui::sel);
        name.onTextChange = [this] { add.setButtonText (words::addName (typedName())); resized(); repaint(); panel.lightAddPlaces(); };
        name.onReturnKey = [this] { addNow(); };
        name.onEscapeKey = [this] { close(); };
        ui::setHelp (name, words::nameLabel, words::playerNameHelp);

        for (auto* box : { &input, &sound, &hears })
            addAndMakeVisible (box);

        ui::setHelp (input, words::inputLabel, words::sourceHelp);
        ui::setHelp (sound, words::soundLabel, words::pluginHelp);
        ui::setHelp (hears, words::hearsLabel, words::hearsHelp);
        sound.onChange = [this] { fillInputs(); resized(); repaint(); };

        addAndMakeVisible (code);
        code.setButtonText (words::showCode);
        code.setWantsKeyboardFocus (false);
        ui::setHelp (code, words::showCode, words::showCodeHelp);

        for (auto* b : { &cancel, &add })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }

        ui::setStyle (add, "primary");
        ui::setStyle (cancel, "ghost");
        ui::setHelp (add, words::sheetTitle, words::addNameHelp);
        ui::setHelp (cancel, words::cancel, words::cancelHelp);
        cancel.onClick = [this] { close(); };
        add.onClick = [this] { addNow(); };
        choose (1);
    }

    String typedName() const
    {
        const auto t = name.getText().trim();
        return t.isNotEmpty() ? t : suggested;
    }

    /** A tile was chosen: the name, sound, input and output fill in with their defaults. */
    void choose (int tile)
    {
        chosen = jlimit (0, (int) tiles.size() - 1, tile);
        const auto& t = tiles[(size_t) chosen];
        auto count = 1;

        for (auto* m : panel.engine.members)
            count += m->ownerId == 0 && m->type == t.type ? 1 : 0;

        suggested = defaultMemberName (t.type) + (count > 1 ? " " + String (count) : String());
        name.setText (suggested, false);
        add.setButtonText (words::addName (suggested));

        // the sound: the first plugin made for this instrument, if there is one
        int madeFor = 0;
        plugins = panel.engine.pluginChoices (t.type, &madeFor);
        sound.clear (dontSendNotification);
        sound.addItem (t.type == InstrumentType::keys ? words::keysChooseLater : words::noSoundChoice, 1);

        for (int i = 0; i < plugins.size(); ++i)
            sound.addItem (plugins.getReference (i).name, i + 2);

        // keys never default to a drum plugin (owner, 2026-12-09): Choose later, and the strip's "No sound chosen" takes
        // over; Superior Drummer stays in the menu (pads from a keyboard still play it)
        sound.setSelectedId (madeFor > 0 && t.type != InstrumentType::vocals && t.type != InstrumentType::keys ? 2 : 1, dontSendNotification);
        fillInputs();

        // the headphones: the first stereo output no one's mix plays from yet ("Nowhere yet" says so when there is none)
        hears.clear (dontSendNotification);
        auto first = -1;
        auto anyFree = false;
        const auto outputs = panel.engine.outputChoices();
        const auto channels = [] (int code) { const auto c = Engine::firstChannelOf (code); return Range<int> (c, c + (Engine::isStereoOutput (code) ? 2 : 1)); };

        for (const auto out : outputs)
        {
            // (free: none of its channels is the Main mix's or any player's mix's)
            auto used = panel.engine.mainOutput >= 0 && channels (out).intersects (channels (panel.engine.mainOutput));

            for (auto* m : panel.engine.members)
                used = used || (m->ownerId == 0 && m->mixOutput >= 0 && channels (out).intersects (channels (m->mixOutput)));

            anyFree = anyFree || ! used;

            if (first < 0 && ! used && Engine::isStereoOutput (out))
                first = out;
        }

        hears.addItem (words::nowhereYet, 1);
        hearsFull = ! anyFree;

        for (const auto out : outputs)
            hears.addItem (Engine::outputName (out), out + 2);

        hears.setSelectedId (first >= 0 ? first + 2 : 1, dontSendNotification);
        resized();
        repaint();
        panel.lightAddPlaces();
    }

    /** Opened from a free place (P4): the tile for the place's kind, and that place wished for. */
    void openFor (const String& place)
    {
        if (auto* station = stage::plan().find (place))
        {
            wish = place;
            choose (station->isRiser() ? 0 : 1);   // (a floor place takes anyone but a drummer: the first such tile, as the sheet itself opens)
        }
    }

    stage::Kind chosenKind() const
    {
        const auto type = tiles[(size_t) chosen].type;
        return type == InstrumentType::drums ? stage::Kind::drum : type == InstrumentType::keys ? stage::Kind::keys
             : type == InstrumentType::vocals ? stage::Kind::vocal : stage::Kind::stringed;
    }

    /** The line at the bottom of the right column (P5): where the player will stand, as the engine would seat them now.
        Parts in bold are marked. A reading, not a control: Stands at in Player settings is where a place is chosen. */
    struct Part { String text; bool bold; };
    std::vector<Part> placeLine() const
    {
        const auto& t = tiles[(size_t) chosen];
        const auto who = typedName();
        const auto place = panel.engine.wouldStandAt (t.type, wish);
        const auto kind = t.type == InstrumentType::drums ? stage::Kind::drum : t.type == InstrumentType::keys ? stage::Kind::keys
                        : t.type == InstrumentType::vocals ? stage::Kind::vocal : stage::Kind::stringed;

        if (place.isEmpty())
            return { { words::notInRoomColon, true }, { words::notInRoomLine (kind == stage::Kind::drum, who), false } };

        if (wish.isNotEmpty() && place == wish)
            return { { words::standsAtColon, true }, { " " + Engine::placeName (place) + words::placeYouClicked, false } };

        if (auto* wanted = stage::plan().find (wish); wanted != nullptr && ! stage::accepts (*wanted, kind))
            return { { words::wishRefused (wanted->isRiser(), who), false }, { Engine::placeName (place), true }, { ".", false } };

        return { { words::standsAtColon, true }, { " " + Engine::placeName (place), false } };
    }

    String placeLineText() const
    {
        String text;

        for (auto& part : placeLine())
            text << part.text;

        return text;
    }

    Rectangle<int> placeLineArea() const
    {
        return card().withTrimmedLeft (330).reduced (16, 0).removeFromBottom (52 + 50).withTrimmedBottom (52 + 6);
    }

    bool overMidi() const
    {
        const auto i = sound.getSelectedId() - 2;
        return isPositiveAndBelow (i, plugins.size()) && plugins.getReference (i).isInstrument;
    }

    void fillInputs()
    {
        // nothing is chosen at first and Add does not wait for it: the new player's screen says what is missing (S8)
        const auto type = tiles[(size_t) chosen].type;
        input.clear (dontSendNotification);
        input.setTextWhenNothingSelected (! overMidi() ? words::chooseInput : type == InstrumentType::keys ? words::chooseKeyboard : type == InstrumentType::drums ? words::chooseKit : words::chooseMidi);

        if (overMidi())
        {
            midi = panel.engine.midiInputNames();

            if (midi.size() >= 2)
                input.addItem (words::everyMidi, 2);

            for (int i = 0; i < midi.size(); ++i)
                input.addItem (midi[i], 100 + i);

            input.addItem (words::later, 1);
            input.setSelectedId (midi.size() == 1 ? 100 : midi.size() >= 2 ? 2 : 0, dontSendNotification);
        }
        else
        {
            const auto names = panel.engine.inputChannelNames();

            for (int i = 0; i < names.size(); ++i)
                input.addItem (names[i], 1000 + i);

            input.addItem (words::later, 1);
            input.setSelectedId (0, dontSendNotification);
        }
    }

    void addNow()
    {
        auto& engine = panel.engine;

        if (engine.studio().isRecording())
            return panel.say (words::notWhileRecording);

        const auto& t = tiles[(size_t) chosen];
        auto& m = engine.addMember (t.type, t.acoustic);
        m.name = typedName();

        if (wish.isNotEmpty())
            engine.standAtIfFree (m, wish);

        if (const auto i = sound.getSelectedId() - 2; isPositiveAndBelow (i, plugins.size()))
            engine.choosePlugin (m, &plugins.getReference (i));

        if (const auto in = input.getSelectedId(); in >= 1000)     engine.setInput (m, in - 1000);
        else if (in >= 100)                                       engine.setMidiInput (m, midi[in - 100]);
        else if (in == 2)                                         engine.setMidiInput (m, Member::everyMidiDevice);

        if (hears.getSelectedId() >= 2)
            engine.setMixOutput (m, hears.getSelectedId() - 2);

        engine.touch();
        finish (m.id, code.getToggleState());
    }

    void addSaved (int index)
    {
        if (! isPositiveAndBelow (index, saved.size()))
            return;

        if (auto* m = panel.engine.addSavedMember (saved.getReference (index).uid))
            finish (m->id, false);
    }

    void finish (int id, bool showPhones)
    {
        // (closed a moment later: this may be inside a click or key of its own)
        setVisible (false);
        MessageManager::callAsync ([safe = SafePointer<StagePanel> (&panel), id, showPhones]
        {
            if (safe == nullptr)
                return;

            safe->closeAddSheet();
            safe->added (id);

            if (showPhones && safe->onShowPhones != nullptr)
                safe->onShowPhones();
        });
    }

    void close()
    {
        setVisible (false);
        MessageManager::callAsync ([safe = SafePointer<StagePanel> (&panel)] { if (safe != nullptr) safe->closeAddSheet(); });
    }

    // --- where things are
    Rectangle<int> card() const
    {
        // as tall as the tiles (and the saved players above them) need, and never shorter than the fields
        const auto tall = jmax (370 + 48, 54 + (saved.isEmpty() ? 0 : jmin (5, saved.size()) * 26 + 34) + 22 + 2 * 98 + 20 + 52);   // (48: the place line, P5)
        auto c = Rectangle<int> (680, tall).withCentre ({ getWidth() / 2, 0 }).withY (12);

        // opened from a place (P4): the card stands to the other side, so the lit place stays in sight (beginner-advocate S2)
        if (wish.isNotEmpty() && getWidth() >= 680 + 2 * 16 + 160)
            if (const auto at = panel.room.placePoint (wish))
            {
                const auto x = getLocalPoint (&panel.room, at->toInt()).x;
                c.setX (x < getWidth() / 2 ? getWidth() - 680 - 16 : 16);
            }

        return c;
    }
    Rectangle<int> savedRow (int i) const   { return { card().getX() + 16, card().getY() + 74 + i * 26, 290, 26 }; }
    Rectangle<int> forgetArea (int i) const { return savedRow (i).removeFromRight (56).reduced (2, 3); }
    int tilesTop() const                    { return 12 + 54 + (saved.isEmpty() ? 0 : jmin (5, saved.size()) * 26 + 34); }
    Rectangle<int> tileArea (int i) const   { return { card().getX() + 16 + (i % 3) * 98, tilesTop() + 22 + (i / 3) * 98, 92, 92 }; }

    void resized() override
    {
        auto right = card().withTrimmedLeft (330).reduced (16, 0).withTrimmedTop (54);
        const auto field = [&right] (Component& c)
        {
            right.removeFromTop (18);
            c.setBounds (right.removeFromTop (ui::controlHeight));
            right.removeFromTop (12);
        };
        field (name);
        field (input);
        field (sound);

        if (keysNote())   // (under Sound, two grey lines: the fields below move down)
            right.removeFromTop (32);

        field (hears);

        if (hearsFull)   // (the reason on its own line, under the menu: "every headphone output is in use")
            right.removeFromTop (8);

        code.setBounds (right.removeFromTop (24));

        auto foot = card().removeFromBottom (52).reduced (16, 12);
        add.setBounds (foot.removeFromRight (jmax (120, GlyphArrangement::getStringWidthInt (ui::body(), add.getButtonText()) + 32)));
        foot.removeFromRight (8);
        cancel.setBounds (foot.removeFromRight (80));
    }

    void paint (Graphics& g) override
    {
        g.fillAll (Colours::black.withAlpha (0.45f));
        const auto c = card();
        g.setColour (ui::bg2);
        g.fillRoundedRectangle (c.toFloat(), ui::cornerLarge);
        g.setColour (ui::lineDark);
        g.drawRoundedRectangle (c.toFloat(), ui::cornerLarge, 1.0f);
        g.fillRect (c.getX() + 322, c.getY() + 50, 1, c.getHeight() - 110);
        g.fillRect (c.getX(), c.getBottom() - 52, c.getWidth(), 1);

        g.setColour (ui::text1);
        g.setFont (ui::title());
        g.drawText (words::sheetTitle, c.withHeight (44).reduced (16, 0), Justification::centredLeft);

        // the saved players
        if (! saved.isEmpty())
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawText (words::savedPlayers, savedRow (0).translated (0, -20).withHeight (18), Justification::centredLeft);

            for (int i = 0; i < jmin (5, saved.size()); ++i)
            {
                const auto row = savedRow (i);

                if (i == overSaved)
                {
                    g.setColour (ui::bg4);
                    g.fillRect (row);
                    g.setColour (overForget ? ui::bad : ui::text2);
                    g.setFont (ui::small());
                    g.drawText (words::forget, forgetArea (i), Justification::centred);
                }

                const auto& sm = saved.getReference (i);
                const auto text = row.reduced (6, 0).withTrimmedRight (60);
                g.setColour (ui::text1);
                g.setFont (ui::body());
                g.drawText (sm.name, text, Justification::centredLeft, true);
                g.setColour (ui::text3);
                g.setFont (ui::small());
                g.drawText (sm.summary, text.withTrimmedLeft (GlyphArrangement::getStringWidthInt (ui::body(), sm.name) + 8), Justification::centredLeft, true);
            }
        }

        // the six tiles
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (words::newPlayer, Rectangle<int> (c.getX() + 16, tilesTop(), 280, 18), Justification::centredLeft);

        for (int i = 0; i < (int) tiles.size(); ++i)
        {
            const auto area = tileArea (i);
            const auto on = i == chosen;
            g.setColour (on ? ui::selRow : i == overTile ? ui::bg4 : ui::bg3);
            g.fillRoundedRectangle (area.toFloat(), ui::corner);
            g.setColour (on ? ui::sel : ui::line);
            g.drawRoundedRectangle (area.toFloat().reduced (0.5f), ui::corner, on ? 1.5f : 1.0f);
            const auto& t = tiles[(size_t) i];
            const auto& picture = art::sprite (t.type, t.acoustic ? acousticModel : 0).image;

            if (picture.isValid())
                g.drawImage (picture, area.reduced (10, 6).withTrimmedBottom (18).toFloat(), RectanglePlacement::centred);

            g.setColour (on ? ui::text1 : ui::text2);
            g.setFont (ui::small());
            g.drawText (t.label, area.withTrimmedTop (area.getHeight() - 20), Justification::centred);
        }

        // the captions over the fields
        g.setColour (ui::text3);
        g.setFont (ui::small());
        const std::pair<Component*, String> captions[] { { &name, words::nameLabel }, { &input, words::inputLabel }, { &sound, words::soundLabel }, { &hears, words::hearsLabel } };

        for (const auto& [field, label] : captions)
            g.drawText (label, field->getBounds().translated (0, -17).withHeight (15), Justification::centredLeft);

        if (keysNote())
            g.drawFittedText (words::noKeysSound, sound.getBounds().withY (sound.getBottom() + 2).withHeight (32), Justification::topLeft, 2, 1.0f);

        if (hearsFull && hears.getSelectedId() == 1)
            g.drawText (words::everyOutputInUse, hears.getBounds().withY (hears.getBottom() + 2).withHeight (15), Justification::centredLeft);

        // where they will stand (P5): text-2, no dot, no orange, even when they will not be in the room
        AttributedString line;
        line.setWordWrap (AttributedString::byWord);
        line.setJustification (Justification::bottomLeft);

        for (auto& part : placeLine())
            line.append (part.text, part.bold ? ui::small().boldened() : ui::small(), ui::text2);

        line.draw (g, placeLineArea().toFloat());
    }

    void mouseMove (const MouseEvent& e) override
    {
        overSaved = overTile = -1;
        overForget = false;

        for (int i = 0; i < jmin (5, saved.size()); ++i)
            if (savedRow (i).contains (e.getPosition()))
            {
                overSaved = i;
                overForget = forgetArea (i).contains (e.getPosition());
                ui::setHelp (*this, saved.getReference (i).name, words::savedHelp);
            }

        for (int i = 0; i < (int) tiles.size(); ++i)
            if (tileArea (i).contains (e.getPosition()))
            {
                overTile = i;
                ui::setHelp (*this, tiles[(size_t) i].label, words::tileHelp);
            }

        repaint();
    }

    void mouseUp (const MouseEvent& e) override
    {
        if (! card().contains (e.getPosition()))
            return close();

        for (int i = 0; i < jmin (5, saved.size()); ++i)
            if (savedRow (i).contains (e.getPosition()))
            {
                if (! forgetArea (i).contains (e.getPosition()))
                    return addSaved (i);

                const auto uid = saved.getReference (i).uid;
                confirm (panel, words::forgetTitle (saved.getReference (i).name), words::forgetText, words::forget,
                         [safe = SafePointer<AddSheet> (this), uid]
                         {
                             if (safe == nullptr)
                                 return;

                             safe->panel.engine.forgetSavedMember (uid);
                             safe->saved = safe->panel.engine.savedMembers();
                             safe->repaint();
                         });
                return;
            }

        for (int i = 0; i < (int) tiles.size(); ++i)
            if (tileArea (i).contains (e.getPosition()))
            {
                choose (i);

                if (e.getNumberOfClicks() >= 2)
                    addNow();

                return;
            }
    }

    bool keyPressed (const KeyPress& key) override
    {
        if (key.isKeyCode (KeyPress::escapeKey))   { close(); return true; }
        if (key.isKeyCode (KeyPress::returnKey))   { addNow(); return true; }
        return true;   // (nothing else reaches the Stage behind it)
    }

    StagePanel& panel;
    bool hearsFull = false;            // every headphone output is used (said under Hears through)
    bool keysNote() const              { return chosen >= 0 && chosen < (int) tiles.size() && tiles[(size_t) chosen].type == InstrumentType::keys && sound.getSelectedId() == 1; }
    String wish;                       // opened from a free place: that place (P4); empty from the toolbar or the menu
    std::vector<Tile> tiles;
    Array<Engine::SavedMember> saved;
    Array<PluginDescription> plugins;
    StringArray midi;
    int chosen = 1, overSaved = -1, overTile = -1;
    bool overForget = false;
    String suggested;
    TextEditor name;
    ComboBox input, sound, hears;
    ToggleButton code;
    TextButton cancel { words::cancel }, add { words::addPlayer };
};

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
/** PLAYER SETTINGS at the right (Design/03-stage.md section 5): the one place a player is set up. Shown whenever
    the band has players, with one of them always selected. Top to bottom: its header, the player's name, their
    instruments as a list (state in words, a dot for a warning; live and mute are switched on the marker), the
    instrument's name, then its sections (an InspectorList: State, Input, Kit setup, Sound), and a footer that
    does not scroll. No level, mix, output or click: those are the Mixes tab's. */
class StagePanel::Inspector final : public Component
{
public:
    static constexpr int headerHeight = 22, listRowHeight = 22;

    explicit Inspector (StagePanel& p)  : panel (p)
    {
        for (auto* field : { &playerName, &instrumentName })
        {
            addAndMakeVisible (field);
            field->setFont (ui::body());
            field->setIndents (6, 0);
            field->setJustification (Justification::centredLeft);
            field->setColour (TextEditor::backgroundColourId, ui::well);
            field->setColour (TextEditor::outlineColourId, ui::line);
            field->setColour (TextEditor::focusedOutlineColourId, ui::sel);
            field->setColour (TextEditor::textColourId, ui::text1);
            field->setSelectAllWhenFocused (true);
            field->onEscapeKey = [this, field]
            {
                // the name it had, put back here (the refresh refills only a field without the focus, and where the
                // focus goes next is the window's to say: with the window key it could come straight back)
                escaped = true;
                auto* m = panel.engine.find (panel.selectedId);
                auto* o = panel.engine.find (ownerId);

                if (field == &playerName && o != nullptr)
                    playerName.setText (o->name, dontSendNotification);
                else if (field == &instrumentName && m != nullptr)
                    instrumentName.setText (panel.engine.instrumentName (*m), dontSendNotification);

                field->giveAwayKeyboardFocus();
                escaped = false;
                panel.refresh();
            };
        }

        ui::setHelp (*this, words::inspectorName, words::inspectorHelp ({}));
        ui::setHelp (playerName, words::playerLabel, words::playerNameHelp);
        ui::setHelp (instrumentName, words::instrumentLabel, words::instrumentNameHelp);
        playerName.onFocusLost = [this] { commitPlayerName(); };
        instrumentName.onFocusLost = [this] { commitInstrumentName(); };
        playerName.onReturnKey = [this] { commitPlayerName(); playerName.giveAwayKeyboardFocus(); };
        instrumentName.onReturnKey = [this] { commitInstrumentName(); instrumentName.giveAwayKeyboardFocus(); };

        // the close button at the header's right: Player settings goes, and the room takes the whole width
        addAndMakeVisible (close);
        close.setMouseCursor (MouseCursor::PointingHandCursor);
        ui::setHelp (close, words::closeName, p.screens ? words::closeHelpScreen : words::closeHelp);
        close.draw = [] (Graphics& g, Drawn& d)
        {
            const auto over = d.isMouseOver();
            auto box = d.getLocalBounds().toFloat().withSizeKeepingCentre (20.0f, 20.0f);

            if (over)
            {
                g.setColour (ui::bg5);
                g.fillRoundedRectangle (box, ui::corner);
            }

            const auto c = box.getCentre();
            const auto r = 4.5f;
            g.setColour (over ? ui::text1 : ui::text2);
            g.drawLine (c.x - r, c.y - r, c.x + r, c.y + r, 1.6f);
            g.drawLine (c.x - r, c.y + r, c.x + r, c.y - r, 1.6f);
        };
        close.onClick = [this] { panel.select (0); };

        // Stands at (P6): a menu button reading the place's name, under the player's name
        addAndMakeVisible (standsAt);
        standsAt.setMouseCursor (MouseCursor::PointingHandCursor);
        standsAt.onClick = [this] { panel.showStandsAtMenu (ownerId, standsAt.getScreenBounds()); };
        standsAt.draw = [this] (Graphics& g, Drawn& d)
        {
            auto* o = panel.engine.find (ownerId);

            if (o == nullptr)
                return;

            const auto area = d.getLocalBounds().toFloat().reduced (0.5f);
            g.setColour (d.isMouseOver() ? ui::bg5 : ui::bg4);
            g.fillRoundedRectangle (area, ui::corner);
            g.setColour (menuOpen ? ui::sel : ui::lineCtl);
            g.drawRoundedRectangle (area, ui::corner, 1.0f);

            // the chevron at the right, as a menu's
            const auto c = Point<float> ((float) d.getWidth() - 9.0f, (float) d.getHeight() * 0.5f);
            Path arrow;
            arrow.addTriangle (c.x - 3.0f, c.y - 1.5f, c.x + 3.0f, c.y - 1.5f, c.x, c.y + 1.5f);
            g.setColour (ui::text3);
            g.fillPath (arrow);

            g.setColour (Engine::notInRoom (*o) ? ui::text2 : ui::text1);
            g.setFont (ui::body());
            g.drawText (panel.standsAtText (*o), d.getLocalBounds().reduced (6, 0).withTrimmedRight (14), Justification::centredLeft, true);
        };

        addAndMakeVisible (add);
        ui::setStyle (add, "flat");
        add.setWantsKeyboardFocus (false);
        ui::setHelp (add, words::addInstrument.fromFirstOccurrenceOf ("  ", false, false), words::addInstrumentHelp);
        add.onClick = [this] { panel.showAttachMenu (ownerId, &add); };

        addAndMakeVisible (list);
        list.strip.hasPlate = false;   // (the names are the fields above it)

        for (auto* b : { &save, &remove })
        {
            addAndMakeVisible (b);
            b->setWantsKeyboardFocus (false);
        }

        ui::setStyle (save, "ghost");
        ui::setStyle (remove, "danger");
        ui::setHelp (save, words::savePlayer, words::savePlayerHelp);
        ui::setHelp (remove, words::remove, words::removeHelp);
        save.onClick = [this]
        {
            if (auto* o = panel.engine.find (ownerId))
            {
                panel.engine.saveMember (ownerId);
                panel.say (words::saved (o->name));
            }
        };
        remove.onClick = [this] { panel.askToRemove (panel.selectedId, &remove); };
    }

    void commitPlayerName()
    {
        if (auto* o = panel.engine.find (ownerId); o != nullptr && ! escaped && playerName.getText().trim() != o->name)
        {
            const auto typed = playerName.getText().trim();
            o->name = typed.isNotEmpty() ? typed : defaultMemberName (o->type);
            panel.engine.touch();
            panel.refresh();
        }
    }

    void commitInstrumentName()
    {
        if (auto* m = panel.engine.find (panel.selectedId); m != nullptr && ! escaped && instrumentName.getText().trim() != panel.engine.instrumentName (*m))
        {
            panel.engine.setInstrumentName (*m, instrumentName.getText().trim());
            panel.refresh();
        }
    }

    /** Puts in the player's instruments as rows (again, if which they are changed). */
    void setPlayer (int newOwnerId)
    {
        String now;
        now << newOwnerId << ":";

        for (auto* m : panel.engine.members)
            if (newOwnerId != 0 && (m->id == newOwnerId || m->ownerId == newOwnerId))
                now << m->id << ",";

        if (now == shownRows)
            return;

        shownRows = now;
        ownerId = newOwnerId;
        rows.clear();
        rowIds.clear();

        for (auto* m : panel.engine.members)
            if (newOwnerId != 0 && (m->id == newOwnerId || m->ownerId == newOwnerId))
            {
                auto* row = rows.add (new Drawn());
                const auto id = m->id;
                rowIds.add (id);
                row->setMouseCursor (MouseCursor::PointingHandCursor);
                row->onClick = [this, id, row]
                {
                    auto* m = panel.engine.find (id);
                    rowClicked (id, m != nullptr && stateArea (*row, *m).contains (row->getMouseXYRelative()));
                };
                row->draw = [this, id] (Graphics& g, Drawn& d) { paintRow (g, d, id); };
                addAndMakeVisible (row);
            }

        resized();
        repaint();
    }

    /** Where a row's state word is drawn (empty for none): the right end of the row. */
    Rectangle<int> stateArea (const Drawn& d, const Member& m) const
    {
        const auto state = panel.listStateWords (m);   // (every row has its word, a microphone's too)
        auto r = d.getLocalBounds().withTrimmedLeft (3).reduced (8, 0);
        return r.removeFromRight (GlyphArrangement::getStringWidthInt (ui::small(), state) + 2).expanded (4, 0);
    }

    /** A click on a row: on its state word, live <-> standby (as State; refused while recording); elsewhere, show it. */
    void rowClicked (int id, bool onWord)
    {
        auto* m = panel.engine.find (id);

        if (m == nullptr)
            return;

        panel.select (id);

        if (onWord && panel.hasState (*m))
            panel.setState (id, m->standby);
    }

    /** One instrument in the list: its stripe, a dot for a warning, its name, and on the right its state in words
        ("live", "standby"), which is a switch: a click on the word changes it. A microphone is always live. */
    void paintRow (Graphics& g, Drawn& d, int id)
    {
        auto* m = panel.engine.find (id);

        if (m == nullptr)
            return;

        const auto selected = id == panel.selectedId;
        auto r = d.getLocalBounds();
        g.setColour (selected ? ui::selRow : d.isMouseOver() ? ui::bg4 : Colours::transparentBlack);
        g.fillRect (r);
        g.setColour (panel.colourOf (*m));
        g.fillRect (r.removeFromLeft (3).reduced (0, 3));
        r = r.reduced (8, 0);

        const auto state = panel.listStateWords (*m);
        const auto switchable = panel.hasState (*m);
        const auto recording = panel.engine.studio().isRecording();
        const auto word = stateArea (d, *m);
        const auto overWord = switchable && ! recording && d.isMouseOver() && word.contains (d.getMouseXYRelative());
        Colour dot;
        const auto problem = panel.soundLine (*m, dot);
        g.setFont (ui::small());
        g.setColour (! switchable ? ui::text3 : recording ? ui::textOff : overWord ? ui::text1 : ui::text2);
        r.removeFromRight (word.getWidth() - 4);
        g.drawText (state, word.reduced (4, 0), Justification::centredRight, false);

        if (overWord)
            g.fillRect (word.reduced (4, 0).withTop (word.getCentreY() + 6).withHeight (1));

        // the warning dot, left of the name (a slot kept for it, so the names line up)
        auto dotSlot = r.removeFromLeft (12);

        if (problem.isNotEmpty() && ! dot.isTransparent())
        {
            g.setColour (m->standby && dot == ui::warn ? ui::text3 : dot);
            g.fillEllipse (dotSlot.toFloat().withSizeKeepingCentre (6.0f, 6.0f).withX ((float) dotSlot.getX()));
        }

        g.setColour (m->standby ? ui::text2 : ui::text1);
        g.setFont (ui::body());
        g.drawText (panel.engine.instrumentName (*m), r.withTrimmedRight (6), Justification::centredLeft, true);

        const auto help = panel.engine.instrumentName (*m);
        const auto text = state.substring (0, 1).toUpperCase() + state.substring (1) + ". "
                        + (problem.isNotEmpty() ? problem + ". " : String())
                        + (! switchable ? words::micAlwaysLive
                           : recording ? words::notWhileRecording
                           : words::dot.trimStart() + " Click " + (m->standby ? words::standby : words::live) + ": " + (m->standby ? words::makeLive : words::toStandby)
                             + words::dot + "Click the name: show its settings");

        if (d.getProperties()[ui::helpTextId].toString() != text)
            ui::setHelp (d, help, text);
    }

    void fill()
    {
        auto* m = panel.engine.find (panel.selectedId);
        auto* o = m != nullptr ? (m->ownerId != 0 ? panel.engine.find (m->ownerId) : m) : nullptr;
        setPlayer (o != nullptr ? o->id : 0);
        identity = o != nullptr ? panel.colourOf (*o) : ui::text3;

        for (auto* c : getChildren())
            c->setVisible (o != nullptr);

        if (o == nullptr)
            return repaint();

        for (auto* r : rows)
            r->repaint();

        if (! playerName.hasKeyboardFocus (true))
            playerName.setText (o->name, dontSendNotification);

        if (! instrumentName.hasKeyboardFocus (true))
            instrumentName.setText (panel.engine.instrumentName (*m), dontSendNotification);

        ui::setHelp (*this, words::inspectorName, words::inspectorHelp (o->name));
        ui::setHelp (standsAt, words::standsAtLabel, words::standsAtHelp (o->name));
        standsAt.repaint();

        if (const auto n = panel.notInRoomNote (*o); n != note)
        {
            note = n;
            resized();
            repaint();
        }

        remove.setEnabled (! panel.engine.studio().isRecording());
        save.setButtonText (panel.engine.isSaved (*o) ? words::saveAgain : words::savePlayer);
        add.setEnabled (! panel.engine.studio().isRecording());

        // an instrument the place has no spot for: its grey line under the Instrument field, wrapped (P7; S3: a list row cut it short)
        const auto why = panel.notShownReason (*m);

        if (const auto n = why.isEmpty() ? String() : words::notShown (why, m->standby); n != shownNote)
        {
            shownNote = n;
            resized();
            repaint();
        }

        panel.fillSections (list, *m, *o);
    }

    void paint (Graphics& g) override
    {
        g.fillAll (ui::bg2);
        g.setColour (ui::lineDark);
        g.fillRect (0, 0, 1, getHeight());

        // the panel's header
        auto header = getLocalBounds().withTrimmedLeft (1).removeFromTop (headerHeight);
        g.setColour (ui::bg3);
        g.fillRect (header);
        g.setColour (ui::lineDark);
        g.fillRect (header.withTop (header.getBottom() - 1));
        g.setColour (ui::text2);
        g.setFont (ui::heading());
        g.drawText (words::inspectorName, header.reduced (10, 0).withTrimmedRight (headerHeight), Justification::centredLeft, true);

        if (ownerId == 0 || panel.engine.find (ownerId) == nullptr)
            return;

        // the player block: the identity stripe, and the captions over the two name fields
        g.setColour (ui::bg3);
        g.fillRect (headArea);
        g.setColour (identity);
        g.fillRect (headArea.withWidth (3).withX (1));
        g.setColour (ui::lineDark);
        g.fillRect (headArea.withTop (headArea.getBottom() - 1));
        g.fillRect (footArea.withHeight (1));
        g.setColour (ui::text3);
        g.setFont (ui::small());
        g.drawText (words::playerLabel, playerName.getBounds().withY (playerName.getY() - 17).withHeight (15), Justification::centredLeft);
        g.drawText (words::standsAtLabel, standsAt.getBounds().withY (standsAt.getY() - 17).withHeight (15), Justification::centredLeft);

        if (note.isNotEmpty())   // (always on screen while they are selected and not in the room: P5)
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawFittedText (note, noteArea, Justification::topLeft, 4, 1.0f);
        }
        g.drawText (words::instrumentLabel, instrumentName.getBounds().withY (instrumentName.getY() - 17).withHeight (15), Justification::centredLeft);

        if (shownNote.isNotEmpty())
        {
            g.setColour (ui::text3);
            g.setFont (ui::small());
            g.drawFittedText (shownNote, shownNoteArea, Justification::topLeft, 4, 1.0f);
        }
    }

    void resized() override
    {
        auto area = getLocalBounds().withTrimmedLeft (1);
        close.setBounds (area.removeFromTop (headerHeight).removeFromRight (headerHeight + 4).withTrimmedBottom (1));
        footArea = area.removeFromBottom (40);
        auto foot = footArea.reduced (10, 8);
        save.setBounds (foot.removeFromLeft (96));
        remove.setBounds (foot.removeFromRight (86));

        const auto noteWidth = area.getWidth() - 3 - 20;
        const auto noteHeight = note.isEmpty() ? 0 : 4 + noteLines (noteWidth) * 15;
        headArea = area.removeFromTop (17 + 26 + 12 + 17 + 26 + noteHeight + 12 + rows.size() * listRowHeight + 26 + 6);
        auto head = headArea.withTrimmedLeft (3);
        head.removeFromTop (17);
        playerName.setBounds (head.removeFromTop (26).reduced (10, 0));
        head.removeFromTop (12 + 17);
        standsAt.setBounds (head.removeFromTop (26).reduced (10, 0));
        noteArea = head.removeFromTop (noteHeight).reduced (10, 0).withTrimmedTop (4);
        head.removeFromTop (12);

        for (auto* r : rows)
            r->setBounds (head.removeFromTop (listRowHeight).withTrimmedLeft (4).withTrimmedRight (6));

        add.setBounds (head.removeFromTop (26).reduced (6, 2).withWidth (220));

        area.removeFromTop (17);
        instrumentName.setBounds (area.removeFromTop (26).reduced (10, 0));
        shownNoteArea = shownNote.isEmpty() ? Rectangle<int>() : area.removeFromTop (6 + linesOf (shownNote, area.getWidth() - 20) * 15).reduced (10, 0).withTrimmedTop (6);
        area.removeFromTop (8);
        list.setBounds (area);
    }

    // the divider at the left edge: drag to make it wider or narrower
    void mouseMove (const MouseEvent& e) override   { setMouseCursor (e.x < 5 ? MouseCursor::LeftRightResizeCursor : MouseCursor::NormalCursor); }
    void mouseDown (const MouseEvent& e) override   { widthAtDown = e.x < 5 ? getWidth() : 0; }
    void mouseDrag (const MouseEvent& e) override
    {
        if (widthAtDown > 0)
        {
            panel.inspectorWidth = jlimit (280, 380, widthAtDown - e.getDistanceFromDragStartX());
            panel.resized();
        }
    }
    void mouseUp (const MouseEvent&) override       { if (std::exchange (widthAtDown, 0) > 0) panel.saveViewSettings(); }

    StagePanel& panel;
    int ownerId = 0;
    Colour identity;
    String shownRows;
    bool escaped = false;              // (Escape in a name field: the name it had is kept)
    int widthAtDown = 0;
    /** How many lines the note under Stands at takes at that width (as drawFittedText lays it out, never squashed). */
    int noteLines (int width) const   { return linesOf (note, width); }

    static int linesOf (const String& text, int width)
    {
        GlyphArrangement glyphs;
        glyphs.addJustifiedText (ui::small(), text, 0.0f, 0.0f, (float) jmax (40, width), Justification::topLeft);
        return jmax (1, roundToInt (glyphs.getBoundingBox (0, -1, true).getHeight() / ui::small().getHeight()));
    }

    TextEditor playerName, instrumentName;
    Drawn standsAt;                    // Stands at: the place's name, a menu
    bool menuOpen = false;             // (its menu is showing)
    String note;                       // under it, while the player is not in the room
    String shownNote;                  // under the Instrument field: "Not shown in the room: ..." (P7)
    Rectangle<int> shownNoteArea;
    Rectangle<int> noteArea;
    OwnedArray<Drawn> rows;
    Array<int> rowIds;
    TextButton add { words::addInstrument }, save { words::savePlayer }, remove { words::remove };
    Drawn close;                       // the x at the header's right
    InspectorList list;
    Rectangle<int> headArea, footArea;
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
   #if LIVEROOM_STAGE_LIVE
    if (const auto folder = StageLiveView::folderFromEnvironment(); folder != File())   // (a test copy that asked for it; plan 9, L0)
    {
        liveView = std::make_unique<StageLiveView> (engine, folder);
        room.addAndMakeVisible (*liveView);
    }
   #endif
    screens = ! PluginEmbedTrial::wanted();
    inspector = std::make_unique<Inspector> (*this);
    addChildComponent (*inspector);
    room.onContextMenu = [this] (int id, Component* target) { showCommandMenu (id, target); };
    room.onActivate = [this] (int id, Component*) { activate (id); };
    room.onPick = [this] (int id)   // (empty floor: nobody, and Player settings closes)
    {
        // (a player's own id is also what a click on their place or tag gives: their screen opens on what they play)
        auto* m = engine.find (id);
        select (screens && m != nullptr && m->standby ? liveOf (m->ownerId != 0 ? m->ownerId : id) : id);
    };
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
    room.onMove = [this] (int ownerId, Rectangle<int> screenArea) { if (! screens) select (ownerId); showStandsAtMenu (ownerId, screenArea); };
    room.canAdd = [this] { return ! engine.studio().isRecording(); };
    room.refusalOf = [this] (int ownerId, const String& place) { return dropRefusal (ownerId, place); };
    picker = std::make_unique<ChannelControls> (hidden, engine, [this] { return engine.find (menuTarget); });
    strip = std::make_unique<Strip> (*this);
    addAndMakeVisible (*strip);
    emptyCard = std::make_unique<EmptyCard> (*this);
    strip->addChildComponent (*emptyCard);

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
    loadViewSettings();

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
    if (auto* pop = dynamic_cast<ScenesPopover*> (scenesPopover.getComponent()))
        pop->stop();   // (a popover still open as the window closes reads this panel no more)

    pinnedScenesBox.reset();
    pinnedScenes.reset();
}

//==============================================================================
void StagePanel::say (const String& text)
{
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

    if (screens)
    {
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
    }
    else if (settingsWanted() != inspector->isVisible())
    {
        resized();   // (Player settings opens or closes with the selection: the room and its lane take the width)
    }

    fillInspector();

    if (onSelectionChanged != nullptr)
        onSelectionChanged (selectedId);
}

void StagePanel::update()
{
    stale = false;

    if (selectedId != 0 && engine.find (selectedId) == nullptr)
    {
        // the instrument shown is gone: what they play now; the player is (removed, or a scene without them): the whole room
        if (screens && engine.find (shownOwner) != nullptr)
        {
            openPlayerScreen (shownOwner);
        }
        else
        {
            const auto name = shownOwnerName;
            select (0);

            if (screens && name.isNotEmpty())
                say (name + " is not in the band now.");
        }
    }

    room.sync();
    fillToolbar();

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
    fillInspector();
    resized();
    fillScreen();
    repaint();
}

//==============================================================================
// A PLAYER'S SCREEN (Design/03-stage.md revision S)
bool StagePanel::settingsWanted() const   { return ! screens && engine.find (selectedId) != nullptr; }

bool StagePanel::screenWanted() const     { return screens && (selectedId != 0 || screen->adding()); }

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
    s.onCancelled = [this]
    {
        screen->goAway (isShowing());
        resized();
    };
    s.onAsk = [this] (const String& title, const String& text, const String& button, std::function<void()> yes) { confirm (*this, title, text, button, std::move (yes), {}); };
    s.say = [this] (const String& t) { say (t); refresh(); };
    s.colourOf = [this] (const Member& m) { return colourOf (m); };
    s.standsAtText = [this] (const Member& p) { return standsAtText (p); };
    s.standsAtNote = [this] (const Member& p) { return notInRoomNote (p); };
    s.notShownNote = [this] (const Member& m) { const auto why = notShownReason (m); return why.isEmpty() ? String() : words::notShown (why, m.standby); };
    s.ampText = [] (const Member& m) { return (m.type == InstrumentType::guitar || m.type == InstrumentType::bass) && m.followsToneKing() ? ampNames (m)[jlimit (0, 3, m.toneKingColour)] : String(); };
    s.presetOf = [this] (const Member& m) { return screen->presetOf (m); };
}

int StagePanel::openPlayer() const   { return screens && selectedId != 0 ? shownOwner : 0; }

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
    if (! screens)
        return;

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
    if (screens && screen->adding())
        return "Choose what they play, on the right.";

    if (! screens || engine.members.isEmpty())
        return {};

    if (auto* m = engine.find (selectedId))
        return m->processor() != nullptr && isSuperior (*m) && screen->soundShows() ? words::recordsHere   // (Superior Drummer keeps Escape: its own line)
             : words::backHelp (screen->backText(), screen->soundShows(), fromStudio);

    return words::openHelp;
}

bool StagePanel::pluginMayShow() const   { return screens && isVisible() && screen->isVisible(); }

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
    if (said.isNotEmpty() && Time::getMillisecondCounterHiRes() - saidAt > 8000.0)
        say ({});

    if (stale)
        update();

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

    if (const auto now = engine.studio().isRecording(); now != shownRecording)   // (the live lights and Player settings' state words are disabled while recording)
    {
        shownRecording = now;
        fillMarkers();
        fillInspector();
    }

    if ((engine.studio().isRecording() || notice.isNotEmpty()) && ++recordingTicks % 4 == 0)   // (the R lights blink through the count-in; the notice goes at Stop)
    {
        fillMarkers();
        fillInspector();
    }

    if (++presetTicks % 30 == 0)
        readPresets();

    if (const auto beat = engine.transport.beatInBar.load(); beat != shownBeat)
    {
        shownBeat = beat;
        beatLights->repaint();
    }
}

void StagePanel::loadViewSettings()
{
    if (auto xml = parseXML (engine.dataFolder().getChildFile ("stage-view.xml")))
    {
        // (an older file's "editing" and "lockLevels" are read past: there is one Stage, and no levels on it)
        inspectorWidth = jlimit (280, 380, xml->getIntAttribute ("inspectorWidth", 300));
    }
}

void StagePanel::saveViewSettings() const
{
    XmlElement xml ("StageView");
    xml.setAttribute ("inspectorWidth", inspectorWidth);
    xml.writeTo (engine.dataFolder().getChildFile ("stage-view.xml"));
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
    // after any add: the new one selected, Player settings showing it
    refresh();
    update();
    select (memberId);
}

void StagePanel::showAddSheet (const String& place)
{
    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    if (screens)   // (in the equipment room: T7)
    {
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

        return;
    }

    showAddSheet();

    if (addSheet != nullptr && place.isNotEmpty())
        addSheet->openFor (place);
}

void StagePanel::lightAddPlaces()
{
    // every free place the sheet could seat its player at, the one they would take with the 2 pt edge and their name (P4)
    if (addSheet == nullptr)
        return room.lightPlaces ({}, {}, {});

    const auto kind = addSheet->chosenKind();
    const auto chosen = engine.wouldStandAt (addSheet->tiles[(size_t) addSheet->chosen].type, addSheet->wish);
    StringArray places;

    for (auto& id : stage::plan().orderFor (kind, addSheet->tiles[(size_t) addSheet->chosen].type == InstrumentType::bass))
        if (engine.playerAt (id) == nullptr)
            places.add (id);

    if (chosen.isNotEmpty())
        places.addIfNotAlreadyThere (chosen);

    room.lightPlaces (places, chosen, addSheet->typedName());
}

void StagePanel::showAddSheet()
{
    if (engine.studio().isRecording())
        return say (words::notWhileRecording);

    if (addSheet != nullptr)
        return;

    if (screens)
        return showAddSheet (String());

    addSheet = std::make_unique<AddSheet> (*this);
    addAndMakeVisible (*addSheet);
    addSheet->setBounds (getLocalBounds().withTrimmedTop (barHeight));
    addSheet->toFront (true);
    addSheet->name.grabKeyboardFocus();
    addSheet->name.selectAll();
    lightAddPlaces();
}

void StagePanel::closeAddSheet()
{
    addSheet.reset();
    room.lightPlaces ({}, {}, {});

    if (isShowing())
        grabKeyboardFocus();
}

void StagePanel::fillInspector()
{
    if (inspector != nullptr && inspector->isVisible())
        inspector->fill();
}

void StagePanel::fillSections (InspectorList& list, Member& m, Member& o)
{
    const auto id = m.id;
    const auto instrument = engine.instrumentName (m);
    const auto recording = engine.studio().isRecording();
    list.begin();

    // --- State: live or standby (the only place an instrument is put on standby; the marker's light only makes one live)
    if (m.type != InstrumentType::vocals)
    {
        auto state = InspectorList::slot (words::stateLabel, m.standby ? words::standbyChoice : words::liveChoice, true, words::stateLabel, words::stateHelp);
        state.enabled = ! recording;
        list.addRow (state, [this, id] (bool doubleClick, Rectangle<int> area) { if (! doubleClick) showStateMenu (id, area); });
    }

    // --- Input: where it comes in
    list.addSection (words::inputSection, words::inputSectionHelp);
    auto source = InspectorList::slot (words::sourceLabel, {}, true, words::inputSection, words::sourceHelpFor (o.name, instrument, m.isInstrumentPlugin()));

    if (const auto missing = studio::Studio::notChosen (m); missing.isNotEmpty())
        source.text = missing;
    else if (m.isInstrumentPlugin())
        source.text = m.midiInput == Member::everyMidiDevice ? words::everyMidi
                    : engine.midiInputAway (m) ? words::deviceAway (m.midiInput) : m.midiInput;
    else
        source.text = engine.inputName (m.inputChannel) + (m.takesPair() && m.inputRight >= 0 ? " + " + String (m.inputRight % Engine::secondInputBase + 1) : String());

    // (drums and keys without a plugin: what they lack is the plugin, and an input is only for a module's own sounds)
    const auto needsPlugin = ! m.plugin && (m.type == InstrumentType::drums || m.type == InstrumentType::keys);
    source.colour = needsPlugin ? Colour() : (m.isInstrumentPlugin() ? m.midiInput.isEmpty() || engine.midiInputAway (m) : m.inputChannel < 0) ? (m.standby ? ui::text3 : ui::warn) : Colour();   // (grey on standby, as the marker)
    source.enabled = ! recording;
    list.addRow (source, [this, id] (bool doubleClick, Rectangle<int> area) { if (! doubleClick) showInputMenu (id, area); });

    if (m.isInstrumentPlugin())
        list.addRow (InspectorList::slot ({}, words::midiMonitor, false, words::midiMonitor.dropLastCharacters (3), words::midiMonitorHelp),
                     [this] (bool, Rectangle<int>) { if (onMidiMonitor != nullptr) onMidiMonitor (inspector.get()); });

    // --- Kit setup (a kit on Superior Drummer): the drum windows
    if (m.type == InstrumentType::drums && isSuperior (m))
    {
        list.addSection (words::kitSection, words::kitSectionHelp);
        list.addRow (InspectorList::slot ({}, words::drumPads, false, words::drumPads.dropLastCharacters (3), words::drumPadsHelp),
                     [this, id] (bool, Rectangle<int>) { if (onDrumNotes != nullptr) onDrumNotes (id); });
        list.addRow (InspectorList::slot ({}, words::hatPedal, false, words::hatPedal.dropLastCharacters (3), words::hatPedalHelp),
                     [this] (bool, Rectangle<int>) { if (onHatPedal != nullptr) onHatPedal(); });
    }

    // --- Sound: the plugin, its window, and the amp that stands in the room
    list.addSection (words::soundSection, words::soundSectionHelp);
    auto plugin = InspectorList::slot (words::pluginLabel, ! m.plugin ? words::noSound : m.loading ? words::loadingSound (m.plugin->name) : m.plugin->name,
                                       true, words::pluginLabel, m.loadError.isNotEmpty() ? m.loadError : ! m.plugin ? words::noSoundHelp : words::pluginHelp);
    plugin.empty = ! m.plugin;
    plugin.colour = ! m.plugin ? Colour() : m.loadError.isNotEmpty() ? ui::bad : m.processor() != nullptr ? ui::mon : ui::tick;
    plugin.enabled = ! recording;
    list.addRow (plugin, [this, id] (bool doubleClick, Rectangle<int> area) { if (! doubleClick) showPluginMenu (id, area); });

    if (const auto preset = presetNames[id]; preset.isNotEmpty() && m.plugin)   // (the preset or kit, read-only)
        list.addRow (InspectorList::text ({}, preset, words::presetName, words::presetHelp, ui::text3));

    auto window = InspectorList::slot (words::windowLabel, m.processor() != nullptr ? words::openWindow : words::noWindow, false, words::openWindow, words::openWindowHelp);
    window.enabled = m.processor() != nullptr;
    list.addRow (window, [this, id] (bool, Rectangle<int>) { if (auto* c = engine.find (id); c != nullptr && c->processor() != nullptr) engine.openEditor (*c); });

    fillAmpRow (list, m);

    if (list.finish (String (id)))
        inspector->resized();
}

void StagePanel::fillAmpRow (InspectorList& list, Member& m)
{
    const auto id = m.id;
    const auto stringed = m.type == InstrumentType::guitar || m.type == InstrumentType::bass;
    const auto choice = stringed && m.followsPlugin();
    const auto none = stringed && ! choice && roomShowsPlaces() && notShownReason (m).isEmpty();

    if (choice)
        list.addRow (InspectorList::slot (words::ampLabel, ampNames (m)[ampChoice (m)], true, words::ampLabel, words::ampHelp),
                     [this, id] (bool, Rectangle<int> area) { showAmpMenu (id, area); });
    else if (none)   // (nothing to choose: grey, not a menu; not said for an instrument not shown at all)
        list.addRow (InspectorList::text (words::ampLabel, words::noAmpShown, words::ampLabel, words::noAmpShownHelp, ui::text3));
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

String StagePanel::stateWords (const Member& m) const
{
    return m.type == InstrumentType::vocals ? String() : m.standby ? words::standby : words::live;
}

bool StagePanel::hasState (const Member& m) const
{
    return m.type != InstrumentType::vocals;   // (a microphone or an audio source is always on: no live light, no State)
}

String StagePanel::listStateWords (const Member& m) const
{
    return m.standby ? words::standby : words::live;   // (Player settings' list: every row says one or the other)
}

void StagePanel::showStateMenu (int memberId, Rectangle<int> screenArea)
{
    auto* m = engine.find (memberId);

    if (m == nullptr || m->type == InstrumentType::vocals)
        return;

    PopupMenu menu;
    menu.addItem (1, words::liveChoice, true, ! m->standby);
    menu.addItem (2, words::standbyChoice, true, m->standby);
    menu.showMenuAsync (PopupMenu::Options().withTargetScreenArea (screenArea), [safe = SafePointer<StagePanel> (this), memberId] (int chosen)
    {
        if (safe != nullptr && chosen > 0)
            safe->setState (memberId, chosen == 1);
    });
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
    if (auto* now = owner != nullptr ? engine.activeInstrument (*owner) : nullptr; screens && was != nullptr && now == m && now != was)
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
    fromStudio = screens && selectedId != 0;
    screen->setBackToStudio (fromStudio);
}

void StagePanel::activate (int memberId)
{
    // a double-click on an instrument: its plugin's window; with no plugin, Player settings' Plugin menu
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    if (screens)   // (straight to the plugin; one without: their gear, the list of plugins open: T1)
    {
        if (! m->plugin)
            return openGear (memberId, needs::Fix::plugin);

        select (memberId);
        screen->showSound (true);
        return;
    }

    if (m->processor() != nullptr)
        return engine.openEditor (*m);

    if (m->loading)
        return;

    select (memberId);
    MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), memberId]
    {
        if (safe == nullptr || safe->selectedId != memberId || safe->engine.studio().isRecording())
            return;

        safe->update();

        if (safe->inspector->isVisible())
        {
            safe->openedRow = words::pluginLabel;
            safe->inspector->list.clickRow (words::soundSection, words::pluginLabel);
        }
    });
}

void StagePanel::showCommandMenu (int memberId, Component* target)
{
    // right-click on gear or a marker: commands only (Design/02-direction.md section 2). The settings are in Player settings.
    auto* m = engine.find (memberId);

    if (m == nullptr)
        return;

    auto* o = m->ownerId != 0 ? engine.find (m->ownerId) : m;

    if (! screens)   // (with a player's screen a right-click opens nobody: Q4)
        select (memberId);

    enum { openWindow = 1, pads, pedal, savePlayer, removeItem };
    PopupMenu menu;
    menu.addSectionHeader (o != nullptr ? o->name + words::dot.trimEnd() + " " + engine.instrumentName (*m) : engine.instrumentName (*m));
    menu.addItem (openWindow, screens ? String ("Open plugin") : String (words::openWindow), screens ? m->plugin.has_value() : m->processor() != nullptr);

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

        if (chosen == openWindow && safe->screens)               safe->activate (memberId);   // (plugins open here, never by themselves in a window: T)
        else if (chosen == openWindow && c->processor() != nullptr)   safe->engine.openEditor (*c);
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

    // the neighbour is selected: the player's next instrument, or the next player (or the one before)
    auto* gone = engine.find (memberId);
    const auto goneOwner = gone->ownerId != 0 ? gone->ownerId : gone->id;
    Array<int> players, theirs;

    for (auto* m : engine.members)
    {
        if (m->ownerId == 0)
            players.add (m->id);

        if (gone->ownerId != 0 && (m->id == goneOwner || m->ownerId == goneOwner) && m->id != memberId)
            theirs.add (m->id);
    }

    auto next = 0;

    if (! theirs.isEmpty())
        next = theirs.getFirst();
    else if (const auto at = players.indexOf (goneOwner); at >= 0)
        next = players[at + 1 < players.size() ? at + 1 : at - 1];

    if (screens)   // (update() says what is shown next: what the player plays now, or the whole room with the player gone)
    {
        ignoreUnused (next);
        engine.removeMember (memberId);
        shownOwnerName = {};
        return update();
    }

    select (0);
    engine.removeMember (memberId);
    select (next);
    refresh();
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

    if (screens && players)
        return openPlayerScreen (ids[at < 0 ? 0 : jlimit (0, ids.size() - 1, at + direction)]);

    select (ids[at < 0 ? (direction > 0 ? 0 : ids.size() - 1) : jlimit (0, ids.size() - 1, at + direction)]);
}

std::unique_ptr<ChannelStrip> StagePanel::makeRow (int id)
{
    // one compact strip for an instrument: the marker's rows and the inspector's list are these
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
        marker->outsideHelp = outside ? words::notInRoomStripHelp (engine.stationKind (*owner) == stage::Kind::drum, owner->name) : String();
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
        const auto hasSound = screens && plays != nullptr && plays->plugin.has_value();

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

    // the sentence kept on screen while a take is recorded: who is left out of it, and why
    StringArray who;

    for (auto* m : engine.members)
        if (leftOutOfTake (*m))
        {
            auto* owner = m->ownerId != 0 ? engine.find (m->ownerId) : m;
            Colour dot;
            const auto why = soundLine (*m, dot);
            who.add (words::leftOut (owner != nullptr ? owner->name : String(), engine.instrumentName (*m), dot == ui::warn ? why : words::wentLiveLate));
        }

    const auto text = who.isEmpty() || screens ? String() : words::unrecorded (who);   // (with a player's screen the help line says it, on every tab: S3.1)

    if (text != notice)
    {
        const auto before = noticeArea();
        notice = text;
        repaint (before.getUnion (noticeArea()).expanded (2));
    }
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

void StagePanel::readPresets()
{
    // One instrument each second: Superior Drummer's kit as last read, or a Neural DSP plugin's preset from its state.
    Array<Member*> withPlugins;

    for (auto* m : engine.members)
        if (m->processor() != nullptr)
            withPlugins.add (m);

    if (withPlugins.isEmpty())
        return;

    auto* m = withPlugins[presetTurn++ % withPlugins.size()];
    String name;

    if (isSuperior (*m))
    {
        name = m->seenPreset.upToFirstOccurrenceOf ("|", false, false);
    }
    else
    {
        static std::map<String, Array<presets::Preset>> lists;   // (each plugin's presets are read from disk once)
        auto found = lists.find (m->plugin->name);

        if (found == lists.end())
            found = lists.emplace (m->plugin->name, presets::listFor (m->plugin->name)).first;
        else if (m->plugin->name == amp::pluginName)   // (the band's amp presets change while the app runs: read each time)
            found->second = presets::listFor (m->plugin->name);

        if (! found->second.isEmpty())
            if (const auto status = presets::statusOf (*m->processor(), found->second); isPositiveAndBelow (status.index, found->second.size()))
                name = found->second.getReference (status.index).name;
    }

    if (presetNames[m->id] != name)
    {
        presetNames[m->id] = name;
        fillInspector();
    }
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
    const auto gears = screens && std::all_of (order.begin(), order.end(), [w] (Marker* mk) { return mk->gearFits (w); });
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
    auto* station = stage::plan().find (place);

    if (o == nullptr || station == nullptr)
        return {};

    Member* other = nullptr;
    const auto answer = engine.canSetStation (*o, place, &other);

    if (answer == stage::Move::wrongKind)
        return words::wrongPlace (station->isRiser());

    if (answer == stage::Move::otherCannotSwap && other != nullptr)
        return words::placeRefused (other->name, playsWords (*other)) + ".";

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

    // the fix happens in its one home: the instrument selected, and its Source or Plugin row's menu opened in Player settings
    const auto why = needs::whatIsWrong (engine, *m);
    const auto plugin = why == needs::Why::plugin || why == needs::Why::failed || why == needs::Why::missing;

    if (screens)
    {
        needs::Need n;
        n.playerId = m->ownerId != 0 ? m->ownerId : m->id;
        n.memberId = m->id;
        n.fix = ! plugin ? needs::Fix::input : why == needs::Why::plugin ? needs::Fix::plugin : needs::Fix::playerScreen;   // (failed: their screen has Load it again)
        return goToFix (n);
    }
    ignoreUnused (screenArea);
    select (memberId);

    MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), memberId, plugin]
    {
        if (safe == nullptr || safe->selectedId != memberId)
            return;

        safe->update();

        if (safe->inspector->isVisible())
        {
            safe->openedRow = plugin ? words::pluginLabel : words::sourceLabel;
            safe->inspector->list.clickRow (plugin ? words::soundSection : words::inputSection, safe->openedRow);
        }
    });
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
   #if LIVEROOM_STAGE_LIVE
    if (liveView != nullptr)
        return true;
   #endif
    return room.photoreal();
}

String StagePanel::standsAtText (const Member& player) const
{
    return Engine::notInRoom (player) ? words::notInRoom : Engine::placeName (player.station);
}

String StagePanel::notInRoomNote (const Member& player) const
{
    return Engine::notInRoom (player) ? words::notInRoomNote (engine.stationKind (player) == stage::Kind::drum, player.name) : String();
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
    for (auto& station : stage::plan().stations)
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

    if (! screens)
    {
        inspector->menuOpen = true;
        inspector->standsAt.repaint();
    }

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

        if (! safe->screens)
        {
            safe->inspector->menuOpen = false;
            safe->inspector->standsAt.repaint();
        }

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
    // "Not in the room" on an entry (P5): the player selected, Player settings open with Stands at's menu
    if (screens)
    {
        openPlayerScreen (ownerId);
        screen->showSound (false);
        MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), ownerId]
        {
            if (safe != nullptr)
                safe->showStandsAtMenu (ownerId, safe->screen->sidebar->areaOf ("stands at"));
        });
        return;
    }

    select (ownerId);
    MessageManager::callAsync ([safe = SafePointer<StagePanel> (this), ownerId]
    {
        if (safe != nullptr && safe->inspector->isVisible())
            safe->showStandsAtMenu (ownerId, safe->inspector->standsAt.getScreenBounds());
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
    const auto showIt = settingsWanted();   // (open while someone is selected; closed, the room takes the whole width)

    if (screens)
    {
        // over the room and the upper part of the strip, which keep their places under it, so nothing jumps while it
        // slides; the band's thin row takes the bottom once it has arrived (S2)
        auto under = area;
        const auto row = under.removeFromBottom (ThinStrip::height);
        const auto showThin = screenWanted() && screen->hasArrived();
        screen->setHome (under);
        thin->setBounds (row);
        thin->setVisible (showThin);
    }
    else
    {
        if (showIt != inspector->isVisible())
        {
            inspector->setVisible (showIt);
            fillInspector();
        }

        if (showIt)
            inspector->setBounds (area.removeFromRight (inspectorWidth));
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
   #if LIVEROOM_STAGE_LIVE
    if (liveView != nullptr) liveView->setBounds (room.getLocalBounds());
   #endif
    emptyCard->setVisible (engine.members.isEmpty());
    emptyCard->setBounds (strip->getLocalBounds());

    if (addSheet != nullptr)
        addSheet->setBounds (getLocalBounds().withTrimmedTop (barHeight));

    placeMarkers();
}

Rectangle<int> StagePanel::noticeArea() const
{
    // over the back of the room, under the toolbar: one line, or two when the room is too narrow for it
    if (notice.isEmpty())
        return {};

    const auto room = this->room.getBounds();
    const auto textWidth = GlyphArrangement::getStringWidthInt (ui::body(), notice);
    const auto width = jmin (room.getWidth() - 24, textWidth + 40);
    const auto height = textWidth + 40 > room.getWidth() - 24 ? 46 : 30;
    return Rectangle<int> (width, height).withCentre ({ room.getCentreX(), 0 }).withY (room.getY() + 10);
}

void StagePanel::paintOverChildren (Graphics& g)
{
    if (const auto area = noticeArea(); ! area.isEmpty())   // a take is being recorded and some live instruments are left out
    {
        g.setColour (ui::bg2.withAlpha (0.96f));
        g.fillRoundedRectangle (area.toFloat(), ui::corner);
        g.setColour (ui::warn);
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), ui::corner, 1.0f);
        auto r = area.reduced (12, 4);
        g.fillEllipse (r.removeFromLeft (8).toFloat().withSizeKeepingCentre (8.0f, 8.0f));
        r.removeFromLeft (8);
        g.setColour (ui::text1);
        g.setFont (ui::body());
        g.drawFittedText (notice, r, Justification::centredLeft, 2, 1.0f);
    }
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
        // (popovers and menus close themselves; then the sheet; then Player settings, with nobody selected)
        if (addSheet != nullptr && addSheet->isVisible())
        {
            closeAddSheet();
            return true;
        }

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

    if (screens && selectedId == 0)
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
        if (screens)
            screen->toggleOwnWindow();
        else if (m->processor() != nullptr)
            engine.openEditor (*m);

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

int comboItemWithText (const ComboBox& box, const String& text)
{
    for (int i = 0; i < box.getNumItems(); ++i)
        if (box.getItemText (i) == text || (box.getItemText (i).containsIgnoreCase (text) && text.isNotEmpty()))
            return box.getItemId (i);

    return 0;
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
   #if LIVEROOM_STAGE_LIVE
    else if (verb == "liveroom")   // the live 3D room's own (StageLiveView::test)
    {
        if (const auto said = liveView != nullptr ? liveView->test (w) : String ("no live room: set LIVEROOM_STAGE_LIVE in a test copy"); said.isNotEmpty())
            return said;
    }
   #endif
    else if (verb == "room")   // room point x y | cache MB | again: the photoreal room's own (RoomComponent::artTest)
    {
        if (const auto said = room.artTest (w); said.isNotEmpty())
            return said;
    }
    else if (verb == "floor")
    {
        // floor: a click on empty floor, as the mouse would (on the room itself, clear of gear, amps and markers)
        auto at = Point<int> (-1, -1);
        const auto top = room.getHeight() / 3;

        if (room.photoreal())
            at = room.bareFloor();

        for (int y = room.getHeight() - 4; y > top && at.x < 0 && ! room.photoreal(); y -= 7)
            for (int x = 20; x < room.getWidth() - 20 && at.x < 0; x += 9)
                if (room.getComponentAt (x, y) == &room)
                {
                    auto clear = true;

                    for (auto* m : engine.members)
                        clear = clear && ! room.matOf (m->id).expanded (6.0f).contains ((float) x, (float) y);

                    if (clear)
                        at = { x, y };
                }

        if (at.x < 0)
            return "no empty floor found\n";

        const auto p = at.toFloat();
        room.mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                    &room, &room, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
        room.mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                  &room, &room, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
        floorAt = at;
    }
    else if (verb == "close")
    {
        // close: a click on Player settings' x, as the mouse would
        if (! inspector->isVisible())
            return "Player settings is not open\n";

        auto& c = inspector->close;
        const auto p = c.getLocalBounds().getCentre().toFloat();
        c.mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                               &c, &c, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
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
    else if (verb == "sheet")
    {
        // sheet on|off | tile <n> | name <text> | code on|off | add | saved <n>: the Add player sheet, as the mouse and keys would
        if (w[1] == "on")              showAddSheet();
        else if (w[1] == "off")        closeAddSheet();
        else if (addSheet == nullptr)  return "the sheet is not open\n";
        else if (w[1] == "tile")       addSheet->choose (w[2].getIntValue());
        else if (w[1] == "name")       addSheet->name.setText (w.joinIntoString (" ", 2), true);
        else if (w[1] == "code")       addSheet->code.setToggleState (w[2] == "on", dontSendNotification);
        else if (w[1] == "add")        addSheet->addNow();
        else if (w[1] == "sound")      // sound <part of a plugin's name> | sound none: the Sound menu's choice
        {
            const auto wanted = w.joinIntoString (" ", 2);
            auto found = wanted == "none" ? 1 : 0;

            for (int i = 0; i < addSheet->sound.getNumItems() && found == 0; ++i)
                if (addSheet->sound.getItemText (i).containsIgnoreCase (wanted))
                    found = addSheet->sound.getItemId (i);

            if (found == 0)
                return "no sound called " + wanted + " in the sheet\n";

            addSheet->sound.setSelectedId (found, sendNotificationSync);
        }
        else if (w[1] == "escape")     addSheet->name.onEscapeKey();   // (Escape in the name field, where the focus is)
        else if (w[1] == "saved")      addSheet->addSaved (w[2].getIntValue());
        else if (w[1] == "wish")       { addSheet->wish = w[2] == "none" ? String() : w[2]; addSheet->repaint(); }   // as if opened from that free place (P4)
        else if (w[1] == "input" || w[1] == "sound" || w[1] == "hears")
        {
            // sheet input|sound|hears <text>: the choice in that menu whose text is (or holds) this
            auto& box = w[1] == "input" ? addSheet->input : w[1] == "sound" ? addSheet->sound : addSheet->hears;
            const auto id = comboItemWithText (box, w.joinIntoString (" ", 2));

            if (id == 0)
            {
                StringArray all;

                for (int i = 0; i < box.getNumItems(); ++i)
                    all.add (String (box.getItemId (i)) + "=" + box.getItemText (i));

                return "no such choice in the sheet's " + w[1] + " menu: " + w.joinIntoString (" ", 2) + " in " + all.joinIntoString (" | ") + "\n";
            }

            box.setSelectedId (id, sendNotificationSync);
        }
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
    else if (verb == "inspectorrow")
    {
        // inspectorrow <section title, _ for spaces> <row> [value]: a click on that row of the inspector, or a value set as a drag would
        if (! inspector->isVisible() || ! inspector->list.testRow (w[1].replace ("_", " "), w[2].getIntValue(), w[3].isNotEmpty() ? std::optional<float> (w[3].getFloatValue()) : std::nullopt))
            return "no such inspector row: " + w.joinIntoString (" ") + "\n";

        update();
    }
    else if (verb == "name")
    {
        // name player|instrument <text>: typed into the inspector's name field, then Return
        auto& field = w[1] == "player" ? inspector->playerName : inspector->instrumentName;
        field.grabKeyboardFocus();
        field.setText (w.joinIntoString (" ", 2), true);
        field.onReturnKey();
        update();
    }
    else if (verb == "typing")
    {
        // typing player|instrument <text>: text typed into the inspector's name field and NOT committed (no Return), the field keeping the focus
        auto& field = w[1] == "player" ? inspector->playerName : inspector->instrumentName;
        field.grabKeyboardFocus();
        field.setText (w.joinIntoString (" ", 2), false);
    }
    else if (verb == "fieldkey")
    {
        // fieldkey player|instrument <key>: as the system does it, the name field has first refusal, then each component above it up to the Stage
        auto& field = w[1] == "player" ? inspector->playerName : inspector->instrumentName;
        const auto key = KeyPress::createFromDescription (w.joinIntoString (" ", 2));
        auto taker = String ("nobody");

        if (field.keyPressed (key))
            taker = "the text field";
        else
            for (Component* c = field.getParentComponent(); c != nullptr; c = c->getParentComponent())
                if (c->keyPressed (key)) { taker = c == this ? "the Stage" : "another component"; break; }

        fieldKeyTaker = taker;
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
            added (engine.addMember (type).id);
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
        if (w[2] == "show" && screens)
        {
            outsideLineClicked (w[1].getIntValue());
        }
        else if (w[2] == "show")
        {
            select (w[1].getIntValue());
            update();

            if (inspector == nullptr || ! inspector->isVisible())
                return "Player settings is not open\n";

            showStandsAtMenu (w[1].getIntValue(), inspector->standsAt.getScreenBounds());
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
    else if (verb == "liststate" || verb == "listname")
    {
        // liststate <id> | listname <id>: a click on the state word ("live", "standby") or on the name of that
        // instrument's row in Player settings' list
        const auto at = inspector->rowIds.indexOf (w[1].getIntValue());

        if (! inspector->isVisible() || at < 0)
            return "no such row in Player settings' list: " + w[1] + "\n";

        inspector->rowClicked (w[1].getIntValue(), verb == "liststate");
        update();
    }
    else if (verb == "state")
    {
        // state <id> live|standby: Player settings' State, as its menu would
        setState (w[1].getIntValue(), w[2] == "live");
    }
    else if (verb == "drag")
    {
        // drag <player id> <dx> <dy>: the player's gear dragged by that many pixels, as by hand
        for (auto* c : room.getChildren())
            if (auto* mc = dynamic_cast<MemberComponent*> (c); mc != nullptr && mc->memberId == w[1].getIntValue())
            {
                const auto p = mc->spriteArea.getCentre();
                const auto to = p + Point<float> (w[2].getFloatValue(), w[3].getFloatValue());
                mc->mouseDown (MouseEvent (Desktop::getInstance().getMainMouseSource(), p, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                           mc, mc, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, false));
                // (the drag reads screen positions: move the event's source as far)
                mc->mouseDrag (MouseEvent (Desktop::getInstance().getMainMouseSource(), to, ModifierKeys (ModifierKeys::leftButtonModifier), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                           mc, mc, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, true));
                mc->mouseUp (MouseEvent (Desktop::getInstance().getMainMouseSource(), to, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                         mc, mc, Time::getCurrentTime(), p, Time::getCurrentTime(), 1, true));
                return {};
            }

        return "no such player in the room: " + w[1] + "\n";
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
        root->setProperty ("screens", screens);
        root->setProperty ("screen", screen->describe());
        root->setProperty ("thin", thin->isVisible() ? thin->describe() : var());
        root->setProperty ("idleHelp", idleHelp());
        root->setProperty ("room", rectIn (room, room.getLocalBounds(), *window));
        root->setProperty ("scene", engine.currentScene);
        root->setProperty ("said", said);
        root->setProperty ("menu", lastMenu);
        root->setProperty ("places", lastPlaces);
        root->setProperty ("notice", notice);
        root->setProperty ("noticeRect", noticeArea().isEmpty() ? var() : rectIn (*this, noticeArea(), *window));
        root->setProperty ("bpm", engine.transport.bpm.load());
        root->setProperty ("beatsPerBar", engine.transport.beatsPerBar.load());
        root->setProperty ("click", engine.transport.clickOn.load());
        StringArray names;

        for (auto* scene : engine.scenes)
            names.add (scene->name);

        root->setProperty ("scenes", names);
        root->setProperty ("popover", scenesBox != nullptr && scenesBox->isVisible());
        root->setProperty ("popoverOwnWindow", scenesBox != nullptr && scenesBox->isOnDesktop());
        root->setProperty ("sheet", addSheet != nullptr && addSheet->isVisible());

        if (addSheet != nullptr)
        {
            auto* sh = new DynamicObject();
            sh->setProperty ("tile", addSheet->chosen);
            sh->setProperty ("name", addSheet->typedName());
            sh->setProperty ("input", addSheet->input.getText());
            sh->setProperty ("sound", addSheet->sound.getText());
            sh->setProperty ("hears", addSheet->hears.getText());
            sh->setProperty ("add", addSheet->add.getButtonText());
            sh->setProperty ("code", addSheet->code.getButtonText());
            StringArray hearsItems;

            for (int i = 0; i < addSheet->hears.getNumItems(); ++i)
                hearsItems.add (addSheet->hears.getItemText (i));

            sh->setProperty ("hearsItems", hearsItems);
            sh->setProperty ("saved", addSheet->saved.size());
            sh->setProperty ("wish", addSheet->wish);
            sh->setProperty ("placeLine", addSheet->placeLineText());
            sh->setProperty ("placeLineRect", rectIn (*addSheet, addSheet->placeLineArea(), *window));
            sh->setProperty ("cardRect", rectIn (*addSheet, addSheet->card(), *window));
            sh->setProperty ("soundNote", addSheet->keysNote() ? words::noKeysSound : String());
            sh->setProperty ("hearsReason", addSheet->hearsFull && addSheet->hears.getSelectedId() == 1 ? words::everyOutputInUse : String());
            sh->setProperty ("hearsRect", rectIn (*addSheet, addSheet->hears.getBounds(), *window));
            root->setProperty ("sheetState", var (sh));
        }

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
        root->setProperty ("inspectorShown", inspector->isVisible() && (! screens || selectedId != 0));
        root->setProperty ("inspectorWidth", inspectorWidth);
        root->setProperty ("fieldKeyTaker", fieldKeyTaker);
        root->setProperty ("floorAt", floorAt.x < 0 ? var() : rectIn (room, Rectangle<int> (floorAt.x, floorAt.y, 1, 1), *window));

        if (inspector->isVisible())
        {
            auto* in = new DynamicObject();
            in->setProperty ("player", inspector->ownerId);
            in->setProperty ("playerName", inspector->playerName.getText());
            in->setProperty ("instrumentName", inspector->instrumentName.getText());
            in->setProperty ("playerNameFocus", inspector->playerName.hasKeyboardFocus (false));
            if (auto* o = engine.find (inspector->ownerId))
                in->setProperty ("standsAt", standsAtText (*o));
            in->setProperty ("standsAtRect", rectIn (inspector->standsAt, inspector->standsAt.getLocalBounds(), *window));
            in->setProperty ("standsAtHelp", inspector->standsAt.getProperties()[ui::helpTextId].toString());
            in->setProperty ("note", inspector->note);
            in->setProperty ("shownNote", inspector->shownNote);
            in->setProperty ("shownNoteRect", inspector->shownNote.isEmpty() ? var() : rectIn (*inspector, inspector->shownNoteArea, *window));
            in->setProperty ("noteRect", inspector->note.isEmpty() ? var() : rectIn (*inspector, inspector->noteArea, *window));
            in->setProperty ("rowsTop", inspector->rows.isEmpty() ? var() : rectIn (*inspector->rows[0], inspector->rows[0]->getLocalBounds(), *window));
            in->setProperty ("rows", inspector->rowIds.size());
            in->setProperty ("header", words::inspectorName);
            in->setProperty ("closeRect", rectIn (inspector->close, inspector->close.getLocalBounds(), *window));
            in->setProperty ("closeHelp", inspector->close.getProperties()[ui::helpTextId].toString());
            in->setProperty ("closeName", inspector->close.getProperties()[ui::helpNameId].toString());
            StringArray listed;

            for (int i = 0; i < inspector->rowIds.size(); ++i)
                if (auto* lm = engine.find (inspector->rowIds[i]))
                    listed.add (engine.instrumentName (*lm) + "=" + listStateWords (*lm));

            in->setProperty ("list", listed);
            Array<var> listRows;

            for (int i = 0; i < inspector->rowIds.size() && i < inspector->rows.size(); ++i)
                if (auto* lm = engine.find (inspector->rowIds[i]))
                {
                    auto* lo = new DynamicObject();
                    auto* row = inspector->rows[i];
                    Colour dot;
                    const auto problem = soundLine (*lm, dot);
                    const auto word = inspector->stateArea (*row, *lm);
                    lo->setProperty ("id", lm->id);
                    lo->setProperty ("name", engine.instrumentName (*lm));
                    lo->setProperty ("state", listStateWords (*lm));
                    lo->setProperty ("switchable", hasState (*lm));
                    lo->setProperty ("warning", problem.isNotEmpty() && ! dot.isTransparent());
                    lo->setProperty ("rect", rectIn (*row, row->getLocalBounds(), *window));
                    lo->setProperty ("wordRect", rectIn (*row, word, *window));
                    lo->setProperty ("dotRect", rectIn (*row, Rectangle<int> (3 + 8, 0, 12, row->getHeight()), *window));   // (as paintRow: the slot left of the name)
                    lo->setProperty ("help", row->getProperties()[ui::helpTextId].toString());
                    listRows.add (var (lo));
                }

            in->setProperty ("listRows", listRows);
            in->setProperty ("openedRow", openedRow);
            in->setProperty ("rect", rectIn (*inspector, inspector->getLocalBounds(), *window));
            Array<var> sections;

            for (const auto& section : inspector->list.strip.sections)
            {
                auto* so = new DynamicObject();
                so->setProperty ("title", section.title);
                Array<var> rows;

                for (const auto& row : section.rows)
                    rows.add (row.label + "=" + (row.kind == ChannelStrip::Row::Kind::send ? String (row.value, 1) : row.kind == ChannelStrip::Row::Kind::tick ? String (row.on ? "on" : "off") : row.text)
                              + (row.enabled ? "" : " (disabled)"));

                so->setProperty ("rows", rows);
                StringArray helps, tags;

                for (const auto& row : section.rows)
                {
                    helps.add (row.help);
                    tags.add (row.tag);
                }

                so->setProperty ("helps", helps);
                so->setProperty ("tags", tags);
                sections.add (var (so));
            }

            in->setProperty ("sections", sections);
            root->setProperty ("inspector", var (in));
        }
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

            if (auto* owner = engine.find (mk->ownerId))
            {
                o->setProperty ("posX", owner->pos.x);
                o->setProperty ("posY", owner->pos.y);
            }

            o->setProperty ("rect", rectIn (*mk, mk->getLocalBounds(), *window));
            o->setProperty ("outside", mk->outside ? words::notInRoom : String());
            o->setProperty ("outsideRect", rectIn (*mk, mk->outsideArea, *window));
            o->setProperty ("noMix", ! mk->noMixArea.isEmpty());
            o->setProperty ("pointed", pointedOwner == mk->ownerId);

            if (auto* owner = engine.find (mk->ownerId))
                o->setProperty ("station", owner->station);
            o->setProperty ("mat", rectIn (room, room.matOf (mk->ownerId).getSmallestIntegerContainer(), *window));
            Array<var> gear;   // (every piece of the player's gear drawn in the room)

            for (auto* c : room.getChildren())
                if (auto* mc = dynamic_cast<MemberComponent*> (c))
                    if (auto* gm = engine.find (mc->memberId); gm != nullptr && (gm->id == mk->ownerId || gm->ownerId == mk->ownerId))
                        gear.add (rectIn (*mc, mc->spriteArea.getSmallestIntegerContainer(), *window));

            o->setProperty ("gear", gear);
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
        root->setProperty ("artFolder", stage::artFolder().getFullPathName());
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
