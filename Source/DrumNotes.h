#pragma once

#include "Engine.h"

/** Changing which notes play each way of hitting a drum in Superior Drummer, shared by the phone's Notes page
    and the Drum Notes window on the computer. Message thread only.
*/
namespace drumnotes
{
struct Result
{
    bool ok = true;
    bool changed = false;   // something was written to the plugin
    String message;         // why it failed, or (on success) what happened, in a sentence for the player
    int millis = 0;         // how long the plugin took
};

/** The notes for one pad, all at once. A note another pad already plays is a clash, refused with the other
    pad's name, unless takeFromOthers moves it here. If the plugin doesn't then hold what it was given, the
    settings it had before are put back. `testRefuse` (a test copy only) behaves as if it had not held.
*/
Result setNotes (Engine&, Member&, int box, const String& pad, const Array<int>& notes, bool takeFromOthers, bool testRefuse = false);

/** "Learn": the note just heard from the kit now plays this pad as well, and is taken from any other pad
    that played it (the player hit this drum, so that is where it belongs).

    `keep` is the rest of the pad's notes, if the caller has edits of its own not yet saved; nullptr keeps
    what the plugin has. For a choke (polyphonic aftertouch), Superior Drummer stops whichever cymbal the
    note plays, so a note that already plays this cymbal needs nothing changed.
*/
Result learn (Engine&, Member&, int box, const String& pad, int note, bool choke, const Array<int>* keep = nullptr);

String noteName (int note);   // "49 · C#2", counted as Superior Drummer does (36 is C1)
}
