#include "Amp.h"

#if JUCE_WINDOWS
 #include "Platform.h"
#else
#include <pthread.h>
#include <pthread/qos.h>
#endif

/*  `--test-amp <folder> <report.json>` (test copies only; Tests/amp_engine.py makes the folder and reads the report).
    The amp run by hand, block after block, on this thread: no audio device, no window, no band, no sound. What it
    measures is written as numbers; the Python side decides what passes.

    Heap calls: every malloc, realloc and free in the process passes `malloc_logger` when it is set (the hook the
    system's own allocation logging uses). They are counted only while this thread is inside processBlock, so a count
    of 0 is "the audio thread would not have touched the heap here". */
#if ! JUCE_WINDOWS
typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;
#endif

namespace amp
{
namespace
{
#if JUCE_WINDOWS
/*  WINDOWS: HEAP CALLS ARE NOT COUNTED YET. The hook above is macOS's alone; which Windows way takes its place is
    qa-tester's choice in step W5 (docs/windows-port-plan.md 6.3). Until then every "heapCalls" this file reports on
    Windows is -1, "not counted", and never 0: a 0 would read as "the audio thread would not have touched the heap",
    which nothing here has measured. Whatever is set, added or subtracted, the count stays -1. */
struct NotCounted
{
    struct Value
    {
        operator int() const             { return -1; }
        Value operator- (Value) const    { return {}; }
    };

    void operator= (long)                {}
    Value load() const                   { return {}; }
};

NotCounted heapCalls;
std::atomic<void*> countingThread { nullptr };   // (kept so that the lines which mark the processing thread are the same on every system)
void* pthread_self()                     { return nullptr; }
#else
std::atomic<pthread_t> countingThread { nullptr };
std::atomic<long> heapCalls { 0 };

void countHeap (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (countingThread.load (std::memory_order_relaxed) == pthread_self())
        heapCalls.fetch_add (1, std::memory_order_relaxed);
}
#endif

constexpr double rate = 48000.0;
constexpr int tonePeriod = 200;   // 240 Hz at 48 kHz: a whole number of samples, so a steady tone repeats exactly

struct Rig
{
    explicit Rig (Library& l, int blockIn = 64) : p (l), block (blockIn)
    {
        p.setRateAndBufferSizeDetails (rate, block);
        p.prepareToPlay (rate, block);
    }

    // One block of the tone (or silence) through the amp; what came out is added to `kept` if given.
    void run (int samples, float level, std::vector<float>* kept = nullptr)
    {
        AudioBuffer<float> buffer (1, samples);
        auto* d = buffer.getWritePointer (0);

        for (int i = 0; i < samples; ++i, ++n)
            d[i] = level * (float) std::sin (MathConstants<double>::twoPi * (double) (n % tonePeriod) / tonePeriod);

        if (! exactlyEqual (scale, 1.0f))   // (one more multiplication of each sample, as a level knob before the amp would make)
            FloatVectorOperations::multiply (d, scale, samples);

        countingThread = pthread_self();
        const auto t0 = Time::getHighResolutionTicks();
        p.processBlock (buffer, midi);
        lastSeconds = Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
        countingThread = nullptr;

        if (kept != nullptr)
            kept->insert (kept->end(), d, d + samples);
    }

    void play (double seconds, float level, std::vector<float>* kept = nullptr)
    {
        for (auto left = (int) (seconds * rate); left > 0; left -= block)
            run (jmin (block, left), level, kept);
    }

    // Plays on, a millisecond's rest after each block (the loader needs time, not blocks), until nothing is on its
    // way and at least `swaps` arrivals have been taken. False if that takes more than eight seconds.
    bool settle (int swaps, float level = 0.2f, std::vector<float>* kept = nullptr)
    {
        const auto start = Time::getMillisecondCounter();

        while (p.isLoading() || p.swapsDone() < swaps)
        {
            run (block, level, kept);
            Thread::sleep (1);

            if (Time::getMillisecondCounter() - start > 8000)
                return false;
        }

        play (0.3, level, kept);   // (the fade in, and the cab's own crossfade, done)
        return true;
    }

    Processor p;
    MidiBuffer midi;
    int block;
    int64 n = 0;
    float scale = 1.0f;
    double lastSeconds = 0.0;
};

// A setting by what it is called: never by where it stands in the list (a setting added moves the ones after it).
AudioProcessorParameter* named (Processor& p, const String& name)
{
    for (auto* q : p.getParameters())
        if (q->getName (40) == name)
            return q;

    return nullptr;
}

// Sixteen letters that are the same only when every bit of every sample is (FNV-1a, 64 bits; a zero is a zero,
// whichever sign it carries).
String printOf (const std::vector<float>& v)
{
    uint64 h = 1469598103934665603ull;

    for (auto x : v)
    {
        if (x == 0.0f)
            x = 0.0f;

        uint32 bits;
        std::memcpy (&bits, &x, sizeof (bits));

        for (int b = 0; b < 4; ++b)
        {
            h ^= (bits >> (8 * b)) & 0xffu;
            h *= 1099511628211ull;
        }
    }

    return String::toHexString ((int64) h).paddedLeft ('0', 16);
}

// Silence until nothing in the amp remembers what was played (the gate shut, every filter run down, every knob
// arrived), then the tone from its first sample: two amps set alike give the same samples from here, bit for bit,
// whatever each played before.
std::vector<float> fromRest (Rig& rig, double seconds, float level)
{
    rig.play (8.0, 0.0f);
    rig.n = 0;
    rig.p.readInputPeak();
    std::vector<float> out;
    rig.play (seconds, level, &out);
    return out;
}

double rmsOf (const std::vector<float>& v, size_t from, size_t to)
{
    auto sum = 0.0;
    to = jmin (to, v.size());

    for (auto i = from; i < to; ++i)
        sum += (double) v[i] * v[i];

    return to > from ? std::sqrt (sum / (double) (to - from)) : 0.0;
}

double peakOf (const std::vector<float>& v, size_t from, size_t to)
{
    auto peak = 0.0;

    for (auto i = from; i < jmin (to, v.size()); ++i)
        peak = jmax (peak, (double) std::abs (v[i]));

    return peak;
}

// the largest step from one sample to the next
double stepOf (const std::vector<float>& v, size_t from, size_t to)
{
    auto step = 0.0;

    for (auto i = jmax ((size_t) 1, from); i < jmin (to, v.size()); ++i)
        step = jmax (step, (double) std::abs (v[i] - v[i - 1]));

    return step;
}

bool allFinite (const std::vector<float>& v)
{
    return std::all_of (v.begin(), v.end(), [] (float x) { return std::isfinite (x); });
}

/*  What a change made while a steady tone plays did to the sound. `at`: the sample the change was asked at.
    Before and after it the tone repeats exactly; in between, how long it took, how far the level fell, and whether any
    step from one sample to the next was larger than the tone itself makes (a click). */
DynamicObject::Ptr changeHeard (const std::vector<float>& v, size_t at)
{
    auto o = new DynamicObject();
    const auto period = (size_t) tonePeriod;
    const auto head = at > 4 * period ? at - 4 * period : 0;
    const auto tail = v.size() - 4 * period;
    const auto before = rmsOf (v, head, at), after = rmsOf (v, tail, v.size());
    const auto stepBefore = stepOf (v, head, at), stepAfter = stepOf (v, tail, v.size());

    // where the sound stops being its old self, and where it has become its new self (a period matches the last one)
    auto first = v.size(), last = at;
    const auto close = [&v, period] (size_t i, size_t reference)
    {
        const auto phase = (i % period + period - reference % period) % period;
        return std::abs (v[i] - v[reference + phase]);
    };

    for (auto i = at; i < tail; ++i)
        if (close (i, head) > 0.02 * (before + 1.0e-9) + 1.0e-6)
        {
            first = i;
            break;
        }

    for (auto i = tail; i > at; --i)
        if (close (i - 1, tail) > 0.02 * (after + 1.0e-9) + 1.0e-6)
        {
            last = i;
            break;
        }

    // the quietest stretch of a twentieth of a period, as a level
    auto quietest = 1.0e9;

    for (auto i = at; i + 10 < tail; i += 5)
        quietest = jmin (quietest, peakOf (v, i, i + 10));

    o->setProperty ("rmsBefore", before);
    o->setProperty ("rmsAfter", after);
    o->setProperty ("stepBefore", stepBefore);
    o->setProperty ("stepAfter", stepAfter);
    o->setProperty ("stepDuring", stepOf (v, at, tail));
    o->setProperty ("peakBefore", peakOf (v, head, at));
    o->setProperty ("peakAfter", peakOf (v, tail, v.size()));
    o->setProperty ("peakDuring", peakOf (v, at, tail));
    o->setProperty ("quietestPeak", quietest);
    o->setProperty ("changedMs", first < v.size() && last > first ? 1000.0 * (double) (last - first) / rate : 0.0);
    o->setProperty ("startedAfterMs", first < v.size() ? 1000.0 * (double) (first - at) / rate : -1.0);
    o->setProperty ("finite", allFinite (v));
    return o;
}

var costOf (Library& library, const String& ampId, const String& cabId, int instances, int block, int semitones = 0)
{
    OwnedArray<Rig> rigs;

    for (int i = 0; i < instances; ++i)
    {
        auto* r = rigs.add (new Rig (library, block));
        r->p.setAmpSound (ampId);
        r->p.setCab (cabId);

        if (semitones != 0)
            if (auto* t = dynamic_cast<AudioParameterFloat*> (named (r->p, "Transpose")))
                t->setValueNotifyingHost (t->convertTo0to1 ((float) semitones));

        r->settle (2);
    }

    auto best = 1.0e9, bestMean = 0.0, worst = 0.0;
    long heap = 0;

    for (int rep = 0; rep < 7; ++rep)   // (the quietest of several runs is the amp's own cost: the Mac is never idle)
    {
        std::vector<double> times;
        heapCalls = 0;

        for (int b = 0; b < (int) (1.5 * rate / block); ++b)
        {
            auto all = 0.0;

            for (auto* r : rigs)
            {
                r->run (block, 0.2f);
                all += r->lastSeconds;
            }

            times.push_back (all * 1.0e6);
        }

        heap += heapCalls.load();
        std::sort (times.begin(), times.end());
        worst = jmax (worst, times.back());

        if (times[times.size() / 2] < best)
        {
            best = times[times.size() / 2];
            bestMean = std::accumulate (times.begin(), times.end(), 0.0) / (double) times.size();
        }
    }

    auto o = new DynamicObject();
    o->setProperty ("instances", instances);
    o->setProperty ("block", block);
    o->setProperty ("medianMicros", best);
    o->setProperty ("meanMicros", bestMean);
    o->setProperty ("worstMicros", worst);
    o->setProperty ("medianPercent", 100.0 * best / (1.0e6 * block / rate));
    o->setProperty ("heapCalls", (int) heap);
    return var (o);
}
}

/*  What measuring files gives, and nothing else (docs/nam-plan.md 5d 15b; Tests/amp_cost.py): asked for with the
    environment's LIVEROOM_AMP_MEASURE, a list of .nam files with | between them ("none": no file; with
    LIVEROOM_AMP_MEASURE_ALONE the reference is timed by itself first, as after a launch). The library is the one in
    `folder`, kept from one run to the next: the test runs this as it comes, then held to the slow cores
    (`taskpolicy -b`) on the same folder, then as it comes again. Each file is added as a player adds it (the first
    run lists it and writes the index; later runs find it there) and then measured once more for the figures of
    this run. The thread is left as the app starts it: the measurement raises itself, as it does on the loader. */
static String measureFiles (const File& folder, const File& report, const StringArray& files)
{
    auto root = new DynamicObject();
    const var keep (root);
    Library library (folder.getChildFile ("library"));
    root->setProperty ("mac", Library::macModel());
    root->setProperty ("referenceAtStart", library.reference());

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_AMP_MEASURE_ALONE", {}).isNotEmpty())
    {
        // (as the loader does a little after launch: the reference by itself, and kept if it is the lowest yet)
        const auto alone = Library::referenceAloneNow();
        root->setProperty ("referenceAlone", alone);
        library.referenceSeen (alone);
        root->setProperty ("referenceAfterAlone", library.reference());
    }

    Array<var> list;
    // (the sixteen windows of the measurement just made on this thread, the file's figure and the reference's
    //  beside it in each: for the test to print when a file falls out, 5d 15c)
    const auto windowsNow = []
    {
        Array<var> rows;

        for (const auto& w : Library::windowsOfLast())
            rows.add (var (Array<var> { w.file, w.beside }));

        return var (rows);
    };

    for (const auto& path : files)
    {
        if (! File::isAbsolutePath (path))   // ("none": no file, the reference alone)
            continue;

        const File file (path);
        auto o = new DynamicObject();
        o->setProperty ("file", file.getFileName());
        const auto added = library.addNow (file, {});
        o->setProperty ("added", added.ok);
        o->setProperty ("error", added.error);
        o->setProperty ("addedCounts", added.costPercent);
        o->setProperty ("addedTimed", added.sound.timed);                // (as just measured; if the band had it, as known)
        o->setProperty ("addedBeside", added.sound.beside);
        o->setProperty ("addedReferenceTimed", added.referenceTimed);   // (0: the band had it, as known)
        o->setProperty ("addedWindows", windowsNow());
        const auto m = library.measureNow (file, false);
        o->setProperty ("ok", m.ok);
        o->setProperty ("timed", m.timed);
        o->setProperty ("beside", m.beside);
        o->setProperty ("referenceTimed", m.referenceTimed);
        o->setProperty ("windows", windowsNow());
        o->setProperty ("counts", m.counts);
        o->setProperty ("seconds", m.seconds);
        o->setProperty ("referenceThen", m.reference);

        if (const auto listed = library.find (added.sound.id))
        {
            o->setProperty ("listedCounts", listed->cost);
            o->setProperty ("listedTimed", listed->timed);
            o->setProperty ("listedBeside", listed->beside);
        }

        list.add (var (o));
    }

    root->setProperty ("files", list);
    root->setProperty ("reference", library.reference());
    root->setProperty ("index", library.folder().getChildFile ("index.xml").loadFileAsString());
    return report.replaceWithText (JSON::toString (keep)) ? String() : String ("the report could not be written");
}

/*  Whether files are read, and nothing else (docs/nam-plan.md 10, "Count the weights before building";
    Tests/amp_weights.py): asked for with the environment's LIVEROOM_AMP_WEIGHTS. Every .nam in `folder`/made, in
    the order of their names, is added as a player adds it, at the full size (what the loader says is written with
    the sentence), and then read once more as a pedal reads it: a file that holds two sizes at its smaller. The bar
    on what a sound may cost is taken away for this run: only the reading is judged. The library is made in
    `folder`. */
static String weightFiles (const File& folder, const File& report)
{
    auto root = new DynamicObject();
    const var keep (root);
    Library library (folder.getChildFile ("library"));
    Library::setHeaviestForTest (1.0e9);
    auto files = folder.getChildFile ("made").findChildFiles (File::findFiles, false, "*.nam");
    files.sort();
    Array<var> list;

    for (const auto& file : files)
    {
        auto o = new DynamicObject();
        o->setProperty ("file", file.getFileName());
        const auto added = library.addNow (file, {});
        o->setProperty ("added", added.ok);
        o->setProperty ("error", added.error);
        o->setProperty ("detail", added.detail);
        o->setProperty ("smaller", library.measureNow (file, true).ok);
        list.add (var (o));
    }

    root->setProperty ("files", list);
    return report.replaceWithText (JSON::toString (keep)) ? String() : String ("the report could not be written");
}

/*  The switch on the head, `ampOn` (the owner, 2026-12-17; docs/realtime-rules.md 3.10; Tests/amp_power.py), and
    nothing else: asked for with the environment's LIVEROOM_AMP_POWER. The library is made in `folder` from the
    script's files in `folder`/made (a2.nam, a2b.nam, cab.wav). As everywhere here, numbers are written and the Python
    side decides what passes. */
static String powerTests (const File& folder, const File& report)
{
   #if JUCE_WINDOWS
    const platform::MeasuringPriority asTheAudioThread;
   #else
    pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0);
    const auto previousLogger = malloc_logger;
    malloc_logger = countHeap;
    const ScopeGuard restore { [previousLogger] { malloc_logger = previousLogger; } };
   #endif

    auto root = new DynamicObject();
    const var keep (root);
    Library library (folder.getChildFile ("library"));
    const auto made = folder.getChildFile ("made");
    const auto a2 = library.addNow (made.getChildFile ("a2.nam"), {}).sound.id;
    const auto a2b = library.addNow (made.getChildFile ("a2b.nam"), {}).sound.id;
    const auto cab = library.addNow (made.getChildFile ("cab.wav"), {}).sound.id;
    const auto text = XmlElement::TextFormat().singleLine();
    root->setProperty ("added", a2.isNotEmpty() && a2b.isNotEmpty() && cab.isNotEmpty());

    const auto switchOf = [] (Rig& rig)   { return dynamic_cast<AudioParameterBool*> (named (rig.p, "Amp")); };
    const auto turn = [&switchOf] (Rig& rig, bool on)
    {
        if (auto* p = switchOf (rig))
            p->setValueNotifyingHost (on ? 1.0f : 0.0f);
    };
    const auto with = [] (Rig& rig, const String& sound, const String& cabId = {})
    {
        auto ok = rig.settle (1);

        if (sound.isNotEmpty())
        {
            rig.p.setAmpSound (sound);
            ok = rig.settle (rig.p.swapsDone() + 1) && ok;
        }

        if (cabId.isNotEmpty())
        {
            rig.p.setCab (cabId);
            ok = rig.settle (rig.p.swapsDone() + 1) && ok;
        }

        return ok;
    };
    // how far what came out is from the tone that went in, sample for sample (`out` ends at the rig's newest sample)
    const auto fromInput = [] (const Rig& rig, const std::vector<float>& out, float level, size_t skip = 0)
    {
        auto worst = 0.0;

        for (auto i = skip; i < out.size(); ++i)
            worst = jmax (worst, (double) std::abs (out[i] - level * (float) std::sin (MathConstants<double>::twoPi * (double) ((rig.n - (int64) out.size() + (int64) i) % tonePeriod) / tonePeriod)));

        return worst;
    };

    // 1. The parameter: there, a switch, on at the start, the last of the Amp group; `input` first and `cabOn` last.
    {
        Rig fresh (library);
        auto o = new DynamicObject();
        auto* p = switchOf (fresh);
        o->setProperty ("there", p != nullptr);

        if (p != nullptr)
        {
            StringArray ids;

            for (auto* q : fresh.p.getParameters())
                if (auto* r = dynamic_cast<RangedAudioParameter*> (q))
                    ids.add (r->getParameterID());

            const auto groups = fresh.p.getParameterTree().getGroupsForParameter (p);
            const AudioProcessorParameter* asAHostSeesIt = p;   // (AudioParameterBool keeps these to itself)
            o->setProperty ("id", p->getParameterID());
            o->setProperty ("ids", ids.joinIntoString (","));
            o->setProperty ("count", ids.size());
            o->setProperty ("index", fresh.p.getParameters().indexOf (p));
            o->setProperty ("group", groups.isEmpty() ? String() : groups.getLast()->getName());
            o->setProperty ("isSwitch", asAHostSeesIt->isBoolean());
            o->setProperty ("automatable", p->isAutomatable());
            o->setProperty ("atStart", p->get());
            o->setProperty ("default", (double) asAHostSeesIt->getDefaultValue());
            o->setProperty ("texts", asAHostSeesIt->getText (1.0f, 20) + "," + asAHostSeesIt->getText (0.0f, 20));
            o->setProperty ("latency", fresh.p.getLatencySamples());
        }

        root->setProperty ("parameter", var (o));
    }

    // 2. Settings and presets: not written while on; settings from before the switch open with the amp on and are the
    //    same bytes written again; off is written, read back, and makes a preset "edited".
    if (Rig probe (library); switchOf (probe) != nullptr)
    {
        auto o = new DynamicObject();
        // (as a build before the switch wrote them: AmpTest's own `before`, section 11)
        const String before ("<?xml version=\"1.0\" encoding=\"UTF-8\"?> <LiveRoomAmp version=\"1\" amp=\"\" ampName=\"\" cab=\"\" cabName=\"\" preset=\"\" "
                             "gate=\"-55.00\" gateOn=\"1\" output=\"-3.00\" boostOn=\"1\" drive=\"6.50\" tight=\"3.00\" gain=\"7.30\" bass=\"5.00\" "
                             "middle=\"4.20\" treble=\"5.00\" presence=\"5.00\" volume=\"5.00\" cabOn=\"1\"/>");
        const auto old = parseXML (before);
        Rig fresh (library), rig (library), other (library);
        o->setProperty ("freshNotWritten", ! fresh.p.createState()->hasAttribute ("ampOn"));

        turn (rig, false);   // (off first: what the old settings must turn back on)
        o->setProperty ("oldRead", old != nullptr && rig.p.setState (*old));
        o->setProperty ("oldOpensOn", switchOf (rig)->get());
        o->setProperty ("oldWrittenAgainTheSame", rig.p.createState()->toString (text) == before);
        o->setProperty ("oldWrittenAgain", rig.p.createState()->toString (text));

        turn (rig, false);
        const auto off = rig.p.createState();
        o->setProperty ("offText", off->toString (text));
        o->setProperty ("offWritten", off->toString (text).contains (" volume=\"5.00\" ampOn=\"0\" cabOn=\"1\""));
        o->setProperty ("offReadBack", other.p.setState (*off) && ! switchOf (other)->get());
        MemoryBlock block;
        rig.p.getStateInformation (block);
        turn (fresh, true);
        fresh.p.setStateInformation (block.getData(), (int) block.getSize());
        o->setProperty ("offThroughTheHost", ! switchOf (fresh)->get());

        // presets
        turn (rig, true);
        int index = -2;
        bool edited = true;
        o->setProperty ("presetSaved", savePreset (rig.p, "Power on"));
        const auto file = [] (const String& name)
        {
            for (const auto& f : presetFiles())
                if (f.name == name)
                    return f.file;

            return File();
        };
        presetStatus (rig.p, presetFiles(), index, edited);
        o->setProperty ("onItUnedited", index >= 0 && ! edited);
        o->setProperty ("presetOnHasNone", ! file ("Power on").loadFileAsString().contains ("ampOn"));
        turn (rig, false);
        presetStatus (rig.p, presetFiles(), index, edited);
        o->setProperty ("editedWhenSwitchedOff", index >= 0 && edited);
        turn (rig, true);
        presetStatus (rig.p, presetFiles(), index, edited);
        o->setProperty ("uneditedWhenBackOn", index >= 0 && ! edited);
        turn (rig, false);
        o->setProperty ("presetOffSaved", savePreset (rig.p, "Power off"));
        o->setProperty ("presetOffHoldsIt", file ("Power off").loadFileAsString().contains ("ampOn=\"0\""));
        presetStatus (rig.p, presetFiles(), index, edited);
        o->setProperty ("onOffPresetUnedited", index >= 0 && ! edited);
        o->setProperty ("onPresetLoaded", loadPreset (rig.p, file ("Power on")));
        o->setProperty ("onPresetTurnsItOn", switchOf (rig)->get());
        o->setProperty ("offPresetLoaded", loadPreset (rig.p, file ("Power off")));
        o->setProperty ("offPresetTurnsItOff", ! switchOf (rig)->get());
        root->setProperty ("settings", var (o));
    }

    // 3. Heard: an amp sound playing, Gain, Bass and Volume well off their middles; switched off while the tone plays,
    //    played on, switched on again. Then the same with a cab; with Volume at 5 (nothing to put in order: the
    //    crossing alone); and with Volume at its two ends, where the crossing and Volume's own ramp made together
    //    would be a bump (a quiet amp at Volume 10: the tone past it at the amp's Volume; a loud amp at Volume 1).
    struct Heard { const char* key; String cabId; float gain, volume; };

    for (const auto& [key, cabId, gain, volume] : { Heard { "sound", String(), 0.8f, 0.8f }, Heard { "withCab", cab, 0.8f, 0.8f }, Heard { "volumeAtFive", String(), 0.8f, 0.5f },
                                                    Heard { "volumeAtTen", String(), 0.1f, 1.0f }, Heard { "volumeAtOne", String(), 0.8f, 0.1f } })
    {
        Rig rig (library);
        auto o = new DynamicObject();
        o->setProperty ("arrived", with (rig, a2, cabId));
        named (rig.p, "Gain")->setValueNotifyingHost (gain);
        named (rig.p, "Bass")->setValueNotifyingHost (0.9f);
        named (rig.p, "Volume")->setValueNotifyingHost (volume);
        rig.play (0.5, 0.2f);

        std::vector<float> out;
        rig.play (0.3, 0.2f, &out);
        auto at = out.size();
        const auto passedBefore = rig.p.ampPiecesPassed();
        heapCalls = 0;
        turn (rig, false);
        rig.play (0.7, 0.2f, &out);
        auto off = changeHeard (out, at);
        off->setProperty ("heapCalls", (int) heapCalls.load());
        o->setProperty ("off", var (off.get()));

        // off and settled: the tone as it went in (with no cab), and the amp sound no longer run
        out.clear();
        const auto passedSettled = rig.p.ampPiecesPassed();
        heapCalls = 0;
        rig.play (0.5, 0.2f, &out);
        o->setProperty ("offFarthestFromInput", fromInput (rig, out, 0.2f));
        o->setProperty ("offRms", rmsOf (out, 0, out.size()));
        o->setProperty ("offHeapCalls", (int) heapCalls.load());
        o->setProperty ("piecesPassedWhileFading", passedSettled - passedBefore);
        o->setProperty ("piecesPassedInHalfASecond", rig.p.ampPiecesPassed() - passedSettled);
        o->setProperty ("piecesInHalfASecond", (int) (0.5 * rate) / rig.block);

        // the knobs of the head do nothing while it is off (they are passed by), and Output level still does
        named (rig.p, "Gain")->setValueNotifyingHost (0.3f);
        named (rig.p, "Volume")->setValueNotifyingHost (0.2f);
        named (rig.p, "Treble")->setValueNotifyingHost (0.9f);
        rig.play (0.3, 0.2f);
        out.clear();
        rig.play (0.2, 0.2f, &out);
        o->setProperty ("offRmsKnobsMoved", rmsOf (out, 0, out.size()));
        auto* level = dynamic_cast<AudioParameterFloat*> (named (rig.p, "Output level"));
        level->setValueNotifyingHost (level->convertTo0to1 (-6.0f));
        rig.play (0.3, 0.2f);
        out.clear();
        rig.play (0.2, 0.2f, &out);
        o->setProperty ("offRmsOutputDown6", rmsOf (out, 0, out.size()));
        level->setValueNotifyingHost (level->convertTo0to1 (0.0f));
        named (rig.p, "Gain")->setValueNotifyingHost (gain);
        named (rig.p, "Volume")->setValueNotifyingHost (volume);
        named (rig.p, "Treble")->setValueNotifyingHost (0.5f);
        rig.play (0.3, 0.2f);

        out.clear();
        rig.play (0.3, 0.2f, &out);
        at = out.size();
        heapCalls = 0;
        turn (rig, true);
        rig.play (0.7, 0.2f, &out);
        auto on = changeHeard (out, at);
        on->setProperty ("heapCalls", (int) heapCalls.load());
        o->setProperty ("on", var (on.get()));
        o->setProperty ("badBlocks", rig.p.badBlocks());
        root->setProperty (key, var (o));
    }

