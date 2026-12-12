#include "Amp.h"

#include <pthread.h>
#include <pthread/qos.h>

/*  `--test-amp <folder> <report.json>` (test copies only; Tests/amp_engine.py makes the folder and reads the report).
    The amp run by hand, block after block, on this thread: no audio device, no window, no band, no sound. What it
    measures is written as numbers; the Python side decides what passes.

    Heap calls: every malloc, realloc and free in the process passes `malloc_logger` when it is set (the hook the
    system's own allocation logging uses). They are counted only while this thread is inside processBlock, so a count
    of 0 is "the audio thread would not have touched the heap here". */
typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;

namespace amp
{
namespace
{
std::atomic<pthread_t> countingThread { nullptr };
std::atomic<long> heapCalls { 0 };

void countHeap (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (countingThread.load (std::memory_order_relaxed) == pthread_self())
        heapCalls.fetch_add (1, std::memory_order_relaxed);
}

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

var costOf (Library& library, const String& ampId, const String& cabId, int instances, int block)
{
    OwnedArray<Rig> rigs;

    for (int i = 0; i < instances; ++i)
    {
        auto* r = rigs.add (new Rig (library, block));
        r->p.setAmpSound (ampId);
        r->p.setCab (cabId);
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

String runOfflineTests (const File& folder, const File& report)
{
    // (as the audio thread would run it: on the fast cores)
    pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0);
    const auto previousLogger = malloc_logger;
    malloc_logger = countHeap;
    const ScopeGuard restore { [previousLogger] { malloc_logger = previousLogger; } };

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
        const auto measure = [&] (const String& what, const String& ampId, const String& cabId, int instances, int block)
        {
            auto c = costOf (library, ampId, cabId, instances, block);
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

    root->setProperty ("done", true);
    return report.replaceWithText (JSON::toString (keep)) ? String() : String ("the report could not be written");
}
}
