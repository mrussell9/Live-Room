#pragma once
#include <array>

#include <JuceHeader.h>

/** Live Room's own amp (docs/nam-plan.md): the Neural Amp Modeler engine built in, shown as "Neural Amp Modeler", hosted
    exactly like a plugin. A third plugin format inside the app (`amp::Format`, named "Live Room") offers one plugin,
    `amp::Processor`: mono in, mono out, no MIDI, no added delay at 48 kHz. Everything built for plugins (the plugin
    list, kept settings, scenes, saved players, wet and dry takes, the phones' parameters) works on it unchanged.

    The signal, in order:  input meter -> Input (a level, -12 to +12 dB, for an instrument that comes in quiet or
    hot) -> Transpose (whole semitones, -12 to +12, our own pitch shifter: AmpTranspose.h; at 0 the samples are not
    touched) -> the gate listens (to the clean input, after Input and Transpose) -> the board (the boost pedal, clean
    gain and a low cut, and up to three pedals of the band's own, each a .nam file with our own Drive, Tone, Blend
    and Level around it, in the board's order: docs/nam-plan.md 5d) -> Gain (the level going into the amp sound) -> the amp sound (a .nam model), its steady offset taken out and its loudness
    evened out -> the gate closes here -> Bass, Middle, Treble, Presence (our own equaliser) -> the cab (a .wav
    response, juce::dsp::Convolution) -> Volume -> Output -> output meter.

    Input stands first, as the input knob of the amp plugins players know does: everything after it, the gate's
    threshold included, is then set against the level Input has made, so a preset made on one guitar suits another
    once Input is set for it. The input meter stays before it: it shows what the interface gives.

    Sounds are files (`amp::Library`): an amp sound is a .nam, a cab is a .wav, and the amp's settings name each by
    the SHA-256 of its contents, with the name people see beside it. The settings never hold the sound itself.

    Real-time rules (docs/realtime-rules.md; docs/nam-plan.md 2.5): a model or a cab is read, built, sized and freed
    on the amp's loader thread only. It reaches the audio thread through one atomic pointer (`incoming`), is taken at
    the start of a block, and the one it replaces leaves through another (`outgoing`) for the loader to free. The
    audio thread takes no lock, allocates nothing and frees nothing. Only Amp.cpp sees NeuralAmpModelerCore.
    A board's pedals cross the same way, all of them and their order in one object (`Board`), so that the order and
    the models change on the same sample; an amp sound and a board that arrive together are one dip.
*/
namespace amp
{
struct LoaderHeld;
class Processor;

/*  What people see (the owner, 2026-12-12): "Neural Amp Modeler" in the plugin list, on the Sound card, on phones and
    in anything said about it; "NAM" only where space is tight; under the name, in grey, "Built in · plays .nam amp
    sounds" (the description's maker line, which is where the plugin list takes its grey line from). No other name
    for it is shown anywhere. A saved band knows it by the format's name and the number, never by these words. */
inline constexpr const char* formatName = "Live Room";
inline constexpr const char* pluginName = "Neural Amp Modeler";
inline constexpr const char* shortName = "NAM";
inline constexpr const char* makerLine = "Built in \xc2\xb7 plays .nam amp sounds";   // (UTF-8)
inline constexpr const char* pluginIdentifier = "amp";      // (the description's "file": there is none)
inline constexpr int pluginUid = 0x4c52416d;                 // "LRAm"

/** The one plugin this format offers, as Live Room describes any plugin. */
PluginDescription description();
bool isAmp (const PluginDescription&);

/** Full or Lite, for every amp in the app (docs/nam-plan.md 2.6: one rule for the whole band, decided by the engine,
    no control for a player). Only sounds that hold both sizes (the A2 kind) change; the others play as they are.
    Applies to sounds loaded from now on. Message thread. */
enum class Quality { full, lite };
void setQuality (Quality);
Quality quality();

//==============================================================================
/** One sound file known to Live Room. */
struct Sound
{
    String id;                     // SHA-256 of the file's contents, 64 hex characters: what settings name it by
    String name;                   // what people see
    bool cab = false;              // a cab (.wav) and not an amp sound (.nam)
    bool includesSpeaker = false;  // an amp sound that says it was captured with its speaker: the cab is switched off for it
    int64 bytes = 0;
    /*  How it looks (picture only, Design/07 A5 and A7): which of the rendered heads stands for an amp sound ("plain",
        "bright", "dark", "bass") or which cab for a cab ("1x12", "2x12", "4x12", "4x10"). Empty: the default (plain,
        2x12). The band's, kept in index.xml; it changes no sound. */
    String look;
    /*  What one of it costs alone on this Mac, as a share of real time (pieces of 64 at 48 kHz), measured when it was
        added and kept in index.xml: what the band's count adds up (docs/nam-plan.md 5d 3.3). 0: not measured yet (a
        sound from before this, or a folder brought without its index); it then counts as `Library::unmeasuredCost`
        until the loader has measured it. Cabs have none.
        Since docs/nam-plan.md 5d 15b this is WHAT COUNTS, worked out from the two figures below and this Mac's
        reference (`Library::reference`): `timed` times the reference over `beside`. It is what the band's count,
        the bar a file must stay under alone and the page read; it moves, with nothing measured again, when this
        Mac's reference is found lower. */
    double cost = 0.0;
    /*  As measured, and kept in index.xml (`cost` and `beside` there): the file's own figure, and what the
        app's fixed reference work cost where the file cost that: the file's figure over the middle of the ratios
        of the measurement's sixteen windows (5d 15c). A Mac that is slowed while it measures (Low Power Mode, a
        hot Mac, a slow core) is slow for both. 0: not measured. */
    double timed = 0.0, beside = 0.0;
};

//==============================================================================
/*  Pedals of the band's own (docs/nam-plan.md 5d): a .nam file made from a real pedal, played on the amp's board,
    before the amp sound. A saved pedal is the band's: its file in `<data folder>/Pedals/` under its fingerprint,
    with its look in `index.xml` beside it. The pedal is its file: its id is the file's fingerprint. */
inline constexpr int pedalPlaces = 3;                 // added pedals on one board (with the Boost: four in a row)
inline constexpr const char* boostId = "boost";       // how `setBoard` and the lists name the Boost, which is no file

/** What the maker of a pedal sets. Everything but the file can be changed later (`Library::updatePedal`). */
struct PedalLook
{
    String name;                                      // printed on the pedal
    bool drive = false, tone = false, blend = false;  // which knobs it has beside Level, which every pedal has
    String paint, knobStyle, light;                   // by their ids in the art's tables (page.json); kept as given
};

struct Pedal
{
    String id;                     // SHA-256 of the file's contents
    PedalLook look;
    double cost = 0.0;             // as Sound::cost (what counts), measured as a pedal plays (at the smaller size if it has two)
    double timed = 0.0, beside = 0.0;   // as Sound's: the two figures as measured, kept in the index
    String gear;                   // what the file says it is (its gear_type), as read; often empty or wrong
    int64 bytes = 0;
};

/** What the loader found out about a file a player wants to make a pedal of. */
struct PedalAdded
{
    bool ok = false;
    String error;                  // one plain sentence when refused
    String detail;                 // what the engine itself said, for a log or a test; never shown
    Pedal pedal;                   // (its look: the name the file gives itself, else the file's name on disk, when none was given)
    bool saysAmp = false;          // the file says it is an amp, or includes a speaker: the page may ask (5d 3.4)
    bool known = false;            // the band has this pedal already,
    String knownAs;                //   under this name
    bool replaced = false;         //   and its copy in Live Room's folder was gone or damaged, and has been written again
    double referenceTimed = 0.0;   // the reference work's own lowest figure while the file was measured: what may lower
                                   //   this Mac's reference (Pedal::beside is worked out and may not). Not kept
};

/** Who holds a saved pedal (5d 7.5): for the sentence before it is deleted, or before a knob is taken off it. */
struct PedalUsers
{
    Array<Processor*> boards;      // the amps whose board has it now (the page names each player: pageHost().whose)
    StringArray presets;           // the presets that hold it, by name
    StringArray scenes;            // the scenes that hold it, by name (the engine's: Library::scenesWith)
};

/** The four knobs an added pedal may have, in the order they are shown and written. */
StringArray pedalKnobKinds();      // drive, tone, blend, level
/** A knob's value in words, for a help line: "Level 6.5 Â· +3.6 dB". `kind` is one of pedalKnobKinds(). */
String pedalKnobWords (const String& kind, float value);
/** The pedals a set of the amp's settings holds on its board, by id, in the board's order (the Boost is not one). */
StringArray pedalsIn (const XmlElement& settings);
StringArray pedalsIn (const MemoryBlock& settings);   // (as getStateInformation gives them)

/** The looks there are, in the order the page offers them (AmpPage.cpp draws them). */
StringArray headLooks();   // plain, bright, dark, bass
StringArray cabLooks();    // 1x12, 2x12, 4x12, 4x10
String lookWords (const String& look);   // "Plain", "2 x 12"

/** What the loader found out about a file a player wants to add. */
struct Added
{
    bool ok = false;
    String error;                  // one plain sentence when refused
    String detail;                 // what the engine itself said, for a log or a test; never shown
    Sound sound;
    double costPercent = 0.0;      // an amp sound: one of it, as a share of real time on this Mac (blocks of 64 at 48 kHz):
                                   //   what counts (Sound::cost), which is what the bar of `heaviestPercent` judges
    bool replaced = false;         // the band has this sound already, and its copy in Live Room's folder was gone or damaged
                                   //   and has been written again (every amp that plays it has been told to read it again)
    double referenceTimed = 0.0;   // the reference work's own lowest figure while the file was measured: what may lower
                                   //   this Mac's reference (Sound::beside is worked out and may not). Not kept
};

/** The sound files: players' own, in `<data folder>/Amps/`, each named by its fingerprint, with `index.xml` beside them
    for the names people gave them. Message thread only, except that the checking and copying of a new file is done on
    the amp's loader thread (never while it would be heard, and never on the message thread: it takes a moment). */
class Library
{
public:
    explicit Library (const File& folder);
    ~Library();

