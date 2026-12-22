#include "Remote.h"
#include "BinaryData.h"
#include "Presets.h"
#include "PluginParameters.h"
#include "SuperiorState.h"
#include "DrumNotes.h"
#include "Amp.h"
#include "Studio/Studio.h"
#include <csignal>
#if JUCE_WINDOWS
 #include "Platform.h"   // (SHA-256 is asked of platform:: there. Windows has no SIGPIPE; Bonjour and the two socket calls
                         //  below are left out until the plan's steps W4 and W10: docs/windows-port-plan.md 2.2)
#else
#include <CommonCrypto/CommonDigest.h>
#include <sys/socket.h>
#include <dns_sd.h>
#include <arpa/inet.h>
#endif

namespace
{
constexpr int firstPort = 8750, portsToTry = 10;
constexpr int roomBroadcastPort = 8749;              // where rooms on the network announce themselves to each other
const char* const roomService = "liveroom-room";
constexpr float quietestDb = -60.0f, loudestDb = 12.0f;

var object()   { return var (new DynamicObject()); }

/*  A one-way scramble of some text (SHA-256, as hex), so a password need never be kept or compared as itself. */
String sha256 (const String& text)
{
   #if JUCE_WINDOWS
    return platform::sha256Hex (text.toRawUTF8(), text.getNumBytesAsUTF8());
   #else
    unsigned char digest[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256 (text.toRawUTF8(), (CC_LONG) text.getNumBytesAsUTF8(), digest);
    return String::toHexString (digest, (int) sizeof (digest), 0);
   #endif
}

void set (var& o, const char* name, const var& value)   { o.getDynamicObject()->setProperty (name, value); }

/*  Reads one HTTP request: the first line's method and path, and the body if it has one. */
bool readRequest (StreamingSocket& socket, String& method, String& path, String& query, String& body, String& key)
{
    std::string data;
    char chunk[2048];
    auto headerEnd = std::string::npos;
    size_t bodyLength = 0;
    const auto deadline = Time::getMillisecondCounter() + 2500;

    while (headerEnd == std::string::npos || data.size() < headerEnd + 4 + bodyLength)
    {
        if (Time::getMillisecondCounter() > deadline || data.size() > 65536)
            return false;

        const auto ready = socket.waitUntilReady (true, 500);

        if (ready < 0)   return false;
        if (ready == 0)  continue;

        const auto got = socket.read (chunk, (int) sizeof (chunk), false);

        if (got <= 0)
            return false;

        data.append (chunk, (size_t) got);

        if (headerEnd == std::string::npos)
        {
            headerEnd = data.find ("\r\n\r\n");

            if (headerEnd != std::string::npos)
            {
                const auto headers = String (data.substr (0, headerEnd)).toLowerCase();
                const auto at = headers.indexOf ("content-length:");

                if (at >= 0)
                    bodyLength = (size_t) jlimit (0, 65536, headers.substring (at + 15).trimStart().getIntValue());

                // what a phone shows to prove it has been let into a room with a password
                if (const auto keyAt = headers.indexOf ("x-room-key:"); keyAt >= 0)
                    key = headers.substring (keyAt + 11).upToFirstOccurrenceOf ("\r", false, false).trim();
            }
        }
    }

    const auto firstLine = String (data.substr (0, data.find ("\r\n")));
    method = firstLine.upToFirstOccurrenceOf (" ", false, false);
    const auto target = firstLine.fromFirstOccurrenceOf (" ", false, false).upToFirstOccurrenceOf (" ", false, false);
    path = target.upToFirstOccurrenceOf ("?", false, false);
    query = target.fromFirstOccurrenceOf ("?", false, false);
    body = String::fromUTF8 (data.data() + headerEnd + 4, (int) bodyLength);

    // a picture is asked for by address alone, so there the key rides in the address
    for (const auto& part : StringArray::fromTokens (query, "&", ""))
        if (key.isEmpty() && part.startsWith ("k="))
            key = part.substring (2).toLowerCase();

    return true;
}

/*  Sends every byte, however long that takes within reason. One call to write() can stop short when the
    connection's outgoing buffer is full (a big page or picture, or a slow phone): then this waits for room
    and carries on, rather than giving up and leaving the phone with half a reply.
*/
bool sendAll (StreamingSocket& socket, const void* content, size_t size)
{
    const auto deadline = Time::getMillisecondCounter() + 15000;

    for (size_t sent = 0; sent < size;)
    {
        const auto wrote = socket.write (static_cast<const char*> (content) + sent, (int) jmin (size - sent, (size_t) 16384));

        if (wrote > 0)
        {
            sent += (size_t) wrote;
            continue;
        }

        if (Time::getMillisecondCounter() > deadline || socket.waitUntilReady (false, 1000) < 0)
            return false;
    }

    return true;
}

void reply (StreamingSocket& socket, const char* status, const char* type, const void* content, size_t size)
{
    String head;
    head << "HTTP/1.1 " << status << "\r\nContent-Type: " << type << "\r\nContent-Length: " << String (size)
         << "\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";

    if (sendAll (socket, head.toRawUTF8(), head.getNumBytesAsUTF8()))
        sendAll (socket, content, size);
}

/*  Runs something on the message thread (the only place the engine and plugins may be touched) and waits
    for its answer, giving up after a few seconds if the app is busy (loading a drum kit can hold it for three or four).
*/
String askMessageThread (std::function<String()> question)
{
    struct Answer { WaitableEvent done; CriticalSection lock; String text; };
    auto answer = std::make_shared<Answer>();

    MessageManager::callAsync ([answer, ask = std::move (question)]
    {
        auto text = ask();
        { const ScopedLock sl (answer->lock); answer->text = std::move (text); }
        answer->done.signal();
    });

    if (! answer->done.wait (8000))
        return {};

    const ScopedLock sl (answer->lock);
    return answer->text;
}

int idIn (const String& query)
{
    for (const auto& part : StringArray::fromTokens (query, "&", ""))
        if (part.startsWith ("id="))
            return part.substring (3).getIntValue();

    return 0;
}

void replyText (StreamingSocket& socket, const char* status, const char* type, const String& text)
{
    reply (socket, status, type, text.toRawUTF8(), text.getNumBytesAsUTF8());
}

//==============================================================================
// ---- the drum screen's notes and velocity curve (Superior Drummer) ----

/*  The hits and chokes that came after number `after`, for the phone: {"seq": how many there have ever been,
    "hits": [[number, note, velocity, 1 for a choke, where the hi-hat pedal was (-1: not known)]...]}. See DrumHits (Engine.h).
*/
/*  For the test commands that stand in for a kit: {ms} is when the message is to count as having arrived, in
    milliseconds from the first such command (commands reach the app late and in bunches; a kit's messages are
    timed as they arrive). Without it, now.
*/
double testTime (const var& command)
{
    static const auto began = Time::getMillisecondCounterHiRes() * 0.001;
    return command.hasProperty ("ms") ? began + (double) command["ms"] * 0.001 : -1.0;
}

var describeHits (const DrumHits& drumHits, int after)
{
    const auto total = drumHits.total();
    Array<var> hits;

    for (const auto& hit : drumHits.since (after))
        hits.add (Array<var> { hit.number, hit.note, hit.velocity, hit.choke ? 1 : 0, hit.pedal });

    auto o = object();
    set (o, "seq", total);
    set (o, "hits", hits);
    set (o, "pedal", drumHits.pedalPosition());   // the hi-hat pedal as the kit last sent it (0 open .. 127 closed; -1: not yet)
    set (o, "pedalSeq", drumHits.pedalCount());   // how often it has moved
    return o;
}

/*  How the last change to the drums' notes or curve went, for the phone that asked (it sends a tag to know its own). */
struct DrumChange { int tag = 0; bool ok = true; String message; int millis = 0; };
DrumChange lastDrumChange;   // message thread only

/*  The curve most of those pads have in Superior Drummer (a pad with none has the straight line from corner to
    corner), as the phone draws it, and whether some of them have another.
*/
Array<var> curveOfPads (const Array<superior::Articulation>& pads, bool& someDiffer)
{
    const auto listed = [] (const superior::Articulation& pad)
    {
        Array<var> list;

        if (! pad.curveOff)
            for (const auto& p : pad.curve)
                list.add (Array<var> { std::round ((double) p.x * 10000.0) / 10000.0, std::round ((double) p.y * 10000.0) / 10000.0 });

        if (list.isEmpty())
            list = { var (Array<var> { 0.0, 0.0 }), var (Array<var> { 1.0, 1.0 }) };

        return list;
    };

    std::map<String, std::pair<int, Array<var>>> seen;   // each different curve: how many pads have it
    String most;

    for (const auto& pad : pads)
    {
        const auto list = listed (pad);
        const auto key = JSON::toString (var (list), true);
        auto& entry = seen[key];
        entry.second = list;

        if (++entry.first > (most.isEmpty() ? 0 : seen[most].first))
            most = key;
    }

    someDiffer = seen.size() > 1;
    return most.isEmpty() ? listed ({}) : seen[most].second;
}

/*  Everything the "Pads & notes" and "Velocity" pages show: each drum's pads, their notes, and its curve. */
String describeDrumMap (Engine& engine, Member& m)
{
    // (Superior Drummer's curves and hi-hat positions are the ones shown; this also takes what was changed inside the
    // plugin into the member's copy, and writes the copy into a kit that is new)
    const auto text = engine.syncDrumSettings (m);
    const auto kit = superior::describe (text);
    Array<var> pieces;
    Array<superior::Articulation> everyPad;

    for (const auto& map : superior::mapping (text))
    {
        auto o = object();
        set (o, "box", map.box);

        for (const auto& piece : kit.pieces)
            if (piece.box == map.box)
            {
                set (o, "label", piece.label);
                set (o, "kind", piece.kind);
                set (o, "empty", piece.empty);

                // the kinds of cymbal this place can hold (asked of the catalogue once for each place)
                if (piece.kind.containsIgnoreCase ("Cymbal") || piece.kind.containsIgnoreCase ("Ride"))
                {
                    static std::map<String, StringArray> known;
                    const auto key = piece.library + "|" + piece.position + "|" + piece.tool;

                    if (known.find (key) == known.end())
                    {
                        StringArray kinds;   // the kind most of them are comes first
                        std::map<String, int> count;

                        for (const auto& choice : superior::choicesFor (piece))
                            if (const auto type = Member::cymbalType (choice.name); type.isNotEmpty())
                                ++count[type];

                        for (int most = 1000; most > 0; --most)
                            for (const auto& [type, n] : count)
                                if (n == most)
                                    kinds.add (type);

                        known[key] = kinds;
                    }

                    Array<var> kinds;

                    for (const auto& kind : known[key])
                        kinds.add (kind);

                    set (o, "kinds", kinds);
                }
            }

        Array<var> pads;
        Array<superior::Articulation> hitPads;   // everything on this drum that is hit (not its pedal or sensor) and has a note
        auto hasPads = false;

        for (const auto& pad : map.pads)
        {
            auto a = object();
            Array<var> notes, controllers;

            for (const auto note : pad.notes)            notes.add (note);
            for (const auto& name : pad.controllers)     controllers.add (name);

            set (a, "pad", pad.pad);
            set (a, "label", pad.label);
            set (a, "notes", notes);
            set (a, "cc", controllers);
            set (a, "control", pad.isControl());
            set (a, "db", roundToInt (pad.levelDb * 10.0f) / 10.0);   // this pad's own level, against the drum's other pads
            pads.add (a);

            hasPads = hasPads || ! pad.isControl();

            if (! pad.isControl() && ! pad.notes.isEmpty())
            {
                hitPads.add (pad);
                everyPad.add (pad);
            }
        }

        // The curve shown and changed is Superior Drummer's own for this drum.
        auto someDiffer = false;
        set (o, "pads", pads);
        set (o, "curve", hasPads && ! hitPads.isEmpty() ? var (curveOfPads (hitPads, someDiffer)) : var());
        set (o, "differs", someDiffer);   // some pads of this drum have another curve than the one shown
        set (o, "inPlugin", false);       // (an earlier page asked whether the plugin had a curve as well as Live Room's)
        pieces.add (o);
    }

    auto result = object();
    set (result, "tag", lastDrumChange.tag);
    set (result, "ok", lastDrumChange.ok);
    set (result, "message", lastDrumChange.message);
    set (result, "ms", lastDrumChange.millis);

    auto root = object();
    set (root, "valid", kit.valid);
    set (root, "preset", kit.preset);
    set (root, "presetKnown", superior::currentPreset (kit) >= 0);
    set (root, "pluginCurves", 0);

    auto kitDiffers = false;
    set (root, "kitCurve", curveOfPads (everyPad, kitDiffers));   // "Whole kit": the curve most pads of the kit have
    set (root, "kitDiffers", kitDiffers);

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())   // developer aid, only in a test copy
    {
        set (root, "stateReads", superior::timesRead());
        set (root, "stateWrites", superior::timesWritten());
    }

    // The hi-hat pedal (Member::hatPedal), and whether this kit has the two pads that let hits follow it.
    auto pedal = object();
    Array<var> tipNotes, edgeNotes;

    for (const auto note : m.hatNotes.tip)    tipNotes.add (note);
    for (const auto note : m.hatNotes.edge)   edgeNotes.add (note);

    // sounds: what the pedal goes through, open to closed; own: the pedal number where Superior Drummer itself begins each
    // after the first; at: where the player has them begin (the same if never set). All empty if the kit doesn't say.
    Array<var> sounds, own, at;

    for (const auto& name : m.hatNotes.sounds)             sounds.add (name);
    for (const auto start : m.hatNotes.starts)             own.add (start);
    for (const auto start : m.hatNotes.starts)             at.add (start);

    set (pedal, "follow", m.hatPedal.follow);
    set (pedal, "sounds", sounds);
    set (pedal, "own", own);
    set (pedal, "at", at);
    set (pedal, "cc", m.hatNotes.controller);
    set (pedal, "tipTrigger", m.hatNotes.tipTrigger);
    set (pedal, "edgeTrigger", m.hatNotes.edgeTrigger);
    set (pedal, "tip", tipNotes);
    set (pedal, "edge", edgeNotes);
    set (root, "pedal", pedal);

    // The player's own kit (Member::kitPads): each pad, the place it stands at and whether this kit has that place.
    Array<var> myKit;

    const auto padBoxes = engine.kitPadBoxes (m, text);
    auto padIndex = 0;

    for (const auto& pad : m.kitPads)
    {
        auto o = object();
        Array<var> notes;
        const auto box = padBoxes[(size_t) padIndex++];   // (its own place, or the one it stands in at in this kit)
        String place;

        for (const auto& piece : kit.pieces)
            if (piece.box == box)
                place = piece.label;

        for (const auto& [label, has] : pad.notes)
            for (const auto note : has)
                notes.add (note);

        set (o, "name", pad.name);
        set (o, "type", pad.type);
        set (o, "position", pad.position);
        set (o, "box", box);        // -1: nothing in this kit does this pad's job, so it plays whatever the kit gives its notes
        set (o, "place", place);
        set (o, "notes", notes);
        myKit.add (o);
    }

    set (root, "myKit", myKit);
    set (root, "pieces", pieces);
    set (root, "result", result);
    set (root, "hits", describeHits (engine.drumHits, engine.drumHits.total()));
    return JSON::toString (root, true);
}

/*  The phone's "padNotes", "padCurve" and "padDefaults": edits Superior Drummer's settings text and hands it
    back. A request that doesn't make sense changes nothing. If the plugin doesn't then hold what it was given,
    the settings it had before are put back. Either way the phone is told (see lastDrumChange).
*/
/*  "padCurve", and "padDefaults" for curves. Superior Drummer: the plugin's own curve for that drum is written (and
    Live Room keeps a copy, to write again when the kit changes). Any other instrument: Live Room's own curve for
    every note, applied before the plugin.
*/
void changeVelocityCurve (Engine& engine, Member& m, const var& command)
{
    const auto started = Time::getMillisecondCounterHiRes();
    const auto box = command.hasProperty ("box") ? (int) command["box"] : -1;
    const auto isNumber = [] (const var& v) { return v.isInt() || v.isInt64() || v.isDouble(); };
    Array<Point<double>> points { Point<double> (0.0, 0.0), Point<double> (1.0, 1.0) };   // a reset is a straight line
    String problem;

    if (command["a"].toString() == "padCurve")
    {
        const auto* list = command["points"].getArray();
        auto sound = list != nullptr;
        points.clear();

        for (int i = 0; sound && i < list->size(); ++i)
        {
            const auto* pair = (*list)[i].getArray();
            sound = pair != nullptr && pair->size() == 2 && isNumber ((*pair)[0]) && isNumber ((*pair)[1]);

            if (sound)
                points.add ({ (double) (*pair)[0], (double) (*pair)[1] });
        }

        if (! sound)
            points.clear();   // (and so refused below)
    }

    if (isSuperior (m))
    {
        problem = points.isEmpty() ? String ("That is not a curve Live Room can use.") : engine.setDrumCurve (m, box, points);
    }
    else
    {
        Array<int> notes;

        for (int note = 0; note < 128; ++note)
            notes.add (note);

        if (! engine.setVelocityCurve (m, notes, points))
            problem = "That is not a curve Live Room can use.";
    }

    lastDrumChange = { (int) command["tag"], problem.isEmpty(), problem, roundToInt (Time::getMillisecondCounterHiRes() - started) };
}

void changeDrumMap (Engine& engine, Member& m, const var& command)
{
    const auto action = command["a"].toString();
    const auto box = command.hasProperty ("box") ? (int) command["box"] : -1;
    const auto isNumber = [] (const var& v) { return v.isInt() || v.isInt64() || v.isDouble(); };
    const auto isWhole = [&isNumber] (const var& v) { return isNumber (v) && (double) v == std::floor ((double) v); };

    if (action == "padHat")
    {
        // The hi-hat pedal: {"follow": true}, {"at": [8, 30, 60, 90, 117, 126]} (where each sound after the first begins)
        // or {"reset": true} (the kit preset's own). The positions are Superior Drummer's own: they are written into it.
        const auto started = Time::getMillisecondCounterHiRes();
        const auto follow = command["follow"];
        const auto has = [&command] (const char* name) { return command.hasProperty (name); };
        const auto* list = command["at"].getArray();
        Array<int> at;
        String problem;

        for (int i = 0; list != nullptr && i < list->size(); ++i)
            at.add (isWhole ((*list)[i]) ? (int) (*list)[i] : -1);

        if (! has ("follow") && ! has ("at") && ! has ("reset"))                problem = "Nothing was changed.";
        else if (has ("follow") && ! follow.isBool())                           problem = "Follow the pedal is on or off.";
        else if (has ("at") && (list == nullptr || at.isEmpty()))               problem = "The positions are a list of pedal numbers.";
        else if ((has ("at") || has ("reset")) && m.hatNotes.starts.isEmpty())  problem = "This kit doesn't say where its hi-hat sounds begin, so they can't be set here.";
        else
        {
            const auto wantFollow = has ("follow") ? (bool) follow : m.hatPedal.follow;
            if (wantFollow && m.hatNotes.tipTrigger < 0 && m.hatNotes.edgeTrigger < 0)   // (the page that asks has just read the kit)
                problem = "This kit's hi-hat has no trigger sound with a note, so its hits can't follow the pedal.";
            else
            {
                if (has ("at") || has ("reset"))
                    problem = engine.setHatStarts (m, has ("at") ? &at : nullptr);

                if (problem.isEmpty() && wantFollow != m.hatPedal.follow)
                    engine.setHatFollow (m, wantFollow);
            }
        }

        lastDrumChange = { (int) command["tag"], problem.isEmpty(), problem, roundToInt (Time::getMillisecondCounterHiRes() - started) };
        return;
    }

    if (action == "padCurve" || (action == "padDefaults" && command["what"].toString() == "curve"))
    {
        changeVelocityCurve (engine, m, command);
        return;
    }

    if (action == "kitPad")
    {
        // The player's own kit: {"add": {"name", "box", "notes": [49, 55]}}, {"move": 0, "box": 8} or {"remove": 0}
        const auto started = Time::getMillisecondCounterHiRes();
        String problem;

        if (const auto add = command["add"]; add.isObject())
        {
            Array<int> notes;
            const auto* list = add["notes"].getArray();

            for (int i = 0; list != nullptr && i < list->size(); ++i)
                notes.add (isWhole ((*list)[i]) ? (int) (*list)[i] : -1);

            problem = isWhole (add["box"]) ? engine.addKitPad (m, add["name"].toString(), (int) add["box"], notes) : String ("That place is not in the kit.");
        }
        else if (isWhole (command["move"]) && isWhole (command["box"]))   problem = engine.moveKitPad (m, (int) command["move"], (int) command["box"]);
        else if (isWhole (command["remove"]))                             problem = engine.removeKitPad (m, (int) command["remove"]);
        else                                                              problem = "Nothing was changed.";

        lastDrumChange = { (int) command["tag"], problem.isEmpty(), problem, roundToInt (Time::getMillisecondCounterHiRes() - started) };
        return;
    }

    // anything that isn't a whole number goes in as one that will be refused
    const auto notesIn = [&isWhole] (const var& v, Array<int>& notes)
    {
        const auto* list = v.getArray();

        for (int i = 0; list != nullptr && i < list->size(); ++i)
            notes.add (isWhole ((*list)[i]) ? (int) (*list)[i] : -1);

        return list != nullptr;
    };

    drumnotes::Result result;

    if (action == "padNotes")
    {
        Array<int> notes;

        if (notesIn (command["notes"], notes))
            result = drumnotes::setNotes (engine, m, box, command["pad"].toString(), notes, (bool) command["take"], (bool) command["testRefuse"]);
        else
            result = { false, false, "That is not a list of notes." };
    }
    else if (action == "padLearn")
    {
        // the note the phone heard from the kit: it now plays this pad (see drumnotes::learn)
        Array<int> keep;
        const auto hasKeep = notesIn (command["keep"], keep);

        if (! isWhole (command["note"]))
            result = { false, false, "That is not a note." };
        else
            result = drumnotes::learn (engine, m, box, command["pad"].toString(), (int) command["note"], (bool) command["choke"], hasKeep ? &keep : nullptr);
    }
    else
    {
        // padLevel: one pad's own level. padDefaults for notes: back to the kit preset's own.
        auto& processor = *m.processor();
        MemoryBlock stateBefore;
        processor.getStateInformation (stateBefore);
        const auto before = superior::read (processor);
        const auto index = superior::currentPreset (superior::describe (before));
        const auto* preset = index >= 0 ? &superior::kitPresets().getReference (index) : nullptr;
        String problem, changed;

        const auto db = command["db"];

        if (before.isEmpty())                               problem = "Live Room could not read Superior Drummer's settings.";
        else if (action == "padLevel")
        {
            // one pad set to a level, or several (all the hi-hat's open hits, say) moved by as much
            const auto by = command["by"];
            const auto* names = command["pads"].getArray();
            StringArray several;

            for (int i = 0; names != nullptr && i < names->size(); ++i)
                several.addIfNotAlreadyThere ((*names)[i].toString());

            if (names != nullptr && (by.isInt() || by.isInt64() || by.isDouble()))   changed = superior::withPadLevels (before, box, several, (float) (double) by, problem);
            else if (names == nullptr && (db.isInt() || db.isInt64() || db.isDouble())) changed = superior::withPadLevel (before, box, command["pad"].toString(), (float) (double) db, problem);
            else                                                                      problem = "A level is between -60 and +12 dB.";
        }
        else if (command["what"].toString() != "notes")     problem = "Nothing was changed.";
        else                                                changed = superior::withKitDefaults (before, preset, true, false, box, problem);

        if (problem.isEmpty() && changed.isNotEmpty() && changed != before)
        {
            const auto started = Time::getMillisecondCounterHiRes();
            const auto held = superior::write (processor, changed) && superior::sameMapping (superior::read (processor), changed);
            result.millis = roundToInt (Time::getMillisecondCounterHiRes() - started);

            if (held)
            {
                engine.touch();
            }
            else
            {
                processor.setStateInformation (stateBefore.getData(), (int) stateBefore.getSize());
                problem = superior::sameMapping (superior::read (processor), before)
                            ? "Superior Drummer did not keep that change, so the drums are as they were."
                            : "Superior Drummer did not keep that change and could not be put back as it was. Check the plugin on the computer.";
            }
        }

        result.ok = problem.isEmpty();
        result.message = problem;
    }

    if (result.ok && (action == "padNotes" || action == "padLearn"))
        engine.kitPadNotesSet (m, box, command["pad"].toString());   // (a pad of the player's own kit: its copy follows)

    lastDrumChange = { (int) command["tag"], result.ok, result.message, result.millis };
}

//==============================================================================
// (`room` in /state, the band's room and its limit, went with the rooms: docs/stage-tabs-plan.md c2)

//==============================================================================
// ---- recording the band from a phone: the Record screen ----

/*  How the last "band..." or "song..." command went, for the phone that sent it (it sends a tag to know its own). */
struct BandResult { int tag = 0; bool ok = true; String message; };
BandResult lastBandResult;        // message thread only
uint32 lastRecordPress = 0;       // when Record or Stop last did something: a second press within a second is the same press
uint32 recordingSince = 0;        // when a recording that isn't the whole band's was first seen running

ValueTree bandTakeWithId (studio::Project& project, const var& id)
{
    if (id.isInt() || id.isInt64() || id.isDouble())
        for (const auto& take : project.bandTakes())
            if ((int) take[studio::ids::id] == (int) id)
                return take;

    return {};
}

/*  A name as typed on a phone: one line, no control characters, not absurdly long. (The engine makes a song's
    name safe as a folder name itself.)
*/
String typedName (const var& value)
{
    if (! value.isString())
        return {};

    String clean;

    for (auto c : value.toString().substring (0, 200))
        if (! CharacterFunctions::isWhitespace (c) || c == ' ')
            if ((int) c >= 32 && (int) c != 127)
                clean << c;

    return clean.trim().substring (0, 60).trim();
}

/*  What the Record screen shows, sent to every phone with the state of the band: the song, whether the band is
    being recorded, and the song's band takes. Nothing about where anything is kept on this computer.
*/
var describeRecording (Engine& engine)
{
    auto& daw = engine.studio();
    auto& project = daw.project();
    const auto rate = project.sampleRate() > 0.0 ? project.sampleRate() : 48000.0;
    const auto seconds = [rate] (int64 samples) { return roundToInt ((double) samples / rate * 10.0) / 10.0; };
    const auto recording = daw.isRecording(), band = daw.isRecordingBand(), countingIn = daw.isCountingIn();

    if (recording && ! band && recordingSince == 0)   recordingSince = Time::getMillisecondCounter();
    if (! recording)                                  recordingSince = 0;

    auto o = object();
    Array<var> songs, takes;

    for (const auto& name : daw.songTabs())
        songs.add (name);

    const auto chosen = project.chosenBandTake();

    for (const auto& take : project.bandTakes())
    {
        auto t = object();
        set (t, "id", (int) take[studio::ids::id]);
        set (t, "name", take[studio::ids::name].toString());
        set (t, "seconds", seconds ((int64) take[studio::ids::length]));
        set (t, "when", take[studio::ids::when].toString());
        set (t, "chosen", take == chosen);
        takes.add (t);
    }

    // a band take is recorded from the start of the song, so the playhead is how long it has been going
    const auto elapsed = ! recording || countingIn ? 0.0
                       : band ? jmax (0.0, seconds (daw.position()))
                              : (double) ((Time::getMillisecondCounter() - recordingSince) / 100) / 10.0;

    auto result = object();
    set (result, "tag", lastBandResult.tag);
    set (result, "ok", lastBandResult.ok);
    set (result, "message", lastBandResult.message);

    set (o, "song", daw.currentSong());
    set (o, "songs", songs);
    set (o, "recording", recording);
    set (o, "recordingBand", band);
    set (o, "countingIn", countingIn);
    set (o, "exporting", daw.isExporting());
    set (o, "takeName", daw.recordingTakeName());
    set (o, "elapsed", elapsed);
    set (o, "playing", daw.isPlaying() && ! recording);
    set (o, "position", chosen.isValid() ? jlimit (0.0, 36000.0, seconds (daw.position() - (int64) chosen[studio::ids::start])) : 0.0);
    set (o, "length", chosen.isValid() ? seconds ((int64) chosen[studio::ids::length]) : 0.0);
    set (o, "countInBars", daw.countInBars());
    set (o, "takes", takes);
    set (o, "canUndo", daw.canUndo());
    // (a message about a failed save names the folder: a phone is told which song, not where it is on the Mac)
    const auto projects = daw.projectsFolder().getFullPathName();
    set (o, "message", daw.message().replace (projects + "/", "").replace (projects, "the Projects folder"));
    set (o, "result", result);

    // The parts of an imported song that the open song has in force (docs/protocol.md 5, `band.backing`; step C1): the
    // imported song's name ("" when the parts belong to no import) and the parts, in Project::partNames' order. Absent
    // while the song has none (no import, or after Mix them like other tracks). Read only.
    {
        Array<var> partsHere;

        for (int part = 0; part < Engine::parts; ++part)
            if (engine.songHasPart (part))
                partsHere.add (studio::Project::partNames()[part]);

        if (! partsHere.isEmpty())
        {
            String name;

            for (const auto& import : project.imports())
                if (project.partsInForce (import))
                {
                    name = import[studio::ids::name].toString();
                    break;
                }

            auto backing = object();
            set (backing, "name", name);
            set (backing, "parts", partsHere);
            set (o, "backing", backing);
        }
    }

    // The separation job, read only (`band.job`): absent while there is none. Import, separate, cancel and carry on
    // are the Mac's (docs/stem-split-plan.md 6.4).
    if (engine.mediaJobState != nullptr)
        if (const auto job = engine.mediaJobState(); job.active)
        {
            auto j = object();
            set (j, "name", job.name);
            set (j, "percent", jlimit (0, 100, job.percent));
            set (j, "state", job.state);
            set (j, "message", job.message);
            set (o, "job", j);
        }

    return o;
}

/*  The Record screen's commands. Each does what the matching control on the Mac does and no more: nothing
    about songs or takes changes while a recording is being made, and every refusal is told to the phone in
    words (lastBandResult). Returns false if the action isn't one of these.
*/
bool bandCommand (Engine& engine, const String& action, const var& command)
{
    static const StringArray known { "bandRecord", "bandStop", "bandPlay", "bandChoose", "bandRename", "bandDelete", "bandUndo",
                                     "song", "songNew", "songRename", "countIn", "bandDismiss" };

    if (! known.contains (action))
        return false;

    auto& daw = engine.studio();
    auto& project = daw.project();
    const auto recording = daw.isRecording() || daw.isCountingIn();
    const auto now = Time::getMillisecondCounter();
    const auto samePress = now - lastRecordPress < 1000;
    const char* const whileRecording = "The band is being recorded. Stop the recording first.";
    String problem;

    if (action == "bandRecord")
    {
        // One press does one thing, as on the Mac: a second tap within a second is not a new press.
        if (recording)        problem = samePress ? String() : String ("Already recording.");
        else if (! samePress)
        {
            lastRecordPress = now;
            daw.clearMessage();   // a fresh try: if it can't start, the reason is the Studio's own

            if (! daw.recordBand())
                problem = daw.message().isNotEmpty() ? daw.message() : String ("The recording could not start.");
        }
    }
    else if (action == "bandStop")
    {
        if (! samePress && (recording || daw.isPlaying()))   // (a stop with nothing running would move the playhead)
        {
            lastRecordPress = recording ? now : lastRecordPress;
            daw.stop();
        }
    }
    else if (action == "bandDismiss")
    {
        daw.clearMessage();
    }
    else if (action == "bandUndo")
    {
        // The phone's Undo only ever takes back the delete it has just made: never whatever else was last done.
        const auto wanted = "Delete " + typedName (command["name"]);

        if (recording)                                            problem = whileRecording;
        else if (daw.isExporting())                               problem = "The Mac is exporting a mix. Try again when it has finished.";
        else if (project.undo.getUndoDescription() != wanted)     problem = "Something else has changed since. Undo it at the Mac.";
        else if (! daw.undo())                                    problem = "That could not be undone.";
    }
    else if (recording)
    {
        problem = whileRecording;   // everything below changes the song or its takes, or moves the playhead
    }
    else if (daw.isExporting())
    {
        problem = "The Mac is exporting a mix. Try again when it has finished.";
    }
    else if (action == "bandPlay" || action == "bandChoose" || action == "bandRename" || action == "bandDelete")
    {
        // bandPlay with no id plays the chosen take; with one, that take is chosen first
        const auto take = action == "bandPlay" && command["id"].isVoid() ? project.chosenBandTake() : bandTakeWithId (project, command["id"]);
        const auto name = take[studio::ids::name].toString();

        if (! take.isValid())
        {
            problem = action == "bandPlay" && command["id"].isVoid() ? "Choose a take to listen to first." : "That take is no longer in this song.";
        }
        else if (action == "bandRename")
        {
            const auto wanted = typedName (command["name"]);

            if (wanted.isEmpty())
            {
                problem = "A take needs a name.";
            }
            else
            {
                project.beginEdit ("Rename band take");

                if (! project.set (take, studio::ids::name, wanted))
                    problem = "A take needs a name.";
            }
        }
        else if (action == "bandDelete")
        {
            if (daw.isPlaying())
                daw.stop();

            project.beginEdit ("Delete " + name);
            project.removeBandTake (take);
        }
        else
        {
            if (take != project.chosenBandTake())
            {
                project.beginEdit ("Choose " + name);
                project.chooseBandTake (take);
            }

            if (action == "bandPlay")
            {
                daw.locate ((int64) take[studio::ids::start]);

                if (! daw.isPlaying())
                    daw.play();

                if (! daw.isPlaying() && daw.message().isNotEmpty())
                    problem = daw.message();
            }
        }
    }
    else if (action == "song")
    {
        const auto name = command["name"].toString();

        if (! daw.songTabs().contains (name))   problem = "That song is not open on the Mac any more.";
        else if (! daw.switchSong (name))       problem = daw.message().isNotEmpty() ? daw.message() : String ("That song could not be opened.");
    }
    else if (action == "songNew" || action == "songRename")
    {
        const auto name = typedName (command["name"]);

        if (name.isEmpty())                                                problem = "A song needs a name.";
        else if (! (action == "songNew" ? daw.newSong (name) : daw.renameSong (name)))
            problem = daw.message().isNotEmpty() ? daw.message() : String (action == "songNew" ? "A song could not be started with that name." : "The song could not be given that name.");
    }
    else if (action == "countIn")
    {
        const auto bars = command["bars"];

        if ((bars.isInt() || bars.isInt64() || bars.isDouble()) && (double) bars == std::floor ((double) bars) && isPositiveAndBelow ((int) bars, 5))
            daw.setCountInBars ((int) bars);
        else
            problem = "The count-in is between none and four bars.";
    }

    lastBandResult = { (int) command["tag"], problem.isEmpty(), problem };
    return true;
}
}

