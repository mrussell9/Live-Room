#include "PluginPedals.h"
#include "Engine.h"

/*  Reading and setting the pedals inside a player's amp plugin (see PluginPedals.h).

    Threads: the message thread only, every function. Reading is AudioProcessorParameter::getValue (the wrapper's
    copy of the value: one atomic load) and getText (asks the plugin's controller, on this thread). Writing is
    setValueNotifyingHost inside beginChangeGesture and endChangeGesture, which is what the phone's "param" command
    already calls; the wrapper carries the value to the plugin's audio side by its own means. Nothing here runs on
    the audio thread, nothing is handed to it, and nothing listens to a parameter (a hosted plugin may call a
    listener from the audio thread): docs/realtime-rules.md 3.3.

    The tables below are from docs/plugin-pedals.md 8.3, checked with the plugins loaded by Tests/plugin_pedals.py
    and Tests/stage_pedals.py. A name a plugin update has taken away costs that one control (it reads as not
    known and cannot be turned) and a line in the log, never more.
*/

namespace
{
    enum class Maker { none, nolly, toneKing, darkglass };

    Maker makerOf (const Member& m)
    {
        return m.followsNolly() ? Maker::nolly : m.followsToneKing() ? Maker::toneKing : m.followsDarkglass() ? Maker::darkglass : Maker::none;
    }

    //==========================================================================
    // Each plugin's pedals in signal order: the pedal's own switch and the switch over its row.
    using Row = PedalLamp::Row;
    struct BoardLamp { Maker maker; const char* parameter; const char* rowParameter; Row row; };

    const BoardLamp boardLamps[] =
    {
        { Maker::nolly,     "Compressor Active",     "Active Pre FX Section",   Row::before },
        { Maker::nolly,     "Overdrive-1 Active",    "Active Pre FX Section",   Row::before },
        { Maker::nolly,     "Delay-1 Active",        "Active Pre FX Section",   Row::before },
        { Maker::nolly,     "Overdrive-2 Active",    "Active Pre FX Section",   Row::before },
        { Maker::nolly,     "Delay-2 Active",        "Active Post FX Section",  Row::after },
        { Maker::nolly,     "Reverb Active",         "Active Post FX Section",  Row::after },

        { Maker::toneKing,  "Wah Section Active",    "",                        Row::none },     // (the wah's on and off is a section of its own)
        { Maker::toneKing,  "Compressor Active",     "Pre FX Section Active",   Row::before },
        { Maker::toneKing,  "Overdrive 1 Active",    "Pre FX Section Active",   Row::before },
        { Maker::toneKing,  "Overdrive 2 Active",    "Pre FX Section Active",   Row::before },
        { Maker::toneKing,  "Chorus Active",         "Post FX Section Active",  Row::after },
        { Maker::toneKing,  "Delay Active",          "Post FX Section Active",  Row::after },
        { Maker::toneKing,  "Reverb Active",         "Post FX Section Active",  Row::after },

        { Maker::darkglass, "Compressor Active",     "Pre-FX Section Active",   Row::before },
        { Maker::darkglass, "Auto-Wah Active",       "Pre-FX Section Active",   Row::before },
        { Maker::darkglass, "Octaver Active",        "Pre-FX Section Active",   Row::before },
        { Maker::darkglass, "Fuzz Active",           "Pre-FX Section Active",   Row::before },
        { Maker::darkglass, "Preamp Distortion",     "Preamp Section Active",   Row::pedal },    // (the preamp pedal's left footswitch, under its bypass)
        { Maker::darkglass, "Preamp Section Active", "",                        Row::none },     // (its right footswitch: the preamp itself)
        { Maker::darkglass, "Chorus Active",         "Post FX Section Active",  Row::after },
        { Maker::darkglass, "Delay Active",          "Post FX Section Active",  Row::after },
    };

    //==========================================================================
    // A condition on another parameter of the same plugin. high: it is above its lowest position (a Sync toggle not
    // at Ms or Free; a switch that is on). Not high: it is below its middle (a switch that is off).
    struct When { const char* parameter; bool high; };

    // A control with two jobs: asked for by the name on the left, it is the parameter on the right while every
    // condition holds.
    struct SecondJob { Maker maker; const char* face; const char* second; When when[2]; };