    /** Amp sounds or cabs, in the order they were added (Design/07 A5). */
    Array<Sound> sounds (bool cabs) const;
    std::optional<Sound> find (const String& id) const;
    File fileOf (const Sound&) const;
    File folder() const   { return dir; }

    /** Checks a file a player chose and, if it is one Live Room can play live, copies it in under its fingerprint.
        Accepted: an amp sound Neural Amp Modeler's engine can read, of a kind that plays without touching the heap
        (docs/realtime-rules.md 3.4: every kind but the oldest, "ConvNet"), mono, made for 48 kHz, and light enough
        (`heaviestPercent`); a cab that is a readable .wav. `done` is called on the message thread. A file already here
        is not an error: it answers with the sound as it is known. Refused, with the sentence the page uses, while
        the band is recorded or counted in (`takeRunning`); `addNow`, `addPedal` and `addPedalNow` the same. */
    void add (const File& file, const String& name, std::function<void (Added)> done);

    /** The same checks with nothing copied and nothing added (the adding panel's "Checking...", Design/07 A7): `done`
        on the message thread with what `add` would say. A file the band has already answers ok with its fingerprint;
        `find` tells the two apart. */
    void check (const File& file, const String& name, std::function<void (Added)> done);

    /** The band's name and look for a sound (Rename..., How it looks...). Message thread; written to index.xml at once.
        False if there is no such sound or the name is empty. Changes no sound and no settings. */
    bool rename (const String& id, const String& name);
    bool setLook (const String& id, const String& look);

