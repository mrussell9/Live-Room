#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <vector>

/*  liveroom-media: THE HELPER PROGRAM (docs/stem-split-plan.md, section 5 and appendix A 4.1).

    A command-line program of its own. It does everything heavy that importing and separating a song needs (reading a
    stranger's file, changing its rate, measuring it, running the models), so that a damaged file, a model that runs
    out of memory or a hung decoder can end only this program, never the band's sound. Nothing here runs on, or is
    reachable from, Live Room's audio thread: the app only starts this program and reads its lines.

        liveroom-media run <job folder> [--fresh] [--no-stdin]

    In:   <job folder>/job.json (what to do; written by the app, described in Main.cpp)
    Out:  one JSON object a line on stdout: {"stage","done","overall","eta"}, {"event":...}, and one last line,
          {"result":"ok",...} or {"error":"<code>","detail":"..."}. The codes are a fixed list (Fail); the app owns
          every sentence a person reads.
    Told: lines on stdin: pause, resume, cancel. THE END OF STDIN MEANS THE APP HAS GONE: the helper exits at once
          (so no helper outlives a crashed app). --no-stdin is for running it by hand from a shell.

    Files are written whole: to a name ending in .tmp, then renamed. A journal in the job folder says which stages
    are finished, so the same command run again ("Carry on") starts at the first unfinished stage.

    The files, by what they hold:
      Main.cpp       the command line, job.json, the import stage, the order of the stages
      Protocol.cpp   lines out, lines in, pause and cancel, progress, the journal
      Files.cpp      sound files in and out (JUCE's readers, 32-bit float WAV, the job folder's plain float files)
      Loudness.cpp   integrated loudness (BS.1770) and true peak
      Stage.cpp      the STFT (equal to torch.stft), the chunk plan, one model stage run over a whole file
      TestFir.cpp    the test engine: a known band-split filter with a deliberate delay, no model
      MlxModels.cpp  the three networks on MLX (Mac)
      Pack.cpp       the model pack: pack.json and the SHA-256 of every file
      Split.cpp      the chain with what is left at every step, the parts' files, the manifest
      ../mac/MediaMac.cpp   what only the Mac's own system does (media::platform, below)
*/
namespace media
{
using juce::File;
using juce::String;
using juce::StringArray;
using juce::int64;
using juce::var;

constexpr const char* helperVersion = "1";   // (written into every manifest: which helper made these parts)
constexpr double modelRate = 44100.0;        // (every model of the chain works at this rate)

//==============================================================================
/** What can go wrong, as the fixed list of appendix A 4.1:
    unreadable, protected, tooLong, noSpace, modelMissing, modelDamaged, outOfMemory, cancelled, internal.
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
// Stage.cpp

/** The STFT and its inverse as torch.stft / torch.istft give them: centre padding by reflection, periodic Hann,
    onesided, not normalised. Spectra are laid out [frequency][frame]. */
class Stft
{
public:
    Stft (int fftSize, int hop);
    ~Stft();

    int bins() const                  { return size / 2 + 1; }
    int framesFor (int samples) const { return 1 + samples / hop; }

    void forward (const float* x, int samples, float* re, float* im);
    void inverse (const float* re, const float* im, int frames, float* y, int samples);

    const int size, hop;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

/** Where the chunks sit (the trial's make_plan, unchanged):

        one chunk:   | marginLeft | fade in | ones ... ones | fade out | marginRight |

    The window is zero in the margins (where an engine with a delay or a need for context has no valid output),
    rises over `fade` and falls over `fade`; chunks step so that one's fade out lies on the next one's fade in and
    the two add up to one. The song is padded with silence on both sides and the padding cut off afterwards: the same
    number of samples out as in, at the same place. */
struct Plan
{
    int64 n = 0;
    int chunk = 0, marginLeft = 0, marginRight = 0, fade = 0, step = 0;
    int64 padLeft = 0, padRight = 0, chunks = 0, total = 0;
};

Plan makePlan (int64 samples, int chunk, double overlap, int marginLeft, int marginRight);
std::vector<float> makeWindow (const Plan&);

/** What stands where a model stands (appendix A 4.3's Separator): one chunk of two channels in, each asked part's
    chunk out, late by `delay` samples and right only inside the margins. Everything about place and length is the
    stage's business (runStage), none of it the engine's. */
struct Engine
{
    virtual ~Engine() = default;

    /** in [2][chunk]; out [keep.size()][2][chunk] */
    virtual void process (const float* const* in, const std::vector<int>& keep, float* const* const* out) = 0;
    virtual var facts() const { return {}; }

