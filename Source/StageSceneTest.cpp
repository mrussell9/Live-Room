#include "StageScene.h"
#include "StageLabels.h"

/*  The table tests' runner for StageCamera, StageScene and StageLabels (Tests/stage_scene.py; `--test-stage-scene <in> <out>`).
    The file holds { "room": {...as Room::read...}, "cases": [ {"name", "do", ...} ] } and the answer is one object per case, in
    order. It only calls the functions and writes down what they said: every expectation is the test's own. */
namespace stage::scene
{
namespace
{
var object (std::initializer_list<std::pair<const char*, var>> things)
{
    auto* o = new DynamicObject();

    for (auto& [name, value] : things)
        o->setProperty (name, value);

    return var (o);
}

var numbers (std::initializer_list<double> list)
{
    Array<var> a;

    for (auto n : list)
        a.add (n);

    return a;
}

var rectVar (Rectangle<double> r)          { return numbers ({ r.getX(), r.getY(), r.getWidth(), r.getHeight() }); }
var vecVar (Vec v)                         { return numbers ({ v.x, v.y, v.z }); }
Vec vec (const var& v)                     { return { (double) v[0], (double) v[1], (double) v[2] }; }
Point<double> point (const var& v)         { return { (double) v[0], (double) v[1] }; }
Rectangle<double> rect (const var& v)      { return v.isArray() ? Rectangle<double> ((double) v[0], (double) v[1], (double) v[2], (double) v[3]) : Rectangle<double>(); }

template <typename Type, typename Make>
std::vector<Type> all (const var& v, Make&& make)
{
    std::vector<Type> out;

    if (auto* a = v.getArray())
        for (auto& i : *a)
            out.push_back (make (i));

    return out;
}

Bounds boundsFrom (const var& v)           { return { { (double) v[0], (double) v[1], (double) v[2] }, { (double) v[3], (double) v[4], (double) v[5] } }; }

Pose pose (const var& v)
{
    Pose p;
    p.x = (double) v["pos"][0];  p.y = (double) v["pos"][1];  p.z = (double) v["pos"][2];
    p.heading = (double) v["heading"];  p.pitch = (double) v["pitch"];  p.lensMm = (double) v["lens"];
    return p;
}

// "view", "size" [w, h], and what is to be kept: "keep" (boxes) or "fitFor" (a player)
Fitted eyeOf (const var& c, const Room& room);

PlayerGear player (const var& v)
{
    PlayerGear p;
    p.id = (int) v["id"];
    p.station = v["station"].toString();
    const auto kind = v["kind"].toString();
    p.kind = kind == "drum" ? Kind::drum : kind == "keys" ? Kind::keys : kind == "stringed" ? Kind::stringed : Kind::vocal;
    p.gear = all<Gear> (v["gear"], [] (const var& g)
    {
        const auto type = g["type"].toString();
        return Gear { (int) g["id"], type == "kit" ? Gear::Type::kit : type == "keys" ? Gear::Type::keys : type == "mic" ? Gear::Type::mic : Gear::Type::strings,
                      g["item"].toString(), g["amp"].toString(), (bool) g["live"] };
    });
    return p;
}

Fitted eyeOf (const var& c, const Room& room)
{
    auto keep = all<Bounds> (c["keep"], boundsFrom);

    if (c.hasProperty ("fitFor"))
        keep = keepFor (room, player (c["fitFor"]));

    return fit (pose (c["view"]), keep, (double) c["size"][0], (double) c["size"][1], {}, c.hasProperty ("widest") ? (double) c["widest"] : 14.0);
}

var eyeVar (const Fitted& f)
{
    return object ({ { "lens", f.eye.pose.lensMm }, { "shift", numbers ({ f.eye.shiftX, f.eye.shiftY }) }, { "whole", f.whole } });
}

var hitVar (const Hit& h, const std::vector<Piece>& pieces)
{
    if (h.piece < 0)
        return {};

    auto& p = pieces[(size_t) h.piece];
    return object ({ { "spot", p.spot }, { "item", p.item }, { "part", h.part }, { "owner", p.ownerId }, { "distance", h.distance }, { "where", vecVar (h.where) } });
}

var run (const var& c, const Room& room)
{
    const auto what = c["do"].toString();

    if (what == "fit")                  // the lens, and where points of the room land
    {
        const auto f = eyeOf (c, room);
        Array<var> spots;

        for (auto& p : all<Vec> (c["points"], vec))
        {
            const auto s = f.eye.project (p);
            spots.add (s.has_value() ? numbers ({ s->at.x, s->at.y, s->depth }) : var());
        }

        return object ({ { "eye", eyeVar (f) }, { "points", spots } });
    }

    if (what == "rays")                 // the ray through points of the room area
    {
        const auto f = eyeOf (c, room);
        Array<var> rays;

        for (auto& p : all<Point<double>> (c["at"], point))
        {
            const auto ray = f.eye.through (p);
            rays.add (object ({ { "from", vecVar (ray.from) }, { "along", vecVar (ray.along) }, { "place", placeUnder (room, ray) } }));
        }

        return object ({ { "rays", rays } });
    }

    if (what == "shape")                // one shape and some rays
    {
        String error;
        auto* holder = new DynamicObject();
        holder->setProperty ("spots", Array<var> { object ({ { "id", "s" } }) });
        holder->setProperty ("items", Array<var> { object ({ { "id", "i" }, { "shapes", Array<var> { c["shape"] } } }) });
        const auto r = Room::read (var (holder), error);
        Array<var> met;

        for (auto& ray : all<Ray> (c["rays"], [] (const var& v) { const auto d = vec (v[1]); return Ray { vec (v[0]), d * (1.0 / d.length()) }; }))
        {
            const auto t = error.isEmpty() ? r.items.front().shapes.front().meets (ray) : std::nullopt;
            met.add (t.has_value() ? var (*t) : var());
        }

        return object ({ { "met", met }, { "error", error } });
    }

    const auto band = all<PlayerGear> (c["band"], player);
    const auto pieces = sceneFor (room, band);

    if (what == "scene")
    {
        Array<var> list, keeps;

        for (auto& p : pieces)
            list.add (object ({ { "spot", p.spot }, { "item", p.item }, { "owner", p.ownerId }, { "member", p.memberId }, { "wanted", p.wanted }, { "station", p.station } }));

        for (auto& who : band)
        {
            Array<var> boxes;

            for (auto& b : keepFor (room, who))
                boxes.add (numbers ({ b.lo.x, b.lo.y, b.lo.z, b.hi.x, b.hi.y, b.hi.z }));

            keeps.add (boxes);
        }

        return object ({ { "pieces", list }, { "keep", keeps } });
    }

    if (what == "strip")
        return object ({ { "order", stripOrder (room, eightPlaces(), eyeOf (c, room).eye).joinIntoString (" ") } });

    if (what == "pick")                 // "at": points; "station": the viewed place, if any
    {
        const auto f = eyeOf (c, room);
        const auto station = c["station"].toString();
        Array<var> hits, areas;

        for (auto& p : all<Point<double>> (c["at"], point))
            hits.add (hitVar (station.isNotEmpty() ? pickInPlace (room, pieces, f.eye, p, station) : pick (room, pieces, f.eye.through (p)), pieces));

        for (auto& piece : pieces)
            if (station.isNotEmpty() && piece.station == station)
                for (auto& a : pedalAreas (room, piece, f.eye))
                    areas.add (object ({ { "pedal", a.pedal }, { "corners", Array<var> { numbers ({ a.corners[0].x, a.corners[0].y }), numbers ({ a.corners[1].x, a.corners[1].y }),
                                                                                         numbers ({ a.corners[2].x, a.corners[2].y }), numbers ({ a.corners[3].x, a.corners[3].y }) } } }));

        return object ({ { "hits", hits }, { "areas", areas }, { "eye", eyeVar (f) } });
    }

    if (what == "labels")
    {
        const auto controls = all<LabelControl> (c["controls"], [] (const var& v)
        {
            using Place = LabelControl::Place;
            const auto place = v["place"].toString();
            LabelControl l;
            l.id = v["id"].toString();
            l.place = place == "upper" ? Place::upper : place == "beside" ? Place::beside : place == "right" ? Place::right : place == "onWord" ? Place::onWord
                    : place == "foot" ? Place::foot : Place::lower;
            l.at = point (v["at"]);
            l.reach = (double) v["reach"];
            l.print = rect (v["print"]);
            l.chosen = rect (v["chosen"]);
            l.capital = (double) v["capital"];
            l.cryptic = (bool) v["cryptic"];
            l.hidden = (bool) v["hidden"];
            l.known = ! v.hasProperty ("known") || (bool) v["known"];
            l.nameWidth = (double) v["nameWidth"];
            l.valueWidth = (double) v["valueWidth"];
            return l;
        });
        const auto labels = placeLabels (controls, rect (c["safe"]), (double) c["farEdge"], all<Rectangle<double>> (c["others"], rect), all<Rectangle<double>> (c["taken"], rect),
                                         c.hasProperty ("pointed") ? (int) c["pointed"] : -1);
        Array<var> shown, leftOut;

        for (auto& l : labels.shown)
            shown.add (object ({ { "id", controls[(size_t) l.control].id }, { "what", l.what == PedalLabel::What::name ? "name" : l.what == PedalLabel::What::value ? "value" : "both" },
                                 { "box", rectVar (l.box) }, { "covers", l.covers }, { "line", l.line } }));

        for (auto i : labels.leftOut)
            leftOut.add (controls[(size_t) i].id);

        return object ({ { "ownNames", labels.ownNames }, { "shown", shown }, { "leftOut", leftOut } });
    }

    return object ({ { "error", "not known: " + what } });
}
}

String runSceneTests (const File& in, const File& out)
{
    const auto root = JSON::parse (in);

    if (! root.isObject() || ! root["cases"].isArray())
        return "could not read " + in.getFullPathName();

    String error;
    const auto room = Room::read (root["room"], error);
    Array<var> answers;

    for (auto& c : *root["cases"].getArray())
    {
        String ownError;
        answers.add (run (c, c.hasProperty ("room") ? Room::read (c["room"], ownError) : room));   // (a case may bring a room of its own)
    }

    out.replaceWithText (JSON::toString (object ({ { "roomError", error }, { "answers", answers } })));
    return {};
}

}
