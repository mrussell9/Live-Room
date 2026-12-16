#pragma once

#include <JuceHeader.h>

/*  THE PLACES IN THE ROOM (docs/stage-photoreal-plan.md 1.3 to 1.8; Design/03-stage.md revision P, P5 and P6).

    A *station* (on screen: a "place") is one player's fixed place in the room: the drum riser, Front left, Middle right.
    Each player in the band stands at one, or at none ("not in the room"): that is only a picture, and nothing about the
    sound, the mixes, the phones or recording depends on it.

    Everything here is pure: no Engine, no Member, no pictures. The engine hands it the band as a list of Players and
    stores what comes back (Engine::seatEveryone, Engine::setStation), so the rules can be checked by table with no
    window (`--test-places`). Message thread only; nothing here is read by the audio thread.

    The tables of places are built in, one for each room the band can play in (docs/rooms-plan.md sections 3 and 5):
    the Solo room ("solo-a", one place), the Small room ("small-a", four) and the Big room ("woodroom-b", the owner's
    eight of 2026-12-09; names and orders Design/03-stage.md R1). Each is copied from the art's file for that room
    (art/stage/solo2.json and small.json's `places`, art/stage/study.json's stations; docs/rooms-plan.md 3.5), and
    Tests/stage_places.py holds each pair together. No place id is in two rooms, so an id always says which room it is of.
    There is no table "in use" here: the band's room is the engine's to know (Engine::room), and every rule below is
    handed the table it is to judge by.
*/
namespace stage
{
enum class Kind { drum, keys, stringed, vocal };

struct Station
{
    String id, name;
    std::vector<Kind> takes;   // who may stand there: the Big room's riser a drummer only, its floor places anyone else;
                               // the Small room's kit place and the Solo room's one place anyone
    String art;                // the place's id in the art's files (art/stage/study.json: "g1" for l2; in the two new rooms the same id)
    String stool;              // the catalogue's spot for a stool at this place ("sm2.stool": docs/rooms-plan.md 13), drawn with a
                               // guitar or bass on the stand; empty: the room has none (the Big room). Only a name for the art's
                               // spot: whether a stool is drawn is the catalogue's and the layout's, never a room id's

    bool isRiser() const       { return takes.size() == 1 && takes.front() == Kind::drum; }
};

struct Plan
{
    String roomId;                                     // written to session.xml as stageRoom: the band's room, and the room its stations belong to
    String name;                                       // "Solo room", "Small room", "Big room" (Design/09-rooms.md R1)
    int most = 0;                                      // how many players the room holds; 0: no limit (the Big room: docs/rooms-plan.md 6.2)
    std::vector<Station> stations;                     // in the order of the band strip, left to right as seen
    StringArray drums, keys, guitar, bass, vocals;     // the orders of preference: each names every place that takes that kind

    const Station* find (const String& id) const;
    StringArray orderFor (Kind, bool bassFirst) const; // the places of that kind, in the order a player of that kind takes them
    bool holds (int players) const                     { return most <= 0 || players <= most; }
};

/** Every room of this build, smallest first: the Solo room, the Small room, the Big room. */
const std::vector<Plan>& rooms();

/** The room with that id; nullptr: not a room of this build (an older room, a later build's, or nothing). */
const Plan* room (const String& roomId);

/** The Big room: the drum riser and seven floor places. What a band file with no stageRoom, or with one this build
    does not know, is read as (docs/rooms-plan.md section 4). */
const Plan& bigRoom();

/** The place with that id in whichever room has it (no id is in two rooms); nullptr: no room's. */
const Station* placeAnywhere (const String& id);

/** Whether a player of that kind may stand there. */
bool accepts (const Station&, Kind);

/** One player, as the seating rules see them. key: anything that names them (the engine uses the uid). */
struct Player
{
    String key;
    Kind kind = Kind::vocal;
    bool bassFirst = false;    // a guitar-and-bass player whose main instrument is a bass (their own order of preference)
    String station;            // where they stand; empty: not in the room (or not seated yet)
    String wish;               // a place to take if it is free (the Add player sheet opened from a place)
};

/** The first free place a player of that kind takes: their wish if it is free and takes them, else their order of
    preference. Empty: none, so they are not in the room. */
String firstFree (const Plan&, const Player&, const StringArray& taken);

/** Seats the whole band, changing as little as it can:
     1. A player keeps a place that exists, takes their kind and nobody earlier in the list holds.
     2. Everyone else, in list order (earlier players first), takes firstFree. So does a band saved before places, or
        for another room: by the orders, not by where they stood (owner, 2026-12-09).
     3. A player who finds none free may take a place that takes them from a player who has a free place elsewhere:
        that player goes to their own first free place (docs/rooms-plan.md 5.3). The places are tried in the
        newcomer's order. This is the Small room's drummer finding the kit's place held by a guitarist while a front
        place is free. It cannot happen in the Big room (whoever holds a place a newcomer needs has nowhere else to
        go: the riser takes only drummers, the floor only the others) nor in the Solo room (one place).
     4. Still none: not in the room.
    Apart from 3, nobody is moved off a place that is theirs to make room for someone else. */
void seat (const Plan&, std::vector<Player>&);

/** Whether one player can be put at a place (Stands at, or a drop), and why not. */
enum class Move
{
    ok,                        // a free place, or a swap the other player can make
    same,                      // it is where they stand already (nothing to do)
    unknownPlace,              // no such place in this room
    wrongKind,                 // the place is not for them (a drummer on the floor, anyone else on the riser)
    otherCannotSwap            // taken by someone who could not stand at the mover's place (the Small room: a guitarist dropped on the
                               // drummer at the kit's place; not possible in the Big room, with a riser and floor places only)
};

/** other: the index of the player at that place, or -1 if it is free. A player who is not in the room may take a
    taken place: the other player is then not in the room. */
Move check (const Plan&, const std::vector<Player>&, int who, const String& station, int& other);

/** Does it: the mover goes there, a player there goes to the mover's old place (or out of the room). Returns check's answer. */
Move move (const Plan&, std::vector<Player>&, int who, const String& station);

String kindName (Kind);                                // "drum", ... as in session dumps and tests

//==============================================================================
/*  THE STORAGE AREA (docs/rooms-plan.md section 11; the owner, 2026-12-15 and 2026-12-16).

    The one part of a room where the band's instruments that are not live are kept: guitars and basses on a floor
    rack, a keyboard against a wall, a kit as drum cases with a cymbal bag. `store` says, for every such instrument
    the band owns, whether it is drawn there and at which spot, or why not. The rooms' layout and the Gear sidebar
    both ask it, so the picture and the sentence cannot disagree.

    Pure, as the seating rules above: no Engine, no Member, no catalogue, no pictures. Whoever asks hands it the
    band's instruments and how many spots the room's catalogue has. Only a picture: message thread only, and nothing
    about the sound, the mixes, the phones or recording depends on what it answers.

    What the caller hands over, and what the rule therefore never asks:
     - only guitars (an acoustic too), basses, keyboards and kits. A microphone is always live and drawn at the place,
       an audio source is never drawn: neither is in the list.
     - every such instrument of every player, in the band's order: player by player in the order the players were
       added (Engine::members), and within a player their instruments in their own order. Never the order the players
       stand across the picture, so a drag to another place does not reshuffle the rack.
     - `standby` as the engine has it (Member::standby: its player has another instrument live, or all of theirs off).
       That is the whole test of being stored. Whether its player has a place in the room is not asked (a player who
       is "Not in the room" still owns their guitars, and the storage is the band's), nor its plugin or its input.
*/
struct Owned
{
    enum What { stringed, keys, kit };   // a guitar or bass; a keyboard; a drum kit