//==============================================================================
Remote::Remote (Engine& e) : Thread ("Live Room remote"), engine (e)
{
    // A phone that drops off the network mid-reply must not take the app down with it: by default,
    // writing to a connection the other end has closed ends the whole program.
   #if ! JUCE_WINDOWS   // (Windows has no such signal: a send to a closed connection returns an error there)
    std::signal (SIGPIPE, SIG_IGN);
   #endif
    superior::startIndexingPresets();

    // A test copy (one given its own data folder) never takes the real app's port, even when the real app
    // isn't running: phones in the room must only ever find the real band there.
    const auto testCopy = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty();

    for (int port = firstPort + (testCopy ? 1 : 0); port < firstPort + portsToTry && boundPort == 0; ++port)
        if (listener.createListener (port, testCopy ? String ("127.0.0.1") : String()))   // a test copy has commands that write files: this computer only
            boundPort = port;

    loadRoom();

    if (boundPort != 0)
    {
        // A test copy opens nothing to the network but its 127.0.0.1 listener (the owner, 2026-12-15): it neither
        // listens for other rooms (UDP 8749 on every interface, which also makes Windows Firewall ask) nor tells
        // the room's Wi-Fi about itself (announce), so the band's room list never shows it.
        if (! testCopy)
            rooms = std::make_unique<NetworkServiceDiscovery::AvailableServiceList> (roomService, roomBroadcastPort);

        announce();
        timerCallback();
        startTimerHz (10);
        startThread();
    }
}

