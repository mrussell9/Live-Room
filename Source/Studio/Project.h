#pragma once

#include <JuceHeader.h>

/** A Studio project: what the band has recorded and how it is arranged on the timeline.

    It is a juce::ValueTree, so every screen can listen to it and every edit can be undone. Nothing here
    touches audio hardware or plugins: the timeline engine (Studio.h) reads a project and plays it.

    ON DISK   <Live Room's data folder>/Projects/<name>/project.xml      this tree
                                                       media/<name>.wav   the recordings its clips play
              Recordings are never altered or deleted by an edit: a clip is a window onto a file. So every
              edit is instant, undoable and safe.

    TIME      Every position and length is in samples at the project's sample rate (int64). Bars and beats
              are worked out from the project's tempo for display and snapping.

    THE TREE
      PROJECT    name, sampleRate, bpm, beatsPerBar, loopStart, loopEnd, loopOn, nextId
        TRACK    id, name, kind ("audio" | "midi" | "folder"), colour,
                 parent        the id of the folder this track is in (absent when it is in none)
                 A FOLDER is a TRACK of kind "folder": it has no clips and no sound of its own, only name, colour,
                 height, `open` (shown expanded), and mute and solo, which act on every track inside it. Its
                 tracks are the ones whose `parent` is its id; they always come straight after it in the tree.
                 member        the uid of the band member's instrument this track belongs to (Member::uid), or ""
                 input         a track of no one (member ""), audio, not a bus: the interface input it records, numbered
                               as Member::inputChannel is (from 0; the second device's from Engine::secondInputBase, 1000).
                               Absent: none (a track for files)
                 inputRight    with input: a stereo pair, `input` its left side. Absent: mono
                 monitor       a track of no one, audio or MIDI, not a bus: "on" or "off" (hearing its input); absent:
                               automatic (heard while armed). input, inputRight and monitor are ignored on every other
                               track and never written there (docs/track-inputs-plan.md section 1)
                 source        "wet"  recorded after the instrument's plugin: plays straight into the mix
                               "dry"  recorded before it (the bare input from the interface): plays straight
                                      into the mix too, as it was recorded, to be built on with effects
                               (a "midi" track always plays through its member's instrument plugin)
                 gainDb, pan (-1..1), mute, solo, armed, height
                 recordedDb, recordedPan    a wet track with a player, and a track of one output pair of their
                               plugin: the player's Main mix level and pan this track last took. It is made with
                               them as its own gainDb and pan, takes them again at a take for as long as its own
                               are still these (see levelUntouched), and plays at its own gainDb and pan alone:
                               nothing is worked out from these two. Absent on every other track, and on a track
                               from before they were kept, which is then never moved by a take.
          CLIP   id, name, start, length,
                 file          audio: the recording's file name inside media/
                 offset        audio: where in that file the clip begins. midi: how much of its own start is trimmed
                 gainDb, fadeIn, fadeOut (samples), mute,
                 take          clips recorded over the same stretch share a take group (an id); one of a group
                               is heard, the others are kept muted beneath it
                 pass          the id of the BANDTAKE this clip was recorded in, when it was recorded as part of
                               the whole band's take (absent otherwise)
            NOTE   t, length (samples from the clip's untrimmed start), note (0..127), velocity (1..127),
                   channel (1..16, 1 if absent)                                                            midi clips only
            CC     t, number, value, channel                                                               midi clips only
            EVENT  t, status, d1, d2, channel    every other channel message, kept as it arrived:          midi clips only
                   status is "polyAftertouch" (d1 note, d2 pressure: how an electronic kit chokes a cymbal),
                   "aftertouch" (d1 pressure), "pitchBend" (d1 = 0..16383) or "program" (d1 number)
          AUTOMATION   parameter ("gain" | "pan")
            POINT      t (timeline samples), value (gain: dB, pan: -1..1)
        MARKER   id, t, name
        BANDTAKE id, name ("Take 3"), start, length (samples), when (ISO date and time)
                 One pass of "record the band": every clip recorded in it carries its id as `pass`. Choosing a
                 band take un-mutes its clips on every track and mutes the clips of every other band take
                 entirely, so the whole band changes take at once.
          LEFTOUT  member, name ("Mason's vocals"), why ("No input chosen": Studio::notChosen's words)
                   an instrument in use that this band take left out, and why (written by recordBand)
        IMPORT   id, name ("Everlong"), file (the Original in media/, at the song's rate), sourceName (the file's own
                 name, never its path), sourceRate, sourceChannels, lufs, peak (absent when not measured), when (ISO),
                 gainDb (the starting level the Original and every part of it were given), separated (written when its
                 parts were laid, the manifest's file name; NOT undone with them, so a song opened again does not lay
                 them a second time). A song brought in from outside (docs/stem-split-plan.md appendix A 2).

    BACKING (docs/stem-split-plan.md appendix A 2; all optional: a song without them is read and written as before)
      TRACK backing   the id of the IMPORT this track came from: its Original (no `stem`) or one of its parts (`stem`)
            part      "drums" | "bass" | "guitar" | "keys" | "vocals" | "other": who leaves it out of their headphones
                      (the engine's part channels, step E1). Only on an audio track of no one with no input of its own,
                      not a bus or a folder (takesPart); dropped when a song is opened elsewhere and when the track is
                      given a player. Absent: none (the track plays through its bus and the Song master as any other)
            partWas   the part it had before "Mix them like other tracks" cleared it, for "Leave each player's part out
                      again" to give back
            stem      the leaf's own name ("kick", "leadVocals"), for the chart and for display
      CLIP adds       on a part's track: a stretch moved here from another part (moveStretch). It plays together with
                      whatever lies beneath it on the track, and nothing laid over it later cuts it away (elsewhere the newer
                      of two overlapping clips is the one heard). Clips of different files on one part's track never cut
                      each other either, for the songs moved before `adds` was written.
        GAP           from, to (samples in the clip's FILE, so trimming and splitting keep it in place): a stretch moved out
                      of this clip to another part. Not heard; at each end the clip crosses over with the moved stretch
                      linearly in `fadeIn` samples (one fades out as the other fades in, so the parts still add up).
                      The clip itself stays whole: the part keeps the song's length (owner, 2026-12-22).
      THE PARTS MOVE TOGETHER  While any track of an IMPORT has a part, the clips of all its tracks (the Original's too) are
                      an edit group: moving, trimming and splitting one alone would stop them adding up, so until the
                      views move them together the model refuses it (whyFixed).

      PARTSENDS       What players changed of this song's parts in their own mixes (step E1, the engine's part channels):
        PARTSEND      member (the listener's uid), part, gainDb, mute. One for each part a player set by hand; none: that
                      part is automatic in their mix (off while they play an instrument of its kind; Engine::partMutedByRule).
                      Written by Studio::Impl::keepPartSend straight onto the tree: not an edit, nothing to undo, and no
                      new snapshot (the audio thread never sees it: the engine turns it into a send's gains). The one
                      PARTSENDS node is added at the end of the song's children the first time it is needed and never
                      removed or moved, so no undo step's place among them shifts. A song with none has no node.

    THE SONG MASTER  Every song has one (a bus with `master`, named "Song master"): made with the song, given to a song
                 opened without one (not an undo step), never removed and never put in a folder.
    COPIES       A player's wet track and their dry (or MIDI) track in the same folder are one instrument recorded two
                 ways: the second is the wet one's COPY (copyOf, wetOf). It is folded under the wet track unless the
                 wet track has `showCopy`. Which of the two is heard is their mutes (Hear dry / Hear wet).
*/
namespace studio
{
namespace ids
{
    #define STUDIO_ID(name) inline const Identifier name { #name };
    STUDIO_ID (PROJECT) STUDIO_ID (TRACK) STUDIO_ID (CLIP) STUDIO_ID (NOTE) STUDIO_ID (CC) STUDIO_ID (EVENT)
    STUDIO_ID (AUTOMATION) STUDIO_ID (POINT) STUDIO_ID (MARKER)
    STUDIO_ID (id) STUDIO_ID (name) STUDIO_ID (sampleRate) STUDIO_ID (bpm) STUDIO_ID (beatsPerBar)
    STUDIO_ID (loopStart) STUDIO_ID (loopEnd) STUDIO_ID (loopOn) STUDIO_ID (nextId)
    STUDIO_ID (kind) STUDIO_ID (colour) STUDIO_ID (member) STUDIO_ID (source)
    STUDIO_ID (gainDb) STUDIO_ID (pan) STUDIO_ID (mute) STUDIO_ID (solo) STUDIO_ID (armed) STUDIO_ID (height)
    STUDIO_ID (start) STUDIO_ID (length) STUDIO_ID (file) STUDIO_ID (offset)
    STUDIO_ID (fadeIn) STUDIO_ID (fadeOut) STUDIO_ID (take)
    STUDIO_ID (t) STUDIO_ID (note) STUDIO_ID (velocity) STUDIO_ID (number) STUDIO_ID (value) STUDIO_ID (parameter)
    STUDIO_ID (channel) STUDIO_ID (status) STUDIO_ID (d1) STUDIO_ID (d2)
    STUDIO_ID (parent) STUDIO_ID (open) STUDIO_ID (BANDTAKE) STUDIO_ID (pass) STUDIO_ID (when)
    STUDIO_ID (FX) STUDIO_ID (plugin) STUDIO_ID (state) STUDIO_ID (bypass)
    STUDIO_ID (bus) STUDIO_ID (master) STUDIO_ID (output) STUDIO_ID (SEND) STUDIO_ID (to)
    STUDIO_ID (pluginOut) STUDIO_ID (recordedDb) STUDIO_ID (recordedPan) STUDIO_ID (doubled)
    STUDIO_ID (showCopy) STUDIO_ID (LEFTOUT) STUDIO_ID (why)
    STUDIO_ID (input) STUDIO_ID (inputRight) STUDIO_ID (monitor)
    STUDIO_ID (IMPORT) STUDIO_ID (sourceName) STUDIO_ID (sourceRate) STUDIO_ID (sourceChannels) STUDIO_ID (lufs)
    STUDIO_ID (peak) STUDIO_ID (separated) STUDIO_ID (backing) STUDIO_ID (part) STUDIO_ID (partWas) STUDIO_ID (stem)
    STUDIO_ID (PARTSENDS) STUDIO_ID (PARTSEND) STUDIO_ID (GAP) STUDIO_ID (from) STUDIO_ID (adds) STUDIO_ID (drumChart)
    #undef STUDIO_ID
}

/** When a track of no one plays the input it records (its `monitor`): automatic is while it is armed. */
enum class Monitor { automatic, on, off };

//==============================================================================
class Project final
{
public:
    Project();   // an empty, unsaved project at 48 kHz, 120 bpm, 4 beats to the bar
    ~Project();

