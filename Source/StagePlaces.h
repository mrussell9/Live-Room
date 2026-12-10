#pragma once

#include <JuceHeader.h>

/*  THE PLACES IN THE ROOM (docs/stage-photoreal-plan.md 1.3 to 1.8; Design/03-stage.md revision P, P5 and P6).

    A *station* (on screen: a "place") is one player's fixed place in the room: the drum riser, Front left, the
    vocal booth. Each player in the band stands at one, or at none ("not in the room"): that is only a picture, and
    nothing about the sound, the mixes, the phones or recording depends on it.

    Everything here is pure: no Engine, no Member, no pictures. The engine hands it the band as a list of Players and
    stores what comes back (Engine::seatEveryone, Engine::setStation), so the rules can be checked by table with no
    window (`--test-places`). Message thread only; nothing here is read by the audio thread.

    The table of places is built in, copied from art/stage/room.json (room "woodroom-a"): ids, names, kinds, the
    orders of preference. When the stage-artist's catalogue writes Assets/stage/stage.json, this table is read from
    it instead (plan 2.5); until then a change to the room's places has to be made here too.
*/
namespace stage
{
enum class Kind { drum, keys, stringed, vocal };

struct Station
{
    String id, name;
    Kind kind;
    int side;                  // where it is across the room as the camera sees it: -1 left, 0 the middle, 1 right, 2 apart (the booth); old sessions keep their side (see seat)
    std::vector<Kind> takes {};   // who may stand there; empty: the older rule, its own kind and any singer (see accepts). With this filled, `kind` says only drum or floor
    String art {};             // the place's id in the art's files, where that is another one (art/stage/study.json: "g1" for l2); empty: the same
};

struct Plan
{
    String roomId;                                     // written to session.xml as stageRoom: a later, different room seats everyone again by rule
    std::vector<Station> stations;
    StringArray drums, keys, guitar, bass, vocals;     // the orders of preference, per the room brief (bass: Front right first, owner 2026-12-08)
    StringArray singerFallback;                        // where a singer stands when every singer place is taken: any free place with a microphone
    bool seatsOldSessionsBySide = true;                // a band from before places: by the side of the room each stood on, or (false) by the orders alone

    const Station* find (const String& id) const;
    StringArray orderFor (Kind, bool bassFirst) const; // the places of that kind, in the order a player of that kind takes them
};

const Plan& plan();                                    // the room in use

/** The live room's places: the drum riser, for a drummer only, and seven floor places, for anyone else (docs/stage-photoreal-plan.md
    8.1, with the owner's eight; names and orders Design/03-stage.md R1; art/stage/study.json). NOT IN USE: plan() is
    still the older room, and the app seats by that, until the engine's part is changed with it. */
const Plan& eightPlaces();

/** A place takes the kinds it lists (Station::takes). One that lists none: a player of its own kind, and any singer. */
bool accepts (const Station&, Kind);

/** One player, as the seating rules see them. key: anything that names them (the engine uses the uid). */
struct Player
{
    String key;
    Kind kind = Kind::vocal;
    bool bassFirst = false;    // a guitar-and-bass player whose main instrument is a bass (their own order of preference)
    String station;            // where they stand; empty: not in the room (or not seated yet)
    String wish;               // a place to take if it is free (the Add player sheet opened from a place)
    bool fromOldSession = false;   // read from a session saved before places existed: seated by their old side (see seat)
    float oldX = 0.5f;         // ...and where they stood across the old room (0 left .. 1 right)
};

/** The first free place a player of that kind takes: their wish if it is free and takes them, else their order of
    preference, else (a singer) any free place with a microphone. Empty: none, so they are not in the room. */
String firstFree (const Plan&, const Player&, const StringArray& taken);

/** Seats the whole band, changing as little as it can:
     1. A player keeps a place that exists, takes their kind and nobody earlier in the list holds.
     2. Everyone else, in list order (earlier players first): a player from an old session (no place saved) takes the
        first free place of their kind, in their order of preference, on the side of the room they stood on (old x
        below 0.40 left, above 0.60 right, else the middle), failing that one in the middle; then, for anyone still
        without one, firstFree; none free: not in the room. Drummers are not seated by side: the first takes the
        Drum riser wherever they stood (the Second kit is for a second drummer). Nobody is in a room whose plan says so
        (seatsOldSessionsBySide false, the eight places): a band from before places is seated by the orders.
    Nobody is ever moved off a place that is theirs to make room for someone else. */
void seat (const Plan&, std::vector<Player>&);

/** Whether one player can be put at a place (Stands at, or a drop), and why not. */
enum class Move
{
    ok,                        // a free place, or a swap the other player can make
    same,                      // it is where they stand already (nothing to do)
    unknownPlace,              // no such place in this room
    wrongKind,                 // the place is not for their kind ("The drum riser is for a drummer.")
    otherCannotSwap            // taken by someone who could not stand at the mover's place ("Mason plays drums")
};

/** other: the index of the player at that place, or -1 if it is free. A player who is not in the room may take a
    taken place: the other player is then not in the room. */
Move check (const Plan&, const std::vector<Player>&, int who, const String& station, int& other);

/** Does it: the mover goes there, a player there goes to the mover's old place (or out of the room). Returns check's answer. */
Move move (const Plan&, std::vector<Player>&, int who, const String& station);

// --- words (Design/03-stage.md P5: "Kinds in words")
String kindWords (Kind);                               // "drum", "keys", "guitar and bass", "singer"
String placesTitle (Kind);                             // "Drum places", "Keys places", "Guitar and bass places", "Singer places"
String playerWord (Kind);                              // "a drummer", "a keyboard player", "a guitarist or bassist", "a singer"
String kindName (Kind);                                // "drum", ... as in session dumps and tests

/** Runs the table tests in a JSON file and writes what came out (a test copy's `--test-places <in> <out>`).
    The file's "room": "eight" runs its cases on eightPlaces() instead of the room in use. */
String runTableTests (const File& in, const File& out);
}
