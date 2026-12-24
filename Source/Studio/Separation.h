#pragma once

#include <JuceHeader.h>

#include <atomic>
#include <functional>
#include <memory>
#include <thread>
#include <vector>

/*  LIVE ROOM DRIVING THE HELPER (docs/stem-split-plan.md step H3; appendix A 4.1 and 4.2; Source/Media/Media.h).

    Importing a song and separating its instruments are done by liveroom-media, a program of its own beside the app's
    binary (Contents/MacOS/liveroom-media in the bundle; LIVEROOM_MEDIA names another). The app never opens a stranger's
    file itself: it asks the helper what a file is (probe), writes a job.json for it, starts it, reads its JSON lines,
    tells it pause / resume / cancel on its stdin and stops it outright (SIGSTOP) for a take. When the app goes, the
    helper's stdin ends and it exits by itself.

    MediaJobs is the message thread's side of all that: one job at a time for the whole app, the others waiting in
    line; the governor (holdNow and the Studio's 50 ms tick); what each job is doing, for the screens; a job that was
    stopped (the app quit, the helper crashed) found again in its song's media/.jobs/ folder, never started by itself.
    One "Live Room media watcher" thread for each running helper blocks on its pipe and posts each line to the message
    thread. Nothing here is reachable from the audio thread, and nothing here decodes, hashes or copies a sound file.

    What it needs of the Studio is the Host below (Studio.cpp): the open song, whether a take, a count-in, playing or an
    export is going on, and laying what the helper made (Studio::importSong, Studio::laySeparation).
*/
namespace studio
{
/** Which parts to make ("parts" in job.json). A part not wanted stays in Other, so the parts still add up. */
struct PartsWanted
{
    bool vocals = true, leadApart = true, drums = true, kitApart = true, bass = true, guitar = true, keys = true;
    var toVar() const;
    static PartsWanted fromVar (const var&);
    int count() const   { return (vocals ? (leadApart ? 2 : 1) : 0) + (drums ? (kitApart ? 7 : 1) : 0) + (bass ? 1 : 0) + (guitar ? 1 : 0) + (keys ? 1 : 0) + 1; }
};

/** What the helper read in a file's header (probe). error: "unreadable", "protected", "noHelper" (empty when read). */
struct FileFacts
{
    String error;
    double seconds = 0.0, rate = 0.0;
    int channels = 0;
    int64 frames = 0;
};

/** What one job is doing, for the clip, the message area and the inspector (Design/05-studio.md U4). */
struct Separating
{
    enum class State { none, reading, queued, takeQueued, waiting, running, paused, held, memory, stopped };
    State state = State::none;
    String name;            // "Everlong": the song brought in
    String sourceName;      // "Everlong.mp3": the file as the user had it
    String song;            // the song it is for
    String ahead;           // waiting: the song of the job in front ("Song 2")
    String pausedBy;        // paused two minutes by someone playing: "Lee's mic" (G1)
    double percent = 0.0;   // 0..100
    int secondsLeft = -1;   // -1: not known yet
    int importId = 0;       // in the open song, 0 if not there (yet)
    bool separating = false;   // the job separates (not only reads)
    bool inOpenSong = false;
};

/** What the clip's label and the footer say of a job (U4): the words, then the actions after them, each its own word
    ("Cancel"; "Carry on", "Start again", "Remove"). Empty text: nothing to say. */
struct SeparatingWords
{
    String text;
    StringArray actions;
    bool dim = false;       // paused or held: the bar drawn dimmer
    static SeparatingWords of (const Separating&);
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
        virtual bool songPlaying() const = 0;
        virtual bool exportRunning() const = 0;
        /** Someone is playing above the threshold, as Engine::bandHeard says it (G1; the same fields): who ("Lee"), what
            ("mic", "guitar", "kit"...), both empty while heard is false; heldFor: seconds since it was last heard. The engine
            holds `heard` 20 s after the last playing itself (Engine::bandHeardHoldSeconds): the runner adds no hold of its own. */
        struct Heard { bool heard = false; String who, what; double heldFor = 0.0; };
        virtual Heard bandHeard() = 0;
        /** Lays the Original read by a job (Studio::importSong into the open song). The import's id, or 0 when it cannot be
            laid now (another song is open, a take or an export runs): it is tried again later. */
        virtual int layImport (const File& song, const var& facts, const String& name, const String& sourceName) = 0;
        virtual int importIdOf (const File& song, const String& originalFile) const = 0;   // in the open song; 0: not there
        /** The manifest laid (Studio::laySeparation): 0 refused, 1 now, 2 after the take, 3 when its song is opened. */
        virtual int layParts (const File& manifest) = 0;
        virtual void inform (const String& sentence) = 0;
        virtual void jobsChanged() = 0;
        virtual File dataFolder() const = 0;
        virtual bool hasBand() const = 0;
    };

