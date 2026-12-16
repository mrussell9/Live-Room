#include "StageArt.h"
#include "Platform.h"
#include "Amp.h"
#include "AmpPage.h"   // (amp::findPaint: a pedal's paint, as plain values for the art's thread)
#include "Looks.h"

/*  THE ROOMS' CATALOGUE AND LAYOUTS, every system's (docs/windows-port-plan.md 2.3.1, step S3): stage.json, the band
    on the spots (layout, layoutEquipment), cropFor, artFolder and footprint. No system call. Moved here unchanged
    from Source/StageArt.cpp, which keeps the Mac's decoding and composing; Source/StageArtCommon.cpp has the Art's
    shared rules and Source/win/StageArtWin.cpp Windows' decoding and composing.
*/
namespace stage
{
//==============================================================================
// stage.json

namespace
{
Rectangle<int> rectOf (const var& v)
{
    // (a missing or null box is an empty one: stage.json may say "floor": null for a catalogue made without patches)
    if (! v.isArray() || v.size() < 4)
        return {};

    return { (int) v[0], (int) v[1], (int) v[2], (int) v[3] };
}

std::array<float, 3> threeOf (const var& v, std::array<float, 3> otherwise)
{
    if (! v.isArray() || v.size() < 3)
        return otherwise;

    return { (float) v[0], (float) v[1], (float) v[2] };
}

Kind kindOf (const String& s)
{
    return s == "drum" ? Kind::drum : s == "keys" ? Kind::keys : s == "stringed" ? Kind::stringed : Kind::vocal;
}
}

std::unique_ptr<Catalogue> Catalogue::read (const File& dir, String& error, Room room)
{
    const auto json = JSON::parse (dir.getChildFile ("stage.json"));

    if (! json.isObject())
    {
        error = "no stage.json in " + dir.getFullPathName();
        return {};
    }

    auto c = std::make_unique<Catalogue>();
    c->dir = dir;
    c->room = room;
    c->master = { 0, 0, (int) json["master"][0], (int) json["master"][1] };
    c->safe = rectOf (json["safe"]);
    if (const auto plate = json["plate"]["png"].toString(); plate.isNotEmpty())
        c->plateFile = plate;

    // the same plate at smaller sizes, if the catalogue has them ("smaller": [ { "png": "plate@60.png", "scale": 0.6 } ])
    if (auto* list = json["plate"]["smaller"].getArray())
        for (auto& v : *list)
            if (const auto scale = (double) v["scale"]; scale > 0.0 && scale < 1.0 && dir.getChildFile (v["png"].toString()).existsAsFile())
                c->smallerPlates.push_back ({ v["png"].toString(), scale });

    // what stands in for an item the catalogue has no picture of in a spot, in the order to try them; and the plain,
    // unbranded gear for a plugin the app does not know (docs/stage-photoreal-plan.md 10.4)
    if (auto* standIns = json["standIn"].getDynamicObject())
        for (auto& item : standIns->getProperties())
            if (auto* list = item.value.getArray())
                for (auto& other : *list)
                    c->standIn[item.name.toString()].add (other.toString());

    if (auto* plain = json["plain"].getDynamicObject())
        for (auto& kind : plain->getProperties())
            c->plain[kind.name.toString()] = kind.value.toString();

    // which picture of the leads goes with an amp as drawn, or with an amp and one board ("<amp>+<board>")
    if (auto* leads = json["leads"].getDynamicObject())
        for (auto& amp : leads->getProperties())
            c->leads[amp.name.toString()] = amp.value.toString();

    c->masterPerPt = (float) c->safe.getWidth() / 816.0f;   // (art/stage/room.json tags.safeWidthPt: the smallest room)

    if (auto* list = json["stations"].getArray())
        for (auto& s : *list)
        {
            Place p;
            p.id = s["id"].toString();
            p.name = s["name"].toString();
            p.kind = kindOf (s["kind"].toString());
            // (a catalogue still being made can lack a place's tag: it is not used, and the room keeps its older picture.
            //  The equipment room has no name tags)
            const auto tagged = s["tagAnchor"].isArray() && s["tagAnchor"].size() >= 2;

            if (! tagged && room == Room::live)
            {
                error = "stage.json has no name tag for " + p.id + " (is the catalogue still being made?)";
                return {};
            }

            if (tagged)
                p.tagAnchor = { (float) s["tagAnchor"][0], (float) s["tagAnchor"][1] };

            p.tagFloats = (bool) s["tagFloats"];
            p.tagWidthPt = s["tagWidth"].isVoid() || s["tagWidth"].isUndefined() ? 120.0f : (float) s["tagWidth"];
            p.cue = s["cue"].toString();
            if (s["floor"].isObject())   // (null: this catalogue has no floor patch for the place)
            {
                p.floorFile = s["floor"]["png"].toString();
                p.floorBox = rectOf (s["floor"]["box"]);
            }

            c->places.push_back (p);
        }

    if (auto* list = json["spots"].getArray())
        for (auto& s : *list)
            c->spots.push_back ({ s["id"].toString(), s["station"].toString(), s["kind"].toString(), s["house"].toString(), (int) s["order"] });

    if (auto* cues = json["cues"].getDynamicObject())
        for (auto& cue : cues->getProperties())
            c->spots.push_back ({ cue.name.toString(), cue.name.toString().fromFirstOccurrenceOf (".", false, false), "cue", {}, (int) cue.value["order"] });

    if (auto* spots = json["layers"].getDynamicObject())
        for (auto& spot : spots->getProperties())
            if (auto* items = spot.value.getDynamicObject())
                for (auto& item : items->getProperties())
                {
                    const auto& v = item.value;
                    Layer l;
                    l.box = rectOf (v["box"]);
                    l.shadowBox = rectOf (v["shadowBox"]);
                    l.hitBox = v["hitBox"].isArray() ? rectOf (v["hitBox"]) : l.box;
                    l.hitScale = v.hasProperty ("hitScale") ? jmax (1, (int) v["hitScale"]) : 4;
                    // (docs/room-pedals-plan.md section 7: three words a pedal's body may have, and the paint's colours)
                    l.paint = (bool) v["paint"];
                    l.shadowFile = v["shadow"].toString();
                    l.hitFile = v["hit"].toString();
                    l.lightColour = threeOf (v["lightColour"], l.lightColour);
                    l.sheenColour = threeOf (v["sheenColour"], l.sheenColour);
                    c->layers[spot.name.toString()][item.name.toString()] = l;
                }

    // the pedals block: a rig's pedals lie loose on the "pedal" spots, and nam_board_<n> is their leads (Catalogue::pedals)
    if (const auto& block = json["pedals"]; block.isObject())
    {
        c->pedals = true;

        const auto& t = block["tint"];
        auto& tint = c->tint;

        if (t.hasProperty ("headroom"))   tint.headroom = (float) t["headroom"];
        if (t.hasProperty ("lift"))       tint.lift = (float) t["lift"];
        if (t["curve"].hasProperty ("max"))   tint.curveMax = (float) t["curve"]["max"];

        if (auto* values = t["curve"]["values"].getArray())
            for (auto& v : *values)
                tint.curve.push_back ((float) v);

        if (const auto& grade = t["grade"]; grade.isObject())   // (the trial's form: the grade on the curve's display values)
        {
            tint.graded = true;
            tint.gain = threeOf (grade["gain"], tint.gain);

            if (grade["fade"].isArray() && grade["fade"].size() >= 2)
            {
                tint.fadeFrom = (float) grade["fade"][0];
                tint.fadeTo = (float) grade["fade"][1];
            }

            if (grade.hasProperty ("high"))   tint.high = (float) grade["high"];
        }

        // A block whose tint cannot be used: the catalogue is still read (the room, the amps, the instruments), and the
        // rigs that have pedals are drawn without pedals, chain or leads (layout's all or nothing), never untinted
        if (! tint.ok())
            Logger::writeToLog ("stage.json: its pedals block has no tint that can be used; no rig's pedals are drawn");
    }

    std::stable_sort (c->spots.begin(), c->spots.end(), [] (const Spot& a, const Spot& b) { return a.order < b.order; });

    if (c->master.isEmpty() || c->safe.isEmpty() || c->places.empty())
    {
        error = "stage.json has no master, safe frame or places";
        return {};
    }

    // the equipment room (revision T) is one place and has no table to be held against; a live room's catalogue is not one
    if (room == Room::equipment)
    {
        // (revision U's set lists its three places as stations of their own, eq1 to eq3, beside the room's "eq": they are
        //  where pieces stand, and the room stays one place)
        c->places.erase (std::remove_if (c->places.begin(), c->places.end(), [] (const Place& p)
                                         { return p.id.startsWith ("eq") && p.id.length() == 3 && CharacterFunctions::isDigit (p.id[2]); }),
                         c->places.end());

        if (c->places.size() != 1 || c->places.front().id != "eq")
        {
            error = "stage.json is not an equipment room's: its one place must be \"eq\"";
            return {};
        }

        return c;
    }

    // the app's table of places (StagePlaces.cpp) seats the band; a catalogue drawn for other places is refused (ids and
    // names in order, and the orders of preference). The pictures made for the earlier room of 14 places are, since
    // 2026-12-10: the Stage then draws the plain room (RoomComponent without art)
    const auto& table = plan();
    auto same = table.stations.size() == c->places.size();

    for (size_t i = 0; same && i < c->places.size(); ++i)
        same = table.stations[i].id == c->places[i].id && table.stations[i].name == c->places[i].name;

    const auto order = [&json] (const char* key)
    {
        StringArray out;

        if (auto* list = json["prefer"][key].getArray())
            for (auto& v : *list)
                out.add (v.toString());

        return out;
    };

    same = same && order ("drums") == table.drums && order ("keys") == table.keys && order ("guitar") == table.guitar
                && order ("bass") == table.bass && order ("vocals") == table.vocals;

    if (! same)
    {
        error = "stage.json's places are not the app's table of places (Source/StagePlaces.cpp)";
        return {};
    }

    return c;
}

const Catalogue::Place* Catalogue::place (const String& id) const
{
    for (auto& p : places)
        if (p.id == id)
            return &p;

    return nullptr;
}

const Catalogue::Spot* Catalogue::spot (const String& id) const
{
    for (auto& s : spots)
        if (s.id == id)
            return &s;

    return nullptr;
}

const Catalogue::Layer* Catalogue::layer (const String& spotId, const String& item) const
{
    if (const auto s = layers.find (spotId); s != layers.end())
        if (const auto i = s->second.find (item); i != s->second.end())
            return &i->second;

    return nullptr;
}

File Catalogue::file (const String& spotId, const String& item, const String& suffix) const
{
    const auto folder = dir.getChildFile ("layers").getChildFile (spotId);

    // (a pedal's four bodies at a spot share one shadow and one hit mask: the layer names them, section 7)
    if (auto* l = layer (spotId, item))
    {
        if (suffix == ".shadow.png" && l->shadowFile.isNotEmpty())   return folder.getChildFile (l->shadowFile);
        if (suffix == ".hit.png" && l->hitFile.isNotEmpty())         return folder.getChildFile (l->hitFile);
    }

    return folder.getChildFile (item + suffix);
}

//==============================================================================
// the band on the spots

String itemFor (const Member& m)
{
    const auto pick = [&m] (std::initializer_list<const char*> names)
    {
        const auto n = (int) names.size();
        return String (names.begin()[((m.model % n) + n) % n]);
    };

    switch (m.type)
    {
        case InstrumentType::drums:   return pick ({ "drums_blue", "drums_black" });
        case InstrumentType::guitar:  return pick ({ "strat", "lespaul", "es335", "acoustic" });
        case InstrumentType::bass:    return m.model == 1 ? "pjbass" : "pbass";   // (a third bass, the 4001, is not in the room's catalogue)
        case InstrumentType::keys:    return "keys";
        case InstrumentType::vocals:  return "mic";
    }

    return {};
}

String ampItemFor (const Member& m)
{
    if (! m.usesAmp())
        return {};

    static const char* const nolly[] = { "clean", "crunch", "rhythm", "lead" };

    if (m.followsToneKing())
    {
        static const char* const colours[] = { "turquoise", "red", "brown", "cream" };
        return String ("toneking_") + colours[jlimit (0, 3, m.toneKingColour)];
    }

    if (m.followsNolly())
        return String ("nolly_") + nolly[jlimit (0, 3, m.nollyHead)] + "_" + nolly[jlimit (0, 3, m.nollyCab)];

    if (m.followsDarkglass())   // (the cab alone: its pedal lies on the board since the room of eight, plan 10.1)
        return String ("darkglass_") + (m.darkglassCab == 1 ? "8x10" : "2x10");

    return {};
}

String boardItemFor (const Member& m)
{
    if (! m.usesAmp())   // (a hidden amp hides the whole rig; a plugin the app does not know has no board)
        return {};

    if (m.followsToneKing())    return "board_toneking";
    if (m.followsNolly())       return "board_nolly";
    if (m.followsDarkglass())   return m.darkglassPedal == 1 ? "board_darkglass_vdu" : "board_darkglass_b7k";

    return {};
}

StringArray everyItemAsked()
{
    StringArray out { "drums_blue", "drums_black", "strat", "lespaul", "es335", "acoustic", "pbass", "pjbass", "keys", "mic", "cue" };
    static const char* const nolly[] = { "clean", "crunch", "rhythm", "lead" };

    for (auto c : { "turquoise", "red", "brown", "cream" })
        out.add (String ("toneking_") + c);

    for (auto h : nolly)
        for (auto c : nolly)
            out.add (String ("nolly_") + h + "_" + c);

    for (auto item : { "darkglass_2x10", "darkglass_8x10", "board_toneking", "board_nolly", "board_darkglass_b7k", "board_darkglass_vdu" })
        out.add (item);

    // what looks::rigOf can ask for beyond the look-alikes: the generic stacks, the boards (the chains) and the pedal bodies
    for (auto& item : looks::everyItem())
        out.addIfNotAlreadyThere (item);

    // (and what the two functions above really give, for every model number and choice a member can hold)
    Member m;

    for (auto type : { InstrumentType::drums, InstrumentType::guitar, InstrumentType::bass, InstrumentType::keys, InstrumentType::vocals })
        for (int model = -1; model < 6; ++model)
        {
            m.type = type;
            m.model = model;
            out.addIfNotAlreadyThere (itemFor (m));
        }

    return out;
}

namespace
{
// What a spot shows when asked for an item: the item if the catalogue has its picture there; else what stage.json says
// may stand in for it, electric for electric, bass for bass (P16, decided 2026-12-09; the table is the catalogue's own
// since 2026-12-10, plan 10.4); else the room's own item there, if any.

struct Shown { String item; bool house = false; };

Shown shownIn (const Catalogue& c, const Catalogue::Spot& s, const String& item)
{
    if (item.isNotEmpty() && c.layer (s.id, item) != nullptr)
        return { item, false };

    if (const auto others = c.standIn.find (item); others != c.standIn.end())
        for (auto& other : others->second)
            if (c.layer (s.id, other) != nullptr)
                return { other, false };

    if (s.house.isNotEmpty() && c.layer (s.id, s.house) != nullptr)
        return { s.house, true };

    return {};
}

bool stringedType (const Member& m)   { return m.type == InstrumentType::guitar || m.type == InstrumentType::bass; }

// The amp a spot draws for an instrument and the board that goes with it (Design/03-stage.md V11; docs/amp-looks-plan.md
// sections 5 and 6): the first of its rig's items (looks::rigOf) that this spot has a picture of; else the catalogue's plain
// amp (the live room has no generic stacks until step 1d's renders, and there the plain amp stands as before rather than
// nothing: the owner, 2026-12-14); else the rig's first item, which puts the room's own amp there, or nothing. The board
// goes with the rig's FIRST item only: a generic amp standing in for a look-alike does not take the look-alike's board,
// and the plain amp takes none. `picture`: that board is a picture only (no outline or click of its own: V11).
struct AmpAsked { String item, board; bool picture = false; Array<looks::FloorPedal> pedals; };

AmpAsked ampAskedFor (const Catalogue& c, const Catalogue::Spot* s, const Member& m)
{
    const auto rig = looks::rigOf (m);

    if (rig.amp.isEmpty())
        return {};

    if (s != nullptr)
        for (int i = 0; i < rig.amp.size(); ++i)
            if (const auto shown = shownIn (c, *s, rig.amp[i]); shown.item.isNotEmpty() && ! shown.house)
                return { rig.amp[i], i == 0 ? rig.board : String(), i == 0 && rig.boardIsPicture, i == 0 ? rig.pedals : Array<looks::FloorPedal>() };

    if (const auto plain = c.plain.find (m.type == InstrumentType::bass ? "bassAmp" : "amp"); plain != c.plain.end())
        return { plain->second, {}, false, {} };

    return { rig.amp[0], {}, false, {} };
}

// The pedalboard and the leads that go with an amp as it is drawn: both or neither (see layout in the header). Empty
// unless the rig has a board for the amp drawn (ampAskedFor), an instrument is drawn on the stand, the board's picture is
// there and the catalogue names a picture of the leads for that amp (with that board first) which is there too. With the
// catalogue's pedals block and a rig that has pedals: every pedal's body at its spot too (<place>.pedal<k>, k from 1), and
// a tint to paint them with; else nothing (docs/room-pedals-plan.md section 3, "the rules that stand").
struct BoardAndLeads
{
    String board, leads;
    const Catalogue::Spot* boardSpot = nullptr;
    const Catalogue::Spot* leadSpot = nullptr;
    std::vector<std::pair<const Catalogue::Spot*, looks::FloorPedal>> pedals;   // spot 1 first; empty: the board is the whole picture
};

BoardAndLeads boardAndLeads (const Catalogue& c, const AmpAsked& asked, const Shown& amp, const Shown& stand,
                             const Catalogue::Spot* boardSpot, const Catalogue::Spot* leadSpot)
{
    const auto& board = asked.board;

    if (boardSpot == nullptr || leadSpot == nullptr || board.isEmpty())
        return {};

    if (amp.item.isEmpty() || amp.house || stand.item.isEmpty() || stand.house)
        return {};   // (the amp or the instrument has no picture here: the leads would run to nothing)

    if (c.layer (boardSpot->id, board) == nullptr)
        return {};

    auto leads = c.leads.find (amp.item + "+" + board);

    if (leads == c.leads.end())
        leads = c.leads.find (amp.item);

    if (leads == c.leads.end() || c.layer (leadSpot->id, leads->second) == nullptr)
        return {};

    BoardAndLeads out { board, leads->second, boardSpot, leadSpot, {} };

    // the pedals lie beside the board's spot, from spot 1, no gaps: "g1.board" -> "g1.pedal1" ... (a catalogue without the
    // block keeps its whole board pictures, and the rig's pedals are not looked for)
    if (c.pedals && ! asked.pedals.isEmpty())
    {
        if (! c.tint.ok())
            return {};

        const auto place = boardSpot->id.upToLastOccurrenceOf (".", false, false);

        for (int k = 0; k < asked.pedals.size(); ++k)
        {
            const auto& pedal = asked.pedals.getReference (k);
            auto* s = c.spot (place + ".pedal" + String (k + 1));

            if (s == nullptr || s->kind != "pedal" || c.layer (s->id, pedal.body) == nullptr || ! c.layer (s->id, pedal.body)->paint)
                return {};

            out.pedals.push_back ({ s, pedal });
        }
    }

    return out;
}

// A pedal's paint as plain values, read here on the message thread (amp::findPaint) so the art's thread is handed
// numbers and asks nothing. A paint the table does not have (none can come from looks::rigOf while there is a table):
// the table's first; no table at all (no page art): a mid grey.
void paintOf (Piece& piece, const String& paintId)
{
    if (auto* p = amp::findPaint (paintId))
    {
        piece.paint = p->colour;
        piece.sheen = p->sheen;
    }
    else if (! amp::paints().isEmpty())
    {
        piece.paint = amp::paints().getReference (0).colour;
        piece.sheen = amp::paints().getReference (0).sheen;
    }
    else
    {
        piece.paint = Colour (0xff808080);
        piece.sheen = 1.0f;
    }
}

// The pieces of one rig's board as boardAndLeads found them: its pedals, the board (or their chain) and the leads, all
// with the board's spot as their group. The chain and the leads belong to no instrument (nothing to point at); the
// board as one picture is the instrument's, as before. `fade`: drawn faded with the instrument (the equipment room).
void addRig (std::vector<Piece>& out, const BoardAndLeads& both, const String& station, int ownerId, const Member& m, bool fade)
{
    const auto group = both.boardSpot->id;
    const auto chain = ! both.pedals.empty();

    for (auto& [s, pedal] : both.pedals)
    {
        Piece p { s->id, pedal.body, station, s->order, ownerId, m.id, false, {} };
        p.group = group;
        p.faded = fade && m.standby;
        paintOf (p, pedal.paint);
        out.push_back (p);
    }

    Piece board { both.boardSpot->id, both.board, station, both.boardSpot->order, ownerId, chain ? 0 : m.id, false, {} };
    board.group = group;
    board.faded = fade && m.standby;
    out.push_back (board);

    Piece leads { both.leadSpot->id, both.leads, station, both.leadSpot->order, ownerId, 0, false, {} };   // (the player's, no instrument's)
    leads.faded = fade && m.standby;   // (they fade with their instrument)
    out.push_back (leads);
}
}

std::vector<Piece> layout (const Catalogue& c, const Engine& engine)
{
    std::map<String, const Member*> at;   // place -> the player standing there

    for (auto* m : engine.members)
        if (m->ownerId == 0 && m->station.isNotEmpty())
            at[m->station] = m;

    std::vector<Piece> out;

    const auto resolve = [&c] (const Catalogue::Spot& s, const String& item)   { return shownIn (c, s, item); };

    const auto put = [&] (const Catalogue::Spot& s, const String& item, int ownerId, int memberId)
    {
        if (const auto shown = resolve (s, item); shown.house)
            out.push_back ({ s.id, shown.item, s.station, s.order, ownerId, 0, true, item });
        else if (shown.item.isNotEmpty())
            out.push_back ({ s.id, shown.item, s.station, s.order, ownerId, memberId, false, {} });
    };

    const auto spotOf = [&c] (const String& station, const char* kind) -> const Catalogue::Spot*
    {
        for (auto& s : c.spots)
            if (s.station == station && s.kind == kind)
                return &s;

        return nullptr;
    };

    const auto standsAt = [&c] (const String& station)
    {
        auto n = 0;

        for (auto& s : c.spots)
            n += s.station == station && s.kind == "stand" ? 1 : 0;

        return n;
    };

    // Which instrument of the player a spot is for, and the item asked for it (kit, keys, stand, amp, mic).
    struct Wanted { const Member* member = nullptr; String item; };

    const auto wantedAt = [&] (const Catalogue::Spot& s, const Member& player) -> Wanted
    {
        auto* live = engine.activeInstrument (player);
        const Member* chosen = nullptr;
        String item;


        // Only what the player has live is drawn: the live instrument, with its amp, and their microphone beside it (the
        // owner's word of 2026-12-11: standby instruments are not shown in the live room; a microphone is always live).
        const auto liveIs = [live] (std::function<bool (const Member&)> kind) -> const Member* { return live != nullptr && kind (*live) ? live : nullptr; };

        if (s.kind == "kit")
        {
            chosen = liveIs ([] (const Member& m) { return m.type == InstrumentType::drums; });
        }
        else if (s.kind == "keys")
        {
            chosen = liveIs ([] (const Member& m) { return m.type == InstrumentType::keys; });
        }
        else if (s.kind == "stand")
        {
            // one stand (the room of eight): the live guitar or bass. With two (A and B), the live one on A
            chosen = standsAt (s.station) == 1 || ! s.id.endsWith ("standB") ? liveIs ([] (const Member& m) { return stringedType (m); }) : nullptr;
        }
        else if (s.kind == "amp")
        {
            // the live guitar or bass's rig (looks::rigOf): the first of its amps this spot has, else the plain amp
            if (live != nullptr && live->showsAmp())
            {
                chosen = live;
                item = ampAskedFor (c, &s, *live).item;
            }
        }
        else if (s.kind == "mic")
        {
            chosen = player.type == InstrumentType::vocals ? &player : engine.micOf (player.id);
        }

        if (chosen != nullptr && item.isEmpty())
            item = itemFor (*chosen);

        return { chosen, item };
    };

    // A place shows a keyboard, or a guitar or bass with its rig, never both: in the room of eight the keyboard stands
    // where the stand, the amp and the board do. The live instrument decides; with nothing live (or a microphone), the
    // player's first instrument that is one of them. True: this kind of spot is left empty for this player.
    const auto leftOut = [&] (const Catalogue::Spot& s, const Member& player)
    {
        const auto forKeys = s.kind == "keys";
        const auto forStringed = s.kind == "stand" || s.kind == "amp" || s.kind == "board" || s.kind == "lead" || s.kind == "pedal";

        if (! forKeys && ! forStringed)
            return false;

        const Member* decides = nullptr;
        auto keys = false, stringed = false;

        for (auto* m : engine.instrumentsOf (player))
        {
            const auto k = m->type == InstrumentType::keys, g = stringedType (*m);
            keys = keys || k;
            stringed = stringed || g;

            if (decides == nullptr && (k || g))
                decides = m;
        }

        if (! (keys && stringed))
            return false;

        if (auto* live = engine.activeInstrument (player); live != nullptr && (live->type == InstrumentType::keys || stringedType (*live)))
            decides = live;

        return (decides->type == InstrumentType::keys) != forKeys;
    };

    // The pedalboard (or its pedals), and the leads of a place: all or nothing, and never without the amp they belong to
    // (see the header).
    struct Rig { const Member* member = nullptr; BoardAndLeads both; };

    const auto rigAt = [&] (const String& station, const Member& player) -> Rig
    {
        auto* ampSpot = spotOf (station, "amp");
        auto* standSpot = spotOf (station, "stand");

        if (ampSpot == nullptr || standSpot == nullptr)
            return {};

        const auto amp = wantedAt (*ampSpot, player);

        if (amp.member == nullptr)
            return {};

        const auto stand = wantedAt (*standSpot, player);
        auto both = boardAndLeads (c, ampAskedFor (c, ampSpot, *amp.member), resolve (*ampSpot, amp.item),
                                   stand.member != nullptr ? resolve (*standSpot, stand.item) : Shown(),
                                   spotOf (station, "board"), spotOf (station, "lead"));

        if (both.board.isEmpty())
            return {};

        return { amp.member, std::move (both) };
    };

    for (auto& s : c.spots)
    {
        if (s.kind == "cue")   // a cue mixer only at an occupied place (owner, P15); the front mics' one when any of the three is
        {
            const auto taken = s.station == "v" ? (at.count ("v1") + at.count ("v2") + at.count ("v3")) > 0 : at.count (s.station) > 0;

            if (taken && c.layer (s.id, "cue") != nullptr)
                out.push_back ({ s.id, "cue", s.station, s.order, s.station == "v" ? 0 : at[s.station]->id, 0, false, {} });

            continue;
        }

        const auto found = at.find (s.station);

        if (found == at.end())
        {
            put (s, {}, 0, 0);
            continue;
        }

        auto& player = *found->second;

        if (leftOut (s, player))
            continue;

        // the board, its pedals and the leads, laid out together at the board's spot (and put in their own order below)
        if (s.kind == "board" || s.kind == "lead" || s.kind == "pedal")
        {
            if (s.kind == "board")
                if (const auto rig = rigAt (s.station, player); rig.member != nullptr)
                    addRig (out, rig.both, s.station, player.id, *rig.member, false);

            continue;
        }

        const auto wanted = wantedAt (s, player);
        put (s, wanted.item, player.id, wanted.member != nullptr ? wanted.member->id : 0);
    }

    // far to near: the spots are sorted by order, and a rig's pedals and leads go to theirs
    std::stable_sort (out.begin(), out.end(), [] (const Piece& a, const Piece& b) { return a.order < b.order; });
    return out;
}

std::vector<Piece> layoutEquipment (const Catalogue& c, const Engine& engine, int playerId, int shownInstrumentId)
{
    std::vector<Piece> out;
    auto* player = engine.find (playerId);

    if (player == nullptr || player->ownerId != 0 || c.places.empty())
        return out;

    // The owner's room (2026-12-11): every instrument of the player in a place of its own, each with its amp, board and
    // leads, nothing moving when another is chosen. Their first instrument in the centre (eq2), the second on the right
    // (eq3), the third on the left (eq1), then their microphone in the next free one; a kit always at the back (eq.kit).
    // What is on standby is drawn faded. A fourth is not drawn (Gear says so: GearRoom::notDrawn).
    // A kit takes the centre (the coordinator, 2026-12-12): with a kit, nothing stands at eq2, in front of the bass drum,
    // so the drummer's microphone goes to the left (eq1), then the right (eq3).
    if (c.spot ("eq2.stand") != nullptr)
    {
        const auto place = c.places.front().id;
        const auto instruments = engine.instrumentsOf (*player);
        const auto hasKit = std::any_of (instruments.begin(), instruments.end(), [] (const Member* m) { return m->type == InstrumentType::drums; });
        const std::vector<const char*> order = hasKit ? std::vector<const char*> { "eq1", "eq3" }
                                                      : std::vector<const char*> { "eq2", "eq3", "eq1" };
        size_t next = 0;

        const auto put = [&] (const String& spotId, const String& item, const Member& m, int memberId) -> Shown
        {
            auto* s = c.spot (spotId);
            const auto shown = s != nullptr ? shownIn (c, *s, item) : Shown();

            if (shown.item.isNotEmpty() && ! shown.house)
            {
                Piece piece { s->id, shown.item, place, s->order, player->id, memberId, false, {} };
                piece.faded = m.standby;
                out.push_back (piece);
            }

            return shown.house ? Shown() : shown;
        };

        for (auto* m : instruments)
        {
            if (m->type == InstrumentType::drums)
            {
                put ("eq.kit", itemFor (*m), *m, m->id);
                continue;
            }

            if (next >= order.size())
                continue;

            const String at = order[next++];

            if (m->type == InstrumentType::keys)
            {
                put (at + ".keys", itemFor (*m), *m, m->id);
            }
            else if (stringedType (*m))
            {
                const auto stand = put (at + ".stand", itemFor (*m), *m, m->id);
                const auto asked = ampAskedFor (c, c.spot (at + ".amp"), *m);
                const auto amp = asked.item.isNotEmpty() ? put (at + ".amp", asked.item, *m, m->id) : Shown();

                if (const auto both = boardAndLeads (c, asked, amp, stand, c.spot (at + ".board"), c.spot (at + ".lead")); both.board.isNotEmpty())
                    addRig (out, both, place, player->id, *m, true);   // (the board, its pedals and the leads fade with their instrument)
            }
            else
            {
                put (at + ".mic", itemFor (*m), *m, m->id);   // (an instrument that is a microphone: an audio source)
            }
        }

        const Member* mic = player->type == InstrumentType::vocals ? player : engine.micOf (player->id);

        if (mic != nullptr && next < order.size())
            put (String (order[next]) + ".mic", itemFor (*mic), *mic, mic->id);

        std::stable_sort (out.begin(), out.end(), [] (const Piece& a, const Piece& b) { return a.order < b.order; });
        return out;
    }

    const auto place = c.places.front().id;
    const auto instruments = engine.instrumentsOf (*player);
    const Member* mic = player->type == InstrumentType::vocals ? player : engine.micOf (player->id);

    // the centre: the instrument asked for; else the live one; else their first; a singer's microphone
    const Member* centre = mic != nullptr && mic->id == shownInstrumentId ? mic : nullptr;

    for (auto* m : instruments)
        if (m->id == shownInstrumentId)
            centre = m;

    if (centre == nullptr)   centre = engine.activeInstrument (*player);
    if (centre == nullptr)   centre = instruments.isEmpty() ? mic : instruments.getFirst();

    if (centre == nullptr)
        return out;

    const auto put = [&] (const char* spotId, const String& item, const Member& m) -> Shown
    {
        auto* s = c.spot (spotId);
        const auto shown = s != nullptr ? shownIn (c, *s, item) : Shown();

        if (shown.item.isNotEmpty() && ! shown.house)
        {
            Piece piece { s->id, shown.item, place, s->order, player->id, m.id, false, {} };
            piece.faded = m.standby;   // (in this room too, until the three places are rendered: the coordinator's word of 2026-12-11)
            out.push_back (piece);
        }

        return shown.house ? Shown() : shown;
    };

    if (stringedType (*centre))
    {
        const auto stand = put ("eq.stand", itemFor (*centre), *centre);
        const auto asked = ampAskedFor (c, c.spot ("eq.amp"), *centre);
        const auto amp = asked.item.isNotEmpty() ? put ("eq.amp", asked.item, *centre) : Shown();

        if (const auto both = boardAndLeads (c, asked, amp, stand, c.spot ("eq.board"), c.spot ("eq.lead")); both.board.isNotEmpty())
            addRig (out, both, place, player->id, *centre, true);
    }
    else if (centre->type == InstrumentType::drums)   put ("eq.kit", itemFor (*centre), *centre);
    else if (centre->type == InstrumentType::keys)    put ("eq.keys", itemFor (*centre), *centre);
    else                                              put ("eq.mic", itemFor (*centre), *centre);

    // to the right, up to two other guitars or basses of theirs; to the left, their microphone when it is not in the centre
    auto others = 0;

    for (auto* m : instruments)
        if (m != centre && stringedType (*m) && others < 2)
            put (others++ == 0 ? "eq.stand2" : "eq.stand3", itemFor (*m), *m);

    if (mic != nullptr && mic != centre)
        put ("eq.mic2", itemFor (*mic), *mic);

    std::stable_sort (out.begin(), out.end(), [] (const Piece& a, const Piece& b) { return a.order < b.order; });
    return out;
}

Rectangle<double> cropFor (const Catalogue& c, double w, double h)
{
    const auto safe = c.safe.toDouble();

    if (w <= 0.0 || h <= 0.0)
        return safe;

    const auto s = jmin (w / safe.getWidth(), h / safe.getHeight());
    const auto vw = w / s, vh = h / s;
    const auto above = safe.getY(), below = (double) c.master.getHeight() - safe.getBottom();
    const auto share = above + below > 0.0 ? above / (above + below) : 0.5;
    return { safe.getCentreX() - vw * 0.5, safe.getY() - (vh - safe.getHeight()) * share, vw, vh };
}

File artFolder (Room room)
{
    // The room is the catalogue built into the app (Resources/stage), in every copy (2026-12-10: the still room is the
    // Stage's home, plan 10); the equipment room's is beside it. The switches are for test copies, which have a data
    // folder of their own.
    const auto testCopy = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty();

    if (testCopy && SystemStats::getEnvironmentVariable ("LIVEROOM_NO_STAGE_ART", {}).isNotEmpty())   // (asking for no pictures: the plain room)
        return {};

    // LIVEROOM_STAGE_ART, LIVEROOM_EQUIPMENT_ART: another catalogue folder (the stage-artist's builds)
    const auto path = testCopy ? SystemStats::getEnvironmentVariable (room == Room::live ? "LIVEROOM_STAGE_ART" : "LIVEROOM_EQUIPMENT_ART", {}) : String();

    if (path.isNotEmpty())
        return File::isAbsolutePath (path) && File (path).getChildFile ("stage.json").existsAsFile() ? File (path) : File();

    // (platform::resourcesFolder: the Mac's bundle, Windows' Resources beside Live Room.exe; step S4, the owner, 2026-12-15)
    const auto bundled = platform::resourcesFolder().getChildFile (room == Room::live ? "stage" : "stage-equipment");
    return bundled.getChildFile ("stage.json").existsAsFile() ? bundled : File();
}

int64 footprint()   { return platform::memoryFootprint(); }
}
