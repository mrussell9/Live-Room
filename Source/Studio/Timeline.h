#pragma once

#include <JuceHeader.h>
#if JUCE_WINDOWS
 #include <bitset>   // (std::bitset, MidiNotes below: the Mac's standard library brings it in with JuceHeader.h, Microsoft's does not)
#endif
#include "../Heard.h"   // (heard::PlayMeter: how loud a player's input is, for Engine::bandHeard)

class Transport;        // Engine.h: the band's clock, which the timeline drives
class GainProcessor;

/** The audio-thread half of the Studio (Studio.h is the half the screens talk to).

    HOW A BLOCK OF SOUND IS MADE
      The audio device calls Timeline (it stands between the device and the app's AudioProcessorPlayer).
      Timeline decides where the playhead is for this block, publishes that in `now`, and lets the graph run.
      Whenever something must happen at an exact sample (the loop wraps, a count-in ends, a punch begins,
      a locate lands) the device's block is cut in two there and the graph is run once for each part, so
      inside any one graph block the timeline is continuous and nothing changes half way.

    WHO READS `now`
      StudioMix    one node: plays the audio tracks (wet and dry) into the main mix and the Studio's slot in
                   the monitor mixer
      MemberFeed   one node per band member, between their input and their plugin: plays their "midi" track
                   into the plugin in place of the live MIDI, and is where the bare input and the incoming
                   MIDI are tapped for recording
      CaptureSink  a tap: samples go into a lock-free queue, and a background thread writes them to disk

    WHAT THE AUDIO THREAD MAY TOUCH
      Only things reached through `now.snapshot` (an immutable picture of the project, swapped in whole when
      the project changes) and atomics. It never locks, allocates or reads a file. Audio comes from Source,
      which a background thread (Loader) keeps filled ahead of the playhead.
*/
/** The widest a node of the graph may be: the larger of its inputs and its outputs. JUCE's graph builds an AudioBuffer over
    a node's channels in every block, and one with more channels than the buffer keeps a list for inside itself asks the
    heap for that list, on the audio thread (docs/realtime-rules.md 3.13). 63 with the change cmake/juce_changes.cmake
    makes to JUCE (31 without it). The wide nodes say so where their widths are set: MasterProcessor and OutputTap in
    Engine.h, StudioMix below. The second line does not compile against a JUCE that lacks the change.
*/
constexpr int widestGraphNode = 63;
static_assert (sizeof (juce::AudioBuffer<float>) > (size_t) widestGraphNode * sizeof (float*),
               "third_party/JUCE does not carry Live Room's changes (cmake/juce_changes.cmake): configure the build folder again");

namespace studio
{
constexpr double jumpFadeSeconds = 0.005;    // how long the timeline's sound takes to fade when it stops or jumps
constexpr double readAheadSeconds = 4.0;     // how far ahead of the playhead recordings are kept in memory
constexpr double punchFadeSeconds = 0.010;   // the crossfade at each edge of a punched-in recording

//==============================================================================
/** One recording on disk, as the audio thread reads it: in pieces that a background thread loads ahead of
    the playhead and drops behind it. Positions are in samples at the project's rate (a file made at another
    rate is resampled as it is loaded).
*/
class Source final
{
public:
    Source (const File&, AudioFormatManager&, double projectRate);
    ~Source();

    static constexpr int chunkFrames = 1 << 14;

    const File file;
    bool usable = false;          // false if the file is missing or can't be read
    std::atomic<int> failures { 0 };   // pieces that could not be read from disk (they play as silence)
    bool resampled = false;
    int channels = 0;             // 1 or 2 (only the first two of a wider file are played)
    int64 length = 0;             // in project samples

    /** Audio thread: copies [from, from + n) into left and right. Returns false (and gives silence for the
        missing part) if some of it hasn't been loaded.
    */
    bool fetch (int64 from, int n, float* left, float* right) const noexcept;

    // ---- everything below is for the loading threads
    bool isLoaded (int chunk) const noexcept      { return table[(size_t) chunk].load (std::memory_order_acquire) != nullptr; }
    int numChunks() const noexcept                { return (int) table.size(); }
    bool load (int chunk);                         // reads it from disk if it isn't there. False if it couldn't.
    struct Chunk { HeapBlock<float> data; };
    Chunk* unload (int chunk);                     // unhooks it: the caller frees it once the audio thread has moved on

    std::vector<uint32> wantedAt;                  // for the Loader: the pass in which each piece was last wanted
    std::vector<int> loaded;                       // which pieces are in memory

private:
    std::vector<std::atomic<Chunk*>> table;
    CriticalSection readLock;
    std::unique_ptr<AudioFormatReader> reader;
    double ratio = 1.0;                            // file samples per project sample
    int64 sourceFrames = 0;                        // samples the file really holds (its header may claim more)
    AudioBuffer<float> scratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Source)
};

//==============================================================================
/** A tap. The audio thread pushes samples in; another thread pulls them out and writes them to a file.
    It can skip its first samples (to line a file up with the timeline) and stop after a set number.
*/
class CaptureSink final
{
public:
    CaptureSink (int numChannels, int capacityFrames);

    const int channels;
    const bool* gate = nullptr;                   // if set, samples are taken only while this is true (audio thread's flag)
    std::atomic<int64> skip { 0 };                // samples still to ignore before the first one kept
    std::atomic<int64> remaining { std::numeric_limits<int64>::max() };
    std::atomic<int64> taken { 0 }, dropped { 0 };   // dropped: samples lost because the queue was full
    std::atomic<float> peak { 0.0f };

    void push (const float* const* data, int numAvailable, int numSamples) noexcept;   // audio thread
    int pull (AudioBuffer<float>& dest);          // any one other thread: returns how many samples it put in dest
    int ready() const                             { return fifo.getNumReady(); }

    /** When the queue is full, what can't be taken is counted (`dropped`) and silence of the same length is
        put into the queue as soon as there is room, so that what comes out is as long as what went in and
        everything after the gap stays in its place. Whatever silence is still owed when the tap is taken
        off is fetched with this (once the audio thread has let go of the sink) and written by the caller.
    */
    int64 takeOwed()                              { return owed.exchange (0); }

private:
    AbstractFifo fifo;
    std::vector<std::vector<float>> store;        // (plain memory: one thread writes it while another reads it)
    std::atomic<int64> owed { 0 };
    int64 debt = 0;                               // the audio thread's own count of it
    void write (const float* const* data, int numAvailable, int from, int n) noexcept;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CaptureSink)
};

