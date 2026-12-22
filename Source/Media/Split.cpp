#include "Media.h"

/*  The chain (appendix A 4.3), with what is left kept at every step so that the parts add up to the Original:

        Song    -- vocals model  --> Vocals;                    Rest = Song - Vocals
        Vocals  -- lead model    --> Lead vocals;               Backing vocals = Vocals - Lead
        Rest    -- parts model   --> Drums, Bass, Guitar, Keys
        Drums   -- kit model     --> Kick ... Crash;            Drum room = Drums - the six
        Other = the Original - every other part, taken at the song's own rate, last of all

    (The lead model hears the whole song or the vocals, as the pack says: "karaokeInput". Backing vocals is Vocals -
    Lead either way. The parts model's own vocals and other outputs are not used: they fold into Other.)

    The models work at 44.1 kHz. They are fed the file's own 44.1 kHz when it has it, else a converted copy; what they
    give is converted to the song's rate, and the last subtraction is made there, against the Original itself, so
    whatever two conversions lose is in Other and the sum stays exact.

    Stages, each journaled when its files are whole:  prepare, vocals, lead, parts, kit, finish
    ("lead" and "kit" only if the pack has them; without "lead" Vocals is a part, without "kit" Drums is.)

    In the job folder while it runs: mix44.f32 (the 44.1 kHz copy, unless the song is at 44.1 kHz), the in-between
    sounds no part is made of yet (vocals.f32, rest.f32, drums.f32) and each finished part at the song's rate
    (leaf-<stem>.wav, measured when it is written). One model is in memory at a time, and no part of the song beyond
    one chunk: every part goes to disk as it is made. The last stage writes Other, moves the parts into the song's
    media folder under their names and writes the manifest; until the manifest says "complete" nothing is to be used.
*/
namespace media
{
namespace
{
struct Leaf { const char* stem; const char* part; const char* label; };

// (in the order the manifest lists them; "vocals" and "drums" only for a pack without the stage that splits them)
const Leaf allLeaves[] = { { "leadVocals", "vocals", "Lead vocals" }, { "backingVocals", "vocals", "Backing vocals" }, { "vocals", "vocals", "Vocals" },
                           { "bass", "bass", "Bass" }, { "guitar", "guitar", "Guitar" }, { "keys", "keys", "Keys" }, { "other", "other", "Other" },
                           { "drums", "drums", "Drums" }, { "kick", "drums", "Kick" }, { "snare", "drums", "Snare" }, { "toms", "drums", "Toms" },
                           { "hihat", "drums", "Hi-hat" }, { "ride", "drums", "Ride" }, { "crash", "drums", "Crash" }, { "drumRoom", "drums", "Drum room" } };

const int blockSize = 65536;

struct Split
{
    Split (Job& j, const Pack& p, const StringArray& o) : job (j), pack (p), order (o)
    {
        atModelRate = std::abs (job.rate - modelRate) < 0.5;
    }

    File inJob (const String& name) const        { return job.folder.getChildFile (name); }
    File leafInJob (const String& stem) const    { return inJob ("leaf-" + stem + ".wav"); }
    File leafInMedia (const Leaf& l) const       { return job.media.getChildFile (job.name + " - " + l.label + ".wav"); }
    bool has (const String& stage) const         { return order.contains (stage); }

    std::unique_ptr<Source> floats (const String& name) const
    {
        return openFloats (inJob (name), channels, modelRate);
    }

    /** The song at the models' rate. */
    std::unique_ptr<Source> song() const
    {
        if (! atModelRate)
            return floats ("mix44.f32");

        auto original = openSoundFile (job.original());

        if (original == nullptr)
            fail ("unreadable", "the Original cannot be read: " + job.original().getFileName());

        return original;
    }

    //==============================================================================
    void readFacts()
    {
        const auto prepared = job.journal.facts ("prepare");
        channels = (int) prepared["channels"];
        frames = (int64) prepared["frames"];
        frames44 = (int64) prepared["frames44"];
    }