    // 4. On, the amp is the amp it was before it had the switch, bit for bit: the print amp_engine.py holds from the
    //    build before the Input knob (a second of the tone through the script's first amp sound, from rest), by an amp
    //    whose switch was never touched and by one that was switched off, played, and switched on again.
    {
        auto o = new DynamicObject();
        Rig plain (library), other (library);
        o->setProperty ("arrived", with (plain, a2) && with (other, a2));
        turn (other, false);
        other.play (0.6, 0.3f);
        turn (other, true);
        other.play (0.6, 0.3f);
        const auto first = fromRest (plain, 1.0, 0.2f), second = fromRest (other, 1.0, 0.2f);
        o->setProperty ("printPlain", printOf (first));
        o->setProperty ("printAgain", printOf (second));
        o->setProperty ("rms", rmsOf (first, 0, first.size()));
        root->setProperty ("prints", var (o));
    }

    // 5. Switched every block, in blocks of 64 and then of every length from 1 to 64, a tone playing: numbers, no
    //    step larger than the two sounds make, nothing on the heap.
    {
        Rig rig (library);
        auto o = new DynamicObject();
        o->setProperty ("arrived", with (rig, a2, cab));
        std::vector<float> steady, out;
        rig.play (0.3, 0.2f, &steady);
        const auto stepOn = stepOf (steady, steady.size() / 2, steady.size());
        turn (rig, false);
        rig.play (0.5, 0.2f);
        steady.clear();
        rig.play (0.3, 0.2f, &steady);
        const auto stepOff = stepOf (steady, steady.size() / 2, steady.size());
        heapCalls = 0;
        auto state = false;

        for (int i = 0; i < 600; ++i)
        {
            // (every block, then every third, seventh, twentieth: fades cut short, fades that end, rests cut short)
            if (i < 200 || (i < 350 && i % 3 == 0) || (i < 480 && i % 7 == 0) || i % 20 == 0)
                turn (rig, state = ! state);

            rig.run (i < 300 ? 64 : 1 + (i * 37) % 64, 0.2f, &out);
        }

        turn (rig, true);
        rig.play (0.3, 0.2f, &out);
        o->setProperty ("stepOn", stepOn);
        o->setProperty ("stepOff", stepOff);
        o->setProperty ("stepDuring", stepOf (out, 0, out.size()));
        o->setProperty ("finite", allFinite (out));
        o->setProperty ("heapCalls", (int) heapCalls.load());
        o->setProperty ("badBlocks", rig.p.badBlocks());
        root->setProperty ("rapid", var (o));
    }

    // 6. Another amp sound chosen while the head is off: taken, and not heard. Switched on, it is the new sound.
    {
        Rig rig (library), second (library);
        auto o = new DynamicObject();
        auto arrived = with (rig, a2) && with (second, a2b);
        turn (rig, false);
        rig.play (0.6, 0.2f);
        std::vector<float> out;
        rig.play (0.3, 0.2f, &out);
        const auto at = out.size();
        const auto swaps = rig.p.swapsDone();
        heapCalls = 0;
        rig.p.setAmpSound (a2b);
        arrived = rig.settle (swaps + 1, 0.2f, &out) && arrived;
        rig.play (0.3, 0.2f, &out);
        auto h = changeHeard (out, at);
        h->setProperty ("heapCalls", (int) heapCalls.load());
        h->setProperty ("farthestFromInput", fromInput (rig, out, 0.2f));
        h->setProperty ("taken", rig.p.swapsDone() > swaps);
        o->setProperty ("swap", var (h.get()));
        turn (rig, true);
        rig.play (0.6, 0.2f);
        second.play (0.6, 0.2f);
        std::vector<float> x, y;
        rig.play (0.3, 0.2f, &x);
        second.play (0.3, 0.2f, &y);
        o->setProperty ("rmsOnAfter", rmsOf (x, 0, x.size()));
        o->setProperty ("rmsOfThatSound", rmsOf (y, 0, y.size()));
        o->setProperty ("arrived", arrived);
        root->setProperty ("swapWhileOff", var (o));
    }

    // 7. Off before it ever plays (settings read, then prepared, as a band's file is opened): past the amp from the
    //    first sample. And with no amp sound chosen, off, the instrument passes as it comes too.
    {
        auto o = new DynamicObject();
        Rig rig (library), none (library);
        o->setProperty ("arrived", with (rig, a2) && with (none, {}));
        auto settings = rig.p.createState();
        settings->setAttribute ("ampOn", 0);
        rig.p.setState (*settings);
        rig.p.prepareToPlay (rate, rig.block);
        std::vector<float> out;
        rig.n = 0;
        rig.play (0.2, 0.2f, &out);
        o->setProperty ("farthestFromInput", fromInput (rig, out, 0.2f, 480));
        o->setProperty ("farthestFromInputFromTheFirstSample", fromInput (rig, out, 0.2f));
        turn (none, false);
        none.play (0.5, 0.2f);
        out.clear();
        none.play (0.2, 0.2f, &out);
        o->setProperty ("noSoundFarthestFromInput", fromInput (none, out, 0.2f));
        root->setProperty ("startsOff", var (o));
    }

    root->setProperty ("done", true);
    return report.replaceWithText (JSON::toString (keep)) ? String() : String ("the report could not be written");
}

