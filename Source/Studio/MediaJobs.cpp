#include "MediaJobs.h"

#if ! JUCE_WINDOWS
 #include <cerrno>
 #include <csignal>
 #include <fcntl.h>
 #include <spawn.h>
 #include <sys/wait.h>
 #include <unistd.h>
extern char** environ;
#endif

/*  What MediaJobs.h says. The words a person reads are all here or in the screens; the helper says only codes.

    THE JOB FOLDER  <song>/media/.jobs/<Original's name>/
        job.json            what the helper is to do (Source/Media/Main.cpp): "what": "import", nothing else
        journal.jsonl       the stages it finished (the helper's)
        app.json            the app's own: the name, the file's own name, the Original's facts once read (laid as soon
                            as its song is open)
        helper-err.txt      what the helper wrote on stderr, for whoever looks into a failure
    A job that ends, well or not, takes its folder with it. One left standing by a quit or a crash is removed when its
    song is opened, after the Original it read (if it read one) is laid. It is never started again.

    A Logic project's job folder is <data>/Importing/<number>/ ("what": "logic"), with the recordings it read in media/. One
    left standing by a quit or a crash is removed when Live Room next opens a song: nothing had been made of it yet.
*/
namespace studio
{
namespace
{
var obj()                                              { return var (new DynamicObject()); }
void put (var& o, const Identifier& name, const var& v) { o.getDynamicObject()->setProperty (name, v); }
double nowSeconds()                                    { return Time::getMillisecondCounterHiRes() / 1000.0; }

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

//==============================================================================
// WHAT IS SAID OF A LOGIC PROJECT (docs/logic-import.md). The helper gives codes and names; the sentences are here.
String quoted (const String& name)   { return "\"" + name + "\""; }

/** "Keys", "Keys and Bass", "Keys, Bass and Organ". */
String listed (const var& names)
{
    StringArray all;

    if (const auto* list = names.getArray())
        for (const auto& n : *list)
            all.add (n.toString());

    if (all.size() < 2)
        return all[0];

    const auto last = all[all.size() - 1];
    all.remove (all.size() - 1);
    return all.joinIntoString (", ") + " and " + last;
}

const char* const exportFromLogic = "In Logic, choose File > Export > All Tracks as Audio Files, then bring those in with File > Import.";

/** Why nothing came of it. Empty: not one of Logic's own reasons. */
String logicRefused (const String& code, const String& file, const var& said)
{
    if (code == "badZip")              return "Can't open " + file + ": the zip is damaged, or only part of it is there. Copy or download it again.";
    if (code == "locked")              return "Can't open " + file + ": it has a password. Unzip it first, then choose the .logicx inside.";
    if (code == "notLogic")            return file + " is not a Logic project, and there is none inside it.";
    if (code == "manyProjects")        return file + " holds more than one Logic project: " + listed (said["names"]) + ". Unzip it, then choose one of them.";
    if (code == "projectUnreadable")   return "Live Room can't read the project in " + file + ". " + exportFromLogic;
    if (code == "nothingToImport")
        return "There are no recordings in the song in " + file + (listed (said["notes"]).isNotEmpty() ? ", only notes (on " + listed (said["notes"]) + "). " : String (". "))
             + exportFromLogic;
    if (code == "noRecordings")
        return "None of the song's recordings are in " + file + " (" + said["file"].toString()
             + " is one of them). In Logic, choose File > Project Management > Consolidate, then zip the project again.";
    return {};
}

/** One thing that did not come in as it is in Logic. */
String logicProblem (const var& p)
{
    const auto what = p["what"].toString(), name = p["name"].toString(), track = p["track"].toString(), file = p["file"].toString();
    const auto on = track.isNotEmpty() ? " on " + track : String();
    const auto region = (name.isNotEmpty() ? quoted (name) : String ("A region")) + on;

    if (what == "missing")    return region + ": its recording " + file + " is not in the project.";
    if (what == "damaged")    return region + ": its recording " + file + " could not be read.";
    if (what == "outside")    return region + ": it lies outside its recording " + file + ".";
    if (what == "folder")     return "The take folder " + quoted (name) + on + " could not be read.";
    if (what == "nested")     return region + ": it is in a take folder and is not a recording.";
    if (what == "tempo")      return "A tempo change could not be read: check the clips after it.";
    if (what == "unused")     return file + ": the project uses it, but Live Room could not find where.";
    if (what == "surround")   return file + " has more than two channels: only the first two came in.";
    return region + " could not be read.";
}

struct LogicWords { String line, text; StringArray problems; };   // for the footer; for the sheet; all of them

LogicWords logicCameIn (const String& name, const var& song)
{
    auto clips = 0;
    const auto tracks = song["tracks"].size();

    for (int i = 0; i < tracks; ++i)
        clips += song["tracks"][i]["clips"].size();

    auto bpm = String ((double) song["bpm"], 2);

    if (bpm.containsChar ('.'))
        bpm = bpm.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");

    const auto count = [] (int n, const String& one) { return String (n) + " " + one + (n == 1 ? "" : "s"); };
    const auto notes = listed (song["notes"]);
    const auto what = count (tracks, "track") + " with " + count (clips, "clip");
    LogicWords w;
    w.line = name + " imported from Logic: " + what + ".";
    w.text = what + " came in at " + bpm + " BPM; volume, pan, plugins, fades and automation did not"
           + (notes.isNotEmpty() ? ", nor the notes on " + notes : String()) + ".\n\nA region that is muted or looped in Logic is heard here, once.";

    if ((bool) song["tempoChanges"])
        w.text << " The tempo changes along the way in Logic: every clip is at its right time, but this song keeps the first tempo, so its bars stop lining up after the change.";

    if (const auto odd = song["meterOdd"].toString(); odd.isNotEmpty())
        w.text << " The song is in " << odd << ", which Live Room can't count: its bars are shown in 4.";

    if ((int) song["alternatives"] > 1)
        w.text << " The project has " << (int) song["alternatives"] << " alternatives: this is "
               << (song["alternative"].toString().isNotEmpty() ? quoted (song["alternative"].toString()) + ", " : String()) << "the one saved last.";

    for (int i = 0; i < song["problems"].size(); ++i)
        w.problems.addIfNotAlreadyThere (logicProblem (song["problems"][i]));

    if (! w.problems.isEmpty())
        w.line << " Not all of it came in.";

    return w;
}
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
    return false;   // (the helper is not built for Windows yet)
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
    bool running = false, gotLast = false, cancelling = false, held = false;
    String stage;
    double overall = 0.0, cancelAt = 0.0;
    var importFacts;
    bool importLaid = false;
    bool logic = false;      // a Logic project: of no song yet, its folder is `staging` and its facts are the song read
    File staging;
    bool ranOut = false;     // the helper has finished; the Original waits to be laid (a take or an export runs in its song)
    std::unique_ptr<HelperProcess> process;

