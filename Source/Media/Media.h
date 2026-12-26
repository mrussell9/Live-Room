#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <vector>

/*  liveroom-media: THE HELPER PROGRAM.

    A command-line program of its own that reads a song in for Import audio... and Import Logic project... (a stranger's file decoded, brought to
    the song's rate, measured), so that a damaged file or a hung decoder can end only this program, never the band's
    sound. Nothing here runs on, or is reachable from, Live Room's audio thread: the app only starts this program and
    reads its lines. (It separated songs into parts too, until 2026-12-23: the owner took song splitting out.)

        liveroom-media run <job folder> [--fresh] [--no-stdin]
        liveroom-media probe <sound file>
        liveroom-media version

    In:   <job folder>/job.json (what to do; written by the app, described in Main.cpp)
    Out:  one JSON object a line on stdout: {"stage","done","overall","eta"}, {"event":...}, and one last line,
          {"result":"ok",...} or {"error":"<code>","detail":"..."}. The codes are a fixed list (Fail); the app owns
          every sentence a person reads.
    Told: lines on stdin: pause, resume, cancel. THE END OF STDIN MEANS THE APP HAS GONE: the helper exits at once
          (so no helper outlives a crashed app). --no-stdin is for running it by hand from a shell.

    Files are written whole: to a name ending in .tmp, then renamed.

    The files, by what they hold:
      Main.cpp       the command line, job.json, the import
      LogicImport.cpp    a Logic Pro project's recordings, and where each is heard (Import Logic project...)
      LogicProject.cpp   the project file inside it, read
      Archive.cpp        the .zip or the folder it comes in
      Protocol.cpp   lines out, lines in, pause and cancel, progress, the journal
      Files.cpp      sound files in and out (JUCE's readers, 32-bit float WAV)
      Loudness.cpp   integrated loudness (BS.1770) and true peak
      ../mac/MediaMac.cpp   what only the Mac's own system does (media::platform, below)
*/
namespace media
{
using juce::File;
using juce::String;
using juce::StringArray;
using juce::int64;
using juce::var;

constexpr const char* helperVersion = "3";   // (said by `version`; 2: import only; 3: Logic projects)

//==============================================================================
/** What can go wrong, as a fixed list: unreadable, protected, tooLong, noSpace, outOfMemory, cancelled, internal.
    Thrown anywhere; main() turns it into the last line. `more` holds numbers the app's sentence may want. */
struct Fail
{
    String code, detail;
    juce::NamedValueSet more;
};

[[noreturn]] void fail (const String& code, const String& detail = {}, const juce::NamedValueSet& more = {});

//==============================================================================
// Protocol.cpp

/** A JSON object from name and value pairs. */
var object (std::initializer_list<std::pair<const char*, var>> pairs);
void set (var& object, const String& name, const var& value);

/** One line on stdout, flushed (the app reads a pipe). Any thread. */
void sayLine (const var& object);

/** A level in dB for JSON: null for silence (JSON has no minus infinity). */
var decibels (double linear);
var numberOrNull (double value);

/** What the app tells the helper while it runs. */
class Control
{
public:
    static Control& get();

    /** Starts the thread that reads stdin. Without it (--no-stdin) nothing is ever told. */
    void listen();

    /** Called between pieces of work (a chunk, a block of a file). Waits here while paused (by the app, or by the
        system's memory warning), and throws Fail "cancelled" once cancel was told, "outOfMemory" once the system
        says memory is critical. */
    void checkpoint();

    std::atomic<bool> pauseAsked { false }, cancelAsked { false };
    std::atomic<int> memoryLevel { 1 };   // (1 normal, 2 warning, 4 critical: the system's own numbers)
    double pausedSeconds = 0.0;           // (main thread: time spent waiting, taken out of the time left)
};

/** Stage and overall progress, as lines. The stages' weights are their share of the whole job's time. */
class Progress
{
public:
    void plan (const std::vector<std::pair<String, double>>& stagesAndWeights, int firstToRun);
    void begin (const String& stage);
    void update (double doneOfStage);     // (0 to 1; says a line at most a few times a second)
    void end();                           // ({"event":"stageDone"})
    double secondsRunning() const;

private:
    void line (double done);

