#include "FirstRun.h"
#include "Studio/Studio.h"
#include "Possessive.h"

namespace firstrun
{
namespace
{
double now()   { return Time::getMillisecondCounterHiRes(); }

Member* playerOf (Engine& e, int id)   { auto* m = e.find (id); return m != nullptr && m->ownerId == 0 ? m : nullptr; }

/** The player and their instruments, as the tab shows them: the player first, then what is attached. */
Array<Member*> groupOf (Engine& e, Member& p)
{
    Array<Member*> g;
    g.add (&p);

    for (auto* a : e.attachmentsOf (p.id))
        g.addIfNotAlreadyThere (a);

    return g;
}

bool midiPlayed (const Member& m)
{
    return ! m.hearsModule() && (m.isInstrumentPlugin() || ((m.type == InstrumentType::drums || m.type == InstrumentType::keys) && ! m.plugin && m.inputChannel < 0));
}

/** What a live instrument is heard from: the sound that has to have come in once. */
float soundOf (const Member& m)   { return midiPlayed (m) ? m.sendLevel : m.inputLevel; }

String possessive (const String& name)   { return possessiveOf (name); }

/** The loudest of the last 30 seconds, in dB (-100 before anything). */
float loudest30 (const Memory& memory, int memberId)
{
    const auto it = memory.loudest.find (memberId);

    if (it == memory.loudest.end())
        return -100.0f;

    auto most = -100.0f;

    for (auto v : it->second)
        most = jmax (most, v);

    return most;
}

String deviceWords (const Facts& f)   { return f.deviceName.isNotEmpty() ? f.deviceName : String ("The audio device"); }
}

//==============================================================================
Facts facts (Engine& engine, const String& missingDevice)
{
    Facts f;
    f.running = engine.deviceIsRunning();
    f.microphone = platform::microphoneAccess();
    f.missing = missingDevice;

    if (auto* d = engine.deviceManager.getCurrentAudioDevice())
    {
        f.deviceName = d->getName();
        f.asio = d->getTypeName().containsIgnoreCase ("ASIO");
    }

    const auto setup = engine.deviceManager.getAudioDeviceSetup();
    f.inputName = setup.inputDeviceName;
    f.outputName = setup.outputDeviceName;

    if (f.running)
    {
        auto inUse = false;

        for (auto& d : engine.listedDevices())
            if (d.inUse)
            {
                inUse = true;
                f.isInterface = d.isInterface;

                if (d.ownSound)
                    f.deviceName = d.outputName;   // (as the footer says it: "MacBook Pro Speakers")
            }

        // (architect, 2026-12-24: currentDeviceIsInterface is false when input and output are two different devices, and
        //  no row of the plain list is in use: that is not "no interface", it is a choice to make under More)
        f.split = ! inUse && f.inputName.isNotEmpty() && f.outputName.isNotEmpty() && f.inputName != f.outputName;
    }

    return f;
}

//==============================================================================
int litInput (Engine& engine)
{
    auto& studio = engine.studio();
    const auto inputs = engine.inputChannelNames().size();
    auto best = -1;
    auto most = soundFloor;

    for (int i = 0; i < inputs; ++i)
    {
        const auto level = studio.inputLevel (i);   // (asking meters every input for two seconds: U1, docs/realtime-rules.md 3.12)
        auto taken = false;

        for (auto* m : engine.members)
            if (! m->standby && (m->inputChannel == i || (m->takesPair() && m->inputRight == i)))
                taken = true;

        if (! taken && level > most)
            most = level, best = i;
    }

    return best;
}

//==============================================================================
void observe (Engine& engine, Memory& memory, const Array<int>& order)
{
    const auto t = now();
    const auto second = (int) (Time::currentTimeMillis() / 1000) % 30;

    for (auto id : order)
        if (auto* p = playerOf (engine, id))
            for (auto* m : groupOf (engine, *p))
            {
                if (m->standby)
                    continue;

                const auto level = soundOf (*m);
                const auto chosen = studio::Studio::notChosen (*m).isEmpty();

                if (chosen && level > soundFloor && memory.soundSeen.insert (m->id).second)
                    memory.firstSound[m->id] = t;

                if (chosen && ! memory.chosenSince.count (m->id))
                    memory.chosenSince[m->id] = t;
                else if (! chosen)
                    memory.chosenSince.erase (m->id);

                // the loudest of each second of the last 30 (spec 4.3a's "too quiet"); a second not yet heard is -100
                auto& row = memory.loudest[m->id];

                if (! memory.loudestSecond.count (m->id))
                    row.fill (-100.0f);

                if (memory.loudestSecond[m->id] != second)
                {
                    row[(size_t) second] = -100.0f;
                    memory.loudestSecond[m->id] = second;
                }

                row[(size_t) second] = jmax (row[(size_t) second], Decibels::gainToDecibels (level, -100.0f));
            }

    // Play back ticks after two seconds of playing since a take exists
    auto& studio = engine.studio();
    const auto playing = (studio.isPlaying() || engine.transport.playing.load()) && ! studio.isRecording();

    if (playing && studio.bandTakeCount() > 0)
    {
        if (memory.playingSince <= 0.0)
            memory.playingSince = t;
        else if (t - memory.playingSince >= 2000.0)
            memory.playedBack = true;
    }
    else
    {
        memory.playingSince = 0.0;
    }
}

//==============================================================================
void setTarget (Step& s, Ring target, const String& sides, const String& word)
{
    if (! s.hops.empty() && s.hops.back().ring == s.ring && s.ring != Ring::none)
        s.hops.pop_back();

    s.ring = target;
    s.hops.push_back ({ target, {}, word, sides });
}

void addHop (Step& s, Ring ring, const String& line, const String& word, const String& sides)
{
    const auto hasTarget = ! s.hops.empty() && s.hops.back().ring == s.ring && s.ring != Ring::none;
    s.hops.insert (hasTarget ? s.hops.end() - 1 : s.hops.end(), Hop { ring, line, word, sides });
}

namespace
{
String thisComputer()
{
   #if JUCE_MAC
    return "this Mac";
   #else
    return "this computer";
   #endif
}

Step interfaceStep (Engine& engine, const Memory& memory, const Facts& f)
{
    Step s;
    s.kind = Kind::interface;
    s.rail = "Interface";
    setTarget (s, Ring::audioReadout, "above,left");   // (the footer's read-out: where the interface's name lives every day after)
    s.title = "Your audio interface";
    using MA = platform::MicrophoneAccess;
    ignoreUnused (engine);

    if (f.microphone == MA::refused)   // (its fix is in macOS: nothing in the window to point at, B7)
    {
        s.state = State::blocked;
        s.title = "The Mac is not letting Live Room hear the inputs";
        // (spec 4.1 and plan G10, point 5: the restart sentence stays until the owner has tried it by hand)
        s.line = String::fromUTF8 ("macOS calls every input 'the microphone', guitars too. Open System Settings \xe2\x80\xba Privacy & Security \xe2\x80\xba Microphone and turn on Live Room. Then quit Live Room and open it again.");
        s.buttons = { { "Open Microphone settings", Action::microphoneSettings } };
        s.hops.clear();
        setTarget (s, Ring::railEntry, "above");
        s.helpLine = "Turn on Live Room under Microphone in System Settings, then quit Live Room and open it again.";
        return s;
    }

    if (f.microphone == MA::notAsked)
    {
        s.state = State::blocked;
        s.title = "The Mac will ask about the microphone";
        s.line = "The Mac will ask whether Live Room may use the microphone. macOS calls every input 'the microphone', guitars too: choose Allow.";
        s.buttons = { { "Open Microphone settings", Action::microphoneSettings } };
        s.hops.clear();
        setTarget (s, Ring::railEntry, "above");
        s.helpLine = "When the Mac asks about the microphone, choose Allow.";
        return s;
    }

    if (! f.running)
    {
        s.state = State::blocked;
        s.title = f.missing.isNotEmpty() ? f.missing.upToFirstOccurrenceOf (" is not", false, false) + " is not connected" : String ("No audio interface is connected");
        s.line = "Plug it into " + thisComputer() + " by USB and switch it on: sound comes back by itself. Or click the name below to choose another.";
        s.helpLine = "Plug in the audio interface, or click its name at the bottom right.";
        return s;
    }

    if (f.split)
    {
        s.state = State::blocked;
        s.title = "Sound comes in and goes out through two devices";
        s.line = "Click the name below, then More, to choose one for both.";
        s.helpLine = "Click the device's name at the bottom right, then More, to choose one for both.";
        return s;
    }

   #if JUCE_WINDOWS
    if (! f.asio)
    {
        s.state = memory.withoutInterface ? State::notNeeded : State::blocked;
        s.title = "Choose the interface's own driver";
        s.line = "Click the name below, then choose the interface's own driver (its name ends in ASIO). Windows Audio works too, with more delay.";
        s.buttons = { { memory.withoutInterface ? "Next" : "Carry on without one", memory.withoutInterface ? Action::next : Action::carryOn } };
        s.mayLeave = memory.withoutInterface;
        s.helpLine = memory.withoutInterface ? String() : String ("Plug in the audio interface, or click its name at the bottom right.");
        return s;
    }
   #endif

    if (! f.isInterface)
    {
        if (memory.withoutInterface)
        {
            s.state = State::notNeeded;
            s.title = "Carrying on without an audio interface";
            s.line = "Sound is going through " + deviceWords (f) + ". It works, with more delay. To choose an interface later, click the name below.";
            s.buttons = { { "Next", Action::next } };
            s.mayLeave = true;
            return s;
        }

        s.state = State::blocked;
        s.title = "No audio interface found";
        s.line = "Sound is going through " + deviceWords (f) + ". Plug the interface into " + thisComputer() + " by USB and switch it on: the guide moves on by itself. Or click the name below to choose it.";
        s.helpLine = "Plug in the audio interface, or click its name at the bottom right.";
        s.buttons = { { "Carry on without one", Action::carryOn } };
        s.intro = true;   // (B6: first in the middle of the empty page, then on the read-out)
        return s;
    }

    s.state = State::done;
    s.line = deviceWords (f) + " connected. Everyone's instruments and headphones plug into it. To choose another, click the name below.";
    s.buttons = { { "Next", Action::next } };
    return s;
}

/** The Band step and the Players entry before anyone is added: the big Add player (or + Add player), then its tiles. */
void addPlayerTrail (Step& s, Ring first, const String& firstLine, const String& firstSides)
{
    addHop (s, first, firstLine, {}, firstSides);
    setTarget (s, Ring::tiles, "right,below");
    s.line = "Click what this person plays. Their tab opens, ready to plug in.";
}

Step bandStep (Engine& engine, const Memory& memory, const Array<int>& order, bool interfaceOk, const Facts& f)
{
    Step s;
    s.kind = Kind::band;
    const auto n = engine.playerCount();
    s.rail = n > 0 ? String::fromUTF8 ("Band \xc2\xb7 ") + String (n) : String ("Band");

    if (n == 0)
    {
        s.state = State::toDo;
        s.title = "Add everyone who is playing";
        addPlayerTrail (s, Ring::addPlayerBand, "Click Add player, then what the first person plays. One at a time: you can add more later.", "below,right");
        s.helpLine = "Click Add player: then choose what the first person plays.";

        if (interfaceOk)   // (E2: the interface was found and ticked without being seen: review 6)
            s.extra = "Your " + deviceWords (f) + " is connected: its name is at the bottom right.";

        return s;
    }

    StringArray names;

    for (auto id : order)
        if (auto* p = playerOf (engine, id))
            names.add (p->name);

    const auto who = names.size() == 1 ? names[0] + " is"
                   : names.size() <= 3 ? names.joinIntoString (", ", 0, names.size() - 1) + " and " + names[names.size() - 1] + " are"
                                       : String (names.size()) + " players are";
    s.state = memory.bandConfirmed ? State::done : State::toDo;
    s.title = who + " in the band. Anyone else?";
    addPlayerTrail (s, Ring::addPlayerTab, "Click + Add player for the next person, or carry on if that is everyone.", "below,left");
    s.playerId = order.isEmpty() ? 0 : order.getLast();   // (the newest: Give them a name...)
    s.buttons = { { "Give them a name...", Action::giveName }, { "That's everyone", Action::thatsEveryone } };
    return s;
}

/** The middle light's name, from what the chain holds (spec 4.3c, A9). */
String middleLightOf (Engine& engine, const Member& m)
{
    if (m.plugin && m.plugin->isInstrument)   return "Through " + m.plugin->name;
    if (m.plugin)                             return "Through the amp";
    if (engine.effectsHeard (m) && ! m.effects.empty())   return "Through the effects";
    return "Plain sound";   // (as DI's "plain electric": the instrument as it comes in, nothing on it)
}

/** The instrument as its player's tab names it, in a sentence: "electric guitar", "bass", or the player's own name for it. */
String fullWords (const Engine& engine, const Member& m)
{
    const auto what = needs::instrumentWords (engine, m);

    if (m.label.isNotEmpty() || m.source || m.type != InstrumentType::guitar)
        return what;

    return what.replace ("electric", "electric guitar").replace ("acoustic", "acoustic guitar");
}

/** Sound comes in through the Mac's own microphone (no interface): no GAIN, INST or CLIP on any hardware. */
bool macOwnSound (const Facts& f)   { return f.running && ! f.isInterface && ! f.split; }

/** "input 3", as the interface's front names it (a second device's inputs, or a pair: "that input"). */
String inputWords (const Member& m)
{
    return m.inputChannel >= 0 && m.inputChannel < Engine::secondInputBase ? "input " + String (m.inputChannel + 1) : String ("that input");
}

/** The too-loud line (B8): the GAIN knob of that input; on the Mac's own microphone, how far away (no knob to turn). */
String tooLoudWords (const Facts& f, const Member& m)
{
    return macOwnSound (f) ? String ("Play softer or move further from the Mac, then click CLIP to clear it.")
                           : "Turn " + inputWords (m) + "'s GAIN knob down a little, then click CLIP to clear it. If it lights again, turn down a little more.";
}

/** A player's step: the first part not done, in order (spec 4.3). */
Step playerStep (Engine& engine, const Memory& memory, Member& p, bool firstPlayer, const Facts& f, int playersTotal)
{
    Step s;
    s.kind = Kind::player;
    s.playerId = p.id;
    s.rail = p.name;
    const auto name = p.name;
    const auto t = now();

    // the trail's first hop from anywhere: the player's tab (B4)
    const auto tabHop = [&] { addHop (s, Ring::playerTab, "Click " + possessive (name) + " tab.", possessive (name) + " tab", "below,right,left"); };
    const auto inputHop = [&] (bool midi)
    {
        addHop (s, Ring::inputBlock, midi ? String ("Click INPUT: it shows where the kit is played from.") : String ("Click INPUT: it shows the interface's inputs."), "Input", "right,below");
    };

    struct PartState { Part part; int memberId; State state; String word; };
    std::vector<PartState> parts;

    // a. plug in, one per live instrument (standby ones are not asked about)
    for (auto* m : groupOf (engine, p))
    {
        if (m->standby)
            continue;

        const auto chosen = studio::Studio::notChosen (*m).isEmpty();
        const auto why = needs::whatIsWrong (engine, *m);
        const auto soundOk = ! midiPlayed (*m) || ! needs::isProblem (why) || why == needs::Why::input || why == needs::Why::midiDevice;
        const auto done = chosen && soundOk && why != needs::Why::loading && memory.soundSeen.count (m->id) > 0;
        parts.push_back ({ Part::plugIn, m->id, done ? State::done : State::toDo, "plug in" + String (groupOf (engine, p).size() > 1 ? " the " + needs::instrumentWords (engine, *m) : String()) });
    }

    // b. headphones
    const auto ears = needs::ears (engine, p);
    const auto headphonesState = p.mixIndex < 0 || needs::hearsMainMix (engine, p) ? State::notNeeded : ears == needs::Ears::fine ? State::done : State::toDo;
    parts.push_back ({ Part::headphones, 0, headphonesState, "headphones" });

    // c. hear yourself
    parts.push_back ({ Part::hear, 0, memory.heard.count (p.id) ? State::done : State::toDo, "hear yourself" });

    // which is shown: the one held a moment after it ticked, else the first not done
    const PartState* shown = nullptr;

    if (memory.holdMember != 0)
        for (auto& ps : parts)
            if (ps.part == Part::plugIn && ps.memberId == memory.holdMember)
                shown = &ps;

    s.partHeld = shown != nullptr;

    if (shown == nullptr)
        for (auto& ps : parts)
            if (ps.state == State::toDo)
            {
                shown = &ps;
                break;
            }

    StringArray partWords, undone;

    for (auto& ps : parts)
    {
        partWords.add (ps.word + (ps.state == State::done ? String::fromUTF8 (" \xe2\x9c\x93") : ps.state == State::notNeeded ? String (" (not needed)") : String()));

        if (ps.state == State::toDo)
            undone.add (ps.part == Part::headphones ? possessive (name) + " headphones" : ps.part == Part::hear ? name + " hearing themselves" : possessive (name) + " " + needs::instrumentWords (engine, *engine.find (ps.memberId)));
    }

    s.railHelp = name + ": " + partWords.joinIntoString (", ") + ". Click to see it.";
    s.undoneWords = undone.joinIntoString (", ");

    if (shown == nullptr)
    {
        s.state = State::done;
        s.title = name + " is set up";
        s.line = "Plugged in, headphones chosen, and " + name + " can hear themselves.";
        tabHop();
        setTarget (s, Ring::playerTab, "below,right,left");
        s.buttons = { { "Next", Action::next } };
        return s;
    }

    s.state = State::toDo;
    s.part = shown->part;
    s.memberId = shown->memberId;

    if (s.part == Part::plugIn)
    {
        auto& m = *engine.find (s.memberId);
        const auto chosen = studio::Studio::notChosen (m).isEmpty();
        const auto why = needs::whatIsWrong (engine, m);
        tabHop();

        if (midiPlayed (m))
        {
            const auto kit = m.type == InstrumentType::drums;

            if (! chosen)
            {
                s.title = name + (kit ? ": connect the kit" : ": connect the keyboard");
                s.line = kit ? String ("Connect the kit's module to this Mac by USB, or with a MIDI cable from the module's MIDI OUT to the interface's MIDI IN. Then hit a pad.")
                             : String ("Connect the keyboard to this Mac by USB, or with a MIDI cable from its MIDI OUT to the interface's MIDI IN. Then play a key.");
                inputHop (true);
                setTarget (s, Ring::playedFrom, "right,below", "Played from");
                return s;
            }

            if (why == needs::Why::plugin || why == needs::Why::loading || why == needs::Why::failed || why == needs::Why::missing)
            {
                s.title = name + (kit ? ": choose the kit's sound" : ": choose the keyboard's sound");
                s.line = kit ? String ("The kit makes no sound until a drum plugin plays it. Click one.") : String ("The keyboard makes no sound until a plugin plays it. Click one.");
                addHop (s, Ring::soundBlock, "Click PLUGIN: it shows the plugins to choose from.", "Plugin", "right,below");
                setTarget (s, Ring::pluginList, "right,below", "The list");

                if (why == needs::Why::failed || why == needs::Why::missing)
                {
                    s.state = State::blocked;
                    s.line = needs::shortWords (engine, m) + ".";
                    s.hops.clear();
                    tabHop();
                    setTarget (s, Ring::soundBlock, "right");
                    s.buttons = { { "Load it again", Action::fix } };
                }
                else if (why != needs::Why::loading && ! engine.isScanning() && kit && engine.pluginChoices (InstrumentType::drums).isEmpty())
                {
                    s.state = State::blocked;
                    s.line = "No drum plugin is on this Mac. Click Advanced, then Kit module's own sound, and plug the module's outputs into two inputs side by side.";
                    s.hops.clear();
                    tabHop();
                    setTarget (s, Ring::advanced, "below,left", "Advanced");   // (a pop-up menu cannot carry a ring: the trail ends here, B4)
                }

                return s;
            }

            s.title = name + (kit ? ": hit a pad" : ": play a key");
            s.line = kit ? String ("Hit a pad: the INPUT block shows the notes arriving.") : String ("Play a key: the INPUT block shows the notes arriving.");
            s.reading = Reading::notes;
            setTarget (s, Ring::inputBlock, "right,below", "Input");
            return s;
        }

        s.title = name + ": plug in the " + fullWords (engine, m);
        const auto ownMic = macOwnSound (f);

        if (ownMic && firstPlayer)
            s.extra = "Put headphones on first: with the Mac's speakers on, its microphone squeals.";

        inputHop (false);

        if (! chosen)
        {
            s.line = "Everyone else, stop playing for a moment. " + name + ", play: the socket that lights up is yours. Click it.";

            if (ownMic)   // (no interface: the Mac's microphone is input 1, and nothing is plugged in)
            {
                s.title = name + ": play near the Mac";
                s.line = "Without an interface, Live Room hears you through the Mac's own microphone. Play close to the Mac, then click input 1.";
            }

            if ((m.type == InstrumentType::guitar || m.type == InstrumentType::bass) && ! ownMic)
                s.extra = "A guitar or bass goes in an input with an INST button: press it in.";

            s.wantsLitInput = true;   // (the guide asks which input lights, only while this is shown: architect, realtime-rules 3.17 (a))
            setTarget (s, Ring::inputSockets, "below,right,above,left", "The socket");

            if (f.inputName.isEmpty() && f.running)
                s.line = deviceWords (f) + " has no inputs. Choose the audio interface first: click its name at the bottom right.";

            return s;
        }

        s.reading = Reading::inputMeter;
        setTarget (s, Ring::meter, "above,right", "The meter");

        const auto loud30 = loudest30 (memory, m.id);
        const auto heardFor = memory.firstSound.count (m.id) ? t - memory.firstSound.at (m.id) : 0.0;

        if (m.inputClipped)
        {
            s.title = "Too loud";
            s.line = tooLoudWords (f, m);

            if (! ownMic)
                setTarget (s, Ring::clip, "above,right,left", "Clip");
        }
        else if (memory.soundSeen.count (m.id) && heardFor > 5000.0 && loud30 < -18.0f)
        {
            s.title = "Too quiet";
            s.line = ownMic ? String ("Play louder or move closer to the Mac, until your hardest playing reaches AIM.")
                            : "Turn " + inputWords (m) + "'s GAIN knob up until your hardest playing reaches AIM.";
            setTarget (s, Ring::aim, "above,below", "Aim");
        }
        else if (memory.soundSeen.count (m.id))
        {
            s.line = "Sound is coming in.";
        }
        else
        {
            s.line = "Play something: the bar should move.";

            if (m.type == InstrumentType::vocals && ! m.source && memory.chosenSince.count (m.id) && t - memory.chosenSince.at (m.id) > 10000.0)
                s.extra = "A microphone often needs 48V switched on at the interface (a button marked 48V or Phantom).";
        }

        if (s.partHeld)
        {
            s.tickWord = "coming in";
            s.buttons = { { "Next", Action::next } };   // (too loud or too quiet: put right, or carry on)
            s.mayLeave = true;
        }

        return s;
    }

    if (s.part == Part::headphones)
    {
        s.title = name + ": headphones";
        s.line = "Find the headphone socket " + name + " will use: the interface's PHONES socket, or a headphone amp plugged into its outputs. Then click the outputs that socket plays.";
        s.width = 340;
        tabHop();
        addHop (s, Ring::outputBlock, "Click " + possessive (name).toUpperCase() + " OUTPUT: it shows where the headphones plug in.", "Output", "right,below");
        setTarget (s, Ring::outputSockets, "below,above,right,left", "The outputs");

        if (ears == needs::Ears::noOutputs)
            s.line = needs::earsWords (engine, p) + ": they are not on the audio device in use. Click the outputs " + possessive (name) + " headphone socket plays.";

        // the arithmetic (plan 4.3): no free pair left
        auto freePairs = 0, outputs = 0;

        for (auto code : engine.outputChoices())
        {
            if (! Engine::isStereoOutput (code))
            {
                ++outputs;
                continue;
            }

            const auto a = Engine::firstChannelOf (code);
            const auto overlaps = [a] (int other) { return other >= 0 && Engine::firstChannelOf (other) <= a + 1 && Engine::firstChannelOf (other) + (Engine::isStereoOutput (other) ? 1 : 0) >= a; };
            auto taken = overlaps (engine.mainOutput);

            for (auto* other : engine.members)
                taken = taken || (other->ownerId == 0 && other->mixIndex >= 0 && overlaps (other->mixOutput));

            freePairs += taken ? 0 : 1;
        }

        if (freePairs == 0 && outputs > 2)
        {
            s.line = "This interface has " + String (outputs) + " outputs, and every pair is taken. " + name + " can share someone's pair, or take one output (the same sound in both ears).";
            s.buttons = { { "Next", Action::next } };   // (sharing is a fine answer)
            s.mayLeave = true;
        }
        else if (playersTotal >= 3)
        {
            s.extra = "More players than headphone sockets? A headphone amp plugged into free outputs gives each player their own.";
        }

        return s;
    }

    // c. hear yourself
    s.title = name + ": can you hear yourself?";
    s.line = "Put the headphones on and play. Turn the headphone knob up slowly.";
    tabHop();
    setTarget (s, Ring::outputBlock, "right,above", "Output");
    s.reading = Reading::lights;

    const auto onePair = needs::hearsMainMix (engine, p);   // (no mix of their own: everyone hears the Main mix)
    s.lastIsMain = onePair || p.mixIndex < 0;
    s.lastLight = s.lastIsMain ? (macOwnSound (f) ? String ("Out of this Mac") : String ("To the speakers")) : "To " + possessive (name) + " headphones";

    if (onePair)   // (spec 4.3b's one-pair sentence, here since the headphones part is not asked: split so neither row is cut)
    {
        s.line = "Everyone hears the Main mix through " + deviceWords (f) + ". Put the headphones on and play.";
        s.extra = "An audio interface with more outputs gives each player a mix of their own.";
    }

    const Member* first = nullptr;

    for (auto* m : groupOf (engine, p))
        if (! m->standby)
        {
            first = m;
            s.memberId = m->id;
            s.middleLight = middleLightOf (engine, *m);
            s.tooLoud = m->inputClipped && ! midiPlayed (*m);
            break;
        }

    s.buttons = { { "Not yet", Action::notYet }, { "Yes, I hear it", Action::heard, true } };

    if (s.tooLoud && first != nullptr)   // (the clip mark is on: that first, the trail via INPUT to CLIP: should-fix 7, B8)
    {
        s.title = "Too loud";
        s.line = tooLoudWords (f, *first);
        s.extra = {};
        inputHop (false);
        setTarget (s, macOwnSound (f) ? Ring::meter : Ring::clip, "above,right,left", "Clip");
        s.buttons = { { "Yes, I hear it", Action::heard, true } };
    }

    // "Not yet": first what the engine can see, only those that apply, each with its control; then what it cannot
    for (auto* m : groupOf (engine, p))
    {
        if (m->standby)
            continue;

        const auto what = needs::instrumentWords (engine, *m);

        if (m->muted)
            s.causes.push_back ({ "Muted for everyone:", " nobody hears the " + what + ".", true, Ring::muteNode, m->id });

        if (p.mixIndex >= 0 && engine.sendMuted (p, m->id))
            s.causes.push_back ({ "Muted in this mix:", " " + name + " does not hear the " + what + ".", true, Ring::mixMute, m->id });

        if (const auto why = needs::whatIsWrong (engine, *m); why == needs::Why::failed || why == needs::Why::missing)
            s.causes.push_back ({ needs::shortWords (engine, *m), ".", true, Ring::soundBlock, m->id });
    }

    if (p.mixIndex >= 0 && p.mixLevelDb < -40.0f)   // (review 9)
        s.causes.push_back ({ "Mix level at the bottom:", " " + possessive (name) + " mix is turned all the way down.", true, Ring::mixFader, p.id });

    if (ears == needs::Ears::noOutputs)
        s.causes.push_back ({ needs::earsWords (engine, p), ".", true, Ring::outputSockets, p.id });

    const auto pair = p.mixOutput >= 0 ? Engine::outputName (p.mixOutput).fromFirstOccurrenceOf ("Outputs ", false, true).upToFirstOccurrenceOf (" (", false, false) : String();

    if (s.lastIsMain && macOwnSound (f))   // (the Mac's own outputs: no headphone amp, no outputs chosen)
    {
        s.causes.push_back ({ {}, "Check the headphones are plugged into this Mac (or turn the Mac's volume up)." });
    }
    else if (s.lastIsMain)                 // (an interface with one pair: its PHONES socket plays the Main mix)
    {
        s.causes.push_back ({ {}, "The headphone knob may be turned down (on the interface or the headphone amp)." });
        s.causes.push_back ({ {}, "Check the headphones are plugged into " + deviceWords (f) + "'s PHONES socket." });
    }
    else
    {
        s.causes.push_back ({ {}, "The headphone knob may be turned down (on the interface or the headphone amp)." });
        s.causes.push_back ({ {}, "Check the headphones are in the socket that plays the outputs " + name + " chose" + (pair.isNotEmpty() ? " (" + pair + ")." : String (".")) });
    }
    s.causes.push_back ({ {}, "Press K, then Space: you should hear a click. Press Space again to stop.", false, Ring::none, 0, true });
    return s;
}

Step recordStep (Engine& engine, const Memory&)
{
    Step s;
    s.kind = Kind::record;
    s.rail = "Record";
    auto& studio = engine.studio();
    setTarget (s, Ring::recordTake, "below,left");

    if (studio.isRecordingBand() || studio.isRecording() || studio.isCountingIn())
    {
        s.recording = true;
        s.state = State::toDo;
        const auto take = studio.recordingTakeName();
        s.title = "Recording " + (take.isNotEmpty() ? take.substring (0, 1).toLowerCase() + take.substring (1) : String ("a take"));
        s.line = "Play the song. Press Stop when you are done (or Space).";
        setTarget (s, Ring::play, "below,left");   // (Stop is the Play button while recording; the clock beside it is the top bar's)
        return s;
    }

    const auto takes = studio.bandTakeCount();
    auto anyone = false;

    for (auto* m : engine.members)
        anyone = anyone || (! m->standby && studio.wouldRecordInBandTake (m->uid));

    const auto target = studio.recordTarget();
    StringArray left;

    for (auto& l : target.leftOut)
        left.add (l.name + " (" + l.why.toLowerCase() + ")");

    s.title = "Record a take";

    if (takes > 0)
    {
        s.state = State::done;
        s.line = "Take " + String (takes) + " kept.";
        s.buttons = { { "Next", Action::next } };
        return s;
    }

    if (engine.playerCount() == 0)
    {
        s.state = State::toDo;
        s.line = "Add the band first: then one press of Record take records everyone.";
        return s;
    }

    // the orange sign beside Record take says what would be left out: the caption points at it (else at Record take)
    const auto onSign = [&s]
    {
        addHop (s, Ring::recordTake, s.line, {}, "below,left");
        setTarget (s, Ring::fixSign, "below,left");
    };

    if (! anyone)
    {
        s.state = State::blocked;
        s.title = "Nothing can be recorded yet";
        s.line = engine.members.isEmpty() ? String ("There is nobody in the band to record.")
                                          : left.isEmpty() ? String ("Every instrument is on standby.")
                                                           : left.joinIntoString (", ") + ".";
        s.buttons = { { "Fix", Action::fix, true } };
        onSign();
        return s;
    }

    const auto bars = studio.countInBars();
    s.line = bars == 0 ? String ("When everyone is ready, press Record take (or R). Recording starts at once: start playing after the press, and press Stop when the song ends.")
                       : "When everyone is ready, press Record take (or R). You hear " + String (bars) + (bars == 1 ? " bar" : " bars") + " of clicks first, then play. Press Stop when the song ends.";

    if (bars > 0 && ! engine.transport.clickOn.load())
        s.extra = "The click stops after the count-in: press K to keep it going.";

    if (! left.isEmpty())
    {
        s.line = "A take now would leave out " + left.joinIntoString (", ") + ". Record anyway, or fix it first.";
        s.extra = {};
        s.buttons = { { "Fix", Action::fix, true } };
        onSign();
    }

    return s;
}

Step playBackStep (Engine& engine, const Memory& memory)
{
    Step s;
    s.kind = Kind::playBack;
    s.rail = "Play back";
    setTarget (s, Ring::play, "below");
    auto& studio = engine.studio();
    const auto takes = studio.bandTakeCount();
    const auto playing = (studio.isPlaying() || engine.transport.playing.load()) && ! studio.isRecording();
    const auto take = "Take " + String (jmax (1, takes));

    if (memory.playedBack)   // (it points to where takes live: the Studio tab, B8)
    {
        s.state = State::done;
        s.title = playing ? take + " is playing" : take + " played back";
        s.line = "Every take is kept in the Studio, to edit and mix later. Click Studio to see it, or carry on.";
        setTarget (s, Ring::studioTab, "below,right");
        s.buttons = { { "Next", Action::next } };
        return s;
    }

    s.state = State::toDo;
    s.title = "Play it back";

    if (takes == 0)
    {
        s.line = "Record a take first, then press Play to hear it.";
        return s;
    }

    if (playing)
    {
        s.title = take + " is playing";
        s.line = "Every take is kept in the Studio, to edit and mix later.";
        return s;
    }

    s.line = take + " kept. Press Play to hear it (or Space).";
    return s;
}

Step phonesStep (const Memory& memory, int phones)
{
    Step s;
    s.kind = Kind::phones;
    s.rail = "Phone app";
    setTarget (s, Ring::phones, "above");
    s.state = phones > 0 ? State::done : memory.phonesNotNow ? State::notNeeded : State::toDo;   // (Not now: "–", not a tick)
    s.title = "Control it from your phone";
    s.readingText = phones == 0 ? String ("No phones connected") : phones == 1 ? String ("1 phone connected") : String (phones) + " phones connected";
    s.line = "Each player can set their own headphone mix and sound from their phone. For the code, click '" + s.readingText + "' below.";
    s.buttons = { { "Not now", Action::notNow } };
    s.mayLeave = true;

    if (s.state != State::toDo)
        s.buttons = { { "Next", Action::next } };

    return s;
}
}

std::vector<Step> steps (Engine& engine, const Memory& memory, const Facts& f, const Array<int>& order, int phones)
{
    std::vector<Step> all;
    all.push_back (interfaceStep (engine, memory, f));
    const auto interfaceOk = all.back().state == State::done;
    all.push_back (bandStep (engine, memory, order, interfaceOk, f));

    auto first = true;
    const auto total = engine.playerCount();

    if (total == 0)   // (before any player: one entry, Players, that becomes one per player as they are added: spec 2.1)
    {
        Step s;
        s.kind = Kind::player;
        s.rail = "Players";
        s.title = "Each player: plug in, headphones, hear yourself";
        addPlayerTrail (s, Ring::addPlayerBand, "Add a player first: click Add player. Then each one is set up here, one at a time.", "below,right");
        s.helpLine = "Click Add player: then choose what the first person plays.";
        s.railHelp = "Each player in turn: plug in, headphones, hear yourself. Add a player first.";
        all.push_back (s);
    }

    for (auto id : order)
        if (auto* p = playerOf (engine, id))
        {
            all.push_back (playerStep (engine, memory, *p, first, f, total));
            first = false;
        }

    all.push_back (recordStep (engine, memory));

    // (Record is amber only once the players before it are done: before that, nothing recordable is the players' own to-do)
    for (auto& s : all)
        if (s.kind == Kind::player && (s.state == State::toDo || s.state == State::blocked) && all.back().state == State::blocked)
            all.back().state = State::toDo;
    all.push_back (playBackStep (engine, memory));

    // (the phones' count; StageTabs::phonesSeen is Remote::phonesSeen: a phone counts from its first poll of /state)
    all.push_back (phonesStep (memory, phones));
    return all;
}

/** A clip mark still lit when the guide ends: whose, so the finished line says what to do instead of "set up". */
static const Member* clippedPlayer (Engine& engine)
{
    for (auto* m : engine.members)
        if (! m->standby && m->inputClipped && ! midiPlayed (*m))
            return m;

    return nullptr;
}

String finishedLine (Engine& engine, const Facts& f)
{
    if (clippedPlayer (engine) == nullptr)
        return {};

    return macOwnSound (f) ? String ("Play softer or move further from the Mac, then click CLIP on that player's INPUT to clear it.")
                           : String ("Turn that input's GAIN knob down a little, then click CLIP on that player's INPUT to clear it.");
}

String finishedTitle (Engine& engine, const std::vector<Step>& all)
{
    if (auto* m = clippedPlayer (engine))
    {
        auto* p = m->ownerId != 0 ? engine.find (m->ownerId) : m;
        return "Almost: " + possessive (p != nullptr ? p->name : m->name) + " " + fullWords (engine, *m) + " is too loud.";
    }

    StringArray left;

    for (auto& s : all)
        if (s.state == State::toDo || s.state == State::blocked)
        {
            if (s.kind == Kind::phones)
                continue;   // (optional)

            left.add (s.kind == Kind::player ? s.undoneWords : s.kind == Kind::interface ? String ("the audio interface") : s.kind == Kind::band ? String ("the band")
                    : s.kind == Kind::record ? String ("a first take") : String ("playing it back"));
        }

    return left.isEmpty() ? String ("The band is set up.") : "The band is set up, except " + left.joinIntoString (", ") + ".";
}

//==============================================================================
String kindWord (Kind k)
{
    switch (k)
    {
        case Kind::interface: return "interface";
        case Kind::band:      return "band";
        case Kind::player:    return "player";
        case Kind::record:    return "record";
        case Kind::playBack:  return "playBack";
        case Kind::phones:    return "phones";
    }

    return {};
}

String stateWord (State s)   { return s == State::done ? "done" : s == State::toDo ? "toDo" : s == State::blocked ? "blocked" : "notNeeded"; }
String partWord (Part p)     { return p == Part::plugIn ? "plugIn" : p == Part::sound ? "sound" : p == Part::headphones ? "headphones" : p == Part::hear ? "hear" : ""; }

String ringWord (Ring r)
{
    static const char* const names[] { "none", "audioReadout", "addPlayerBand", "addPlayerTab", "playerTab", "inputBlock", "inputSockets", "playedFrom", "soundBlock", "advanced",
                                       "outputBlock", "outputSockets", "muteNode", "click", "recordTake", "play", "phones",
                                       "meter", "clip", "aim", "tiles", "pluginList", "mixMute", "mixFader", "fixSign", "studioTab", "stageTab", "phonesCode", "audioList", "railEntry" };
    return names[(int) r];
}

String actionWord (Action a)
{
    static const char* const names[] { "none", "next", "back", "skip", "keepGoing", "confirmSkip", "showMe", "addPlayer", "giveName", "thatsEveryone", "chooseInterface", "audioSettingsMore",
                                       "carryOn", "microphoneSettings", "notYet", "heard", "openStudio", "notNow", "showCode", "done", "fix", "hide", "closeList", "backToList" };
    return names[(int) a];
}
}