    const SecondJob secondJobs[] =
    {
        // the delays' Time knobs: the time in milliseconds, or the note while the delay keeps time with something
        { Maker::nolly,     "Delay-1 Time",   "Delay-1 SyncNote",   { { "Delay-1 Sync", true }, { nullptr, false } } },
        { Maker::nolly,     "Delay-2 Time",   "Delay-2 Note",       { { "Delay-2 Sync", true }, { nullptr, false } } },
        { Maker::toneKing,  "Delay Time L",   "Delay Sync Note L",  { { "Delay Sync", true },   { nullptr, false } } },
        { Maker::toneKing,  "Delay Time R",   "Delay Sync Note R",  { { "Delay Sync", true },   { nullptr, false } } },
        { Maker::darkglass, "Delay Time",     "Delay Sync Note",    { { "Delay Sync", true },   { nullptr, false } } },

        // the bass preamp's tone controls: with "Distortion EQ link" off the pedal keeps a second EQ for distortion off
        // (docs/plugin-pedals.md 9.3: which set is heard was measured with the plugin loaded)
        { Maker::darkglass, "Preamp Bass",                "Preamp Unlinked Bass",                { { "Preamp EQ Link", false }, { "Preamp Distortion", false } } },
        { Maker::darkglass, "Preamp Low-Mids",            "Preamp Unlinked Low-Mids",            { { "Preamp EQ Link", false }, { "Preamp Distortion", false } } },
        { Maker::darkglass, "Preamp High-Mids",           "Preamp Unlinked High-Mids",           { { "Preamp EQ Link", false }, { "Preamp Distortion", false } } },
        { Maker::darkglass, "Preamp Treble",              "Preamp Unlinked Treble",              { { "Preamp EQ Link", false }, { "Preamp Distortion", false } } },
        { Maker::darkglass, "Preamp Low-Mid Frequency",   "Preamp Unlinked Low-Mid Frequency",   { { "Preamp EQ Link", false }, { "Preamp Distortion", false } } },
        { Maker::darkglass, "Preamp High-Mid Frequency",  "Preamp Unlinked High-Mid Frequency",  { { "Preamp EQ Link", false }, { "Preamp Distortion", false } } },
    };

    // A control that does nothing while the condition holds.
    struct IdleRule { Maker maker; const char* parameter; When when; };

    const IdleRule idleRules[] =
    {
        { Maker::toneKing, "Delay Time R",       { "Delay Stereo Mode", false } },
        { Maker::toneKing, "Delay Sync Note R",  { "Delay Stereo Mode", false } },
    };

    constexpr int mostUndo = 50;   // as Stands at's moves
}

//==============================================================================
struct Engine::PedalBook
{
    struct Known
    {
        AudioProcessorParameter* parameter = nullptr;
        int steps = 0;
        float defaultValue = 0.0f;
        String defaultText;
        bool defaultRead = false;
        float textFor = -1.0f;      // the value `text` was asked for, and when: asked again when the value moves, and
        uint32 textAt = 0;          // twice a second in case the plugin words the same value differently
        String text;
    };

    // One plugin instance's parameters by name. Made when the instance is first met, thrown away when it goes.
    struct Links
    {
        AudioProcessor* source = nullptr;
        Maker maker = Maker::none;
        std::map<String, Known> byName;
        StringArray missed;         // names asked for that it does not have: each logged once
    };

    struct Found
    {
        Known* known = nullptr;
        String name;                // the parameter in use
        bool second = false, idle = false;
    };

    struct Gesture
    {
        int memberId = 0;
        String asked, name, undoName;
        AudioProcessor* source = nullptr;
        AudioProcessorParameter* parameter = nullptr;
        int steps = 0;
        float before = 0.0f;
    };

    struct Undo
    {
        uint64 serial = 0;
        int memberId = 0;
        String name, undoName;
        int steps = 0;
        float before = 0.0f, after = 0.0f;
    };

    std::map<int, Links> links;         // by member id
    std::map<int, String> lampsTold;    // by member id: the lamps as followPluginPedals last saw them
    std::vector<Gesture> held;
    std::vector<Undo> undo;             // the gestures that can be taken back, the last at the back

    // (a test copy only: Tests/stage_pedals.py)
    var testResult;
    StringArray testWatch;
    int lampChanges = 0;