    explicit MediaJobs (Host&);
    ~MediaJobs();

    // ---- setting up
    File helper() const;                     // the program, or none when it is not there
    File pack() const;                       // the model pack in <data>/Models, or none
    enum class Setup { ready, notSetUp, damaged };
    Setup setup() const;
    /** Asks the helper what a file is; `then` is called on the message thread (at once with "noHelper" when there is none). */
    void probe (const File& file, std::function<void (FileFacts)> then);

    // ---- figures for the sheets
    int64 bytesToSeparate (double seconds, int channels, double songRate, bool alsoImport, int parts = 13) const;
    int64 freeBytes (const File& where) const;
    String timeWords (double seconds) const;   // "About 6 minutes" (from the last measured speed), "A few minutes"
    static String sizeWords (int64 bytes);     // "1.6 GB", "350 MB"
    int64 headroomBytes() const;

    // ---- jobs
    /** Reads `source` into song's media folder as <name>.wav (and separates it with `separate`). The name is made unique
        in the folder. False with a sentence told: no helper, no pack (separate), a name that cannot be used. */
    bool startImport (const File& song, double songRate, const File& source, const String& name, bool separate, PartsWanted);
    /** Separates an Original already in the song's media folder. */
    bool startSeparate (const File& song, double songRate, const String& originalFile, const String& name, PartsWanted);
    bool cancel (const File& song, const String& originalFile);       // cancels that one (empty: the one running)
    bool carryOn (const File& song, const String& originalFile);      // a stopped one, from where it stopped
    bool startAgain (const File& song, const String& originalFile);   // a stopped one, from the beginning
    bool remove (const File& song, const String& originalFile);       // a stopped one: what was made is thrown away

    Separating stateOf (const File& song, const String& originalFile) const;
    Separating now() const;

    /** The last job that ended in a failure (not a cancel): its name, the sentence the Mac said, when (seconds of
        Time::getMillisecondCounterHiRes). For the phones' "failed" (Engine::mediaJobState). */
    struct Failure { String name, message; double at = -1.0e9; };
    Failure lastFailure() const   { return failure; }
    static double clockSeconds();                  // the one running or first in line, from any song; else a stopped one of the open song
    bool any() const                         { return ! line.empty(); }
    bool anyFor (const File& song) const;    // a job of that song's is running or waiting (Studio::deleteSong refuses then)

    /** Before a take's count-in (Studio::record, before Timeline::go): the helper is stopped now, not at the next tick. */
    void holdNow();
    /** The 50 ms tick: the governor, starting the next job, laying what waits, undone imports cancelled. */
    void tick();
    /** A song was opened: its stopped jobs are found, an Original read while it was not open is laid, leftovers go. */
    void songOpened();

    /** For a test copy: every job, what it is doing, the helper's process id and whether it is stopped. */
    var describe() const;
    void killHelperForTest();                // as a crash would

private:
    struct Job;
    Host& host;
    std::vector<std::unique_ptr<Job>> line;
    struct Stopped { File song; String originalFile, name; double percent = 0.0; bool separating = true; };
    std::vector<Stopped> stopped;            // of the open song

    void run (Job&);
    void onLine (Job&, const String&);
    void onExit (Job&, int status);
    void finished (Job&, const var& result);
    void laySplit (Job&);
    void retire (Job&);
    void failed (Job&, const String& code, const var& line);
    void layImportOf (Job&);
    void writeAppFile (const Job&) const;
    void drop (Job&, bool removeFolder);
    void removeMade (const File& song, const String& originalFile, bool alsoOriginal) const;
    void findStopped();
    Job* jobFor (const File& song, const String& originalFile) const;
    File jobsFolder (const File& song) const   { return song.getChildFile ("media").getChildFile (".jobs"); }
    void govern (Job&);
    Job* add (const File& song, const String& base, const String& name, const String& sourceName, bool import, bool separate,
              PartsWanted, bool fresh);
    std::vector<std::unique_ptr<HelperProcess>> probes;

    double quietSeconds = 20.0;
    Failure failure;
    double lastHeard = -1.0e9, lastBusy = -1.0e9;
    String heardWho;
    double heardSince = 0.0;
    mutable int nextNumber = 1;
    bool packDamaged = false;
    std::shared_ptr<bool> living;

    JUCE_DECLARE_NON_COPYABLE (MediaJobs)
};
}
