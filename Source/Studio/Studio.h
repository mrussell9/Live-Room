#pragma once

#include "Project.h"
#include "Separation.h"

class Engine;
struct Member;

/** The Studio: Live Room's recorder and timeline. It plays a Project (Project.h) through the same band,
    plugins and mixer as the live room, and records the band into it.

    HOW IT FITS THE LIVE ROOM
      - The band keeps playing live exactly as before; the Studio adds recorded tracks beside them.
      - An audio track, "wet" or "dry", plays into the main mix and every monitor mix like one more
        instrument. Wet is the sound as it was heard (after the player's plugin); dry is the bare input from
        the interface, to be built on with the track's own effects.
      - A "midi" track plays through its member's plugin, in place of that member's live MIDI while the
        timeline is playing (so a recorded drum performance can be given a new kit). A member whose midi
        track is ARMED plays live instead.
      - The timeline has a position. Plugins see it as their host transport (Superior Drummer's grooves, tempo
        delays), and the click follows it.

    WHAT RECORDING CAPTURES, for every armed track, all at once and sample-aligned:
      wet track    the member's sound after their plugin and before their volume
      dry track    the member's bare input, before their plugin
      midi track   what the member's MIDI instrument (the e-drums) sent
    Recording a member for the first time makes their tracks. Recording over existing clips makes a new take
    and keeps the old ones beneath it (Project: take groups). Latency is compensated: what is recorded lines
    up with what the player heard.

    Everything here is called on the message thread. The audio thread reads a snapshot of the project that is
    rebuilt whenever the project changes: it never touches the ValueTree, takes a lock or reads a file itself.
*/
namespace studio
{
class Studio final : public ChangeBroadcaster   // tells listeners when play/record state or the open project changes
{
public:
    explicit Studio (Engine&);
    ~Studio() override;

    // ---- the open project (there is always one; it may be new and unsaved)
    Project& project();
    File projectsFolder() const;                 // <data folder>/Projects
    /** Where an export goes unless another folder is chosen: Music > Live Room > the song's name (Music > Live Room
        for a song not yet saved), where people look for their music, never the app's data folder the songs live
        in. A test copy (LIVEROOM_DATA_DIR) uses <data folder>/Recordings in place of Music > Live Room, as the band's
        recordings do (Engine::recordingsFolder). Not made here: the export makes it. */
    File exportsFolder() const;
    bool newProject (const String& name);        // at the audio device's sample rate and the band's tempo
    bool openProject (const String& name);
    void saveProject();                          // also happens by itself after edits, and when recording stops

    // ---- songs. Each song the band records is a project of its own. The ones in use are kept as tabs, in
    //      order; switching is quick and loses nothing (the song being left is saved first). None of these
    //      work while recording or exporting (they return false).
    StringArray songTabs() const;                // project names, in tab order; always includes the open one
    String currentSong() const;
    bool newSong (const String& name);           // a fresh project (band's tempo, device's rate) in a new tab, and opens it
    bool switchSong (const String& name);        // opens it, adding a tab if it has none
    bool renameSong (const String& newName);     // the open one
    void closeSongTab (const String& name);      // takes the tab away; the project stays on disk. Not the last tab.
    void moveSongTab (const String& name, int toIndex);
    /** Deletes a song for good: its folder (project, recordings, takes, imported and separated files) goes to the
        Trash (in a test copy, to <data>/Deleted songs instead), and its tab with it. Live Room cannot undo it. When it
        is the open song, the tab beside it opens first; with no other tab, another song on the disk; with none, a fresh
        empty song. False, with message() saying why: recording or exporting, a song import or separation of its own
        still running or waiting, no such song, or the Mac refused to move it. */
    bool deleteSong (const String& name);