Remote::~Remote()
{
   #if JUCE_WINDOWS     // (no Bonjour on Windows yet: step W10. A phone's browser needs only the address)
    ignoreUnused (bonjour);
   #else
    if (bonjour != nullptr)
        DNSServiceRefDeallocate (static_cast<DNSServiceRef> (std::exchange (bonjour, nullptr)));
   #endif

    stopTimer();
    signalThreadShouldExit();
    listener.close();
    stopThread (2000);
    pool.removeAllJobs (true, 3000);
}

String Remote::address() const
{
    if (boundPort == 0)
        return {};

    String best;

    for (const auto& ip : IPAddress::getAllAddresses (false))
    {
        const auto text = ip.toString();

        if (text.startsWith ("127.") || text.startsWith ("169.254."))
            continue;

        if (best.isEmpty() || text.startsWith ("192.168."))
            best = text;
    }

    return best.isEmpty() ? String() : "http://" + best + ":" + String (boundPort);
}

//==============================================================================
void Remote::loadRoom()
{
    const ScopedLock sl (roomLock);
    roomTitle = SystemStats::getComputerName();

    if (roomTitle.isEmpty())
        roomTitle = "Live Room";

    if (const auto xml = parseXML (roomFile()))
    {
        roomTitle = xml->getStringAttribute ("name", roomTitle);
        listed = xml->getBoolAttribute ("listed", true);
        salt = xml->getStringAttribute ("salt");
        roomId = xml->getStringAttribute ("id");
        passwordHash = xml->getStringAttribute ("password");
    }

    if (salt.isEmpty())
        salt = Uuid().toString();

    if (roomId.isEmpty())   // a room met for the first time: give it its identity and write it down
    {
        roomId = Uuid().toString();
        XmlElement xml ("Room");
        xml.setAttribute ("id", roomId);
        xml.setAttribute ("name", roomTitle);
        xml.setAttribute ("listed", listed);
        xml.setAttribute ("salt", salt);
        xml.setAttribute ("password", passwordHash);
        xml.writeTo (roomFile());
    }
}

