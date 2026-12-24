#pragma once

#include "Engine.h"

/*  WHAT NEEDS FIXING (Design/03-stage.md S3.1): what each player still lacks, and what it would cost a take. One place
    for every tab to ask: the Stage's strip and tags, a player's screen, the help line's orange line, the sign beside
    Record take and the list both open.

    Who a take leaves out is the Studio's rule (Studio::wouldRecordInBandTake, isRecordingMember), never worked out
    here. Message thread only; nothing here changes anything. */
namespace needs
{
enum class Why { nothing, input, midiDevice, plugin, deviceAway, failed, missing, loading };
enum class Fix { none, input, plugin, loadAgain, headphones, playerScreen };

/** The first thing wrong with one instrument, take or no take, live or not. */
Why whatIsWrong (const Engine&, const Member&);
/** It in the few words shown under an instrument's name ("No input chosen"). Empty: nothing is wrong. */
String shortWords (const Engine&, const Member&);

/*  The name of an instrument's sound where a plugin's name would be (the Sound card, the sidebar's rows, the player card's
    help): the plugin's name; "Direct" for an input with no plugin (the owner's word of 2026-12-11); else "No plugin". */
String soundName (const Member&);
bool isDirect (const Member&);
extern const char* const directHelp;   // "Direct: the instrument as it comes in, with no amp or effects."
extern const char* const directLine;                               // under "Direct": "As it comes in, no amp or effects"

/** Whether a click can mend it (loading mends itself). */
inline bool isProblem (Why w)   { return w != Why::nothing && w != Why::loading; }

/** Whether a player can hear their mix. noOutputs: what was chosen stands (it works again when the interface is back), but
    the audio device that plays now does not have it. No device at all is not asked here: nobody hears anything then. */
enum class Ears { fine, notChosen, noOutputs };
Ears ears (const Engine&, const Member& player);
/** The audio device that plays now has one pair of outputs, or one output (the Mac's own speakers, a small interface):
    nobody can have outputs of their own there. False with no device. */
bool onePairOnly (const Engine&);
/** A player with no headphones chosen on such a device, while the Main mix plays from it: they hear the Main mix with
    everyone else, so `ears` says fine and nothing is orange (owner, 2026-12-23; docs/first-run-plan.md 4.3). With the
    Main mix off, or on a device with more outputs, no headphones chosen is still "hears nothing". */
bool hearsMainMix (const Engine&, const Member& player);
/** It in the few words under a player's name: "No headphones chosen", "Outputs 5-6 not connected". Empty: they hear. */
String earsWords (const Engine&, const Member& player);
/** It as a sentence after "Yash hears nothing: ", with what to do up to where the link takes over. */
String earsReason (const Engine&, const Member& player);
/** Whether a device's name is that of an audio interface, as far as a name can tell: not the Mac's own sound, a screen's,
    a pair of headphones or a loudspeaker. */
bool isInterface (const String& deviceName);

struct Take
{
    bool recording = false;   // a band take is being recorded
    bool pretend = false;     // (a test copy shows one without recording)
    static Take now (Engine&, bool pretend = false);
    bool has (Engine&, const Member&) const;   // this instrument has tracks in the take that is running
};

struct Need
{
    int playerId = 0, memberId = 0;
    Why why = Why::nothing;
    bool leftOut = false;        // a take does not record it at all
    bool silent = false;         // a take has it, without its sound
    bool headphones = false;     // its player hears nothing
    bool late = false;           // it went live after the take began
    String who, strong, rest;    // "Priya's keys", "will not be recorded:", "no plugin chosen."
    String action;               // the link: "Choose a plugin" (empty while a take is recorded)
    Fix fix = Fix::none;

    bool costsTheTake() const    { return leftOut || silent; }
    String text() const          { return (who + " " + strong + " " + rest).trim(); }
};

/** One player's, an instrument on standby left out: nobody misses it. */
Array<Need> of (Engine&, const Member& player, const Take&);

/** Everything to say now: all of the shown player's first (0: nobody's screen is open), then, in `order` (player ids;
    those not in it last), whatever of the others' a take would lose. */
Array<Need> all (Engine&, int shownPlayer, const Array<int>& order, const Take&);

/** The sign beside Record take: "1 left out", or "2 to fix" as soon as one of them is in the take but silent. Empty: no sign. */
String sign (const Array<Need>&);
String signHelp (const Array<Need>&, const Take&);

/** An instrument on standby, or a kit heard as its module, whose screen is open: said in grey beside the orange line. */
struct Note { String text, action; int memberId = 0; };
Note note (Engine&, const Member& shown, const Take&);

// words, for whoever draws
String instrumentWords (const Engine&, const Member&);            // "electric", or the name its player gave it ("Tele")
String possessive (const Engine&, const Member&);                 // "Yash's electric"
bool isMany (const Engine&, const Member&);                       // "Priya's keys are", "Yash's electric is"
inline String isOrAre (const Engine& e, const Member& m)   { return isMany (e, m) ? "are" : "is"; }
}