    /** Projects live side by side in one folder. `create` makes a new one (adding a number to the name if it
        is taken); `open` reads one. Both return false, leaving this project as it was, if that can't be done.
    */
    static StringArray namesIn (const File& projectsFolder);
    bool create (const File& projectsFolder, const String& name, double sampleRate, double bpm, int beatsPerBar);
    bool open (const File& projectFolder);
    /** Gives this project, as it stands (an unsaved one included), a folder of its own under a new name, and saves
        it there. Media it already has is copied across. The undo history is kept. False if it can't be done.
    */
    bool saveAs (const File& projectsFolder, const String& name);
    bool rename (const String& newName);   // renames its folder; false if the name is taken or it has no folder
    bool save();                         // writes project.xml (safely: a failed write never loses the last good one)
    bool isDirty() const;                // changed since it was last saved or opened
    File folder() const;                 // empty until created or opened
    int timesOpened() const              { return opened; }   // another song stands here when this has changed; not when the same one was given a folder or a name
    File mediaFolder() const;
    File mediaFile (const String& fileName) const;
    File newMediaFile (const String& wantedName) const;   // a name in media/ that isn't in use ("John - Bass 3.wav")

    ValueTree tree;                      // the PROJECT. Listen to it; change it only through the functions below,
    UndoManager undo;                    // so that every change can be undone and ids stay unique.

