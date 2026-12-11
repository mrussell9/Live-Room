#include "StagePlaces.h"

namespace stage
{
namespace
{
Plan makePlan()
{
    // art/stage/study.json's stations (2026-12-09), in the order of the band strip. The ids say where a place is (l and r from
    // beside the riser to the front, r4 added after), because a session keeps them and the art's say what stood there first.
    const std::vector<Kind> floor { Kind::stringed, Kind::keys, Kind::vocal };
    Plan p;
    p.roomId = "woodroom-b";
    p.stations = {
        { "l2", "Front left",         floor, "g1" },
        { "l1", "Back left",          floor, "b1" },
        { "l3", "Front middle left",  floor, "v1" },
        { "d1", "Drum riser",         { Kind::drum }, "d1" },
        { "r3", "Front middle right", floor, "v2" },
        { "r1", "Back right",         floor, "k1" },
        { "r4", "Middle right",       floor, "m1" },
        { "r2", "Front right",        floor, "g2" },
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

const Plan& plan()
{
    static const Plan p = makePlan();
    return p;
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

    // 2. everyone else, in the band's order: the first free place they take; else not in the room
    for (auto& who : band)
    {
        if (who.station.isEmpty())
        {
            who.station = firstFree (p, who, taken);

            if (who.station.isNotEmpty())
                taken.add (who.station);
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
/*  The table tests' runner. The file holds {"cases": [...]}, each case
      {"name": ..., "players": [{"key", "kind": "drum|keys|stringed|vocal", "bass": bool, "station", "wish"}],
       "steps": [{"do": "seat"} | {"do": "move", "who": key, "to": place} | {"do": "remove", "who": key} | {"do": "add", "player": {...}}]}
    and the answer is, per case, every step's result ("ok", "same", "unknownPlace", "wrongKind", "otherCannotSwap", or "seated")
    and the stations after it. The expectations are the test's own (Tests/stage_places.py). The answer also carries the
    table of places as built in ("plan"), which the test holds against art/stage/study.json.
*/
String runTableTests (const File& in, const File& out)
{
    const auto root = JSON::parse (in);

    if (! root.isObject())
        return "could not read " + in.getFullPathName();

    const auto& room = plan();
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

    for (const auto& c : *root["cases"].getArray())
    {
        std::vector<Player> band;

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
                switch (move (room, band, indexOf (step["who"].toString()), step["to"].toString()))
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

            seat (room, band);   // (after every step, as the engine does after every change)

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
        answer->setProperty ("steps", results);
        answers.add (var (answer));
    }

    // the table of places itself, so the test can hold it against art/stage/study.json while it is copied here by hand
    const auto listOf = [] (const StringArray& ids) { Array<var> list; for (auto& id : ids) list.add (id); return var (list); };
    Array<var> places;

    for (auto& s : room.stations)
    {
        auto* place = new DynamicObject();
        place->setProperty ("id", s.id);
        place->setProperty ("name", s.name);
        place->setProperty ("art", s.art);
        Array<var> takes;

        for (auto kind : s.takes)
            takes.add (kindName (kind));

        place->setProperty ("takes", takes);
        places.add (var (place));
    }

    auto* prefer = new DynamicObject();
    prefer->setProperty ("drums", listOf (room.drums));
    prefer->setProperty ("keys", listOf (room.keys));
    prefer->setProperty ("guitar", listOf (room.guitar));
    prefer->setProperty ("bass", listOf (room.bass));
    prefer->setProperty ("vocals", listOf (room.vocals));

    auto* table = new DynamicObject();
    table->setProperty ("stations", places);
    table->setProperty ("prefer", var (prefer));

    auto* doc = new DynamicObject();
    doc->setProperty ("room", room.roomId);
    doc->setProperty ("plan", var (table));
    doc->setProperty ("cases", answers);
    out.replaceWithText (JSON::toString (var (doc)));
    return {};
}
}