    //==========================================================================
    Links* linksFor (const Member& m)
    {
        auto* p = m.processor();

        if (p == nullptr)
        {
            links.erase (m.id);
            return nullptr;
        }

        auto& l = links[m.id];

        if (l.source != p)   // a plugin instance not met before: its parameters by name, once (each plugin lists over 2,100)
        {
            l = {};
            l.source = p;
            l.maker = makerOf (m);

            for (auto* parameter : p->getParameters())
            {
                if (! parameter->isAutomatable())   // (as the phone's "param": only what the plugin lets a host set)
                    continue;

                const auto name = parameter->getName (80);

                if (name.isEmpty() || name.startsWith ("MIDI CC") || l.byName.count (name) != 0)
                    continue;

                Known k;
                k.parameter = parameter;
                const auto steps = parameter->getNumSteps();
                k.steps = parameter->isBoolean() ? 2 : (parameter->isDiscrete() && steps >= 2 && steps <= 64) ? steps : 0;
                k.defaultValue = jlimit (0.0f, 1.0f, parameter->getDefaultValue());
                l.byName.emplace (name, k);
            }

            // every name the tables above rely on, looked for once
            for (const auto& lamp : boardLamps)
                if (lamp.maker == l.maker)
                    for (auto* name : { lamp.parameter, lamp.rowParameter })
                        if (*name != 0)
                            miss (l, m, name);

            for (const auto& job : secondJobs)
                if (job.maker == l.maker)
                    for (auto* name : { job.face, job.second, job.when[0].parameter, job.when[1].parameter })
                        if (name != nullptr)
                            miss (l, m, name);

            for (const auto& rule : idleRules)
                if (rule.maker == l.maker)
                    for (auto* name : { rule.parameter, rule.when.parameter })
                        miss (l, m, name);
        }

        return &l;
    }

    /** Notes, once for each plugin instance, a name it does not have. True if it is missing. */
    static bool miss (Links& l, const Member& m, const String& name)
    {
        if (l.byName.count (name) != 0)
            return false;

        if (! l.missed.contains (name))
        {
            l.missed.add (name);
            Logger::writeToLog ("Live Room: " + (m.plugin ? m.plugin->name : String ("the plugin")) + " (" + m.name
                                + ") has no parameter named \"" + name + "\" that may be set: that control stays still");
        }

        return true;
    }

    static Known* knownIn (Links& l, const String& name)
    {
        const auto found = l.byName.find (name);
        return found != l.byName.end() ? &found->second : nullptr;
    }

    /** Whether a condition holds now; false too when its parameter is not there. */
    static bool holds (Links& l, const When& when)
    {
        if (auto* k = knownIn (l, when.parameter))
            return when.high ? k->parameter->getValue() > 0.25f : k->parameter->getValue() < 0.5f;

        return false;
    }

    /** The parameter a control's name stands for as the plugin is set now. */
    static Found find (Links& l, const String& asked)
    {
        Found f;
        f.name = asked;

        for (const auto& job : secondJobs)
            if (job.maker == l.maker && asked == job.face)
            {
                const auto both = holds (l, job.when[0]) && (job.when[1].parameter == nullptr || holds (l, job.when[1]));

                if (both && knownIn (l, job.second) != nullptr)
                {
                    f.name = job.second;
                    f.second = true;
                }

                break;
            }

        for (const auto& rule : idleRules)
            if (rule.maker == l.maker && (asked == rule.parameter || f.name == rule.parameter))
                f.idle = f.idle || holds (l, rule.when);

        f.known = knownIn (l, f.name);
        return f;
    }

    static String textOf (Known& k, float value)
    {
        const auto now = Time::getMillisecondCounter();

        if (! exactlyEqual (k.textFor, value) || now - k.textAt > 500)
        {
            k.text = k.parameter->getText (value, 24);
            k.textFor = value;
            k.textAt = now;
        }

        return k.text;
    }

    static float stepped (float value01, int steps)
    {
        const auto v = jlimit (0.0f, 1.0f, value01);
        return steps >= 2 ? (float) roundToInt (v * (float) (steps - 1)) / (float) (steps - 1) : v;
    }

    Gesture* heldFor (int memberId, const String& asked)
    {
        for (auto& g : held)
            if (g.memberId == memberId && g.asked == asked)
                return &g;

        return nullptr;
    }

