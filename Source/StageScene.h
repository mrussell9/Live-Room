#pragma once

#include "StageCamera.h"
#include "StagePlaces.h"

/*  THE BAND ON THE SPOTS, AND WHAT IS UNDER THE POINTER (docs/stage-photoreal-plan.md 8.1, 9.5, 9.7; Design/03-stage.md
    R3, R5). What stands where for a band, which boxes a player's view must keep whole, and what a ray from the camera
    meets. Pure, as StagePlaces is: no Engine, no Member, no engine, no pictures; the Stage hands in the band as plain
    lists. Message thread. Tested by table (`--test-stage-scene`, Tests/stage_scene.py).

    It is to take over stage::layout and the hit masks of StageArt, which the old room still uses. */
namespace stage::scene
{

//======================================================================================================================
// the room, as the art's export describes it

/** Where something stands: yaw in degrees about z (its front is toward -y at 0), as the study's spots. */
struct Frame
{
    Vec at;
    double yaw = 0.0;

    Vec out (Vec local) const;                // from the thing's own metres to the room's
    Vec in (Vec room) const;
    Vec turnedIn (Vec direction) const;
};

/** A simple solid a click can meet, in its item's own metres. Generous on purpose: a mic stand is a hand wide. */
struct Shape
{
    enum class Type { box, capsule, cylinder };
    Type type = Type::box;
    Vec a, b;                                 // box: its middle and its whole size. capsule, cylinder: the two ends of its axis
    double radius = 0.0;                      // capsule, cylinder
    double tilt = 0.0;                        // box: degrees about its own x axis (a pedal on a sloping deck)
    String part;                              // what of the item it is: "od1" (a pedal), "od1/Overdrive 1 Drive" (a control); empty: just the item

    std::optional<double> meets (const Ray&) const;    // metres along the ray (from inside: 0)
};

/** One pedal of a board: its place on the deck, in the board's own metres. Listed in signal order. */
struct Pedal { String id; double x0 = 0.0, x1 = 0.0; };

struct Item
{
    String id, kind;                          // kind: kit, keys, stand, amp, board, mic
    Bounds keep;                              // what of it a view must hold (the kit without its overheads' stands: R3)
    std::vector<Shape> shapes;
    std::vector<Pedal> pedals;                // a board's
    Bounds deck;                              // a board's: where its pedals' tops lie
};

struct Spot { String id, station, kind, house; Frame frame; };                 // house: the room's own item while nobody's is there
struct Patch { String station; double z = 0.0; std::vector<Point<double>> edge; };   // a place's floor, a polygon

struct Room
{
    String id;
    std::vector<Spot> spots;
    std::vector<Item> items;
    std::vector<Patch> patches;
    std::map<String, Vec> tags;               // each place's one point that its name tag hangs on

    const Item* item (const String& itemId) const;
    const Spot* spot (const String& spotId) const;

    /** From the art's file (the layout: Tests/stage_scene.py, room_file). An error leaves the room empty. */
    static Room read (const var&, String& error);
};

//======================================================================================================================
// the band on the spots

/** One thing a player has that can be drawn, as the Stage reads it from the engine. */
struct Gear
{
    enum class Type { kit, keys, strings, mic };
    int id = 0;                               // the instrument's or microphone's member id
    Type type = Type::strings;
    String item;                              // "strat", "drums_blue" (stage::itemFor)
    String amp;                               // "toneking_cream" (stage::ampItemFor); empty: it has none
    bool live = false;
};

struct PlayerGear { int id = 0; String station; Kind kind = Kind::vocal; std::vector<Gear> gear; };

struct Piece
{
    String spot, item, station;
    int ownerId = 0;                          // the player there; 0: the room's own gear at a free place
    int memberId = 0;                         // the instrument it is, or whose amp or board it is; 0: the room's own
    Frame frame;
    String wanted;                            // what it should have been, when the art has no such model

    bool operator== (const Piece& o) const    { return spot == o.spot && item == o.item && ownerId == o.ownerId && memberId == o.memberId; }
};

/** What stands in the room for a band.
     - A drummer: the kit, and a microphone if the riser has a spot for one. A keyboard player: the keyboard and the
       microphone (a guitar is not drawn with it). Anyone else: as many of their guitars and basses as the place has
       stands, the live one always among them; the live one's amp and board, or with nothing live (or none on it) the
       first that has one; their microphone.
     - A model the art does not have: another of its kind, then the room's own item at that spot, then nothing.
     - A free place: the room's own items only (the kit on the riser). */
std::vector<Piece> sceneFor (const Room&, const std::vector<PlayerGear>&);

/** The board that goes with an amp: "toneking_cream" -> "board_toneking", "darkglass_8x10_vdu" -> "board_darkglass_vdu". */
String boardFor (const String& amp);

/** What a player's view must keep inside the safe area: for each of their spots, the largest item it can hold, so a change
    of plugin or guitar never moves the camera. A guitarist's amp and board count whether or not they have one now;
    a microphone only if they have one (R3). */
std::vector<Bounds> keepFor (const Room&, const PlayerGear&);

/** The places in the order of the band strip: across the picture, as the whole room's camera sees their tag points. */
StringArray stripOrder (const Room&, const Plan&, const Eye& wholeRoom);

//======================================================================================================================
// pointing

struct Hit
{
    int piece = -1;                           // index into the pieces; -1: nothing
    String part;                              // the shape's part
    double distance = 0.0;                    // metres from the camera; 0 when only a widened target was met
    Vec where;
};

/** The nearest thing a ray meets. onlyStation: gear of that place only. */
Hit pick (const Room&, const std::vector<Piece>&, const Ray&, const String& onlyStation = {});

/** A pedal's click area at a player's place: its whole share of the board, with no gaps between pedals, at least `least`
    points tall (R3: at the smallest window a pedal is drawn 8 pt deep). A four-cornered outline in the room area. */
struct PedalArea { String pedal; std::array<Point<double>, 4> corners; Point<double> middle; bool contains (Point<double>) const; };
std::vector<PedalArea> pedalAreas (const Room&, const Piece& board, const Eye&, double least = 20.0);

/** What is under the pointer in a player's view: as `pick`, but anywhere on the viewed player's board is a pedal, and so is
    a little round it where nothing else is. */
Hit pickInPlace (const Room&, const std::vector<Piece>&, const Eye&, Point<double>, const String& station);

/** Which place's floor a ray meets (a drop, a free place's offer); empty: none. */
String placeUnder (const Room&, const Ray&);

/** Runs the table tests in a JSON file and writes what came out (a test copy's `--test-stage-scene <in> <out>`). */
String runSceneTests (const File& in, const File& out);

}