    /** Goes up by one each time the list, a name or a look changes, for views that look again (message thread). */
    int version() const   { return changes; }

    /** The same, done here and now, for a caller that may wait and has no message loop to be called back on (a
        command-line check). Tens of milliseconds: not for the message thread of the running app. */
    Added addNow (const File& file, const String& name);

    /** An amp sound or a pedal costing more of real time than this, alone, is refused ("needs more computer power
        than can be spared while the whole band plays"). Set from phase 0's numbers (docs/nam-plan.md 2.6). */
    static constexpr double heaviestPercent = 12.0;

    /** Tests only: the bar itself. A thread-sanitizer build is many times slower, and every file would measure too
        heavy there (Tests/amp_tsan.py). Nothing in the app calls it. */
    static void setHeaviestForTest (double percent);

    std::function<void()> onChange;   // a sound was added

    //==============================================================================
    // Saved pedals (docs/nam-plan.md 5d 7). Message thread, as everything here.

    /** In the order they were made (the page puts the Boost before them). */
    Array<Pedal> pedals() const   { return allPedals; }
    std::optional<Pedal> findPedal (const String& id) const;
    File pedalFolder() const      { return pedalDir; }
    File pedalFile (const String& id) const;

    /** The checks an amp sound gets (`add`), for a pedal, on the loader thread, with nothing copied: readable, mono,
        made for 48 kHz, a kind that plays without the heap, output that is numbers, light enough alone. The cost is
        what it costs as a pedal plays (a file with two sizes at its smaller). `done` on the message thread. */
    void checkPedal (const File& file, std::function<void (PedalAdded)> done);
    /** Checks, copies the file in under its fingerprint and writes the index. A file the band has already as a
        pedal answers ok with `known` and changes nothing. */
    void addPedal (const File& file, const PedalLook& look, std::function<void (PedalAdded)> done);
    PedalAdded addPedalNow (const File& file, const PedalLook& look);   // (as addNow: for a caller with no message loop)