    String name() const;
    double sampleRate() const;
    double bpm() const;
    int beatsPerBar() const;
    void setTempo (double bpm, int beatsPerBar);
    bool setSampleRate (double rate);    // only while the project has no clips; false otherwise
    int64 length() const;                // the end of the last clip
    double samplesPerBeat() const;
    int64 snapToBeat (int64 position, double fractionOfBeat = 1.0) const;   // the nearest grid line
    String barsBeats (int64 position) const;                                // "12.3" (bar.beat), counting from 1
    void setLoop (int64 from, int64 to, bool on);

    /** Each group of calls made for one action by the user starts with this, so one undo takes it all back. */
    void beginEdit (const String& whatItIs);

    /** Sets one property of a track, clip, note, point or marker, undoably and checked: a track's name, gainDb,
        pan, mute, solo, armed, height, colour, member or source (wet/dry, audio tracks only), input, inputRight or
        monitor (see setInput), part (see setPart), stem, backing (an IMPORT's id, 0 for none); a clip's name, gainDb
        or mute; a marker's name or t. Anything
        that has its own function below (a clip's start, length, offset, fades, take...) is refused here, as is
        any property the node doesn't have. Returns false if refused.
        A track's recordedDb and recordedPan are refused too, and setting gainDb or pan leaves them as they are:
        that is how a track whose level or pan was changed here is told from one that still has what it took
        (takeLevel, levelUntouched).
    */
    bool set (const ValueTree& node, const Identifier& property, const var& value);

