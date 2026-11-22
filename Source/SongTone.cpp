#include "SongTone.h"
#include "PluginParameters.h"
#include "Presets.h"
#include "SuperiorState.h"

namespace songtone
{
namespace
{
constexpr int longestSong = 120;                        // characters of a song's name that are kept
constexpr int mostChoices = 24;                         // a parameter with more positions than this is described by a scale instead
constexpr float gentlestNudgeDb = 4.0f;                 // a drum's level is only ever set within this much of 0 dB
constexpr int mostKitLevels = 3;                        // ...and for no more than this many drums in a recipe
constexpr int textLength = 24;                          // how much of a parameter's value text is kept

var object()   { return var (new DynamicObject()); }
void set (var& o, const char* name, const var& value)   { o.getDynamicObject()->setProperty (name, value); }

String arrow()   { return String::fromUTF8 (" \xe2\x86\x92 "); }   // " → "

/*  A recipe comes from outside and can hold anything, so every number in it is checked before use. */
bool isNumber (const var& v)   { return v.isInt() || v.isInt64() || v.isDouble(); }

bool isWholeNumber (const var& v)
{
    if (v.isInt() || v.isInt64())
        return true;

    const auto d = (double) v;
    return v.isDouble() && std::isfinite (d) && std::abs (d) < 1.0e6 && d == std::floor (d);
}

String shortText (const var& v, int most)
{
    return v.isString() ? v.toString().trim().substring (0, most) : String();
}

bool isRigType (InstrumentType type)
{
    return type == InstrumentType::guitar || type == InstrumentType::bass || type == InstrumentType::drums;
}

/*  The instruments a song can be dialled into: guitars, basses and drums whose plugin is up and running
    (a player's spare instruments too, so they are ready when switched to).
*/
bool isRig (const Member& m)
{
    return isRigType (m.type) && m.plugin && m.processor() != nullptr;
}

String playerOf (const Engine& engine, const Member& m)
{
    auto* owner = m.ownerId != 0 ? engine.find (m.ownerId) : nullptr;
    return owner != nullptr ? owner->name : m.name;
}

/*  How many positions a parameter has, or 0 for a knob that turns smoothly. */
int positionsOf (const AudioProcessorParameter& p)
{
    if (p.isBoolean())
        return 2;

    const auto steps = p.getNumSteps();
    return p.isDiscrete() && steps >= 2 && steps <= 100000 ? steps : 0;
}

/*  What the plugin itself would show for a parameter at some position, without moving it. */
String textAt (const AudioProcessorParameter& p, float value)
{
    return p.getText (value, textLength).trim();
}

/*  The same, with the parameter's unit when the plugin keeps that apart from the number ("4.5" and "dB"). */
String textWithUnit (const AudioProcessorParameter& p, float value)
{
    const auto text = textAt (p, value);
    const auto unit = p.getLabel().trim();
    return unit.isEmpty() || text.endsWithIgnoreCase (unit) ? text : text + " " + unit;
}

String levelText (float db)
{
    const auto rounded = roundToInt (db * 10.0f) / 10.0;
    return (rounded > 0.0 ? "+" : "") + String (rounded, 1) + " dB";
}

/*  A player's own level and noise gate: the plugin's Input Gain and Output Gain, and its gate. They are set
    for that player's instrument and place in the mix, not for a song, yet the plugins' presets carry them.
    So they are never offered or accepted as settings, and are put back after a preset has been loaded.
*/
bool isLevelOrGate (const String& name)
{
    return name.containsIgnoreCase ("Input Gain") || name.containsIgnoreCase ("Output Gain")
        || name.startsWithIgnoreCase ("Gate ") || name.containsIgnoreCase (" Gate ") || name.containsIgnoreCase ("Noise Gate");
}

/*  The parameters a recipe may set. Everything else is left out of the catalogue and refused in a recipe,
    whatever the adviser was or wasn't shown:
      - the player's level and gate (above), and the levels of the cabinet's microphones (the mixer's job);
      - the fine detail of microphones on the cabinet (the preset has chosen it well, and "Custom IR" with
        no file loaded means silence);
      - anything to do with tempo and sync (that follows the band's clock);
      - the buttons that step to the next preset, the tuner, the plugin's own bypass;
      - Transpose, which is set only from a recipe's tuning (see below), never as a knob.
*/
bool isToneParameter (const ShownParameter& item)
{
    const auto name = item.parameter->getName (80).trim();

    for (const auto* whole : { "Bypass", "Tuner", "Metronome" })
        if (name.equalsIgnoreCase (whole) || item.group.equalsIgnoreCase (whole))
            return false;

    if (isLevelOrGate (name))
        return false;

    for (const auto* part : { "Preset Previous", "Preset Next", "Macro Parameter", "Transpose", " Mic ", "Room L ", "Room R ",
                              " Tweeter", "Tempo", "Sync" })
        if (name.containsIgnoreCase (part))
            return false;

    if (name.endsWithIgnoreCase (" Note"))   // a delay's note length, which goes with its sync
        return false;

    // a cabinet side's own level ("Cab L Level")
    return ! (name.startsWithIgnoreCase ("Cab ") && name.endsWithIgnoreCase (" Level"));
}

/*  The number of semitones in a plugin's text for its Transpose ("-2 st", "+3", "-2.0 st"), if there is one. */
std::optional<int> semitonesIn (const String& shown)
{
    const auto text = shown.replace (String::fromUTF8 ("\xe2\x88\x92"), "-");   // a proper minus sign
    const auto at = text.indexOfAnyOf ("0123456789");

    if (at < 0)
        return {};

    const auto number = roundToInt (text.substring (at).getDoubleValue());
    return at > 0 && text[at - 1] == '-' ? -number : number;
}

var describeParameter (const ShownParameter& item)
{
    auto& p = *item.parameter;
    const auto positions = positionsOf (p);
    const auto now = p.getValue();
    auto o = object();
    set (o, "i", p.getParameterIndex());
    set (o, "name", p.getName (80));

    if (item.group.isNotEmpty())
        set (o, "group", item.group);

    set (o, "now", roundToInt (now * 10000.0f) / 10000.0);
    set (o, "nowText", textWithUnit (p, now));
    set (o, "steps", positions);
    Array<var> texts;

    if (positions >= 2 && positions <= mostChoices)
    {
        for (int step = 0; step < positions; ++step)
            texts.add (textAt (p, (float) step / (float) (positions - 1)));

        set (o, "choices", texts);
    }
    else
    {
        for (const auto at : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f })
            texts.add (textAt (p, at));

        set (o, "scale", texts);
    }