    /** Name, knobs, paint, style, light. Changes no file and no settings; every amp that has the pedal on its board
        looks again (a knob taken off goes to rest and is hidden there). False for an id it does not have. */
    bool updatePedal (const String& id, const PedalLook& look);

    /** Who holds it now: boards, presets, scenes. */
    PedalUsers pedalUsers (const String& id) const;

    /** Deletes a saved pedal (5d 7.5). It is taken off every board that has it, at once (the ordinary change of a
        board: one dip for each of those players); it leaves the index; Live Room's copy of its file is deleted by a
        job at the end of the loader's queue. Presets, scenes and other stored settings that name it are left as they
        are and play without it. False, and nothing done, for the Boost, for an id the library does not have, and
        while the band is recorded or counted in (`takeRunning`). It cannot be undone. */
    bool removePedal (const String& id);

    /*  The band's room (5d 3.3): every amp's amp sound, every added pedal that has a place on a board (on or off),
        and 1 for an amp whose Transpose is not 0, as shares of a 64-sample piece on this Mac, added up. Amp sounds
        are always played and only counted; a pedal is given room while `used` stays within `limit`, and keeps it.
        The message thread's alone: the audio thread never sees the count. */
    struct Room { double used = 0.0, limit = 0.0; };
    Room room() const;
    bool overFull() const   { const auto r = room(); return r.used > r.limit; }

    /** The band's limit: a starting value, set for good only by the measurement on the band's interface (5d 3.3, P7).
        22 until then (docs/nam-plan.md 5e section 18, 2026-12-13): eight tenths of the 28.04 that passed on this
        Mac's own output at 64 samples. P7 may raise it, to 30 at most without a new decision; it was 30 as first
        built. No check writes the number: each reads it from its copy (`/amps`, `room.limit`). */
    static constexpr double bandRoom = 22.0;
    /** A sound whose cost has not been measured yet counts as this. */
    static constexpr double unmeasuredCost = 3.0;
    void setRoomLimitForTest (double limit)   { limit_ = limit; }

    /** What an amp sound counts as (0 for none or for an id the library does not have). */
    double costOf (const String& ampSoundId) const;

    /*  This Mac's reference (docs/nam-plan.md 5d 15b): the lowest figure the app's fixed reference work has ever
        given on this Mac, as timed (never a figure worked out), as a share of real time like a file's. It is timed beside every file that is measured
        and once by itself a little after each launch; it only ever goes down; it is kept in Amps/index.xml with
        the Mac's model, and forgotten (with every file's figures) on another model. 0: not known yet, and a file
        then counts as it was timed. */
    double reference() const   { return macReference; }
    /** The reference has given this figure: if it is lower than what is kept, it is kept, every file counts anew
        at once (nothing is measured again) and the one number is written. Message thread. The library calls it;
        a test may. */
    void referenceSeen (double percent);
    /** The model of this Mac as the system names it (hw.model). */
    static String macModel();

    /** What measuring a file gives, for a command-line check with no message loop (Tests/amp_cost.py): the file
        is read and measured as `add` measures it (`asPedal`: as a pedal plays it), nothing is copied or listed;
        the reference seen beside it is taken as any measurement's is (kept and written if it is the lowest yet).
        `counts` is what the file would count. */
    struct Measured { bool ok = false; double timed = 0.0, beside = 0.0, referenceTimed = 0.0, counts = 0.0, reference = 0.0, seconds = 0.0; };
    Measured measureNow (const File& file, bool asPedal);
    /** The reference work timed by itself on the calling thread, as the loader times it after launch (a sixth of
        a second). Nothing is kept: give the figure to `referenceSeen`. For the same check. */
    static double referenceAloneNow();
    /** The sixteen windows of the last measurement made on the calling thread (`add`'s on the loader, `addNow`'s
        and `measureNow`'s on the caller's): what the file and the reference beside it cost in each, as shares of
        real time, in the order timed. For a check to print when a figure falls out. */
    struct Window { double file = 0.0, beside = 0.0; };
    static std::vector<Window> windowsOfLast();

    /*  The engine's, given when it makes the library (the offline check has none of them). `takeRunning`: the band
        is recorded or counted in. `scenesWith (id)`: the names of the scenes that hold that pedal (scenes are the
        band's file, which the library cannot see; `pedalsIn` reads a board out of an amp's settings). `bandChanged`:
        boards were changed from here (a pedal deleted), so the band is to be saved. */
    std::function<bool()> takeRunning;
    std::function<StringArray (const String& id)> scenesWith;
    std::function<void()> bandChanged;