    // ---- tracks
    int numTracks() const;
    ValueTree track (int index) const;
    ValueTree trackWithId (int id) const;
    ValueTree addTrack (const String& name, const String& kind, const String& memberUid, const String& source, int atIndex = -1);
    void removeTrack (const ValueTree& track);                               // never the Song master
    void removeFolder (const ValueTree& folder);                             // the folder and every track in it; a band take left with nothing goes too
    void moveTrack (const ValueTree& track, int toIndex);
// ---- effects: plugins on an audio track (wet or dry), in the order the sound passes through them.
    //      A track keeps an FX child for each: id, name, plugin (which one, as the plugin list names it),
    //      state (its settings, base64), bypass.
    ValueTree addEffect (const ValueTree& track, const String& pluginIdentifier, const String& name);   // invalid unless an audio track
    void removeEffect (const ValueTree& effect);
    void moveEffect (const ValueTree& effect, int by);                       // earlier (-1) or later (+1) in the order the sound passes through them
    void setEffectBypassed (const ValueTree& effect, bool bypassed);
    void setEffectState (const ValueTree& effect, const String& base64);     // not an edit: it is not undone
    ValueTree effectWithId (int id) const;
    Array<ValueTree> effectsOf (const ValueTree& track) const;

    // ---- buses. A BUS is an audio track with `bus` set: other audio tracks can play INTO it instead of the main mix
    //      (their `output` is its id), or send a share of their sound to it as well (a SEND child: to, gainDb), so
    //      several tracks can share one reverb or be shaped together. It has volume, pan, mute, solo and effects
    //      like any track. One bus can be the MASTER (`master` set): everything the Studio's audio tracks and buses
    //      play passes through it last. Only a track that is not itself a bus has an output or sends.
    struct Send { ValueTree bus; double gainDb = 0.0; };
    bool isBus (const ValueTree& track) const;
    bool isMaster (const ValueTree& track) const;
    ValueTree addBus (const String& name, bool master);                      // invalid if a master is asked for and there is one
    ValueTree masterTrack() const;                                           // every song has one (see THE SONG MASTER)
    Array<ValueTree> buses() const;                                          // those a track can play into or send to (not the master)
    void setOutput (const ValueTree& track, const ValueTree& busOrInvalid);  // invalid: the main mix (through the master, if there is one)
    ValueTree outputOf (const ValueTree& track) const;                       // the bus it plays into, or invalid
    void setSend (const ValueTree& track, const ValueTree& bus, double gainDb, bool on);
    Array<Send> sendsOf (const ValueTree& track) const;
        ValueTree trackFor (const String& memberUid, const String& kind, const String& source) const;   // the first such, or invalid
    Array<ValueTree> tracksFor (const String& memberUid, const String& kind, const String& source) const;   // all such, in order

    // ---- folders. A folder is a TRACK of kind "folder": it holds no clips, and other tracks sit inside it
    //      (each has `parent` = the folder's id, 0 or absent when it is in none). A folder can be inside another;
    //      tracksIn gives a folder's tracks at every depth. In the tree a folder's tracks
    //      always come straight after it, in order; moveTrack on a folder moves them with it. Removing a folder
    //      lets its tracks out, it does not remove them. A folder has `open` (shown expanded), which set() takes,
    //      as it does a folder's name, mute, solo, colour and height. A folder's mute and solo act on all inside it.
    ValueTree addFolder (const String& name, int atIndex = -1);
    void setParent (const ValueTree& track, const ValueTree& folderOrInvalid);   // puts a track in a folder, or takes it out
    Array<ValueTree> tracksIn (const ValueTree& folder) const;
    ValueTree folderOf (const ValueTree& track) const;                       // invalid if it is in none
    bool isInside (const ValueTree& track, const ValueTree& folder) const;   // at any depth

