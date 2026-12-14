#pragma once

#include <JuceHeader.h>

/*  THE PLACES IN THE ROOM (docs/stage-photoreal-plan.md 1.3 to 1.8; Design/03-stage.md revision P, P5 and P6).

    A *station* (on screen: a "place") is one player's fixed place in the room: the drum riser, Front left, Middle right.
    Each player in the band stands at one, or at none ("not in the room"): that is only a picture, and nothing about the
    sound, the mixes, the phones or recording depends on it.

    Everything here is pure: no Engine, no Member, no pictures. The engine hands it the band as a list of Players and
    stores what comes back (Engine::seatEveryone, Engine::setStation), so the rules can be checked by table with no
    window (`--test-places`). Message thread only; nothing here is read by the audio thread.

    The table of places is built in, copied from art/stage/study.json (room "woodroom-b", the owner's eight of
    2026-12-09; names and orders Design/03-stage.md R1). Tests/stage_places.py holds the one against the other.
*/
namespace stage
{
enum class Kind { drum, keys, stringed, vocal };

struct Station
{
    String id, name;
    std::vector<Kind> takes;   // who may stand there: the riser a drummer only, a floor place anyone else
    String art;                // the place's id in the art's files (art/stage/study.json: "g1" for l2)

    bool isRiser() const       { return takes.size() == 1 && takes.front() == Kind::drum; }
};

struct Plan
{
    String roomId;                                     // written to session.xml as stageRoom: a band from another room is seated again by the orders
    std::vector<Station> stations;                     // in the order of the band strip
    StringArray drums, keys, guitar, bass, vocals;     // the orders of preference: each but the drummer's names every floor place

    const Station* find (const String& id) const;
    StringArray orderFor (Kind, bool bassFirst) const; // the places of that kind, in the order a player of that kind takes them
};

/** The room in use: the drum riser and seven floor places. */
const Plan& plan();
inline const Plan& eightPlaces()   { return plan(); }   // (the name the live room's code knew it by, Source/StageScene*: goes with that code, plan 10.7)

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
     2. Everyone else, in list order (earlier players first), takes firstFree; none free: not in the room. So does a
        band saved before places, or for another room: by the orders, not by where they stood (owner, 2026-12-09).
    Nobody is ever moved off a place that is theirs to make room for someone else. */
void seat (const Plan&, std::vector<Player>&);

/** Whether one player can be put at a place (Stands at, or a drop), and why not. */
enum class Move
{
    ok,                        // a free place, or a swap the other player can make
    same,                      // it is where they stand already (nothing to do)
    unknownPlace,              // no such place in this room
    wrongKind,                 // the place is not for them (a drummer on the floor, anyone else on the riser)
    otherCannotSwap            // taken by someone who could not stand at the mover's place (not possible with a riser and floor places only)
};

/** other: the index of the player at that place, or -1 if it is free. A player who is not in the room may take a
    taken place: the other player is then not in the room. */
Move check (const Plan&, const std::vector<Player>&, int who, const String& station, int& other);

/** Does it: the mover goes there, a player there goes to the mover's old place (or out of the room). Returns check's answer. */
Move move (const Plan&, std::vector<Player>&, int who, const String& station);

String kindName (Kind);                                // "drum", ... as in session dumps and tests

/** Runs the table tests in a JSON file and writes what came out (a test copy's `--test-places <in> <out>`). */
String runTableTests (const File& in, const File& out);
}
