#include "Media.h"

/*  A model pack (appendix A 4.3): a folder in the data folder, <data>/Models/<pack id>/, never in the app or the
    repository. It holds pack.json and the weights. pack.json, as tools/stem-models/make_pack.py writes it:

        { "pack": 1, "id": "...", "name": "...", "version": "...",
          "engine": "mlx" | "test-fir",
          "rate": 44100, "overlap": 0.25,
          "karaokeInput": "song" | "vocals",        what the lead-vocal model is given: the whole song, or the vocals
          "files":  [ { "file", "size", "sha256", "name", "source", "licence" } ],
          "stages": [ { "stage": "vocals" | "lead" | "parts" | "kit", "file", "chunk", ... } ] }

    A stage's other settings are the engine's (MlxModels.cpp: bandBatch, cacheMB). A test pack ("test-fir") has no
    files; its stages may say "chunk" (small chunks, many joins) and "sleepMs" (a rest after every chunk, for the
    tests that cancel or kill the helper in the middle of a stage).

    Every file is checked twice: that it is there and of the size pack.json says, before anything is started; and its
    SHA-256, just before it is loaded (a few seconds inside a job of minutes).
*/
namespace media
{
const Pack::Stage* Pack::stage (const String& role) const
{
    for (auto& s : stages)
        if (s.role == role)
            return &s;

    return nullptr;
}

static var fileEntry (const Pack& pack, const String& file)
{
    if (auto* list = pack.files.getArray())
        for (auto& f : *list)
            if (f["file"].toString() == file)
                return f;

    return {};
}

Pack readPack (const File& folder)
{
    const auto json = folder.getChildFile ("pack.json");

    if (! folder.isDirectory() || ! json.existsAsFile())
        fail ("modelMissing", "no pack.json in " + folder.getFullPathName());

    const auto parsed = juce::JSON::parse (json.loadFileAsString());

    if (! parsed.isObject() || ! parsed["stages"].isArray())
        fail ("modelDamaged", "pack.json cannot be read");

    Pack pack;
    pack.folder = folder;
    pack.id = parsed["id"].toString();
    pack.version = parsed["version"].toString();
    pack.name = parsed["name"].toString();
    pack.engine = parsed["engine"].toString();
    pack.karaokeInput = parsed.getProperty ("karaokeInput", "song").toString();
    pack.overlap = (double) parsed.getProperty ("overlap", 0.25);
    pack.files = parsed["files"];

    if (pack.id.isEmpty() || (pack.engine != "mlx" && pack.engine != "test-fir")
         || (pack.karaokeInput != "song" && pack.karaokeInput != "vocals")
         || pack.overlap < 0.0 || pack.overlap > 0.5
         || (parsed.hasProperty ("rate") && std::abs ((double) parsed["rate"] - modelRate) > 0.5))
        fail ("modelDamaged", "pack.json says something this helper does not know (id, engine, karaokeInput, overlap or rate)");

    for (auto& s : *parsed["stages"].getArray())
    {
        Pack::Stage stage;
        stage.role = s["stage"].toString();
        stage.file = s["file"].toString();
        stage.chunk = (int) s.getProperty ("chunk", 0);
        stage.sleepMs = (int) s.getProperty ("sleepMs", 0);
        stage.settings = s;

        if (! StringArray ({ "vocals", "lead", "parts", "kit" }).contains (stage.role) || pack.stage (stage.role) != nullptr)
            fail ("modelDamaged", "pack.json has a stage this helper does not know, or one twice: " + stage.role);

        if (pack.engine == "mlx")
        {
            const auto entry = fileEntry (pack, stage.file);
            const auto file = folder.getChildFile (stage.file);

            if (stage.file.isEmpty() || ! entry.isObject() || stage.file.containsAnyOf ("/\\"))
                fail ("modelDamaged", "pack.json names no file, or no size and SHA-256, for the stage " + stage.role);

            if (! file.existsAsFile())
                fail ("modelMissing", stage.file + " is not in the pack");

            if (file.getSize() != (int64) entry["size"])
                fail ("modelDamaged", stage.file + " is " + String (file.getSize()) + " bytes, pack.json says " + entry["size"].toString());
        }

        pack.stages.push_back (stage);
    }

    if (pack.stage ("vocals") == nullptr || pack.stage ("parts") == nullptr)
        fail ("modelDamaged", "pack.json lacks the vocals stage or the parts stage");

    return pack;
}

void checkPackFile (const Pack& pack, const String& file)
{
    const auto want = fileEntry (pack, file)["sha256"].toString().toLowerCase();
    const auto have = platform::sha256OfFile (pack.folder.getChildFile (file), [] { Control::get().checkpoint(); });

    if (want.length() != 64 || have != want)
        fail ("modelDamaged", file + " is not the file pack.json describes (its SHA-256 differs)");
}
}
