#pragma once

#include <JuceHeader.h>

/** Superior Drummer 3 lets a host move only its hundred macro knobs, but it saves everything else (its
    mixer, the drums in the kit, their levels...) as plain text inside its state. These read that text
    out of the running plugin and put an edited copy back.
*/
namespace superior
{
String read (AudioProcessor&);                  // the settings text, or empty if the state isn't as expected
bool write (AudioProcessor&, const String&);    // hands the plugin an edited copy of that text

/** The same for a state the plugin gave earlier and Live Room has kept (in a saved band, a scene, a saved
    member): the settings text inside it, and that state again with other text in it (empty if it isn't one
    of Superior Drummer's). No plugin is needed, and none is touched.
*/
String textIn (const MemoryBlock& savedState);
MemoryBlock withText (const MemoryBlock& savedState, const String& text);

int timesRead();       // how often read() and write() have been used on a running plugin, for checking that
int timesWritten();    // nothing reads or writes its state behind the player's back

//==============================================================================
/** One place in the kit: the kick, the snare, a tom, a cymbal... */
struct Piece
{
    int box = 0;               // which "instrument box" of the plugin's it is
    String position;           // the plugin's name for the place ("KickR", "Tom4", "Cymbal2")
    String label;              // the same for a person ("Kick", "Floor tom 1", "Cymbal 2")
    String kind;               // Kick, Snare, Hi-Hat, Toms, Cymbal, Ride...
    String library;            // which sound library the drum comes from
    String drum, tool;         // the drum's code in that library, and what it is hit with
    String name, maker;        // the drum's proper name and who made it, from the plugin's catalogue
    float levelDb = 0.0f;
    bool empty = false;        // nothing is set up in this place
};

struct Kit
{
    Array<Piece> pieces;
    String preset;             // the kit preset it was loaded from
    String library;            // the sound library the kit is built on
    bool altered = false;      // changed since that preset was loaded
    bool valid = false;
};

Kit describe (const String& text);

/** Each returns an edited copy of the settings text (or the text unchanged if the place isn't found). */
String withLevel (const String& text, int box, float levelDb);   // the whole drum: every pad moves by as much, so their balance stays
String withDrum (const String& text, int box, const String& drumCode);

/** The other drums the plugin's catalogue offers for that place, from the same library and hit the same way. */
struct Choice { String drum, name, maker; };
Array<Choice> choicesFor (const Piece&);

/** The whole-kit presets that come with the installed sound libraries. */
struct KitPreset
{
    String library, group, name;   // group is "<library> - <category>", for the preset browser
    File file;
    int64 start = 0, end = 0;      // where its text sits in that file
    bool compound = false;         // written the older way (drums, mic use and mixer listed separately)
};

void startIndexingPresets();             // begins reading the libraries' preset files in the background
const Array<KitPreset>& kitPresets();    // empty until that has finished (a few seconds after it starts)
void waitForKitPresets();                // waits for it to finish (only where the list can't be done without)
int currentPreset (const Kit&);                             // index into kitPresets(), or -1
String withPreset (const String& text, const KitPreset&);   // empty if the preset can't be read
bool loadPreset (AudioProcessor&, const KitPreset&);        // loads either kind into the running plugin

//==============================================================================
/** Which MIDI notes play each way of hitting each drum, and how hard a hit counts.

    Each drum has several "pads" in the plugin's words: the snare's centre, its rimshot, its sidestick...
    A line `alias <pad> <notes>` says which notes play one. A pad can also carry a velocity curve (the one in
    the plugin's own "Velocity Curve" box): how hard the plugin takes a hit to be, for how hard it arrived.
*/
struct Articulation
{
    String pad;                    // the plugin's name for it ("snareSL")
    String label;                  // the same for a person ("Sidestick")
    Array<int> notes;              // the notes that play it, 0..127
    StringArray controllers;       // "CC4"...: it follows a pedal or a zone sensor, and isn't something to remap here
    Array<Point<float>> curve;     // x: velocity in, y: velocity out, both 0..1. Empty means straight through
    bool curveOff = false;         // it has a curve, but switched off in the plugin
    bool smooth = false;           // the plugin draws this curve rounded rather than as straight pieces
    float levelDb = 0.0f;          // its own level: how loud this way of hitting the drum is against the others
    bool isControl() const         { return ! controllers.isEmpty() || pad.endsWith ("Ctrl"); }
};

struct PieceMap
{
    int box = 0;
    Array<Articulation> pads;
};

Array<PieceMap> mapping (const String& text);
bool sameMapping (const String& a, const String& b);   // whether two settings texts map and shape hits alike

/** Each returns an edited copy of the settings text, or nothing at all (and says why in `problem`) if what
    was asked for isn't sound: nothing is ever half done.

    withNotes: the notes for one pad. A note another pad already answers is a clash, reported by name,
                unless takeFromOthers says to move it here.
    withCurve: one velocity curve for every pad of a drum you hit (box -1: of the whole kit). Points run
                left to right from x = 0 to x = 1. A straight line from corner to corner removes the curve.
    withKitDefaults: back to what the kit preset says (box -1: the whole kit; notes are only ever reset
                for the whole kit, so two drums can't be left sharing one).
*/
String withNotes (const String& text, int box, const String& pad, const Array<int>& notes, bool takeFromOthers, String& problem);
/** The level of one pad alone (the hi-hat's foot chick against its closed hits...), -60 to +12 dB. The drum's other pads keep theirs. */
String withPadLevel (const String& text, int box, const String& pad, float levelDb, String& problem);
/** Several pads of a drum moved by as much (all the hi-hat's open hits, say), keeping their balance; each stays within -60 to +12 dB. */
String withPadLevels (const String& text, int box, const StringArray& pads, float changeDb, String& problem);
String withCurve (const String& text, int box, const Array<Point<float>>& points, String& problem);
String withKitDefaults (const String& text, const KitPreset* preset, bool notes, bool curves, int box, String& problem);
/** The hi-hat pedal: the pedal number (0 open .. 127 closed) at which each sound after the first begins, written into
    the pedal's own line in the kit (what the plugin's own hi-hat calibration sets). One number for each sound after
    the first, none lower than the one before. asItComes: back to where a kit begins them before anything is set
    (each sound's own height along the pedal's travel), whatever `starts` holds. */
String withPedalStarts (const String& text, const Array<int>& starts, String& problem, bool asItComes = false);
}