    // ---- recording the whole band in one go, from anywhere in the app
    /** Records every band member at once as one band take: makes sure each has their tracks, inside the folder
        "Full band takes" (made if missing, kept closed), starts from the beginning of the song after the
        count-in, and while recording nothing recorded earlier in that folder is heard. When it stops, the take is
        a BANDTAKE (Project.h) named "Take N" and is the chosen one; arming is put back as it was.
        False, with message() saying why, if it can't start.
    */
    bool recordBand();
    bool isRecordingBand() const;
    /** For the Stage's R light and red wash. Message thread only; reads nothing the audio thread writes.
        isRecordingMember: a take is being recorded (recordBand or record(), count-in included) and it has at
        least one track of this member (Member::uid). Becomes false when the take stops.
        wouldRecordInBandTake: recordBand() pressed now would record this member: the same rule recordBand uses
        (on the band, not on standby, and given what plays it: an instrument played over MIDI with no MIDI
        device chosen is left out, unless it is a drum kit heard as its module's own sound; so is any other
        instrument with no input chosen, with an amp or effect plugin or without). False for an unknown uid. */
    bool isRecordingMember (const String& uid) const;
    bool wouldRecordInBandTake (const String& uid) const;
    /** What this instrument has not been given that it cannot be heard without, in the words shown for it:
        "No input chosen" (it comes in through an input and none is chosen), or for one played over MIDI with
        no MIDI device chosen "Electronic kit not chosen" / "Keyboard not chosen" / "No MIDI device chosen". Empty when
        nothing is missing. Every live instrument wouldRecordInBandTake leaves out has one, and it is the reason:
        the Stage's rows, inspector and "Not being recorded" sentence and recordBand's refusal all take the words
        from here, the only place they are written. (A kit heard as its module's own sound can have one and
        still be recorded.) Message thread only (reads Member). */
    static String notChosen (const Member&);
    ValueTree bandFolder (bool createIfMissing);

    // ---- the Studio's own Record take: one button that says what it will record (docs/stage4-plan.md 1.3)
    /** What the Studio's own Record take would record if it were pressed now; while a take is being recorded,
        what that take is recording.
          - With no armed track that record() would record: the band, as one band take (`band`, no `tracks`).
          - Otherwise those armed tracks, named as the song shows them, in its order: a player's dry or MIDI copy
            armed beside their wet track (same player, same folder) is part of that track and not counted again,
            so arming one player is "1 track".
        `leftOut` is filled in whichever it is: every instrument in use that a band take would leave out, with the
        reason in notChosen's words (during a band take: the ones that take is not recording, with what they
        still lack).
        ONLY the Studio's own Record take names a target and records armed tracks. Record take on the Stage, on
        the Mixes tab and on a phone (bandRecord) is always recordBand(), whatever is armed here, and shows no
        target (the owner, 2026-12-13). Message thread only.
    */
    struct RecordTarget
    {
        bool band = true;
        bool nobody = false;                     // the band, and nobody is in it: nothing to name (Design/05-studio.md T1)
        StringArray tracks;                      // empty for the band
        struct LeftOut { String uid, name, why; };   // name: "Mason's vocals"; why: "No input chosen"
        std::vector<LeftOut> leftOut;
        String words() const   { return nobody ? String() : band ? String ("Band") : tracks.size() == 1 ? String ("1 track") : String (tracks.size()) + " tracks"; }
    };

    RecordTarget recordTarget() const;
    /** The Studio's own Record take: recordBand() with the band as its target, record() with armed tracks.
        False, with message() saying why, if nothing started. */
    bool recordTake();

    // ---- transport
    void play();                                 // from the current position
    /** Stops playing or recording. Stopping a take puts the playhead back where the take began: the top of the
        song for a band take; for armed tracks, where the timeline started rolling for it (with punch, the start
        of the run-up). So does a take that ends by itself (the device lost, the disk full). A punch that has run
        its course leaves playback going: the Stop that ends that playing goes back too, unless the playhead was
        moved by hand meanwhile. A second stop returns to where play began, as it always did. */
    void stop();
    void record();                               // records every armed track, after the count-in if there is one
    bool isPlaying() const;
    bool isRecording() const;
    bool isCountingIn() const;
    int64 position() const;                      // the playhead, in samples (safe to call at screen refresh rate)
    void locate (int64 position);                // works while stopped or playing
    void setCountInBars (int bars);              // 0..4
    int countInBars() const;

    /** Punch: with a range set, record() plays from a little before it and records only inside it. */
    void setPunch (int64 from, int64 to, bool on);
    bool punchOn() const;
    int64 punchStart() const;
    int64 punchEnd() const;

    // ---- tracks and the band
    /** Makes sure this member's instrument has its tracks (wet and dry for a guitar, bass or voice; wet and midi
        for a MIDI instrument) outside the band's folder, and returns them. Used when arming someone for the first time.
    */
    Array<ValueTree> tracksFor (int memberId);
    /** Arming is for the member's tracks outside the band's folder (made if there are none: a track added in the
        Studio never goes into "Full band takes"); with inBandFolder, for the ones already in it. Disarming
        is for all of them.
    */
    void armMember (int memberId, bool armed, bool inBandFolder = false);

