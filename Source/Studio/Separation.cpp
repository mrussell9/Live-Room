#include "Separation.h"
#include "../Possessive.h"

#if ! JUCE_WINDOWS
 #include <cerrno>
 #include <csignal>
 #include <fcntl.h>
 #include <spawn.h>
 #include <sys/wait.h>
 #include <unistd.h>
extern char** environ;
#endif

/*  What Separation.h says. The words a person reads are all here or in the screens; the helper says only codes.

    THE JOB FOLDER  <song>/media/.jobs/<Original's name>/
        job.json            what the helper is to do (Source/Media/Main.cpp)
        journal.jsonl       the stages it finished (the helper's): "Carry on" starts after the last
        app.json            the app's own: the name, the file's own name, what was asked, the stages, how far it got, the
                            Original's facts once read (laid as soon as its song is open)
        helper-err.txt      what the helper wrote on stderr, for whoever looks into a failure
    A job that ends well or is cancelled or removed takes its folder with it. One the app found standing when its song
    was opened (the app quit or crashed, the helper crashed) is "stopped" and waits for Carry on, Start again or Remove:
    it never starts by itself (appendix A 5, "Quit or crash midway").
*/
namespace studio
{
namespace
{
var obj()                                              { return var (new DynamicObject()); }
void put (var& o, const Identifier& name, const var& v) { o.getDynamicObject()->setProperty (name, v); }
double nowSeconds()                                    { return Time::getMillisecondCounterHiRes() / 1000.0; }

/** The helper's stage weights (Source/Media/Split.cpp, stageWeight): for the share a stopped job had finished. */
double weightOf (const String& stage)
{
    if (stage == "import")   return 4.0;
    if (stage == "prepare")  return 2.0;
    if (stage == "vocals")   return 24.0;
    if (stage == "lead")     return 31.0;
    if (stage == "parts")    return 31.0;
    if (stage == "kit")      return 13.0;
    return 5.0;
}

/** Every name a part's file can have: "<name> - <label>.wav" (Source/Media/Split.cpp, allLeaves). */
const StringArray& partLabels()
{
    static const StringArray labels { "Lead vocals", "Backing vocals", "Vocals", "Bass", "Guitar", "Keys", "Other", "Drums",
                                      "Kick", "Snare", "Toms", "Hi-hat", "Ride", "Crash", "Drum room" };
    return labels;
}

var readJson (const File& f)   { return f.existsAsFile() ? JSON::parse (f.loadFileAsString()) : var(); }

void writeJson (const File& f, const var& v)
{
    const auto temp = f.getSiblingFile (f.getFileName() + ".app-tmp");
    if (temp.replaceWithText (JSON::toString (v)))
        temp.moveFileTo (f);
}

/** The journal's facts of one stage, or void. */
var journalFacts (const File& folder, const String& stage)
{
    StringArray lines;
    folder.getChildFile ("journal.jsonl").readLines (lines);

    for (auto& l : lines)
        if (const auto parsed = JSON::parse (l); parsed.isObject() && parsed["stage"].toString() == stage)
            return parsed["facts"];

    return {};
}

StringArray journalStages (const File& folder)
{
    StringArray lines, stages;
    folder.getChildFile ("journal.jsonl").readLines (lines);

    for (auto& l : lines)
        if (const auto parsed = JSON::parse (l); parsed.isObject())
            stages.add (parsed["stage"].toString());

    return stages;
}

}

//==============================================================================
var PartsWanted::toVar() const
{
    auto o = obj();
    put (o, "vocals", vocals);  put (o, "leadApart", leadApart);  put (o, "drums", drums);  put (o, "kitApart", kitApart);
    put (o, "bass", bass);      put (o, "guitar", guitar);        put (o, "keys", keys);
    return o;
}

PartsWanted PartsWanted::fromVar (const var& v)
{
    PartsWanted p;

    if (v.isObject())
    {
        p.vocals = (bool) v.getProperty ("vocals", true);      p.leadApart = (bool) v.getProperty ("leadApart", true);
        p.drums = (bool) v.getProperty ("drums", true);        p.kitApart = (bool) v.getProperty ("kitApart", true);
        p.bass = (bool) v.getProperty ("bass", true);          p.guitar = (bool) v.getProperty ("guitar", true);
        p.keys = (bool) v.getProperty ("keys", true);
    }

    return p;
}

//==============================================================================
// THE PROCESS
HelperProcess::HelperProcess()
    : alive (std::make_shared<std::atomic<bool>> (true)), exited (std::make_shared<std::atomic<bool>> (false))
{
}

HelperProcess::~HelperProcess()
{
    alive->store (false);

   #if ! JUCE_WINDOWS
    if (pid > 0)
    {
        closeInput();   // (the helper exits at the end of its stdin)

        if (isStopped)
            ::kill (pid, SIGCONT);

        for (int i = 0; i < 200 && ! exited->load(); ++i)
            Thread::sleep (10);

        if (! exited->load())
            ::kill (pid, SIGKILL);
    }

    if (watcher.joinable())
        watcher.join();

    if (fromChild >= 0)
        ::close (fromChild);
   #endif
}

bool HelperProcess::start (const File& program, const StringArray& args, const File& errorFile,
                           std::function<void (const String&)> onLine, std::function<void (int)> onExit)
{
   #if JUCE_WINDOWS
    ignoreUnused (program, args, errorFile, onLine, onExit);
    return false;   // (the helper is not built for Windows yet: docs/stem-split-plan.md appendix A 11)
   #else
    if (! program.existsAsFile() || pid > 0)
        return false;

    int in[2], out[2];

    if (::pipe (in) != 0)
        return false;

    if (::pipe (out) != 0)
    {
        ::close (in[0]); ::close (in[1]);
        return false;
    }

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init (&actions);
    posix_spawn_file_actions_adddup2 (&actions, in[0], 0);
    posix_spawn_file_actions_adddup2 (&actions, out[1], 1);
    const auto errorPath = errorFile == File() ? String ("/dev/null") : errorFile.getFullPathName();
    posix_spawn_file_actions_addopen (&actions, 2, errorPath.toRawUTF8(), O_WRONLY | O_CREAT | O_TRUNC, 0644);

    posix_spawnattr_t attributes;
    posix_spawnattr_init (&attributes);
    short flags = POSIX_SPAWN_SETSIGDEF | POSIX_SPAWN_SETSIGMASK;
   #ifdef POSIX_SPAWN_CLOEXEC_DEFAULT
    flags |= POSIX_SPAWN_CLOEXEC_DEFAULT;   // (only 0, 1 and 2 go to the helper: none of the app's files, sockets or devices)
   #endif
    posix_spawnattr_setflags (&attributes, flags);
    sigset_t none, defaults;
    sigemptyset (&none);
    sigfillset (&defaults);
    sigdelset (&defaults, SIGKILL);
    sigdelset (&defaults, SIGSTOP);
    posix_spawnattr_setsigmask (&attributes, &none);
    posix_spawnattr_setsigdefault (&attributes, &defaults);

    std::vector<std::string> words { program.getFullPathName().toStdString() };

    for (auto& a : args)
        words.push_back (a.toStdString());

    std::vector<char*> argv;

    for (auto& w : words)
        argv.push_back (w.data());

    argv.push_back (nullptr);
    pid_t child = -1;
    const auto rc = posix_spawn (&child, words[0].c_str(), &actions, &attributes, argv.data(), environ);
    posix_spawn_file_actions_destroy (&actions);
    posix_spawnattr_destroy (&attributes);
    ::close (in[0]);
    ::close (out[1]);

    if (rc != 0)
    {
        ::close (in[1]);
        ::close (out[0]);
        return false;
    }

    pid = (int) child;
    toChild = in[1];
    fromChild = out[0];
   #ifdef F_SETNOSIGPIPE
    ::fcntl (toChild, F_SETNOSIGPIPE, 1);   // (a helper gone does not take the app with it when it is told something)
   #endif
    ::fcntl (toChild, F_SETFD, FD_CLOEXEC);
    ::fcntl (fromChild, F_SETFD, FD_CLOEXEC);

    watcher = std::thread ([fd = fromChild, child, a = alive, e = exited, onLine, onExit]
    {
        Thread::setCurrentThreadName ("Live Room media watcher");
        std::string pending;
        char buffer[4096];

        for (;;)
        {
            const auto n = ::read (fd, buffer, sizeof (buffer));

            if (n < 0 && errno == EINTR)
                continue;

            if (n <= 0)
                break;

            pending.append (buffer, (size_t) n);

            for (auto at = pending.find ('\n'); at != std::string::npos; at = pending.find ('\n'))
            {
                const auto line = String::fromUTF8 (pending.data(), (int) at);
                pending.erase (0, at + 1);
                MessageManager::callAsync ([a, onLine, line] { if (a->load() && onLine != nullptr) onLine (line); });
            }
        }

        int status = 0;

        while (::waitpid (child, &status, 0) < 0 && errno == EINTR) {}

        const auto code = WIFEXITED (status) ? WEXITSTATUS (status) : -1;
        e->store (true);
        MessageManager::callAsync ([a, onExit, code] { if (a->load() && onExit != nullptr) onExit (code); });
    });

    return true;
   #endif
}

void HelperProcess::say (const String& line)
{
   #if ! JUCE_WINDOWS
    if (toChild < 0)
        return;

    const auto text = (line + "\n").toStdString();
    ignoreUnused (::write (toChild, text.data(), text.size()));
   #else
    ignoreUnused (line);
   #endif
}

void HelperProcess::stopNow()
{
   #if ! JUCE_WINDOWS
    if (pid > 0 && ! isStopped && ! exited->load())
    {
        ::kill (pid, SIGSTOP);
        isStopped = true;
    }
   #endif
}

void HelperProcess::goOn()
{
   #if ! JUCE_WINDOWS
    if (pid > 0 && isStopped)
        ::kill (pid, SIGCONT);
   #endif
    isStopped = false;
}

void HelperProcess::closeInput()
{
   #if ! JUCE_WINDOWS
    if (toChild >= 0)
        ::close (toChild);
   #endif
    toChild = -1;
}

void HelperProcess::kill()
{
   #if ! JUCE_WINDOWS
    if (pid > 0 && ! exited->load())
    {
        ::kill (pid, SIGKILL);

        if (isStopped)
            ::kill (pid, SIGCONT);
    }
   #endif
}

//==============================================================================
// ONE JOB
struct MediaJobs::Job
{
    int number = 0;
    File song;
    String base, name, sourceName;
    bool import = false, separate = false, fresh = false;
    PartsWanted parts;
    bool running = false, gotLast = false, cancelling = false, held = false, pauseAsked = false, helperPaused = false;
    String pauseWhy, stage;
    double overall = 0.0, cancelAt = 0.0, pausedSince = 0.0;
    int eta = -1;
    StringArray stages;
    var importFacts;
    bool importLaid = false;
    bool ranOut = false;     // the helper has finished; what it made waits to be laid (a take, or the song not open)
    var result;
    std::unique_ptr<HelperProcess> process;

