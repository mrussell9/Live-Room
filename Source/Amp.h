#pragma once
#include <array>

#include <JuceHeader.h>

/** Live Room's own amp (docs/nam-plan.md): the Neural Amp Modeler engine built in, shown as "Neural Amp Modeler", hosted
    exactly like a plugin. A third plugin format inside the app (`amp::Format`, named "Live Room") offers one plugin,
    `amp::Processor`: mono in, mono out, no MIDI, no added delay at 48 kHz. Everything built for plugins (the plugin
    list, kept settings, scenes, saved players, wet and dry takes, the phones' parameters) works on it unchanged.

    The signal, in order:  input meter -> Input (a level, -12 to +12 dB, for an instrument that comes in quiet or
    hot) -> Transpose (whole semitones, -12 to +12, our own pitch shifter: AmpTranspose.h; at 0 the samples are not
    touched) -> the gate listens (to the clean input, after Input and Transpose) -> boost pedal (clean gain and a low cut) -> Gain (the
    level going into the amp sound) -> the amp sound (a .nam model), its steady offset taken out and its loudness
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
*/
namespace amp
{
struct LoaderHeld;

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
};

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
    double costPercent = 0.0;      // an amp sound: one of it, as a share of real time on this Mac (blocks of 64 at 48 kHz)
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
        is not an error: it answers with the sound as it is known. */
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

    /** An amp sound costing more of real time than this, alone, is refused ("too heavy to play live with a whole
        band"). Set from phase 0's numbers (docs/nam-plan.md 2.6). */
    static constexpr double heaviestPercent = 12.0;

    std::function<void()> onChange;   // a sound was added

private:
    void read();
    void write() const;
    Added accept (Added);
    File dir;
    Array<Sound> all;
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

    /** How far behind the newest sample Transpose's read tap stood at the last piece, in samples; 0 when Transpose
        is off (tests). It moves with what is played, and none of it is reported as latency (docs/nam-plan.md 5c.6). */
    float transposeDelay() const   { return transposeTap.load (std::memory_order_relaxed); }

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

    Library& library;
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
    std::atomic<int> bad { 0 }, swaps { 0 };
    std::atomic<float> transposeTap { 0.0f };   // (audio thread writes, once a piece while Transpose runs)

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
    what was said about it, and this amp as it is (`input`: the Input knob in dB). */
bool testCommand (Library&, Processor*, const var& command);
String testDescribe (Library&, Processor*);

//==============================================================================
/** `--test-amp <folder of sounds> <report.json>` (test copies; Tests/amp_engine.py): the amp run offline, with no audio
    device, no window and no sound: loads, swaps under a tone, cab changes, heap calls on the processing thread, the
    settings there and back, and what it costs. Returns a problem, or nothing. */
String runOfflineTests (const File& sounds, const File& report);
}