    /*  The engine's too (docs/nam-plan.md 5e 5): called on the message thread whenever an amp's Doubler switch has
        changed, so that the engine can push its gains again (a doubled channel is not panned, and a mix on one
        output takes its played take alone). `Processor::doubled()` says which way. */
    std::function<void()> doubledChanged;

    /*  Every amp made from this library says so, and says when it goes (Processor's constructor and destructor): the
        library adds up what they play, and tells them when a pedal has changed. */
    void arrived (Processor&);
    void gone (Processor&);

private:
    void read();
    void write() const;
    void readPedals();
    void writePedals() const;
    void measureUnmeasured();
    void timeReference();
    bool lowerReference (double percent);
    void recount();
    PedalAdded acceptPedal (PedalAdded, const PedalLook&);
    void tellAmps (const String& replacedId = {});
    Added accept (Added);
    File dir, pedalDir;
    Array<Sound> all;
    Array<Pedal> allPedals;
    Array<Processor*> amps;
    Array<Processor*> ampsNow() const;
    CriticalSection ampsLock;        // (amps are made and unmade on the message thread; held only against one that is not)
    double limit_ = bandRoom;
    double macReference = 0.0;       // this Mac's reference, 0 while not known (5d 15b)
    std::map<String, int> removedAt; // when each pedal was last deleted, by the count below (addPedal's race with a deletion: Amp.cpp)
    int removalsDone = 0;
    StringArray measureTried;
    void addPedalTry (const File&, const PedalLook&, std::function<void (PedalAdded)>, int tries);
    int changes = 0;
    std::unique_ptr<LoaderHeld> held;   // (the amp's loader thread, kept running while there is a library)
    JUCE_DECLARE_WEAK_REFERENCEABLE (Library)
    JUCE_DECLARE_NON_COPYABLE (Library)
};

//==============================================================================
/** The amp. Parameters are ordinary plugin parameters (groups Levels, Pedals, Amp, Cab), so the phones' /params,
    /values and `param` reach them as they reach any plugin's. The amp sound and the cab are not parameters (a list
    that grows cannot be one): `setAmpSound`, `setCab`. */
class Processor final : public AudioPluginInstance
{
public:
    explicit Processor (Library&);
    ~Processor() override;

    /** Out of the band, though not destroyed yet (Engine::clearPlugin: a plugin that leaves is kept a moment,
        LeavingPlugins.h): the library no longer counts it in the band's room, lists it among a pedal's users or tells
        it of changes. Message thread. The destructor does the same. */
    void left();

    //==============================================================================
    // Message thread.

    /** Chooses the amp sound (an empty id: none, and the instrument is heard without an amp, through the tone controls
        and the cab). A sound that is not in the library leaves the instrument silent and `status()` says so; the
        settings keep naming it. Loading happens on the loader thread; the change is heard as a 20 ms dip. */
    void setAmpSound (const String& id);
    void setCab (const String& id);

    struct Chosen { String id, name; bool missing = false; };
    Chosen ampSound() const   { return amp; }
    Chosen cab() const        { return cabChosen; }

    /** What the amp is doing about its sounds, for whoever shows it: empty when all is well. */
    String status() const;

    /** The Doubler's switch (docs/nam-plan.md 5e): on, the amp's right side is a second take of the left, 5 to 30 ms
        behind, and the two sides are two guitars. Message thread (the engine's `isDoubled`). */
    bool doubled() const;

    /** Called by the library when the copy of an amp sound or a cab the band has already was gone or damaged and has
        been written again: an amp that plays it reads it again (one dip), any other does nothing. Message thread. */
    void soundReplaced (const String& id);

    //==============================================================================
    // The board (docs/nam-plan.md 5d): the Boost and up to `pedalPlaces` added pedals, left to right in the order
    // the sound passes through them. Every amp starts with the Boost alone. Message thread.

    struct BoardEntry
    {
        bool boost = false;
        int place = -1;                  // an added pedal's place in the pool of parameters, 0 to pedalPlaces - 1: its
                                         //   own for as long as it stays on the board, wherever it is moved to
        String id, name;                 // (the Boost: boostId, "Boost")
        enum class State { playing, loading, missing, unreadable, noRoom } state = State::playing;
        std::optional<Pedal> pedal;      // as the library has it (none: the Boost, or a pedal that is not on this Mac)
        // Its switch, and the knobs it has (null: it has none of that kind). The Boost: on, drive, tight.
        RangedAudioParameter* on = nullptr;
        RangedAudioParameter* drive = nullptr;
        RangedAudioParameter* tone = nullptr;
        RangedAudioParameter* blend = nullptr;
        RangedAudioParameter* level = nullptr;
        RangedAudioParameter* tight = nullptr;
    };
    Array<BoardEntry> board() const;