    File media() const      { return song.getChildFile ("media"); }
    File folder() const     { return media().getChildFile (".jobs").getChildFile (base); }
    File original() const   { return media().getChildFile (base + ".wav"); }
    File manifest() const   { return media().getChildFile (base + ".split.json"); }
    String originalFile() const   { return base + ".wav"; }
};

MediaJobs::MediaJobs (Host& h)  : host (h), living (std::make_shared<bool> (true))
{
    // (a test copy may shorten the 20 seconds of quiet the helper waits for after the last sound)
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        if (const auto s = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_QUIET_SECONDS", {}); s.isNotEmpty())
            quietSeconds = jmax (0.0, s.getDoubleValue());
}

MediaJobs::~MediaJobs()
{
    *living = false;
    line.clear();     // (each helper's stdin is closed: it exits; its folder stays, so the job is found stopped next time)
    probes.clear();
}

File MediaJobs::helper() const
{
    if (const auto named = SystemStats::getEnvironmentVariable ("LIVEROOM_MEDIA", {}); named.isNotEmpty() && File::isAbsolutePath (named))
        return File (named).existsAsFile() ? File (named) : File();

    const auto beside = File::getSpecialLocation (File::currentExecutableFile).getSiblingFile ("liveroom-media");
    return beside.existsAsFile() ? beside : File();
}

File MediaJobs::pack() const
{
    const auto models = host.dataFolder().getChildFile ("Models");

    if (! models.isDirectory())
        return {};

    auto folders = models.findChildFiles (File::findDirectories, false);
    folders.sort();

    for (auto& f : folders)
        if (f.getChildFile ("pack.json").existsAsFile())
            return f;

    return {};
}

MediaJobs::Setup MediaJobs::setup() const
{
    if (helper() == File())
        return Setup::notSetUp;

    const auto p = pack();

    if (p == File())
        return Setup::notSetUp;

    if (packDamaged || ! JSON::parse (p.getChildFile ("pack.json").loadFileAsString()).isObject())
        return Setup::damaged;

    return Setup::ready;
}

void MediaJobs::probe (const File& file, std::function<void (FileFacts)> then)
{
    const auto program = helper();
    auto process = std::make_unique<HelperProcess>();
    auto said = std::make_shared<var>();
    auto* raw = process.get();
    auto living_ = living;

    const auto ok = program != File()
                 && process->start (program, { "probe", file.getFullPathName() }, {},
                                    [said] (const String& l) { if (said->isVoid()) *said = JSON::parse (l); },
                                    [this, raw, said, then, living_] (int)
                                    {
                                        FileFacts facts;

                                        if (said->isObject() && ! said->hasProperty ("error"))
                                        {
                                            facts.rate = (double) (*said)["rate"];
                                            facts.channels = (int) (*said)["channels"];
                                            facts.frames = (int64) (*said)["frames"];
                                            facts.seconds = (double) (*said)["seconds"];
                                        }
                                        else
                                        {
                                            facts.error = said->isObject() ? (*said)["error"].toString() : String ("unreadable");
                                        }

                                        if (*living_)   // (the process goes after this call has returned)
                                            MessageManager::callAsync ([this, raw, living_]
                                            {
                                                if (*living_)
                                                    for (auto i = probes.size(); i-- > 0;)
                                                        if (probes[i].get() == raw)
                                                            probes.erase (probes.begin() + (std::ptrdiff_t) i);
                                            });

                                        if (then != nullptr)
                                            then (facts);
                                    });

    if (! ok)
    {
        FileFacts facts;
        facts.error = "noHelper";

        if (then != nullptr)
            then (facts);

        return;
    }

    process->closeInput();
    probes.push_back (std::move (process));
}

//==============================================================================
// FIGURES
int64 MediaJobs::headroomBytes() const
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        if (const auto test = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_HEADROOM_MB", {}); test.isNotEmpty())
            return (int64) test.getLargeIntValue() << 20;

    return (int64) 200 << 20;   // (the recorder's: Studio.cpp, headroomBytes)
}

int64 MediaJobs::bytesToSeparate (double seconds, int channels, double songRate, bool alsoImport, int parts) const
{
    // (the helper's own sum, Source/Media/Split.cpp splitBytes: thirteen parts at the song's rate, eight in-between files
    //  at 44.1 kHz at the worst moment, and a 44.1 kHz copy of the song unless it is at 44.1 kHz; the import's file)
    channels = jlimit (1, 2, channels);
    const auto frames = (int64) (seconds * songRate) + 1, frames44 = (int64) (seconds * 44100.0) + 1;
    auto need = ((int64) jlimit (1, 13, parts) * frames + 8 * frames44 + (std::abs (songRate - 44100.0) < 0.5 ? 0 : frames44)) * channels * (int64) sizeof (float);

    if (alsoImport)
        need += frames * channels * (int64) sizeof (float);

    return need + headroomBytes();
}

int64 MediaJobs::freeBytes (const File& where) const
{
    return where.getBytesFreeOnVolume();
}

String MediaJobs::sizeWords (int64 bytes)
{
    const auto gb = (double) bytes / 1.0e9;
    return gb >= 0.95 ? String (gb, 1) + " GB" : String (jmax (1, roundToInt ((double) bytes / 1.0e6 / 10.0) * 10)) + " MB";
}

String MediaJobs::timeWords (double seconds) const
{
    const auto speed = readJson (host.dataFolder().getChildFile ("separating.json"));
    const auto ratio = speed.isObject() ? (double) speed["secondsPerSecond"] : 0.0;

    if (ratio <= 0.0)
        return "A few minutes";

    const auto minutes = jmax (1, roundToInt (seconds * ratio / 60.0));
    return minutes == 1 ? String ("About a minute") : "About " + String (minutes) + " minutes";
}

//==============================================================================
// STARTING
/** Utility (the helper's own low priority), or in a test copy LIVEROOM_STUDIO_HELPER_PRIORITY (normal: a test pack's short
    sleeps are not stretched by the system). */
static String priority()
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        if (const auto p = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_HELPER_PRIORITY", {}); p == "normal")
            return p;

    return "utility";
}

MediaJobs::Job* MediaJobs::add (const File& song, const String& base, const String& name, const String& sourceName, bool import,
                                bool separate, PartsWanted parts, bool fresh)
{
    auto job = std::make_unique<Job>();
    job->number = nextNumber++;
    job->song = song;
    job->base = base;
    job->name = name;
    job->sourceName = sourceName;
    job->import = import;
    job->separate = separate;
    job->parts = parts;
    job->fresh = fresh;
    auto* raw = job.get();
    line.push_back (std::move (job));

    for (auto i = stopped.size(); i-- > 0;)
        if (stopped[i].song == song && stopped[i].originalFile == raw->originalFile())
            stopped.erase (stopped.begin() + (std::ptrdiff_t) i);

    writeAppFile (*raw);
    host.jobsChanged();
    return raw;
}

bool MediaJobs::startImport (const File& song, double songRate, const File& source, const String& name, bool separate, PartsWanted parts)
{
    if (helper() == File())
    {
        host.inform ("Importing isn't set up on this Mac. Ask whoever installed Live Room.");
        return false;
    }

    const auto packFolder = separate ? pack() : File();

    if (separate && (packFolder == File() || setup() != Setup::ready))
    {
        host.inform (setup() == Setup::damaged ? "A separation file is damaged. Ask whoever installed Live Room to replace it."
                                             : "Separating isn't set up on this Mac. Ask whoever installed Live Room.");
        return false;
    }

    // the Original's name in media/: the song's name, made unique there and among the jobs
    auto clean = File::createLegalFileName (name.trim()).trimCharactersAtStart (".").trim();

    if (clean.isEmpty())
        clean = "Song";

    const auto media = song.getChildFile ("media");
    auto base = clean;

    for (int n = 2; media.getChildFile (base + ".wav").exists() || jobsFolder (song).getChildFile (base).exists()
                    || media.getChildFile (base + ".split.json").exists(); ++n)
        base = clean + " " + String (n);

    auto* job = add (song, base, name.trim().isNotEmpty() ? name.trim() : clean, source.getFileName(), true, separate, parts, true);
    auto json = obj();
    put (json, "job", 1);
    put (json, "what", separate ? "import+split" : "import");
    put (json, "name", base);
    put (json, "media", media.getFullPathName());
    put (json, "rate", songRate);
    put (json, "source", source.getFullPathName());

    if (separate)
    {
        put (json, "pack", packFolder.getFullPathName());
        put (json, "parts", parts.toVar());
    }

    put (json, "headroomMB", (double) headroomBytes() / 1048576.0);
    put (json, "priority", priority());
    media.createDirectory();
    job->folder().createDirectory();
    writeJson (job->folder().getChildFile ("job.json"), json);
    writeAppFile (*job);
    tick();
    return true;
}

bool MediaJobs::startSeparate (const File& song, double songRate, const String& originalFile, const String& name, PartsWanted parts)
{
    const auto packFolder = pack();

    if (helper() == File() || packFolder == File() || setup() != Setup::ready)
    {
        host.inform (setup() == Setup::damaged ? "A separation file is damaged. Ask whoever installed Live Room to replace it."
                                             : "Separating isn't set up on this Mac. Ask whoever installed Live Room.");
        return false;
    }

    const auto base = File::createFileWithoutCheckingPath (originalFile).getFileNameWithoutExtension();

    if (jobFor (song, originalFile) != nullptr)
        return false;

    remove (song, originalFile);   // (a stopped one of it: separating again from the start replaces it)
    auto* job = add (song, base, name, {}, false, true, parts, true);
    auto json = obj();
    put (json, "job", 1);
    put (json, "what", "split");
    put (json, "name", base);
    put (json, "media", song.getChildFile ("media").getFullPathName());
    put (json, "rate", songRate);
    put (json, "pack", packFolder.getFullPathName());
    put (json, "parts", parts.toVar());
    put (json, "headroomMB", (double) headroomBytes() / 1048576.0);
    put (json, "priority", priority());
    job->folder().createDirectory();
    writeJson (job->folder().getChildFile ("job.json"), json);
    writeAppFile (*job);
    tick();
    return true;
}

void MediaJobs::writeAppFile (const Job& job) const
{
    if (! job.folder().isDirectory())
        return;

    auto app = obj();
    put (app, "name", job.name);
    put (app, "sourceName", job.sourceName);
    put (app, "import", job.import);
    put (app, "separate", job.separate);
    put (app, "parts", job.parts.toVar());
    put (app, "stages", var (job.stages));
    put (app, "overall", job.overall);
    put (app, "importFacts", job.importFacts);
    put (app, "importLaid", job.importLaid);
    writeJson (job.folder().getChildFile ("app.json"), app);
}

void MediaJobs::run (Job& job)
{
    const auto number = job.number;
    auto living_ = living;
    const auto find = [this] (int n) -> Job* { for (auto& j : line) if (j->number == n) return j.get(); return nullptr; };

    job.process = std::make_unique<HelperProcess>();
    job.running = true;
    job.gotLast = false;
    job.held = job.pauseAsked = job.helperPaused = false;
    StringArray args { "run", job.folder().getFullPathName() };

    if (job.fresh)
        args.add ("--fresh");

    const auto ok = job.process->start (helper(), args, job.folder().getChildFile ("helper-err.txt"),
                                        [this, number, find, living_] (const String& l) { if (*living_) if (auto* j = find (number)) onLine (*j, l); },
                                        [this, number, find, living_] (int status) { if (*living_) if (auto* j = find (number)) onExit (*j, status); });

    if (! ok)
    {
        host.inform ("Separating isn't set up on this Mac. Ask whoever installed Live Room.");
        drop (job, false);
        return;
    }

    lastHeard = lastBusy = -1.0e9;
    host.jobsChanged();
}

//==============================================================================
// WHAT THE HELPER SAYS
void MediaJobs::onLine (Job& job, const String& text)
{
    const auto said = JSON::parse (text);

    if (! said.isObject())
        return;

    if (said.hasProperty ("result"))
    {
        job.gotLast = true;
        finished (job, said);
        return;
    }

    if (said.hasProperty ("error"))
    {
        job.gotLast = true;
        failed (job, said["error"].toString(), said);
        return;
    }

    const auto event = said["event"].toString();

    if (event == "started")
    {
        if (const auto* list = said["stages"].getArray())
        {
            job.stages.clear();

            for (auto& s : *list)
                job.stages.add (s.toString());
        }

        writeAppFile (job);
    }
    else if (event == "stageDone")
    {
        if (said["stage"].toString() == "import")
        {
            job.importFacts = journalFacts (job.folder(), "import");
            layImportOf (job);
        }

        writeAppFile (job);
    }
    else if (event == "paused")
    {
        job.helperPaused = true;
        job.pauseWhy = said["why"].toString();
    }
    else if (event == "resumed")
    {
        job.helperPaused = false;
        job.pauseWhy = {};
    }
    else if (said.hasProperty ("overall"))
    {
        job.stage = said["stage"].toString();
        job.overall = jmax (job.overall, (double) said["overall"]);
        job.eta = said["eta"].isVoid() ? -1 : (int) said["eta"];
    }

    host.jobsChanged();
}

void MediaJobs::onExit (Job& job, int status)
{
    if (job.gotLast)
        return;

    // No last line: the helper crashed or was killed. What it finished is kept: "Separating stopped at 60 %".
    ignoreUnused (status);

    if (job.cancelling)
    {
        host.inform ("Separation cancelled. Nothing was changed.");
        removeMade (job.song, job.originalFile(), false);
        drop (job, true);
        return;
    }

    if (job.import && ! job.importLaid && job.importFacts.isVoid())
    {
        host.inform ("Can't open " + job.sourceName + ": reading it stopped. Import it again.");
        drop (job, true);
        return;
    }

    const auto percent = roundToInt (job.overall * 100.0);
    host.inform ("Separating stopped at " + String (percent) + " %. Carry on, Start again or Remove it on " + possessiveOf (job.name) + " clip.");
    drop (job, false);
}

void MediaJobs::layImportOf (Job& job)
{
    if (job.importLaid || ! job.importFacts.isObject())
        return;

    if (const auto id = host.layImport (job.song, job.importFacts, job.name, job.sourceName); id != 0)
    {
        job.importLaid = true;
        writeAppFile (job);

        host.inform (job.name + " imported. You can play along to it now." + (job.separate ? " It is separated while nobody plays." : ""));
    }
}

void MediaJobs::finished (Job& job, const var& result)
{
    job.result = result;

    if (job.import && ! job.importLaid)
    {
        if (job.importFacts.isVoid())
            job.importFacts = result["original"];

        layImportOf (job);
    }

    if (job.import && ! job.importLaid)
    {
        if (job.song == host.openSong())   // (a take or an export runs: tick lays it when it ends)
        {
            job.ranOut = true;
            job.running = false;
            retire (job);
            writeAppFile (job);
            host.jobsChanged();
            return;
        }

        // another song is open: laid when it is opened (findStopped), from app.json
        host.inform (job.name + (job.separate ? " is separated." : " is imported.") + " It is added when you open " + host.songName (job.song) + ".");
        drop (job, false);
        return;
    }

    if (job.separate)
        laySplit (job);

    drop (job, true);
}

/** A finished separation into its song, with the sentence that says how it went. */
void MediaJobs::laySplit (Job& job)
{
    const auto& result = job.result;

    // The speed of this Mac, for the next "About 6 minutes" (the split's own stages, not the import's; nothing paused)
    if (const auto* stages = result["stages"].getDynamicObject())
    {
        double work = 0.0;

        for (auto& s : stages->getProperties())
            if (s.name.toString() != "import")
                work += (double) s.value.getProperty ("seconds", 0.0);

        const auto songSeconds = (double) result["original"].getProperty ("samples", 0.0) / jmax (1.0, (double) result["original"].getProperty ("rate", 48000.0));

        if (work > 0.0 && songSeconds > 1.0)
        {
            auto speed = obj();
            put (speed, "secondsPerSecond", work / songSeconds);
            writeJson (host.dataFolder().getChildFile ("separating.json"), speed);
        }
    }

    const auto parts = result["parts"].size();
    const auto answer = host.layParts (job.manifest());
    const auto partsWords = String (parts) + (parts == 1 ? " part." : " parts.");

    if (answer == 1)        host.inform (job.name + " is separated: " + partsWords + (host.hasBand() ? " Each player's own part is off in their headphones." : ""));
    else if (answer == 2)   host.inform (job.name + " is separated: " + partsWords + " They are added when the take ends.");
    else if (answer == 3)   host.inform (job.name + " is separated. Its parts are added when you open " + host.songName (job.song) + ".");
    else                    host.inform (job.name + " is separated, but its song no longer has it: nothing was added.");
}

void MediaJobs::retire (Job& job)
{
    if (job.process != nullptr)   // (not inside its own call: it goes once this call has returned)
        MessageManager::callAsync ([gone = std::shared_ptr<HelperProcess> (std::move (job.process))] {});
}

void MediaJobs::failed (Job& job, const String& code, const var& said)
{
    const auto during = job.import && job.importFacts.isVoid();   // (still reading the file)
    const auto file = job.sourceName.isNotEmpty() ? job.sourceName : job.name;

    // (what the phones show as "failed" for a while: the job's name and the same sentence; not after a cancel)
    const auto tell = [this, &job, code] (const String& words)
    {
        host.inform (words);

        if (code != "cancelled")
            failure = { job.name, words, nowSeconds() };
    };

    if (code == "cancelled")
    {
        tell (during ? String ("Import cancelled. Nothing was changed.") : String ("Separation cancelled. Nothing was changed."));
        removeMade (job.song, job.originalFile(), false);
        drop (job, true);
    }
    else if (code == "unreadable")
    {
        tell (during ? "Can't open " + file + ": not a sound file Live Room can read. WAV, AIFF, FLAC, MP3 or M4A work."
                          : "Separating stopped: " + possessiveOf (job.name) + " file can't be read any more. Nothing was changed.");
        drop (job, true);
    }
    else if (code == "protected")
    {
        tell ("Can't open " + file + ": it is copy-protected.");
        drop (job, true);
    }
    else if (code == "tooLong")
    {
        tell (said["what"].toString() == "import" ? "Can't import " + file + ": Live Room takes songs up to 60 minutes."
                                                       : "Can't separate " + job.name + ": separating takes songs up to 20 minutes.");
        drop (job, true);
    }
    else if (code == "noSpace")
    {
        tell (during ? "Can't import " + file + ": the disk is full." : String ("Separation stopped: the disk is full. Nothing was changed."));
        removeMade (job.song, job.originalFile(), false);
        drop (job, true);
    }
    else if (code == "modelMissing")
    {
        tell ("Separating isn't set up on this Mac. Ask whoever installed Live Room.");
        removeMade (job.song, job.originalFile(), false);
        drop (job, true);
    }
    else if (code == "modelDamaged")
    {
        packDamaged = true;
        tell ("A separation file is damaged. Ask whoever installed Live Room to replace it.");
        removeMade (job.song, job.originalFile(), false);
        drop (job, true);
    }
    else if (code == "outOfMemory")
    {
        tell ("Separation stopped: not enough memory. Close other programs, then Carry on.");
        drop (job, false);   // (kept: Carry on is Try again)
    }
    else
    {
        tell ("Separating stopped at " + String (roundToInt (job.overall * 100.0)) + " %. Carry on, Start again or Remove it on " + possessiveOf (job.name) + " clip.");
        drop (job, false);
    }
}

/** The job leaves the line: its folder goes with it, or stays for Carry on (then it is found as stopped). */
void MediaJobs::drop (Job& job, bool removeFolder)
{
    const auto song = job.song;

    if (removeFolder)
        job.folder().deleteRecursively();
    else
        writeAppFile (job);

    for (auto i = line.size(); i-- > 0;)
        if (line[i].get() == &job)
        {
            auto gone = std::move (line[i]);
            line.erase (line.begin() + (std::ptrdiff_t) i);
            MessageManager::callAsync ([gone = std::shared_ptr<Job> (std::move (gone))] {});   // (its process goes after this call)
        }

    if (song == host.openSong())
        findStopped();

    host.jobsChanged();
}

/** What a stopped or failed separation left in the media folder: parts already moved there by a last stage that did not
    finish (never once a complete manifest says they are the song's), and the job folder's own files. */
void MediaJobs::removeMade (const File& song, const String& originalFile, bool alsoOriginal) const
{
    const auto media = song.getChildFile ("media");
    const auto base = File::createFileWithoutCheckingPath (originalFile).getFileNameWithoutExtension();
    const auto manifest = readJson (media.getChildFile (base + ".split.json"));

    if (! (manifest.isObject() && (bool) manifest.getProperty ("complete", false)))
        for (auto& label : partLabels())
            media.getChildFile (base + " - " + label + ".wav").deleteFile();

    if (alsoOriginal)
        media.getChildFile (originalFile).deleteFile();
}

//==============================================================================
// WHAT THE SCREENS ASK
bool MediaJobs::anyFor (const File& song) const
{
    for (auto& j : line)
        if (j->song == song)
            return true;

    return false;
}

MediaJobs::Job* MediaJobs::jobFor (const File& song, const String& originalFile) const
{
    for (auto& j : line)
        if (j->song == song && j->originalFile() == originalFile)
            return j.get();

    return nullptr;
}

Separating MediaJobs::stateOf (const File& song, const String& originalFile) const
{
    Separating s;

    for (size_t i = 0; i < line.size(); ++i)
    {
        const auto& j = *line[i];

        if (! (j.song == song && (originalFile.isEmpty() || j.originalFile() == originalFile)))
            continue;

        s.name = j.name;
        s.sourceName = j.sourceName;
        s.song = host.songName (j.song);
        s.percent = j.overall * 100.0;
        s.secondsLeft = j.eta;
        s.separating = j.separate;
        s.inOpenSong = j.song == host.openSong();
        s.importId = s.inOpenSong ? host.importIdOf (j.song, j.originalFile()) : 0;

        if (! j.running)
        {
            if (i > 0)
            {
                s.state = Separating::State::waiting;
                s.ahead = line[0]->song == j.song ? line[0]->name : host.songName (line[0]->song);
            }
            else
            {
                s.state = j.ranOut ? Separating::State::running : host.takeGoing() ? Separating::State::takeQueued : Separating::State::queued;
                s.percent = j.ranOut ? 100.0 : s.percent;
            }
        }
        else if (j.import && ! j.importLaid && (j.stage.isEmpty() || j.stage == "import"))   s.state = Separating::State::reading;
        else if (j.held)                                                                       s.state = Separating::State::held;
        else if (j.helperPaused && j.pauseWhy == "memory")                                     s.state = Separating::State::memory;
        else if (j.pauseAsked || j.helperPaused)                                               s.state = Separating::State::paused;
        else                                                                                   s.state = Separating::State::running;

        if (s.state == Separating::State::paused && j.pauseAsked && nowSeconds() - j.pausedSince >= 120.0 && heardWho.isNotEmpty())
            s.pausedBy = heardWho;

        return s;
    }

    for (auto& st : stopped)
        if (st.song == song && (originalFile.isEmpty() || st.originalFile == originalFile))
        {
            s.state = Separating::State::stopped;
            s.name = st.name;
            s.song = host.songName (song);
            s.percent = st.percent;
            s.separating = st.separating;
            s.inOpenSong = song == host.openSong();
            s.importId = s.inOpenSong ? host.importIdOf (song, st.originalFile) : 0;
            return s;
        }

    return s;
}

double MediaJobs::clockSeconds()   { return nowSeconds(); }

SeparatingWords SeparatingWords::of (const Separating& s)
{
    using S = Separating::State;
    const String dot = String::fromUTF8 (" \xc2\xb7 ");
    const auto percent = String (jlimit (0, 100, roundToInt (s.percent))) + " %";
    SeparatingWords w;
    w.actions = { "Cancel" };

    switch (s.state)
    {
        case S::none:        w.actions.clear(); break;
        case S::reading:     w.text = "Reading " + (s.sourceName.isNotEmpty() ? s.sourceName : s.name) + "..."; break;
        case S::queued:      w.text = "Separating starts in a moment"; break;
        case S::takeQueued:  w.text = "Starts when the take ends"; break;
        case S::waiting:     w.text = "Waiting: " + s.ahead + " first"; break;
        case S::running:
            w.text = "Separating " + percent;

            if (s.secondsLeft > 0)
                w.text << dot << (s.secondsLeft < 90 ? String ("1 min left") : String (roundToInt (s.secondsLeft / 60.0)) + " min left");

            break;
        case S::paused:
            w.dim = true;
            w.text = s.pausedBy.isNotEmpty() ? "Paused: " + s.pausedBy + " is picking up sound" + dot + percent
                                             : "Paused while you play" + dot + percent + dot + "carries on when you stop";
            break;
        case S::held:        w.dim = true; w.text = "Paused for the take" + dot + percent; w.actions.clear(); break;
        case S::memory:      w.dim = true; w.text = "Paused: this Mac is short of memory" + dot + "close other programs"; break;
        case S::stopped:     w.dim = true; w.text = "Separating stopped at " + percent + "."; w.actions = { "Carry on", "Start again", "Remove" }; break;
    }

    return w;
}

Separating MediaJobs::now() const
{
    if (! line.empty())
        return stateOf (line[0]->song, line[0]->originalFile());

    if (! stopped.empty())
        return stateOf (stopped[0].song, stopped[0].originalFile);

    return {};
}

//==============================================================================
// CANCEL, CARRY ON, START AGAIN, REMOVE
bool MediaJobs::cancel (const File& song, const String& originalFile)
{
    Job* job = originalFile.isEmpty() ? (line.empty() ? nullptr : line[0].get()) : jobFor (song, originalFile);

    if (job == nullptr)
        return false;

    if (! job->running)
    {
        host.inform (job->import && ! job->importLaid ? String ("Import cancelled. Nothing was changed.") : String ("Separation cancelled. Nothing was changed."));
        removeMade (job->song, job->originalFile(), false);
        drop (*job, true);
        return true;
    }

    if (job->cancelling)
        return true;

    job->cancelling = true;
    job->cancelAt = nowSeconds();

    if (job->process != nullptr)
    {
        job->process->goOn();   // (a helper stopped for a take must run to hear it)
        job->process->say ("cancel");
    }

    host.jobsChanged();
    return true;
}

bool MediaJobs::carryOn (const File& song, const String& originalFile)
{
    for (auto& st : stopped)
        if (st.song == song && st.originalFile == originalFile)
        {
            const auto folder = jobsFolder (song).getChildFile (File::createFileWithoutCheckingPath (originalFile).getFileNameWithoutExtension());
            const auto app = readJson (folder.getChildFile ("app.json"));
            auto json = readJson (folder.getChildFile ("job.json"));

            if (! json.isObject())
                return startAgain (song, originalFile);

            const auto importDone = host.importIdOf (song, originalFile) != 0;

            if (importDone && json["what"].toString() == "import+split")   // (the Original is in the song: only the split is left)
            {
                put (json, "what", "split");
                json.getDynamicObject()->removeProperty ("source");
                writeJson (folder.getChildFile ("job.json"), json);
            }

            auto* job = add (song, json["name"].toString(), st.name, app["sourceName"].toString(), json["what"].toString().startsWith ("import"),
                             true, PartsWanted::fromVar (json["parts"]), false);
            job->importLaid = importDone;
            job->importFacts = app["importFacts"];
            job->overall = (double) app.getProperty ("overall", 0.0);
            writeAppFile (*job);
            tick();
            return true;
        }

    return false;
}

bool MediaJobs::startAgain (const File& song, const String& originalFile)
{
    for (auto& st : stopped)
        if (st.song == song && st.originalFile == originalFile)
        {
            const auto folder = jobsFolder (song).getChildFile (File::createFileWithoutCheckingPath (originalFile).getFileNameWithoutExtension());
            auto json = readJson (folder.getChildFile ("job.json"));
            const auto parts = PartsWanted::fromVar (json["parts"]);
            const auto name = st.name;

            if (host.importIdOf (song, originalFile) == 0)
                return false;

            const auto rate = json.isObject() ? (double) json["rate"] : 0.0;
            folder.deleteRecursively();
            removeMade (song, originalFile, false);
            stopped.erase (std::remove_if (stopped.begin(), stopped.end(), [&] (const Stopped& s) { return s.song == song && s.originalFile == originalFile; }), stopped.end());

            if (rate <= 0.0)
                return false;

            return startSeparate (song, rate, originalFile, name, parts);
        }

    return false;
}

bool MediaJobs::remove (const File& song, const String& originalFile)
{
    auto any = false;

    for (auto i = stopped.size(); i-- > 0;)
        if (stopped[i].song == song && stopped[i].originalFile == originalFile)
        {
            stopped.erase (stopped.begin() + (std::ptrdiff_t) i);
            any = true;
        }

    const auto folder = jobsFolder (song).getChildFile (File::createFileWithoutCheckingPath (originalFile).getFileNameWithoutExtension());

    if (folder.isDirectory() && jobFor (song, originalFile) == nullptr)
    {
        folder.deleteRecursively();
        removeMade (song, originalFile, false);
        any = true;
    }

    if (any)
        host.jobsChanged();

    return any;
}

//==============================================================================
// THE GOVERNOR (appendix A 4.2): stopped for a take, paused while the band is heard, the song plays or an export runs
void MediaJobs::holdNow()
{
    for (auto& j : line)
        if (j->running && j->process != nullptr && ! j->cancelling)
        {
            j->process->stopNow();
            j->held = true;
        }
}

void MediaJobs::govern (Job& job)
{
    if (job.process == nullptr || job.cancelling)
        return;

    const auto t = nowSeconds();

    if (host.takeGoing())
    {
        if (! job.held)
        {
            job.process->stopNow();
            job.held = true;
        }

        lastBusy = t;
        return;
    }

    if (job.held)
    {
        job.process->goOn();
        job.held = false;
    }

    // the band: as the engine hears it, held 20 s by the engine itself. Named after 2 minutes only for a mic ("Paused:
    // Lee's mic is picking up sound."); an instrument is someone playing: "Paused while you play" says it
    const auto heard = host.bandHeard();
    heardWho = heard.heard && heard.what == "mic" && heard.who.isNotEmpty() ? possessiveOf (heard.who) + " mic" : String();

    if (host.songPlaying() || host.exportRunning())
        lastBusy = t;

    // (reading the song in is never paused: it is short, and the song is not in the Studio until it is done. A Clone Hero
    //  song's drum chart is there at once, and playing it held its song back for as long as it played: owner, 2026-12-23)
    const auto reading = job.import && ! job.importLaid && ! job.importFacts.isObject();
    const auto wantPause = ! reading && (heard.heard || t - lastBusy < quietSeconds);

    if (wantPause != job.pauseAsked)
    {
        job.pauseAsked = wantPause;
        job.pausedSince = t;
        job.process->say (wantPause ? "pause" : "resume");
        host.jobsChanged();
    }
}

void MediaJobs::tick()
{
    // what waits to be laid: an Original read during a take or an export (while a split goes on, or after the helper ended)
    for (auto& j : line)
        if (j->import && ! j->importLaid && j->importFacts.isObject() && j->song == host.openSong())
        {
            layImportOf (*j);

            if (j->importLaid && j->ranOut)
            {
                if (j->separate)
                    laySplit (*j);

                drop (*j, true);
                return;
            }
        }

    // an import undone while it is being separated: the separation is cancelled ("Undo of the import while it runs
    // cancels it", U4)
    const auto open = host.openSong();

    for (auto& j : line)
        if (j->song == open && j->separate && (! j->import || j->importLaid) && ! j->cancelling && host.importIdOf (j->song, j->originalFile()) == 0)
        {
            cancel (j->song, j->originalFile());
            break;
        }

    // a cancel the helper did not answer within two seconds: killed by its process id
    for (auto& j : line)
        if (j->cancelling && j->process != nullptr && nowSeconds() - j->cancelAt > 2.0)
            j->process->kill();

    // the Original of a job whose helper ended while a take or export ran in its song: laid when they end (above);
    // a job whose song is no longer open has its facts in app.json and is laid when the song is opened again
    for (auto& j : line)
        if (j->ranOut && j->song != host.openSong())
        {
            drop (*j, false);
            return;
        }

    // the first in line that has work to do runs; one that only waits to be laid lets the next go
    Job* firstPtr = nullptr;

    for (auto& j : line)
        if (! j->ranOut)
        {
            firstPtr = j.get();
            break;
        }

    if (firstPtr == nullptr)
        return;

    auto& first = *firstPtr;

    if (! first.running)
    {
        if (host.takeGoing())   // (asked for during a take: it starts when the take ends)
            return;

        if (first.import || first.separate)
            run (first);

        return;
    }

    govern (first);
}

//==============================================================================
// A SONG OPENED
void MediaJobs::songOpened()
{
    findStopped();
}

void MediaJobs::findStopped()
{
    stopped.clear();
    const auto song = host.openSong();

    if (song == File() || ! jobsFolder (song).isDirectory())
        return;

    auto folders = jobsFolder (song).findChildFiles (File::findDirectories, false);
    folders.sort();

    for (auto& folder : folders)
    {
        const auto base = folder.getFileName();
        const auto originalFile = base + ".wav";

        if (jobFor (song, originalFile) != nullptr)
            continue;

        const auto app = readJson (folder.getChildFile ("app.json"));
        const auto job = readJson (folder.getChildFile ("job.json"));
        const auto manifest = readJson (song.getChildFile ("media").getChildFile (base + ".split.json"));

        if (! app.isObject() || ! job.isObject())   // (not one of ours, or written half: nothing to carry on)
        {
            folder.deleteRecursively();
            continue;
        }

        const auto name = app["name"].toString();

        // read while the song was not open: the Original is laid now
        if ((bool) app["import"] && ! (bool) app["importLaid"] && app["importFacts"].isObject() && host.importIdOf (song, originalFile) == 0)
        {
            if (host.layImport (song, app["importFacts"], name, app["sourceName"].toString()) != 0)
            {
                auto updated = app.clone();
                put (updated, "importLaid", true);
                writeJson (folder.getChildFile ("app.json"), updated);
            }
        }

        if (manifest.isObject() && (bool) manifest.getProperty ("complete", false))   // (finished: laid by the Studio when the song opened)
        {
            if (host.importIdOf (song, originalFile) != 0)   // (its Original was laid just now: so are its parts)
                host.layParts (song.getChildFile ("media").getChildFile (base + ".split.json"));

            folder.deleteRecursively();
            continue;
        }

        if (host.importIdOf (song, originalFile) == 0 || ! (bool) app["separate"])   // (its song no longer has it, or there was only reading)
        {
            folder.deleteRecursively();
            removeMade (song, originalFile, false);
            continue;
        }

        // how far it got: what it said last, or what its journal says it finished
        double finished = 0.0, total = 0.0;
        const auto done = journalStages (folder);

        if (const auto* stages = app["stages"].getArray())
            for (auto& s : *stages)
            {
                total += weightOf (s.toString());

                if (done.contains (s.toString()))
                    finished += weightOf (s.toString());
            }

        Stopped st;
        st.song = song;
        st.originalFile = originalFile;
        st.name = name;
        st.percent = jmax ((double) app.getProperty ("overall", 0.0) * 100.0, total > 0.0 ? 100.0 * finished / total : 0.0);
        stopped.push_back (st);
    }
}

//==============================================================================
var MediaJobs::describe() const
{
    Array<var> jobs;

    for (size_t i = 0; i < line.size(); ++i)
    {
        const auto& j = *line[i];
        const auto s = stateOf (j.song, j.originalFile());
        auto o = obj();
        put (o, "name", j.name);
        put (o, "original", j.originalFile());
        put (o, "song", host.songName (j.song));
        put (o, "running", j.running);
        put (o, "state", (int) s.state);
        put (o, "percent", s.percent);
        put (o, "stage", j.stage);
        put (o, "pid", j.process != nullptr ? j.process->processId() : -1);
        put (o, "held", j.held);
        put (o, "stoppedBySignal", j.process != nullptr && j.process->stopped());
        put (o, "pauseAsked", j.pauseAsked);
        put (o, "importLaid", j.importLaid);
        put (o, "separate", j.separate);
        jobs.add (o);
    }

    Array<var> stops;

    for (auto& st : stopped)
    {
        auto o = obj();
        put (o, "name", st.name);
        put (o, "original", st.originalFile);
        put (o, "percent", st.percent);
        stops.add (o);
    }

    auto all = obj();
    put (all, "jobs", jobs);
    put (all, "stopped", stops);
    put (all, "setup", setup() == Setup::ready ? "ready" : setup() == Setup::damaged ? "damaged" : "notSetUp");
    put (all, "helper", helper().getFullPathName());
    put (all, "pack", pack().getFullPathName());
    return all;
}

void MediaJobs::killHelperForTest()
{
    for (auto& j : line)
        if (j->running && j->process != nullptr)
        {
           #if ! JUCE_WINDOWS
            ::kill (j->process->processId(), SIGKILL);
            if (j->process->stopped())
                ::kill (j->process->processId(), SIGCONT);
           #endif
            return;
        }
}
}
