#include "Media.h"

#include <iostream>

/*  liveroom-media's command line, job.json and the import stage. What the program is: Media.h.

        liveroom-media run <job folder> [--fresh] [--no-stdin]
        liveroom-media version

    job.json (written by the app into a folder of the job's own, <song>/media/.jobs/<import id>/):

        { "job": 1,
          "what": "import" | "split" | "import+split",
          "name": "Song name",              the Original becomes <media>/<name>.wav, parts <name> - Kick.wav ...
          "media": "/.../<song>/media",     where results go
          "rate": 48000,                    the song's rate
          "source": "/.../file.mp3",        import: the file to read (never changed, its path never written anywhere)
          "pack": "/.../Models/<pack id>",  split: the model pack
          "limits": { "importMinutes": 60, "splitMinutes": 20 },
          "headroomMB": 200,                free disk space to leave alone (the recorder's)
          "memoryMB": 4096,                 the helper's own ceiling
          "needFreeMB": 6000,               what the system must still have to give before a model is started
          "priority": "utility",            or "normal"
          "parts": { "vocals": true, "leadApart": true, "drums": true, "kitApart": true,
                     "bass": true, "guitar": true, "keys": true } }
                                            split: the parts wanted (absent: all). A part not wanted stays in Other;
                                            leadApart / kitApart false: one Vocals / one Drums part

    liveroom-media probe <file>  says what the file is, from its header, in one line and ends: {"rate", "channels",
    "frames", "seconds"} or {"error": "unreadable" | "protected"}. The app asks before it offers to import a file, so
    that it never opens a stranger's file itself.

    "split" alone separates an Original that is already in the media folder (imported earlier).

    Exit status: 0 with {"result":"ok"}; 1 with {"error":...}; 2 for a command line it cannot read; 3 when stdin
    ended (the app has gone), with no last line.

    --fresh forgets what an earlier run of the same job finished ("Start again"); without it a job folder that holds
    a journal is carried on from its first unfinished stage ("Carry on").
*/
namespace media
{
namespace
{
/** The helper's own files in a job folder: only these are ever removed from it. */
bool isOurs (const File& file, bool alsoJob)
{
    const auto name = file.getFileName();
    return name == "journal.jsonl" || name.endsWith (".tmp") || name.endsWith (".f32")
        || (name.startsWith ("leaf-") && name.endsWith (".wav")) || (alsoJob && name == "job.json");
}

void emptyJobFolder (const Job& job, bool wholeFolder)
{
    for (auto& entry : juce::RangedDirectoryIterator (job.folder, false, "*", File::findFiles))
        if (isOurs (entry.getFile(), wholeFolder))
            entry.getFile().deleteFile();

    if (wholeFolder)
        job.folder.deleteFile();   // (only if nothing else is in it)
}

void removeTemps (const Job& job)
{
    for (auto& entry : juce::RangedDirectoryIterator (job.folder, false, "*.tmp", File::findFiles))
        entry.getFile().deleteFile();

    tempOf (job.original()).deleteFile();
    tempOf (job.manifest()).deleteFile();
}

void readJob (Job& job, const File& folder, bool fresh)
{
    job.folder = folder;
    job.fresh = fresh;
    const auto json = juce::JSON::parse (folder.getChildFile ("job.json").loadFileAsString());

    if (! json.isObject())
        fail ("internal", "no job.json that can be read in " + folder.getFullPathName());

    job.what = json["what"].toString();
    job.doImport = job.what == "import" || job.what == "import+split";
    job.doSplit = job.what == "split" || job.what == "import+split";
    job.name = json["name"].toString();
    job.media = File::createFileWithoutCheckingPath (json["media"].toString());
    job.rate = (double) json["rate"];
    job.source = File::createFileWithoutCheckingPath (json["source"].toString());
    job.packFolder = File::createFileWithoutCheckingPath (json["pack"].toString());
    job.priority = json.getProperty ("priority", "utility").toString();

    if (const auto parts = json["parts"]; parts.isObject())
    {
        job.vocals = (bool) parts.getProperty ("vocals", true);
        job.leadApart = (bool) parts.getProperty ("leadApart", true);
        job.drums = (bool) parts.getProperty ("drums", true);
        job.kitApart = (bool) parts.getProperty ("kitApart", true);
        job.bass = (bool) parts.getProperty ("bass", true);
        job.guitar = (bool) parts.getProperty ("guitar", true);
        job.keys = (bool) parts.getProperty ("keys", true);
    }

    if (json["limits"].isObject())
    {
        job.importMinutes = (double) json["limits"].getProperty ("importMinutes", job.importMinutes);
        job.splitMinutes = (double) json["limits"].getProperty ("splitMinutes", job.splitMinutes);
    }

    job.headroomBytes = (int64) ((double) json.getProperty ("headroomMB", 200.0) * 1048576.0);
    job.memoryBytes = (int64) ((double) json.getProperty ("memoryMB", 4096.0) * 1048576.0);
    job.needFreeBytes = (int64) ((double) json.getProperty ("needFreeMB", 6000.0) * 1048576.0);

    if ((int) json["job"] != 1 || ! (job.doImport || job.doSplit))
        fail ("internal", "job.json is for another helper (\"job\" must be 1, \"what\" import, split or import+split)");

    if (job.name.isEmpty() || job.name.containsAnyOf ("/\\:") || job.name.startsWithChar ('.')
         || ! File::isAbsolutePath (json["media"].toString()) || ! job.media.isDirectory()
         || job.rate < 8000.0 || job.rate > 384000.0
         || (job.doImport && ! File::isAbsolutePath (json["source"].toString()))
         || (job.doSplit && ! File::isAbsolutePath (json["pack"].toString())))
        fail ("internal", "job.json lacks a usable name, media folder, rate, source or pack");
}

//==============================================================================
/** The file to import, opened: Fail "protected" or "unreadable" if nothing can read it. */
std::unique_ptr<Source> openSource (const Job& job)
{
    if (auto source = openSoundFile (job.source))
        return source;

    if (job.source.existsAsFile() && looksProtected (job.source))
        fail ("protected", job.source.getFileName() + " is protected: it can only be played by the program it was bought for");

    fail ("unreadable", job.source.existsAsFile() ? job.source.getFileName() + " is not a sound file this computer can read, or holds no sound"
                                                  : "there is no file " + job.source.getFileName());
}

int64 framesAtSongRate (const Job& job, const Source& source)
{
    return std::abs (source.rate - job.rate) < 1.0e-9 ? source.frames
                                                      : juce::jmax ((int64) 1, (int64) std::llround ((double) source.frames * job.rate / source.rate));
}

/** The import: the file decoded, brought to the song's rate if it has another, and written as the Original, 32-bit
    float, measured on the way (the sound itself is never changed: no gain, no trimming, no normalising). */
var importStage (Job& job, Source& source)
{
    const auto channels = juce::jmin (2, source.channels);
    const auto frames = framesAtSongRate (job, source);
    auto sink = makeWav (job.original(), channels, job.rate);
    Meter meter (job.rate, channels);
    juce::AudioBuffer<float> all (source.channels, 16384);
    int64 at = 0;

    platform::convertRate (source.rate, job.rate, channels, frames,
                           [&] (float* const* dest, int want)
                           {
                               Control::get().checkpoint();
                               const auto count = (int) juce::jmin ((int64) want, (int64) all.getNumSamples(), source.frames - at);

                               if (count <= 0)
                                   return 0;

                               source.read (at, all.getArrayOfWritePointers(), count);

                               for (int c = 0; c < channels; ++c)
                                   juce::FloatVectorOperations::copy (dest[c], all.getReadPointer (c), count);

                               at += count;
                               job.progress.update (0.9 * (double) at / (double) source.frames);
                               return count;
                           },
                           [&] (const float* const* data, int count)
                           {
                               sink->write (data, count);
                               meter.add (data, count);
                           });
    sink->finish();

    auto facts = meter.result();
    set (facts, "file", job.original().getFileName());
    set (facts, "rate", job.rate);
    set (facts, "channels", channels);
    set (facts, "samples", frames);
    set (facts, "bytes", job.original().getSize());
    set (facts, "sha256", platform::sha256OfFile (job.original()));
    set (facts, "sourceName", job.source.getFileName());   // (its own name, never its path)
    set (facts, "sourceRate", source.rate);
    set (facts, "sourceChannels", source.channels);
    set (facts, "sourceSamples", source.frames);
    return facts;
}

//==============================================================================
var runJob (Job& job)
{
    if (job.fresh)
        emptyJobFolder (job, false);

    removeTemps (job);
    job.journal.open (job.folder.getChildFile ("journal.jsonl"));

    Pack pack;
    StringArray order;

    if (job.doImport)
        order.add ("import");

    if (job.doSplit)
    {
        pack = readPack (job.packFolder);   // (before anything is done: a job whose models are missing imports nothing)
        order.addArray (splitStages (pack));

        // (a part not wanted: the stage that would split it is not run)
        if (! (job.vocals && job.leadApart))
            order.removeString ("lead");

        if (! (job.drums && job.kitApart))
            order.removeString ("kit");

        // What an earlier run made with another pack, or for other parts, is not carried on with this one.
        if (job.journal.has ("prepare") && job.journal.facts ("prepare")["pack"].toString() != jobMark (job, pack))
        {
            job.journal.forgetFrom ("prepare", order);

            for (auto& entry : juce::RangedDirectoryIterator (job.folder, false, "*", File::findFiles))
                if (isOurs (entry.getFile(), false) && entry.getFile().getFileName() != "journal.jsonl")
                    entry.getFile().deleteFile();
        }
    }

    const auto first = firstUnfinished (job, order);
    const auto importing = job.doImport && first == 0;
    std::unique_ptr<Source> source;

    // What is asked, against what there is: the length, the disk, the memory. A job that is carried on was let
    // through these before; only the disk and the memory are looked at again.
    {
        double seconds = 0.0;
        int64 frames = 0;
        int channels = 2;

        if (importing)
        {
            source = openSource (job);
            seconds = (double) source->frames / source->rate;
            frames = framesAtSongRate (job, *source);
            channels = juce::jmin (2, source->channels);

            if (seconds > job.importMinutes * 60.0)
                fail ("tooLong", "import", { { "what", "import" }, { "seconds", seconds }, { "limitSeconds", job.importMinutes * 60.0 } });
        }
        else if (auto original = openSoundFile (job.original()))
        {
            seconds = (double) original->frames / original->rate;
            frames = original->frames;
            channels = original->channels;
        }
        else if (first < order.size())
        {
            fail ("unreadable", "the Original cannot be read: " + job.original().getFileName());
        }

        if (job.doSplit && first < order.size())
        {
            if (seconds > job.splitMinutes * 60.0)
                fail ("tooLong", "split", { { "what", "split" }, { "seconds", seconds }, { "limitSeconds", job.splitMinutes * 60.0 } });

            if (pack.engine == "mlx" && first < order.indexOf ("finish"))
            {
                const auto level = platform::memoryPressureLevel();
                const auto available = platform::availableMemoryBytes();

                if (level != 1 || available < job.needFreeBytes)
                    fail ("outOfMemory", level != 1 ? "the system is short of memory" : "the system has too little memory to give",
                          { { "availableMB", (double) available / 1048576.0 }, { "needMB", (double) job.needFreeBytes / 1048576.0 } });
            }
        }

        int64 need = importing ? frames * channels * (int64) sizeof (float) : 0;

        if (job.doSplit && first < order.size())
        {
            need += splitBytes (job, frames, channels);

            for (auto& entry : juce::RangedDirectoryIterator (job.folder, false, "*", File::findFiles))   // (what an earlier run has written already)
                need -= entry.getFileSize();
        }

        const auto free = job.media.getBytesFreeOnVolume();

        if (need > 0 && free - job.headroomBytes < need)
            fail ("noSpace", "needs " + String (need) + " bytes free beside the recorder's own; there are " + String (free),
                  { { "needBytes", need + job.headroomBytes }, { "freeBytes", free } });
    }

    {
        std::vector<std::pair<String, double>> weights;

        for (auto& stage : order)
            weights.push_back ({ stage, stageWeight (stage) });

        job.progress.plan (weights, first);
    }

    sayLine (object ({ { "event", "started" }, { "helper", helperVersion }, { "stages", var (order) },
                       { "from", first < order.size() ? var (order[first]) : var() } }));

    if (importing)
    {
        const auto began = juce::Time::getMillisecondCounterHiRes();
        job.progress.begin ("import");
        auto facts = importStage (job, *source);
        source.reset();
        set (facts, "seconds", (juce::Time::getMillisecondCounterHiRes() - began) / 1000.0);
        job.journal.add ("import", facts);
        job.progress.end();
    }

    auto result = object ({ { "result", "ok" }, { "what", job.what } });

    if (job.doSplit)
    {
        const auto made = runSplit (job, pack, order, first);
        set (result, "original", job.journal.facts ("prepare")["original"]);
        set (result, "manifest", made["manifest"]);
        set (result, "parts", made["parts"]);
    }
    else
    {
        set (result, "original", job.journal.facts ("import"));
    }

    auto stages = object ({});

    for (auto& stage : order)
    {
        const auto facts = job.journal.facts (stage);
        auto told = object ({ { "seconds", facts["seconds"] } });

        for (auto* name : { "chunk", "chunks", "engine", "peakMemoryMB" })
            if (facts.hasProperty (name))
                set (told, name, facts[name]);

        set (stages, stage, told);
    }

    set (result, "stages", stages);
    set (result, "seconds", job.progress.secondsRunning());
    set (result, "peakMemoryMB", (double) platform::peakFootprintBytes() / 1048576.0);
    return result;
}

int run (const File& folder, bool fresh, bool listen)
{
    Job job;
    auto sayError = [] (const String& code, const String& detail, const juce::NamedValueSet& more)
    {
        auto line = object ({ { "error", code }, { "detail", detail } });

        for (auto& value : more)
            set (line, value.name.toString(), value.value);

        sayLine (line);
        return 1;
    };

    try
    {
        readJob (job, folder, fresh);

        if (listen)
            Control::get().listen();

        platform::watchMemoryPressure (Control::get().memoryLevel);

        if (job.priority != "normal")
            platform::lowPriority();

        const auto result = runJob (job);
        emptyJobFolder (job, true);   // (finished: the job folder goes, as appendix A 2 says)
        sayLine (result);
        return 0;
    }
    catch (const Fail& f)
    {
        if (f.code == "cancelled" && job.folder != File())
        {
            // Cancel keeps the Original if it was whole, and nothing else: no job folder, no half-written file.
            removeTemps (job);
            emptyJobFolder (job, true);
        }

        return sayError (f.code, f.detail, f.more);
    }
    catch (const std::bad_alloc&)
    {
        return sayError ("outOfMemory", "the helper could not get the memory it asked for", {});
    }
    catch (const std::exception& e)
    {
        return sayError ("internal", e.what(), {});
    }
}
}
}