    /** Add, take off and move in one call: the whole board, by id, left to right (`boostId` for the Boost). The answer
        says no and why, and then nothing has changed: more than `pedalPlaces` pedals; one named twice; one the band
        does not have (unless it is on the board already, missing); no room in the band for one that is new here
        (`needs` and `free` then say how much). A pedal that stays keeps its place, its switch and its knobs. One put
        on comes on with its knobs at rest; the Boost put back comes back on with its Drive and Tight as they were;
        taken off, it is switched off. Heard as one 20 ms dip. */
    struct BoardAnswer { bool ok = false; String error; double needs = 0.0, free = 0.0; };
    BoardAnswer setBoard (const StringArray& ids);
    /** What `setBoard` would say to this pedal added at the end, with nothing done. */
    BoardAnswer canAdd (const String& id) const;
    /** Asks again for room for pedals that were brought by settings and had none (never by itself: 5d 3.3). */
    void tryBoardAgain();

    /** Goes up whenever a place's name or what is shown of the pool of parameters changes: a phone asks for the list
        again when it does (5d 5.3). */
    int shape() const   { return shapeNow; }

    /** What this amp takes of the band's room (Library::room adds these up). */
    double roomTaken() const;
    bool hasOnBoard (const String& pedalId) const;
    /** Called by the library when a saved pedal was added, changed or deleted. */
    void pedalsChanged (const String& removedId = {}, const String& replacedId = {});

    /** True while a sound asked for has not reached the audio thread yet (loading, or no audio running). */
    bool isLoading() const;

    /** Whether the amp sound was built at its smaller size (`setQuality`; only sounds that hold two sizes have one). */
    bool playsLite() const;

    /** The preset the settings were loaded from, if any (kept in the state; `presets::statusOf` reads it). */
    String presetName() const                 { return preset; }
    void setPresetName (const String& name)   { preset = name; }

    /** Peaks since the last call, for the page's meters (one reader, as every meter: realtime-rules 3.1). The input
        peak is the instrument as the interface gives it, before the Input knob; the output peak is what leaves. */
    float readInputPeak()    { return inputPeak.exchange (0.0f); }
    float readOutputPeak()   { return outputPeak.exchange (0.0f); }

    /** The same peaks for more than one reader on the message thread (the page's meters and a test copy's /amps):
        the one reader above takes them, and each reader gets the highest since it last asked. Message thread only;
        nothing changes for the audio thread. */
    enum class PeakReader { page, test };
    float readInputPeak (PeakReader r)    { gatherPeaks(); return std::exchange (heldIn[(size_t) r], 0.0f); }
    float readOutputPeak (PeakReader r)   { gatherPeaks(); return std::exchange (heldOut[(size_t) r], 0.0f); }

    /** Blocks in which the amp sound gave numbers that are not finite and silence was sent in their place. */
    int badBlocks() const    { return bad.load(); }

    /** How many times an amp sound or a cab has been taken by the audio thread (tests). */
    int swapsDone() const    { return swaps.load(); }

    /** Tests: how many dips there have been (an amp sound and a board that arrive together are one), how many boards
        the audio thread has taken, how many it handed back unplayed because a later one had been asked for by then
        (docs/nam-plan.md 5d 15), and in how many pieces a pedal's model was run. */
    int dipsDone() const         { return dips.load(); }
    int boardsTaken() const      { return boards.load(); }
    int boardsPassedBy() const   { return boardsPassed.load(); }
    int pedalPiecesRun() const   { return pedalPieces.load(); }

    /** Tests: in how many pieces the amp sound was not run at all, because the head is switched off (`ampOn`) and
        the sound has come to rest (docs/realtime-rules.md 3.10). */
    int ampPiecesPassed() const   { return ampPassed.load(); }

    /** How far behind the newest sample Transpose's read tap stood at the last piece, in samples; 0 when Transpose
        is off (tests). It moves with what is played, and none of it is reported as latency (docs/nam-plan.md 5c.6). */
    float transposeDelay() const   { return transposeTap.load (std::memory_order_relaxed); }

    /** The Doubler, for a test copy's /amps and for the first guitar in the room (docs/nam-plan.md 5e 14): how many
        struck notes it has taken since the amp was made, how many turns of Spread, and how far behind the second
        take stands now, in ms (0 while the Doubler is off). The audio thread's figures, written once a piece. */
    int doublerAttacks() const        { return doublerAttacksNow.load (std::memory_order_relaxed); }
    int doublerTurns() const          { return doublerTurnsNow.load (std::memory_order_relaxed); }
    float doublerDistanceMs() const   { return doublerDistanceNow.load (std::memory_order_relaxed); }