String runOfflineTests (const File& folder, const File& report)
{
    if (const auto list = SystemStats::getEnvironmentVariable ("LIVEROOM_AMP_MEASURE", {}); list.isNotEmpty())
        return measureFiles (folder, report, StringArray::fromTokens (list, "|", ""));

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_AMP_WEIGHTS", {}).isNotEmpty())
        return weightFiles (folder, report);

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_AMP_POWER", {}).isNotEmpty())
        return powerTests (folder, report);

    // (as the audio thread would run it: on the fast cores)
   #if JUCE_WINDOWS
    const platform::MeasuringPriority asTheAudioThread;   // (raised and never throttled, Source/win/PlatformWin.cpp; no heap hook: see NotCounted above)
   #else
    pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0);
    const auto previousLogger = malloc_logger;
    malloc_logger = countHeap;
    const ScopeGuard restore { [previousLogger] { malloc_logger = previousLogger; } };
   #endif

    auto root = new DynamicObject();
    const var keep (root);
    Library library (folder.getChildFile ("library"));
    const auto made = folder.getChildFile ("made");

    // 1. Files a player adds: accepted, or refused in a sentence.
    auto added = new DynamicObject();
    std::map<String, Added> got;

    for (const auto& name : StringArray { "a2.nam", "a2b.nam", "a1_standard.nam", "a1_nano.nam", "a1_44k.nam", "speaker.nam", "heavy.nam", "wild.nam", "convnet.nam", "convnet_inside.nam", "junk.nam", "cab.wav", "cab2.wav", "cab_long.wav", "junk.wav", "notes.txt" })
    {
        const auto a = library.addNow (made.getChildFile (name), {});
        got[name] = a;
        auto o = new DynamicObject();
        o->setProperty ("ok", a.ok);
        o->setProperty ("error", a.error);
        o->setProperty ("detail", a.detail);
        o->setProperty ("id", a.sound.id);
        o->setProperty ("name", a.sound.name);
        o->setProperty ("cab", a.sound.cab);
        o->setProperty ("includesSpeaker", a.sound.includesSpeaker);
        o->setProperty ("costPercent", a.costPercent);
        o->setProperty ("inFolder", a.ok && library.fileOf (a.sound).existsAsFile());
        added->setProperty (name, var (o));
    }

    root->setProperty ("added", var (added));
    const auto again = library.addNow (made.getChildFile ("a2.nam"), "Another name");
    root->setProperty ("addedTwiceKeepsName", again.ok && again.sound.name == got["a2.nam"].sound.name && library.sounds (false).size() == 5);
    root->setProperty ("ampSounds", library.sounds (false).size());
    root->setProperty ("cabs", library.sounds (true).size());

    const auto a2 = got["a2.nam"].sound.id, a2b = got["a2b.nam"].sound.id, a1 = got["a1_standard.nam"].sound.id;
    const auto cab = got["cab.wav"].sound.id, cab2 = got["cab2.wav"].sound.id;

    // 2. No amp sound chosen: the instrument passes clean, with no delay. Then a sound: heard, finite.
    {
        Rig rig (library);
        const auto arrived = rig.settle (1);
        std::vector<float> out;
        heapCalls = 0;
        rig.play (0.5, 0.2f, &out);
        auto worst = 0.0;

        for (size_t i = 0; i < out.size(); ++i)
            worst = jmax (worst, (double) std::abs (out[i] - 0.2f * (float) std::sin (MathConstants<double>::twoPi * (double) ((rig.n - (int64) out.size() + (int64) i) % tonePeriod) / tonePeriod)));

        auto o = new DynamicObject();
        o->setProperty ("arrived", arrived);
        o->setProperty ("farthestFromInput", worst);
        o->setProperty ("heapCalls", (int) heapCalls.load());
        o->setProperty ("status", rig.p.status());
        o->setProperty ("latency", rig.p.getLatencySamples());
        root->setProperty ("clean", var (o));

        rig.p.setAmpSound (a2);
        const auto loaded = rig.settle (2);
        out.clear();
        heapCalls = 0;
        rig.play (1.0, 0.2f, &out);
        auto s = new DynamicObject();
        s->setProperty ("arrived", loaded);
        s->setProperty ("rms", rmsOf (out, 0, out.size()));
        s->setProperty ("peak", peakOf (out, 0, out.size()));
        s->setProperty ("finite", allFinite (out));
        s->setProperty ("badBlocks", rig.p.badBlocks());
        s->setProperty ("heapCalls", (int) heapCalls.load());
        s->setProperty ("repeats", stepOf (out, 0, out.size()) > 0.0 && std::abs (out[out.size() - 1] - out[out.size() - 1 - (size_t) tonePeriod]) < 1.0e-5);
        s->setProperty ("status", rig.p.status());
        s->setProperty ("inputPeak", rig.p.readInputPeak());
        s->setProperty ("outputPeak", rig.p.readOutputPeak());
        root->setProperty ("sound", var (s));

        // 3. Another amp sound while the tone plays: a dip, no click, nothing on the heap.
        out.clear();
        rig.play (0.2, 0.2f, &out);
        const auto at = out.size();
        const auto swapsBefore = rig.p.swapsDone();
        heapCalls = 0;
        rig.p.setAmpSound (a2b);
        const auto swapped = rig.settle (swapsBefore + 1, 0.2f, &out);
        rig.play (0.2, 0.2f, &out);
        auto heard = changeHeard (out, at);
        heard->setProperty ("arrived", swapped);
        heard->setProperty ("heapCalls", (int) heapCalls.load());
        root->setProperty ("swap", var (heard.get()));

        // 4. A cab, then another, while it plays.
        for (const auto& [key, id] : { std::pair<const char*, String> { "firstCab", cab }, { "otherCab", cab2 }, { "noCab", String() } })
        {
            out.clear();
            rig.play (0.2, 0.2f, &out);
            const auto from = out.size();
            const auto before = rig.p.swapsDone();
            heapCalls = 0;
            rig.p.setCab (id);
            const auto done = rig.settle (before + 1, 0.2f, &out);
            rig.play (0.3, 0.2f, &out);
            auto h = changeHeard (out, from);
            h->setProperty ("arrived", done);
            h->setProperty ("heapCalls", (int) heapCalls.load());
            root->setProperty (key, var (h.get()));
        }

        // 5. Knobs and switches moved while it plays: nothing on the heap, no click (every one is ramped or eased).
        //    Each on its own, to its top, to its bottom and back to where it starts: the largest step from one sample
        //    to the next in the 150 ms after the move, against the largest in the steady sound either side of it.
        rig.p.setCab (cab);
        rig.settle (rig.p.swapsDone() + 1);
        heapCalls = 0;
        Array<var> moved;
        auto allFiniteHere = true;

        auto* boostSwitch = named (rig.p, "Boost");
        moved.add (boostSwitch->getName (40));   // (the first entry: which switch was taken for the Boost's)

        for (auto* p : rig.p.getParameters())
        {
            // (the Boost's two knobs do nothing while it is off: they are moved with it on)
            const auto needsBoost = p->getName (40) == "Drive" || p->getName (40) == "Tight";
            boostSwitch->setValueNotifyingHost (needsBoost ? 1.0f : boostSwitch->getDefaultValue());
            auto worst = 0.0, loudest = 0.0;
            out.clear();
            rig.play (0.3, 0.2f, &out);

            for (const auto value : { 1.0f, 0.0f, p->getDefaultValue() })
            {
                const auto at = out.size();
                p->setValueNotifyingHost (value);
                rig.play (0.45, 0.2f, &out);
                const auto steady = jmax (stepOf (out, at - 2400, at), stepOf (out, out.size() - 2400, out.size()));
                const auto during = stepOf (out, at, at + 7200);
                worst = jmax (worst, during / (steady + 1.0e-7));
                loudest = jmax (loudest, peakOf (out, at, out.size()));
            }

            allFiniteHere = allFiniteHere && allFinite (out);
            auto o = new DynamicObject();
            o->setProperty ("name", p->getName (40));
            o->setProperty ("worstStepRatio", worst);
            o->setProperty ("loudest", loudest);
            moved.add (var (o));
        }

        boostSwitch->setValueNotifyingHost (boostSwitch->getDefaultValue());

        // (all of them at once, three times over)
        out.clear();
        rig.play (0.2, 0.2f, &out);
        const auto from = out.size();

        for (int round = 0; round < 6; ++round)
        {
            for (auto* p : rig.p.getParameters())
                p->setValueNotifyingHost (round % 2 == 0 ? (round == 0 ? 1.0f : 0.0f) : p->getDefaultValue());

            rig.play (0.25, 0.2f, &out);
        }

        rig.play (0.6, 0.2f, &out);
        auto k = changeHeard (out, from);
        k->setProperty ("heapCalls", (int) heapCalls.load());
        k->setProperty ("each", moved);
        k->setProperty ("eachFinite", allFiniteHere);
        root->setProperty ("knobs", var (k.get()));

        // The gate: a tone 10 dB under where it opens is shut out; with the gate switched off it is heard.
        {
            auto* gateOn = named (rig.p, "Gate on");
            std::vector<float> shut, open;
            rig.play (0.8, 0.0001f);
            rig.play (0.3, 0.0001f, &shut);
            gateOn->setValueNotifyingHost (0.0f);
            rig.play (0.5, 0.0001f);
            rig.play (0.3, 0.0001f, &open);
            gateOn->setValueNotifyingHost (1.0f);
            rig.play (0.3, 0.2f);
            auto g = new DynamicObject();
            g->setProperty ("switch", gateOn->getName (40));
            g->setProperty ("rmsShut", rmsOf (shut, 0, shut.size()));
            g->setProperty ("rmsOpen", rmsOf (open, 0, open.size()));
            root->setProperty ("gate", var (g));
        }

        // 6. Blocks of every length, also longer than anything prepared for.
        heapCalls = 0;
        out.clear();

        for (int length : { 1, 7, 63, 64, 65, 100, 512, 1000, 4096, 3 })
            rig.run (length, 0.2f, &out);

        auto b = new DynamicObject();
        b->setProperty ("finite", allFinite (out));
        b->setProperty ("heapCalls", (int) heapCalls.load());
        b->setProperty ("rms", rmsOf (out, 0, out.size()));
        root->setProperty ("blocks", var (b));
    }

    // 7. The settings: there and back byte for byte; handed back unchanged, nothing is loaded again; a preset.
    {
        Rig one (library), two (library);
        one.p.setAmpSound (a2b);
        one.p.setCab (cab2);
        auto& params = one.p.getParameters();

        for (int i = 0; i < params.size(); ++i)
            params[i]->setValueNotifyingHost (std::fmod (0.137f * (float) (i + 1), 1.0f));

        // (The head's switch, new on 2026-12-17, took the place in this row that set the cab's switch off, and would
        //  itself be off: the amp passed by, so that "a sound that is not on this Mac" below would be the instrument
        //  heard past the amp, not silence. The two switches as this part has always had them: the head on, the cab
        //  off. The head off, in settings and by ear, is Tests/amp_power.py.)
        named (one.p, "Amp")->setValueNotifyingHost (1.0f);
        named (one.p, "Cab")->setValueNotifyingHost (0.0f);

        one.settle (2);
        MemoryBlock a, b, c;
        one.p.getStateInformation (a);
        two.p.setStateInformation (a.getData(), (int) a.getSize());
        two.p.getStateInformation (b);
        two.settle (2);
        const auto swaps = two.p.swapsDone();
        two.p.setStateInformation (a.getData(), (int) a.getSize());
        two.play (0.3, 0.2f);
        two.p.getStateInformation (c);
        std::vector<float> x, y;
        one.p.reset();   // (Transpose is on in these settings, and where its tap stands depends on everything played
        two.p.reset();   //  before: both start again from nothing, as a host does it, and are then heard alike)
        one.n = two.n = 0;
        one.play (0.5, 0.2f, &x);
        two.play (0.5, 0.2f, &y);

        auto o = new DynamicObject();
        o->setProperty ("bytes", (int) a.getSize());
        o->setProperty ("same", a == b && a == c);
        o->setProperty ("text", one.p.createState()->toString (XmlElement::TextFormat().singleLine()));
        o->setProperty ("handedBackLoadsNothing", two.p.swapsDone() == swaps && ! two.p.isLoading());
        o->setProperty ("soundsAlike", std::abs (rmsOf (x, x.size() / 2, x.size()) - rmsOf (y, y.size() / 2, y.size())) < 1.0e-4 * (rmsOf (x, x.size() / 2, x.size()) + 1.0e-9) + 1.0e-7);
        root->setProperty ("settings", var (o));

        auto pr = new DynamicObject();
        int index = -2;
        bool edited = true;
        pr->setProperty ("saved", savePreset (one.p, "Test one"));
        presetStatus (one.p, presetFiles(), index, edited);
        pr->setProperty ("listed", presetFiles().size());
        pr->setProperty ("onIt", index == 0 && ! edited);
        named (one.p, "Gate")->setValueNotifyingHost (0.9f);
        presetStatus (one.p, presetFiles(), index, edited);
        pr->setProperty ("editedAfterAKnob", index == 0 && edited);
        pr->setProperty ("loaded", presetFiles().size() == 1 && loadPreset (one.p, presetFiles().getReference (0).file));
        presetStatus (one.p, presetFiles(), index, edited);
        pr->setProperty ("backOnIt", index == 0 && ! edited);
        presetStatus (two.p, presetFiles(), index, edited);
        pr->setProperty ("anotherAmpIsNotOnIt", index == -1);
        root->setProperty ("preset", var (pr));

        // a sound that is not on this Mac: silent, named, and still named in what is saved
        Rig three (library);
        auto xml = one.p.createState();
        xml->setAttribute ("amp", String::repeatedString ("ab", 32));
        xml->setAttribute ("ampName", "Somebody's amp");
        three.p.setState (*xml);
        three.settle (2);
        std::vector<float> silent;
        three.play (0.3, 0.2f, &silent);
        auto m = new DynamicObject();
        m->setProperty ("status", three.p.status());
        m->setProperty ("peak", peakOf (silent, 0, silent.size()));
        m->setProperty ("stillNamed", three.p.createState()->getStringAttribute ("amp") == String::repeatedString ("ab", 32)
                                          && three.p.createState()->getStringAttribute ("ampName") == "Somebody's amp");
        root->setProperty ("missing", var (m));

        // a sound captured with its speaker switches the cab off when a person chooses it, and the next one on again
        Rig four (library);
        auto* cabSwitch = four.p.getParameters().getLast();
        const auto startsOn = cabSwitch->getValue() > 0.5f;
        four.p.setAmpSound (got["speaker.nam"].sound.id);
        const auto offForSpeaker = cabSwitch->getValue() < 0.5f;
        four.p.setAmpSound (a2);
        auto sp = new DynamicObject();
        sp->setProperty ("cabSwitch", cabSwitch->getName (40));
        sp->setProperty ("works", startsOn && offForSpeaker && cabSwitch->getValue() > 0.5f);
        root->setProperty ("speaker", var (sp));
        four.settle (1);
    }

    // 8. An amp sound that gives numbers that are not numbers (put in the folder past the checks): silence, counted.
    {
        const auto wild = made.getChildFile ("wild.nam");
        const auto id = String::repeatedString ("cd", 32);
        wild.copyFileTo (library.folder().getChildFile (id + ".nam"));
        Library second (library.folder());
        Rig rig (second);
        rig.p.setAmpSound (id);
        const auto arrived = rig.settle (1, 0.5f);
        std::vector<float> out;
        rig.play (0.5, 0.5f, &out);
        auto o = new DynamicObject();
        o->setProperty ("arrived", arrived);
        o->setProperty ("listedWithoutIndex", second.find (id).has_value());
        o->setProperty ("finite", allFinite (out));
        o->setProperty ("peak", peakOf (out, 0, out.size()));
        o->setProperty ("badBlocks", rig.p.badBlocks());
        root->setProperty ("wild", var (o));
        library.folder().getChildFile (id + ".nam").deleteFile();
    }

    // 8b. An amp sound of a kind that touches the heap while it plays (a "ConvNet"), put in the folder past the checks:
    //     never built into something playable. Silence, a sentence, and nothing on the heap in the audio thread.
    {
        const auto id = String::repeatedString ("ef", 32);
        made.getChildFile ("convnet.nam").copyFileTo (library.folder().getChildFile (id + ".nam"));
        Library second (library.folder());
        Rig rig (second);
        rig.p.setAmpSound (id);
        const auto arrived = rig.settle (1, 0.5f);
        std::vector<float> out;
        heapCalls = 0;
        rig.play (0.5, 0.5f, &out);
        auto o = new DynamicObject();
        o->setProperty ("arrived", arrived);
        o->setProperty ("heapCalls", (int) heapCalls.load());
        o->setProperty ("peak", peakOf (out, 0, out.size()));
        o->setProperty ("status", rig.p.status());
        root->setProperty ("heapKind", var (o));
        library.folder().getChildFile (id + ".nam").deleteFile();
    }

    // 9. A device that is not at 48 kHz: silent, and it says so; back at 48 kHz the sound is back.
    {
        Rig rig (library);
        rig.settle (1);
        rig.p.setAmpSound (a2);
        rig.settle (2);
        rig.p.prepareToPlay (44100.0, 64);
        rig.settle (rig.p.swapsDone() + 1);
        std::vector<float> off, on;
        rig.play (0.3, 0.2f, &off);
        const auto said = rig.p.status();
        rig.p.prepareToPlay (rate, 64);
        rig.settle (rig.p.swapsDone() + 1);
        rig.play (0.3, 0.2f, &on);
        auto o = new DynamicObject();
        o->setProperty ("status", said);
        o->setProperty ("peakAt44", peakOf (off, 0, off.size()));
        o->setProperty ("rmsBackAt48", rmsOf (on, 0, on.size()));
        o->setProperty ("statusBack", rig.p.status());

        // (the device's block size changed, the rate not: nothing is loaded again and the sound stays)
        const auto swaps = rig.p.swapsDone();
        rig.p.prepareToPlay (rate, 512);
        on.clear();
        rig.play (0.3, 0.2f, &on);
        o->setProperty ("blockSizeChangeKeepsSound", rig.p.swapsDone() == swaps && rmsOf (on, on.size() / 2, on.size()) > 1.0e-5);
        root->setProperty ("otherRate", var (o));
    }

    // 10. What it costs: the whole amp (gate, boost off, amp sound, tone, cab, levels), Full and Lite, and its parts.
    {
        Array<var> costs;
        const auto measure = [&] (const String& what, const String& ampId, const String& cabId, int instances, int block, int semitones = 0)
        {
            auto c = costOf (library, ampId, cabId, instances, block, semitones);
            c.getDynamicObject()->setProperty ("what", what);
            costs.add (c);
        };

        setQuality (Quality::full);
        measure ("A2 Full with cab", a2, cab, 1, 64);
        measure ("A2 Full with cab", a2, cab, 6, 64);
        measure ("A2 Full with cab", a2, cab, 6, 512);
        measure ("A2 Full, no cab", a2, {}, 1, 64);
        measure ("no amp sound, cab only (2048 samples)", {}, cab, 1, 64);
        measure ("no amp sound, cab only (a 0.2 s cab)", {}, got["cab_long.wav"].sound.id, 1, 64);
        measure ("no amp sound, no cab (gate, tone, levels)", {}, {}, 1, 64);
        measure ("A1 Standard with cab", a1, cab, 1, 64);
        measure ("A1 Standard with cab", a1, cab, 6, 64);
        measure ("no amp sound, no cab, Transpose -5", {}, {}, 1, 64, -5);   // (a steady tone: noise costs the search more, Tests/amp_transpose.py)
        measure ("no amp sound, no cab, Transpose +7", {}, {}, 1, 64, 7);
        measure ("A2 Full with cab, Transpose -5", a2, cab, 1, 64, -5);
        measure ("A2 Full with cab, Transpose -5", a2, cab, 6, 64, -5);
        setQuality (Quality::lite);
        measure ("A2 Lite with cab", a2, cab, 1, 64);
        measure ("A2 Lite with cab", a2, cab, 6, 64);
        setQuality (Quality::full);
        root->setProperty ("cost", costs);
    }

    // 11. Input: a level in dB before everything else in the amp (the gate's listening, the Boost, Gain, the amp sound).
    {
        auto o = new DynamicObject();
        const auto text = XmlElement::TextFormat().singleLine();
        heapCalls = 0;
        auto arrived = true;

        const auto with = [&arrived] (Rig& rig, const String& sound)
        {
            arrived = rig.settle (1) && arrived;

            if (sound.isNotEmpty())
            {
                rig.p.setAmpSound (sound);
                arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
            }
        };

        const auto boosted = [] (Rig& rig)
        {
            named (rig.p, "Boost")->setValueNotifyingHost (1.0f);
            named (rig.p, "Drive")->setValueNotifyingHost (0.7f);
            named (rig.p, "Tight")->setValueNotifyingHost (0.6f);
            named (rig.p, "Gain")->setValueNotifyingHost (0.7f);
        };

        // At 0 dB the amp is the amp it was before it had the knob, bit for bit: a second of the tone through an amp
        // sound, from rest, as it comes and with the Boost on, as fingerprints (amp_engine.py holds what they were in
        // the build before the knob). The first is made twice: by an amp whose Input was never touched, and by one
        // that played other things beforehand with Input at +6 dB and then had it put back to 0 dB the way a phone, a
        // scene or a preset does (through the plugin's 0-to-1 value, which gives 0.0000002 dB and not the number 0).
        {
            Rig plain (library), other (library), pedal (library);
            with (plain, a2);
            with (other, a2);
            with (pedal, a2);
            boosted (pedal);
            auto* knob = named (other.p, "Input level");

            if (knob != nullptr)
                knob->setValueNotifyingHost (0.75f);

            for (int i = 0; i < 40; ++i)
                other.run (100 + i, 0.5f);

            if (knob != nullptr)
            {
                knob->setValueNotifyingHost (knob->getDefaultValue());
                o->setProperty ("zeroThroughTheHost", (double) dynamic_cast<AudioParameterFloat*> (knob)->get());
                named (pedal.p, "Input level")->setValueNotifyingHost (knob->getDefaultValue());
            }

            const auto first = fromRest (plain, 1.0, 0.2f), second = fromRest (other, 1.0, 0.2f), third = fromRest (pedal, 1.0, 0.2f);
            o->setProperty ("printPlain", printOf (first));
            o->setProperty ("printAgain", printOf (second));
            o->setProperty ("printBoosted", printOf (third));
            o->setProperty ("rmsPlain", rmsOf (first, 0, first.size()));
            o->setProperty ("rmsBoosted", rmsOf (third, 0, third.size()));
        }

        Rig fresh (library);
        auto* input = dynamic_cast<AudioParameterFloat*> (named (fresh.p, "Input level"));
        o->setProperty ("there", input != nullptr);
        o->setProperty ("freshSettings", fresh.p.createState()->toString (text));

        if (input != nullptr)
        {
            const auto inputOf = [] (Rig& rig)   { return dynamic_cast<AudioParameterFloat*> (named (rig.p, "Input level")); };
            const auto setDb = [&inputOf] (Rig& rig, float db)
            {
                auto* p = inputOf (rig);
                p->setValueNotifyingHost (p->convertTo0to1 (db));
                return p->get();
            };

            o->setProperty ("first", fresh.p.getParameters()[0] == input);
            o->setProperty ("lowest", input->range.start);
            o->setProperty ("highest", input->range.end);
            o->setProperty ("startsAt", input->convertFrom0to1 (named (fresh.p, "Input level")->getDefaultValue()));
            o->setProperty ("reads", input->getCurrentValueAsText());
            o->setProperty ("unit", input->getLabel());

            // +6 dB is the tone played 6 dB harder, sample for sample, with the Boost on: so the knob stands before the
            // gate's listening, the Boost, Gain and the amp sound, and after the meter (which reads the same either way).
            {
                Rig up (library), harder (library), asItWas (library);

                for (auto* r : { &up, &harder, &asItWas })
                {
                    with (*r, a2);
                    boosted (*r);
                }

                const auto db = setDb (up, 6.0f);
                harder.scale = Decibels::decibelsToGain (db);
                const auto a = fromRest (up, 0.5, 0.05f);
                const auto meterUp = up.p.readInputPeak();
                const auto b = fromRest (harder, 0.5, 0.05f);
                const auto meterHarder = harder.p.readInputPeak();
                const auto c = fromRest (asItWas, 0.5, 0.05f);
                auto farthest = 0.0, fromZero = 0.0;

                for (size_t i = 0; i < a.size(); ++i)
                {
                    farthest = jmax (farthest, (double) std::abs (a[i] - b[i]));
                    fromZero = jmax (fromZero, (double) std::abs (a[i] - c[i]));
                }

                o->setProperty ("sixDb", db);
                o->setProperty ("farthestFromPlayingHarder", farthest);
                o->setProperty ("farthestFromZeroDb", fromZero);
                o->setProperty ("rmsAtSix", rmsOf (a, a.size() / 2, a.size()));
                o->setProperty ("rmsAtZero", rmsOf (c, c.size() / 2, c.size()));
                o->setProperty ("meterAtSix", meterUp);
                o->setProperty ("meterPlayedHarder", meterHarder);
                o->setProperty ("finite", allFinite (a) && allFinite (b) && allFinite (c));
            }

            // The gate listens after the knob: a tone 10 dB under where the gate opens is shut out at 0 dB and heard at +12.
            {
                Rig quiet (library);
                with (quiet, a2);
                std::vector<float> shut, open;
                quiet.play (0.8, 0.0001f);
                quiet.play (0.3, 0.0001f, &shut);
                setDb (quiet, 12.0f);
                quiet.play (0.8, 0.0001f);
                quiet.play (0.3, 0.0001f, &open);
                o->setProperty ("gateRmsAtZero", rmsOf (shut, 0, shut.size()));
                o->setProperty ("gateRmsAtTwelve", rmsOf (open, 0, open.size()));
            }

            // With no amp sound it is a level and nothing else. And thrown from end to end while the tone is at its
            // peak (the worst moment for a level to jump): ramped, so no step larger than the tone's own.
            {
                Rig clean (library);
                with (clean, {});
                const auto zero = fromRest (clean, 0.3, 0.2f);
                setDb (clean, 6.0f);
                const auto six = fromRest (clean, 0.3, 0.2f);
                setDb (clean, -12.0f);
                const auto low = fromRest (clean, 0.3, 0.2f);
                const auto half = zero.size() / 2;
                o->setProperty ("cleanSixOverZero", rmsOf (six, half, six.size()) / rmsOf (zero, half, zero.size()));
                o->setProperty ("cleanLowOverZero", rmsOf (low, half, low.size()) / rmsOf (zero, half, zero.size()));

                auto worst = 0.0;
                auto rampSamples = 0;

                for (const auto to : { 12.0f, -12.0f, 0.0f })
                {
                    std::vector<float> out;
                    clean.play (0.3, 0.2f, &out);

                    while (clean.n % tonePeriod != tonePeriod / 4)
                        clean.run (1, 0.2f, &out);

                    const auto at = out.size();
                    setDb (clean, to);
                    clean.play (0.4, 0.2f, &out);
                    const auto steady = jmax (stepOf (out, at - 2400, at), stepOf (out, out.size() - 2400, out.size()));
                    worst = jmax (worst, stepOf (out, at, at + 7200) / (steady + 1.0e-9));

                    // how long the level took to arrive: the last sample that is not yet what it is a period later
                    // (to a ten-thousandth of the level: the tone controls' own rounding is a hundred times smaller)
                    auto last = at;
                    const auto near = 1.0e-4f * (float) peakOf (out, out.size() - (size_t) tonePeriod, out.size());

                    for (auto i = out.size() - (size_t) tonePeriod; i > at; --i)
                        if (std::abs (out[i - 1] - out[i - 1 + (size_t) tonePeriod]) > near)
                        {
                            last = i;
                            break;
                        }

                    rampSamples = jmax (rampSamples, (int) (last - at));
                }

                o->setProperty ("jumpAtPeakStepRatio", worst);
                o->setProperty ("rampMs", 1000.0 * rampSamples / rate);
            }

            // Settings. An older build's (no Input in them) mean 0 dB, and are the same bytes when written again.
            {
                // (as the build before the knob wrote a fresh amp's, with a few knobs moved: `freshSettings` there)
                const String before ("<?xml version=\"1.0\" encoding=\"UTF-8\"?> <LiveRoomAmp version=\"1\" amp=\"\" ampName=\"\" cab=\"\" cabName=\"\" preset=\"\" "
                                     "gate=\"-55.00\" gateOn=\"1\" output=\"-3.00\" boostOn=\"1\" drive=\"6.50\" tight=\"3.00\" gain=\"7.30\" bass=\"5.00\" "
                                     "middle=\"4.20\" treble=\"5.00\" presence=\"5.00\" volume=\"5.00\" cabOn=\"1\"/>");
                const auto old = parseXML (before);
                Rig rig (library), back (library);
                const auto was = setDb (rig, 6.0f);
                const auto atSix = rig.p.createState()->toString (text);
                o->setProperty ("writtenWhenNotZero", atSix.contains (" input=\"6.00\"") && std::abs (was - 6.0f) < 1.0e-5f);
                o->setProperty ("notWrittenAtZero", ! fresh.p.createState()->hasAttribute ("input"));
                o->setProperty ("oldRead", old != nullptr && rig.p.setState (*old));
                o->setProperty ("oldMeansDb", inputOf (rig)->get());

                if (old != nullptr)
                {
                    MemoryBlock then, now;
                    AudioProcessor::copyXmlToBinary (*old, then);
                    rig.p.getStateInformation (now);
                    o->setProperty ("oldSameBytes", then == now && rig.p.createState()->toString (text) == old->toString (text));
                    o->setProperty ("oldKeptItsKnobs", approximatelyEqual (dynamic_cast<AudioParameterFloat*> (named (rig.p, "Gain"))->get(), 7.3f));
                }

                MemoryBlock a, b;
                setDb (rig, -7.5f);
                rig.p.getStateInformation (a);
                back.p.setStateInformation (a.getData(), (int) a.getSize());
                back.p.getStateInformation (b);
                o->setProperty ("thereAndBack", a == b && std::abs (inputOf (back)->get() + 7.5f) < 1.0e-5f);
                o->setProperty ("thereAndBackText", back.p.createState()->toString (text));

                // Presets hold the sound; Input and Output level are the player's (the owner, 2026-12-12: "Keep with
                // player"). A preset's file holds neither, loading one leaves both as the player has them (an older
                // preset's file holds an output and may hold an input: read past), turning either never marks a
                // preset edited, and the player's own settings (what a scene hands back) still hold both.
                const auto statusOn = [] (Rig& r, const String& name, bool& edited)
                {
                    const auto list = presetFiles();
                    int index = -1;
                    presetStatus (r.p, list, index, edited);
                    return index >= 0 && list.getReference (index).name == name;
                };

                const auto fileOf = [] (const String& name)
                {
                    for (const auto& f : presetFiles())
                        if (f.name == name)
                            return f.file;

                    return File();
                };

                const auto floatOf = [] (Rig& r, const String& name)   { return dynamic_cast<AudioParameterFloat*> (named (r.p, name)); };
                const auto setOut = [&floatOf] (Rig& r, float db)      { auto* q = floatOf (r, "Output level"); q->setValueNotifyingHost (q->convertTo0to1 (db)); };
                const auto levels = [&floatOf] (Rig& r)                { return var (Array<var> { (double) floatOf (r, "Input level")->get(), (double) floatOf (r, "Output level")->get() }); };
                const auto gainOf = [&floatOf] (Rig& r)                { return (double) floatOf (r, "Gain")->get(); };

                auto edited = true;
                auto pr = new DynamicObject();

                // a preset from before the knob and before this rule (output="-3.00", no input), loaded by a player at +6 and +2
                setDb (rig, 6.0f);
                setOut (rig, 2.0f);
                pr->setProperty ("oldWritten", old != nullptr && presetFolder().createDirectory() && old->writeTo (presetFolder().getChildFile ("From before.xml")));
                pr->setProperty ("oldLoaded", loadPreset (rig.p, fileOf ("From before")));
                pr->setProperty ("oldLeftLevels", levels (rig));
                pr->setProperty ("oldBroughtGain", gainOf (rig));
                pr->setProperty ("oldOnItUnedited", statusOn (rig, "From before", edited) && ! edited);

                // one that holds an input as well (saved between the knob and this rule), loaded by a player at 0 and +4
                if (old != nullptr)
                {
                    XmlElement between (*old);
                    between.setAttribute ("input", "9.00");
                    pr->setProperty ("betweenWritten", between.writeTo (presetFolder().getChildFile ("From between.xml")));
                }

                setDb (rig, 0.0f);
                setOut (rig, 4.0f);
                pr->setProperty ("backAtZeroNotWritten", ! rig.p.createState()->hasAttribute ("input"));
                pr->setProperty ("betweenLoaded", loadPreset (rig.p, fileOf ("From between")));
                pr->setProperty ("betweenLeftLevels", levels (rig));
                pr->setProperty ("betweenOnItUnedited", statusOn (rig, "From between", edited) && ! edited);

                // turning either level does not mark the preset edited; a knob of the sound does
                setDb (rig, 3.0f);
                setOut (rig, -1.0f);
                pr->setProperty ("trimmedNotEdited", statusOn (rig, "From between", edited) && ! edited);
                floatOf (rig, "Gain")->setValueNotifyingHost (0.2f);
                pr->setProperty ("aKnobEdits", statusOn (rig, "From between", edited) && edited);

                // saved at +6 and -3: the file holds neither, the amp is on it, and the player's settings hold both
                setDb (rig, 6.0f);
                setOut (rig, -3.0f);
                pr->setProperty ("saved", savePreset (rig.p, "No levels"));
                const auto written = fileOf ("No levels").loadFileAsString();
                pr->setProperty ("fileText", written);
                pr->setProperty ("fileHoldsNeither", written.contains (" gain=\"2.00\"") && ! written.contains ("input=") && ! written.contains ("output="));
                pr->setProperty ("onItUnedited", statusOn (rig, "No levels", edited) && ! edited);
                const auto own = rig.p.createState();
                pr->setProperty ("settingsHoldBoth", own->getStringAttribute ("input") == "6.00" && own->getStringAttribute ("output") == "-3.00");

                // the player moves both and a knob, then loads it: the knob comes back, the levels stay
                setDb (rig, -2.0f);
                setOut (rig, 4.0f);
                floatOf (rig, "Gain")->setValueNotifyingHost (0.9f);
                pr->setProperty ("loaded", loadPreset (rig.p, fileOf ("No levels")));
                pr->setProperty ("loadedLeftLevels", levels (rig));
                pr->setProperty ("loadedGain", gainOf (rig));
                pr->setProperty ("loadedUnedited", statusOn (rig, "No levels", edited) && ! edited);

                // another player, with other levels, loads the band's preset
                Rig another (library);
                setDb (another, -7.5f);
                setOut (another, 1.5f);
                pr->setProperty ("anotherLoaded", loadPreset (another.p, fileOf ("No levels")));
                pr->setProperty ("anotherLeftLevels", levels (another));
                pr->setProperty ("anotherGain", gainOf (another));
                pr->setProperty ("anotherUnedited", statusOn (another, "No levels", edited) && ! edited);

                // a scene (the player's own settings handed back) still puts both levels back
                MemoryBlock scene;
                setDb (rig, 5.5f);
                setOut (rig, -6.0f);
                rig.p.getStateInformation (scene);
                setDb (rig, 0.0f);
                setOut (rig, 0.0f);
                rig.p.setStateInformation (scene.getData(), (int) scene.getSize());
                pr->setProperty ("sceneLevels", levels (rig));

                // "Put my edited ... back": the knobs as they were kept, the levels as the player has them now
                MemoryBlock kept;
                floatOf (rig, "Gain")->setValueNotifyingHost (0.35f);
                setDb (rig, 1.0f);
                setOut (rig, -2.0f);
                rig.p.getStateInformation (kept);
                pr->setProperty ("againLoaded", loadPreset (rig.p, fileOf ("No levels")));
                setDb (rig, 4.0f);
                setOut (rig, 3.0f);
                pr->setProperty ("putBack", putBack (rig.p, kept));
                pr->setProperty ("putBackGain", gainOf (rig));
                pr->setProperty ("putBackLevels", levels (rig));
                pr->setProperty ("putBackEdited", statusOn (rig, "No levels", edited) && edited);
                pr->setProperty ("putBackRefusesOthers", ! putBack (rig.p, MemoryBlock ("not the amp's", 13)));
                o->setProperty ("presets", var (pr));
            }
        }

        o->setProperty ("arrived", arrived);
        o->setProperty ("heapCalls", (int) heapCalls.load());
        root->setProperty ("input", var (o));
    }

    // 12. Transpose (docs/nam-plan.md 5c): whole semitones, before the gate's listening, the Boost and the amp sound.
    {
        auto o = new DynamicObject();
        heapCalls = 0;
        auto arrived = true;

        // An amp set as a player might have it: an amp sound, a cab, the Boost on, every knob off its middle.
        const auto setUp = [&] (Rig& rig)
        {
            arrived = rig.settle (1) && arrived;
            rig.p.setAmpSound (a2);
            arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
            rig.p.setCab (cab);
            arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;

            const std::pair<const char*, float> knobs[] = { { "Boost", 1.0f }, { "Drive", 0.62f }, { "Tight", 0.41f }, { "Gain", 0.63f }, { "Bass", 0.41f }, { "Middle", 0.58f },
                                                            { "Treble", 0.37f }, { "Presence", 0.66f }, { "Volume", 0.45f }, { "Gate", 0.3f }, { "Output level", 0.52f } };
            for (const auto& k : knobs)
                named (rig.p, k.first)->setValueNotifyingHost (k.second);
        };

        // One block of a made-up signal (a tone, noise over it, and now and then a rest that lets the gate shut):
        // the same samples whenever `at` is the same, however they are cut into blocks.
        const auto block = [] (Rig& rig, int samples, int64& at, std::vector<float>* kept)
        {
            AudioBuffer<float> buffer (1, samples);
            auto* d = buffer.getWritePointer (0);

            for (int i = 0; i < samples; ++i, ++at)
            {
                auto h = (uint32) at * 2654435761u;
                h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
                const auto noise = (float) (h >> 8) / 8388608.0f - 1.0f;
                const auto resting = (at / 12000) % 4 == 3 && (at % 12000) > 2400;
                d[i] = resting ? 0.00002f * noise
                               : 0.15f * (float) std::sin (MathConstants<double>::twoPi * (double) (at % tonePeriod) / tonePeriod) + 0.04f * noise;
            }

            countingThread = pthread_self();
            rig.p.processBlock (buffer, rig.midi);
            countingThread = nullptr;

            if (kept != nullptr)
                kept->insert (kept->end(), d, d + samples);
        };

        // The fixed run: everything the amp remembers emptied (prepared afresh, which also starts the cab's
        // convolution from nothing, then eight seconds of silence for the amp sound's own memory), then two seconds
        // of the signal in blocks of 64 and one in blocks of odd lengths. Its print is the amp's own: amp_engine.py
        // holds what it was in the build before the amp had Transpose.
        const auto fixedRun = [&block] (Rig& rig)
        {
            rig.p.prepareToPlay (rate, rig.block);
            rig.play (8.0, 0.0f);
            std::vector<float> out;
            int64 at = 0;

            while (at < 96000)
                block (rig, 64, at, &out);

            for (int k = 0; at < 144000; ++k)
                block (rig, std::array<int, 10> { 1, 7, 63, 65, 100, 33, 512, 3, 64, 257 }[(size_t) k % 10], at, &out);

            return out;
        };

        {
            Rig plain (library), other (library);
            setUp (plain);
            setUp (other);

            for (int i = 0; i < 40; ++i)   // (the second played other things first)
                other.run (100 + i, 0.5f);

            const auto first = fixedRun (plain), second = fixedRun (other);
            o->setProperty ("printPlain", printOf (first));
            o->setProperty ("printAgain", printOf (second));
            o->setProperty ("rmsPlain", rmsOf (first, 0, first.size()));
            o->setProperty ("peakPlain", peakOf (first, 0, first.size()));
            o->setProperty ("finite", allFinite (first));
            o->setProperty ("badBlocks", plain.p.badBlocks() + other.p.badBlocks());
            o->setProperty ("settings", plain.p.createState()->toString (XmlElement::TextFormat().singleLine()));
        }

        // The same fixed run at Transpose -5 (docs/nam-plan.md 5c section 12, 5d section 11): the transposer stands
        // before the pedal board, and must come through the cutting of the loop after it untouched. fixedRun prepares
        // the amp afresh, which starts the transposer from nothing at the shift the knob has, so the print is the
        // amp's own here too. amp_engine.py holds what it was in the build before the board.
        {
            Rig down (library), other (library);
            setUp (down);
            setUp (other);

            for (auto* r : { &down, &other })
                if (auto* q = dynamic_cast<AudioParameterFloat*> (named (r->p, "Transpose")))
                    q->setValueNotifyingHost (q->convertTo0to1 (-5.0f));

            for (int i = 0; i < 40; ++i)
                other.run (100 + i, 0.5f);

            const auto first = fixedRun (down), second = fixedRun (other);
            o->setProperty ("printDown", printOf (first));
            o->setProperty ("printDownAgain", printOf (second));
            o->setProperty ("rmsDown", rmsOf (first, 0, first.size()));
            o->setProperty ("downFinite", allFinite (first));
            o->setProperty ("downBadBlocks", down.p.badBlocks() + other.p.badBlocks());
            o->setProperty ("downDelay", down.p.transposeDelay());
        }

        const auto text = XmlElement::TextFormat().singleLine();
        const auto floatOf = [] (Rig& r, const String& name)   { return dynamic_cast<AudioParameterFloat*> (named (r.p, name)); };
        const auto setSt = [&floatOf] (Rig& r, int st)   // (as a phone, a scene or the page sets it: through the plugin's 0-to-1 value)
        {
            auto* q = floatOf (r, "Transpose");
            q->setValueNotifyingHost (q->convertTo0to1 ((float) st));
            return (double) q->get();
        };
        const auto stOf = [&floatOf] (Rig& r)   { return (double) floatOf (r, "Transpose")->get(); };

        Rig fresh (library);
        auto* knob = floatOf (fresh, "Transpose");
        o->setProperty ("there", knob != nullptr);
        o->setProperty ("freshSettings", fresh.p.createState()->toString (text));

        if (knob != nullptr)
        {
            // The parameter.
            {
                auto& all = fresh.p.getParameters();
                RangedAudioParameter* asAHostSeesIt = knob;   // (AudioParameterFloat keeps these to itself)
                const auto groups = fresh.p.getParameterTree().getGroupsForParameter (knob);
                Array<var> texts;

                for (const auto v : { 0.0f, 10.0f / 24.0f, 0.5f, 14.0f / 24.0f, 1.0f })
                    texts.add (asAHostSeesIt->getText (v, 40));

                o->setProperty ("id", knob->getParameterID());
                o->setProperty ("index", all.indexOf (knob));
                o->setProperty ("afterOutput", all.indexOf (knob) > 0 && all[all.indexOf (knob) - 1]->getName (40) == "Output level");
                o->setProperty ("group", groups.isEmpty() ? String() : groups.getLast()->getName());
                o->setProperty ("lowest", knob->range.start);
                o->setProperty ("highest", knob->range.end);
                o->setProperty ("steps", asAHostSeesIt->getNumSteps());
                o->setProperty ("discrete", knob->isDiscrete());
                o->setProperty ("automatable", knob->isAutomatable());
                o->setProperty ("startsAt", knob->convertFrom0to1 (asAHostSeesIt->getDefaultValue()));
                o->setProperty ("texts", texts);
                o->setProperty ("unit", knob->getLabel());
                o->setProperty ("plusSevenRead", knob->convertFrom0to1 (asAHostSeesIt->getValueForText ("+7")));
                o->setProperty ("minusThreeRead", knob->convertFrom0to1 (asAHostSeesIt->getValueForText ("-3")));
                o->setProperty ("count", all.size());
                o->setProperty ("firstId", dynamic_cast<AudioProcessorParameterWithID*> (all.getFirst())->getParameterID());
                o->setProperty ("lastId", dynamic_cast<AudioProcessorParameterWithID*> (all.getLast())->getParameterID());

                // a phone's pick is n / 24; a value between two semitones is the nearer whole one
                Rig picked (library);
                floatOf (picked, "Transpose")->setValueNotifyingHost (10.0f / 24.0f);
                o->setProperty ("pickedTen", stOf (picked));
                floatOf (picked, "Transpose")->setValueNotifyingHost (0.43f);
                o->setProperty ("between", stOf (picked));
            }

            // At 0 again after it has been on, with no fresh start: the amp is bit for bit the amp it was. (The
            // second of section 11's fingerprints, through an amp sound with no cab, which amp_engine.py holds from
            // the build before the Input knob.)
            {
                Rig was (library);
                arrived = was.settle (1) && arrived;
                was.p.setAmpSound (a2);
                arrived = was.settle (was.p.swapsDone() + 1) && arrived;
                setSt (was, -5);

                for (int i = 0; i < 60; ++i)
                    was.run (100 + i, 0.5f);

                o->setProperty ("delayWhileOn", was.p.transposeDelay());
                named (was.p, "Transpose")->setValueNotifyingHost (named (was.p, "Transpose")->getDefaultValue());
                o->setProperty ("zeroThroughTheHost", stOf (was));
                const auto after = fromRest (was, 1.0, 0.2f);
                o->setProperty ("printAfterOn", printOf (after));
                o->setProperty ("delayBackAtZero", was.p.transposeDelay());
            }

            // What it does, with no amp sound (the instrument passes clean): the tone's 240 Hz is moved by whole
            // semitones and nothing else is. Counted as the tone's upward crossings of zero in its last second.
            {
                Array<var> heard;

                for (const int st : { 0, -12, -5, -2, -1, 2, 7, 12 })
                {
                    Rig clean (library);
                    arrived = clean.settle (1) && arrived;
                    setSt (clean, st);
                    std::vector<float> out;
                    clean.play (0.5, 0.2f);
                    clean.p.readInputPeak();
                    clean.play (1.0, 0.2f, &out);
                    auto crossings = 0;

                    for (size_t i = 1; i < out.size(); ++i)
                        crossings += out[i - 1] < 0.0f && out[i] >= 0.0f ? 1 : 0;

                    auto h = new DynamicObject();
                    h->setProperty ("st", st);
                    h->setProperty ("hz", crossings);
                    h->setProperty ("rms", rmsOf (out, 0, out.size()));
                    h->setProperty ("meter", clean.p.readInputPeak());
                    h->setProperty ("latency", clean.p.getLatencySamples());
                    h->setProperty ("delay", clean.p.transposeDelay());
                    h->setProperty ("finite", allFinite (out));
                    heard.add (var (h));
                }

                o->setProperty ("heard", heard);
            }

            // The gate listens after it, to what the amp sound is about to get: a tone 10 dB under where the gate
            // opens is shut out at -5 as it is at 0, and heard with the gate off.
            {
                Rig quiet (library);
                arrived = quiet.settle (1) && arrived;
                quiet.p.setAmpSound (a2);
                arrived = quiet.settle (quiet.p.swapsDone() + 1) && arrived;
                setSt (quiet, -5);
                std::vector<float> shut, open;
                quiet.play (0.8, 0.0001f);
                quiet.play (0.3, 0.0001f, &shut);
                named (quiet.p, "Gate on")->setValueNotifyingHost (0.0f);
                quiet.play (0.8, 0.0001f);
                quiet.play (0.3, 0.0001f, &open);
                o->setProperty ("gateRmsShut", rmsOf (shut, 0, shut.size()));
                o->setProperty ("gateRmsOpen", rmsOf (open, 0, open.size()));
            }

            // Through the whole amp (an amp sound, a cab, the Boost) at -5 and +7, in blocks of 64, of 32 and of
            // every length from 1 to 64: numbers out, sound out, no block replaced by silence, no latency reported,
            // nothing on the heap. Each from nothing (prepared afresh, then silence), so that the three hear the same
            // samples from the same start: where the tap stands at the end must then be the same to the last bit,
            // however the samples were cut into blocks.
            {
                Array<var> whole;

                for (const int st : { -5, 7 })
                    for (const int size : { 64, 32, 0 })
                    {
                        Rig rig (library, size > 0 ? size : 64);
                        setUp (rig);
                        setSt (rig, st);
                        rig.p.prepareToPlay (rate, rig.block);
                        rig.play (2.0, 0.0f);
                        std::vector<float> out;
                        int64 at = 0;
                        const auto before = heapCalls.load();

                        for (int k = 0; at < 96000; ++k)
                            block (rig, jmin ((int) (96000 - at), size > 0 ? size : 1 + (k * 37) % 64), at, &out);

                        auto w = new DynamicObject();
                        w->setProperty ("st", st);
                        w->setProperty ("blocks", size);
                        w->setProperty ("finite", allFinite (out));
                        w->setProperty ("rms", rmsOf (out, out.size() / 2, out.size()));
                        w->setProperty ("badBlocks", rig.p.badBlocks());
                        w->setProperty ("latency", rig.p.getLatencySamples());
                        w->setProperty ("delay", rig.p.transposeDelay());
                        w->setProperty ("heapCalls", (int) (heapCalls.load() - before));
                        whole.add (var (w));
                    }

                o->setProperty ("whole", whole);
            }

            // Changed while a tone plays, with no amp sound (the shifter's own doing) and through one: no step from one
            // sample to the next larger than the steady sound makes on either side of the change (a click), as the
            // amp-sound swap is tested. To and from 0, between two shifts, across 0, and the whole way at once.
            for (const bool throughAnAmp : { false, true })
            {
                Rig rig (library);
                arrived = rig.settle (1) && arrived;

                if (throughAnAmp)
                {
                    rig.p.setAmpSound (a2);
                    arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
                }

                std::vector<float> out;
                rig.play (0.5, 0.2f, &out);
                Array<var> changes;
                auto worst = 0.0;
                const auto before = heapCalls.load();

                for (const int st : { -2, -5, 0, 7, 0, 12, -12, 1, 0, -1, -12, 12, 0 })
                {
                    while (rig.n % tonePeriod != (tonePeriod / 4 + 17 * changes.size()) % tonePeriod)   // (at the tone's peak, then elsewhere, inside a block)
                        rig.run (1, 0.2f, &out);

                    const auto at = out.size();
                    setSt (rig, st);
                    rig.play (0.45, 0.2f, &out);
                    const auto steady = jmax (stepOf (out, at - 2400, at), stepOf (out, out.size() - 2400, out.size()));
                    auto largest = 0.0f;
                    size_t where = at;

                    for (auto k = at; k < at + 7200; ++k)
                        if (const auto d = std::abs (out[k] - out[k - 1]); d > largest)
                        {
                            largest = d;
                            where = k;
                        }

                    const auto ratio = largest / (steady + 1.0e-9);
                    worst = jmax (worst, ratio);
                    auto c = new DynamicObject();
                    c->setProperty ("to", st);
                    c->setProperty ("stepRatio", ratio);
                    c->setProperty ("afterMs", (double) (where - at) / rate * 1000.0);
                    changes.add (var (c));
                }

                auto c = new DynamicObject();
                c->setProperty ("changes", changes);
                c->setProperty ("worstStepRatio", worst);
                c->setProperty ("finite", allFinite (out));
                c->setProperty ("badBlocks", rig.p.badBlocks());
                c->setProperty ("heapCalls", (int) (heapCalls.load() - before));
                o->setProperty (throughAnAmp ? "changedThroughAnAmp" : "changedClean", var (c));
            }

            // Settings: written only when it is not 0; an older build's (none in them) mean 0 and stay the same bytes.
            {
                const String before ("<?xml version=\"1.0\" encoding=\"UTF-8\"?> <LiveRoomAmp version=\"1\" amp=\"\" ampName=\"\" cab=\"\" cabName=\"\" preset=\"\" "
                                     "gate=\"-55.00\" gateOn=\"1\" output=\"-3.00\" boostOn=\"1\" drive=\"6.50\" tight=\"3.00\" gain=\"7.30\" bass=\"5.00\" "
                                     "middle=\"4.20\" treble=\"5.00\" presence=\"5.00\" volume=\"5.00\" cabOn=\"1\"/>");
                const auto old = parseXML (before);
                Rig rig (library), back (library);
                o->setProperty ("notWrittenAtZero", ! fresh.p.createState()->hasAttribute ("transpose"));
                const auto was = setSt (rig, -2);
                const auto atMinusTwo = rig.p.createState()->toString (text);
                o->setProperty ("writtenWhenNotZero", atMinusTwo.contains (" output=\"0.00\" transpose=\"-2.00\" boostOn=") && approximatelyEqual (was, -2.0));

                MemoryBlock a, b;
                rig.p.getStateInformation (a);
                back.p.setStateInformation (a.getData(), (int) a.getSize());
                back.p.getStateInformation (b);
                o->setProperty ("thereAndBack", a == b && approximatelyEqual (stOf (back), -2.0));
                o->setProperty ("thereAndBackText", back.p.createState()->toString (text));

                setSt (rig, -5);
                o->setProperty ("oldRead", old != nullptr && rig.p.setState (*old));
                o->setProperty ("oldMeans", stOf (rig));

                if (old != nullptr)
                {
                    MemoryBlock then, now;
                    AudioProcessor::copyXmlToBinary (*old, then);
                    rig.p.getStateInformation (now);
                    o->setProperty ("oldSameBytes", then == now && rig.p.createState()->toString (text) == old->toString (text));
                    o->setProperty ("oldKeptItsKnobs", approximatelyEqual (floatOf (rig, "Gain")->get(), 7.3f));
                }

                setSt (rig, 7);
                setSt (rig, 0);
                o->setProperty ("backAtZeroNotWritten", ! rig.p.createState()->hasAttribute ("transpose"));

                // Presets: Transpose is the player's, as Input and Output level are (section 11 has those two).
                const auto statusOn = [] (Rig& r, const String& name, bool& edited)
                {
                    const auto list = presetFiles();
                    int index = -1;
                    presetStatus (r.p, list, index, edited);
                    return index >= 0 && list.getReference (index).name == name;
                };

                const auto fileOf = [] (const String& name)
                {
                    for (const auto& f : presetFiles())
                        if (f.name == name)
                            return f.file;

                    return File();
                };

                const auto gainOf = [&floatOf] (Rig& r)   { return (double) floatOf (r, "Gain")->get(); };
                auto edited = true;
                auto pr = new DynamicObject();

                // saved at -2: the file holds none, the amp is on it, and the player's own settings hold it
                setSt (rig, -2);
                floatOf (rig, "Gain")->setValueNotifyingHost (0.2f);
                pr->setProperty ("saved", savePreset (rig.p, "No tuning"));
                const auto written = fileOf ("No tuning").loadFileAsString();
                pr->setProperty ("fileText", written);
                pr->setProperty ("fileHoldsNone", written.contains (" gain=\"2.00\"") && ! written.contains ("transpose="));
                pr->setProperty ("onItUnedited", statusOn (rig, "No tuning", edited) && ! edited);
                pr->setProperty ("settingsHoldIt", rig.p.createState()->getStringAttribute ("transpose") == "-2.00");

                // picking another Transpose never marks the preset edited
                setSt (rig, -7);
                pr->setProperty ("pickedNotEdited", statusOn (rig, "No tuning", edited) && ! edited);
                setSt (rig, 0);
                pr->setProperty ("atZeroNotEdited", statusOn (rig, "No tuning", edited) && ! edited);

                // a preset's file that holds one (made by hand: transpose="-3.00"), loaded by a player at +4: read past
                if (old != nullptr)
                {
                    XmlElement tuned (*old);
                    tuned.setAttribute ("transpose", "-3.00");
                    pr->setProperty ("tunedWritten", presetFolder().createDirectory() && tuned.writeTo (presetFolder().getChildFile ("With a tuning.xml")));
                }

                setSt (rig, 4);
                pr->setProperty ("tunedLoaded", loadPreset (rig.p, fileOf ("With a tuning")));
                pr->setProperty ("tunedLeft", stOf (rig));
                pr->setProperty ("tunedBroughtGain", gainOf (rig));
                pr->setProperty ("tunedOnItUnedited", statusOn (rig, "With a tuning", edited) && ! edited);

                // and by a player at 0: still 0, and still not written
                Rig another (library);
                pr->setProperty ("anotherLoaded", loadPreset (another.p, fileOf ("With a tuning")));
                pr->setProperty ("anotherLeft", stOf (another));
                pr->setProperty ("anotherNotWritten", ! another.p.createState()->hasAttribute ("transpose"));
                pr->setProperty ("anotherUnedited", statusOn (another, "With a tuning", edited) && ! edited);

                // loading the one saved at -2, at +4 with a knob moved: the knob comes back, Transpose stays
                floatOf (rig, "Gain")->setValueNotifyingHost (0.9f);
                pr->setProperty ("loaded", loadPreset (rig.p, fileOf ("No tuning")));
                pr->setProperty ("loadedLeft", stOf (rig));
                pr->setProperty ("loadedGain", gainOf (rig));
                pr->setProperty ("loadedUnedited", statusOn (rig, "No tuning", edited) && ! edited);

                // a scene (the player's own settings handed back) puts it back: one kept at -2, one at 0
                MemoryBlock sceneDown, sceneNone;
                setSt (rig, -2);
                rig.p.getStateInformation (sceneDown);
                setSt (rig, 0);
                rig.p.getStateInformation (sceneNone);
                setSt (rig, 5);
                rig.p.setStateInformation (sceneDown.getData(), (int) sceneDown.getSize());
                pr->setProperty ("sceneDown", stOf (rig));
                rig.p.setStateInformation (sceneNone.getData(), (int) sceneNone.getSize());
                pr->setProperty ("sceneNone", stOf (rig));
                MemoryBlock afterScene;
                rig.p.getStateInformation (afterScene);
                pr->setProperty ("sceneSameBytes", afterScene == sceneNone);

                // "Put my edited ... back": the knobs as they were kept, Transpose as the player has it now
                MemoryBlock kept;
                floatOf (rig, "Gain")->setValueNotifyingHost (0.35f);
                setSt (rig, -1);
                rig.p.getStateInformation (kept);
                pr->setProperty ("againLoaded", loadPreset (rig.p, fileOf ("No tuning")));
                setSt (rig, 3);
                pr->setProperty ("putBack", putBack (rig.p, kept));
                pr->setProperty ("putBackGain", gainOf (rig));
                pr->setProperty ("putBackLeft", stOf (rig));
                pr->setProperty ("putBackEdited", statusOn (rig, "No tuning", edited) && edited);
                o->setProperty ("presets", var (pr));
            }
        }

        o->setProperty ("arrived", arrived);
        o->setProperty ("heapCalls", (int) heapCalls.load());
        root->setProperty ("transpose", var (o));
    }

    // 13. Pedals of the band's own (docs/nam-plan.md 5d): .nam files on the amp's board, before the amp sound. The
    //     files are made by Tests/amp_models.py (write_pedals): no pedal was captured, nothing was downloaded.
    {
        auto o = new DynamicObject();
        const auto pedalDir = made.getChildFile ("pedals");
        const auto fileOf = [&pedalDir] (const String& name) { return pedalDir.getChildFile (name + ".nam"); };
        const auto look = [] (const String& name, const String& knobs)
        {
            PedalLook l;
            l.name = name;
            l.drive = knobs.contains ("drive");
            l.tone = knobs.contains ("tone");
            l.blend = knobs.contains ("blend");
            l.paint = "racing-green";
            l.knobStyle = "black";
            l.light = "green";
            return l;
        };
        const auto describe = [&library] (const PedalAdded& a)
        {
            auto d = new DynamicObject();
            d->setProperty ("ok", a.ok);
            d->setProperty ("error", a.error);
            d->setProperty ("detail", a.detail);
            d->setProperty ("id", a.pedal.id);
            d->setProperty ("name", a.pedal.look.name);
            d->setProperty ("cost", a.pedal.cost);
            d->setProperty ("gear", a.pedal.gear);
            d->setProperty ("saysAmp", a.saysAmp);
            d->setProperty ("known", a.known);
            d->setProperty ("knownAs", a.knownAs);
            d->setProperty ("inFolder", a.ok && library.pedalFile (a.pedal.id).existsAsFile());
            d->setProperty ("inIndex", library.findPedal (a.pedal.id).has_value());
            return var (d);
        };

        library.setRoomLimitForTest (1.0e9);   // (the room has its own part below)

        // A sine of any pitch through an amp in blocks of 64; what went in and what came out, if asked for.
        const auto sine = [] (Rig& rig, double hz, double seconds, std::vector<float>* out = nullptr, std::vector<float>* in = nullptr)
        {
            for (auto left = (int) (seconds * rate); left > 0;)
            {
                const auto n = jmin (64, left);
                AudioBuffer<float> buffer (1, n);
                auto* d = buffer.getWritePointer (0);

                for (int i = 0; i < n; ++i, ++rig.n)
                    d[i] = 0.2f * (float) std::sin (MathConstants<double>::twoPi * hz * (double) rig.n / rate);

                if (in != nullptr)
                    in->insert (in->end(), d, d + n);

                rig.p.processBlock (buffer, rig.midi);

                if (out != nullptr)
                    out->insert (out->end(), d, d + n);

                left -= n;
            }
        };
        const auto levelAt = [&sine] (Rig& rig, double hz)
        {
            std::vector<float> out;
            sine (rig, hz, 0.25);
            sine (rig, hz, 0.25, &out);
            return rmsOf (out, 0, out.size());
        };
        const auto dB = [] (double a, double b) { return 20.0 * std::log10 ((a + 1.0e-12) / (b + 1.0e-12)); };
        // (plays silence, a millisecond's rest after each block, until nothing is on its way; then the fades, done)
        const auto settleBoard = [] (Rig& rig, float level = 0.0f, std::vector<float>* kept = nullptr)
        {
            const auto start = Time::getMillisecondCounter();

            while (rig.p.isLoading())
            {
                rig.run (rig.block, level, kept);
                Thread::sleep (1);

                if (Time::getMillisecondCounter() - start > 8000)
                    return false;
            }

            rig.play (0.2, level, kept);
            return true;
        };
        const auto entryOf = [] (Rig& rig, const String& id)
        {
            for (const auto& e : rig.p.board())
                if (e.id == id)
                    return e;

            return Processor::BoardEntry();
        };
        const auto idsOf = [] (Rig& rig)
        {
            StringArray ids;

            for (const auto& e : rig.p.board())
                ids.add (e.boost ? String ("boost") : e.id.substring (0, 6));

            return ids.joinIntoString (",");
        };
        const auto stateOf = [] (const Processor::BoardEntry& e)
        {
            using State = Processor::BoardEntry::State;
            return String (e.state == State::playing ? "playing" : e.state == State::loading ? "loading" : e.state == State::missing ? "missing"
                         : e.state == State::unreadable ? "unreadable" : "noRoom");
        };
        const auto set = [] (RangedAudioParameter* q, float value) { if (q != nullptr) q->setValueNotifyingHost (q->convertTo0to1 (value)); };
        const auto valueOf = [] (RangedAudioParameter* q) { return q != nullptr ? q->convertFrom0to1 (q->getValue()) : -1.0f; };
        const auto textOf = [] (Processor& p) { return p.createState()->toString (XmlElement::TextFormat().singleLine()); };
        const auto byId = [] (Processor& p, const String& id) -> RangedAudioParameter*
        {
            for (auto* q : p.getParameters())
                if (auto* r = dynamic_cast<RangedAudioParameter*> (q); r != nullptr && r->getParameterID() == id)
                    return r;

            return nullptr;
        };
        // (the loader frees what the audio thread hands back, a moment later: wait for the count to come down)
        const auto aliveSoon = [] (int wanted)
        {
            for (int i = 0; i < 300 && modelsAlive() != wanted; ++i)
                Thread::sleep (10);

            return modelsAlive();
        };
        // (the count to compare with afterwards, taken once it has stood still for 100 ms: the loader looks every
        //  20 ms, and a board swapped a moment ago may still hold models it is about to free. Read straight off,
        //  the count was once one too high and the check after it failed by one: Tests/amp_engine.py, 13j.)
        const auto aliveSteady = []
        {
            auto last = modelsAlive();

            for (int same = 0, i = 0; same < 10 && i < 300; ++i)
            {
                Thread::sleep (10);
                const auto now = modelsAlive();
                same = now == last ? same + 1 : 0;
                last = now;
            }

            return last;
        };

        //----------------------------------------------------------------------
        // 13a. Files made into pedals: accepted, or refused in a sentence, by the amp sound's own checks.
        std::map<String, PedalAdded> pedal;
        auto adds = new DynamicObject();
        const auto add = [&] (const String& key, const File& file, const PedalLook& l)
        {
            pedal[key] = library.addPedalNow (file, l);
            adds->setProperty (key, describe (pedal[key]));
        };
        add ("unity", fileOf ("unity"), look ("Unity", "drive,tone,blend"));
        add ("flip", fileOf ("flip"), look ("Flip", "blend"));
        add ("offset", fileOf ("offset"), look ("Offset", ""));
        add ("a", fileOf ("drive_a"), look ("Green Drive", "drive,tone"));
        add ("b", fileOf ("drive_b"), look ("Red Fuzz", "drive,tone"));
        add ("two", fileOf ("two_sizes"), look ("", "blend"));   // (no name given: the file's own)
        add ("saysAmp", made.getChildFile ("a1_nano.nam"), look ("Nano as a pedal", ""));
        add ("convnet", made.getChildFile ("convnet.nam"), look ("ConvNet", ""));
        add ("stereo", fileOf ("stereo"), look ("Stereo", ""));
        add ("rate44", made.getChildFile ("a1_44k.nam"), look ("44.1", ""));
        add ("wild", made.getChildFile ("wild.nam"), look ("Wild", ""));
        add ("heavy", made.getChildFile ("heavy.nam"), look ("Heavy", ""));
        add ("junk", made.getChildFile ("junk.nam"), look ("Junk", ""));
        add ("wav", made.getChildFile ("cab.wav"), look ("A cab", ""));
        add ("again", fileOf ("drive_a"), look ("Another name", "blend"));
        o->setProperty ("adds", var (adds));
        o->setProperty ("saved", library.pedals().size());
        o->setProperty ("index", library.pedalFolder().getChildFile ("index.xml").loadFileAsString());
        o->setProperty ("againKeepsLook", library.findPedal (pedal["a"].pedal.id)->look.name == "Green Drive" && library.findPedal (pedal["a"].pedal.id)->look.tone);
        o->setProperty ("words", pedalKnobWords ("level", 6.5f) + " | " + pedalKnobWords ("drive", 2.5f) + " | " + pedalKnobWords ("tone", 5.0f) + " | "
                                 + pedalKnobWords ("tone", 10.0f) + " | " + pedalKnobWords ("blend", 10.0f) + " | " + pedalKnobWords ("blend", 3.0f));

        // (a file with two sizes: as a pedal it is measured, and played, at the smaller; as an amp sound here, at Full)
        const auto twoAsAmp = library.addNow (fileOf ("two_sizes"), "Two sizes as an amp sound");
        o->setProperty ("twoSizesAsPedal", pedal["two"].pedal.cost);
        o->setProperty ("twoSizesAsAmp", twoAsAmp.costPercent);
        o->setProperty ("twoSizesAmpOk", twoAsAmp.ok);

        const auto unity = pedal["unity"].pedal.id, flip = pedal["flip"].pedal.id, offset = pedal["offset"].pedal.id;
        const auto pa = pedal["a"].pedal.id, pb = pedal["b"].pedal.id, two = pedal["two"].pedal.id;
        const String boost (boostId);

        //----------------------------------------------------------------------
        // 13b. The parameters: thirty, the pool's fifteen hidden until a pedal stands in their place.
        {
            Rig rig (library);
            rig.settle (1);
            auto q = new DynamicObject();
            StringArray ids, shownAtStart, groups;

            for (auto* p : rig.p.getParameters())
                if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
                {
                    ids.add (r->getParameterID());

                    if (r->isAutomatable())
                        shownAtStart.add (r->getParameterID());
                }

            const auto groupOf = [&rig] (RangedAudioParameter* r)
            {
                StringArray path;

                for (auto* g : rig.p.getParameterTree().getGroupsForParameter (r))
                    if (g->getName().isNotEmpty())
                        path.add (g->getName());

                return path.joinIntoString (" / ");
            };
            const auto shownNow = [&rig]
            {
                StringArray shown;

                for (auto* p : rig.p.getParameters())
                    if (auto* r = dynamic_cast<RangedAudioParameter*> (p); r != nullptr && r->isAutomatable())
                        shown.add (r->getParameterID());

                return shown.joinIntoString (",");
            };

            q->setProperty ("ids", ids.joinIntoString (","));
            q->setProperty ("count", ids.size());
            q->setProperty ("shownAtStart", shownAtStart.joinIntoString (","));
            q->setProperty ("boostGroup", groupOf (byId (rig.p, "boostOn")));
            q->setProperty ("emptyGroup", groupOf (byId (rig.p, "p1On")));
            Array<var> shapes;
            shapes.add (rig.p.shape());

            // (a pedal put on by a person: on, at rest; Green Drive has Drive and Tone, no Blend)
            set (byId (rig.p, "drive"), 8.0f);
            set (byId (rig.p, "tight"), 6.0f);
            set (byId (rig.p, "boostOn"), 1.0f);
            const auto first = rig.p.setBoard ({ boost, pa });
            settleBoard (rig);
            shapes.add (rig.p.shape());
            const auto e = entryOf (rig, pa);
            q->setProperty ("putOnOk", first.ok);
            q->setProperty ("place", e.place);
            q->setProperty ("shownWithA", shownNow());
            q->setProperty ("groupWithA", groupOf (dynamic_cast<RangedAudioParameter*> (e.on)));
            q->setProperty ("onAtRest", String (valueOf (e.on), 0) + " " + String (valueOf (e.drive), 2) + " " + String (valueOf (e.tone), 2) + " " + String (valueOf (e.level), 2));
            q->setProperty ("blendHiddenAtRest", e.blend == nullptr && approximatelyEqual (valueOf (byId (rig.p, "p" + String (e.place + 1) + "Blend")), 10.0f));
            q->setProperty ("stateWithA", stateOf (e));

            // (swapped for one with as many knobs: the same parameters under another name)
            set (e.drive, 7.0f);
            rig.p.setBoard ({ boost, pb });
            settleBoard (rig);
            shapes.add (rig.p.shape());
            q->setProperty ("groupWithB", groupOf (dynamic_cast<RangedAudioParameter*> (entryOf (rig, pb).on)));
            q->setProperty ("swappedInAtRest", String (valueOf (entryOf (rig, pb).on), 0) + " " + String (valueOf (entryOf (rig, pb).drive), 2));

            // (moved: the order changes, the place and the list of parameters do not)
            rig.p.setBoard ({ boost, pb, pa });
            settleBoard (rig);
            shapes.add (rig.p.shape());
            const auto placeB = entryOf (rig, pb).place;
            set (entryOf (rig, pb).tone, 3.0f);
            rig.p.setBoard ({ pa, boost, pb });
            settleBoard (rig);
            shapes.add (rig.p.shape());
            q->setProperty ("movedKeepsPlaceAndKnobs", entryOf (rig, pb).place == placeB && approximatelyEqual (valueOf (entryOf (rig, pb).tone), 3.0f));
            q->setProperty ("orderAfterMove", idsOf (rig));

            // (the Boost taken off: its three hidden, its switch off; put back: on, Drive and Tight as they were)
            rig.p.setBoard ({ pa, pb });
            settleBoard (rig);
            shapes.add (rig.p.shape());
            q->setProperty ("shownWithoutBoost", shownNow());
            q->setProperty ("boostOffTheBoard", String (valueOf (byId (rig.p, "boostOn")), 0) + " " + String (valueOf (byId (rig.p, "drive")), 2) + " " + String (valueOf (byId (rig.p, "tight")), 2));
            rig.p.setBoard ({ pa, pb, boost });
            settleBoard (rig);
            shapes.add (rig.p.shape());
            q->setProperty ("boostPutBack", String (valueOf (byId (rig.p, "boostOn")), 0) + " " + String (valueOf (byId (rig.p, "drive")), 2) + " " + String (valueOf (byId (rig.p, "tight")), 2));
            q->setProperty ("orderWithBoostLast", idsOf (rig));

            // (its maker takes Tone off Red Fuzz and names it again: the knob goes to rest and is hidden, here and now)
            auto changed = library.findPedal (pb)->look;
            changed.tone = false;
            changed.name = "Red Fuzz II";
            library.updatePedal (pb, changed);
            shapes.add (rig.p.shape());
            q->setProperty ("knobTakenOff", entryOf (rig, pb).tone == nullptr && approximatelyEqual (valueOf (byId (rig.p, "p" + String (placeB + 1) + "Tone")), 5.0f)
                                            && ! byId (rig.p, "p" + String (placeB + 1) + "Tone")->isAutomatable());
            q->setProperty ("groupRenamed", groupOf (dynamic_cast<RangedAudioParameter*> (entryOf (rig, pb).on)));
            changed.tone = true;
            changed.name = "Red Fuzz";
            library.updatePedal (pb, changed);
            shapes.add (rig.p.shape());
            q->setProperty ("shapes", shapes);

            // (what setBoard refuses, with nothing changed)
            const auto before = idsOf (rig);
            const auto boards = rig.p.boardsTaken();
            q->setProperty ("refusedFour", rig.p.setBoard ({ boost, pa, pb, unity, flip }).error);
            q->setProperty ("refusedTwice", rig.p.setBoard ({ boost, pa, pa }).error);
            q->setProperty ("refusedUnknown", rig.p.setBoard ({ boost, String::repeatedString ("9a", 32) }).error);
            q->setProperty ("refusedBoostTwice", rig.p.setBoard ({ boost, boost }).error);
            settleBoard (rig);
            q->setProperty ("refusedChangesNothing", idsOf (rig) == before && rig.p.boardsTaken() == boards);
            q->setProperty ("latency", rig.p.getLatencySamples());
            o->setProperty ("parameters", var (q));
        }

        //----------------------------------------------------------------------
        // 13c. Each knob, on a pedal that changes nothing (one weight, 1), with no amp sound after it: what the knobs
        //      do is then all there is to hear. And on one that turns the signal over (one weight, -1).
        {
            Rig rig (library);
            rig.settle (1);
            set (byId (rig.p, "gateOn"), 0.0f);
            rig.play (0.3, 0.0f);
            auto k = new DynamicObject();
            const auto ref200 = levelAt (rig, 200.0), ref240 = levelAt (rig, 240.0), ref8k = levelAt (rig, 8000.0);
            rig.p.setBoard ({ boost, unity });
            settleBoard (rig);
            auto e = entryOf (rig, unity);
            k->setProperty ("atRest240", dB (levelAt (rig, 240.0), ref240));
            k->setProperty ("atRest200", dB (levelAt (rig, 200.0), ref200));
            k->setProperty ("atRest8k", dB (levelAt (rig, 8000.0), ref8k));
            const auto rest240 = levelAt (rig, 240.0), rest200 = levelAt (rig, 200.0), rest8k = levelAt (rig, 8000.0);

            for (const auto& [name, knob] : { std::pair<const char*, RangedAudioParameter*> { "level", e.level }, { "drive", e.drive } })
            {
                Array<var> row;

                for (const auto value : { 0.0f, 2.5f, 5.0f, 7.5f, 10.0f })
                {
                    set (knob, value);
                    row.add (dB (levelAt (rig, 240.0), rest240));
                }

                set (knob, 5.0f);
                k->setProperty (name, row);
            }

            Array<var> tone200, tone8k;

            for (const auto value : { 0.0f, 5.0f, 10.0f })
            {
                set (e.tone, value);
                tone200.add (dB (levelAt (rig, 200.0), rest200));
                tone8k.add (dB (levelAt (rig, 8000.0), rest8k));
            }

            set (e.tone, 5.0f);
            k->setProperty ("tone200", tone200);
            k->setProperty ("tone8k", tone8k);

            // (Blend, and which way up what comes out is: +1 as the input, -1 turned over)
            const auto blendOf = [&] (const String& id, const char* levels, const char* ways)
            {
                rig.p.setBoard ({ boost, id });
                settleBoard (rig);
                const auto entry = entryOf (rig, id);
                Array<var> row, way;

                for (const auto value : { 0.0f, 5.0f, 10.0f })
                {
                    set (entry.blend, value);
                    sine (rig, 240.0, 0.25);
                    std::vector<float> out, in;
                    sine (rig, 240.0, 0.25, &out, &in);
                    auto xy = 0.0, xx = 0.0, yy = 0.0;

                    for (size_t i = 0; i < out.size(); ++i)
                    {
                        xy += (double) in[i] * out[i];
                        xx += (double) in[i] * in[i];
                        yy += (double) out[i] * out[i];
                    }

                    row.add (dB (rmsOf (out, 0, out.size()), ref240));
                    way.add (xy / std::sqrt (xx * yy + 1.0e-30));
                }

                set (entry.blend, 10.0f);
                k->setProperty (levels, row);
                k->setProperty (ways, way);
            };
            blendOf (unity, "blendUnity", "wayUnity");
            blendOf (flip, "blendFlip", "wayFlip");

            // (a file with an offset: none comes out)
            rig.p.setBoard ({ boost, offset });
            settleBoard (rig);
            rig.play (1.0, 0.0f);
            std::vector<float> still;
            rig.play (0.25, 0.0f, &still);
            k->setProperty ("offsetLeft", std::abs (std::accumulate (still.begin(), still.end(), 0.0) / (double) still.size()));
            k->setProperty ("badBlocks", rig.p.badBlocks());
            o->setProperty ("knobs", var (k));
        }

        //----------------------------------------------------------------------
        // 13d. Off is "not there", bit for bit; the footswitch; a pedal that is off stops costing; the starting board
        //      come back to is the amp as it was. Through an amp sound and a cab, the Boost on.
        const auto setUp = [&] (Rig& rig)
        {
            rig.p.setAmpSound (a2);
            rig.p.setCab (cab);
            set (byId (rig.p, "boostOn"), 1.0f);
            set (byId (rig.p, "drive"), 7.0f);
            set (byId (rig.p, "tight"), 6.0f);
            rig.settle (3);
        };
        {
            Rig plain (library), other (library);
            setUp (plain);
            setUp (other);
            auto f = new DynamicObject();
            const auto alive = aliveSteady();
            const auto x = fromRest (plain, 1.0, 0.2f);
            other.p.setBoard ({ boost, pa });
            settleBoard (other);
            f->setProperty ("aliveWithAPedal", aliveSoon (alive + 1) - alive);
            const auto on = fromRest (other, 1.0, 0.2f);
            f->setProperty ("onIsHeard", printOf (on) != printOf (x));
            f->setProperty ("rmsPlain", rmsOf (x, 0, x.size()));
            f->setProperty ("rmsWithPedal", rmsOf (on, 0, on.size()));

            // (switched off under the tone: the fade, then 8192 samples of silence through the model, then nothing)
            auto e = entryOf (other, pa);
            other.play (0.5, 0.2f);
            const auto piecesOn = other.p.pedalPiecesRun();
            other.play (1.0, 0.2f);
            f->setProperty ("piecesInASecondOn", other.p.pedalPiecesRun() - piecesOn);
            std::vector<float> out;
            other.play (0.3, 0.2f, &out);
            const auto at = out.size();
            const auto piecesOff = other.p.pedalPiecesRun();
            set (e.on, 0.0f);
            other.play (1.0, 0.2f, &out);
            f->setProperty ("piecesAfterOff", other.p.pedalPiecesRun() - piecesOff);
            const auto piecesLater = other.p.pedalPiecesRun();
            other.play (1.0, 0.2f, &out);
            f->setProperty ("piecesASecondLater", other.p.pedalPiecesRun() - piecesLater);
            auto heardOff = changeHeard (out, at);
            f->setProperty ("switchedOff", var (heardOff.get()));
            const auto off = fromRest (other, 1.0, 0.2f);
            f->setProperty ("offIsNotThere", printOf (off) == printOf (x));
            f->setProperty ("printPlain", printOf (x));
            f->setProperty ("printOff", printOf (off));

            // (on again under the tone, from rest)
            out.clear();
            other.play (0.3, 0.2f, &out);
            const auto atOn = out.size();
            set (e.on, 1.0f);
            other.play (1.0, 0.2f, &out);
            auto heardOn = changeHeard (out, atOn);
            f->setProperty ("switchedOn", var (heardOn.get()));
            const auto onAgain = fromRest (other, 1.0, 0.2f);
            f->setProperty ("onAgainIsTheSame", printOf (onAgain) == printOf (on));

            // (the board every amp starts with, come back to: the amp as it was, and the pedal's model freed)
            other.p.setBoard ({ boost });
            settleBoard (other);
            const auto back = fromRest (other, 1.0, 0.2f);
            f->setProperty ("startingBoardAgain", printOf (back) == printOf (x));
            f->setProperty ("aliveBackAtStart", aliveSoon (alive) - alive);
            f->setProperty ("writesNoBoard", ! textOf (other.p).contains ("<Board"));
            f->setProperty ("badBlocks", plain.p.badBlocks() + other.p.badBlocks());
            o->setProperty ("footswitch", var (f));
        }

        //----------------------------------------------------------------------
        // 13e. The order is heard, and is the same on every run.
        {
            auto d = new DynamicObject();
            const auto printWith = [&] (const StringArray& ids, bool boostOn = true)
            {
                Rig rig (library);
                setUp (rig);
                rig.p.setBoard (ids);
                settleBoard (rig);

                for (const auto& id : { pa, pb })
                    if (const auto e = entryOf (rig, id); e.on != nullptr)
                    {
                        set (e.drive, 8.0f);
                        set (e.level, 7.0f);
                    }

                if (! boostOn && byId (rig.p, "boostOn")->isAutomatable())
                    set (byId (rig.p, "boostOn"), 0.0f);

                return printOf (fromRest (rig, 0.5, 0.2f));
            };
            const auto ab = printWith ({ boost, pa, pb }), ba = printWith ({ boost, pb, pa });
            d->setProperty ("abThenBaDiffer", ab != ba);
            d->setProperty ("abAgain", printWith ({ boost, pa, pb }) == ab);
            d->setProperty ("baAgain", printWith ({ boost, pb, pa }) == ba);
            const auto boostFirst = printWith ({ boost, pa }), boostLast = printWith ({ pa, boost });
            d->setProperty ("boostBeforeAndAfterDiffer", boostFirst != boostLast);
            d->setProperty ("boostLastAgain", printWith ({ pa, boost }) == boostLast);
            // (the Boost off the board is the Boost switched off)
            d->setProperty ("boostOffTheBoardIsBoostOff", printWith ({ pa }) == printWith ({ boost, pa }, false));
            d->setProperty ("prints", ab + " " + ba + " " + boostFirst + " " + boostLast);
            o->setProperty ("order", var (d));
        }

        //----------------------------------------------------------------------
        // 13f. Every switch and knob of two pedals thrown end to end while a tone plays: no click.
        {
            Rig rig (library);
            setUp (rig);
            rig.p.setBoard ({ boost, pa, unity });
            settleBoard (rig);
            Array<var> moved;
            std::vector<float> out;
            heapCalls = 0;

            for (const auto& id : { pa, unity })
            {
                const auto e = entryOf (rig, id);

                for (const auto& [name, q] : { std::pair<const char*, RangedAudioParameter*> { "On", e.on }, { "Drive", e.drive }, { "Tone", e.tone }, { "Blend", e.blend }, { "Level", e.level } })
                {
                    if (q == nullptr)
                        continue;

                    auto worst = 0.0;
                    out.clear();
                    rig.play (0.3, 0.2f, &out);

                    for (const auto value : { 1.0f, 0.0f, 1.0f, 0.0f, q == e.on ? 1.0f : q->getDefaultValue() })
                    {
                        const auto at = out.size();
                        q->setValueNotifyingHost (value);
                        rig.play (0.45, 0.2f, &out);
                        const auto steady = jmax (stepOf (out, at - 2400, at), stepOf (out, out.size() - 2400, out.size()));
                        worst = jmax (worst, stepOf (out, at, at + 7200) / (steady + 1.0e-7));
                    }

                    auto m = new DynamicObject();
                    m->setProperty ("name", (id == pa ? "Green Drive " : "Unity ") + String (name));
                    m->setProperty ("worstStepRatio", worst);
                    m->setProperty ("finite", allFinite (out));
                    moved.add (var (m));
                }
            }

            o->setProperty ("thrown", moved);
            o->setProperty ("thrownHeapCalls", (int) heapCalls.load());
            o->setProperty ("thrownBadBlocks", rig.p.badBlocks());
        }

        //----------------------------------------------------------------------
        // 13g. The board changed while a tone plays: one dip each time, as an amp sound's; nothing on the heap in the
        //      audio thread; an amp sound and a board together are one dip; of twenty requests the last plays.
        {
            Rig rig (library);
            setUp (rig);
            Array<var> changes;
            const auto alive = aliveSteady();
            const auto change = [&] (const String& what, const StringArray& ids, const String& ampToo = {})
            {
                std::vector<float> out;
                rig.play (0.3, 0.2f, &out);
                const auto at = out.size();
                const auto dips = rig.p.dipsDone(), boards = rig.p.boardsTaken(), swaps = rig.p.swapsDone();
                heapCalls = 0;
                const auto start = Time::getMillisecondCounterHiRes();

                if (ampToo.isNotEmpty())
                    rig.p.setAmpSound (ampToo);

                const auto answer = rig.p.setBoard (ids);
                auto took = -1.0;

                while (rig.p.boardsTaken() == boards && Time::getMillisecondCounterHiRes() - start < 8000.0)
                {
                    rig.run (64, 0.2f, &out);
                    Thread::sleep (1);
                }

                took = Time::getMillisecondCounterHiRes() - start;
                settleBoard (rig, 0.2f, &out);
                rig.play (0.4, 0.2f, &out);
                auto h = changeHeard (out, at);
                h->setProperty ("what", what);
                h->setProperty ("ok", answer.ok);
                h->setProperty ("dips", rig.p.dipsDone() - dips);
                h->setProperty ("boards", rig.p.boardsTaken() - boards);
                h->setProperty ("swaps", rig.p.swapsDone() - swaps);
                h->setProperty ("heapCalls", (int) heapCalls.load());
                h->setProperty ("requestToDipMs", took);
                h->setProperty ("order", idsOf (rig));
                h->setProperty ("badBlocks", rig.p.badBlocks());
                changes.add (var (h.get()));
            };
            change ("a pedal added", { boost, pa });
            change ("a second added", { boost, pa, pb });
            change ("moved", { pb, boost, pa });
            change ("one swapped for another", { pb, boost, unity });
            change ("one taken off", { boost, unity });
            change ("three at once", { pa, pb, two, boost });
            change ("the Boost taken off", { pa, pb, two });
            change ("an amp sound and a board together", { boost, pa }, a2b);
            change ("back to the starting board", { boost });
            o->setProperty ("changes", changes);
            o->setProperty ("aliveAfterChanges", aliveSoon (alive) - alive);

            // (twenty requests in a second: each a whole other board)
            const auto boards = rig.p.boardsTaken(), dips = rig.p.dipsDone(), passed = rig.p.boardsPassedBy();
            heapCalls = 0;
            std::vector<float> out;

            for (int i = 0; i < 20; ++i)
            {
                rig.p.setBoard (i % 4 == 0 ? StringArray { boost, pa } : i % 4 == 1 ? StringArray { pb, boost, pa } : i % 4 == 2 ? StringArray { unity, pb } : StringArray { boost, two, unity, pa });

                for (int b = 0; b < 12; ++b)
                {
                    rig.run (64, 0.2f, &out);
                    Thread::sleep (4);
                }
            }

            settleBoard (rig, 0.2f, &out);
            auto t = new DynamicObject();
            t->setProperty ("order", idsOf (rig));
            t->setProperty ("boardsTaken", rig.p.boardsTaken() - boards);
            t->setProperty ("boardsPassed", rig.p.boardsPassedBy() - passed);
            t->setProperty ("dips", rig.p.dipsDone() - dips);
            t->setProperty ("heapCalls", (int) heapCalls.load());
            t->setProperty ("finite", allFinite (out));
            t->setProperty ("alive", aliveSoon (alive + 3) - alive);   // (the last board has three pedals)
            t->setProperty ("badBlocks", rig.p.badBlocks());
            Rig fresh (library);
            setUp (fresh);
            fresh.p.setAmpSound (a2b);
            fresh.p.setBoard ({ boost, two, unity, pa });
            fresh.settle (fresh.p.swapsDone() + 1);
            settleBoard (fresh);
            t->setProperty ("lastPlays", printOf (fromRest (rig, 0.5, 0.2f)) == printOf (fromRest (fresh, 0.5, 0.2f)));
            o->setProperty ("twenty", var (t));
        }

        //----------------------------------------------------------------------
        // 13h. Three pedals of each kind that plays live, all on, their knobs off their rest, in blocks of 1 to 4096:
        //      nothing on the heap in the audio thread. And what such a board costs, for one amp and for six.
        {
            Array<var> kinds;

            for (const auto& kind : StringArray { "a1", "a2", "lstm", "linear", "chain" })
            {
                auto q = new DynamicObject();
                StringArray ids;
                auto costs = 0.0;
                auto allOk = true;

                for (int n = 1; n <= 3; ++n)
                {
                    const auto thisOne = library.addPedalNow (fileOf (kind + "_" + String (n)), look (kind + " " + String (n), "drive,tone,blend"));
                    allOk = allOk && thisOne.ok;
                    ids.add (thisOne.pedal.id);
                    costs += thisOne.pedal.cost;
                }

                q->setProperty ("kind", kind);
                q->setProperty ("added", allOk);
                q->setProperty ("costsAddedUp", costs);
                const auto dress = [&] (Rig& rig)
                {
                    rig.p.setAmpSound (a2);
                    rig.p.setCab (cab);
                    rig.settle (2);
                    const auto answer = rig.p.setBoard ({ ids[0], boost, ids[1], ids[2] });
                    settleBoard (rig);

                    for (const auto& e : rig.p.board())
                        if (! e.boost)
                        {
                            set (e.drive, 6.5f);
                            set (e.tone, 7.0f);
                            set (e.blend, 6.0f);
                            set (e.level, 5.5f);
                        }

                    rig.play (0.3, 0.2f);
                    return answer.ok;
                };

                {
                    Rig rig (library);
                    q->setProperty ("onTheBoard", dress (rig));
                    std::vector<float> out;
                    heapCalls = 0;

                    for (int round = 0; round < 3; ++round)
                        for (const auto size : { 1, 2, 7, 63, 64, 65, 100, 512, 1000, 4096 })
                            rig.run (size, 0.2f, &out);

                    q->setProperty ("heapCalls", (int) heapCalls.load());
                    q->setProperty ("finite", allFinite (out));
                    q->setProperty ("rms", rmsOf (out, 0, out.size()));
                    q->setProperty ("badBlocks", rig.p.badBlocks());
                    q->setProperty ("latency", rig.p.getLatencySamples());
                    String states;

                    for (const auto& e : rig.p.board())
                        states << stateOf (e) << ' ';

                    q->setProperty ("states", states.trim());

                    // (from a board's request to its dip: the loader reads and sizes all three again)
                    const auto boards = rig.p.boardsTaken();
                    const auto start = Time::getMillisecondCounterHiRes();
                    rig.p.setBoard ({ boost, ids[2], ids[1], ids[0] });

                    while (rig.p.boardsTaken() == boards && Time::getMillisecondCounterHiRes() - start < 8000.0)
                    {
                        rig.run (64, 0.2f);
                        Thread::sleep (1);
                    }

                    q->setProperty ("requestToDipMs", Time::getMillisecondCounterHiRes() - start);
                }

                for (const auto instances : { 1, 6 })
                {
                    OwnedArray<Rig> rigs;

                    for (int i = 0; i < instances; ++i)
                        dress (*rigs.add (new Rig (library)));

                    auto best = 1.0e9, worst = 0.0;
                    long heap = 0;

                    for (int rep = 0; rep < 5; ++rep)
                    {
                        std::vector<double> times;
                        heapCalls = 0;

                        for (int b = 0; b < 750; ++b)
                        {
                            auto all = 0.0;

                            for (auto* r : rigs)
                            {
                                r->run (64, 0.2f);
                                all += r->lastSeconds;
                            }

                            times.push_back (all * 1.0e6);
                        }

                        heap += heapCalls.load();
                        std::sort (times.begin(), times.end());
                        worst = jmax (worst, times.back());
                        best = jmin (best, times[times.size() / 2]);
                    }

                    const String key (instances == 1 ? "one" : "six");
                    q->setProperty (key + "MedianMicros", best);
                    q->setProperty (key + "WorstMicros", worst);
                    q->setProperty (key + "HeapCalls", (int) heap);
                }

                kinds.add (var (q));

                for (const auto& id : ids)
                    library.removePedal (id);
            }

            o->setProperty ("kinds", kinds);
        }

        //----------------------------------------------------------------------
        // 13i. The band's room: amp sounds are counted and always played; pedals are played while there is room.
        {
            auto r = new DynamicObject();
            Rig one (library), another (library);
            one.settle (1);
            another.settle (1);
            const auto empty = library.room().used;
            one.p.setAmpSound (a2);
            one.settle (2);
            const auto withAmp = library.room().used;
            set (byId (one.p, "transpose"), -2.0f);
            const auto withTranspose = library.room().used;
            set (byId (one.p, "transpose"), 0.0f);
            one.p.setBoard ({ boost, pa });
            settleBoard (one);
            const auto withPedal = library.room().used;
            set (entryOf (one, pa).on, 0.0f);
            r->setProperty ("empty", empty);
            r->setProperty ("ampSound", withAmp - empty);
            r->setProperty ("ampSoundCost", library.find (a2)->cost);
            r->setProperty ("transpose", withTranspose - withAmp);
            r->setProperty ("pedal", withPedal - withAmp);
            r->setProperty ("pedalCost", library.findPedal (pa)->cost);
            r->setProperty ("offStillCounts", library.room().used - withAmp);
            set (entryOf (one, pa).on, 1.0f);

            // (no room for one more: put on by a person, the board does not change and the answer says why)
            library.setRoomLimitForTest (withPedal + 0.5 * library.findPedal (pb)->cost);
            const auto before = idsOf (one);
            const auto boards = one.p.boardsTaken();
            const auto can = one.p.canAdd (pb);
            const auto refused = one.p.setBoard ({ boost, pa, pb });
            settleBoard (one);
            r->setProperty ("refusedOk", refused.ok);
            r->setProperty ("refused", refused.error);
            r->setProperty ("refusedNeeds", refused.needs);
            r->setProperty ("refusedFree", refused.free);
            r->setProperty ("canAddSaysTheSame", ! can.ok && can.error == refused.error);
            r->setProperty ("refusedChangesNothing", idsOf (one) == before && one.p.boardsTaken() == boards);
            // (one swapped for another of the same cost fits: what the one leaving takes is given back first)
            const auto swap = one.p.setBoard ({ boost, pb });
            settleBoard (one);
            r->setProperty ("swapOk", swap.ok);
            one.p.setBoard ({ boost, pa });
            settleBoard (one);

            // (brought by settings where there is no room: it stays on the board, passed by, and says so)
            MemoryBlock settings;
            {
                library.setRoomLimitForTest (1.0e9);
                Rig donor (library);
                donor.settle (1);
                donor.p.setBoard ({ boost, pb });
                settleBoard (donor);
                set (entryOf (donor, pb).drive, 7.5f);
                donor.p.getStateInformation (settings);
            }
            library.setRoomLimitForTest (library.room().used + 0.5 * library.findPedal (pb)->cost);
            another.p.setStateInformation (settings.getData(), (int) settings.getSize());
            settleBoard (another);
            const auto pieces = another.p.pedalPiecesRun();
            another.play (0.5, 0.2f);
            MemoryBlock writtenBack;
            another.p.getStateInformation (writtenBack);
            r->setProperty ("broughtStates", idsOf (another).replace (pb.substring (0, 6), "b") + ": " + stateOf (entryOf (another, pb)));
            r->setProperty ("broughtStatus", another.p.status());
            r->setProperty ("broughtIsPassedBy", another.p.pedalPiecesRun() - pieces);
            r->setProperty ("broughtWrittenBackTheSame", writtenBack == settings);
            r->setProperty ("broughtKnobKept", valueOf (entryOf (another, pb).drive));
            // (room appears: nothing by itself; when asked again, it plays)
            library.setRoomLimitForTest (1.0e9);
            another.play (0.3, 0.2f);
            r->setProperty ("roomAloneChangesNothing", stateOf (entryOf (another, pb)));
            another.p.tryBoardAgain();
            settleBoard (another);
            const auto piecesThen = another.p.pedalPiecesRun();
            another.play (0.5, 0.2f);
            r->setProperty ("askedAgain", stateOf (entryOf (another, pb)));
            r->setProperty ("askedAgainPlays", another.p.pedalPiecesRun() - piecesThen);
            r->setProperty ("askedAgainStatus", another.p.status());

            // (room once given is kept, and an amp sound is never refused: the band is then over, and says so)
            library.setRoomLimitForTest (0.5);
            another.p.setAmpSound (a2b);
            another.settle (another.p.swapsDone() + 1);
            std::vector<float> heard;
            another.play (0.3, 0.2f, &heard);
            r->setProperty ("overFull", library.overFull());
            r->setProperty ("ampSoundPlaysAnyway", rmsOf (heard, 0, heard.size()));
            r->setProperty ("roomKept", stateOf (entryOf (another, pb)) + " " + stateOf (entryOf (one, pa)));
            library.setRoomLimitForTest (1.0e9);

            // (an amp sound whose cost was never measured counts as 3)
            const auto aside = folder.getChildFile ("unmeasured").getChildFile ("Amps");
            aside.createDirectory();
            library.fileOf (*library.find (a2)).copyFileTo (aside.getChildFile (a2 + ".nam"));
            Library bare (aside);
            r->setProperty ("unmeasuredCountsAs", bare.costOf (a2));
            r->setProperty ("limitAtStart", bare.room().limit);
            r->setProperty ("bandRoom", Library::bandRoom);
            o->setProperty ("room", var (r));
        }

        //----------------------------------------------------------------------
        // 13j. The settings, and presets.
        {
            auto s = new DynamicObject();
            Rig one (library), rigTwo (library);
            setUp (one);
            rigTwo.settle (1);
            const auto old = textOf (one.p);   // (the starting board: as settings were before boards)
            s->setProperty ("startingBoardWritesNone", ! old.contains ("<Board") && ! old.contains ("p1On"));
            one.p.setBoard ({ pb, boost, pa, unity });
            settleBoard (one);
            set (entryOf (one, pb).drive, 7.25f);
            set (entryOf (one, pb).tone, 3.5f);
            set (entryOf (one, pb).level, 6.0f);
            set (entryOf (one, pa).on, 0.0f);
            set (entryOf (one, unity).blend, 4.0f);
            MemoryBlock a, b, c;
            one.p.getStateInformation (a);
            rigTwo.p.setStateInformation (a.getData(), (int) a.getSize());
            rigTwo.p.getStateInformation (b);
            rigTwo.settle (3);
            settleBoard (rigTwo);
            const auto boards = rigTwo.p.boardsTaken(), swaps = rigTwo.p.swapsDone(), dips = rigTwo.p.dipsDone();
            rigTwo.p.setStateInformation (a.getData(), (int) a.getSize());
            rigTwo.play (0.3, 0.2f);
            rigTwo.p.getStateInformation (c);
            s->setProperty ("text", textOf (one.p));
            s->setProperty ("thereAndBack", a == b && a == c);
            s->setProperty ("orderKept", idsOf (rigTwo) == idsOf (one));
            s->setProperty ("handedBackLoadsNothing", rigTwo.p.boardsTaken() == boards && rigTwo.p.swapsDone() == swaps && rigTwo.p.dipsDone() == dips && ! rigTwo.p.isLoading());
            one.p.reset();
            rigTwo.p.reset();
            s->setProperty ("soundsTheSame", printOf (fromRest (one, 0.5, 0.2f)) == printOf (fromRest (rigTwo, 0.5, 0.2f)));

            // (a preset is the band's sound: it holds the board, and not the player's own levels and tuning)
            auto pr = new DynamicObject();
            int index = -2;
            bool edited = true;
            pr->setProperty ("saved", savePreset (one.p, "With pedals"));
            const auto presetText = presetFolder().getChildFile ("With pedals.xml").loadFileAsString();
            pr->setProperty ("holdsTheBoard", presetText.contains ("<Board") && presetText.contains (pb) && ! presetText.contains ("transpose=") && ! presetText.contains ("output="));
            const auto list = presetFiles();
            presetStatus (one.p, list, index, edited);
            pr->setProperty ("onIt", index >= 0 && ! edited);
            set (entryOf (one, pb).tone, 8.0f);
            presetStatus (one.p, list, index, edited);
            pr->setProperty ("editedAfterAPedalsKnob", index >= 0 && edited);
            set (entryOf (one, pb).tone, 3.5f);
            one.p.setBoard ({ boost, pb, pa, unity });
            settleBoard (one);
            presetStatus (one.p, list, index, edited);
            pr->setProperty ("editedAfterAMove", index >= 0 && edited);
            Rig three (library);
            three.settle (1);
            set (byId (three.p, "transpose"), -3.0f);
            set (byId (three.p, "output"), -4.0f);
            pr->setProperty ("loaded", loadPreset (three.p, presetFolder().getChildFile ("With pedals.xml")));
            three.settle (3);
            settleBoard (three);
            pr->setProperty ("bringsItsBoard", idsOf (three) == idsOf (rigTwo));
            pr->setProperty ("leavesThePlayersOwn", String (valueOf (byId (three.p, "transpose")), 0) + " " + String (valueOf (byId (three.p, "output")), 1));
            presetStatus (three.p, list, index, edited);
            pr->setProperty ("loadedIsOnIt", index >= 0 && ! edited);
            const auto users = library.pedalUsers (pb);
            pr->setProperty ("usersOfB", String (users.boards.size()) + " boards; presets: " + users.presets.joinIntoString (","));
            s->setProperty ("preset", var (pr));

            // (settings from before boards, given to an amp with pedals: the pedals come off, and they are written
            //  back the same bytes)
            const auto oldXml = parseXML (old);
            rigTwo.p.setState (*oldXml);
            settleBoard (rigTwo);
            s->setProperty ("noBoardTakesThePedalsOff", idsOf (rigTwo) == "boost" && textOf (rigTwo.p) == old);
            s->setProperty ("thenAllHidden", ! byId (rigTwo.p, "p1On")->isAutomatable() && ! byId (rigTwo.p, "p2Level")->isAutomatable() && ! byId (rigTwo.p, "p3Tone")->isAutomatable());

            // (a board without the Boost: off the board and off, whatever `boostOn` says)
            auto noBoost = one.p.createState();
            noBoost->setAttribute ("boostOn", 1);
            noBoost->getChildByName ("Board")->removeChildElement (noBoost->getChildByName ("Board")->getChildByName ("Boost"), true);
            rigTwo.p.setState (*noBoost);
            settleBoard (rigTwo);
            s->setProperty ("noBoostInTheBoard", ! idsOf (rigTwo).contains ("boost") && valueOf (byId (rigTwo.p, "boostOn")) < 0.5f && ! byId (rigTwo.p, "boostOn")->isAutomatable()
                                                 && textOf (rigTwo.p).contains ("boostOn=\"0\"") && ! textOf (rigTwo.p).contains ("<Boost"));

            // (a knob the pedal does not have: not written; Green Drive has no Blend, Unity has every knob)
            const auto written = one.p.createState();
            String knobsWritten;

            for (auto* e : written->getChildByName ("Board")->getChildWithTagNameIterator ("Pedal"))
            {
                knobsWritten << e->getStringAttribute ("name") << ":";

                for (int i = 0; i < e->getNumAttributes(); ++i)
                    knobsWritten << " " << e->getAttributeName (i);

                knobsWritten << "; ";
            }

            s->setProperty ("knobsWritten", knobsWritten);

            // (a pedal the band does not have: it keeps its place and its attributes byte for byte, is passed by, and
            //  plays, as its settings say, once its file is added)
            const auto late = library.addPedalNow (fileOf ("late"), look ("Late Bloomer", "drive,tone"));
            Rig donor (library);
            donor.settle (1);
            donor.p.setBoard ({ boost, late.pedal.id, pa });
            settleBoard (donor);
            set (entryOf (donor, late.pedal.id).drive, 7.25f);
            set (entryOf (donor, late.pedal.id).tone, 3.5f);
            set (entryOf (donor, late.pedal.id).level, 6.5f);
            MemoryBlock kept;
            donor.p.getStateInformation (kept);
            const auto keptText = textOf (donor.p);
            const auto heardWith = printOf (fromRest (donor, 0.5, 0.2f));
            const auto users2 = library.pedalUsers (late.pedal.id);
            const auto usedBefore = library.room().used;
            const auto alive = aliveSteady();
            const auto dipsBefore = donor.p.dipsDone();
            auto del = new DynamicObject();
            del->setProperty ("usersBefore", users2.boards.size());
            del->setProperty ("refusedBoost", ! library.removePedal (boost));
            del->setProperty ("refusedUnknown", ! library.removePedal (String::repeatedString ("9a", 32)));
            library.takeRunning = [] { return true; };
            del->setProperty ("refusedDuringATake", ! library.removePedal (late.pedal.id) && library.findPedal (late.pedal.id).has_value());
            library.takeRunning = nullptr;
            del->setProperty ("removed", library.removePedal (late.pedal.id));
            settleBoard (donor);
            del->setProperty ("boardLosesIt", idsOf (donor));
            del->setProperty ("oneDip", donor.p.dipsDone() - dipsBefore);
            del->setProperty ("othersKeepTheirs", approximatelyEqual (valueOf (entryOf (donor, pa).level), 5.0f) && stateOf (entryOf (donor, pa)) == "playing");
            del->setProperty ("roomGivenBack", usedBefore - library.room().used);
            del->setProperty ("itsCost", late.pedal.cost);
            del->setProperty ("modelFreed", alive - aliveSoon (alive - 1));
            del->setProperty ("outOfTheIndex", ! library.findPedal (late.pedal.id) && ! library.pedalFolder().getChildFile ("index.xml").loadFileAsString().contains (late.pedal.id));

            for (int i = 0; i < 200 && library.pedalFile (late.pedal.id).existsAsFile(); ++i)
                Thread::sleep (10);

            del->setProperty ("fileGone", ! library.pedalFile (late.pedal.id).existsAsFile());
            s->setProperty ("delete", var (del));

            // (the settings kept aside still name it; brought back, it is in its place, passed by)
            Rig keeper (library);
            keeper.settle (1);
            keeper.p.setStateInformation (kept.getData(), (int) kept.getSize());
            settleBoard (keeper);
            MemoryBlock keptBack;
            keeper.p.getStateInformation (keptBack);
            auto m = new DynamicObject();
            m->setProperty ("byteForByte", keptBack == kept && textOf (keeper.p) == keptText);
            m->setProperty ("order", idsOf (keeper));
            m->setProperty ("state", stateOf (entryOf (keeper, late.pedal.id)));
            m->setProperty ("status", keeper.p.status());
            m->setProperty ("knobsToStartFrom", String (entryOf (keeper, late.pedal.id).drive != nullptr ? "drive " : "") + (entryOf (keeper, late.pedal.id).tone != nullptr ? "tone " : "")
                                                + (entryOf (keeper, late.pedal.id).blend != nullptr ? "blend" : ""));
            m->setProperty ("hiddenWhileMissing", ! byId (keeper.p, "p" + String (entryOf (keeper, late.pedal.id).place + 1) + "On")->isAutomatable());
            const auto passedBy = printOf (fromRest (keeper, 0.5, 0.2f));
            Rig without (library);
            without.settle (1);
            without.p.setBoard ({ boost, pa });
            settleBoard (without);
            m->setProperty ("heardWithoutIt", passedBy == printOf (fromRest (without, 0.5, 0.2f)) && passedBy != heardWith);
            // (the same file added again, as a new pedal: every stored thing that named it plays it again)
            const auto lateAgain = library.addPedalNow (fileOf ("late"), look ("Late again", "drive,tone"));
            settleBoard (keeper);
            m->setProperty ("addedAgain", lateAgain.ok && lateAgain.pedal.id == late.pedal.id);
            m->setProperty ("stateOnceAdded", stateOf (entryOf (keeper, late.pedal.id)));
            m->setProperty ("knobsAsItsSettingsSay", String (valueOf (entryOf (keeper, late.pedal.id).drive), 2) + " " + String (valueOf (entryOf (keeper, late.pedal.id).tone), 2) + " "
                                                     + String (valueOf (entryOf (keeper, late.pedal.id).level), 2) + " " + String (valueOf (entryOf (keeper, late.pedal.id).on), 0));
            m->setProperty ("playsAgain", printOf (fromRest (keeper, 0.5, 0.2f)) == heardWith);
            m->setProperty ("statusOnceAdded", keeper.p.status());
            s->setProperty ("missing", var (m));

            // (deleted while a board that names it is being built, twenty times over)
            auto race = new DynamicObject();
            const auto aliveBefore = aliveSteady();
            auto everOnABoard = 0;

            for (int i = 0; i < 20; ++i)
            {
                const auto made2 = library.addPedalNow (fileOf ("late"), look ("Late", "drive"));
                without.p.setBoard ({ boost, pa, made2.pedal.id });   // (asked for, and not waited for)
                everOnABoard += without.p.hasOnBoard (made2.pedal.id) ? 1 : 0;
                keeper.p.setBoard ({ boost });
                library.removePedal (made2.pedal.id);
                without.run (64, 0.2f);
            }

            settleBoard (without);
            settleBoard (keeper);
            std::vector<float> after;
            without.play (0.3, 0.2f, &after);

            for (int i = 0; i < 200 && library.pedalFile (late.pedal.id).existsAsFile(); ++i)
                Thread::sleep (10);

            race->setProperty ("wasOnTheBoardEachTime", everOnABoard);
            race->setProperty ("order", idsOf (without));
            race->setProperty ("finite", allFinite (after) && rmsOf (after, 0, after.size()) > 1.0e-6);
            race->setProperty ("fileGone", ! library.pedalFile (late.pedal.id).existsAsFile());
            race->setProperty ("alive", aliveSoon (aliveBefore - 2) - aliveBefore);   // (keeper's board went back to the Boost alone: its two pedals' models are freed; the other amp's board is as it was)
            race->setProperty ("badBlocks", without.p.badBlocks());
            race->setProperty ("status", without.p.status());
            s->setProperty ("deletedWhileBuilt", var (race));
            o->setProperty ("settings", var (s));
        }

        //----------------------------------------------------------------------
        // 13k. A pedal gone wrong (its output is not numbers; put in the folder past the checks), and one of a kind
        //      that cannot be played: the instrument is heard without it, and it is counted or said.
        {
            const auto wildId = String::repeatedString ("cd", 32), heapId = String::repeatedString ("ef", 32);
            made.getChildFile ("wild.nam").copyFileTo (library.pedalFolder().getChildFile (wildId + ".nam"));
            made.getChildFile ("convnet.nam").copyFileTo (library.pedalFolder().getChildFile (heapId + ".nam"));
            const auto indexFile = library.pedalFolder().getChildFile ("index.xml");
            const auto indexBefore = indexFile.loadFileAsString();
            indexFile.replaceWithText (indexBefore.replace ("</Pedals>", "<Pedal id=\"" + wildId + "\" name=\"Wild\" knobs=\"\"/><Pedal id=\"" + heapId + "\" name=\"Heap\" knobs=\"\"/></Pedals>"));
            auto w = new DynamicObject();
            {
                Library second (library.folder());
                second.setRoomLimitForTest (1.0e9);
                Rig rig (second), plain (second);
                rig.settle (1);
                plain.settle (1);
                const auto clean = fromRest (plain, 0.5, 0.2f);
                rig.p.setBoard ({ boost, wildId });
                settleBoard (rig);
                heapCalls = 0;
                const auto heard = fromRest (rig, 0.5, 0.2f);
                w->setProperty ("wildListed", second.findPedal (wildId).has_value());
                w->setProperty ("wildFinite", allFinite (heard));
                w->setProperty ("wildHeardAsWithoutIt", printOf (heard) == printOf (clean));
                w->setProperty ("wildBadBlocks", rig.p.badBlocks());
                w->setProperty ("wildHeapCalls", (int) heapCalls.load());
                rig.p.setBoard ({ boost, heapId });
                settleBoard (rig);
                heapCalls = 0;
                const auto heard2 = fromRest (rig, 0.5, 0.2f);
                w->setProperty ("heapKindState", stateOf (entryOf (rig, heapId)));
                w->setProperty ("heapKindStatus", rig.p.status());
                w->setProperty ("heapKindHeardAsWithoutIt", printOf (heard2) == printOf (clean));
                w->setProperty ("heapKindHeapCalls", (int) heapCalls.load());
            }
            indexFile.replaceWithText (indexBefore);
            library.pedalFolder().getChildFile (wildId + ".nam").deleteFile();
            library.pedalFolder().getChildFile (heapId + ".nam").deleteFile();
            o->setProperty ("goneWrong", var (w));
        }

        //----------------------------------------------------------------------
        // 13l. A device that is not at 48 kHz, and back: the board is freed and built again.
        {
            Rig rig (library), fresh (library);
            setUp (rig);
            setUp (fresh);
            rig.p.setBoard ({ boost, pa, unity });
            fresh.p.setBoard ({ boost, pa, unity });
            settleBoard (rig);
            settleBoard (fresh);
            auto r = new DynamicObject();
            const auto alive = aliveSteady();
            rig.p.prepareToPlay (44100.0, 64);
            settleBoard (rig);
            std::vector<float> off;
            rig.play (0.3, 0.2f, &off);
            r->setProperty ("status", rig.p.status());
            r->setProperty ("peakAt44", peakOf (off, 0, off.size()));
            r->setProperty ("modelsFreedAt44", alive - aliveSoon (alive - 2));   // (the two pedals': in the amp sound's place stands the silent one)
            r->setProperty ("orderAt44", idsOf (rig));
            rig.p.prepareToPlay (rate, 64);
            rig.settle (rig.p.swapsDone() + 1);
            settleBoard (rig);
            r->setProperty ("modelsBack", aliveSoon (alive) - alive);
            r->setProperty ("statesBack", stateOf (entryOf (rig, pa)) + " " + stateOf (entryOf (rig, unity)));
            r->setProperty ("statusBack", rig.p.status());
            r->setProperty ("playsAsBefore", printOf (fromRest (rig, 0.5, 0.2f)) == printOf (fromRest (fresh, 0.5, 0.2f)));

            // (an amp with pedals and no amp sound says the rate too)
            Rig bare (library);
            bare.settle (1);
            bare.p.setBoard ({ boost, pa });
            settleBoard (bare);
            bare.p.prepareToPlay (44100.0, 64);
            settleBoard (bare);
            r->setProperty ("statusWithPedalsOnly", bare.p.status());
            o->setProperty ("otherRate", var (r));
        }

        //----------------------------------------------------------------------
        // 13m. What the real-time review asked for (docs/nam-plan.md 5d 15, P4a).
        {
            auto m = new DynamicObject();
            const auto peakNow = [] (Rig& rig, double seconds = 0.1)
            {
                std::vector<float> out;
                rig.play (seconds, 0.2f, &out);
                return (double) peakOf (out, 0, out.size());
            };

            // A pedal moved along the board changes no name and no place, and shape() goes up all the same: a phone's
            // `board` is in the board's order.
            {
                Rig rig (library);
                rig.settle (1);
                rig.p.setBoard ({ boost, pa, pb });
                settleBoard (rig);
                const auto before = rig.p.shape();
                rig.p.setBoard ({ pa, boost, pb });
                settleBoard (rig);
                const auto moved = rig.p.shape();
                rig.p.setBoard ({ pa, boost, pb });
                settleBoard (rig);
                m->setProperty ("shapeUpOnAMove", moved - before);
                m->setProperty ("shapeUpOnTheSameAgain", rig.p.shape() - moved);
                m->setProperty ("orderAfterTheMove", idsOf (rig));
            }

            // A board that a later one overtakes while its own dip is fading down is not played. With no amp sound,
            // so that the board is all there is to hear: the board that plays has Unity at Level 10 (+12 dB); the
            // second board is asked for and, once its dip has begun, a third (Unity again, new, so at rest). The
            // loader is kept busy by another amp meanwhile, so the third cannot be there when the first dip ends.
            // Then: the second was handed back unplayed, the first plays on at +12 dB until the third's own dip.
            {
                Rig rig (library), other (library), fresh (library);
                rig.settle (1);
                other.settle (1);
                fresh.settle (1);

                for (auto* r : { &rig, &fresh })
                {
                    set (byId (r->p, "gateOn"), 0.0f);
                    set (byId (r->p, "boostOn"), 0.0f);
                }

                rig.play (0.3, 0.2f);
                const auto plain = peakNow (rig);
                rig.p.setBoard ({ boost, unity });
                set (entryOf (rig, unity).level, 10.0f);
                settleBoard (rig, 0.2f);
                rig.play (0.3, 0.2f);
                const auto loud = peakNow (rig);
                const auto dips = rig.p.dipsDone(), boards = rig.p.boardsTaken(), passed = rig.p.boardsPassedBy();

                rig.p.setBoard ({ boost, pa });
                const auto start = Time::getMillisecondCounter();

                while (rig.p.dipsDone() == dips && Time::getMillisecondCounter() - start < 8000)   // (until its dip begins)
                {
                    rig.run (64, 0.2f);
                    Thread::sleep (1);
                }

                for (int i = 0; i < 12; ++i)   // (the loader's next quarter of a second and more: twelve boards of three for another amp)
                    other.p.setBoard (i % 2 == 0 ? StringArray { pa, pb, two } : StringArray { boost });

                rig.run (64, 0.2f);
                rig.run (64, 0.2f);   // (192 samples into a fade of 480)
                rig.p.setBoard ({ boost, unity });
                std::vector<float> out;
                rig.play (0.04, 0.2f, &out);   // (the rest of the dip and the fade back in, with room to spare; a moment of the clock)
                const auto between = (double) peakOf (out, out.size() - 480, out.size());
                m->setProperty ("overtakenDipsByThen", rig.p.dipsDone() - dips);
                m->setProperty ("overtakenBoardsByThen", rig.p.boardsTaken() - boards);
                m->setProperty ("overtakenPassedByThen", rig.p.boardsPassedBy() - passed);
                m->setProperty ("overtakenLevelBetweenDb", dB (between, loud));
                m->setProperty ("loudDb", dB (loud, plain));
                settleBoard (rig, 0.2f);
                settleBoard (other);
                rig.play (0.3, 0.2f);
                m->setProperty ("overtakenDips", rig.p.dipsDone() - dips);
                m->setProperty ("overtakenBoards", rig.p.boardsTaken() - boards);
                m->setProperty ("overtakenPassed", rig.p.boardsPassedBy() - passed);
                m->setProperty ("overtakenLevelAfterDb", dB (peakNow (rig), plain));
                m->setProperty ("overtakenOrder", idsOf (rig));
                fresh.p.setBoard ({ boost, unity });
                settleBoard (fresh);
                m->setProperty ("overtakenLastPlays", printOf (fromRest (rig, 0.5, 0.2f)) == printOf (fromRest (fresh, 0.5, 0.2f)));
                m->setProperty ("overtakenBadBlocks", rig.p.badBlocks());
            }

            // A pedal whose output is numbers, but far beyond any sound (one weight of 3e38; put in the folder past
            // the checks). Its model's piece passes the look for numbers; our Tone and Level after it, and the Boost
            // after those, are left holding something that is not a number. The last look after the board makes it
            // silence and clears them: counted while the pedal is on, and with the pedal off the amp is the amp
            // without it, at once.
            {
                const auto hugeId = String::repeatedString ("ab", 32);
                fileOf ("huge").copyFileTo (library.pedalFolder().getChildFile (hugeId + ".nam"));
                const auto indexFile = library.pedalFolder().getChildFile ("index.xml");
                const auto indexBefore = indexFile.loadFileAsString();
                indexFile.replaceWithText (indexBefore.replace ("</Pedals>", "<Pedal id=\"" + hugeId + "\" name=\"Huge\" knobs=\"tone\" cost=\"0.05\"/></Pedals>"));
                {
                    Library second (library.folder());
                    second.setRoomLimitForTest (1.0e9);
                    Rig rig (second), plain (second);
                    setUp (rig);
                    setUp (plain);
                    rig.p.setBoard ({ hugeId, boost });
                    settleBoard (rig);
                    auto e = entryOf (rig, hugeId);
                    m->setProperty ("hugeState", stateOf (e));
                    set (e.tone, 10.0f);
                    set (e.level, 10.0f);
                    const auto badBefore = rig.p.badBlocks();
                    heapCalls = 0;
                    std::vector<float> during;
                    rig.play (0.5, 0.9f, &during);
                    m->setProperty ("hugeFinite", allFinite (during));
                    m->setProperty ("hugePeakWhileOn", peakOf (during, 0, during.size()));
                    m->setProperty ("hugeBadWhileOn", rig.p.badBlocks() - badBefore);
                    m->setProperty ("hugePieces", (int) (during.size() / 64));
                    set (e.on, 0.0f);
                    rig.play (0.1, 0.9f);   // (the footswitch's fade, 30 ms, and a little more)
                    const auto badAfter = rig.p.badBlocks();
                    std::vector<float> after;
                    rig.play (0.5, 0.2f, &after);
                    m->setProperty ("hugeBadAfterOff", rig.p.badBlocks() - badAfter);
                    m->setProperty ("hugePeakAfterOff", peakOf (after, after.size() / 2, after.size()));
                    m->setProperty ("hugeHeapCalls", (int) heapCalls.load());
                    m->setProperty ("hugeOffPlaysAsWithoutIt", printOf (fromRest (rig, 0.5, 0.2f)) == printOf (fromRest (plain, 0.5, 0.2f)));
                }
                indexFile.replaceWithText (indexBefore);
                library.pedalFolder().getChildFile (hugeId + ".nam").deleteFile();
            }

            // The index says how its costs were measured: "3" (docs/nam-plan.md 5d 15b), on which model of Mac, and
            // what this Mac's reference is. One that says anything else, or nothing, has figures made another way,
            // and one from another model of Mac has another Mac's: they are not used (the files count as unmeasured
            // until the loader has measured them again, which a run with no message loop never does).
            {
                const auto ampsIndex = library.folder().getChildFile ("index.xml"), pedalsIndex = library.pedalFolder().getChildFile ("index.xml");
                const auto ampsText = ampsIndex.loadFileAsString(), pedalsText = pedalsIndex.loadFileAsString();
                const auto mac = Library::macModel();
                const auto ampsMark = "<Amps measured=\"3\" mac=\"" + mac + "\" reference=\"", pedalsMark = "<Pedals measured=\"3\" mac=\"" + mac + "\">";
                m->setProperty ("mac", mac);
                m->setProperty ("indexesMarked", ampsText.contains (ampsMark) && pedalsText.contains (pedalsMark));
                m->setProperty ("reference", library.reference());
                m->setProperty ("ampsRoot", ampsText.fromFirstOccurrenceOf ("<Amps", true, false).upToFirstOccurrenceOf (">", true, false));
                const auto figuresOf = [] (const Library& from, const String& ampId, const String& pedalId)
                {
                    Array<var> f;

                    if (const auto s = from.find (ampId))          { f.add (s->cost); f.add (s->timed); f.add (s->beside); }
                    if (const auto p = from.findPedal (pedalId))   { f.add (p->cost); f.add (p->timed); f.add (p->beside); }

                    return f;
                };
                {
                    Library same (library.folder());
                    m->setProperty ("markedAmpCost", same.find (a2) ? same.find (a2)->cost : -1.0);
                    m->setProperty ("markedPedalCost", same.findPedal (pa) ? same.findPedal (pa)->cost : -1.0);
                    m->setProperty ("markedReference", same.reference());
                    m->setProperty ("markedFigures", figuresOf (same, a2, pa));   // (what counts, as timed, beside: the sound's, the pedal's)

                    // What counts is the file's figure times this Mac's reference over the reference's beside it,
                    // for every sound and pedal there is (never more than its own figure).
                    auto worst = 0.0;
                    auto counted = 0;

                    const auto weigh = [&] (double cost, double timed, double beside)
                    {
                        if (timed > 0.0 && beside > 0.0)
                        {
                            const auto share = jmin (1.0, same.reference() / beside);
                            worst = jmax (worst, std::abs (cost - jmax (0.01, timed * share)));
                            ++counted;
                        }
                    };

                    for (const auto& s : same.sounds (false))   weigh (s.cost, s.timed, s.beside);
                    for (const auto& p : same.pedals())         weigh (p.cost, p.timed, p.beside);

                    m->setProperty ("countedBySum", worst);
                    m->setProperty ("countedFiles", counted);

                    // A lower reference lowers every count at once, with nothing measured, and writes nothing but
                    // the one number. A higher one changes nothing and writes nothing.
                    same.referenceSeen (same.reference() * 2.0);
                    m->setProperty ("higherKept", same.reference());
                    m->setProperty ("higherWroteNothing", ampsIndex.loadFileAsString() == ampsText && pedalsIndex.loadFileAsString() == pedalsText);
                    same.referenceSeen (same.reference() * 0.5);
                    m->setProperty ("lowerKept", same.reference());
                    m->setProperty ("lowerFigures", figuresOf (same, a2, pa));
                    const auto after = ampsIndex.loadFileAsString();
                    const auto rootOf = [] (const String& text) { return text.fromFirstOccurrenceOf ("<Amps", true, false).upToFirstOccurrenceOf (">", true, false); };
                    m->setProperty ("lowerRoot", rootOf (after));
                    m->setProperty ("lowerWroteOnlyTheNumber", after != ampsText && after.replace (rootOf (after), rootOf (ampsText)) == ampsText
                                                                  && rootOf (after).upToFirstOccurrenceOf ("reference=", true, false) == rootOf (ampsText).upToFirstOccurrenceOf ("reference=", true, false)
                                                                  && pedalsIndex.loadFileAsString() == pedalsText);
                    {
                        Library reread (library.folder());
                        m->setProperty ("lowerReadBack", reread.reference());
                        m->setProperty ("lowerReadBackFigures", figuresOf (reread, a2, pa));
                    }
                    ampsIndex.replaceWithText (ampsText);
                }
                // (the mark of the way before: "2")
                ampsIndex.replaceWithText (ampsText.replace ("<Amps measured=\"3\"", "<Amps measured=\"2\""));
                pedalsIndex.replaceWithText (pedalsText.replace ("<Pedals measured=\"3\"", "<Pedals measured=\"2\""));
                {
                    Library old (library.folder());
                    m->setProperty ("unmarkedAmpCost", old.find (a2) ? old.find (a2)->cost : -1.0);
                    m->setProperty ("unmarkedPedalCost", old.findPedal (pa) ? old.findPedal (pa)->cost : -1.0);
                    m->setProperty ("unmarkedReference", old.reference());
                    m->setProperty ("unmarkedListed", old.find (a2).has_value() && old.findPedal (pa).has_value() && old.findPedal (pa)->look.name == "Green Drive");
                }
                // (no mark at all)
                ampsIndex.replaceWithText (ampsText.replace ("<Amps measured=\"3\"", "<Amps"));
                pedalsIndex.replaceWithText (pedalsText.replace ("<Pedals measured=\"3\"", "<Pedals"));
                {
                    Library old (library.folder());
                    m->setProperty ("noMarkAmpCost", old.find (a2) ? old.find (a2)->cost : -1.0);
                    m->setProperty ("noMarkPedalCost", old.findPedal (pa) ? old.findPedal (pa)->cost : -1.0);
                }
                // (another model of Mac)
                ampsIndex.replaceWithText (ampsText.replace ("mac=\"" + mac + "\"", "mac=\"Elsewhere1,1\""));
                pedalsIndex.replaceWithText (pedalsText.replace ("mac=\"" + mac + "\"", "mac=\"Elsewhere1,1\""));
                {
                    Library other (library.folder());
                    m->setProperty ("otherMacAmpCost", other.find (a2) ? other.find (a2)->cost : -1.0);
                    m->setProperty ("otherMacPedalCost", other.findPedal (pa) ? other.findPedal (pa)->cost : -1.0);
                    m->setProperty ("otherMacReference", other.reference());
                    m->setProperty ("otherMacListed", other.find (a2).has_value() && other.findPedal (pa).has_value() && other.findPedal (pa)->look.name == "Green Drive");
                }
                ampsIndex.replaceWithText (ampsText);
                pedalsIndex.replaceWithText (pedalsText);
            }

            // What a file costs, measured five times over (deleted and added again each time; this thread is already
            // on a fast core and hot, so this says less than Tests/amp_band.py's, which measures from the loader).
            {
                Array<var> costs, timed, beside, referenceTimed;

                for (int i = 0; i < 5; ++i)
                {
                    const auto oncemore = library.addPedalNow (fileOf ("measured"), look ("Measured again", ""));
                    costs.add (oncemore.pedal.cost);   // (what counts)
                    timed.add (oncemore.pedal.timed);
                    beside.add (oncemore.pedal.beside);
                    referenceTimed.add (oncemore.referenceTimed);   // (the reference's own lowest window: what may lower this Mac's)
                    library.removePedal (oncemore.pedal.id);
                    Thread::sleep (120);
                }

                m->setProperty ("costsOfOneFile", costs);
                m->setProperty ("timedOfOneFile", timed);
                m->setProperty ("besideOfOneFile", beside);
                m->setProperty ("referenceTimedOfOneFile", referenceTimed);
                m->setProperty ("referenceAfterFive", library.reference());
            }

            // A saved pedal whose copy in Live Room's folder is damaged, or gone, and the same file added again: the
            // copy is written again and every board that has the pedal reads it again, in one dip. With no amp
            // sound, so that the board is all there is to hear: Unity at Level 10 is +12 dB while it plays.
            {
                Rig rig (library), without (library);
                rig.settle (1);
                without.settle (1);
                set (byId (rig.p, "gateOn"), 0.0f);
                set (byId (rig.p, "boostOn"), 0.0f);
                const auto copy = library.pedalFile (unity);
                const auto putOn = [&]
                {
                    rig.p.setBoard ({ boost });
                    settleBoard (rig, 0.2f);
                    rig.p.setBoard ({ boost, unity });
                    set (entryOf (rig, unity).level, 10.0f);
                    settleBoard (rig, 0.2f);
                    rig.play (0.3, 0.2f);
                };
                const auto readdedIs = [&] (const String& name)
                {
                    const auto boards = rig.p.boardsTaken(), dips = rig.p.dipsDone(), others = without.p.boardsTaken();
                    const auto readded = library.addPedalNow (fileOf ("unity"), look ("Another name", "drive"));
                    settleBoard (rig, 0.2f);
                    rig.play (0.3, 0.2f);
                    without.play (0.1, 0.2f);
                    auto a = new DynamicObject();
                    a->setProperty ("ok", readded.ok);
                    a->setProperty ("known", readded.known);
                    a->setProperty ("knownAs", readded.knownAs);
                    a->setProperty ("replaced", readded.replaced);
                    a->setProperty ("copyIsTheFile", copy.existsAsFile() && copy.hasIdenticalContentTo (fileOf ("unity")));
                    a->setProperty ("state", stateOf (entryOf (rig, unity)));
                    a->setProperty ("boards", rig.p.boardsTaken() - boards);
                    a->setProperty ("dips", rig.p.dipsDone() - dips);
                    a->setProperty ("boardsOfAnAmpWithoutIt", without.p.boardsTaken() - others);
                    a->setProperty ("levelDb", dB (peakNow (rig), 1.0));
                    a->setProperty ("levelKnob", (double) valueOf (entryOf (rig, unity).level));
                    a->setProperty ("lookKept", library.findPedal (unity).has_value() && library.findPedal (unity)->look.name == readded.knownAs && readded.knownAs != "Another name");
                    m->setProperty (name, var (a));
                };

                putOn();
                m->setProperty ("readdWholeLevelDb", dB (peakNow (rig), 1.0));

                {
                    // (as long as the file, so that only its fingerprint can tell)
                    MemoryBlock junk ((size_t) copy.getSize());
                    junk.fillWith ('x');
                    copy.replaceWithData (junk.getData(), junk.getSize());
                }
                putOn();
                m->setProperty ("readdDamagedState", stateOf (entryOf (rig, unity)));
                m->setProperty ("readdDamagedLevelDb", dB (peakNow (rig), 1.0));
                readdedIs ("readdDamaged");

                copy.deleteFile();
                putOn();
                m->setProperty ("readdGoneState", stateOf (entryOf (rig, unity)));
                readdedIs ("readdGone");

                const auto written = copy.getLastModificationTime();
                Thread::sleep (1100);
                readdedIs ("readdWhole");
                m->setProperty ("readdWholeNotWritten", copy.getLastModificationTime() == written);
                m->setProperty ("readdBadBlocks", rig.p.badBlocks());
            }

            // The same for an amp sound and for a cab the band has already (5d 15, asked for after it): its copy
            // damaged, or gone, and the same file added again. The copy is written again and every amp that plays
            // that sound reads it again, in one dip; an amp that plays another loads nothing.
            {
                Rig rig (library), other (library);
                rig.p.setAmpSound (a2b);
                rig.p.setCab (cab2);
                other.p.setAmpSound (a1);
                other.p.setCab (cab);
                rig.settle (2);
                other.settle (2);

                // (a cab taken by the audio thread is not heard at once: JUCE's convolution brings a new response in
                //  on a thread of its own and then crosses over to it. So the level is read once it stands still:
                //  two stretches of 0.2 s running within a thousandth of a dB, for three seconds at most.)
                const auto steady = [&] (std::vector<float>& out)
                {
                    auto before = -1.0;

                    for (int i = 0; i < 15; ++i)
                    {
                        out.clear();
                        rig.play (0.2, 0.2f, &out);
                        const auto now = rmsOf (out, 0, out.size());

                        if (std::abs (dB (now, before)) < 0.001)
                            return true;

                        before = now;
                        Thread::sleep (5);
                    }

                    return false;
                };

                std::vector<float> wholeOut;
                m->setProperty ("soundWholeSteady", steady (wholeOut));
                m->setProperty ("soundWholePeak", (double) peakOf (wholeOut, 0, wholeOut.size()));
                m->setProperty ("soundWholeStatus", rig.p.status());

                const auto damage = [] (const File& copy)
                {
                    // (as long as the file, so that only its fingerprint can tell)
                    MemoryBlock junk ((size_t) copy.getSize());
                    junk.fillWith ('x');
                    copy.replaceWithData (junk.getData(), junk.getSize());
                };
                const auto askAgain = [&] (bool forCab)
                {
                    // (as the amp finds out: its sound asked for again, as at a launch or when a scene brings it back)
                    const auto swaps = rig.p.swapsDone();

                    if (forCab) rig.p.setCab (cab2); else rig.p.setAmpSound (a2b);

                    rig.settle (swaps + 1);
                };
                const auto readdedIs = [&] (const String& name, const String& fileName, const File& copy, const String& given)
                {
                    const auto source = made.getChildFile (fileName);
                    const auto sounds = library.sounds (false).size() + library.sounds (true).size();
                    const auto saidBefore = rig.p.status();
                    std::vector<float> out;
                    steady (out);
                    const auto peakBefore = (double) peakOf (out, 0, out.size());
                    const auto levelBefore = dB (rmsOf (out, 0, out.size()), rmsOf (wholeOut, 0, wholeOut.size()));
                    const auto swaps = rig.p.swapsDone(), dips = rig.p.dipsDone(), others = other.p.swapsDone();
                    const auto readded = library.addNow (source, "Another name");
                    const auto arrived = ! readded.replaced || rig.settle (swaps + 1);
                    const auto stood = steady (out);
                    other.play (0.1, 0.2f);
                    auto a = new DynamicObject();
                    a->setProperty ("ok", readded.ok);
                    a->setProperty ("replaced", readded.replaced);
                    a->setProperty ("nameKept", readded.sound.name == given && readded.sound.name != "Another name");
                    a->setProperty ("listedOnce", library.sounds (false).size() + library.sounds (true).size() == sounds);
                    a->setProperty ("copyIsTheFile", copy.existsAsFile() && copy.hasIdenticalContentTo (source));
                    a->setProperty ("statusBefore", saidBefore);
                    a->setProperty ("peakBefore", peakBefore);
                    a->setProperty ("levelBeforeDb", levelBefore);
                    a->setProperty ("arrived", arrived && stood);
                    a->setProperty ("status", rig.p.status());
                    a->setProperty ("swaps", rig.p.swapsDone() - swaps);
                    a->setProperty ("dips", rig.p.dipsDone() - dips);
                    a->setProperty ("swapsOfAnAmpWithAnother", other.p.swapsDone() - others);
                    a->setProperty ("peak", (double) peakOf (out, 0, out.size()));
                    a->setProperty ("levelDb", dB (rmsOf (out, 0, out.size()), rmsOf (wholeOut, 0, wholeOut.size())));
                    m->setProperty (name, var (a));
                };

                const auto ampCopy = library.fileOf (*library.find (a2b)), cabCopy = library.fileOf (*library.find (cab2));
                const auto ampName = library.find (a2b)->name, cabName = library.find (cab2)->name;

                damage (ampCopy);
                askAgain (false);
                readdedIs ("soundDamaged", "a2b.nam", ampCopy, ampName);

                ampCopy.deleteFile();
                askAgain (false);
                readdedIs ("soundGone", "a2b.nam", ampCopy, ampName);

                {
                    const auto written = ampCopy.getLastModificationTime();
                    Thread::sleep (1100);
                    readdedIs ("soundWhole", "a2b.nam", ampCopy, ampName);
                    m->setProperty ("soundWholeNotWritten", ampCopy.getLastModificationTime() == written);
                }

                damage (cabCopy);
                askAgain (true);
                readdedIs ("cabDamaged", "cab2.wav", cabCopy, cabName);

                cabCopy.deleteFile();
                askAgain (true);
                readdedIs ("cabGone", "cab2.wav", cabCopy, cabName);

                {
                    const auto written = cabCopy.getLastModificationTime();
                    Thread::sleep (1100);
                    readdedIs ("cabWhole", "cab2.wav", cabCopy, cabName);
                    m->setProperty ("cabWholeNotWritten", cabCopy.getLastModificationTime() == written);
                }

                m->setProperty ("soundBadBlocks", rig.p.badBlocks());
            }

            o->setProperty ("review", var (m));
        }

        library.setRoomLimitForTest (Library::bandRoom);
        o->setProperty ("modelsAliveAtTheEnd", aliveSoon (0));
        root->setProperty ("pedals", var (o));
    }

    // 14. The Doubler (docs/nam-plan.md 5e, step D3): the amp's output is two-sided; a second take of the finished
    //     sound on the right, the played take's own samples 5 to 30 ms later. The left side is the amp as it was.
    {
        auto o = new DynamicObject();
        const auto text = XmlElement::TextFormat().singleLine();
        auto arrived = true;

        const auto set = [] (RangedAudioParameter* q, float value) { if (q != nullptr) q->setValueNotifyingHost (q->convertTo0to1 (value)); };
        const auto byId = [] (Processor& p, const String& id) -> RangedAudioParameter*
        {
            for (auto* q : p.getParameters())
                if (auto* r = dynamic_cast<RangedAudioParameter*> (q); r != nullptr && r->getParameterID() == id)
                    return r;

            return nullptr;
        };
        const auto valueOf = [&byId] (Processor& p, const String& id) { auto* q = byId (p, id); return q != nullptr ? (double) q->convertFrom0to1 (q->getValue()) : -1.0; };
        const auto doubler = [&] (Rig& rig, bool on, float spread)
        {
            set (byId (rig.p, "doubler"), on ? 1.0f : 0.0f);
            set (byId (rig.p, "doublerSpread"), spread);
        };
        const auto settled = [] (Rig& rig)   // (whatever was asked for has arrived)
        {
            const auto start = Time::getMillisecondCounter();

            while (rig.p.isLoading())
            {
                rig.run (rig.block, 0.0f);
                Thread::sleep (1);

                if (Time::getMillisecondCounter() - start > 8000)
                    return false;
            }

            rig.play (0.3, 0.0f);
            return true;
        };

        // Two sides. The second channel is handed over holding 9, as the graph's buffer holds anything.
        struct Two { std::vector<float> l, r; };
        auto seconds = 0.0;   // (what the blocks handed over through `run2` took, added up)
        const auto run2 = [&seconds] (Rig& rig, const float* in, int samples, Two* kept, int channels = 2)
        {
            AudioBuffer<float> buffer (channels, samples);
            buffer.copyFrom (0, 0, in, samples);

            if (channels > 1)
                FloatVectorOperations::fill (buffer.getWritePointer (1), 9.0f, samples);

            countingThread = pthread_self();
            const auto t0 = Time::getHighResolutionTicks();
            rig.p.processBlock (buffer, rig.midi);
            seconds += Time::highResolutionTicksToSeconds (Time::getHighResolutionTicks() - t0);
            countingThread = nullptr;

            if (kept != nullptr)
            {
                kept->l.insert (kept->l.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + samples);
                const auto* r = buffer.getReadPointer (channels > 1 ? 1 : 0);
                kept->r.insert (kept->r.end(), r, r + samples);
            }
        };
        // (cut: blocks of that many samples; 0 for every length from 1 to 64, by turns)
        const auto feed = [&run2] (Rig& rig, const std::vector<float>& x, int cut, Two* kept, const std::function<void (size_t)>& before = nullptr)
        {
            int k = 0;

            for (size_t at = 0; at < x.size(); ++k)
            {
                const auto n = (int) jmin (x.size() - at, (size_t) (cut > 0 ? cut : 1 + (k * 37 + 11) % 64));

                if (before != nullptr)
                    before (at);

                run2 (rig, x.data() + at, n, kept);
                at += (size_t) n;
            }
        };
        const auto sameBits = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            return a.size() == b.size() && (a.empty() || std::memcmp (a.data(), b.data(), a.size() * sizeof (float)) == 0);
        };
        const auto toneOf = [] (double secs, float level, int64 from = 0)
        {
            std::vector<float> x ((size_t) (secs * rate));

            for (size_t i = 0; i < x.size(); ++i)
                x[i] = level * (float) std::sin (MathConstants<double>::twoPi * (double) ((from + (int64) i) % tonePeriod) / tonePeriod);

            return x;
        };

        // The made-up playing of Tests/amp_doubler.cpp (Karplus-Strong strings: no guitar, no recording): the muted
        // riff, eight hits a second on power chords, and a chord struck once and left to ring.
        const auto stringOf = [] (double f, int n, uint32 seed, double keepShare)
        {
            auto s = seed * 2654435761u + 12345u;
            const auto unit = [&s] { s = s * 1664525u + 1013904223u; return (double) ((float) (s >> 8) / 8388608.0f - 1.0f); };
            const auto n0 = (int) (rate / f);
            std::vector<double> buf ((size_t) n0 + 1), out ((size_t) n);

            for (auto& v : buf)
                v = unit();

            for (int k = 0, i = 0; k < n; ++k)
            {
                const auto a = buf[(size_t) i], b = buf[(size_t) ((i + 1) % (n0 + 1))];
                out[(size_t) k] = a;
                buf[(size_t) i] = keepShare * 0.5 * (a + b);
                i = (i + 1) % (n0 + 1);
            }

            return out;
        };
        const auto addTo = [] (std::vector<double>& x, size_t at, const std::vector<double>& s, double gain, size_t fadeOut = 0)
        {
            if (x.size() < at + s.size())
                x.resize (at + s.size(), 0.0);

            for (size_t i = 0; i < s.size(); ++i)
                x[at + i] += gain * (fadeOut > 0 && s.size() - i <= fadeOut ? (double) (s.size() - i) / (double) fadeOut : 1.0) * s[i];
        };
        const size_t lead = 9600;   // (silence before the playing: the switch's ramp is over before the first hit)
        std::vector<long> riffHits;
        const auto riff = [&] (float level)
        {
            const double e5[] = { 82.41, 123.47, 164.81 }, a5[] = { 110.0, 164.81, 220.0 }, d5[] = { 146.83, 220.0, 293.66 };
            const double* seq[] = { e5, e5, e5, e5, a5, a5, d5, d5 };
            std::vector<double> x;
            uint32 seed = 300;
            size_t at = 0;
            riffHits.clear();

            for (int rep = 0; rep < 3; ++rep)
                for (const auto* c : seq)
                    for (int h = 0; h < 2; ++h, at += 6000)
                    {
                        riffHits.push_back ((long) (lead + at));

                        for (int k = 0; k < 3; ++k)
                            addTo (x, at, stringOf (c[k], 6000, seed++, 0.97), 1.0 / 3.0, 48);
                    }

            riffHits.push_back ((long) (lead + at));
            addTo (x, at, stringOf (82.41, 96000, seed++, 0.996), 0.3);
            addTo (x, at, stringOf (123.47, 96000, seed++, 0.996), 0.3);
            std::vector<float> out (lead + x.size() + 4800, 0.0f);

            for (size_t i = 0; i < x.size(); ++i)
                out[lead + i] = level * (float) x[i];

            return out;
        };
        const auto heldChord = [&] (float level)
        {
            const double open[] = { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 };
            std::vector<double> x;

            // (each string dies away over its last 10 ms. Ended dead in one sample, as this was first written, the
            //  first string's end is a step the others ring on past, and the detector takes a step for a struck
            //  note: a second attack 8 s in that no hand makes. Tests/amp_doubler.py tells that case by itself.)
            for (int k = 0; k < 6; ++k)
                addTo (x, (size_t) (k * 0.012 * rate), stringOf (open[k], (int) (8.0 * rate), (uint32) (900 + k), 0.9975), 0.2, 480);

            std::vector<float> out (lead + x.size(), 0.0f);

            for (size_t i = 0; i < x.size(); ++i)
                out[lead + i] = level * (float) x[i];

            return out;
        };

        // An amp set as a player might have it (section 12's, knob for knob), and section 12's signal and fixed run,
        // here on two sides: amp_engine.py holds the left side's prints from before the amp had a Doubler.
        const auto setUp = [&] (Rig& rig)
        {
            arrived = rig.settle (1) && arrived;
            rig.p.setAmpSound (a2);
            arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
            rig.p.setCab (cab);
            arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;

            const std::pair<const char*, float> knobs[] = { { "Boost", 1.0f }, { "Drive", 0.62f }, { "Tight", 0.41f }, { "Gain", 0.63f }, { "Bass", 0.41f }, { "Middle", 0.58f },
                                                            { "Treble", 0.37f }, { "Presence", 0.66f }, { "Volume", 0.45f }, { "Gate", 0.3f }, { "Output level", 0.52f } };
            for (const auto& k : knobs)
                named (rig.p, k.first)->setValueNotifyingHost (k.second);
        };
        const auto fixedSignal = [] (int64 from, int64 to)
        {
            std::vector<float> x ((size_t) (to - from));

            for (auto at = from; at < to; ++at)
            {
                auto h = (uint32) at * 2654435761u;
                h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
                const auto noise = (float) (h >> 8) / 8388608.0f - 1.0f;
                const auto resting = (at / 12000) % 4 == 3 && (at % 12000) > 2400;
                x[(size_t) (at - from)] = resting ? 0.00002f * noise
                                                  : 0.15f * (float) std::sin (MathConstants<double>::twoPi * (double) (at % tonePeriod) / tonePeriod) + 0.04f * noise;
            }

            return x;
        };
        const auto fixedRun = [&] (Rig& rig, const std::function<void (size_t)>& during = nullptr)
        {
            rig.p.prepareToPlay (rate, rig.block);
            rig.play (8.0, 0.0f);
            const auto x = fixedSignal (0, 144000 + 512);
            const int odd[] = { 1, 7, 63, 65, 100, 33, 512, 3, 64, 257 };
            Two out;
            int k = 0;

            for (size_t at = 0; at < 144000;)   // (as section 12 cuts it: the last block is whole, so the run ends past 144000)
            {
                const auto n = at < 96000 ? 64 : odd[k++ % 10];

                if (during != nullptr)
                    during (at);

                run2 (rig, x.data() + at, n, &out);
                at += (size_t) n;
            }

            return out;
        };

        // 14a. The bus: one channel in, two out, the one layout; a block handed over with one channel still plays.
        {
            Rig rig (library);
            auto b = new DynamicObject();
            const auto layoutOf = [] (const AudioChannelSet& in, const AudioChannelSet& out)
            {
                AudioProcessor::BusesLayout l;
                l.inputBuses.add (in);
                l.outputBuses.add (out);
                return l;
            };
            b->setProperty ("ins", rig.p.getTotalNumInputChannels());
            b->setProperty ("outs", rig.p.getTotalNumOutputChannels());
            b->setProperty ("describedIns", description().numInputChannels);
            b->setProperty ("describedOuts", description().numOutputChannels);
            b->setProperty ("monoToStereo", rig.p.checkBusesLayoutSupported (layoutOf (AudioChannelSet::mono(), AudioChannelSet::stereo())));
            b->setProperty ("monoToMono", rig.p.checkBusesLayoutSupported (layoutOf (AudioChannelSet::mono(), AudioChannelSet::mono())));
            b->setProperty ("stereoToStereo", rig.p.checkBusesLayoutSupported (layoutOf (AudioChannelSet::stereo(), AudioChannelSet::stereo())));
            b->setProperty ("latency", rig.p.getLatencySamples());

            Rig one (library), two (library);
            setUp (one);
            setUp (two);
            const auto x = toneOf (1.0, 0.2f);
            one.play (8.0, 0.0f);
            two.play (8.0, 0.0f);
            Two a, c;

            for (size_t at = 0; at < x.size(); at += 64)
            {
                run2 (one, x.data() + at, 64, &a, 1);
                run2 (two, x.data() + at, 64, &c, 2);
            }

            b->setProperty ("oneChannelPlays", peakOf (a.l, 0, a.l.size()) > 0.001 && sameBits (a.l, c.l));
            b->setProperty ("secondChannelWritten", sameBits (c.l, c.r));   // (it was handed over holding 9)
            o->setProperty ("bus", var (b));
        }

        // 14b. The parameters.
        {
            Rig rig (library);
            auto q = new DynamicObject();
            StringArray ids;

            for (auto* p : rig.p.getParameters())
                if (auto* r = dynamic_cast<RangedAudioParameter*> (p))
                    ids.add (r->getParameterID());

            auto* sw = byId (rig.p, "doubler");
            auto* knobIs = byId (rig.p, "doublerSpread");
            const auto groupOf = [&rig] (AudioProcessorParameter* p)
            {
                const auto groups = rig.p.getParameterTree().getGroupsForParameter (p);
                return groups.isEmpty() ? String() : groups.getLast()->getName();
            };
            q->setProperty ("ids", ids.joinIntoString (","));
            q->setProperty ("count", ids.size());
            q->setProperty ("there", sw != nullptr && knobIs != nullptr);

            if (sw != nullptr && knobIs != nullptr)
            {
                q->setProperty ("groups", groupOf (sw) + "," + groupOf (knobIs) + "," + groupOf (byId (rig.p, "transpose")));
                q->setProperty ("names", sw->getName (40) + "," + knobIs->getName (40));
                q->setProperty ("switchIsASwitch", sw->isBoolean() && dynamic_cast<AudioParameterBool*> (sw) != nullptr);
                q->setProperty ("switchAtStart", (double) sw->getValue());
                q->setProperty ("switchDefault", (double) sw->getDefaultValue());
                q->setProperty ("knobLeast", (double) knobIs->convertFrom0to1 (0.0f));
                q->setProperty ("knobMost", (double) knobIs->convertFrom0to1 (1.0f));
                q->setProperty ("knobAtStart", valueOf (rig.p, "doublerSpread"));
                q->setProperty ("knobDefault", (double) knobIs->convertFrom0to1 (knobIs->getDefaultValue()));
                q->setProperty ("knobLabel", knobIs->getLabel());
                q->setProperty ("textAtStart", knobIs->getText (knobIs->getValue(), 32));
                set (knobIs, 11.5f);
                q->setProperty ("textAtElevenAndAHalf", knobIs->getText (knobIs->getValue(), 32));
                set (knobIs, 6.254f);
                q->setProperty ("hundredths", valueOf (rig.p, "doublerSpread"));
                q->setProperty ("textInHundredths", knobIs->getText (knobIs->getValue(), 32));
                set (knobIs, 3.0f);
                q->setProperty ("askedForThree", valueOf (rig.p, "doublerSpread"));
                set (knobIs, 60.0f);
                q->setProperty ("askedForSixty", valueOf (rig.p, "doublerSpread"));
                q->setProperty ("fromText", (double) knobIs->convertFrom0to1 (knobIs->getValueForText ("12 ms")));
                q->setProperty ("fromTextBare", (double) knobIs->convertFrom0to1 (knobIs->getValueForText ("7.5")));
                q->setProperty ("doubledReadsTheSwitch", ! rig.p.doubled());
                set (sw, 1.0f);
                q->setProperty ("doubledWhenOn", rig.p.doubled());
            }

            o->setProperty ("parameters", var (q));
        }

        // 14c. The engine is told when the switch changes, and only then (message thread).
        {
            Rig rig (library), other (library);
            auto t = new DynamicObject();
            auto told = 0;
            library.doubledChanged = [&told] { ++told; };
            doubler (rig, true, 6.0f);
            t->setProperty ("on", told);
            doubler (rig, true, 9.0f);   // (the same switch again, and the knob: nothing to tell)
            t->setProperty ("onAgain", told);
            MemoryBlock kept;
            rig.p.getStateInformation (kept);
            rig.p.setStateInformation (kept.getData(), (int) kept.getSize());   // (settings handed back unchanged)
            t->setProperty ("sameSettings", told);
            other.p.setStateInformation (kept.getData(), (int) kept.getSize());   // (a scene switches another amp's on)
            t->setProperty ("byAScene", told);
            t->setProperty ("otherIsDoubled", other.p.doubled());
            doubler (rig, false, 9.0f);
            t->setProperty ("off", told);
            t->setProperty ("offReads", ! rig.p.doubled());
            library.doubledChanged = nullptr;
            o->setProperty ("told", var (t));
        }

        // 14d. The settings: neither is written at its start; older settings (none in them) switch it off, put Spread
        //      at 6, and stay the same bytes.
        {
            const String before ("<?xml version=\"1.0\" encoding=\"UTF-8\"?> <LiveRoomAmp version=\"1\" amp=\"\" ampName=\"\" cab=\"\" cabName=\"\" preset=\"\" "
                                 "gate=\"-55.00\" gateOn=\"1\" output=\"-3.00\" boostOn=\"1\" drive=\"6.50\" tight=\"3.00\" gain=\"7.30\" bass=\"5.00\" "
                                 "middle=\"4.20\" treble=\"5.00\" presence=\"5.00\" volume=\"5.00\" cabOn=\"1\"/>");
            const auto old = parseXML (before);
            Rig fresh (library), rig (library), back (library);
            auto s = new DynamicObject();
            const auto has = [] (Rig& r, const char* id) { return r.p.createState()->hasAttribute (id); };
            s->setProperty ("notWrittenAtTheStart", ! has (fresh, "doubler") && ! has (fresh, "doublerSpread"));
            doubler (rig, true, 12.0f);
            const auto on12 = rig.p.createState()->toString (text);
            s->setProperty ("writtenText", on12);
            s->setProperty ("written", on12.contains (" output=\"0.00\" doubler=\"1\" doublerSpread=\"12.00\" boostOn="));

            MemoryBlock a, b;
            rig.p.getStateInformation (a);
            back.p.setStateInformation (a.getData(), (int) a.getSize());
            back.p.getStateInformation (b);
            s->setProperty ("thereAndBack", a == b && back.p.doubled() && approximatelyEqual (valueOf (back.p, "doublerSpread"), 12.0));

            doubler (rig, true, 6.0f);
            s->setProperty ("onAtSix", has (rig, "doubler") && ! has (rig, "doublerSpread"));
            doubler (rig, false, 15.0f);
            s->setProperty ("offAtFifteen", ! has (rig, "doubler") && rig.p.createState()->getStringAttribute ("doublerSpread") == "15.00");

            doubler (rig, true, 15.0f);
            s->setProperty ("oldRead", old != nullptr && rig.p.setState (*old));
            s->setProperty ("oldSwitchesOff", ! rig.p.doubled());
            s->setProperty ("oldSpread", valueOf (rig.p, "doublerSpread"));

            if (old != nullptr)
            {
                MemoryBlock then, now;
                AudioProcessor::copyXmlToBinary (*old, then);
                rig.p.getStateInformation (now);
                s->setProperty ("oldSameBytes", then == now && rig.p.createState()->toString (text) == old->toString (text));
            }

            // with Transpose: the order in the settings is the order of the parameters
            doubler (rig, true, 20.0f);
            set (byId (rig.p, "transpose"), -2.0f);
            s->setProperty ("withTranspose", rig.p.createState()->toString (text).contains (" transpose=\"-2.00\" doubler=\"1\" doublerSpread=\"20.00\" boostOn="));

            // Presets: the Doubler and its Spread are the player's, as Input, Output level and Transpose are.
            const auto statusOn = [] (Rig& r, const String& name, bool& edited)
            {
                const auto list = presetFiles();
                int index = -1;
                presetStatus (r.p, list, index, edited);
                return index >= 0 && list.getReference (index).name == name;
            };
            const auto fileOf = [] (const String& name)
            {
                for (const auto& f : presetFiles())
                    if (f.name == name)
                        return f.file;

                return File();
            };
            auto edited = true;
            auto pr = new DynamicObject();
            Rig player (library);
            doubler (player, true, 12.0f);
            set (byId (player.p, "gain"), 2.0f);
            pr->setProperty ("saved", savePreset (player.p, "Kept twice"));
            const auto written = fileOf ("Kept twice").loadFileAsString();
            pr->setProperty ("fileHoldsNeither", written.contains (" gain=\"2.00\"") && ! written.contains ("doubler=") && ! written.contains ("doublerSpread"));
            pr->setProperty ("onItUnedited", statusOn (player, "Kept twice", edited) && ! edited);
            pr->setProperty ("settingsHoldThem", player.p.createState()->getStringAttribute ("doubler") == "1" && player.p.createState()->getStringAttribute ("doublerSpread") == "12.00");
            doubler (player, true, 17.0f);
            pr->setProperty ("turnedNotEdited", statusOn (player, "Kept twice", edited) && ! edited);
            doubler (player, false, 6.0f);
            pr->setProperty ("offNotEdited", statusOn (player, "Kept twice", edited) && ! edited);

            // a preset's file that holds them (made by hand), loaded by a player who has it off and at 6: read past
            if (old != nullptr)
            {
                XmlElement doubled (*old);
                doubled.setAttribute ("doubler", "1");
                doubled.setAttribute ("doublerSpread", "9.00");
                pr->setProperty ("handMadeWritten", presetFolder().createDirectory() && doubled.writeTo (presetFolder().getChildFile ("With a doubler.xml")));
            }

            pr->setProperty ("handMadeLoaded", loadPreset (player.p, fileOf ("With a doubler")));
            pr->setProperty ("handMadeLeavesOff", ! player.p.doubled() && approximatelyEqual (valueOf (player.p, "doublerSpread"), 6.0) && ! has (player, "doubler") && ! has (player, "doublerSpread"));
            pr->setProperty ("handMadeBroughtGain", valueOf (player.p, "gain"));
            pr->setProperty ("handMadeUnedited", statusOn (player, "With a doubler", edited) && ! edited);

            // loaded by a player who has it on at 12, with a knob moved: the knob comes back, the Doubler stays
            doubler (player, true, 12.0f);
            set (byId (player.p, "gain"), 9.0f);
            pr->setProperty ("loaded", loadPreset (player.p, fileOf ("Kept twice")));
            pr->setProperty ("loadedLeavesOn", player.p.doubled() && approximatelyEqual (valueOf (player.p, "doublerSpread"), 12.0));
            pr->setProperty ("loadedGain", valueOf (player.p, "gain"));
            pr->setProperty ("loadedUnedited", statusOn (player, "Kept twice", edited) && ! edited);

            // a scene (the player's own settings handed back) puts them back: one kept on at 12, one off at 6
            MemoryBlock sceneOn, sceneOff, afterScene;
            player.p.getStateInformation (sceneOn);
            doubler (player, false, 6.0f);
            player.p.getStateInformation (sceneOff);
            doubler (player, true, 19.0f);
            player.p.setStateInformation (sceneOn.getData(), (int) sceneOn.getSize());
            pr->setProperty ("sceneOn", player.p.doubled() && approximatelyEqual (valueOf (player.p, "doublerSpread"), 12.0));
            player.p.setStateInformation (sceneOff.getData(), (int) sceneOff.getSize());
            pr->setProperty ("sceneOff", ! player.p.doubled() && approximatelyEqual (valueOf (player.p, "doublerSpread"), 6.0));
            player.p.getStateInformation (afterScene);
            pr->setProperty ("sceneSameBytes", afterScene == sceneOff);

            // "Put my edited ... back": the knobs as they were kept, the Doubler as the player has it now
            MemoryBlock kept;
            set (byId (player.p, "gain"), 3.5f);
            doubler (player, true, 8.0f);
            player.p.getStateInformation (kept);
            pr->setProperty ("againLoaded", loadPreset (player.p, fileOf ("Kept twice")));
            doubler (player, false, 14.0f);
            pr->setProperty ("putBack", putBack (player.p, kept));
            pr->setProperty ("putBackGain", valueOf (player.p, "gain"));
            pr->setProperty ("putBackLeaves", ! player.p.doubled() && approximatelyEqual (valueOf (player.p, "doublerSpread"), 14.0));
            s->setProperty ("presets", var (pr));
            o->setProperty ("settings", var (s));
        }

        // 14e. The left side is the amp as it was: the fixed run's prints, off and on; off, the right is the left.
        {
            auto f = new DynamicObject();
            auto badBlocks = 0;
            String plainPrint;
            {
            Rig off (library), on (library), thrown (library), swept (library);

            for (auto* r : { &off, &on, &thrown, &swept })
                setUp (*r);

            doubler (on, true, 6.0f);
            const auto plain = fixedRun (off);
            const auto doubled = fixedRun (on);
            f->setProperty ("printLeftOff", printOf (plain.l));
            f->setProperty ("rightIsLeftOff", sameBits (plain.l, plain.r));
            f->setProperty ("printLeftOn", printOf (doubled.l));
            f->setProperty ("rightDiffersOn", ! sameBits (doubled.l, doubled.r));
            f->setProperty ("rightRmsOnDb", 20.0 * std::log10 ((rmsOf (doubled.r, 48000, doubled.r.size()) + 1.0e-12) / (rmsOf (doubled.l, 48000, doubled.l.size()) + 1.0e-12)));
            f->setProperty ("finite", allFinite (doubled.l) && allFinite (doubled.r));

            // the switch and Spread thrown about all through the run: the left never knows
            auto throws = 0;
            const auto wild = fixedRun (thrown, [&] (size_t at)
            {
                const auto h = (uint32) (at / 64) * 2654435761u;

                if ((h >> 24) < 40)   // (about one block in six)
                {
                    doubler (thrown, ((h >> 8) & 3u) != 0, 5.0f + 15.0f * (float) ((h >> 12) & 0xffu) / 255.0f);
                    ++throws;
                }
            });
            f->setProperty ("throws", throws);
            f->setProperty ("printLeftThrown", printOf (wild.l));
            f->setProperty ("thrownFinite", allFinite (wild.r));

            // off, with Volume and Output level swept all through the run: the right is the left, bit for bit
            const auto sweep = fixedRun (swept, [&] (size_t at)
            {
                const auto phase = (double) at / 144000.0;
                named (swept.p, "Volume")->setValueNotifyingHost ((float) (0.5 + 0.45 * std::sin (40.0 * phase)));
                named (swept.p, "Output level")->setValueNotifyingHost ((float) (0.5 + 0.45 * std::cos (27.0 * phase)));
            });
            f->setProperty ("sweptRightIsLeft", sameBits (sweep.l, sweep.r) && ! sameBits (sweep.l, plain.l));
            plainPrint = printOf (plain.l);
            badBlocks += off.p.badBlocks() + on.p.badBlocks() + thrown.p.badBlocks() + swept.p.badBlocks();
            }

            // at Transpose -5
            {
            Rig downOff (library), downOn (library);

            for (auto* r : { &downOff, &downOn })
            {
                setUp (*r);
                set (byId (r->p, "transpose"), -5.0f);
            }

            doubler (downOn, true, 20.0f);
            const auto d0 = fixedRun (downOff), d1 = fixedRun (downOn);
            f->setProperty ("printDownOff", printOf (d0.l));
            f->setProperty ("printDownOn", printOf (d1.l));
            f->setProperty ("downRightIsLeftOff", sameBits (d0.l, d0.r));
            f->setProperty ("downRightDiffersOn", ! sameBits (d1.l, d1.r));
            badBlocks += downOff.p.badBlocks() + downOn.p.badBlocks();
            }

            // with pedals on the board (two of the band's saved pedals, both on, their knobs off their rest)
            StringArray boardIds { boostId };

            for (const auto& pedal : library.pedals())
                if (boardIds.size() < 3 && (pedal.look.name == "Green Drive" || pedal.look.name == "Unity"))
                    boardIds.add (pedal.id);

            Rig boardOff (library), boardOn (library);
            auto boardSet = boardIds.size() == 3;

            for (auto* r : { &boardOff, &boardOn })
            {
                setUp (*r);
                boardSet = r->p.setBoard (boardIds).ok && boardSet;
                arrived = settled (*r) && arrived;

                for (const auto& e : r->p.board())
                    if (! e.boost && e.place >= 0)
                    {
                        const auto id = "p" + String (e.place + 1);
                        set (byId (r->p, id + "On"), 1.0f);
                        set (byId (r->p, id + "Level"), 6.5f);
                        set (byId (r->p, id + "Drive"), 7.0f);
                    }
            }

            doubler (boardOn, true, 11.5f);
            const auto b0 = fixedRun (boardOff), b1 = fixedRun (boardOn);
            f->setProperty ("boardSet", boardSet);
            f->setProperty ("printBoardOff", printOf (b0.l));
            f->setProperty ("printBoardOn", printOf (b1.l));
            f->setProperty ("boardIsHeard", printOf (b0.l) != plainPrint);
            f->setProperty ("boardRightIsLeftOff", sameBits (b0.l, b0.r));
            f->setProperty ("boardRightDiffersOn", ! sameBits (b1.l, b1.r));
            f->setProperty ("badBlocks", badBlocks + boardOff.p.badBlocks() + boardOn.p.badBlocks());
            o->setProperty ("left", var (f));
        }

        // What follows reads the right side against the left. With the Doubler on and nothing changing, the right is
        // the left's own samples `D` samples earlier, bit for bit (one gain for both sides, standing still; a zero
        // may differ in its sign). The audio thread says where the second take stands once a piece; in blocks of 16
        // that is every third of a millisecond. A stretch is compared when the distance has stood for 13 blocks (a
        // fade is 144 samples).
        struct Read
        {
            Two out;
            std::vector<int> distance;      // for each block of 16: samples behind, 0 while off
            std::vector<long> takenAt;      // the first sample of each block in which the count of struck notes went up
            long checked = 0, wrong = 0, firstWrong = -1, lastWrong = -1;
            float wrongLeft = 0.0f, wrongRight = 0.0f;   // (at the first that is not the left's own sample)
            int wrongDistance = 0;
            int attacks = 0, turns = 0;
            double leastMs = 1.0e9, mostMs = 0.0;
        };
        const auto read = [&] (Rig& rig, const std::vector<float>& x, const std::function<void (size_t)>& before = nullptr)
        {
            Read r;
            const auto attacks0 = rig.p.doublerAttacks(), turns0 = rig.p.doublerTurns();
            auto last = attacks0;

            for (size_t at = 0; at + 16 <= x.size(); at += 16)
            {
                if (before != nullptr)
                    before (at);

                run2 (rig, x.data() + at, 16, &r.out);
                const auto ms = (double) rig.p.doublerDistanceMs();
                r.distance.push_back (roundToInt (ms * rate / 1000.0));

                if (ms > 0.0)
                {
                    r.leastMs = jmin (r.leastMs, ms);
                    r.mostMs = jmax (r.mostMs, ms);
                }

                if (const auto now = rig.p.doublerAttacks(); now != last)
                {
                    r.takenAt.push_back ((long) at);
                    last = now;
                }
            }

            r.attacks = rig.p.doublerAttacks() - attacks0;
            r.turns = rig.p.doublerTurns() - turns0;

            for (size_t b = 13; b < r.distance.size(); ++b)
            {
                const auto d = r.distance[b];
                auto stood = d > 0 && b * 16 >= (size_t) d + 4800;   // (and the switch's ramp long over)

                for (size_t k = b - 13; stood && k < b; ++k)
                    stood = r.distance[k] == d;

                if (! stood)
                    continue;

                for (size_t i = b * 16; i < b * 16 + 16; ++i)
                {
                    ++r.checked;

                    // (bit for bit, but for a zero: the doubler takes a negative zero in as zero, AmpDoubler.h `taken`,
                    //  so in silence the left can be -0 where the right is 0)
                    if (std::memcmp (&r.out.r[i], &r.out.l[i - (size_t) d], sizeof (float)) != 0
                        && ! (r.out.r[i] == 0.0f && r.out.l[i - (size_t) d] == 0.0f))
                    {
                        if (r.wrong++ == 0)
                        {
                            r.firstWrong = (long) i;
                            r.wrongLeft = r.out.l[i - (size_t) d];
                            r.wrongRight = r.out.r[i];
                            r.wrongDistance = d;
                        }

                        r.lastWrong = (long) i;
                    }
                }
            }

            return r;
        };
        // (each hit: found if a block in which the count went up begins no earlier than a block before it and no
        //  later than `withinMs` after it; what is left over is counted as extra)
        const auto found = [&] (const Read& r, const std::vector<long>& hits, double withinMs, DynamicObject* into)
        {
            auto count = 0, extra = 0;
            auto worst = -1.0e9;
            std::vector<bool> used (r.takenAt.size(), false);

            for (const auto hit : hits)
                for (size_t k = 0; k < r.takenAt.size(); ++k)
                    if (! used[k] && r.takenAt[k] >= hit - 16 && (double) (r.takenAt[k] - hit) <= withinMs * rate / 1000.0)
                    {
                        used[k] = true;
                        ++count;
                        worst = jmax (worst, (double) (r.takenAt[k] - hit) * 1000.0 / rate);
                        break;
                    }

            for (const auto u : used)
                extra += u ? 0 : 1;

            into->setProperty ("hits", (int) hits.size());
            into->setProperty ("found", count);
            into->setProperty ("extra", extra);
            into->setProperty ("attacks", r.attacks);
            into->setProperty ("turns", r.turns);
            into->setProperty ("worstMs", worst);
            into->setProperty ("checked", (int) r.checked);
            into->setProperty ("wrong", (int) r.wrong);
            into->setProperty ("firstWrong", (int) r.firstWrong);
            into->setProperty ("lastWrong", (int) r.lastWrong);
            into->setProperty ("wrongLeft", String (r.wrongLeft, 12, true));
            into->setProperty ("wrongRight", String (r.wrongRight, 12, true));
            into->setProperty ("wrongDistance", r.wrongDistance);
            into->setProperty ("leastMs", r.leastMs);
            into->setProperty ("mostMs", r.mostMs);
            into->setProperty ("finite", allFinite (r.out.l) && allFinite (r.out.r));
        };

        // 14f. The struck notes, through the whole amp: the made-up riff in, a new distance at each hit.
        {
            auto a = new DynamicObject();
            const auto playing = riff (0.3f);
            const auto chord = heldChord (0.3f);
            const auto withSound = [&] (Rig& rig, bool driven)
            {
                arrived = rig.settle (1) && arrived;
                rig.p.setAmpSound (a2);
                arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
                rig.p.setCab (cab);
                arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;

                if (driven)
                {
                    set (byId (rig.p, "boostOn"), 1.0f);
                    set (byId (rig.p, "drive"), 9.0f);
                    set (byId (rig.p, "gain"), 9.0f);
                }
            };
            const auto one = [&] (const char* name, bool driven, bool pedals, int semitones, float spread, double withinMs)
            {
                Rig rig (library);
                withSound (rig, driven);
                auto boardOk = true;

                if (pedals)
                {
                    StringArray ids { boostId };

                    for (const auto& pedal : library.pedals())
                        if (ids.size() < 3 && (pedal.look.name == "Green Drive" || pedal.look.name == "Unity"))
                            ids.add (pedal.id);

                    boardOk = ids.size() == 3 && rig.p.setBoard (ids).ok;
                    arrived = settled (rig) && arrived;

                    for (const auto& e : rig.p.board())
                        if (! e.boost && e.place >= 0)
                            set (byId (rig.p, "p" + String (e.place + 1) + "On"), 1.0f);
                }

                set (byId (rig.p, "transpose"), (float) semitones);
                doubler (rig, true, spread);
                rig.play (1.0, 0.0f);
                heapCalls = 0;
                const auto r = read (rig, playing);
                auto d = new DynamicObject();
                found (r, riffHits, withinMs, d);
                d->setProperty ("heapCalls", (int) heapCalls.load());
                d->setProperty ("badBlocks", rig.p.badBlocks());
                d->setProperty ("boardOk", boardOk);
                d->setProperty ("spread", (double) spread);
                d->setProperty ("latency", rig.p.getLatencySamples());

                // a chord struck once and held: its beginning, and nothing after it
                rig.play (1.0, 0.0f);
                const auto h = read (rig, chord);
                d->setProperty ("heldAttacks", h.attacks);
                d->setProperty ("heldWrong", (int) h.wrong);
                d->setProperty ("heldChecked", (int) h.checked);
                a->setProperty (name, var (d));
            };

            one ("clean", false, false, 0, 6.0f, 2.0);
            one ("driven", true, false, 0, 6.0f, 2.0);
            one ("pedals", true, true, 0, 5.0f, 2.0);
            one ("down5", true, false, -5, 6.0f, 8.0);
            one ("down12", true, false, -12, 20.0f, 8.0);
            o->setProperty ("attacks", var (a));
        }

        // 14g. Switched and turned under a tone; the counts; blocks of every length; nothing on the heap.
        {
            auto g = new DynamicObject();
            Rig rig (library), twin (library);
            setUp (rig);
            setUp (twin);
            rig.play (8.0, 0.0f);
            twin.play (8.0, 0.0f);
            const auto x = toneOf (12.0, 0.2f);

            // Spread turned with nothing struck: one turn counted, no struck note, the distance inside the new range
            doubler (rig, true, 6.0f);
            const auto first = read (rig, toneOf (2.0, 0.2f));
            g->setProperty ("onAttacks", first.attacks);   // (the tone's beginning is one)
            g->setProperty ("onLeastMs", first.leastMs);
            g->setProperty ("onMostMs", first.mostMs);
            doubler (rig, true, 15.0f);
            const auto turned = read (rig, toneOf (2.0, 0.2f));
            g->setProperty ("turnTurns", turned.turns);
            g->setProperty ("turnAttacks", turned.attacks);
            g->setProperty ("turnEndsAtMs", turned.distance.empty() ? 0.0 : (double) turned.distance.back() * 1000.0 / rate);
            g->setProperty ("turnWrong", (int) turned.wrong);
            g->setProperty ("turnChecked", (int) turned.checked);
            doubler (rig, false, 15.0f);
            const auto after = read (rig, toneOf (1.0, 0.2f));
            g->setProperty ("offDistanceMs", after.distance.empty() ? -1.0 : (double) after.distance.back());
            g->setProperty ("offRightIsLeftAtTheEnd", sameBits (std::vector<float> (after.out.l.end() - 4800, after.out.l.end()), std::vector<float> (after.out.r.end() - 4800, after.out.r.end())));
            twin.play (5.0, 0.2f);   // (the twin has played as long: both are at the same place in the tone)

            // The switch and Spread thrown about under the tone, in blocks of every length: the left is the twin's,
            // which never had a Doubler, bit for bit; the right makes no step larger than the played sound's own
            // plus what a 3 ms fade between two taps and the switch's ramp can add (5e 14: by arithmetic).
            rig.play (8.0, 0.0f);
            twin.play (8.0, 0.0f);
            Two mine, theirs;
            auto changes = 0;
            heapCalls = 0;
            feed (rig, x, 0, &mine, [&] (size_t at)
            {
                const auto h = (uint32) (at + 77) * 2654435761u;

                if ((h >> 24) < 6)
                {
                    doubler (rig, ((h >> 9) & 3u) != 0, 5.0f + 15.0f * (float) ((h >> 12) & 0xffu) / 255.0f);
                    ++changes;
                }
            });
            const auto heapMine = (int) heapCalls.load();
            feed (twin, x, 0, &theirs);
            auto stepLeft = 0.0, stepRight = 0.0, peakLeft = 0.0;

            for (size_t i = 48000; i < mine.l.size(); ++i)
            {
                stepLeft = jmax (stepLeft, (double) std::abs (mine.l[i] - mine.l[i - 1]));
                stepRight = jmax (stepRight, (double) std::abs (mine.r[i] - mine.r[i - 1]));
                peakLeft = jmax (peakLeft, (double) std::abs (mine.l[i]));
            }

            g->setProperty ("changes", changes);
            g->setProperty ("leftIsTheTwins", sameBits (mine.l, theirs.l));
            g->setProperty ("stepLeft", stepLeft);
            g->setProperty ("stepRight", stepRight);
            g->setProperty ("peakLeft", peakLeft);
            g->setProperty ("finite", allFinite (mine.l) && allFinite (mine.r));
            g->setProperty ("heapCalls", heapMine);
            g->setProperty ("badBlocks", rig.p.badBlocks());
            g->setProperty ("latency", rig.p.getLatencySamples());

            // the same run again in blocks of 32 and of 64: nothing on the heap, every sample a number
            for (const auto cut : { 32, 64 })
            {
                Two out;
                doubler (rig, true, 6.0f);
                heapCalls = 0;
                feed (rig, riff (0.3f), cut, &out, [&] (size_t at) { if (at % 9600 == 0) doubler (rig, (at / 9600) % 3 != 2, 5.0f + (float) ((at / 9600) % 16)); });
                g->setProperty (cut == 32 ? "heapCalls32" : "heapCalls64", (int) heapCalls.load());
                g->setProperty (cut == 32 ? "finite32" : "finite64", allFinite (out.l) && allFinite (out.r));
            }

            g->setProperty ("badBlocksAtTheEnd", rig.p.badBlocks());
            o->setProperty ("switched", var (g));
        }

        // 14h. Prepared, and reset, with the switch on: the doubler is where its switch is at once (no ramp from the
        //      played sound), and nothing from before is heard on the right. No amp sound: no delay, so the right
        //      side is silent until the nearest distance has gone by.
        {
            auto h = new DynamicObject();
            Rig rig (library);
            arrived = rig.settle (1) && arrived;
            doubler (rig, true, 11.5f);
            rig.play (1.0, 0.2f);
            const auto x = toneOf (0.5, 0.2f);
            const auto startOf = [&] (const char* name)
            {
                Two out;
                feed (rig, x, 64, &out);
                size_t firstRight = 0, firstLeft = 0;

                while (firstRight < out.r.size() && out.r[firstRight] == 0.0f) ++firstRight;
                while (firstLeft < out.l.size() && out.l[firstLeft] == 0.0f) ++firstLeft;

                h->setProperty (String (name) + "RightSilentForMs", (double) firstRight * 1000.0 / rate);
                h->setProperty (String (name) + "LeftSilentForMs", (double) firstLeft * 1000.0 / rate);
                h->setProperty (String (name) + "Finite", allFinite (out.r));
            };

            rig.p.prepareToPlay (rate, rig.block);
            startOf ("prepared");
            rig.play (1.0, 0.2f);
            rig.p.reset();
            startOf ("reset");

            // another rate and back (the amp is silent at any rate but 48 kHz): the doubler plays again
            Rig sound (library);
            setUp (sound);
            doubler (sound, true, 6.0f);
            sound.play (1.0, 0.2f);
            sound.p.prepareToPlay (44100.0, 64);
            arrived = sound.settle (sound.p.swapsDone() + 1) && arrived;
            Two other;
            feed (sound, toneOf (0.5, 0.2f), 64, &other);
            h->setProperty ("otherRatePeak", jmax (peakOf (other.l, 0, other.l.size()), peakOf (other.r, 0, other.r.size())));
            h->setProperty ("otherRateFinite", allFinite (other.l) && allFinite (other.r));
            sound.p.prepareToPlay (rate, 64);
            arrived = sound.settle (sound.p.swapsDone() + 1) && arrived;
            sound.play (1.0, 0.0f);
            const auto back = read (sound, riff (0.3f));
            auto d = new DynamicObject();
            found (back, riffHits, 2.0, d);
            h->setProperty ("backAtRate", var (d));
            h->setProperty ("badBlocks", rig.p.badBlocks() + sound.p.badBlocks());
            o->setProperty ("starts", var (h));
        }

        // 14i. An amp sound gone wrong (its output is not numbers; put in the folder past the checks): one bad block
        //      for each piece, silence on both sides, and a clean right side straight after.
        {
            auto w = new DynamicObject();
            const auto id = String::repeatedString ("c7", 32);
            made.getChildFile ("wild.nam").copyFileTo (library.folder().getChildFile (id + ".nam"));
            {
                Library second (library.folder());
                Rig rig (second);
                arrived = rig.settle (1) && arrived;
                rig.p.setAmpSound (a2);
                arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
                doubler (rig, true, 6.0f);
                rig.play (1.0, 0.2f);
                rig.p.setAmpSound (id);
                arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
                const auto bad0 = rig.p.badBlocks();
                Two out;
                feed (rig, toneOf (0.5, 0.2f), 64, &out);
                w->setProperty ("pieces", (int) (out.l.size() / 64));
                w->setProperty ("badBlocks", rig.p.badBlocks() - bad0);
                w->setProperty ("peak", jmax (peakOf (out.l, 0, out.l.size()), peakOf (out.r, 0, out.r.size())));
                w->setProperty ("finite", allFinite (out.l) && allFinite (out.r));
                rig.p.setAmpSound (a2);
                arrived = rig.settle (rig.p.swapsDone() + 1) && arrived;
                const auto bad1 = rig.p.badBlocks();
                rig.play (1.0, 0.0f);
                const auto after = read (rig, riff (0.3f));
                auto d = new DynamicObject();
                found (after, riffHits, 2.0, d);
                w->setProperty ("after", var (d));
                w->setProperty ("badBlocksAfter", rig.p.badBlocks() - bad1);
            }
            library.folder().getChildFile (id + ".nam").deleteFile();
            o->setProperty ("wild", var (w));
        }

        // 14j. A piece the amp's last look refuses (5e 13, item 2). No amp sound, so what is played passes as it is:
        //      a piece at 200 whose last sample is 1e38. With Output level at 0 dB it is a number all the way and
        //      nothing is refused: the piece is in the doubler's ring and plays on the right a moment later (that
        //      is the control: it shows the ring took it). At +12 dB that last sample leaves the amp as an infinity:
        //      the last look refuses the piece, and nothing of it may be heard on the right afterwards.
        {
            auto l = new DynamicObject();
            const auto run = [&] (float outputDb, const char* name)
            {
                Rig rig (library);
                arrived = rig.settle (1) && arrived;
                set (byId (rig.p, "gateOn"), 0.0f);
                set (byId (rig.p, "output"), outputDb);
                doubler (rig, true, 20.0f);
                rig.play (1.0, 0.2f);
                const auto bad0 = rig.p.badBlocks();
                auto piece = toneOf (64.0 / rate, 200.0f);
                piece.resize (64);
                piece[63] = 1.0e38f;
                Two in, after;
                run2 (rig, piece.data(), 64, &in);
                feed (rig, std::vector<float> (4800, 0.0f), 64, &after);
                Two later;
                feed (rig, toneOf (0.5, 0.2f), 64, &later);
                auto d = new DynamicObject();
                d->setProperty ("badBlocks", rig.p.badBlocks() - bad0);
                d->setProperty ("pieceLeftPeak", peakOf (in.l, 0, in.l.size()));
                d->setProperty ("pieceRightPeak", peakOf (in.r, 0, in.r.size()));
                d->setProperty ("rightPeakAfter", peakOf (after.r, 0, after.r.size()));
                d->setProperty ("leftPeakAfter", peakOf (after.l, 0, after.l.size()));
                d->setProperty ("finiteAfter", allFinite (after.l) && allFinite (after.r) && allFinite (later.l) && allFinite (later.r));
                d->setProperty ("playsAgain", peakOf (later.r, 2400, later.r.size()) > 0.01);
                l->setProperty (name, var (d));
            };

            run (0.0f, "passed");
            run (12.0f, "refused");
            o->setProperty ("lastLook", var (l));
        }

        // 14k. What it costs through the whole amp, on against off (blocks of 64, two sides; the quickest of five
        //      stretches of four seconds each way, by turns).
        {
            auto c = new DynamicObject();
            Rig rig (library);
            setUp (rig);
            const auto x = riff (0.3f);
            auto quickest = std::array<double, 2> { 1.0e9, 1.0e9 };

            for (int turn = 0; turn < 10; ++turn)
            {
                doubler (rig, turn % 2 == 1, 6.0f);
                rig.play (0.5, 0.2f);
                seconds = 0.0;
                feed (rig, std::vector<float> (x.begin(), x.begin() + 192000), 64, nullptr);
                quickest[(size_t) (turn % 2)] = jmin (quickest[(size_t) (turn % 2)], seconds / 3000.0 * 1.0e6);
            }

            c->setProperty ("offMicros", quickest[0]);
            c->setProperty ("onMicros", quickest[1]);
            o->setProperty ("cost", var (c));
        }

        // 14l. No file is added while the band is recorded or counted in (5d 15, asked for by the review).
        {
            auto t = new DynamicObject();
            const auto sounds = library.sounds (false).size() + library.sounds (true).size(), pedals = library.pedals().size();
            PedalLook look;
            look.name = "Not now";
            library.takeRunning = [] { return true; };
            const auto sound = library.addNow (made.getChildFile ("a2.nam"), "Not now");
            const auto pedal = library.addPedalNow (made.getChildFile ("pedals").getChildFile ("drive_b.nam"), look);
            library.takeRunning = nullptr;
            t->setProperty ("soundRefused", ! sound.ok);
            t->setProperty ("soundSays", sound.error);
            t->setProperty ("pedalRefused", ! pedal.ok && ! pedal.known);
            t->setProperty ("pedalSays", pedal.error);
            t->setProperty ("nothingListed", library.sounds (false).size() + library.sounds (true).size() == sounds && library.pedals().size() == pedals);
            t->setProperty ("soundAfterwards", library.addNow (made.getChildFile ("a2.nam"), "Not now").ok);
            o->setProperty ("take", var (t));
        }

        o->setProperty ("arrived", arrived);
        root->setProperty ("doubler", var (o));
    }

    root->setProperty ("done", true);
    return report.replaceWithText (JSON::toString (keep)) ? String() : String ("the report could not be written");
}
}