    return o;
}

//==============================================================================
/*  A plugin's Transpose control, and where each number of semitones sits on it. The positions are found by
    reading the plugin's own text for each one ("-2 st"), not by assuming a range.
*/
struct Transposer
{
    AudioProcessorParameter* parameter = nullptr;
    std::map<int, float> positions;   // semitones -> the parameter's value there

    explicit Transposer (AudioProcessor& processor)
    {
        for (const auto& item : shownParameters (processor))
            if (item.parameter->getName (80).trim().equalsIgnoreCase ("Transpose"))
            {
                // A plugin may call it a stepped control or a smooth one. Either way: walk along it, and for each
                // number of semitones it reads, take the middle of the stretch that reads so.
                const auto count = positionsOf (*item.parameter);
                const auto places = count >= 2 && count <= 200 ? count : 2401;
                std::map<int, std::pair<float, float>> stretches;

                for (int step = 0; step < places; ++step)
                {
                    const auto value = (float) step / (float) (places - 1);
                    const auto number = semitonesIn (textAt (*item.parameter, value));

                    if (! number.has_value())
                        continue;

                    if (const auto found = stretches.find (*number); found != stretches.end())
                        found->second.second = value;
                    else
                        stretches[*number] = { value, value };
                }

                // Where the numbers run evenly from one end to the other (-12 to 12, say) each has an exact place,
                // and that is used if the plugin agrees it reads so; otherwise the middle of its stretch.
                const auto semitonesAt = [&item] (float value)
                {
                    return semitonesIn (textAt (*item.parameter, value)).value_or (1000);
                };

                for (const auto& [number, stretch] : stretches)
                {
                    const auto lowest = stretches.begin()->first, highest = stretches.rbegin()->first;
                    const auto exact = highest > lowest ? (float) (number - lowest) / (float) (highest - lowest) : 0.5f;
                    const auto inStretch = exact >= stretch.first - 1.0e-4f && exact <= stretch.second + 1.0e-4f;
                    positions[number] = inStretch && semitonesAt (exact) == number ? exact : (stretch.first + stretch.second) * 0.5f;
                }

                if (! positions.empty())
                    parameter = item.parameter;

                return;
            }
    }