    void letGo (int memberId, const String& asked)
    {
        held.erase (std::remove_if (held.begin(), held.end(), [&] (const Gesture& g) { return g.memberId == memberId && g.asked == asked; }), held.end());
    }

    /** The lamps of a player's board as they are now, as one word: to notice a change. */
    String lampWord (const std::vector<PedalLamp>& lamps) const
    {
        String word;

        for (const auto& lamp : lamps)
            word << (! lamp.known ? '?' : lamp.lit() ? 'L' : lamp.on ? 'n' : '-');

        return word;
    }
};

Engine::PedalBook& Engine::pedals() const
{
    if (pedalBook == nullptr)
        pedalBook = std::make_shared<PedalBook>();

    return *pedalBook;
}

//==============================================================================
ControlValue Engine::controlValue (int memberId, const String& parameterName) const
{
    JUCE_ASSERT_MESSAGE_THREAD
    ControlValue v;
    v.parameter = parameterName;
    auto* m = find (memberId);
    auto* l = m != nullptr ? pedals().linksFor (*m) : nullptr;

    if (l == nullptr)
        return v;   // no plugin behind it: none chosen, loading, or it could not be loaded

    const auto found = PedalBook::find (*l, parameterName);

    if (found.known == nullptr)
    {
        PedalBook::miss (*l, *m, found.name);
        return v;
    }

    auto& k = *found.known;
    v.known = true;
    v.parameter = found.name;
    v.second = found.second;
    v.idle = found.idle;
    v.steps = k.steps;
    v.value = k.parameter->getValue();
    v.text = PedalBook::textOf (k, v.value);
    v.defaultValue = PedalBook::stepped (k.defaultValue, k.steps);

    if (! k.defaultRead)
    {
        k.defaultText = k.parameter->getText (v.defaultValue, 24);
        k.defaultRead = true;
    }

    v.defaultText = k.defaultText;
    return v;
}

bool Engine::controlHeld (int memberId, const String& parameterName) const
{
    return pedals().heldFor (memberId, parameterName) != nullptr;
}

bool Engine::beginControl (int memberId, const String& parameterName, const String& undoName)
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto& book = pedals();

    if (book.heldFor (memberId, parameterName) != nullptr)
        return true;   // (already in hand)

    auto* m = find (memberId);
    auto* l = m != nullptr ? book.linksFor (*m) : nullptr;

    if (l == nullptr)
        return false;

    const auto found = PedalBook::find (*l, parameterName);

    if (found.known == nullptr)
    {
        PedalBook::miss (*l, *m, found.name);
        return false;
    }

    if (found.idle)
        return false;

    for (const auto& g : book.held)   // (the same parameter under its other name is already being turned)
        if (g.memberId == memberId && g.parameter == found.known->parameter)
            return false;

    PedalBook::Gesture g;
    g.memberId = memberId;
    g.asked = parameterName;
    g.name = found.name;
    g.undoName = undoName;
    g.source = l->source;
    g.parameter = found.known->parameter;
    g.steps = found.known->steps;
    g.before = g.parameter->getValue();
    g.parameter->beginChangeGesture();
    book.held.push_back (g);
    return true;
}

bool Engine::setControl (int memberId, const String& parameterName, float value01)
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto& book = pedals();
    auto* g = book.heldFor (memberId, parameterName);

    if (g == nullptr)
        return false;   // not begun, or its plugin went in the middle of the drag (dropPedals ended it)

    auto* m = find (memberId);

    if (m == nullptr || m->processor() != g->source)   // (never expected: clearPlugin drops the gesture first. The parameter is not touched)
    {
        book.letGo (memberId, parameterName);
        return false;
    }

    const auto value = PedalBook::stepped (value01, g->steps);

    if (! approximatelyEqual (g->parameter->getValue(), value))
        g->parameter->setValueNotifyingHost (value);

    return true;
}

bool Engine::endControl (int memberId, const String& parameterName)
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto& book = pedals();
    auto* held = book.heldFor (memberId, parameterName);

    if (held == nullptr)
        return false;

    const auto g = *held;
    book.letGo (memberId, parameterName);
    auto* m = find (memberId);

    if (m == nullptr || m->processor() != g.source)
        return false;

    g.parameter->endChangeGesture();
    const auto after = g.parameter->getValue();

    if (std::abs (after - g.before) <= 1.0e-6f)
        return true;   // (a press that moved nothing: nothing to take back, nothing to save)

    book.undo.push_back ({ ++stageUndoSerial, memberId, g.name, g.undoName, g.steps, g.before, after });

    if ((int) book.undo.size() > mostUndo)
        book.undo.erase (book.undo.begin());

    book.lampsTold[memberId] = book.lampWord (pedalLamps (memberId));   // (whoever pressed a footswitch knows: the change below says it once)
    touch();   // plugin settings are part of the saved band: once for the gesture, not at every step of it
    return true;
}