void Remote::saveRoom() const
{
    XmlElement xml ("Room");
    {
        const ScopedLock sl (roomLock);
        xml.setAttribute ("id", roomId);
        xml.setAttribute ("name", roomTitle);
        xml.setAttribute ("listed", listed);
        xml.setAttribute ("salt", salt);
        xml.setAttribute ("password", passwordHash);   // never the password itself, only a scrambled form of it
    }
    xml.writeTo (roomFile());
}

String Remote::roomName() const      { const ScopedLock sl (roomLock); return roomTitle; }
bool Remote::isListed() const        { const ScopedLock sl (roomLock); return listed; }
bool Remote::hasPassword() const     { const ScopedLock sl (roomLock); return passwordHash.isNotEmpty(); }

String Remote::keyFor (const String& password) const
{
    const ScopedLock sl (roomLock);
    const auto hash = sha256 (salt + ":" + password);
    return hash == passwordHash ? sha256 ("key:" + hash) : String();
}

bool Remote::keyIsGood (const String& key) const
{
    const ScopedLock sl (roomLock);
    return passwordHash.isEmpty() || key == sha256 ("key:" + passwordHash);
}

void Remote::setRoomName (const String& text)
{
    {
        const ScopedLock sl (roomLock);
        roomTitle = text.trim().substring (0, 40);

        if (roomTitle.isEmpty())
            roomTitle = "Live Room";
    }

    saveRoom();
    announce();
}

void Remote::setListed (bool shouldBeListed)
{
    { const ScopedLock sl (roomLock); listed = shouldBeListed; }
    saveRoom();
    announce();
}

void Remote::setPassword (const String& password)
{
    {
        const ScopedLock sl (roomLock);
        salt = Uuid().toString();   // a fresh one each time, so every phone must be let in again
        passwordHash = password.isEmpty() ? String() : sha256 (salt + ":" + password);
    }

    saveRoom();
    announce();
}

void Remote::announce()
{
    advertiser.reset();

   #if ! JUCE_WINDOWS   // (no Bonjour on Windows yet: step W10. A phone's browser needs only the address)
    if (bonjour != nullptr)
        DNSServiceRefDeallocate (static_cast<DNSServiceRef> (std::exchange (bonjour, nullptr)));
   #endif

    if (boundPort == 0 || ! isListed())
        return;   // a private room says nothing: it is reached only by its address or QR code

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        return;   // a test copy answers only on this computer: it says nothing to the network, by Bonjour or broadcast

    // The phone app finds rooms by Bonjour, as "_liveroom._tcp".
   #if ! JUCE_WINDOWS   // (no Bonjour on Windows yet: step W10)
    {
        const auto name = roomName().substring (0, 60);
        const String locked (hasPassword() ? "locked=1" : "locked=0");
        char text[16] = {};
        text[0] = (char) locked.length();
        locked.copyToUTF8 (text + 1, sizeof (text) - 1);

        DNSServiceRef service = nullptr;

        if (DNSServiceRegister (&service, 0, 0, name.toRawUTF8(), "_liveroom._tcp", nullptr, nullptr, htons ((uint16_t) boundPort),
                                (uint16_t) (1 + locked.length()), text, nullptr, nullptr) == kDNSServiceErr_NoError)
            bonjour = service;
    }
   #endif

    // what the other rooms hear: this room's name, and whether it asks for a password
    advertiser = std::make_unique<NetworkServiceDiscovery::Advertiser> (roomService, roomName() + "\t" + (hasPassword() ? "1" : "0"),
                                                                        roomBroadcastPort, boundPort, RelativeTime::seconds (1.5));
}

Array<Remote::OtherRoom> Remote::otherRooms() const
{
    Array<OtherRoom> others;

    if (rooms == nullptr)
        return others;

    StringArray mine;

    for (const auto& ip : IPAddress::getAllAddresses (false))
        mine.add (ip.toString());

    for (const auto& service : rooms->getServices())
    {
        if (service.port == boundPort && mine.contains (service.address.toString()))
            continue;   // this room itself

        OtherRoom room;
        room.name = service.description.upToFirstOccurrenceOf ("\t", false, false);
        room.locked = service.description.fromFirstOccurrenceOf ("\t", false, false) == "1";
        room.url = "http://" + service.address.toString() + ":" + String (service.port) + "/";
        others.add (room);
    }

    return others;
}

String Remote::describeRoom() const
{
    auto root = object();
    { const ScopedLock sl (roomLock); set (root, "id", roomId); }
    set (root, "name", roomName());
    set (root, "locked", hasPassword());
    set (root, "listed", isListed());
    Array<var> list;

    for (const auto& other : otherRooms())
    {
        auto o = object();
        set (o, "name", other.name);
        set (o, "url", other.url);
        set (o, "locked", other.locked);
        list.add (o);
    }

    set (root, "others", list);
    return JSON::toString (root, true);
}

void Remote::run()
{
    while (! threadShouldExit())
    {
        std::shared_ptr<StreamingSocket> connection (listener.waitForNextConnection());

        if (connection == nullptr)
        {
            if (! threadShouldExit())
                wait (50);

            continue;
        }

       #if ! JUCE_WINDOWS   // (step W4 writes Windows' form of "never wait long on a quiet phone": SO_SNDTIMEO takes milliseconds there)
        const int on = 1;
        setsockopt (connection->getRawSocketHandle(), SOL_SOCKET, SO_NOSIGPIPE, &on, sizeof (on));

        // never wait long on a phone that has gone quiet, so stalled phones can't use up every server thread
        timeval patience { 3, 0 };
        setsockopt (connection->getRawSocketHandle(), SOL_SOCKET, SO_SNDTIMEO, &patience, sizeof (patience));
       #endif

        pool.addJob ([this, connection] { serve (*connection); });
    }
}

void Remote::serve (StreamingSocket& socket)
{
    answer (socket);

    // Finish politely: say we have nothing more to send, then wait for the phone to hang up, so a long
    // reply isn't cut short on a slow connection by closing while it is still on its way.
   #if ! JUCE_WINDOWS   // (step W4 writes Windows' form of "we have no more to send": SD_SEND. Until then the wait below runs its two seconds or until the phone hangs up)
    ::shutdown (socket.getRawSocketHandle(), SHUT_WR);
   #endif
    char rest[512];
    const auto deadline = Time::getMillisecondCounter() + 2000;

    while (Time::getMillisecondCounter() < deadline && socket.waitUntilReady (true, 250) >= 0)
        if (socket.waitUntilReady (true, 0) == 1 && socket.read (rest, (int) sizeof (rest), false) <= 0)
            break;
}