/** How many samples a WAV file really holds, going by its size (-1 if it isn't a plain WAV). A recording
    that was cut off (a crash, a full disk) has a header that says something else: zero, or more than is
    there. With `mend`, the header is made to say what the file holds.
*/
int64 wavFramesOnDisk (const File&, bool mend);

/** The same for MIDI: each message with the sample it arrived on, counted from the start of the recording. */
class MidiSink final
{
public:
    struct Event { int64 at; uint8 bytes[3]; };

    explicit MidiSink (int capacity) : fifo (capacity), store ((size_t) capacity) {}

    const bool* gate = nullptr;
    std::atomic<int> dropped { 0 };
    std::atomic<float> peak { 0.0f };

    void push (int64 at, const MidiMessage&) noexcept;   // audio thread
    void pull (std::vector<Event>& dest);

private:
    AbstractFifo fifo;
    std::vector<Event> store;
};

//==============================================================================
/** What the audio thread plays: the project, flattened. Built on the message thread whenever the project or
    the band changes, then handed over whole. Nothing in it changes afterwards, except the little per-track
    state the audio thread keeps for itself.
*/
struct Curve   // a track's volume or pan over time: fixed, or straight lines between points
{
    float fixed = 0.0f;
    std::vector<std::pair<int64, float>> points;
    float at (int64 t) const noexcept;
};

struct ClipPlan
{
    int64 start = 0, end = 0;      // on the timeline
    int64 fileStart = 0;           // where in the recording the clip's first sample is
    float gain = 1.0f;
    int64 fadeIn = 0, fadeOut = 0;
    std::shared_ptr<Source> source;
    bool adds = false;             // plays with what lies beneath it on the track (a moved stretch: Project.h, CLIP adds).
                                   // Read only while the snapshot is made, never on the audio thread
};

/** How many bytes a channel message has, from its first: two for a program change or channel pressure, else three. */
inline int midiSize (uint8 status) noexcept   { return (status & 0xf0) == 0xc0 || (status & 0xf0) == 0xd0 ? 2 : 3; }

struct MidiEvent   // a channel message of any kind, with its channel
{
    int64 t = 0;                   // on the timeline
    uint8 bytes[3] {};
};

struct TrackState   // lives as long as the track does, across snapshots
{
    std::atomic<float> peak { 0.0f };
    std::atomic<CaptureSink*> stem { nullptr };   // export: this track's own file
    std::atomic<int> latency { 0 };                // how late the track's effects deliver its sound, in samples: its clips are read that far ahead

    // the audio thread's own
    float gate = 1.0f;             // fades an armed track out while it is being recorded over
    float clipGate = 1.0f;         // a track with an input of its own: that fade on its clips alone, before its effects, so the input is heard through the take
    float monitorGain = 0.0f;      // how much of its input is heard now, 0..1: moved by time, StudioMix::monitorSeconds for the whole way
    int heardL = -1, heardR = -1;  // the StudioMix channels being heard; another input is taken from the plan only at rest at nothing
    bool met = false;              // the audio thread has played this track before
    int sinceHeard = 1 << 30;      // samples since its input was last in what its effects were given,
    int owed = 0;                  // and how long they hold it: the most their delay was while it was heard (the inputs' hold waits for it)
    uint32 chunk = 0;              // the chunk it was last played in (StudioMix::chunkNow)
    float tapGate = 0.0f;          // the players' mixes (StudioMix::tap): how much of it goes to the pair it is tapped into, 0..1, moved by time
    int tapDest = -1;              // ...which pair that is: -1 the Song channel's, 0..5 a part's. Another is taken up only at rest at nothing
    uint32 tapChunk = 0;           // ...and the chunk it was last tapped in
    int tapLine = 0;               // ...the TapDelay it was last tapped through (TapDelay::id; 0: none)
    int tapFill = 0;               // ...and how many samples that line must still be given before it is heard: a line begun under a playing track is heard only once it has filled
    std::atomic<int> tapAwait { -1 };   // message thread (Studio::Impl::rebuild): the line the snapshot being made gives this track (0: none; -1: never said). While the
                                        // plan being played has another, the tap is faded to nothing and kept there (the taps' hold, StudioMix::holdTapsNow)
    float gainL = 1.0f, gainR = 1.0f;
    bool primed = false;
    bool ringing = false;          // its effects may still be sounding (a reverb, a delay): they are run on after the timeline stops
    int64 quietFor = 0, rungFor = 0;   // ...until they have been silent for a moment, or have rung for far too long
};

/** One effect on a recorded track: a plugin the track's sound passes through before its volume. The plugin is
    made ready (prepareToPlay) before it is put in a snapshot, and is deleted on the message thread.
*/
struct EffectPlan
{
    std::shared_ptr<AudioPluginInstance> plugin;
    int ins = 2, outs = 2, channels = 2;   // channels: as many as its buffer must have
    int blockSize = 0;                     // the largest block it was made ready for
};

/** What holds a track's sound back on its way to the players' mixes, while the song has parts (StudioMix::tap). A
    track's clips are read ahead by the delay of every effect on their way to the Main mix: its own, its bus's and the
    Song master's. The players' mixes take the track after its own effects only, where it is still early by the bus's
    and the master's delay: this holds it back by exactly that, so a part, the rest of the song, the Main mix and the
    click stand on the same sample in everyone's headphones. Made on the message thread (Studio::Impl::rebuild) only
    for a track that needs one, with its memory; what is in it is the audio thread's own. Freed like a TrackState:
    never by the audio thread, which holds no reference of its own.

    A line is never changed under a sound: a track given another line (another length, one where there was none, none
    where there was one) is first faded to nothing on the one it has (the taps' hold), then kept at nothing until the
    new one has been given its whole length, then faded in (TrackState::tapAwait, tapLine, tapFill; StudioMix::tap).
*/
struct TapDelay
{
    TapDelay (int samples, int number) : length (jmax (1, samples)), id (number), left ((size_t) length, 0.0f), right ((size_t) length, 0.0f) {}
    const int length;              // how late it gives what it is given, in samples
    const int id;                  // which line it is, from 1: no two the app makes have the same (the audio thread tells a new line by it, never by its address)
    std::vector<float> left, right;
    int at = 0;                    // the audio thread's own: where the next sample goes
    int owed = 0;                  // ...and how many samples of sound it still holds (it is run on until they are out)
};