    // ---- effects on an audio track (wet or dry): plugins its sound passes through, in order, before its volume.
    //      Kept with the song (Project.h, FX). A MIDI track has none: it plays through its player's plugin.
    Array<PluginDescription> effectChoices() const;              // every installed plugin that is not a MIDI instrument
    bool addEffect (int trackId, const PluginDescription&);      // at the end of the track's effects
    void removeEffect (int effectId);
    bool loadEffectAgain (int effectId);                         // one that could not be loaded, with the settings the song has for it. False: nothing done
    void moveEffect (int effectId, int by);                      // earlier (-1) or later (+1) in its track's chain

    /** Separate outputs: a plugin with several stereo outputs (a drum plugin with one per drum) can have each
        recorded on a track of its own. Pairs count from 0. */
    int outputPairsOf (const ValueTree& track) const;            // of the plugin of the member whose track this is (1 for most)
    Array<int> outputsInUse (const ValueTree& track) const;      // the pairs that have carried sound since the plugin was loaded
    int addOutputTracks (const ValueTree& beside, const Array<int>& pairs);   // returns how many tracks were made
    void setEffectBypassed (int effectId, bool bypassed);
    void openEffect (int effectId);                              // its own window (or that window to the front)
    void closeEffectWindow (int effectId);                       // its settings are kept first
    bool effectInOwnWindow (int effectId) const;
    void setEffectInPanel (int effectId);                        // the one the effects panel shows: its settings are kept like an open window's (0: none)
    std::shared_ptr<AudioProcessor> effectProcessor (int effectId) const;   // none while it is loading, or if it could not be loaded. Whoever shows its editor keeps this for as long as the editor lives
    std::function<void (int effectId)> onEffectGoing;            // its plugin is about to be let go: give its view up before this returns
    String effectStatus (int effectId) const;                    // empty when it is working; else "Loading..." or what went wrong

    float trackLevel (int trackId) const;        // 0..1 peak since last asked, for the meters

    // ---- a track's own input (docs/track-inputs-plan.md): an audio track with no player records an interface input
    //      of its own and plays it through its own effects, level, pan and bus, as Pro Tools and Logic do. Inputs are
    //      numbered as Member::inputChannel (from 0; the second device's from Engine::secondInputBase), so
    //      Engine::inputName names them. Message thread only. Phase 1: audio tracks; a MIDI track of no one is silent.
    /** Chooses a track's input: one (`left`), a pair (`left`, `right`), or none (-1). One undo step. False, nothing
        changed: a track with a player, a bus, a folder, a MIDI track; while a take is recorded or an export runs;
        a number out of range. A number the interface lacks is kept (trackInputProblem says so). An armed track
        left with nothing it could record is disarmed. */
    bool setTrackInput (int trackId, int left, int right = -1);
    /** Hear it: when armed (automatic), always (on), never (off). One undo step. Allowed during a take, like a
        mute: it changes what is heard, never what is recorded. Left to itself, an input a player in use also plays
        is not heard here (it is heard through that player): trackInputHeard is the answer as it stands. */
    bool setTrackMonitor (int trackId, Monitor);
    /** The one rule behind R, the armed tracks Record take records, and recordTarget: a player's track while its
        player is in the band (an output pair's while the plugin has that pair); a track of no one while its input
        is chosen and the interface has it. */
    bool canRecord (const ValueTree& track) const;
    /** R on a track of no one (a player's tracks are armed together: armMember). Not an edit. False: during a
        take, a track with a player, or arming one that cannot be recorded. */
    bool armTrack (int trackId, bool armed);
    /** A new audio track of no one, in one undo step, and its id (0: refused, during a take or an export). With
        `firstFree` it is on the first interface input no player in use plays and is armed, so Record take records it
        at once and it is heard (Hear it left to itself); with every input taken it has no input and is not armed.
        Otherwise on the input or pair given (-1: none, a track for files), armed if it can be recorded. An empty
        name: "Audio 1", the first number no track has. */
    static constexpr int firstFree = -2;
    int addAudioTrack (const String& name = {}, int left = firstFree, int right = -1);
    int firstFreeInput() const;                                  // what addAudioTrack would take now, or -1
    int interfaceInputs() const;                                 // how many of the interface's inputs a track can take now: inputs 0 to n-1
    String trackInputProblem (int trackId) const;                // "", "No input chosen", "Input 9 is not on this interface" (a pair: "Input 9 and Input 10 are..."; the second device's: "... is not connected")
    String trackInputSharedWith (int trackId) const;             // the players in use who play its input: "Yash's electric", or empty
    bool trackInputHeard (int trackId) const;                    // its input is in what is heard now (the rule of setTrackMonitor)
    float trackInputLevel (int trackId) const;                   // 0..1, the loudest sample that came in over the last reading (about 50 ms), before the effects
    /** The same for any interface input, for a meter at each socket. Asking switches every input's meter on, and
        they go off two seconds after the last asking (a track's own inputs are metered for as long as the song has
        them). One timer reads them all from the audio thread; any number of views may ask, as often as they like,
        and each is given the same figure. inputClipped: the input has reached full scale since clearInputClips
        (a latch, for a Clip light a click puts out). */
    float inputLevel (int input) const;
    bool inputClipped (int input) const;
    void clearInputClips();
    int trackInputDelay (int trackId) const;                     // how late its input is heard through its effects, its bus's and the Song master's, in samples (0: none). A take is not late.