void Remote::answer (StreamingSocket& socket)
{
    String method, path, query, body, key;

    const auto who = socket.getHostName();

    if (! readRequest (socket, method, path, query, body, key))
    {
        note (who + "  (connected but sent nothing)");
        return;
    }

    if (path != "/state" && path != "/values" && path != "/log")
        note (who + "  " + method + " " + path);
    else if (path != "/log")
        seen (who);

    // Anyone may fetch the page, ask what this room is and which others there are, and try a password.
    // Everything else in a room with a password needs the key that the right password earns.
    if (method == "GET" && path == "/room")
    {
        replyText (socket, "200 OK", "application/json", describeRoom());
        return;
    }

    if (method == "POST" && path == "/unlock")
    {
        const auto earned = keyFor (JSON::parse (body)["password"].toString());

        if (earned.isEmpty())
            Thread::sleep (700);   // makes guessing slow

        replyText (socket, earned.isEmpty() ? "401 Unauthorized" : "200 OK", "application/json",
                   earned.isEmpty() ? String ("{\"ok\":false}") : "{\"ok\":true,\"key\":\"" + earned + "\"}");
        return;
    }

    const auto open = (method == "GET" && (path == "/" || path == "/index.html" || path.startsWith ("/art/")))
                      || (method == "POST" && path == "/cmd" && JSON::parse (body)["a"].toString() == "trouble");

    if (! open && ! keyIsGood (key))
    {
        replyText (socket, "401 Unauthorized", "application/json", "{\"locked\":true}");
        return;
    }

    if (method == "GET" && (path == "/" || path == "/index.html"))
    {
        // While the page is being worked on, LIVEROOM_REMOTE_PAGE names a file to serve in place of the built-in one.
        const auto override = SystemStats::getEnvironmentVariable ("LIVEROOM_REMOTE_PAGE", {});

        if (override.isNotEmpty() && File (override).existsAsFile())
            replyText (socket, "200 OK", "text/html; charset=utf-8", File (override).loadFileAsString());
        else
            reply (socket, "200 OK", "text/html; charset=utf-8", BinaryData::remote_html, (size_t) BinaryData::remote_htmlSize);
    }
    else if (method == "GET" && path == "/state")
    {
        String copy;

        {
            const ScopedLock sl (stateLock);
            copy = state;
        }

        replyText (socket, "200 OK", "application/json", copy);
    }
    else if (method == "GET" && path.startsWith ("/art/") && path.endsWith (".png"))
    {
        // the app's own pictures built into it: since the first room went (docs/cleanup-old-stage.md step 2), only the icon, /art/appicon.png
        const auto name = path.substring (5).replaceCharacter ('.', '_').retainCharacters ("abcdefghijklmnopqrstuvwxyz0123456789_");
        int size = 0;

        if (const auto* data = BinaryData::getNamedResource (name.toRawUTF8(), size); data != nullptr && size > 0)
        {
            String head;
            head << "HTTP/1.1 200 OK\r\nContent-Type: image/png\r\nContent-Length: " << size
                 << "\r\nCache-Control: max-age=86400\r\nConnection: close\r\n\r\n";
            if (sendAll (socket, head.toRawUTF8(), head.getNumBytesAsUTF8()))
                sendAll (socket, data, (size_t) size);
        }
        else
        {
            replyText (socket, "404 Not Found", "text/plain", "Not found");
        }
    }
    else if (method == "GET" && (path == "/params" || path == "/values"))
    {
        // One plugin's controls: /params describes them all (asked once), /values is just where they are now.
        const auto text = askMessageThread ([weak = WeakReference<Engine> (&engine), id = idIn (query), full = path == "/params"]
        {
            auto* target = weak.get();
            return target != nullptr ? describePlugin (*target, id, full) : String();
        });

        replyText (socket, text.isEmpty() ? "503 Service Unavailable" : "200 OK", "application/json", text.isEmpty() ? String ("{}") : text);
    }
    else if (method == "GET" && path == "/amps" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: Neural Amp Modeler's sound files and one instrument's amp as it is
        // (Amp.h, Tests/amp_band.py). The phones' own lists of amp sounds and cabs are phase 6 of docs/nam-plan.md.
        const auto text = askMessageThread ([weak = WeakReference<Engine> (&engine), id = idIn (query)]
        {
            auto* target = weak.get();

            if (target == nullptr)
                return String();

            auto* m = target->find (id);
            return amp::testDescribe (target->ampSounds(), m != nullptr ? dynamic_cast<amp::Processor*> (m->processor()) : nullptr);
        });

        replyText (socket, text.isEmpty() ? "503 Service Unavailable" : "200 OK", "application/json", text.isEmpty() ? String ("{}") : text);
    }
    else if (method == "GET" && path == "/shot")
    {
        // a picture of a plugin's own view as it is on the computer's screen right now: in its own window, or on
        // the Stage (empty if it is showing in neither)
        const auto encoded = askMessageThread ([weak = WeakReference<Engine> (&engine), id = idIn (query)]
        {
            auto* target = weak.get();
            auto* m = target != nullptr ? target->find (id) : nullptr;
            auto image = m != nullptr ? target->editors.picture (*m) : Image();

            if (! image.isValid())
                return String();

            // small enough to send to a phone about once a second
            if (image.getWidth() > 1400)
                image = image.rescaled (1400, roundToInt (1400.0 * image.getHeight() / image.getWidth()), Graphics::mediumResamplingQuality);

            MemoryOutputStream jpeg;
            JPEGImageFormat format;
            format.setQuality (0.72f);

            if (format.writeImageToStream (image.convertedToFormat (Image::RGB), jpeg))
                return Base64::toBase64 (jpeg.getData(), jpeg.getDataSize());

            return String();
        });

        MemoryOutputStream bytes;

        if (encoded.isNotEmpty() && Base64::convertFromBase64 (bytes, encoded))
            reply (socket, "200 OK", "image/jpeg", bytes.getData(), bytes.getDataSize());
        else
            replyText (socket, "404 Not Found", "text/plain", "That plugin's window is not open");
    }
    else if (method == "GET" && path == "/kitchoices")
    {
        // the other drums Superior Drummer offers for one place in the kit: /kitchoices?id=3&box=1
        auto box = 0;

        for (const auto& part : StringArray::fromTokens (query, "&", ""))
            if (part.startsWith ("box="))
                box = part.substring (4).getIntValue();

        const auto text = askMessageThread ([weak = WeakReference<Engine> (&engine), id = idIn (query), box]
        {
            auto* target = weak.get();
            auto* m = target != nullptr ? target->find (id) : nullptr;
            auto root = object();
            Array<var> list;

            if (m != nullptr && m->processor() != nullptr && isSuperior (*m))
                for (const auto& piece : superior::describe (superior::read (*m->processor())).pieces)
                    if (piece.box == box)
                    {
                        set (root, "label", piece.label);

                        for (const auto& choice : superior::choicesFor (piece))
                        {
                            auto o = object();
                            set (o, "drum", choice.drum);
                            set (o, "name", choice.name);
                            set (o, "maker", choice.maker);
                            set (o, "current", choice.drum == piece.drum);
                            list.add (o);
                        }
                    }

            set (root, "box", box);
            set (root, "choices", list);
            return JSON::toString (root, true);
        });

        replyText (socket, text.isEmpty() ? "503 Service Unavailable" : "200 OK", "application/json", text.isEmpty() ? String ("{}") : text);
    }
    else if (method == "GET" && path == "/drumstate")
    {
        // Superior Drummer's own settings text (a developer aid while its screen is being built)
        const auto text = askMessageThread ([weak = WeakReference<Engine> (&engine), id = idIn (query)]
        {
            auto* target = weak.get();
            auto* m = target != nullptr ? target->find (id) : nullptr;
            return m != nullptr && m->processor() != nullptr ? superior::read (*m->processor()) : String();
        });

        replyText (socket, text.isEmpty() ? "404 Not Found" : "200 OK", "text/plain; charset=utf-8", text);
    }
    else if (method == "GET" && path == "/drummap")
    {
        // Superior Drummer's notes and velocity curves, drum by drum: /drummap?id=3
        const auto text = askMessageThread ([weak = WeakReference<Engine> (&engine), id = idIn (query)]
        {
            auto* target = weak.get();
            auto* m = target != nullptr ? target->find (id) : nullptr;
            return m != nullptr && m->processor() != nullptr && isSuperior (*m) ? describeDrumMap (*target, *m) : String();
        });

        replyText (socket, text.isEmpty() ? "503 Service Unavailable" : "200 OK", "application/json", text.isEmpty() ? String ("{}") : text);
    }
    else if (method == "GET" && path == "/drumhits")
    {
        // the notes that have arrived from the MIDI devices since the phone last asked: /drumhits?after=12
        auto after = 0;

        for (const auto& part : StringArray::fromTokens (query, "&", ""))
            if (part.startsWith ("after="))
                after = part.substring (6).getIntValue();

        replyText (socket, "200 OK", "application/json", JSON::toString (describeHits (engine.drumHits, after), true));
    }
    else if (method == "GET" && path == "/hattrace")
    {
        // what the Hi-hat Pedal window makes of the pedal so far (see HatTrace)
        const auto s = HatTrace::summarise (engine.hatTrace.all());
        auto* o = new DynamicObject();
        o->setProperty ("pedal", s.pedal);
        o->setProperty ("alone", s.alone);
        o->setProperty ("withHit", s.withHit);
        o->setProperty ("hits", s.hits);
        o->setProperty ("lowest", s.lowest);
        o->setProperty ("highest", s.highest);
        o->setProperty ("verdict", HatTrace::verdict (s));
        replyText (socket, "200 OK", "application/json", JSON::toString (var (o), true));
    }
    else if (method == "GET" && path == "/log")
    {
        // who has been in touch lately, for working out why a phone can't connect
        // The text is made under the lock and sent after it is let go: a slow
        // phone must not hold up phonesSeen(), which the Stage asks while it paints.
        String text;
        {
            const ScopedLock sl (logLock);
            const auto now = Time::getCurrentTime();

            text << "Devices polling (seconds since last heard):\n";

            for (const auto& [address, when] : lastSeen)
                text << "  " << address << "  " << String ((now - when).inSeconds(), 1) << "\n";

            text << "\nRecent requests:\n" << recent.joinIntoString ("\n") << "\n";
        }
        replyText (socket, "200 OK", "text/plain; charset=utf-8", text);
    }
    else if (method == "POST" && path == "/cmd")
    {
        const auto command = JSON::parse (body);

        if (command["a"].toString() == "trouble")
            note (who + "  PAGE ERROR: " + command["text"].toString().substring (0, 300));
        else if (command.isObject())
            MessageManager::callAsync ([weak = WeakReference<Engine> (&engine), command]
            {
                if (auto* target = weak.get())
                    apply (*target, command);
            });

        replyText (socket, "200 OK", "application/json", "{\"ok\":true}");
    }
    else
    {
        replyText (socket, "404 Not Found", "text/plain", "Not found");
    }
}

void Remote::note (const String& line)
{
    const ScopedLock sl (logLock);
    recent.add (Time::getCurrentTime().toString (false, true) + "  " + line);

    while (recent.size() > 60)
        recent.remove (0);
}

void Remote::seen (const String& address)
{
    const ScopedLock sl (logLock);
    lastSeen[address] = Time::getCurrentTime();
}

int Remote::phonesSeen (double seconds) const
{
    const ScopedLock sl (logLock);
    const auto now = Time::getCurrentTime();
    auto n = 0;

    for (const auto& [address, when] : lastSeen)
        if ((now - when).inSeconds() <= seconds && ! address.startsWith ("127.") && address != "::1" && address.isNotEmpty())
            ++n;

    return n;
}

void Remote::timerCallback()
{
    auto next = describeBand();
    const ScopedLock sl (stateLock);
    state.swapWith (next);
}

//==============================================================================
/*  Whether an instrument reaches the mixes as two sides that can differ (the phone's stereo pan help), read from how
    it is wired, as Engine::rewire does it: a stereo pair of inputs heard straight (an audio source, or drums
    playing the module's own sound), or a plugin with two or more outputs. The engine cannot tell whether a plugin's
    two outputs really differ: an amp sim on one input with no stereo effect gives the same sound on both sides and
    is still reported as stereo here. The built-in amp is the one plugin it can tell: its two sides differ only while
    its Doubler is on (docs/nam-plan.md 5e, section 6).
*/
static bool givesTwoSides (const Engine& engine, const Member& m)
{
    if (m.pairHeardStraight())
        return true;

    // With effects after it, the last one that runs is what the mixes are given: two sides if it has two outputs
    // (the same limit as below: the engine cannot tell whether they differ). An effect that is off is still the last
    // in the chain, and is read the same. (Engine::lastInChain)
    auto* p = m.processor();

    if (auto* last = engine.lastInChain (m); last != p)
        return last != nullptr && last->getTotalNumOutputChannels() >= 2;

    if (! m.plugin)
        return false;

    if (dynamic_cast<amp::Processor*> (p) != nullptr)
        return engine.isDoubled (m);

    return p != nullptr && p->getTotalNumOutputChannels() >= 2;
}

/*  The first pair of outputs the device offers that no other mix plays from, by its short name ("Outputs 1-2"), or
    "": what the phone names in "Choose Outputs 1-2 in Hears through". The Mixes tab's rule (MixerPanel::freePair and
    playingAt, 19b1a29): any overlap counts, a pair holding two single outputs, and the Main mix is another mix. */
static String freePairFor (const Engine& engine, const Member& owner)
{
    // the mix the player hears: their own, or with none of their own the Main mix (whose own output is then not "another")
    const auto ownMix = owner.mixIndex >= 0 && owner.mixOutput >= 0;
    const auto except = ownMix ? owner.id : 0;

    const auto overlaps = [] (int code, int other)
    {
        if (code < 0 || other < 0)
            return false;

        const auto a = Engine::firstChannelOf (code), b = Engine::firstChannelOf (other);
        const auto aEnd = a + (Engine::isStereoOutput (code) ? 1 : 0), bEnd = b + (Engine::isStereoOutput (other) ? 1 : 0);
        return a <= bEnd && b <= aEnd;
    };

    for (const auto code : engine.outputChoices())
    {
        if (! Engine::isStereoOutput (code) || (except != 0 && overlaps (code, engine.mainOutput)))
            continue;

        auto taken = false;

        for (auto* m : engine.members)
            taken = taken || (m->ownerId == 0 && m->mixIndex >= 0 && m->id != except && overlaps (code, m->mixOutput));

        if (! taken)
            return Engine::outputName (code).upToFirstOccurrenceOf (" (", false, false);
    }

    return {};
}