struct TrackPlan
{
    enum class Kind { wet, dry, midi };

    int id = 0;
    Kind kind = Kind::wet;
    int memberId = 0;              // the band member it belongs to (a midi track plays through their plugin), or 0
    bool audible = true;           // not muted, and not silenced by another track's solo
    bool armed = false;
    bool inBandFolder = false;     // one of the band's own tracks: silent while a take of the whole band is recorded
    Curve gainDb, pan;
    std::vector<ClipPlan> clips;
    std::vector<EffectPlan> effects; // audio tracks: in the order the sound passes through them

    // Buses (see Project.h). A bus has a slot, where the tracks that play into it or send to it put their sound;
    // the master has none: everything left over arrives there. A track that is not a bus has where it plays into
    // (a slot, or -1: the main mix, by way of the master if there is one) and its sends.
    bool bus = false, master = false;
    int slot = -1;
    int outputSlot = -1;
    std::vector<std::pair<int, float>> sends;   // slot, gain
    std::vector<MidiEvent> events; // in order of time; at the same time, note-offs first
    std::vector<std::pair<int64, int64>> spans;   // midi: where its clips are (to the end of their last note), in order

    /** midi: a mark for this track's notes, which are `events` and `spans` (0: not a MIDI track). Given by `markNotes`
        on the message thread before the snapshot is handed over. The same track has the same mark in two snapshots
        only if it has the same events and spans in both and in every snapshot between them; no two tracks ever
        have the same mark. A member's feed compares it (MemberFeed::processBlock), so that a new snapshot ends the
        notes its plugin is holding only when it changed them, not when a level was moved somewhere in the song.
    */
    uint64 notesMark = 0;

    /** A track of no one with an input of its own (docs/track-inputs-plan.md): the StudioMix channels it comes in on
        (-1: none; inR -1 with an inL: one input, heard on both sides) and whether it is heard in this snapshot
        (the rule is the message thread's: Studio::Impl::rebuild). Checked against this device on the message thread
        and again against the block's own channels on the audio thread. What a take records of it is NOT read from
        here (docs/realtime-rules.md 3.6): the recording taps hang from the node, StudioMix::inputTaps.
    */
    int inL = -1, inR = -1;
    bool monitor = false;

    /** A part of a backing song (docs/stem-split-plan.md, step E1): -1, or which of StudioMix::parts it is (drums,
        bass, guitar, keys, vocals, other: Project::partNames' order). In the Main mix and an export such a track is
        any audio track: its effects, level, pan, sends, bus and the Song master. For the players' mixes it is taken
        after its own effects, level and pan into its part's pair of the node's outputs, so that each player can have
        that part or leave it out (StudioMix::tap). `tapHeard`: the bus it plays into and the Song master are not
        muted or soloed away (their levels and effects do not reach a player's mix while the song has parts; their
        mutes do). `tapDelay`: what holds it back by its bus's and the master's delay, or none. All three are the
        message thread's (Studio::Impl::rebuild); the last two are set on every audio track of a song with parts. */
    int part = -1;
    bool tapHeard = true;
    std::shared_ptr<TapDelay> tapDelay;
    std::shared_ptr<TrackState> state;
};

struct Snapshot
{
    bool hasParts = false;         // some track has a part: the players' mixes are given the tracks one by one (StudioMix::tap)
    std::vector<TrackPlan> tracks;
    std::vector<std::shared_ptr<Source>> sources;
    bool loopOn = false;
    int64 loopStart = 0, loopEnd = 0;
    double sampleRate = 48000.0;
};

/** Message thread, on a snapshot that has not been handed over yet: gives each MIDI track of `next` its `notesMark`.
    A track keeps the mark it has in `previous` (the snapshot in use until now, or none) if it is there, a MIDI track
    of the same member, with the same events and the same spans; otherwise it is given one never used before.
*/
void markNotes (Snapshot& next, const Snapshot* previous);

//==============================================================================
/** Test aids, for a copy of the app run with LIVEROOM_DATA_DIR: a signal that stands in for a member's
    input, and MIDI notes sent to a member at exact timeline positions.
*/
struct TestSignal
{
    /*  noise, plucks and talk are for Engine::bandHeard (Tests/band_heard.py): a hiss, something played, somebody
        talking (TestSounds below). They run whether or not the timeline does, and only a member's `signal` has them. */
    enum Mode { off, silence, impulses, sine, noise, plucks, talk };
    std::atomic<int> mode { off };
    std::atomic<int64> period { 24000 }, delay { 0 };   // impulses: one every `period` samples of timeline, `delay` samples late; plucks: a note every `period` samples
    std::atomic<float> level { 0.5f }, frequency { 440.0f };

    static Mode modeNamed (const String& name)
    {
        return name == "silence" ? silence : name == "impulses" ? impulses : name == "sine" ? sine
             : name == "noise" ? noise : name == "plucks" ? plucks : name == "talk" ? talk : off;
    }
};

/** The made-up sounds that stand for what a player's input may carry when it is not silent (test aid; also what
    `--test-heard` tries Engine::bandHeard's rule on, with no audio device). Its state is the audio thread's own;
    nothing here allocates.
      noise    a hiss: white noise, about gaussian, `level` its RMS
      plucks   something played: a note with two overtones every `period` samples, struck at `level` (its peak) and
               dying away (to a third in 0.25 s)
      talk     somebody talking: low-passed noise in syllables, four a second, a breath of 0.4 s after every 1.2 s;
               `level` is the RMS at a syllable's loudest
*/
struct TestSounds
{
    uint32 seed = 0x2545f491u;
    int64 clock = 0;        // samples made so far
    double phase = 0.0;     // plucks: the note's
    float low = 0.0f;       // talk: the low-pass

