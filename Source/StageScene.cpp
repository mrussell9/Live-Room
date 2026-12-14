#include "StageScene.h"
#include "StageLabels.h"

namespace stage::scene
{

//======================================================================================================================
// the room

static Vec turned (Vec v, double degrees)
{
    const auto a = degreesToRadians (degrees), c = std::cos (a), s = std::sin (a);
    return { v.x * c - v.y * s, v.x * s + v.y * c, v.z };
}

Vec Frame::out (Vec local) const        { return turned (local, yaw) + at; }
Vec Frame::in (Vec room) const          { return turned (room - at, -yaw); }
Vec Frame::turnedIn (Vec d) const       { return turned (d, -yaw); }

const Item* Room::item (const String& itemId) const
{
    for (auto& i : items)
        if (i.id == itemId)
            return &i;

    return nullptr;
}

const Spot* Room::spot (const String& spotId) const
{
    for (auto& s : spots)
        if (s.id == spotId)
            return &s;

    return nullptr;
}

static Vec vecOf (const var& v)
{
    return v.isArray() && v.size() == 3 ? Vec { (double) v[0], (double) v[1], (double) v[2] } : Vec();
}

static Bounds boundsOf (const var& v)
{
    return v.isArray() && v.size() == 6 ? Bounds { { (double) v[0], (double) v[1], (double) v[2] }, { (double) v[3], (double) v[4], (double) v[5] } } : Bounds();
}

static const Array<var>& listOf (const var& v)
{
    static const Array<var> none;
    return v.isArray() ? *v.getArray() : none;
}

Room Room::read (const var& v, String& error)
{
    Room r;
    error = {};
    r.id = v["id"].toString();

    for (auto& s : listOf (v["spots"]))
        r.spots.push_back ({ s["id"].toString(), s["station"].toString(), s["kind"].toString(), s["house"].toString(), { vecOf (s["pos"]), (double) s["yaw"] } });

    for (auto& i : listOf (v["items"]))
    {
        Item item;
        item.id = i["id"].toString();
        item.kind = i["kind"].toString();
        item.keep = boundsOf (i["keep"]);
        item.deck = boundsOf (i["deck"]);

        for (auto& p : listOf (i["pedals"]))
            item.pedals.push_back ({ p["id"].toString(), (double) p["x0"], (double) p["x1"] });

        for (auto& s : listOf (i["shapes"]))
        {
            Shape shape;
            const auto type = s["type"].toString();
            shape.part = s["part"].toString();

            if (type == "box")
            {
                shape.a = vecOf (s["at"]);
                shape.b = vecOf (s["size"]);
                shape.tilt = (double) s["tilt"];
            }
            else if (type == "capsule" || type == "cylinder")
            {
                shape.type = type == "capsule" ? Shape::Type::capsule : Shape::Type::cylinder;
                shape.a = vecOf (s["from"]);
                shape.b = vecOf (s["to"]);
                shape.radius = (double) s["radius"];
            }
            else
            {
                error = item.id + " has a shape of a kind not known: \"" + type + "\"";
            }

            item.shapes.push_back (shape);
        }

        r.items.push_back (item);
    }

    for (auto& p : listOf (v["patches"]))
    {
        Patch patch { p["station"].toString(), (double) p["z"], {} };

        for (auto& c : listOf (p["edge"]))
            patch.edge.push_back ({ (double) c[0], (double) c[1] });

        r.patches.push_back (patch);
    }

    if (auto* tags = v["tags"].getDynamicObject())
        for (auto& t : tags->getProperties())
            r.tags[t.name.toString()] = vecOf (t.value);

    for (auto& s : r.spots)
        if (s.house.isNotEmpty() && r.item (s.house) == nullptr)
            error = s.id + "'s own item is not in the room's items: " + s.house;

    if (r.spots.empty() || r.items.empty())
        error = "no spots or no items";

    if (error.isNotEmpty())
        return {};

    return r;
}

//======================================================================================================================
// the band on the spots

String boardFor (const String& amp)
{
    if (amp.startsWith ("toneking"))    return "board_toneking";
    if (amp.startsWith ("nolly"))       return "board_nolly";
    if (amp.startsWith ("darkglass"))   return amp.endsWith ("vdu") ? "board_darkglass_vdu" : "board_darkglass_b7k";
    return {};
}

// the item, or another model of its kind that the art does have (electric for electric, bass for bass, kit for kit)
static String drawable (const Room& room, const String& item)
{
    if (item.isEmpty() || room.item (item) != nullptr)
        return item;

    for (const auto& kind : { StringArray { "strat", "lespaul", "es335" }, StringArray { "pbass", "pjbass" }, StringArray { "drums_blue", "drums_black" } })
        if (kind.contains (item))
            for (auto& other : kind)
                if (room.item (other) != nullptr)
                    return other;

    return {};
}

static std::vector<const Gear*> ofType (const PlayerGear& who, Gear::Type type)
{
    std::vector<const Gear*> out;

    for (auto& g : who.gear)
        if (g.type == type)
            out.push_back (&g);

    return out;
}

static std::vector<const Spot*> spotsOf (const Room& room, const String& station, const String& kind)
{
    std::vector<const Spot*> out;

    for (auto& s : room.spots)
        if (s.station == station && s.kind == kind)
            out.push_back (&s);

    return out;
}

std::vector<Piece> sceneFor (const Room& room, const std::vector<PlayerGear>& band)
{
    std::vector<Piece> out;

    for (auto& s : room.spots)
    {
        const auto put = [&] (const String& wanted, int ownerId, int memberId)
        {
            if (const auto item = drawable (room, wanted); item.isNotEmpty())
                out.push_back ({ s.id, item, s.station, ownerId, memberId, s.frame, item != wanted ? wanted : String() });
            else if (s.house.isNotEmpty())
                out.push_back ({ s.id, s.house, s.station, ownerId, 0, s.frame, wanted });
        };

        const PlayerGear* who = nullptr;

        for (auto& p : band)
            if (p.station.isNotEmpty() && p.station == s.station)
            {
                who = &p;
                break;
            }

        if (who == nullptr)
        {
            put ({}, 0, 0);
            continue;
        }

        const auto only = [&] (Gear::Type type)
        {
            const auto all = ofType (*who, type);

            if (! all.empty())
                put (all.front()->item, who->id, all.front()->id);
            else if (s.house.isNotEmpty())
                put ({}, who->id, 0);
        };

        if (s.kind == "kit")
        {
            only (Gear::Type::kit);
        }
        else if (s.kind == "mic")
        {
            only (Gear::Type::mic);
        }
        else if (s.kind == "keys")
        {
            only (Gear::Type::keys);                   // (a player with a keyboard is a keyboard player, unless they drum)
        }
        else if (who->kind == Kind::stringed)          // a stand, the amp, the board
        {
            const auto strings = ofType (*who, Gear::Type::strings);
            const auto live = std::find_if (strings.begin(), strings.end(), [] (const Gear* g) { return g->live; });

            if (s.kind == "stand")
            {
                const auto stands = spotsOf (room, s.station, "stand");
                const auto index = (size_t) std::distance (stands.begin(), std::find (stands.begin(), stands.end(), &s));
                const Gear* on = index < strings.size() ? strings[index] : nullptr;

                // the live one is always drawn: past the last stand it takes that stand
                if (index + 1 == stands.size() && live != strings.end() && (size_t) std::distance (strings.begin(), live) > index)
                    on = *live;

                if (on != nullptr)
                    put (on->item, who->id, on->id);
            }
            else if (s.kind == "amp" || s.kind == "board")
            {
                const Gear* through = live != strings.end() && (*live)->amp.isNotEmpty() ? *live : nullptr;

                // (with one live that has no amp, an acoustic: bare floor, Design/03-stage.md Q7; with none live, the first that has one)
                if (live == strings.end())
                    for (auto* g : strings)
                        if (through == nullptr && g->amp.isNotEmpty())
                            through = g;

                if (through != nullptr)
                    put (s.kind == "amp" ? through->amp : boardFor (through->amp), who->id, through->id);
            }
        }
    }

    return out;
}

std::vector<Bounds> keepFor (const Room& room, const PlayerGear& who)
{
    std::vector<Bounds> out;
    const auto has = [&who] (Gear::Type t) { return ! ofType (who, t).empty(); };
    const auto strings = (int) ofType (who, Gear::Type::strings).size();
    auto stands = 0;

    for (auto& s : room.spots)
    {
        if (s.station != who.station)
            continue;

        const auto wanted = s.kind == "kit"   ? who.kind == Kind::drum
                          : s.kind == "mic"   ? has (Gear::Type::mic)
                          : s.kind == "keys"  ? who.kind == Kind::keys
                          : s.kind == "stand" ? who.kind == Kind::stringed && stands++ < strings
                                              : who.kind == Kind::stringed;       // the amp, the board

        if (! wanted)
            continue;

        std::vector<Vec> corners;

        for (auto& item : room.items)
            if (item.kind == s.kind)
                for (int i = 0; i < 8; ++i)
                    corners.push_back (s.frame.out (item.keep.corner (i)));

        if (! corners.empty())
            out.push_back (Bounds::around (corners));
    }

    return out;
}

StringArray stripOrder (const Room& room, const Plan& plan, const Eye& eye)
{
    std::vector<std::pair<double, String>> across;

    for (auto& s : plan.stations)
    {
        const auto tag = room.tags.find (s.id);
        const auto spot = tag != room.tags.end() ? eye.project (tag->second) : std::nullopt;
        across.push_back ({ spot.has_value() ? spot->at.x : std::numeric_limits<double>::max(), s.id });
    }

    std::stable_sort (across.begin(), across.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    StringArray out;

    for (auto& a : across)
        out.add (a.second);

    return out;
}

//======================================================================================================================
// pointing

static std::optional<double> meetsBox (Vec from, Vec along, Vec half)
{
    auto near = 0.0, far = std::numeric_limits<double>::max();

    for (const auto& [f, a, h] : { std::tuple (from.x, along.x, half.x), std::tuple (from.y, along.y, half.y), std::tuple (from.z, along.z, half.z) })
    {
        if (std::abs (a) < 1.0e-12)
        {
            if (std::abs (f) > h)
                return {};

            continue;
        }

        const auto t0 = (-h - f) / a, t1 = (h - f) / a;
        near = jmax (near, jmin (t0, t1));
        far = jmin (far, jmax (t0, t1));
    }

    return near <= far ? std::optional<double> (near) : std::nullopt;
}

static std::optional<double> meetsBall (Vec from, Vec along, Vec middle, double radius)
{
    const auto d = from - middle;
    const auto b = d.dot (along), c = d.dot (d) - radius * radius;

    if (c <= 0.0)
        return 0.0;

    const auto q = b * b - c;
    return b < 0.0 && q >= 0.0 ? std::optional<double> (-b - std::sqrt (q)) : std::nullopt;
}

static std::optional<double> meetsRound (Vec from, Vec along, Vec a, Vec b, double radius, bool flatEnds)
{
    const auto whole = b - a;
    const auto length = whole.length();

    if (length < 1.0e-9)
        return meetsBall (from, along, a, radius);

    const auto axis = whole * (1.0 / length);
    const auto d = from - a;
    const auto upFrom = d.dot (axis), upAlong = along.dot (axis);
    const auto sideFrom = d - axis * upFrom, sideAlong = along - axis * upAlong;
    std::optional<double> best;
    const auto take = [&best] (std::optional<double> t) { if (t.has_value() && *t >= 0.0 && (! best.has_value() || *t < *best)) best = t; };

    if (upFrom >= 0.0 && upFrom <= length && sideFrom.length() <= radius)
        return 0.0;

    const auto qa = sideAlong.dot (sideAlong), qb = sideFrom.dot (sideAlong), qc = sideFrom.dot (sideFrom) - radius * radius;

    if (const auto q = qb * qb - qa * qc; qa > 1.0e-12 && q >= 0.0)
        if (const auto t = (-qb - std::sqrt (q)) / qa, up = upFrom + upAlong * t; up >= 0.0 && up <= length)
            take (t);

    if (! flatEnds)
    {
        take (meetsBall (from, along, a, radius));
        take (meetsBall (from, along, b, radius));
    }
    else if (std::abs (upAlong) > 1.0e-12)
    {
        for (const auto end : { 0.0, length })
            if (const auto t = (end - upFrom) / upAlong; (sideFrom + sideAlong * t).length() <= radius)
                take (t);
    }

    return best;
}

std::optional<double> Shape::meets (const Ray& ray) const
{
    if (type != Type::box)
        return meetsRound (ray.from, ray.along, a, b, radius, type == Type::cylinder);

    // into the box's own axes: its middle, then its tilt about x taken off
    const auto t = degreesToRadians (-tilt), c = std::cos (t), s = std::sin (t);
    const auto level = [c, s] (Vec v) { return Vec { v.x, v.y * c - v.z * s, v.y * s + v.z * c }; };
    return meetsBox (level (ray.from - a), level (ray.along), b * 0.5);
}

Hit pick (const Room& room, const std::vector<Piece>& pieces, const Ray& ray, const String& onlyStation)
{
    Hit best;

    for (int i = 0; i < (int) pieces.size(); ++i)
    {
        auto& piece = pieces[(size_t) i];
        auto* item = room.item (piece.item);

        if (item == nullptr || (onlyStation.isNotEmpty() && piece.station != onlyStation))
            continue;

        const Ray local { piece.frame.in (ray.from), piece.frame.turnedIn (ray.along) };

        for (auto& shape : item->shapes)
            if (const auto t = shape.meets (local); t.has_value() && (best.piece < 0 || *t < best.distance))
                best = { i, shape.part, *t, ray.from + ray.along * *t };
    }

    return best;
}

bool PedalArea::contains (Point<double> p) const
{
    auto left = 0, right = 0;

    for (size_t i = 0; i < 4; ++i)
    {
        const auto a = corners[i], b = corners[(i + 1) % 4];
        const auto side = (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
        left += side > 0.0 ? 1 : 0;
        right += side < 0.0 ? 1 : 0;
    }

    return left == 0 || right == 0;           // (four corners of a flat piece of board: never hollow)
}

std::vector<PedalArea> pedalAreas (const Room& room, const Piece& board, const Eye& eye, double least)
{
    std::vector<PedalArea> out;
    auto* item = room.item (board.item);

    if (item == nullptr || item->pedals.empty())
        return out;

    // the deck is shared out: each pedal as far as the middle of the gap to the next, the outer ones to the deck's ends
    std::vector<size_t> order (item->pedals.size());
    std::iota (order.begin(), order.end(), (size_t) 0);
    std::sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return item->pedals[a].x0 < item->pedals[b].x0; });
    out.resize (order.size());

    for (size_t n = 0; n < order.size(); ++n)
    {
        auto& pedal = item->pedals[order[n]];
        const auto x0 = n == 0 ? jmin (item->deck.lo.x, pedal.x0) : 0.5 * (item->pedals[order[n - 1]].x1 + pedal.x0);
        const auto x1 = n + 1 == order.size() ? jmax (item->deck.hi.x, pedal.x1) : 0.5 * (pedal.x1 + item->pedals[order[n + 1]].x0);
        const auto& deck = item->deck;
        PedalArea area;
        area.pedal = pedal.id;
        const std::array<Vec, 4> flat { { { x0, deck.lo.y, deck.hi.z }, { x1, deck.lo.y, deck.hi.z }, { x1, deck.hi.y, deck.hi.z }, { x0, deck.hi.y, deck.hi.z } } };
        auto top = std::numeric_limits<double>::max(), bottom = std::numeric_limits<double>::lowest();

        for (size_t i = 0; i < 4; ++i)
        {
            const auto spot = eye.project (board.frame.out (flat[i]));

            if (! spot.has_value())
                return {};                    // (a board behind the camera has no areas)

            area.corners[i] = spot->at;
            area.middle += spot->at * 0.25;
            top = jmin (top, spot->at.y);
            bottom = jmax (bottom, spot->at.y);
        }

        if (const auto tall = bottom - top; tall < least && tall > 1.0e-6)
            for (auto& c : area.corners)
                c.y = area.middle.y + (c.y - area.middle.y) * least / tall;

        out[order[n]] = area;                 // in signal order again
    }

    return out;
}

Hit pickInPlace (const Room& room, const std::vector<Piece>& pieces, const Eye& eye, Point<double> at, const String& station)
{
    auto hit = pick (room, pieces, eye.through (at));
    const auto isItsBoard = [&] (int i)
    {
        auto* item = room.item (pieces[(size_t) i].item);
        return pieces[(size_t) i].station == station && item != nullptr && ! item->pedals.empty();
    };

    // a pedal itself was met, or something else stands in front of the board
    if (hit.piece >= 0 && (! isItsBoard (hit.piece) || hit.part.isNotEmpty()))
        return hit;

    for (int i = 0; i < (int) pieces.size(); ++i)
    {
        if (! isItsBoard (i) || (hit.piece >= 0 && hit.piece != i))
            continue;

        const PedalArea* nearestArea = nullptr;
        const auto areas = pedalAreas (room, pieces[(size_t) i], eye);

        for (auto& area : areas)              // (made taller, two areas of a board seen at an angle can overlap: the nearer middle)
            if (area.contains (at) && (nearestArea == nullptr || area.middle.getDistanceFrom (at) < nearestArea->middle.getDistanceFrom (at)))
                nearestArea = &area;

        if (nearestArea != nullptr)
        {
            hit.piece = i;
            hit.part = nearestArea->pedal;
            return hit;
        }
    }

    return hit;
}

String placeUnder (const Room& room, const Ray& ray)
{
    String best;
    auto nearest = std::numeric_limits<double>::max();

    for (auto& patch : room.patches)
    {
        if (std::abs (ray.along.z) < 1.0e-9)
            return {};

        const auto t = (patch.z - ray.from.z) / ray.along.z;

        if (t <= 0.0 || t >= nearest)
            continue;

        const auto p = ray.from + ray.along * t;
        auto inside = false;

        for (size_t i = 0, j = patch.edge.size() - 1; i < patch.edge.size(); j = i++)
        {
            const auto a = patch.edge[i], b = patch.edge[j];

            if ((a.y > p.y) != (b.y > p.y) && p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
                inside = ! inside;
        }

        if (inside)
        {
            best = patch.station;
            nearest = t;
        }
    }

    return best;
}

}