    var measureOriginal()
    {
        auto source = openSoundFile (job.original());

        if (source == nullptr)
            fail ("unreadable", "the Original cannot be read: " + job.original().getFileName());

        if (std::abs (source->rate - job.rate) > 0.5 || source->channels > 2)
            fail ("internal", "the Original is not a one or two channel file at the song's rate");

        Meter meter (source->rate, source->channels);
        juce::AudioBuffer<float> block (source->channels, blockSize);

        for (int64 at = 0; at < source->frames; at += blockSize)
        {
            Control::get().checkpoint();
            const auto count = (int) juce::jmin ((int64) blockSize, source->frames - at);
            source->read (at, block.getArrayOfWritePointers(), count);
            meter.add (block.getArrayOfReadPointers(), count);
        }

        auto facts = meter.result();
        set (facts, "file", job.original().getFileName());
        set (facts, "rate", job.rate);
        set (facts, "channels", source->channels);
        set (facts, "samples", source->frames);
        set (facts, "bytes", job.original().getSize());
        set (facts, "sha256", platform::sha256OfFile (job.original()));
        return facts;
    }

    var prepare()
    {
        auto original = job.journal.facts ("import");

        if (! original.isObject())
            original = measureOriginal();

        channels = (int) original["channels"];
        frames = (int64) original["samples"];
        frames44 = frames;
        job.progress.update (0.3);
        auto files = object ({});

        if (! atModelRate)
        {
            // From the file's own 44.1 kHz when it has it (no round trip), else from the file at its own rate, else
            // (a split asked for later: the file's path was never kept) from the Original.
            std::unique_ptr<Source> from;

            if (job.doImport && job.source.existsAsFile())
                from = openSoundFile (job.source);

            if (from == nullptr)
                from = openSoundFile (job.original());

            if (from == nullptr)
                fail ("unreadable", "the Original cannot be read: " + job.original().getFileName());

            frames44 = juce::jmax ((int64) 1, (int64) std::llround ((double) from->frames * modelRate / from->rate));
            auto sink = makeFloats (inJob ("mix44.f32"), channels);
            juce::AudioBuffer<float> all (from->channels, 16384);
            int64 at = 0;

            platform::convertRate (from->rate, modelRate, channels, frames44,
                                   [&] (float* const* dest, int want)
                                   {
                                       Control::get().checkpoint();
                                       const auto count = (int) juce::jmin ((int64) want, (int64) all.getNumSamples(), from->frames - at);

                                       if (count <= 0)
                                           return 0;

                                       from->read (at, all.getArrayOfWritePointers(), count);

                                       for (int c = 0; c < channels; ++c)
                                           juce::FloatVectorOperations::copy (dest[c], all.getReadPointer (juce::jmin (c, from->channels - 1)), count);

                                       at += count;
                                       job.progress.update (0.3 + 0.7 * (double) at / (double) from->frames);
                                       return count;
                                   },
                                   [&] (const float* const* data, int count) { sink->write (data, count); });
            sink->finish();
            set (files, "mix44.f32", inJob ("mix44.f32").getSize());
        }

        return object ({ { "channels", channels }, { "frames", frames }, { "frames44", frames44 }, { "original", original }, { "files", files },
                         { "pack", jobMark (job, pack) } });
    }

    //==============================================================================
    std::unique_ptr<Engine> engineFor (const String& role)
    {
        auto& stage = *pack.stage (role);

        if (pack.engine == "test-fir")
            return makeTestFir (role, stage.chunk > 0 ? stage.chunk : testFirDefaultChunk (role));

        checkPackFile (pack, stage.file);
        return makeMlx (pack.folder.getChildFile (stage.file), stage.settings, job.memoryBytes);
    }

    struct Out { String modelPart, file; };

