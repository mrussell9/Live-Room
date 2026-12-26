#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

/*  LIVE ROOM DRIVING THE HELPER (Source/Media/Media.h; docs/architecture.md).

    Importing a song is done by liveroom-media, a program of its own beside the app's binary
    (Contents/MacOS/liveroom-media in the bundle; LIVEROOM_MEDIA names another). The app never opens a stranger's file
    itself: it asks the helper what a file is (probe), writes a job.json for it, starts it, reads its JSON lines, tells
    it cancel on its stdin and stops it outright (SIGSTOP) for a take. When the app goes, the helper's stdin ends and it
    exits by itself.

    MediaJobs is the message thread's side of all that: one job at a time for the whole app, the others waiting in
    line; a take holds the helper (holdNow and the Studio's 50 ms tick); what each job is doing, for the screens. A job
    folder left standing by a quit or a crash is cleaned away when its song is opened, after an Original it had read is
    laid; it is never started again. One "Live Room media watcher" thread for each running helper blocks on its pipe and
    posts each line to the message thread. Nothing here is reachable from the audio thread, and nothing here decodes,
    hashes or copies a sound file.

    What it needs of the Studio is the Host below (Studio.cpp): the open song, whether a take or a count-in is going on,
    and laying what the helper read (Studio::importSong).

    A Logic project (Import Logic project...; docs/logic-import.md) is a job in the same line, held, cancelled and cleaned
    away the same way. It belongs to no song: it makes one. The helper reads the .zip and writes the recordings into a
    folder of the job's own outside Projects/ (Host::stagingFolder); when it has read all of it the Studio makes the song
    there, whole, and moves it into Projects/ in one rename (Host::layLogic), so there is never half of one.

    (Song splitting was removed on 2026-12-23, owner: "out of scope". A job folder an older version left asking for a
    separation is removed, never handed to the helper.)
*/
namespace studio
{
/** What the helper read in a file's header (probe). error: "unreadable", "protected", "noHelper" (empty when read). */
struct FileFacts
{
    String error;
    double seconds = 0.0, rate = 0.0;
    int channels = 0;
    int64 frames = 0;
};

/** What one import is doing, for the footer. */
struct Importing
{
    enum class State { none, reading, queued, takeQueued, held };
    State state = State::none;
    String name;            // "Everlong": the song brought in
    String sourceName;      // "Everlong.mp3": the file as the user had it
    String song;            // the song it is for
    String ahead;           // queued behind another: that one's song ("Song 2"); empty when it is first
    double percent = 0.0;   // 0..100
    bool readDone = false;  // read, waiting to be laid (a take or an export runs in its song)
    int importId = 0;       // in the open song, 0 if not there (yet)
    bool inOpenSong = false;
};

/** What the footer says of a job: the words, then the actions after them ("Cancel"). Empty text: nothing to say. */
struct ImportingWords
{
    String text;
    StringArray actions;
    bool dim = false;       // held for a take: the bar drawn dimmer
    static ImportingWords of (const Importing&);
};

/** One helper process: started with its arguments, its stdout read line by line on a thread of its own and handed to
    the message thread, lines written to its stdin, stopped and let go on by signal. Mac and Linux: posix_spawn. */
class HelperProcess
{
public:
    HelperProcess();
    ~HelperProcess();   // stdin closed, let go on, given two seconds, then killed; the thread joined

    /** onLine: each line (message thread). onExit: the exit status (message thread), after the last line;
        -1 when it was killed by a signal. False: it could not be started. */
    bool start (const File& program, const StringArray& args, const File& errorFile,
                std::function<void (const String&)> onLine, std::function<void (int)> onExit);
    void say (const String& line);
    void stopNow();          // SIGSTOP: no more CPU from the next tick of the scheduler
    void goOn();             // SIGCONT
    bool stopped() const     { return isStopped; }
    void closeInput();
    void kill();
    int processId() const    { return pid; }

private:
    int pid = -1, toChild = -1, fromChild = -1;
    bool isStopped = false;
    std::thread watcher;
    std::shared_ptr<std::atomic<bool>> alive;
    std::shared_ptr<std::atomic<bool>> exited;