String Remote::describeBand() const
{
    auto root = object();

    Array<var> inputs, outputs, people;

    for (const auto& name : engine.inputChannelNames())
        inputs.add (name);

    for (const auto code : engine.outputChoices())
    {
        auto o = object();
        set (o, "code", code);
        set (o, "name", Engine::outputName (code));
        outputs.add (o);
    }

    auto plugins = object();

    for (const auto type : allInstrumentTypes())
    {
        Array<var> names;

        auto madeFor = 0;
        const auto choices = engine.pluginChoices (type, &madeFor);

        for (int i = 0; i < choices.size(); ++i)   // those not made for the instrument (the advanced option) are marked as such
            names.add (choices.getReference (i).name + (i >= madeFor ? "\t" : ""));

        set (plugins, instrumentLabel (type).toRawUTF8(), names);
    }

    // every instrument and microphone in the band, in the order the mixer shows them
    Array<Member*> channels;

    for (auto* m : engine.members)
        if (m->ownerId == 0)
        {
            channels.add (m);
            channels.addArray (engine.attachmentsOf (m->id));
        }

    for (auto* owner : engine.members)
    {
        if (owner->ownerId != 0)
            continue;

        auto person = object();
        set (person, "id", owner->id);
        set (person, "name", owner->name);
        set (person, "what", instrumentLabel (owner->type));
        set (person, "canAddMic", owner->type != InstrumentType::vocals && engine.micOf (owner->id) == nullptr);
        set (person, "saved", engine.isSaved (*owner));

        Array<Member*> things;
        things.add (owner);
        things.addArray (engine.attachmentsOf (owner->id));
        auto* live = engine.activeInstrument (*owner);

        Array<var> rig;

        for (auto* m : things)
        {
            auto row = object();
            set (row, "id", m->id);
            set (row, "label", engine.instrumentName (*m));
            set (row, "type", instrumentLabel (m->type));
            set (row, "mic", m->type == InstrumentType::vocals);
            set (row, "source", m->source);
            set (row, "live", m->type == InstrumentType::vocals || m == live);
            set (row, "db", m->gainDb);
            set (row, "muted", m->muted);
            set (row, "level", m->level);
            set (row, "input", m->inputChannel);
            set (row, "inputRight", m->inputRight);
            set (row, "moduleSound", m->moduleSound);
            set (row, "midiInput", m->midiInput);
            set (row, "midiInputAway", engine.midiInputAway (*m));
            set (row, "plugin", m->plugin ? m->plugin->name : String());

            {
                Array<var> kept;   // the plugins it holds settings for, most recent first: names only, never the settings

                for (const auto& k : m->kept)
                    kept.add (k.plugin.name);

                set (row, "kept", kept);
            }

            // edited settings a preset was loaded over, which can be put back (Engine::keepEdited): whether, and the
            // preset they were edited from ("": they matched none). Never the settings.
            set (row, "edited", m->edited.has_value());
            set (row, "editedName", m->edited ? m->edited->name : String());
            set (row, "loading", m->loading);

            if (auto* p = m->processor())   // (how many outputs its plugin has: a drum plugin can have one per drum)
            {
                set (row, "outs", p->getTotalNumOutputChannels());
                set (row, "outBuses", p->getBusCount (false));
                auto on = 0;

                for (int bus = 0; bus < p->getBusCount (false); ++bus)
                    on += p->getBus (false, bus)->isEnabled() ? 1 : 0;

                set (row, "outBusesOn", on);
            }
            set (row, "error", m->loadError);
            set (row, "errorKind", m->loadFailure == LoadFailure::missing ? "missing" : m->loadFailure == LoadFailure::failed ? "failed" : "");

            {
                // The effects after its plugin, in the order the sound passes through them (Member::effects): names
                // and switches, never the settings. `error` as the row's own, with `errorKind`; `loading` until it runs.
                Array<var> effects;

                for (const auto& fx : m->effects)
                {
                    auto one = object();
                    set (one, "id", fx.id);
                    set (one, "name", fx.description.name);
                    set (one, "on", fx.on);
                    set (one, "loading", fx.loading);
                    set (one, "error", fx.error);
                    set (one, "errorKind", fx.failure == LoadFailure::missing ? "missing" : fx.failure == LoadFailure::failed ? "failed" : "");
                    effects.add (one);
                }

                set (row, "effects", effects);

                if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())   // (for the checks: the delay a wet take is moved by, and the delay the graph gives everybody)
                    set (row, "chainLatency", engine.chainLatency (*m));
            }

            const auto stringed = m->type == InstrumentType::guitar || m->type == InstrumentType::bass;
            set (row, "ampKind", stringed && m->followsToneKing() ? "toneking" : "");
            set (row, "amp", m->amp == noAmp ? -1 : m->followsToneKing() ? jlimit (0, 3, m->toneKingColour) : 0);
            rig.add (row);
        }

        set (person, "rig", rig);

        auto mix = object();
        set (mix, "output", owner->mixOutput);
        set (mix, "outputName", Engine::outputName (owner->mixOutput));
        set (mix, "db", owner->mixLevelDb);
        set (mix, "click", owner->mixClick);
        set (mix, "level", owner->mixMeter);
        set (mix, "available", owner->mixIndex >= 0);
        set (mix, "mono", engine.mixIsMono (*owner));          // plays from a single output: its pans are kept but not used
        set (mix, "hearsTwoSides", engine.hearsTwoSides (*owner));   // their own mix plays from a pair; with no mix of their own, the Main mix does (read only)
        {
            const auto heard = engine.hears (*owner);              // (D9: the engine's one rule, as the Mac's amp page asks it)
            set (mix, "hears", heard == Engine::Hears::two ? "two" : heard == Engine::Hears::one ? "one" : "none");
        }
        set (mix, "freePair", freePairFor (engine, *owner));     // for the mix they hear: a pair no other mix plays from ("Outputs 1-2"), or "" (read only)
        set (mix, "limiterDb", owner->mixLimiterDb);           // how hard its own limiter works now, dB of reduction (0 = idle)
        set (mix, "limiting", owner->mixTooLoud);              // "Too loud: lower Mix level" shows (the Mixes tab's rule)

        Array<var> sharers;

        for (const auto& name : engine.sharersOf (owner->id))
            sharers.add (name);

        set (mix, "sharers", sharers);

        Array<var> sends;

        for (auto* m : channels)
        {
            auto* holder = m->ownerId != 0 ? engine.find (m->ownerId) : m;
            auto s = object();
            set (s, "id", m->id);
            set (s, "who", holder != nullptr ? holder->name : m->name);
            set (s, "label", engine.instrumentName (*m));
            set (s, "mine", holder == owner);
            set (s, "db", engine.sendDb (*owner, m->id));
            set (s, "pan", engine.sendPan (*owner, m->id));
            set (s, "mutedHere", engine.sendMuted (*owner, m->id));   // muted in this mix only (rig[].muted is for everyone)
            set (s, "stereo", givesTwoSides (engine, *m));
            set (s, "doubled", engine.isDoubled (*m));                 // a doubled amp: it plays on both sides and its pan is kept but not used, in every mix (read only)
            set (s, "level", m->sendLevel);                            // what the mixes are given: before the Main mix volume
            sends.add (s);
        }

        set (mix, "sends", sends);

        // The song's own channels in this player's mix (docs/protocol.md 5; step C1), in lists of their own so that an
        // older page, which reads `sends`, never meets an id it does not know. `song`: the Song channel (slot 23,
        // everything the song plays but its parts: "Our takes and tracks" while it has parts), a level only (no pan, no
        // M: the Mac's Song strip has none). `backing`: the six parts, in Project::partNames' order, each with what is
        // in force in this mix: the player's own setting for this song, or the automatic rule.
        {
            auto song = object();
            set (song, "db", engine.sendDb (*owner, Engine::studioChannelId));
            set (mix, "song", song);

            Array<var> backing;

            for (int part = 0; part < Engine::parts; ++part)
            {
                const auto id = Engine::partChannelId (part);
                const auto name = studio::Project::partNames()[part];
                auto row = object();
                set (row, "id", id);
                set (row, "part", name);
                set (row, "label", name.substring (0, 1).toUpperCase() + name.substring (1));
                set (row, "inSong", engine.songHasPart (part));
                set (row, "db", engine.sendDb (*owner, id));
                set (row, "mutedHere", engine.sendMuted (*owner, id));
                set (row, "auto", engine.partIsAutomatic (*owner, part));    // not set by the player for this song
                set (row, "byRule", engine.partMutedByRule (*owner, part));  // the rule leaves it out: they play an instrument of its kind
                set (row, "level", engine.songHasPart (part) ? engine.partLevels[part] : 0.0f);
                backing.add (row);
            }

            set (mix, "backing", backing);
        }

        set (person, "mix", mix);
        people.add (person);
    }

    Array<var> savedList;

    for (const auto& saved : engine.savedMembers())   // people who can be brought back into the room
    {
        auto o = object();
        set (o, "uid", saved.uid);
        set (o, "name", saved.name);
        set (o, "summary", saved.summary);
        savedList.add (o);
    }

    set (root, "saved", savedList);
    set (root, "inputs", inputs);

    {
        // the second audio device (an e-drum module's own sound over USB), and how loud each of its channels has been since last asked
        auto second = object();
        Array<var> peaks;

        for (int i = 0; i < engine.secondInput.channels(); ++i)
            peaks.add (engine.secondInput.takePeak (i));

        set (second, "wanted", engine.secondInputWanted);
        set (second, "open", engine.secondInput.isOpen());
        set (second, "error", engine.secondInputError);
        set (second, "channels", engine.secondInput.channels());
        set (second, "rate", engine.secondInput.sampleRate());
        set (second, "frames", engine.secondInput.framesHeard());
        set (second, "resyncs", engine.secondInput.resyncs());
        set (second, "queueMs", engine.secondInput.queueMs());
        set (second, "peaks", peaks);
        set (root, "secondInput", second);
    }
    set (root, "outputs", outputs);
    set (root, "plugins", plugins);
    set (root, "members", people);

    set (root, "band", describeRecording (engine));   // the Record screen: the song, its band takes, whether the band is being recorded

    // The Studio's project, transport and tracks (with where the project is kept on this computer): a developer
    // aid for driving a test copy, and nothing a phone in the room uses or should be told.
    if (engine.timeline.describe != nullptr && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        set (root, "studio", engine.timeline.describe());

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        set (root, "saveMs", engine.lastSaveMs);   // (a test copy only: how long the band's last save took)

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
        set (root, "bandHeard", engine.describeBandHeard());   // (a test copy only, for Tests/band_heard.py: Engine::bandHeard and each input's judge)

    if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // (a test copy only, for Tests/instrument_effects.py: what the last of the effects' test aids answered, how
        //  long the engine's call held the message thread, and what an effect slot offers)
        set (root, "lastEffect", engine.lastEffect);
        set (root, "notice", engine.notice);   // (the status line's words: why a scene was refused)
        set (root, "lastEffectMs", engine.lastEffectMs);
        Array<var> offered;

        if (! engine.members.isEmpty())
            for (const auto& choice : engine.effectChoicesFor (*engine.members.getFirst()))
                offered.add (choice.name);

        set (root, "effectChoices", offered);
    }

    return JSON::toString (root, true);
}

//==============================================================================
/*  The built-in amp's board for a phone (docs/nam-plan.md 5d section 15, "For the phones"; docs/protocol.md 7): in the
    board's order, each pedal's name, paint and state, and the `i` of its switch and knobs while they are listed. A
    pedal whose parameters are hidden (the band does not have it) has neither `on` nor `knobs`. */
static const char* boardStateWord (amp::Processor::BoardEntry::State s)
{
    using State = amp::Processor::BoardEntry::State;
    return s == State::playing ? "playing" : s == State::loading ? "loading" : s == State::missing ? "missing"
         : s == State::unreadable ? "unreadable" : "noRoom";
}

/*  The `shape` a phone is told for the built-in amp. The amp's own `shape()` goes up with every change of its list, but
    starts again at 0 in every new amp (the app started again, another plugin and back), where the same board may give
    out its places in another order: a phone that slept across that must not find the number it had. So the amp's
    count is told above a base that is this amp's alone: the graph node it plays in (never used twice while the app
    runs) and the second the app started. Still a whole number, still going up while the amp lasts, and well inside
    what a phone's JavaScript holds exactly (under 2^53). 0 stays "no list that can change" (every other plugin). */
static int64 shapeFor (const Member& m, const amp::Processor& builtIn)
{
    static const auto started = Time::currentTimeMillis() / 1000;
    const auto node = m.pluginNode != nullptr ? (int64) m.pluginNode->nodeID.uid : 0;
    return ((started % 100000) * 1000 + node % 1000 + 1) * 1000000 + builtIn.shape();
}

static void describeBoard (const amp::Processor& builtIn, var& root, bool full)
{
    Array<var> entries, states;
    const auto listed = [] (const RangedAudioParameter* p) { return p != nullptr && p->isAutomatable(); };

    for (const auto& e : builtIn.board())
    {
        auto o = object();
        set (o, "boost", e.boost);
        set (o, "name", e.name);
        set (o, "colour", e.pedal ? e.pedal->look.paint : String());
        set (o, "state", boardStateWord (e.state));

        if (listed (e.on))
        {
            set (o, "on", e.on->getParameterIndex());
            Array<var> knobs;

            const std::pair<const char*, const RangedAudioParameter*> all[] { { "drive", e.drive }, { "tone", e.tone }, { "blend", e.blend },
                                                                             { "level", e.level }, { "tight", e.tight } };

            for (const auto& [kind, p] : all)
                if (listed (p))
                {
                    auto k = object();
                    set (k, "kind", kind);
                    set (k, "i", p->getParameterIndex());
                    knobs.add (k);
                }

            set (o, "knobs", knobs);
        }

        entries.add (o);
        states.add (boardStateWord (e.state));
    }

    set (root, "board", entries);

    if (! full)
        set (root, "states", states);   // (a pedal's state can change with no change of shape: 5d section 15a)
}

