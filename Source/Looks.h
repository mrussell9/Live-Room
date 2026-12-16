#pragma once

#include <JuceHeader.h>

struct Member;
namespace amp { struct PedalLook; }

/*  WHAT AMP AND WHAT PEDALBOARD AN INSTRUMENT SHOWS IN THE ROOMS (docs/amp-looks-plan.md sections 3 to 6, Phase 1;
    Design/03-stage.md revision V).

    One rule, written once: both rooms, the sidebar, the phones and the tests ask it. It is in two halves. askedFor reads
    an instrument into plain values (Asked); rigFor is the rule itself and is pure: no Engine, no Member, no plugin and no
    picture in it, so it is checked by table with no window (`--test-looks`, Tests/amp_looks.py).

    Words: a *generic* amp is one of Live Room's own unbranded stacks, item "nam_<head>_<cab>" (heads amp::headLooks(),
    cabs amp::cabLooks()). A *look-alike* is one of the pictures made to resemble Archetype Nolly, Tone King Imperial or
    Darkglass Ultimate (stage::ampItemFor, stage::boardItemFor: unchanged in Phase 1, and the one seam to Phase 2, which
    changes only where Asked::own and ownBoard come from).

    The pedals on the floor (docs/room-pedals-plan.md sections 3 and 8, and the owner's answers in its section 15): beside
    the board's item the rule says which pedals lie there, spot 1 first, each as a body picture ("nam_pedal_<knobs>") and
    a paint (an id of amp::paints()). The built-in amp: the player's own pedals, in their Pedals page's order, with their
    knobs and paints. Any other plugin: one to four pedals that are only a picture, each in a paint of its own, drawn by
    lot from the paints and always the same for the same instrument. Every pedal in the rooms has the metal caps, so
    nothing is said about caps. The board's item stays "nam_board_<how many>": with pedals said, it is the picture of
    their leads.

    Only a picture: nothing about the sound, the mixes or a take depends on any of it. Message thread only; nothing here
    is read by the audio thread, and nothing here writes anything.
*/
namespace looks
{
/** How many pedals the floor has room for at one place (plan section 1, the owner's six spots). More on a board than
    this: the first six, in order, are drawn. Never fewer than the built-in amp can hold (held where it is defined). */
inline constexpr int floorSpots = 6;

/** One pedal as it lies on the floor of the rooms. */
struct FloorPedal
{
    String body;                    // which picture: "nam_pedal_1" to "nam_pedal_4", by how many knobs it has
    String paint;                   // its paint, by id (amp::paints(): "slate", "olive"); one the table has, unless the
                                    //   app has no table at all

    bool operator== (const FloorPedal& o) const   { return body == o.body && paint == o.paint; }
    bool operator!= (const FloorPedal& o) const   { return ! operator== (o); }
};

/** Everything the rule needs to know about one instrument, as plain values. */
struct Asked
{
    bool stringed = false;          // a guitar (an acoustic too) or a bass
    bool bass = false;
    bool hasPlugin = false;         // any plugin, loading or failed included; false: Direct
    bool noAmp = false;             // set to No amp (Member::amp == noAmp)
    String head, cab, board;        // the player's choice (Member::ampHead, ampCab, ampBoard); empty: not chosen
    String own, ownBoard;           // a look-alike amp and its board for this plugin; empty: none. Filled for an
                                    //   instrument set to No amp too (what would stand there, shown)
    bool builtIn = false;           // the plugin is Neural Amp Modeler
    String soundHead, soundCab;     // ...the looks of its amp sound and impulse response; empty: none (or still loading)
    Array<FloorPedal> floor;        // ...the pedals on its board, in the board's order (the Boost is one of them), each
                                    //   as the floor shows it (floorPedal). Not cut to floorSpots: the rule does that
    int pedals = 0;                 // ...how many that is (floor.size(); kept for a caller that wants only the number.
                                    //   The rule reads `floor`)
    String seed;                    // what the picture-only pedals' paints are drawn by: Member::uid, which stays with
                                    //   the instrument through a quit, a redraw and a saved player's return
    StringArray paints;             // the paints there are, by id, in the table's order (amp::paints()): what the
                                    //   picture-only pedals are drawn from
};

/** What the rooms draw for it. */
struct Rig
{
    StringArray amp;                // catalogue items to try, in order; empty: no amp
    String board;                   // the board that goes with the first of them; empty: none
    bool boardIsPicture = false;    // the board stands for nothing Live Room knows: a picture only (boardKind "picture")
    bool generic = false;           // the first item is one of ours ("nam_...")
    String follows;                 // what "not chosen" follows: "plugin" (a look-alike), "sound" (the built-in amp's
                                    //   amp sound and impulse response) or nothing. Said for an instrument set to No
                                    //   amp too, so a picker can word its following choice while the amp is hidden
    String boardKind;               // which board this rig has, whether or not it is drawn: "picture" (only a picture:
                                    //   one to four pedals are offered), "real" (the built-in amp's own pedals, as many
                                    //   as its board has), "own" (a look-alike's); empty: no amp, so no board.
                                    //   Not changed by a board set to "none" (the row that turns it on again needs it)
    Array<FloorPedal> pedals;       // the pedals that lie on the floor, spot 1 first, never more than floorSpots. "real":
                                    //   the player's own; "picture": the picture-only set. Empty: no board, or a
                                    //   look-alike's own board picture ("own"). When it is not empty, `board` is
                                    //   "nam_board_<pedals.size()>"