    /*  How many semitones it is set to now (0 if the plugin has no such control). */
    int semitones() const
    {
        auto nearest = 0;
        auto distance = 10.0f;

        for (const auto& [number, value] : positions)
            if (const auto d = std::abs (value - (parameter != nullptr ? parameter->getValue() : 0.0f)); d < distance)
            {
                distance = d;
                nearest = number;
            }

        return nearest;
    }

    /*  Sets it, to the nearest the plugin offers. Returns true if it had to move. */
    bool set (int wanted)
    {
        if (parameter == nullptr)
            return false;

        wanted = jlimit (positions.begin()->first, positions.rbegin()->first, wanted);
        const auto at = positions.find (wanted);

        if (at == positions.end() || std::abs (parameter->getValue() - at->second) < 1.0e-5f)
            return false;

        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (at->second);
        parameter->endChangeGesture();
        return true;
    }
};

/*  Identifies the plugin a member has, so a recipe or an undo made for one plugin is never used on another. */
String pluginKey (const Member& m)
{
    return m.uid + "|" + (m.plugin ? m.plugin->createIdentifierString() : String());
}
}

//==============================================================================
/*  One request to the adviser, shared between the dialer and the background thread that waits for the
    answer. The thread keeps it alive for as long as it runs, so the dialer can go away without waiting.
*/
struct Job
{
    String song;
    var catalogue;
    std::map<int, String> plugins;        // which plugin each instrument in the catalogue had, by the instrument's id
    std::atomic<bool> stop { false };     // set when the answer is no longer wanted
    WaitableEvent finished { true };      // signalled as the thread ends
    WeakReference<Dialer> dialer;
};

struct Dialer::Work
{
    enum class State { idle, working, done, failed };

    State state = State::idle;
    String song, stage, error;
    var result;
    std::shared_ptr<Job> job;             // the request under way, if there is one

    // what undo() puts back: the whole state of every plugin the last recipe changed
    struct Kept { int id = 0; String plugin; MemoryBlock state; };
    std::vector<Kept> before;

    //==============================================================================
    static void changed (Dialer& d)
    {
        if (d.onChange != nullptr)
            d.onChange();
    }

    static void fail (Dialer& d, const String& why)
    {
        auto& w = *d.work;
        w.state = State::failed;
        w.error = why;
        w.stage.clear();
        w.result = var();
        changed (d);
    }

    /*  Lets go of the request under way: its thread is told to give up and its answer will be ignored. */
    void dropJob()
    {
        if (job != nullptr)
            job->stop = true;

        job.reset();
    }

    /*  Called on the message thread with what the adviser said. */
    static void answered (Dialer& d, const std::shared_ptr<Job>& from, const Advice& advice)
    {
        auto& w = *d.work;

        if (w.job != from || from->stop)
            return;   // cancelled meanwhile

        if (! advice.ok || advice.recipe.getDynamicObject() == nullptr)
        {
            w.job.reset();
            fail (d, advice.error.isNotEmpty() ? advice.error : String ("Couldn't work out the sounds for that song"));
            return;
        }

        // The answer can take a minute and a half: leave out any instrument that has gone, or changed plugin, since it was asked.
        auto recipe = var (advice.recipe.getDynamicObject()->clone().release());   // (the var now owns the copy)
        Array<var> rigs;

        if (const auto* listed = advice.recipe["rigs"].getArray())
            for (const auto& rig : *listed)
            {
                auto* m = isWholeNumber (rig["rig"]) ? d.engine.find ((int) rig["rig"]) : nullptr;
                const auto asked = from->plugins.find (m != nullptr ? m->id : 0);

                if (m != nullptr && asked != from->plugins.end() && asked->second == pluginKey (*m))
                    rigs.add (rig);
            }

        set (recipe, "rigs", rigs);

        // Setting the plugins holds the app up for a few seconds (the drums most of all), so say so first
        // and give the screen and the phones a moment to show it.
        w.stage = "Setting the amps and drums...";
        changed (d);

        Timer::callAfterDelay (250, [weak = WeakReference<Dialer> (&d), from, recipe]
        {
            auto* dialer = weak.get();

            if (dialer == nullptr || dialer->work->job != from || from->stop)
                return;

            dialer->work->job.reset();
            dialer->apply (recipe);
        });
    }
};

