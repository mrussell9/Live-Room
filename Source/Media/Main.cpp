#include "Media.h"

#include <iostream>

/*  liveroom-media's command line, job.json and the import. What the program is: Media.h.

        liveroom-media run <job folder> [--fresh] [--no-stdin]
        liveroom-media probe <file>
        liveroom-media version

    job.json (written by the app into a folder of the job's own, <song>/media/.jobs/<import id>/):

        { "job": 1,
          "what": "import",                 the only job there is (a job for anything else is refused: "internal")
          "name": "Song name",              the Original becomes <media>/<name>.wav
          "media": "/.../<song>/media",     where it goes
          "rate": 48000,                    the song's rate
          "source": "/.../file.mp3",        the file to read (never changed, its path never written anywhere)
          "limits": { "importMinutes": 60 },
          "headroomMB": 200,                free disk space to leave alone (the recorder's)
          "priority": "utility" }           or "normal"

    liveroom-media probe <file>  says what the file is, from its header, in one line and ends: {"rate", "channels",
    "frames", "seconds"} or {"error": "unreadable" | "protected"}. The app asks before it offers to import a file, so
    that it never opens a stranger's file itself.

    Exit status: 0 with {"result":"ok"}; 1 with {"error":...}; 2 for a command line it cannot read; 3 when stdin
    ended (the app has gone), with no last line.

    --fresh forgets what an earlier run of the same job left in its folder (the app always asks for it).
*/
namespace media
{
namespace
{
struct Job
{
    File folder, source, media;
    String what, name, priority;
    bool fresh = false;
    double rate = 0.0, importMinutes = 60.0;
    int64 headroomBytes = 200ll << 20;
    Journal journal;
    Progress progress;

    File original() const { return media.getChildFile (name + ".wav"); }
};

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
}

void readJob (Job& job, const File& folder, bool fresh)
{
    job.folder = folder;
    job.fresh = fresh;
    const auto json = juce::JSON::parse (folder.getChildFile ("job.json").loadFileAsString());

    if (! json.isObject())
        fail ("internal", "no job.json that can be read in " + folder.getFullPathName());

    job.what = json["what"].toString();
    job.name = json["name"].toString();
    job.media = File::createFileWithoutCheckingPath (json["media"].toString());
    job.rate = (double) json["rate"];
    job.source = File::createFileWithoutCheckingPath (json["source"].toString());
    job.priority = json.getProperty ("priority", "utility").toString();

    if (json["limits"].isObject())
        job.importMinutes = (double) json["limits"].getProperty ("importMinutes", job.importMinutes);

    job.headroomBytes = (int64) ((double) json.getProperty ("headroomMB", 200.0) * 1048576.0);

    if ((int) json["job"] != 1 || job.what != "import")
        fail ("internal", "job.json is for another helper (\"job\" must be 1, \"what\" import)");

    if (job.name.isEmpty() || job.name.containsAnyOf ("/\\:") || job.name.startsWithChar ('.')
         || ! File::isAbsolutePath (json["media"].toString()) || ! job.media.isDirectory()
         || job.rate < 8000.0 || job.rate > 384000.0 || ! File::isAbsolutePath (json["source"].toString()))
        fail ("internal", "job.json lacks a usable name, media folder, rate or source");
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

    if (! job.journal.has ("import"))
    {
        // What is asked, against what there is: the length and the disk.
        auto source = openSource (job);
        const auto seconds = (double) source->frames / source->rate;
        const auto frames = framesAtSongRate (job, *source);
        const auto channels = juce::jmin (2, source->channels);

        if (seconds > job.importMinutes * 60.0)
            fail ("tooLong", "import", { { "what", "import" }, { "seconds", seconds }, { "limitSeconds", job.importMinutes * 60.0 } });

        const auto need = frames * channels * (int64) sizeof (float);
        const auto free = job.media.getBytesFreeOnVolume();

        if (need > 0 && free - job.headroomBytes < need)
            fail ("noSpace", "needs " + String (need) + " bytes free beside the recorder's own; there are " + String (free),
                  { { "needBytes", need + job.headroomBytes }, { "freeBytes", free } });

        job.progress.plan ({ { "import", 1.0 } }, 0);
        sayLine (object ({ { "event", "started" }, { "helper", helperVersion }, { "stages", var (StringArray { "import" }) },
                           { "from", "import" } }));

        const auto began = juce::Time::getMillisecondCounterHiRes();
        job.progress.begin ("import");
        auto facts = importStage (job, *source);
        source.reset();
        set (facts, "seconds", (juce::Time::getMillisecondCounterHiRes() - began) / 1000.0);
        job.journal.add ("import", facts);
        job.progress.end();
    }

    auto result = object ({ { "result", "ok" }, { "what", job.what } });
    set (result, "original", job.journal.facts ("import"));
    set (result, "stages", object ({ { "import", object ({ { "seconds", job.journal.facts ("import")["seconds"] } }) } }));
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
        media::sayLine (media::object ({ { "helper", media::helperVersion } }));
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