    float hiss() noexcept   // RMS 1: four uniform numbers summed
    {
        auto sum = 0.0f;

        for (int i = 0; i < 4; ++i)
        {
            seed ^= seed << 13;  seed ^= seed >> 17;  seed ^= seed << 5;
            sum += (float) (int32) seed * (1.0f / 2147483648.0f);
        }

        return sum * 0.8660254f;
    }

    void render (int mode, float* out, int n, double sampleRate, float level, float frequency, int64 period) noexcept
    {
        if (mode == TestSignal::noise)
        {
            for (int i = 0; i < n; ++i)
                out[i] = level * hiss();
        }
        else if (mode == TestSignal::plucks)
        {
            const auto every = jmax ((int64) 1, period);
            const auto step = MathConstants<double>::twoPi * (double) frequency / sampleRate;
            const auto fall = 1.0 / (0.25 * sampleRate);

            for (int i = 0; i < n; ++i, phase += step)
            {
                const auto since = (double) ((clock + i) % every);
                const auto strength = (double) level * std::exp (-since * fall);
                out[i] = (float) (strength * (0.6 * std::sin (phase) + 0.3 * std::sin (2.0 * phase) + 0.1 * std::sin (3.0 * phase)));
            }

            phase = std::fmod (phase, MathConstants<double>::twoPi);
        }
        else if (mode == TestSignal::talk)
        {
            const auto pole = 1.0f - std::exp (-MathConstants<float>::twoPi * 1500.0f / (float) sampleRate);
            const auto evenOut = level / std::sqrt (pole / (2.0f - pole));   // (the low-pass's own loss, so that `level` is what is heard)

            for (int i = 0; i < n; ++i)
            {
                const auto t = (double) (clock + i) / sampleRate;
                const auto speaking = std::fmod (t, 1.6) < 1.2;
                const auto syllable = std::sin (MathConstants<double>::pi * 4.0 * t);
                low += pole * (hiss() - low);
                out[i] = speaking ? evenOut * (float) (syllable * syllable) * low : 0.0f;
            }
        }

        clock += n;
    }
};

struct TestNotes   // immutable once handed over
{
    std::vector<MidiEvent> events;   // t is the timeline position the message is sent at
};

