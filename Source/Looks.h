#pragma once

#include <JuceHeader.h>

struct Member;

/*  WHAT AMP AND WHAT PEDALBOARD AN INSTRUMENT SHOWS IN THE ROOMS (docs/amp-looks-plan.md sections 3 to 6, Phase 1;
    Design/03-stage.md revision V).

    One rule, written once: both rooms, the sidebar, the phones and the tests ask it. It is in two halves. askedFor reads
    an instrument into plain values (Asked); rigFor is the rule itself and is pure: no Engine, no Member, no plugin and no
    picture in it, so it is checked by table with no window (`--test-looks`, Tests/amp_looks.py).

    Words: a *generic* amp is one of Live Room's own unbranded stacks, item "nam_<head>_<cab>" (heads amp::headLooks(),
    cabs amp::cabLooks()). A *look-alike* is one of the pictures made to resemble Archetype Nolly, Tone King Imperial or
    Darkglass Ultimate (stage::ampItemFor, stage::boardItemFor: unchanged in Phase 1, and the one seam to Phase 2, which
    changes only where Asked::own and ownBoard come from).

    Only a picture: nothing about the sound, the mixes or a take depends on any of it. Message thread only; nothing here
    is read by the audio thread, and nothing here writes anything.
*/
namespace looks
{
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
    int pedals = 0;                 // ...how many pedals are on its board (the Boost counts)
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

    bool operator== (const Rig& o) const   { return amp == o.amp && board == o.board && boardIsPicture == o.boardIsPicture && generic == o.generic && follows == o.follows && boardKind == o.boardKind; }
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
    "nam_board_<pedals>" (none when its board is empty); with a generic amp on anything else "nam_board_<board>", three
    when not chosen, a picture only. `board` "none": no board, whatever the amp. No amp: no board. */
Rig rigFor (const Asked&);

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
/** Every item the rule can ask a catalogue for beyond the look-alikes: the sixteen stacks and the four boards. */
StringArray everyItem();

/** A rig as the tests and the phones read it: { amp: [...], board, boardIsPicture, generic, follows, boardKind }. */
var describe (const Rig&);

/** `--test-looks <cases.json> <answers.json>`: the rule by table, with no window and no band (Tests/amp_looks.py).
    cases.json: { rigs: [ an Asked, by its fields' names ], words: [ [head, cab, board] ] }. answers.json: { rigs: [ a
    Rig, as describe gives it ], known: [ true / false ], heads, cabs, boards, items }. Returns what went wrong, or
    nothing. */
String runTableTests (const File& cases, const File& answers);
}