    File media() const      { return (logic ? staging : song).getChildFile ("media"); }
    File folder() const     { return logic ? staging : media().getChildFile (".jobs").getChildFile (base); }
    String originalFile() const   { return base + ".wav"; }
};

MediaJobs::MediaJobs (Host& h)  : host (h), living (std::make_shared<bool> (true))
{
}

MediaJobs::~MediaJobs()
{
    *living = false;
    line.clear();     // (each helper's stdin is closed: it exits; its folder is cleaned away when its song is next opened)
    probes.clear();
}

File MediaJobs::helper() const
{
    if (const auto named = SystemStats::getEnvironmentVariable ("LIVEROOM_MEDIA", {}); named.isNotEmpty() && File::isAbsolutePath (named))
        return File (named).existsAsFile() ? File (named) : File();

    const auto beside = File::getSpecialLocation (File::currentExecutableFile).getSiblingFile ("liveroom-media");
    return beside.existsAsFile() ? beside : File();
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

int64 MediaJobs::headroomBytes() const
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        if (const auto test = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_HEADROOM_MB", {}); test.isNotEmpty())
            return (int64) test.getLargeIntValue() << 20;

    return (int64) 200 << 20;   // (the recorder's: Studio.cpp, headroomBytes)
}

//==============================================================================
// STARTING
/** Utility (the helper's own low priority), or in a test copy LIVEROOM_STUDIO_HELPER_PRIORITY (normal). */
static String priority()
{
    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        if (const auto p = SystemStats::getEnvironmentVariable ("LIVEROOM_STUDIO_HELPER_PRIORITY", {}); p == "normal")
            return p;

    return "utility";
}

bool MediaJobs::startImport (const File& song, double songRate, const File& source, const String& name)
{
    if (helper() == File())
    {
        host.inform ("Importing isn't set up on this Mac. Ask whoever installed Live Room.");
        return false;
    }

    // the Original's name in media/: the song's name, made unique there and among the jobs
    auto clean = File::createLegalFileName (name.trim()).trimCharactersAtStart (".").trim();

    if (clean.isEmpty())
        clean = "Song";

    const auto media = song.getChildFile ("media");
    auto base = clean;

    for (int n = 2; media.getChildFile (base + ".wav").exists() || jobsFolder (song).getChildFile (base).exists(); ++n)
        base = clean + " " + String (n);

    auto job = std::make_unique<Job>();
    job->number = nextNumber++;
    job->song = song;
    job->base = base;
    job->name = name.trim().isNotEmpty() ? name.trim() : clean;
    job->sourceName = source.getFileName();

    auto json = obj();
    put (json, "what", "import");
    put (json, "rate", songRate);
    put (json, "source", source.getFullPathName());
    enqueue (std::move (job), json);
    return true;
}

bool MediaJobs::startLogic (const File& source, double rate)
{
    if (helper() == File())
    {
        host.inform ("Importing isn't set up on this Mac. Ask whoever installed Live Room.");
        return false;
    }

    auto job = std::make_unique<Job>();
    job->number = nextNumber++;
    job->logic = true;
    job->staging = host.stagingFolder().getChildFile (String (job->number)).getNonexistentSibling();
    job->name = job->base = source.getFileNameWithoutExtension();
    job->sourceName = source.getFileName();

    if (File::createLegalFileName (job->base) != job->base || job->base.isEmpty() || job->base.startsWithChar ('.'))
        job->base = "Song";   // (only what the song is called when the project has no name)

    auto json = obj();
    put (json, "what", "logic");
    put (json, "rate", rate);
    put (json, "source", source.getFullPathName());
    enqueue (std::move (job), json);
    return true;
}

/** What every job's job.json has, its folders made, and the job last in line. */
void MediaJobs::enqueue (std::unique_ptr<Job> job, var json)
{
    auto& added = *job;
    line.push_back (std::move (job));
    put (json, "job", 1);
    put (json, "name", added.base);
    put (json, "media", added.media().getFullPathName());
    put (json, "headroomMB", (double) headroomBytes() / 1048576.0);
    put (json, "priority", priority());
    added.media().createDirectory();
    added.folder().createDirectory();
    writeJson (added.folder().getChildFile ("job.json"), json);
    writeAppFile (added);
    host.jobsChanged();
    tick();
}

void MediaJobs::writeAppFile (const Job& job) const
{
    if (job.logic || ! job.folder().isDirectory())   // (a Logic project is never carried on with after a quit)
        return;

    auto app = obj();
    put (app, "name", job.name);
    put (app, "sourceName", job.sourceName);
    put (app, "import", true);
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
    job.held = false;

    const auto ok = job.process->start (helper(), { "run", job.folder().getFullPathName(), "--fresh" }, job.folder().getChildFile ("helper-err.txt"),
                                        [this, number, find, living_] (const String& l) { if (*living_) if (auto* j = find (number)) onLine (*j, l); },
                                        [this, number, find, living_] (int status) { if (*living_) if (auto* j = find (number)) onExit (*j, status); });

    if (! ok)
    {
        host.inform ("Importing isn't set up on this Mac. Ask whoever installed Live Room.");
        drop (job, true);
        return;
    }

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

        if (job.importFacts.isVoid())
            job.importFacts = said[job.logic ? "song" : "original"];

        read (job);
        return;
    }

    if (said.hasProperty ("error"))
    {
        job.gotLast = true;
        failed (job, said["error"].toString(), said);
        return;
    }

    if (said["event"].toString() == "stageDone" && said["stage"].toString() == "import")
    {
        job.importFacts = journalFacts (job.folder(), "import");
        writeAppFile (job);
    }
    else if (said.hasProperty ("overall"))
    {
        job.stage = said["stage"].toString();
        job.overall = jmax (job.overall, (double) said["overall"]);
    }

    host.jobsChanged();
}

void MediaJobs::onExit (Job& job, int status)
{
    if (job.gotLast)
        return;

    // No last line: the helper crashed or was killed.
    ignoreUnused (status);

    if (job.logic && ! job.cancelling)
    {
        const auto text = "Reading " + job.sourceName + " stopped. Nothing was changed. Import it again.";
        host.inform (text);
        host.report ("Nothing was imported", text);
        drop (job, true);
        return;
    }

    if (job.cancelling)
    {
        host.inform ("Import cancelled. Nothing was changed.");
        job.media().getChildFile (job.originalFile()).deleteFile();   // (half a file, if it got that far: the helper writes
        job.media().getChildFile (job.originalFile() + ".tmp").deleteFile();   //  to <name>.wav.tmp and renames it when whole)
        drop (job, true);
        return;
    }

    if (job.importFacts.isObject())   // (it had read the whole file: that is laid as if it had said so)
    {
        read (job);
        return;
    }

    host.inform ("Can't open " + job.sourceName + ": reading it stopped. Import it again.");
    job.media().getChildFile (job.originalFile()).deleteFile();   // (half a file, if it got that far: the helper writes
    job.media().getChildFile (job.originalFile() + ".tmp").deleteFile();   //  to <name>.wav.tmp and renames it when whole)
    drop (job, true);
}

void MediaJobs::layImportOf (Job& job)
{
    if (job.importLaid || ! job.importFacts.isObject())
        return;

    if (const auto id = host.layImport (job.song, job.importFacts, job.name, job.sourceName); id != 0)
    {
        job.importLaid = true;
        writeAppFile (job);
        host.inform (job.name + " imported. You can play along to it now.");
    }
}

/** The song of a Logic project, and what is said of it. False: a take or an export runs, so it waits. */
bool MediaJobs::layLogicOf (Job& job)
{
    File song;

    switch (host.layLogic (job.folder(), job.importFacts, song))
    {
        case Host::Laid::later:
            return false;

        case Host::Laid::no:
            host.inform ("A song for " + job.name + " could not be made. Is the disk full?");
            return true;

        case Host::Laid::yes:
            break;
    }

    const auto name = song.getFileName();
    auto words = logicCameIn (name, job.importFacts);
    constexpr int mostShown = 6;

    if (! words.problems.isEmpty())
    {
        words.text << "\n\nLook at these:";

        for (int i = 0; i < jmin (mostShown, words.problems.size()); ++i)
            words.text << "\n- " << words.problems[i];

        if (words.problems.size() > mostShown)   // (every one of them is named somewhere)
        {
            const auto list = song.getChildFile ("Logic import.txt");
            const auto kept = list.replaceWithText (words.text.upToLastOccurrenceOf ("Look at these:", true, false) + "\n- " + words.problems.joinIntoString ("\n- ") + "\n");
            words.text << "\n- and " << words.problems.size() - mostShown << " more"
                       << (kept ? ", all in " + list.getFileName() + " (File > Show song files in Finder)." : String ("."));
        }
    }

    host.inform (words.line);
    host.report (name + " imported", words.text);
    return true;
}

/** The helper has read the file: the Original into its song now, after the take or export, or when the song is opened. */
void MediaJobs::read (Job& job)
{
    if (job.logic)
    {
        if (layLogicOf (job))
        {
            drop (job, true);
            return;
        }

        job.ranOut = true;   // (tick makes the song when the take or export ends)
        job.running = false;
        retire (job);
        host.jobsChanged();
        return;
    }

    layImportOf (job);

    if (job.importLaid)
    {
        drop (job, true);
        return;
    }

    if (job.song == host.openSong())   // (a take or an export runs: tick lays it when it ends)
    {
        job.ranOut = true;
        job.running = false;
        retire (job);
        writeAppFile (job);
        host.jobsChanged();
        return;
    }

    // another song is open: laid when it is opened (cleanLeftovers), from app.json
    host.inform (job.name + " is imported. It is added when you open " + host.songName (job.song) + ".");
    drop (job, false);
}

void MediaJobs::retire (Job& job)
{
    if (job.process != nullptr)   // (not inside its own call: it goes once this call has returned)
        MessageManager::callAsync ([gone = std::shared_ptr<HelperProcess> (std::move (job.process))] {});
}

void MediaJobs::failed (Job& job, const String& code, const var& said)
{
    const auto file = job.sourceName.isNotEmpty() ? job.sourceName : job.name;

    if (const auto why = job.logic ? logicRefused (code, file, said) : String(); why.isNotEmpty())
    {
        host.inform (why);
        host.report ("Nothing was imported", why);
        drop (job, true);
        return;
    }

    if (code == "cancelled")         host.inform ("Import cancelled. Nothing was changed.");
    else if (code == "unreadable")   host.inform ("Can't open " + file + ": not a sound file Live Room can read. WAV, AIFF, FLAC, MP3 or M4A work.");
    else if (code == "protected")    host.inform ("Can't open " + file + ": it is copy-protected.");
    else if (code == "tooLong")      host.inform ("Can't import " + file + ": Live Room takes songs up to 60 minutes.");
    else if (code == "noSpace")      host.inform ("Can't import " + file + ": the disk is full.");
    else                             host.inform ("Importing " + file + " stopped. Import it again.");

    job.media().getChildFile (job.originalFile()).deleteFile();   // (half a file, if it got that far: the helper writes
    job.media().getChildFile (job.originalFile() + ".tmp").deleteFile();   //  to <name>.wav.tmp and renames it when whole)
    drop (job, true);
}

/** The job leaves the line: its folder goes with it, or stays for its song to be opened (then the Original is laid). */
void MediaJobs::drop (Job& job, bool removeFolder)
{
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

    host.jobsChanged();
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

Importing MediaJobs::stateOf (const Job& j, size_t place) const
{
    Importing s;
    s.name = j.name;
    s.sourceName = j.sourceName;
    s.song = host.songName (j.song);
    s.percent = j.ranOut ? 100.0 : j.overall * 100.0;
    s.readDone = j.ranOut;
    s.inOpenSong = ! j.logic && j.song == host.openSong();
    s.importId = s.inOpenSong ? host.importIdOf (j.song, j.originalFile()) : 0;

    if (j.ranOut)
        s.state = Importing::State::takeQueued;
    else if (! j.running)
    {
        s.state = host.takeGoing() ? Importing::State::takeQueued : Importing::State::queued;

        if (place > 0)
            s.ahead = line[0]->logic || line[0]->song == j.song ? line[0]->name : host.songName (line[0]->song);
    }
    else
        s.state = j.held ? Importing::State::held : Importing::State::reading;

    return s;
}

Importing MediaJobs::now() const
{
    return line.empty() ? Importing() : stateOf (*line[0], 0);
}

ImportingWords ImportingWords::of (const Importing& s)
{
    using S = Importing::State;
    const String dot = String::fromUTF8 (" \xc2\xb7 ");
    const auto percent = String (jlimit (0, 100, roundToInt (s.percent))) + " %";
    const auto file = s.sourceName.isNotEmpty() ? s.sourceName : s.name;
    ImportingWords w;
    w.actions = { "Cancel" };

    switch (s.state)
    {
        case S::none:        w.actions.clear(); break;
        case S::reading:     w.text = "Reading " + file + "..."; break;
        case S::queued:      w.text = s.ahead.isNotEmpty() ? "Waiting: " + s.ahead + " first" : "Importing " + file + " starts in a moment"; break;
        case S::takeQueued:
            if (s.readDone)  { w.text = s.name + " is added when the take ends"; w.actions.clear(); }
            else             w.text = "Importing starts when the take ends";
            break;
        case S::held:        w.dim = true; w.text = "Paused for the take" + dot + percent; w.actions.clear(); break;
    }

    return w;
}

//==============================================================================
// CANCEL
bool MediaJobs::cancel()
{
    Job* job = nullptr;

    for (auto& j : line)
        if (! j->ranOut)
        {
            job = j.get();
            break;
        }

    if (job == nullptr)
        return false;

    if (! job->running)
    {
        host.inform ("Import cancelled. Nothing was changed.");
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

//==============================================================================
// A TAKE HOLDS THE HELPER: stopped outright (SIGSTOP) from before the count-in to the end of the take
void MediaJobs::holdNow()
{
    for (auto& j : line)
        if (j->running && j->process != nullptr && ! j->cancelling)
        {
            j->process->stopNow();
            j->held = true;
        }
}

void MediaJobs::tick()
{
    // what waits to be laid: an Original read during a take or an export
    for (auto& j : line)
        if (j->ranOut && j->logic && layLogicOf (*j))
        {
            drop (*j, true);
            return;
        }

    for (auto& j : line)
        if (j->ranOut && ! j->logic && j->song == host.openSong())
        {
            layImportOf (*j);

            if (j->importLaid)
            {
                drop (*j, true);
                return;
            }
        }

    // one read while its song was open, whose song is no longer open: its facts are in app.json, laid when it is opened again
    for (auto& j : line)
        if (j->ranOut && ! j->logic && j->song != host.openSong())
        {
            drop (*j, false);
            return;
        }

    // a cancel the helper did not answer within two seconds: killed by its process id
    for (auto& j : line)
        if (j->cancelling && j->process != nullptr && nowSeconds() - j->cancelAt > 2.0)
            j->process->kill();

    // the first in line that has work to do runs
    Job* first = nullptr;

    for (auto& j : line)
        if (! j->ranOut)
        {
            first = j.get();
            break;
        }

    if (first == nullptr)
        return;

    if (! first->running)
    {
        if (! host.takeGoing())   // (asked for during a take: it starts when the take ends)
            run (*first);

        return;
    }

    if (first->process == nullptr || first->cancelling)
        return;

    if (host.takeGoing() != first->held)
    {
        if (host.takeGoing())   first->process->stopNow();
        else                    first->process->goOn();

        first->held = host.takeGoing();
        host.jobsChanged();
    }
}

//==============================================================================
// A SONG OPENED
void MediaJobs::songOpened()
{
    // a Logic project's folder that a quit or a crash left: nothing was made of it
    if (std::none_of (line.begin(), line.end(), [] (const auto& j) { return j->logic; }))
        host.stagingFolder().deleteRecursively();

    cleanLeftovers();
}

void MediaJobs::cleanLeftovers()
{
    const auto song = host.openSong();

    if (song == File() || ! jobsFolder (song).isDirectory())
        return;

    auto folders = jobsFolder (song).findChildFiles (File::findDirectories, false);
    folders.sort();

    for (auto& folder : folders)
    {
        const auto base = folder.getFileName();
        const auto originalFile = base + ".wav";
        auto running = false;

        for (auto& j : line)
            running = running || (j->song == song && j->originalFile() == originalFile);

        if (running)
            continue;

        // read while the song was not open: the Original is laid now (also one an older version read and was to separate)
        const auto app = readJson (folder.getChildFile ("app.json"));

        if (app.isObject() && (bool) app["import"] && ! (bool) app["importLaid"] && app["importFacts"].isObject()
            && host.importIdOf (song, originalFile) == 0
            && host.layImport (song, app["importFacts"], app["name"].toString(), app["sourceName"].toString()) == 0)
            continue;   // (read whole, and it could not be laid now: the file and the folder stay, for the next time it opens)

        // What it was writing, and a whole Original that nothing in the song plays: no IMPORT names it and no clip
        // plays it (the name was free when the job began, so such a file is the job's own).
        const auto media = folder.getParentDirectory().getParentDirectory();
        media.getChildFile (originalFile + ".tmp").deleteFile();

        if (host.importIdOf (song, originalFile) == 0 && ! host.clipPlays (song, originalFile))
            media.getChildFile (originalFile).deleteFile();

        folder.deleteRecursively();   // (never run again: a job a quit or a crash cut short, or one that asked for a separation)
    }
}

//==============================================================================
var MediaJobs::describe() const
{
    Array<var> jobs;

    for (size_t i = 0; i < line.size(); ++i)
    {
        const auto& j = *line[i];
        const auto s = stateOf (j, i);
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
        put (o, "importLaid", j.importLaid);
        jobs.add (o);
    }

    auto all = obj();
    put (all, "jobs", jobs);
    put (all, "helper", helper().getFullPathName());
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