    // ---- separate outputs. A member's plugin can have several stereo outputs (a drum plugin: one per drum).
    //      An audio track with `pluginOut` = n records output pair n of its member's plugin (pairs count from 1)
    //      instead of the whole sound. It is not one of the member's own two tracks: tracksFor / trackFor never
    //      give it. It is made muted, since the member's main track already holds everything.
    int pluginOutOf (const ValueTree& track) const;                          // 0 for an ordinary track
    ValueTree addOutputTrack (const String& name, const String& memberUid, int pair, int atIndex = -1);
    Array<ValueTree> outputTracksFor (const String& memberUid) const;
    Array<ValueTree> foldersAbove (const ValueTree& track) const;            // the folder it is in, the one that is in, ... outermost last

    // ---- a track's own input (docs/track-inputs-plan.md). A track of no one (member "") records an interface input of
    //      its own, as in Pro Tools or Logic: `input` (and `inputRight` for a pair) on an audio track that is not a bus,
    //      `monitor` on an audio or MIDI track that is not a bus. On any other track they are refused, read as none and
    //      dropped when a song is opened; set() giving a track a player drops them too, in the same step. Numbers are
    //      inputs as Member::inputChannel counts them (0..; the second device's from 1000). Whether the interface has the
    //      input is not asked here: a number it lacks is kept (a song opened on another interface), the engine leaves
    //      it out. Each is one undoable change (the caller's beginEdit), and set() takes the three properties as well:
    //      input (-1: none, and no pair), inputRight (-1: mono; needs an input and another number), monitor ("on",
    //      "off", "automatic").
    static constexpr int highestInput = 1999;
    bool takesInput (const ValueTree& track) const;                          // an audio track of no one, not a bus
    bool takesMonitor (const ValueTree& track) const;                        // an audio or MIDI track of no one, not a bus
    bool setInput (const ValueTree& track, int left, int right = -1);        // left -1: none. False if refused (right == left, out of range, not such a track)
    int inputOf (const ValueTree& track) const;                              // -1: none
    int inputRightOf (const ValueTree& track) const;                         // -1: mono or none
    bool setMonitor (const ValueTree& track, Monitor);                       // automatic removes the property
    Monitor monitorOf (const ValueTree& track) const;                        // automatic on a track that takes none

    // ---- the level a recording took. What is recorded is taken before the player's Main mix level and pan, so a
    //      wet track (and a track of one output pair) is given them as its OWN level and pan when it is made, and
    //      plays at its own alone from then on: a level moved on the Mixes tab, the Stage or a phone afterwards
    //      changes the live sound and not the song. `recordedDb` and `recordedPan` keep what was taken, to be read
    //      (the inspector's "Recorded at ...") and to tell whether the Studio has changed the track since.
    //      A dry track, a MIDI track, a bus and a track of no one never take a level.
    bool takesLevel (const ValueTree& track) const;                          // an audio track that is wet (or one output pair), not a bus
    bool takeLevel (const ValueTree& track, double db, double pan);          // gainDb, pan, recordedDb and recordedPan together, undoably; false if it is not such a track
    bool hasRecordedLevel (const ValueTree& track) const;
    double recordedDb (const ValueTree& track) const;                        // 0 if it has none
    double recordedPan (const ValueTree& track) const;
    /** True while the track's own level and pan are still the ones it last took and it has no level or pan
        automation: a take may then give it the player's level and pan again. False once either was changed in
        the Studio, and for a track that never took any.
    */
    bool levelUntouched (const ValueTree& track) const;

    // ---- copies (see COPIES above). A wet track: an audio track with `source` wet that belongs to a player, is no bus
    //      and records no output pair. Its copy: the same player's dry audio track or MIDI track in the same folder
    //      (the first such). Both invalid when there is none.
    ValueTree copyOf (const ValueTree& wetTrack) const;
    ValueTree wetOf (const ValueTree& copy) const;
    bool copyShown (const ValueTree& wetTrack) const    { return wetTrack.getProperty (ids::showCopy, false); }
    void showCopy (const ValueTree& wetTrack, bool show);                    // undoably (absent when folded)