    /** One take heard alone (Option-click a take lane): this track is heard as if it were soloed, whatever its mute,
        playing these clips (one take's pieces, muted or not) in place of what it plays. Not an edit, not saved,
        nothing to undo: it reaches the audio thread as a new snapshot. It ends with endAudition(), at Stop, at any
        edit of that track, when a take starts and when the song changes. False (nothing changed) during a take or
        an export, or for no such track or no clips. Message thread only. */
    bool auditionTake (int trackId, const Array<int>& clipIds);
    void endAudition();
    int auditionedTrack() const;                 // 0 when no take is heard alone

    // ---- backing: a song brought in from outside and separated into parts (docs/stem-split-plan.md; step M1, the model
    //      only: the helper that decodes and separates, the screens, and the engine's part channels (E1) come later).
    //      Message thread. Each refuses while a take is recorded (or counted in) or an export runs, as other edits do,
    //      with nothing changed and no undo step; laySeparation waits instead.
    struct Import
    {
        File file;                      // the Original, already at the song's rate (the helper converts it): copied into the
                                        // song's media/ unless it is there already. Never kept: only sourceName is
        String name;                    // "Everlong": the track's name, the IMPORT's, a new song's
        String sourceName;              // the file's own name as the user had it ("Everlong.m4a"), never its path
        double sourceRate = 0.0, lufs = std::numeric_limits<double>::quiet_NaN(), peak = std::numeric_limits<double>::quiet_NaN();
        int sourceChannels = 0;
        double gainDb = 0.0;            // the starting level (target minus measured, -12..0 dB: the helper's figure) for the Original and every part
    };
    /** One undo step, "Import <name>": the IMPORT, an audio track of no one named after it (`backing`, the starting level,
        no part) and a clip of the whole file at the song's start. Into the open song, or (intoNewSong) into a new song
        named after it, in a tab of its own, which is opened. Returns the IMPORT's id; 0, nothing changed: busy, a file
        that cannot be read, or one not at the song's rate (newSong: the device's), with message() saying which. */
    int importSong (const Import&, bool intoNewSong);
    /** Lays a finished separation from its manifest (`<media>/<Original's name>.split.json`, written by the helper):
          { "complete": true, "original": "Everlong.wav",
            "parts": [ { "file": "Everlong - Kick.wav", "name": "Kick", "part": "drums", "stem": "kick" }, ... ] }
        (other fields are the helper's and are not read here; a part's `part` that is no part name is laid as "other").
        As one undo step, "Separate <name>": a folder "Parts of <name>" where the Original was (in the folder the
        Original was in), the Original moved into it as its first row, muted (the owner, 2026-12-21), a closed folder
        "Drums" inside it for the kit pieces (part "drums" with any stem but "drums"), one track per part in the order
        vocals, drums, bass, guitar, keys, other (the manifest's order within each; `backing`, `part`, `stem`, the
        import's starting level, the centre) with a copy of each of the Original's clips (same place, trims, fades, gain,
        mute) playing the part's file. Undo puts the Original back where it was, sounding. The IMPORT is marked `separated` outside the undo step.
        Answers: `now`; `afterTake` (a take or an export is running in this song: laid when it ends); `whenOpened` (the
        manifest is another song's: laid when that song is next opened, if its IMPORT is there, not yet `separated` and
        without part tracks: undone parts are not laid again by opening); `refused` (no such import in the song, not
        complete, a part file missing, or its parts already laid). Called again for an import already `separated` whose
        parts are not in the song, it lays them again ("Add its parts" after Undo). */
    enum class Laid { refused, now, afterTake, whenOpened };
    Laid laySeparation (const File& manifest);
    /** "Mix them like other tracks" / "Leave each player's part out again": every track of the import loses its part (kept
        as partWas) or gets it back. One undo step each. False, nothing changed: busy, no such import, nothing to change. */
    bool mixPartsLikeOtherTracks (int importId);
    bool leavePartsOutAgain (int importId);
    /** A track's part by hand ("" for none): one undo step. False, nothing changed: busy, or Project::setPart refuses. */
    bool setTrackPart (int trackId, const String& part);
    /** Why a clip cannot be moved, trimmed or split alone now (Project::whyFixed), for the help line; empty when it can. */
    String whyClipFixed (int clipId) const;