//==============================================================================
Dialer::Dialer (Engine& e) : work (std::make_unique<Work>()), engine (e)
{
}

Dialer::~Dialer()
{
    // A request still out is told to stop. Its thread touches nothing of ours, so it is given a few
    // seconds to finish tidily and is otherwise left to end by itself.
    if (auto job = work->job)
    {
        job->stop = true;
        job->finished.wait (4000);
    }

    masterReference.clear();
}

void Dialer::start (const String& typed)
{
    if (work->state == Work::State::working)
        return;

    // tidied: one line, single spaces, and no longer than a song's name could sensibly be
    auto words = StringArray::fromTokens (typed, " \t\r\n", "");
    words.removeEmptyStrings();
    const auto song = words.joinIntoString (" ").substring (0, longestSong).trim();

    if (song.isEmpty())
        return;

    work->song = song;
    work->error.clear();
    work->result = var();

    auto job = std::make_shared<Job>();
    job->song = song;
    job->catalogue = catalogue();
    job->dialer = this;

    for (auto* m : engine.members)
        if (isRig (*m))
            job->plugins[m->id] = pluginKey (*m);

    if (job->plugins.empty())
    {
        Work::fail (*this, "No guitar, bass or drums with a plugin to set");
        return;
    }

    work->job = job;
    work->state = Work::State::working;
    work->stage = "Thinking about the song...";
    Work::changed (*this);

    // The adviser can take a minute and a half, so it is asked on a thread of its own. That thread holds
    // only the job: everything it has to say is passed back to the message thread.
    Thread::launch ([job]
    {
        const auto advice = ask (job->song, job->catalogue,
                                 [job] (const String& stage)
                                 {
                                     if (! job->stop)
                                         MessageManager::callAsync ([job, stage]
                                         {
                                             auto* d = job->dialer.get();

                                             if (d != nullptr && d->work->job == job && ! job->stop && d->work->stage != stage)
                                             {
                                                 d->work->stage = stage;
                                                 Work::changed (*d);
                                             }
                                         });
                                 },
                                 [job] { return job->stop.load(); });

        if (! job->stop)
            MessageManager::callAsync ([job, advice]
            {
                if (auto* d = job->dialer.get())
                    Work::answered (*d, job, advice);
            });

        job->finished.signal();
    });
}

void Dialer::cancel()
{
    if (work->state != Work::State::working)
        return;

    work->dropJob();
    work->state = Work::State::idle;
    work->stage.clear();
    work->song.clear();
    Work::changed (*this);
}

void Dialer::forget()
{
    auto& w = *work;

    if (w.state == Work::State::idle && w.before.empty() && w.job == nullptr)
        return;   // nothing to forget

    w.dropJob();
    w.before.clear();
    w.result = var();
    w.state = Work::State::idle;
    w.song.clear();
    w.stage.clear();
    w.error.clear();
    Work::changed (*this);
}

bool Dialer::canUndo() const
{
    return ! work->before.empty();
}

void Dialer::undo()
{
    if (work->state == Work::State::working || work->before.empty())
        return;

    for (const auto& kept : work->before)
    {
        auto* m = engine.find (kept.id);

        // only if that instrument still has the plugin these settings were taken from
        if (m != nullptr && isRig (*m) && pluginKey (*m) == kept.plugin)
            m->processor()->setStateInformation (kept.state.getData(), (int) kept.state.getSize());
    }

    work->before.clear();
    work->state = Work::State::idle;
    work->song.clear();
    work->stage.clear();
    work->error.clear();
    work->result = var();
    engine.touch();
    Work::changed (*this);
}

var Dialer::status() const
{
    const auto& w = *work;
    auto o = object();
    set (o, "state", w.state == Work::State::working ? "working" : w.state == Work::State::done ? "done"
                   : w.state == Work::State::failed ? "failed" : "idle");
    set (o, "song", w.song);

    if (w.state == Work::State::working)   set (o, "stage", w.stage);
    if (w.state == Work::State::failed)    set (o, "error", w.error);

    set (o, "canUndo", canUndo());

    if (w.state == Work::State::done && w.result.isObject())
        set (o, "result", w.result);

    return o;
}

