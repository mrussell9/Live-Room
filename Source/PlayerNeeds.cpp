#include "PlayerNeeds.h"
#include "Studio/Studio.h"

namespace needs
{
namespace
{
const Member* playerOf (const Engine& e, const Member& m)   { return m.ownerId != 0 ? e.find (m.ownerId) : &m; }

/** Keys or drums with nothing to make their sound: without a plugin Live Room takes them as an input, and they have
    none of that either. The plugin is what to choose first (S6: one order at a time). */
bool noSoundAtAll (const Member& m)
{
    return ! m.plugin && m.inputChannel < 0 && (m.type == InstrumentType::keys || m.type == InstrumentType::drums);
}

String lowerFirst (const String& s)   { return s.substring (0, 1).toLowerCase() + s.substring (1); }

/** "Outputs 5-6", "Output 5". */
String outputs (int code)   { return Engine::outputName (code).upToFirstOccurrenceOf (" (", false, false); }
}

bool isInterface (const String& name)
{
    for (auto* word : { "MacBook", "iMac", "Mac mini", "Mac Studio", "Mac Pro", "Built-in", "Speaker", "Headphone", "AirPods", "Beats", "Display", "HDMI", "TV", "iPhone", "iPad" })
        if (name.containsIgnoreCase (word))
            return false;

    return name.isNotEmpty();
}

bool onePairOnly (const Engine& engine)
{
    int outputs = 0;

    for (auto code : engine.outputChoices())
        outputs += Engine::isStereoOutput (code) ? 0 : 1;

    return outputs == 1 || outputs == 2;
}

bool hearsMainMix (const Engine& engine, const Member& player)
{
    return player.mixIndex >= 0 && player.mixOutput < 0 && onePairOnly (engine)
        && engine.mainOutput >= 0 && engine.outputChoices().contains (engine.mainOutput);
}

Ears ears (const Engine& engine, const Member& player)
{
    if (player.mixIndex < 0)        return Ears::fine;
    if (player.mixOutput < 0)       return hearsMainMix (engine, player) ? Ears::fine : Ears::notChosen;

    const auto there = engine.outputChoices();
    return there.isEmpty() || there.contains (player.mixOutput) ? Ears::fine : Ears::noOutputs;
}

String earsWords (const Engine& engine, const Member& player)
{
    switch (ears (engine, player))
    {
        case Ears::notChosen:   return "No headphones chosen";
        case Ears::noOutputs:   return outputs (player.mixOutput) + " not connected";
        case Ears::fine:        break;
    }

    return {};
}

String earsReason (const Engine& engine, const Member& player)
{
    const auto now = ears (engine, player);

    if (now == Ears::notChosen)
        return "no headphones chosen.";

    if (now == Ears::fine)
        return {};

    auto* device = engine.deviceManager.getCurrentAudioDevice();
    const auto name = device != nullptr ? device->getName() : String();
    // (short: it stands first in the footer, beside the phones; the device that plays now is named at the footer's right)
    return lowerFirst (outputs (player.mixOutput)) + (player.mixOutput >= 0 && outputs (player.mixOutput).startsWith ("Outputs") ? " are" : " is")
         + " missing. Plug in " + (isInterface (name) ? String ("the interface that has ") + (outputs (player.mixOutput).startsWith ("Outputs") ? "them" : "it") : String ("the audio interface")) + ", or";
}

bool isDirect (const Member& m)   { return ! m.plugin && m.inputChannel >= 0; }
String soundName (const Member& m)   { return m.plugin ? m.plugin->name : isDirect (m) ? String ("Direct") : String ("No plugin"); }
const char* const directHelp = "Direct: the instrument as it comes in, with no amp or effects.";
const char* const directLine = "As it comes in, no amp or effects";

Why whatIsWrong (const Engine& engine, const Member& m)
{
    if (noSoundAtAll (m))                                     return Why::plugin;
    if (studio::Studio::notChosen (m).isNotEmpty())           return m.isInstrumentPlugin() ? Why::midiDevice : Why::input;
    if (m.plugin && m.loading)                                return Why::loading;
    if (m.plugin && m.loadError.isNotEmpty())                 return m.loadFailure == LoadFailure::missing ? Why::missing : Why::failed;
    if (m.isInstrumentPlugin() && engine.midiInputAway (m))   return Why::deviceAway;
    return Why::nothing;
}

String shortWords (const Engine& engine, const Member& m)
{
    switch (whatIsWrong (engine, m))
    {
        case Why::plugin:      return "No plugin chosen";
        case Why::input:
        case Why::midiDevice:  return studio::Studio::notChosen (m);
        case Why::loading:     return "Loading " + m.plugin->name + "...";
        case Why::failed:      return m.plugin->name + " could not be loaded";
        case Why::missing:     return m.plugin->name + " is not on this Mac";
        case Why::deviceAway:  return (m.midiInput == Member::everyMidiDevice ? String ("MIDI device") : m.midiInput) + " not connected";
        case Why::nothing:     break;
    }

    return {};
}

Take Take::now (Engine& engine, bool pretend)
{
    return { pretend || engine.studio().isRecordingBand(), pretend };
}

bool Take::has (Engine& engine, const Member& m) const
{
    return pretend ? engine.studio().wouldRecordInBandTake (m.uid) : engine.studio().isRecordingMember (m.uid);
}

String instrumentWords (const Engine& engine, const Member& m)
{
    const auto name = engine.instrumentName (m);
    return m.label.isNotEmpty() ? name : name.toLowerCase();
}

String possessive (const Engine& engine, const Member& m)
{
    const auto* player = playerOf (engine, m);

    if (player != nullptr && player->name.equalsIgnoreCase (instrumentWords (engine, m)))
        return player->name;   // (a player still called "Keys", on the keys: not "Keys's keys")

    return (player != nullptr ? player->name + "'s " : String()) + instrumentWords (engine, m);
}

bool isMany (const Engine& engine, const Member& m)
{
    // (a name of the player's own, "Tele", is one thing; so is a tablet; and a microphone is named "mic", one thing,
    // though its type is vocals: the word shown decides, "drums", "keys" and "vocals" being the plural ones)
    if (m.label.isNotEmpty() || m.source)
        return false;

    if (m.type != InstrumentType::drums && m.type != InstrumentType::keys && m.type != InstrumentType::vocals)
        return false;

    return instrumentWords (engine, m).endsWithChar ('s');
}

Array<Need> of (Engine& engine, const Member& player, const Take& take)
{
    Array<Need> found;

    for (auto* m : engine.members)
    {
        if (m == nullptr || (m->id != player.id && m->ownerId != player.id) || m->standby)
            continue;

        Need n;
        n.playerId = player.id;
        n.memberId = m->id;
        n.why = whatIsWrong (engine, *m);
        n.who = possessive (engine, *m);
        const auto are = isOrAre (engine, *m);
        const auto inIt = take.recording ? take.has (engine, *m) : engine.studio().wouldRecordInBandTake (m->uid);

        if (! inIt)
        {
            n.leftOut = true;

            if (take.recording && ! isProblem (n.why))
            {
                // (nothing is missing: it was on standby, or not here, when the take began)
                n.late = true;
                n.strong = are + " not being recorded:";
                n.rest = (are == "are" ? String ("they") : String ("it")) + " went live after the take began. The next take records " + (are == "are" ? "them." : "it.");
                found.add (n);
                continue;
            }

            if (! isProblem (n.why))
                continue;

            String choose;

            if (n.why == Why::plugin)            { choose = "Choose a plugin"; n.fix = Fix::plugin; }
            else if (n.why == Why::midiDevice)   { choose = m->type == InstrumentType::drums ? "Choose your electronic kit" : m->type == InstrumentType::keys ? "Choose your keyboard" : "Choose a MIDI device"; n.fix = Fix::input; }
            else                                 { choose = "Choose an input"; n.fix = Fix::input; }

            n.strong = take.recording ? are + " not being recorded:" : String ("will not be recorded:");
            n.rest = lowerFirst (shortWords (engine, *m)) + (take.recording ? ". Press Stop, then " + lowerFirst (choose) + "." : ".");
            n.action = take.recording ? String() : choose;
            found.add (n);
            continue;
        }

        if (n.why == Why::failed || n.why == Why::missing)
        {
            n.silent = true;
            const auto failed = n.why == Why::failed;
            // ("still kept": shown by a test for what is played over MIDI only, Tests/plugin_failed.py; not said of the others)
            const String kept = m->isInstrumentPlugin() ? " What they play is still kept." : "";
            n.strong = take.recording ? are + " silent in this take:" : String ("will be silent in the take:");
            n.rest = String (failed ? "the plugin failed to load." : "the plugin is not on this Mac.") + kept
                   + (take.recording ? String (failed ? " Press Stop, then load it again." : " Press Stop, then choose another.") : String());
            n.fix = failed ? Fix::loadAgain : Fix::plugin;
            n.action = take.recording ? String() : String (failed ? "Load it again" : "Choose another");
            found.add (n);
        }
        else if (n.why == Why::deviceAway)
        {
            n.silent = true;
            n.strong = are + " silent:";
            n.rest = shortWords (engine, *m) + ". Plug it in, and it plays again.";
            n.fix = Fix::input;
            n.action = take.recording ? String() : String ("Choose another");
            found.add (n);
        }
    }

    if (const auto hears = ears (engine, player); hears != Ears::fine)
    {
        Need n;
        n.playerId = n.memberId = player.id;
        n.headphones = true;
        n.who = player.name;
        n.strong = "hears nothing:";
        n.rest = earsReason (engine, player);
        n.action = hears == Ears::notChosen ? "Choose headphones" : "choose other headphones";
        n.fix = Fix::headphones;
        found.insert (0, n);   // (first: a player who hears nothing cannot play along, whatever else is wrong; beginner-advocate, 2026-12-17)
    }

    return found;
}

Array<Need> all (Engine& engine, int shownPlayer, const Array<int>& order, const Take& take)
{
    Array<Need> list;
    Array<int> players;

    if (auto* shown = engine.find (shownPlayer))
        list.addArray (of (engine, *shown, take));

    players.addArray (order);

    for (auto* m : engine.members)
        if (m->ownerId == 0)
            players.addIfNotAlreadyThere (m->id);

    for (const auto id : players)
        if (auto* p = id != shownPlayer ? engine.find (id) : nullptr; p != nullptr && p->ownerId == 0)
            for (auto& n : of (engine, *p, take))
                if (n.costsTheTake())
                    list.add (n);

    return list;
}

String sign (const Array<Need>& list)
{
    int count = 0;
    auto silent = false;

    for (auto& n : list)
        if (n.costsTheTake())
        {
            ++count;
            silent = silent || n.silent;
        }

    return count == 0 ? String() : String (count) + (silent ? " to fix" : " not recorded");
}

String signHelp (const Array<Need>& list, const Take& take)
{
    auto silent = false;

    for (auto& n : list)
        silent = silent || n.silent;

    return (silent ? String ("Not everyone's sound ") + (take.recording ? "is in this take." : "would be in a take. You can record anyway.")
                   : take.recording ? String ("This take does not record everyone.") : String ("A take would not record everyone. You can record anyway."))
         + String::fromUTF8 (" \xc2\xb7 ") + "Click: see who, and why";
}

Note note (Engine& engine, const Member& shown, const Take& take)
{
    if (shown.standby)
        return { possessive (engine, shown) + " " + isOrAre (engine, shown) + " on standby: nobody hears " + (isMany (engine, shown) ? "them." : "it."),
                 take.recording || engine.studio().isRecording() ? String() : String ("Make live"), shown.id };

    if (shown.hearsModule())
        return { "You hear the drum module, not " + shown.plugin->name + ".", {}, shown.id };

    return {};
}
}