//==============================================================================
class Timeline final : public AudioIODeviceCallback,
                       private Thread
{
public:
    explicit Timeline (Transport&);
    ~Timeline() override;

    /** The player the device used to call directly, and the graph it plays (for rendering offline). */
    void attach (AudioProcessorPlayer&, AudioProcessorGraph&);

    //==========================================================================
    /** What the nodes read while the graph runs. Written by the audio thread just before each graph block. */
    struct Block
    {
        const Snapshot* snapshot = nullptr;
        int64 pos = 0;               // the timeline position of this block's first sample
        bool rolling = false;        // the position moves on through this block
        bool flush = false;          // the timeline stopped or jumped just before this block: end any sounding notes
        bool capturing = false;      // the recording taps take this block
        int64 captureIndex = 0;      // how many samples the taps have taken before this block
        bool recordPass = false;     // a recording is being made: armed tracks are silent between muteFrom and muteTo
        bool bandPass = false;       // ...and it is a take of the whole band: so are all the band folder's tracks
        int64 muteFrom = 0, muteTo = 0;
        float fade = 1.0f, fadeStep = 0.0f;   // the fade every timeline sound is given: fade + i * fadeStep
        bool offline = false;        // being rendered to a file, not played
        int graphLatency = 0;        // how late the graph delivers the timeline (its plugins' delay compensation)
    };

    Block now;

    //==========================================================================
    // Message thread (or the loader): what the timeline should do next.
    struct Start   // "go to `pos`", optionally playing, optionally recording
    {
        int64 pos = 0;
        bool play = false;
        int64 countIn = 0;                    // samples of click before the position moves
        bool capture = false;
        int64 captureFrom = 0, captureTo = 0; // the taps run between these (plus `captureTail` more samples)
        int64 muteFrom = 0, muteTo = 0;       // armed tracks are silent between these
        int64 captureTail = 0;
    };

    void go (const Start&);          // loads what will be heard at `pos` first, so the jump is clean
    void stop();
    void setHome (int64 pos)         { home.store (pos); }   // somewhere playback may return to: kept loaded

    bool isRolling() const           { return mode.load() != 0; }
    bool isCountingIn() const        { return mode.load() == 2; }
    bool isCapturing() const         { return captureActive.load(); }
    bool isBusy() const              { return mode.load() != 0 || captureActive.load() || pendingStarts.load() > 0; }
    int64 position() const;
    int64 captureStart() const       { return captureStartPos.load(); }   // where the taps began, and where the
    int64 captureEnd() const         { return captureEndPos.load(); }     // recorded stretch ended, on the timeline
    uint32 capturesFinished() const  { return captureSerial.load(); }     // goes up each time the taps finish

    void setSnapshot (std::shared_ptr<const Snapshot>);
    std::shared_ptr<const Snapshot> snapshot() const;

    /** Frees something once the audio thread can no longer be using it. */
    void retire (std::shared_ptr<void>);
    void waitForAudioThread() const;          // returns once the block now being made (if any) is finished

    // ---- how it is going
    std::atomic<int> underruns { 0 };         // times a clip had to play silence because its audio wasn't loaded
    std::atomic<int> lateBlocks { 0 };        // device blocks that took longer to make than they last
    std::atomic<int> slowestBlockMicros { 0 };
    std::atomic<int64> blocksMade { 0 };
    std::atomic<int> slowestStudioMicros { 0 };   // the most the Studio's own nodes (not the plugins) took in one device block
    std::atomic<int64> studioMicros { 0 };        // and what they have taken in all
    std::atomic<int64> blockMicros { 0 };         // what whole device blocks (plugins and all) have taken in all
    std::atomic<int64> studioNanos { 0 }, blockNanos { 0 };   // the same two sums in nanoseconds: the microseconds are cut to whole ones block by block, which hides anything under one
    int64 studioTicks = 0;                    // audio thread: the Studio's nodes add their time here
    void resetCounters()                      { underruns = 0; lateBlocks = 0; slowestBlockMicros = 0; blocksMade = 0; slowestStudioMicros = 0; studioMicros = 0; blockMicros = 0; studioNanos = 0; blockNanos = 0; }

    struct Stopwatch   // times one of the Studio's nodes
    {
        explicit Stopwatch (Timeline& t) : owner (t), began (Time::getHighResolutionTicks()) {}
        ~Stopwatch()   { owner.studioTicks += Time::getHighResolutionTicks() - began; }
        Timeline& owner;
        int64 began;
    };

    // ---- rendering to a file: the device is not calling, and another thread makes the blocks
    void beginOffline (int64 from, double sampleRate, int blockSize);
    void renderOffline (int numSamples);      // runs the graph for one block
    void endOffline();
    bool ensureLoaded (int64 from, int64 to); // loading thread or offline renderer: blocks until that stretch is in memory

    // ---- for the screens and the phone remote's test commands (set by Studio)
    std::function<var()> describe;
    std::function<void (const var&)> command;

    bool muteOutput = false;                  // test copies: nothing reaches the speakers

    /** How late the graph delivers the timeline. The graph works it out on the message thread whenever its
        plugins change; Studio copies it here, so the audio thread never reads the graph's own figure.
    */
    std::atomic<int> graphLatency { 0 };
    std::atomic<bool> bandPass { false };     // set by Studio while a take of the whole band is being recorded
    double rate() const                       { return sampleRate.load (std::memory_order_relaxed); }

    // AudioIODeviceCallback
    void audioDeviceIOCallbackWithContext (const float* const*, int, float* const*, int, int, const AudioIODeviceCallbackContext&) override;
    void audioDeviceAboutToStart (AudioIODevice*) override;
    void audioDeviceStopped() override;
    void audioDeviceError (const String&) override;

private:
    struct Render;
    void makeBlocks (int numSamples, Render&);
    void takeCommands();
    void apply (const Start&, uint32 serial);
    void publish (const Snapshot*, int numSamples);
    double beatsAt (int64 pos) const;
    void run() override;
    void keepLoaded();
    bool loadFor (const Snapshot&, int64 from, int64 to, uint32 pass, bool mayStop);

    Transport& transport;
    AudioProcessorPlayer* player = nullptr;
    AudioProcessorGraph* graph = nullptr;

    // ---- commands for the audio thread
    struct Command { enum Type { start, halt } type = halt; Start what; uint32 serial = 0; };
    AbstractFifo commandFifo { 64 };
    std::array<Command, 64> commands;
    CriticalSection commandLock;              // between the threads that send commands, never the audio thread
    void send (const Command&);
    std::atomic<uint32> nextSerial { 1 };
    std::atomic<int> pendingStarts { 0 };

    CriticalSection startLock;                // starts waiting for their audio to be loaded
    std::vector<Command> waitingStarts;

    // ---- the audio thread's own state
    int state = 0;                            // 0 stopped, 1 rolling, 2 counting in
    int64 pos = 0;
    int64 countInLeft = 0;
    float fade = 1.0f;
    int fadeLength = 240;
    bool flushNext = false;
    enum class After { nothing, stop, jump } afterFade = After::nothing;
    Start jumpTo;
    uint32 jumpSerial = 0;
    int64 relocate = -1;                      // where to end up once a stop has faded out, if a locate came with it
    uint32 haltSerial = 0;
    bool loopFading = false;

    bool captureArmed = false, captureInRange = false;
    int64 captureFrom = 0, captureTo = 0, captureTail = 0, captureTailLeft = 0, captureCount = 0;
    int64 muteFrom = 0, muteTo = 0;
    std::atomic<double> sampleRate { 48000.0 };
    bool offline = false;

    // ---- what other threads may read of it
    std::atomic<int> mode { 0 };
    std::atomic<int64> shownPos { 0 };
    std::atomic<bool> captureActive { false };
    std::atomic<int64> captureStartPos { 0 }, captureEndPos { 0 };
    std::atomic<uint32> captureSerial { 0 };
    std::atomic<int64> home { 0 };
    std::atomic<int64> locating { -1 };       // a position asked for that the audio thread hasn't reached yet
    std::atomic<uint64> blockCount { 0 };     // odd while a block is being made

    // ---- the project as the audio thread sees it
    std::atomic<const Snapshot*> liveSnapshot { nullptr };
    mutable CriticalSection snapshotLock;
    std::shared_ptr<const Snapshot> heldSnapshot;

    struct Retired { std::shared_ptr<void> thing; uint64 stamp; };
    CriticalSection retireLock;
    std::vector<Retired> retired;
    void collect (bool everything);
    bool passed (uint64 stamp) const          { return (stamp & 1) == 0 || blockCount.load() > stamp; }

    uint32 loaderPass = 0;
    std::atomic<bool> loaderPaused { false };

    // ---- device blocks
    std::vector<const float*> inputPointers;
    std::vector<float*> outputPointers;
    AudioBuffer<float> offlineBuffer;
    MidiBuffer offlineMidi;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Timeline)
};

//==============================================================================
/** Plays the audio tracks, wet and dry alike. Sixteen outputs (docs/architecture.md sections 2 and 3):
      0-1    the whole song, for the Main mix (and so for an export): every track through its effects, level, pan,
             sends, bus and the Song master, a part of a backing song like any other;
      2-3    the Song channel of the players' mixes: with no part in the song the same as 0-1; with parts, every
             track that is not a part, taken after its own effects, level and pan (before any bus and the Song master);
      4-15   a pair for each of the six parts (drums, bass, guitar, keys, vocals, other): that part's tracks, taken
             at the same place, for the six part channels of the players' mixes, so that each player can have a
             part or leave it out (docs/stem-split-plan.md, step E1).
    (A dry track is the bare input as it was recorded: nothing is put on it but its own effects.)

    It is also where a track of no one gets its own input (docs/track-inputs-plan.md): every input of the interface
    (the first `mostDeviceInputs`) and of the second device arrives here on a channel of its own, wired once by
    Engine::wireStudioInputs when the device starts. A track's input is metered, recorded (inputTaps) and, while it is
    heard, added to the track's sound BEFORE its effects, so the track's effects, level, pan, bus and the Song master
    act on the live input as on its clips.

    THE NODE'S CHANNELS. The inputs come in AFTER the outputs: input n on channel firstInputChannel + n, so no output
    shares a channel with a wired input. Channels 0 to 15 are inputs nobody is wired to (Engine::wireStudioInputs is
    the only place that wires into this node, and never below firstInputChannel): the graph clears each of them
    before every block (JUCE's ClearChannelOp for an unconnected input below the node's outputs), and they are this
    node's to write. Channels from firstInputChannel on are the graph's own buffers, shared with whoever else reads
    those inputs (the players' feeds): they are read and NEVER written. Everywhere but in takeInputs an input is
    numbered without the offset (TrackPlan::inL, the taps, the meters, a test copy's made-up inputs,
    Engine::studioChannelOf).
*/
class StudioMix final : public AudioProcessor
{
public:
    explicit StudioMix (Timeline&);