bool Engine::cancelControl (int memberId, const String& parameterName)
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto& book = pedals();
    auto* held = book.heldFor (memberId, parameterName);

    if (held == nullptr)
        return false;

    const auto g = *held;
    book.letGo (memberId, parameterName);
    auto* m = find (memberId);

    if (m == nullptr || m->processor() != g.source)
        return false;

    if (! approximatelyEqual (g.parameter->getValue(), g.before))
        g.parameter->setValueNotifyingHost (g.before);

    g.parameter->endChangeGesture();
    return true;
}

bool Engine::resetControl (int memberId, const String& parameterName, const String& undoName)
{
    const auto now = controlValue (memberId, parameterName);

    if (! now.known || controlHeld (memberId, parameterName) || ! beginControl (memberId, parameterName, undoName))
        return false;

    setControl (memberId, parameterName, now.defaultValue);
    return endControl (memberId, parameterName);
}

//==============================================================================
bool Engine::stageUndoIsControl() const
{
    const auto& undo = pedals().undo;
    return ! undo.empty() && (moveUndo.empty() || undo.back().serial > moveUndo.back().serial);
}

bool Engine::canUndoControl() const
{
    JUCE_ASSERT_MESSAGE_THREAD

    auto& book = pedals();

    if (! stageUndoIsControl() || ! book.held.empty())   // (while a knob is in hand nothing is "the last thing done")
        return false;

    const auto& last = book.undo.back();
    auto* m = find (last.memberId);
    auto* l = m != nullptr ? book.linksFor (*m) : nullptr;
    auto* k = l != nullptr ? PedalBook::knownIn (*l, last.name) : nullptr;

    if (k == nullptr)
        return false;

    // only while the control still reads what that gesture left it at: a phone, the plugin's own window, a preset or
    // a scene may have moved it since
    const auto slack = last.steps >= 2 ? 0.4f / (float) (last.steps - 1) : 1.0e-4f;
    return std::abs (k->parameter->getValue() - last.after) <= slack;
}

String Engine::undoControlName() const
{
    if (! canUndoControl())
        return {};

    const auto& last = pedals().undo.back();
    return "Undo " + (last.undoName.isNotEmpty() ? last.undoName : last.name);
}

bool Engine::undoControl()
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto& book = pedals();

    if (! canUndoControl())
    {
        if (stageUndoIsControl() && book.held.empty())
            book.undo.pop_back();   // (it has been moved since: that gesture cannot be taken back)

        return false;
    }

    const auto last = book.undo.back();
    book.undo.pop_back();
    auto* k = PedalBook::knownIn (*book.linksFor (*find (last.memberId)), last.name);   // (canUndoControl found all three)
    k->parameter->beginChangeGesture();
    k->parameter->setValueNotifyingHost (last.before);
    k->parameter->endChangeGesture();
    book.lampsTold[last.memberId] = book.lampWord (pedalLamps (last.memberId));
    touch();
    return true;
}

bool Engine::canUndoOnStage() const      { return stageUndoIsControl() ? canUndoControl() : canUndoMove(); }
String Engine::undoOnStageName() const   { return stageUndoIsControl() ? undoControlName() : undoMoveName(); }
bool Engine::undoOnStage()               { return stageUndoIsControl() ? undoControl() : undoMove(); }

