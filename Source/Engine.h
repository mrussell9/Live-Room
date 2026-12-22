#pragma once

#include <JuceHeader.h>
#include "Studio/Timeline.h"
#include "Studio/Probe.h"
#include "SecondInput.h"
#include "PanLaw.h"
#include "PluginEditors.h"
#include "LeavingPlugins.h"
#include "Platform.h"   // (what only the system can say or do: captureNativeView, systemReducesMotion, clickNativeView...)

namespace studio { class Studio; }
namespace amp { class Library; }

enum class InstrumentType { drums, guitar, bass, keys, vocals };
constexpr int noAmp = 3;   // the value of Member::amp that means "show no amp"
constexpr int guitarModels = 4, acousticModel = 3;   // the acoustic is the last guitar model, and plays without an amp
constexpr int maxSlots = 30;   // the mixer's slots: 23 for instruments and microphones, the song's, and six for the parts of a backing song (Engine::studioSlot, firstPartSlot)
constexpr int maxMixes = 8;    // how many band members can have a personal monitor mix
static_assert (2 + maxSlots * 2 <= widestGraphNode && 2 + maxMixes * 2 <= widestGraphNode,   // (MasterProcessor: Main and the sends in, Main and the mixes out)
               "the master stage is wider than the graph plays without the heap (docs/realtime-rules.md 3.13)");

inline const Array<InstrumentType>& allInstrumentTypes()
{
    static const Array<InstrumentType> types { InstrumentType::drums, InstrumentType::guitar, InstrumentType::bass,
                                               InstrumentType::keys, InstrumentType::vocals };
    return types;
}

String instrumentLabel (InstrumentType);   // "Drums", "Guitar", ...
String defaultMemberName (InstrumentType); // "Drummer", "Guitarist", ...

//==============================================================================
/** Records whatever passes one point in the signal chain to a WAV file. The audio thread only hands
    samples over; a background thread does the writing, so recording never holds up the sound.
*/
class RecorderTap final
{
public:
    bool start (const File&, double sampleRate, TimeSliceThread& writerThread);
    void stop();
    void write (const AudioBuffer<float>&);   // called on the audio thread

private:
    SpinLock lock;
    std::unique_ptr<AudioFormatWriter::ThreadedWriter> writer;
};

//==============================================================================
/** Stereo volume/pan/mute stage with a peak meter, placed after each member's plugin. */
class GainProcessor final : public AudioProcessor
{
public:
    GainProcessor();

    RecorderTap tap;              // this member's own track, when recording separate files

    /*  The Main mix volume with the Main mix pan already worked into it (see panSides): one gain for each side,
        worked out on the message thread. Both are ramped. At the centre the two are the same number.
    */
    void setGain (float left, float right)   { gainL.store (left); gainR.store (right); }
    void setMuted (bool m)        { muted.store (m); }

    /*  A doubled amp in a Main mix that plays from one output (docs/nam-plan.md 5e, 5.2): the channel's left side is
        the played take and its right a second take, later, and the Main mix's fold to one output comes after its
        limiter and its taps, so the two cannot be kept apart there by gains. With this on, the right side is made
        the left, in the Main mix's path only: after the take's tap and the copy for the players' mixes, before the
        Main mix volume and pan. A gain like the others: 0 or 1, ramped over 30 ms; at 0 and settled nothing is
        run and the samples are not touched. Set by Engine::pushMainGain, message thread.
    */
    void setMainPlayedSide (bool on)   { mainPlayedSide.store (on ? 1.0f : 0.0f, std::memory_order_relaxed); }
    bool mainPlaysPlayedSide() const   { return mainPlayedSide.load (std::memory_order_relaxed) > 0.5f; }   // (as last set: tests)
    float readPeak()              { return peak.exchange (0.0f); }       // after the Main mix volume and pan
    float readSendPeak()          { return sendPeak.exchange (0.0f); }   // what the players' mixes are given: before that volume and pan, after mute

    /*  The input meter of a member whose input pair comes straight to this stage, past the feed and any plugin (a
        stereo audio source, a kit module's own sound: Engine::rewire). What arrives here is then the interface's own
        signal, and with this on its largest sample is kept, before the trim and the mute. Everyone else's input meter
        is the feed's (studio::MemberFeed::readInputPeak) and this stays off: one relaxed load a block, nothing run.
        Set by Engine::rewire (message thread) and read by the audio thread; the peak is read by Engine::updateMeters.
    */
    /*  The chain's hold: while the wiring before this stage is changed (an effect added, removed or moved:
        Engine::holdChain), what arrives here is faded to nothing over holdSeconds, kept at nothing, and faded in
        again when the hold is let go. It is the first thing the stage does, so the take's tap, the players' mixes and
        the Main mix all hear the same fade and none hears the wiring change. A gain like the others: at rest at 1
        (always, for a stage nobody holds) no sample is touched.

        How the message thread knows the fade has ended. Each hold has a number: holdChainNow stores "closed" and then
        counts `holdSerial` up. The audio thread reads the number first and "open or closed" second, at the top of
        every block, so a block that read hold N's number also saw it closed (or saw a later letting go, which only
        the holder of N can have made, and then nobody waits for N). When such a block leaves the gate at rest at
        nothing, it stores that number in `silentSerial`. chainIsSilent() is "the number of the hold in force has been
        stored": from the block after that one, nothing passes until the hold is let go. A plain flag would not do: read
        just after a letting go and a new hold, it could still say "silent" from the hold before while a block is
        fading in (plugin-host, found before the review).
        Message thread: holdChainNow, letChainGoNow, chainIsHeld, chainIsSilent. Audio thread: the rest.
    */
    void holdChainNow()           { chainOpen.store (0.0f, std::memory_order_release); holdSerial.fetch_add (1); }
    void letChainGoNow()          { chainOpen.store (1.0f, std::memory_order_release); }
    bool chainIsHeld() const      { return chainOpen.load (std::memory_order_acquire) < 0.5f; }
    bool chainIsSilent() const    { return silentSerial.load (std::memory_order_acquire) == holdSerial.load (std::memory_order_acquire); }
    static constexpr double holdSeconds = 0.01;

    void setMetersInput (bool on) { metersInput.store (on, std::memory_order_relaxed); }
    bool isMeteringInput() const  { return metersInput.load (std::memory_order_relaxed); }   // (as last set: tests)
    float readInputPeak()         { return inputPeak.exchange (0.0f, std::memory_order_relaxed); }

    /*  How loud that input pair is, 20 ms at a time, for Engine::bandHeard (Heard.h; docs/realtime-rules.md 3.15):
        measured with the input meter, so only while metersInput is set, on the samples as they arrive, before the
        trim and the mute, the louder of the two sides. Read by Engine::listenForBand alone (message thread). Everyone
        else's is their feed's (studio::MemberFeed::played).
    */
    heard::PlayMeter played;

    /*  For the Studio. `wetSink` records what comes in (after the plugin, before any volume); `stemSink` takes
        what goes out, when the timeline is exported track by track. The trim is the volume and pan of the
        recorded track that is playing through this member's plugin (1, 1 when none is).
    */
    std::atomic<studio::CaptureSink*> wetSink { nullptr }, stemSink { nullptr };
    void setTrim (float left, float right)   { trimL.store (left, std::memory_order_relaxed); trimR.store (right, std::memory_order_relaxed); }

    /*  Channels 0-1 carry the signal after this member's volume and pan, for the main mix.
        Channels 2-3 carry it before the volume and pan (but still silenced by mute), for the personal
        monitor mixes, so each musician's own balance and placing is independent of the main one.
    */

    const String getName() const override                 { return "Gain"; }
    void prepareToPlay (double sampleRate, int) override;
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
    std::atomic<float> gainL { 1.0f }, gainR { 1.0f }, peak { 0.0f }, sendPeak { 0.0f };
    std::atomic<bool> muted { false };
    SmoothedValue<float> smoothedL { 1.0f }, smoothedR { 1.0f }, gate { 1.0f };
    std::atomic<float> trimL { 1.0f }, trimR { 1.0f };
    float trimNowL = 1.0f, trimNowR = 1.0f;
    std::atomic<float> mainPlayedSide { 0.0f };    // 0 or 1: what `playedSide` is ramped to
    std::atomic<bool> metersInput { false };       // setMetersInput
    std::atomic<float> inputPeak { 0.0f };         // audio thread: load, compare, store; message thread: exchange (readInputPeak)
    SmoothedValue<float> playedSide { 0.0f };      // the audio thread's own
    std::atomic<float> chainOpen { 1.0f };         // 1 or 0: what `chainGate` is ramped to (holdChainNow, letChainGoNow)
    std::atomic<uint32> holdSerial { 1 };          // message thread: the number of the latest hold
    std::atomic<uint32> silentSerial { 0 };        // audio thread: the hold whose fade down has ended (never the number of a hold not yet taken)
    SmoothedValue<float> chainGate { 1.0f };       // the audio thread's own
};

//==============================================================================
/** Listens to every output of a member's plugin, pair by pair (a drum plugin can send each drum out of its own).
    It makes no sound: the Studio records an output pair from here, and it remembers which pairs have carried
    any sound, so the Studio can tell which outputs are in use.
*/
class OutputTap final : public AudioProcessor
{
public:
    static constexpr int mostPairs = 16;
    static_assert (mostPairs * 2 <= widestGraphNode, "OutputTap is wider than the graph plays without the heap (docs/realtime-rules.md 3.13)");

    OutputTap() : AudioProcessor (BusesProperties().withInput ("In", AudioChannelSet::discreteChannels (mostPairs * 2))) {}

    std::atomic<studio::CaptureSink*> sinks[mostPairs] {};
    std::atomic<float> loudest[mostPairs] {};      // the loudest each pair has been since it was last asked

    const String getName() const override                 { return "Outputs"; }
    void prepareToPlay (double, int) override             {}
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
};

//==============================================================================
/** The band's clock: tempo, time signature and play/stop. Plugins read it as their host transport
    (so Superior Drummer's grooves can follow it), and the click is generated from it.

    It is also the Studio's timeline: `samples` is the playhead. The Studio's Timeline (Studio/Timeline.h)
    decides where the playhead is at the start of every block of sound and writes it here; the master stage
    then moves it on through the block, as it always has.
*/
class Transport final : public AudioPlayHead
{
public:
    Optional<PositionInfo> getPosition() const override;