    //==========================================================================
    // OUTPUTS
    static constexpr int parts = 6;                // drums, bass, guitar, keys, vocals, other: Project::partNames' order
    static constexpr int mainPair = 0;             // the whole song: the Main mix
    static constexpr int songPair = 2;             // the Song channel of the players' mixes
    static constexpr int firstPartChannel = 4;     // then a pair for each part: the part channels of the players' mixes
    static constexpr int outputChannels = firstPartChannel + parts * 2;

    /** The part channels' meters: the largest sample of a part's pair since it was last read (its tracks after their
        own levels, before any player's level or mute). One reader: Engine::updateMeters, on the message thread.
        Not run while a file is rendered. */
    /** The taps' hold. A track's way to the players' mixes may be given another TapDelay by the next snapshot; the
        sound it has there now would be cut. So before that snapshot is handed over the message thread writes the
        line each track is to have into TrackState::tapAwait and then calls holdTapsNow; the audio thread fades every
        track whose line is another to nothing (the usual jumpFadeSeconds) and keeps it there, and says so. The
        numbered handshake of the chain's hold (docs/realtime-rules.md 3.9): the audio thread reads the number first
        and the tracks' tapAwait second, and stores the number once a block that saw it left none of those tracks
        heard. Nothing lets go: the snapshot that brings the awaited line does. Message thread: these two. */
    void holdTapsNow()                 { tapHoldSerial.fetch_add (1); }
    bool tapsAreQuiet() const          { return tapsQuietSerial.load (std::memory_order_acquire) == tapHoldSerial.load (std::memory_order_acquire); }

    float readPartPeak (int part)                          { return isPositiveAndBelow (part, parts) ? partPeaks[(size_t) part].exchange (0.0f, std::memory_order_relaxed) : 0.0f; }

    //==========================================================================
    // INTERFACE INPUTS
    static constexpr int firstInputChannel = outputChannels;   // the node's channel that input 0 comes in on (THE NODE'S CHANNELS)
    static constexpr int mostDeviceInputs = 32, mostSecondInputs = 8;
    static constexpr int inputChannels = mostDeviceInputs + mostSecondInputs;   // (the second device's from mostDeviceInputs)
    static constexpr int nodeChannels = firstInputChannel + inputChannels;      // how wide the node is: its outputs, then its inputs
    static_assert (nodeChannels <= widestGraphNode, "StudioMix is wider than the graph plays without the heap (docs/realtime-rules.md 3.13)");
    static constexpr double monitorSeconds = 0.01;   // an input fading in or out of what is heard, and the most a heard input's level moves by, in this time

    /** Recording taps for tracks' inputs: the samples as they come in, before anything of the track's. A tap is not
        in the snapshot: once attached it takes its channels in every block until it is detached, whatever is done to
        the song meanwhile (docs/realtime-rules.md 3.6). Message thread: attach (its channels are stored before its
        sink is published), detach, then Timeline::waitForAudioThread before the sinks are freed (section 4).
        A channel this block does not have is recorded as silence, so the file keeps its time.
    */
    struct InputTap
    {
        std::atomic<CaptureSink*> sink { nullptr };
        std::atomic<int> left { -1 }, right { -1 };   // StudioMix channels; right -1: one channel
    };

    static constexpr int mostInputTaps = 64;
    bool attachInputTap (CaptureSink&, int left, int right);   // false: every tap is in use
    void detachInputTaps();
    int inputTapsInUse() const                             { return tapsInUse.load (std::memory_order_acquire); }

    /** Blocks of a heard input that were silenced because one of its track's effects was passed over (its lock held,
        suspended, a block too large): the inputs' hold should have been there first, so 0 is expected. For a test
        copy's state. Audio thread adds, message thread reads and clears. */
    std::atomic<int> heardInputsCut { 0 };

    /** The input meters: the largest sample of a channel since it was last read, as it comes in (a made-up signal is
        metered as the input it stands for). Only the channels of the mask are looked at; with none, nothing is run.
        One reader: Studio::Impl::inputPeakNow, on the message thread (docs/realtime-rules.md 3.1).
    */
    void setMeteredInputs (uint64 channels)                { meteredInputs.store (channels, std::memory_order_relaxed); }
    float readInputPeak (int channel)                      { return isPositiveAndBelow (channel, inputChannels) ? inputPeaks[(size_t) channel].exchange (0.0f, std::memory_order_relaxed) : 0.0f; }

    /** The inputs' hold: while the effects a heard input passes through are changed (Studio::Impl::holdInputs), every
        heard input is faded to nothing over monitorSeconds, kept at nothing, and faded in again when it is let go:
        the change is not heard as a jump from one sound to another. The numbered handshake of the chain's hold
        (GainProcessor::holdChainNow, docs/realtime-rules.md 3.9): the audio thread reads the number first and "open
        or closed" second, and stores the number once it saw "closed" and no input is heard any more.
        Message thread: these four. Clips are not touched by it.
    */
    void holdInputsNow()              { inputsOpen.store (0, std::memory_order_release); inputHoldSerial.fetch_add (1); }
    void letInputsGoNow()             { inputsOpen.store (1, std::memory_order_release); }
    bool inputsAreHeld() const        { return inputsOpen.load (std::memory_order_acquire) == 0; }
    bool inputsAreSilent() const      { return inputsSilentSerial.load (std::memory_order_acquire) == inputHoldSerial.load (std::memory_order_acquire); }