//==============================================================================
PedalLamp Engine::pedalLamp (int memberId, const String& switchParameter) const
{
    JUCE_ASSERT_MESSAGE_THREAD
    PedalLamp lamp;
    lamp.parameter = switchParameter;
    auto* m = find (memberId);

    if (m == nullptr)
        return lamp;

    const auto maker = makerOf (*m);

    for (const auto& row : boardLamps)
        if (row.maker == maker && switchParameter == row.parameter)
        {
            lamp.rowParameter = row.rowParameter;
            lamp.row = row.row;
            break;
        }

    auto* l = pedals().linksFor (*m);
    auto* own = l != nullptr ? PedalBook::knownIn (*l, switchParameter) : nullptr;

    if (own == nullptr)
        return lamp;

    if (lamp.rowParameter.isNotEmpty())
    {
        auto* over = PedalBook::knownIn (*l, lamp.rowParameter);

        if (over == nullptr)
            return lamp;   // (its row's switch cannot be read: not known, so never drawn lit on a guess)

        lamp.rowOn = over->parameter->getValue() > 0.5f;
    }

    lamp.known = true;
    lamp.on = own->parameter->getValue() > 0.5f;
    return lamp;
}

std::vector<PedalLamp> Engine::pedalLamps (int memberId) const
{
    std::vector<PedalLamp> lamps;

    if (auto* m = find (memberId))
    {
        const auto maker = makerOf (*m);

        if (maker != Maker::none)
            for (const auto& row : boardLamps)
                if (row.maker == maker)
                    lamps.push_back (pedalLamp (memberId, row.parameter));
    }

    return lamps;
}

void Engine::followPluginPedals()
{
    JUCE_ASSERT_MESSAGE_THREAD
    auto& book = pedals();
    auto changed = false;

    for (auto* m : members)
    {
        if (makerOf (*m) == Maker::none)
        {
            book.lampsTold.erase (m->id);
            continue;
        }

        const auto word = book.lampWord (pedalLamps (m->id));   // (meets a new plugin instance here, a few times a second, not at a draw)
        auto& told = book.lampsTold[m->id];

        if (word != told)
        {
            told = word;
            changed = true;
        }
    }

    if (changed)
    {
        ++book.lampChanges;
        sendChangeMessage();
    }
}

void Engine::dropPedals (Member& m)
{
    if (pedalBook == nullptr)
        return;

    auto& book = *pedalBook;

    // a drag in the middle: its gesture is closed while the parameter is still there, and forgotten. What the Stage
    // sends for it after this (setControl, endControl) finds nothing held and does nothing.
    for (const auto& g : book.held)
        if (g.memberId == m.id && g.source == m.processor() && g.source != nullptr)
            g.parameter->endChangeGesture();

    book.held.erase (std::remove_if (book.held.begin(), book.held.end(), [&] (const PedalBook::Gesture& g) { return g.memberId == m.id; }), book.held.end());
    book.undo.erase (std::remove_if (book.undo.begin(), book.undo.end(), [&] (const PedalBook::Undo& u) { return u.memberId == m.id; }), book.undo.end());
    book.links.erase (m.id);   // its parameters are about to go away
}

//==============================================================================
// A test copy only (Remote.cpp lets these through only with LIVEROOM_DATA_DIR set): Tests/stage_pedals.py.
namespace
{
    var describeControl (const ControlValue& v)
    {
        auto* o = new DynamicObject();
        o->setProperty ("known", v.known);
        o->setProperty ("value", roundToInt (v.value * 1000000.0f) / 1000000.0);
        o->setProperty ("text", v.text);
        o->setProperty ("parameter", v.parameter);
        o->setProperty ("second", v.second);
        o->setProperty ("idle", v.idle);
        o->setProperty ("steps", v.steps);
        o->setProperty ("default", roundToInt (v.defaultValue * 1000000.0f) / 1000000.0);
        o->setProperty ("defaultText", v.defaultText);
        return var (o);
    }

    var describeLamp (const PedalLamp& lamp)
    {
        auto* o = new DynamicObject();
        o->setProperty ("parameter", lamp.parameter);
        o->setProperty ("rowParameter", lamp.rowParameter);
        o->setProperty ("row", lamp.row == Row::before ? "before" : lamp.row == Row::after ? "after" : lamp.row == Row::pedal ? "pedal" : "none");
        o->setProperty ("known", lamp.known);
        o->setProperty ("on", lamp.on);
        o->setProperty ("rowOn", lamp.rowOn);
        o->setProperty ("lit", lamp.lit());
        o->setProperty ("notHeard", lamp.notHeard());
        return var (o);
    }
}

