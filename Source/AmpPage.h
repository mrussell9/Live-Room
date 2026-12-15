#pragma once

#include "Amp.h"

/*  NEURAL AMP MODELER'S OWN PAGE (Design/07-built-in-amp.md, phase 5 of docs/nam-plan.md): the amp's editor. It stands
    where every plugin's window stands (PluginEditors, PluginScreen: beside the sidebar in Sound, or in a window of its
    own), so nothing about where it shows is new.

    From the top: the strip (Input level meter and knob, Transpose, Gate; Doubler, Output level knob and meter), the page row (Pedals · Amp ·
    Cab), each page's chooser, and the rendered gear of A16 with our own knobs drawn on it from the filmstrips at the
    parameters' values. The whole page is one warm surface in the plates' own colour (the owner, 2026-12-12).

    It changes the amp only through what Amp.h offers on the message thread: its parameters (with change gestures, as a
    host's controls do), setAmpSound, setCab, the library's add, check, rename and setLook. Nothing here runs on, waits
    for or adds anything to the audio thread. Meters read the amp's peak atomics (one reader: this page).

    The pictures are the stage-artist's (build-art/amp-page-ship, art/amp_page.py), bundled as Resources/amp with
    page.json beside them. Without them the page draws its controls on the plain ground and no gear. */
namespace amp
{
/** What the page asks of the rest of the app, set once by the Engine (message thread). Each may be left empty. */
struct PageHost
{
    std::function<String (Processor&)> whose;            // "Yash's electric"
    std::function<String (Processor&)> instrumentWord;   // "guitar", "bass"
    std::function<String (Processor&)> inputName;        // "Input 1"
    std::function<bool()> recording;                     // a take is being recorded or counted in
    std::function<void (Processor&)> changed;            // a setting changed here: the band is saved with it
    std::function<String (Processor&)> gearLook;         // "Yash's amp picture is chosen in Gear, so the room shows that.", or
                                                         //   empty while the player's amp picture follows the sound (Design/03-stage.md V15)

    /** Whether the player can hear this amp's Doubler as two sides (Design/07 A3b; Engine::hearsTwoSides). `twoSides`
        when their own mix plays from a pair of outputs (with no mix of their own: the Main mix does); `oneOutput` when
        it plays from one; `noOutput` when from none (said elsewhere, never by the Doubler). `ownMix` says which mix it
        is; `mainOneOutput` whether the Main mix plays from one output (the room hears the plain guitar). */
    struct Hearing
    {
        enum class Sides { twoSides, oneOutput, noOutput } sides = Sides::twoSides;
        bool ownMix = true;
        bool mainOneOutput = false;
    };
    std::function<Hearing (Processor&)> hearing;
    /** The Doubler's one-output line clicked: the Mixes tab on the player's mix with Hears through open (with no mix of
        their own: the Main mix, with Output open), as "No headphones chosen" on a Stage marker does. */
    std::function<void (Processor&)> openHearsThrough;
};
PageHost& pageHost();

/** The folder of the page's pictures (page.json in it), or none. Test copies may name another (LIVEROOM_AMP_ART). */
File pageArtFolder();

/** One of the paints a pedal can have: a row of the art's table (page.json "board.paints"). */
struct Paint
{
    String id, name;               // "racing-green", "Racing green"
    Colour colour;                 // the paint itself, as the table's "hex" says (sRGB)
    Colour ink;                    // what is printed on it
    float sheen = 1.0f;            // how much of the body's sheen layer this paint shows
};
/** The paints there are, in the table's order: the same table the Pedals page paints its pedals from, read once with
    the page's art. Empty when the app has no page art. For code that is not the page (the rooms' pedals on the floor,
    Looks.h; docs/room-pedals-plan.md section 8). Message thread. */
const Array<Paint>& paints();
/** The paint with this id, or null for one the table does not have. Message thread. */
const Paint* findPaint (const String& id);

/** A9's Find the file...: the system's file chooser for the missing amp sound (or cab) of this amp. The right file,
    whatever it is called, is added and plays at once; anything else is refused in a sentence. `said` is called with
    what to tell the player (empty when it was found). */
void findMissing (Processor&, bool cab, std::function<void (const String& said)> said, const File& chosen = {});   // (chosen: a test copy's, in place of the chooser)

/** For a test copy (the test driver's `do stagetab amppage <id> ...`): drives the page of that amp, if one is made.
    Returns a problem, or nothing. */
String pageTest (Processor&, const StringArray& words);
}