    std::vector<std::pair<String, double>> stages;
    double total = 1.0, before = 0.0, weight = 0.0, startedOverall = 0.0;
    String now;
    double startTime = 0.0, lastLine = 0.0;
};

/** The job folder's journal: one line a finished stage, with the facts later stages and the manifest need. */
class Journal
{
public:
    void open (const File& journalFile);
    bool has (const String& stage) const;
    var facts (const String& stage) const;
    void add (const String& stage, const var& facts);
    void forgetFrom (const String& stage, const StringArray& order);   // (that stage and every later one)

private:
    void rewrite();

    File file;
    std::vector<std::pair<String, var>> lines;
};

//==============================================================================
// Files.cpp

/** Puts a finished file in its place: an atomic rename over whatever had the name. */
void renameOver (const File& from, const File& to);
File tempOf (const File& target);

/** Sound read by position. Reading beyond either end gives silence, so a stage can ask for its padding. */
struct Source
{
    virtual ~Source() = default;
    virtual void read (int64 start, float* const* dest, int frames) = 0;   // (may throw Fail "unreadable")

    int channels = 0;
    int64 frames = 0;
    double rate = 0.0;
};

/** Sound written from the start to the end, into `target`.tmp; finish() closes it and gives it its name. A sink
    that is dropped without finish() removes its .tmp. */
struct Sink
{
    virtual ~Sink() = default;
    virtual void write (const float* const* data, int frames) = 0;
    virtual void finish() = 0;
};

/** Any sound file JUCE (and on a Mac, CoreAudio) reads. nullptr when nothing can read it. */
std::unique_ptr<Source> openSoundFile (const File&);
std::unique_ptr<Sink> makeWav (const File& target, int channels, double rate);   // (32-bit float)

/** The job folder's in-between files: plain 32-bit floats, interleaved, no header. */
std::unique_ptr<Source> openFloats (const File&, int channels, double rate);
std::unique_ptr<Sink> makeFloats (const File& target, int channels);

/** True when the file is an MPEG-4 file whose sound is marked as protected (bought with rights management). */
bool looksProtected (const File&);

//==============================================================================
// Loudness.cpp

/** Integrated loudness (ITU-R BS.1770-4: K-weighting, 400 ms blocks, the two gates) and true peak (four times
    oversampled below 96 kHz, twice below 192 kHz), over sound given in pieces. Measures; changes nothing. */
class Meter
{
public:
    Meter (double rate, int channels);
    ~Meter();
    void add (const float* const* data, int frames);

    /** {"lufs", "truePeakDb", "peakDb"}: null where there is nothing to measure (silence, under 400 ms). */
    var result() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

//==============================================================================
/** How long the source is at another rate, in samples. */
int64 framesAtRate (const Source&, double rate);
/** The source's first two channels at `rate` as 32-bit float WAV, whole or not at all: no gain, no trimming. Measured on
    the way if there is a meter; `progress` is told 0 to 1. Asks Control's checkpoint as it goes. */
void writeAtRate (Source&, const File& target, double rate, Meter*, const std::function<void (double)>& progress);

//==============================================================================
/** What only the computer's own system does. One body for each system the helper is built for
    (Mac: Source/mac/MediaMac.cpp). */
namespace platform
{
/** Changes the rate of a stream at the system's best quality, in step: sample 0 out is sample 0 in, with no delay,
    silence assumed before the first sample and after the last. `read` fills up to `frames` and returns how many
    (0: the end); `write` takes what is made. Exactly `framesOut` frames are written (the tail cut or filled with
    silence if the converter gives one more or less). The same rate in and out is a plain copy. */
void convertRate (double from, double to, int channels, int64 framesOut,
                  const std::function<int (float* const*, int)>& read,
                  const std::function<void (const float* const*, int)>& write);

/** SHA-256 of a file as 64 small hex letters; `tick` is called now and then. Empty when it cannot be read. */
String sha256OfFile (const File&, const std::function<void()>& tick = {});

/** A property list (XML or binary) as a var: dictionaries, arrays, text, numbers, true and false. Void when it is none. */
var propertyList (const void* data, size_t size);

int64 footprintBytes();          // (this process, as Activity Monitor counts it: the graphics card's memory too)
int64 peakFootprintBytes();
int64 availableMemoryBytes();    // (what the system says it could still give)
int memoryPressureLevel();       // (1 normal, 2 warning, 4 critical)
void watchMemoryPressure (std::atomic<int>& level);

/** Utility priority and background disk access for the whole process. */
void lowPriority();
}
}