String Engine::testPedals (int memberId)
{
    auto* root = new DynamicObject();
    var keep (root);
    auto& book = pedals();
    auto* m = find (memberId);
    root->setProperty ("id", memberId);
    root->setProperty ("there", m != nullptr);
    root->setProperty ("result", book.testResult);
    root->setProperty ("lampChanges", book.lampChanges);

    auto* undo = new DynamicObject();
    undo->setProperty ("control", canUndoControl());
    undo->setProperty ("controlName", undoControlName());
    undo->setProperty ("move", canUndoMove());
    undo->setProperty ("stage", canUndoOnStage());
    undo->setProperty ("stageName", undoOnStageName());
    undo->setProperty ("kept", (int) book.undo.size());
    root->setProperty ("undo", var (undo));

    if (m == nullptr)
        return JSON::toString (keep, true);

    root->setProperty ("plugin", m->plugin ? m->plugin->name : String());
    root->setProperty ("loading", m->loading);
    root->setProperty ("error", m->loadError);
    root->setProperty ("loaded", m->processor() != nullptr);
    root->setProperty ("station", m->station);

    auto* amp = new DynamicObject();   // (what followPluginAmps has read)
    amp->setProperty ("nollyHead", m->nollyHead);
    amp->setProperty ("nollyCab", m->nollyCab);
    amp->setProperty ("darkglassPedal", m->darkglassPedal);
    amp->setProperty ("darkglassCab", m->darkglassCab);
    root->setProperty ("amp", var (amp));

    StringArray names (book.testWatch);

    if (auto* l = book.linksFor (*m))
        for (const auto& entry : l->byName)
            names.addIfNotAlreadyThere (entry.first);

    Array<var> list;   // (a list: parameter names are not all fit to be property names)

    for (const auto& name : names)
    {
        auto o = describeControl (controlValue (memberId, name));
        o.getDynamicObject()->setProperty ("name", name);
        o.getDynamicObject()->setProperty ("held", controlHeld (memberId, name));
        list.add (o);
    }

    root->setProperty ("controls", list);

    Array<var> lamps;

    for (const auto& lamp : pedalLamps (memberId))
        lamps.add (describeLamp (lamp));

    root->setProperty ("lamps", lamps);
    return JSON::toString (keep, true);
}

void Engine::testPedalCommand (const var& c)
{
    auto& book = pedals();
    const auto what = c["do"].toString();
    const auto id = (int) c["id"];
    const auto name = c["name"].toString();
    const auto undoName = c["undo"].toString();
    const auto value = (float) (double) c["v"];
    auto* result = new DynamicObject();
    var keep (result);
    result->setProperty ("tag", c["tag"]);
    result->setProperty ("do", what);
    auto ok = false;

    if (what == "begin")            ok = beginControl (id, name, undoName);
    else if (what == "set")         ok = setControl (id, name, value);
    else if (what == "end")         ok = endControl (id, name);
    else if (what == "cancel")      ok = cancelControl (id, name);
    else if (what == "reset")       ok = resetControl (id, name, undoName);
    else if (what == "turn")        ok = beginControl (id, name, undoName) && setControl (id, name, value) && endControl (id, name);
    else if (what == "undo")        ok = undoControl();
    else if (what == "undoStage")   ok = undoOnStage();
    else if (what == "follow")      { followPluginAmps(); followPluginPedals(); ok = true; }
    else if (what == "lamp")        { result->setProperty ("lamp", describeLamp (pedalLamp (id, name))); ok = true; }
    else if (what == "watch")       // names to report on beside the plugin's own (to see how a name it has not got reads)
    {
        book.testWatch.clear();

        if (auto* names = c["names"].getArray())
            for (const auto& n : *names)
                book.testWatch.add (n.toString());

        ok = true;
    }
    else if (what == "textValue")   // what the plugin makes of a typed value: {name, text}
    {
        auto* m = find (id);
        auto* l = m != nullptr ? book.linksFor (*m) : nullptr;

        if (auto* k = l != nullptr ? PedalBook::knownIn (*l, name) : nullptr)
        {
            const auto v = k->parameter->getValueForText (c["text"].toString());
            result->setProperty ("value", v);
            result->setProperty ("reads", k->parameter->getText (jlimit (0.0f, 1.0f, v), 24));
            ok = true;
        }
    }
    else if (what == "move")        // Stands at, to put a move on the Stage's undo list: {id, station}
    {
        if (auto* m = find (id))
            ok = setStation (*m, c["station"].toString()) == stage::Move::ok;
    }

    result->setProperty ("ok", ok);
    book.testResult = keep;
}