    /** Test aid, for a copy of the app run with LIVEROOM_DATA_DIR (`studio do=inputSignal`, the only code that sets
        one): a made-up signal in place of an interface input, as MemberFeed::test is in place of a player's. Impulses
        stand at the same timeline positions as a player's with the same period and delay. In the installed app none
        is ever on, and it costs one relaxed load a block (docs/realtime-rules.md 3.1, a test-only tap).
    */
    static constexpr int mostTestInputs = 8;
    struct TestInput
    {
        std::atomic<int> channel { -1 };   // the StudioMix channel it stands in for; -1: not in use
        TestSignal signal;
        double phase = 0.0;                // the audio thread's own
    };
    TestInput testInputs[mostTestInputs];
    std::atomic<int> testInputsOn { 0 };   // how many are in use (message thread counts)

    const String getName() const override                 { return "Studio"; }
    void prepareToPlay (double, int blockSize) override;
    void releaseResources() override                      {}
    void processBlock (AudioBuffer<float>&, MidiBuffer&) override;
    double getTailLengthSeconds() const override          { return 0.0; }
    bool acceptsMidi() const override                     { return false; }
    bool producesMidi() const override                    { return false; }
    AudioProcessorEditor* createEditor() override         { return nullptr; }
    bool hasEditor() const override                       { return false; }
    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const String&) override  {}
    void getStateInformation (MemoryBlock&) override      {}
    void setStateInformation (const void*, int) override  {}

private:
    Timeline& timeline;
    void mix (AudioBuffer<float>&);
    bool takeInputs (AudioBuffer<float>&, const Timeline::Block&, int numSamples, bool wanted);
    bool renderTrack (const TrackPlan&, const Timeline::Block&, int numSamples, const float* inL, const float* inR, float gateMove,
                      const float* const* inputs);
    void tap (const TrackPlan&, bool rendered, int numSamples, float gateMove, float shareNow, bool fromNothing, AudioBuffer<float>&);
    AudioBuffer<float> scratch;   // 0-1: one track; 2-3: one clip
    AudioBuffer<float> busScratch;   // two channels for each bus slot, then two for the master: what plays into them in this block
    AudioBuffer<float> effectScratch;   // what an effect plugin is given: as many channels as it asks for, up to these
    AudioBuffer<float> inputScratch;    // 0: silence; then one for each test input
    AudioBuffer<float> tapScratch;      // 0-1: a track on its way to the players' mixes, as its TapDelay gives it
    MidiBuffer noMidi;
    static constexpr int mostEffectChannels = 16;

    InputTap inputTaps[mostInputTaps];
    std::atomic<int> tapsInUse { 0 };              // taps [0, tapsInUse) are looked at
    std::atomic<uint64> meteredInputs { 0 };
    std::atomic<float> inputPeaks[inputChannels] {};   // audio thread: load, compare, store; message thread: exchange
    std::atomic<float> partPeaks[parts] {};            // the same, for each part's pair of outputs
    std::atomic<int> inputsOpen { 1 };             // 1 or 0: holdInputsNow, letInputsGoNow
    std::atomic<uint32> inputHoldSerial { 1 };     // message thread: the number of the latest hold
    std::atomic<uint32> inputsSilentSerial { 0 };  // audio thread: the hold after whose fade nothing is heard (never the number of a hold not yet taken)

    // the audio thread's own, for the block being made
    const float* inputNow[inputChannels] {};       // each channel's samples in this block, or null: not there
    bool openNow = true;                           // the hold, as read at the top of this block
    bool anyInputHeard = false;                    // some track's input is still in what is heard
    uint32 chunkNow = 0;                           // counts the chunks made (mix)
    float tapShare = 0.0f;                         // the Song channel's pair: 0 the whole song as the Main mix has it, 1 the tracks that are no part, one by one; moved by time
    std::atomic<uint32> tapHoldSerial { 1 };       // message thread: the number of the latest taps' hold
    std::atomic<uint32> tapsQuietSerial { 0 };     // audio thread: the hold after whose fade no held track is heard
    bool tapHeldHeard = false;                     // the audio thread's own: a track under the taps' hold still gave sound in this block
    uint32 fedPairs = 0;                           // the pairs something was tapped into in this chunk: bit 0 the Song channel's, 1..6 the parts'
    float monitorStep = 1.0f / 480.0f;             // one sample's share of monitorSeconds

public:
    static constexpr int mostBuses = 16;
};

//==============================================================================
/** Stands between a band member's input and their plugin. Idle, it passes the input and the MIDI straight
    through. While the timeline plays, it gives the plugin the member's "midi" track instead of the live
    MIDI (unless the track is armed, or silent). The live input always passes.
    The bare input and the incoming MIDI are tapped here for recording.
*/
/** How hard each note is taken to have been hit, for how hard it arrived: Live Room's own velocity curves,
    worked out in full for every note and velocity so the audio thread only has to look one number up.
    out[note][velocity]; made once and never changed afterwards.
*/
struct VelocityTable
{
    uint8 out[128][128];
};

/** What a drummer's hi-hat pedal settings come to, worked out in full so the audio thread only looks things up:
    which note each note is passed on as (a hi-hat hit becomes the plugin's "trigger" note, which lets the pedal
    choose the sound), and what each position of the pedal's controller is passed on as (the player's own
    "fully open" and "fully closed" stretched to the whole range). Made once and never changed afterwards.
*/
struct HatPedalTable
{
    uint8 note[128];
    uint8 position[128];
    int controller = 4;   // the pedal's controller number
};

/** The MIDI of one chosen device, for one member. While it is active the member's feed plays what arrives here
    in place of the MIDI of every device (which is what the graph hands it). Filled on the MIDI thread by the
    engine's router, emptied on the audio thread by the feed.
*/
struct MidiRoute
{
    MidiMessageCollector collector;
    std::atomic<bool> active { false };
};

class MemberFeed final : public AudioProcessor
{
public:
    MemberFeed (Timeline&, int memberId);