    //==============================================================================
    void fillInPluginDescription (PluginDescription&) const override;
    const String getName() const override                    { return pluginName; }
    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override;
    void reset() override;
    void processBlock (AudioBuffer<float>&, MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    double getTailLengthSeconds() const override             { return 0.2; }
    bool acceptsMidi() const override                        { return false; }
    bool producesMidi() const override                       { return false; }
    AudioProcessorEditor* createEditor() override;            // its own page (AmpPage.cpp, Design/07)
    bool hasEditor() const override                          { return true; }
    int getNumPrograms() override                            { return 1; }
    int getCurrentProgram() override                         { return 0; }
    void setCurrentProgram (int) override                    {}
    const String getProgramName (int) override               { return {}; }
    void changeProgramName (int, const String&) override     {}
    void getStateInformation (MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    /** The settings as XML (what the state holds), and back. `setState` loads sounds only when they differ. */
    std::unique_ptr<XmlElement> createState() const;
    bool setState (const XmlElement&);

    /*  The page's own state, on the processor so that it outlives one editor (message thread only; not a setting,
        never saved): the page in view (Design/07 A2: Engine::showPluginPage sets it, the page follows), and whether
        the one-time line under the head has gone for this player (A4). */
    enum class View { pedals, amp, cab };
    View view = View::amp;
    bool noteGone = false;

    /** The library this amp plays from (the page lists it). */
    Library& sounds() const   { return library; }

    struct Impl;

private:
    void request (bool cabToo, bool ampToo);
    void chooseAmp (const String& id, const String& savedName, bool byPerson);
    void chooseCab (const String& id, const String& savedName);

    /*  The board as the message thread has it. A place is the pool's (`p1...`, `p2...`, `p3...`); `order` is the
        board left to right, -1 for the Boost. `room`: the band's count has given it room (kept once given).
        `kept`: a pedal the library does not have keeps the attributes its settings had, to be written back as read. */
    struct Place
    {
        String id, name;
        bool room = false, missing = false;
        std::unique_ptr<XmlElement> kept;
    };
    std::array<Place, (size_t) pedalPlaces> places;
    std::vector<int> order { -1 };
    int shapeNow = 0;
    String boardAsked { "boost;" };   // what the loader was last asked to build (as boardWanted words it); at first, the starting board, which needs no asking
    bool boardEverAsked = false;
    struct Coming { String id, name; const XmlElement* settings = nullptr; };
    bool startingBoard() const;
    String boardWanted();
    void giveRoom();
    void showPlaces();
    bool announceBoard();
    void requestBoard (bool evenIfSame, bool announced = false);
    void applyBoard (const std::vector<int>& sequence, const std::vector<Coming>& coming, bool byPerson);
    BoardAnswer boardAnswer (const StringArray& ids, bool apply);
    void readBoard (const XmlElement* board);

    Library& library;
    WeakReference<Library> libraryAlive;
    Chosen amp, cabChosen;
    String preset;
    std::unique_ptr<Impl> impl;
    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    std::array<float, 2> heldIn {}, heldOut {};   // (message thread: readInputPeak (PeakReader))

    void gatherPeaks()
    {
        JUCE_ASSERT_MESSAGE_THREAD
        const auto in = readInputPeak(), out = readOutputPeak();

        for (auto& h : heldIn)  h = std::max (h, in);
        for (auto& h : heldOut) h = std::max (h, out);
    }
    std::atomic<int> bad { 0 }, swaps { 0 }, dips { 0 }, boards { 0 }, boardsPassed { 0 }, pedalPieces { 0 }, ampPassed { 0 };
    std::atomic<float> transposeTap { 0.0f };   // (audio thread writes, once a piece while Transpose runs)
    std::atomic<int> doublerAttacksNow { 0 }, doublerTurnsNow { 0 };   // (audio thread writes, once a piece while the Doubler runs)
    std::atomic<float> doublerDistanceNow { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};

//==============================================================================
/** The format: one plugin, nothing scanned, nothing on disk. */
class Format final : public AudioPluginFormat
{
public:
    explicit Format (Library& l) : library (l) {}

    String getName() const override                                                    { return formatName; }
    void findAllTypesForFile (OwnedArray<PluginDescription>&, const String&) override;
    bool fileMightContainThisPluginType (const String& identifier) override           { return identifier == pluginIdentifier; }
    String getNameOfPluginFromIdentifier (const String&) override                      { return pluginName; }
    bool pluginNeedsRescanning (const PluginDescription&) override                     { return false; }
    bool doesPluginStillExist (const PluginDescription&) override                      { return true; }
    bool canScanForPlugins() const override                                            { return false; }
    bool isTrivialToScan() const override                                              { return true; }
    StringArray searchPathsForPlugins (const FileSearchPath&, bool, bool) override     { return {}; }
    FileSearchPath getDefaultLocationsToSearch() override                              { return {}; }

private:
    void createPluginInstance (const PluginDescription&, double, int, PluginCreationCallback) override;
    bool requiresUnblockedMessageThreadDuringCreation (const PluginDescription&) const override   { return false; }
    Library& library;
};

//==============================================================================
/** Presets: files of ours in `<data folder>/Amp presets/`, each the amp's settings with a name. `presets::listFor`,
    `statusOf` and `load` (Source/Presets.cpp) call these for this plugin.

    All of the settings but two: Input and Output level are the player's, not the band's preset's (the owner,
    2026-12-12: "Keep with player"; Design/07 A8). A preset's file holds neither, loading one leaves both where the
    player has them (whatever an older preset's file holds), and turning either never makes a preset "edited". They
    stay in the amp's own settings (`createState`), so with the player in the band's file, scenes and kept settings. */
struct PresetFile { String name, group; File file; };
Array<PresetFile> presetFiles();
/** Which of them the amp is on (-1: none), and whether a setting has been changed since. */
void presetStatus (Processor&, const Array<PresetFile>&, int& index, bool& edited);
/** Whether the amp's settings differ from that preset's file in anything but the preset's name. */
bool presetEdited (Processor&, const File&);
bool loadPreset (Processor&, const File&);
/** "Put my edited ... back" (`presets::putBack`): gives the amp settings it had earlier (as `getStateInformation` gave
    them), all but Input and Output level, which stay as the player has them now: what is put back is the sound that
    a preset replaced, and a preset never moved these two. False, and nothing done, if they are not this amp's. */
bool putBack (Processor&, const MemoryBlock& settings);
/** Writes the amp's settings as a preset of that name (replacing one of the same name) and marks the amp as on it. */
bool savePreset (Processor&, const String& name);
/** `<data folder>/Amp presets`, beside the library's folder (set when the library is made). */
File presetFolder();

//==============================================================================
/*  For test copies only (Source/Remote.cpp asks for these only where LIVEROOM_DATA_DIR is set; Tests/amp_band.py).
    The phones' own commands for amp sounds and cabs are phase 6 (docs/nam-plan.md 2.8) and are not these.
    `testCommand`: {a: "ampAdd", file, name} adds a file to the library; {a: "ampSound", sound} and {a: "cabSound",
    sound} choose by fingerprint ("" for none); {a: "ampPreset", name} saves the settings as a preset; {a: "ampLite",
    on} plays sounds loaded from now on at Lite; {a: "ampInput", db} sets the Input knob in dB. True if the amp's
    settings changed (the caller marks the band as changed). `testDescribe`: the library, the last file added and
    what was said about it, and this amp as it is (`input`: the Input knob in dB).

    Pedals (docs/nam-plan.md 5d 9): {a: "pedalAdd", file, name, knobs: "drive,tone", paint, knobStyle, light} makes a
    saved pedal of a file (`lastPedal` and `pedalAdds` in what testDescribe gives say how it went); {a: "pedalLook",
    pedal, name, knobs, paint, knobStyle, light} changes one; {a: "pedalRemove", pedal} deletes one; {a: "board",
    ids: "boost,<id>,..."} sets this amp's board; {a: "boardAgain"} asks again for room; {a: "bandRoom", limit} sets
    the band's limit. `lastBoard`: what the last "board" or "pedalRemove" answered. testDescribe gains the saved
    pedals (each with who holds it), the room, and this amp's board, shape and counts. */
bool testCommand (Library&, Processor*, const var& command);
String testDescribe (Library&, Processor*);

//==============================================================================
/** `--test-amp <folder of sounds> <report.json>` (test copies; Tests/amp_engine.py): the amp run offline, with no audio
    device, no window and no sound: loads, swaps under a tone, cab changes, heap calls on the processing thread, the
    settings there and back, and what it costs. Returns a problem, or nothing. */
String runOfflineTests (const File& sounds, const File& report);

/** Tests: how many models (amp sounds and pedals, built or waiting) are alive in the app. Every one is built and
    freed on the loader thread or where the audio is stopped; a count that does not come back down is a leak. */
int modelsAlive();
}