    int chunk = 0, marginLeft = 0, marginRight = 0, delay = 0;
    StringArray parts;   // (the model's own parts, in its own order)
};

struct StageRun
{
    Source* input = nullptr;              // (what the engine hears; one channel is given to both of its sides)
    Engine* engine = nullptr;
    double overlap = 0.25;
    std::vector<int> keep;                // (which of the engine's parts)
    std::vector<Sink*> outputs;           // (one for each of `keep`)
    Source* residualOf = nullptr;         // (if set: `residual` gets this minus the sum of the outputs)
    Sink* residual = nullptr;
    std::function<void (double)> progress;
    int sleepMs = 0;                      // (a test pack's: so much rest after every chunk)
    int64 chunksRun = 0;                  // (out)
};

/** One stage over a whole file, a chunk at a time, written as it goes: no part of the song is held in memory
    beyond one chunk of each output. */
void runStage (StageRun&);

//==============================================================================
// TestFir.cpp, MlxModels.cpp

/** The test engine ("engine": "test-fir" in a pack): for the stage `role` (vocals, lead, parts, kit) a fixed
    band-split filter, 255 taps behind 37 samples of pure delay. No model file. Tests/split_align.py computes what
    every part must then be, another way. */
std::unique_ptr<Engine> makeTestFir (const String& role, int chunk);
int testFirDefaultChunk (const String& role);

/** A network of the chain on MLX, full fp32. `settings` is the pack's stage (chunk, bandBatch). */
std::unique_ptr<Engine> makeMlx (const File& weights, const var& settings, int64 memoryCeilingBytes);
String mlxVersion();

//==============================================================================
// Pack.cpp

struct Pack
{
    struct Stage
    {
        String role, file;
        int chunk = 0, sleepMs = 0;
        var settings;
    };

    const Stage* stage (const String& role) const;

    File folder;
    String id, version, name, engine, karaokeInput;
    double overlap = 0.25;
    std::vector<Stage> stages;
    var files;
};

/** Reads <folder>/pack.json and looks that every file it names is there and of the size it says.
    Fail "modelMissing" (no folder, no pack.json, a file not there) or "modelDamaged" (a size that differs,
    a pack.json that cannot be read). */
Pack readPack (const File& folder);

/** The SHA-256 of one of the pack's files against pack.json, before the file is loaded. Fail "modelDamaged". */
void checkPackFile (const Pack&, const String& file);

//==============================================================================
// Split.cpp

struct Job
{
    File folder, source, media, packFolder;
    String what, name;
    bool doImport = false, doSplit = false, fresh = false;
    double rate = 0.0, importMinutes = 60.0, splitMinutes = 20.0;
    int64 headroomBytes = 200ll << 20, memoryBytes = 4096ll << 20, needFreeBytes = 6000ll << 20;
    String priority;
    /** Which parts are wanted ("parts" in job.json; absent: all). A part not wanted is not made and stays in Other, so
        the parts still add up to the Original. Unwanted vocals or drums leave out the stage that splits them. */
    bool vocals = true, leadApart = true, drums = true, kitApart = true, bass = true, guitar = true, keys = true;
    bool wants (const String& part) const
    {
        return part == "vocals" ? vocals : part == "drums" ? drums : part == "bass" ? bass : part == "guitar" ? guitar : part == "keys" ? keys : true;
    }
    Journal journal;
    Progress progress;

    File original() const { return media.getChildFile (name + ".wav"); }
    File manifest() const { return media.getChildFile (name + ".split.json"); }
};

/** The stages of a split in their order, and what each weighs in the job's time. */
StringArray splitStages (const Pack&);
/** What of a pack decides the sound: a job begun with one mark is not carried on with another. */
String packMark (const Pack&);
/** The pack's mark and the parts the job wants: what an earlier run must have had to be carried on. */
String jobMark (const Job&, const Pack&);
double stageWeight (const String& stage);

/** Looks at the journal and the files: the first stage of `order` that must be run (order.size(): none). */
int firstUnfinished (Job&, const StringArray& order);

/** Runs the stages of the split from `first`. Returns what the last line holds about the parts. */
var runSplit (Job&, const Pack&, const StringArray& order, int first);

/** How many bytes a split of that many frames at the job's rate needs while it runs. */
int64 splitBytes (const Job&, int64 framesAtSongRate, int channels);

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

/** A real FFT of one size, in doubles: forward gives size/2 + 1 bins (the DFT as numpy's rfft), inverse is its
    exact inverse (numpy's irfft). */
class Fft
{
public:
    explicit Fft (int size);
    ~Fft();
    void forward (const double* in, double* re, double* im) const;
    void inverse (const double* re, const double* im, double* out) const;

    const int size;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

int64 footprintBytes();          // (this process, as Activity Monitor counts it: the graphics card's memory too)
int64 peakFootprintBytes();
int64 availableMemoryBytes();    // (what the system says it could still give)
int memoryPressureLevel();       // (1 normal, 2 warning, 4 critical)
void watchMemoryPressure (std::atomic<int>& level);

/** Utility priority and background disk access for the whole process. */
void lowPriority();
}
}