    std::atomic<float> bpm { 120.0f };
    std::atomic<int> beatsPerBar { 4 };
    std::atomic<bool> playing { false }, clickOn { true };
    std::atomic<bool> restart { false };        // set when play is pressed: start again from the top
    std::atomic<double> sampleRate { 48000.0 };
    std::atomic<double> beats { 0.0 };          // position in quarter notes since play was pressed
    std::atomic<int64> samples { 0 };           // the same position in samples
    std::atomic<int> beatInBar { -1 };          // which beat is sounding (0 = first of the bar), for the beat lights

    // Written by the Studio's Timeline on the audio thread.
    std::atomic<int> drive { -1 };              // -1: no timeline is driving (then `playing` alone decides). 0 stopped, 1 rolling, 2 counting in
    std::atomic<bool> resync { false };         // `beats` was just set to a new place: the click starts afresh from there
    std::atomic<bool> recording { false };
    std::atomic<int> clickDelay { 0 };          // samples: how late the graph delivers the timeline, so the click can match it
    std::atomic<bool> looping { false };        // the timeline's loop, for the plugins
    std::atomic<int64> loopStart { 0 }, loopEnd { 0 };
};

//==============================================================================
/** The last stage before the speakers: adds the click, then master volume and a safety limiter, with meters.
    It also moves the transport forward, once per block.
*/
class MasterProcessor final : public AudioProcessor
{
public:
    explicit MasterProcessor (Transport&);

    RecorderTap tap;              // the finished mix, exactly as it goes to the speakers
    std::atomic<studio::CaptureSink*> mixSink { nullptr };   // the same, for the Studio (export, and test captures)

    void setGain (float linear)   { gain.store (linear); }
    float readPeak()              { return peak.exchange (0.0f); }       // output level since the last call
    float readReduction()         { return reduction.exchange (1.0f); }  // lowest limiter gain since the last call (1 = idle)

    /*  Personal monitor mixes. Input channels 0-1 are the main mix; after them come a stereo pair for
        every mixer slot (one per instrument or microphone). Output channels 0-1 are the main mix;
        after them come a stereo pair for every monitor mix, each with its own balance, level and limiter.
    */
    static constexpr int firstSendChannel = 2, firstMixChannel = 2;
    /*  How much of a slot one mix hears, on each side: the send level with that mix's own pan worked into it
        (see panSides), 0 and 0 when the slot is muted in that mix. Worked out on the message thread; the audio
        thread ramps each side to it across a block.
    */
    void setSend (int mix, int slot, float left, float right)
    {
        const auto at = (size_t) ((mix * maxSlots + slot) * 2);
        sendTargets[at].store (left);
        sendTargets[at + 1].store (right);
    }
    void setMix (int mix, bool active, float gain, bool click, bool mono);
    void setMainMono (bool mono)                   { mainMono.store (mono); }   // fold the main mix to one channel on its way out
    float readMixPeak (int mix)                    { return mixPeaks[(size_t) mix].exchange (0.0f); }
    float readMixReduction (int mix)               { return mixReductions[(size_t) mix].exchange (1.0f); }   // that mix's own limiter: its lowest gain since the last call (1 = idle)

    /*  A test copy's ear in one player's mix: what that mix sends to its output (after its level, mono fold,
        click and limiter). Attached and taken away like mixSink; `monitorSinkMix` is set before the sink is.
    */
    std::atomic<studio::CaptureSink*> monitorSink { nullptr };
    std::atomic<int> monitorSinkMix { 0 };

    const String getName() const override                 { return "Master"; }
    void prepareToPlay (double sampleRate, int) override;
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

    static constexpr float ceiling = 0.891f;   // -1 dBFS: nothing leaves the app louder than this

private:
    Transport& transport;
    std::atomic<float> gain { 1.0f }, peak { 0.0f }, reduction { 1.0f };
    SmoothedValue<float> smoothed { 1.0f };
    float envelope = 1.0f, release = 0.001f;

    // click: a short decaying beep, higher on the first beat of each bar
    int64 lastBeat = -1;
    float clickLevel = 0.0f, clickPhase = 0.0f, clickStep = 0.0f, clickDecay = 0.999f;

    // monitor mixes
    std::array<std::atomic<float>, maxMixes * maxSlots * 2> sendTargets {};   // [mix][slot][side]
    std::array<float, maxMixes * maxSlots * 2> sendNow {};
    std::array<std::atomic<float>, maxMixes> mixGains {}, mixPeaks {}, mixReductions {};
    std::array<std::atomic<bool>, maxMixes> mixActive {}, mixClick {}, mixMono {};
    std::atomic<bool> mainMono { false };
    std::array<float, maxMixes> mixGainNow {}, mixEnvelope {};
    AudioBuffer<float> sends;            // a private copy of every slot's signal for this block
    std::vector<float> clickSignal;      // the click, so every mix can have it too
    std::vector<float> clickLine;        // the click on its way out, when it has to wait for the plugins' delay
    int clickLinePos = 0;
};

//==============================================================================
/** Keeps a short, readable log of the MIDI arriving from every device, for the MIDI monitor. */
class MidiLog final : public MidiInputCallback
{
public:
    void handleIncomingMidiMessage (MidiInput* source, const MidiMessage&) override;
    StringArray recent() const;        // newest last
    void clear();
    int total() const                  { return count.load(); }

    static String describe (const MidiMessage&);

private:
    CriticalSection lock;
    StringArray lines;
    std::atomic<int> count { 0 };
};

//==============================================================================
/** What the hi-hat pedal sends, with its time, beside every hit: for seeing whether a kit reports the pedal while
    it moves or only when something is hit. Always kept (the last few thousand), so the picture can be opened
    after the playing. The Hi-hat Pedal window draws it.
*/
class HatTrace final : public MidiInputCallback
{
public:
    struct Event { double at = 0.0; bool pedal = false; int channel = 0, note = 0, value = 0; };   // pedal: its position in value; else a hit
    struct Summary { int pedal = 0, alone = 0, withHit = 0, hits = 0, lowest = -1, highest = -1; };

    static constexpr double together = 0.005;   // a pedal message this close to a hit came because of the hit

    void handleIncomingMidiMessage (MidiInput*, const MidiMessage& m) override
    {
        if (m.isController() && m.getControllerNumber() == controller.load (std::memory_order_relaxed))
            add (true, m.getChannel(), m.getControllerNumber(), m.getControllerValue());
        else if (m.isNoteOn())
            add (false, m.getChannel(), m.getNoteNumber(), m.getVelocity());
    }

    void add (bool pedal, int channel, int note, int value, double at = -1.0);   // (at: only a test gives the time itself)
    std::vector<Event> all() const;
    int total() const                  { return count.load(); }
    void clear();

    static bool withHit (const std::vector<Event>&, size_t index);   // is there a hit within `together` of this pedal message?
    static Summary summarise (const std::vector<Event>&);
    static String verdict (const Summary&);
    static String asText (const std::vector<Event>&);

    std::atomic<int> controller { 4 };

private:
    CriticalSection lock;
    std::vector<Event> events;
    std::atomic<int> count { 0 };
};

//==============================================================================
/** The last few drum hits and cymbal chokes to arrive from any MIDI device: which note, how hard, and which
    kind. The phone's drum screen shows hits as dots on the velocity curve, and "learn" (on the phone and in the
    Drum Notes window) gives the next one to arrive to a pad. A choke is polyphonic aftertouch on a note.
*/
class DrumHits final : public MidiInputCallback
{
public:
    struct Hit { int number = 0, note = 0, velocity = 0; bool choke = false; int pedal = -1; };   // pedal: where the hi-hat pedal was then (-1: not known)

    void handleIncomingMidiMessage (MidiInput*, const MidiMessage& m) override
    {
        if (m.isNoteOn())                                     add (m.getNoteNumber(), m.getVelocity(), false);
        else if (m.isAftertouch() && m.getAfterTouchValue() > 0)   add (m.getNoteNumber(), m.getAfterTouchValue(), true);   // (a value of 0 is the grip let go)
        else if (m.isController() && m.getControllerNumber() == pedalController.load (std::memory_order_relaxed))   pedalAt (m.getControllerValue());
    }

    /*  The hi-hat pedal: where it is now as the kit sent it (0 open .. 127 closed, -1 until it has moved), and how
        often it has moved, so the phone can show the foot. Which controller is the pedal is set by the engine.
    */
    void pedalAt (int position) noexcept   { pedal.store (position & 0x7f, std::memory_order_relaxed); pedalMoves.fetch_add (1, std::memory_order_relaxed); }
    int pedalPosition() const              { return pedal.load (std::memory_order_relaxed); }
    int pedalCount() const                 { return pedalMoves.load (std::memory_order_relaxed); }
    std::atomic<int> pedalController { 4 };

    /*  Called on the MIDI thread, so it takes no lock and makes nothing: it claims the next number and
        writes one fixed-size record (the hit's number, the pedal's position, kind, note and velocity packed into one value).
    */
    void add (int note, int velocity, bool choke) noexcept
    {
        const auto number = (uint64) count.fetch_add (1) + 1;
        const auto foot = (uint64) (pedal.load (std::memory_order_relaxed) + 1) & 0xff;   // (0: not known)
        recent[(size_t) ((number - 1) % recent.size())].store ((number << 24) | (foot << 16) | (choke ? 0x8000u : 0u) | ((uint64) (note & 0x7f) << 8) | (uint64) (velocity & 0x7f));
    }

    /*  Those that came after number `after`, oldest first. Any thread. */
    Array<Hit> since (int after) const
    {
        const auto total = count.load();
        Array<Hit> hits;

        for (int n = jmax (after, total - (int) recent.size(), 0); n < total; ++n)
        {
            const auto packed = recent[(size_t) n % recent.size()].load();

            if ((int) (packed >> 24) == n + 1)   // not one a newer hit has since been written over
                hits.add ({ n + 1, (int) ((packed >> 8) & 0x7f), (int) (packed & 0x7f), (packed & 0x8000u) != 0, (int) ((packed >> 16) & 0xff) - 1 });
        }

        return hits;
    }

    int total() const   { return count.load(); }

private:
    std::array<std::atomic<uint64>, 32> recent {};
    std::atomic<int> count { 0 };
    std::atomic<int> pedal { -1 }, pedalMoves { 0 };
};

//==============================================================================
/** Hands each MIDI device's messages to the members who chose that device (see studio::MidiRoute). Members who
    listen to every device are not its business: they get everything through the graph, as always.
*/
class MidiRouter final : public MidiInputCallback
{
public:
    using Routes = std::vector<std::pair<String, std::shared_ptr<studio::MidiRoute>>>;   // a device's name, and who listens to it

