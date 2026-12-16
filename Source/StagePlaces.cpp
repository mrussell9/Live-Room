#include "StagePlaces.h"

namespace stage
{
namespace
{
// Who a place takes. A floor place of the Big room and a front place of the Small room: anyone but a drummer. The Small
// room's kit place and the Solo room's one place: anyone (docs/rooms-plan.md 3.4, 5.3).
const std::vector<Kind> notDrummers { Kind::stringed, Kind::keys, Kind::vocal };
const std::vector<Kind> anyone { Kind::drum, Kind::stringed, Kind::keys, Kind::vocal };

Plan makeSoloRoom()
{
    // art/stage/solo2.json's `places` (A1, 2026-12-16; docs/rooms-plan.md 3.5): one place, taking anyone; every order is it.
    Plan p;
    p.roomId = "solo-a";
    p.name = "Solo room";
    p.most = 1;
    p.stations = {
        { "solo", "Middle", anyone, "solo", "solo.stool" },
    };
    p.drums = p.guitar = p.bass = p.keys = p.vocals = StringArray { "solo" };
    return p;
}

Plan makeSmallRoom()
{
    // art/stage/small.json's `places` (A1, 2026-12-16; docs/rooms-plan.md 3.5), in the order of the band strip (its `strip`).
    // sm1 is where a kit stands: it takes a drummer first and anyone when there is no drummer, so the drummers' order is
    // sm1 alone and every other order ends with it (5.3). The orders seat the approved pictures as drawn: a four-piece
    // has drums at sm1, bass sm2, guitar sm3, keys sm4.
    Plan p;
    p.roomId = "small-a";
    p.name = "Small room";
    p.most = 4;
    p.stations = {
        { "sm2", "Front left",   notDrummers, "sm2", "sm2.stool" },
        { "sm4", "Front middle", notDrummers, "sm4", "sm4.stool" },
        { "sm1", "Back middle",  anyone,      "sm1", "sm1.stool" },
        { "sm3", "Front right",  notDrummers, "sm3", "sm3.stool" },
    };
    p.drums  = { "sm1" };
    p.guitar = { "sm3", "sm2", "sm4", "sm1" };
    p.bass   = { "sm2", "sm3", "sm4", "sm1" };
    p.keys   = { "sm4", "sm2", "sm3", "sm1" };
    p.vocals = { "sm4", "sm2", "sm3", "sm1" };
    return p;
}

Plan makeBigRoom()
{
    // art/stage/study.json's stations (2026-12-09), in the order of the band strip. The ids say where a place is (l and r from
    // beside the riser to the front, r4 added after), because a session keeps them and the art's say what stood there first.
    // No limit (most 0): a player past the eight places is "Not in the room" (docs/rooms-plan.md 6.2). No stools.
    Plan p;
    p.roomId = "woodroom-b";
    p.name = "Big room";
    p.stations = {
        { "l2", "Front left",         notDrummers, "g1", {} },
        { "l1", "Back left",          notDrummers, "b1", {} },
        { "l3", "Front middle left",  notDrummers, "v1", {} },
        { "d1", "Drum riser",         { Kind::drum }, "d1", {} },
        { "r3", "Front middle right", notDrummers, "v2", {} },
        { "r1", "Back right",         notDrummers, "k1", {} },
        { "r4", "Middle right",       notDrummers, "m1", {} },
        { "r2", "Front right",        notDrummers, "g2", {} },
    };
    // Design/03-stage.md R1: the owner's band of eight lands as in the approved picture.
    p.drums  = { "d1" };
    p.guitar = { "l2", "r2", "r4", "r3", "l3", "r1", "l1" };
    p.bass   = { "l1", "r4", "r1", "r2", "l2", "l3", "r3" };
    p.keys   = { "r1", "l1", "r4", "r2", "l2", "r3", "l3" };
    p.vocals = { "l3", "r3", "r4", "r2", "l2", "r1", "l1" };
    return p;
}
}

const std::vector<Plan>& rooms()
{
    static const std::vector<Plan> all { makeSoloRoom(), makeSmallRoom(), makeBigRoom() };   // smallest first
    return all;
}

const Plan* room (const String& roomId)
{
    for (auto& r : rooms())
        if (r.roomId == roomId)
            return &r;

    return nullptr;
}

const Plan& bigRoom()
{
    return rooms().back();
}

const Station* placeAnywhere (const String& id)
{
    for (auto& r : rooms())
        if (auto* s = r.find (id))
            return s;

    return nullptr;
}

const Station* Plan::find (const String& id) const
{
    for (auto& s : stations)
        if (s.id == id)
            return &s;

    return nullptr;
}

StringArray Plan::orderFor (Kind kind, bool bassFirst) const
{
    switch (kind)
    {
        case Kind::drum:      return drums;
        case Kind::keys:      return keys;
        case Kind::stringed:  return bassFirst ? bass : guitar;
        case Kind::vocal:     return vocals;
    }

    return {};
}

bool accepts (const Station& s, Kind kind)
{
    return std::find (s.takes.begin(), s.takes.end(), kind) != s.takes.end();
}

String firstFree (const Plan& p, const Player& who, const StringArray& taken)
{
    const auto isFree = [&] (const String& id) { auto* s = p.find (id); return s != nullptr && accepts (*s, who.kind) && ! taken.contains (id); };

    if (who.wish.isNotEmpty() && isFree (who.wish))
        return who.wish;

    for (auto& id : p.orderFor (who.kind, who.bassFirst))
        if (isFree (id))
            return id;

    return {};
}

void seat (const Plan& p, std::vector<Player>& band)
{
    StringArray taken;

    // 1. a place that is theirs: it exists, it takes them, nobody earlier holds it
    for (auto& who : band)
    {
        auto* s = p.find (who.station);

        if (s != nullptr && accepts (*s, who.kind) && ! taken.contains (who.station))
            taken.add (who.station);
        else
            who.station = {};
    }

    // 2. everyone else, in the band's order: the first free place they take
    for (auto& who : band)
    {
        if (who.station.isEmpty())
        {
            who.station = firstFree (p, who, taken);

            // 3. none free: a place that takes them, from a player who has a free place elsewhere (that player goes to
            //    their own first free place). Tried in the newcomer's order. Only a room with a place that takes
            //    everyone beside places that do not can come here: the Small room's kit place (StagePlaces.h).
            if (who.station.isEmpty())
                for (auto& id : p.orderFor (who.kind, who.bassFirst))
                {
                    auto* s = p.find (id);

                    if (s == nullptr || ! accepts (*s, who.kind))
                        continue;

                    Player* holder = nullptr;

                    for (auto& other : band)
                        if (&other != &who && other.station == id)
                            holder = &other;

                    if (holder == nullptr)
                        continue;

                    auto asking = *holder;
                    asking.wish = {};   // (they are moved to their order's first free place, never to a wish)
                    const auto elsewhere = firstFree (p, asking, taken);

                    if (elsewhere.isEmpty())
                        continue;

                    holder->station = elsewhere;
                    taken.add (elsewhere);
                    who.station = id;   // (`id` stays taken: it has changed hands)
                    break;
                }

            // 4. else not in the room
            if (who.station.isNotEmpty())
                taken.addIfNotAlreadyThere (who.station);
        }

        who.wish = {};
    }
}

Move check (const Plan& p, const std::vector<Player>& band, int who, const String& station, int& other)
{
    other = -1;

    if (! isPositiveAndBelow (who, (int) band.size()))
        return Move::unknownPlace;

    auto* target = p.find (station);

    if (target == nullptr)
        return Move::unknownPlace;

    const auto& mover = band[(size_t) who];

    if (mover.station == station)
        return Move::same;

    if (! accepts (*target, mover.kind))
        return Move::wrongKind;

    for (int i = 0; i < (int) band.size(); ++i)
        if (i != who && band[(size_t) i].station == station)
            other = i;

    if (other < 0)
        return Move::ok;

    if (mover.station.isEmpty())   // the mover is not in the room: the other leaves it
        return Move::ok;

    auto* moverPlace = p.find (mover.station);
    return moverPlace != nullptr && accepts (*moverPlace, band[(size_t) other].kind) ? Move::ok : Move::otherCannotSwap;
}

Move move (const Plan& p, std::vector<Player>& band, int who, const String& station)
{
    int other = -1;
    const auto result = check (p, band, who, station, other);

    if (result == Move::ok)
    {
        const auto from = band[(size_t) who].station;
        band[(size_t) who].station = station;

        if (other >= 0)
            band[(size_t) other].station = from;
    }

    return result;
}

String kindName (Kind k)
{
    switch (k)
    {
        case Kind::drum:      return "drum";
        case Kind::keys:      return "keys";
        case Kind::stringed:  return "stringed";
        case Kind::vocal:     return "vocal";
    }

    return {};
}

//==============================================================================
// The storage area (StagePlaces.h; docs/rooms-plan.md section 11)
std::vector<Stored> store (const std::vector<Owned>& owned, Space space)
{
    std::vector<Stored> out;
    out.reserve (owned.size());

    const auto rack = jmax (0, space.rack), wall = jmax (0, space.wall);
    auto rackUsed = 0, wallUsed = 0;
    auto casesFree = space.cases > 0;   // (one spot, however many the catalogue claims)

    for (auto& thing : owned)
    {
        Stored s;
        s.instrument = thing.instrument;

        if (! thing.standby)
        {
            s.why = Stored::inUse;
        }
        else if (space.none())
        {
            s.why = Stored::noStorage;
        }
        else
        {
            switch (thing.what)
            {
                case Owned::stringed:
                    if (rackUsed < rack)     { s.spot = "rack" + String (++rackUsed); s.why = Stored::shown; }
                    else                     s.why = Stored::rackFull;
                    break;

                case Owned::keys:
                    if (wallUsed < wall)     { s.spot = "wall" + String (++wallUsed); s.why = Stored::shown; }
                    else                     s.why = Stored::wallFull;
                    break;

                case Owned::kit:
                    if (casesFree)           { s.spot = "cases"; s.why = Stored::shown; casesFree = false; }
                    else                     s.why = Stored::casesTaken;
                    break;
            }
        }

        out.push_back (std::move (s));
    }

    return out;
}

bool rackShown (const std::vector<Stored>& stored)
{
    for (auto& s : stored)
        if (s.why == Stored::shown && s.spot.startsWith ("rack"))
            return true;

    return false;
}

String whyName (Stored::Why why)
{
    switch (why)
    {
        case Stored::shown:       return "shown";
        case Stored::inUse:       return "inUse";
        case Stored::rackFull:    return "rackFull";
        case Stored::wallFull:    return "wallFull";
        case Stored::casesTaken:  return "casesTaken";
        case Stored::noStorage:   return "noStorage";
    }

    return {};
}

//==============================================================================
/*  The table tests' runner. The file holds {"cases": [...]}, each case
      {"name": ..., "players": [{"key", "kind": "drum|keys|stringed|vocal", "bass": bool, "station", "wish"}],
       "steps": [{"do": "seat"} | {"do": "move", "who": key, "to": place} | {"do": "remove", "who": key} | {"do": "add", "player": {...}}]}
    and the answer is, per case, every step's result ("ok", "same", "unknownPlace", "wrongKind", "otherCannotSwap", or "seated")
    and the stations after it. A case is judged in the room it names ("room": a room id; none: the Big room). The
    expectations are the test's own (Tests/stage_places.py). The answer also carries every room's table as built in
    ("rooms": id, name, most, the places in the band strip's order with who each takes, its art id and its stool's
    spot, and the orders), which the test holds against the art's files (art/stage/solo2.json, small.json, study.json);
    "room" and "plan" are the Big room's, as before there were three.

    The storage rule's cases are beside them, {"store": [...]}, each
      {"name": ..., "space": {"rack": n, "wall": n, "cases": n},
       "owned": [{"player", "instrument", "what": "stringed|keys|kit", "standby": bool}]}
    and the answer is, per case, {"name", "rackShown": bool, "stored": [{"instrument", "spot", "why"}]}, under "store".
    Its expectations are Tests/stage_store.py's. Either list may be left out.
*/
String runTableTests (const File& in, const File& out)
{
    const auto root = JSON::parse (in);

    if (! root.isObject())
        return "could not read " + in.getFullPathName();

    const auto kindOf = [] (const String& name)
    {
        return name == "drum" ? Kind::drum : name == "keys" ? Kind::keys : name == "stringed" ? Kind::stringed : Kind::vocal;
    };
    const auto playerOf = [&] (const var& v)
    {
        Player who;
        who.key = v["key"].toString();
        who.kind = kindOf (v["kind"].toString());
        who.bassFirst = (bool) v["bass"];
        who.station = v["station"].toString();
        who.wish = v["wish"].toString();
        return who;
    };

    Array<var> answers;
    static const Array<var> noCases;

    for (const auto& c : root["cases"].isArray() ? *root["cases"].getArray() : noCases)
    {
        std::vector<Player> band;
        const auto* named = room (c["room"].toString());
        const auto& table = named != nullptr ? *named : bigRoom();

        for (const auto& v : *c["players"].getArray())
            band.push_back (playerOf (v));

        Array<var> results;

        for (const auto& step : *c["steps"].getArray())
        {
            const auto what = step["do"].toString();
            String result = "seated";

            const auto indexOf = [&band] (const String& key) { for (int i = 0; i < (int) band.size(); ++i) if (band[(size_t) i].key == key) return i; return -1; };

            if (what == "move")
            {
                switch (move (table, band, indexOf (step["who"].toString()), step["to"].toString()))
                {
                    case Move::ok:               result = "ok"; break;
                    case Move::same:             result = "same"; break;
                    case Move::unknownPlace:     result = "unknownPlace"; break;
                    case Move::wrongKind:        result = "wrongKind"; break;
                    case Move::otherCannotSwap:  result = "otherCannotSwap"; break;
                }
            }
            else if (what == "remove")
            {
                if (const auto i = indexOf (step["who"].toString()); i >= 0)
                    band.erase (band.begin() + i);
            }
            else if (what == "add")
            {
                band.push_back (playerOf (step["player"]));
            }

            seat (table, band);   // (after every step, as the engine does after every change)

            auto* o = new DynamicObject();
            o->setProperty ("result", result);
            auto* stations = new DynamicObject();

            for (auto& who : band)
                stations->setProperty (who.key, who.station);

            o->setProperty ("stations", var (stations));
            results.add (var (o));
        }

        auto* answer = new DynamicObject();
        answer->setProperty ("name", c["name"]);
        answer->setProperty ("room", table.roomId);
        answer->setProperty ("steps", results);
        answers.add (var (answer));
    }

    // the tables of places themselves, so the test can hold each against the art's file while they are copied here by hand
    const auto listOf = [] (const StringArray& ids) { Array<var> list; for (auto& id : ids) list.add (id); return var (list); };
    const auto tableOf = [&listOf] (const Plan& r)
    {
        Array<var> places;

        for (auto& s : r.stations)
        {
            auto* place = new DynamicObject();
            place->setProperty ("id", s.id);
            place->setProperty ("name", s.name);
            place->setProperty ("art", s.art);
            place->setProperty ("stool", s.stool);
            Array<var> takes;

            for (auto kind : s.takes)
                takes.add (kindName (kind));

            place->setProperty ("takes", takes);
            places.add (var (place));
        }

        auto* prefer = new DynamicObject();
        prefer->setProperty ("drums", listOf (r.drums));
        prefer->setProperty ("keys", listOf (r.keys));
        prefer->setProperty ("guitar", listOf (r.guitar));
        prefer->setProperty ("bass", listOf (r.bass));
        prefer->setProperty ("vocals", listOf (r.vocals));

        auto* table = new DynamicObject();
        table->setProperty ("room", r.roomId);
        table->setProperty ("name", r.name);
        table->setProperty ("most", r.most);
        table->setProperty ("stations", places);
        table->setProperty ("prefer", var (prefer));
        return var (table);
    };

    Array<var> tables;

    for (auto& r : rooms())
        tables.add (tableOf (r));

    // the storage rule (stage::store), by table
    Array<var> storeAnswers;

    for (const auto& c : root["store"].isArray() ? *root["store"].getArray() : noCases)
    {
        std::vector<Owned> owned;

        if (c["owned"].isArray())
            for (const auto& v : *c["owned"].getArray())
            {
                Owned thing;
                thing.player = v["player"].toString();
                thing.instrument = v["instrument"].toString();
                const auto what = v["what"].toString();
                thing.what = what == "kit" ? Owned::kit : what == "keys" ? Owned::keys : Owned::stringed;
                thing.standby = (bool) v["standby"];
                owned.push_back (thing);
            }

        Space space;
        space.rack = (int) c["space"]["rack"];
        space.wall = (int) c["space"]["wall"];
        space.cases = (int) c["space"]["cases"];

        const auto stored = store (owned, space);
        Array<var> list;

        for (auto& s : stored)
        {
            auto* o = new DynamicObject();
            o->setProperty ("instrument", s.instrument);
            o->setProperty ("spot", s.spot);
            o->setProperty ("why", whyName (s.why));
            list.add (var (o));
        }

        auto* answer = new DynamicObject();
        answer->setProperty ("name", c["name"]);
        answer->setProperty ("rackShown", rackShown (stored));
        answer->setProperty ("stored", list);
        storeAnswers.add (var (answer));
    }

    auto* doc = new DynamicObject();
    doc->setProperty ("room", bigRoom().roomId);
    doc->setProperty ("plan", tableOf (bigRoom()));
    doc->setProperty ("rooms", tables);
    doc->setProperty ("cases", answers);
    doc->setProperty ("store", storeAnswers);
    out.replaceWithText (JSON::toString (var (doc)));
    return {};
}
}