    /** One model over `input`; each of `outs` to its file in the job folder; `residualOf` minus their sum to
        `residualFile`, if asked. */
    void runModel (const String& role, Engine& engine, Source& input, const std::vector<Out>& outs,
                   Source* residualOf, const String& residualFile, var& facts)
    {
        StageRun run;
        run.input = &input;
        run.engine = &engine;
        run.overlap = pack.overlap;
        run.sleepMs = pack.stage (role)->sleepMs;
        run.progress = [this] (double done) { job.progress.update (0.95 * done); };
        std::vector<std::unique_ptr<Sink>> sinks;

        for (auto& out : outs)
        {
            const auto index = engine.parts.indexOf (out.modelPart);

            if (index < 0)
                fail ("modelDamaged", "the " + role + " model has no part called " + out.modelPart);

            run.keep.push_back (index);
            sinks.push_back (makeFloats (inJob (out.file), channels));
            run.outputs.push_back (sinks.back().get());
        }

        std::unique_ptr<Sink> residual;

        if (residualOf != nullptr)
        {
            residual = makeFloats (inJob (residualFile), channels);
            run.residualOf = residualOf;
            run.residual = residual.get();
        }

        runStage (run);

        for (auto& sink : sinks)
            sink->finish();

        if (residual != nullptr)
            residual->finish();

        set (facts, "chunk", engine.chunk);
        set (facts, "chunks", run.chunksRun);
        set (facts, "engine", engine.facts());
    }

    /** A finished part from the job folder's 44.1 kHz floats to the song's rate, as leaf-<stem>.wav, measured on
        the way. Exactly as long as the Original. */
    void deliver (const String& stem, const String& floatsName, var& facts)
    {
        // (a part not wanted is not made: it stays in Other, which finish() takes from the Original)
        for (auto& leaf : allLeaves)
            if (stem == leaf.stem && ! job.wants (leaf.part))
            {
                inJob (floatsName).deleteFile();
                return;
            }

        {
            auto from = floats (floatsName);
            auto sink = makeWav (leafInJob (stem), channels, job.rate);
            Meter meter (job.rate, channels);
            int64 at = 0;

            platform::convertRate (modelRate, job.rate, channels, frames,
                                   [&] (float* const* dest, int want)
                                   {
                                       Control::get().checkpoint();
                                       const auto count = (int) juce::jmin ((int64) want, from->frames - at);

                                       if (count <= 0)
                                           return 0;

                                       from->read (at, dest, count);
                                       at += count;
                                       return count;
                                   },
                                   [&] (const float* const* data, int count)
                                   {
                                       sink->write (data, count);
                                       meter.add (data, count);
                                   });
            sink->finish();

            if (! facts["leaves"].isObject())
                set (facts, "leaves", object ({}));

            auto leaves = facts["leaves"];
            set (leaves, stem, meter.result());
        }

        inJob (floatsName).deleteFile();
        noteFile (facts, leafInJob (stem));
    }

    void noteFile (var& facts, const File& file)
    {
        if (! facts["files"].isObject())
            set (facts, "files", object ({}));

        auto files = facts["files"];
        set (files, file.getFileName(), file.getSize());
    }

    //==============================================================================
    var vocals()
    {
        auto facts = object ({});
        auto input = song();
        {
            auto engine = engineFor ("vocals");
            runModel ("vocals", *engine, *input, { { "vocals", "vocals.f32" } }, input.get(), "rest.f32", facts);
        }
        noteFile (facts, inJob ("rest.f32"));

        if (has ("lead"))
            noteFile (facts, inJob ("vocals.f32"));
        else
            deliver ("vocals", "vocals.f32", facts);

        return facts;
    }

    var lead()
    {
        auto facts = object ({});
        {
            auto all = floats ("vocals.f32");
            auto input = pack.karaokeInput == "song" ? song() : floats ("vocals.f32");
            auto engine = engineFor ("lead");
            runModel ("lead", *engine, *input, { { "lead", "lead.f32" } }, all.get(), "backing.f32", facts);
        }
        deliver ("leadVocals", "lead.f32", facts);
        deliver ("backingVocals", "backing.f32", facts);
        return facts;
    }