//==============================================================================
var Dialer::catalogue() const
{
    Array<var> rigs;

    for (auto* m : engine.members)
    {
        if (! isRig (*m))
            continue;

        auto& processor = *m->processor();
        auto rig = object();
        set (rig, "rig", m->id);
        set (rig, "instrument", instrumentLabel (m->type));
        set (rig, "label", engine.instrumentName (*m));

        if (m->isAcoustic())
            set (rig, "acoustic", true);

        set (rig, "player", playerOf (engine, *m));
        set (rig, "plugin", m->plugin->name);
        Array<var> names;

        if (m->isAcoustic())
        {
            // An acoustic guitar's sound is left alone: it is listed only so that its tuning is given.
            set (rig, "currentPreset", -1);
            set (rig, "presets", names);
        }
        else if (isSuperior (*m))
        {
            // Superior Drummer: the kit presets of its sound libraries, and the drums in the kit with their levels
            const auto kit = superior::describe (superior::read (processor));
            const auto& kits = superior::kitPresets();
            set (rig, "currentPreset", superior::currentPreset (kit));

            for (int i = 0; i < kits.size(); ++i)
            {
                auto o = object();
                set (o, "i", i);
                set (o, "name", kits.getReference (i).name);
                set (o, "group", kits.getReference (i).group);
                names.add (o);
            }

            set (rig, "presets", names);
            Array<var> pieces;

            for (const auto& piece : kit.pieces)
            {
                if (piece.empty)
                    continue;

                auto o = object();
                set (o, "box", piece.box);
                set (o, "label", piece.label);
                set (o, "name", piece.name);
                set (o, "db", roundToInt (piece.levelDb * 10.0f) / 10.0);
                pieces.add (o);
            }

            set (rig, "kit", pieces);
        }
        else
        {
            // the presets the plugin keeps as files (Neural DSP), then its knobs and switches
            const auto onDisk = presets::listFor (m->plugin->name);
            set (rig, "currentPreset", presets::statusOf (processor, onDisk).index);

            for (int i = 0; i < onDisk.size(); ++i)
            {
                auto o = object();
                set (o, "i", i);
                set (o, "name", onDisk.getReference (i).name);
                set (o, "group", onDisk.getReference (i).group);
                names.add (o);
            }

            set (rig, "presets", names);
            Array<var> params;

            for (const auto& item : shownParameters (processor))
                if (isToneParameter (item))
                    params.add (describeParameter (item));

            set (rig, "params", params);
        }

        rigs.add (rig);
    }

    auto root = object();
    set (root, "rigs", rigs);
    return root;
}

