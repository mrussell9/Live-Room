#pragma once

#include "Engine.h"

/** "Dial in a song". The band names a song; Live Room works out what the guitar, bass and drums sound like on
    it and sets each of those instruments' plugins to get as close as the installed plugins allow.

    It has two halves, joined by two pieces of JSON:

      the CATALOGUE   what each instrument's plugin can do (its presets, its knobs and what they read at
                      a few positions, the drums in the kit). Built from the running plugins.
      the RECIPE      what to do to each of them for this song: a preset to start from, the settings to
                      change after that, and a sentence saying why.

    The adviser (SongAdvisor.cpp) turns a song name and a catalogue into a recipe. It knows nothing about
    JUCE plugins. The dialer (SongTone.cpp) builds the catalogue, runs the adviser off the message thread,
    applies the recipe and can put everything back as it was.

    ---------------------------------------------------------------------------------------------------
    CATALOGUE   { "rigs": [ rig, ... ] }     only guitars, basses and drums that have a plugin loaded

      rig = { "rig": 7,                       the instrument's id (Member::id)
              "instrument": "Bass",           "Guitar" | "Bass" | "Drums"
              "label": "Bass",                Engine::instrumentName
              "acoustic": true,               only on an acoustic guitar. Its sound is left alone (no preset, nothing
                                              set): the adviser answers for it with the tuning and nothing else.
              "player": "John",
              "plugin": "Darkglass Ultimate",
              "currentPreset": 12,            index into presets, or -1
              "presets": [ { "i": 0, "name": "Angry and Snappy", "group": "Neural DSP" }, ... ],
              "params":  [ param, ... ],      left out for Superior Drummer (its macro knobs mean nothing)
              "kit":     [ { "box": 0, "label": "Kick", "name": "22\" Gretsch ...", "db": 0.0 }, ... ] }   drums only

      param = { "i": 14,                      the plugin's parameter index
                "name": "Gain", "group": "Amp",
                "now": 0.42,                  where it is, 0..1
                "nowText": "4.2",
                "steps": 0,                   0 for a continuous knob, else how many positions it has
                "choices": [ "Off", "On" ],   every position's text, when it has 2..24 of them
                "scale": [ "0.0", "2.5", "5.0", "7.5", "10.0" ] }   else its text at 0, 0.25, 0.5, 0.75 and 1

    RECIPE      { "song": "Everlong", "artist": "Foo Fighters",
                  "known": true,              false if the adviser doesn't recognise the song (then rigs is empty)
                  "confidence": "high",       "high" | "medium" | "low"
                  "summary": "one or two sentences on the sound of the record",
                  "rigs": [ { "rig": 7,
                              "preset": 12,                    index into that rig's presets, or -1 to stay put
                              "set": [ { "i": 14, "value": 0.65 }, ... ],   applied after the preset; value is 0..1
                              "kitLevels": [ { "box": 0, "db": 2.0 }, ... ],   drums only, optional
                              "tuning": tuning,                guitars and basses only (see below)
                              "why": "one sentence for the player" } ] }

    TUNING      Players are only ever asked to be in standard tuning or drop D. Anything lower (or higher) on
                the record is reached with the plugin's own Transpose control, in semitones, from whichever
                of those two has the same shape: a record in drop C is "tune to drop D, transpose -2"; one in
                E flat standard is "stay in standard, transpose -1"; drop D itself is "drop D, transpose 0".
                The adviser says, per guitar and bass:

      tuning = { "record": "Drop C",          what the record is played in, for people ("Standard", "Drop D",
                                              "E flat standard", "Drop C", "D standard"...)
                 "tuneTo": "Drop D",          "Standard" | "Drop D": what the player should have the instrument in
                 "transpose": -2,             semitones for the plugin's Transpose, -12..12; 0 when none is needed
                 "capo": 0,                   the fret a capo goes on, when the record uses one over standard or drop D
                                              (0 for none). A capo is only ever noted for the player: it is never
                                              turned into a transpose.
                 "unsure": false,             true when the adviser isn't confident of this tuning. The screens say so
                                              right beside the instruction ("Best guess: check it against the record").
                 "other": "" }                when the record is in a tuning that is neither standard nor drop D
                                              moved up or down as a whole (an open tuning, DADGAD, seven strings...):
                                              its name and the notes, low to high ("Open G: D G D G B D"). Then the
                                              player is simply told; transpose is 0 and nothing is shifted.

                The dialer always sets Transpose for a guitar or bass it dials in (to 0 when the recipe has no
                tuning, so a shift left over from the last song never stays on), and a plugin with no
                Transpose control just gets the note. Transpose is not in the catalogue's params: the adviser
                never sets it any other way.

    STATUS      what the app and the phone show (Dialer::status, and "dial" in the phone's /state)
                { "state": "idle" | "working" | "done" | "failed",
                  "song": "what was typed",
                  "stage": "Working out the tones...",   while working
                  "error": "...",                         when failed, in plain words
                  "canUndo": true,
                  "result": { "song", "artist", "confidence", "summary",
                              "rigs": [ { "rig", "player", "instrument", "label", "plugin",
                                          "preset": "name of the preset loaded, or empty",
                                          "changes": [ "Gain 4.2 → 6.5", ... ],
                                          "tuning": { "record": "Drop C", "tuneTo": "Drop D",
                                                      "transpose": -2,          what the plugin was really set to
                                                      "capo": 0, "other": "", "unsure": false,
                                                      "retune": true },         shown as a prompt: see below
                                          "why": "..." } ] } }

                "tuning" is there for every guitar and bass in the result. "retune" is true when the player
                has something to do or to know: tuneTo is "Drop D", transpose isn't 0, there is a capo, "other" is set, or
                the plugin could not be set to the transpose the recipe asked for.

                Every guitar and bass in the catalogue gets a rig in the recipe, even when the adviser could not
                choose it a sound (then preset is -1 and "set" is empty): the band must never be left with some
                instruments shifted for the last song and some for this one. The screens put it
                in front of the player ("Tune to drop D. The plugin is shifting you down 2 semitones to drop C.").

    PHONE       POST /cmd  {"a":"dial","song":"..."}   {"a":"dialUndo"}   {"a":"dialCancel"}
*/
namespace songtone
{
//==============================================================================
// The adviser (SongAdvisor.cpp). Blocking: call it from a background thread.

struct Advice
{
    bool ok = false;
    String error;       // in plain words, for the player ("Couldn't reach Claude: ...")
    var recipe;         // as above, already checked against the catalogue (unknown rigs, presets and params dropped)
};

/** `stage` is told what is going on, for the status line. `shouldStop` is asked now and then: when it
    returns true the adviser gives up promptly and returns ok = false.
*/
Advice ask (const String& song, const var& catalogue,
            const std::function<void (const String&)>& stage,
            const std::function<bool()>& shouldStop);

//==============================================================================
// The dialer (SongTone.cpp). Everything here is called on the message thread.

class Dialer final
{
public:
    explicit Dialer (Engine&);
    ~Dialer();

    void start (const String& song);    // does nothing if one is already under way
    void cancel();
    bool canUndo() const;
    void undo();                        // puts every plugin it changed back as it was before the last song
    void forget();                      // the band has been changed some other way (a scene recalled): the last
                                        // result no longer describes it and must not be undone. Back to idle.

    var status() const;                 // as above
    std::function<void()> onChange;     // called (message thread) whenever status() would read differently

    var catalogue() const;              // built from the plugins as they are now
    void apply (const var& recipe);     // what start() does once the adviser answers; public so it can be tested alone

private:
    struct Work;
    std::unique_ptr<Work> work;
    Engine& engine;

    JUCE_DECLARE_WEAK_REFERENCEABLE (Dialer)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Dialer)
};
}