String Remote::describePlugin (Engine& engine, int memberId, bool full)
{
    auto root = object();
    auto* m = engine.find (memberId);
    auto* processor = m != nullptr ? m->processor() : nullptr;
    set (root, "id", memberId);
    set (root, "plugin", m != nullptr && m->plugin && processor != nullptr ? m->plugin->name : String());

    if (processor == nullptr)
        return JSON::toString (root, true);

    const auto shown = shownParameters (*processor);

    if (full)
    {
        Array<var> list;

        for (const auto& item : shown)
        {
            auto* p = item.parameter;
            auto o = object();
            const auto steps = p->getNumSteps();
            const auto fewSteps = p->isDiscrete() && steps >= 2 && steps <= 64;
            set (o, "i", p->getParameterIndex());
            set (o, "name", p->getName (80));
            set (o, "group", item.group);
            set (o, "unit", p->getLabel());
            set (o, "kind", p->isBoolean() || (fewSteps && steps == 2) ? "switch" : fewSteps ? "choice" : "knob");
            set (o, "default", p->getDefaultValue());

            if (! fewSteps)
            {
                // What the control reads at its bottom, middle and top, so the phone can tell where the whole
                // numbers and tenths fall as it is turned (for the ticks you can feel).
                Array<var> reads;

                for (const auto at : { 0.0f, 0.5f, 1.0f })
                    reads.add (p->getText (at, 24));

                set (o, "reads", reads);
            }

            if (fewSteps)
            {
                Array<var> options;

                for (int step = 0; step < steps; ++step)
                    options.add (p->getText ((float) step / (float) (steps - 1), 40));

                set (o, "options", options);
            }

            list.add (o);
        }

        set (root, "params", list);

        Array<var> programs;

        if (processor->getNumPrograms() > 1)
            for (int i = 0; i < jmin (512, processor->getNumPrograms()); ++i)
                programs.add (processor->getProgramName (i));

        set (root, "programs", programs);
    }

    // Superior Drummer: its kit (read from its settings text) and the kit presets of its sound libraries
    if (isSuperior (*m))
    {
        const auto kit = superior::describe (superior::read (*processor));
        const auto& kits = superior::kitPresets();

        if (full)
        {
            Array<var> names;

            for (const auto& preset : kits)
            {
                auto o = object();
                set (o, "name", preset.name);
                set (o, "group", preset.group);
                names.add (o);
            }

            set (root, "presets", names);
        }

        Array<var> pieces;

        for (const auto& piece : kit.pieces)
        {
            auto o = object();
            set (o, "box", piece.box);
            set (o, "label", piece.label);
            set (o, "kind", piece.kind);
            set (o, "position", piece.position);
            set (o, "name", piece.name);
            set (o, "maker", piece.maker);
            set (o, "tool", piece.tool);
            set (o, "db", roundToInt (piece.levelDb * 10.0f) / 10.0);
            set (o, "empty", piece.empty);
            pieces.add (o);
        }

        set (root, "kit", pieces);
        set (root, "kitValid", kit.valid);
        set (root, "presetCount", kits.size());
        set (root, "preset", superior::currentPreset (kit));
        set (root, "presetName", kit.preset);
        set (root, "presetEdited", kit.altered);
    }

    // presets the plugin keeps as files (Neural DSP): the list once, and which one is loaded every time
    const auto onDisk = isSuperior (*m) ? Array<presets::Preset>() : presets::listFor (m->plugin ? m->plugin->name : String());

    if (full && ! isSuperior (*m))
    {
        Array<var> names;

        for (const auto& preset : onDisk)
        {
            auto o = object();
            set (o, "name", preset.name);
            set (o, "group", preset.group);
            names.add (o);
        }

        set (root, "presets", names);
    }

    if (! isSuperior (*m))
    {
        set (root, "presetCount", onDisk.size());
        const auto loaded = presets::statusOf (*processor, onDisk);
        set (root, "preset", loaded.index);
        set (root, "presetEdited", loaded.edited);
        set (root, "page", loaded.page);   // (which page of its own window a Neural DSP plugin shows: presets::pageOf; -1 unknown)
    }

    Array<var> values, texts;

    for (const auto& item : shown)
    {
        const auto value = item.parameter->getValue();
        values.add (roundToInt (value * 10000.0f) / 10000.0);
        texts.add (item.parameter->getText (value, 24));
    }

    set (root, "windowOpen", m->window != nullptr);
    set (root, "count", shown.size());
    set (root, "v", values);
    set (root, "t", texts);
    set (root, "program", processor->getNumPrograms() > 1 ? processor->getCurrentProgram() : -1);

    // `shape` (0 for every plugin but the built-in amp) goes up whenever this list would say anything else: the page
    // asks for /params again when it moves. The amp's board, and on /values each pedal's state (docs/protocol.md 7).
    if (auto* builtIn = dynamic_cast<const amp::Processor*> (processor))
    {
        set (root, "shape", shapeFor (*m, *builtIn));
        describeBoard (*builtIn, root, full);
    }
    else
    {
        set (root, "shape", 0);
    }

    return JSON::toString (root, true);
}

