#include "LogicImport.h"
#include "Archive.h"
#include "LogicProject.h"

#include <set>

namespace media
{
namespace
{
constexpr int64 mostProjectBytes = 512ll << 20, mostPlistBytes = 16ll << 20;
constexpr double mostSeconds = 24.0 * 3600.0;   // (a song's: a position past this is a damaged one)

String baseName (const String& path)   { return path.fromLastOccurrenceOf ("/", false, false); }

/** For comparing names: a Mac's zip and Logic write the same accented letter in different ways. */
String asCompared (const String& name)
{
   #if JUCE_MAC
    return name.convertToPrecomposedUnicode().toLowerCase();
   #else
    return name.toLowerCase();
   #endif
}

/** Never looked at: what the Mac's own zips add, and Logic's older saves and undo files. */
bool passedOver (const String& path)
{
    for (const auto& part : StringArray::fromTokens (path, "/", {}))
        if (part == "__MACOSX" || part.startsWith ("._") || part.startsWithIgnoreCase ("Project File Backups") || part.startsWithIgnoreCase ("Undo Data"))
            return true;

    return false;
}

struct Version { String root, folder; int number = 0; const Archive::Entry* data = nullptr; };   // <root>/Alternatives/<number>

const Archive::Entry* entryAt (const Archive& archive, const String& path)
{
    for (const auto& e : archive.entries)
        if (e.path == path)
            return &e;

    return nullptr;
}

var plistAt (const Archive& archive, const String& path)
{
    const auto* e = entryAt (archive, path);

    if (e == nullptr)
        return {};

    try
    {
        const auto data = readWhole (archive, *e, mostPlistBytes);
        return platform::propertyList (data.getData(), data.getSize());
    }
    catch (const Fail& f)
    {
        if (f.code != "damaged")
            throw;

        return {};   // (what it would have said is found elsewhere, or done without)
    }
}

String projectName (const String& root)
{
    const auto name = baseName (root);
    return name.endsWithIgnoreCase (".logicx") ? name.dropLastCharacters (7) : name;
}

std::unique_ptr<Archive> open (const File& source)
{
    if (! source.isDirectory())
        return openZip (source);

    if (source.getChildFile ("Alternatives").isDirectory())
        return openFolder (source, source.getSiblingFile ("Audio Files"));   // (a project saved as a folder keeps them beside it)

    // an ordinary folder: the one project in it
    StringArray names;
    File only;

    for (const auto& found : juce::RangedDirectoryIterator (source, false, "*.logicx", File::findDirectories))
    {
        only = found.getFile();
        names.add (only.getFileNameWithoutExtension());
    }

    names.sortNatural();

    if (names.size() > 1)
        fail ("manyProjects", "several projects", { { "names", var (names) } });

    if (names.isEmpty())
        fail ("notLogic", "no project in the folder");

    return openFolder (only, source.getChildFile ("Audio Files"));
}

/** The project's version to read: the one saved last. */
Version choose (const Archive& archive, int& howMany)
{
    std::vector<Version> all;
    StringArray roots;

    for (const auto& e : archive.entries)
    {
        if (! e.path.endsWith ("/ProjectData") || passedOver (e.path))
            continue;

        Version v;
        v.folder = e.path.upToLastOccurrenceOf ("/", false, false);
        const auto number = baseName (v.folder);
        const auto above = v.folder.upToLastOccurrenceOf ("/", false, false);

        if (number.isEmpty() || ! number.containsOnly ("0123456789") || baseName (above) != "Alternatives")
            continue;

        v.root = above.containsChar ('/') ? above.upToLastOccurrenceOf ("/", false, false) : String();
        v.number = number.getIntValue();
        v.data = &e;
        roots.addIfNotAlreadyThere (v.root);
        all.push_back (v);
    }

    if (all.empty())
        fail ("notLogic", "no Alternatives/<number>/ProjectData in it");

    if (roots.size() > 1)
    {
        StringArray names;

        for (const auto& r : roots)
            names.add (projectName (r));

        fail ("manyProjects", "several projects", { { "names", var (names) } });
    }

    howMany = (int) all.size();
    return *std::max_element (all.begin(), all.end(), [] (const Version& a, const Version& b)
                              { return a.data->modified != b.data->modified ? a.data->modified < b.data->modified : a.number > b.number; });
}

/** A recording of that name: in the project's own Media folder if there, otherwise anywhere in the archive. */
const Archive::Entry* recordingNamed (const Archive& archive, const String& root, const String& name)
{
    const auto wanted = asCompared (baseName (name.replaceCharacter ('\\', '/')));
    const auto own = root.isEmpty() ? String ("Media/") : root + "/Media/";
    const Archive::Entry* elsewhere = nullptr;

    for (const auto& e : archive.entries)
        if (asCompared (baseName (e.path)) == wanted && ! passedOver (e.path))
        {
            if (e.path.startsWith (own))
                return &e;

            if (elsewhere == nullptr)
                elsewhere = &e;
        }

    return elsewhere;
}

void needSpace (const File& folder, int64 bytes, int64 headroom)
{
    if (const auto free = folder.getBytesFreeOnVolume(); free > 0 && free - headroom < bytes)
        fail ("noSpace", "needs " + String (bytes) + " bytes; there are " + String (free));
}

/** A name for a file in media/, made from the recording's: nothing in it leads anywhere, and no other has it. */
String safeName (const String& recording, std::set<String>& taken)
{
    auto base = File::createLegalFileName (baseName (recording.replaceCharacter ('\\', '/')).upToLastOccurrenceOf (".", false, false)
                                                 .replaceCharacter ('#', ' '))   // ("Guitar#03", as Logic numbers them)
                    .trimCharactersAtStart (". ").substring (0, 100).trim();

    if (base.isEmpty())
        base = "Recording";

    auto name = base;

    for (int n = 2; ! taken.insert (asCompared (name)).second; ++n)
        name = base + " " + String (n);

    return name + ".wav";
}

/** One recording the song uses, once it is in media/. */
struct Recording
{
    String file, problem;            // problem: "missing", "damaged" (then there is no file)
    double rate = 0.0;               // its own
    int64 frames = 0;                // at the song's rate
    bool surround = false;
};

Recording bring (const LogicJob& job, const Archive& archive, const Archive::Entry* entry, const String& name,
                 std::set<String>& taken, const std::function<void (double)>& progress)
{
    Recording made;

    if (entry == nullptr)
    {
        made.problem = "missing";
        return made;
    }

    // From a zip it is unpacked first, beside where it goes, under a name of ours (its ending is what the readers go by).
    auto from = entry->onDisk;
    const auto ending = baseName (entry->path).fromLastOccurrenceOf (".", false, false).retainCharacters ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789");
    juce::TemporaryFile unpacked (job.media.getChildFile ("unpacked." + (ending.isNotEmpty() && ending.length() <= 5 ? ending : String ("wav"))),
                                  juce::TemporaryFile::useHiddenFile);

    try
    {
        if (from == File())
        {
            needSpace (job.media, entry->bytes, job.headroomBytes);
            from = unpacked.getFile();
            juce::FileOutputStream out (from);

            if (! out.openedOk())
                fail ("internal", "cannot write in the job's folder");

            int64 done = 0;
            archive.read (*entry, [&] (const void* data, int count)
            {
                Control::get().checkpoint();

                if (! out.write (data, (size_t) count))
                    fail ("noSpace", "unpacking stopped (the disk may be full)");

                done += count;
                progress (0.4 * (double) done / (double) juce::jmax ((int64) 1, entry->bytes));
            });
            out.flush();

            if (out.getStatus().failed())
                fail ("noSpace", "unpacking stopped (the disk may be full)");
        }

        auto source = openSoundFile (from);

        if (source == nullptr || source->rate < 1000.0 || source->rate > 768000.0 || source->channels > 64)
        {
            made.problem = "damaged";
            return made;
        }

        made.rate = source->rate;
        made.frames = framesAtRate (*source, job.rate);
        made.surround = source->channels > 2;
        needSpace (job.media, made.frames * juce::jmin (2, source->channels) * (int64) sizeof (float), job.headroomBytes);
        const auto file = safeName (name, taken);
        writeAtRate (*source, job.media.getChildFile (file), job.rate, nullptr, [&] (double done) { progress (0.4 + 0.6 * done); });
        made.file = file;
    }
    catch (const Fail& f)
    {
        if (f.code != "damaged" && f.code != "unreadable")
            throw;

        made.problem = "damaged";   // (this one recording: the others go on)
    }

    return made;
}

var problem (const String& what, const String& name, const String& track, const String& file = {})
{
    return object ({ { "what", what }, { "name", name }, { "track", track }, { "file", file } });
}
}

//==============================================================================
var importLogic (const LogicJob& job, const std::function<void (double)>& progress)
{
    const auto archive = open (job.source);
    auto versions = 0;
    const auto version = choose (*archive, versions);
    Control::get().checkpoint();

    LogicSong song;

    try
    {
        const auto data = readWhole (*archive, *version.data, mostProjectBytes);
        song = readLogicProject (data.getData(), data.getSize());
    }
    catch (const Fail& f)
    {
        if (f.code == "damaged")
            fail ("projectUnreadable", f.detail);

        throw;
    }

    const auto facts = plistAt (*archive, version.folder + "/MetaData.plist");
    const auto info = plistAt (*archive, (version.root.isEmpty() ? String() : version.root + "/") + "Resources/ProjectInformation.plist");

    if (song.tempos.empty())
    {
        const auto bpm = (double) facts["BeatsPerMinute"];

        if (! (bpm >= 4.0 && bpm <= 1000.0))   // (without a tempo nothing says where anything is)
            fail ("projectUnreadable", "no tempo in it");

        song.tempos.push_back ({ 0.0, bpm });
    }

    if (song.regions.empty() && song.unread.empty())
        fail ("nothingToImport", "no recordings in the arrangement", { { "notes", var (song.notesTracks) } });

    // The bars: Live Room counts them in quarter notes.
    const auto numerator = juce::jlimit (1, 32, facts.hasProperty ("SongSignatureNumerator") ? (int) facts["SongSignatureNumerator"] : 4);
    const auto denominator = facts.hasProperty ("SongSignatureDenominator") ? juce::jlimit (1, 32, (int) facts["SongSignatureDenominator"]) : 4;
    const auto beats = 4.0 * numerator / denominator;
    const auto whole = beats >= 1.0 && juce::approximatelyEqual (beats, std::floor (beats));

    // The song starts at bar 1, or as many bars earlier as something is heard.
    auto zero = LogicSong::bar1;
    auto first = zero;

    for (const auto& r : song.regions)
        first = juce::jmin (first, juce::jmax (r.tick, r.from));

    while (first < zero - 1.0e-3)
        zero -= beats * LogicSong::ticksPerBeat;

    const auto zeroSeconds = song.secondsAt (zero);
    auto bpm = song.tempos.front().second;
    auto tempoChanges = false;

    for (const auto& [tick, next] : song.tempos)
        if (tick <= zero)                                        bpm = next;
        else if (! juce::approximatelyEqual (next, bpm))         tempoChanges = true;

    // The recordings, each once, in the order they are first heard.
    std::map<String, Recording> recordings;
    std::vector<std::pair<String, const Archive::Entry*>> wanted;
    int64 allBytes = 0, doneBytes = 0;

    for (const auto& r : song.regions)
        if (recordings.insert ({ r.file, {} }).second)
        {
            wanted.push_back ({ r.file, recordingNamed (*archive, version.root, r.file) });
            allBytes += wanted.back().second != nullptr ? wanted.back().second->bytes : 0;
        }

    needSpace (job.media, allBytes, job.headroomBytes);   // (said now rather than after minutes of reading)
    std::set<String> taken;
    juce::Array<var> problems;

    for (const auto& [name, entry] : wanted)
    {
        const auto bytes = entry != nullptr ? entry->bytes : 0;
        const auto total = (double) juce::jmax ((int64) 1, allBytes);
        recordings[name] = bring (job, *archive, entry, name, taken,
                                  [&] (double done) { progress (((double) doneBytes + done * (double) bytes) / total); });
        doneBytes += bytes;

        if (recordings[name].surround)
            problems.add (problem ("surround", {}, {}, name));
    }

    // The clips.
    juce::Array<var> tracks;
    std::set<String> played;
    auto clipCount = 0, missing = 0;

    for (int t = 0; t < song.tracks.size(); ++t)
    {
        juce::Array<var> clips;

        for (const auto& r : song.regions)
        {
            if (r.track != t)
                continue;

            const auto& recording = recordings[r.file];

            if (recording.problem.isNotEmpty())
            {
                missing += recording.problem == "missing" ? 1 : 0;
                problems.add (problem (recording.problem, r.name, song.tracks[t], r.file));
                continue;
            }

            // In seconds from the song's start; then in samples, where a region that is whole keeps its own length.
            const auto starts = song.secondsAt (r.tick) - zeroSeconds, ends = starts + (double) r.length / recording.rate;
            const auto limited = r.to > r.from;
            const auto from = limited ? juce::jmax (starts, song.secondsAt (r.from) - zeroSeconds) : starts;
            const auto to = limited ? juce::jmin (ends, song.secondsAt (r.to) - zeroSeconds) : ends;
            const auto samples = [&] (double seconds) { return (int64) std::llround (seconds * job.rate); };

            if (to <= from)   // (a take that ends before its folder begins: not heard in Logic either)
                continue;

            if (from > mostSeconds)
            {
                problems.add (problem ("outside", r.name, song.tracks[t], r.file));
                continue;
            }

            const auto toSong = job.rate / recording.rate;
            const auto cutOff = from > starts ? samples (from - starts) : 0;
            const auto start = samples (from);
            const auto offset = (int64) std::llround ((double) r.start * toSong) + cutOff;
            auto length = (int64) std::llround ((double) r.length * toSong) - cutOff;

            if (to < ends)
                length = juce::jmin (length, samples (to) - start);

            length = juce::jmin (length, recording.frames - offset);

            if (length <= 0)
            {
                problems.add (problem ("outside", r.name, song.tracks[t], r.file));
                continue;
            }

            played.insert (recording.file);
            clips.add (object ({ { "name", r.name }, { "file", recording.file }, { "start", start }, { "length", length }, { "offset", offset } }));
            ++clipCount;
        }

        if (! clips.isEmpty())
            tracks.add (object ({ { "name", song.tracks[t] }, { "clips", clips } }));
    }

    if (clipCount == 0 && missing > 0 && missing == problems.size())
        fail ("noRecordings", "none of the recordings is in it", { { "file", song.regions.front().file } });

    if (clipCount == 0)
        fail ("projectUnreadable", "none of its regions could be read");

    for (const auto& [name, recording] : recordings)   // (one whose every region turned out not to be heard)
        if (recording.file.isNotEmpty() && played.count (recording.file) == 0)
            job.media.getChildFile (recording.file).deleteFile();

    for (const auto& u : song.unread)
        problems.add (problem (u.what, u.name, u.track));

    // What the project itself says it uses, against what was found: a region this cannot see is not passed over in silence.
    if (const auto* listed = facts["AudioFiles"].getArray())
    {
        std::set<String> known;

        for (const auto& [name, recording] : recordings)     known.insert (asCompared (name));
        for (const auto& name : song.unheardFiles)           known.insert (asCompared (name));

        for (const auto& path : *listed)
            if (const auto name = baseName (path.toString()); name.isNotEmpty() && known.insert (asCompared (name)).second)
                problems.add (problem ("unused", {}, {}, name));
    }

    auto name = projectName (version.root).trim();

    if (name.isEmpty())
        name = job.name;

    return object ({ { "name", name }, { "bpm", bpm }, { "beatsPerBar", whole ? (int) beats : 4 }, { "tempoChanges", tempoChanges },
                     { "meterOdd", whole ? String() : String (numerator) + "/" + String (denominator) },
                     { "tracks", tracks }, { "notes", var (song.notesTracks) }, { "alternatives", versions },
                     { "alternative", info["VariantNames"][juce::Identifier (String (version.number))].toString() }, { "problems", problems } });
}
}