    var parts()
    {
        auto facts = object ({});
        StringArray made;
        {
            auto input = floats ("rest.f32");
            auto engine = engineFor ("parts");
            std::vector<Out> outs;

            // (the six-part model's names; a four-part model has no guitar and no piano, and they stay in Other)
            for (auto* name : { "drums", "bass", "guitar", "piano" })
            {
                if (engine->parts.contains (name))
                {
                    outs.push_back ({ name, String (name) + ".f32" });
                    made.add (name);
                }
            }

            if (has ("kit") && ! made.contains ("drums"))
                fail ("modelDamaged", "the pack has a kit stage but its parts model gives no drums");

            runModel ("parts", *engine, *input, outs, nullptr, {}, facts);
        }

        for (auto& name : made)
        {
            if (name == "drums" && has ("kit"))
                noteFile (facts, inJob ("drums.f32"));
            else
                deliver (name == "piano" ? "keys" : name, name + ".f32", facts);
        }

        return facts;
    }

    var kit()
    {
        auto facts = object ({});
        StringArray made;
        {
            auto input = floats ("drums.f32");
            auto engine = engineFor ("kit");
            std::vector<Out> outs;

            for (auto* name : { "kick", "snare", "toms", "hh", "ride", "crash" })
            {
                if (engine->parts.contains (name))
                {
                    outs.push_back ({ name, String (name) + ".f32" });
                    made.add (name);
                }
            }

            runModel ("kit", *engine, *input, outs, input.get(), "room.f32", facts);
        }

        for (auto& name : made)
            deliver (name == "hh" ? "hihat" : name, name + ".f32", facts);

        deliver ("drumRoom", "room.f32", facts);
        return facts;
    }

    //==============================================================================
    /** Every part's measurements, from the journal of the stages that made them. */
    var measured (const String& stem) const
    {
        for (auto& stage : order)
        {
            const auto found = job.journal.facts (stage)["leaves"][juce::Identifier (stem)];

            if (found.isObject())
                return found;
        }

        return {};
    }

    /** A part is in the job folder until the last stage moves it; a last stage that was stopped half way has moved
        some already. */
    File whereIs (const Leaf& leaf) const
    {
        const auto here = leafInJob (leaf.stem);
        return here.existsAsFile() ? here : leafInMedia (leaf);
    }

