// (Apple's headers first, with their Point and Component kept out of JUCE's way)
#define Point CarbonDummyPointName
#define Component CarbonDummyCompName
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <mach/mach.h>
#include <sys/mman.h>
#undef Point
#undef Component

#include "StageArt.h"
#include "Platform.h"
#include "Amp.h"
#include "AmpPage.h"   // (amp::findPaint: a pedal's paint, as plain values for the art's thread)
#include "Looks.h"

// JUCE's own description of what its CoreGraphics drawing asks an image for (the CGImage to draw), and the pointer
// type it is written with. Neither is among the headers JUCE hands out to plain C++, and the JUCE in third_party/ is
// the one this is written against (9.0.5): MappedPixels below answers it, so that a picture kept in our own memory is
// drawn without JUCE first copying it. After a JUCE update, see that ImagePixelData::getNativeExtensions is still
// what juce_CoreGraphicsContext_mac.mm calls.
#include <juce_core/native/juce_CFHelpers_mac.h>
#include <juce_graphics/images/juce_ImagePixelDataNativeExtensions.h>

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

std::unique_ptr<Catalogue> Catalogue::read (const File& dir, String& error, Room room, const Plan* asked)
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
    // Each room's catalogue is held against the table it is read for (the band's room; none named: the Big room), and
    // its own `room` against that table's id, so one room's pictures are never drawn for another's places (rooms-plan 5.2)
    const auto& table = asked != nullptr ? *asked : bigRoom();

    if (const auto drawnFor = json["room"].toString(); drawnFor != table.roomId)
    {
        error = "stage.json is drawn for the room \"" + drawnFor + "\", not for " + table.name + " (" + table.roomId + ")";
        return {};
    }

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
constexpr double fadedDarkness = 0.6;   // how much darker a faded piece is drawn (0: as it is, 1: black)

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

        if (s.station == "store" || s.kind == "stool")   // (the storage area and the stools: below, after every place)
            continue;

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

    // The storage area (docs/rooms-plan.md 11 and 12.2): what stage::store says is shown, each its own instrument's picture
    // at its spot, carrying its player and itself (pointing at it is pointing at that instrument, R7). A picture missing
    // at a slot leaves that slot empty; the others keep theirs. The rack's frame only with an instrument drawn on it.
    auto onRack = false;

    for (auto& st : storedIn (c, engine))
    {
        auto* s = st.why == Stored::shown ? c.spot ("store." + st.spot) : nullptr;
        auto* m = s != nullptr ? engine.find (st.instrument.getIntValue()) : nullptr;

        if (m == nullptr)
            continue;

        const auto shown = shownIn (c, *s, m->type == InstrumentType::drums ? String ("drum_cases") : itemFor (*m));

        if (shown.item.isEmpty() || shown.house)
            continue;

        out.push_back ({ s->id, shown.item, s->station, s->order, m->ownerId != 0 ? m->ownerId : m->id, m->id, false, {} });
        onRack = onRack || s->kind == "rack";
    }

    if (auto* frame = c.spot ("store.rack"); frame != nullptr && onRack && c.layer (frame->id, "rack") != nullptr)
        out.push_back ({ frame->id, "rack", frame->station, frame->order, 0, 0, false, {} });

    // The stools (13): at a place whose stand shows a guitar or bass, carrying that instrument (no click of its own).
    // Nothing ends in the air: with no stool picture the guitar is drawn all the same.
    std::vector<Piece> stools;

    for (auto& s : c.spots)
        if (s.kind == "stool" && c.layer (s.id, "stool") != nullptr)
            for (auto& p : out)
                if (auto* ps = p.station == s.station && ! p.house && p.memberId != 0 ? c.spot (p.spot) : nullptr; ps != nullptr && ps->kind == "stand")
                    if (auto* m = engine.find (p.memberId); m != nullptr && stringedType (*m))
                    {
                        stools.push_back ({ s.id, "stool", s.station, s.order, p.ownerId, p.memberId, false, {} });
                        break;
                    }

    out.insert (out.end(), stools.begin(), stools.end());

    // far to near: the spots are sorted by order, and a rig's pedals and leads go to theirs
    std::stable_sort (out.begin(), out.end(), [] (const Piece& a, const Piece& b) { return a.order < b.order; });
    return out;
}

std::vector<Stored> storedIn (const Catalogue& c, const Engine& engine)
{
    return store (engine.ownedForStorage(), storageSpace (c));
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

File artFolder (Room room, const String& roomId)
{
    // The room is the catalogue built into the app (Resources/stage), in every copy (2026-12-10: the still room is the
    // Stage's home, plan 10); the equipment room's is beside it. The switches are for test copies, which have a data
    // folder of their own.
    const auto testCopy = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty();

    if (testCopy && SystemStats::getEnvironmentVariable ("LIVEROOM_NO_STAGE_ART", {}).isNotEmpty())   // (asking for no pictures: the plain room)
        return {};

    // each room's folder in the bundle, and the switch that names another in a test copy (the stage-artist's builds):
    // the Big room's (also for an empty or unknown id: stage::room reads those as the Big room), the Small room's, the
    // Solo room's, and the equipment room's, which is one for all three rooms
    // (by the tables themselves, not by a second copy of their ids: rooms() is solo, small, big. An id this build does
    //  not know is the Big room's folder, as stage::room reads it)
    const auto* plan = room == Room::live ? stage::room (roomId) : nullptr;
    const auto solo = plan == &rooms()[0], small = plan == &rooms()[1];
    const char* folder = room == Room::equipment ? "stage-equipment" : small ? "stage-small" : solo ? "stage-solo" : "stage";
    const char* variable = room == Room::equipment ? "LIVEROOM_EQUIPMENT_ART" : small ? "LIVEROOM_SMALL_ART" : solo ? "LIVEROOM_SOLO_ART" : "LIVEROOM_STAGE_ART";
    const auto path = testCopy ? SystemStats::getEnvironmentVariable (variable, {}) : String();

    if (path.isNotEmpty())
        return File::isAbsolutePath (path) && File (path).getChildFile ("stage.json").existsAsFile() ? File (path) : File();

    // (platform::resourcesFolder: the Mac's bundle, Windows' Resources beside Live Room.exe; step S4, the owner, 2026-12-15)
    const auto bundled = platform::resourcesFolder().getChildFile (folder);
    return bundled.getChildFile ("stage.json").existsAsFile() ? bundled : File();
}

int64 footprint()
{
    task_vm_info_data_t info {};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    return task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count) == KERN_SUCCESS ? (int64) info.phys_footprint : 0;
}

bool Art::Mask::hits (Point<double> p, int threshold) const
{
    const auto x = (int) std::floor ((p.x - box.getX()) / scale), y = (int) std::floor ((p.y - box.getY()) / scale);
    return x >= 0 && y >= 0 && x < w && y < h && a[(size_t) (y * w + x)] > threshold;
}