    void handleIncomingMidiMessage (MidiInput* source, const MidiMessage& m) override   { if (source != nullptr) from (source->getName(), m); }

    void from (const String& device, const MidiMessage& m)
    {
        const ScopedLock guard (lock);

        for (auto& [name, route] : routes)
            if (name == device)
                route->collector.addMessageToQueue (m);
    }

    void toEveryone (const MidiMessage& m)   // (a test note, which belongs to no device)
    {
        const ScopedLock guard (lock);

        for (auto& route : routes)
            route.second->collector.addMessageToQueue (m);
    }

    void set (Routes r)   { const ScopedLock guard (lock); routes = std::move (r); }

private:
    CriticalSection lock;
    Routes routes;
};

//==============================================================================
/*  Why a member's plugin is not running after a load was tried (Member::loadFailure), decided at the moment the
    load failed. missing: the plugin is not on this computer (its file is not where the band says it is; for a
    plugin the system names rather than a file, it is not among those found). failed: it is there and would not
    load. The member keeps its description and its settings either way (Member::plugin, Member::pendingState),
    and Engine::loadPluginAgain tries again with both. Message thread only. */
enum class LoadFailure { none, missing, failed };

/*  One plugin's settings, kept with an instrument that has had that plugin and now has another (or none), so that
    changing Tone King to Nolly and back loses nothing (Member::kept, Engine::choosePlugin; docs/architecture.md
    section 6). Message thread only. */
struct KeptSettings
{
    PluginDescription plugin;
    MemoryBlock state;
};

/** Whether two descriptions are the same plugin, wherever its file is: format name and unique id agree. The one test
    for "the same plugin" in kept settings and in Engine::loadPluginAgain's search for a plugin in another folder. */
bool isSamePlugin (const PluginDescription&, const PluginDescription&);

/** A page of a plugin's own window that the Stage can ask for (Engine::showPluginPage). */
enum class PluginPage { pedals, amp, cab };   // (cab: the built-in amp's Cab page only; Design/07 A2)

/*  The settings an instrument's plugin had just before a preset was loaded over them, when they would otherwise have
    been lost: they matched no preset, or the preset they came from had been changed (Member::edited,
    Engine::keepEdited, Engine::putEditedBack). `name`: the preset they were edited from, empty if they matched none.
    In memory only: not written with a band, a scene or a saved player. Message thread only. */
struct EditedPreset
{
    PluginDescription plugin;
    String name;
    MemoryBlock state;
};

struct Member
{
    int id = 0;
    InstrumentType type = InstrumentType::guitar;
    String name;
    String uid;                          // stays the same for as long as this member exists, in the room or saved away
    String label;                        // what its player calls this instrument ("Tele", "Drop D"); empty for the usual name
    int model = 0;                       // for a guitar, whether it is the acoustic (isAcoustic); otherwise kept in the files only (it chose the rooms' picture of it, gone 2026-12-17)
    int inputRight = -1;                 // taking a stereo pair: the input for its right side (inputChannel is the left)
    bool takesPair() const   { return source || type == InstrumentType::drums; }   // an audio source, or drums heard as a module's own sound
    bool source = false;                 // an audio source (a tablet, a phone, a player) on a line input: kept like a microphone (always on, beside its
                                         // owner's instruments), and named and offered as what it is. Its type is vocals.
    int ownerId = 0;                     // set on a microphone or extra instrument that belongs to another member
    int activeId = 0;                    // on an owner: which of their instruments is the one being played (-1 = none: all switched off)
    bool standby = false;                // an instrument its owner has switched away from (kept loaded, but silent)
    int amp = 0;                         // noAmp hides this instrument's amp; anything else shows the one its plugin has

    // (How its amp looked in the rooms (ampHead, ampCab, ampBoard), where its player stood (station; before that x, y,
    //  ampX, ampSide) and the band's room (stageRoom, roomNotChosen) went with the rooms: docs/stage-tabs-plan.md c1
    //  and c2. An older file's attributes are passed over when read and not written again.)

    std::optional<PluginDescription> plugin;
    bool loading = false;
    String loadError;
    LoadFailure loadFailure = LoadFailure::none;   // set with loadError, and cleared with it
    int loadSerial = 0;
    MemoryBlock pendingState;            // plugin state kept while the plugin isn't instantiated

    /*  The settings of plugins this instrument had before, most recent first, at most mostKept (the oldest goes).
        Never the plugin it has now (Engine::assignPlugin drops the set of the plugin that arrives). Written with a
        whole band and a saved player, not with a scene. Changed only by Engine::choosePlugin, assignPlugin and
        readMember. */
    std::vector<KeptSettings> kept;
    static constexpr int mostKept = 8;

    /*  The edited settings a preset was last loaded over, for the plugin the instrument has now (one set: a later
        one takes its place). Gone when they are put back, when the plugin goes or changes (Engine::clearPlugin),
        when a scene or a band hands the instrument other settings (Engine::readMember; a scene that leaves its
        settings as they are leaves this set too; a band read from a file starts with none) and when the app
        quits. Changed only by Engine::keepEdited, putEditedBack, clearPlugin and readMember, and by whoever asked
        for the load, if the load then failed (the set that was there before the load is put in its place
        again). */
    std::optional<EditedPreset> edited;

    /*  The plugin's whole state as it was once it had loaded, when it arrived with no settings given (a plugin newly
        chosen; not one from a band, a scene, a saved player or the kept settings). Empty otherwise, and from the
        first time the state is found to differ. While the state is still this (exactly, or but for what is not a
        setting: presets::sameButPage), nobody has changed anything:
        what looks edited is what the plugin did by itself (Superior Drummer arrives with its default kit marked as
        changed), and Engine::keepEdited keeps nothing. Set where the plugin arrives (Engine::assignPlugin), cleared
        by keepEdited and clearPlugin. */
    MemoryBlock arrivedState;

    /*  The effects after the instrument's plugin (a reverb, a delay, a compressor...), in the order the sound passes
        through them: input -> the plugin, if it has one -> each effect -> its volume (Engine::rewire). At most
        mostEffects. With no plugin (Direct, "DI") they work on the input itself. An effect that is off stays loaded
        and in the chain (the graph passes the sound by it); one that is loading, missing or failed is passed over,
        so it never silences the instrument, and keeps its settings in `state` for the next try and the next save.
        An instrument whose input pair is heard straight (an audio source on a pair, a kit module's own sound:
        Engine::effectsHeard) keeps its effects loaded and unheard. Written with a band, a scene and a saved player.
        Changed only through the Engine (addEffect, removeEffect, moveEffect, setEffectOn, loadEffectAgain,
        readMember); held by number (`id`, one count for the whole band), never by address: the list moves.
        Message thread only. */
    struct Effect
    {
        int id = 0;
        PluginDescription description;
        MemoryBlock state;                     // its settings while it is not running (loading, missing, failed)
        AudioProcessorGraph::Node::Ptr node;   // in the graph once it has loaded
        bool on = true;
        bool loading = false;
        String error;
        LoadFailure failure = LoadFailure::none;   // set with `error`, and cleared with it
        int loadSerial = 0;
        std::unique_ptr<AudioPluginInstance> arrived;   // it finished loading while the band was recorded: wired in when the take is over
        AudioProcessor* processor() const    { return node != nullptr ? node->getProcessor() : nullptr; }
    };
    std::vector<Effect> effects;
    static constexpr int mostEffects = 4;
    Effect* effect (int effectId)                { for (auto& fx : effects) if (fx.id == effectId) return &fx;  return nullptr; }
    const Effect* effect (int effectId) const    { for (auto& fx : effects) if (fx.id == effectId) return &fx;  return nullptr; }
    int effectIndex (int effectId) const         { for (size_t i = 0; i < effects.size(); ++i) if (effects[i].id == effectId) return (int) i;  return -1; }

    int inputChannel = 0;                // device input feeding the plugin, -1 for none
    float gainDb = 0.0f;
    float pan = 0.0f;                    // where it sits in the Main mix: -1 left .. 0 centre .. +1 right (see panSides). Set with Engine::setPan
    bool muted = false;
    bool moduleSound = false;            // drums: the kit module's own sound (its stereo input pair) is heard, and the plugin stays loaded but silent
    bool hearsModule() const { return type == InstrumentType::drums && moduleSound && plugin && inputChannel >= 0 && inputRight >= 0; }
    /*  Its input pair is heard straight: left and right into its volume stage, past its feed, its plugin and its effects
        (an audio source on a pair of inputs with no plugin; drums told to play the kit module's own sound). The one
        rule for it: Engine::rewire wires by it, and Engine::effectsHeard is its opposite. */
    bool pairHeardStraight() const { return takesPair() && inputChannel >= 0 && inputRight >= 0 && (! plugin || hearsModule()); }

    Image picture;                       // optional snapshot of the plugin UI shown instead of the drawing

    int slot = -1;                       // which mixer slot this instrument or microphone feeds
    bool doubled = false;                // Engine::isDoubled as the gains last pushed were worked out with it (set by Engine::updateMixer alone)

    // A band member's personal monitor mix (unused on the extra things they carry)
    int mixIndex = -1;                   // which of the monitor mixes is theirs, or -1
    int mixOutput = -1;                  // where it plays from: an output code (see Engine::outputChoices), or -1 for off
    float mixLevelDb = 0.0f;
    bool mixClick = true;                // whether they hear the click
    /*  What they hear of one instrument in their own mix: its level in dB, where it sits (-1 left .. +1 right)
        and whether it is silent in this mix alone ("mute in this mix": nobody else's ears change). By the
        instrument's id; one not listed is at 0 dB, in the centre, not muted. Set through the Engine's setters.
    */
    struct Send
    {
        float db = 0.0f, pan = 0.0f;
        bool muted = false;
        bool operator== (const Send& o) const   { return approximatelyEqual (db, o.db) && approximatelyEqual (pan, o.pan) && muted == o.muted; }
        bool operator!= (const Send& o) const   { return ! operator== (o); }
    };
    std::map<int, Send> sends;
    float mixMeter = 0.0f;
    float mixLimiterDb = 0.0f;           // how hard their mix's own limiter is working right now, in dB of reduction (0 = idle)
    /*  "Too loud: lower Mix level" (Design/04 1.6): their mix's limiter holds it down by tooLoudDb or more, and for
        tooLoudHoldMs after. One rule for the Mixes tab and the phones (/state mix.limiting). Set by Engine::updateMeters. */
    bool mixTooLoud = false;
    uint32 mixTooLoudUntil = 0;
    static constexpr float tooLoudDb = 3.0f;
    static constexpr uint32 tooLoudHoldMs = 3000;