    var finish()
    {
        std::vector<const Leaf*> leaves;

        for (auto& leaf : allLeaves)
            if (String (leaf.stem) == "other" || measured (leaf.stem).isObject())
                leaves.push_back (&leaf);

        // Other: the Original minus every other part, at the song's rate.
        auto otherFacts = object ({});
        {
            auto original = openSoundFile (job.original());

            if (original == nullptr || original->frames != frames || original->channels != channels)
                fail ("unreadable", "the Original is not the file this separation was started from");

            std::vector<std::unique_ptr<Source>> others;

            for (auto* leaf : leaves)
            {
                if (String (leaf->stem) == "other")
                    continue;

                others.push_back (openSoundFile (whereIs (*leaf)));

                if (others.back() == nullptr || others.back()->frames != frames || others.back()->channels != channels)
                    fail ("internal", "the part " + String (leaf->label) + " is missing or not as long as the Original");
            }

            auto sink = makeWav (leafInJob ("other"), channels, job.rate);
            Meter meter (job.rate, channels);
            juce::AudioBuffer<float> block (channels, blockSize), part (channels, blockSize);
            juce::AudioBuffer<double> sum (channels, blockSize);

            for (int64 at = 0; at < frames; at += blockSize)
            {
                Control::get().checkpoint();
                const auto count = (int) juce::jmin ((int64) blockSize, frames - at);
                sum.clear();

                for (auto& other : others)
                {
                    other->read (at, part.getArrayOfWritePointers(), count);

                    for (int c = 0; c < channels; ++c)
                    {
                        auto* to = sum.getWritePointer (c);
                        auto* from = part.getReadPointer (c);

                        for (int i = 0; i < count; ++i)
                            to[i] += (double) from[i];
                    }
                }

                original->read (at, block.getArrayOfWritePointers(), count);

                for (int c = 0; c < channels; ++c)
                {
                    auto* to = block.getWritePointer (c);
                    auto* minus = sum.getReadPointer (c);

                    for (int i = 0; i < count; ++i)
                        to[i] = (float) ((double) to[i] - minus[i]);
                }

                sink->write (block.getArrayOfReadPointers(), count);
                meter.add (block.getArrayOfReadPointers(), count);
                job.progress.update (0.9 * (double) (at + count) / (double) frames);
            }

            sink->finish();
            otherFacts = meter.result();
        }

        // From here to the journal's line nothing waits and nothing can be cancelled: the parts get their names,
        // then the manifest says they are whole.
        juce::Array<var> list;

        for (auto* leaf : leaves)
        {
            const auto here = leafInJob (leaf->stem), there = leafInMedia (*leaf);

            if (here.existsAsFile())
                renameOver (here, there);

            auto entry = String (leaf->stem) == "other" ? otherFacts.clone() : measured (leaf->stem).clone();
            set (entry, "stem", leaf->stem);
            set (entry, "part", leaf->part);
            set (entry, "name", leaf->label);
            set (entry, "file", there.getFileName());
            list.add (entry);
        }

        // (the Original as measured, without how long the measuring took: the same song gives the same manifest)
        auto original = job.journal.facts ("prepare")["original"].clone();

        if (auto* o = original.getDynamicObject())
            o->removeProperty ("seconds");

        auto manifest = object ({ { "manifest", 1 },
                                  { "complete", true },
                                  { "name", job.name },
                                  { "helper", helperVersion },
                                  { "original", original },
                                  { "pack", object ({ { "id", pack.id }, { "version", pack.version }, { "name", pack.name },
                                                      { "engine", pack.engine }, { "karaokeInput", pack.karaokeInput }, { "overlap", pack.overlap } }) },
                                  { "parts", var (list) } });
        const auto temp = tempOf (job.manifest());

        if (! temp.replaceWithText (juce::JSON::toString (manifest) + "\n", false, false, "\n"))
            fail ("noSpace", "the manifest could not be written");

        renameOver (temp, job.manifest());
        return object ({ { "parts", var (list) }, { "manifest", job.manifest().getFileName() } });
    }

