#pragma once

#include "PlayerNeeds.h"
#include "Platform.h"

/*  THE SETUP GUIDE'S STEPS (Design/11-first-run.md, docs/first-run-plan.md section 3): no screen. The steps are worked out
    from the band as it is, the way needs:: works out what to fix, so quitting half way, a phone adding a player, or opening
    it again on a finished band all come out right. Nothing here changes the band; the strip (FirstRunGuide) draws a step
    and its buttons send the person to the control's own home. Message thread only. What the tests read (do guide dump).

    One step per rail entry: Interface, Band, one per player (three parts: plug in each live instrument, headphones, hear
    yourself), Record, Play back, Phone app. What only the person can say ("Yes, I hear it", "That's everyone", "Not now",
    "Carry on without one") and what was once seen (sound came in) are kept by the strip for this run only (Memory). */
namespace firstrun
{
enum class Kind { interface, band, player, record, playBack, phones };
enum class State { done, toDo, blocked, notNeeded };
enum class Part { none, plugIn, sound, headphones, hear };

/** What the Stage (or the window) rings for a step: each a thing it already draws (spec 2.2, B10). railEntry: the guide's
    own rail entry, for a step with nothing in the window to point at (no ring then). */
enum class Ring { none, audioReadout, addPlayerBand, addPlayerTab, playerTab, inputBlock, inputSockets, playedFrom, soundBlock, advanced,
                  outputBlock, outputSockets, muteNode, click, recordTake, play, phones,
                  meter, clip, aim, tiles, pluginList, mixMute, mixFader, fixSign, studioTab, stageTab, phonesCode, audioList, railEntry };

/** A live reading the strip draws beside the words. */
enum class Reading { none, device, inputMeter, notes, lights, song, clock, phones, playing };

enum class Action { none, next, back, skip, keepGoing, confirmSkip, showMe, addPlayer, giveName, thatsEveryone, chooseInterface, audioSettingsMore,
                    carryOn, microphoneSettings, notYet, heard, openStudio, notNow, showCode, done, fix, hide, closeList, backToList };

struct Button
{
    String text;
    Action action = Action::none;
    bool main = false;       // filled (only Yes, I hear it, Fix and Done ever are: B2); Return on the rail presses it
    bool text_ = false;      // a text button (Back, Skip setup)
};

/** One click on the way to a step's control (B4): the thing to click, what the caption says there, and its word on the
    trail line ("Mike's tab"). The last hop of a step is its target, whose line is the step's own. */
struct Hop
{
    Ring ring = Ring::none;
    String line;             // "Click Mike's tab." (empty on the target: the step's line)
    String word;             // on the trail line (empty: no trail line for the step)
    String sides;            // the caption's sides, in the order tried ("below,right"): B8's column
};

/** One cause on the "Not yet" list (spec 4.3c): one the engine can see, with its Show me, or one it cannot (no action). */
struct Cause
{
    String strong, rest;
    bool seen = false;       // the engine sees it (an amber dot, Show me)
    Ring ring = Ring::none;
    int memberId = 0;
    bool keys = false;       // "Press K, then Space": drawn with key caps
};

struct Step
{
    Kind kind = Kind::interface;
    State state = State::toDo;
    Part part = Part::none;          // a player's: the part shown
    int playerId = 0, memberId = 0;  // memberId: the instrument of a plug-in part
    String rail;                     // "Interface", "Band · 3", the player's name
    String railHelp;                 // "Mike: plug in ✓, headphones, hear yourself. Click to see it."
    String title, line, extra;       // extra: the caption's grey note (INST, 48V, "More players than headphone sockets?")
    Ring ring = Ring::none;          // the target: the control where the thing is done (the last of the hops)
    std::vector<Hop> hops;           // the clicks to reach it from the Stage, ending in it (B4, B10)
    int width = 320;                 // the caption's (340 for the headphones line, 360 for the Not yet list: B2)
    String helpLine;                 // the footer's help line while the caption shows (B3: the same in one short sentence, or nothing)
    String tickWord;                 // the caption's label gains "✓ <this>" for the moment after a tick ("coming in")
    bool mayLeave = false;           // may be left as it is: Next on the rail
    bool intro = false;              // (no interface at the first launch) shown in the middle of the page first, then on its control (B6)
    Reading reading = Reading::none;
    int readingInput = -1;           // inputMeter before a choice: the lit interface input
    String readingText;              // "UMC1820 connected.", "Song: Untitled", "Loading Superior Drummer 3..."
    String middleLight;              // Hear yourself's middle light: "Through the amp", "Plain sound"...
    String lastLight;                // ... and the third: "To Mike's headphones", or "To the speakers" on one pair of outputs
    bool lastIsMain = false;         // the third light reads the Main mix (one pair of outputs: no mix of the player's own)
    bool tooLoud = false;            // the input's clip mark is on: the first light is red, TOO LOUD
    bool wantsLitInput = false;      // a plug-in part with no input chosen: the guide asks which input lights, while shown
    std::vector<Button> buttons;     // the step's own, the main one last
    std::vector<Cause> causes;       // Hear yourself's "Not yet" list
    bool recording = false;          // Record's recording form (a red mark on the rail)
    bool partHeld = false;           // a part just done, shown a moment longer (or until Next: too loud or too quiet)
    String undoneWords;              // for the finished line: "Sam's headphones"
};

/** The trail's hops for a step (its own, ending at its target), and the sides for its target: helpers for steps(). */
void setTarget (Step&, Ring target, const String& sides, const String& word = {});
void addHop (Step&, Ring, const String& line, const String& word, const String& sides);

/** What the strip keeps for this run only: never saved (spec 4.3c, 6). */
struct Memory
{
    bool bandConfirmed = false;      // That's everyone (or a later step shown)
    bool withoutInterface = false;   // Carry on without one
    bool phonesNotNow = false;
    bool playedBack = false;         // played for two seconds since a take exists
    double playingSince = 0.0;
    std::set<int> heard;             // players who pressed Yes, I hear it
    std::set<int> soundSeen;         // instruments whose sound (or a note) came in once
    std::map<int, double> chosenSince;   // an instrument's input chosen, no sound yet: since when (the 48V line)
    std::map<int, double> firstSound;    // when its sound first came in
    std::map<int, std::array<float, 30>> loudest;   // per instrument, the loudest dB of each of the last 30 seconds
    std::map<int, int> loudestSecond;                // ...and which second it is writing
    int holdMember = 0;              // a plug-in part that has just ticked, still shown
    bool holdUntilNext = false;
    double holdSince = 0.0;
};

/** The slower readings, asked about once a second (the device list asks the system). */
struct Facts
{
    bool running = false;            // Engine::deviceRunning
    bool isInterface = false;        // Engine::currentDeviceIsInterface (architect: not needs::isInterface alone)
    bool split = false;              // input and output are two devices, neither the computer's own pair
    String deviceName, inputName, outputName;
    String missing;                  // "UMC1820 is not connected" while the band's device is away
    bool asio = true;                // (Windows) the device is an ASIO driver
    platform::MicrophoneAccess microphone = platform::MicrophoneAccess::allowed;
};

Facts facts (Engine&, const String& missingDevice);

/** Four times a second: sound seen coming in, the loudest of each second, playing back for two seconds. */
void observe (Engine&, Memory&, const Array<int>& order);

/** The rail, in order. `order`: the players as the tabs show them; `phones`: how many are connected (Remote::phonesSeen). */
std::vector<Step> steps (Engine&, const Memory&, const Facts&, const Array<int>& order, int phones);

/** The finished line's words: "The band is set up." or "The band is set up, except Sam's headphones." */
String finishedTitle (Engine&, const std::vector<Step>&);   // ("Almost: Mike's electric guitar is too loud." while a clip mark is lit)
String finishedLine (Engine&, const Facts&);                 // what to do then (empty otherwise: the usual line)

/** The free interface input with the most sound now (above -50 dB), or -1: "the socket that lights up". Asking meters every input (U1). */
int litInput (Engine&);

constexpr float soundFloor = 0.00316f;   // -50 dB: "sound has come in"

String kindWord (Kind);
String stateWord (State);
String partWord (Part);
String ringWord (Ring);
String actionWord (Action);
}