//==============================================================================
// decoding: ImageIO into buffers of our own, the bytes as the file holds them (sRGB, as the art script writes them)

namespace
{
template <typename T> struct CF
{
    T ref = nullptr;
    CF (T r = nullptr) : ref (r) {}
    ~CF()                       { if (ref != nullptr) CFRelease (ref); }
    CF (const CF&) = delete;
    CF& operator= (const CF&) = delete;
    operator T() const          { return ref; }
};

/** Decoded pixels, tight rows: one channel (grey), or four (premultiplied B, G, R, A as JUCE and CoreGraphics keep them;
    asked for `straight`: R, G, B, A as the file holds them, not premultiplied: a pedal's paint layer, whose R and G are
    numbers and not a colour). */
struct Pixels
{
    int w = 0, h = 0, channels = 1;
    std::vector<uint8> data;
    int64 bytes() const   { return (int64) data.size(); }
};

bool decode (const File& file, int channels, Pixels& out, int subsample = 1, bool straight = false)
{
    MemoryBlock bytes;

    if (! file.loadFileAsData (bytes) || bytes.isEmpty())
        return false;

    CF<CFDataRef> data (CFDataCreateWithBytesNoCopy (nullptr, (const UInt8*) bytes.getData(), (CFIndex) bytes.getSize(), kCFAllocatorNull));
    CF<CGImageSourceRef> source (CGImageSourceCreateWithData (data, nullptr));

    if (source == nullptr)
        return false;

    const int factor = subsample;
    CF<CFNumberRef> factorNumber (CFNumberCreate (nullptr, kCFNumberIntType, &factor));
    const void* keys[] = { kCGImageSourceShouldCache, kCGImageSourceSubsampleFactor };
    const void* values[] = { kCFBooleanFalse, factorNumber.ref };
    CF<CFDictionaryRef> options (CFDictionaryCreate (nullptr, keys, values, subsample > 1 ? 2 : 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    CF<CGImageRef> image (CGImageSourceCreateImageAtIndex (source, 0, options));

    if (image == nullptr)
        return false;

    const auto w = (int) CGImageGetWidth (image), h = (int) CGImageGetHeight (image);
    const auto bpc = (int) CGImageGetBitsPerComponent (image), bpp = (int) CGImageGetBitsPerPixel (image);
    const auto stride = (int) CGImageGetBytesPerRow (image);
    const auto alpha = CGImageGetAlphaInfo (image);
    const auto little = (CGImageGetBitmapInfo (image) & kCGBitmapByteOrderMask) == kCGBitmapByteOrder32Little;
    out.w = w;
    out.h = h;
    out.channels = channels;
    out.data.assign ((size_t) (w * h * channels), 0);

    if (bpc == 8 && (bpp == 8 || bpp == 16 || bpp == 24 || bpp == 32))
    {
        CF<CFDataRef> raw (CGDataProviderCopyData (CGImageGetDataProvider (image)));

        if (raw == nullptr)
            return false;

        const auto* src = CFDataGetBytePtr (raw);
        const auto comps = bpp / 8;
        const auto first = alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaNoneSkipFirst;
        const auto hasAlpha = alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaLast || alpha == kCGImageAlphaPremultipliedFirst
                           || alpha == kCGImageAlphaPremultipliedLast || alpha == kCGImageAlphaOnly;
        const auto premultiplied = alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaPremultipliedLast;

        // where each channel is in a pixel: r, g, b, a (-1: none)
        int r = 0, g = 0, b = 0, a = -1;

        if (comps == 1)        { r = g = b = 0; a = alpha == kCGImageAlphaOnly ? 0 : -1; }
        else if (comps == 2)   { r = g = b = first ? 1 : 0; a = hasAlpha ? (first ? 0 : 1) : -1; }
        else if (comps == 3)   { r = 0; g = 1; b = 2; }
        else
        {
            int order[4];   // big-endian: as stored
            if (first) { order[0] = 3; order[1] = 0; order[2] = 1; order[3] = 2; }   // A R G B -> index of r,g,b,a
            else       { order[0] = 0; order[1] = 1; order[2] = 2; order[3] = 3; }   // R G B A
            r = order[0]; g = order[1]; b = order[2]; a = hasAlpha ? order[3] : -1;

            if (little)   // 32-bit little-endian: the bytes reversed
            {
                r = 3 - r; g = 3 - g; b = 3 - b;
                if (a >= 0) a = 3 - a;
            }
        }

        for (int y = 0; y < h; ++y)
        {
            const auto* row = src + (size_t) y * (size_t) stride;
            auto* to = out.data.data() + (size_t) (y * w * channels);

            for (int x = 0; x < w; ++x, row += comps, to += channels)
            {
                if (channels == 1)
                {
                    to[0] = row[r];
                    continue;
                }

                const int av = a >= 0 ? row[a] : 255;
                int rv = row[r], gv = row[g], bv = row[b];

                if (straight)
                {
                    if (premultiplied && av > 0 && av < 255)
                    {
                        rv = jmin (255, (rv * 255 + av / 2) / av);
                        gv = jmin (255, (gv * 255 + av / 2) / av);
                        bv = jmin (255, (bv * 255 + av / 2) / av);
                    }

                    to[0] = (uint8) rv; to[1] = (uint8) gv; to[2] = (uint8) bv; to[3] = (uint8) av;
                    continue;
                }

                if (! premultiplied && av < 255)
                {
                    rv = (rv * av + 127) / 255;
                    gv = (gv * av + 127) / 255;
                    bv = (bv * av + 127) / 255;
                }

                to[0] = (uint8) bv; to[1] = (uint8) gv; to[2] = (uint8) rv; to[3] = (uint8) av;
            }
        }

        return true;
    }

    // anything else (16 bits a channel): drawn by CoreGraphics into our own buffer
    CF<CGColorSpaceRef> space (channels == 1 ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
    CF<CGContextRef> context (CGBitmapContextCreate (out.data.data(), (size_t) w, (size_t) h, 8, (size_t) (w * channels), space,
                                                     channels == 1 ? (CGBitmapInfo) kCGImageAlphaNone
                                                                   : (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little));
    if (context == nullptr)
        return false;

    CGContextDrawImage (context, CGRectMake (0, 0, w, h), image);

    if (straight && channels == 4)   // (drawn premultiplied B, G, R, A: back to R, G, B, A as the file has them, near enough)
        for (size_t i = 0; i < out.data.size(); i += 4)
        {
            auto* px = out.data.data() + i;
            const int av = px[3], bv = px[0], gv = px[1], rv = px[2];
            const auto un = [av] (int v) { return (uint8) (av > 0 ? jmin (255, (v * 255 + av / 2) / av) : 0); };
            px[0] = un (rv); px[1] = un (gv); px[2] = un (bv); px[3] = (uint8) av;
        }

    return true;
}

/** Memory of our own for a large picture, straight from the system and given back to it the moment it is let go.
    (malloc keeps large freed blocks counted against the app: measured, plan 9.6 and 10.3.) Zeroed when made. */
struct Mapped
{
    Mapped() = default;
    explicit Mapped (size_t bytes)  : size (bytes)
    {
        auto* p = bytes > 0 ? mmap (nullptr, bytes, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0) : MAP_FAILED;
        data = p == MAP_FAILED ? nullptr : (uint8*) p;

        if (data == nullptr)
            size = 0;
    }

    Mapped (const Mapped&) = delete;
    Mapped& operator= (const Mapped&) = delete;
    Mapped (Mapped&& o) noexcept  : data (o.data), size (o.size)   { o.data = nullptr; o.size = 0; }
    Mapped& operator= (Mapped&& o) noexcept                         { std::swap (data, o.data); std::swap (size, o.size); return *this; }
    ~Mapped()   { if (data != nullptr) munmap (data, size); }

    uint8* data = nullptr;
    size_t size = 0;
};

/** A finished picture in memory of our own (Mapped), as a JUCE image the views draw like any other (premultiplied
    B, G, R, A in rows of width x 4: what JUCE's own ARGB image and DrawInto expect).

    Why not JUCE's own image (NativeImageType): its pixels come from malloc, a block of the picture's size made at each
    visit to a room and freed at the next. CoreGraphics takes its buffers for drawing the plate from the same allocator
    and keeps them, marked as memory the system may empty, which costs nothing; but one that lands where a freed
    picture was cannot be emptied, and stays counted. Measured 2026-12-11 (plan 10.3): the two rooms taking turns on a
    5K screen, 568 MB after twenty-five visits and not level; in a model of nothing but the plate draw and a picture,
    +445 MB with the picture from malloc, +49 MB (the two pictures) with it mapped, and all of that back when both
    close. JUCE's image also copied its pixels once more for CoreGraphics, through malloc, the first time each frame was
    painted. Here the CGImage JUCE asks for is made over these very bytes.

    The mapping is let go when the last of this object and any CGImage made over it has gone (the provider keeps the
    mapping, not this object, which keeps the image). The bytes are written only by Art's thread and only while no
    frame holds the picture (Art::pictureFor); every write forgets the CGImage first. */
class MappedPixels final : public ImagePixelData
{
public:
    MappedPixels (int w, int h)
        : ImagePixelData (Image::ARGB, w, h),
          lineStride (jmax (1, w) * 4),
          memory (std::make_shared<Mapped> ((size_t) lineStride * (size_t) jmax (1, h)))
    {
    }

    ~MappedPixels() override   { forgetImage(); }

    bool ok() const   { return memory->data != nullptr; }

    std::unique_ptr<LowLevelGraphicsContext> createLowLevelContext() override
    {
        forgetImage();
        sendDataChangeMessage();
        return std::make_unique<LowLevelGraphicsSoftwareRenderer> (Image (ImagePixelData::Ptr (this)));
    }

    void initialiseBitmapData (Image::BitmapData& bitmap, int x, int y, Image::BitmapData::ReadWriteMode mode) override
    {
        const auto offset = (size_t) x * 4 + (size_t) y * (size_t) lineStride;
        bitmap.data = memory->data + offset;
        bitmap.size = (size_t) lineStride * (size_t) height - offset;
        bitmap.pixelFormat = pixelFormat;
        bitmap.lineStride = lineStride;
        bitmap.pixelStride = 4;

        if (mode != Image::BitmapData::readOnly)
        {
            forgetImage();
            sendDataChangeMessage();
        }
    }

    Ptr clone() override;
    std::unique_ptr<ImageType> createType() const override;

    NativeExtensions getNativeExtensions() override
    {
        struct Wrapped
        {
            CGContextRef getCGContext() const                                  { return nullptr; }   // (nothing of JUCE's draws into a picture this way)
            CFUniquePtr<CGImageRef> getCGImage (CGColorSpaceRef space) const   { return self->image (space); }
            juce::Point<int> getTopLeft() const                                { return {}; }

            ReferenceCountedObjectPtr<MappedPixels> self;
        };

        return NativeExtensions { Wrapped { this } };
    }

private:
    /** The picture as a CGImage over the mapped bytes themselves, made once and kept until the bytes are next written. */
    CFUniquePtr<CGImageRef> image (CGColorSpaceRef space)
    {
        const std::lock_guard<std::mutex> sl (imageLock);

        if (made == nullptr && ok())
        {
            auto* kept = new std::shared_ptr<Mapped> (memory);
            CF<CGDataProviderRef> provider (CGDataProviderCreateWithData (kept, memory->data, memory->size,
                                                                           [] (void* info, const void*, size_t) { delete (std::shared_ptr<Mapped>*) info; }));
            if (provider != nullptr)
                made = CGImageCreate ((size_t) width, (size_t) height, 8, 32, (size_t) lineStride, space,
                                      (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little,
                                      provider, nullptr, true, kCGRenderingIntentDefault);
        }

        // (none: JUCE then copies the pixels itself, as it does for any image that is not its own)
        return CFUniquePtr<CGImageRef> { made != nullptr ? CGImageRetain (made) : nullptr };
    }

    void forgetImage()
    {
        const std::lock_guard<std::mutex> sl (imageLock);

        if (made != nullptr)
            CGImageRelease (made);

        made = nullptr;
    }

    const int lineStride;
    std::shared_ptr<Mapped> memory;
    std::mutex imageLock;
    CGImageRef made = nullptr;
};

/** What makes another image like a picture (a copy of one, say): mapped too when it is ARGB, else JUCE's own. */
struct MappedImageType final : public ImageType
{
    ImagePixelData::Ptr create (Image::PixelFormat format, int w, int h, bool clear) const override
    {
        if (format == Image::ARGB)
            if (ImagePixelData::Ptr mapped (new MappedPixels (w, h)); static_cast<MappedPixels*> (mapped.get())->ok())
                return mapped;   // (mapped memory arrives zeroed)

        return NativeImageType().create (format, w, h, clear);
    }

    int getTypeID() const override   { return 0x4c52; }   // (JUCE's own are 1, 2 and 3)
};

ImagePixelData::Ptr MappedPixels::clone()
{
    auto copy = MappedImageType().create (pixelFormat, width, height, false);

    if (ok())
    {
        const Image::BitmapData to (Image (copy), Image::BitmapData::writeOnly);

        for (int y = 0; y < height; ++y)
            memcpy (to.getLinePointer (y), memory->data + (size_t) y * (size_t) lineStride, (size_t) lineStride);
    }

    return copy;
}

std::unique_ptr<ImageType> MappedPixels::createType() const   { return std::make_unique<MappedImageType>(); }

/** A file's picture as ImageIO hands it out: decoded when it is drawn, into ImageIO's own memory, and not kept. Its
    numbers are taken as sRGB whatever the file says, as decode() takes them. */
CGImageRef openImage (const File& file, int subsample = 1)
{
    const auto path = file.getFullPathName().toStdString();
    CF<CFURLRef> url (CFURLCreateFromFileSystemRepresentation (nullptr, (const UInt8*) path.data(), (CFIndex) path.size(), false));
    CF<CGImageSourceRef> source (url != nullptr ? CGImageSourceCreateWithURL (url, nullptr) : nullptr);

    if (source == nullptr)
        return nullptr;

    const int factor = subsample;
    CF<CFNumberRef> factorNumber (CFNumberCreate (nullptr, kCFNumberIntType, &factor));
    const void* keys[] = { kCGImageSourceShouldCache, kCGImageSourceSubsampleFactor };
    const void* values[] = { kCFBooleanFalse, factorNumber.ref };
    CF<CFDictionaryRef> options (CFDictionaryCreate (nullptr, keys, values, subsample > 1 ? 2 : 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    auto* image = CGImageSourceCreateImageAtIndex (source, 0, options);

    if (image != nullptr && CGColorSpaceGetModel (CGImageGetColorSpace (image)) == kCGColorSpaceModelRGB)
    {
        CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));

        if (auto* same = CGImageCreateCopyWithColorSpace (image, space))
        {
            CGImageRelease (image);
            image = same;
        }
    }

    return image;
}

/** A CGImage over pixels it owns from now on (freed with it). */
CGImageRef makeImage (Pixels&& pixels)
{
    auto* owned = new std::vector<uint8> (std::move (pixels.data));
    CF<CGDataProviderRef> provider (CGDataProviderCreateWithData (owned, owned->data(), owned->size(),
                                                                  [] (void* info, const void*, size_t) { delete (std::vector<uint8>*) info; }));
    CF<CGColorSpaceRef> space (pixels.channels == 1 ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
    return CGImageCreate ((size_t) pixels.w, (size_t) pixels.h, 8, (size_t) (8 * pixels.channels), (size_t) (pixels.w * pixels.channels), space,
                          pixels.channels == 1 ? (CGBitmapInfo) kCGImageAlphaNone : (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little,
                          provider, nullptr, false, kCGRenderingIntentDefault);
}

/** A CoreGraphics context drawing straight into a JUCE ARGB image (premultiplied BGRA, sRGB: as JUCE's own). */
struct DrawInto
{
    DrawInto (Image& image)  : data (image, Image::BitmapData::readWrite)
    {
        CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
        context = CGBitmapContextCreate (data.data, (size_t) data.width, (size_t) data.height, 8, (size_t) data.lineStride, space,
                                         (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
    }

    ~DrawInto()   { if (context != nullptr) CGContextRelease (context); }

    /** A rectangle in picture pixels, y down, as CoreGraphics wants it (y up). */
    CGRect flipped (Rectangle<double> r) const   { return CGRectMake (r.getX(), data.height - r.getBottom(), r.getWidth(), r.getHeight()); }

    Image::BitmapData data;
    CGContextRef context = nullptr;
};

/** The alpha of a picture, drawn at another size into one channel of our own (w x h). */
std::vector<uint8> alphaAt (CGImageRef image, Rectangle<double> where, int w, int h)
{
    std::vector<uint8> a ((size_t) (w * h), 0);
    CF<CGContextRef> context (CGBitmapContextCreate (a.data(), (size_t) w, (size_t) h, 8, (size_t) w, nullptr, (CGBitmapInfo) kCGImageAlphaOnly));

    if (context != nullptr)
    {
        CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
        CGContextDrawImage (context, CGRectMake (where.getX(), h - where.getBottom(), where.getWidth(), where.getHeight()), image);
    }

    return a;
}

/** A grey picture (a floor patch) drawn at another size into one grey channel of our own: its values, not its alpha. */
std::vector<uint8> greyAt (CGImageRef image, Rectangle<double> where, int w, int h)
{
    std::vector<uint8> a ((size_t) (w * h), 0);
    CF<CGColorSpaceRef> grey (CGColorSpaceCreateDeviceGray());
    CF<CGContextRef> context (CGBitmapContextCreate (a.data(), (size_t) w, (size_t) h, 8, (size_t) w, grey, (CGBitmapInfo) kCGImageAlphaNone));

    if (context != nullptr)
    {
        CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
        CGContextDrawImage (context, CGRectMake (where.getX(), h - where.getBottom(), where.getWidth(), where.getHeight()), image);
    }

    return a;
}

/** The pixels within r of a shape (a > threshold), minus the shape: a ring r pixels wide, as one channel. */
std::vector<uint8> ring (const std::vector<uint8>& a, int w, int h, int r, int threshold)
{
    std::vector<uint8> inside ((size_t) (w * h)), out ((size_t) (w * h), 0);

    for (size_t i = 0; i < inside.size(); ++i)
        inside[i] = a[i] > threshold ? 1 : 0;

    std::vector<Point<int>> disc;

    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx)
            if (dx * dx + dy * dy <= r * r + r)   // (a round pen)
                disc.push_back ({ dx, dy });

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            if (inside[(size_t) (y * w + x)])
                continue;

            for (auto d : disc)
            {
                const auto nx = x + d.x, ny = y + d.y;

                if (nx >= 0 && ny >= 0 && nx < w && ny < h && inside[(size_t) (ny * w + nx)])
                {
                    out[(size_t) (y * w + x)] = 255;
                    break;
                }
            }
        }

    return out;
}

Image channelImage (const std::vector<uint8>& a, int w, int h)
{
    Image image (Image::SingleChannel, jmax (1, w), jmax (1, h), true);
    Image::BitmapData to (image, Image::BitmapData::writeOnly);

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            *to.getPixelPointer (x, y) = a[(size_t) (y * w + x)];

    return image;
}

int64 channelBytes (const Image& i)   { return i.isValid() ? (int64) i.getWidth() * i.getHeight() : 0; }
}

//==============================================================================
struct Art::Decoded
{
    CGImageRef beauty = nullptr, shadow = nullptr;
    int64 bytes = 0;
    uint64 lastUse = 0;
    ~Decoded()   { if (beauty != nullptr) CGImageRelease (beauty); if (shadow != nullptr) CGImageRelease (shadow); }
};

/** A layer drawn once at the picture's size, on whole pixels (P1): a change of band then only copies pixels. */
struct Scaled
{
    Rectangle<int> area, shadowArea;     // in picture pixels
    CGImageRef beauty = nullptr, shadow = nullptr;
    int64 bytes = 0;
    Scaled() = default;
    Scaled (const Scaled&) = delete;
    ~Scaled()   { if (beauty != nullptr) CGImageRelease (beauty); if (shadow != nullptr) CGImageRelease (shadow); }
};

struct Art::Base
{
    Mapped picture;                      // the plate's visible part at the picture's size, on the background: premultiplied B, G, R, A, rows of w * 4
    int w = 0, h = 0;
    Rectangle<double> crop;
    std::map<String, Patch> patches;
    std::map<String, Outline> outlines;  // each piece's outline at this size and crop, made once (spot/item)
    std::map<String, std::unique_ptr<Scaled>> scaled;   // each piece's layer at this size and crop, made once (spot/item)
};

Image Art::pictureFor (int w, int h)
{
    // a composite no frame holds any more (only this list does) is drawn over again: the same memory, not new each time
    // (2026-12-08: a new 21 MB picture per composite at 1920 kept malloc's freed blocks growing; since 2026-12-11 a
    //  picture is not malloc's at all)
    pictures.erase (std::remove_if (pictures.begin(), pictures.end(), [w, h] (const Image& i)
                                    { return (i.getWidth() != w || i.getHeight() != h) && i.getReferenceCount() <= 1; }), pictures.end());

    for (auto& i : pictures)
        if (i.getReferenceCount() <= 1)
            return i;

    // in memory of our own, not malloc's (see MappedPixels); JUCE's own image only if the system would not map it
    pictures.push_back (Image (MappedImageType().create (Image::ARGB, w, h, false)));
    return pictures.back();
}

namespace
{
Array<Art*>& everyRoom()   // (message thread only: made, asked and deleted there)
{
    static Array<Art*> all;
    return all;
}
}

Art::Art (std::unique_ptr<Catalogue> c)  : Thread ("Live Room stage art"), cat (std::move (c))
{
    JUCE_ASSERT_MESSAGE_THREAD
    everyRoom().add (this);
    startThread (Thread::Priority::low);
}

Art::~Art()
{
    JUCE_ASSERT_MESSAGE_THREAD
    everyRoom().removeFirstMatchingValue (this);
    cancelPendingUpdate();
    signalThreadShouldExit();
    notify();
    stopThread (5000);
}

void Art::request (const std::vector<Piece>& pieces, int w, int h, float scale, Rectangle<double> crop)
{
    JUCE_ASSERT_MESSAGE_THREAD

    for (auto* other : everyRoom())   // one room's pictures at a time (see TWO ROOMS in the header)
        if (other != this)
            other->rest();

    // Never more pixels than the art has for this crop. A larger picture is the plate and every layer scaled up, which
    // looks no sharper than the view scaling the finished picture (it does: it draws a frame into its crop's rectangle
    // whatever the picture's size) and costs the square of it in memory: 48 MB a picture at 5120 x 2478 against 27.
    // (2026-12-10, Tests/stage_rooms.py: +48 MB a visit at 5120 wide from a 3840 crop, 768 MB after thirteen, put down
    // then to CoreGraphics keeping a buffer for every plate it scaled up. That was the wrong owner: it was the
    // pictures passing through malloc, see MappedPixels. The cap stays for the reason above.) `scale` stays picture
    // pixels per point, so lines keep their width.
    w = jmax (1, w);
    h = jmax (1, h);

    if (const auto most = (int) std::floor (crop.getWidth()); most >= 1 && w > most)
    {
        const auto k = (double) most / (double) w;
        h = jmax (1, roundToInt ((double) h * k));
        scale = (float) ((double) scale * k);
        w = most;
    }

    const ScopedLock sl (lock);
    pending = Request { pieces, w, h, scale, crop };
    restAsked = false;   // (this room is the one wanted now)
    notify();
}

void Art::rest()
{
    const ScopedLock sl (lock);
    restAsked = true;
    notify();
}

void Art::letGo()
{
    // (the background thread's own: the frame last made keeps its picture, its outlines and its patches, which are
    //  shared images, and the hit masks stay for the message thread)
    base.reset();
    cache.clear();
    pictures.clear();
    holding = false;
}

std::shared_ptr<const Art::Frame> Art::latest() const
{
    const ScopedLock sl (lock);
    return frame;
}

bool Art::busy() const
{
    const ScopedLock sl (lock);
    return working || pending.has_value();
}

const Art::Mask* Art::hitMask (const String& spot, const String& item) const
{
    const ScopedLock sl (lock);
    const auto found = hits.find (spot + "/" + item);
    return found != hits.end() ? found->second.get() : nullptr;
}

const Art::Mask* Art::floorMask (const String& placeId) const
{
    const ScopedLock sl (lock);
    const auto found = floors.find (placeId);
    return found != floors.end() ? found->second.get() : nullptr;
}

void Art::handleAsyncUpdate()
{
    if (onReady != nullptr)
        onReady();
}

void Art::run()
{
    while (! threadShouldExit())
    {
        std::optional<Request> next;
        auto resting = false;
        {
            const ScopedLock sl (lock);
            std::swap (next, pending);
            working = next.has_value();
            resting = restAsked && ! working;
            restAsked = restAsked && working;   // (asked while there is still something to build: after it)
        }

        if (! next.has_value())
        {
            if (resting && holding)
                letGo();

            // nothing asked of this room for a while: the same, by itself
            if (! wait (holding ? restAfterMs : -1) && holding)
            {
                const ScopedLock sl (lock);
                restAsked = ! pending.has_value();
            }

            continue;
        }

        holding = true;
        auto built = build (*next);
        {
            const ScopedLock sl (lock);
            frame = std::move (built);
            working = false;
        }
        triggerAsyncUpdate();
    }
}

namespace
{
/** A layer as it is kept, decoded and scaled: its spot and item, and for a pedal's body its paint too. */
String layerKey (const Catalogue& cat, const Piece& piece)
{
    auto key = piece.spot + "/" + piece.item;

    if (auto* info = cat.layer (piece.spot, piece.item); info != nullptr && info->paint)
        key << "@" << piece.paint.toDisplayString (false) << "/" << String (piece.sheen, 3);

    return key;
}
}

Art::Decoded* Art::decodedLayer (const Piece& piece, Frame& f)
{
    const auto& spotId = piece.spot;
    const auto& item = piece.item;
    const auto key = layerKey (*cat, piece);

    if (auto found = cache.find (key); found != cache.end())
    {
        found->second->lastUse = ++useCounter;
        return found->second.get();
    }

    Pixels beauty, shadow;

    if (! decode (cat->file (spotId, item, ".png"), 4, beauty))
    {
        f.missing.add (spotId + "/" + item);
        return nullptr;
    }

    ++f.decoded;

    // a pedal's body: its paint layer tinted in the piece's paint, its other parts over it (section 6), and from here on
    // an ordinary beauty. The paint layer is held only while this is made.
    if (auto* info = cat->layer (spotId, item); info != nullptr && info->paint)
    {
        Pixels paint;

        if (! decode (cat->file (spotId, item, ".paint.png"), 4, paint, 1, true) || paint.w != beauty.w || paint.h != beauty.h)
        {
            f.missing.add (spotId + "/" + item + ".paint");
            return nullptr;
        }

        ++f.decoded;
        std::vector<uint8> tinted (beauty.data.size());
        tintPedal (cat->tint, *info, piece.paint, piece.sheen, paint.data.data(), beauty.data.data(), tinted.data(), beauty.w * beauty.h);
        beauty.data = std::move (tinted);
    }

    auto d = std::make_unique<Decoded>();
    d->bytes = beauty.bytes();
    d->beauty = makeImage (std::move (beauty));

    if (decode (cat->file (spotId, item, ".shadow.png"), 1, shadow))
    {
        ++f.decoded;
        d->bytes += shadow.bytes();
        d->shadow = makeImage (std::move (shadow));
    }

    d->lastUse = ++useCounter;
    return (cache[key] = std::move (d)).get();
}

void Art::trimCache (int64 limit)
{
    for (;;)
    {
        int64 total = 0;
        auto oldest = cache.end();

        for (auto i = cache.begin(); i != cache.end(); ++i)
        {
            total += i->second->bytes;

            if (oldest == cache.end() || i->second->lastUse < oldest->second->lastUse)
                oldest = i;
        }

        if (total <= limit || oldest == cache.end())
            return;

        cache.erase (oldest);
    }
}

std::shared_ptr<Art::Frame> Art::build (const Request& rq)
{
    const auto started = Time::getMillisecondCounterHiRes();
    auto f = std::make_shared<Frame>();
    f->crop = rq.crop;
    f->scale = rq.scale;
    f->pieces = rq.pieces;
    const auto W = rq.w, H = rq.h;
    const auto sx = (double) W / rq.crop.getWidth(), sy = (double) H / rq.crop.getHeight();
    const auto toPicture = [&] (Rectangle<int> master)
    {
        return Rectangle<double> ((master.getX() - rq.crop.getX()) * sx, (master.getY() - rq.crop.getY()) * sy, master.getWidth() * sx, master.getHeight() * sy);
    };

    // the floor patches' masks, once (small: the hit areas of free places)
    if (floors.empty() && ! floorsTried)
        for (auto& p : cat->places)
        {
            floorsTried = true;

            if (p.floorFile.isEmpty())   // (no patch in this catalogue: the place is offered by its house gear alone)
                continue;

            Pixels px;

            if (decode (cat->dir.getChildFile (p.floorFile), 1, px))
            {
                auto m = std::make_shared<Mask>();
                m->box = p.floorBox;
                m->scale = 1;
                m->w = px.w;
                m->h = px.h;
                m->a = std::move (px.data);
                const ScopedLock sl (lock);
                floors[p.id] = m;
            }
            else
            {
                f->missing.add (p.floorFile);
            }
        }

    // 1. the plate's visible part, kept while the size and crop stay (a change of band needs only the layers again)
    if (base == nullptr || base->w != W || base->h != H || base->crop != rq.crop)
    {
        base.reset();   // (the old one goes before the new is made: never two plates at once)
        pictures.erase (std::remove_if (pictures.begin(), pictures.end(), [] (const Image& i) { return i.getReferenceCount() <= 1; }), pictures.end());
        const auto b0 = Time::getMillisecondCounterHiRes();
        auto b = std::make_unique<Base>();
        b->w = W;
        b->h = H;
        b->crop = rq.crop;
        b->picture = Mapped ((size_t) W * (size_t) H * 4);

        // The plate is drawn by ImageIO straight into that picture: the file is never read into a buffer of ours and its
        // full-size pixels are never held by us (three full-size buffers passed through malloc here until 2026-12-10, 250 MB
        // that stayed counted after they were freed). The smallest plate that is large enough: one the art scaled down
        // ("smaller"), else the full one decoded at half or a quarter size when the picture is well under that.
        const auto plateArea = toPicture (cat->master);
        auto plateFile = cat->plateFile;
        auto plateWidth = (double) cat->master.getWidth();

        for (auto& smaller : cat->smallerPlates)
            if (const auto w = cat->master.getWidth() * smaller.scale; w < plateWidth && plateArea.getWidth() <= w * 1.05)
            {
                plateFile = smaller.file;
                plateWidth = w;
            }

        int subsample = 1;

        while (subsample < 4 && plateArea.getWidth() * (subsample * 2) <= plateWidth * 1.05)
            subsample *= 2;

        CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
        CF<CGContextRef> context (b->picture.data != nullptr
                                    ? CGBitmapContextCreate (b->picture.data, (size_t) W, (size_t) H, 8, (size_t) W * 4, space,
                                                             (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little)
                                    : nullptr);
        CF<CGImageRef> image (openImage (cat->dir.getChildFile (plateFile), subsample));

        if (context != nullptr)
        {
            CGContextSetRGBFillColor (context, background.getFloatRed(), background.getFloatGreen(), background.getFloatBlue(), 1.0);
            CGContextFillRect (context, CGRectMake (0, 0, W, H));

            if (image != nullptr)
            {
                ++f->decoded;
                CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
                CGContextDrawImage (context, CGRectMake (plateArea.getX(), H - plateArea.getBottom(), plateArea.getWidth(), plateArea.getHeight()), image);
            }
        }

        if (image == nullptr || context == nullptr)
            f->missing.add (plateFile);

        // the floor patches at this size: their light, and their edges (1 pt, 2 pt, dashed)
        for (auto& p : cat->places)
        {
            const auto mask = floorMask (p.id);

            if (mask == nullptr)
                continue;

            const auto at = toPicture (p.floorBox);
            const auto pad = (int) std::ceil (2.0 * rq.scale) + 2;
            const auto area = at.getSmallestIntegerContainer().expanded (pad);
            Pixels px { mask->w, mask->h, 1, mask->a };
            CF<CGImageRef> image (makeImage (std::move (px)));
            const auto a = greyAt (image, at - area.getPosition().toDouble(), area.getWidth(), area.getHeight());
            Patch patch;
            patch.area = area;
            patch.fill = channelImage (a, area.getWidth(), area.getHeight());
            const auto thin = ring (a, area.getWidth(), area.getHeight(), jmax (1, roundToInt (rq.scale)), 110);
            patch.edge = channelImage (thin, area.getWidth(), area.getHeight());
            patch.wide = channelImage (ring (a, area.getWidth(), area.getHeight(), jmax (2, roundToInt (2.0f * rq.scale)), 110), area.getWidth(), area.getHeight());
            auto dashed = thin;
            const auto dash = jmax (3, roundToInt (4.0f * rq.scale));

            for (int y = 0; y < area.getHeight(); ++y)
                for (int x = 0; x < area.getWidth(); ++x)
                    if (((x + area.getX()) / dash) % 2 == 1)
                        dashed[(size_t) (y * area.getWidth() + x)] = 0;

            patch.dashed = channelImage (dashed, area.getWidth(), area.getHeight());
            b->patches[p.id] = std::move (patch);
        }

        base = std::move (b);
        f->baseMs = Time::getMillisecondCounterHiRes() - b0;
    }

    // 2. every shadow, then every beauty far to near, over a copy of the plate
    Image picture = pictureFor (W, H);
    {
        const Image::BitmapData to (picture, Image::BitmapData::writeOnly);

        if (base->picture.data != nullptr)
            for (int y = 0; y < H; ++y)
                memcpy (to.getLinePointer (y), base->picture.data + (size_t) y * (size_t) W * 4, (size_t) W * 4);
    }
    std::vector<Decoded*> layers;

    for (auto& piece : rq.pieces)
        layers.push_back (decodedLayer (piece, *f));

    // each layer at the picture's size, made once per size and crop (resampling 40 big layers each time cost ~0.4 s)
    std::vector<const Scaled*> drawn (rq.pieces.size(), nullptr);

    for (size_t i = 0; i < rq.pieces.size(); ++i)
    {
        auto* d = layers[i];
        auto* info = cat->layer (rq.pieces[i].spot, rq.pieces[i].item);

        if (d == nullptr || info == nullptr)
            continue;

        const auto key = layerKey (*cat, rq.pieces[i]);   // (a pedal repainted is another layer)
        auto& slot = base->scaled[key];

        if (slot == nullptr)
        {
            slot = std::make_unique<Scaled>();
            const auto at = toPicture (info->box);
            slot->area = at.getSmallestIntegerContainer().getIntersection ({ 0, 0, W, H });

            if (! slot->area.isEmpty())
            {
                Pixels px { slot->area.getWidth(), slot->area.getHeight(), 4, std::vector<uint8> ((size_t) (slot->area.getWidth() * slot->area.getHeight() * 4), 0) };
                CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
                CF<CGContextRef> context (CGBitmapContextCreate (px.data.data(), (size_t) px.w, (size_t) px.h, 8, (size_t) px.w * 4, space,
                                                                 (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little));
                if (context != nullptr)
                {
                    const auto r = at - slot->area.getPosition().toDouble();
                    CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
                    CGContextDrawImage (context, CGRectMake (r.getX(), px.h - r.getBottom(), r.getWidth(), r.getHeight()), d->beauty);
                }

                slot->bytes += px.bytes();
                slot->beauty = makeImage (std::move (px));
            }

            if (d->shadow != nullptr)
            {
                const auto sat = toPicture (info->shadowBox);
                slot->shadowArea = sat.getSmallestIntegerContainer().getIntersection ({ 0, 0, W, H });

                if (! slot->shadowArea.isEmpty())
                {
                    auto grey = greyAt (d->shadow, sat - slot->shadowArea.getPosition().toDouble(), slot->shadowArea.getWidth(), slot->shadowArea.getHeight());
                    Pixels px { slot->shadowArea.getWidth(), slot->shadowArea.getHeight(), 1, std::move (grey) };
                    slot->bytes += px.bytes();
                    slot->shadow = makeImage (std::move (px));
                }
            }
        }

        drawn[i] = slot.get();
    }

    {
        DrawInto into (picture);
        CGContextSetInterpolationQuality (into.context, kCGInterpolationNone);   // (whole pixels, one to one)

        for (auto* sc : drawn)
            if (sc != nullptr && sc->shadow != nullptr)
            {
                // the shadow darkens what is under it by its value: black, with the shadow as its alpha
                const auto r = into.flipped (sc->shadowArea.toDouble());
                CGContextSaveGState (into.context);
                CGContextClipToMask (into.context, r, sc->shadow);
                CGContextSetRGBFillColor (into.context, 0, 0, 0, 1);
                CGContextFillRect (into.context, r);
                CGContextRestoreGState (into.context);
            }

        for (size_t i = 0; i < drawn.size(); ++i)
            if (auto* sc = drawn[i]; sc != nullptr && sc->beauty != nullptr)
            {
                const auto r = into.flipped (sc->area.toDouble());

                if (! rq.pieces[i].faded)
                {
                    CGContextDrawImage (into.context, r, sc->beauty);
                    continue;
                }

                // faded (on standby, in the equipment room): the piece darkened in a layer of its own, so only it is
                CGContextBeginTransparencyLayerWithRect (into.context, r, nullptr);
                CGContextDrawImage (into.context, r, sc->beauty);
                CGContextSetBlendMode (into.context, kCGBlendModeSourceAtop);
                CGContextSetRGBFillColor (into.context, 0.04, 0.04, 0.05, fadedDarkness);
                CGContextFillRect (into.context, r);
                CGContextEndTransparencyLayer (into.context);
                CGContextSetBlendMode (into.context, kCGBlendModeNormal);
            }
    }

    // 3. each piece's outline at this size, from its alpha; its hit mask, kept for the message thread
    for (size_t i = 0; i < rq.pieces.size(); ++i)
    {
        Outline o;
        auto* info = cat->layer (rq.pieces[i].spot, rq.pieces[i].item);

        // Only where the piece itself is seen (the owner's word of 2026-12-11): what stands nearer the camera and overlaps
        // it takes its part of the ring away. The nearer pieces that overlap are part of the outline's key.
        std::vector<size_t> nearer;

        if (info != nullptr && layers[i] != nullptr)
        {
            const auto mine = toPicture (info->box).getSmallestIntegerContainer().expanded ((int) std::ceil (2.0 * rq.scale) + 2);

            for (size_t j = i + 1; j < rq.pieces.size(); ++j)
                if (auto* other = cat->layer (rq.pieces[j].spot, rq.pieces[j].item); other != nullptr && layers[j] != nullptr
                                                                                   && toPicture (other->box).getSmallestIntegerContainer().intersects (mine))
                    nearer.push_back (j);
        }

        auto outlineKey = rq.pieces[i].spot + "/" + rq.pieces[i].item;

        for (auto j : nearer)
            outlineKey << "|" << rq.pieces[j].spot << "/" << rq.pieces[j].item;

        if (auto made = base->outlines.find (outlineKey); made != base->outlines.end())
        {
            o = made->second;   // (the same images: shared, not copied)
            f->outlineBytes += channelBytes (o.thin) + channelBytes (o.thick);
        }
        else if (auto* d = layers[i]; d != nullptr && info != nullptr)
        {
            const auto at = toPicture (info->box);
            const auto pad = (int) std::ceil (2.0 * rq.scale) + 2;
            o.area = at.getSmallestIntegerContainer().expanded (pad);
            const auto aw = o.area.getWidth(), ah = o.area.getHeight();
            const auto a = alphaAt (d->beauty, at - o.area.getPosition().toDouble(), aw, ah);
            auto thin = ring (a, aw, ah, jmax (1, roundToInt (rq.scale)), 100);
            auto thick = ring (a, aw, ah, jmax (2, roundToInt (2.0f * rq.scale)), 100);

            for (auto j : nearer)
            {
                const auto cover = alphaAt (layers[j]->beauty, toPicture (cat->layer (rq.pieces[j].spot, rq.pieces[j].item)->box) - o.area.getPosition().toDouble(), aw, ah);

                for (size_t k = 0; k < cover.size(); ++k)
                    if (cover[k] > 64)
                        thin[k] = thick[k] = 0;
            }

            o.thin = channelImage (thin, aw, ah);
            o.thick = channelImage (thick, aw, ah);
            f->outlineBytes += channelBytes (o.thin) + channelBytes (o.thick);
            base->outlines[outlineKey] = o;
        }

        f->outlines.push_back (std::move (o));

        const auto key = rq.pieces[i].spot + "/" + rq.pieces[i].item;
        bool known;
        {
            const ScopedLock sl (lock);
            known = hits.count (key) > 0;
        }

        if (! known && info != nullptr)
        {
            Pixels px;

            if (decode (cat->file (rq.pieces[i].spot, rq.pieces[i].item, ".hit.png"), 1, px))
            {
                auto m = std::make_shared<Mask>();
                m->box = info->hitBox;   // (box, unless the layer says otherwise)
                m->scale = info->hitScale;
                m->w = px.w;
                m->h = px.h;
                m->a = std::move (px.data);
                const ScopedLock sl (lock);
                hits[key] = m;
            }
        }
    }

    trimCache (cacheLimit);
    f->picture = picture;
    f->patches = base->patches;
    f->ms = Time::getMillisecondCounterHiRes() - started;

    for (auto& c : cache)
        f->cacheBytes += c.second->bytes;

    for (auto& sc : base->scaled)
        f->scaledBytes += sc.second->bytes;

    f->baseBytes = (int64) W * H * 4;
    f->pictureBytes = (int64) W * H * 4;

    for (auto& p : f->patches)
        f->outlineBytes += channelBytes (p.second.fill) + channelBytes (p.second.edge) + channelBytes (p.second.wide) + channelBytes (p.second.dashed);
    {
        const ScopedLock sl (lock);

        for (auto& m : hits)     f->maskBytes += (int64) m.second->a.size();
        for (auto& m : floors)   f->maskBytes += (int64) m.second->a.size();
    }

    return f;
}

String measureRooms (const File& liveDir, const File& equipmentDir, int w, int h, const Engine& engine, int playerId, const File& out)
{
    JUCE_ASSERT_MESSAGE_THREAD
    String error;
    auto liveCat = Catalogue::read (liveDir, error, Room::live, &engine.room());

    if (liveCat == nullptr)
        return "the live room: " + error;

    auto eqCat = Catalogue::read (equipmentDir, error, Room::equipment);

    if (eqCat == nullptr)
        return "the equipment room: " + error;

    Array<var> steps;
    const auto megabytes = [] (int64 bytes) { return (double) bytes / 1048576.0; };
    const auto start = footprint();

    const auto note = [&] (const String& what, const Art* shown)
    {
        auto* o = new DynamicObject();
        o->setProperty ("step", what);
        o->setProperty ("footprintMB", megabytes (footprint()));
        o->setProperty ("overStartMB", megabytes (footprint() - start));

        if (shown != nullptr)
            if (const auto f = shown->latest())
            {
                o->setProperty ("ms", f->ms);
                o->setProperty ("plateMs", f->baseMs);
                o->setProperty ("pieces", (int) f->pieces.size());
                o->setProperty ("missing", f->missing.size());
                o->setProperty ("pictureMB", megabytes (f->pictureBytes));
                o->setProperty ("plateMB", megabytes (f->baseBytes));
                o->setProperty ("decodedMB", megabytes (f->cacheBytes));
                o->setProperty ("scaledMB", megabytes (f->scaledBytes));
                o->setProperty ("outlineMB", megabytes (f->outlineBytes));
                o->setProperty ("maskMB", megabytes (f->maskBytes));
            }

        steps.add (var (o));
    };

    // (the art thread hands a frame over under its lock: the message thread, which this holds, is not needed for it)
    const auto built = [] (Art& art, const std::shared_ptr<const Art::Frame>& old)
    {
        for (int i = 0; i < 3000; ++i)
        {
            if (const auto f = art.latest(); f != nullptr && f != old && ! art.busy())
                return true;

            Thread::sleep (10);
        }

        return false;
    };

    note ("before", nullptr);
    {
        Art live (std::move (liveCat));
        const auto livePieces = layout (live.catalogue(), engine);
        const auto liveCrop = cropFor (live.catalogue(), w, h);
        live.request (livePieces, w, h, 2.0f, liveCrop);

        if (! built (live, nullptr))
            return "the live room's picture was not made in 30 s";

        note ("the live room built", &live);

        Art equipment (std::move (eqCat));
        const auto eqPieces = layoutEquipment (equipment.catalogue(), engine, playerId, 0);
        const auto eqCrop = cropFor (equipment.catalogue(), w, h);
        equipment.request (eqPieces, w, h, 2.0f, eqCrop);

        if (! built (equipment, nullptr))
            return "the equipment room's picture was not made in 30 s";

        Thread::sleep (500);   // (the live room lets go on its own thread)
        note ("the equipment room built, the live room resting", &equipment);

        auto before = live.latest();
        live.request (livePieces, w, h, 2.0f, liveCrop);
        built (live, before);
        Thread::sleep (500);
        note ("the live room built again, the equipment room resting", &live);

        const auto visits = [&] (int times)   // back and forth, as a person choosing gear for one player after another
        {
            for (int i = 0; i < times; ++i)
            {
                before = equipment.latest();
                equipment.request (eqPieces, w, h, 2.0f, eqCrop);
                built (equipment, before);
                before = live.latest();
                live.request (livePieces, w, h, 2.0f, liveCrop);
                built (live, before);
            }

            Thread::sleep (500);
        };

        visits (5);
        note ("after five more visits to each", &live);
        visits (20);   // (does it level off? the plan's method: it must)
        note ("after twenty-five more visits to each", &live);

        live.rest();
        Thread::sleep (500);
        note ("both resting", &live);
    }

    Thread::sleep (300);
    note ("both closed", nullptr);

    auto* root = new DynamicObject();
    root->setProperty ("w", w);
    root->setProperty ("h", h);
    root->setProperty ("steps", steps);
    out.replaceWithText (JSON::toString (var (root)));
    return {};
}
}