    bool operator== (const Rig& o) const   { return amp == o.amp && board == o.board && boardIsPicture == o.boardIsPicture && generic == o.generic && follows == o.follows && boardKind == o.boardKind && pedals == o.pedals; }
    bool operator!= (const Rig& o) const   { return ! operator== (o); }
};

/** Reads the instrument. */
Asked askedFor (const Member&);

/** The rule (plan section 5's order and section 6's table), first match wins:
    1. not a guitar or bass, no plugin, or No amp: nothing;
    2. the player chose a head or a cab: "nam_<head>_<cab>", a part not chosen filled as in 4 or 5;
    3. nothing chosen and a look-alike for the plugin: the look-alike, with the generic item of 4 or 5 behind it;
    4. the built-in amp: "nam_<soundHead>_<soundCab>", a part that is empty plain / 2x12;
    5. any other plugin: "nam_plain_2x12", a bass "nam_bass_4x10".
    The board belongs to the look that is shown: a look-alike's own board; with a generic amp on the built-in amp
    "nam_board_<pedals>" (none when its board is empty; the first six when it holds more); with a generic amp on
    anything else "nam_board_<board>", three when not chosen, a picture only. `board` "none": no board, whatever the
    amp. No amp: no board.
    The pedals (docs/room-pedals-plan.md section 3): on the built-in amp the first floorSpots of `floor`, as they are;
    on anything else pictureOnlyPedals; none with a look-alike's own board, with no board and with no amp. */
Rig rigFor (const Asked&);

/** One pedal of the built-in amp's board as the floor shows it (docs/room-pedals-plan.md section 3's table), which is
    always as the Pedals page draws it. The Boost: two knobs in Slate. A pedal of the band's: one knob for Level and one
    more for each of drive, tone and blend it has, in its paint; a paint that `paints` does not have, or none: Cream, as
    the page (a table with no Cream: its first paint). A pedal whose file is not on this Mac has no look of its own:
    askedFor gives the knobs its settings hold and no paint, so those knobs in Cream. `look` null: Level alone in Cream. */
FloorPedal floorPedal (bool boost, const amp::PedalLook* look, const StringArray& paints);

/** The pedals drawn for any plugin that is not the built-in amp, whose own pedals Live Room cannot see: the first `n`
    (1 to 4) of a set of four with two, three, four and one knob. Each has a paint of its own from `paints`, drawn by lot
    from `seed` alone: the same seed and paints give the same four on every call, in every run and on every computer, and
    a smaller `n` is the start of a larger one. The lot picks by a paint's place in `paints`: a paint added to the table,
    or the table put in another order, gives every instrument other paints, once. No paint comes twice while there are paints left (so with the twelve, all
    four differ), and two neighbours are never alike while there are two paints. No paints at all: Slate. */
Array<FloorPedal> pictureOnlyPedals (int n, const String& seed, const StringArray& paints);

/** Both halves at once: what the rooms draw for this instrument now. */
Rig rigOf (const Member&);
/** The same as if the amp were shown, for an instrument set to No amp (a picker that stays on screen, grey, showing
    what Hide amp would bring back: Design/03-stage.md V8). */
Rig rigIfShown (const Member&);

/** "nam_<head>_<cab>". */
String stackItem (const String& head, const String& cab);
/** The pedalboard's choices as they are stored (Member::ampBoard): none, 1, 2, 3, 4. */
StringArray boardChoices();
/** Whether these three words can be stored on an instrument: each empty (not chosen) or one of amp::headLooks(),
    amp::cabLooks(), boardChoices(). Engine::setAmpLook and Engine::readMember ask it. */
bool known (const String& head, const String& cab, const String& board);
/** The pedals' body pictures: "nam_pedal_1" to "nam_pedal_4". */
StringArray pedalBodies();
/** Every item the rule can ask a catalogue for beyond the look-alikes: the sixteen stacks, the boards "nam_board_1" to
    "nam_board_6" (five and six unused until the amp holds that many) and the four pedal bodies. */
StringArray everyItem();

/** A rig as the tests and the phones read it: { amp: [...], board, boardIsPicture, generic, follows, boardKind,
    pedals: [ { body, paint } ] }. */
var describe (const Rig&);

/** `--test-looks <cases.json> <answers.json>`: the rule by table, with no window and no band (Tests/amp_looks.py).
    cases.json: { rigs: [ an Asked, by its fields' names; floor: [ { body, paint } ]; `paints` left out: the app's own ],
    words: [ [head, cab, board] ], floor: [ { boost } or { look: { drive, tone, blend, paint } } or {} for a pedal with
    no look ], picture: [ { n, seed, paints (left out: the app's own) } ] }. answers.json: { rigs: [ a Rig, as describe
    gives it ], known: [ true / false ], floor: [ { body, paint } ], picture: [ [ { body, paint } ] ], heads, cabs,
    boards, items, bodies, paints: [ { id, name, hex, sheen } ] (amp::paints()), floorSpots, ampHolds (how many pedals
    the built-in amp's board can hold) }. Returns what went wrong, or nothing. */
String runTableTests (const File& cases, const File& answers);
}