    // ---- band takes. Clips recorded in one pass of "record the band" share `pass` (an id) on each CLIP, and the
    //      project keeps a BANDTAKE child per pass: id, name ("Take 3"), start, length, when (ISO date and time).
    //      Choosing a band take makes it the one heard on every track at once (chooseTake on each of its clips).
    Array<ValueTree> bandTakes() const;                                      // oldest first
    ValueTree addBandTake (int64 start, const String& name = {});            // name: "Take N" if empty
    void setPass (const ValueTree& clip, const ValueTree& bandTake);
    Array<ValueTree> clipsOf (const ValueTree& bandTake) const;
    void chooseBandTake (const ValueTree& bandTake);
    ValueTree chosenBandTake() const;                                        // the one whose clips are all heard, or invalid
    void removeBandTake (const ValueTree& bandTake);                         // and its clips (the files stay on disk)
    struct LeftOut { String member, name, why; };
    void addLeftOut (const ValueTree& bandTake, const LeftOut&);             // undoably, as part of the take
    std::vector<LeftOut> leftOutOf (const ValueTree& bandTake) const;

    // ---- clips. Every function keeps a clip inside its file (audio) and its length above zero.
    ValueTree addAudioClip (const ValueTree& track, const String& fileName, int64 start, int64 length, int64 offset = 0);
    ValueTree addMidiClip (const ValueTree& track, int64 start, int64 length);
    ValueTree clipWithId (int id) const;
    void removeClip (const ValueTree& clip);
    void moveClip (const ValueTree& clip, int64 newStart, const ValueTree& toTrack = {});   // to a track of the same kind only
    void trimClip (const ValueTree& clip, int64 newStart, int64 newEnd);   // moves an edge without moving what is heard
    ValueTree splitClip (const ValueTree& clip, int64 at);                 // returns the new right-hand part (invalid if `at` is outside)
    ValueTree duplicateClip (const ValueTree& clip, int64 newStart);
    void setFades (const ValueTree& clip, int64 fadeIn, int64 fadeOut);
    /** A take recorded with the player's Doubler on (docs/stage4-plan.md 1.4): its wet clip is marked, undoably (in the
        take's own step), and keeps the mark through splits and copies. Dry, MIDI and output clips are never marked.
        A TRACK is doubled while any clip heard on it (not muted) is: its pan and pan curve are then not used (the
        snapshot is given the centre); they are kept, and come back when another take is chosen. */
    void markDoubled (const ValueTree& clip);
    bool isDoubled (const ValueTree& track) const;
    Array<ValueTree> clipsOverlapping (const ValueTree& track, int64 from, int64 to) const;

    // ---- takes
    int newTakeGroup();
    Array<ValueTree> takesOf (const ValueTree& clip) const;                // every clip of its group, itself included
    void chooseTake (const ValueTree& clip);                               // this one is heard; those of its group that overlap it are muted
    void setTakeGroup (const ValueTree& clip, int group);                  // puts a clip in a group (used when recording over something)

    // ---- midi
    ValueTree addNote (const ValueTree& clip, int64 t, int64 length, int note, int velocity, int channel = 1);
    void removeNote (const ValueTree& note);
    void moveNote (const ValueTree& note, int64 t, int64 length, int noteNumber, int velocity);
    ValueTree addCC (const ValueTree& clip, int64 t, int number, int value, int channel = 1);
    void removeCC (const ValueTree& cc);
    ValueTree addEvent (const ValueTree& clip, int64 t, const String& status, int d1, int d2, int channel = 1);
    void removeEvent (const ValueTree& event);

    // ---- automation
    ValueTree automation (const ValueTree& track, const String& parameter, bool createIfMissing);
    ValueTree addPoint (const ValueTree& automation, int64 t, double value);   // kept in order of time
    double valueAt (const ValueTree& automation, int64 t, double valueIfEmpty) const;   // straight lines between points
    void movePoint (const ValueTree& point, int64 t, double value);            // kept in order of time
    void removePoint (const ValueTree& point);

    // ---- markers
    ValueTree addMarker (int64 t, const String& name);
    void removeMarker (const ValueTree& marker);

