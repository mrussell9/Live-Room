#include "StagePlaces.h"

namespace stage
{
namespace
{
Plan makePlan()
{
    // art/stage/room.json, room "woodroom-a" (2026-12-08): ids, names (Design/03-stage.md P14), kinds, and each place's side
    // across the picture, from where its spots stand (x below -0.6 m left, above 0.6 m right, else the middle; the booth is apart).
    Plan p;
    p.roomId = "woodroom-a";
    p.stations = {
        { "d1", "Drum riser",       Kind::drum,      0 },
        { "d2", "Second kit",       Kind::drum,     -1 },
        { "k1", "Right keys",       Kind::keys,      1 },
        { "k2", "Left keys",        Kind::keys,     -1 },
        { "s1", "Left wall",        Kind::stringed, -1 },
        { "s2", "Right wall",       Kind::stringed,  1 },
        { "s3", "Front left",       Kind::stringed, -1 },
        { "s4", "Front right",      Kind::stringed,  1 },
        { "s5", "Front middle",     Kind::stringed,  0 },
        { "s6", "Beside the drums", Kind::stringed,  1 },
        { "v1", "Front mic 2",      Kind::vocal,     0 },
        { "v2", "Front mic 3",      Kind::vocal,     0 },
        { "v3", "Front mic 1",      Kind::vocal,    -1 },
        { "v4", "Vocal booth",      Kind::vocal,     2 },   // (apart from the room: never taken by side, only by the order)
    };
    p.drums  = { "d1", "d2" };
    p.keys   = { "k1", "k2" };
    p.guitar = { "s3", "s4", "s1", "s2", "s5", "s6" };
    p.bass   = { "s4", "s6", "s2", "s1", "s3", "s5" };   // Front right first (owner, 2026-12-08)
    p.vocals = { "v1", "v2", "v3", "v4" };
    // A singer with every singer place taken (Design/03-stage.md P5): the guitar and bass places first, as there are six and a band
    // seldom fills more than three, starting from Front middle (the front row's centre) and then those a guitarist or bassist takes
    // last; then keys; the drum places last, since a singer on the drum riser reads wrong.
    p.singerFallback = { "s5", "s1", "s2", "s6", "s3", "s4", "k2", "k1", "d2", "d1" };
    return p;
}

Plan makeEightPlaces()
{
    // art/stage/study.json's stations (2026-12-09), in the order of the band strip. The ids say where a place is (l and r from
    // beside the riser to the front, r4 added after), because a session keeps them and the art's say what stood there first.
    const std::vector<Kind> floor { Kind::stringed, Kind::keys, Kind::vocal };
    Plan p;
    p.roomId = "woodroom-b";
    p.stations = {
        { "l2", "Front left",         Kind::stringed, -1, floor, "g1" },
        { "l1", "Back left",          Kind::stringed, -1, floor, "b1" },
        { "l3", "Front middle left",  Kind::stringed, -1, floor, "v1" },
        { "d1", "Drum riser",         Kind::drum,      0, { Kind::drum }, "d1" },
        { "r3", "Front middle right", Kind::stringed,  1, floor, "v2" },
        { "r1", "Back right",         Kind::stringed,  1, floor, "k1" },
        { "r4", "Middle right",       Kind::stringed,  1, floor, "m1" },
        { "r2", "Front right",        Kind::stringed,  1, floor, "g2" },
    };
    // Design/03-stage.md R1: the owner's band of eight lands as in the approved picture.
    p.drums  = { "d1" };
    p.guitar = { "l2", "r2", "r4", "r3", "l3", "r1", "l1" };
    p.bass   = { "l1", "r4", "r1", "r2", "l2", "l3", "r3" };
    p.keys   = { "r1", "l1", "r4", "r2", "l2", "r3", "l3" };
    p.vocals = { "l3", "r3", "r4", "r2", "l2", "r1", "l1" };
    p.seatsOldSessionsBySide = false;      // (owner, 2026-12-09: Design/03-stage.md Q1)
    return p;
}

int sideOf (float oldX)
{
    if (! std::isfinite (oldX))
        return 0;

    return oldX < 0.40f ? -1 : oldX > 0.60f ? 1 : 0;
}
}

const Plan& plan()
{
    static const Plan p = makePlan();
    return p;
}

const Plan& eightPlaces()
{
    static const Plan p = makeEightPlaces();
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
    if (! s.takes.empty())
        return std::find (s.takes.begin(), s.takes.end(), kind) != s.takes.end();

    return kind == Kind::vocal || s.kind == kind;
}

String firstFree (const Plan& p, const Player& who, const StringArray& taken)
{
    const auto isFree = [&] (const String& id) { auto* s = p.find (id); return s != nullptr && accepts (*s, who.kind) && ! taken.contains (id); };

    if (who.wish.isNotEmpty() && isFree (who.wish))
        return who.wish;

    for (auto& id : p.orderFor (who.kind, who.bassFirst))
        if (isFree (id))
            return id;

    if (who.kind == Kind::vocal)
        for (auto& id : p.singerFallback)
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

    // 2. everyone else, in the band's order: a player from a session saved before places first tries the side of the room
    //    they stood on, then the middle (drummers excepted); then (anyone) the order of preference and a singer's fallback;
    //    else not in the room
    for (auto& who : band)
    {
        if (who.station.isNotEmpty())
            continue;

        // (not a drummer: the Drum riser comes first wherever they stood, or a band's only drummer who stood to the left
        //  would be put at the Second kit, which has no kit of its own, beside an empty riser)
        if (p.seatsOldSessionsBySide && who.fromOldSession && who.kind != Kind::drum)
        {
            const auto side = sideOf (who.oldX);

            for (const auto wanted : { side, 0 })
                for (auto& id : p.orderFor (who.kind, who.bassFirst))
                    if (auto* s = p.find (id); who.station.isEmpty() && s != nullptr && s->side == wanted && ! taken.contains (id))
                        who.station = id;
        }

        if (who.station.isEmpty())
            who.station = firstFree (p, who, taken);

        if (who.station.isNotEmpty())
            taken.add (who.station);
    }

    for (auto& who : band)
    {
        who.fromOldSession = false;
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

    // A singer takes a drum, keys or guitar and bass place only when it is free (Stands at lists only free ones, P6): never
    // by putting its player at a singer place or out of the room. (Not where places list who they take: a singer and a
    // guitarist at two floor places simply change over.)
    if (target->takes.empty() && mover.kind == Kind::vocal && target->kind != Kind::vocal)
        return Move::otherCannotSwap;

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

String kindWords (Kind k)
{
    switch (k)
    {
        case Kind::drum:      return "drum";
        case Kind::keys:      return "keys";
        case Kind::stringed:  return "guitar and bass";
        case Kind::vocal:     return "singer";
    }

    return {};
}

String placesTitle (Kind k)
{
    const auto w = kindWords (k);
    return w.substring (0, 1).toUpperCase() + w.substring (1) + " places";
}

String playerWord (Kind k)
{
    switch (k)
    {
        case Kind::drum:      return "a drummer";
        case Kind::keys:      return "a keyboard player";
        case Kind::stringed:  return "a guitarist or bassist";
        case Kind::vocal:     return "a singer";
    }

    return {};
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
      {"name": ..., "players": [{"key", "kind": "drum|keys|stringed|vocal", "bass": bool, "station", "wish", "old": bool, "x": number}],
       "steps": [{"do": "seat"} | {"do": "move", "who": key, "to": place} | {"do": "remove", "who": key} | {"do": "add", "player": {...}}]}
    and the answer is, per case, every step's result ("ok", "same", "unknownPlace", "wrongKind", "otherCannotSwap", or "seated")
    and the stations after it. The expectations are the test's own (Tests/stage_places.py). The answer also carries the
    table of places as built in ("plan"), which the test holds against art/stage/room.json.
*/
String runTableTests (const File& in, const File& out)
{
    const auto root = JSON::parse (in);

    if (! root.isObject())
        return "could not read " + in.getFullPathName();

    const auto& room = root["room"].toString() == "eight" ? eightPlaces() : plan();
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
        who.fromOldSession = (bool) v["old"];
        who.oldX = v.hasProperty ("x") ? (float) (double) v["x"] : 0.5f;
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

    // the table of places itself, so the test can hold it against art/stage/room.json while it is copied here by hand
    const auto listOf = [] (const StringArray& ids) { Array<var> list; for (auto& id : ids) list.add (id); return var (list); };
    Array<var> places;

    for (auto& s : room.stations)
    {
        auto* place = new DynamicObject();
        place->setProperty ("id", s.id);
        place->setProperty ("name", s.name);
        place->setProperty ("kind", kindName (s.kind));
        place->setProperty ("side", s.side);

        if (! s.takes.empty())
        {
            Array<var> takes;

            for (auto kind : s.takes)
                takes.add (kindName (kind));

            place->setProperty ("takes", takes);
            place->setProperty ("art", s.art);
        }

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
    table->setProperty ("singerFallback", listOf (room.singerFallback));

    auto* doc = new DynamicObject();
    doc->setProperty ("room", room.roomId);
    doc->setProperty ("plan", var (table));
    doc->setProperty ("cases", answers);
    out.replaceWithText (JSON::toString (var (doc)));
    return {};
}
}