    AudioProcessorGraph::Node::Ptr pluginNode, gainNode;
    AudioProcessorGraph::Node::Ptr tapNode;    // an OutputTap, while the plugin has more than one pair of outputs
    int outputPairs() const;                   // how many stereo outputs its plugin has (1 for most)
    String outputName (int pair) const;        // "Out 3/4" (pairs count from 0)
    OutputTap* outputTap() const                { return tapNode != nullptr ? static_cast<OutputTap*> (tapNode->getProcessor()) : nullptr; }
    String midiInput;                    // for an instrument played over MIDI: the one device it listens to; empty for none (as it comes); everyMidiDevice for all of them
    static constexpr const char* everyMidiDevice = "*";
    std::shared_ptr<studio::MidiRoute> midiRoute;
    AudioProcessorGraph::Node::Ptr feedNode;   // stands between the input and the plugin: the Studio's way in (Studio/Timeline.h)
    std::unique_ptr<DocumentWindow> window;
    float level = 0.0f;                  // smoothed meter value for the UI: after the Main mix volume and pan
    float sendLevel = 0.0f;              // the same for what the players' mixes are given: before the Main mix volume and pan, after mute
    /*  The input meter: what comes in on the instrument's input as the interface gives it, before the plugin and before
        any level or mute (studio::MemberFeed::readInputPeak; for an input pair that goes past the feed,
        GainProcessor::readInputPeak). Nothing for an instrument with no input. Smoothed as the two above. The clip
        light is lit by Engine::updateMeters when a sample at inputClipAt or above came in while the instrument was
        not on standby, and stays lit until whoever shows it puts it out (message thread: the Stage's Input page, on a click).
    */
    float inputLevel = 0.0f;
    bool inputClipped = false;
    static constexpr float inputClipAt = 0.999f;   // (a converter at full scale gives 1 - 2^-23 at 24 bits, 1 - 2^-15 at 16)

    /*  Whether it is being played, for Engine::bandHeard: the judge of its input (heard::PlayJudge in Heard.h, fed by
        Engine::listenForBand from the feed's or the volume stage's PlayMeter; started afresh by
        Engine::forgetInputMeter when another socket is chosen), and for an instrument played over MIDI the count of
        note-ons its feed had when last looked at and when that count last moved (Engine::listenForBand's clock, in
        milliseconds; -1: never). Message thread.
    */
    heard::PlayJudge playing;
    uint32 notesSeen = 0;
    double notesPlayedAt = -1.0;

    bool isInstrumentPlugin() const      { return plugin && plugin->isInstrument; }

    /** The Tone King Imperial plugin is a combo that comes in four colours. Each member chooses their own
        colour for the amp in the room (the plugin itself shares one colour between all its copies).
    */
    bool followsToneKing() const         { return plugin && plugin->name.containsIgnoreCase ("Tone King"); }
    int toneKingColour = 3;              // 0 turquoise, 1 red, 2 brown, 3 cream

    bool isAcoustic() const              { return type == InstrumentType::guitar && ((model % guitarModels) + guitarModels) % guitarModels == acousticModel; }

    /** An amp stands for a guitar or a bass (an acoustic too) that has a plugin, any plugin, loading or failed
        included, and is not set to No amp. */
    bool showsAmp() const                { return (type == InstrumentType::guitar || type == InstrumentType::bass) && plugin.has_value() && amp != noAmp; }
    AudioProcessor* processor() const    { return pluginNode != nullptr ? pluginNode->getProcessor() : nullptr; }

    /** Velocity curves: how hard a hit is taken to be, for how hard it arrived. A curve makes up for a pad of
        the player's own kit, and a pad is what sends a given MIDI note: so Live Room keeps a curve per incoming
        note, and applies it itself before the plugin, whatever kit the plugin has loaded. Points run from x = 0
        to x = 1 (velocity in), y is velocity out; a note with no entry passes as it came. They belong to the
        member: saved with the band and with a saved member, and no scene carries or changes them.
    */
    std::map<int, Array<Point<double>>> velocityCurves;

    /** With Superior Drummer the curves are the plugin's own: the list above is then Live Room's copy of them, by the
        note each pad has, written into the plugin again when the kit changes (see Engine::syncDrumSettings). These
        are what was last seen in the plugin, place by place in the kit: the drum that was there and its pads'
        curves, and the hi-hat with where its sounds began. Not saved.
    */
    struct SeenDrum { String drum, curves; };
    std::map<int, SeenDrum> seenDrums;
    String seenHat;
    Array<int> seenHatStarts;
    String seenPreset;

    /** The player's own kit: the pads they really have, each with the place in the kit it stands at (the plugin's
        name for the place: "Cymbal1", "Tom4"..., with "#2" for the second of two places that share one) and the notes it sends, by the way of hitting each plays ("Crash",
        "Bow Tip"...). When the kit in the plugin changes, each pad's notes are given to its own place again, so a
        change of kit never moves a pad (see Engine::syncDrumSettings); a place of theirs the new kit leaves empty
        is given a drum. drumAt: the drum the player last chose for a place, by "<library>|<place>".
    */
    struct KitPad { String name, position, type; std::map<String, Array<int>> notes; };   // type: what kind of cymbal it is ("Crash"), kept there whatever the kit puts in the place
    static String cymbalType (const String& drumName);   // Crash, Splash, China, Ride, Stack, or nothing
    Array<KitPad> kitPads;
    std::map<String, String> drumAt;

    /** A drummer's hi-hat pedal. They belong to the member as the curves do.
        follow: a hit on the hi-hat is passed to Superior Drummer as its "trigger" note, so that the pedal's
        position chooses the sound (wide open .. closed .. tight) instead of the kit's own open-or-closed.
        positions: Live Room's copy of where Superior Drummer begins each of the hi-hat's sounds after the first
        (pedal numbers, 0 open .. 127 closed; what the plugin's own hi-hat calibration sets), for each number of
        sounds a kit's hi-hat has had (the key). The plugin's are the ones that count: the copy is written into it
        when the kit changes (see Engine::syncDrumSettings).
    */
    struct HatPedal
    {
        bool follow = false;
        std::map<int, Array<int>> positions;
    };
    HatPedal hatPedal;

    /** What the plugin's kit says about its hi-hat, as last read (see Engine::drumSettingsSeen): the notes that
        play its closed, open and tight sounds with the tip and with the edge, the notes of its two trigger
        pads (-1: none), the pedal's controller, and the sounds the pedal goes through from open to closed with
        the pedal number at which Superior Drummer itself begins each one after the first (both empty if the
        kit doesn't say).
    */
    struct HatNotes
    {
        Array<int> tip, edge;
        int tipTrigger = -1, edgeTrigger = -1, controller = 4;
        StringArray sounds;
        Array<int> starts;
        bool operator== (const HatNotes& o) const   { return tip == o.tip && edge == o.edge && tipTrigger == o.tipTrigger && edgeTrigger == o.edgeTrigger && controller == o.controller && sounds == o.sounds && starts == o.starts; }
    };
    HatNotes hatNotes;
};