    String player, instrument;           // whatever names them for the caller (uids); the rule only hands `instrument` back
    What what = stringed;
    bool standby = false;
};

/** How many storage spots the room's catalogue has (docs/rooms-plan.md 12.1): `rack` slots on the floor rack
    (store.rack1 to store.rack<N>), `wall` spots for a keyboard (store.wall1 ...), and whether it has the drum cases'
    spot (`cases`: 0 or 1; there is one spot, so anything above 1 is 1). All 0: the room has no storage area (the
    plain room, or a catalogue rendered before storage). A number below 0 is 0. */
struct Space
{
    int rack = 0, wall = 0, cases = 0;

    bool none() const   { return rack <= 0 && wall <= 0 && cases <= 0; }
};

/** One instrument's answer. `spot` is "rack1" ... "rack<N>", "wall1" ..., or "cases" (the catalogue's spot id is
    "store." + spot); empty: it is not drawn in the storage area, and `why` says why not. */
struct Stored
{
    enum Why
    {
        shown,        // stored, and drawn at `spot`
        inUse,        // not on standby: it is live, so it is not in storage (Gear's line for it is as it was)
        rackFull,     // a guitar or bass on standby past the rack's last slot
        wallFull,     // a keyboard on standby past the last wall spot (also a room with a rack and no wall spot)
        casesTaken,   // a kit on standby when another kit's cases stand there (also a room with a rack and no cases spot)
        noStorage     // on standby, in a room with no storage area at all: Gear says what it said before storage
    };

    String instrument, spot;
    Why why = inUse;
};

/** The rule. One answer for each instrument handed over, in the same order.
     - Not on standby: inUse.
     - On standby, in a room with no storage (Space::none): noStorage.
     - Otherwise it takes the next spot of its sort, counted in the order handed over: guitars and basses the rack's
       slots from rack1, keyboards the wall spots from wall1, the first kit the cases. One with no spot left is not
       drawn (rackFull, wallFull, casesTaken): the first ones in the order are the ones drawn.
    An instrument that is in use takes no spot, so the spots close up over it; they do not close up over one whose
    picture is missing at its slot, which is the layout's to leave empty (12.2), not this rule's. */
std::vector<Stored> store (const std::vector<Owned>&, Space);

/** Whether the rack's frame stands in the room: only with at least one instrument on it (never an empty rack,
    which would be gear nobody owns). The layout adds its own condition: the pictures must be there (12.2). */
bool rackShown (const std::vector<Stored>&);

String whyName (Stored::Why);                          // "shown", "inUse", "rackFull", ... as in tests

/** Runs the table tests in a JSON file and writes what came out (a test copy's `--test-places <in> <out>`):
    the seating rules' cases ("cases", each in the room it names; Tests/stage_places.py) and the storage rule's
    ("store"; Tests/stage_store.py). The answer also carries every room's table as built in ("rooms"). */
String runTableTests (const File& in, const File& out);
}