    Job& job;
    const Pack& pack;
    StringArray order;
    bool atModelRate = false;
    int channels = 0;
    int64 frames = 0, frames44 = 0;
};

/** The stage after which a file of the job folder is no longer needed. */
String lastUseOf (const String& file, const StringArray& order)
{
    if (file == "mix44.f32")    return order.contains ("lead") ? "lead" : "vocals";
    if (file == "vocals.f32")   return "lead";
    if (file == "rest.f32")     return "parts";
    if (file == "drums.f32")    return "kit";
    return "finish";
}
}

//==============================================================================
String packMark (const Pack& pack)
{
    return pack.id + " " + pack.version + " " + pack.engine + " " + pack.karaokeInput + " " + String (pack.overlap);
}

String jobMark (const Job& job, const Pack& pack)
{
    String wanted;

    for (auto on : { job.vocals, job.leadApart, job.drums, job.kitApart, job.bass, job.guitar, job.keys })
        wanted << (on ? "1" : "0");

    return packMark (pack) + " parts " + wanted;
}

StringArray splitStages (const Pack& pack)
{
    StringArray order { "prepare", "vocals" };

    if (pack.stage ("lead") != nullptr)
        order.add ("lead");

    order.add ("parts");

    if (pack.stage ("kit") != nullptr)
        order.add ("kit");

    order.add ("finish");
    return order;
}

double stageWeight (const String& stage)
{
    // (each stage's share of the time, from the trial's run of a four-minute song)
    if (stage == "import")   return 4.0;
    if (stage == "prepare")  return 2.0;
    if (stage == "vocals")   return 24.0;
    if (stage == "lead")     return 31.0;
    if (stage == "parts")    return 31.0;
    if (stage == "kit")      return 13.0;
    return 5.0;
}

int64 splitBytes (const Job& job, int64 framesAtSongRate, int channels)
{
    // thirteen parts at the song's rate, and at the worst moment (the kit stage) eight in-between files at 44.1 kHz
    const auto frames44 = (int64) ((double) framesAtSongRate * modelRate / job.rate) + 1;
    return (13 * framesAtSongRate + 8 * frames44 + (std::abs (job.rate - modelRate) < 0.5 ? 0 : frames44)) * channels * (int64) sizeof (float);
}

int firstUnfinished (Job& job, const StringArray& order)
{
    for (int i = 0; i < order.size(); ++i)
    {
        const auto stage = order[i];
        auto done = job.journal.has (stage);

        if (done && stage == "import")
        {
            done = job.original().existsAsFile() && job.original().getSize() == (int64) job.journal.facts (stage)["bytes"];
        }
        else if (done)
        {
            // Every file the stage left must still be there, whole, unless the stage that needed it last is done.
            if (auto* files = job.journal.facts (stage)["files"].getDynamicObject())
            {
                for (auto& f : files->getProperties())
                {
                    const auto name = f.name.toString();
                    const auto file = job.folder.getChildFile (name);
                    const auto whole = file.existsAsFile() && file.getSize() == (int64) f.value;
                    const auto lastUse = lastUseOf (name, order);

                    // (a part that the last stage has already moved to the media folder is whole, too)
                    if (! whole && ! job.journal.has (lastUse) && ! (lastUse == "finish" && job.journal.has (order[order.size() - 2])))
                        done = false;
                }
            }
        }

        if (! done)
        {
            job.journal.forgetFrom (stage, order);
            return i;
        }
    }

    return order.size();
}

var runSplit (Job& job, const Pack& pack, const StringArray& order, int first)
{
    Split split (job, pack, order);
    var result;

    if (first > order.indexOf ("prepare"))
        split.readFacts();

    for (int i = juce::jmax (first, order.indexOf ("prepare")); i < order.size(); ++i)
    {
        const auto stage = order[i];
        const auto began = juce::Time::getMillisecondCounterHiRes();
        job.progress.begin (stage);
        var facts;

        if (stage == "prepare")       facts = split.prepare();
        else if (stage == "vocals")   facts = split.vocals();
        else if (stage == "lead")     facts = split.lead();
        else if (stage == "parts")    facts = split.parts();
        else if (stage == "kit")      facts = split.kit();
        else                          facts = result = split.finish();

        set (facts, "seconds", (juce::Time::getMillisecondCounterHiRes() - began) / 1000.0);
        set (facts, "peakMemoryMB", (double) platform::peakFootprintBytes() / 1048576.0);
        job.journal.add (stage, facts);

        // What no later stage needs goes now (after the journal's line: a kill between the two leaves a file too
        // many, never one too few).
        if (stage == (order.contains ("lead") ? "lead" : "vocals"))
            job.folder.getChildFile ("mix44.f32").deleteFile();

        if (stage == "lead")    job.folder.getChildFile ("vocals.f32").deleteFile();
        if (stage == "parts")   job.folder.getChildFile ("rest.f32").deleteFile();
        if (stage == "kit")     job.folder.getChildFile ("drums.f32").deleteFile();

        job.progress.end();
    }

    if (! result.isObject())   // (everything was finished already: say what the manifest says)
    {
        const auto manifest = juce::JSON::parse (job.manifest().loadFileAsString());
        result = object ({ { "parts", manifest["parts"] }, { "manifest", job.manifest().getFileName() } });
    }

    return result;
}
}