int main (int argc, char** argv)
{
    juce::StringArray args;

    for (int i = 1; i < argc; ++i)
        args.add (juce::String::fromUTF8 (argv[i]));

    if (args.size() >= 1 && args[0] == "version")
    {
        media::sayLine (media::object ({ { "helper", media::helperVersion }, { "mlx", media::mlxVersion() } }));
        return 0;
    }

    if (args.size() >= 2 && args[0] == "probe")
    {
        const auto file = juce::File::getCurrentWorkingDirectory().getChildFile (args[1]);

        try
        {
            if (auto source = media::openSoundFile (file); source != nullptr && source->frames > 0 && source->rate > 0.0)
            {
                media::sayLine (media::object ({ { "rate", source->rate }, { "channels", source->channels }, { "frames", source->frames },
                                                 { "seconds", (double) source->frames / source->rate } }));
                return 0;
            }
        }
        catch (...) {}

        media::sayLine (media::object ({ { "error", file.existsAsFile() && media::looksProtected (file) ? "protected" : "unreadable" } }));
        return 1;
    }

    if (args.size() >= 2 && args[0] == "run")
    {
        const auto folder = juce::File::getCurrentWorkingDirectory().getChildFile (args[1]);
        return media::run (folder, args.contains ("--fresh"), ! args.contains ("--no-stdin"));
    }

    std::cerr << "liveroom-media run <job folder> [--fresh] [--no-stdin]\n"
                 "liveroom-media probe <sound file>\n"
                 "liveroom-media version\n"
                 "Reads <job folder>/job.json and writes one JSON object a line to stdout (Source/Media/Media.h).\n"
                 "Told on stdin: pause, resume, cancel; the end of stdin ends it (--no-stdin: run by hand).\n";
    return 2;
}