//==============================================================================
void Dialer::apply (const var& recipe)
{
    auto& w = *work;
    w.dropJob();   // if a song was being asked about, this takes its place

    if (recipe.getDynamicObject() == nullptr)
    {
        Work::fail (*this, "The answer about that song couldn't be read");
        return;
    }

    if (const auto song = shortText (recipe["song"], longestSong); w.song.isEmpty() && song.isNotEmpty())
        w.song = song;

    if (recipe["known"].isBool() && ! (bool) recipe["known"])
    {
        Work::fail (*this, "I don't know that song well enough to set its sounds. Nothing has been changed.");
        return;
    }

    std::vector<Work::Kept> before;
    Array<var> done;
    Array<int> seen;
    auto anyChange = false;

    if (const auto* rigs = recipe["rigs"].getArray())
        for (const auto& rig : *rigs)
        {
            // --- whose it is: anything that doesn't match the band as it is now is passed over
            auto* m = isWholeNumber (rig["rig"]) ? engine.find ((int) rig["rig"]) : nullptr;

            if (m == nullptr || ! isRig (*m) || seen.contains (m->id))
                continue;

            seen.add (m->id);
            auto& processor = *m->processor();
            const auto drums = isSuperior (*m);
            const auto stringed = m->type != InstrumentType::drums;   // a guitar or a bass: it has a tuning
            const auto acoustic = m->isAcoustic();                    // gets its tuning and nothing else, whatever the recipe says
            const auto shown = drums ? Array<ShownParameter>() : shownParameters (processor);

            // the whole plugin as it is now, so undo() can put it back
            Work::Kept kept;
            kept.id = m->id;
            kept.plugin = pluginKey (*m);
            processor.getStateInformation (kept.state);

            // what each setting asked for reads now, before anything moves (for "Gain 4.2 → 6.5")
            struct Wanted { AudioProcessorParameter* parameter; float value; String was; };
            Array<Wanted> wanted;

            if (const auto* settings = acoustic ? nullptr : rig["set"].getArray())
                for (const auto& setting : *settings)
                {
                    if (! isWholeNumber (setting["i"]) || ! isNumber (setting["value"]))
                        continue;

                    const auto index = (int) setting["i"];
                    auto value = (float) (double) setting["value"];

                    // a value outside 0..1 is a mistake (a 7 meant as "7 out of 10"?): safer left alone than guessed at
                    if (! std::isfinite (value) || value < 0.0f || value > 1.0f)
                        continue;

                    for (const auto& item : shown)
                        if (item.parameter->getParameterIndex() == index && isToneParameter (item))
                        {
                            // a switch or a choice goes to the nearest of its positions
                            if (const auto positions = positionsOf (*item.parameter); positions >= 2)
                                value = (float) roundToInt (value * (float) (positions - 1)) / (float) (positions - 1);

                            wanted.add ({ item.parameter, value, textWithUnit (*item.parameter, item.parameter->getValue()) });
                            break;
                        }
                }

            Transposer transposer (processor);   // (empty for the drums, and for a plugin with no Transpose)
            const auto transposeWas = transposer.parameter != nullptr ? textWithUnit (*transposer.parameter, transposer.parameter->getValue()) : String();

            auto changedHere = false;
            String presetName;
            StringArray changes;

            // The player's own level and gate, as they are now: a preset would bring its own, so they are put back after it.
            struct Held { AudioProcessorParameter* parameter; float value; };
            Array<Held> held;

            for (const auto& item : shown)
                if (isLevelOrGate (item.parameter->getName (80).trim()))
                    held.add ({ item.parameter, item.parameter->getValue() });

            // --- the preset to start from
            if (const auto index = isWholeNumber (rig["preset"]) && ! acoustic ? (int) rig["preset"] : -1; index >= 0)
            {
                if (drums)
                {
                    const auto& kits = superior::kitPresets();

                    if (isPositiveAndBelow (index, kits.size()) && superior::loadPreset (processor, kits.getReference (index)))
                        presetName = kits.getReference (index).name;
                }
                else
                {
                    const auto onDisk = presets::listFor (m->plugin->name);

                    if (isPositiveAndBelow (index, onDisk.size()) && presets::load (processor, onDisk.getReference (index)))
                        presetName = onDisk.getReference (index).name;
                }

                changedHere = presetName.isNotEmpty();

                if (changedHere)
                    for (const auto& item : held)
                        if (std::abs (item.parameter->getValue() - item.value) > 1.0e-6f)
                        {
                            item.parameter->beginChangeGesture();
                            item.parameter->setValueNotifyingHost (item.value);
                            item.parameter->endChangeGesture();
                        }
            }

            // --- then the settings to change from there. (Loading a preset is done by the time load() returns:
            //     the plugin's parameters already read as the preset has them, so these land on top of it.)
            for (const auto& item : wanted)
            {
                auto& p = *item.parameter;

                if (std::abs (p.getValue() - item.value) > 1.0e-5f)
                {
                    p.beginChangeGesture();
                    p.setValueNotifyingHost (item.value);
                    p.endChangeGesture();
                    changedHere = true;
                }

                if (const auto is = textWithUnit (p, p.getValue()); is != item.was)
                    changes.add (p.getName (80) + " " + item.was + arrow() + is);
            }

            // --- guitars and basses: the plugin's Transpose, from the recipe's tuning. It is always set, last of
            //     all: to 0 when no shift is asked for, so one left on by the last song (or carried in by the
            //     preset) never stays.
            var tuning;

            if (stringed)
            {
                const auto& asked = rig["tuning"];
                const auto tuneTo = asked["tuneTo"].toString() == "Drop D" ? String ("Drop D") : String ("Standard");
                const auto record = shortText (asked["record"], 40);

                // A capo is only a note for the player. A tuning of another shape altogether (open G, DADGAD...)
                // can't be reached by shifting, so the player is told its notes and nothing is shifted.
                const auto capo = isWholeNumber (asked["capo"]) ? jlimit (0, 12, (int) asked["capo"]) : 0;
                const auto other = shortText (asked["other"], 60);
                const auto semitones = other.isEmpty() && isWholeNumber (asked["transpose"]) ? jlimit (-12, 12, (int) asked["transpose"]) : 0;

                if (transposer.set (semitones))
                    changedHere = true;

                if (transposer.parameter != nullptr)
                    if (const auto is = textWithUnit (*transposer.parameter, transposer.parameter->getValue()); is != transposeWas)
                        changes.add ("Transpose " + transposeWas + arrow() + is);

                const auto really = transposer.semitones();   // what the plugin was really set to
                tuning = object();
                set (tuning, "record", record.isNotEmpty() ? record : tuneTo);
                set (tuning, "tuneTo", tuneTo);
                set (tuning, "transpose", really);
                set (tuning, "capo", capo);
                set (tuning, "other", other);
                set (tuning, "unsure", asked["unsure"].isBool() && (bool) asked["unsure"]);

                // the player has something to do or to know (and must be told if the plugin couldn't be shifted as asked)
                set (tuning, "retune", tuneTo == "Drop D" || really != 0 || capo > 0 || other.isNotEmpty() || really != semitones);
            }

            // --- drums: the levels of the drums in the kit, all written in one go
            if (const auto* levels = drums ? rig["kitLevels"].getArray() : nullptr)
            {
                const auto text = superior::read (processor);
                const auto kit = superior::describe (text);
                auto edited = text;
                Array<int> boxes;

                for (const auto& level : *levels)
                {
                    if (! isWholeNumber (level["box"]) || ! isNumber (level["db"]))
                        continue;

                    const auto box = (int) level["box"];
                    const auto db = (float) (double) level["db"];

                    // Only a touch, and only on a few drums: a song is a reason to nudge the kick or the snare,
                    // not to remix the kit. Anything more than that in a recipe is passed over.
                    if (! std::isfinite (db) || db < -gentlestNudgeDb || db > gentlestNudgeDb || boxes.contains (box) || boxes.size() >= mostKitLevels)
                        continue;

                    for (const auto& piece : kit.pieces)
                        if (piece.box == box && ! piece.empty)
                        {
                            boxes.add (box);

                            if (levelText (piece.levelDb) != levelText (db))
                            {
                                edited = superior::withLevel (edited, box, db);
                                changes.add (piece.label + " " + levelText (piece.levelDb) + arrow() + levelText (db));
                            }

                            break;
                        }
                }

                if (edited != text && superior::write (processor, edited))
                    changedHere = true;
            }

            if (changedHere)
            {
                before.push_back (std::move (kept));
                anyChange = true;
            }

            auto o = object();
            set (o, "rig", m->id);
            set (o, "player", playerOf (engine, *m));
            set (o, "instrument", instrumentLabel (m->type));
            set (o, "label", engine.instrumentName (*m));
            set (o, "plugin", m->plugin->name);
            set (o, "preset", presetName);
            Array<var> lines;

            for (const auto& line : changes)
                lines.add (line);

            set (o, "changes", lines);

            if (tuning.isObject())
                set (o, "tuning", tuning);

            set (o, "why", shortText (rig["why"], 400));
            done.add (o);
        }

    if (done.isEmpty())
    {
        Work::fail (*this, "Nothing came back that fits the instruments in the room. Nothing has been changed.");
        return;
    }

    const auto confidence = shortText (recipe["confidence"], 10).toLowerCase();
    auto result = object();
    set (result, "song", shortText (recipe["song"], longestSong).isNotEmpty() ? shortText (recipe["song"], longestSong) : w.song);
    set (result, "artist", shortText (recipe["artist"], longestSong));
    set (result, "confidence", confidence == "high" || confidence == "medium" ? confidence : String ("low"));
    set (result, "summary", shortText (recipe["summary"], 600));
    set (result, "rigs", done);

    w.before = std::move (before);   // undo now belongs to this song
    w.result = result;
    w.state = Work::State::done;
    w.stage.clear();
    w.error.clear();

    if (anyChange)
        engine.touch();   // plugin settings are part of the saved band

    Work::changed (*this);
}
}