    // ---- import and separate (docs/stem-split-plan.md steps J1, J2, H3; Design/05-studio.md Revision U). The helper does the
    //      work (Separation.h, MediaJobs); these are the screens' doors to it. Message thread.
    /** What the helper reads in the file's header (its length, rate, channels, or why it can't be read), on the message
        thread. Live Room never opens a stranger's file itself. */
    void readFileFacts (const File&, std::function<void (FileFacts)> then);
    enum class SeparateSetup { ready, notSetUp, damaged };
    SeparateSetup separateSetup() const;          // notSetUp: no helper or no model files in <data>/Models
    bool canImport() const;                       // the helper is there
    String separateTime (double seconds) const;   // "About 6 minutes" from this Mac's measured speed, "A few minutes" before
    int64 separateBytes (double seconds, int channels, bool alsoImport, int parts = 13) const;   // the disk a separation into that many parts needs, the recorder's headroom included
    int64 freeBytes() const;                      // on the songs' disk
    /** Import audio... (U2): the file is read by the helper into the open song or a new song named `name` (opened now; the
        Original is laid as one undo step, "Import <name>", once it is read), and with `separate` separated after it.
        intoEmpty: the open song has nothing in it and its own automatic name: the file goes there and the song takes its name.
        False, with message() saying why: no helper, a take or an export runs, no song could be made. */
    bool importAudio (const File& file, bool intoNewSong, const String& name, bool separate, PartsWanted parts = {});
    /** Import MIDI file... (owner, 2026-12-22: a song's drum part from a chart, heard through the drummer's own kit): every
        note and controller of a standard MIDI file, its own tempo changes followed to the sample, as one MIDI clip from
        the start of the song on this player's MIDI track (made if they have none), which is unmuted so it is heard
        through their instrument. One undo step, "Import MIDI file". `said`: what happened, or why nothing did
        (not a player who plays MIDI, an unreadable file, no notes, recording). */
    bool importMidi (const File& file, int memberId, String& said);
    /** Import Clone Hero song... (owner, 2026-12-22: "import from a folder for the clone hero song and it will
        automatically take care of everything"): the folder's song.ogg into a new song named from song.ini, separated
        when this Mac can; the chart's drums (DrumChart.h) on this drummer's MIDI track, timed by the chart's own tempo
        map, so they line up with the folder's own audio; and once the parts arrive, the song's own drums laid muted.
        `said`: what happened, or why nothing did. */
    bool importCloneHero (const File& folder, int drummerId, String& said);
    /** The players whose instrument plays MIDI (a drum kit, keys, any instrument plugin): who an imported MIDI file can
        go to, {member id, words for them}. */
    std::vector<std::pair<int, String>> midiPlayers() const;
    /** Separate instruments... (U3) on an imported track's clip (any audio clip of an IMPORT's Original). False with message(). */
    bool separateImport (int importId, PartsWanted parts = {});
    /** The import a clip plays the Original of (0: none). */
    int importOfClip (int clipId) const;
    /** What the separation of an import of the open song is doing (state none: nothing); separatingNow: the job running or
        first in line from any song, else a stopped one of the open song (the footer's message area). */
    Separating separating (int importId) const;
    Separating separatingNow() const;
    bool cancelSeparating (int importId = 0);     // 0: the one running
    bool carryOnSeparating (int importId);
    bool startSeparatingAgain (int importId);
    bool removeSeparating (int importId);
    /** For the screens: OFF FOR words of a part ("MASON", "YASH, MIKE", "3 PLAYERS", empty) from the players' mixes as they
        are now, and the names behind them. */
    StringArray playersWithoutPart (const String& part) const;