//==============================================================================
class Engine final : public ChangeBroadcaster,
                     private ChangeListener,
                     private Timer
{
public:
    Engine();
    ~Engine() override;

    AudioDeviceManager deviceManager;
    MidiLog midiLog;
    MidiRouter midiRouter;               // each chosen MIDI device to the members who chose it
    void setMidiInput (Member&, const String& device);   // empty: none; Member::everyMidiDevice: all of them
    void updateMidiRoutes();
    StringArray midiInputNames() const;  // the connected MIDI devices
    void testLoseDevice()   { deviceManager.closeAudioDevice(); lookingForDevice = true; }   // (a test copy only)
    bool midiInputAway (const Member&) const;   // what was chosen is not connected now (so nothing plays it until it is back)
    String interfaceName() const;        // the audio interface in use; the one waited for while it is away; or empty
    void testMidiFrom (const String& device, int note, int velocity);   // test aid: a note as if from that device
    HatTrace hatTrace;                   // the hi-hat pedal and the hits, timed, for the Hi-hat Pedal window
    DrumHits drumHits;                   // hits and chokes from the kit, for learning which note plays what
    Transport transport;

    /*  The Studio (Studio/Studio.h): the recorder and timeline. `timeline` is its audio-thread half, which
        the audio device calls; it runs the graph. Play and stop here are the timeline's play and stop.
    */
    studio::Timeline timeline { transport };
    studio::Studio& studio()             { return *studioPtr; }
    bool choosingDevice = false;         // the Audio Settings window is open: what is picked there is the band's device
    void doneChoosingDevice()            { watchDevice(); choosingDevice = false; }
    static constexpr int studioSlot = 23;             // the mixer slot that carries the Studio's recorded tracks to the monitor mixes (instruments have 0..22: no saved band moves)
    static constexpr int studioChannelId = -2;        // its "member id" in a monitor mix's send levels

    /*  THE PARTS OF A BACKING SONG (docs/stem-split-plan.md, step E1; docs/architecture.md section 3). Six more
        channels of every player's mix, beside the song's: drums, bass, guitar, keys, vocals, other (the order of
        studio::Project::partNames). Slots firstPartSlot.., fed by StudioMix's part pairs; in a mix's sends their
        "member ids" are partChannelId (part) = -10 - part. Like the song's channel a part is a finished stereo
        sound: a level and a mute in each mix, no pan.

        Left alone, a part is AUTOMATIC in a player's mix: muted while one of that player's instruments in use (not on
        standby) is of the part's kind, at 0 dB otherwise; Vocals and Other are never muted by themselves
        (partMutedByRule). A player's own change (setSendDb, setSendMuted, setSend with a part's id) is kept WITH THE
        SONG, not with the player: the Studio hands the open song's over (setSongParts) and writes each change into
        it (onPartSendChanged), so another song starts automatic again and nothing of this is in the band's file, a
        scene or a saved player. A part the open song has no track of is given to no mix (songHasPart).
        sendOf, sendDb, sendMuted and sendGains answer for a part's id with what is in force, stored or automatic.
        Message thread, all of it; the audio thread sees only the gains (MasterProcessor::setSend).
    */
    static constexpr int parts = studio::StudioMix::parts, firstPartSlot = studioSlot + 1;
    static_assert (firstPartSlot + parts == maxSlots, "the part channels are the mixer's last slots");
    static constexpr int partChannelId (int part)     { return -10 - part; }
    static constexpr bool isPartChannel (int id)      { return id <= -10 && id > -10 - parts; }
    static constexpr int partOfChannel (int id)       { return -10 - id; }
    static constexpr bool isSongChannel (int id)      { return id == studioChannelId || isPartChannel (id); }   // the song's playback or one of its parts: nobody's instrument, no pan

    struct PartSend { float db = 0.0f; bool muted = false; };
    using PartSends = std::map<String, std::array<std::optional<PartSend>, parts>>;   // by the listener's uid; no value: automatic
    void setSongParts (int partsInSong, PartSends stored);   // the Studio: another song stands here (bit n: it has a track of part n)
    void setSongParts (int partsInSong);                     // the Studio: the open song's tracks changed
    bool songHasPart (int part) const                 { return isPositiveAndBelow (part, parts) && (songParts & (1 << part)) != 0; }
    bool partIsAutomatic (const Member& owner, int part) const;
    bool partMutedByRule (const Member& owner, int part) const;
    void resetPartSend (Member& owner, int part);     // back to automatic ("Reset")
    float partLevels[parts] {};                       // the part channels' meters (updateMeters): a part's tracks before any player's level or mute
    /** A player's own change of a part in their mix, to be kept with the open song: the listener's uid, the part, and
        what it is now (nullptr: automatic again). Set by the Studio. */
    std::function<void (const String& listenerUid, int part, const PartSend*)> onPartSendChanged;

    /** The separation job, as the phones' Song screen says it (docs/protocol.md 5, `band.job`; step C1). Read on the
        message thread by Remote each time it prepares the state. `state`: "running", "paused" (someone played or the
        song played), "held" (a take is counting in or recording), "queued" (starts when the take ends), "waiting"
        (behind another job: `message` names it), "memory" (short of memory), "stopped" (after a quit or crash, not
        carried on), "failed" (`message`: the Mac's sentence). `name`: the imported song's. `message`: a cause in the
        Mac's words where it has one ("Paused: Lee's mic is picking up sound."), else empty. Set by the Studio's job
        runner (step J1); unset, or `active` false: no job. */
    struct MediaJobState { bool active = false; int percent = 0; String state, name, message; };
    std::function<MediaJobState()> mediaJobState;
    AudioProcessorGraph& audioGraph()    { return graph; }
    MasterProcessor& masterStage()       { return *static_cast<MasterProcessor*> (master->getProcessor()); }
    /** The node that plays the Studio's tracks, and the interface's inputs as its channels (docs/track-inputs-plan.md
        2.1): input n of the interface on channel n (the first StudioMix::mostDeviceInputs), the second device's
        after them. Wired once for each device by wireStudioInputs; choosing a track's input changes no wiring.
        studioChannelOf: the channel an input number (as Member::inputChannel: the second device's from
        secondInputBase) arrives on now, or -1 if this device does not have it. Message thread. */
    studio::StudioMix& studioMixer();
    int studioChannelOf (int input) const;
    bool mainMixIsWired() const;         // the Main mix has its way to the interface's outputs (with nobody in the band too). For the tests' state
    /** Called just before a member's plugin or the member itself is taken out of the graph, a scene is
        recalled or the audio device changes (member id 0 = anything might), so a recording can be finished first.
    */
    std::function<void (int memberId)> onBandChanging;

    void setPlaying (bool);
    void setBpm (float);
    void setBeatsPerBar (int);
    void setClick (bool on);
    void tapTempo();                     // call on each tap; sets the tempo from the last few taps
    OwnedArray<Member> members;

    Member* find (int id) const;
    /** A new player, who plays that (a guitar is electric unless told otherwise). The one door every new player comes
        through (the Stage's Add player, the phone's addMember). Never refused: the rooms and their limits went on
        2026-12-17 (docs/stage-tabs-plan.md c2); only the eight player mixes are a limit, and a ninth player plays
        with no mix of their own. An instrument for a player who is already here is `attach`. */
    Member* addPlayer (InstrumentType, bool acoustic = false);
    void removeMember (int id);          // also removes any microphone that belongs to them

    /*  Saved members. A member can be saved (their instruments, plugins and settings as they are at that
        moment) so they can be brought back later, in this band or after others have come and gone. Saving is
        always asked for: removing a member does not save them.
    */
    struct SavedMember { String uid, name, summary; };
    Array<SavedMember> savedMembers() const;         // those not in the room at the moment
    void saveMember (int id);                        // saves the member as they are now (replacing an earlier save)
    bool isSaved (const Member&) const;
    Member* addSavedMember (const String& uid);      // brings one back; nullptr if there is no such member
    void forgetSavedMember (const String& uid);

    int playerCount() const;                                // players (ownerId == 0): never their instruments, microphones or audio sources

    // A member can carry more than their main instrument: a microphone, and extra instruments to switch between.
    // Only one of a member's instruments sounds at a time; their microphone is always live.
    Member& attach (Member& owner, InstrumentType, bool acoustic = false, bool source = false);   // source: an audio source (type vocals)

    /*  What an instrument is called, for its player: the name they gave it, or else "Electric", "Acoustic",
        "Bass"... with a number from the second of a kind that one person has ("Electric 2").
    */
    String instrumentName (const Member&) const;
    void setInstrumentName (Member&, const String&);   // empty goes back to the usual name

    /** Gives those notes a velocity curve (see Member::velocityCurves); a straight line from corner to corner (two
        points) takes theirs away. False, changing nothing, if a note isn't 0..127 or the points aren't a curve:
        2 to 8 of them, left to right from x = 0 to x = 1, all within 0..1.
    */
    bool setVelocityCurve (Member&, const Array<int>& notes, const Array<Point<double>>& points);

    /** The drummer's hi-hat pedal settings (see Member::hatPedal). positions: none leaves them as they are; an
        empty list goes back to Superior Drummer's own; otherwise one for each sound of this kit's hi-hat after
        the first, 0..128 and never going down. False, changing nothing, if they aren't that.
    */
    void setHatFollow (Member&, bool follow);

    /** Superior Drummer's own velocity curves and hi-hat positions, and Live Room's copy of them (kept with the member,
        by note, so that it outlasts a change of kit), made the same. A drum that is still the one last seen there:
        whatever was changed inside the plugin is taken into the copy. A new drum in that place, a new kit, or
        settings Live Room has just loaded (a scene, a saved band: `loaded`): the copy is written into the plugin.
        Returns the plugin's settings text as it then is (empty: not Superior Drummer, or it can't be read).
    */
    String syncDrumSettings (Member&, bool loaded = false);

    /** One curve for every pad of the drum in that place of the kit (-1: every drum), written into Superior Drummer
        and kept in the copy. Returns what went wrong (nothing changed then), or nothing. */
    String setDrumCurve (Member&, int box, const Array<Point<double>>& points);

    /** Where each of the hi-hat's sounds after the first begins (pedal numbers, 0..127), written into Superior Drummer
        and kept in the copy; none: back to where the kit begins them before anything is set. Returns what went wrong, or nothing. */
    String setHatStarts (Member&, const Array<int>* positions);

    /** The player's own kit (see Member::kitPads). Each returns what went wrong (nothing changed then), or nothing.
        add: a pad that sends those notes, standing at that place of the kit as it is now (a pad already there is
        replaced). move: to another place. remove: the pad is forgotten; its notes stay where they are. */
    String addKitPad (Member&, const String& name, int box, const Array<int>& notes);
    String moveKitPad (Member&, int index, int box);
    String removeKitPad (Member&, int index);
    void kitPadNotesSet (Member&, int box, const String& pad);            // a pad's notes were set by hand: the copy follows
    void drumChosen (Member&, const String& textBefore, int box, const String& drum);
    String placeOf (const String& text, int box) const;                   // a place's lasting name (see Member::kitPads), from its number in this kit
    int boxOf (const String& text, const String& place) const;            // and back (-1: this kit has no such place)
    std::vector<int> kitPadBoxes (const Member&, const String& text) const; // where each of the member's pads stands in this kit: its own place, or one doing the same job (-1: none)
    String withKitPads (const Member&, const String& text) const;         // the settings with every pad's notes at its own place

    /** Superior Drummer's settings text for this member, whenever anyone has it in hand: which notes its hi-hat
        has in the kit as it is now. Empty text is ignored. */
    void drumSettingsSeen (Member&, const String& text);
    Array<Member*> attachmentsOf (int ownerId) const;
    Member* micOf (int ownerId) const;
    Array<Member*> instrumentsOf (const Member& owner) const;   // everything of theirs except microphones
    Member* activeInstrument (const Member& owner) const;
    void setActive (Member& owner, int instrumentId);   // -1 switches all of their instruments off
    /*  The one rule for which instrument of a player is live (the owner's word of 2026-12-11: the one chosen in Gear is the
        live one, in the live room, on the phones and in Gear). Choosing an instrument makes it live and puts the player's
        others on standby; a microphone is not an instrument here (it stays live beside the instrument: nothing changes).
        Mix levels are not touched (standby only mutes). Refused while the band is recorded or counted in: returns the
        words to show, and nothing changes. Empty: done, or nothing to do. Message thread only. */
    String chooseLive (Member& instrument);
    static const char* const notWhileRecording;   // "Not while recording: press Stop first."

    /*  The plugins offered for an instrument: first those made for it (a bass gets Darkglass, a guitar Nolly
        and Tone King, a voice Mantra), then, only if the advanced option is on, the other amp and effect
        plugins too. `madeFor` is given how many of the list are the first kind. Superior Drummer is a
        MIDI instrument: it is offered to the MIDI instruments (drums and keys) and never to the others.
    */
    Array<PluginDescription> pluginChoices (InstrumentType, int* madeFor = nullptr) const;
    bool anyPlugin = false;              // the advanced option: any amp or effect plugin on any guitar, bass or voice
    void setAnyPlugin (bool);
    /*  For the Studio's effects on recorded tracks: every plugin that is not a MIDI instrument, by name; one
        of them by the name the plugin list knows it by; and one loaded, ready for the device as it is now.
    */
    Array<PluginDescription> effectChoices() const;
    Array<PluginDescription> testEffectChoices() const;   // a test copy's own effects (Source/TestEffect.h); none in the installed app
    std::unique_ptr<PluginDescription> effectNamed (const String& identifier) const;
    void loadEffect (const PluginDescription&, std::function<void (std::unique_ptr<AudioPluginInstance>, const String& error)>);
    //==============================================================================
    /*  The effects after an instrument's plugin (Member::effects; docs/architecture.md section 6, "An instrument's
        effects"). All message thread only. An effect is named by its number (Member::Effect::id).

        effectChoicesFor: what an effect slot offers: the VST3 plugins that are not MIDI instruments and are not one
        of the plugins made for an instrument (the amps, Mantra: pluginsFor), by name. Never the built-in amp. (In a
        test copy, the test effects of Source/TestEffect.h too.)

        addEffect: at the end of the chain, or before the effect now at `at`. Returns its number, or 0 and nothing
        done: while the band is recorded or counted in, or a mix is exported (effectChangesAllowed); with mostEffects
        there already; for an instrument whose input pair is heard straight (effectsHeard). The plugin loads as an
        instrument's does (Effect::loading, then running, or `error` with `failure`); it is in the list at once and
        heard when it has loaded. It is chosen by hand, so it starts 60 ms later, once its "is loading" can be drawn
        (a VST3 is made on the message thread and holds it; as assignPlugin); one put back from a band or scene at once.
        removeEffect, moveEffect (`to`: its new place in the list, 0 first): false and nothing done under the same
        rule, or for a number the instrument has not got.
        loadEffectAgain: one that is missing or failed, tried again with the settings kept for it. Same rule.
        setEffectOn: allowed during a take too. Off: the sound passes it by and it stays loaded with its settings.
        False and nothing done only for an effect whose plugin has no bypass of its own and reports a delay, while
        the band is recorded or counted in (the wet take would move in time: chainLatency).

        What is heard at each: a removal, a move and an arrival fade that one instrument out, change the wiring and
        fade it in again (one dip, in that instrument's sound, a 10 ms fade each way: holdChain; measured, 16 ms under
        half level). While any chain in the band reports a delay, the rewire itself also drops that delay's worth of
        sound from every delayed path, for everybody, as any rewire does. On/off is the plugin's own bypass where it has one; where it has none, the same dip round the graph's
        switch.
    */
    Array<PluginDescription> effectChoicesFor (const Member&) const;
    int addEffect (Member&, const PluginDescription&, int at = -1);
    bool removeEffect (Member&, int effectId);
    bool moveEffect (Member&, int effectId, int to);
    bool setEffectOn (Member&, int effectId, bool on);
    bool loadEffectAgain (Member&, int effectId);
    bool effectChangesAllowed() const;            // pluginChangesAllowed, and no export running
    bool effectsHeard (const Member&) const;      // false for an input pair heard straight: its effects are not in the sound
    /** Called just before an effect's plugin leaves the graph (removed, its instrument removed, a scene that brings
        another chain, the engine closing): whoever shows its editor lets it go first. An editor still there after
        the call is deleted by the engine, before its plugin. */
    std::function<void (int memberId, int effectId)> onEffectGoing;
    /** An effect's plugin for whoever shows its editor: it keeps the plugin alive for as long as it is held (the
        graph may have let go of it meanwhile). Null while the effect is not running. */
    std::shared_ptr<AudioProcessor> effectPlugin (const Member&, int effectId) const;

    /** How late, in samples, the instrument's sound is where a take records it wet (the input of its volume stage)
        against its input: its plugin's own delay and that of every effect the sound really passes through. An
        effect that is off counts where the plugin bypasses itself (it keeps its delay, as VST3 asks), and not where
        the graph passes the sound round it (JUCE's default for a plugin with no bypass: straight through, undelayed).
        The Studio's wet Take::shift and a member stem's skip use it (Studio.cpp). */
    int chainLatency (const Member&) const;
    /** The last plugin the instrument's sound passes through: its last running effect, else its own plugin, else
        null. (How many sides it reaches the mixes with is read from this: Remote.cpp, givesTwoSides.) */
    AudioProcessor* lastInChain (const Member&) const;
    /** Stereo in and out on its first buses, where the plugin will have it. Before it is prepared. (The Studio's
        track effects and the instruments' effects.) */
    static void makeStereo (AudioPluginInstance&);

    /*  Gives an instrument a plugin. An amp or effect plugin chosen by a person for an instrument that has no
        input yet starts on the first input. `restoring` is for a saved band, scene or player being put back:
        the input stays exactly as it was saved, "No input" included.
    */
    void assignPlugin (Member&, const PluginDescription&, MemoryBlock state = {}, bool restoring = false);
    /** A person's choice of plugin for an instrument (the Stage's sidebar, the older menu, a phone's `plugin`); null:
        No plugin. The outgoing plugin's settings are kept with the instrument (Member::kept) and the chosen plugin
        gets the set kept for it, if there is one. Returns whether anything was done: not while the band is recorded
        or counted in (pluginChangesAllowed), and not for the plugin already there, running or loading. The plugin
        already there but missing or failed is tried again with its settings, as loadPluginAgain. Every other way a
        plugin arrives (a session, a scene, a saved player) is assignPlugin and keeps nothing. Reads the outgoing
        plugin's settings on the message thread, as a save does. Message thread only. */
    bool choosePlugin (Member&, const PluginDescription* wanted);
    /** Whether choosing that plugin for this instrument would give settings back (the sidebar's "settings kept"). */
    static bool pluginSettingsKept (const Member&, const PluginDescription&);
    /** Keeps the running plugin's settings as they are now (Member::edited), in place of a set kept earlier. Called
        just before a preset is loaded over settings that would otherwise be lost without a word: they match no
        preset, or the preset they came from (`presetName`) has been changed since. Whether that is so is the
        caller's to find out (PlayerScreen::loadPreset, the phones' `preset`): the engine does not read preset
        files. Superior Drummer: what was changed inside its own view is taken into the member's copy first
        (syncDrumSettings), since loading a kit writes that copy into the plugin. Reads the settings on the message
        thread, as a save does, and may be called with the plugin's editor showing and while a take is recorded
        (it changes nothing in the plugin). False, and nothing kept: no running plugin, it gave no settings, or
        the settings are still the ones the plugin arrived with by itself (Member::arrivedState: nobody
        has changed anything, so there is nothing of anybody's to put back).
        If the load then fails, the caller puts the set that was in Member::edited before this call in its place
        again (it copies it first), so that an older set is not lost to a load that did nothing. Message thread
        only. */
    bool keepEdited (Member&, const String& presetName);
    /** Hands the settings kept by keepEdited back to the plugin and forgets them: setStateInformation, then, for
        Superior Drummer, the member's curves and hi-hat as they are now (syncDrumSettings, as applying a scene
        does), then touch(). `editedNow`: null if the settings there now are a preset as its file has it; else the
        name of the preset they were edited from (empty: they match none), and they are kept in turn, so that
        putting one edited sound back never drops another. False, and nothing done: with no running plugin, with
        nothing kept, if what was kept is another plugin's, or where a preset may not be loaded now
        (presetLoadAllowed: a Superior Drummer kit while the band is recorded or counted in; an amp's or effect's
        set is put back during a take, as its presets are loaded). Sound with the plugin's editor showing, as a
        scene is. Message thread only. */
    bool putEditedBack (Member&, const String* editedNow = nullptr);
    /*  A plugin that is missing or failed to load, tried again: the same description and the settings kept for it
        since the band was read (which a second failure keeps too, and a save writes out again), as the band has
        them: inputs and "No input" stay as they are. False, and nothing done, unless the member has a plugin
        that is neither running nor loading. */
    bool loadPluginAgain (Member&);
    /*  False while a take is being recorded or counted in. Choosing a plugin, "No plugin" and Load it again then
        do nothing (assignPlugin unless restoring, and loadPluginAgain, refuse by themselves; whoever offers
        "No plugin" asks here first and says "Not while recording: press Stop first."). The reason: a take fixes
        each track's shift when it starts, from the graph's delay and the plugin's own; a plugin that arrives or
        goes mid-take changes both, and the rest of the take is out of time with its beginning for everybody
        (architect's review of 4888a2c). Message thread only. */
    bool pluginChangesAllowed() const;
    /*  Whether a preset may be loaded into this instrument's plugin now, or its edited settings put back: the one
        rule for the Mac's preset menu, the phones' `preset` and putEditedBack (coordinator, 2026-12-11). Always for
        an amp or effect, during a take too: a guitarist changes preset between verse and chorus, the plugin stays
        in the graph and only its settings change. Not for Superior Drummer while the band is recorded or counted
        in: a kit load makes it read samples from disk while the take runs. A phone's `kitDrum` asks here too (one
        drum's samples); `kitLevel` does not (a level, nothing loads). Message thread only. */
    bool presetLoadAllowed (const Member&) const;
    /** Has the instrument's plugin show that page of its own window (the Stage: a click on a player's pedals or amp).
        Neural DSP plugins only (presets::pageNumber knows their pages): the page is a field in the plugin's state,
        changed there and handed back as a preset load hands settings back. True: the plugin is on that page (it
        already was, or has been handed it). False, and nothing touched: no running plugin, a plugin whose pages
        Live Room doesn't know, a state that can't be read, a plugin marked as one whose sound a page
        turn interrupts (presets::pageTurnInterruptsSound: none today; Darkglass Ultimate drops out for 62 to 83 ms
        at a turn, accepted by the owner on 2026-12-11), or while the band is recorded or counted in and the
        page would have to change (the state is not touched during a take). In every such case the caller opens
        the plugin on whatever page it shows. A plugin whose window, once made, does not follow the page all the way (Nolly:
        presets::openWindowFollowsPage) has its editor let go first, unless it is in its own window, and the place
        that shows it makes it again on the page (about a tenth of a second). Not a change of settings: no touch(),
        nothing kept, and Engine::keepEdited's comparison with the state a plugin arrived with leaves the page out.
        Message thread only. */
    bool showPluginPage (Member&, PluginPage);
    bool pretendTake = false;            // a test copy only (Remote's `pretendTake`): pluginChangesAllowed answers as during a take, with no take and no audio device needed
    double lastSaveMs = 0.0;             // how long the last save() took on the message thread (a test copy's /state says it)
    String lastEffect;                   // a test copy only (Remote's effectAdd, effectRemove...): what the last of them answered
    double lastEffectMs = 0.0;           // ...and how long the engine's call held the message thread
    void clearPlugin (Member&);
    /*  The members' plugin editors: in a window of their own, or handed to the Stage. Everything that makes,
        pictures, presses or closes one goes through here (PluginEditors.h). */
    PluginEditors editors { *this };

    /** Plugins on their way out, the instruments', their effects' and the Studio's: each is kept a moment and destroyed
        from the run loop (LeavingPlugins.h). Shared, so that the Studio's effects can find it from wherever their
        last holder lets go, and find nothing once the engine is gone. */
    const std::shared_ptr<LeavingPlugins> leaving = std::make_shared<LeavingPlugins>();
    void openEditor (Member&);           // the plugin's own window (editors.openOwnWindow)
    bool capturePicture (Member&);       // grabs the open plugin editor as the member's picture
    void clickEditor (Member&, float xFraction, float yFraction);   // developer aid: clicks in the open plugin window
    void clearPicture (Member&);

    void setInput (Member&, int channel);
    void setInputPair (Member&, int left, int right);
    void forgetInputMeter (Member&);   // the input meter and its Clip light start afresh (another socket was chosen)
    void setModuleSound (Member&, bool on);   // drums: the module's own sound in place of the plugin's   // an audio source in stereo: two inputs, heard left and right

    /*  A second audio device listened to beside the band's interface (an e-drum module sending its own sound
        over USB). Its channels are inputs numbered from secondInputBase.
    */
    static constexpr int secondInputBase = 1000;
    SecondInput secondInput;
    String secondInputWanted, secondInputError;
    void setSecondInput (const String& deviceName);   // empty: none
    StringArray secondInputChoices();                 // the devices that could be it
    StringArray secondInputChannelNames() const;
    String inputName (int channel) const;             // "Input 3", "EFNOTE Drums 1"; for either device
    String testSecondInput();                         // (a test copy only) the queue between two clocks, tried with made-up signals
    void setGainDb (Member&, float db);
    void setMuted (Member&, bool);

    /*  Where an instrument sits in the Main mix: -1 left .. 0 centre .. +1 right, on the Studio's pan law (PanLaw.h).
        Kept and saved whatever the Main mix plays from; while that is a single output it is not applied (centre
        is used: see mainIsMono), and it comes back when a stereo pair is chosen. Takes play back with it.
        Like setGainDb it sends no change message.
    */
    float pan (const Member& m) const    { return m.pan; }
    void setPan (Member&, float pan);
    bool mainIsMono() const              { return mainOutput >= 0 && ! isStereoOutput (mainOutput); }

    /** The Main mix gain of each side of an instrument's live channel as it is now, as its volume stage is handed
        it: its volume times its pan (the centre when the Main mix plays from a single output, and while the
        channel is doubled). At the centre both are exactly the volume's own gain.
        (A recorded track does not follow these: a wet track is given the player's volume and stored pan as its
        own when it is recorded, Studio.cpp, and plays at its own from then on.) */
    void liveMainGains (const Member&, float& left, float& right) const;
    static void mainSides (float gainDb, float pan, bool monoOutput, float& left, float& right, bool doubled = false) noexcept;

    /*  A doubled channel (docs/nam-plan.md 5e, section 5): the instrument's plugin is the built-in amp and its
        Doubler is on, so its left side is the played take and its right side a second take, a little later. Read
        from the amp's parameter `doubler` each time it is asked. Three rules follow, all worked out on the message
        thread (mainSides, sendSides, pushMainGain):
          - a player's mix on one output is given the played take alone: twice the level on the left and nothing
            on the right, which that mix's fold (both sides added and halved) makes the played take at the level;
          - the Main mix on one output likewise: GainProcessor::setMainPlayedSide, because its fold comes after
            its limiter and taps;
          - its pan is not used in any mix (a pan is a balance: to the right it would be the late take alone). The
            stored pans are kept and come back when the Doubler is off.
        The gains follow the switch in the same turn when whoever set it calls touch() (the amp's page, a phone's
        `param`, a scene), and at the next meter tick at the latest (updateMeters).
    */
    bool isDoubled (const Member&) const;

    /** Whether a player hears two sides: their own mix plays from a pair of outputs; with no mix of their own, the
        Main mix does. For an instrument, its player's answer. What the amp's page and the phones say a Doubler
        that cannot be heard by (Design/07 A3b; /state mix.hearsTwoSides). */
    bool hearsTwoSides (const Member& player) const;

    /** What a player hears (docs/nam-plan.md 5e step D9): the one rule behind hearsTwoSides, the amp's page
        (MainComponent's PageHost::hearing) and the phones (/state mix.hears). Their own mix if they have one (a mix
        and an output chosen), else the Main mix: two sides from a pair, one output, or none. For an instrument, its
        player's answer; `ownMix` says which mix it was. Message thread. */
    enum class Hears { two, one, none };
    Hears hears (const Member& player, bool* ownMix = nullptr) const;

    /*  (a test copy's only: a channel taken as doubled, or as not, whatever its plugin says. Set by StudioTest's
        `do engine doubled`; empty in the installed app.) */
    std::map<int, bool> doubledForTest;

    // Recording: the full mix, plus (optionally) a separate file for every member who has a plugin.
    void startRecording();
    void stopRecording();
    bool isRecording() const             { return recording; }
    double recordingSeconds() const;
    File recordingsFolder() const;
    bool recordStems = true;
    int studioColourBy = 0, studioColourScheme = 0;   // how the Studio colours its tracks (studio::ColourBy, and which of studio::colourSchemes)
    String notice;                       // a short message for the status line (e.g. where a recording was saved)
    double noticeUntil = 0.0;
    String refusal;                      // the notice a refused scene put there last

    void setMasterDb (float db);
    float masterDb = 0.0f;
    float masterLevel = 0.0f;            // smoothed output level for the UI (linear, after the limiter)
    float limiterDb = 0.0f;              // how hard the limiter is working right now, in dB of reduction
    void touch();


    // Personal monitor mixes: each band member's own balance of everything, on their own output pair.
    float sendDb (const Member& owner, int channelId) const;
    void setSendDb (Member& owner, int channelId, float db);

    /*  In a player's own mix, each channel also has a place (pan, -1..1, the same law as the Main mix) and a mute
        of its own ("mute in this mix"): both change that mix and nobody else's ears. The song's playback
        (studioChannelId) and its parts (isSongChannel) are finished stereo sounds: they have no pan, and setSendPan refuses them. A mix that plays
        from a single output (mixIsMono) keeps its pans but uses the centre. A pan between two people is
        remembered like their level (levels.xml); a mute is not. None of these sends a change message.
    */
    float sendPan (const Member& owner, int channelId) const;
    void setSendPan (Member& owner, int channelId, float pan);
    bool sendMuted (const Member& owner, int channelId) const;
    void setSendMuted (Member& owner, int channelId, bool muted);
    bool mixIsMono (const Member& owner) const   { return owner.mixOutput >= 0 && ! isStereoOutput (owner.mixOutput); }

    /*  All three at once (Copy mix from, and its undo): level, pan and mute of one channel in one mix. */
    Member::Send sendOf (const Member& owner, int channelId) const;
    void setSend (Member& owner, int channelId, Member::Send);

    /** The gain of each side that a mix is given for one send: level times pan (centre on a single output),
        nothing when muted in that mix. At the centre both are exactly the level's own gain. A doubled channel
        (isDoubled): the centre whatever its pan, and on a single output twice the level on the left and nothing on
        the right, so that the fold gives the played take alone. */
    static void sendSides (const Member::Send&, bool monoOutput, float& left, float& right, bool doubled = false) noexcept;
    /** The same as a mix is given it now, for one channel of one player's mix. */
    void sendGains (const Member& owner, int channelId, float& left, float& right) const;
    void setMixOutput (Member& owner, int outputCode);

    /*  Where a mix plays from is stored as an output code: -1 is off; 0, 1, 2... is a single output
        (the mix is folded to mono); stereoOutput + n is the pair of outputs 2n+1 and 2n+2.
    */
    static constexpr int stereoOutput = 1000;
    static bool isStereoOutput (int code)        { return code >= stereoOutput; }
    static int firstChannelOf (int code)         { return isStereoOutput (code) ? (code - stereoOutput) * 2 : code; }
    static String outputName (int code);
    Array<int> outputChoices() const;            // every single output, then every stereo pair, the device offers
    int mainOutput = stereoOutput;               // where the main mix plays from (outputs 1-2 unless changed)
    void setMainOutput (int outputCode);
    StringArray sharersOf (int mixOwnerId) const;   // which other mixes play from an output this one uses (0 = the main mix)
    void setMixLevelDb (Member& owner, float db);
    void setMixClick (Member& owner, bool on);


    StringArray inputChannelNames() const;
    String deviceSummary() const;

    void startScan();
    bool isScanning() const              { return scanner != nullptr || ! unitsToScan.isEmpty(); }
    String scanStatus;

    void updateMeters();

    /*  IS THE BAND PLAYING? For work that must never disturb the band's sound and can wait: separating a song is
        paused while this says yes (docs/stem-split-plan.md appendix A 4.2, the governor; Design/05-studio.md U4).

        `heard`: an instrument in use or a microphone has been PLAYED within the last bandHeardHoldSeconds. Played is
        more than "has a signal": a hum, an amp's hiss, a quiet room and a fan are not playing (the rule, its
        thresholds and what it does not catch: heard::PlayJudge in Heard.h). An instrument played over MIDI (drums,
        keys, any instrument plugin) is played by any note-on that arrives for it. In use: not on standby and not
        muted for everyone (nothing of either is heard by anybody; their inputs are listened to all the same, so that
        they count from the moment they are switched to or unmuted).
        `who`, `what`: the player and the instrument whose playing holds it, as a sentence wants them: "Lee" and
        "mic" for "Paused: Lee's mic is picking up sound." (`what`: mic, audio source, guitar, acoustic guitar, bass,
        keyboard, kit, or the name its player gave the instrument). The one who played last; it changes only when
        that one has not played for two seconds. Empty while `heard` is false.
        `heldFor`: for how many seconds `heard` has been true without a break (0 while it is false).

        Only the inputs: the song playing, a take being recorded or counted in and an export are the asker's to know.
        A Studio track's own input (a track of no one) is not listened to here.
        Message thread only. Each call takes what the audio thread has measured since the last (the meters' one
        reading thread, as updateMeters, which calls the same listening thirty times a second so that each input's
        noise floor is known before anybody asks). Nothing is waited for; the audio thread is not touched.
    */
    struct BandHeard
    {
        bool heard = false;
        String who;
        String what;
        double heldFor = 0.0;   // seconds
    };

    BandHeard bandHeard();
    static constexpr double bandHeardHoldSeconds = 20.0;
    var describeBandHeard();             // developer aid (a test copy's /state): bandHeard and what each input's judge has

    void playTestNote (int midiNote);    // developer aid: sends one note to every instrument plugin
    String describeLevels() const;       // developer aid: each member's output level and the master's
    void saveIfDirty()                   { if (dirty) save(); }
    File dataFolder() const              { return dataDir; }   // where this copy keeps its settings
    amp::Library& ampSounds()            { return *amps; }     // the built-in amp's sound files (Amp.h)
    void save();

    /** A scene is a named snapshot of the whole band: who is in it, what each of them is playing,
        their plugins and settings, and the master volume. The list of scenes, in order, is the setlist.
    */
    struct Scene
    {
        String name;
        std::unique_ptr<XmlElement> band;
    };

    OwnedArray<Scene> scenes;
    int currentScene = -1;               // the scene last recalled or saved, or -1

    int addScene();                      // snapshots the band as a new scene at the end of the setlist
    void updateScene (int index);        // overwrites a scene with the band as it is now
    /*  Why this scene cannot be recalled now, or nothing (never half a scene). While the band is recorded or counted in a scene is
        recalled as at any other time unless the take could not survive it: it would load, change or remove a
        player's plugin (another than the one running, none where there is one, one where there is none, or the same
        one where it is missing or failed and would be loaded), add or remove a player or an instrument (or bring one
        of another kind under the same id), or change which instrument a player has live. Reads the scene against
        the band and changes nothing; the first reason in the band's order, with the player's name. Empty whenever
        pluginChangesAllowed(). (docs/architecture.md section 5; architect's review of c99375f.) */
    String sceneRefusedNow (int index) const;
    /*  Both ask sceneRefusedNow first. Refused: nothing changes, currentScene stays, the reason goes into `notice`
        (never half a scene). They say whether a scene was recalled. */
    bool recallScene (int index);
    void forgetRefusal();                // the notice of a refused scene goes: another scene action, or Stop (it also goes by itself after eight seconds)
    bool stepScene (int delta);          // next (+1) or previous (-1) scene in the setlist
    void renameScene (int index, const String& name);
    void deleteScene (int index);
    void moveScene (int index, int delta);

private:
    Member& addMember (InstrumentType, bool acoustic = false);   // the maker of any Member: addPlayer and attach
    String sceneRefusedByTake (const Scene&) const;         // its reasons that hold only while the band is recorded or counted in (asked only then)
    void load();
    // (a scene is the band without its velocity curves: those are the members' own, whatever scene is recalled)
    std::unique_ptr<XmlElement> createBandXml (const String& tag, bool withVelocityCurves = true) const;
    void writeMember (const Member&, XmlElement&, bool withVelocityCurves = true) const;
    void readMember (Member&, const XmlElement& saved, const XmlElement& band, bool withVelocityCurves = true);
    File libraryFile() const             { return dataDir.getChildFile ("members.xml"); }
    XmlElement& library() const;         // the saved members, read from disk the first time it is wanted
    void saveLibrary() const;
    mutable std::unique_ptr<XmlElement> savedLibrary;

    /*  Who has had whom at what level. A monitor mix is kept per member by number, which is lost when someone
        leaves the room; this keeps every level ever set, by who they are (see Member::uid), so that when two
        people are in the room together again each hears the other as they last had them. People who have
        never met start at the usual level.
    */
    struct Met { float db = 0.0f, pan = 0.0f; };
    std::map<String, Met> metLevels;     // "listener's uid|instrument's uid" -> the level (dB) and the place (pan) last used
    bool metLevelsChanged = false, madeUids = false;
    static String metKey (const Member& listener, const Member& source)   { return listener.uid + "|" + source.uid; }
    void rememberLevels();                           // notes every level set in the room as it stands
    void recallLevels (const Array<Member*>& arrivals);   // gives arrivals, and those hearing them, the levels last used
    File metLevelsFile() const           { return dataDir.getChildFile ("levels.xml"); }
    void applyBandXml (const XmlElement&, bool withVelocityCurves = true);
    bool tabsBackupDue = false;          // the saved band has the rooms' attributes (stageRoom, station, amp looks): session.xml is kept once as session.xml.before-stage-tabs before it is first written
    File unreadableSession;              // a session.xml that could not be read at launch: kept aside under this name before anything writes over it
    bool unreadableKept = true;          // ...false while it could not be kept: then session.xml is not written at all
    int pickPicture (InstrumentType, bool acoustic) const;   // one the band isn't already using, if there is one
    void rewire (Member&);
    void rewireAll();

    // An instrument's effects (see addEffect)
    int nextEffectId = 1;
    int claimEffectId (int wanted);                  // `wanted` if no effect in the band has it, else a new one
    int placeEffect (Member&, const PluginDescription&, MemoryBlock state, bool on, int at, int wantedId, bool byHand = false);
    void startEffectLoad (Member&, int effectId, bool byHand = false);   // byHand: made 60 ms later, once "is loading" is on screen (as assignPlugin)
    void effectLoaded (int memberId, int effectId, int serial, std::unique_ptr<AudioPluginInstance>, const String& error);
    void wireEffect (Member&, Member::Effect&, std::unique_ptr<AudioPluginInstance>);
    void wireArrivedEffects();                       // those that loaded during a take, once it is over (updateMeters asks)

    // bandHeard
    void listenForBand (double nowMs);               // takes the inputs' play meters and note counts, and works out who holds it
    static bool playedOverMidi (const Member&);
    static double lastPlayedAt (const Member&);      // the later of its input's and its notes' (listenForBand's clock; -1: never)
    String heardAs (const Member&) const;            // BandHeard::what
    double bandHeardSince = -1.0;                    // when it last became true (-1: it is false)
    int bandHeardHolder = 0;                         // the member's id whose playing holds it (0: nobody)
    bool effectsWaiting = false;
    void effectGoing (Member&, Member::Effect&);     // its editor goes (before any hold); the node stays until takeOut
    AudioProcessorGraph::Node::Ptr takeOut (Member::Effect&);   // out of the graph; the caller keeps the node past its hold
    void dropEffects (Member&);                      // all of them, with no fade: the instrument is going
    bool holdChain (Member&);                        // fades the instrument out before its wiring changes; false: nothing to wait for
    void letChainGo (Member&, bool held);
    void writeEffects (const Member&, XmlElement&) const;
    void readEffects (Member&, const XmlElement&);
    static bool sameChain (const Member&, const XmlElement&);
    void updateMixer();
    void pushMainGain (Member&);         // hands the member's volume stage its Main mix gain for each side
    void rememberSend (const Member& owner, int channelId);
    int songParts = 0;                   // which parts the open song has (setSongParts)
    PartSends partSends;                 // the open song's: what each player changed of its parts in their own mix
    void setPartSend (Member& owner, int part, PartSend);
    int freeSlot() const;
    void updateStandby();
    void applyMute (Member&);
    void enableMidiInputs();
    void changeListenerCallback (ChangeBroadcaster*) override;
    void timerCallback() override;
    File pictureFile (const Member&) const;
    void rebuildVelocityTable (Member&);
    void rebuildHatPedalTable (Member&);
    String writeDrumSettings (Member&, const String& before, const String& changed);
    void noteDrumSettings (Member&, const String& text);
    bool bringStoredVelocityUpToDate (XmlElement& sessionOrLibrary, const File& itsFile);

    File dataDir;

    /*  Neural Amp Modeler, built in (Amp.h, docs/nam-plan.md): its sound files, `<data folder>/Amps/`. Declared before
        the format manager and the graph, so it is still here when the last amp in the graph goes. The amp is a
        plugin of a format of our own ("Live Room") in `formatManager`; it is not in `knownPlugins` (nothing is
        scanned for it, and that list is written to plugins.xml and offered to the Studio's tracks):
        `pluginChoices` puts it first for guitars and basses. */
    std::unique_ptr<amp::Library> amps;
    AudioPluginFormatManager formatManager;
    VST3PluginFormat* vst3 = nullptr;

    /*  Audio Units are hosted for one thing: effects on the Studio's tracks (the EQ, compressor, reverb and delay
        that come with macOS, and any others installed). The band's own plugins stay VST3. Only effect units are
        looked at, one for each tick of the scan, and not one that is already known as a VST3 by the same name.
    */
   #if JUCE_PLUGINHOST_AU
    AudioUnitPluginFormat* audioUnits = nullptr;
   #else
    AudioPluginFormat* audioUnits = nullptr;   // (off Apple there are no Audio Units: never set, so queueAudioUnits finds none)
   #endif
    StringArray unitsToScan;
    void queueAudioUnits();
    File unitsScannedFile() const        { return dataDir.getChildFile ("audio-units-scanned"); }
    File unitBeingScannedFile() const    { return dataDir.getChildFile ("audio-unit-being-scanned.txt"); }
    KnownPluginList knownPlugins;
    std::unique_ptr<PluginDirectoryScanner> scanner;

    AudioProcessorGraph graph;
    AudioProcessorPlayer player;
    AudioProcessorGraph::Node::Ptr audioIn, audioOut, midiIn, master, studioMix;
    void wireStudioInputs();             // every interface input into studioMix: at the start and whenever the device changes (rewireAll)
    std::unique_ptr<studio::Studio> studioPtr;
    std::unique_ptr<LiveProbe> probe;    // test copies only: measures the audio path (Studio/Probe.h)
    AudioProcessorGraph::Node::Ptr makeFeed (Member&);
    MidiDeviceListConnection midiListConnection;

    TimeSliceThread recordThread { "Live Room recorder" };
    Array<GainProcessor*> recordingTaps;
    bool recording = false;
    double recordingStarted = 0.0;
    File currentRecording;

    int nextId = 1;
    Array<double> tapTimes;
    String mixRouting;                   // which monitor mix is wired to which outputs, to spot changes
    String deviceInUse { "?" };          // the audio device as last seen (its name, rate, buffer, channels), to tell a real change from a notification

    // The audio interface the band chose. If it isn't there (unplugged in the middle of things, or not plugged in
    // yet when Live Room starts) the engine has nothing to run on and every plugin falls silent, so Live Room
    // keeps looking for it and opens it again the moment it is back.
    std::unique_ptr<XmlElement> wantedDevice;   // the chosen device's settings, as the device manager saves them
    bool lookingForDevice = false;
    AudioProcessorGraph::Node::Ptr secondIn;
    int secondListedFor = 0, secondStalled = 0;
    int64 secondFramesAtWatch = -1;
    void watchSecondInput();
    int deviceListedFor = 0;             // checks in a row that the band's device has been listed while it is looked for
    int64 blocksAtLastWatch = -1;        // (to notice a device that is open and makes no sound)
    int stalledChecks = 0;
    struct DeviceWatch;
    std::unique_ptr<DeviceWatch> deviceWatch;
    void watchDevice();
    bool deviceRunning() const;
    bool standInAllowed = false;         // a test copy may play through whatever device is there
    void refuseStandIn();
    bool dirty = false;

    JUCE_DECLARE_WEAK_REFERENCEABLE (Engine)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Engine)
};