    JUCE_DECLARE_NON_COPYABLE (HelperProcess)
};

//==============================================================================
class MediaJobs final
{
public:
    struct Host
    {
        virtual ~Host() = default;
        virtual File openSong() const = 0;                 // the open song's folder (none while not saved)
        virtual String songName (const File& song) const = 0;
        virtual bool takeGoing() const = 0;                // a take is being recorded or counted in
        /** Lays the Original read by a job (Studio::importSong into the open song). The import's id, or 0 when it cannot be
            laid now (another song is open, a take or an export runs): it is tried again later. */
        virtual int layImport (const File& song, const var& facts, const String& name, const String& sourceName) = 0;
        virtual int importIdOf (const File& song, const String& originalFile) const = 0;   // in the open song; 0: not there
        virtual bool clipPlays (const File& song, const String& mediaFile) const = 0;      // a clip of the open song plays it
        /** A Logic project the helper has read: made into a song of its own and opened. */
        enum class Laid { yes, later, no };                // later: a take or an export runs
        virtual Laid layLogic (const File& jobFolder, const var& read, File& song) = 0;
        virtual File stagingFolder() const = 0;            // where such jobs have their folders; on the disk Projects/ is on
        virtual void inform (const String& sentence) = 0;
        virtual void report (const String& title, const String& text) = 0;   // more than fits the footer: a sheet over the Studio
        virtual void jobsChanged() = 0;
    };

    explicit MediaJobs (Host&);
    ~MediaJobs();

    File helper() const;                     // the program, or none when it is not there
    /** Asks the helper what a file is; `then` is called on the message thread (at once with "noHelper" when there is none). */
    void probe (const File& file, std::function<void (FileFacts)> then);
    int64 headroomBytes() const;             // what the helper leaves free on the disk (the recorder's)

    /** Reads `source` into song's media folder as <name>.wav. The name is made unique in the folder. False with a
        sentence told: no helper. */
    bool startImport (const File& song, double songRate, const File& source, const String& name);
    /** Reads a Logic project (.zip or .logicx) to be made into a new song at `rate`. False as above. */
    bool startLogic (const File& source, double rate);
    bool cancel();                           // the one running, or first in line

    Importing now() const;                   // the one running or first in line, from any song
    bool any() const                         { return ! line.empty(); }
    bool anyFor (const File& song) const;    // a job of that song's is running or waiting (Studio::deleteSong refuses then)

    /** Before a take's count-in (Studio::record, before Timeline::go): the helper is stopped now, not at the next tick. */
    void holdNow();
    /** The 50 ms tick: held for a take, the next job started, what waits laid. */
    void tick();
    /** A song was opened: an Original read while it was not open is laid, and every job folder left standing goes. */
    void songOpened();

    /** For a test copy: every job, what it is doing, the helper's process id and whether it is stopped. */
    var describe() const;
    void killHelperForTest();                // as a crash would

private:
    struct Job;
    Host& host;
    std::vector<std::unique_ptr<Job>> line;

    Importing stateOf (const Job&, size_t place) const;
    void run (Job&);
    void onLine (Job&, const String&);
    void onExit (Job&, int status);
    void read (Job&);
    void retire (Job&);
    void failed (Job&, const String& code, const var& line);
    void layImportOf (Job&);
    bool layLogicOf (Job&);                  // false: later
    void enqueue (std::unique_ptr<Job>, var json);
    void writeAppFile (const Job&) const;
    void drop (Job&, bool removeFolder);
    void cleanLeftovers();
    File jobsFolder (const File& song) const   { return song.getChildFile ("media").getChildFile (".jobs"); }
    std::vector<std::unique_ptr<HelperProcess>> probes;

    mutable int nextNumber = 1;
    std::shared_ptr<bool> living;

    JUCE_DECLARE_NON_COPYABLE (MediaJobs)
};
}