    /** Test copies only: the word "trackMix" of the test commands (`studio do=trackMix`) is passed on here, so a
        test changes a track's level, pan, mute or solo through the same one door as the headers and the strips
        (Arrange::setTrackMix, which puts itself here for as long as it lives). Nothing else calls it. */
    std::function<bool (int trackId, const String& property, const var& value, bool sameGesture)> trackMixDoor;
    /** Test copies only, likewise: the word "arrange" (`studio do=arrange verb=...`) is handed to the arrange view
        (Arrange::testDoor), and its answer is shown in the state as "arrange". Nothing else calls it. */
    std::function<var (const var& command)> arrangeDoor;

    // ---- pictures of the audio
    AudioThumbnailCache& thumbnails();
    AudioFormatManager& formats();

    /** A take while it is being recorded, for drawing it as it grows (the file itself can't be read for a
        thumbnail until it is closed). `start` is where the clip will begin on the timeline and `length` how much
        of it there is so far, in samples. Its picture is one lowest and one highest sample (-1..1, all channels
        together) for every `samplesPerPeak` samples from `start`; there are `numPeaks` of them so far.
        takeSoFar fills in `info` and appends the peaks from number `firstPeak` on to `minima` and `maxima` (pass
        how many you already have, so each call only brings the new ones). It returns false if that track is not
        being recorded. A MIDI track's take has a start and a length but no peaks. Message thread.
    */
    struct TakeSoFar
    {
        int64 start = 0, length = 0;
        int samplesPerPeak = 0, numPeaks = 0;
    };

    bool takeSoFar (int trackId, TakeSoFar& info, int firstPeak, std::vector<float>& minima, std::vector<float>& maxima) const;

    // ---- undo and redo. Go through these, not project().undo: while a recording is being made nothing may be
    //      undone or redone (the take is not on the timeline yet, and what is there must stay put), so both
    //      refuse then (false, with message() saying why) and canUndo/canRedo are false.
    bool canUndo() const;
    bool canRedo() const;
    bool undo();
    bool redo();

    /** While recordBand's take is being recorded: the name it will get ("Take 3"). Empty otherwise. */
    String recordingTakeName() const;

    // ---- what the user must be told
    /** The latest thing the user has to know about, in a sentence or two ready to show: a recording that stopped
        and why, a project that couldn't be saved, a damaged project opened from its backup, a disk nearly full,
        why Record or Play did nothing. Empty when there is nothing. It stays until clearMessage() is called or
        something newer replaces it (only the latest is kept); nothing else clears it, except that "couldn't save"
        goes by itself once a save succeeds. A change message is sent whenever it changes. Message thread.
    */
    String message() const;
    void clearMessage();

    /** Plays one note through that member's instrument plugin only (trying a note in the piano roll), on MIDI
        channel 1. It is let go by itself after about 0.4 s, or when the next one is asked for. Not recorded.
    */
    void audition (int memberId, int note, int velocity);

    // ---- export
    /** Renders a stretch of the timeline to WAV files faster than real time, exactly as it would play: the mix,
        and optionally a file per track. `progress` is called on the message thread with 0..1; returning false
        from it cancels. Returns false if it could not start (already exporting, or recording).
        includeBacking false: every track that came from an imported song (`backing`, the Original and its parts, whether
        mixed like other tracks or not) is left out of the export's own snapshot, so it is not in the mix and has no file
        of its own. The song has it again when the export ends. A song with no such track is exported as before.
    */
    bool exportMix (const File& folder, int64 from, int64 to, bool stemsToo,
                    std::function<bool (double)> progress, std::function<void (bool ok, String message)> finished,
                    bool includeBacking = true);
    bool isExporting() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Studio)
};
}
