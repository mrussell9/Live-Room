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
String withLevel (const String& text, int box, float levelDb);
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
int currentPreset (const Kit&);                             // index into kitPresets(), or -1
String withPreset (const String& text, const KitPreset&);   // empty if the preset can't be read
bool loadPreset (AudioProcessor&, const KitPreset&);        // loads either kind into the running plugin
}