    // ---- backing: a song brought in from outside and the parts separated from it (see BACKING above). Each change is
    //      undoable (the caller's beginEdit). Studio.h has the calls the screens use; these are the model's own rules.
    static const StringArray& partNames();                                   // drums, bass, guitar, keys, vocals, other
    struct ImportInfo
    {
        String name, file, sourceName;                                       // file: a plain name in media/
        double sourceRate = 0.0, lufs = std::numeric_limits<double>::quiet_NaN(), peak = std::numeric_limits<double>::quiet_NaN();
        int sourceChannels = 0;
        double gainDb = 0.0;
    };
    ValueTree addImport (const ImportInfo&);                                 // invalid if the name or file is not usable
    Array<ValueTree> imports() const;
    ValueTree importWithId (int id) const;
    ValueTree importOf (const ValueTree& track) const;                       // the IMPORT its `backing` names, or invalid
    ValueTree originalOf (const ValueTree& import) const;                    // its track with `backing` and no `stem`, or invalid
    Array<ValueTree> partTracksOf (const ValueTree& import) const;           // its tracks with a `stem`, in order
    bool hasBacking (const ValueTree& track) const;                          // it came from an IMPORT (its `backing`)
    bool takesPart (const ValueTree& track) const;                           // an audio track of no one with no input, not a bus
    /** Gives a track its part, or takes it away ("" or "none"). False, nothing changed: not such a track, or not one of
        partNames(). Also through set (track, "part", ...). */
    bool setPart (const ValueTree& track, const String& part);
    String partOf (const ValueTree& track) const;                            // "" for none
    /** "Mix them like other tracks": every track of the import loses its part (kept as partWas), so they play through
        their buses and the Song master and every player hears them in the Song channel. False if none had a part. */
    bool mixLikeOtherTracks (const ValueTree& import);
    /** "Leave each player's part out again": gives back the parts mixLikeOtherTracks took. False if none was taken. */
    bool leavePartsOutAgain (const ValueTree& import);
    bool partsInForce (const ValueTree& import) const;                       // some track of it has a part: its clips move together
    /** Why this clip may not be moved, trimmed or split on its own now, in words for the help line, or empty when it may:
        "The parts move together: not yet." (THE PARTS MOVE TOGETHER). moveClip, trimClip and splitClip refuse it. */
    String whyFixed (const ValueTree& clip) const;
    /** "Move the looped stretch to": what the separation put in the wrong part (owner, 2026-12-22: R U Mine's opening
        guitar in Backing vocals) is moved by hand to another part of the same song. Every clip heard on `fromTrack`
        (not muted) over [from, to) is given a GAP there and stays whole; the stretch goes to `toTrack` as a clip of its
        own (`adds`), at the same place, from the same file, with the same gain, playing together with what is there.
        At each end the two cross over linearly in `crossfade` samples, so the parts still add up to the Original
        sample for sample and neither part clicks when heard alone. Both tracks must be parts (`stem`) of the same
        IMPORT and audio. False, nothing changed: not such tracks, nothing heard there, or from >= to. The caller's
        beginEdit makes it one undo step. */
    bool moveStretch (const ValueTree& fromTrack, const ValueTree& toTrack, int64 from, int64 to, int64 crossfade);

private:
    int takeId();
    bool giveMaster();                   // a Song master where there is none, not undoably; true if one was made
    File projectFolder;
    int opened = 0;
    bool dirty = false;
    struct Watcher;
    std::unique_ptr<Watcher> watcher;    // notes changes, for isDirty()

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Project)
};

//==============================================================================
/** COLOUR CODING. How the Studio colours its tracks is a setting of the app, not of a song (Engine keeps it):
      instrument   by what the track is, read from its NAME ("Bass", "Lead guitar", "Snare"...). A name that says
                   nothing takes the instrument its player plays; with neither, the scheme's neutral colour.
      player       one colour for each band member with tracks in the song
      own          the colour each track was given by hand (its right-click menu), as before there were schemes
    A scheme is a set of colours to do that with.
*/
enum class ColourBy { instrument, player, own };

struct ColourScheme
{
    const char* name;
    uint32 colours[8];   // drums, guitar, bass, keys, vocals (the order of InstrumentType), anything else, and two more players
};

const std::vector<ColourScheme>& colourSchemes();
constexpr int neutralColour = 5;

/** The instrument a track's name speaks of, as an InstrumentType (0 drums, 1 guitar, 2 bass, 3 keys, 4 vocals), or -1. */
int instrumentInName (const String& trackName);

/** The colour a track was given by hand: every track of one band member takes that of the member's first track. */
Colour ownColourOf (const ValueTree& track);

/** The colour a track is drawn in. `instrumentOfMember` says what a member (by uid) plays, or -1 if they are not here. */
Colour colourFor (const ValueTree& track, ColourBy by, int scheme, const std::function<int (const String& memberUid)>& instrumentOfMember);
}