//==============================================================================
void Remote::apply (Engine& engine, const var& command)
{
    const auto action = command["a"].toString();

    if (bandCommand (engine, action, command))   // recording the band, its takes and its songs
        return;

    // (a test copy only, for Tests/phone_parts.py: a separation job as Engine::mediaJobState would say it, until the
    //  Studio's job runner sets that itself; `active` false takes the stand-in away. docs/protocol.md 6, test aids)
    if (action == "jobTest" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        Engine::MediaJobState job;
        job.active = (bool) command["active"];
        job.percent = (int) command["percent"];
        job.state = command["state"].toString();
        job.name = command["name"].toString();
        job.message = command["message"].toString();
        engine.mediaJobState = job.active ? std::function<Engine::MediaJobState()> ([job] { return job; }) : nullptr;
        return;
    }

    auto* owner = engine.find ((int) command["owner"]);
    auto* thing = engine.find ((int) command["id"]);
    const auto db = jlimit (quietestDb, loudestDb, (float) (double) command["db"]);
    const auto on = (bool) command["on"];

    // A phone only ever changes things that belong to a band member, never the extras directly as owners.
    if (owner != nullptr && owner->ownerId != 0)
        owner = nullptr;

    // The song's channels in the owner's own mix (docs/protocol.md 6; step C1): the Song channel (`id` -2, a level) and
    // the parts of the open song (`id` -10 .. -15, a level, M, and back to automatic). Never another player's mix: the
    // change is made in `owner`'s and nowhere else. A part the open song has not got is refused (a phone a moment
    // behind a change of song), and nothing has a pan. Kept with the song by the engine (Engine::onPartSendChanged).
    if (const auto channel = (int) command["id"];
        Engine::isSongChannel (channel) && (action == "send" || action == "sendMute" || action == "sendPan" || action == "sendReset"))
    {
        const auto part = Engine::isPartChannel (channel) ? Engine::partOfChannel (channel) : -1;

        if (owner == nullptr || (part >= 0 && ! engine.songHasPart (part)))
            return;

        if (action == "send")                          engine.setSendDb (*owner, channel, db);
        else if (action == "sendMute" && part >= 0)    engine.setSendMuted (*owner, channel, on);
        else if (action == "sendReset" && part >= 0)   engine.resetPartSend (*owner, part);
        else                                           return;   // (no pan; the Song channel has no M and nothing to reset)

        engine.sendChangeMessage();
        return;
    }

    if (action == "live" && owner != nullptr)
    {
        const auto id = (int) command["id"];

        // (not while a take is recorded: which instrument is live is fixed for the take, as on the Stage and in
        // Gear; the phone sees the state it had)
        if (! engine.pluginChangesAllowed())
            return;

        if (id < 0)
            engine.setActive (*owner, -1);   // (everything off: the phone's own choice, as the row menu's Put on standby)
        else if (thing != nullptr && (thing == owner || thing->ownerId == owner->id))
            engine.chooseLive (*thing);      // (the one rule, as Gear's: Engine::chooseLive)
    }
    else if (action == "rename" && thing != nullptr)
    {
        engine.setInstrumentName (*thing, command["name"].toString());   // the player's own name for an instrument
    }
    else if (action == "volume" && thing != nullptr)
    {
        engine.setGainDb (*thing, db);
        engine.sendChangeMessage();
    }
    else if (action == "mute" && thing != nullptr)
    {
        engine.setMuted (*thing, on);
    }
    else if (action == "input" && thing != nullptr)
    {
        engine.setInput (*thing, jlimit (-1, jmax (0, engine.inputChannelNames().size() - 1), (int) command["ch"]));
        engine.sendChangeMessage();
    }
    else if (action == "plugin" && thing != nullptr)
    {
        // (not while a take is recorded, like `live`: Engine::pluginChangesAllowed; the phone sees the state it had)
        if (! engine.pluginChangesAllowed())
            return;

        // Engine::choosePlugin, as a choice on the Mac: the outgoing plugin's settings are kept with the instrument
        // and the chosen one gets back the set kept for it. The plugin already there: nothing happens.
        const auto name = command["name"].toString();

        if (name.isEmpty())
        {
            engine.choosePlugin (*thing, nullptr);
        }
        else
        {
            for (const auto& choice : engine.pluginChoices (thing->type))
                if (choice.name == name)
                {
                    engine.choosePlugin (*thing, &choice);
                    break;
                }
        }

        engine.touch();
    }
    else if (action == "amp" && thing != nullptr)
    {
        // No amp, or an amp again (Member::amp), and Tone King's colour. Not while a take is recorded or counted in.
        if (! engine.pluginChangesAllowed())
            return;

        const auto choice = (int) command["choice"];   // -1: No amp; 0 or more: an amp, 0-3 are the Tone King's colours
        const auto stringed = thing->type == InstrumentType::guitar || thing->type == InstrumentType::bass;

        if (stringed && (choice >= 0) != (thing->amp != noAmp))
        {
            thing->amp = choice >= 0 ? 0 : noAmp;
            engine.touch();
        }

        if (choice >= 0 && thing->followsToneKing() && thing->toneKingColour != jlimit (0, 3, choice))
        {
            thing->toneKingColour = jlimit (0, 3, choice);
            engine.touch();
        }
    }
    else if (action == "loadAgain" && thing != nullptr)
    {
        engine.loadPluginAgain (*thing);   // a plugin that is missing or failed: the same one again, with the settings kept for it
    }
    else if (action == "effectOn" && thing != nullptr)
    {
        // One effect of an instrument's chain switched on or off: {id, effect, on}. During a take too
        // (Engine::setEffectOn). Adding, removing and moving effects is the Mac's for now.
        engine.setEffectOn (*thing, (int) command["effect"], (bool) command["on"]);
    }
    else if ((action == "effectAdd" || action == "effectRemove" || action == "effectMove" || action == "effectAgain" || action == "effectSet")
             && thing != nullptr && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy (Tests/instrument_effects.py): the Mac's own doors to an instrument's
        // effects. effectAdd {id, name, at}: one of Engine::effectChoicesFor by name. effectRemove {id, effect}.
        // effectMove {id, effect, to}. effectAgain {id, effect}. effectSet {id, effect, gain, ceiling}: a test
        // effect's two settings (Source/TestEffect.h). What each answered is in /state (`lastEffect`).
        const auto effectId = (int) command["effect"];
        var answer;

        if (action == "effectAdd")
        {
            answer = 0;

            for (const auto& choice : engine.effectChoicesFor (*thing))
                if (choice.name == command["name"].toString())
                {
                    const auto began = Time::getMillisecondCounterHiRes();
                    answer = engine.addEffect (*thing, choice, command.hasProperty ("at") ? (int) command["at"] : -1);
                    engine.lastEffectMs = Time::getMillisecondCounterHiRes() - began;
                    break;
                }
        }
        else if (action == "effectRemove" || action == "effectMove")
        {
            const auto began = Time::getMillisecondCounterHiRes();
            answer = action == "effectRemove" ? engine.removeEffect (*thing, effectId) : engine.moveEffect (*thing, effectId, (int) command["to"]);
            engine.lastEffectMs = Time::getMillisecondCounterHiRes() - began;
        }
        else if (action == "effectAgain")
        {
            answer = engine.loadEffectAgain (*thing, effectId);
        }
        else if (const auto plugin = engine.effectPlugin (*thing, effectId))
        {
            answer = false;

            for (auto* parameter : plugin->getParameters())
                if (auto* knob = dynamic_cast<AudioParameterFloat*> (parameter))
                    if (command.hasProperty (knob->getParameterID()))
                    {
                        *knob = (float) (double) command[Identifier (knob->getParameterID())];
                        answer = true;
                    }

            engine.touch();
        }

        engine.lastEffect = action + " " + JSON::toString (answer, true);
    }
    else if (action == "window" && thing != nullptr && thing->processor() != nullptr && ! engine.editors.showing (*thing))
    {
        // shows the plugin's own window on the computer. Not when the plugin is already showing there, on the Stage
        // or in its window: a phone does not rearrange the Mac's screen under the person at it, and /shot and
        // click reach the plugin where it shows (architect's review of 8a340b2)
        engine.openEditor (*thing);
    }
    else if (action == "addMember" || action == "attach")
    {
        // a new member for the band, or another instrument (or a microphone) for someone already in it
        const auto kind = command["type"].toString();
        const auto acoustic = (bool) command["acoustic"];
        auto known = false;
        auto type = InstrumentType::guitar;

        for (const auto candidate : allInstrumentTypes())
            if (instrumentLabel (candidate).equalsIgnoreCase (kind))
            {
                type = candidate;
                known = true;
            }

        if (kind == "source" && action == "attach" && owner != nullptr)
            engine.attach (*owner, InstrumentType::vocals, false, true);   // an audio source: a tablet, a phone, a player
        else if (known && action == "addMember")
        {
            engine.addPlayer (type, acoustic);   // (never refused: the rooms' limit went, docs/stage-tabs-plan.md c2)
        }
        else if (known && owner != nullptr
                 && (type != InstrumentType::vocals || (owner->type != InstrumentType::vocals && engine.micOf (owner->id) == nullptr)))
            engine.attach (*owner, type, acoustic);
    }
    else if (action == "addSaved")
    {
        engine.addSavedMember (command["uid"].toString());
    }
    else if (action == "renameMember" && owner != nullptr)
    {
        if (const auto name = command["name"].toString().trim().substring (0, 40); name.isNotEmpty())
        {
            owner->name = name;
            engine.touch();
        }
    }
    else if (action == "saveMember" && owner != nullptr)
    {
        engine.saveMember (owner->id);
    }
    else if (action == "removeMember" && owner != nullptr)
    {
        if ((bool) command["save"])
            engine.saveMember (owner->id);

        engine.removeMember (owner->id);
    }
    else if (action == "detach" && thing != nullptr && thing->ownerId != 0)
    {
        engine.removeMember (thing->id);   // one of someone's extra instruments, or their microphone
    }
    else if (action == "drumWriteFile" && thing != nullptr && thing->processor() != nullptr
             && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: replaces Superior Drummer's whole settings text with a file's contents
        const File file (command["file"].toString());

        if (file.existsAsFile())
            superior::write (*thing->processor(), file.loadFileAsString());
    }
    else if (action == "studio" && engine.timeline.command != nullptr
             && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: drives the Studio's engine (see Studio.cpp, Impl::command)
        engine.timeline.command (command);
    }
    else if (action == "ampAdd" || action == "ampSound" || action == "cabSound" || action == "ampPreset" || action == "ampLite" || action == "ampInput"
             || action == "pedalAdd" || action == "pedalLook" || action == "pedalRemove" || action == "board" || action == "boardAgain" || action == "bandRoom")
    {
        // developer aid, only in a test copy (refused in the installed app): Neural Amp Modeler's sound files and
        // the choice of one, for Tests/amp_band.py (Amp.h: testCommand)
        if (SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty()
            && amp::testCommand (engine.ampSounds(), thing != nullptr ? dynamic_cast<amp::Processor*> (thing->processor()) : nullptr, command))
            engine.touch();
    }
    else if (action == "plainMember" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: a member with no plugin and no input, for measuring the engine itself
        engine.addPlayer (InstrumentType::vocals);   // (a player: the room's limit holds for it as for any; a test copy's band is in the Big room unless it moved)
    }
    else if (action == "pretendTake" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: what is refused during a take, judged without one (a Mac whose audio
        // device is not running cannot start a take)
        engine.pretendTake = (bool) command["on"];
    }
    else if (action == "scene" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: {n: -1} keeps the band as a new scene, {n: 0...} recalls one
        if ((int) command["n"] < 0)   engine.addScene();
        else                          engine.recallScene ((int) command["n"]);   // (refused, with the reason in the notice, if a take being recorded could not survive it)
    }
    else if (action == "windowClose" && thing != nullptr)
    {
        engine.editors.closeOwnWindow (*thing);   // (keeps what was changed in Superior Drummer there, and tells the app)
    }
    else if (action == "analyse" && thing != nullptr && thing->processor() != nullptr)
    {
        // Mantra's Sculpt has to listen to the voice before it can work, and offers that only as a button in
        // its own window. So: open the window (unless the plugin is showing on the Stage), and if the blue
        // "Start analysis" button is showing where it normally sits, press it (checking it went, and pressing
        // once more if not).
        if (! engine.editors.showing (*thing))
            engine.openEditor (*thing);

        static constexpr float startX = 0.4967f, startY = 0.579f;   // where the button sits, as a fraction of the window

        struct Press
        {
            static bool buttonShowing (Engine& e, Member& m)
            {
                const auto image = e.editors.picture (m);

                if (! image.isValid())
                    return false;

                const auto c = image.getPixelAt (roundToInt (startX * (float) image.getWidth()) - image.getWidth() / 24,
                                                 roundToInt (startY * (float) image.getHeight()));
                return c.getBlue() > 170 && c.getRed() < 110 && c.getGreen() < 150;   // the button's blue, left of its lettering
            }

            static void attempt (WeakReference<Engine> weak, int id, int triesLeft)
            {
                auto* target = weak.get();
                auto* m = target != nullptr ? target->find (id) : nullptr;

                if (m == nullptr || ! buttonShowing (*target, *m))
                    return;

                target->clickEditor (*m, startX, startY);

                if (triesLeft > 0)
                    Timer::callAfterDelay (900, [weak, id, triesLeft] { attempt (weak, id, triesLeft - 1); });
            }
        };

        Timer::callAfterDelay (1500, [weak = WeakReference<Engine> (&engine), id = thing->id] { Press::attempt (weak, id, 2); });
    }
    else if (action == "click" && thing != nullptr && engine.editors.showing (*thing))
    {
        // presses a point in the plugin's own view (in its own window, or on the Stage), for the things a plugin
        // offers only as a button there
        engine.clickEditor (*thing, jlimit (0.0f, 1.0f, (float) (double) command["x"]), jlimit (0.0f, 1.0f, (float) (double) command["y"]));
    }
    else if (action == "param" && thing != nullptr && thing->processor() != nullptr)
    {
        const auto& all = thing->processor()->getParameters();
        const auto index = (int) command["i"];

        // A phone's list read under another `shape` of the built-in amp names places that may hold other pedals now:
        // nothing is done (docs/protocol.md 7). A `param` without `shape` works as it always has.
        const auto* builtIn = dynamic_cast<const amp::Processor*> (thing->processor());
        const auto staleList = builtIn != nullptr && command.hasProperty ("shape") && (int64) command["shape"] != shapeFor (*thing, *builtIn);

        if (! staleList && isPositiveAndBelow (index, all.size()) && all[index]->isAutomatable())
        {
            all[index]->setValueNotifyingHost (jlimit (0.0f, 1.0f, (float) (double) command["v"]));
            engine.touch();   // plugin settings are part of the saved band
        }
    }
    else if ((action == "kitLevel" || action == "kitDrum" || (action == "preset" && thing != nullptr && isSuperior (*thing)))
             && thing != nullptr && thing->processor() != nullptr && isSuperior (*thing))
    {
        // A kit preset or another drum makes Superior Drummer read samples from disk: not while the band is recorded
        // or counted in (Engine::presetLoadAllowed, the Mac's rule too; the phone sees the state it had). A level is
        // only a level and stays allowed.
        if (action != "kitLevel" && ! engine.presetLoadAllowed (*thing))
            return;

        // Superior Drummer: each of these edits its settings text and hands it back (about a second's work)
        const auto text = superior::read (*thing->processor());
        String changed;

        if (action == "kitLevel")
            changed = superior::withLevel (text, (int) command["box"], db);
        else if (action == "kitDrum")
            changed = superior::withDrum (text, (int) command["box"], command["drum"].toString());
        else if (isPositiveAndBelow ((int) command["n"], superior::kitPresets().size()))
        {
            // A kit that matches no preset, or one changed since its preset was loaded, is kept first (as
            // PlayerScreen::loadPreset: Engine::keepEdited), so that the desktop can offer to put it back.
            const auto kit = superior::describe (text);
            const auto from = kit.valid ? superior::currentPreset (kit) : -1;
            const auto keptBefore = thing->edited;
            const auto kept = kit.valid && (from < 0 || kit.altered) && engine.keepEdited (*thing, from >= 0 ? kit.preset : String());

            if (superior::loadPreset (*thing->processor(), superior::kitPresets().getReference ((int) command["n"])))
            {
                engine.touch();
                engine.syncDrumSettings (*thing, true);   // (the member's curves and hi-hat, into the new kit)
            }
            else if (kept)
            {
                thing->edited = keptBefore;   // (nothing was loaded: the set kept before this one stays the one to put back)
            }
        }

        if (changed.isNotEmpty() && changed != text && superior::write (*thing->processor(), changed))
        {
            engine.touch();

            if (action == "kitDrum")
            {
                engine.drumChosen (*thing, text, (int) command["box"], command["drum"].toString());   // (theirs for that place from now on)
                engine.syncDrumSettings (*thing);   // (the member's curve for that pad, onto the new drum)
            }
        }

    }
    else if (action == "padCurve" && thing != nullptr && thing->processor() != nullptr && thing->isInstrumentPlugin() && ! isSuperior (*thing))
    {
        changeVelocityCurve (engine, *thing, command);   // any other MIDI instrument: one curve for every note
    }
    else if ((action == "padNotes" || action == "padLearn" || action == "padCurve" || action == "padDefaults" || action == "padLevel" || action == "padHat" || action == "kitPad")
             && thing != nullptr && thing->processor() != nullptr && isSuperior (*thing))
    {
        changeDrumMap (engine, *thing, command);   // Superior Drummer: which notes play what, and the velocity curve
    }
    else if (action == "drumHit" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: as if a note had arrived from a drum kit (for the phone's dots and "learn")
        engine.drumHits.add (jlimit (0, 127, (int) command["note"]), jlimit (1, 127, (int) command["vel"]), (bool) command["choke"]);

        if (! (bool) command["choke"])
            engine.hatTrace.add (false, 10, jlimit (0, 127, (int) command["note"]), jlimit (1, 127, (int) command["vel"]), testTime (command));
    }
    else if (action == "midiInput" && thing != nullptr && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: the member listens to this one MIDI device ({device}; empty: none; "*": every device)
        engine.setMidiInput (*thing, command["device"].toString());
    }
    else if (action == "secondInput" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: listen to this audio device as well ({device}; empty: none), or try the queue ({file})
        if (command.hasProperty ("file"))   File (command["file"].toString()).replaceWithText (engine.testSecondInput());
        else                                engine.setSecondInput (command["device"].toString());
    }
    else if (action == "drumSound" && thing != nullptr && thing->type == InstrumentType::drums)
    {
        // drums: {module: true} the kit module's own sound (its stereo input pair), {module: false} the plugin
        engine.setModuleSound (*thing, (bool) command["module"]);
        engine.sendChangeMessage();
    }
    else if (action == "inputPair" && thing != nullptr && thing->takesPair())
    {
        // an audio source, or drums, in stereo: {left, right} are inputs (those of the second audio device are numbered from 1000)
        engine.setInputPair (*thing, (int) command["left"], (int) command["right"]);
        engine.sendChangeMessage();
    }
    else if (action == "deviceLost" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: the audio device stops as if unplugged, to be found and opened again
        engine.testLoseDevice();
    }
    else if (action == "midiFrom" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: a note as if it had arrived from the MIDI device called {device}
        engine.testMidiFrom (command["device"].toString(), jlimit (0, 127, (int) command["note"]), (int) command["vel"]);
    }
    else if (action == "drumPedal" && SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty())
    {
        // developer aid, only in a test copy: as if the kit's hi-hat pedal had moved (for the phone's picture of the foot)
        engine.drumHits.pedalAt (jlimit (0, 127, (int) command["at"]));
        engine.hatTrace.add (true, 10, engine.hatTrace.controller.load(), jlimit (0, 127, (int) command["at"]), testTime (command));
    }
    else if (action == "preset" && thing != nullptr && thing->processor() != nullptr && thing->plugin)
    {
        const auto onDisk = presets::listFor (thing->plugin->name);
        const auto index = (int) command["n"];

        if (isPositiveAndBelow (index, onDisk.size()))
        {
            // Settings that match no preset, or a preset changed since it was loaded, are kept first (as
            // PlayerScreen::loadPreset: Engine::keepEdited), so that the desktop can offer to put them back.
            const auto was = presets::statusOf (*thing->processor(), onDisk);
            const auto keptBefore = thing->edited;
            const auto kept = (was.index < 0 || was.edited)
                              && engine.keepEdited (*thing, was.index >= 0 ? onDisk.getReference (was.index).name : String());

            if (presets::load (*thing->processor(), onDisk.getReference (index)))
                engine.touch();
            else if (kept)
                thing->edited = keptBefore;   // (nothing was loaded: the set kept before this one stays the one to put back)
        }
    }
    else if (action == "program" && thing != nullptr && thing->processor() != nullptr)
    {
        if (isPositiveAndBelow ((int) command["n"], thing->processor()->getNumPrograms()))
        {
            thing->processor()->setCurrentProgram ((int) command["n"]);
            engine.touch();
        }
    }
    else if (action == "send" && owner != nullptr && thing != nullptr)
    {
        engine.setSendDb (*owner, thing->id, db);
        engine.sendChangeMessage();
    }
    else if (action == "sendPan" && owner != nullptr && thing != nullptr)
    {
        // where that instrument sits in the owner's own mix, -1 left .. +1 right (the engine clamps it)
        const auto pan = (float) (double) command["pan"];   // (not a number reads as 0, the centre; too large as the end)
        engine.setSendPan (*owner, thing->id, std::isnan (pan) ? 0.0f : jlimit (-1.0f, 1.0f, pan));
        engine.sendChangeMessage();
    }
    else if (action == "sendMute" && owner != nullptr && thing != nullptr)
    {
        engine.setSendMuted (*owner, thing->id, on);   // silent in the owner's mix only
        engine.sendChangeMessage();
    }
    else if (action == "mixLevel" && owner != nullptr)
    {
        engine.setMixLevelDb (*owner, db);
        engine.sendChangeMessage();
    }
    else if (action == "mixClick" && owner != nullptr)
    {
        engine.setMixClick (*owner, on);
    }
    else if (action == "mixOutput" && owner != nullptr)
    {
        const auto code = (int) command["code"];

        if (code < 0 || engine.outputChoices().contains (code))
            engine.setMixOutput (*owner, code < 0 ? -1 : code);
    }
}