    std::shared_ptr<MidiRoute> route;          // set before the feed joins the graph, and never changed

    /** The member's velocity curves, or none (every hit passes as it came). Message thread. The audio thread
        picks the new table up at its next block; the old one is freed once no block can still be reading it.
    */
    void setVelocityTable (Timeline&, std::shared_ptr<const VelocityTable>);

    /** The member's hi-hat pedal settings, or none (every note and controller passes as it came). As above. */
    void setHatPedalTable (Timeline&, std::shared_ptr<const HatPedalTable>);

    std::atomic<CaptureSink*> drySink { nullptr };
    std::atomic<MidiSink*> midiSink { nullptr };
    AudioProcessorGraph::Node::Ptr gainNode;   // the member's volume stage, which is told the track's own volume and pan

    /** Plays one note through this member's instrument alone (the piano roll trying a note): note, velocity
        and for how long, packed for the audio thread to pick up.
    */
    void audition (int note, int velocity)        { auditionAsked.store (((uint32) (note & 0x7f) << 8) | (uint32) (velocity & 0x7f) | 0x10000u); }

    /** The input meter: the largest sample that came in on the member's input since the last call, as the interface
        gives it, before the plugin and before any level or mute (a made-up test signal counts as the input it stands
        for). A meter like every other (docs/realtime-rules.md 3.1): the audio thread loads, compares and stores, and
        the one reader, Engine::updateMeters on the message thread, takes it with exchange. A member whose input pair
        goes past the feed has its input meter in its volume stage (GainProcessor::readInputPeak).
    */
    float readInputPeak()                         { return inputPeak.exchange (0.0f, std::memory_order_relaxed); }

    /** For Engine::bandHeard ("is somebody playing?", Heard.h; docs/realtime-rules.md 3.15), both measured where the
        input meter is, on the audio thread, and read by Engine::listenForBand alone, on the message thread.
        `played`: how loud the member's input is, 20 ms at a time (a made-up test signal counts as the input it stands
        for; nothing for a member whose input pair goes past the feed: GainProcessor::played).
        notesPlayed(): how many note-ons have arrived live for this member so far, from its MIDI device or from every
        device, before a recorded track takes their place (a track's own notes and a note tried from the piano roll
        are not counted: nobody played them). It only goes up, and wraps.
    */
    heard::PlayMeter played;
    uint32 notesPlayed() const noexcept           { return liveNotes.load (std::memory_order_relaxed); }

    // test aids
    TestSignal test;
    void setTestNotes (Timeline&, std::shared_ptr<const TestNotes>);
    static constexpr int logSize = 8192;
    struct Sent { int64 at; uint8 bytes[3]; bool fromTrack; };
    std::array<Sent, logSize> sent;            // every MIDI message handed to the plugin while the timeline rolled
    std::atomic<int> numSent { 0 };

    const String getName() const override                 { return "Feed"; }
    void prepareToPlay (double sampleRate, int blockSize) override;
    void releaseResources() override                      {}
    void processBlock (AudioBuffer<float>&, MidiBuffer&) override;
    double getTailLengthSeconds() const override          { return 0.0; }
    bool acceptsMidi() const override                     { return true; }
    bool producesMidi() const override                    { return true; }
    AudioProcessorEditor* createEditor() override         { return nullptr; }
    bool hasEditor() const override                       { return false; }
    int getNumPrograms() override                         { return 1; }
    int getCurrentProgram() override                      { return 0; }
    void setCurrentProgram (int) override                 {}
    const String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const String&) override  {}
    void getStateInformation (MemoryBlock&) override      {}
    void setStateInformation (const void*, int) override  {}

private:
    void endNotes (MidiBuffer&, bool everyChannel);
    void shapeVelocities (MidiBuffer&) noexcept;
    void noteSent (const uint8* bytes) noexcept;
    void log (int64 at, const uint8* bytes, bool fromTrack) noexcept;
    void meterInput (const float* in, int n) noexcept;
    void countPlayed (const MidiBuffer&) noexcept;

    Timeline& timeline;
    const int memberId;
    AudioBuffer<float> scratch;                // 0: the tracks, summed; 1-2: one track; 3-4: one clip
    std::atomic<const VelocityTable*> velocityTable { nullptr };
    std::shared_ptr<const VelocityTable> heldVelocityTable;   // message thread: keeps the one in use alive
    std::atomic<const HatPedalTable*> hatPedalTable { nullptr };
    std::shared_ptr<const HatPedalTable> heldHatPedalTable;
    std::atomic<float> inputPeak { 0.0f };     // audio thread: load, compare, store; message thread: exchange (readInputPeak)
    std::atomic<uint32> liveNotes { 0 };       // audio thread: counts up (countPlayed); message thread: load (notesPlayed)
    std::atomic<uint32> auditionAsked { 0 };
    int auditionNote = -1;                     // the note being tried, and how many samples until it is let go
    int64 auditionLeft = 0;
    bool midiDriven = false;
    const Snapshot* lastSnapshot = nullptr;
    uint64 drivenMark = 0;                     // the notesMark of the track that played the plugin in the last block one did
    // what the track has left the plugin holding, to be put right when it stops, jumps or lets go
    std::array<std::bitset<128>, 16> sounding, pressed;   // notes on, and notes with pressure on them (a cymbal being choked)
    std::array<std::bitset<128>, 16> grabbed;  // cymbals grabbed and not yet let go (shapeVelocities)
    int grabsToLetGo = 0;                      // blocks until they are
    uint16 used = 0, bent = 0, pressured = 0;              // channels played on, with the pitch wheel moved, with channel pressure
    double sinePhase = 0.0;
    TestSounds testSounds;                     // test aid: the audio thread's own
    std::atomic<const TestNotes*> testNotes { nullptr };
    std::shared_ptr<const TestNotes> heldTestNotes;
    MidiBuffer outgoing;
};

/** Mixes one track's clips into left and right (which it clears first). `spare` is two more channels of
    room to work in. Returns false if some audio wasn't loaded in time.
*/
bool renderClips (const TrackPlan&, int64 pos, int numSamples, float* left, float* right, float* spareL, float* spareR) noexcept;
}
